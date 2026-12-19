import bpy, math, sys, random
from mathutils import Vector
# Calques neutres de la facade : W = matieres teintables blanches, B = noires.
# Le plugin calcule couleur = B + teinte * (W - B), donc chaque couleur est modifiable en direct.
W_PX, SAMP, OUT = 2800, int(sys.argv[1]), sys.argv[2]
ONLY = sys.argv[3].split(',') if len(sys.argv)>3 else None
ONE=(1,1,1); SK=dict(body=ONE,met=.8,ro=.42,key=ONE,fn=[ONE]*3,stick=ONE)
W,H=28.,18.; PRESS=-1
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene
def mat(n,c,met=0,ro=.5,bump=0,scale=60,coat=0,spec=.5,emis=0,sss=0):
    m=bpy.data.materials.new(n); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*c,1); b.inputs['Metallic'].default_value=met; b.inputs['Roughness'].default_value=ro
    b.inputs['Coat Weight'].default_value=coat; b.inputs['Specular IOR Level'].default_value=spec
    if emis: b.inputs['Emission Color'].default_value=(*c,1); b.inputs['Emission Strength'].default_value=emis
    if bump:
        g=nt.nodes.new('ShaderNodeTexCoord'); t=nt.nodes.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value=scale; t.inputs['Detail'].default_value=4
        u=nt.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value=bump; u.inputs['Distance'].default_value=.02
        nt.links.new(g.outputs['Object'],t.inputs['Vector']); nt.links.new(t.outputs['Fac'],u.inputs['Height']); nt.links.new(u.outputs['Normal'],b.inputs['Normal'])
    return m
def mesh(n,v,f,m=None,smooth=False):
    me=bpy.data.meshes.new(n); me.from_pydata(v,[],f); me.update(); o=bpy.data.objects.new(n,me); S.collection.objects.link(o)
    if m: me.materials.append(m)
    if smooth:
        for p in me.polygons:p.use_smooth=True
    return o
def rr(cx,cy,w,h,r,n=14):
    p=[]
    for (sx,sy,a0) in((1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)):
        for i in range(n+1):
            a=math.radians(a0+90*i/n); p.append((cx+sx*(w/2-r)+r*math.cos(a),cy+sy*(h/2-r)+r*math.sin(a)))
    return p
def circ(cx,cy,r,n=96): return [(cx+r*math.cos(2*math.pi*i/n),cy+r*math.sin(2*math.pi*i/n)) for i in range(n)]
def loft(n,rings,m=None,cap0=True,cap1=True,smooth=True):
    v=[];f=[];k=len(rings[0][0])
    for pts,z in rings: v+=[(x,y,(z(x,y) if callable(z) else z)) for x,y in pts]
    for a in range(len(rings)-1):
        for i in range(k): j=(i+1)%k; f.append((a*k+i,a*k+j,(a+1)*k+j,(a+1)*k+i))
    if cap0:f.append(tuple(reversed(range(k))))
    if cap1:f.append(tuple(range((len(rings)-1)*k,len(rings)*k)))
    return mesh(n,v,f,m,smooth)
Y=lambda y:H-y
body=mat('body',SK['body'],SK['met'],SK['ro'],.22,26)
well=mat('well',(.012,.012,.013),0,.55)
keym=mat('key',SK['key'],0,.46,.05,40,coat=.12)
# --- chassis
b=.16
shell=loft('shell',[(rr(W/2,H/2,W,H,1.5),-2),(rr(W/2,H/2,W,H,1.5),-b)]+[(rr(W/2,H/2,W-2*b*(1-math.cos(t)),H-2*b*(1-math.cos(t)),1.5-b*(1-math.cos(t))),-b+b*math.sin(t)) for t in [math.pi/2*i/6 for i in range(1,7)]],body,smooth=False)
# (cx,cy,l,h) ; ordre : 2 4 6 / 1 3 5 7
KW,G,X0=3.5,.2,12.3
KEYS=[(X0+KW*.5+G*.5+KW/2+i*(KW+G),6.15,KW,3.0) for i in range(3)]+[(X0+KW/2+i*(KW+G),11.6+.65,KW,8.8) for i in range(4)]
FW=(4*KW+3*G-2*G)/3
FN=[(X0+FW/2+i*(FW+G),2.75,FW,3.2) for i in range(3)]
SCR=(6.35,3.6,10.5,5.0); WH=(10.9,12.9,1.3,5.6); JOY=(5.0,12.75)
cut=[]
def prism(p,d): cut.append((p,d))
for x,y,w_,h_ in KEYS+FN: prism(rr(x,Y(y),w_,h_,.5),1.2)
prism(rr(SCR[0],Y(SCR[1]),SCR[2]+.1,SCR[3]+.1,.42),.5)
prism(rr(WH[0],Y(WH[1]),WH[2],WH[3],.4),1.7)
prism(circ(JOY[0],Y(JOY[1]),2.45),2.3)
pit=.46
for j in range(4):
    for i in range(12-(j%2)): prism(circ(6.5+(i+.5*(j%2))*pit,Y(7.05+j*pit*.866),.13,20),.7)
