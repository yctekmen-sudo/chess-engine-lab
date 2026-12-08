"""Generate final-block-only diagnostic from frozen native sources."""
from pathlib import Path

def replace(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)

def generate(root):
    fp=(root/'native32.cu').read_text();base=(root/'native8.cu').read_text();main=(root/'main8.inc').read_text()
    # Previously qualified mixed-input SIMT kernel, no operand conversion pass.
    mixed=(root/'mixed_kernel.inc').read_text()
    norm=fp[fp.index('__global__ void norm('):fp.index('// One block per')]
    norm=replace(norm,'__global__ void norm(const float* x,const float* residual,const float* w,const float* b,float* y,int n)', 'template<class R,class O> __global__ void final_norm(const float* x,const R* residual,const float* w,const float* b,O* y,int n,float* pre)')
    norm=norm.replace('residual[i]','float(residual[i])')
    norm=replace(norm,'y[i]=((x[i]+(residual?float(residual[i]):0.f))-mean)*inv*w[c]+b[c];','float v=((x[i]+(residual?float(residual[i]):0.f))-mean)*inv*w[c]+b[c];y[i]=O(v);if(pre)pre[i]=v;')
    block=fp[fp.index('struct Engine{'):fp.index(' void forward(const float* input)')]
    block=replace(block,'struct Engine{','struct Final32{')
    block=replace(block,' Engine(int b,',' Final32(int b,')
    block=replace(block,'while(f>>name>>n){require','while(f>>name>>n){if(name.rfind("transformer.layers.14.",0)!=0&&name!="gab_shared_weight")continue;require')
    block+=''' template<class In> void first_mm(const In* a,const float* weight,float* d,int m,int n,int k){
 if constexpr(std::is_same<In,float>::value)mm(a,weight,d,m,n,k);
 else {static_assert(std::is_same<In,E4>::value,"final block input type");final_mixed_mm<<<dim3((n+15)/16,(m+15)/16),dim3(16,16)>>>(a,weight,d,m,n,k);launchcheck();}}
 template<class In,class Out> void forward(const In* x,Out* dest){int T=B*64;
'''
    loop=fp[fp.index(' for(int l=0;l<15;l++){'):fp.index('\n auto ph=lin("policy_dense"')]
    loop=replace(loop,'for(int l=0;l<15;l++){','{int l=14;')
    loop=replace(loop,'auto c=lin(a+"sm1",x,"comp",T,32,1024,0,false);','auto c=buf("comp",T*32);first_mm(x,w(a+"sm1.weight",32*1024),c,T,32,1024);')
    loop=replace(loop,'auto c2=lin(a+"sm3",n1,"c2",B,8192,256,2);','auto c2=buf("c2",B*8192);mm(n1,w(a+"sm3.weight",8192*256),c2,B,8192,256);tap(t+"raw_gab2",c2,B*8192);bias_act<<<blocks(B*8192),256>>>(c2,w(a+"sm3.bias",8192),B*8192,8192,2);launchcheck();')
    loop=replace(loop,'mm(x,w(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);','first_mm(x,w(a+"mha.in_proj_weight",3072*1024),qkv,T,3072,1024);')
    loop=replace(loop,'auto h=ln(p+"norm1",o,x,"postattn",T,1024);','auto h=buf("postattn",T*1024);if constexpr(std::is_same<In,float>::value)norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),h,1024);else final_norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),h,1024,nullptr);launchcheck();')
    loop=replace(loop,'auto d=lin(p+"linear2",u,"down",T,1024,1536);x=ln(p+"norm2",d,h,"x",T,1024);tap(t+"block",x,T*1024);','''auto d=buf("down",T*1024);mm(u,w(p+"linear2.weight",1024*1536),d,T,1024,1536);tap(t+"raw_ffn_down",d,T*1024);bias_act<<<blocks(T*1024),256>>>(d,w(p+"linear2.bias",1024),T*1024,1024,0);launchcheck();
 // Direct output rounding; optional pre-round diagnostic buffer allocated only for trace.
 if constexpr(std::is_same<Out,E4>::value){float* pre=trace.empty()?nullptr:buf("diagnostic-pre",T*1024);final_norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"pre_round",pre,T*1024);}
 else{static_assert(std::is_same<Out,float>::value,"final block output type");norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024);launchcheck();}''')
    block+=loop+'}\n};\n'
    # Separate output buffer prevents aliasing input; earlier blocks untouched.
    base=replace(base,'struct Engine8{',mixed+'\n'+norm+'\n'+block+'\nstruct Engine8{\n unique_ptr<Final32> final32;')
    base=replace(base,'for(int l=0;l<15;l++){string p=', '''for(int l=0;l<15;l++){if(l==14&&final32){final32->frozen=frozen;final32->trace=trace;auto dest=buf("final-output",T*1024);final32->forward(x,dest);x=dest;tap("L14.block",x,T*1024);continue;}string p=''')
    base=replace(base,'#include "main8.inc"','#include "main_final.inc"')
    # Independently use the original FP32 SIMT first projections on saved decoded input.
    oracle='''int final_reference(int argc,char**argv){require(argc==5,"final reference arguments");fs::path dir=argv[2],input=argv[3],out=argv[4];fs::create_directories(out);constexpr int B=8,T=B*64;auto v=readfloats(input,32*65536);Final32 h(B,dir);Buf x(T*1024),y(T*1024);fs::remove(out/"block.bin");for(int i=0;i<32;i+=B){ck(cudaMemcpy(x.p,v.data()+i*65536,x.n*4,cudaMemcpyHostToDevice));h.forward(x.p,y.p);auto r=h.host(y.p,y.n);h.frozen=true;h.forward(x.p,y.p);auto replay=h.host(y.p,y.n);require(r.size()==replay.size()&&!memcmp(r.data(),replay.data(),r.size()*4),"final oracle replay");for(float z:r)require(isfinite(z),"nonfinite final oracle");writefloats(out/"block.bin",r,true);}cout<<"PASS native final reference deterministic replay\\n";return 0;}
'''
    main=oracle+main
    main=replace(main,'try{require(argc==6','try{if(argc>1&&string(argv[1])=="--final-reference")return final_reference(argc,argv);require(argc==6')
    main=replace(main,'policy(bias/act/norm/all)','policy(all/final)')
    main=replace(main,'control8();','control8();control();final_mixed_control();')
    main=replace(main,'require(policy=="bias"||policy=="act"||policy=="norm"||policy=="all","precision policy");','require(policy=="all"||policy=="final","precision policy");if(policy=="final"){e.final32=make_unique<Final32>(B,dir);size_t bytes=0;for(auto& item:e.final32->weights)bytes+=item.second->n*4;cout<<"final_fp32_parameter_bytes="<<bytes<<" parameters="<<e.final32->weights.size()<<"\\n";}')
    main=replace(main,'e.delay_act=policy=="act"||policy=="all";e.delay_norm=policy=="norm"||policy=="all";','e.delay_act=true;e.delay_norm=true;')
    return {'final8.cu':base,'main_final.inc':main}
if __name__=='__main__':
    import sys
    root=Path(__file__).resolve().parent
    for name,data in generate(root).items():
        if '--check' in sys.argv:assert (root/name).read_text()==data,name
        else:(root/name).write_text(data)
