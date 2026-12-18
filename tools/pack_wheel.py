# Molette : 16 phases d'un cran, calculees a partir de la photo (chaque point de la surface glisse d'un cran a l'autre
# et prend peu a peu la lumiere de sa nouvelle place). Usage : pack_wheel.py <photo> <rendu de la fente> <sortie.jpg>
import sys, numpy as np
from PIL import Image
from scipy.interpolate import PchipInterpolator as I
from scipy.ndimage import map_coordinates
A=np.asarray(Image.open(sys.argv[1]).convert('RGBA'),float)
cr=[27,32,40,51,67,83,101,123,148,179,215,260,319,385,469,559,661,773,881,985,1075,1157,1227,1287,1337,1377,1415,1441,1464,1482,1495,1504]   # creux
tp={11:280,12:342,13:415,14:500,15:599,16:707,17:818,18:927,19:1025,20:1113,21:1192,22:1259,23:1314,24:1361}                                        # arete claire suivante
u=[];y=[]
for k,c in enumerate(cr):
    u.append(k); y.append(c)
    if k in tp: u.append(k+.42); y.append(tp[k])
U2Y=I(u,y); Y2U=I(y,u)
x0,x1=398,627; W,H=116,560; S=W/(x1-x0)                                     # largeur utile de la fente ; la photo n'est que reduite
yc=(27+1510)/2; h=H/S; ys=yc+(np.arange(H*2)+.5-H)/(H*2)*h; xs=x0+(np.arange(W*2)+.5)/(W*2)*(x1-x0)
def frame(ph):
    uu=Y2U(ys)+ph; n=np.floor(ph); o=np.zeros((H*2,W*2,3))
    for d,w in((-1,ph),(0,1-ph)):
        yy=U2Y(np.clip(uu+d,0,len(cr)-1)); Yg=np.repeat(yy[:,None],W*2,1); Xg=np.repeat(xs[None],H*2,0)
        al=map_coordinates(A[...,3],[Yg,Xg],order=1)/255
        for c in range(3): o[...,c]+=w*map_coordinates(A[...,c]*A[...,3]/255,[Yg,Xg],order=1)
    return o
lin=lambda a:np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4); enc=lambda x:np.where(x<=.0031308,12.92*x,1.055*np.maximum(x,1e-9)**(1/2.4)-.055)
gain=float([l for l in open(sys.path[0]+'/../ArtRef.h') if 'GAIN' in l][0].split()[-1].rstrip('f'))
slot=enc(np.clip(lin(np.asarray(Image.open(sys.argv[2]).convert('RGB').resize((140,580)),float)/255)*gain,0,1))*255
slot[12:568,14:126]=np.minimum(slot[12:568,14:126],7)                        # fond de la fente
N=16; out=Image.new('RGB',(140*(N+1),580)); moy=0; t=np.linspace(0,1,H); tx=np.linspace(0,1,W)
ends=np.clip(np.minimum(t/.11,(1-t)/.07),0,1)**.7; side=np.clip(np.minimum(tx/.05,(1-tx)/.03),0,1)**.5      # la facade fait de l'ombre en haut, a gauche et en bas
from PIL import ImageDraw
m=Image.new('L',(W*4,H*4),0); ImageDraw.Draw(m).rounded_rectangle((0,0,W*4-1,H*4-1),60,fill=255); m=np.asarray(m.resize((W,H),Image.LANCZOS),float)[...,None]/255
for i in range(N):
    f=frame(i/N).reshape(H,2,W,2,3).mean((1,3)); f=enc(np.clip(lin(f/255)*1.75,0,1))*255*ends[:,None,None]*side[None,:,None]
    c=slot.copy(); c[10:570,12:128]=c[10:570,12:128]*(1-m)+f*m; moy=moy+lin(np.clip(c,0,255)/255)/N; out.paste(Image.fromarray(np.clip(c,0,255).round().astype('uint8')),(i*140,0))
out.paste(Image.fromarray((enc(moy)*255).clip(0,255).round().astype('uint8')),(N*140,0))     # 17e image : moyenne d'un cran entier = flou de mouvement
out.save(sys.argv[3],quality=95,subsampling=0)
