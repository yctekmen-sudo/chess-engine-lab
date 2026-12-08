"""Verify actual PTX/SASS instructions in each native executable."""
import re
from baseline_validator import check

def verify(mode,ptx,sass):
    original=mode
    if mode=="layerprobe16":mode="halfprobe16"
    is_half=mode=="halfprobe16"
    mode = "components16" if mode in ("qkvprobe16","halfprobe16") else mode
    p=re.findall(r'mma\.sync\.aligned\.m16n8k32\.row\.col\.f\d+\.e\dm\d\.e\dm\d\.f\d+',ptx)
    s=re.findall(r'\bQMMA\.16832\.F\d+\.E\dM\d\.E\dM\d\b',sass)
    if mode=='fp32':
        check(re.search(r'\bfma\.rn\.f32\b',ptx) and re.search(r'\bFFMA\b',sass),'missing FP32 FMA')
        check(not re.search(r'\bmma\.sync\.|\b(?:HMMA|QMMA|IMMA)\.',ptx+'\n'+sass),'unexpected tensor MMA')
        return {'mode':mode,'tensor_mma':False}
    acc=mode[-2:];expected_p=f'mma.sync.aligned.m16n8k32.row.col.f{acc}.e4m3.e4m3.f{acc}';expected_s=f'QMMA.16832.F{acc}.E4M3.E4M3'
    check(p and s and set(p)=={expected_p} and set(s)=={expected_s},'wrong native FP8 instruction')
    pp=re.split(r'\.entry\s+',ptx)[1:];ss=re.split(r'Function\s*:\s*',sass)[1:]
    pn={x.split('(')[0].strip() for x in pp if expected_p in x};sn={x.splitlines()[0].strip() for x in ss if expected_s in x}
    check(pn==sn and len(pn)==(9 if mode.startswith(("defer","final","split","components")) else 7 if mode.startswith("mixed") else 4),'unexpected matched GEMM kernel entry points')
    check(len(re.findall(r'\bmma\.sync\.',ptx))==len(p) and len(re.findall(r'\b(?:HMMA|QMMA|IMMA)\.',sass))==len(s),'unexpected tensor arithmetic')
    if mode in ('final16','split16','components16'):
        phead=[x for x in pp if 'final_mixed_mm' in x.split('(')[0]];shead=[x for x in ss if 'final_mixed_mm' in x.splitlines()[0]]
        check(len(phead)==len(shead)==1 and re.search(r'\bfma\.rn\.f32\b',phead[0]) and re.search(r'\bFFMA\b',shead[0]),'missing mixed final-block FP32 kernel arithmetic')
    if mode=='components16':
        for name,count in [('attention_component',3),('av_projection',1)]:
            a=[x for x in pp if name in x.split('(')[0]];b=[x for x in ss if name in x.splitlines()[0]]
            check(len(a)==len(b)==count and all(re.search(r'\bfma\.rn\.f32\b',x) for x in a) and all(re.search(r'\bFFMA\b',x) for x in b),'missing component FP32 arithmetic '+name)
    if is_half:
        for name in ('attention_half','finish_qkv_half'):
            a=[x for x in pp if name in x.split('(')[0]];b=[x for x in ss if name in x.splitlines()[0]]
            check(len(a)==len(b)==3,'missing typed half kernel '+name)
            check({x.split('(')[0].strip() for x in a}=={x.splitlines()[0].strip() for x in b},'typed kernel mismatch '+name)
            if name=='attention_half':check(all(re.search(r'\bfma\.rn\.f32\b',x) for x in a) and all(re.search(r'\bFFMA\b',x) for x in b),'missing half attention FP32 arithmetic')
    return {'mode':original if is_half else mode,'kernels':sorted(pn),'ptx_mma':len(p),'sass_qmma':len(s),'expected_ptx':expected_p,'expected_sass':expected_s}
