"""Fixed schedule, balanced mode order across four shards."""
MODES=('fp32','all16','rebuild16','qkall16','qkvall16')
BATCHES=(1,8,32,64)
SHARDS=tuple(range(4))
def label(s,m,b):return f's{s}-{m}-b{b}'
def schedule():
    for j,b in enumerate(BATCHES):
        for i in SHARDS:
            order=MODES if (j+i)%2==0 else MODES[::-1]
            k=(j+i)%len(order)
            for m in order[k:]+order[:k]:yield i,m,b
