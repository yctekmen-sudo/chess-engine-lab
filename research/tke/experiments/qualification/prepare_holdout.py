"""Create a deterministic root-disjoint holdout using the unchanged qualified adapter.
No model optimization, re-export, training or package installation."""
import hashlib,importlib.metadata,json,pathlib as P,random,re,sys,collections,shutil
from baseline_validator import check,sha,read
KIT=P.Path(__file__).resolve().parent
SEED=20261208
PIN='077c970a9481a33407232be48d52dc7cf6a919fc'
NET='66e6c1b5308c34230801dc171df580d7a66ec916dc2211246a485ef8e545c67e'
CORPUS='d24a4e7852f8667b4f86b2318378022cf9f4876995848841c861592621dc03a5'
FEN=re.compile(r'(?<![A-Za-z0-9/])([prnbqkPRNBQK1-8]+(?:/[prnbqkPRNBQK1-8]+){7}\s+[wb]\s+(?:[KQkq]+|-)\s+(?:[a-h][36]|-)\s+\d+\s+\d+)(?!\d)')
def key(b):return ' '.join(b.fen().split()[:4])
def select(chess,source,original,diagnostic):
    rng=random.Random(SEED);old=set();old_roots=set()
    for r in original['records']:
        b=chess.Board(r['root_fen']);old_roots.add(key(b));old.add(key(b))
        for mv in r['history']:
            check(chess.Move.from_uci(mv) in b.legal_moves,'historical illegal move');b.push_uci(mv);old.add(key(b))
        check(b.fen()==r['child_fen'],'historical history mismatch')
    check([r[k] for r in original['records'] for k in ('parent_fen','child_fen')]==[r['fen'] for r in diagnostic],'historical position identity mismatch')
    roots={};recognized=set()
    for line_no,line in enumerate(source.splitlines(),1):
        for match in FEN.finditer(line):
            b=chess.Board(match[1]);k=key(b);recognized.add(k)
            if b.is_valid() and not b.is_game_over() and k not in old:roots.setdefault(k,(line_no,b.fen()))
    check(old_roots<=recognized,'pinned source FEN parser did not reproduce all old roots')
    check(len(roots)>=256,'insufficient unused ordinary roots')
    choices=sorted(roots);rng.shuffle(choices);used=set(old);pairs=[];used_roots=set()
    # Try one pair per root per pass; only reuse a root after every other root has been tried.
    for pass_no in range(16):
        for root in choices:
            if len(pairs)==1024:break
            line,fen=roots[root]
            for attempt in range(6):
                b=chess.Board(fen);history=[];ok=True
                for ply in range(8):
                    moves=sorted(b.legal_moves,key=lambda m:m.uci())
                    if not moves or b.is_game_over():ok=False;break
                    if ply==7:
                        # Maintain ordinary legal continuations; no teacher-dependent sampling.
                        parent=b.copy(stack=True);mv=rng.choice(moves)
                        kind='promotion' if mv.promotion else 'castling' if b.is_castling(mv) else 'capture' if b.is_capture(mv) else 'quiet'
                        gives_check=b.gives_check(mv)
                    else:mv=rng.choice(moves)
                    history.append(mv.uci());b.push(mv)
                if not ok or b.is_game_over():continue
                a,c=key(parent),key(b)
                if a==c or a in used or c in used or a in roots or c in roots:continue
                used.update((a,c));used_roots.add(root);pairs.append((root,line,fen,history,kind,gives_check,parent,b.copy(stack=True)));break
        if len(pairs)==1024:break
    check(len(pairs)==1024,'holdout coverage exhausted');rng.shuffle(pairs)
    boards=[];records=[]
    for pair,(root,line,fen,history,kind,gives_check,a,b) in enumerate(pairs):
        root_id=hashlib.sha256(root.encode()).hexdigest()
        for frame,board in [('parent',a),('child',b)]:
            pieces=len(board.piece_map());records.append(dict(id=len(records),pair=pair,frame=frame,fen=board.fen(),root_fen=fen,root_id=root_id,source_line=line,history=history if frame=='child' else history[:-1],kind=kind,gives_check=gives_check,check=board.is_check(),pieces=pieces,material_band='endgame_1_12' if pieces<=12 else 'middle_13_24' if pieces<=24 else 'full_25_32',side='white' if board.turn else 'black',shard=pair//256));boards.append(board)
    check(len(used)==len(old)+2048 and len(records)==2048,'holdout disjointness')
    return boards,records,dict(seed=SEED,old_root_count=len(old_roots),excluded_historical_states=len(old),unused_root_count=len(roots),selected_root_count=len(used_roots),pairs=1024,positions=2048,disjoint_by='first four canonical FEN fields; excludes all earlier source roots and historical trajectory states; holdout endpoints unique',source_game_ids_available=False)
def main():
    import numpy as np,torch,chess,chessformer_lens as lens
    from chessformer_lens.adapters.lc0 import Lc0Adapter
    work,private,weights=map(P.Path,sys.argv[1:]);out=work/'evidence';inputs=work/'inputs';inputs.mkdir(exist_ok=True)
    check(sha(weights)==NET,'teacher weights changed')
    info=json.loads(importlib.metadata.distribution('chessformer_lens').read_text('direct_url.json') or '{}');check(info.get('vcs_info',{}).get('commit_id')==PIN,'teacher adapter changed')
    source=P.Path(lens.__file__).parent/'ordinary_positions.txt';check(sha(source)==CORPUS,'ordinary corpus changed')
    original=read(KIT/'prior/original-positions.json');check(original['corpus_sha256']==CORPUS and original['upstream']==PIN and original['network_sha256']==NET,'original corpus identity changed')
    boards,records,meta=select(chess,source.read_text(),original,read(KIT/'prior/positions.json'))
    torch.manual_seed(SEED);torch.use_deterministic_algorithms(True);torch.backends.cuda.matmul.allow_tf32=False;torch.backends.cudnn.allow_tf32=False
    check(torch.cuda.is_available(),'qualified GPU unavailable')
    ad=Lc0Adapter.load('bt4',device='cuda',checkpoint_path=str(weights));m=ad.model.eval();check(len(m.transformer.layers)==15 and all(l.self_attn.num_heads==32 for l in m.transformer.layers),'teacher architecture changed')
    for b,r in zip(boards,records):
        legal=[ad.vocab.index(b,mv) for mv in b.legal_moves];check(legal and len(set(legal))==len(legal) and all(0<=i<4288 for i in legal),'legal mapping');r['legal_indices']=legal
    def array(t):return t.detach().float().cpu().contiguous().numpy().astype('<f4',copy=False)
    def store(p,a):
        with p.open('ab') as f:np.ascontiguousarray(a,dtype='<f4').tofile(f)
    old=read(KIT/'prior/export.json')['files'];names=[n for n in old if '/' not in n and n not in ('planes.bin','teacher-policy.bin','teacher-wdl.bin','teacher-mlh.bin')]
    check('weights.txt' in names and 'weights-e4.txt' in names,'weight manifest coverage')
    details={};data={};handles=[]
    positions_bytes=(json.dumps(records,indent=2,sort_keys=True)+'\n').encode()
    p=out/'positions.json'
    if p.exists():check(p.read_bytes()==positions_bytes,'holdout position identity changed on resume')
    else:p.write_bytes(positions_bytes)
    corpus_identity=hashlib.sha256(positions_bytes).hexdigest()
    (out/'holdout-provenance.json').write_text(json.dumps(dict(meta,source_sha256=CORPUS,positions_sha256=corpus_identity),indent=2,sort_keys=True)+'\n')
    def hook(name):
        def fn(mod,args,result):
            if isinstance(result,tuple):result=result[0]
            check(name not in data,'duplicate teacher trace');data[name]=array(result)
        return fn
    for shard in range(4):
        d=inputs/f's{shard}';d.mkdir(exist_ok=True)
        for n in names:
            p=d/n
            if p.is_symlink():check(p.resolve()==(private/n).resolve(),'wrong prior link')
            else:check(not p.exists(),'unexpected existing operand');p.symlink_to((private/n).resolve())
        marker=out/f'holdout-teacher-s{shard}.json'
        if marker.exists():
            prior=read(marker);check(prior['positions_sha256']==corpus_identity and prior['teacher_sha256']==NET,'teacher shard identity changed')
            for n,digest in prior['files'].items():check(sha(d/n)==digest,'teacher shard checkpoint corrupt '+n)
            details[str(shard)]=prior['files'];print('PASS resumed holdout teacher shard',shard,flush=True);continue
        t=d/'teacher-trace';t.mkdir(exist_ok=True)
        for p in t.glob('*.bin'):p.unlink()
        for n in ('policy','wdl','mlh'):(d/('teacher-'+n+'.bin')).unlink(missing_ok=True)
        x=ad.tokens(boards[shard*512:(shard+1)*512]);a=array(x);check(a.shape[0]==512 and a.size==512*112*64,'unexpected token shape');check(np.isfinite(a).all(),'nonfinite input');a.tofile(d/'planes.bin')
        if shard==0:
            handles.append(m.embedding.register_forward_hook(hook('embedding')))
            for l,b in enumerate(m.transformer.layers):
                p=f'L{l:02d}.';handles.extend([b.register_forward_hook(hook(p+'block')),b.self_attn.register_forward_hook(hook(p+'attention')),b.self_attn.ln2.register_forward_hook(hook(p+'gab_coeff'))])
        with torch.no_grad():
            for i in range(0,512,8):
                if shard==0 and i==32:
                    for h in handles:h.remove()
                    handles.clear()
                data.clear();got=[array(z) for z in m(x[i:i+8])];snapshot=dict(data);data.clear();repeat=[array(z) for z in m(x[i:i+8])]
                check(len(got)==3 and all(np.isfinite(z).all() for z in got) and all(np.array_equal(a,b) for a,b in zip(got,repeat)) and all(np.array_equal(snapshot[k],data[k]) for k in snapshot),'teacher deterministic replay')
                check(len(snapshot)==(46 if shard==0 and i<32 else 0),'teacher trace coverage')
                for k,a in snapshot.items():store(t/(k+'.bin'),a)
                for n,a in zip(('policy','wdl','mlh'),got):store(d/('teacher-'+n+'.bin'),a)
            if shard==0:
                for i in range(0,32,8):
                    got=[array(z) for z in m(x[i:i+8])]
                    for n,a in zip(('policy','wdl','mlh'),got):
                        ref=np.fromfile(d/('teacher-'+n+'.bin'),dtype='<f4').reshape(512,-1)[i:i+8];check(np.array_equal(ref,a.reshape(8,-1)),'teacher capture changed output')
        details[str(shard)]={str(p.relative_to(d)):sha(p) for p in sorted(d.rglob('*.bin')) if not p.is_symlink()}
        tmp=marker.with_suffix('.tmp');tmp.write_text(json.dumps({'positions_sha256':corpus_identity,'teacher_sha256':NET,'files':details[str(shard)]},indent=2,sort_keys=True)+'\n');tmp.replace(marker)
        print('PASS holdout teacher shard',shard,flush=True)
    meta.update(source_sha256=CORPUS,teacher_sha256=NET,teacher_replay=True,teacher_capture_parity=True,files=details,kind_counts=dict(collections.Counter(r['kind'] for r in records)),material_counts=dict(collections.Counter(r['material_band'] for r in records)),root_group_sizes=dict(collections.Counter(r['root_id'] for r in records)))
    (out/'holdout.json').write_text(json.dumps(meta,indent=2,sort_keys=True)+'\n')
if __name__=='__main__':main()
