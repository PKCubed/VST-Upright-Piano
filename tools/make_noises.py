#!/usr/bin/env python3
"""The piano's own small noises -> samples/noises.  make_noises.py folder-with-recordings takes-noises.json outdir
kinds: release = a key coming back up, tap = a key landing at the bottom, down / up = the sustain pedal, quiet_down / quiet_up = the quiet pedal.
at (seconds): the loudest moment for release and tap, the very beginning for the pedal. low = 1: a deep one, for the lowest keys.
Room noise is faded out, and everything ends before the strings' faint ring takes over. All come out equally loud; the engine sets their level."""
from recording import Recording
import sys,os,json,numpy as np,soundfile as sf,scipy.signal as ss
from scipy.ndimage import uniform_filter,uniform_filter1d,maximum_filter1d,minimum_filter1d
src,takes,out=sys.argv[1:4]; N=1024; H=N//4; CLICK=.05; SHAPE=dict(release=(.045,.6,.025,.45),tap=(.012,.45,.004,.36),down=(.0,1.3,.04,.9),up=(.0,.9,.04,.6),quiet_down=(.0,.8,.04,.5),quiet_up=(.0,1.,.04,.7))   # before `at`, length, fade in, fade out
def quiet(y,sr): f,t,Z=ss.stft(y,sr,nperseg=N,noverlap=N-H,axis=0); P=(np.abs(Z)**2).mean(1); lev=P[(f>90)&(f<8000)].sum(0); return P[:,lev<=np.percentile(lev,8)].mean(1)
os.makedirs(out,exist_ok=True); [os.remove(f'{out}/{x}') for x in os.listdir(out)]; M=[]; have={}; count={}
for q in json.load(open(takes)):
    if q['file'] not in have: R=Recording(f"{src}/{q['file']}"); y,sr=R.read(),R.samplerate; have[q['file']]=(y,sr,quiet(y,sr))
    y,sr,noise=have[q['file']]; kind=q['kind']; pre,length,fi,fo=SHAPE[kind]; t=q['at']
    if kind=='tap': b=y[int((t-.06)*sr):int((t+.08)*sr)].mean(1); e=np.sqrt(np.convolve(ss.sosfilt(ss.butter(2,150,'hp',fs=sr,output='sos'),b)**2,np.ones(96)/96,'same')); t+=-.06+int(np.argmax(e>.25*e.max()))/sr      # exactly where it begins, so it answers at once
    if kind not in('release','tap'):               # a slow foot: skip the first creep, so the thump comes a tenth of a second after the pedal moves
        b=ss.sosfiltfilt(ss.butter(2,[60,1000],'bp',fs=sr,output='sos'),y[int(t*sr):int((t+.45)*sr)],axis=0); w=int(.03*sr); t=max(t,t+np.argmax(np.convolve((b**2).mean(1),np.ones(w)/w,'same'))/sr-.1)
    a=int((t-.3)*sr); s=y[a:a+int((.3+length+.3)*sr)]; Z=ss.stft(s,sr,nperseg=N,noverlap=N-H,axis=0)[2]; e=(np.abs(Z)**2).mean((1))[4:].sum(0); p=int(np.argmax(e[int(.25*sr/H):int((.3+length/2)*sr/H)]))+int(.25*sr/H)
    snr=np.maximum(uniform_filter((np.abs(Z)**2).mean(1)/noise[:,None],size=(5,5))/3-1,0); snr[:,p+3:]=np.maximum.accumulate(snr[:,p+3:][:,::-1],axis=1)[:,::-1]                                      # after the loudest moment it only ever closes
    G=uniform_filter(snr/(1+snr),size=(3,3)); x=ss.istft(Z*G[:,None],sr,nperseg=N,noverlap=N-H,freq_axis=0,time_axis=2)[1]; x=x if x.shape[1]==2 else x.T
    x=ss.sosfilt(ss.butter(2,90 if kind=='release' else 60,'hp',fs=sr,output='sos'),x,axis=0)[int((.3-pre)*sr):][:int(length*sr)].copy(); fi=int(fi*sr); fo=int(fo*sr)
    x[:fi]*=(np.sin(np.linspace(0,np.pi/2,fi))**2)[:,None]; x[-fo:]*=(np.cos(np.linspace(0,np.pi/2,fo))**2)[:,None]
    w=int(.05*sr); level=lambda x:.1/np.sqrt(np.convolve((x**2).mean(1),np.ones(w)/w,'valid').max()); x*=level(x)
    hi=ss.sosfiltfilt(ss.butter(2,900,'hp',fs=sr,output='sos'),x,axis=0); m=int(.003*sr)|1; g=np.minimum(1,CLICK/(maximum_filter1d(np.abs(hi).max(1),m)+1e-9)); x-=hi*(1-uniform_filter1d(minimum_filter1d(g,m),m))[:,None]; x*=level(x)   # sharp clicks stand out badly in music: hold them down
    x*=min(1,.9/np.abs(x).max()); count[kind]=count.get(kind,0)+1
    n=f"{kind}_{count[kind]:02d}{'_low' if q.get('low') else ''}.flac"; sf.write(f'{out}/{n}',x,sr,subtype='PCM_16'); M.append(dict(q,out=n))
json.dump(M,open(out+'/map.json','w'),indent=1); print(count)
