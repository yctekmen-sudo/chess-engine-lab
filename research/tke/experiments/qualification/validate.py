"""Independent CPU qualification metrics and hard gates for unchanged native executables."""
import collections,json,pathlib as P,sys,shutil,re,statistics
import numpy as np
import h2_validator as h
from baseline_validator import check,read,sha
from qualification_policy import MODES,BATCHES,SHARDS,label
from layer_policy import MASKS,split_bytes,scratch_delta
KIT=P.Path(__file__).resolve().parent

def category_summary(rows,records):
    groups=collections.defaultdict(list)
    for row,r in zip(rows,records):
        for k in ('material_band','kind','side','frame','check'):
            groups[k+':'+str(r[k])].append(row)
    return {k:h.aggregate(v) for k,v in sorted(groups.items())}

def evaluate(root,private):
    out=root/'evidence';records=read(out/'positions.json');meta=read(out/'holdout.json');old=read(KIT/'prior/positions.json');original=read(KIT/'prior/original-positions.json')['records']
    def key(f):return ' '.join(f.split()[:4])
    check(len(records)==2048 and len({key(r['fen']) for r in records})==2048 and [r['id'] for r in records]==list(range(2048)),'holdout coverage')
    check(not ({key(r['fen']) for r in old}&{key(r['fen']) for r in records}),'diagnostic position overlap')
    check(not ({key(r['root_fen']) for r in original}&{key(r['root_fen']) for r in records}),'diagnostic root overlap')
    check(all(r['pair']==i//2 and r['frame']==('parent' if i%2==0 else 'child') and r['shard']==i//512 and r['legal_indices'] and len(set(r['legal_indices']))==len(r['legal_indices']) and all(0<=j<4288 for j in r['legal_indices']) for i,r in enumerate(records)),'holdout position mapping')
    check(all(records[i]['root_id']==records[i+1]['root_id'] and records[i]['history']==records[i+1]['history'][:-1] for i in range(0,2048,2)),'holdout pair mapping')
    check(meta['teacher_replay'] and meta['teacher_capture_parity'] and meta['positions']==2048 and meta['root_group_sizes']==dict(collections.Counter(r['root_id'] for r in records)),'holdout provenance')
    allrows=collections.defaultdict(list);allrecords=collections.defaultdict(list);crossrows=collections.defaultdict(list);crossrecords=collections.defaultdict(list);timings=collections.defaultdict(list);report={};cross={};fail=[];allocations={};traces={};exact={}
    for shard in SHARDS:
        s=root/'local'/f's{shard}';d=root/'inputs'/f's{shard}';rec=records[shard*512:(shard+1)*512]
        for n,digest in meta['files'][str(shard)].items():check(sha(d/n)==digest,'teacher input or output changed '+n)
        ref={n:h.load(d/('teacher-'+n+'.bin'),w,512) for n,w in h.WIDTH.items()}
        for n in h.WIDTH:shutil.copyfile(d/('teacher-'+n+'.bin'),out/f's{shard}-teacher-{n}.bin')
        predictions={}
        for batch in BATCHES:
            count=512 if batch<=8 else 64;rs=rec[:count];alloc={}
            for mode in MODES:
                k=label(shard,mode,batch);folder=s/f'{mode}-b{batch}';got={n:h.load(folder/(n+'.bin'),w,count) for n,w in h.WIDTH.items()};predictions[mode,batch]=got
                cp=h.compare_pred(h.subset(ref,count),got,rs);tm=h.timing(folder);report[k]={'vs_teacher':cp,'timing':tm,'positions_per_second':batch*1000/tm['median_gpu_ms_per_batch']}
                for n in h.WIDTH:shutil.copyfile(folder/(n+'.bin'),out/(k+'-'+n+'.bin'))
                shutil.copyfile(folder/'timing.csv',out/(k+'-timing.csv'))
                allrows[mode,batch].extend(cp['positions']);allrecords[mode,batch].extend(rs);timings[mode,batch].extend(float(r['gpu_ms'])/int(r['calls']) for r in tm['samples'])
                if mode=='fp32':
                    if any(r['relative_l2']>.001 for r in cp['logits'].values()):fail.append(k+' FP32 logit parity')
                    for r in cp['positions']:
                        if r['teacher_regret']>.001 or r['policy_tv']>.001 or r['expected_score_error']>.001 or r['wdl_tv']>.002 or r['mlh_abs_error']>.05:fail.append(k+' FP32 prediction '+str(r['position']))
                if mode in MASKS:
                    match=re.search(r'engine_scratch_bytes=(\d+) split_qkv_bytes=(\d+)',(out/(k+'.log')).read_text());check(match,'missing allocation report '+k);total,split=map(int,match.groups());check(split==split_bytes(mode,batch),'wrong split allocation '+k);alloc[mode]={'engine_scratch_bytes':total,'split_qkv_bytes':split}
                if mode=='rebuild16':
                    same=all(np.array_equal(predictions['all16',batch][n],got[n]) for n in h.WIDTH);exact[k]=same
                    if not same:fail.append(k+' rebuild differs')
            for m in ('qkall16','qkvall16'):check(alloc[m]['engine_scratch_bytes']-alloc['rebuild16']['engine_scratch_bytes']==scratch_delta(m,batch),'wrong scratch delta '+m)
            allocations[f's{shard}-b{batch}']=alloc
        for batch in (1,32,64):
            count=512 if batch==1 else 64
            for mode in MODES:
                k=label(shard,mode,batch);a=h.subset(predictions[mode,8],count);b=predictions[mode,batch];cp=h.compare_pred(a,b,rec[:count]);cross[k]={'exact':all(np.array_equal(a[n],b[n]) for n in h.WIDTH),'metrics':cp};crossrows[mode,batch].extend(cp['positions']);crossrecords[mode,batch].extend(rec[:count])
        if shard==0:
            for name,width in h.TRACE.items():
                a=h.load(d/'teacher-trace'/(name+'.bin'),width,32);v={m:h.load(s/(m+'-b8')/'trace'/(name+'.bin'),width,32) for m in MODES};traces[name]={'vs_teacher':{m:h.compare(a,x) for m,x in v.items()},'vs_all16':{m:h.compare(v['all16'],x) for m,x in v.items()}}
                if not np.array_equal(v['all16'],v['rebuild16']):fail.append('rebuild trace mismatch '+name)
                if name=='embedding' and any(not np.array_equal(v['all16'],v[m]) for m in ('qkall16','qkvall16')):fail.append('embedding differs')
                if traces[name]['vs_teacher']['fp32']['max_position_relative_l2']>.002:fail.append('FP32 trace '+name)
            for l in range(15):
                for k in ('raw_gab2','raw_ffn_down'):
                    name=f'L{l:02d}.{k}.bin';a=sha(s/'all16-b8/trace'/name)
                    if sha(s/'rebuild16-b8/trace'/name)!=a:fail.append('rebuild raw trace mismatch '+name)
                    if l==0 and k=='raw_gab2' and any(sha(s/(m+'-b8')/'trace'/name)!=a for m in ('qkall16','qkvall16')):fail.append('first layer GAB differs')
            # Reuse H2's exact independent rounding and sampled attention checker.
            h.PROBES=('qkall16','qkvall16');component=h.validate_components(s,private,fail)
    pooled={};cross_pooled={};paired={}
    for b in BATCHES:
        paired[str(b)]={}
        for m in MODES:
            rows=allrows[m,b];rs=allrecords[m,b];k=f'{m}-b{b}';a=h.aggregate(rows);t=timings[m,b];pooled[k]={'aggregate':a,'screening_targets':h.targets(a),'category_metrics':category_summary(rows,rs),'gpu_ms_samples':t,'median_gpu_ms_per_batch':statistics.median(t),'positions_per_second':b*1000/statistics.median(t),'worst_value_errors':[dict(position=rs[i]['id'],fen=rs[i]['fen'],root_id=rs[i]['root_id'],**{k:v for k,v in rows[i].items() if k!='position'}) for i in sorted(range(len(rows)),key=lambda i:rows[i]['expected_score_error'],reverse=True)[:10]]}
            if b!=8:
                rows=crossrows[m,b];rs=crossrecords[m,b];cross_pooled[k]={'aggregate':h.aggregate(rows),'worst_value_differences':[dict(position=rs[i]['id'],fen=rs[i]['fen'],root_id=rs[i]['root_id'],**{k:v for k,v in rows[i].items() if k!='position'}) for i in sorted(range(len(rows)),key=lambda i:rows[i]['expected_score_error'],reverse=True)[:10]]}
        for m in MODES:
            a=pooled[f'all16-b{b}'];c=pooled[f'{m}-b{b}'];ratios=[report[label(s,'all16',b)]['timing']['median_gpu_ms_per_batch']/report[label(s,m,b)]['timing']['median_gpu_ms_per_batch'] for s in SHARDS];paired[str(b)][m]={'per_shard_speedups_vs_all16':ratios,'median_shard_speedup_vs_all16':statistics.median(ratios),'pooled_median_speedup_vs_all16':a['median_gpu_ms_per_batch']/c['median_gpu_ms_per_batch'],'teacher_metric_delta':{k:c['aggregate'][k]-a['aggregate'][k] for k in h.TARGETS}}
    h.write(out/'comparison.json',{'thresholds':h.TARGETS,'thresholds_are_advisory':True,'holdout':meta,'batches':report,'pooled':pooled,'paired':paired,'batch_consistency':cross,'pooled_batch_consistency':cross_pooled,'allocations':allocations,'trace':traces,'component_reference':component,'exact_rebuild':exact,'failures':fail,'implementation_passed':not fail})
    check(not fail,'native FP32 or exact baseline parity failure '+str(fail[:20]));print('PASS independent holdout: 2048 positions, 80 native configurations, teacher parity, deterministic replay, exact rebuild and sampled rounding checks',flush=True)
if __name__=='__main__':evaluate(P.Path(sys.argv[1]),P.Path(sys.argv[2]))
