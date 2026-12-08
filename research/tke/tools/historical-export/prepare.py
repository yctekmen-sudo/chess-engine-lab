"""Offline teacher export only; no timing claims or native inference."""
import argparse,hashlib,json,pathlib as P,sys,os
import numpy as np
import torch
import chess
from iart0b import load,sha
ROOT=P.Path(sys.argv[1]); WEIGHTS=P.Path(sys.argv[2]); OUT=ROOT/'evidence'; S=ROOT/'local'; S.mkdir(exist_ok=True); T=S/'teacher-trace';T.mkdir(exist_ok=True)
def write(p,x):p.write_text(json.dumps(x,sort_keys=True,indent=2,allow_nan=False)+'\n')
def check(ok,msg):
    if not ok:raise RuntimeError(msg)
def array(t):return t.detach().float().cpu().contiguous().numpy().astype('<f4',copy=False)
def store(p,a):
    with p.open('ab') as f:np.ascontiguousarray(a,dtype='<f4').tofile(f)
def main():
    torch.manual_seed(20261206);torch.use_deterministic_algorithms(True);torch.backends.cuda.matmul.allow_tf32=False;torch.backends.cudnn.allow_tf32=False
    ad,boards,records,_=load(argparse.Namespace(weights=WEIGHTS,device='cuda'));m=ad.model
    bs=boards; rec=[dict(r,id=i) for i,r in enumerate(records)];check(len(bs)==512,'corpus coverage')
    for b,r in zip(bs,rec):
        legal=[ad.vocab.index(b,mv) for mv in b.legal_moves];check(len(legal)>0 and len(set(legal))==len(legal) and all(0<=i<4288 for i in legal),'legal mapping');r['legal_indices']=legal
    # Explicit export of deduplicated parameters. Validate every expected tensor against native contract.
    expected={}
    def linear(n,k,o,bias=True):
        expected[n+'.weight']=(o,k)
        if bias:expected[n+'.bias']=(o,)
    def norm(n,d):expected[n+'.weight']=(d,);expected[n+'.bias']=(d,)
    linear('embedding.preproc',768,32768);linear('embedding.proj',624,1024);norm('embedding.norm',1024);expected['embedding.mul_gate']=(64,1024);expected['embedding.add_gate']=(64,1024);linear('embedding.linear1',1024,1536);linear('embedding.linear2',1536,1024);norm('embedding.norm2',1024);expected['gab_shared_weight']=(4096,256)
    for l in range(15):
        p=f'transformer.layers.{l}.';a=p+'self_attn.';linear(a+'sm1',1024,32,False);linear(a+'sm2',2048,256);linear(a+'sm3',256,8192);norm(a+'ln1',256);norm(a+'ln2',8192);expected[a+'mha.in_proj_weight']=(3072,1024);expected[a+'mha.in_proj_bias']=(3072,);linear(a+'mha.out_proj',1024,1024);linear(p+'linear1',1024,1536);linear(p+'linear2',1536,1024);norm(p+'norm1',1024);norm(p+'norm2',1024)
    for n in ('policy_dense','policy_q','policy_k'):linear(n,1024,1024)
    expected['policy_promo']=(1024,4);linear('value_embed',1024,128);linear('value_dense1',8192,128);linear('value_dense2',128,3);linear('mlh_embed',1024,32);linear('mlh_dense1',2048,128);linear('mlh_dense2',128,1)
    actual=dict(m.named_parameters());check(set(expected)==set(actual),'parameter coverage differs '+str(set(expected)^set(actual)))
    assert all(mod.eps==0.001 for mod in m.modules() if isinstance(mod,torch.nn.LayerNorm)); assert np.isfinite(m.policy_scale)
    info={};lines=[str(float(m.policy_scale))]
    for name,shape in sorted(expected.items()):
        a=array(actual[name]);check(a.shape==shape and np.isfinite(a).all(),'weight '+name);f=S/(name+'.bin');a.tofile(f);info[f.name]=sha(f);lines.append(f'{name} {a.size}')
    from numeric import encode,lut
    fp8info={}; fp8lines=[str(float(m.policy_scale))]
    for name,shape in sorted(expected.items()):
        ismat=(len(shape)==2 and name not in ('embedding.mul_gate','embedding.add_gate'))
        if not ismat:continue
        a=np.fromfile(S/(name+'.bin'),dtype='<f4');f=S/(name+'.e4.bin');over=int(np.count_nonzero(np.abs(a)>448));check(over==0,'weight saturation '+name)
        with f.open('wb') as stream:
            for start in range(0,a.size,1048576):encode(a[start:start+1048576],'E4M3').tofile(stream)
        q=np.fromfile(f,dtype=np.uint8);check(q.size==a.size and np.isfinite(lut('E4M3')[q]).all(),'invalid quantized weights')
        info[f.name]=sha(f);fp8lines.append(f'{name} {a.size}');fp8info[name]={'count':int(a.size),'over_range':over,'rounded_to_zero':int(np.count_nonzero((a!=0)&((q&127)==0))),'sha256':info[f.name]}
    (S/'weights-e4.txt').write_text('\n'.join(fp8lines)+'\n');info['weights-e4.txt']=sha(S/'weights-e4.txt')
    (S/'weights.txt').write_text('\n'.join(lines)+'\n');info['weights.txt']=sha(S/'weights.txt')
    for f in T.glob('*.bin'):f.unlink()
    for name in ('policy','wdl','mlh'):(S/('teacher-'+name+'.bin')).unlink(missing_ok=True)
    x=ad.tokens(bs);array(x).tofile(S/'planes.bin');info['planes.bin']=sha(S/'planes.bin')
    data={}; handles=[]
    def hook(name):
        def fn(mod,args,out):
            if isinstance(out,tuple):out=out[0]
            check(name not in data,'duplicate trace '+name);data[name]=array(out)
        return fn
    handles.append(m.embedding.register_forward_hook(hook('embedding')))
    for l,b in enumerate(m.transformer.layers):
        p=f'L{l:02d}.';handles.extend([b.register_forward_hook(hook(p+'block')),b.self_attn.register_forward_hook(hook(p+'attention')),b.self_attn.ln2.register_forward_hook(hook(p+'gab_coeff'))])
    with torch.no_grad():
        for i in range(0,512,8):
            if i==32:
                for h in handles:h.remove()
                handles.clear()
            data.clear();got=[array(z) for z in m(x[i:i+8])];snapshot=dict(data);data.clear();repeat=[array(z) for z in m(x[i:i+8])];check(all(np.array_equal(a,b) for a,b in zip(got,repeat)) and all(np.array_equal(snapshot[k],data[k]) for k in snapshot),'teacher replay');check(len(snapshot)==(46 if i<32 else 0),'trace coverage')
            if i<32:
                for k,a in snapshot.items():store(T/(k+'.bin'),a)
            for n,a in zip(('policy','wdl','mlh'),got):store(S/('teacher-'+n+'.bin'),a)
    for h in handles:h.remove()
    with torch.no_grad():
        for i in range(0,32,8):
            got=[array(z) for z in m(x[i:i+8])]
            for n,a in zip(('policy','wdl','mlh'),got):
                ref=np.fromfile(S/('teacher-'+n+'.bin'),dtype='<f4').reshape(512,-1)[i:i+8];check(np.array_equal(ref,a.reshape(8,-1)),'teacher capture changed output')
    info.update({str(f.relative_to(S)):sha(f) for f in T.glob('*.bin')});info.update({f.name:sha(f) for f in S.glob('teacher-*.bin')})
    write(OUT/'positions.json',rec);write(OUT/'export.json',{'files':info,'fp8_weights':fp8info,'parameters':{k:list(v) for k,v in expected.items()},'unique_parameter_count':sum(np.prod(v).item() for v in expected.values()),'teacher_capture_parity':True,'teacher_replay':True,'positions':512,'policy_scale':float(m.policy_scale),'teacher_sha256':sha(WEIGHTS)})
    print('PASS offline teacher export and capture',flush=True)
main()
