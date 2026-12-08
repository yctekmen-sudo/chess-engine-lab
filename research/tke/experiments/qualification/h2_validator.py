"""Offline CPU evaluation. Quality targets are diagnostic, not acceptance gates."""
import json,pathlib as P,sys,csv,math,statistics
import numpy as np
from baseline_validator import check,read,sha
from layer_policy import MODES,BATCHES,BASE,PROBES,MASKS,layers,split_bytes,scratch_delta
WIDTH={'policy':4288,'wdl':3,'mlh':1};TRACE={'embedding':65536};TRACE.update({f'L{i:02d}.{k}':n for i in range(15) for k,n in [('block',65536),('attention',65536),('gab_coeff',8192)]})
TARGETS={'top1_agreement':.95,'top3_set_agreement':.90,'mean_policy_tv':.03,'mean_teacher_regret':.005,'mean_expected_score_error':.005,'p95_expected_score_error':.02}
def write(p,x):p.write_text(json.dumps(x,sort_keys=True,indent=2,allow_nan=False)+'\n')
def load(p,width,count):
    a=np.fromfile(p,dtype='<f4');check(a.size==count*width and np.isfinite(a).all(),'invalid '+str(p));return a.reshape(count,width).astype(np.float64)
def rel(a,b):return np.linalg.norm(a-b,axis=1)/np.maximum(np.linalg.norm(a,axis=1),1e-12)
def prob(a):
    q=np.exp(a-np.max(a));return q/q.sum()
def compare(a,b):
    return {'max_position_relative_l2':float(rel(a,b).max()),'relative_l2':float(np.linalg.norm(a-b)/max(np.linalg.norm(a),1e-12)),'max_abs':float(np.max(np.abs(a-b)))}
def metrics(ref,got,records):
    rows=[]
    for i,r in enumerate(records):
        ix=r['legal_indices'];p=prob(ref['policy'][i,ix]);q=prob(got['policy'][i,ix]);w=prob(ref['wdl'][i]);v=prob(got['wdl'][i]);a=int(p.argmax());b=int(q.argmax());t=np.argsort(-p,kind='stable')[:3];u=np.argsort(-q,kind='stable')[:3];reg=float(p[a]-p[b]);es=float(abs((w[0]+.5*w[1])-(v[0]+.5*v[1])));rows.append({'position':i,'top1':a==b,'top3_set':bool(set(t)==set(u)),'teacher_top_in_candidate_top3':bool(a in u),'teacher_index':ix[a],'native_index':ix[b],'teacher_regret':reg,'policy_tv':float(abs(p-q).sum()/2),'expected_score_error':es,'wdl_tv':float(abs(w-v).sum()/2),'mlh_abs_error':float(abs(ref['mlh'][i,0]-got['mlh'][i,0]))})
    return rows
def aggregate(rows):
    d={'count':len(rows),'top1_agreement':float(np.mean([r['top1'] for r in rows])),'top3_set_agreement':float(np.mean([r['top3_set'] for r in rows])),'teacher_top_in_candidate_top3':float(np.mean([r['teacher_top_in_candidate_top3'] for r in rows]))}
    for k in ('teacher_regret','policy_tv','expected_score_error','wdl_tv','mlh_abs_error'):
        a=np.array([r[k] for r in rows]);d.update({f'mean_{k}':float(a.mean()),f'p95_{k}':float(np.percentile(a,95)),f'max_{k}':float(a.max())})
    return d
def targets(d):return {k:bool(d[k]>=v if k.endswith('agreement') else d[k]<=v) for k,v in TARGETS.items()}
def compare_pred(ref,got,records):
    rows=metrics(ref,got,records);a=aggregate(rows);return {'logits':{n:compare(ref[n],got[n]) for n in WIDTH},'aggregate':a,'positions':rows,'screening_targets':targets(a)}
def subset(d,n):return {k:v[:n] for k,v in d.items()}
def timing(d):
    t=list(csv.DictReader((d/'timing.csv').open()));check(len(t)==5 and all(int(r['sample'])==j and int(r['calls'])==4 and all(math.isfinite(float(r[k])) and float(r[k])>0 for k in ('gpu_ms','wall_ms')) for j,r in enumerate(t)),'timing coverage '+str(d));return {'samples':t,'median_gpu_ms_per_batch':statistics.median(float(r['gpu_ms'])/4 for r in t),'median_wall_ms_per_batch':statistics.median(float(r['wall_ms'])/4 for r in t)}
