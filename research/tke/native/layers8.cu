// Native FP8 network. Include all CUTLASS headers before inherited using namespace std.
#include <cuda_runtime.h>
#include <cutlass/cutlass.h>
#include <cutlass/gemm/device/gemm.h>
#include <cutlass/gemm/kernel/gemv.h>
#include <cutlass/gemm/device/gemv.h>
#include <cutlass/epilogue/thread/linear_combination.h>
// Reuse the accepted FP32 helper/control code verbatim.
#define main native32_driver_not_used
#include "native32.cu"
#undef main
using E4=cutlass::float_e4m3_t;
using E5=cutlass::float_e5m2_t;
static_assert(sizeof(E5)==1,"native E5 byte storage");
#if ACC_BITS == 16
using Acc=cutlass::half_t;
#elif ACC_BITS == 32
using Acc=float;
#else
#error ACC_BITS must be 16 or 32
#endif
static_assert(sizeof(E4)==1,"native FP8 byte storage");
template<class T> struct Storage{T* p=nullptr;size_t n;explicit Storage(size_t n_):n(n_){ck(cudaMalloc((void**)&p,n*sizeof(T)));}~Storage(){cudaFree(p);}Storage(const Storage&)=delete;};
template<class Out,int TM,int TN,int WM,int WN,int ACCESS> void gemm8(const E4* a,const E4* w,Out* d,int m,int n,int k){
 using G=cutlass::gemm::device::Gemm<E4,cutlass::layout::RowMajor,E4,cutlass::layout::ColumnMajor,Out,cutlass::layout::RowMajor,Acc,cutlass::arch::OpClassTensorOp,cutlass::arch::Sm89,
 cutlass::gemm::GemmShape<TM,TN,64>,cutlass::gemm::GemmShape<WM,WN,64>,cutlass::gemm::GemmShape<16,8,32>,
 cutlass::epilogue::thread::LinearCombination<Out,ACCESS,Acc,float>,cutlass::gemm::threadblock::GemmIdentityThreadblockSwizzle<>,3,16,16,false,cutlass::arch::OpMultiplyAddFastAccum>;
 static_assert(!cutlass::arch::detail::UseStagedAccumulation<typename G::GemmKernel::Mma::Operator>::value,"unexpected staged accumulation");
 typename G::Arguments args({m,n,k},{a,k},{w,k},{d,n},{d,n},{1.f,0.f});G op;ck(op.can_implement(args));require(G::get_workspace_size(args)==0,"FP8 GEMM workspace");ck(op.initialize(args));ck(op.run());
}
template<class Out> void gemv8(const E4* a,const E4* w,Out* d,int m,int n,int k){
 using K=cutlass::gemm::kernel::Gemv<E4,cutlass::layout::RowMajor,E4,Out,float,cutlass::epilogue::thread::LinearCombination<Out,1,float,float>,16,128,8>;
 using G=cutlass::gemm::device::Gemv<K>;typename G::Arguments args(cutlass::MatrixCoord(n,k),m,typename G::EpilogueOutputOp::Params(1.f,0.f),typename K::TensorRefA(const_cast<E4*>(w),k),a,d,d,0,k,n,n);
 G op;ck(op.can_implement(args));require(G::get_workspace_size(args)==0,"FP8 GEMV workspace");ck(op.initialize(args));ck(op.run());
}
template<class Out> void mm8(const E4* a,const E4* w,Out* d,int m,int n,int k){
 // Static shape dispatch. Same kernels and policy for the two accumulator controls.
 // M=1 dedicated GEMV, and measured GAB coefficient-1 crossover through M=8.
 require(m>0&&n%16==0&&k%16==0,"FP8 shape alignment");
 if(m==1||(m<=8&&n==256&&k==2048))gemv8(a,w,d,m,n,k);
 else if(m<=64&&!(n==3072||k==1536))gemm8<Out,32,64,32,32,(std::is_same<Out,float>::value?4:8)>(a,w,d,m,n,k);
 else if(m<=256)gemm8<Out,64,128,32,64,(std::is_same<Out,float>::value?4:16)>(a,w,d,m,n,k);
 else gemm8<Out,128,256,64,64,(std::is_same<Out,float>::value?4:16)>(a,w,d,m,n,k);
}
__global__ void input8(const float* a,E4* x,E4* small,int B){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<B*64*112){int c=i%112,t=(i/112)%64,b=i/(112*64);E4 v(a[(b*112+c)*64+t]);x[i]=v;if(c<12)small[(b*64+t)*12+c]=v;}}
__global__ void combine8(const E4* x,const E4* p,E4* y,int rows){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<rows*624){int c=i%624,r=i/624;y[i]=c<112?x[r*112+c]:p[r*512+c-112];}}
template<class Out> __global__ void bias8(Out* x,const float* b,int count,int n,int mode){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count)x[i]=Out(act(float(x[i])+(b?b[i%n]:0.f),mode));}
// Diagnostic wide output: compute bias and activation before the selected rounding boundary.
template<class Out> __global__ void finish8(const float* x,Out* y,const float* b,int count,int n,int mode,bool round_bias){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count){float v=x[i]+(b?b[i%n]:0.f);if(round_bias&&mode)v=float(Out(v));y[i]=Out(act(v,mode));}}
__global__ void finish_wide(float* x,const float* b,int count,int n,int mode){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count)x[i]=act(x[i]+(b?b[i%n]:0.f),mode);}
__global__ void gate8(E4* x,const float* m,const float* a,int count){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<count)x[i]=E4(float(x[i])*m[i%(64*1024)]+a[i%(64*1024)]);}
template<class In> __global__ void norm8(const In* x,const E4* residual,const float* w,const float* b,E4* y,int n){__shared__ float s[256];__shared__ float mean,inv;int r=blockIdx.x,t=threadIdx.x;float v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;v+=float(x[i])+(residual?float(residual[i]):0.f);}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)mean=s[0]/n;__syncthreads();v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;float z=(float(x[i])+(residual?float(residual[i]):0.f))-mean;v+=z*z;}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)inv=rsqrtf(s[0]/n+0.001f);__syncthreads();for(int c=t;c<n;c+=256){int i=r*n+c;y[i]=E4(((float(x[i])+(residual?float(residual[i]):0.f))-mean)*inv*w[c]+b[c]);}}
// CUDA-core FP32 register arithmetic for QK, softmax and AV. No conversion arrays.
__global__ void attention8(const E4* qkv,const E4* gab,E4* y){int j=threadIdx.x,query=blockIdx.x%64,h=(blockIdx.x/64)%32,b=blockIdx.x/(64*32);const E4* q=qkv+(b*64+query)*3072+h*32;const E4* k=qkv+(b*64+j)*3072+1024+h*32;float z=0;for(int d=0;d<32;d++)z=fmaf(float(q[d]),float(k[d]),z);z=z*0.1767766952966369f+float(gab[((b*32+h)*64+query)*64+j]);__shared__ float s[64],p[64];s[j]=z;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]=fmaxf(s[j],s[j+d]);__syncthreads();}float e=expf(z-s[0]);p[j]=e;__syncthreads();s[j]=e;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]+=s[j+d];__syncthreads();}if(j<32){float v=0;for(int k=0;k<64;k++)v=fmaf(p[k]/s[0],float(qkv[(b*64+k)*3072+2048+h*32+j]),v);y[(b*64+query)*1024+h*32+j]=E4(v);}}
template<class Q,class G,class O> __global__ void attention_component(const Q* qkv,const G* gab,O* y){int j=threadIdx.x,query=blockIdx.x%64,h=(blockIdx.x/64)%32,b=blockIdx.x/(64*32);const Q* q=qkv+(b*64+query)*3072+h*32;const Q* k=qkv+(b*64+j)*3072+1024+h*32;float z=0;for(int d=0;d<32;d++)z=fmaf(float(q[d]),float(k[d]),z);z=z*0.1767766952966369f+float(gab[((b*32+h)*64+query)*64+j]);__shared__ float s[64],p[64];s[j]=z;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]=fmaxf(s[j],s[j+d]);__syncthreads();}float e=expf(z-s[0]);p[j]=e;__syncthreads();s[j]=e;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]+=s[j+d];__syncthreads();}if(j<32){float v=0;for(int k=0;k<64;k++)v=fmaf(p[k]/s[0],float(qkv[(b*64+k)*3072+2048+h*32+j]),v);y[(b*64+query)*1024+h*32+j]=O(v);}}
__global__ void av_projection(const float* a,const E4* w,float* d,int m,int n,int k,bool round_input){
 const int r=blockIdx.y*16+threadIdx.y,c=blockIdx.x*16+threadIdx.x;
 __shared__ float aa[16][16],ww[16][16];float acc=0.f;
 for(int j=0;j<k;j+=16){int ak=j+threadIdx.x,wc=blockIdx.x*16+threadIdx.y;
  aa[threadIdx.y][threadIdx.x]=(r<m&&ak<k)?(round_input?float(E4(a[r*k+ak])):a[r*k+ak]):0.f;
  ww[threadIdx.x][threadIdx.y]=(wc<n&&ak<k)?float(w[wc*k+ak]):0.f;
  __syncthreads();for(int i=0;i<16;i++)acc=fmaf(aa[threadIdx.y][i],ww[i][threadIdx.x],acc);__syncthreads();
 }if(r<m&&c<n)d[r*n+c]=acc;
}

