"""Offline regression using H2's authenticated outputs. No new inference."""
import ast,hashlib,json,math,pathlib as P,sys,tempfile,zipfile,collections,types
import numpy as np
import h2_validator as h
from baseline_validator import check,read,sha,verify_zip
from qualification_policy import MODES,BATCHES,SHARDS,schedule,label
from layer_policy import POLICIES,MASKS,split_bytes,scratch_delta
from prepare_holdout import FEN
from instructions import verify
from validate import category_summary
KIT=P.Path(__file__).resolve().parent

def near(a,b):
    if isinstance(a,dict):return isinstance(b,dict) and a.keys()==b.keys() and all(near(a[k],b[k]) for k in a)
    if isinstance(a,list):return isinstance(b,list) and len(a)==len(b) and all(near(x,y) for x,y in zip(a,b))
    if isinstance(a,float):return isinstance(b,(float,int)) and math.isclose(a,b,rel_tol=1e-10,abs_tol=1e-12)
    return a==b

def main(archive):
    with zipfile.ZipFile(archive) as z:
        manifest=verify_zip(z);check(manifest==read(KIT/'prior/manifest.json'),'sealed H2 manifest differs');check(len(manifest)==285,'manifest count')
        for p in (KIT/'prior').iterdir():
            if p.name in manifest:check(sha(p)==manifest[p.name],'historical archive mismatch '+p.name)
        for name in ('fp32','defer16','layerprobe16'):
            verify(name,z.read('build/'+name+'.ptx').decode(),z.read('build/'+name+'.sass').decode())
        ref={n:np.frombuffer(z.read('teacher-'+n+'.bin'),dtype='<f4').reshape(512,w).astype(np.float64) for n,w in h.WIDTH.items()};old=read(KIT/'prior/positions.json');report=json.loads(z.read('comparison.json'))
        for b in BATCHES:
            count=512 if b<=8 else 64
            for m in MODES:
                k=f'{m}-b{b}';got={n:np.frombuffer(z.read(k+'-'+n+'.bin'),dtype='<f4').reshape(count,w).astype(np.float64) for n,w in h.WIDTH.items()};cp=h.compare_pred(h.subset(ref,count),got,old[:count]);check(near(cp,report['batches'][k]['vs_teacher']),'historical metrics differ '+k)
                rs=[dict(r,material_band='endgame' if r['pieces']<=12 else 'other',side=r['fen'].split()[1]) for r in old[:count]];a=category_summary(cp['positions'],rs);check(sum(v['count'] for k,v in a.items() if k.startswith('material_band:'))==count,'category coverage')
        print('PASS 20 historical prediction metrics and category counts')
        # Exercise the actual run.native function body without launching a binary.
        node=next(n for n in ast.parse((KIT/'run.py').read_text()).body if isinstance(n,ast.FunctionDef) and n.name=='native');code=compile(ast.Module(body=[node],type_ignores=[]),'native extracted','exec')
        with tempfile.TemporaryDirectory() as td:
            w=P.Path(td);o=w/'evidence';o.mkdir();calls=[]
            def cmd(args,log):
                calls.append(args);m=next(m for m in MODES if log.name.split('-')[1]==m);b=int(args[3]);log.write_bytes(z.read(f'{m}-b{b}.log'))
            ns={'WORK':w,'OUT':o,'BUILD':w/'build','cmd':cmd,'check':check,'label':label,'MASKS':MASKS,'POLICIES':POLICIES,'split_bytes':split_bytes};exec(code,ns)
            jobs=list(schedule());check(len(jobs)==len(set(jobs))==80,'schedule coverage')
            for s,m,b in jobs:ns['native'](s,m,b)
            check(len(calls)==80 and sum(int(a[4]) for a in calls)==5,'trace scheduling')
            for a,(s,m,b) in zip(calls,jobs):
                check(str(a[1]).endswith('/inputs/s'+str(s)) and a[3]==str(b),'incorrect shard args')
                check(a[0].name==('fp32' if m=='fp32' else 'layerprobe16' if m in MASKS else 'defer16'),'wrong qualified executable')
            print('PASS 80 mocked native paths using actual H2 logs')
        original=read(KIT/'prior/original-positions.json')['records'];check(all(FEN.fullmatch(r['root_fen']) for r in original),'FEN regex historical root coverage');check([r[k] for r in original for k in ('parent_fen','child_fen')]==[r['fen'] for r in old],'historical source identity');print('PASS 256 historical root FENs and exact trajectory endpoints')
        check(sum(512 if b<=8 else 64 for s,m,b in jobs)==23040,'evaluation count')
        check(sum(1 for s,m,b in jobs if s==0 and b==8)==5,'trace coverage')
        print('PASS 285 archived digests, 3 native instruction audits, schedule counts')
if __name__=='__main__':main(sys.argv[1])