v=[];f=[]
for p,d in cut:
    o=len(v);k=len(p); v+=[(x,y,-d) for x,y in p]+[(x,y,1) for x,y in p]
    f+=[tuple(o+i for i in reversed(range(k))),tuple(o+k+i for i in range(k))]+[(o+i,o+(i+1)%k,o+k+(i+1)%k,o+k+i) for i in range(k)]
c=mesh('cut',v,f,well); c.hide_render=True
mo=shell.modifiers.new('b','BOOLEAN'); mo.object=c; mo.solver='EXACT'; mo.operation='DIFFERENCE'
try: mo.material_mode='TRANSFER'
except Exception as e: print(e)
bv=shell.modifiers.new('e','BEVEL'); bv.width=.045; bv.segments=3; bv.limit_method='ANGLE'; bv.angle_limit=math.radians(50); bv.harden_normals=False
# --- touches creusees
def rs(p,n=200):
    L=[0]
    for i in range(len(p)): a,b_=p[i],p[(i+1)%len(p)]; L.append(L[-1]+math.hypot(b_[0]-a[0],b_[1]-a[1]))
    o=[];k=0
    for q in range(n):
        t=L[-1]*q/n
        while L[k+1]<t:k+=1
        a,b_=p[k],p[(k+1)%len(p)]; u=(t-L[k])/max(L[k+1]-L[k],1e-9); o.append((a[0]+(b_[0]-a[0])*u,a[1]+(b_[1]-a[1])*u))
    return o
def key(n,cx,cy,w,h,r,top,m,dish):
    R=[(rs(rr(cx,cy,w,h,r)),-1.1),(rs(rr(cx,cy,w,h,r)),top-.2)]
    for i in range(1,8):
        t=math.pi/2*i/7; q=.2*(1-math.cos(t)); R.append((rs(rr(cx,cy,w-2*q,h-2*q,max(r-q,.05))),top-.2+.2*math.sin(t)))
    base=rs(rr(cx,cy,w-.4,h-.4,r-.2)); RD=min(w,h)/2-.22; qx,qy=max((w-h)/2,0),max((h-w)/2,0)
    def z(x,y):
        u=min(1,abs(x-cx)/(w/2-.2)); t=min(1,abs(y-cy)/(h/2-.2))
        return top-dish*(1-u*u)**2*(1-t**(2 if h<1.6*w else 6))**2
    for i in range(1,45):
        k=1-i/45; R.append(([(cx+(x-cx)*k,cy+(y-cy)*k) for x,y in base],z))
    return loft(n,R,m)
for i,(x,y,w_,h_) in enumerate(KEYS): key('k%d'%i,x,Y(y),w_-.16,h_-.16,.44,.42-(.24 if i==PRESS else 0),keym,.16)
for (x,y,w_,h_),c_ in zip(FN,SK['fn']): key('f',x,Y(y),w_-.16,h_-.16,.44,.42,mat('f',c_,0,.4,.03,40,coat=.2),.16)
# --- ecran
loft('glass',[(rr(SCR[0],Y(SCR[1]),SCR[2],SCR[3],.38),-.4),(rr(SCR[0],Y(SCR[1]),SCR[2],SCR[3],.38),-.05)],mat('glass',(.002,.002,.003),0,.3,spec=.12),smooth=False)
# --- molette crantee (axe horizontal)
v=[];f=[];n=40; RR=2.75; zc=-RR+.40; prof=[]
for i in range(n*8):
    a=2*math.pi*i/(n*8); t=(i%8)/8; rr_=RR-.14*min(1,max(0,(abs(t-.5)*2-.4)*3)); prof.append((a,rr_))
