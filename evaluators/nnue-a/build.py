#!/usr/bin/env python3
"""Opt-in local build of the accepted E3 NNUE A evaluator. No implicit downloads in CELab builds."""
import argparse, json, os, pathlib, platform, shutil, subprocess, sys, urllib.request
sys.dont_write_bytecode=True
from support import sha, run_visible, windows_toolchain
from verify import verify
P=pathlib.Path
HERE=P(__file__).resolve().parent
UP='edcd97e998b0299f952786c68fe37f04a7ed7f0d'
NET='nn-04cf2b4ed1da.nnue'
NET_SHA='04cf2b4ed1da5af054bbba92d559b43d41be8fdbc174b63a4bdaaec140a465c2'
MODULE='org.chesslab.experimental.e3.nnueprobe'

def require(condition,message):
    if not condition: raise RuntimeError(message)

def engine_config(engine,lib):
    return {'path':str(engine.resolve()),'kind':'chesslab','sha256':sha(engine),'args':[str(lib.resolve())],
            'options':{'Hash':'16','MultiPV':'1','NumericTT':'true'}}

def check_platform():
    require(platform.machine().lower() in ('amd64','x86_64'), 'NNUE A requires x86-64 with AVX2')
    if os.name=='nt':
        import ctypes
        require(bool(ctypes.windll.kernel32.IsProcessorFeaturePresent(40)), 'Windows reports AVX2 unavailable')
    elif sys.platform=='linux':
        flags=[l.split(':',1)[1].split() for l in P('/proc/cpuinfo').read_text().splitlines() if l.startswith('flags') and ':' in l]
        require(bool(flags) and all('avx2' in x for x in flags),'Linux reports AVX2 unavailable')
    else: raise RuntimeError('Only native Windows x64 and Linux x86-64 are supported')

