"""Model X-D's 3D picture (original design). blender -b --factory-startup -P scene.py -- <out.png> <width> <height> <samples> <hero|wide> [threads]"""
import bpy,bmesh,sys,math,random
from mathutils import Vector,Matrix,noise
a=sys.argv[sys.argv.index('--')+1:]; out=a[0]; W,H,SP=map(int,a[1:4]); VIEW=a[4]; TH=int(a[5]) if len(a)>5 else 7; random.seed(12); U=random.uniform
bpy.ops.wm.read_factory_settings(use_empty=True); S=bpy.context.scene; C=S.collection
def bsdf(m): return next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
def mat(name,col=(1,1,1),metal=0.,rough=.4,emit=None,power=0,coat=0):
    m=bpy.data.materials.new(name); m.use_nodes=True; I=bsdf(m).inputs; I['Base Color'].default_value=(*col,1); I['Metallic'].default_value=metal; I['Roughness'].default_value=rough; I['Coat Weight'].default_value=coat
    if emit: I['Emission Color'].default_value=(*emit,1); I['Emission Strength'].default_value=power
    return m
AM,GR,VI=(1,.36,.03),(.02,1.,.42),(.50,.06,1.)
panel=mat('panel',(.022,.022,.028),.3,.62); steel=mat('steel',(.80,.81,.84),1,.16); black=mat('black',(.010,.010,.012),0,.22,coat=.7); ivory=mat('ivory',(.80,.77,.68),0,.18,coat=1); knob=mat('knob',(.015,.015,.018),.1,.30,coat=.6); cap=mat('cap',(.86,.86,.88),1,.20)
nam=mat('nam',emit=AM,power=1.35); ngr=mat('ngr',emit=GR,power=.95); nvi=mat('nvi',emit=VI,power=1.5); nwh=mat('nwh',emit=(1,.70,.36),power=1.4); redc=mat('redc',(.75,.05,.02),0,.25,coat=.6)
wood=mat('wood',(.2,.07,.02),0,.26,coat=1); N=wood.node_tree.nodes; co=N.new('ShaderNodeTexCoord'); mp=N.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(1,.5,5); wv=N.new('ShaderNodeTexNoise'); wv.inputs['Scale'].default_value=2.6; wv.inputs['Detail'].default_value=8; wv.inputs['Distortion'].default_value=1.4; rp=N.new('ShaderNodeValToRGB'); L=wood.node_tree.links.new
L(co.outputs['Object'],mp.inputs[0]); L(mp.outputs[0],wv.inputs['Vector']); L(wv.outputs[0],rp.inputs[0]); L(rp.outputs[0],bsdf(wood).inputs['Base Color']); e=rp.color_ramp.elements; e[0].position=.36; e[0].color=(.055,.012,.004,1); e[1].position=.64; e[1].color=(.42,.15,.035,1)
R=bpy.data.objects.new('synth',None); C.objects.link(R); T=bpy.data.objects.new('panel',None); C.objects.link(T); T.parent=R
def add(me,m,mw=None,par=R):
    o=bpy.data.objects.new('o',me); C.objects.link(o); me.materials.append(m); o.parent=par
    if mw is not None: o.matrix_local=mw
    return o
def box(cx,cy,cz,sx,sy,sz,m,bev=.03,par=R,mw=None):
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1); bmesh.ops.scale(bm,vec=(sx,sy,sz),verts=bm.verts); bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(bev,.45*min(sx,sy,sz)),segments=3,profile=.6,affect='EDGES'); me=bpy.data.meshes.new('b'); bm.to_mesh(me); bm.free(); return add(me,m,mw or Matrix.Translation((cx,cy,cz)),par)
def turn(x,y,prof,m,par=T,seg=48,flute=0):   # turned part standing up from the panel (z is out of the panel)
    V=[((r*(1-(flute if k%4<2 and 0<i<len(prof)-1 else 0)))*math.cos(2*math.pi*k/seg)+x,(r*(1-(flute if k%4<2 and 0<i<len(prof)-1 else 0)))*math.sin(2*math.pi*k/seg)+y,z) for i,(r,z) in enumerate(prof) for k in range(seg)]; F=[(i*seg+k,i*seg+(k+1)%seg,(i+1)*seg+(k+1)%seg,(i+1)*seg+k) for i in range(len(prof)-1) for k in range(seg)]; me=bpy.data.meshes.new('t'); me.from_pydata(V,[],F); me.update(); return add(me,m,None,par)
