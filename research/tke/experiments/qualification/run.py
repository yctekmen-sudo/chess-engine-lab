#!/usr/bin/env python3
"""Isolated native benchmark supervisor. No Python matrix computation."""
import hashlib,json,os,pathlib as P,subprocess as S,sys,time,signal,traceback,zipfile,shutil
from baseline_validator import check,sha,read,verify_zip
KIT=P.Path(__file__).resolve().parent;cfg=read(KIT/'config.json')
WORK=P.Path(sys.argv[1]).resolve(); DOWNLOADS=P.Path(sys.argv[2]).resolve(); TOOL=P.Path(sys.argv[3]).resolve(); QUAL=P.Path(sys.argv[4]).resolve()
OUT=WORK/'evidence'; BUILD=WORK/'build'; OUT.mkdir(exist_ok=True);BUILD.mkdir(exist_ok=True);(OUT/'build').mkdir(exist_ok=True);(OUT/'groups').mkdir(exist_ok=True)
CATS={'compile':cfg['compile_cap_seconds'],'run':cfg['run_cap_seconds']}
REQUEST=sys.argv[5] if len(sys.argv)>5 else 'resume';check(REQUEST=='resume','qualification supports resume only')

def atomic(p,v):
    t=p.with_name(p.name+'.tmp');t.write_text(json.dumps(v,indent=2,sort_keys=True,allow_nan=False)+'\n');os.replace(t,p)

def tree(p):return {str(f.relative_to(p)):('link:'+os.readlink(f) if f.is_symlink() else sha(f)) for f in sorted(p.rglob('*')) if f.is_symlink() or f.is_file()}

ledgerfile=OUT/'budget.json'; protocol=sha(KIT/'fingerprints.sha256')
if ledgerfile.exists():
    ledger=read(ledgerfile);check(ledger['protocol']==protocol and ledger['caps']==CATS,'resume identity differs')
else:ledger={'protocol':protocol,'caps':CATS,'used':{k:0.0 for k in CATS},'attempts':[],'active':None}
PRIOR=WORK.parent/'celab-tke0a2e2h2-v1'
PRIVATE=WORK.parent/'celab-tke0a2b-v1'/'local'
check(PRIOR.is_dir() and PRIVATE.is_dir(),'missing accepted prior workspace')
if ledger['active']:
    a=ledger['active'];ledger['used'][a['category']]+=max(0,time.time()-a['wall']);ledger['attempts'].append({'category':a['category'],'label':a['label'],'unclean_recovery':True});ledger['active']=None
atomic(ledgerfile,ledger)
active=None

def remaining():
    if active is None:return 60.0
    cat,_,t=active;return CATS[cat]-ledger['used'][cat]-(time.monotonic()-t)

def bounded(category,label,fn):
    global active
    check(active is None,'nested stage');check(ledger['used'][category]<CATS[category],category+' cumulative cap exhausted')
    active=(category,label,time.monotonic());ledger['active']={'category':category,'label':label,'wall':time.time()};atomic(ledgerfile,ledger)
    ok=False
    try:
        ret=fn();check(remaining()>=0,category+' budget exhausted');ok=True;return ret
    finally:
        elapsed=time.monotonic()-active[2];ledger['used'][category]+=elapsed;ledger['attempts'].append({'category':category,'label':label,'seconds':elapsed,'success':ok});ledger['active']=None;active=None;atomic(ledgerfile,ledger)

def cmd(args,log=None,allow_failure=False):
    args=list(map(str,args));check(remaining()>0,'budget exhausted');print('+',repr(args),flush=True)
    with (OUT/'commands.log').open('a') as f:f.write(repr(args)+'\n')
    p=S.Popen(args,cwd=WORK,stdout=S.PIPE,stderr=S.PIPE,start_new_session=True)
    try:o,e=p.communicate(timeout=remaining())
    except BaseException:
        try:os.killpg(p.pid,signal.SIGTERM);o,e=p.communicate(timeout=3)
        except S.TimeoutExpired:os.killpg(p.pid,signal.SIGKILL);o,e=p.communicate()
        if log:log.write_bytes(o+b'\n'+e)
        raise
    if log:log.write_bytes(o+b'\n'+e)
    else:
        with (OUT/'commands.log').open('ab') as f:f.write(o+e)
    with (OUT/'commands.log').open('a') as f:f.write('exit='+str(p.returncode)+' '+repr(args)+'\n')
    if not allow_failure:check(p.returncode==0,'command failed: '+str(args[0])+'; see '+str(log or OUT/'commands.log'))
    return o.decode('utf-8',errors='replace'),e.decode('utf-8',errors='replace'),p.returncode