def build(repo,out,engine,timeout=900,network_file=None,certify_engine=False):
    repo, out, engine=map(lambda x:P(x).resolve(),(repo,out,engine))
    require(engine.is_file(),'Build CELab chess_lab_uci first: '+str(engine))
    require((repo/'engine/include/chess_lab/chess_eval_abi_v2.h').is_file(),'CELab ABI v2 header not found')
    check_platform()
    out.mkdir(parents=True,exist_ok=False)
    env={k:v for k,v in os.environ.items() if not k.upper().startswith('CELAB_')}
    if os.name=='nt':env=windows_toolchain(env,out,out)
    def run(args,cwd=None):
        args=list(map(str,args)); args[0]=shutil.which(args[0],path=env.get('PATH','')) or args[0]
        run_visible(args,cwd,env,out/'commands.log',timeout=timeout)
    def get(args,cwd):return subprocess.check_output(list(map(str,args)),cwd=cwd,env=env,timeout=60,text=True).strip()
    up=out/'probe';net=out/NET
    run(['git','clone','--no-checkout','https://github.com/dshawul/nnue-probe.git',up]);run(['git','checkout','--detach',UP],up)
    require(get(['git','rev-parse','HEAD'],up)==UP,'NNUE Probe revision mismatch')
    require((up/'LICENSE').is_file(),'Upstream license missing')
    shutil.copyfile(up/'LICENSE',out/'NNUE-PROBE-LICENSE')
    if network_file:
        shutil.copyfile(P(network_file).resolve(),net)
    else:
        for base in ('https://tests.stockfishchess.org/api/nn/','https://raw.githubusercontent.com/official-stockfish/networks/master/'):
            try:
                print('[NNUE A] Downloading '+base+NET,flush=True)
                with urllib.request.urlopen(base+NET,timeout=90) as f,net.open('wb') as g:shutil.copyfileobj(f,g)
                if net.stat().st_size==21022697 and sha(net)==NET_SHA:break
                print('[NNUE A] Unexpected network bytes; trying next source',flush=True)
            except Exception as e:print('[NNUE A] Download failed:',e,flush=True)
    require(net.is_file() and net.stat().st_size==21022697 and sha(net)==NET_SHA,'Pinned network SHA-256/size mismatch')
    src=up/'src/nnue.cpp';s=src.read_text();old='bool success = verify_net(evalData, size);'
    require(s.count(old)==1,'Upstream initialization anchor mismatch')
    src.write_text(s.replace(old,'bool success = evalData && verify_net(evalData, size);')+'\nextern "C" bool celab_load_network(const char* p) { return load_eval_file(p); }\n')
    with src.open("a",encoding="utf8") as f: f.write('\nextern "C" void celab_ie4_refresh(int player,int* pcs,int* sq,NNUEdata* frame) { Position p{}; p.player=player; p.pieces=pcs; p.squares=sq; p.nnue[0]=frame; refresh_accumulator(&p); }\nextern "C" bool celab_ie4_update(int player,int* pcs,int* sq,NNUEdata* frame,NNUEdata* parent) { Position p{}; p.player=player; p.pieces=pcs; p.squares=sq; p.nnue[0]=frame; p.nnue[1]=parent; return update_accumulator(&p); }\n')
    header=up/'src/nnue.h'
    h=header.read_text()
    for old in ('DLLExport EXTERNC __declspec(dllexport)','DLLExport EXTERNC __declspec(dllimport)'):
        require(h.count(old)==1,'upstream visibility anchor mismatch')
        h=h.replace(old,'DLLExport EXTERNC')
    header.write_text(h)
    (out/'probe.patch').write_text(get(['git','diff','--','src/nnue.cpp','src/nnue.h'],up)+'\n',encoding='utf8')
    adapter=out/'adapter-source';adapter.mkdir()
    for name in ('CMakeLists.txt','adapter.cpp'):
        shutil.copyfile(HERE/name,adapter/name);require(sha(HERE/name)==sha(adapter/name),'Source copy mismatch')
    cmake_out=out/'adapter-build';flags=['-DCMAKE_C_COMPILER='+env['CC'],'-DCMAKE_CXX_COMPILER='+env['CXX']] if os.name=='nt' else []
    run(['cmake','-S',adapter,'-B',cmake_out,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_SUPPRESS_REGENERATION=ON',f'-DPROBE={up / "src"}',f'-DCELAB={repo}',f'-DNET_HASH={NET_SHA}',f'-DNET_PATH={net.as_posix()}',*flags]);run(['cmake','--build',cmake_out])
    lib=cmake_out/('e3_nnue.dll' if os.name=='nt' else 'libe3_nnue.so');require(lib.is_file(),'Expected evaluator library not built')
    verify(lib,out)
    require(sha(net)==NET_SHA,'Network changed during build')
    if certify_engine:
        # Explicit local opt-in. No certification is inferred from module identity.
        # Configure a separate build; never overwrite the bootstrap executable.
        engine_build=out/'eng'
        require(not engine_build.exists(),'certified engine build directory already exists')
        run(['cmake','--preset','native-release','-B',engine_build,
             '-DCELAB_IE4_CERTIFIED_SHA='+sha(lib),'-DCELAB_IE4_VERIFY=OFF',
             '-DCELAB_IE4_TEST_HOOKS=OFF',*flags],repo)
        run(['cmake','--build',engine_build,'--parallel','2','--target','chess_lab_uci'],repo)
        engine=engine_build/('chess_lab_uci.exe' if os.name=='nt' else 'chess_lab_uci')
        require(engine.is_file(),'certified engine executable missing')
    config=engine_config(engine,lib)
    profile={'schema':1,'label':'NNUE A','module_id':MODULE,'module_version':'1.0.0','abi_major':2,'configuration':{},'qs_pruning':{'see':False,'delta':False},'probe_revision':UP,'network_sha256':NET_SHA,'config':config,'artifacts':{str(engine):sha(engine),str(lib):sha(lib),str(net):sha(net)},'ie4_certified_engine':bool(certify_engine),'source_sha256':{n:sha(HERE/n) for n in ('adapter.cpp','CMakeLists.txt','verify.py','build.py','support.py','register.mjs')}}
    (out/'profile.json').write_text(json.dumps(profile,indent=2)+'\n',encoding='utf8')
    print('[NNUE A] Ready:',out/'profile.json',flush=True)
    return lib,profile

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--out',required=True);ap.add_argument('--repo',default=str(HERE.parents[1]));ap.add_argument('--engine');ap.add_argument('--network-file');ap.add_argument('--certify-engine',action='store_true',help='Build a separate engine with the exact locally built module SHA-256');ap.add_argument('--command-timeout',type=int,default=900);a=ap.parse_args();require(a.command_timeout>0,'Invalid timeout');repo=P(a.repo).resolve();engine=P(a.engine) if a.engine else repo/'build/native-release'/('chess_lab_uci.exe' if os.name=='nt' else 'chess_lab_uci');build(repo,P(a.out),engine,a.command_timeout,a.network_file,a.certify_engine)
if __name__=='__main__':main()
