import numpy as np,sys
def load(n,rate): return np.fromfile(n,'<i2').reshape(-1,2).astype(float).mean(1),rate
def spec(x,rate,N):
    s=len(x)/N; w=int(rate*.05); win=np.hanning(w); fb=np.geomspace(60,8000,61); F=np.fft.rfftfreq(w*2,1/rate); ix=np.digitize(F,fb); out=np.zeros((N//3-2,60))
    for i in range(len(out)):
        a=int(i*3*s); q=x[a:a+w]
        if len(q)<w: break
        p=np.abs(np.fft.rfft(q*win/ w,w*2))**2; out[i]=[p[ix==b].sum() for b in range(1,61)]
    return np.sqrt(out)
for g in ('wizwarv','ironswrv','metroidv'):
  for m in (3,5):
    r,_=load('o-%s-%d-ref.pcm'%(g,m),48000); R=spec(r,48000,6020)
    for k in ('old','new'):
        x,_=load('o-%s-%d-%s.pcm'%(g,m,k),44100); X=spec(x,44100,6000); bestv=(-1,)
        for l in range(-2,4):
            a=X[max(0,-l):]; b=R[max(0,l):]; n=min(len(a),len(b)); a,b=a[:n],b[:n]
            na,nb=np.linalg.norm(a,axis=1),np.linalg.norm(b,axis=1); on=nb>nb.max()*.05; c=(a*b).sum(1)[on]/(na[on]*nb[on]+1e-9)
            G=(na[on]*nb[on]).sum()/(na[on]**2).sum(); lv=np.abs(20*np.log10((na[on]*G+1e-3)/(nb[on]+1e-3)))
            if c.mean()>bestv[0]: bestv=(c.mean(),np.median(lv),np.percentile(lv,90),on.sum())
        print(g,'play' if m else 'title',k,'same tones %.3f, loudness off by %.1f dB (typical), %.1f dB (worst tenth), %d moments'%bestv)