# Exact toolchain trees and qualified teacher fingerprints, inherited from CUDA-0.
def verify_env(prior):
    with zipfile.ZipFile(KIT/'cuda0-evidence.zip') as z:
        expected=json.loads(z.read('environment-after.json'))
    py=QUAL/'.venv/bin/python';check(py.is_file(),'missing qualified teacher Python')
    freeze=cmd([py,'-m','pip','freeze'])[0];check(hashlib.sha256(freeze.encode()).hexdigest()==expected['freeze_sha256'],'teacher packages changed')
    src=P.Path(cmd([py,'-c','import importlib.util; print(importlib.util.find_spec("chessformer_lens").origin)'])[0].strip()).parent
    check({n:sha(src/n) for n in expected['adapter_sources']}==expected['adapter_sources'],'teacher adapter changed')
    check({n:sha(QUAL/'evidence'/n) for n in expected['qualification']}==expected['qualification'],'teacher qualification changed')
    gpu=cmd(['nvidia-smi','--query-gpu=name,driver_version','--format=csv,noheader'])[0].strip();check(gpu==expected['gpu_driver'],'GPU/driver changed: '+gpu)
    return expected

def preflight():
    check(sha(WEIGHTS)==cfg['teacher_sha256'],'teacher weights mismatch')
    for name,h in cfg['prior'].items():
        check(sha(KIT/name)==h,'prior archive changed')
        with zipfile.ZipFile(KIT/name) as z:verify_zip(z,'manifest.json')
    check(read(KIT/'prior/completion.json')['status']=='complete','prior native reference not complete')
    prior_manifest=read(KIT/'prior/manifest.json')
    for n in ('native32.cu','native8.cu','layers8.cu','main_layers.inc','main8.inc'):
        check(sha(KIT/n)==prior_manifest['protocol/'+n],'native source differs: '+n)
    for n in ('completion.json','export.json','positions.json','weight-parity.json','compiled-fp32.json','compiled-defer16.json','compiled-layerprobe16.json','identity.json'):
        check(sha(KIT/'prior'/n)==prior_manifest[n],'prior evidence fingerprint mismatch: '+n)
    # Completion and budget records can change during a later preflight. The sealed
    # bundled archive establishes provenance; only reused compiled artifacts are hard gates.
    for n in ('compiled-fp32.json','compiled-defer16.json','compiled-layerprobe16.json'):
        check(sha(PRIOR/'evidence'/n)==prior_manifest[n],'local compiled record changed '+n)
    atomic(OUT/'prior-metadata-observation.json',{n:{'sealed':prior_manifest[n],'live':sha(PRIOR/'evidence'/n) if (PRIOR/'evidence'/n).is_file() else None} for n in ('completion.json','comparison.json','budget.json')})
    with zipfile.ZipFile(KIT/'cuda0-evidence.zip') as z:
        check(json.loads(z.read('completion.json'))['status']=='complete','CUDA-0 not complete')
        for name in ('03-toolkit.json','04-cutlass.json'):
            rec=json.loads(z.read(name))
            for root,expected in rec['fingerprints']['trees'].items():check(tree(TOOL/root)==expected,'qualified tree changed: '+root)
        expected_exe=json.loads(z.read('07-smoke.json'))['fingerprints']['files']['smoke-repair1'];check(sha(TOOL/'smoke-repair1')==expected_exe,'smoke executable changed')
    check(cmd(['git','-C',CUT,'rev-parse','HEAD'])[0].strip()==cfg['cutlass_commit'],'CUTLASS commit mismatch')
    check(not cmd(['git','-C',CUT,'status','--porcelain'])[0].strip(),'CUTLASS checkout changed')
    version=cmd([NVCC,'--version'])[0];check('V12.9.86' in version,'NVCC version mismatch')
    host=cmd(['g++','--version'])[0]
    prior_identity=read(KIT/'prior/identity.json');check(host==prior_identity['host_compiler'] and version==prior_identity['nvcc'],'compiler differs from All16 build')
    identity={'weights_sha256':sha(WEIGHTS),'environment':verify_env(None),'nvcc':version,'host_compiler':host,'cutlass_commit':cfg['cutlass_commit'],'protocol':protocol,'toolchain':str(TOOL)}
    old=OUT/'identity.json';check(not old.exists() or read(old)==identity,'resume identity changed');atomic(old,identity)
    cmd(['nvidia-smi'],OUT/'nvidia-smi-start.txt',True)
    # A nonempty compute process listing is not always reliable under WSL.
    cmd(['nvidia-smi','--query-compute-apps=pid,process_name,used_gpu_memory','--format=csv'],OUT/'gpu-processes-start.txt',True)
    check(shutil.disk_usage(WORK).free>=10*1024**3,'insufficient free disk space (10 GiB required)')