xs=[-.56,-.5,.5,.56]
for xi,x in enumerate(xs):
    for a,r in prof:
        q=r-(.06 if xi in(0,3) else 0); v.append((WH[0]+x,Y(WH[1])+q*math.sin(a),zc+q*math.cos(a)))
k=len(prof)
for a in range(3):
    for i in range(k): f.append((a*k+i,a*k+(i+1)%k,(a+1)*k+(i+1)%k,(a+1)*k+i))
f+=[tuple(range(k)),tuple(range(3*k,4*k))]
o=mesh('wheel',v,f,mat('wh',(.5,.5,.51),1,.36)); bpy.context.view_layer.objects.active=o; o.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(); bpy.ops.object.mode_set(mode='OBJECT')
# --- joystick
def rev(n,prof,m,cx,cy): return loft(n,[(circ(cx,cy,max(r,.004),128),z) for r,z in prof],m,smooth=True)
jx,jy=JOY[0],Y(JOY[1])
octo=lambda r:[(jx+r*math.cos(t)/max(abs(math.cos(((t+math.pi/8)%(math.pi/4))-math.pi/8)),.01)*.955,jy+r*math.sin(t)/max(abs(math.cos(((t+math.pi/8)%(math.pi/4))-math.pi/8)),.01)*.955) for t in [2*math.pi*i/128 for i in range(128)]]
ringm=mat('ring',(.30,.30,.31),1,.28); blk=mat('cup',(.012,.012,.013),0,.45)
loft('gate',[(circ(jx,jy,2.42,128),-.5),(circ(jx,jy,2.42,128),.04),(circ(jx,jy,2.36,128),.09),(octo(2.02),.09),(octo(1.96),.04),(octo(1.9),-.5)],ringm,cap0=False,cap1=False,smooth=False)
rev('cup',[(2.4,-.45),(2.0,-1.0),(1.4,-1.5),(.01,-1.7)],blk,jx,jy)
rub=mat('rub',(.02,.02,.022),0,.5,.10,50); capm=mat('capm',SK['stick'],0,.54,.06,50)
PV=-1.1
# soufflet en caoutchouc : pied fixe au fond de la cuvette, haut solidaire de la tige, plis repartis entre les deux
BN,BK=112,160
def bellow(deg,az):
    ax=Vector((-math.sin(az),math.cos(az),0)); o=Vector((jx,jy,PV)); v=[]
    from mathutils import Matrix
    for k in range(BK+1):
        t=k/BK; h=-.15+2.15*t; r=.46+1.26*(1-t)**1.25+.075*(1-.45*t)*math.cos(t*2*math.pi*7.5); e=t*t*(3-2*t); M=Matrix.Rotation(math.radians(deg)*(.35*t+.65*e),3,ax)
        for i in range(BN): a=2*math.pi*i/BN; v.append(o+M@Vector((r*math.cos(a),r*math.sin(a),h)))
    return v
bel=mesh('bellow',[tuple(x) for x in bellow(0,0)],[(k*BN+i,k*BN+(i+1)%BN,(k+1)*BN+(i+1)%BN,(k+1)*BN+i) for k in range(BK) for i in range(BN)],mat('soufflet',(.016,.016,.018),0,.62,.05,50,spec=.35),True)
rev('stem',[(.42,PV+1.1),(.40,PV+2.3)],mat('st',(.55,.55,.57),1,.25),jx,jy)
z=PV+2.25
# chapeau agrandi de 50 % (rayon 1.30 -> 1.95)
CN=1152
def crant(r,d): return [(jx+(r+d*(.5+.5*math.tanh(2.2*math.cos(96*2*math.pi*i/CN))))*math.cos(2*math.pi*i/CN),jy+(r+d*(.5+.5*math.tanh(2.2*math.cos(96*2*math.pi*i/CN))))*math.sin(2*math.pi*i/CN)) for i in range(CN)]
# flanc finement crante (96 crans), dessus lisse et creux
loft('cap',[(crant(r,d),zz) for r,d,zz in[(.6,0,z-.15),(1.6,0,z-.1),(1.84,.0,z-.02),(1.90,.06,z+.08),(1.905,.06,z+.30),(1.87,.045,z+.37),(1.81,.0,z+.43),(1.73,0,z+.465),(1.64,0,z+.475),(1.56,0,z+.465),(1.36,0,z+.41),(1.0,0,z+.345),(.5,0,z+.30),(.01,0,z+.29)]],capm,smooth=True)
# --- lumiere : source diffuse en haut a gauche a 45 deg
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.75,.8,.88,1); w.node_tree.nodes['Background'].inputs[1].default_value=.22
def area(p,t,size,e,c=(1,1,1)):
    l=bpy.data.lights.new('a','AREA'); l.size=size; l.energy=e; l.color=c; o=bpy.data.objects.new('a',l); o.location=p; o.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler(); S.collection.objects.link(o)
