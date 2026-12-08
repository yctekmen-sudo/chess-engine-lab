"""Offline FP8 encoding and numerical diagnostics; no timing claims."""
import numpy as np

def lut(fmt):
    e,m,b=(4,3,7) if fmt=='E4M3' else (5,2,15)
    u=np.arange(256,dtype=np.int32); exp=(u>>m)&((1<<e)-1); man=u&((1<<m)-1)
    v=np.where(exp==0,man/(1<<m)*2.**(1-b),(1+man/(1<<m))*2.**(exp-b));v=np.where(u&128,-v,v)
    if fmt=='E4M3':v[(exp==15)&(man==7)]=np.nan
    else:
        v[(exp==31)&(man==0)]=np.where(u[(exp==31)&(man==0)]&128,-np.inf,np.inf);v[(exp==31)&(man!=0)]=np.nan
    return v.astype(np.float32)

def encode(x,fmt):
    x=np.asarray(x,dtype=np.float32); assert np.isfinite(x).all()
    t=lut(fmt);p=t[:127 if fmt=='E4M3' else 124];a=np.abs(x);i=np.searchsorted(p,a).clip(1,len(p)-1);j=i-1
    choose=(a-p[j]>p[i]-a)|((a-p[j]==p[i]-a)&((j&1)!=0));q=np.where(choose,i,j).astype(np.uint8);q|=(np.signbit(x).astype(np.uint8)<<7);return q

def stats(x):
    x=np.asarray(x);assert np.isfinite(x).all();a=np.abs(x).ravel();s=a[::max(1,a.size//65536)]
    return dict(count=int(a.size),max_abs=float(a.max()),min=float(x.min()),max=float(x.max()),rms=float(np.sqrt(np.mean(np.square(x,dtype=np.float64)))),zero=int(np.count_nonzero(a==0)),abs_percentiles=dict(zip(['p50','p95','p99','p99.9'],map(float,np.percentile(s,[50,95,99,99.9])))),percentile_sample=int(s.size))

def quant_stats(x,q,fmt):
    t=lut(fmt);y=t[q];cap=float(np.nanmax(t[np.isfinite(t)]));a=np.abs(x);nz=x!=0
    return dict(over_range=int(np.count_nonzero(a>cap)),rounded_to_zero=int(np.count_nonzero(nz&(y==0))),relative_l2=compare(x,y)['relative_l2'],max_finite=cap)

def compare(ref,got):
    ref=np.asarray(ref);got=np.asarray(got);ok=np.isfinite(ref)&np.isfinite(got);n=int(ok.sum());out={'count':int(ref.size),'finite_pairs':n,'ref_nonfinite':int((~np.isfinite(ref)).sum()),'got_nonfinite':int((~np.isfinite(got)).sum())}
    if n:
        r=ref[ok].astype(np.float64);g=got[ok].astype(np.float64);d=g-r;ad=np.abs(d);out.update(relative_l2=float(np.linalg.norm(d)/max(np.linalg.norm(r),1e-30)),mean_signed=float(d.mean()),max_abs=float(ad.max()),p99_abs=float(np.percentile(ad,99)))
    return out

def audit_coords(m,n,seed):
    rng=np.random.default_rng(seed);i=rng.choice(m*n,size=min(256,m*n),replace=False);return i//n,i%n

def dot(a,b,r,c):return np.einsum('ij,ij->i',a[r].astype(np.float64),b[c].astype(np.float64))