void component_control(){
 const int m=19,n=21,k=37;Buf a(m*k),d(m*n);Storage<E4> w(n*k);vector<float> h(m*k),r(m*n);vector<E4> v(n*k);
 for(int i=0;i<m*k;i++)h[i]=float((i*7+i/k)%9-4)*0.137f;
 for(int i=0;i<n*k;i++)v[i]=E4(float((i*3+i/k)%11-5)*0.125f);
 ck(cudaMemcpy(a.p,h.data(),h.size()*4,cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size(),cudaMemcpyHostToDevice));
 for(bool round:{false,true}){av_projection<<<dim3((n+15)/16,(m+15)/16),dim3(16,16)>>>(a.p,w.p,d.p,m,n,k,round);launchcheck();ck(cudaMemcpy(r.data(),d.p,r.size()*4,cudaMemcpyDeviceToHost));for(int i=0;i<m;i++)for(int j=0;j<n;j++){float ref=0;for(int z=0;z<k;z++)ref=fmaf(round?float(E4(h[i*k+z])):h[i*k+z],float(v[j*k+z]),ref);require(fabsf(r[i*n+j]-ref)<1e-5f,"AV projection synthetic mismatch");}}
 Storage<E4> qe(64*3072),ge(32*4096),oe(64*1024);Buf qf(64*3072),gf(32*4096),of(64*1024);vector<E4> q(qe.n,E4(0.f)),g(ge.n,E4(0.f)),o(oe.n);vector<float> qv(qe.n,0.f),gv(ge.n,0.f),ov(oe.n);
 for(int t=0;t<64;t++)for(int j=0;j<1024;j++){q[t*3072+2048+j]=E4(float(t%4));qv[t*3072+2048+j]=float(t%4);}
 ck(cudaMemcpy(qe.p,q.data(),q.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(ge.p,g.data(),g.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(qf.p,qv.data(),qv.size()*4,cudaMemcpyHostToDevice));ck(cudaMemcpy(gf.p,gv.data(),gv.size()*4,cudaMemcpyHostToDevice));
 attention_component<<<32*64,64>>>(qf.p,ge.p,oe.p);launchcheck();ck(cudaMemcpy(o.data(),oe.p,o.size(),cudaMemcpyDeviceToHost));for(auto z:o)require(float(z)==1.5f,"wide QKV attention control");
 attention_component<<<32*64,64>>>(qe.p,gf.p,oe.p);launchcheck();ck(cudaMemcpy(o.data(),oe.p,o.size(),cudaMemcpyDeviceToHost));for(auto z:o)require(float(z)==1.5f,"wide GAB attention control");
 attention_component<<<32*64,64>>>(qe.p,ge.p,of.p);launchcheck();ck(cudaMemcpy(ov.data(),of.p,ov.size()*4,cudaMemcpyDeviceToHost));for(auto z:ov)require(z==1.5f,"wide AV attention control");cout<<"PASS native attention component controls\n";
}

__global__ void policy8(const float* scores,const E4* k,const E4* promo,float* y,float scale,int B){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i>=B*4288)return;int b=i/4288,c=i%4288;if(c<4096){y[i]=scores[b*4096+c]*scale;return;}int t=(c-4096)/3,from=t/8,to=t%8,p=(c-4096)%3;float a=0,off=0;const E4* v=k+(b*64+56+to)*1024;for(int d=0;d<1024;d++){a=fmaf(float(v[d]),float(promo[d*4+p]),a);off=fmaf(float(v[d]),float(promo[d*4+3]),off);}y[i]=scores[b*4096+(48+from)*64+56+to]*scale+(a+off);}
// Unaligned tiny final heads: keep public logits FP32, use native FP8 loads and FP32 reduction.
__global__ void tiny8(const E4* x,const E4* w,const float* bias,float* y,int B,int n,int mode){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<B*n){int b=i/n,c=i%n;float v=0;for(int j=0;j<128;j++)v=fmaf(float(x[b*128+j]),float(w[c*128+j]),v);y[i]=act(v+bias[c],mode);}}
__global__ void final_mixed_mm(const E4* a,const float* w,float* d,int m,int n,int k){
 const int r=blockIdx.y*16+threadIdx.y,c=blockIdx.x*16+threadIdx.x;
 __shared__ float aa[16][16],ww[16][16];float acc=0.f;
 for(int j=0;j<k;j+=16){int ak=j+threadIdx.x,wc=blockIdx.x*16+threadIdx.y;
  aa[threadIdx.y][threadIdx.x]=(r<m&&ak<k)?float(a[r*k+ak]):0.f;
  ww[threadIdx.x][threadIdx.y]=(wc<n&&ak<k)?w[wc*k+ak]:0.f;
  __syncthreads();for(int i=0;i<16;i++)acc=fmaf(aa[threadIdx.y][i],ww[i][threadIdx.x],acc);__syncthreads();
 }if(r<m&&c<n)d[r*n+c]=acc;
}
void final_mixed_control(){
 const int m=19,n=21,k=37;Storage<E4> a(m*k);Buf w(n*k),d(m*n);vector<E4> h(m*k);vector<float> v(n*k),r(m*n);
 for(int i=0;i<m*k;i++)h[i]=E4(float((i*7+i/k)%9-4)*0.25f);
 for(int i=0;i<n*k;i++)v[i]=float((i*3+i/k)%11-5)*0.125f;
 ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size()*4,cudaMemcpyHostToDevice));
 final_mixed_mm<<<dim3((n+15)/16,(m+15)/16),dim3(16,16)>>>(a.p,w.p,d.p,m,n,k);launchcheck();ck(cudaMemcpy(r.data(),d.p,r.size()*4,cudaMemcpyDeviceToHost));
 for(int i=0;i<m;i++)for(int j=0;j<n;j++){float ref=0;for(int z=0;z<k;z++)ref+=float(h[i*k+z])*v[j*k+z];require(r[i*n+j]==ref,"head mixed input GEMM control");}
 cout<<"PASS native final mixed-input GEMM control\n";
}