def tube(pts,t,m,radii=None,par=None):
    c=bpy.data.curves.new('t','CURVE'); c.dimensions='3D'; c.bevel_depth=t; c.bevel_resolution=4; s=c.splines.new('POLY'); s.points.add(len(pts)-1)
    for i,(p,q) in enumerate(zip(s.points,pts)): p.co=(*q,1); p.radius=radii[i] if radii else 1
    return add(c,m,None,par)
# ---- cabinet and keyboard (x across, y away from the player, z up)
W2=3.55
box(0,-.05,-.20,2*W2,3.0,.34,panel); [box(s*(W2+.13),-.02,.02,.26,3.14,.86,wood,.07) for s in (-1,1)]; [box(s*(W2+.13),1.20,.78,.26,.66,1.95,wood,.09) for s in (-1,1)]
box(0,-1.56,-.12,2*W2+.5,.16,.42,wood,.06); nw=22; kw=(2*W2-1.0)/nw; x0=-W2+.95; PRESS={3,5,7,10,12}
for k in range(nw):
    d=.07 if k in PRESS else 0; box(x0+kw*(k+.5),-.86,.10-d/2,kw*.94,1.24,.20,ivory,.025,mw=Matrix.Translation((x0+kw*(k+.5),-.24,.10))@Matrix.Rotation(-d*.9,4,'X')@Matrix.Translation((0,-.62,0)))
    if k in PRESS: tube([(x0+kw*(k+.06),-1.50,-.02),(x0+kw*(k+.94),-1.50,-.02)],.022,nam,par=R)
    if k%7 in (0,1,3,4,5) and k<nw-1: box(x0+kw*(k+1),-.58,.25,kw*.56,.76,.20,black,.03)
for x in (-W2+.27,-W2+.62): box(x,-.75,.05,.27,.95,.10,black,.02); bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=.30,depth=.14,rotation=(0,math.pi/2,0)); o=bpy.context.object; o.data.materials.append(steel); o.parent=R; o.location=(x,-.75,-.03); tube([(x-.07,-.80,.272),(x+.07,-.80,.272)],.018,nam,par=R)
# ---- the raised control panel: local x across, local y up the panel, z out of it
T.matrix_local=Matrix.Translation((0,.32,.32))@Matrix.Rotation(math.radians(58),4,'X'); PH=2.25
box(0,PH/2,-.09,2*W2,PH,.18,panel,.03,T); box(0,PH+.03,-.10,2*W2+.02,.09,.24,steel,.03,T)
KP=[(.17,0),(.185,.02),(.17,.05),(.135,.06),(.125,.21),(.11,.235),(1e-4,.235)]
def kn(x,y,s,v,ring=None):
    turn(x,y,[(r*s,z*s) for r,z in KP],knob,flute=.05); turn(x,y,[(.092*s,.236*s),(.088*s,.248*s),(1e-4,.248*s)],cap); q=math.radians(225-270*v); tube([(x+.02*s*math.cos(q),y+.02*s*math.sin(q),.252*s),(x+.165*s*math.cos(q),y+.165*s*math.sin(q),.10*s)] if False else [(x+.03*s*math.cos(q),y+.03*s*math.sin(q),.255*s),(x+.088*s*math.cos(q),y+.088*s*math.sin(q),.255*s)],.011*s,redc,par=T)
    if ring:
        n=40; m=max(2,int(n*v)); tube([(x+.235*s*math.cos(math.radians(225-270*i/n)),y+.235*s*math.sin(math.radians(225-270*i/n)),.012) for i in range(m+1)],.014*s,ring,par=T)
    for i in range(11): q=math.radians(225-27*i); tube([(x+.265*s*math.cos(q),y+.265*s*math.sin(q),.004),(x+.295*s*math.cos(q),y+.295*s*math.sin(q),.004)],.006,cap,par=T)
