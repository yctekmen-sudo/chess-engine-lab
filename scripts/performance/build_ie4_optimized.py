#!/usr/bin/env python3
"""Frozen COMP1 builder plus a matched supplementary NNUE training phase.
Original training stays intact; merge its profdata with extra NNUE raw profiles.
No edits to tracked source or build scripts.
"""
import argparse, pathlib, sys, json, re, os, hashlib, shutil
P=pathlib.Path; KIT=P(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('--repo',required=True);p.add_argument('--output',required=True);p.add_argument('--compiler',required=True);p.add_argument('--cc');p.add_argument('--node',required=True);p.add_argument('--certificate',default='');p.add_argument('--module',required=True);p.add_argument('--module-sha',required=True);a=p.parse_args()
root=P(a.repo).resolve();sys.dont_write_bytecode=True;sys.path.insert(0,str(root/'scripts/performance'))
import build_optimized as b
original_stage=b.build_stage; original_flags=b.pgo.cmake_flags; original_train=b.pgo.train
extra=['-DCHESS_LAB_M6_NODE='+a.node]
if a.certificate:
    b.require(a.certificate==a.module_sha,'certificate/module mismatch')
    extra+=['-DCELAB_IE4_CERTIFIED_SHA='+a.certificate,'-DCELAB_IE4_VERIFY=OFF','-DCELAB_IE4_TEST_HOOKS=OFF']
def stage(*args,**kwargs):
    b.pgo.cmake_flags=lambda *x,**y: [*original_flags(*x,**y),*extra]
    try:return original_stage(*args,**kwargs)
    finally:b.pgo.cmake_flags=original_flags
b.build_stage=stage

def function_counts(text):
    # Exact direct function names in LLVM's Itanium (Linux) or MSVC (Windows)
    # mangling; do not count child/lambda symbols containing the same names.
    result={}
    for block in re.split(r'(?m)^  (?=\S)',text):
        header=block.splitlines()[0] if block.strip() else ''
        m=re.fullmatch(r'search\.cpp:_ZN9chess_lab12_GLOBAL__N_19Traversal(4node|11s11_quiesce)E[^:]*:',header)
        w=re.fullmatch(r'search\.cpp:\?(node|s11_quiesce)@Traversal@[^:]*:',header)
        if not (m or w):continue
        k=m.group(1) if m else {'node':'4node','s11_quiesce':'11s11_quiesce'}[w.group(1)]
        c=re.search(r'Function count: (\d+)',block);b.require(c is not None and k not in result,'ambiguous profile count '+k);result[k]=int(c.group(1))
    b.require(set(result)=={'4node','11s11_quiesce'} and all(x>0 for x in result.values()),'missing/untrained shared traversal: '+repr(result));return result

def private_counts(text):
    result={}
    for block in re.split(r'(?m)^  (?=\S)',text):
        header=block.splitlines()[0] if block.strip() else ''
        m=re.fullmatch(r'(?:host\.cpp:)?_ZN9chess_lab6detail10IE4Session(6record|14evaluate_ready)E[^:]*:',header)
        w=re.fullmatch(r'(?:host\.cpp:)?\?(record|evaluate_ready)@IE4Session@detail@chess_lab@@[^:]*:',header)
        if not (m or w):continue
        k=m.group(1) if m else {'record':'6record','evaluate_ready':'14evaluate_ready'}[w.group(1)]
        c=re.search(r'Function count: (\d+)',block);b.require(c is not None and k not in result,'ambiguous private profile count '+k);result[k]=int(c.group(1))
    b.require(set(result)=={'6record','14evaluate_ready'} and all(x>0 for x in result.values()),'untrained private NNUE path: '+repr(result));return result

def mixed_train(build,out,name,tools,data):
    frozen=b.load(KIT/'ie4_nnue_training.json');b.require(data==frozen['original'],'training corpus drift')
    original=original_train(build,out,name,tools,data);dest,exe,env=build
    module=P(a.module).resolve();b.require(b.digest(module)==a.module_sha,'module certificate mismatch')
    cases=frozen['original']['cases']+frozen['sparse'];b.require(len(cases)==54,'NNUE training count mismatch')
    training=out/'training'/'nnue-extra';training.mkdir();raw=training/'raw';raw.mkdir();b.write(training/'corpus.json',cases)
    count=0
    for qs in (False,True):
        for tt_off in (False,True):
            arm=f'nnue-qs{int(qs)}-tt{int(not tt_off)}';local=dict(env);local.update({k:v for k,v in b.pgo.native_env(qs,tt_off=tt_off).items() if k.startswith('CELAB_S')});local['LLVM_PROFILE_FILE']=str(raw/(arm+'-%m-%p.profraw'))
            engine=b.pgo.Engine(exe,local,training/(arm+'-stderr.log'),module)
            try:
                for c in cases:
                    print(f'[IE4 NNUE PGO] {count+1}/216 {arm} {c["id"]}',flush=True)
                    r=engine.search(c['fen'],c['depth']);r.update(id=c['id'],fen=c['fen'],depth=c['depth'],arm=arm,piece_count=sum(ch.isalpha() for ch in c['fen'].split()[0]));b.pgo.append(training/'searches.jsonl',r);count+=1
            finally:engine.close()
            b.require(engine.p.returncode==0,'training engine did not exit normally '+arm)
            b.require(any(x.stat().st_size>0 for x in raw.glob(arm+'-*.profraw')),'missing NNUE profile '+arm)
    paths=sorted(raw.glob('*.profraw'));b.require(count==216 and paths and all(p.stat().st_size>0 for p in paths),'missing supplementary profile')
    merged=out/'training'/('training-'+name+'-mixed.profdata')
    b.command([tools['profdata'],'merge','-o',merged,original,*paths],dest,training/'merge.log',env)
    b.require(merged.stat().st_size>0,'empty mixed profile')
    b.command([tools['profdata'],'show','--all-functions','--counts',merged],dest,training/'profile-show.txt',env)
    show=(training/'profile-show.txt').read_text(errors='replace');counts=function_counts(show)
    private=private_counts(show) if a.certificate else {}
    b.write(training/'inventory.json',dict(searches=count,active_searches=192,sparse_searches=24,original_profile_sha256=b.digest(original),mixed_profile_sha256=b.digest(merged),function_counts=counts,private_counts=private,raw=[dict(path=p.name,bytes=p.stat().st_size,sha256=b.digest(p)) for p in paths],corpus_sha256=b.digest(training/'corpus.json')))
    return merged
b.pgo.train=mixed_train
b.require(P(a.module).is_file() and b.digest(P(a.module))==a.module_sha,'NNUE training module hash mismatch before build')
sys.argv=['build_optimized.py','--output',a.output,'--compiler',a.compiler,'--parallel','2']+(['--cc',a.cc] if a.cc else [])
b.main()
b.require(b.digest(P(a.module))==a.module_sha,'NNUE training module changed during build')