template<class R,class O> __global__ void final_norm(const float* x,const R* residual,const float* w,const float* b,O* y,int n,float* pre){__shared__ float s[256];__shared__ float mean,inv;int r=blockIdx.x,t=threadIdx.x;float v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;v+=x[i]+(residual?float(residual[i]):0.f);}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)mean=s[0]/n;__syncthreads();v=0.f;for(int c=t;c<n;c+=256){int i=r*n+c;float z=(x[i]+(residual?float(residual[i]):0.f))-mean;v+=z*z;}s[t]=v;__syncthreads();for(int d=128;d;d>>=1){if(t<d)s[t]+=s[t+d];__syncthreads();}if(!t)inv=rsqrtf(s[0]/n+0.001f);__syncthreads();for(int c=t;c<n;c+=256){int i=r*n+c;float v=((x[i]+(residual?float(residual[i]):0.f))-mean)*inv*w[c]+b[c];y[i]=O(v);if(pre)pre[i]=v;}}

struct Final32{
 int B;float scale;map<string,unique_ptr<Buf>> weights,bufs;fs::path trace; bool frozen=false;
 Final32(int b,const fs::path& dir):B(b){ifstream f(dir/"weights.txt");string name;size_t n;require(bool(f>>scale),"missing policy scale");while(f>>name>>n){if(name.rfind("transformer.layers.14.",0)!=0&&name!="gab_shared_weight")continue;require(n>0&&n<100000000&&!weights.count(name),"bad weight record");auto x=readfloats(dir/(name+".bin"),n);auto p=make_unique<Buf>(n);ck(cudaMemcpy(p->p,x.data(),n*4,cudaMemcpyHostToDevice));weights.emplace(name,move(p));}require(f.eof(),"bad weights manifest");}
 float* w(const string& k,size_t n){auto& p=weights.at(k);require(p->n==n,"weight shape "+k);return p->p;}
 float* buf(const string& k,size_t n){auto i=bufs.find(k);if(i==bufs.end()){require(!frozen,"unexpected allocation "+k);i=bufs.emplace(k,make_unique<Buf>(n)).first;}require(i->second->n==n,"buffer shape "+k);return i->second->p;}
 vector<float> host(const float* p,size_t n){vector<float> v(n);ck(cudaMemcpy(v.data(),p,n*4,cudaMemcpyDeviceToHost));return v;}
 void tap(string k,float* p,size_t n){if(!trace.empty())writefloats(trace/(k+".bin"),host(p,n),true);}
 float* lin(const string& name,const float* a,const string& dst,int m,int n,int k,int mode=0,bool bias=true){float* d=buf(dst,size_t(m)*n);mm(a,w(name+".weight",size_t(n)*k),d,m,n,k);if(bias||mode){bias_act<<<blocks(m*n),256>>>(d,bias?w(name+".bias",n):nullptr,m*n,n,mode);launchcheck();}return d;}
 float* ln(string name,const float* a,const float* residual,string dst,int rows,int n){float* d=buf(dst,size_t(rows)*n);norm<<<rows,256>>>(a,residual,w(name+".weight",n),w(name+".bias",n),d,n);launchcheck();return d;}
 template<class In> void first_mm(const In* a,const float* weight,float* d,int m,int n,int k){
 if constexpr(std::is_same<In,float>::value)mm(a,weight,d,m,n,k);
 else {static_assert(std::is_same<In,E4>::value,"final block input type");final_mixed_mm<<<dim3((n+15)/16,(m+15)/16),dim3(16,16)>>>(a,weight,d,m,n,k);launchcheck();}}
 template<class In,class Out> void forward(const In* x,Out* dest){int T=B*64;
 {int l=14;string p="transformer.layers."+to_string(l)+".",a=p+"self_attn.",t="L"+string(l<10?"0":"")+to_string(l)+".";auto c=buf("comp",T*32);first_mm(x,w(a+"sm1.weight",32*1024),c,T,32,1024);auto c1=lin(a+"sm2",c,"c1",B,256,2048,2);auto n1=ln(a+"ln1",c1,nullptr,"c1n",B,256);auto c2=buf("c2",B*8192);mm(n1,w(a+"sm3.weight",8192*256),c2,B,8192,256);tap(t+"raw_gab2",c2,B*8192);bias_act<<<blocks(B*8192),256>>>(c2,w(a+"sm3.bias",8192),B*8192,8192,2);launchcheck();auto n2=ln(a+"ln2",c2,nullptr,"c2n",B,8192);tap(t+"gab_coeff",n2,B*8192);auto gab=buf("gab",B*32*4096);mm(n2,w("gab_shared_weight",4096*256),gab,B*32,4096,256);auto qkv=buf("qkv",T*3072);first_mm(x,w(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);bias_act<<<blocks(T*3072),256>>>(qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();auto av=buf("av",T*1024);attention<<<B*32*64,64>>>(qkv,gab,av);launchcheck();auto o=lin(a+"mha.out_proj",av,"attn_out",T,1024,1024);tap(t+"attention",o,T*1024);auto h=buf("postattn",T*1024);if constexpr(std::is_same<In,float>::value)norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),h,1024);else final_norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),h,1024,nullptr);launchcheck();auto u=lin(p+"linear1",h,"up",T,1536,1024,1);auto d=buf("down",T*1024);mm(u,w(p+"linear2.weight",1024*1536),d,T,1024,1536);tap(t+"raw_ffn_down",d,T*1024);bias_act<<<blocks(T*1024),256>>>(d,w(p+"linear2.bias",1024),T*1024,1024,0);launchcheck();
 // Direct output rounding; optional pre-round diagnostic buffer allocated only for trace.
 if constexpr(std::is_same<Out,E4>::value){float* pre=trace.empty()?nullptr:buf("diagnostic-pre",T*1024);final_norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"pre_round",pre,T*1024);}
 else{static_assert(std::is_same<Out,float>::value,"final block output type");norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024);launchcheck();}}}
 template<class In,class Out> void attn_only(const In* x,Out* dest){int T=B*64;
 int l=14;string p="transformer.layers."+to_string(l)+".",a=p+"self_attn.",t="L"+string(l<10?"0":"")+to_string(l)+".";auto c=buf("comp",T*32);first_mm(x,w(a+"sm1.weight",32*1024),c,T,32,1024);auto c1=lin(a+"sm2",c,"c1",B,256,2048,2);auto n1=ln(a+"ln1",c1,nullptr,"c1n",B,256);auto c2=buf("c2",B*8192);mm(n1,w(a+"sm3.weight",8192*256),c2,B,8192,256);tap(t+"raw_gab2",c2,B*8192);bias_act<<<blocks(B*8192),256>>>(c2,w(a+"sm3.bias",8192),B*8192,8192,2);launchcheck();auto n2=ln(a+"ln2",c2,nullptr,"c2n",B,8192);tap(t+"gab_coeff",n2,B*8192);auto gab=buf("gab",B*32*4096);mm(n2,w("gab_shared_weight",4096*256),gab,B*32,4096,256);auto qkv=buf("qkv",T*3072);first_mm(x,w(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);bias_act<<<blocks(T*3072),256>>>(qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();auto av=buf("av",T*1024);attention<<<B*32*64,64>>>(qkv,gab,av);launchcheck();auto o=lin(a+"mha.out_proj",av,"attn_out",T,1024,1024);tap(t+"attention",o,T*1024);float* pre=trace.empty()?nullptr:buf("diagnostic-attn-pre",T*1024);
 final_norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"attn_pre_round",pre,T*1024);
 }
 template<class In,class Out> void ffn_only(const In* h,Out* dest){int T=B*64;string p="transformer.layers.14.",t="L14.";
auto u=buf("up",T*1536);first_mm(h,w(p+"linear1.weight",1536*1024),u,T,1536,1024);bias_act<<<blocks(T*1536),256>>>(u,w(p+"linear1.bias",1536),T*1536,1536,1);launchcheck();auto d=buf("down",T*1024);mm(u,w(p+"linear2.weight",1024*1536),d,T,1024,1536);tap(t+"raw_ffn_down",d,T*1024);bias_act<<<blocks(T*1024),256>>>(d,w(p+"linear2.bias",1024),T*1024,1024,0);launchcheck();
 float* pre=trace.empty()?nullptr:buf("diagnostic-ffn-pre",T*1024);final_norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"pre_round",pre,T*1024);
 }
 float* gab_only(const E4* x){int T=B*64;string a="transformer.layers.14.self_attn.",t="L14.";auto c=buf("comp",T*32);first_mm(x,w(a+"sm1.weight",32*1024),c,T,32,1024);auto c1=lin(a+"sm2",c,"c1",B,256,2048,2);auto n1=ln(a+"ln1",c1,nullptr,"c1n",B,256);auto c2=buf("c2",B*8192);mm(n1,w(a+"sm3.weight",8192*256),c2,B,8192,256);tap(t+"raw_gab2",c2,B*8192);bias_act<<<blocks(B*8192),256>>>(c2,w(a+"sm3.bias",8192),B*8192,8192,2);launchcheck();auto n2=ln(a+"ln2",c2,nullptr,"c2n",B,8192);tap(t+"gab_coeff",n2,B*8192);auto gab=buf("gab",B*32*4096);mm(n2,w("gab_shared_weight",4096*256),gab,B*32,4096,256);return gab;}
 float* qkv_only(const E4* x){int T=B*64;string a="transformer.layers.14.self_attn.";auto q=buf("qkv",T*3072);first_mm(x,w(a+"mha.in_proj_weight",3072*1024),q,T,3072,1024);bias_act<<<blocks(T*3072),256>>>(q,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();return q;}
};

