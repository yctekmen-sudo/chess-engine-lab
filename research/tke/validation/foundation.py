#!/usr/bin/env python3
"""Rebuild and compare exact research sources, with bounded resumable stages."""
import csv,hashlib,json,math,os,pathlib as P,re,shutil,signal,statistics,subprocess as S,sys,time
ROOT=P.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'experiments/qualification'))
from instructions import verify
from baseline_validator import check,sha,read
from layer_policy import split_bytes
REC=read(ROOT/'configs/qualification.json')
MODES={'fp32':('fp32',None),'all16':('defer16','all'),'qkall16':('layerprobe16','qkall'),'qkvall16':('layerprobe16','qkvall')}
BATCHES=(1,8,32,64)
CAPS={'compile':600,'run':600}

def write(p,v):
    t=p.with_name(p.name+'.tmp');t.write_text(json.dumps(v,indent=2,sort_keys=True,allow_nan=False)+'\n');os.replace(t,p)
def tree(p):return {str(f.relative_to(p)):('link:'+os.readlink(f) if f.is_symlink() else sha(f)) for f in sorted(p.rglob('*')) if f.is_symlink() or f.is_file()}
def schedule():
    for i,b in enumerate(BATCHES):
        order=list(MODES) if i%2==0 else list(MODES)[::-1]
        for j,m in enumerate(order):
            for side in (('reference','candidate') if (i+j)%2==0 else ('candidate','reference')):yield m,b,side

def timing(p):
    with p.open(newline='') as f:rows=list(csv.DictReader(f))
    check(len(rows)==5,'timing row coverage');check([int(r['sample']) for r in rows]==list(range(5)),'timing sample identity')
    check(all(int(r['calls'])==4 for r in rows),'timing call count')
    out={k:[float(r[k])/4 for r in rows] for k in ('gpu_ms','wall_ms')}
    check(all(math.isfinite(v) and v>0 for values in out.values() for v in values),'invalid timing')
    return {k:statistics.median(v) for k,v in out.items()}

def check_outputs(d,mode,b):
    exp=REC['predictions'][f'{mode}-b{b}']; got={n:sha(d/(n+'.bin')) for n in ('policy','wdl','mlh')};check(exp==got,'historical prediction mismatch '+mode+str(b));return got

def check_log(s,mode,b):
    count=512 if b<=8 else 64
    check('deterministic replay' in s and f'batch={b} positions={count}' in s,'missing replay or coverage')
    if mode=='fp32':check('PASS native FP32' in s and 'PASS native synthetic GEMM' in s,'missing FP32 controls')
    else:
        check(all(x in s for x in ('PASS native E4M3','PASS native FP8 GEMM/GEMV','PASS deferred rounding controls','mixed output and normalization controls','accumulator=16 ','policy='+MODES[mode][1]+' deterministic replay')),'missing FP8 policy/control')
        if mode in ('qkall16','qkvall16'):
            check(all(x in s for x in ('PASS native synthetic GEMM','PASS native final mixed-input GEMM control','PASS native attention component controls','PASS native QKV half storage and attention controls','executed_half_mask=32767\n')),'missing layer controls')
            m=re.search(r'engine_scratch_bytes=(\d+) split_qkv_bytes=(\d+)',s);check(m and int(m[1])>0 and int(m[2])==split_bytes(mode,b) and 'final_fp32_parameter_bytes=' not in s,'wrong allocation')