C=(W/2,H/2,0)
area((W/2-19,H/2+19,24),C,7,13500,(1,.965,.92)); area((W/2-7,H/2+7,36),C,20,2300,(1,.98,.96)); area((W/2+24,H/2-20,20),C,18,900,(.82,.9,1))
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=W; co=bpy.data.objects.new('c',cam); co.location=(W/2,H/2,60); S.collection.objects.link(co); S.camera=co
S.render.engine='CYCLES'; S.cycles.device='CPU'; S.cycles.samples=SAMP; S.cycles.use_denoising=True; S.cycles.max_bounces=6
S.render.resolution_x=W_PX; S.render.resolution_y=round(W_PX*H/W); S.render.film_transparent=True; S.render.use_persistent_data=True
S.view_settings.view_transform='Standard'; S.view_settings.look='None'; S.view_settings.exposure=-0.9
S.render.image_settings.file_format='PNG'; S.render.image_settings.color_mode='RGBA'
from mathutils import Matrix
TINT=[m for m in bpy.data.materials if m.name.split('.')[0] in('body','key','f','capm')]
def tint(v,only=None):
    for m in TINT: m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=((v,)*3+(1,)) if (only is None or m.name.startswith(only)) else (0,0,0,1)
def press(on):
    for o in bpy.data.objects:
        if o.name.split('.')[0] in ['f']+['k%d'%i for i in range(7)]: o.location.z=-.24 if on else 0
STK=[bpy.data.objects[n] for n in('stem','cap')]; PVv=Vector((jx,jy,PV))
def stick(deg,az):
    ax=Vector((-math.sin(az),math.cos(az),0))
    bel.data.vertices.foreach_set('co',[c for p in bellow(deg,az) for c in p]); bel.data.update()
    for o in STK: o.matrix_world=Matrix.Translation(PVv)@Matrix.Rotation(math.radians(deg),4,ax)@Matrix.Translation(-PVv)
def wheel(a):
    c=Vector((WH[0],Y(WH[1]),-2.75+.40)); bpy.data.objects['wheel'].matrix_world=Matrix.Translation(c)@Matrix.Rotation(a,4,'X')@Matrix.Translation(-c)
def go(name,box=None):
    if ONLY and not any(name.startswith(o) for o in ONLY): return
    r=S.render; r.use_border=r.use_crop_to_border=box is not None
    if box: r.border_min_x,r.border_max_x=box[0]/W,box[2]/W; r.border_min_y,r.border_max_y=1-box[3]/H,1-box[1]/H
    r.filepath=OUT+'/'+name+'.png'; bpy.ops.render.render(write_still=True); print('OK',name,flush=True)
KB=(12.,1.,27.2,17.); JB=(JOY[0]-2.5,JOY[1]-2.5,JOY[0]+2.5,JOY[1]+2.5); WB=(WH[0]-.7,WH[1]-2.9,WH[0]+.7,WH[1]+2.9)
for l in bpy.data.lights: l.shape='DISK'      # reflet rond sur le chapeau
for i in range(41):           # 0 = centre ; puis 4 inclinaisons (jusqu a 11 deg) x 10 directions tous les 36 deg (haut, puis sens horaire)
    stick(0 if i==0 else 2.8*((i-1)//10+1),math.pi/2-((i-1)%10)*math.pi/5)
    S.cycles.samples=SAMP if i==0 or i>30 else max(48,SAMP//3)      # les inclinaisons de passage demandent moins de precision
    for n,v in(('W',1),('B',0)): tint(v,'capm' if v else None); go('st%02d_%s'%(i,n),JB)
S.cycles.samples=SAMP
for l in bpy.data.lights: l.shape='SQUARE'
stick(0,0)
for i in range(8): tint(0); wheel(-2*math.pi/40*i/8); go('wh%d'%i,WB)
wheel(0)
for n,v in(('W',1),('B',0)):
    tint(v); press(False); go('up_'+n); press(True); go('dn_'+n,KB)
