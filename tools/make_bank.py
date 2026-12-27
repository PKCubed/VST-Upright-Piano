#!/usr/bin/env python3
"""Pack the sample folder into the one bank the plugin embeds.  make_bank.py bank.bin samples/noises samples/close [samples/felt ...]
samples/noises: kinds 2 to 7 = key release, sustain pedal down, up, key tap, quiet pedal down, up. Releases have key 36 for the deep ones, 72 for the others. The rest are playable sets:
Each folder is one set: 0 = the normal sound, 1 = quiet pedal from the top opening, 2 = quiet pedal from behind the piano. Hammer knocks come from the first.
Two folders joined with + (samples/felt-soft+samples/felt-medium) make one set.
map.json gives every recording its key, its velocity (vel), and group/take: takes of one group are repeats, played in turn.
Which recording a key press uses is decided in src/Bank.cpp."""
import sys,json,struct,numpy as np,soundfile as sf,scipy.signal as ss,io
out,REL,*D=sys.argv[1:]; d=D[0]; E=[]; M=sorted([dict(q,set=i,dir=f,group=q['group']+100*j) for i,x in enumerate(D) for j,f in enumerate(x.split('+')) for q in json.load(open(f+'/map.json'))],key=lambda q:(q['set'],q['midi'],q['group'],q['take'])); key=lambda q:(q['set'],q['midi'],q['group']); ids=sorted({key(q) for q in M}); assert len(ids)<255
for q in M:
    v=round(np.mean([p['vel'] for p in M if key(p)==key(q)]))
    E.append(((0,q['midi'],q['set'],0),q['cents'],(ids.index(key(q)),v,q['take'],0),open(f"{q['dir']}/{q['file']}",'rb').read()))
M=[q for q in M if q['set']==0]; top=[max([q for q in M if q['midi']==k and q['take']==0],key=lambda q:q['vel']) for k in sorted({q['midi'] for q in M if q['vel']>80})[-3:]]
for q in top:      # hammer knock: the top keys are almost all wood and felt below 1.7 kHz
    y,sr=sf.read(f"{d}/{q['file']}"); y=ss.sosfiltfilt(ss.butter(4,[70,1700],'bp',fs=sr,output='sos'),y[:int(.32*sr)],axis=0)
    n=int(.2*sr); y[-n:]*=(np.cos(np.linspace(0,np.pi/2,n))**2)[:,None]; y*=.35/np.abs(y).max()
    b=io.BytesIO(); sf.write(b,y,sr,format='FLAC',subtype='PCM_16'); E.append(((1,60,0,0),0.,(0,0,0,0),b.getvalue()))
for q in json.load(open(REL+'/map.json')): E.append(((2+['release','down','up','tap','quiet_down','quiet_up'].index(q['kind']),36 if q.get('low') else 72,0,0),0.,(0,0,0,0),open(f"{REL}/{q['out']}",'rb').read()))
off=8+24*len(E); h=b'BNK4'+struct.pack('<I',len(E)); body=[]
for a,c,x,b in E: h+=struct.pack('<4BfII4B4x',*a,c,off,len(b),*x); off+=len(b); body.append(b)
open(out,'wb').write(h+b''.join(body)); print(len(E),'regions in',len(ids),'groups',off//1024,'KB')
