import hashlib, os, pathlib, queue, shutil, signal, subprocess, time, json
P=pathlib.Path

def sha(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()

def group_options():
    return ({'creationflags': subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == 'nt'
            else {'start_new_session': True})

def stop_tree(p):
    # Only the process group/tree created for this invocation is targeted.
    if os.name == 'nt':
        if p.poll() is None:
            try:
                subprocess.run(['taskkill.exe','/PID',str(p.pid),'/T','/F'],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               timeout=15, check=False)
            except (OSError, subprocess.TimeoutExpired):
                pass
    else:
        try: os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError: pass
    if p.poll() is None:
        p.kill()
    p.wait(timeout=10)

def run_visible(args, cwd, env, log, timeout=900, heartbeat=15):
    """Stream output from a separate child group; always keep raw log bytes."""
    args = list(map(str,args))
    print('\n[E3] Starting:', subprocess.list2cmdline(args), flush=True)
    started = time.monotonic()
    next_beat = started + heartbeat
    offset = 0
    with log.open('ab') as writer:
        writer.write(('\n'+repr(args)+'\n').encode('utf8')); writer.flush()
        offset = writer.tell()
        p = subprocess.Popen(args,cwd=cwd,env=env,stdin=subprocess.DEVNULL,
                             stdout=writer,stderr=subprocess.STDOUT,**group_options())
        try:
            with log.open('rb') as reader:
                while True:
                    reader.seek(offset)
                    data = reader.read()
                    offset = reader.tell()
                    if data:
                        print(data.decode('utf8',errors='replace'),end='',flush=True)
                    code = p.poll()
                    if code is not None:
                        data = reader.read()
                        if data: print(data.decode('utf8',errors='replace'),end='',flush=True)
                        if code: raise subprocess.CalledProcessError(code,args)
                        print(f'[E3] Completed in {time.monotonic()-started:.1f}s',flush=True)
                        return
                    now = time.monotonic()
                    if now-started >= timeout: raise subprocess.TimeoutExpired(args,timeout)
                    if now >= next_beat:
                        print(f'[E3] Still running: {now-started:.0f}s / {timeout}s limit',flush=True)
                        next_beat = now+heartbeat
                    time.sleep(.2)
        except BaseException:
            print('[E3] Stopping command tree',flush=True)
            writer.write(b'\n[E3] Stopping command tree after failure or interruption\n');writer.flush()
            stop_tree(p)
            raise

def parse_cmd_environment(raw):
    # cmd /u writes built-in SET output as UTF-16LE. Ignore drive aliases.
    result = {}
    for line in raw.decode('utf-16-le').splitlines():
        if '=' in line and not line.startswith('='):
            key, value = line.split('=', 1)
            if key:
                result[key.upper()] = value
    return result

def windows_toolchain(env, out, ev):
    """Initialize the child process environment, never the user's shell."""
    env = {k.upper(): v for k, v in env.items()}
    cl = shutil.which('cl.exe', path=env.get('PATH', ''))
    if not (cl and env.get('VSCMD_ARG_TGT_ARCH', '').lower() in ('x64', 'amd64')
            and env.get('INCLUDE') and env.get('LIB')):
        candidates = [P(env[k]) / 'Microsoft Visual Studio' / 'Installer' / 'vswhere.exe'
                      for k in ('PROGRAMFILES(X86)', 'PROGRAMFILES') if env.get(k)]
        found = shutil.which('vswhere.exe', path=env.get('PATH', ''))
        if found:
            candidates.append(P(found))
        vswhere = next((p for p in candidates if p.is_file()), None)
        if vswhere is None:
            raise RuntimeError('Visual Studio vswhere.exe not found; install the Desktop development with C++ workload or use an initialized x64 Developer PowerShell.')
        install = subprocess.check_output(
            [str(vswhere), '-latest', '-products', '*', '-requires',
             'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
             '-property', 'installationPath', '-utf8'], env=env, timeout=60).decode('utf-8-sig').strip()
        devcmd = P(install) / 'Common7' / 'Tools' / 'VsDevCmd.bat'
        if not install or not devcmd.is_file():
            raise RuntimeError('No Visual Studio installation with x64 C++ tools found.')
        # Avoid nested quoting of an absolute batch path through PowerShell.
        # SET output is captured privately, not written into evidence.
        batch = out / 'e3-vs-env.cmd'
        batch.write_bytes(b'@echo off\r\ncall "%CELAB_E3_VSDEVCMD%" -arch=amd64 -host_arch=amd64 1>&2\r\nif errorlevel 1 exit /b 1\r\nset\r\n')
        env['CELAB_E3_VSDEVCMD'] = str(devcmd)
        try:
            proc = subprocess.run([env.get('COMSPEC', 'cmd.exe'), '/d', '/u', '/c', batch.name],
                                  cwd=out, env=env, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, check=True, timeout=120)
            env = parse_cmd_environment(proc.stdout)
        finally:
            batch.unlink(missing_ok=True)
        env.pop('CELAB_E3_VSDEVCMD', None)
        cl = shutil.which('cl.exe', path=env.get('PATH', ''))
    if not (cl and env.get('VSCMD_ARG_TGT_ARCH', '').lower() in ('x64', 'amd64')
            and env.get('INCLUDE') and env.get('LIB')):
        raise RuntimeError('Visual Studio initialization did not produce an x64 compiler environment.')
    # Set both explicitly for the fresh isolated CMake caches.
    env['CC'] = cl
    env['CXX'] = cl
    tools = {name: shutil.which(name, path=env.get('PATH', ''))
             for name in ('cl.exe', 'cmake.exe', 'ninja.exe')}
    (ev / 'toolchain.json').write_text(json.dumps({
        'tools': tools, 'target_arch': env.get('VSCMD_ARG_TGT_ARCH'),
        'vs_version': env.get('VSCMD_VER'),
        'vc_tools_version': env.get('VCTOOLSVERSION'),
        'windows_sdk_version': env.get('WINDOWSSDKVERSION')
    }, indent=2))
    if not all(tools.values()):
        raise RuntimeError('Required Windows tools missing: ' + ', '.join(k for k,v in tools.items() if not v))
    return env
