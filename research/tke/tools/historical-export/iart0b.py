"""IART-0b: oracle residual-attention intervention, not an inference optimization."""
import os
os.environ.setdefault('CUBLAS_WORKSPACE_CONFIG', ':4096:8')
import argparse, contextlib, hashlib, importlib.metadata, json, pathlib, platform, time, types, traceback, math
import numpy as np
import torch
import torch.nn.functional as F

PIN='077c970a9481a33407232be48d52dc7cf6a919fc'
NET='66e6c1b5308c34230801dc171df580d7a66ec916dc2211246a485ef8e545c67e'
VARIANTS={'control':{},'l11_r8':{11:8},'l11_r4':{11:4},'deep_r8':{i:8 for i in range(11,15)},'all_r32':{i:32 for i in range(15)},'all_r16':{i:16 for i in range(15)},'variable':{i:32 if i<8 else 16 if i<11 else 8 for i in range(15)}}
# r is residual rank; uniform component is added exactly. Result can have rank r+1.

def sha(p):
    with open(p,'rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def save(p,obj):
    t=p.with_suffix(p.suffix+'.tmp');t.write_text(json.dumps(obj,indent=2,allow_nan=False),encoding='utf-8');t.replace(p)
def sync():
    if torch.cuda.is_available():torch.cuda.synchronize()

def reconstruct(a,r):
    if r is None:return a
    n=a.shape[-1]; z=a.float()-1/n
    # Exact numerical SVD: CUDA default Jacobi driver with library QR fallback.
    u,s,vh=torch.linalg.svd(z,full_matrices=False)
    return (u[...,:r]*s[...,:r].unsqueeze(-2))@vh[...,:r,:]+1/n

def replacement(self,x):
    mha=self.mha; B,T,D=x.shape; H=self.num_heads
    q,k,v=F.linear(x,mha.in_proj_weight,mha.in_proj_bias).chunk(3,dim=-1)
    def split(t):return t.reshape(B,T,H,D//H).transpose(1,2)
    q,k,v=map(split,(q,k,v))
    a=torch.softmax((q*(D//H)**-.5)@k.transpose(-2,-1)+self._sq_bias(x),dim=-1)
    r=self._iart_rank; ar=reconstruct(a,r)
    if r is not None:
        # One diagnostic per position across heads and entries; no clipping or renorm.
        self._iart_stats=torch.stack(((ar<0).float().mean((1,2,3)),ar.sum(-1).sub(1).abs().amax((1,2)),((ar-a).square().sum((2,3))/(a.sub(1/T).square().sum((2,3)).clamp_min(1e-20))).mean(1)),dim=1).detach()
    y=(ar.to(v.dtype)@v).transpose(1,2).reshape(B,T,D)
    return mha.out_proj(y),None

@contextlib.contextmanager
def patch(model,ranks):
    changed=[]
    try:
        for i,r in ranks.items():
            a=model.transformer.layers[i].self_attn
            changed.append((a,a.forward));a._iart_rank=r;a.forward=types.MethodType(replacement,a)
        yield
    finally:
        for a,f in changed:
            a.forward=f
            for name in ('_iart_rank','_iart_stats'):
                if hasattr(a,name):delattr(a,name)

@torch.no_grad()
def infer(model,x,ranks):
    with patch(model,ranks):
        p,w,m=model(x); stats={str(i):model.transformer.layers[i].self_attn._iart_stats.cpu().numpy().tolist() for i,r in ranks.items() if r is not None}
    assert all(torch.isfinite(t).all() for t in (p,w,m)), 'nonfinite model output'
    return (p.float().cpu().numpy(),w.float().cpu().numpy(),m.float().cpu().numpy()),stats

def compare_logits(a,b):
    return {k:dict(max_abs=float(np.max(np.abs(x-y))),relative_l2=float(np.linalg.norm(x-y)/max(np.linalg.norm(x),1e-12))) for k,x,y in zip(('policy','wdl','mlh'),a,b)}
def prob(x):
    x=np.asarray(x,dtype=np.float64);y=np.exp(x-x.max());return y/y.sum()
def js(p,q):
    m=(p+q)/2
    def kl(a,b):return float(np.sum(a*np.log(np.maximum(a,1e-300)/np.maximum(b,1e-300))))
    return max(0.,.5*(kl(p,m)+kl(q,m)))
def metric(base,alt,j,legal):
    p=prob(base[0][j,legal]);q=prob(alt[0][j,legal]);w=prob(base[1][j]);v=prob(alt[1][j]);pi=int(p.argmax());qi=int(q.argmax());order=np.argsort(-p,kind='stable')
    return dict(top1=pi==qi,teacher_top_in_student_top3=bool(pi in np.argsort(-q,kind='stable')[:3]),policy_js=js(p,q),policy_tv=float(abs(p-q).sum()/2),teacher_top_prob=float(p[pi]),teacher_margin=float(p[order[0]]-p[order[1]]) if len(p)>1 else 1.,teacher_regret=float(p[pi]-p[qi]),expected_score_teacher=float(w[0]+.5*w[1]),expected_score_student=float(v[0]+.5*v[1]),expected_score_error=float(abs((w[0]+.5*w[1])-(v[0]+.5*v[1]))),wdl_tv=float(abs(w-v).sum()/2),wdl_js=js(w,v),mlh_error=float(abs(base[2][j]-alt[2][j])),teacher_index=int(legal[pi]),student_index=int(legal[qi]))

def selftest():
    torch.manual_seed(9)
    class A(torch.nn.Module):
        def __init__(self):
            super().__init__();self.num_heads=2;self.mha=torch.nn.MultiheadAttention(16,2,batch_first=True,dropout=0.)
        def _sq_bias(self,x):return torch.sin(x[...,0,None]-x[:,None,:,0])[:,None].expand(-1,2,-1,-1).contiguous()
        def forward(self,x):return self.mha(x,x,x,need_weights=False,attn_mask=self._sq_bias(x).reshape(-1,x.shape[1],x.shape[1]))
    a=A().eval(); x=torch.randn(3,64,16)
    with torch.no_grad():
        ref=a(x)[0];a._iart_rank=None;out=replacement(a,x)[0];torch.testing.assert_close(out,ref,atol=2e-6,rtol=1e-4)
        a._iart_rank=64;out=replacement(a,x)[0];torch.testing.assert_close(out,ref,atol=3e-6,rtol=1e-4)
        p=torch.softmax(torch.randn(2,3,64,64),-1);z=reconstruct(p,8);torch.testing.assert_close(z.sum(-1),torch.ones_like(z.sum(-1)),atol=2e-6,rtol=0)
        assert torch.linalg.matrix_rank(z-1/64,atol=1e-5).max()<=8
        a._iart_rank=8;assert torch.isfinite(replacement(a,x)[0]).all()
    b=(np.array([[0.,1.,2.]]),np.array([[1.,2.,3.]]),np.array([5.]));m=metric(b,b,0,[0,2]);assert m['top1'] and m['policy_js']==0 and m['expected_score_error']==0
    print('SYNTHETIC ATTENTION / METRICS SELFTEST PASS',flush=True)

def load(args):
    import chess, chessformer_lens as lens
    from chessformer_lens.adapters.lc0 import Lc0Adapter
    source=json.loads(importlib.metadata.distribution('chessformer_lens').read_text('direct_url.json') or '{}')
    assert source.get('vcs_info',{}).get('commit_id')==PIN,'wrong adapter revision'
    assert sha(args.weights)==NET,'wrong teacher weights'
    doc=json.loads(pathlib.Path(__file__).with_name('positions.json').read_text()); assert doc['network_sha256']==NET and doc['upstream']==PIN
    assert sha(pathlib.Path(lens.__file__).parent/'ordinary_positions.txt')==doc['corpus_sha256'],'wrong corpus'
    boards=[];records=[]
    for r in doc['records']:
        b=chess.Board(r['root_fen']);
        for mv in r['history'][:-1]:b.push_uci(mv)
        assert b.fen()==r['parent_fen'];boards.append(b.copy(stack=True)); records.append(dict(pair=r['id'],frame='parent',kind=r['kind'],pieces=r['pieces'],check=r['parent_check'],fen=b.fen()))
        b.push_uci(r['history'][-1]);assert b.fen()==r['child_fen'];boards.append(b);records.append(dict(pair=r['id'],frame='child',kind=r['kind'],pieces=r['pieces'],check=r['child_check'],fen=b.fen()))
    adapter=Lc0Adapter.load('bt4',device=args.device,checkpoint_path=str(args.weights));model=adapter.model.eval()
    assert len(model.transformer.layers)==15 and all(l.self_attn.num_heads==32 for l in model.transformer.layers)
    return adapter,boards,records,source

def hardware(args,ad,boards):
    m=ad.model; dev=torch.device(args.device); res=[]
    def bench(n,precision,mode):
        try:
            x=ad.tokens(boards[:n]); sync(); torch.cuda.reset_peak_memory_stats() if dev.type=='cuda' else None
            if mode=='inference':
                with torch.no_grad(),torch.autocast(device_type=dev.type,dtype=torch.bfloat16,enabled=precision=='bf16'):
                    m(x);sync();start=time.monotonic()
                    for _ in range(3):m(x)
                    sync();elapsed=time.monotonic()-start
            else:
                m.zero_grad(set_to_none=True); start=time.monotonic()
                with torch.autocast(device_type=dev.type,dtype=torch.bfloat16,enabled=precision=='bf16'):
                    if mode=='full_backward': p,w,_=m(x);loss=p.float().square().mean()+w.float().square().mean()
                    else:
                        with torch.no_grad():
                            y=m.embedding(x)
                            for layer in m.transformer.layers[:11]:y=layer(y)
                        sync();start=time.monotonic();z=m.transformer.layers[11](y);loss=z.float().square().mean()
                loss.backward();sync();elapsed=time.monotonic()-start;m.zero_grad(set_to_none=True)
            res.append(dict(batch=n,precision=precision,mode=mode,status='ok',seconds=elapsed,positions_per_sec=n*(3 if mode=='inference' else 1)/elapsed,peak_allocated_bytes=torch.cuda.max_memory_allocated() if dev.type=='cuda' else None,peak_reserved_bytes=torch.cuda.max_memory_reserved() if dev.type=='cuda' else None))
        except torch.OutOfMemoryError:
            m.zero_grad(set_to_none=True);res.append(dict(batch=n,precision=precision,mode=mode,status='oom'))
        finally:
            if dev.type=='cuda':torch.cuda.empty_cache()
            save(args.out/'hardware.json',res)
    for precision in ('fp32','bf16') if dev.type=='cuda' and torch.cuda.is_bf16_supported() else ('fp32',):
        for n in (1,8,16,32,64,128):
            bench(n,precision,'inference')
            if res[-1]['status']=='oom':break
    if dev.type=='cuda':
        for mode in ('local_backward','full_backward'):
            for n in (1,4,8,16):
                bench(n,'bf16' if torch.cuda.is_bf16_supported() else 'fp32',mode)
                if res[-1]['status']=='oom':break
    # Direct CPU vs GPU parity, and BF16 vs GPU FP32, no intervention.
    x=ad.tokens(boards[:2]);ref,_=infer(m,x,{})
    checks={}
    if dev.type=='cuda':
        if torch.cuda.is_bf16_supported():
            with torch.autocast('cuda',dtype=torch.bfloat16):alt,_=infer(m,x,{})
            checks['bf16_vs_cuda_fp32']=compare_logits(ref,alt)
        m.to('cpu');start=time.monotonic();cpu,_=infer(m,x.cpu(),{});checks['cpu_fp32_vs_cuda_fp32']=compare_logits(ref,cpu);checks['cpu_two_positions_seconds']=time.monotonic()-start;m.to(dev)
    save(args.out/'precision.json',checks)

def qualification(args,ad,boards):
    x=ad.tokens(boards[:2]);ref,_=infer(ad.model,x,{})
    ctl={}
    for name,ranks in [('manual_dense_all',{i:None for i in range(15)}),('full_residual_r64_all',{i:64 for i in range(15)})]:
        alt,_=infer(ad.model,x,ranks);d=compare_logits(ref,alt);ctl[name]=d
        # All outputs need to agree relatively; raw logits can contain large offsets.
        if any(v['relative_l2']>1e-3 for v in d.values()):raise RuntimeError(f'intervention parity failed: {name} {d}')
        for j,b in enumerate(boards[:2]):
            legal=[ad.vocab.index(b,m) for m in b.legal_moves]; met=metric(ref,alt,j,legal)
            if met['policy_tv']>0.002 or met['expected_score_error']>0.001:raise RuntimeError(f'functional parity failed {name} {met}')
    save(args.out/'intervention-parity.json',ctl);print('INTERVENTION PARITY PASS',flush=True)

def functional(args,ad,boards,records,identity):
    out=args.out; ck=out/'batches';ck.mkdir(exist_ok=True); m=ad.model
    # Randomized order across pairs; keep both members together, all variants matched.
    rng=np.random.default_rng(20261206); pair_order=rng.permutation(len(boards)//2); order=[2*int(i)+f for i in pair_order for f in (0,1)]
    for start in range(0,len(order),args.batch):
        ids=order[start:start+args.batch];p=ck/f'{start:04d}.json';proof=p.with_suffix('.sha256')
        if p.exists() and proof.exists():
            assert sha(p)==proof.read_text().strip();old=json.loads(p.read_text());assert old['ids']==ids and old['identity']==identity;continue
        x=ad.tokens([boards[i] for i in ids]);base,_=infer(m,x,{}); rows=[]; timings={}
        for name,ranks in VARIANTS.items():
            t=time.monotonic();alt,stats=(base,{}) if name=='control' else infer(m,x,ranks);timings[name]=time.monotonic()-t
            for j,i in enumerate(ids):
                b=boards[i];legal=[ad.vocab.index(b,mv) for mv in b.legal_moves];assert len(legal)==len(set(legal)) and len(legal)>0
                row=dict(records[i],id=i,variant=name,**metric(base,alt,j,legal));row['intervention_stats']={l:s[j] for l,s in stats.items()};row['legal_indices']=legal;row['policy_logits']=alt[0][j,legal].tolist();row['wdl_logits']=alt[1][j].tolist();row['moves_left']=float(alt[2][j]);rows.append(row)
        save(p,dict(ids=ids,identity=identity,rows=rows,timings=timings));proof.write_text(sha(p)+'\n');print(f'FUNCTIONAL {min(start+len(ids),len(order))}/{len(order)} positions, all {len(VARIANTS)} variants',flush=True)
    save(out/'functional-complete.json',dict(status='complete',positions=len(order),variants=list(VARIANTS)))

def main():
    p=argparse.ArgumentParser();p.add_argument('--selftest',action='store_true');p.add_argument('--stage',choices=['hardware','functional']);p.add_argument('--weights',type=pathlib.Path);p.add_argument('--out',type=pathlib.Path);p.add_argument('--device',default='cuda');p.add_argument('--batch',type=int,default=4);args=p.parse_args();torch.set_num_threads(4);selftest()
    if args.selftest:return
    assert args.batch>=2 and args.batch%2==0;assert args.out and args.weights and args.stage
    args.out.mkdir(parents=True,exist_ok=True)
    if args.device=='cuda' and not torch.cuda.is_available():raise RuntimeError('CUDA unavailable; do not silently substitute CPU')
    torch.manual_seed(20261206);torch.backends.cuda.matmul.allow_tf32=False;torch.backends.cudnn.allow_tf32=False;torch.use_deterministic_algorithms(True)
    ad,boards,records,source=load(args)
    identity=dict(protocol='IART-0b-v1',script=sha(pathlib.Path(__file__)),positions=sha(pathlib.Path(__file__).with_name('positions.json')),network=NET,source=source,torch=torch.__version__,numpy=np.__version__,cuda=torch.version.cuda,device=args.device,batch=args.batch,platform=platform.platform(),gpu=torch.cuda.get_device_name() if args.device=='cuda' else None,variants={k:{str(i):r for i,r in v.items()} for k,v in VARIANTS.items()})
    path=args.out/'manifest.json'
    if path.exists():assert json.loads(path.read_text())==identity,'resume configuration changed'
    else:save(path,identity)
    if args.device=='cuda':
        free,total=torch.cuda.mem_get_info();save(args.out/'gpu.json',dict(free_bytes=free,total_bytes=total,capability=list(torch.cuda.get_device_capability())))
    if args.stage=='hardware':
        qualification(args,ad,boards);hardware(args,ad,boards);save(args.out/'hardware-complete.json',dict(status='complete'))
    else:
        assert (args.out/'intervention-parity.json').exists(),'qualification required';functional(args,ad,boards,records,identity)
if __name__=='__main__':main()