using Half=cutlass::half_t;
static_assert(sizeof(Half)==2,"FP16 storage");
// One post-GEMM epilogue kernel, not a separate operand conversion pass.
template<class Q,class V> __global__ void finish_qkv_half(const float* f,const float* bias,Q* qk,V* values,int T){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<T*3072){int c=i%3072,r=i/3072;float z=act(f[i]+bias[c],0);if(c<2048)qk[r*2048+c]=Q(z);else values[r*1024+c-2048]=V(z);}}
template<class Q,class V> __global__ void attention_half(const Q* qk,const V* values,const E4* gab,E4* y){int j=threadIdx.x,query=blockIdx.x%64,h=(blockIdx.x/64)%32,b=blockIdx.x/(64*32);const Q* q=qk+(b*64+query)*2048+h*32;const Q* k=qk+(b*64+j)*2048+1024+h*32;float z=0;for(int d=0;d<32;d++)z=fmaf(float(q[d]),float(k[d]),z);z=z*0.1767766952966369f+float(gab[((b*32+h)*64+query)*64+j]);__shared__ float s[64],p[64];s[j]=z;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]=fmaxf(s[j],s[j+d]);__syncthreads();}float e=expf(z-s[0]);p[j]=e;__syncthreads();s[j]=e;__syncthreads();for(int d=32;d;d>>=1){if(j<d)s[j]+=s[j+d];__syncthreads();}if(j<32){float v=0;for(int k=0;k<64;k++)v=fmaf(p[k]/s[0],float(values[(b*64+k)*1024+h*32+j]),v);y[(b*64+query)*1024+h*32+j]=E4(v);}}
// Native controls exercise all three typed storage/attention paths with distinct
// Q/K/V channel values, non-exact rounding and uniform attention across tokens.
template<class Q,class V> void half_control_one(){constexpr int T=64;Buf f(T*3072),bias(3072);Storage<Q> qk(T*2048);Storage<V> values(T*1024);Storage<E4> gab(32*4096),av(T*1024);
 vector<float> raw(T*3072),b(3072);for(int c=0;c<3072;c++)b[c]=c<1024?0.03f:c<2048?-0.02f:0.04f;
 for(int i=0;i<T*3072;i++){int c=i%3072;raw[i]=c<1024?0.1f+float(c%7)*0.02f:c<2048?-0.3f+float(c%5)*0.03f:1.0f+float(c%5)*0.25f;}
 ck(cudaMemcpy(f.p,raw.data(),raw.size()*4,cudaMemcpyHostToDevice));ck(cudaMemcpy(bias.p,b.data(),b.size()*4,cudaMemcpyHostToDevice));ck(cudaMemset(gab.p,0,gab.n));
 finish_qkv_half<<<blocks(T*3072),256>>>(f.p,bias.p,qk.p,values.p,T);launchcheck();attention_half<<<32*64,64>>>(qk.p,values.p,gab.p,av.p);launchcheck();
 vector<Q> q(qk.n);vector<V> v(values.n);vector<E4> a(av.n);ck(cudaMemcpy(q.data(),qk.p,q.size()*sizeof(Q),cudaMemcpyDeviceToHost));ck(cudaMemcpy(v.data(),values.p,v.size()*sizeof(V),cudaMemcpyDeviceToHost));ck(cudaMemcpy(a.data(),av.p,a.size(),cudaMemcpyDeviceToHost));
 for(int r=0;r<T;r++){for(int c=0;c<2048;c++)require(float(q[r*2048+c])==float(Q(raw[r*3072+c]+b[c])),"QK typed storage control");for(int c=0;c<1024;c++){float ref=float(V(raw[r*3072+2048+c]+b[2048+c]));require(float(v[r*1024+c])==ref,"V typed storage control");require(float(a[r*1024+c])==float(E4(ref)),"typed uniform attention control");}}}
