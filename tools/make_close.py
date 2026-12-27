#!/usr/bin/env python3
"""The 3 ft recording -> samples/close, or the quiet pedal recording -> samples/felt. Uses every processor core, takes well under a minute.
Usage: make_close.py recording.flac takes-close.json outdir [like=samples/close/map.json gain=8.5 loss=5 near=16]
like: place this recording on the same loudness scale as a finished one. gain: how many dB higher the recorder was turned up. loss: how many dB the quiet pedal takes away
at the same finger strength (kLoss in src/Engine.hpp), so a quieter sound does not count as a softer press.
usual: the velocity of the middle press of every key, for a recording that was all played equally softly (then loudness does not tell the velocity). keep: most repeats per group
match: a finished folder whose loudness, key by key, this one should have
takes: {name, midi, layer (0 soft, 1 medium), start, next}  (seconds; next = where something else begins)
       voices (optional): [[from,to],...] seconds into the note where someone talks
       stop (optional): end the note here at the latest, because a key release or a voice follows
Microphone and piano never moved, so how loud a press came out says how hard the key was hit. Every press therefore gets
its own velocity, and presses of a note with nearly the same velocity form a group that the plugin alternates between."""
import os; os.environ['OMP_NUM_THREADS']=os.environ['OPENBLAS_NUM_THREADS']='1'
import sys,json,numpy as np,soundfile as sf,scipy.signal as ss
from multiprocessing import Pool
from recording import Recording
from scipy.ndimage import median_filter,uniform_filter,uniform_filter1d,gaussian_filter1d,maximum_filter1d
SRC,TAKES,OUT=sys.argv[1:4]; OPT=dict(a.split('=') for a in sys.argv[4:]); REC=Recording(SRC); sr=REC.samplerate; TOTAL=REC.frames/sr; KEEP=int(OPT.get('keep',3)); LONGEST=20.; NEAR=int(OPT.get('near',10))     # presses within NEAR velocities of each other are repeats; the best KEEP of them stay
SIZES=(4096,8192,16384,32768)           # analysis lengths: short ones follow the hammer, long ones tell a string from the noise right next to it
CURVE=[-40.,-24.,-14.,0.,3.1],[1,30,64,100,127]     # loudness in dB -> velocity. The same table as strength() in src/Engine.hpp
FAINTEST=int(OPT.get("faintest",45))    # softer presses are close to the room noise; a slightly firmer one turned down hisses less (about 6 dB at velocity 30)
BALANCE=[21,36,48,60,72,84,96,108],[-3.,-.5,0,0,-1.4,-3.9,-7.5,-12.]     # dB, average of both passes over all 212 presses
db=lambda p:10*np.log10(p+1e-14)
def read(a,b): a=max(0,int(a*sr)); return REC.read(a,int(min(b,TOTAL)*sr),'float32').astype(float)
def stft(s,N): return ss.stft(s,sr,nperseg=N,noverlap=N-N//4,axis=0,padded=True)[2]       # f,ch,t
def env(y,lo,hi,w=.01):
    e=ss.sosfiltfilt(ss.butter(2,[lo,min(hi,.45*sr)],'bp',fs=sr,output='sos'),y,axis=0).mean(1)**2; h=int(w*sr); n=len(e)//h; return db(e[:n*h].reshape(n,h).mean(1))
def quiet(slot):                         # room noise in one minute: average of its quietest moments
    x=read(slot*60,slot*60+60); r=[]
    for N in SIZES: P=np.abs(stft(x,N))**2; f=np.fft.rfftfreq(N,1/sr); lev=P[(f>90)&(f<8000)].sum((0,1)); r.append(P[:,:,lev<=np.percentile(lev,3)].mean(2))
    return r
def clean(s,n,onset,k):
    """Strings and hammer apart. Strings: openings only a few Hz wide around each overtone, so hardly any noise fits through.
    What is left (hammer, wood) is over quickly and closes for good. Every gain is one smooth fade that never reopens, so nothing flickers."""
    i=3 if k<=62 else 2 if k<=86 else 1; faded,full=strings(s,n[i],onset,SIZES[i]); return faded+hammer(s-full,n[0],onset)
def fade(M,on):                          # M: how far above the noise -> gain that only ever falls
    M[:,:on+3]=M[:,on:on+4].max(1,keepdims=True); M=np.minimum.accumulate(M,axis=1); return M/(1+M)
def hold(M,frames): w=int(frames)|1; return maximum_filter1d(M,w,axis=1,origin=-(w//2),mode='constant')
def back(Z,N,L): y=ss.istft(Z,sr,nperseg=N,noverlap=N-N//4,freq_axis=0,time_axis=2)[1]; return (y if y.shape[1]==2 else y.T)[:L]
def strings(s,n,onset,N,over=3.):
    step=N/4/sr; Z=stft(s.astype(np.float32),N); T=Z.shape[2]; on=min(int(round(onset/step)),T-5); P=(np.abs(Z)**2/n[:,:,None]).mean(1); hz=sr/N; f=np.arange(len(P))*hz
    a=min(on+max(1,int(.25/step)),T-2); body=P[:,a:max(a+2,min(on+int(1.5/step)+1,T))].mean(1); wide=int(70/hz)|1
    near=maximum_filter1d(body,2*int(8/hz)+1); peak=(body==near)&(body>np.maximum(8*median_filter(body,wide),5))&(f>24)     # overtones: sharp peaks well above what surrounds them
    open_=np.convolve(peak,np.ones(5),'same')>0                                                                            # just wide enough for the tone itself
    w=max(1,int(.25/step)); M=np.maximum(uniform_filter1d(maximum_filter1d(P,5,axis=0),w,axis=1)/over-1,0)[open_]
    G=np.zeros_like(P); G[open_]=fade(hold(M,2.2/step),on)                                                                 # strings beat: a dip that comes back within 2.2 s stays open
    G[:,on+3:]=np.minimum(gaussian_filter1d(G[:,on+3:],max(.5,.07/step),axis=1),G[:,on+2:on+3])
    return back(Z*G[:,None],N,len(s)),back(Z*open_[:,None,None],N,len(s))
def hammer(s,n,onset,over=3.2):
    N=4096; step=N/4/sr; f=np.fft.rfftfreq(N,1/sr); Z=stft(s.astype(np.float32),N); T=Z.shape[2]; on=min(int(round(onset/step)),T-5); P=(np.abs(Z)**2/n[:,:,None]).mean(1)
    m=np.abs(Z).mean(1); q=m[f>1500][::3]; jump=(q>2.2*median_filter(q,size=(1,25))).mean(0); bad=np.convolve(jump>.12,np.ones(3),'same')>0; bad[:on+int(.35/step)]=False   # clicks after the strike hit all frequencies at once
    for i in np.where(bad)[0]: md=np.median(m[:,max(on+8,i-14):i+15],axis=1); g=np.minimum(1,1.2*md/(m[:,i]+1e-12)); Z[:,:,i]*=g[:,None]; P[:,i]*=g**2
    mix=np.clip((np.arange(T)-on-2)/8,0,1)[None]; snr=uniform_filter(P,size=(5,3))*(1-mix)+uniform_filter(P,size=(5,13))*mix
    G=gaussian_filter1d(fade(hold(np.maximum(snr/over-1,0),.12/step),on),.7,axis=0); G[:,on+3:]=np.minimum(gaussian_filter1d(G[:,on+3:],3.,axis=1),G[:,on+2:on+3])
    return back(Z*G[:,None],N,len(s))
def cents(s,k):                          # weighted by partial strength, corrected for stiffness
    f0=440*2**((k-69)/12); m=s.mean(1)[int(.05*sr):int(2.6*sr)]; M=1<<20; S=np.abs(np.fft.rfft(m*np.hanning(len(m)),M)); F=np.fft.rfftfreq(M,1/sr); r=[]
    if k>=88:                            # up here the strings of one key can be 20 cents apart: aim for the middle of what sounds
        w=(F>f0*.96)&(F<f0*1.04); P=S[w]**2; P[P<P.max()*.06]=0; return float((1200*np.log2(F[w]/f0)*P).sum()/P.sum())
    for h in range(1,9):
        fn=f0*h
        if fn>6000 and h>1: break
        w=np.where((F>fn*.97)&(F<fn*1.035))[0]; p=w[S[w].argmax()]; q=S[p]/np.median(S[(F>fn*.85)&(F<fn*1.15)])
        if q>(5 if k>=100 else 30): r.append((h,1200*np.log2(F[p]/fn),np.log(q)))
    if not r: return 0.
    h,c,w=map(np.array,zip(*r)); w=w/h**.5
    if len(h)>=4: A=np.stack([np.ones(len(h)),h**2.],1); return float(np.linalg.lstsq(A*w[:,None],c*w,rcond=None)[0][0])
    return float((c*w).sum()/w.sum())
def survey(q):                           # when was the key let go, how strong is the take, anything disturbing it
    k,a,b=q['midi'],q['start'],q['next']; f0=440*2**((k-69)/12); y=read(a-.3,b); e=env(y,max(60,f0*.8),max(900,f0*4)); e=np.convolve(e,np.ones(5)/5,'same'); n=len(e); end=n-int(100*min(1.7,.2*(b-a)))   # the last moments hold the key coming up and the hand moving
    if k<90:                             # a damper makes a fast drop that never comes back
        for i in range(max(130,n-min(450,int(.45*n))),min(end,n-25)):
            if e[i-12:i-7].mean()-e[i+10:i+15].mean()>8 and e[i+12:min(i+130,n-12)].max(initial=-200)<e[i-10]-7 and e[i-10]>-72: end=i-8; break   # a beating string dips too, but recovers
    hi=env(y,2500,12000); md=median_filter(hi,31); t=np.arange(len(hi)); bad=float(np.maximum(hi-md-9,0)[(t>90)&(t<end-10)&(hi>-88)].sum())
    return dict(q,end=round(min(q.get('stop',1e9),a-.3+end*.01),2),strength=round(float(e[25:110].max()),1),bad=round(bad,1))
def cut(job):
    q,n=job; k,a=q['midi'],q['start']; pre=min(.4,a); s=read(a-pre,q['end']); f0=440*2**((k-69)/12); y=clean(s,n,pre,k)
    y=ss.sosfiltfilt(ss.butter(3,min(90,max(24,.55*f0)),'hp',fs=sr,output='sos'),y,axis=0)
    # exact start: first time the fast envelope passes 12% of the first peak
    e=ss.sosfilt(ss.butter(2,120,'hp',fs=sr,output='sos'),y.mean(1)); w=int(.0015*sr); e=np.sqrt(np.convolve(e**2,np.ones(w)/w,'same')); L=int((pre-.06)*sr); pk=e[L:L+int(.25*sr)].max()
    on=L+int(np.argmax(e[L:]>.12*pk)); y=y[max(0,on-int(.003*sr)):]
    h=int(.1*sr); E=db(np.add.reduceat((y**2).mean(1),np.arange(0,len(y)-h,h))/h); al=np.where(E>E.max()-66)[0][-1]; T=min(len(y),int((al+6)*h),int(LONGEST*sr)); y=y[:T].copy()
    fi=int(.0015*sr); y[:fi]*=np.sin(np.linspace(0,np.pi/2,fi))[:,None]**2; fo=int(min(.45*T,4*sr)); y[-fo:]*=(np.cos(np.linspace(0,np.pi/2,fo))**2)[:,None]
    for t in q.get('ticks',[]):          # a tick in the recording (something in the room or the case), found by hand: turn the highs down for those few milliseconds
        i=int((t-.011)*sr); m=int(.022*sr); hi=ss.sosfiltfilt(ss.butter(2,1500,'hp',fs=sr,output='sos'),y,axis=0)[i:i+m]; y[i:i+m]-=.75*np.hanning(m)[:,None]*hi
    if q.get('voices'): y=unvoice(y,q['voices'])
    z=ss.sosfilt(ss.butter(1,180,'hp',fs=sr,output='sos'),y[:int(.9*sr)],axis=0); return dict(q,cents=round(cents(s[int(pre*sr):],k),1),loud=float(db((z**2).mean())),lr=float(db((z[:,0]**2).mean())-db((z[:,1]**2).mean()))),y
def unvoice(y,spans):                    # someone talking over a ringing note: for those moments no frequency may be louder than a straight line (in dB) from just before to just after
    N=2048; H=N//4; Z=ss.stft(y,sr,nperseg=N,noverlap=N-H,axis=0)[2]; m=np.abs(Z); T=m.shape[2]; w=int(.25*sr/H)
    for a,b in spans:
        i,j=int((a-.12)*sr/H),int((b+.15)*sr/H)
        if j>=T-3: continue
        lo=np.log(m[:,:,max(3,i-w):i].mean(2)+1e-9); hi=np.log(m[:,:,j:j+w].mean(2)+1e-9); x=np.linspace(0,1,j-i); cap=1.2*np.exp(lo[:,:,None]*(1-x)+np.maximum(hi,lo-9)[:,:,None]*x)
        g=np.minimum(1,cap/(m[:,:,i:j]+1e-12)); Z[:,:,i:j]*=uniform_filter1d(g,3,axis=2); m=np.abs(Z)
    return back(Z,N,len(y))
def save(job):
    q,y,seed=job; r=np.random.default_rng(seed); d=(r.random(y.shape)-r.random(y.shape))/32768; sf.write(f"{OUT}/{q['file']}",np.round((y+d)*32767).clip(-32768,32767).astype(np.int16),sr,subtype='PCM_16')
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True); [os.remove(f'{OUT}/{x}') for x in os.listdir(OUT) if x.endswith('.flac')]
    with Pool(max(2,min(10,os.cpu_count()-2))) as p:
        T=p.map(survey,json.load(open(TAKES)),chunksize=2)
        Q=[np.array(q) for q in zip(*p.map(quiet,range(int(TOTAL//60)),chunksize=1))]              # a low note can still ring in its minute's quiet moments:
        noise=[np.minimum(q,1.5*np.median(q,axis=0)) for q in Q]                                                           # never take more for noise than what the whole recording has
        R=p.map(cut,[(q,[x[min(len(x)-1,int(q['start']//60))] for x in noise]) for q in T],chunksize=1); lr=float(np.median([q['lr'] for q,_ in R])); print('left/right balance as recorded: %+.1f dB'%lr)
        if 'like' in OPT:               # the recorder stood a little to one side of where it was: same left/right balance as the other recording
            x=10**((float(np.median([m['lr'] for m in json.load(open(OPT['like']))]))-lr)/40); [y.__imul__(np.array([x,1/x])) for _,y in R]
        same={k:float(np.median([q['cents'] for q,_ in R if q['midi']==k])) for k in {q['midi'] for q,_ in R}}   # one tuning figure per note: its strings are the same in every take
        for q,_ in R: q['cents']=round(same[q['midi']],1)
        bal=lambda k:float(np.interp(k,*BALANCE)); ref=float(np.median([q['loud']-bal(q['midi']) for q,_ in R if q['layer']==1] or [0]))      # the usual medium press is velocity 100
        if 'like' in OPT: ref=float(np.mean([-23-m['gain_db']+m['limited_db']-m['rel'] for m in json.load(open(OPT['like']))]))+float(OPT['gain'])-float(OPT['loss'])
        for q,_ in R: q['rel']=round(q['loud']-bal(q['midi'])-ref,1); q['vel']=int(round(float(np.interp(q['rel'],*CURVE))))
        if 'usual' in OPT:              # one careful pass at one strength: the middle press of every key gets this velocity, the others follow from how much louder or softer they are
            for k in {q['midi'] for q,_ in R}:
                m=[q for q,_ in R if q['midi']==k]; mid=sorted(q['rel'] for q in m)[(len(m)-1)//2]
                for q in m: q['vel']=max(FAINTEST,int(round(float(np.interp(q['rel']-mid+np.interp(float(OPT['usual']),CURVE[1],CURVE[0]),*CURVE)))))
        if 'like' not in OPT: print('usual soft press %.1f dB below the usual medium one'%-np.median([q['rel'] for q,_ in R if q['layer']==0]))
        all_=R; R=[]
        faint=[q for q,_ in all_ if q['vel']<FAINTEST]; print(len(faint),'faintest presses left out:',' '.join(f"{q['name']}@{q['vel']}" for q in faint)); all_=[x for x in all_ if x[0]['vel']>=FAINTEST]
        for k in sorted({q['midi'] for q,_ in all_}):
            left=sorted([x for x in all_ if x[0]['midi']==k],key=lambda x:x[0]['vel']); g=0; want=min(12.,3+.1*max(0,108-k))
            while left:
                near=[x for x in left if x[0]['vel']<=left[0][0]['vel']+NEAR]; left=left[len(near):]; near.sort(key=lambda x:min(12,x[0]['bad']/6)+6*max(0,want-(x[0]['end']-x[0]['start']))/want)
                R+=[(dict(q,group=g,take=i),y) for i,(q,y) in enumerate(near[:KEEP])]; g+=1
        jobs=[]
        full=lambda y:float(db((y[:int(.7*sr)]**2).mean())); match=None
        if 'match' in OPT:              # as loud over all frequencies as the takes in that folder, key by key: both are played as one set, and the low end was caught a little differently
            m=json.load(open(OPT['match']+'/map.json')); ks=sorted({q['midi'] for q in m}); match=ks,[np.mean([full(sf.read(f"{OPT['match']}/{q['file']}")[0]) for q in m if q['midi']==k]) for k in ks]
        for q,y in R:                    # stored at one level per key (the keyboard's own balance, smoothed); the engine's velocity curve then plays each press exactly as loud as it was recorded
            t=-23+float(np.interp(q['midi'],*BALANCE)); g=10**((t-q['loud'])/20); g=10**((np.interp(q['midi'],*match)-full(y))/20) if match else g; pk=np.abs(y).max()*g; lim=min(1,.89/pk); y=y*g*lim
            q.update(file=f"{q['midi']:03d}_{q['name'].replace('#','s')}_v{q['vel']:03d}_{q['take']+1}.flac",gain_db=round(20*np.log10(g*lim),1),limited_db=round(20*np.log10(lim),1),seconds=round(len(y)/sr,2)); jobs.append((q,y,len(jobs)))
        p.map(save,jobs,chunksize=1)
    M=[{a:b for a,b in q.items() if a not in('loud',)} for q,_ in R]; json.dump(M,open(OUT+'/map.json','w'),indent=1)
    for q in M: print(f"{q['name']}v{q['vel']}/{q['take']+1} {q['seconds']}s {q['cents']:+.0f}c g{q['gain_db']:+.0f} S{q['strength']:.0f} bad{q['bad']:.0f} lim{q['limited_db']:.0f} lr{q['lr']:+.0f}",end=' | ')
    print('\n',len(M),'files',round(sum(q['seconds'] for q in M)),'s',sum(os.path.getsize(f"{OUT}/{q['file']}") for q in M)>>20,'MB')
