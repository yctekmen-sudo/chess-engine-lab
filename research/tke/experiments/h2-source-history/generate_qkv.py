"""Generate Stage G from the exact qualified Stage F source."""
from pathlib import Path
from generate_components import generate_components
from generate_probe import replace

def generate_qkv(root):
 d=generate_components(root);s=d['components8.cu'];m=d['main_components.inc']
 s=replace(s,'qwide=l==14&&component=="qkv",','qwide=l==14&&(component=="qkv"||component=="qkvwide"),qround=l==14&&component=="qkvround",')
 s=replace(s,'if(qwide){final32->frozen=frozen;final32->trace=trace;qf=final32->qkv_only(x);}else{qkv=buf("qkv",T*3072);','if(qwide||qround){if(component=="qkvwide"){qf=fb("wide-qkv",T*3072);mm8(x,w8(a+"mha.in_proj_weight",3072*1024),qf,T,3072,1024);finish_wide<<<blocks(T*3072),256>>>(qf,w(a+"mha.in_proj_bias",3072),T*3072,3072,0);launchcheck();}else{final32->frozen=frozen;final32->trace=trace;if(qround){qkv=buf("qkv",T*3072);auto f=fb("wide-qkv",T*3072);final32->first_mm(x,final32->w(a+"mha.in_proj_weight",3072*1024),f,T,3072,1024);finish8<<<blocks(T*3072),256>>>(f,qkv,w(a+"mha.in_proj_bias",3072),T*3072,3072,0,false);launchcheck();}else qf=final32->qkv_only(x);}if(qwide)tap(t+"qkv_pre_round",qf,T*3072);}else{qkv=buf("qkv",T*3072);')
 # Rebuild captures actual rounded output. No extra kernel in its timing path.
 s=replace(s,'#include "main_components.inc"','#include "main_qkv.inc"')
 m=replace(m,'policy(all/qkv/gab/av/avround/o)','policy(all/qkv/gab/av/avround/o/qkvwide/qkvround)')
 m=replace(m,'policy=="avround"||policy=="o","precision policy"','policy=="avround"||policy=="o"||policy=="qkvwide"||policy=="qkvround","precision policy"')
 m=replace(m,'if(policy=="qkv"||policy=="gab"||policy=="o")','if(policy=="qkv"||policy=="gab"||policy=="o"||policy=="qkvround")')
 return {'qkv8.cu':s,'main_qkv.inc':m}
if __name__=='__main__':
 import sys
 root=Path(__file__).resolve().parent
 for n,s in generate_qkv(root).items():
  if '--check' in sys.argv:assert (root/n).read_text()==s,n
  else:(root/n).write_text(s)
