"""Generate split probe from exact Stage D source, retaining its full control."""
from pathlib import Path
from generate_probe import generate,replace

def generate_split(root):
    d=generate(root)
    base=d['final8.cu'];main=d['main_final.inc']
    # Extract the qualified wide subgraphs, changing only their external boundaries.
    start=base.index(' {int l=14;string p=');end=base.index('auto u=lin(p+"linear1",h,',start)
    att=base[start:end];att=att.replace(' {int l=14;',' int l=14;',1)
    pos=att.index('auto h=buf("postattn"')
    att=att[:pos]+'''float* pre=trace.empty()?nullptr:buf("diagnostic-attn-pre",T*1024);
 final_norm<<<T,256>>>(o,x,w(p+"norm1.weight",1024),w(p+"norm1.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"attn_pre_round",pre,T*1024);
'''
    ffn=base[end:base.index('\n};\n\nstruct Engine8',end)]
    ffn=ffn[:ffn.index('// Direct output rounding')]+'''float* pre=trace.empty()?nullptr:buf("diagnostic-ffn-pre",T*1024);final_norm<<<T,256>>>(d,h,w(p+"norm2.weight",1024),w(p+"norm2.bias",1024),dest,1024,pre);launchcheck();if(pre)tap(t+"pre_round",pre,T*1024);
'''
    ffn=replace(ffn,'auto u=lin(p+"linear1",h,"up",T,1536,1024,1);','auto u=buf("up",T*1536);first_mm(h,w(p+"linear1.weight",1536*1024),u,T,1536,1024);bias_act<<<blocks(T*1536),256>>>(u,w(p+"linear1.bias",1536),T*1536,1536,1);launchcheck();')
    methods=''' template<class In,class Out> void attn_only(const In* x,Out* dest){int T=B*64;
'''+att+''' }
 template<class In,class Out> void ffn_only(const In* h,Out* dest){int T=B*64;string p="transformer.layers.14.",t="L14.";
'''+ffn+''' }
'''
    base=replace(base,'\n};\n\nstruct Engine8{','\n'+methods+'};\n\nstruct Engine8{')
    base=replace(base,'unique_ptr<Final32> final32;','unique_ptr<Final32> final32; bool split_attn=false,split_ffn=false;')
    base=replace(base,'if(l==14&&final32){','if(l==14&&final32&&!split_attn&&!split_ffn){')
    # Keep the exact original FP8 attention path for FFN-only and rebuild. Use a separate postattn buffer for FP32 attention.
    base=replace(base,'auto c=lin(a+"sm1",x,"comp",T,32,1024,0,false);','E4* h=nullptr;if(l==14&&split_attn){final32->frozen=frozen;final32->trace=trace;h=buf("postattn",T*1024);final32->attn_only(x,h);}else{auto c=lin(a+"sm1",x,"comp",T,32,1024,0,false);')
    base=replace(base,'auto h=lin_norm(a+"mha.out_proj",av,"attn_out",T,1024,1024,0,p+"norm1",x,"postattn",false,"",t+"attention");auto u=','h=lin_norm(a+"mha.out_proj",av,"attn_out",T,1024,1024,0,p+"norm1",x,"postattn",false,"",t+"attention");}if(l==14){tap(t+"postattn",h,T*1024);if(split_ffn){final32->frozen=frozen;final32->trace=trace;auto dest=buf("final-output",T*1024);final32->ffn_only(h,dest);x=dest;tap(t+"block",x,T*1024);continue;}}auto u=')
    base=replace(base,'#include "main_final.inc"','#include "main_split.inc"')
    # Reference path: decoded saved input, original FP32 GEMM rather than mixed kernel.
    oracle='''int split_reference(int argc,char**argv){require(argc==6,"split reference arguments");string part=argv[2];require(part=="attn"||part=="ffn","split reference part");fs::path dir=argv[3],input=argv[4],out=argv[5];fs::create_directories(out);constexpr int B=8,T=B*64;auto v=readfloats(input,32*65536);Final32 h(B,dir);Buf x(T*1024),y(T*1024);fs::remove(out/"output.bin");for(int i=0;i<32;i+=B){ck(cudaMemcpy(x.p,v.data()+i*65536,x.n*4,cudaMemcpyHostToDevice));auto run=[&](){if(part=="attn")h.attn_only(x.p,y.p);else h.ffn_only(x.p,y.p);};run();auto r=h.host(y.p,y.n);h.frozen=true;run();auto replay=h.host(y.p,y.n);require(!memcmp(r.data(),replay.data(),r.size()*4),"split oracle replay");for(float z:r)require(isfinite(z),"nonfinite split reference");writefloats(out/"output.bin",r,true);}cout<<"PASS native split reference deterministic replay\\n";return 0;}
'''
    main=oracle+main
    main=replace(main,'try{if(argc>1&&string(argv[1])=="--final-reference")','try{if(argc>1&&string(argv[1])=="--split-reference")return split_reference(argc,argv);if(argc>1&&string(argv[1])=="--final-reference")')
    main=replace(main,'policy(all/final)','policy(all/final/attn/ffn)')
    main=replace(main,'require(policy=="all"||policy=="final","precision policy");if(policy=="final")','require(policy=="all"||policy=="final"||policy=="attn"||policy=="ffn","precision policy");e.split_attn=policy=="attn";e.split_ffn=policy=="ffn";if(policy!="all")')
    return {'split8.cu':base,'main_split.inc':main}
if __name__=='__main__':
    import sys
    root=Path(__file__).resolve().parent
    for n,s in generate_split(root).items():
        if '--check' in sys.argv:assert (root/n).read_text()==s,n
        else:(root/n).write_text(s)
