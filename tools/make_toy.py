# Piano jouet, modelise hors ligne a 4x la frequence : tiges d'acier encastrees frappees par un marteau de plastique dur,
# caisse en bois, deux polarisations par tige (battement), petits ecarts d'accord d'une tige a l'autre.
# Aucun enregistrement reel de piano jouet n'a de licence assez claire pour etre redistribue.
import numpy as np
from scipy.signal import resample_poly, fftconvolve
R=44100; O=4
def rod(note,seed):
    g=np.random.default_rng(seed); sr=R*O; f0=440*2**((note-69)/12); T=float(np.interp(note,[48,60,72,84,96],[3.2,2.8,2.1,1.3,.8])); n=int((T+.3)*sr); t=np.arange(n)/sr; y=np.zeros((2,n))
    # rapports d'une tige encastree-libre, legerement elargis par la fixation
    rat=[1,6.267,17.547,34.386,56.84]; lev=[1,.50,.22,.085,.03]; dec=[1,.30,.10,.045,.025]
    for k,(r,l,d) in enumerate(zip(rat,lev,dec)):
        f=f0*r*(1+g.normal(0,.0035) if k else 1)
        if f>19000: continue
        for p in range(2):
            fp=f+(g.uniform(.25,.9) if p else 0)*(1+.3*k); a=l*(1 if p==0 else g.uniform(.25,.5)); tau=T*d/3.2*(1 if p==0 else .75); s=a*np.exp(-t/tau)*np.sin(2*np.pi*fp*t+g.uniform(0,.6))
            pan=.5+g.uniform(-.16,.16); y[0]+=s*np.cos(pan*np.pi/2); y[1]+=s*np.sin(pan*np.pi/2)
    # octave de caisse : la tige fait sonner le bois, fondamentale epaissie
    y+=.16*np.exp(-t/(T/5))*np.sin(2*np.pi*f0*2.003*t)
    # marteau : contact de 0,35 ms, puis choc mecanique dans la caisse
    w=int(.00035*sr); pulse=np.hanning(w); pulse/=pulse.sum(); y=np.stack([fftconvolve(c,pulse)[:n] for c in y])
    m=int(.09*sr); tm=np.arange(m)/sr; box=np.zeros((2,m))
    for f,a,tau in[(172,.5,.020),(318,.7,.016),(545,.6,.012),(890,.5,.008),(1430,.4,.006),(2350,.35,.004),(4100,.25,.0025)]:
        for c in range(2): box[c]+=a*np.exp(-tm/tau)*np.sin(2*np.pi*f*(1+g.normal(0,.02))*tm+g.uniform(0,6))
    nz=g.normal(0,1,(2,m))*np.exp(-tm/.0022)*.35; y[:,:m]+=.16*(box+nz)
    y*=np.minimum(1,t/.0002); return resample_poly(y,1,O,axis=1).T