void half_control(){half_control_one<Half,Half>();half_control_one<Half,E4>();half_control_one<E4,Half>();cout<<"PASS native QKV half storage and attention controls\n";}

struct Engine8{
 map<string,unique_ptr<Storage<Half>>> hbuf;
 unique_ptr<Final32> final32; bool split_attn=false,split_ffn=false; string component="all"; bool detail=false; unsigned seen_half=0; unsigned layer_mask=0;
 int B;float scale;bool gab5=true,ffn5=true;bool delay_bias=false,delay_act=false,delay_norm=false;map<string,unique_ptr<Storage<E5>>> e5buf;map<string,unique_ptr<Storage<E4>>> qw,qbuf;map<string,unique_ptr<Buf>> fw,fbuf;fs::path trace;bool frozen=false;
 Engine8(int b,const fs::path& dir):B(b){ifstream f(dir/"weights-e4.txt");string name;size_t n;require(bool(f>>scale),"missing FP8 scale");while(f>>name>>n){require(n>0&&n<100000000&&!qw.count(name),"bad FP8 weight record");auto file=dir/(name+".e4.bin");require(fs::file_size(file)==n,"FP8 weight size");vector<E4> h(n);ifstream in(file,ios::binary);in.read((char*)h.data(),n);require(bool(in),"FP8 weight read");auto p=make_unique<Storage<E4>>(n);ck(cudaMemcpy(p->p,h.data(),n,cudaMemcpyHostToDevice));qw.emplace(name,move(p));}require(f.eof(),"bad FP8 manifest");ifstream g(dir/"weights.txt");float oldscale;require(bool(g>>oldscale)&&oldscale==scale,"policy scale mismatch");while(g>>name>>n){if(qw.count(name))continue;auto h=readfloats(dir/(name+".bin"),n);auto p=make_unique<Buf>(n);ck(cudaMemcpy(p->p,h.data(),n*4,cudaMemcpyHostToDevice));require(fw.emplace(name,move(p)).second,"duplicate FP32 parameter");}require(g.eof(),"bad parameter manifest");}
 E4* w8(const string& k,size_t n){auto& p=qw.at(k);require(p->n==n,"FP8 weight shape "+k);return p->p;}
 float* w(const string& k,size_t n){auto& p=fw.at(k);require(p->n==n,"FP32 parameter shape "+k);return p->p;}
 E4* buf(const string& k,size_t n){auto i=qbuf.find(k);if(i==qbuf.end()){require(!frozen,"unexpected FP8 allocation "+k);i=qbuf.emplace(k,make_unique<Storage<E4>>(n)).first;}require(i->second->n==n,"FP8 buffer shape "+k);return i->second->p;}
 float* fb(const string& k,size_t n){auto i=fbuf.find(k);if(i==fbuf.end()){require(!frozen,"unexpected FP32 allocation "+k);i=fbuf.emplace(k,make_unique<Buf>(n)).first;}require(i->second->n==n,"FP32 buffer shape "+k);return i->second->p;}
 vector<float> host(const float* p,size_t n){vector<float> v(n);ck(cudaMemcpy(v.data(),p,n*4,cudaMemcpyDeviceToHost));return v;}
 template<class In> void tap(string k,const In* p,size_t n){if(!trace.empty()){vector<In> h(n);ck(cudaMemcpy(h.data(),p,n*sizeof(In),cudaMemcpyDeviceToHost));vector<float> v(n);for(size_t i=0;i<n;i++){v[i]=float(h[i]);require(isfinite(v[i]),"nonfinite sampled FP8 trace "+k);}writefloats(trace/(k+".bin"),v,true);}}
 E4* lin(const string& name,const E4* a,const string& dst,int m,int n,int k,int mode=0,bool bias=true,string raw=""){E4* d=buf(dst,size_t(m)*n);if((delay_bias||delay_act)&&(bias||mode)){auto f=fb("wide-"+dst,size_t(m)*n);mm8(a,w8(name+".weight",size_t(n)*k),f,m,n,k);if(!raw.empty())tap(raw,f,size_t(m)*n);finish8<<<blocks(m*n),256>>>(f,d,bias?w(name+".bias",n):nullptr,m*n,n,mode,delay_bias&&!delay_act);launchcheck();return d;}mm8(a,w8(name+".weight",size_t(n)*k),d,m,n,k);if(!raw.empty())tap(raw,d,size_t(m)*n);if(bias||mode){bias8<<<blocks(m*n),256>>>(d,bias?w(name+".bias",n):nullptr,m*n,n,mode);launchcheck();}return d;}
 template<class In> E4* ln(string name,const In* a,const E4* residual,string dst,int rows,int n){E4* d=buf(dst,size_t(rows)*n);norm8<<<rows,256>>>(a,residual,w(name+".weight",n),w(name+".bias",n),d,n);launchcheck();return d;}
 E5* buf5(const string& k,size_t n){auto i=e5buf.find(k);if(i==e5buf.end()){require(!frozen,"unexpected E5 allocation "+k);i=e5buf.emplace(k,make_unique<Storage<E5>>(n)).first;}require(i->second->n==n,"E5 buffer shape "+k);return i->second->p;}
 E5* lin5(const string& name,const E4* a,const string& dst,int m,int n,int k,int mode,string raw){E5* d=buf5(dst,size_t(m)*n);if(delay_bias||delay_act){auto f=fb("wide-"+dst,size_t(m)*n);mm8(a,w8(name+".weight",size_t(n)*k),f,m,n,k);tap(raw,f,size_t(m)*n);finish8<<<blocks(m*n),256>>>(f,d,w(name+".bias",n),m*n,n,mode,delay_bias&&!delay_act);launchcheck();return d;}mm8(a,w8(name+".weight",size_t(n)*k),d,m,n,k);tap(raw,d,size_t(m)*n);bias8<<<blocks(m*n),256>>>(d,w(name+".bias",n),m*n,n,mode);launchcheck();return d;}
 E4* lin_norm(const string& name,const E4* a,const string& dst,int m,int n,int k,int mode,const string& norm,const E4* residual,const string& ndst,bool use5=false,const string& raw="",const string& post=""){
  if(delay_norm){auto f=fb("wide-"+dst,size_t(m)*n);mm8(a,w8(name+".weight",size_t(n)*k),f,m,n,k);if(!raw.empty())tap(raw,f,size_t(m)*n);finish_wide<<<blocks(m*n),256>>>(f,w(name+".bias",n),m*n,n,mode);launchcheck();if(!post.empty())tap(post,f,size_t(m)*n);return ln(norm,f,residual,ndst,m,n);}
  if(use5){auto d=lin5(name,a,dst+"-5",m,n,k,mode,raw);if(!post.empty())tap(post,d,size_t(m)*n);return ln(norm,d,residual,ndst,m,n);}
  auto d=lin(name,a,dst,m,n,k,mode,true,raw);if(!post.empty())tap(post,d,size_t(m)*n);return ln(norm,d,residual,ndst,m,n);
 }
 template<class S> S* splitbuf(const string& k,size_t n){if constexpr(std::is_same<S,E4>::value)return buf(k,n);else{static_assert(std::is_same<S,Half>::value,"split type");auto i=hbuf.find(k);if(i==hbuf.end()){require(!frozen,"unexpected FP16 allocation "+k);i=hbuf.emplace(k,make_unique<Storage<Half>>(n)).first;}require(i->second->n==n,"FP16 buffer shape "+k);return i->second->p;}}
 template<class Q,class V> E4* half_qkv(const E4* x,const E4* gab,const string& a,const string& t,int T){
  auto f=fb("wide-qkv",T*3072);auto qk=splitbuf<Q>("split-qk",T*2048);auto values=splitbuf<V>("split-v",T*1024);auto av=buf("av",T*1024);
  mm8(x,w8(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);if(detail)tap(t+"h2_raw_qkv",f,T*3072);finish_qkv_half<<<blocks(T*3072),256>>>(f,w(a+"mha.in_proj_bias",3072),qk,values,T);launchcheck();
  // Trace the actual stored representations, decoded on the host only; no GPU trace conversion.
  if(!trace.empty()&&(detail||t=="L14.")){vector<Q> q(T*2048);vector<V> v(T*1024);vector<float> joined(T*3072);ck(cudaMemcpy(q.data(),qk,q.size()*sizeof(Q),cudaMemcpyDeviceToHost));ck(cudaMemcpy(v.data(),values,v.size()*sizeof(V),cudaMemcpyDeviceToHost));for(int r=0;r<T;r++){for(int c=0;c<2048;c++)joined[r*3072+c]=float(q[r*2048+c]);for(int c=0;c<1024;c++)joined[r*3072+2048+c]=float(v[r*1024+c]);}for(float z:joined)require(isfinite(z),"nonfinite typed QKV trace");if(t=="L14."){writefloats(trace/(t+"qkv_component.bin"),joined,true);tap(t+"gab_component",gab,B*32*4096);}if(detail){writefloats(trace/(t+"h2_qkv.bin"),joined,true);tap(t+"h2_gab",gab,B*32*4096);}}
  attention_half<<<B*32*64,64>>>(qk,values,gab,av);launchcheck();if(detail)tap(t+"h2_av",av,T*1024);return av;
 }
 size_t scratch_bytes()const{size_t n=0;for(auto& x:qbuf)n+=x.second->n;for(auto& x:e5buf)n+=x.second->n;for(auto& x:fbuf)n+=x.second->n*4;for(auto& x:hbuf)n+=x.second->n*sizeof(Half);return n;}
 size_t split_bytes()const{size_t n=0;for(auto& x:qbuf)if(x.first.rfind("split-",0)==0)n+=x.second->n;for(auto& x:hbuf)n+=x.second->n*sizeof(Half);return n;}
 void forward(const float* input){seen_half=0;int T=B*64;auto x0=buf("planes",T*112),s=buf("smallplanes",T*12);input8<<<blocks(T*112),256>>>(input,x0,s,B);launchcheck();auto pp=lin("embedding.preproc",s,"pre",B,32768,768);auto cat=buf("cat",T*624);combine8<<<blocks(T*624),256>>>(x0,pp,cat,T);launchcheck();auto eg=lin_norm("embedding.proj",cat,"proj",T,1024,624,1,"embedding.norm",nullptr,"eg");gate8<<<blocks(T*1024),256>>>(eg,w("embedding.mul_gate",65536),w("embedding.add_gate",65536),T*1024);launchcheck();auto eu=lin("embedding.linear1",eg,"up",T,1536,1024,1);auto x=lin_norm("embedding.linear2",eu,"down",T,1024,1536,0,"embedding.norm2",eg,"x");tap("embedding",x,T*1024);
 for(int l=0;l<15;l++){if(l==14&&final32&&!split_attn&&!split_ffn&&component=="final"){final32->frozen=frozen;final32->trace=trace;auto dest=buf("final-output",T*1024);final32->forward(x,dest);x=dest;tap("L14.block",x,T*1024);continue;}string p="transformer.layers."+to_string(l)+".",a=p+"self_attn.",t="L"+string(l<10?"0":"")+to_string(l)+".";E4* h=nullptr;if(l==14&&split_attn){final32->frozen=frozen;final32->trace=trace;h=buf("postattn",T*1024);final32->attn_only(x,h);}else{bool gwide=l==14&&component=="gab",qwide=l==14&&(component=="qkv"||component=="qkvwide"),qround=l==14&&component=="qkvround",awide=l==14&&(component=="av"||component=="avround"),owide=l==14&&component=="o";E4* gab=nullptr;float* gf=nullptr;if(gwide){final32->frozen=frozen;final32->trace=trace;gf=final32->gab_only(x);}else{auto c=lin(a+"sm1",x,"comp",T,32,1024,0,false);auto n1=lin_norm(a+"sm2",c,"c1",B,256,2048,2,a+"ln1",nullptr,"c1n");auto n2=lin_norm(a+"sm3",n1,"c2",B,8192,256,2,a+"ln2",nullptr,"c2n",gab5,t+"raw_gab2");tap(t+"gab_coeff",n2,B*8192);gab=buf("gab",B*32*4096);mm8(n2,w8("gab_shared_weight",4096*256),gab,B*32,4096,256);}E4* av=nullptr;float* af=nullptr;bool halfmode=(layer_mask&(1u<<l))!=0;if(halfmode){seen_half|=1u<<l;if(component=="qkvhalf"||component=="qkvall")av=half_qkv<Half,Half>(x,gab,a,t,T);else if(component!="vhalf")av=half_qkv<Half,E4>(x,gab,a,t,T);else av=half_qkv<E4,Half>(x,gab,a,t,T);}else{E4* qkv=nullptr;float* qf=nullptr;if(qwide||qround){if(component=="qkvwide"){qf=fb("wide-qkv",T*3072);mm8(x,w8(a+"mha.in_proj_weight",3072*1024),qf,T,3072,1024);finish_wide<<<blocks(T*3072),256>>>(qf,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();}else{final32->frozen=frozen;final32->trace=trace;if(qround){qkv=buf("qkv",T*3072);auto f=fb("wide-qkv",T*3072);final32->first_mm(x,final32->w(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);finish8<<<blocks(T*3072),256>>>(f,qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0,false);launchcheck();}else qf=final32->qkv_only(x);}if(qwide)tap(t+"qkv_pre_round",qf,T*3072);}else{qkv=buf("qkv",T*3072);if(delay_bias||delay_act){auto f=fb("wide-qkv",T*3072);mm8(x,w8(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);finish8<<<blocks(T*3072),256>>>(f,qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0,false);launchcheck();}else{mm8(x,w8(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);bias8<<<blocks(T*3072),256>>>(qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();} }if(l==14){if(qwide)tap(t+"qkv_component",qf,T*3072);else tap(t+"qkv_component",qkv,T*3072);if(gwide)tap(t+"gab_component",gf,B*32*4096);else tap(t+"gab_component",gab,B*32*4096);}
 if(awide){af=fb("component-av",T*1024);attention_component<<<B*32*64,64>>>(qkv,gab,af);}else{av=buf("av",T*1024);if(qwide)attention_component<<<B*32*64,64>>>(qf,gab,av);else if(gwide)attention_component<<<B*32*64,64>>>(qkv,gf,av);else attention8<<<B*32*64,64>>>(qkv,gab,av);}launchcheck();}
 if(l==14){if(awide)tap(t+"av_component",af,T*1024);else tap(t+"av_component",av,T*1024);}
 if(awide||owide){auto o=fb("component-o",T*1024);if(awide){av_projection<<<dim3(64,(T+15)/16),dim3(16,16)>>>(af,w8(a+"mha.out_proj.weight",1024*1024),o,T,1024,1024,component=="avround");launchcheck();}else{final32->first_mm(av,final32->w(a+"mha.out_proj.weight",1024*1024),o,T,1024,1024);}finish_wide<<<blocks(T*1024),256>>>(o,w(a+"mha.out_proj.bias",1024),T*1024,1024,0);launchcheck();tap(t+"attention",o,T*1024);h=ln(p+"norm1",o,x,"postattn",T,1024);}else h=lin_norm(a+"mha.out_proj",av,"attn_out",T,1024,1024,0,p+"norm1",x,"postattn",false,"",t+"attention");}if(l==14){tap(t+"postattn",h,T*1024);if(split_ffn){final32->frozen=frozen;final32->trace=trace;auto dest=buf("final-output",T*1024);final32->ffn_only(h,dest);x=dest;tap(t+"block",x,T*1024);continue;}}auto u=lin(p+"linear1",h,"up",T,1536,1024,1);x=lin_norm(p+"linear2",u,"down",T,1024,1536,0,p+"norm2",h,"x",ffn5&&l>=9&&l<=11,t+"raw_ffn_down");tap(t+"block",x,T*1024);}
 auto ph=lin("policy_dense",x,"ph",T,1024,1024,1),q=lin("policy_q",ph,"pq",T,1024,1024),k=lin("policy_k",ph,"pk",T,1024,1024);auto scores=fb("scores",B*4096);for(int b=0;b<B;b++)gemm8<float,64,128,32,64,4>(q+b*65536,k+b*65536,scores+b*4096,64,64,1024);auto po=fb("policy",B*4288);policy8<<<blocks(B*4288),256>>>(scores,k,w8("policy_promo",4096),po,scale,B);launchcheck();auto ve=lin("value_embed",x,"ve",T,128,1024,1);auto vd=lin("value_dense1",ve,"vd",B,128,8192,1);tiny8<<<blocks(B*3),256>>>(vd,w8("value_dense2.weight",384),w("value_dense2.bias",3),fb("wdl",B*3),B,3,0);launchcheck();auto me=lin("mlh_embed",x,"me",T,32,1024,1);auto md=lin("mlh_dense1",me,"md",B,128,2048,1);tiny8<<<blocks(B),256>>>(md,w8("mlh_dense2.weight",128),w("mlh_dense2.bias",1),fb("mlh",B),B,1,3);launchcheck();}
 vector<vector<float>> outputs(){return {host(fb("policy",B*4288),B*4288),host(fb("wdl",B*3),B*3),host(fb("mlh",B),B)};}
};
void control8(){
 // Exact, nonuniform signed integer operands with known FP8 output; exercise all tile branches.
 for(int m:{1,8,64,128,512}){int n=64,k=(m==64?624:64);Storage<E4> a(m*k),w(n*k),d(m*n);vector<E4> h(m*k),v(n*k),out(m*n);for(int i=0;i<m*k;i++)h[i]=E4(float((i+i/k)%3-1));for(int i=0;i<n*k;i++)v[i]=E4(float((i+2*(i/k))%5-2));ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size(),cudaMemcpyHostToDevice));mm8(a.p,w.p,d.p,m,n,k);ck(cudaMemcpy(out.data(),d.p,out.size(),cudaMemcpyDeviceToHost));for(int i=0;i<m;i++)for(int j=0;j<n;j++){float ref=0;for(int z=0;z<k;z++)ref+=float(h[i*k+z])*float(v[j*k+z]);require(float(out[i*n+j])==float(E4(ref)),"FP8 native GEMM/GEMV synthetic orientation");}}
 // Separate FP32 output GEMM used by policy score assembly.
 {int m=64,n=64,k=1024;Storage<E4> a(m*k),w(n*k);Storage<float> d(m*n);vector<E4> h(m*k,E4(0.5f)),v(n*k,E4(0.25f));vector<float> r(m*n);ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size(),cudaMemcpyHostToDevice));gemm8<float,64,128,32,64,4>(a.p,w.p,d.p,m,n,k);ck(cudaMemcpy(r.data(),d.p,r.size()*4,cudaMemcpyDeviceToHost));for(float x:r)require(x==128.f,"FP32-output FP8 GEMM control");}
 // FP8 attention/layout, including nontrivial deterministic AV averaging.
 Storage<E4> q(64*3072),g(32*4096),o(64*1024);vector<E4> h(q.n,E4(0.f)),gg(g.n,E4(0.f)),r(o.n);for(int t=0;t<64;t++)for(int j=0;j<1024;j++)h[t*3072+2048+j]=E4(float(t%4));ck(cudaMemcpy(q.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(g.p,gg.data(),gg.size(),cudaMemcpyHostToDevice));attention8<<<32*64,64>>>(q.p,g.p,o.p);launchcheck();ck(cudaMemcpy(r.data(),o.p,r.size(),cudaMemcpyDeviceToHost));for(auto x:r)require(float(x)==1.5f,"FP8 uniform attention control");
 for(int m:{1,8,64,128,512}){int n=64,k=256;Storage<E4> a(m*k),w(n*k);Storage<E5> d(m*n);vector<E4> h(m*k,E4(8.f)),v(n*k,E4(1.f));vector<E5> r(m*n);ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size(),cudaMemcpyHostToDevice));mm8(a.p,w.p,d.p,m,n,k);ck(cudaMemcpy(r.data(),d.p,r.size(),cudaMemcpyDeviceToHost));for(auto z:r)require(float(z)==2048.f,"mixed output range control");}
 {Storage<E5> a(256);Storage<E4> d(256),r(256);Buf w(256),b(256);vector<E5> h(256);vector<E4> res(256,E4(0.f)),out(256);vector<float> one(256,1.f),zero(256,0.f);for(int j=0;j<256;j++)h[j]=E5(j%2?2048.f:1024.f);ck(cudaMemcpy(a.p,h.data(),256,cudaMemcpyHostToDevice));ck(cudaMemcpy(r.p,res.data(),256,cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,one.data(),1024,cudaMemcpyHostToDevice));ck(cudaMemcpy(b.p,zero.data(),1024,cudaMemcpyHostToDevice));bias8<<<1,256>>>(a.p,b.p,256,256,0);launchcheck();norm8<<<1,256>>>(a.p,r.p,w.p,b.p,d.p,256);launchcheck();ck(cudaMemcpy(out.data(),d.p,256,cudaMemcpyDeviceToHost));for(int j=0;j<256;j++)require(float(out[j])==(j%2?1.f:-1.f),"mixed normalization control");}
 // Raw 512 exceeds E4 range; bias cancellation must happen before rounding.
 for(int m:{1,8,64,128,512}){int n=64,k=256;Storage<E4> a(m*k),w(n*k),d(m*n);Buf f(m*n),bias(n);vector<E4> h(m*k,E4(2.f)),v(n*k,E4(1.f)),r(m*n);vector<float> b(n,-510.f),raw(m*n);ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(bias.p,b.data(),n*4,cudaMemcpyHostToDevice));mm8(a.p,w.p,f.p,m,n,k);ck(cudaMemcpy(raw.data(),f.p,raw.size()*4,cudaMemcpyDeviceToHost));for(float z:raw)require(z==512.f,"wide raw GEMM control");finish8<<<blocks(m*n),256>>>(f.p,d.p,bias.p,m*n,n,0,false);launchcheck();ck(cudaMemcpy(r.data(),d.p,r.size(),cudaMemcpyDeviceToHost));for(auto z:r)require(float(z)==2.f,"deferred bias cancellation control");}
 {Buf a(256),w(256),b(256);Storage<E4> r(256),d(256);vector<float> h(256),one(256,1.f),zero(256,0.f);vector<E4> res(256,E4(0.f)),out(256);for(int j=0;j<256;j++)h[j]=j%2?1024.f:512.f;ck(cudaMemcpy(a.p,h.data(),1024,cudaMemcpyHostToDevice));ck(cudaMemcpy(r.p,res.data(),256,cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,one.data(),1024,cudaMemcpyHostToDevice));ck(cudaMemcpy(b.p,zero.data(),1024,cudaMemcpyHostToDevice));finish_wide<<<1,256>>>(a.p,b.p,256,256,0);launchcheck();norm8<<<1,256>>>(a.p,r.p,w.p,b.p,d.p,256);launchcheck();ck(cudaMemcpy(out.data(),d.p,256,cudaMemcpyDeviceToHost));for(int j=0;j<256;j++)require(float(out[j])==(j%2?1.f:-1.f),"deferred normalization control");}
 // Distinguish rounding before vs after nonlinear activation with a known boundary case.
 {Buf f(1),b(1);Storage<E4> early(1),late(1);float x=-3.13f,zero=0.f;ck(cudaMemcpy(f.p,&x,4,cudaMemcpyHostToDevice));ck(cudaMemcpy(b.p,&zero,4,cudaMemcpyHostToDevice));finish8<<<1,32>>>(f.p,early.p,b.p,1,1,1,true);launchcheck();finish8<<<1,32>>>(f.p,late.p,b.p,1,1,1,false);launchcheck();E4 e,l;ck(cudaMemcpy(&e,early.p,1,cudaMemcpyDeviceToHost));ck(cudaMemcpy(&l,late.p,1,cudaMemcpyDeviceToHost));require(float(e)==-0.125f&&float(l)==-0.140625f,"nonlinear rounding control");}
 cout<<"PASS deferred rounding controls\n";
 cout<<"PASS native FP8 GEMM/GEMV and attention controls; mixed output and normalization controls\n";
}
#include "main_layers.inc"
