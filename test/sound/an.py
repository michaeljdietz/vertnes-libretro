import numpy as np,sys
def env(n,rate):
    x=np.fromfile(n,'<i2').reshape(-1,2).astype(float).mean(1); k=int(round(rate/60)) if rate==48000 else None
    N=6000+(20 if '-ref' in n else 0); step=len(x)/N; e=[]
    x=x-np.convolve(x,np.ones(2001)/2001,'same')
    c=np.concatenate([[0],np.cumsum(x*x)]); i=(np.arange(N+1)*step).astype(int); return np.sqrt((c[i[1:]]-c[i[:-1]])/np.diff(i))
def best(a,b):
    r=(-2,0)
    for l in range(-30,31):
        p,q=(a[l:],b[:len(b)-l]) if l>=0 else (a[:l],b[-l:])
        if p.std() and q.std(): r=max(r,(np.corrcoef(p,q)[0,1],l))
    return r
g,m=sys.argv[1:3]; o,n,r=(env('o-%s-%s-%s.pcm'%(g,m,k),v) for k,v in (('old',44100),('new',44100),('ref',48000)))
r=r[:6000] if 0 else r; k=best(n,r[:6000])[1]; r=r[-k:6000-k] if k<0 else np.concatenate([np.zeros(k),r])[:6000]
P=[np.fromfile('o-%s-%s-%s.pic'%(g,m,k),'<u8') for k in ('old','new')]; d=np.nonzero(P[0]!=P[1])[0]
def ringing(e): q=r<r.max()*.01; l=best(e,r)[1]; e=np.roll(e,-l); return 100*np.mean(e[q]>e.max()*.03) if q.any() else float('nan'), q.sum()
print(g,m,'pictures',len(P[0]),'different',len(d),('first at %d'%d[0]) if len(d) else '','| loudness match old %.3f new %.3f (shift %d)'%(best(o,r)[0],best(n,r)[0],best(n,r)[1]),'| quiet in Nestopia: %d frames, still sounding old %.0f%% new %.0f%%'%(ringing(o)[1],ringing(o)[0],ringing(n)[0]))
for a in range(0,len(r),1000):
    s=slice(a,a+1000); print('   %5d: old %5.2f new %5.2f'%(a,best(o[s],r[s])[0],best(n[s],r[s])[0]),end='')
print()