# three oscillator rows, mixer, big filter section, envelopes
for r,m in enumerate((nam,ngr,nvi)):
    y=1.84-.66*r
    for c in range(3): kn(-3.10+.66*c,y,.95,U(.3,.95),m)
    box(-1.12,y,.03,.16,.30,.05,black,.02,T); box(-1.12,y+.05,.07,.11,.13,.06,[nam,ngr,nvi][r],.02,T)
    kn(-.62,y,.80,U(.4,.9),m)
for x in (-1.40,-.22,1.92): tube([(x,.14,.004),(x,2.10,.004)],.006,cap,par=T)
kn(.42,1.44,1.75,.68,nwh); kn(1.32,1.60,1.15,.55,nam); kn(1.32,.98,.95,.4,nvi)
for k in range(4): x=.05+.42*k; box(x,.42,.012,.055,.58,.02,black,.008,T); box(x,.24+.36*(.85,.45,.6,.3)[k],.07,.20,.10,.11,cap,.025,T); tube([(x-.07,.24+.36*(.85,.45,.6,.3)[k],.128),(x+.07,.24+.36*(.85,.45,.6,.3)[k],.128)],.010,nam,par=T)
# little oscilloscope and patch lights
box(2.70,1.50,.02,1.22,.92,.06,steel,.04,T); box(2.70,1.50,.045,1.10,.80,.05,black,.03,T); tube([(2.70-.50+i/120,1.50+.27*math.sin(i/120*4*math.pi)*(1+.35*math.sin(i/120*12*math.pi)),.082) for i in range(121)],.013,ngr,par=T)
for k in range(5): x=2.28+.21*k; turn(x,.72,[(.055,0),(.055,.03),(.035,.032),(1e-4,.012)],steel); turn(x,.50,[(.030,0),(.026,.02),(1e-4,.028)],(nam,ngr,nvi,nwh,nam)[k])
for k in range(2): kn(2.48+.48*k,.24,.62,U(.3,.8))
R.rotation_euler=(math.radians(6),math.radians(-5),math.radians(-24 if VIEW=='hero' else -16)); R.location=(.10,0,-1.05) if VIEW=='hero' else (0,0,-.55)
# ---- three glowing waves bursting out of the panel: saw, pulse, sine
def wave(kind,m,off,amp,cy,ph,ln=13,t=.030):
    P=[]; n=900
    for i in range(n+1):
        u=i/n; c=u*cy+ph; f=c%1
        y={'saw':2*f-1,'sq':(1 if f<.5 else -1),'sin':math.sin(2*math.pi*f)}[kind]
        if kind=='saw' and f<.03: y=1-2*f/.03
        if kind=='sq': y=max(-1,min(1,math.sin(2*math.pi*f)*14))
        x=-6.8+ln*u; g=math.sin(math.pi*min(1,max(0,u)))**.6; P.append((x,1.3+off[0]+1.5*math.sin(u*3.0+off[2]),off[1]+.55*math.sin(u*2.6+off[2])+amp*y*g+.28*x*.35))
    tube(P,t,m,[.35+1.0*math.sin(math.pi*i/n) for i in range(n+1)])
for d,s in ((0,1),(.16,.5),(.32,.32),(.48,.2)): wave('sin',nvi,(1.4+d*2,2.45+d,.2),.62,3.2,.1,t=.034*s); wave('saw',nam,(.9+d*2,1.72+d,.9),.44,5.2,.3,t=.034*s); wave('sq',ngr,(1.9+d*2,3.15+d,1.5),.36,4.2,.6,t=.030*s)
for i in range(420):
    s=random.choice((.010,.014,.02,.03)); bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=1,radius=s); me=bpy.data.meshes.new('e'); bm.to_mesh(me); bm.free(); add(me,random.choice((nam,nvi,ngr,nwh,nwh)),Matrix.Translation((U(-7,7),U(-4,7),abs(random.gauss(0,1.9))+U(-1.6,1.4))),None)
