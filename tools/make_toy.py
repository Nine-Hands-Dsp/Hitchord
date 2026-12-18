# Pianos jouets et boite a musique, modelises hors ligne a 4x la frequence : tiges d'acier encastrees, marteau de plastique dur,
# caisse en bois, mecanique qui claque, deux polarisations par tige (battement), accord approximatif.
# Aucun enregistrement reel de piano jouet trouve n'a de licence assez claire pour etre redistribue.
import numpy as np
from scipy.signal import resample_poly, fftconvolve, butter, sosfilt
R=44100; O=4
def rod(note,seed,kind='toy'):
    g=np.random.default_rng(seed); sr=R*O; f0=440*2**((note-69)/12); box=kind=='box'; old=kind=='old'
    T=float(np.interp(note,[40,60,72,84,100],[5.5,4.8,3.8,2.4,1.2] if box else [3.4,2.9,2.2,1.4,.8])); n=int((T+.3)*sr); t=np.arange(n)/sr; y=np.zeros((2,n))
    rat=[1,6.267,17.547,34.386,56.84]                                        # tige encastree-libre
    lev=[1,.16,.05,.015,0] if box else [1,.95,.60,.28,.12] if not old else [1,1.25,.75,.40,.18]
    dec=[1,.35,.12,.05,.03] if box else [1,.42,.20,.10,.05]
    for k,(r,l,d) in enumerate(zip(rat,lev,dec)):
        f=f0*r*(1+g.normal(0,.012 if old else .006) if k else 1)
        if f>19000 or l==0: continue
        l=l*(1 if k==0 else g.uniform(.7,1.3))
        for p in range(2):
            fp=f+(g.uniform(.5,2.2) if p else 0)*(1+.4*k)*(2 if old else 1); a=l*(1 if p==0 else g.uniform(.35,.7)); tau=T*d/3.0*(1 if p==0 else .75); s=a*np.exp(-t/tau)*np.sin(2*np.pi*fp*t+g.uniform(0,.6)); pan=.5+g.uniform(-.22,.22); y[0]+=s*np.cos(pan*np.pi/2); y[1]+=s*np.sin(pan*np.pi/2)
    if not box:                                                              # torsion et barre porte-tiges : le cote "casserole"
        for q,a,tt in[(2.76,.34,.22),(4.13,.22,.12),(8.9,.20,.06)]:
            f=f0*q*(1+g.normal(0,.02))
            if f<16000:
                for c in range(2): y[c]+=a*g.uniform(.7,1.3)*np.exp(-t/tt)*np.sin(2*np.pi*f*t+g.uniform(0,6))
    w=int((.0002 if not box else .0004)*sr); pulse=np.hanning(w); pulse/=pulse.sum(); y=np.stack([fftconvolve(c,pulse)[:n] for c in y])
    if old:                                                                  # tige qui frise contre sa voisine
        bz=np.tanh(6*y/np.abs(y).max()); hp=butter(2,2200,'high',fs=sr,output='sos'); y+=sosfilt(hp,bz,axis=1)*np.exp(-t/.35)*.30*np.abs(y).max()
    m=int(.16*sr); tm=np.arange(m)/sr; bx=np.zeros((2,m)); sc=1.5 if not box else .5
    for f,a,tau in[(148,.9,.034),(236,1.0,.030),(392,.9,.022),(640,.8,.016),(1010,.6,.011),(1720,.6,.007),(2900,.5,.004),(5200,.4,.0025)]:
        for c in range(2): bx[c]+=a*np.exp(-tm/tau)*np.sin(2*np.pi*f*(1+g.normal(0,.03))*tm+g.uniform(0,6))
    cl=np.zeros((2,m)); d0=int(g.uniform(.004,.009)*sr); cl[:,d0:]=(g.normal(0,1,(2,m))*np.exp(-tm/.0016))[:,:m-d0]*.5      # la touche tape le fond
    y[:,:m]+=.17*sc*(bx+g.normal(0,1,(2,m))*np.exp(-tm/.0025)*.6+cl)*np.abs(y).max()/1.6
    y*=np.minimum(1,t/.00015); return resample_poly(y,1,O,axis=1).T
