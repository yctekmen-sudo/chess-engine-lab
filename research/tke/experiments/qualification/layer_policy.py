"""Static H2 mode allocation. Layer indices are zero-based."""
MODES=('fp32','norm16','all16','rebuild16','qkhalf16','qklate16','qksecond16','qkearly16','qkall16','qkvall16')
BATCHES=(1,8,32,64)
BASE=('fp32','norm16','all16','qkhalf16')
MASKS={'rebuild16':0,'qkhalf16':0x4000,'qklate16':0x7c00,'qksecond16':0x7f80,'qkearly16':0x007f,'qkall16':0x7fff,'qkvall16':0x7fff}
PROBES=tuple(m for m in MASKS if m!='rebuild16')
POLICIES={'norm16':'norm','all16':'all','rebuild16':'all',**{m:m[:-2] for m in PROBES}}
def layers(m):return [i for i in range(15) if MASKS.get(m,0)&(1<<i)]
def split_bytes(m,b):return b*64*(0 if m=='rebuild16' else 6144 if m=='qkvall16' else 5120)
def scratch_delta(m,b):return split_bytes(m,b)-(b*64*3072 if MASKS[m]==0x7fff else 0)