KIT=P.Path(__file__).resolve().parent
PAIRS={'rebuild16_vs_all16':('all16','rebuild16')}
for mode in PROBES:
 for base in ('all16','rebuild16','norm16'):PAIRS[mode+'_vs_'+base]=(base,mode)
for mode in PROBES:
 if mode!='qkhalf16':PAIRS[mode+'_vs_qkhalf16']=('qkhalf16',mode)
PAIRS['qkvall16_vs_qkall16']=('qkall16','qkvall16')
def e4_round(a):
    codes=np.arange(127);ex=codes//8;mant=codes%8
    vals=np.where(ex==0,mant*2.**-9,(1+mant/8)*2.**(ex-7))
    x=np.abs(a);hi=np.minimum(np.searchsorted(vals,x),126);lo=np.maximum(hi-1,0)
    dl=x-vals[lo];dh=vals[hi]-x
    take=(x>=vals[-1]) | (dh<dl) | ((dh==dl)&(hi%2==0))
    return np.copysign(vals[np.where(take,hi,lo)],a)
def validate_components(s,private,fail):
    # All widened layers, first eight positions. Raw GEMM + verified FP32 bias
    # independently reconstructs post-bias storage without GPU conversion.
    report={'trace_positions':8,'modes':{}}
    for m in PROBES:
        folder=s/(m+'-b8')/'trace';seen={p.name for p in folder.glob('*.h2_*.bin')}
        expected={f'L{l:02d}.h2_{k}.bin' for l in layers(m) for k in ('raw_qkv','qkv','gab','av')}
        check(seen==expected,'wrong layer detail coverage '+m)
        report['modes'][m]={}
        for l in layers(m):
            def trace(k,w):return load(folder/f'L{l:02d}.h2_{k}.bin',w,8)
            raw=trace('raw_qkv',196608).astype(np.float32).reshape(8,64,3072)
            bias=load(private/f'transformer.layers.{l}.self_attn.mha.in_proj_bias.bin',3072,1).astype(np.float32)
            wide=(raw+bias).astype(np.float64);half=wide.astype(np.float16).astype(np.float64)
            check(np.isfinite(half).all(),'FP16 overflow '+m+str(l))
            expected=half if m=='qkvall16' else np.concatenate((half[:,:,:2048],e4_round(wide[:,:,2048:])),axis=2)
            q=trace('qkv',196608).reshape(8,64,3072);check(np.array_equal(expected,q),'typed QKV rounding mismatch '+m+str(l))
            gab=trace('gab',131072).reshape(8,32,64,64);av=trace('av',65536).reshape(8,64,1024)
            check(np.array_equal(e4_round(gab),gab) and np.array_equal(e4_round(av),av),'invalid GAB/AV format')
            rng=np.random.default_rng(20261207+l);bad=0;mx=0.
            for _ in range(128):
                p,h,t,j=(int(rng.integers(n)) for n in (8,32,64,32));k=q[p,:,1024+h*32:1024+(h+1)*32];query=q[p,t,h*32:(h+1)*32];z=k@query*0.1767766952966369+gab[p,h,t];z-=z.max();probs=np.exp(z);probs/=probs.sum();values=q[p,:,2048+h*32+j];r=float(probs@values);got=av[p,t,h*32+j];tol=2e-4*max(1.,float(probs@np.abs(values)));lo,hi=e4_round(np.array([r-tol,r+tol]));bad+=not(lo<=got<=hi);mx=max(mx,abs(got-r))
            check(bad==0,'sampled attention mismatch '+m+str(l));report['modes'][m][str(l)]={'samples':128,'outside_tolerance':int(bad),'max_abs_vs_unrounded_reference':mx,'rounding_qk':compare(wide[:,:,:2048].reshape(8,-1),q[:,:,:2048].reshape(8,-1)),'rounding_v':compare(wide[:,:,2048:].reshape(8,-1),q[:,:,2048:].reshape(8,-1)),'max_abs':float(np.max(np.abs(q)))}
    check(not list((s/'rebuild16-b8/trace').glob('*.h2_*.bin')),'unexpected baseline widened traces')
    return report
