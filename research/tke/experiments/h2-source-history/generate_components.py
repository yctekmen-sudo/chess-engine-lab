"""Exact Stage E derivation: component probes restricted to block 14."""
from pathlib import Path
from generate_split import generate_split
from generate_probe import replace

def generate_components(root):
    d=generate_split(root);base=d['split8.cu'];main=d['main_split.inc']
    att=next(s for s in base.splitlines() if s.startswith('__global__ void attention8('))
    typed=att.replace('__global__ void attention8(const E4* qkv,const E4* gab,E4* y)','template<class Q,class G,class O> __global__ void attention_component(const Q* qkv,const G* gab,O* y)').replace('const E4* q=','const Q* q=').replace('const E4* k=','const Q* k=').replace(']=E4(v);',']=O(v);')
    kernel=(root/'mixed_kernel.inc').read_text().split('void final_mixed_control()')[0].replace('__global__ void final_mixed_mm(const E4* a,const float* w,float* d,int m,int n,int k)','__global__ void av_projection(const float* a,const E4* w,float* d,int m,int n,int k,bool round_input)').replace('float(a[r*k+ak])','(round_input?float(E4(a[r*k+ak])):a[r*k+ak])').replace('?w[wc*k+ak]','?float(w[wc*k+ak])')
    control=r'''void component_control(){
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
'''
    base=replace(base,att,att+'\n'+typed+'\n'+kernel+'\n'+control)
    # Reuse exact wide GAB generation from the qualified split-attention method.
    line=next(s for s in base.splitlines() if s.startswith(' int l=14;string p='))
    gab=line[line.index('auto c=buf'):line.index('auto qkv=buf')]
    methods=''' float* gab_only(const E4* x){int T=B*64;string a="transformer.layers.14.self_attn.",t="L14.";'''+gab+'''return gab;}
 float* qkv_only(const E4* x){int T=B*64;string a="transformer.layers.14.self_attn.";auto q=buf("qkv",T*3072);first_mm(x,w(a+"mha.in_proj_weight",3072*1024),q,T,3072,1024);bias_act<<<blocks(T*3072),256>>>(q,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();return q;}
'''
    base=replace(base,'\n};\n\nstruct Engine8{','\n'+methods+'};\n\nstruct Engine8{')
    base=replace(base,'bool split_attn=false,split_ffn=false;','bool split_attn=false,split_ffn=false; string component="all";')
    base=replace(base,'if(l==14&&final32&&!split_attn&&!split_ffn){','if(l==14&&final32&&!split_attn&&!split_ffn&&component=="final"){')
    # Branch only in last block; exact earlier path remains unchanged.
    base=replace(base,'else{auto c=lin(a+"sm1",x,','else{bool gwide=l==14&&component=="gab",qwide=l==14&&component=="qkv",awide=l==14&&(component=="av"||component=="avround"),owide=l==14&&component=="o";E4* gab=nullptr;float* gf=nullptr;if(gwide){final32->frozen=frozen;final32->trace=trace;gf=final32->gab_only(x);}else{auto c=lin(a+"sm1",x,')
    base=replace(base,'auto gab=buf("gab",B*32*4096);mm8(n2,w8("gab_shared_weight",4096*256),gab,B*32,4096,256);auto qkv=buf("qkv",T*3072);if(delay_bias||delay_act){','gab=buf("gab",B*32*4096);mm8(n2,w8("gab_shared_weight",4096*256),gab,B*32,4096,256);}E4* qkv=nullptr;float* qf=nullptr;if(qwide){final32->frozen=frozen;final32->trace=trace;qf=final32->qkv_only(x);}else{qkv=buf("qkv",T*3072);if(delay_bias||delay_act){')
    old='}auto av=buf("av",T*1024);attention8<<<B*32*64,64>>>(qkv,gab,av);launchcheck();h=lin_norm(a+"mha.out_proj",av,"attn_out",T,1024,1024,0,p+"norm1",x,"postattn",false,"",t+"attention");}'
    new='''} }if(l==14){if(qwide)tap(t+"qkv_component",qf,T*3072);else tap(t+"qkv_component",qkv,T*3072);if(gwide)tap(t+"gab_component",gf,B*32*4096);else tap(t+"gab_component",gab,B*32*4096);}E4* av=nullptr;float* af=nullptr;
 if(awide){af=fb("component-av",T*1024);attention_component<<<B*32*64,64>>>(qkv,gab,af);}else{av=buf("av",T*1024);if(qwide)attention_component<<<B*32*64,64>>>(qf,gab,av);else if(gwide)attention_component<<<B*32*64,64>>>(qkv,gf,av);else attention8<<<B*32*64,64>>>(qkv,gab,av);}launchcheck();
 if(l==14){if(awide)tap(t+"av_component",af,T*1024);else tap(t+"av_component",av,T*1024);}
 if(awide||owide){auto o=fb("component-o",T*1024);if(awide){av_projection<<<dim3(64,(T+15)/16),dim3(16,16)>>>(af,w8(a+"mha.out_proj.weight",1024*1024),o,T,1024,1024,component=="avround");launchcheck();}else{final32->first_mm(av,final32->w(a+"mha.out_proj.weight",1024*1024),o,T,1024,1024);}finish_wide<<<blocks(T*1024),256>>>(o,w(a+"mha.out_proj.bias",1024),T*1024,1024,0);launchcheck();tap(t+"attention",o,T*1024);h=ln(p+"norm1",o,x,"postattn",T,1024);}else h=lin_norm(a+"mha.out_proj",av,"attn_out",T,1024,1024,0,p+"norm1",x,"postattn",false,"",t+"attention");}'''
    base=replace(base,old,new)
    # Add an independent native decoded-input projection reference using original FP32 SIMT GEMM.
    ref='''int component_reference(int argc,char**argv){require(argc==6,"component reference arguments");string part=argv[2];require(part=="qkv"||part=="o","component reference part");fs::path dir=argv[3],input=argv[4],out=argv[5];fs::create_directories(out);constexpr int B=8,T=B*64;int n=part=="qkv"?3072:1024;auto v=readfloats(input,32*65536);Final32 h(B,dir);Buf x(T*1024),y(T*n);string a="transformer.layers.14.self_attn.mha.",wk=part=="qkv"?a+"in_proj_weight":a+"out_proj.weight",bk=part=="qkv"?a+"in_proj_bias":a+"out_proj.bias";fs::remove(out/"output.bin");for(int i=0;i<32;i+=B){ck(cudaMemcpy(x.p,v.data()+i*65536,x.n*4,cudaMemcpyHostToDevice));auto run=[&](){mm(x.p,h.w(wk,n*1024),y.p,T,n,1024);bias_act<<<blocks(T*n),256>>>(y.p,h.w(bk,n),T*n,n,0);launchcheck();};run();auto r=h.host(y.p,y.n);run();auto replay=h.host(y.p,y.n);require(!memcmp(r.data(),replay.data(),r.size()*4),"component oracle replay");for(float z:r)require(isfinite(z),"nonfinite component reference");writefloats(out/"output.bin",r,true);}cout<<"PASS native component reference deterministic replay\\n";return 0;}
'''
    main=ref+main
    main=replace(main,'try{if(argc>1&&string(argv[1])=="--split-reference")','try{if(argc>1&&string(argv[1])=="--component-reference")return component_reference(argc,argv);if(argc>1&&string(argv[1])=="--split-reference")')
    main=replace(main,'policy(all/final/attn/ffn)','policy(all/qkv/gab/av/avround/o)')
    main=replace(main,'require(policy=="all"||policy=="final"||policy=="attn"||policy=="ffn","precision policy");e.split_attn=policy=="attn";e.split_ffn=policy=="ffn";if(policy!="all")','require(policy=="all"||policy=="qkv"||policy=="gab"||policy=="av"||policy=="avround"||policy=="o","precision policy");e.component=policy;if(policy=="qkv"||policy=="gab"||policy=="o")')
    main=replace(main,'control8();control();final_mixed_control();','control8();control();final_mixed_control();component_control();')
    base=replace(base,'#include "main_split.inc"','#include "main_components.inc"')
    return {'components8.cu':base,'main_components.inc':main}
if __name__=='__main__':
    import sys
    root=Path(__file__).resolve().parent
    for n,s in generate_components(root).items():
        if '--check' in sys.argv:assert (root/n).read_text()==s,n
        else:(root/n).write_text(s)