net='BT4-1024x15x32h-swa-6147500.pb.gz'
paths=[P.Path(os.environ['IART0B_WEIGHTS'])] if os.environ.get('IART0B_WEIGHTS') else [P.Path(os.environ.get('IART0_V1_WORK',P.Path.home()/'celab-iart0-v1'))/'weights'/net,P.Path(os.environ.get('IART0_V2_WORK',P.Path.home()/'celab-iart0-v2'))/'weights'/net,P.Path.home()/'.cache/chessformer_lens'/net]
WEIGHTS=next((p for p in paths if p.is_file()),paths[0])
TK=TOOL/'cuda-12.9.1'; CUT=TOOL/'cutlass-4.2.1'; NVCC=TK/'bin/nvcc'; CUOBJ=TK/'bin/cuobjdump'
os.environ['PATH']=str(TK/'bin')+':'+os.environ['PATH'];os.environ['CUDA_HOME']=str(TK)

# Checkpoint each completed stage using exact file hashes; private files never enter evidence.
def checkpoint(name,files,action):
    marker=OUT/(name+'.json')
    if marker.exists():
        saved=read(marker);check(saved['protocol']==protocol,'checkpoint identity changed')
        for p,h in saved['files'].items():check(sha(WORK/p)==h,'checkpoint corrupt: '+p)
        return
    action();paths=files();check(paths,'no checkpoint files');atomic(marker,{'protocol':protocol,'files':{str(p.relative_to(WORK)):sha(p) for p in sorted(paths)}})
from qualification_policy import MODES,BATCHES,SHARDS,schedule,label
from layer_policy import POLICIES,MASKS,split_bytes
BINARIES=('fp32','defer16','layerprobe16')
def compile_native(mode):
    prior=read(KIT/'prior'/('compiled-'+mode+'.json'))['files']
    for name,h in prior.items():
        src=PRIOR/name;check(sha(src)==h,'prior binary artifact changed '+name)
        dst=WORK/name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst);check(sha(dst)==h,'copy mismatch '+name)
    from instructions import verify
    atomic(OUT/('instructions-'+mode+'.json'),verify(mode,(OUT/'build'/(mode+'.ptx')).read_text(),(OUT/'build'/(mode+'.sass')).read_text()))
def export():
    old=read(KIT/'prior/export.json');check(old['positions']==512 and old['teacher_replay'] and old['teacher_capture_parity'],'teacher export coverage')
    check(old['teacher_sha256']==cfg['teacher_sha256'],'teacher hash mismatch')
    for name,h in old['files'].items():check(sha(PRIVATE/name)==h,'prior private operand changed: '+name)
    atomic(OUT/'reuse.json',{'source':str(PRIVATE),'files_verified':len(old['files']),'prior_archive':read(KIT/'prior/archive.json')})
def prepare():
    cmd([QUAL/'.venv/bin/python','-u',KIT/'prepare_holdout.py',WORK,PRIVATE,WEIGHTS],OUT/'holdout-preparation.log')
def preparation_files():
    return [OUT/'positions.json',OUT/'holdout.json',OUT/'holdout-provenance.json',OUT/'holdout-preparation.log']+[OUT/f'holdout-teacher-s{i}.json' for i in SHARDS]+[p for i in SHARDS for p in (WORK/'inputs'/f's{i}').rglob('*.bin') if not p.is_symlink()]
def check_links():
    old=read(KIT/'prior/export.json')['files']
    names=[n for n in old if '/' not in n and n not in ('planes.bin','teacher-policy.bin','teacher-wdl.bin','teacher-mlh.bin')]
    for i in SHARDS:
        d=WORK/'inputs'/f's{i}'
        for n in names:check((d/n).is_symlink() and (d/n).resolve()==(PRIVATE/n).resolve(),'wrong private weight link '+n)
