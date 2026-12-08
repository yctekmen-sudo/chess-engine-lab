"""Pure-stdlib evidence validation, no GPU required."""
import csv, hashlib, json, math, re, statistics, zipfile
from functools import lru_cache
from pathlib import Path

def check(x,msg):
    if not x: raise RuntimeError(msg)
def sha(p):
    with open(p,'rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return json.loads(p.read_text())
def verify_zip(z,manifest='manifest.json'):
    m=json.loads(z.read(manifest));names=z.namelist()
    check(len(names)==len(set(names)) and set(m)==set(names)-{manifest},'archive coverage')
    for n,h in m.items():check(hashlib.sha256(z.read(n)).hexdigest()==h,'archive digest '+n)
    return m

def groups(cfg):
    # Start with the common E4M3 pair and all batch sizes, so early stop is useful.
    for pair in range(4):
        for b in cfg['batches']:
            for name,rows,k,n in cfg['shapes']:
                yield f'p{pair}-{name}-b{b:02}',pair,rows*b,n,k

def verify_instructions(ptx,sass,pair,expected_entries=2):
    a,b=pair.lower().split('_'); counts={}
    # PTX may have .visible .entry or .entry; each GEMM instance has its own entry.
    # Match actual SASS function sections (not generic string occurrence).
    pp=re.split(r'\.entry\s+',ptx);ss=re.split(r'Function\s*:\s*',sass)
    for acc in (16,32):
        pat=rf'mma\.sync\.aligned\.m16n8k32\.row\.col\.f{acc}\.{a}\.{b}\.f{acc}\b'
        sp=rf'\bQMMA\.16832\.F{acc}\.{a.upper()}\.{b.upper()}\b'
        p=[x for x in pp[1:] if re.search(pat,x)];s=[x for x in ss[1:] if re.search(sp,x)]
        check(len(p)==expected_entries and len(s)==expected_entries,f'{pair} FP{acc}: expected {expected_entries} GEMM entry points, got PTX {len(p)} SASS {len(s)}')
        # Any contrary FP8 MMA within a selected GEMM is a hard failure.
        for x in p:
            all_ops=re.findall(r'mma\.sync\.aligned\.m16n8k32\.row\.col\.f\d+\.e\dm\d\.e\dm\d\.f\d+',x)
            check(all(re.fullmatch(pat,y) for y in all_ops),'incorrect PTX MMA')
        for x in s:
            all_ops=re.findall(r'\bQMMA\.16832\.F\d+\.E\dM\d\.E\dM\d\b',x)
            check(all(re.fullmatch(sp,y) for y in all_ops),'incorrect SASS MMA')
        counts[str(acc)]={'ptx':[{'kernel':x.split('(')[0].strip(),'instructions':len(re.findall(pat,x))} for x in p], 'sass':[{'kernel':x.splitlines()[0].strip(),'instructions':len(re.findall(sp,x))} for x in s]}
        check({r['kernel'] for r in counts[str(acc)]['ptx']}=={r['kernel'] for r in counts[str(acc)]['sass']},'PTX/SASS kernel identity mismatch')
    return counts

def mix(x):
    x &= 0xffffffff;x^=x>>16;x=x*0x7feb352d&0xffffffff;x^=x>>15;x=x*0x846ca68b&0xffffffff;x^=x>>16;return x

@lru_cache(None)
def fp8_lut(fmt,denom):
    # Independent positive-code decode, nearest-even selection, signed inputs.
    eb,mb,bias=(4,3,7) if fmt==0 else (5,2,15)
    maxcode=126 if fmt==0 else 123
    positive=[]
    for code in range(maxcode+1):
        e=code>>mb;f=code&((1<<mb)-1)
        positive.append(math.ldexp(f/(1<<mb),1-bias) if e==0 else math.ldexp(1+f/(1<<mb),e-bias))
    out=[]
    for i in range(513):
        value=(i-256)/denom
        code=min(range(len(positive)),key=lambda q:(abs(positive[q]-abs(value)),q&1))
        out.append(math.copysign(positive[code],value))
    return out

def independently_check_ref(pair,bank,row,col,n,k,expected_quantized,expected_original):
    al=fp8_lut(pair//2,256);bl=fp8_lut(pair%2,2048);q=f=0.0
    for z in range(k):
        ai=mix((row*k+z)^0x12345678)%513
        bi=mix((bank*n*k+col*k+z)^0x91e10da5)%513
        q+=al[ai]*bl[bi];f+=(ai-256)*(bi-256)/524288.0
    check(math.isclose(q,expected_quantized,rel_tol=1e-12,abs_tol=1e-12),'independent FP8 reference mismatch')
    check(math.isclose(f,expected_original,rel_tol=1e-12,abs_tol=1e-12),'independent FP32 source reference mismatch')

def validate_group(raw,pair,m,n,k):
    rows=list(csv.reader(raw.splitlines()));check(rows and rows[-1]==['PASS'],'missing PASS')
    check(all(x and x[0] in {'META','AUDIT','CHECK','TIME','PASS'} for x in rows),'unexpected row')
    metas=[r for r in rows if r[0]=='META'];check(len(metas)==1 and len(metas[0])==10,'META count')
    _,p,mm,nn,kk,bank,bytes_,l2,sm,clock=metas[0];bank=int(bank)
    check((int(p),int(mm),int(nn),int(kk))==(pair,m,n,k),'META shape')
    check(int(bytes_)==bank*n*k and int(bytes_)>=50331648 and int(sm)==24,'bank or SM count')
    modes={(16,8),(16,32),(32,8),(32,32)}; results={}
    check(sum(r[0]=='CHECK' for r in rows)==4 and sum(r[0]=='TIME' for r in rows)==40 and sum(r[0]=='AUDIT' for r in rows)==512,'row coverage')
    for a,o in sorted(modes):
        selected=[r for r in rows if len(r)>2 and r[1:3]==[str(a),str(o)]]
        audits=[r for r in selected if r[0]=='AUDIT'];cs=[r for r in selected if r[0]=='CHECK'];ts=[r for r in selected if r[0]=='TIME']
        check(len(audits)==128 and len(cs)==1 and len(ts)==10,'mode coverage')
        expect=[(b,mix(t^0xabcdef01)%m,mix(t^0x127a9153)%n) for b in (0,bank-1) for t in range(64)]
        check([(int(r[3]),int(r[4]),int(r[5])) for r in audits]==expect,'audit coordinates')
        v=[tuple(map(float,r[6:9])) for r in audits];check(all(math.isfinite(x) for t in v for x in t),'nonfinite audit')
        rel=math.sqrt(sum((q-g)**2 for q,f,g in v)/max(1e-30,sum(q*q for q,f,g in v))); orig=math.sqrt(sum((f-g)**2 for q,f,g in v)/max(1e-30,sum(f*f for q,f,g in v)));mx=max(abs(q-g) for q,f,g in v)
        c=cs[0];check(c[3:6]==['128','0','1'],'determinism or finite output')
        check(all(math.isclose(x,float(y),rel_tol=1e-9,abs_tol=1e-12) for x,y in zip((rel,orig,mx),c[6:9])),'reported error mismatch')
        check(rel<=(0.2 if o==8 else 0.1 if a==16 else 0.002),'numerical threshold')
        timings={}
        for cache in (0,1):
            t=[r for r in ts if int(r[3])==cache];check([int(r[4]) for r in t]==list(range(5)),'sample coverage')
            check(all(int(r[5])==max(8,bank) and math.isfinite(float(r[6])) and float(r[6])>0 for r in t),'timing invalid')
            us=[1000*float(r[6])/int(r[5]) for r in t];med=statistics.median(us)
            timings['rotating' if cache else 'repeated']={'us':us,'median_us':med,'tflops':2*m*n*k/(med*1e6)}
        results[f'f{a}_out{o}']={'relative_l2_quantized':rel,'relative_l2_original':orig,'max_abs':mx,'timing':timings}
    # Paired comparisons must be based on the same quantized and original samples.
    refs=[]
    for a,o in sorted(modes):refs.append([r[3:8] for r in rows if r[0]=='AUDIT' and r[1:3]==[str(a),str(o)]])
    check(all(x==refs[0] for x in refs),'paired reference mismatch')
    for a in (refs[0][0],refs[0][63],refs[0][64],refs[0][127]):
        independently_check_ref(pair,int(a[0]),int(a[1]),int(a[2]),n,k,float(a[3]),float(a[4]))
    return {'pair':pair,'m':m,'n':n,'k':k,'bank':bank,'bank_bytes':int(bytes_),'l2_bytes':int(l2),'reported_clock_khz':int(clock),'modes':results}

if __name__=='__main__':
    import sys
    with zipfile.ZipFile(sys.argv[1]) as z:
        m=verify_zip(z);cfg=json.loads(z.read('protocol/config.json')); status=json.loads(z.read('completion.json'));count=0
        for key,p,mm,n,k in groups(cfg):
            raw=f'groups/{key}.csv'; marker=f'groups/{key}.json'
            if marker in m:
                check(raw in m,'missing raw checkpoint');r=validate_group(z.read(raw).decode(),p,mm,n,k)
                saved=json.loads(z.read(marker));check(saved['result']==r and saved['sha256']==m[raw] and saved['binary_sha256']==json.loads(z.read(f'build/p{p}.json'))['binary_sha256'],'checkpoint differs');count+=1
        for p,pair in enumerate(cfg['pairs']):
            marker=f'build/p{p}.json'
            if marker in m:
                d=verify_instructions(z.read(f'build/p{p}.ptx').decode(),z.read(f'build/p{p}.sass').decode(),pair)
                check(d==json.loads(z.read(marker))['instructions'],'build instruction mismatch')
        for name,h in cfg['prior'].items():check(m['protocol/'+name]==h,'prior archive mismatch')
        check(status['completed_groups']==count and (status['status']!='complete' or count==128),'completion coverage');print('PASS',count,'groups',count*8,'timing configurations',len(m),'manifest entries')
