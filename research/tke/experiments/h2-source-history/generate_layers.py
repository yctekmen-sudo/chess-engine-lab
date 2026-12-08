"""H2: extend the qualified H1 typed attention path by static layer masks."""
from pathlib import Path
from generate_probe import replace

def generate_layers(root):
    s=(root/'half8.cu').read_text();m=(root/'main_half.inc').read_text()
    s=replace(s,'string component="all";', 'string component="all"; bool detail=false; unsigned seen_half=0; unsigned layer_mask=0;')
    s=replace(s,'void forward(const float* input){int T=B*64;', 'void forward(const float* input){seen_half=0;int T=B*64;')
    s=replace(s,'bool halfmode=l==14&&(component=="qkvhalf"||component=="qkhalf"||component=="vhalf");if(halfmode){if(component=="qkvhalf")', 'bool halfmode=(layer_mask&(1u<<l))!=0;if(halfmode){seen_half|=1u<<l;if(component=="qkvhalf"||component=="qkvall")')
    s=replace(s,'else if(component=="qkhalf")av=half_qkv<Half,E4>', 'else if(component!="vhalf")av=half_qkv<Half,E4>')
    s=replace(s,'mm8(x,w8(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);finish_qkv_half', 'mm8(x,w8(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);if(detail)tap(t+"h2_raw_qkv",f,T*3072);finish_qkv_half')
    s=replace(s,'if(!trace.empty()){vector<Q> q(T*2048);', 'if(!trace.empty()&&(detail||t=="L14.")){vector<Q> q(T*2048);')
    s=replace(s,'writefloats(trace/(t+"qkv_component.bin"),joined,true);tap(t+"gab_component",gab,B*32*4096);', 'if(t=="L14."){writefloats(trace/(t+"qkv_component.bin"),joined,true);tap(t+"gab_component",gab,B*32*4096);}if(detail){writefloats(trace/(t+"h2_qkv.bin"),joined,true);tap(t+"h2_gab",gab,B*32*4096);}')
    s=replace(s,'attention_half<<<B*32*64,64>>>(qk,values,gab,av);launchcheck();return av;', 'attention_half<<<B*32*64,64>>>(qk,values,gab,av);launchcheck();if(detail)tap(t+"h2_av",av,T*1024);return av;')
    s=replace(s,'#include "main_half.inc"','#include "main_layers.inc"')
    # Maintain existing final-only CLI paths. All new variants use masks, not per-layer allocation.
    m=replace(m,'qkvhalf/qkhalf/vhalf)', 'qkvhalf/qkhalf/vhalf/qklate/qksecond/qkearly/qkall/qkvall)')
    m=replace(m,'policy=="vhalf","precision policy"','policy=="vhalf"||policy=="qklate"||policy=="qksecond"||policy=="qkearly"||policy=="qkall"||policy=="qkvall","precision policy"')
    m=replace(m,'e.component=policy;', 'e.component=policy; if(policy=="qkvhalf"||policy=="qkhalf"||policy=="vhalf")e.layer_mask=1u<<14;else if(policy=="qklate")e.layer_mask=0x7c00;else if(policy=="qksecond")e.layer_mask=0x7f80;else if(policy=="qkearly")e.layer_mask=0x007f;else if(policy=="qkall"||policy=="qkvall")e.layer_mask=0x7fff;')
    m=replace(m,'upload(i);e.forward(input.p);auto r=e.outputs();auto trace=e.trace;e.trace.clear();e.forward(input.p);', 'upload(i);e.detail=tr&&i==0;e.forward(input.p);require(e.seen_half==e.layer_mask,"wrong executed layer mask");e.detail=false;auto r=e.outputs();auto trace=e.trace;e.trace.clear();e.forward(input.p);require(e.seen_half==e.layer_mask,"wrong replay layer mask");')
    m=replace(m,'cout<<"engine_scratch_bytes="','cout<<"executed_half_mask="<<e.seen_half<<"\\n";cout<<"engine_scratch_bytes="')
    return {'layers8.cu':s,'main_layers.inc':m}
if __name__=='__main__':
    import sys
    root=Path(__file__).resolve().parent
    for n,s in generate_layers(root).items():
        if '--check' in sys.argv:assert (root/n).read_text()==s,n
        else:(root/n).write_text(s)