def native(shard,mode,batch):
    key=label(shard,mode,batch);d=WORK/'local'/f's{shard}'/f'{mode}-b{batch}';d.mkdir(parents=True,exist_ok=True)
    binary='fp32' if mode=='fp32' else 'layerprobe16' if mode in MASKS else 'defer16'
    args=[BUILD/binary,WORK/'inputs'/f's{shard}',d,str(batch),str(int(batch==8 and shard==0))]
    if mode in POLICIES:args.append(POLICIES[mode])
    cmd(args,OUT/(key+'.log'))
    log=(OUT/(key+'.log')).read_text();check('deterministic replay' in log and ('PASS native FP32' if mode=='fp32' else 'PASS native E4M3') in log,'missing native pass')
    check(('PASS native synthetic GEMM' if mode=='fp32' else 'PASS native FP8 GEMM/GEMV') in log,'missing native control pass')
    count=512 if batch<=8 else 64
    check(f'batch={batch} positions={count}' in log,'native count mismatch')
    if mode in POLICIES:check('accumulator=16 ' in log and 'mixed output and normalization controls' in log and 'policy='+POLICIES[mode] in log,'mixed policy/control mismatch')
    if binary!='fp32':check('PASS deferred rounding controls' in log,'missing deferred rounding controls')
    if binary=='layerprobe16':
        check(all(x in log for x in ('PASS native synthetic GEMM','PASS native final mixed-input GEMM control','PASS native attention component controls','PASS native QKV half storage and attention controls')),'missing layer controls')
        import re
        m=re.search(r'engine_scratch_bytes=(\d+) split_qkv_bytes=(\d+)',log)
        check(m and int(m[2])==split_bytes(mode,batch) and int(m[1])>0,'wrong split allocation')
        check(f'executed_half_mask={MASKS[mode]}\n' in log,'wrong executed layer mask')
        check('final_fp32_parameter_bytes=' not in log,'unexpected FP32 parameter allocation')
def native_files(shard,mode,b):
    d=WORK/'local'/f's{shard}'/f'{mode}-b{b}'
    return list(d.rglob('*.bin'))+[d/'timing.csv',OUT/(label(shard,mode,b)+'.log')]
def pack(ok,reason):
    atomic(OUT/'completion.json',{'status':'complete' if ok else 'partial','reason':reason,'baseline_main':cfg['baseline_main'],'observed_main':cfg['observed_main'],'budget':ledger['used'],'stage':'TKE-0a.2e.2I / independent numerical qualification','completed_stages':[x for x in ['compiled-'+m for m in BINARIES]+['exported','holdout-prepared']+[label(*t) for t in schedule()] if (OUT/(x+'.json')).exists()]})
    name='TKE0a2e2i-v1-'+('evidence' if ok else 'partial-evidence')+'.zip';dest=DOWNLOADS/name;tmp=DOWNLOADS/(name+'.tmp');manifest={}
    with zipfile.ZipFile(tmp,'w',zipfile.ZIP_DEFLATED,compresslevel=5) as z:
        for root,prefix in ((OUT,''),(KIT,'protocol/')):
            for p in sorted(root.rglob('*')):
                if not p.is_file() or p.name.endswith('.tmp') or '__pycache__' in p.parts:continue
                n=prefix+str(p.relative_to(root));z.write(p,n);manifest[n]=sha(p)
        z.writestr('manifest.json',json.dumps(manifest,indent=2,sort_keys=True)+'\n')
    os.replace(tmp,dest);print('Evidence:',dest,flush=True)
ok=False;reason='unknown'
try:
    bounded('compile','preflight',preflight)
    for mode in BINARIES:
        bounded('compile','reuse '+mode,lambda mode=mode:checkpoint('compiled-'+mode,lambda:[BUILD/mode]+list((OUT/'build').glob(mode+'*'))+[OUT/('instructions-'+mode+'.json')],lambda:compile_native(mode)))
    bounded('run','prior export verification',export)
    checkpoint('exported',lambda:[OUT/'reuse.json'],lambda:None)
    bounded('run','holdout teacher and plane preparation',lambda:checkpoint('holdout-prepared',preparation_files,prepare))
    check_links()
    atomic(OUT/'schedule.json',[{'shard':i,'mode':m,'batch':b} for i,m,b in schedule()])
    for shard,mode,batch in schedule():
        bounded('run',label(shard,mode,batch),lambda shard=shard,mode=mode,batch=batch:checkpoint(label(shard,mode,batch),lambda:native_files(shard,mode,batch),lambda:native(shard,mode,batch)))
    bounded('run','independent corpus validation',lambda:cmd([QUAL/'.venv/bin/python','-u',KIT/'validate.py',WORK,PRIVATE],OUT/'validation.log'))
    bounded('compile','final teacher verification',lambda:atomic(OUT/'environment-after.json',verify_env(None)))
    cmd(['nvidia-smi'],OUT/'nvidia-smi-end.txt',True)
    (OUT/'failure.txt').unlink(missing_ok=True);ok=True;reason='complete'
except BaseException as e:
    reason=f'{type(e).__name__}: {e}';traceback.print_exc();(OUT/'failure.txt').write_text(reason+'\n'+traceback.format_exc())
finally:pack(ok,reason)
sys.exit(0 if ok else 1)
