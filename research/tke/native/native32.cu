#include <cuda_runtime.h>
#include <cutlass/gemm/device/gemm.h>
#include <cutlass/layout/matrix.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstring>
#include <type_traits>
#include <filesystem>
using namespace std;
namespace fs=std::filesystem;
void require(bool ok,const string& msg){if(!ok)throw runtime_error(msg);}
void ck(cudaError_t s){require(s==cudaSuccess,cudaGetErrorString(s));}
void ck(cutlass::Status s){require(s==cutlass::Status::kSuccess,"CUTLASS status "+to_string(int(s)));}
struct Buf{float* p=nullptr; size_t n=0; explicit Buf(size_t n_):n(n_){ck(cudaMalloc((void**)&p,n*4));} ~Buf(){cudaFree(p);} Buf(const Buf&)=delete;};
using Gemm=cutlass::gemm::device::Gemm<float,cutlass::layout::RowMajor,float,cutlass::layout::ColumnMajor,float,cutlass::layout::RowMajor,float,cutlass::arch::OpClassSimt,cutlass::arch::Sm80>;
static_assert(std::is_same<Gemm::ElementAccumulator,float>::value,"FP32 reference");
void mm(const float* a,const float* w,float* d,int m,int n,int k){Gemm op;Gemm::Arguments args({m,n,k},{a,k},{w,k},{d,n},{d,n},{1.f,0.f});ck(op.can_implement(args));require(op.get_workspace_size(args)==0,"unexpected workspace");ck(op.initialize(args));ck(op.run());}
__device__ float act(float x,int a){if(a==1){float sp=fmaxf(x,0.f)+log1pf(expf(-fabsf(x)));return x*tanhf(sp);}if(a==2)return x/(1.f+expf(-x));if(a==3)return fmaxf(x,0.f);return x;}
__global__ void bias_act(float* x,const float* b,int count,int n,int mode){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count)x[i]=act(x[i]+(b?b[i%n]:0.f),mode);}
__global__ void layout_input(const float* a,float* x,float* small,int B){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<B*64*112){int c=i%112,t=(i/112)%64,b=i/(112*64);float v=a[(b*112+c)*64+t];x[i]=v;if(c<12)small[(b*64+t)*12+c]=v;}}
__global__ void combine(const float* x,const float* p,float* y,int rows){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<rows*624){int c=i%624,r=i/624;y[i]=c<112?x[r*112+c]:p[r*512+c-112];}}
__global__ void gate(float* x,const float* m,const float* a,int count){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count)x[i]=x[i]*m[i%(64*1024)]+a[i%(64*1024)];}
// Two-pass FP32 mean/variance, residual addition before normalization if supplied.
__global__ void norm(const float* x,const float* residual,const float* w,const float* b,float* y,int n){__shared__ float s[256];__shared__ float mean,inv;int r=blockIdx.x,t=threadIdx.x;float v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;v+=x[i]+(residual?residual[i]:0.f);}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)mean=s[0]/n;__syncthreads();v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;float z=(x[i]+(residual?residual[i]:0.f))-mean;v+=z*z;}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)inv=rsqrtf(s[0]/n+0.001f);__syncthreads();for(int c=t;c<n;c+=256){int i=r*n+c;y[i]=((x[i]+(residual?residual[i]:0.f))-mean)*inv*w[c]+b[c];}}
// One block per (position, head, query). 64 threads compute 64 QK logits,
// stable softmax, then 32 threads compute AV. No TF32 or reduced precision.
__global__ void attention(const float* qkv,const float* gab,float* y){int j=threadIdx.x,query=blockIdx.x%64,h=(blockIdx.x/64)%32,b=blockIdx.x/(64*32);const float* q=qkv+(b*64+query)*3072+h*32;const float* k=qkv+(b*64+j)*3072+1024+h*32;float z=0;for(int d=0;d<32;d++)z=fmaf(q[d],k[d],z);z=z*0.1767766952966369f+gab[((b*32+h)*64+query)*64+j];__shared__ float s[64],p[64];s[j]=z;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]=fmaxf(s[j],s[j+d]);__syncthreads();}float e=expf(z-s[0]);p[j]=e;__syncthreads();s[j]=e;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]+=s[j+d];__syncthreads();}if(j<32){float v=0;for(int k=0;k<64;k++)v=fmaf(p[k]/s[0],qkv[(b*64+k)*3072+2048+h*32+j],v);y[(b*64+query)*1024+h*32+j]=v;}}
__global__ void policy(const float* scores,const float* k,const float* promo,float* y,float scale,int B){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=B*4288)return;int b=i/4288,c=i%4288;if(c<4096){y[i]=scores[b*4096+c]*scale;return;}int t=(c-4096)/3,from=t/8,to=t%8,p=(c-4096)%3;float a=0,off=0;const float* v=k+(b*64+56+to)*1024;for(int d=0;d<1024;d++){a=fmaf(v[d],promo[d*4+p],a);off=fmaf(v[d],promo[d*4+3],off);}y[i]=scores[b*4096+(48+from)*64+56+to]*scale+(a+off);}
void launchcheck(){ck(cudaGetLastError());}
int blocks(int n){return (n+255)/256;}
vector<float> readfloats(const fs::path& p,size_t n){require(fs::file_size(p)==n*4,"bad file size "+p.string());vector<float> v(n);ifstream f(p,ios::binary);f.read((char*)v.data(),n*4);require(bool(f),"read "+p.string());return v;}
void writefloats(const fs::path& p,const vector<float>& v,bool append=false){ofstream f(p,ios::binary|(append?ios::app:ios::trunc));f.write((const char*)v.data(),v.size()*4);require(bool(f),"write "+p.string());}
struct Engine{
 int B;float scale;map<string,unique_ptr<Buf>> weights,bufs;fs::path trace; bool frozen=false;
 Engine(int b,const fs::path& dir):B(b){ifstream f(dir/"weights.txt");string name;size_t n;require(bool(f>>scale),"missing policy scale");while(f>>name>>n){require(n>0&&n<100000000&&!weights.count(name),"bad weight record");auto x=readfloats(dir/(name+".bin"),n);auto p=make_unique<Buf>(n);ck(cudaMemcpy(p->p,x.data(),n*4,cudaMemcpyHostToDevice));weights.emplace(name,move(p));}require(f.eof(),"bad weights manifest");}
 float* w(const string& k,size_t n){auto& p=weights.at(k);require(p->n==n,"weight shape "+k);return p->p;}
 float* buf(const string& k,size_t n){auto i=bufs.find(k);if(i==bufs.end()){require(!frozen,"unexpected allocation "+k);i=bufs.emplace(k,make_unique<Buf>(n)).first;}require(i->second->n==n,"buffer shape "+k);return i->second->p;}
 vector<float> host(const float* p,size_t n){vector<float> v(n);ck(cudaMemcpy(v.data(),p,n*4,cudaMemcpyDeviceToHost));return v;}
 void tap(string k,float* p,size_t n){if(!trace.empty())writefloats(trace/(k+".bin"),host(p,n),true);}
 float* lin(const string& name,const float* a,const string& dst,int m,int n,int k,int mode=0,bool bias=true){float* d=buf(dst,size_t(m)*n);mm(a,w(name+".weight",size_t(n)*k),d,m,n,k);if(bias||mode){bias_act<<<blocks(m*n),256>>>(d,bias?w(name+".bias",n):nullptr,m*n,n,mode);launchcheck();}return d;}
 float* ln(string name,const float* a,const float* residual,string dst,int rows,int n){float* d=buf(dst,size_t(rows)*n);norm<<<rows,256>>>(a,residual,w(name+".weight",n),w(name+".bias",n),d,n);launchcheck();return d;}
 void forward(const float* input){int T=B*64;auto x0=buf("planes",T*112),s=buf("smallplanes",T*12);layout_input<<<blocks(T*112),256>>>(input,x0,s,B);launchcheck();auto pp=lin("embedding.preproc",s,"pre",B,32768,768);auto cat=buf("cat",T*624);combine<<<blocks(T*624),256>>>(x0,pp,cat,T);launchcheck();auto pr=lin("embedding.proj",cat,"proj",T,1024,624,1);auto eg=ln("embedding.norm",pr,nullptr,"eg",T,1024);gate<<<blocks(T*1024),256>>>(eg,w("embedding.mul_gate",65536),w("embedding.add_gate",65536),T*1024);launchcheck();auto eu=lin("embedding.linear1",eg,"up",T,1536,1024,1);auto ed=lin("embedding.linear2",eu,"down",T,1024,1536);auto x=ln("embedding.norm2",ed,eg,"x",T,1024);tap("embedding",x,T*1024);
 for(int l=0;l<15;l++){string p="transformer.layers."+to_string(l)+".",a=p+"self_attn.",t="L"+string(l<10?"0":"")+to_string(l)+".";auto c=lin(a+"sm1",x,"comp",T,32,1024,0,false);auto c1=lin(a+"sm2",c,"c1",B,256,2048,2);auto n1=ln(a+"ln1",c1,nullptr,"c1n",B,256);auto c2=lin(a+"sm3",n1,"c2",B,8192,256,2);auto n2=ln(a+"ln2",c2,nullptr,"c2n",B,8192);tap(t+"gab_coeff",n2,B*8192);auto gab=buf("gab",B*32*4096);mm(n2,w("gab_shared_weight",4096*256),gab,B*32,4096,256);auto qkv=buf("qkv",T*3072);mm(x,w(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);bias_act<<<blocks(T*3072),256>>>(qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();auto av=buf("av",T*1024);attention<<<B*32*64,64>>>(qkv,gab,av);launchcheck();auto o=lin(a+"mha.out_proj",av,"attn_out",T,1024,1024);tap(t+"attention",o,T*1024);auto h=ln(p+"norm1",o,x,"postattn",T,1024);auto u=lin(p+"linear1",h,"up",T,1536,1024,1);auto d=lin(p+"linear2",u,"down",T,1024,1536);x=ln(p+"norm2",d,h,"x",T,1024);tap(t+"block",x,T*1024);}
 auto ph=lin("policy_dense",x,"ph",T,1024,1024,1),q=lin("policy_q",ph,"pq",T,1024,1024),k=lin("policy_k",ph,"pk",T,1024,1024);auto scores=buf("scores",B*4096);for(int b=0;b<B;b++)mm(q+b*65536,k+b*65536,scores+b*4096,64,64,1024);auto po=buf("policy",B*4288);policy<<<blocks(B*4288),256>>>(scores,k,w("policy_promo",4096),po,scale,B);launchcheck();auto ve=lin("value_embed",x,"ve",T,128,1024,1);auto vd=lin("value_dense1",ve,"vd",B,128,8192,1);lin("value_dense2",vd,"wdl",B,3,128);auto me=lin("mlh_embed",x,"me",T,32,1024,1);auto md=lin("mlh_dense1",me,"md",B,128,2048,1);lin("mlh_dense2",md,"mlh",B,1,128,3);}
 vector<vector<float>> outputs(){return {host(buf("policy",B*4288),B*4288),host(buf("wdl",B*3),B*3),host(buf("mlh",B),B)};}
};

void control(){
  auto put=[](Buf& b,const vector<float>& v){require(v.size()==b.n,"control upload");ck(cudaMemcpy(b.p,v.data(),b.n*4,cudaMemcpyHostToDevice));};
  auto get=[](Buf& b){vector<float> v(b.n);ck(cudaMemcpy(v.data(),b.p,b.n*4,cudaMemcpyDeviceToHost));return v;};
  Buf a(3*7),w(5*7),d(3*5);vector<float> av(a.n),wv(w.n);for(size_t i=0;i<av.size();i++)av[i]=int(i%7)-3;for(size_t i=0;i<wv.size();i++)wv[i]=int(i%5)-2;put(a,av);put(w,wv);mm(a.p,w.p,d.p,3,5,7);auto got=get(d);for(int i=0;i<3;i++)for(int j=0;j<5;j++){float ref=0;for(int k=0;k<7;k++)ref+=av[i*7+k]*wv[j*7+k];require(got[i*5+j]==ref,"control GEMM layout");}
  Buf planes(64*112),sq(64*112),small(64*12);vector<float> pv(planes.n);for(size_t i=0;i<pv.size();i++)pv[i]=float(i);put(planes,pv);layout_input<<<blocks(64*112),256>>>(planes.p,sq.p,small.p,1);launchcheck();auto sv=get(sq),mv=get(small);for(int t=0;t<64;t++)for(int c=0;c<112;c++){require(sv[t*112+c]==pv[c*64+t],"control plane layout");if(c<12)require(mv[t*12+c]==pv[c*64+t],"control preprocessing layout");}
  Buf qkv(64*3072),gab(32*4096),out(64*1024);vector<float> q(qkv.n,0),g(gab.n,0);for(int t=0;t<64;t++)for(int h=0;h<32;h++)for(int k=0;k<32;k++)q[t*3072+2048+h*32+k]=float(t+k+h);put(qkv,q);put(gab,g);attention<<<32*64,64>>>(qkv.p,gab.p,out.p);launchcheck();auto z=get(out);for(int t=0;t<64;t++)for(int h=0;h<32;h++)for(int k=0;k<32;k++)require(z[t*1024+h*32+k]==31.5f+k+h,"control uniform attention");
  Buf sc(4096),pk(65536),pr(4096),po(4288);vector<float> scv(sc.n),pkv(pk.n,0),prv(pr.n,0);for(int i=0;i<4096;i++)scv[i]=float(i);for(int t=0;t<64;t++)pkv[t*1024]=float(t);for(int i=0;i<4;i++)prv[i]=float(i+1);put(sc,scv);put(pk,pkv);put(pr,prv);policy<<<blocks(4288),256>>>(sc.p,pk.p,pr.p,po.p,0.5f,1);launchcheck();auto pp=get(po);for(int i=0;i<4096;i++)require(pp[i]==scv[i]*.5f,"control policy score");for(int f=0;f<8;f++)for(int t=0;t<8;t++)for(int j=0;j<3;j++)require(pp[4096+(f*8+t)*3+j]==scv[(48+f)*64+56+t]*.5f+(56+t)*(j+5),"control promotion layout");
  Buf nx(8),nr(8),nw(4),nb(4),ny(8);put(nx,{1,2,3,4,4,3,2,1});put(nr,{3,2,1,0,0,1,2,3});put(nw,{1,2,3,4});put(nb,{1,2,3,4});norm<<<2,256>>>(nx.p,nr.p,nw.p,nb.p,ny.p,4);launchcheck();auto yn=get(ny);for(int i=0;i<8;i++)require(yn[i]==float(i%4+1),"control residual norm");
  cout<<"PASS native synthetic GEMM, layout, attention, promotion, residual normalization controls\n";
}

int main(int argc,char**argv){try{require(argc==5,"usage native scratch out batch trace(0/1)");fs::path dir=argv[1],out=argv[2];int B=stoi(argv[3]),tr=stoi(argv[4]);require(B==1||B==8||B==32||B==64,"batch");cudaDeviceProp prop;ck(cudaGetDeviceProperties(&prop,0));require(prop.major==8&&prop.minor==9,"SM89 required");control();auto count=fs::file_size(dir/"planes.bin")/(112*64*4);require(count==512&&count%B==0,"input coverage");auto in=readfloats(dir/"planes.bin",count*112*64);fs::create_directories(out);Engine e(B,dir);Buf input(B*112*64);const string names[]={"policy","wdl","mlh"};for(auto& n:names)fs::remove(out/(n+".bin"));if(tr){e.trace=out/"trace";fs::remove_all(e.trace);fs::create_directories(e.trace);}auto upload=[&](int i){ck(cudaMemcpy(input.p,in.data()+i*112*64,input.n*4,cudaMemcpyHostToDevice));};int eval_count=(B>=32?64:count);for(int i=0;i<eval_count;i+=B){if(i>=32)e.trace.clear();upload(i);e.forward(input.p);auto r=e.outputs();auto trace=e.trace;e.trace.clear();e.forward(input.p);auto replay=e.outputs();e.trace=trace;e.frozen=true;for(int j=0;j<3;j++){require(r[j].size()==replay[j].size()&&!memcmp(r[j].data(),replay[j].data(),r[j].size()*4),"nondeterministic replay");for(float x:r[j])require(isfinite(x),"nonfinite output");writefloats(out/(names[j]+".bin"),r[j],true);}}e.trace.clear();upload(0);cudaEvent_t a,b;ck(cudaEventCreate(&a));ck(cudaEventCreate(&b));ofstream timefile(out/"timing.csv");timefile<<"sample,calls,gpu_ms,wall_ms\n";for(int j=0;j<5;j++){auto start=chrono::steady_clock::now();ck(cudaEventRecord(a));for(int i=0;i<4;i++)e.forward(input.p);ck(cudaEventRecord(b));ck(cudaEventSynchronize(b));float ms;ck(cudaEventElapsedTime(&ms,a,b));double wall=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();timefile<<j<<",4,"<<ms<<","<<wall<<"\n";}ck(cudaEventDestroy(a));ck(cudaEventDestroy(b));cout<<"PASS native FP32 batch="<<B<<" positions="<<eval_count<<" deterministic replay\n";return 0;}catch(const exception&e){cerr<<e.what()<<"\n";return 1;}}
