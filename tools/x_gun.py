import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
out=sys.argv[sys.argv.index('--')+1]; bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; P=[]
C={'blk':'#141517','gry':'#2a2c2f','tan':'#6e5c42','red':'#a01010','wht':'#d9d8d2','grn':'#3c4a2a','brs':'#b98a3a','shl':'#9c2416'}; M_={k:bpy.data.materials.new(k) for k in C}
def fin(m,bev=.003,seg=2):
    o=bpy.context.object; o.data.materials.append(M_[m])
    if bev: b=o.modifiers.new('b','BEVEL'); b.width=bev; b.segments=seg; b.limit_method='ANGLE'
    b=o.modifiers.new('w','WEIGHTED_NORMAL'); [setattr(p,'use_smooth',True) for p in o.data.polygons]; P.append(o); return o
def box(c,s,m,rx=0,bev=.003):
    bpy.ops.mesh.primitive_cube_add(size=1,location=c,rotation=(math.radians(rx),0,0)); o=bpy.context.object; o.scale=s; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); return fin(m,bev)
def cyl(y0,y1,z,r,m,x=0,v=20):
    bpy.ops.mesh.primitive_cylinder_add(radius=r,depth=abs(y1-y0),location=(x,(y0+y1)/2,z),rotation=(math.radians(90),0,0),vertices=v); return fin(m,.0015,1)
def out_(name,gl):
    global P; upd(); dg=bpy.context.evaluated_depsgraph_get(); subs=[]
    for o in P: e=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); x=bpy.data.objects.new('x',e); subs+=mesh_out(None,x,None,lambda m:(C[m.name],'',0,gl.get(m.name,.3)),o.matrix_world)
    by={}
    for t,n,b,v,i in subs:
        fl,g,nv,ni=struct.unpack('<ifii',b); q=by.setdefault(t,[g,b'',np.zeros(0,'<u4'),0]); q[2]=np.concatenate([q[2],np.frombuffer(i,'<u4')+q[3]]); q[1]+=v; q[3]+=nv
    m3d(f'{out}/{name}.m3d',[(t,'',struct.pack('<ifii',0,q[0],q[3],len(q[2])),q[1],q[2].astype('<u4').tobytes()) for t,q in by.items()]); [bpy.data.objects.remove(o) for o in P]; P=[]
G={'blk':.45,'gry':.55,'tan':.25,'brs':.7,'wht':.35,'red':.3,'grn':.25,'shl':.35}
# rifle: origin = grip, forward = -y, muzzle at y=-.80 z=.078
box((0,-.09,.085),(.042,.27,.045),'blk'); box((0,-.10,.05),(.036,.22,.04),'blk'); box((0,-.13,.028),(.034,.09,.03),'blk')
box((0,-.37,.078),(.050,.29,.056),'tan',0,.012); [box((s*.026,-.37+i*.055,.08),(.004,.03,.018),'blk',0,.001) for s in(-1,1) for i in(-2,-1,0,1,2)]
[box((0,-.02-i*.022,.112),(.022,.011,.008),'gry',0,.001) for i in range(22)]; cyl(-.5,-.76,.078,.0105,'gry'); cyl(-.71,-.80,.078,.0165,'blk'); [box((0,-.725-i*.022,.095),(.006,.008,.006),'blk',0,0) for i in range(3)]; box((0,-.545,.10),(.018,.03,.05),'blk'); box((0,-.545,.135),(.004,.01,.03),'blk',0,0)
cyl(.03,.20,.085,.0145,'gry'); box((0,.19,.07),(.036,.15,.075),'tan',0,.012); box((0,.255,.05),(.040,.035,.125),'tan',0,.01); box((0,.268,.05),(.036,.012,.12),'blk')
box((0,.012,-.02),(.030,.045,.105),'tan',-18,.01); box((0,-.045,.005),(.010,.075,.006),'gry',0,.001); box((0,-.075,.012),(.010,.006,.03),'gry',0,.001)
box((0,-.135,-.045),(.024,.062,.10),'gry',8,.004); box((0,-.150,-.105),(.024,.062,.06),'gry',16,.004); box((0,-.158,-.137),(.028,.066,.012),'blk',16,.003)
box((0,-.09,.128),(.026,.07,.022),'blk'); cyl(-.045,-.135,.158,.0215,'blk'); cyl(-.04,-.047,.158,.019,'gry'); box((.022,-.09,.158),(.014,.018,.014),'blk'); box((-.024,-.06,.085),(.006,.05,.022),'gry',0,.001)
box((0,-.40,.032),(.02,.05,.055),'blk',12,.006); out_('rifle',G)
# pump shotgun
box((0,-.10,.075),(.040,.26,.062),'gry',0,.006); cyl(-.2,-.80,.092,.0125,'blk'); cyl(-.2,-.70,.062,.0125,'blk'); box((0,-.42,.062),(.046,.17,.044),'tan',0,.014); [box((0,-.36-i*.018,.062),(.049,.005,.047),'blk',0,.001) for i in range(7)]; box((0,-.69,.077),(.022,.018,.05),'blk'); cyl(-.785,-.80,.108,.004,'brs')
box((0,.19,.045),(.034,.24,.075),'tan',6,.012); box((0,.312,.033),(.036,.018,.12),'blk',6); box((0,.03,.02),(.030,.10,.055),'tan',-24,.012); box((0,-.045,.012),(.010,.085,.006),'gry',0,.001); [cyl(-.06-i*.03,-.082-i*.03,.085,.011,'shl',.031) for i in range(4)]; out_('shotgun',G)
box((0,0,.11),(.34,.12,.22),'wht',0,.018); box((0,-.062,.11),(.13,.004,.04),'red',0,0); box((0,-.062,.11),(.04,.004,.13),'red',0,0); box((0,0,.222),(.13,.04,.012),'blk'); box((0,.062,.11),(.13,.004,.04),'red',0,0); box((0,.062,.11),(.04,.004,.13),'red',0,0); out_('medkit',G)
bpy.ops.mesh.primitive_uv_sphere_add(radius=.034,segments=18,ring_count=12,location=(0,0,.045)); bpy.context.object.scale=(1,1,1.3); bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); fin('grn',0); box((0,0,.095),(.018,.018,.02),'gry'); box((0,-.022,.08),(.010,.006,.05),'gry',12,.001); out_('nade',G)
cyl(-.02,.02,0,.0055,'brs',0,10); out_('casing',G); cyl(-.028,.028,0,.0105,'shl',0,12); cyl(.018,.03,0,.0112,'brs',0,12); out_('shell',G)
print('DONE guns')
