# Assemble les rendus 3D en images du plugin (JPEG) et mesure la reflectance moyenne de chaque matiere
import sys, numpy as np
from PIL import Image, ImageFilter
A=sys.argv[1]; O=sys.argv[2]; get=lambda n: Image.open(f'{A}/{n}.png').convert('RGB')
def flat(n):     # les coins transparents de la facade passent sur noir
    m=Image.open(f'{A}/{n}.png'); b=Image.new('RGB',m.size,(0,0,0)); b.paste(m,(0,0),m); return b
lin=lambda a:np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
uW,uB=flat('up_W'),flat('up_B')
for n,m in(('up_W',uW),('up_B',uB),('dn_W',get('dn_W')),('dn_B',get('dn_B'))): m.save(f'{O}/{n}.jpg',quality=93,subsampling=0)
atl={c:Image.new('RGB',(3000,3000)) for c in 'WB'}; R0={c:np.asarray(get(f'st00_{c}').resize((500,500)),float) for c in 'WB'}
for i in range(33):
    R={c:np.asarray(get(f'st{i:02d}_{c}').resize((500,500))).copy() for c in 'WB'}
    for c in 'WB':      # tout ce qui ne bouge pas (bague, cuvette) est repris de la premiere image : aucun fremissement
        r=R[c].astype(float); d=np.asarray(Image.fromarray(np.abs(r-R0[c]).max(2).astype('uint8')).filter(ImageFilter.GaussianBlur(3)),float); k=np.clip((d-3)/5,0,1)[...,None]
        atl[c].paste(Image.fromarray((R0[c]*(1-k)+r*k).round().astype('uint8')),((i%6)*500,(i//6)*500))
for c in 'WB': atl[c].save(f'{O}/stick_{c}.jpg',quality=93,subsampling=0)
# la molette vient de tools/pack_wheel.py
w,b=(lin(np.asarray(x,float)/255) for x in(uW,uB)); d=(w-b).mean(2)
KW,G,X0=350,20,1230; FW=(4*KW+G)/3
def box(x,y,wd,h): return d[int(y+h*.2):int(y+h*.8),int(x+wd*.2):int(x+wd*.8)].mean()
keys=np.mean([box(X0+i*370,785,KW,880) for i in range(4)]); fn=[box(X0+i*(FW+G),115,FW,320) for i in range(3)]; shell=d[900:1700,40:1180].mean()*0+np.median(d[620:960,60:500]); 
sw,sb=(lin(np.asarray(get(f'st00_{s}'),float)/255) for s in 'WB'); st=(sw-sb).mean(2)[190:310,190:310].mean()
r=[shell,keys,*fn,st,1.0]; print('refs',r)
open(f'{O}/../../ArtRef.h','w').write('#pragma once\n// mesure par tools/pack_art.py\n#define ART_REF '+', '.join('%.4ff'%x for x in r)+'\n#define ART_GAIN_B %.4ff\n'%(0.85/keys))
