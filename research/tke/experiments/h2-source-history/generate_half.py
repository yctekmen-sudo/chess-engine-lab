"""Generate H1 from exact Stage G source; preserve all existing paths."""
from pathlib import Path
from generate_probe import replace

def generate_half(root):
    s=(root/'qkv8.cu').read_text();m=(root/'main_qkv.inc').read_text()
    kernel=s[s.index('__global__ void attention8('):s.index('template<class Q,class G,class O> __global__ void attention_component')].strip()
    kernel=replace(kernel,'__global__ void attention8(const E4* qkv,const E4* gab,E4* y)','template<class Q,class V> __global__ void attention_half(const Q* qk,const V* values,const E4* gab,E4* y)')
    kernel=replace(kernel,'const E4* q=qkv+(b*64+query)*3072+h*32;const E4* k=qkv+(b*64+j)*3072+1024+h*32;', 'const Q* q=qk+(b*64+query)*2048+h*32;const Q* k=qk+(b*64+j)*2048+1024+h*32;')
    kernel=replace(kernel,'qkv[(b*64+k)*3072+2048+h*32+j]','values[(b*64+k)*1024+h*32+j]')
    extra=r'''using Half=cutlass::half_t;
static_assert(sizeof(Half)==2,"FP16 storage");
// One post-GEMM epilogue kernel, not a separate operand conversion pass.
template<class Q,class V> __global__ void finish_qkv_half(const float* f,const float* bias,Q* qk,V* values,int T){int i=blockIdx.x*blockDim.x+threadIdx.x;if(i<T*3072){int c=i%3072,r=i/3072;float z=act(f[i]+bias[c],0);if(c<2048)qk[r*2048+c]=Q(z);else values[r*1024+c-2048]=V(z);}}
'''+kernel+r'''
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
'''
    # Trace accepts read-only device pointers; template deduction retains non-const host element type.
    s=replace(s,'template<class In> void tap(string k,In* p,size_t n)','template<class In> void tap(string k,const In* p,size_t n)')
    s=replace(s,'struct Engine8{',extra+'\nstruct Engine8{\n map<string,unique_ptr<Storage<Half>>> hbuf;')
    helper=r''' template<class S> S* splitbuf(const string& k,size_t n){if constexpr(std::is_same<S,E4>::value)return buf(k,n);else{static_assert(std::is_same<S,Half>::value,"split type");auto i=hbuf.find(k);if(i==hbuf.end()){require(!frozen,"unexpected FP16 allocation "+k);i=hbuf.emplace(k,make_unique<Storage<Half>>(n)).first;}require(i->second->n==n,"FP16 buffer shape "+k);return i->second->p;}}
 template<class Q,class V> E4* half_qkv(const E4* x,const E4* gab,const string& a,const string& t,int T){
  auto f=fb("wide-qkv",T*3072);auto qk=splitbuf<Q>("split-qk",T*2048);auto values=splitbuf<V>("split-v",T*1024);auto av=buf("av",T*1024);
  mm8(x,w8(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);finish_qkv_half<<<blocks(T*3072),256>>>(f,w(a+"mha.in_proj_bias",3072),qk,values,T);launchcheck();
  // Trace the actual stored representations, decoded on the host only; no GPU trace conversion.
  if(!trace.empty()){vector<Q> q(T*2048);vector<V> v(T*1024);vector<float> joined(T*3072);ck(cudaMemcpy(q.data(),qk,q.size()*sizeof(Q),cudaMemcpyDeviceToHost));ck(cudaMemcpy(v.data(),values,v.size()*sizeof(V),cudaMemcpyDeviceToHost));for(int r=0;r<T;r++){for(int c=0;c<2048;c++)joined[r*3072+c]=float(q[r*2048+c]);for(int c=0;c<1024;c++)joined[r*3072+2048+c]=float(v[r*1024+c]);}for(float z:joined)require(isfinite(z),"nonfinite typed QKV trace");writefloats(trace/(t+"qkv_component.bin"),joined,true);tap(t+"gab_component",gab,B*32*4096);}
  attention_half<<<B*32*64,64>>>(qk,values,gab,av);launchcheck();return av;
 }
 size_t scratch_bytes()const{size_t n=0;for(auto& x:qbuf)n+=x.second->n;for(auto& x:e5buf)n+=x.second->n;for(auto& x:fbuf)n+=x.second->n*4;for(auto& x:hbuf)n+=x.second->n*sizeof(Half);return n;}
 size_t split_bytes()const{size_t n=0;for(auto& x:qbuf)if(x.first.rfind("split-",0)==0)n+=x.second->n;for(auto& x:hbuf)n+=x.second->n*sizeof(Half);return n;}
'''
    s=replace(s,' void forward(const float* input){',helper+' void forward(const float* input){')
    s=replace(s,'E4* qkv=nullptr;float* qf=nullptr;if(qwide||qround)', '''E4* av=nullptr;float* af=nullptr;bool halfmode=l==14&&(component=="qkvhalf"||component=="qkhalf"||component=="vhalf");if(halfmode){if(component=="qkvhalf")av=half_qkv<Half,Half>(x,gab,a,t,T);else if(component=="qkhalf")av=half_qkv<Half,E4>(x,gab,a,t,T);else av=half_qkv<E4,Half>(x,gab,a,t,T);}else{E4* qkv=nullptr;float* qf=nullptr;if(qwide||qround)''')
    s=replace(s,'}E4* av=nullptr;float* af=nullptr;\n if(awide)', '}\n if(awide)')
    s=replace(s,'else attention8<<<B*32*64,64>>>(qkv,gab,av);}launchcheck();','else attention8<<<B*32*64,64>>>(qkv,gab,av);}launchcheck();}')
    s=replace(s,'#include "main_qkv.inc"','#include "main_half.inc"')
    m=replace(m,'policy(all/qkv/gab/av/avround/o/qkvwide/qkvround)','policy(all/qkv/gab/av/avround/o/qkvwide/qkvround/qkvhalf/qkhalf/vhalf)')
    m=replace(m,'policy=="qkvround","precision policy"','policy=="qkvround"||policy=="qkvhalf"||policy=="qkhalf"||policy=="vhalf","precision policy"')
    m=replace(m,'component_control();auto count','component_control();half_control();auto count')
    m=replace(m,'cout<<"PASS native E4M3 batch="','cout<<"engine_scratch_bytes="<<e.scratch_bytes()<<" split_qkv_bytes="<<e.split_bytes()<<"\\n";cout<<"PASS native E4M3 batch="')
    return {'half8.cu':s,'main_half.inc':m}
if __name__=='__main__':
    import sys
    root=Path(__file__).resolve().parent
    for n,s in generate_half(root).items():
        if '--check' in sys.argv:assert (root/n).read_text()==s,n
        else:(root/n).write_text(s)