def main(work):
    work=work.resolve();work.mkdir(parents=True,exist_ok=True);out=work/'evidence';out.mkdir(exist_ok=True);build=work/'build';build.mkdir(exist_ok=True)
    prior=P.Path.home()/'celab-tke0a2e2i-v1';private=P.Path.home()/'celab-tke0a2b-v1/local';tool=P.Path.home()/'celab-tke-cuda0-v1';tk=tool/'cuda-12.9.1';cut=tool/'cutlass-4.2.1';nvcc=tk/'bin/nvcc';cuobj=tk/'bin/cuobjdump';inp=prior/'inputs/s0'
    os.environ['PATH']=str(tk/'bin')+':'+os.environ['PATH'];os.environ['CUDA_HOME']=str(tk)
    protocol=sha(ROOT/'configs/qualification.json');ledgerpath=out/'budget.json';ledger=read(ledgerpath) if ledgerpath.exists() else {'protocol':protocol,'caps':CAPS,'used':{k:0. for k in CAPS},'active':None,'attempts':[]}
    check(ledger['protocol']==protocol and ledger['caps']==CAPS,'budget identity changed')
    if ledger['active']:
        a=ledger['active'];ledger['used'][a['cat']]+=max(0,time.time()-a['wall']);ledger['attempts'].append({'label':a['label'],'recovered_interruption':True});ledger['active']=None
    write(ledgerpath,ledger);active=None
    def remaining():return CAPS[active[0]]-ledger['used'][active[0]]-(time.monotonic()-active[1]) if active else 60
    def cmd(args,log=None):
        args=list(map(str,args));check(remaining()>0,'budget exhausted');print('+',repr(args),flush=True)
        with (out/'commands.log').open('a') as f:f.write(repr(args)+'\n')
        p=S.Popen(args,cwd=work,stdout=S.PIPE,stderr=S.PIPE,start_new_session=True)
        try:o,e=p.communicate(timeout=remaining())
        except BaseException:
            try:os.killpg(p.pid,signal.SIGTERM);o,e=p.communicate(timeout=3)
            except S.TimeoutExpired:os.killpg(p.pid,signal.SIGKILL);o,e=p.communicate()
            if log:log.write_bytes(o+b'\n'+e)
            raise
        if log:log.write_bytes(o+b'\n'+e)
        check(p.returncode==0,'command failed: '+str(log or args[0]));return o.decode(errors='replace')
    def bounded(cat,label,fn):
        nonlocal active
        check(ledger['used'][cat]<CAPS[cat],'cumulative cap exhausted');active=(cat,time.monotonic());ledger['active']={'cat':cat,'label':label,'wall':time.time()};write(ledgerpath,ledger);ok=False
        try:r=fn();check(remaining()>=0,'budget exhausted');ok=True;return r
        finally:
            elapsed=time.monotonic()-active[1];ledger['used'][cat]+=elapsed;ledger['attempts'].append({'label':label,'cat':cat,'seconds':elapsed,'success':ok});active=None;ledger['active']=None;write(ledgerpath,ledger)
    def checkpoint(label,fn):
        mark=out/(label+'.json')
        if mark.exists():
            saved=read(mark);check(saved['protocol']==protocol,'checkpoint protocol changed');check(all(sha(work/n)==v for n,v in saved['files'].items()),'checkpoint corruption '+label);return saved['result']
        paths,result=fn();write(mark,{'protocol':protocol,'files':{str(p.relative_to(work)):sha(p) for p in paths},'result':result});return result
    def preflight():
        check(shutil.disk_usage(work).free>=7*1024**3,'require 7 GiB free')
        for n,h in REC['source_sha256'].items():check(sha(ROOT/n)==h,'preserved source differs '+n)
        for rel,expected in REC['toolchain_trees'].items():check(tree(tool/rel)==expected,'qualified toolchain tree changed '+rel)
        check(sha(tool/'smoke-repair1')==REC['smoke_sha256'],'toolchain smoke binary changed')
        check(cmd(['git','-C',cut,'rev-parse','HEAD']).strip()==REC['identity']['cutlass_commit'] and not cmd(['git','-C',cut,'status','--porcelain']).strip(),'CUTLASS identity changed')
        check(cmd([nvcc,'--version'])==REC['identity']['nvcc'] and cmd(['g++','--version'])==REC['identity']['host_compiler'],'compiler changed')
        check(cmd(['nvidia-smi','--query-gpu=name,driver_version','--format=csv,noheader']).strip()==REC['identity']['environment']['gpu_driver'],'GPU changed')
        for name,h in REC['binaries'].items():check(sha(prior/'build'/name)==h,'sealed binary changed '+name)
        for n,h in REC['private_export_files'].items():check(sha(private/n)==h,'private export changed '+n)
        for n,h in REC['input_files'].items():check(sha(prior/n)==h,'input changed '+n)
        for n in REC['private_export_files']:
            if '/' not in n and n not in ('planes.bin','teacher-policy.bin','teacher-wdl.bin','teacher-mlh.bin'):
                check((inp/n).is_symlink() and (inp/n).resolve()==(private/n).resolve(),'input link mismatch '+n)
        cmd(['nvidia-smi'],out/'gpu-start.txt');write(out/'preflight.json',{'source_files':len(REC['source_sha256']),'export_files':len(REC['private_export_files']),'binaries':REC['binaries'],'input_files':REC['input_files'],'toolchain_verified':True,'native_only':True})
    def compile_one(m):
        source={'fp32':'native32.cu','defer16':'native8.cu','layerprobe16':'layers8.cu'}[m];exe=build/m;tmp=build/(m+'.tmp');log=out/(m+'-compile.log')
        flags=[] if m=='fp32' else ['-DACC_BITS=16']
        cmd([nvcc,'-std=c++17','-O3','--expt-relaxed-constexpr','-gencode','arch=compute_89,code=[sm_89,compute_89]','-Xptxas=-v','-cudart=static','-I'+str(cut/'include'),*flags,ROOT/'native'/source,'-o',tmp],log);os.replace(tmp,exe)
        ptx=out/(m+'.ptx');sass=out/(m+'.sass');cmd([cuobj,'--dump-ptx',exe],ptx);cmd([cuobj,'--dump-sass',exe],sass)
        audit=verify(m,ptx.read_text(),sass.read_text());check(m=='fp32' or audit['ptx_mma']==audit['sass_qmma']==336,'static FP8 instruction count changed');return [exe,log,ptx,sass],{'audit':audit,'exe_sha256':sha(exe)}
    def native_one(mode,b,side):
        key=f'{side}-{mode}-b{b}';d=work/'local'/key;d.mkdir(parents=True,exist_ok=True);binary,policy=MODES[mode];exe=(build if side=='candidate' else prior/'build')/binary;log=out/(key+'.log')
        # Timing path identical; candidate QK B8 also captures full historical trace fingerprints.
        trace=side=='candidate' and mode=='qkall16' and b==8
        cmd([exe,inp,d,b,int(trace)]+([policy] if policy else []),log);check_log(log.read_text(),mode,b);hashes=check_outputs(d,mode,b);tm=timing(d/'timing.csv')
        traces={}
        if trace:
            # Exact historical trace hashes are part of the pinned record.
            expected=REC['qkall_b8_traces'];traces={p.name:sha(p) for p in (d/'trace').glob('*.bin')};check(traces==expected,'historical trace mismatch')
        shutil.copyfile(d/'timing.csv',out/(key+'-timing.csv'))
        paths=[log,out/(key+'-timing.csv'),d/'timing.csv']+[d/(n+'.bin') for n in hashes]+list((d/'trace').glob('*.bin'))
        return paths,{'hashes':hashes,'timing':tm,'trace_hashes':traces,'binary_sha256':sha(exe),'count':512 if b<=8 else 64}
    try:
        bounded('compile','preflight',preflight)
        for m in ('fp32','defer16','layerprobe16'):bounded('compile','build '+m,lambda m=m:checkpoint('compiled-'+m,lambda:compile_one(m)))
        results={}
        for mode,b,side in schedule():
            key=f'{side}-{mode}-b{b}';results[key]=bounded('run',key,lambda mode=mode,b=b,side=side:checkpoint(key,lambda:native_one(mode,b,side)))
        paired=[]
        for mode in MODES:
            for b in BATCHES:
                a=results[f'reference-{mode}-b{b}'];c=results[f'candidate-{mode}-b{b}'];check(a['hashes']==c['hashes'],'paired prediction mismatch')
                paired.append({'mode':mode,'batch':b,'reference':a['timing'],'candidate':c['timing'],'gpu_speedup':a['timing']['gpu_ms']/c['timing']['gpu_ms'],'wall_speedup':a['timing']['wall_ms']/c['timing']['wall_ms']})
        cmd(['nvidia-smi'],out/'gpu-end.txt');write(out/'comparison.json',{'pairs':paired,'configurations':len(results),'prediction_hash_checks':3*len(results),'positions_before_replay':sum(x['count'] for x in results.values()),'timing_observations':5*len(results),'timing_policy':'report paired differences for review; no automatic timing approval','results':results});write(out/'validation-completion.json',{'status':'complete','budget':ledger['used']});(out/'failure.txt').unlink(missing_ok=True)
    except BaseException as e:
        (out/'failure.txt').write_text(repr(e)+'\n');write(out/'validation-completion.json',{'status':'partial','reason':repr(e),'budget':ledger['used']});raise
if __name__=='__main__':main(P.Path(sys.argv[1]))
