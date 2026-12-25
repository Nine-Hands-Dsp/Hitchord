# Prepare les echantillons libres (CC0) du plugin : attaque calee, hauteur mesuree, niveau egalise, boucle fondue, OGG Vorbis.
# Usage : make_samples.py <dossier des bibliotheques> <assets/samples>.  Sources et licences : assets/samples/LICENCES.txt
import sys, os, re, glob, struct, numpy as np, soundfile as sf
from scipy.signal import resample_poly, butter, sosfilt
from math import gcd
SRC,OUT=sys.argv[1:3]; SR=44100; os.makedirs(OUT,exist_ok=True)
for f in glob.glob(OUT+'/*.ogg'): os.remove(f)
V=SRC+'/VCSL/'; N={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
def nm(s): m=re.match(r'([A-G])(#?)(-?\d)',s); return 12*(int(m[3])+1)+N[m[1]]+(1 if m[2] else 0)
def load(f):
    x,r=sf.read(f,always_2d=True); x=x[:,:2] if x.shape[1]>1 else np.repeat(x,2,1)
    if r!=SR: g=gcd(r,SR); x=resample_poly(x,SR//g,r//g,axis=0)
    return x-x.mean(0)
def pitch(x,guess):            # hauteur reelle (midi), cherchee a +-60 cents autour de la note nommee, a l'octave pres
    s=x[int(.12*SR):int(.12*SR)+2**16].mean(1); s=s*np.hanning(len(s)); F=np.abs(np.fft.rfft(s,2**18)); fr=SR/2**18; best=(0,guess)
    for o in(-12,0,12,24):
        for c in np.arange(-.6,.6,.01):
            f=440*2**((guess+o+c-69)/12); e=0
            for h in range(1,7):
                k=int(round(f*h/fr))
                if k+2<len(F): e+=np.sqrt(F[k-1:k+2].max())/h**.35
            f2=f/2; k=int(round(f*1.5/fr)); e-=.8*np.sqrt(F[k-2:k+3].max()) if k+3<len(F) else 0
            if e>best[0]: best=(e,guess+o+c)
    return best[1]
K=butter(2,[120,7000],'band',fs=SR,output='sos')
def level(x,a=0,b=1.2):
    y=sosfilt(K,x,axis=0)[int(a*SR):int(b*SR)]; w=int(.05*SR); return max(np.sqrt((y[i:i+w]**2).mean()) for i in range(0,max(1,len(y)-w),w//2))
def onset(x,th=.02):
    m=np.abs(x).max(1); i=int(np.argmax(m>th*m.max())); i=max(0,i-int(.003*SR)); x=x[i:].copy(); n=int(.0015*SR); x[:n]*=np.linspace(0,1,n)[:,None]; return x
def loop(x,s0,e0,xf):           # boucle : fin choisie pour ressembler au debut, puis fondu croise a puissance constante
    s=int(s0*SR); X=int(xf*SR); ref=x[s-X:s].mean(1); e1=min(len(x)-1,int(e0*SR)); best=(-9,e1)
    for e in range(e1-int(.25*SR),e1,7):
        seg=x[e-X:e].mean(1); c=np.dot(seg,ref)/(np.linalg.norm(seg)*np.linalg.norm(ref)+1e-9)
        if c>best[0]: best=(c,e)
    c,e=best; t=np.linspace(0,1,X)[:,None]; a,b=np.cos(t*np.pi/2),np.sin(t*np.pi/2); g=1/np.sqrt(1+2*a*b*max(0,c)); y=x[:e].copy()
    r=np.sqrt((x[e-X:e]**2).mean()/((x[s-X:s]**2).mean()+1e-12)); y[e-X:e]=(x[e-X:e]*a+x[s-X:s]*r*b)*g
    # niveau ramene au meme point sur la boucle (pas de saut)
    ramp=np.linspace(0,1,e-s)[:,None]; y[s:e]*=(1/r)**ramp; y[e:e]=0; tail=y[s:s+3000]; return np.vstack([y,tail]),s,e,c
man=[]; tot=0
def put(bank,i,x,root,vel,lo,hi,la=0,lb=0,q=.62,tgt=.1):
    global tot; pk=np.abs(x).max(); g=min(tgt/level(x,0 if la==0 else .3),.97/pk); x=x*g; n=f'{bank}_{i:02d}.ogg'
    sf.write(OUT+'/'+n,x.astype('float32'),SR,format='OGG',subtype='VORBIS',compression_level=1-q); tot+=os.path.getsize(OUT+'/'+n)
    man.append(f'{bank} {n} {root:.3f} {lo} {hi} {vel} {la} {lb} {tgt/(level(x,0 if la==0 else .3)):.4f}')
def keys(rs):
    r=sorted(rs); return {x:(0 if i==0 else int(np.floor((r[i-1]+x)/2))+1, 127 if i==len(r)-1 else int(np.floor((x+r[i+1])/2))) for i,x in enumerate(r)}
def bank(name,files,dur=None,lp=None,q=.62):       # files : (chemin, note nommee, velocite 0/1)
    L=[]
    for f,n,v in files:
        x=onset(load(f)); r=pitch(x,n); L.append((r,v,x,f))
    i=0
    for v in sorted({l[1] for l in L}):
        S=[l for l in L if l[1]==v]; k=keys([l[0] for l in S])
        for r,_,x,f in sorted(S,key=lambda l:l[0]):
            la=lb=0; c=0
            if lp:
                e=min(lp[1],len(x)/SR-lp[3]); y,la,lb,c=loop(x,lp[0],e,lp[2])
            else:
                d=dur(r) if callable(dur) else dur; y=x[:int(d*SR)].copy(); m=min(len(y),int(.35*len(y))); y[-m:]*=(np.cos(np.linspace(0,np.pi/2,m))**1.5)[:,None]
            print(f'{name:8s} {os.path.basename(f)[:40]:40s} hauteur {r:7.2f} v{v} {len(y)/SR:5.1f}s boucle {la/SR:.2f}-{lb/SR:.2f} c={c:.2f}'); put(name,i,y,r,v,*k[r],la,lb,q); i+=1
G=lambda p:sorted(glob.glob(glob.escape(V)+os.path.dirname(p)+'/**/'+os.path.basename(p),recursive=True))
P=lambda f,pat:nm(re.search(pat,os.path.basename(f))[1])
pd=lambda r:float(np.interp(r,[24,48,72,96],[9,8,6,2.5]))
st=G('Chordophones/Zithers/Grand Piano, Steinway B/*.wav'); bank('grand',[(f,P(f,r'Close_([A-G]#?-?\d)'),0 if 'vl2' in f else 1) for f in st],pd,q=.6)
bank('felt',[(f,P(f,r'rr1_([A-G]#?-?\d)'),0) for f in G('Chordophones/Zithers/Upright Piano, Knight/*.wav')],pd,q=.6)
bank('txep',[(f,P(f,r'_([A-G]#?-?\d)_vl'),0 if 'vl1' in f else 1) for f in G('Electrophones/TX81Z/FM Piano/*.wav')],lambda r:float(np.interp(r,[24,96],[6,2])),q=.5)
bank('chime',[(f,P(f,r'sus_([A-G]#?-?\d)'),0) for f in G('Idiophones/Struck Idiophones/Hand Chimes/*.wav')][::2],5.0,q=.5)
bank('glass',[(f,P(f,r'_([A-G]#?-?\d)_'),0) for f in G('Idiophones/Friction Idiophones/Wine Glasses/*Slow*ain.wav')],lp=(1.6,9,.9,.4))
bank('bowvib',[(f,P(f,r'bowed_([A-G]#?-?\d)'),0) for f in G('Idiophones/Struck Idiophones/Vibraphone/Vibes_bowed*.wav')],lp=(1.2,6,.6,.8))
bank('organ',[(f,P(f,r'Quiet_([A-G]#?-?\d)'),0) for f in G('Aerophones/Edge-blown Aerophones/Pipe Organ/NT5_Man3*.wav') if re.search(r'_(C|F#)\d',f)],lp=(1.0,4.5,.5,.8))
C=glob.escape(SRC+'/VSCO-2-CE/Strings/'); ce=[(f,P(f,r'vib_([A-G]#?-?\d)'),0) for f in glob.glob(C+'Cello Section/susvib/*v1_1.wav')]; vi=[(f,P(f,r'[vV]ib_([A-G]#?-?\d)'),0) for f in glob.glob(C+'Violin Section/susVib/*v1.wav')]; va=[(f,P(f,r'vib_([A-G]#?-?\d)'),0) for f in glob.glob(C+'Viola Section/susvib/*v1_1.wav')]
ce.sort(key=lambda t:t[1]); va.sort(key=lambda t:t[1]); vi.sort(key=lambda t:t[1])
bank('str',ce[:8:2]+[t for t in va if t[1]>=50][1:2]+[t for t in vi if t[1]>=59][0::2],lp=(1.0,5,.8,.5))
# Piano electrique a lamelles (version GM CC0 de son auteur) : boucles et decroissance du fichier d'origine rendues dans l'echantillon
D=SRC+'/Discord-SFZ-GM-Bank/Discord GM/Melodic/'; Z=[]
for l in open(D+'005-Electric Piano 1.sfz'):
    m=re.search(r'sample=(.*?\.wav) lokey=(\d+) hikey=(\d+) pitch_keycenter=(\d+) ampeg_hold=([\d.]+) ampeg_decay=([\d.]+)',l)
    if not m: continue
    b=open(D+m[1],'rb').read(); i=b.find(b'smpl'); x,r=sf.read(D+m[1],always_2d=True); a,e=struct.unpack('<II',b[i+8+44:i+8+52]) if i>0 else (len(x)-2,len(x)-1)
    n=int(float(np.interp(int(m[4]),[29,60,96],[8,7,3]))*r); idx=np.arange(n); idx=np.where(idx<=e,idx,a+(idx-a)%(e-a+1)); y=x[idx,0]; h=int(float(m[5])*r); d=float(m[6])*r
    env=np.ones(n); t=np.arange(max(0,n-h)); env[h:]=10**(-100*t/d/20) if h<n else 1; y=y*env; k=int(.3*n); y[-k:]*=np.cos(np.linspace(0,np.pi/2,k))**1.5
    if r!=SR: g=gcd(r,SR); y=resample_poly(y,SR//g,r//g)
    y=onset(np.repeat(y[:,None],2,1)); Z.append((pitch(y,int(m[4])),int(m[2]),int(m[3]),y[:,:1]))
for i,(r,lo,hi,y) in enumerate(Z): print('tine',round(r,2),lo,hi,round(len(y)/SR,1)); put('tine',i,y,r,0,0 if i==0 else lo,127 if i==len(Z)-1 else hi,q=.6)
# Piano jouet modelise (tools/make_toy.py) : une tige tous les deux demi-tons, accord d'origine garde a quelques cents
import make_toy
for bk,kd,ec,sd in(('toy','toy',.10,7),('toyold','old',.24,11),('mbox','box',.05,13)):
    gg=np.random.default_rng(sd); T=list(range(41,102,3 if kd=='box' else 2))
    for i,n in enumerate(T): st=T[1]-T[0]; y=make_toy.rod(n+float(np.clip(gg.normal(0,ec),-2*ec,2*ec)),100*sd+n,kd); m=int(.2*len(y)); y[-m:]*=np.linspace(1,0,m)[:,None]; put(bk,i,y,n,0,0 if i==0 else n-(st-1)//2,127 if i==len(T)-1 else n+st//2,q=.6)
# Piano droit ancien (CC0) : le desaccord naturel entre les cordes est dans l'enregistrement ; l'ecart d'une note a l'autre est garde, limite a 7 cents
W=sorted([(nm(os.path.basename(f)),f) for f in glob.glob(SRC+'/oldpiano/samples/*.flac')]); W=[w for w in W if 28<=w[0]<=100]; D=[]
for n,f in W: x=onset(load(f)); D.append((n,x,pitch(x,n)))
med=np.median([p-n for n,_,p in D]); D=D[::2] if len(D)>40 else D
for i,(n,x,p) in enumerate(D):
    e=p-n-med; loc=np.median([q-k-med for k,_,q in D[max(0,i-3):i+4]]); w=float(np.clip(e-loc,-.07,.07)); y=x[:int(pd(n)*SR)].copy(); m=int(.35*len(y)); y[-m:]*=(np.cos(np.linspace(0,np.pi/2,m))**1.5)[:,None]
    lo=0 if i==0 else (D[i-1][0]+n)//2+1; hi=127 if i==len(D)-1 else (n+D[i+1][0])//2; print('worn',n,'mesure %.2f'%p,'ecart garde %+.0f cents'%(w*100),lo,hi,'%.1fs'%(len(y)/SR)); put('worn',i,y,p-w,0,lo,hi,q=.6)
open(OUT+'/samples.txt','w').write('\n'.join(man)+'\n'); print(len(man),'fichiers',round(tot/1e6,2),'Mo')