def evaluate(root,private):
    out=root/'evidence';s=root/'local';records=read(out/'positions.json');check(len(records)==512 and all(r['id']==i and len(r['legal_indices']) and len(set(r['legal_indices']))==len(r['legal_indices']) and all(0<=j<4288 for j in r['legal_indices']) for i,r in enumerate(records)),'position coverage');check(all(records[2*i]['pair']==records[2*i+1]['pair'] and records[2*i]['frame']=='parent' and records[2*i+1]['frame']=='child' for i in range(256)),'pair coverage')
    manifest=read(KIT/'prior/manifest.json');historical=read(KIT/'prior/comparison.json')
    ref={n:load(private/('teacher-'+n+'.bin'),w,512) for n,w in WIDTH.items()};allout={};report={};fail=[];traces={};samples=[];boundary={};rng=np.random.default_rng(20261207);exact={}
    for n,a in ref.items():
        check(sha(private/('teacher-'+n+'.bin'))==manifest['teacher-'+n+'.bin'],'teacher reference differs');a.astype('<f4').tofile(out/('teacher-'+n+'.bin'))
    for mode in MODES:
        for batch in BATCHES:
            key=f'{mode}-b{batch}';d=s/key;count=512 if batch<=8 else 64;got={n:load(d/(n+'.bin'),w,count) for n,w in WIDTH.items()};allout[key]=got;cp=compare_pred(subset(ref,count),got,records[:count]);tm=timing(d);report[key]={'vs_teacher':cp,'timing':tm,'positions_per_second':batch*1000/tm['median_gpu_ms_per_batch']}
            for n,a in got.items():
                a.astype('<f4').tofile(out/(key+'-'+n+'.bin'))
                if mode in BASE or mode=='rebuild16':
                    source=key if mode in BASE else f'all16-b{batch}'
                    same=sha(d/(n+'.bin'))==manifest[source+'-'+n+'.bin'];exact[key+'-'+n]=same
                    if not same:fail.append('prior baseline changed '+key+' '+n)
            if mode=='fp32':
                if any(r['relative_l2']>.001 for r in cp['logits'].values()):fail.append(key+' FP32 logit parity')
                for r in cp['positions']:
                    if r['teacher_regret']>.001 or r['policy_tv']>.001 or r['expected_score_error']>.001 or r['wdl_tv']>.002 or r['mlh_abs_error']>.05:fail.append(key+' FP32 prediction '+str(r['position']))
    paired={};cross={}
    for batch in BATCHES:
        count=512 if batch<=8 else 64
        ts={m:report[f'{m}-b{batch}']['timing']['median_gpu_ms_per_batch'] for m in MODES};paired[str(batch)]={}
        for k,(a,b) in PAIRS.items():
            ar=allout[f'{a}-b{batch}'];br=allout[f'{b}-b{batch}'];old=report[f'{a}-b{batch}']['vs_teacher']['aggregate'];new=report[f'{b}-b{batch}']['vs_teacher']['aggregate']
            paired[str(batch)][k]={'prediction_difference':compare_pred(ar,br,records[:count]),'teacher_metric_delta':{q:new[q]-old[q] for q in TARGETS},'speedup':ts[a]/ts[b]}
        paired[str(batch)]['speedups_vs_same_run_all16']={m:ts['all16']/ts[m] for m in MODES}
        paired[str(batch)]['speedups_vs_same_run_fp32']={m:ts['fp32']/ts[m] for m in MODES}
        paired[str(batch)]['baseline_timing_vs_historical']={m:historical['batches'][f'{m}-b{batch}']['timing']['median_gpu_ms_per_batch']/ts[m] for m in BASE}
        if batch!=8:
            for mode in MODES:
                a=subset(allout[f'{mode}-b8'],count);b=allout[f'{mode}-b{batch}'];cross[f'{mode}-b{batch}']={'exact':all(np.array_equal(a[n],b[n]) for n in WIDTH),'metrics':compare_pred(a,b,records[:count])}
    for name,width in TRACE.items():
        a=load(private/'teacher-trace'/(name+'.bin'),width,32);values={m:load(s/(m+'-b8')/'trace'/(name+'.bin'),width,32) for m in MODES};traces[name]={'vs_teacher':{m:compare(a,v) for m,v in values.items()},'vs_all16':{m:compare(values['all16'],v) for m,v in values.items()},'rebuild_vs_all16':compare(values['all16'],values['rebuild16'])}
        if not np.array_equal(values['all16'],values['rebuild16']):fail.append('rebuilt All16 trace differs '+name)
        for m in PROBES:
            if (name=='embedding' or int(name[1:3])<min(layers(m))) and not np.array_equal(values['all16'],values[m]):fail.append('probe prefix trace differs '+m+' '+name)
        if name=='embedding' or int(name[1:3])<=6:
            if not np.array_equal(values['qkall16'],values['qkearly16']):fail.append('shared early policy trace differs '+name)
        if traces[name]['vs_teacher']['fp32']['max_position_relative_l2']>.002:fail.append('FP32 trace '+name)
        for i in range(32):
            ix=rng.choice(width,min(width,16),replace=False);samples.append({'trace':name,'position':i,'indices':ix.tolist(),'teacher':a[i,ix].tolist(),**{m:v[i,ix].tolist() for m,v in values.items()}})
    for mode in MODES:
        if mode=='fp32':continue
        boundary[mode]={}
        for l in range(15):
            for k,width in [('raw_gab2',8192),('raw_ffn_down',65536)]:
                name=f'L{l:02d}.{k}';a=load(s/f'{mode}-b8'/'trace'/(name+'.bin'),width,32);wide=True;e5=k=='raw_gab2' or (k=='raw_ffn_down' and 9<=l<=11);limit=57344 if e5 else 448;boundary[mode][name]={'format':'FP32 native SIMT' if l==14 and (mode=='final16' or (mode=='finalattn16' and k=='raw_gab2') or (mode=='finalgab16' and k=='raw_gab2')) else 'FP32 scratch (FP16 accumulator or FP32 GEMV)' if wide else ('E5M2' if e5 else 'E4M3'),'count':a.size,'abs_equal_original_format_limit':int(np.count_nonzero(np.abs(a)==limit)),'abs_above_original_format_limit':int(np.count_nonzero(np.abs(a)>limit)),'abs_above_448':int(np.count_nonzero(np.abs(a)>448)),'max_abs':float(np.abs(a).max()),'zero':int(np.count_nonzero(a==0))}
    # Existing controls were independently qualified in Stage E. Recheck their exact raw outputs,
    # all prefix tensors and FP32 teacher parity, then validate the new interventions.
    for l in range(15):
        for k in ('raw_gab2','raw_ffn_down'):
            name=f'L{l:02d}.{k}.bin';base=sha(s/'all16-b8/trace'/name)
            if sha(s/'rebuild16-b8/trace'/name)!=base:fail.append('rebuild raw trace differs '+name)
            for m in PROBES:
                if l<min(layers(m)) or (l==min(layers(m)) and k=='raw_gab2'):
                    if sha(s/(m+'-b8')/'trace'/name)!=base:fail.append('component prefix raw trace differs '+m+' '+name)
            if l<=6 and sha(s/'qkall16-b8/trace'/name)!=sha(s/'qkearly16-b8/trace'/name):fail.append('shared early raw trace differs '+name)
    # Exact archived H1 traces, independently authenticated by sealed manifest.
    for m in ('fp32','norm16','all16','rebuild16','qkhalf16'):
        old=read(KIT/'prior'/f'{m}-b8.json')['files']
        for path,h in old.items():
            if '/trace/' in path and sha(root/path)!=h:fail.append('historical trace differs '+path)
    component=validate_components(s,private,fail)
    component['allocation']={}
    import re
    for b in BATCHES:
        a={}
        for m in ('rebuild16',*PROBES):
            match=re.search(r'engine_scratch_bytes=(\d+) split_qkv_bytes=(\d+)',(out/f'{m}-b{b}.log').read_text())
            check(match,'missing allocation report '+m);total,split=map(int,match.groups());check(split==split_bytes(m,b),'wrong split allocation '+m);a[m]={'engine_scratch_bytes':total,'split_qkv_bytes':split}
        for m in PROBES:check(a[m]['engine_scratch_bytes']-a['rebuild16']['engine_scratch_bytes']==scratch_delta(m,b),'unexpected engine scratch delta '+m)
        component['allocation'][str(b)]=a
    write(out/'component-reference.json',component)
    write(out/'trace-samples.json',samples);write(out/'comparison.json',{'thresholds':TARGETS,'thresholds_are_advisory':True,'batches':report,'paired':paired,'batch_consistency':cross,'trace':traces,'component_reference':component,'raw_output_range_counts':boundary,'prior_baseline_output_identity':exact,'failures':fail,'implementation_passed':not fail})
    check(not fail,'native reference or prior baseline parity failure '+str(fail[:20]));print('PASS 512 corpus positions, FP32 parity, exact prior baseline outputs, 40 native mode/batch evaluations; FP8 quality results reported without hard threshold gates')
if __name__=='__main__':evaluate(P.Path(sys.argv[1]),P.Path(sys.argv[2]))