# ---- polished floor, aurora backdrop, lights, camera
bpy.ops.mesh.primitive_plane_add(size=80,location=(0,0,-1.62)); fl=mat('floor',(.006,.007,.014),.3,.10,coat=1); bpy.context.object.data.materials.append(fl); N=fl.node_tree.nodes; ns=N.new('ShaderNodeTexNoise'); ns.inputs['Scale'].default_value=1.1; bp=N.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.10; bp.inputs['Distance'].default_value=.1; co=N.new('ShaderNodeTexCoord'); L=fl.node_tree.links.new; L(co.outputs['Object'],ns.inputs['Vector']); L(ns.outputs[0],bp.inputs['Height']); L(bp.outputs['Normal'],bsdf(fl).inputs['Normal'])
bk=mat('back',(0,0,0),0,1); bpy.ops.mesh.primitive_plane_add(size=90,location=(0,14,0),rotation=(math.pi/2,0,0)); bpy.context.object.data.materials.append(bk); N=bk.node_tree.nodes; L=bk.node_tree.links.new; co=N.new('ShaderNodeTexCoord'); mp=N.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(.20,.055,1); mp.inputs['Rotation'].default_value=(0,0,.35); ns=N.new('ShaderNodeTexNoise'); ns.inputs['Scale'].default_value=1.6; ns.inputs['Detail'].default_value=6; ns.inputs['Distortion'].default_value=1.2; rp=N.new('ShaderNodeValToRGB'); sp=N.new('ShaderNodeSeparateXYZ'); mr=N.new('ShaderNodeMapRange'); mr.inputs['From Min'].default_value=-3; mr.inputs['From Max'].default_value=13; mr.inputs['To Min'].default_value=1.25; mr.inputs['To Max'].default_value=.10
L(co.outputs['Object'],mp.inputs[0]); L(mp.outputs[0],ns.inputs['Vector']); L(ns.outputs[0],rp.inputs[0]); L(rp.outputs[0],bsdf(bk).inputs['Emission Color']); L(co.outputs['Object'],sp.inputs[0]); L(sp.outputs['Y'],mr.inputs['Value']); L(mr.outputs[0],bsdf(bk).inputs['Emission Strength']); e=rp.color_ramp.elements; e[0].position=.30; e[0].color=(.004,.006,.030,1); e[1].position=.80; e[1].color=(.95,.30,.05,1)
for p,c in ((.44,(.012,.05,.13,1)),(.54,(.02,.30,.24,1)),(.62,(.22,.05,.42,1)),(.70,(.55,.06,.30,1))): x=e.new(p); x.color=c
def area(loc,col,pw,size,tgt=(0,0,-.3)):
    l=bpy.data.lights.new('a','AREA'); l.energy=pw; l.color=col; l.size=size; o=bpy.data.objects.new('a',l); o.location=loc; C.objects.link(o); o.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); o.visible_camera=False; o.visible_glossy=loc[1]<0
area((-6,-6,5),(1,.72,.45),620,3); area((7,-4,4),(.55,.45,1),620,3); area((0,-3,8),(1,.95,.88),420,4); area((0,-9,1),(.6,.7,1),150,4); area((-5,6,4),(.1,1,.6),700,3); area((6,6,3),(1,.35,.1),700,3)
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; next(n for n in w.node_tree.nodes if n.type=='BACKGROUND').inputs[0].default_value=(.020,.026,.050,1)
cam=bpy.data.cameras.new('c'); cam.lens=44; cam.sensor_fit='HORIZONTAL' if W<=H else 'VERTICAL'; cam.sensor_height=36; o=bpy.data.objects.new('c',cam); C.objects.link(o); loc,tg=(Vector((0,-10.6,4.3)),Vector((0,.2,.28))) if VIEW=='hero' else (Vector((0,-8.3,4.2)),Vector((0,.2,.05))); o.location=loc; o.rotation_euler=(tg-loc).to_track_quat('-Z','Y').to_euler(); cam.dof.use_dof=True; cam.dof.focus_distance=(tg-loc).length-.4; cam.dof.aperture_fstop=1.6; S.camera=o
S.render.engine='CYCLES'; y=S.cycles; y.device='CPU'; y.samples=SP; y.max_bounces=6; y.sample_clamp_indirect=4; y.use_adaptive_sampling=True; y.adaptive_threshold=.03; y.use_denoising=False
S.render.threads_mode='FIXED'; S.render.threads=TH; S.render.resolution_x=W; S.render.resolution_y=H; S.view_settings.view_transform='Standard'; S.render.filepath=out; S.render.image_settings.file_format='PNG'; bpy.ops.render.render(write_still=True)
