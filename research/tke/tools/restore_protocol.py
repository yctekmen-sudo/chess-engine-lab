"""Restore the sealed original Stage I protocol, outside the checkout."""
import hashlib,json,pathlib as P,sys,zipfile
ROOT=P.Path(__file__).resolve().parents[1]
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def restore(archive,dest):
    rec=json.loads((ROOT/'configs/qualification.json').read_text())
    if sha(archive)!=rec['qualification_archive_sha256']:raise RuntimeError('archive hash mismatch')
    dest=dest.resolve()
    if dest.exists() or ROOT in dest.parents or dest==ROOT:raise RuntimeError('require new outside-research destination')
    with zipfile.ZipFile(archive) as z:
        m=json.loads(z.read('manifest.json'))
        if m!=rec['qualification_manifest'] or len(z.namelist())!=len(set(z.namelist())) or set(z.namelist())!=set(m)|{'manifest.json'}:raise RuntimeError('manifest mismatch')
        for n,h in m.items():
            with z.open(n) as f:
                if hashlib.file_digest(f,'sha256').hexdigest()!=h:raise RuntimeError(n+' differs')
        dest.mkdir(parents=True)
        for n in m:
            if not n.startswith('protocol/'):continue
            rel=P.PurePosixPath(n[9:]);p=dest.joinpath(*rel.parts)
            if rel.is_absolute() or '..' in rel.parts or not p.is_relative_to(dest):raise RuntimeError('unsafe archive path')
            p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(z.read(n))
    print('Restored exact protocol:',dest)
if __name__=='__main__':restore(P.Path(sys.argv[1]),P.Path(sys.argv[2]))
