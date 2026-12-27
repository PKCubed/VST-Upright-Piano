#!/usr/bin/env python3
"""Cut, clean, level and tune one long recording into a sample set.
Usage: make_samples.py recording.flac notes.json outdir
notes.json: list of {name, midi, start, end}  (seconds)"""
import sys,json,os,numpy as np,soundfile as sf,scipy.signal as ss
src,notes,out=sys.argv[1:4]; os.makedirs(out,exist_ok=True)
x,sr=sf.read(src); notes=json.load(open(notes))
N,H=4096,1024
f=np.fft.rfftfreq(N,1/sr)
def stft(s): return ss.stft(s,sr,nperseg=N,noverlap=N-H,axis=0,padded=True)[2]   # f,ch,t
def noise_near(t):                       # steady room noise around time t, per bin and channel
    a=max(int(8*sr),int((t-70)*sr)); b=min(int(354*sr),int((t+70)*sr))
    P=np.abs(stft(x[a:b]))**2
    n=np.percentile(P,12,axis=2)/-np.log(1-.12)       # percentile -> mean for exp. distribution
    return n
def denoise(s,n,floor=10**(-22/20),over=1.7):
    Z=stft(s); P=np.abs(Z)**2; n=n[:,:,None]*over
    G=np.ones_like(P); prev=np.zeros(P.shape[:2]); a=.93
    for i in range(P.shape[2]):
        post=P[:,:,i]/n[:,:,0]
        xi=a*prev+(1-a)*np.maximum(post-1,0)
        if i and P[:,:,i].sum()>4*P[:,:,i-1].sum(): xi=np.maximum(post-1,0)   # attack: react at once
        g=xi/(1+xi); prev=g*g*post; G[:,:,i]=np.maximum(g,floor)
    g=np.sqrt((G**2).mean(axis=1,keepdims=True)); g=np.repeat(g,P.shape[1],1)  # same gain L/R keeps the image
    Z=Z*g; M=np.abs(Z).mean(1); on=int(np.argmax(M.sum(0)))+int(.35*sr/H)   # clicks in the tail: cap to the local median
    from scipy.ndimage import median_filter
    md=median_filter(M,size=(1,25)); cap=np.where(M>2.0*md,1.2*md/(M+1e-12),1); cap[f<300]=1; cap[:,:on]=1; Z=Z*cap[:,None,:]
    y=ss.istft(Z,sr,nperseg=N,noverlap=N-H,freq_axis=0,time_axis=2)[1]
    y=y.T if y.shape[0]==2 else y
    return y[:len(s)]
def cents(s,k):                          # weighted by partial strength, corrected for stiffness
    f0=440*2**((k-69)/12); m=s.mean(1)[int(.08*sr):int(2.6*sr)]; M=1<<20
    S=np.abs(np.fft.rfft(m*np.hanning(len(m)),M)); F=np.fft.rfftfreq(M,1/sr); r=[]
    for h in range(1,9):
        fn=f0*h
        if fn>6000 and h>1: break
        w=np.where((F>fn*.97)&(F<fn*1.035))[0]; p=w[S[w].argmax()]
        q=S[p]/np.median(S[(F>fn*.85)&(F<fn*1.15)])
        if q>(5 if k>=106 else 30): r.append((h,1200*np.log2(F[p]/fn),np.log(q)))
    if not r: return 0.
    h,c,w=map(np.array,zip(*r)); w=w/h**.5
    if len(h)>=4: A=np.stack([np.ones(len(h)),h**2.],1); return float(np.linalg.lstsq(A*w[:,None],c*w,rcond=None)[0][0])
    return float((c*w).sum()/w.sum())
info=[]
for q in notes:
    a,b,k=q['start'],q['end'],q['midi']; pre=.4
    s=x[int((a-pre)*sr):int(b*sr)]
    hp=min(90,max(38,.72*440*2**((k-69)/12)))
    n=noise_near(a); y=denoise(s,n)
    y=ss.sosfiltfilt(ss.butter(3,hp,'hp',fs=sr,output='sos'),y,axis=0)
    # exact onset: first time the fast envelope passes 12% of the first peak
    e=ss.sosfilt(ss.butter(2,120,'hp',fs=sr,output='sos'),y.mean(1)); w=int(.0015*sr)
    e=np.sqrt(np.convolve(e**2,np.ones(w)/w,'same')); L=int((pre-.1)*sr); pk=e[L:L+int(.25*sr)].max()
    on=L+np.argmax(e[L:]>.12*pk); st=max(0,on-int(.004*sr))
    y=y[st:]
    # end where the note has sunk into the room
    h=int(.1*sr); E=10*np.log10(np.add.reduceat((y**2).mean(1),np.arange(0,len(y)-h,h))/h+1e-14)
    al=np.where(E>E.max()-52)[0][-1]; T=min(len(y),int((al+6)*h)); y=y[:T].copy()
    fi=int(.002*sr); y[:fi]*=np.sin(np.linspace(0,np.pi/2,fi))[:,None]**2
    fo=int(min(.45*T,4*sr)); y[-fo:]*=(np.cos(np.linspace(0,np.pi/2,fo))**2)[:,None]
    q['cents']=round(cents(s[int(pre*sr):],k),1); info.append((q,y))
# loudness: even out, but keep a gentle slope towards the top
from scipy.signal import bilinear_zpk
def loud(y): 
    z=ss.sosfilt(ss.butter(1,180,'hp',fs=sr,output='sos'),y[:int(.9*sr)],axis=0); return 10*np.log10((z**2).mean()+1e-14)
ld=np.array([loud(y) for _,y in info]); ks=np.array([q['midi'] for q,_ in info])
target=-23-np.maximum(0,ks-72)*.17
for (q,y),l,t in zip(info,ld,target):
    g=10**((t-l)/20); y=y*g; p=np.abs(y).max()
    if p>.89: print('peak limited',q['name'],round(20*np.log10(.89/p),1)); y=y*.89/p
    q['file']=f"{q['midi']:03d}_{q['name'].replace('#','s')}.flac"; q['gain_db']=round(20*np.log10(g),1); q['seconds']=round(len(y)/sr,2)
    d=(np.random.default_rng(1).random(y.shape)-np.random.default_rng(2).random(y.shape))/32768
    sf.write(f"{out}/{q['file']}",np.round((y+d)*32767).clip(-32768,32767).astype(np.int16),sr,subtype='PCM_16')
    print(f"{q['name']:4s} {q['seconds']:6.2f}s  tuning {q['cents']:+6.1f}c  gain {q['gain_db']:+.1f}dB peak {20*np.log10(np.abs(y).max()):.1f}")
json.dump([q for q,_ in info],open(out+'/map.json','w'),indent=1)
