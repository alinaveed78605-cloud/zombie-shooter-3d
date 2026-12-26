import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
src,out=sys.argv[sys.argv.index('--')+1:]
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src); upd=bpy.context.view_layer.update; upd()
drop=('Tyre','White_disk','material','Rocket','Material.009','Material.010','Material.011','Material.012')
S=18.92/2.762; T=M.Diagonal((S,S,S,1))@M.Translation((0,-.09,-.165)); dg=bpy.context.evaluated_depsgraph_get(); keep=[]
for o in [o for o in bpy.data.objects if o.type=='MESH']:
    n=o.data.materials[0].name if o.data.materials else ''
    if n.startswith(drop): continue
    me=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); me.transform(T@o.matrix_world)
    if (o.matrix_world.determinant()<0): me.flip_normals()
    x=bpy.data.objects.new('k',me); bpy.context.scene.collection.objects.link(x); keep.append(x)
for o in list(bpy.data.objects):
    if o not in keep: bpy.data.objects.remove(o)
for o in keep: o.select_set(True)
bpy.context.view_layer.objects.active=keep[0]; bpy.ops.object.join(); o=bpy.context.object; me=o.data; print('PR uv',[u.name for u in me.uv_layers],len(me.polygons))

# throw away what can never be seen from outside
from mathutils.bvhtree import BVHTree
import bmesh, random
random.seed(1); bm=bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table(); tree=BVHTree.FromBMesh(bm); dirs=[]
while len(dirs)<90:
    v=V((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))
    if .1<v.length<1: dirs.append(v.normalized())
kill=[]
for f in bm.faces:
    pts=[f.calc_center_median()]+[f.calc_center_median().lerp(q.co,.8) for q in f.verts]; seen=False
    for p in pts:
        for d in dirs:
            s=1 if d.dot(f.normal)>0 else -1
            if tree.ray_cast(p+f.normal*(.004*s),d,40)[0] is None: seen=True; break
        if seen: break
    if not seen: kill.append(f)
print('PR hidden',len(kill),'of',len(bm.faces)); bmesh.ops.delete(bm,geom=kill,context='FACES'); bm.to_mesh(me); bm.free(); me.update()
src_uv=me.uv_layers[0].name; nu=me.uv_layers.new(name='bake'); me.uv_layers.active=nu
for u in me.uv_layers: u.active_render=(u.name==src_uv)
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(75),island_margin=0,area_weight=.3); bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(rotate=True,margin_method='ADD',margin=.0006,shape_method='CONCAVE'); bpy.ops.object.mode_set(mode='OBJECT')
import mathutils; uu=me.uv_layers['bake'].data; au=sum(abs((uu[p.loop_indices[1]].uv-uu[p.loop_indices[0]].uv).cross(uu[p.loop_indices[2]].uv-uu[p.loop_indices[0]].uv))/2 for p in me.polygons if len(p.loop_indices)==3); print('PR px per metre',2048*math.sqrt(au/sum(p.area for p in me.polygons if len(p.loop_indices)==3)),'used',au)
N=2048; sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.samples=1; sc.render.bake.margin=24; sc.render.bake.margin_type='EXTEND'
def bake(kind,data,samples=1,**k):
    im=bpy.data.images.new(kind,N,N,alpha=False,is_data=data,float_buffer=False); sc.cycles.samples=samples
    for m in me.materials:
        nt=m.node_tree; t=nt.nodes.get('BK') or nt.nodes.new('ShaderNodeTexImage'); t.name='BK'; t.image=im; nt.nodes.active=t
        for q in nt.nodes: q.select=q is t
    bpy.ops.object.bake(type=kind,**k); return px(im).copy()
nrm=bake('NORMAL',True); rough=bake('ROUGHNESS',True); w=bpy.data.worlds.new('w'); sc.world=w; ao=bake('AO',True,48)
for m in me.materials: # plain colour
    nt=m.node_tree; b=[x for x in nt.nodes if x.type=='BSDF_PRINCIPLED'][0]; e=nt.nodes.new('ShaderNodeEmission'); s=b.inputs['Base Color']
    if s.links: nt.links.new(s.links[0].from_socket,e.inputs[0])
    else: e.inputs[0].default_value=s.default_value
    if m.name.startswith('Glass'): e.inputs[0].default_value=(.030,.024,.014,1); [nt.links.remove(l) for l in e.inputs[0].links]
    mo=[x for x in nt.nodes if x.type=='OUTPUT_MATERIAL'][0]; nt.links.new(e.outputs[0],mo.inputs['Surface'])
col=bake('EMIT',False)
print('PR col',col[...,:3].mean((0,1)),'rough',rough[...,0].mean(),'ao',ao[...,0].mean())
glass=[i for i,m in enumerate(me.materials) if m.name.startswith('Glass')]
blank=(nrm[...,2]<.02); print('PR blank',blank.mean()); col[blank,:3]=.42; nrm[blank,:3]=(.5,.5,1); rough[blank]=.4; ao[blank]=1
c=col.copy(); c[...,:3]*=(.45+.55*np.clip(ao[...,:1],0,1)); c[...,3]=1; save(mk('c',c),out+'/f22.jpg',94)
n=nrm.copy(); n[...,2]=np.clip(1-rough[...,0],0,1); n[...,3]=1; save(mk('n',n,True),out+'/f22_n.png')
def mi(m): return ('f22.jpg','f22_n.png',0,.4)
names=[m.name for m in me.materials]; gi=set(glass); me.uv_layers.active=me.uv_layers['bake']
for p in me.polygons: p.material_index=1 if p.material_index in gi else 0
while len(me.materials)>2: me.materials.pop()
me.calc_loop_triangles(); subs=mesh_out(None,o,None,lambda m:('f22.jpg','f22_n.png',0,.4),M.Identity(4))
subs[1]=(subs[1][0],'',struct.pack('<if',4,.95)+subs[1][2][8:],subs[1][3],subs[1][4]) # canopy: polished glass
m3d(out+'/f22.m3d',subs)
P=np.array([v.co[:] for v in me.vertices]); print('PR box',P.min(0),P.max(0),len(me.loop_triangles))
# outline seen from above, soft: the shadow on the road
R=256; g=np.zeros((R,R),np.float32); tri=np.array([[me.vertices[i].co[:2] for i in t.vertices] for t in me.loop_triangles])
for k in range(60):
    a,b=np.random.default_rng(k).random((2,len(tri),1)); f=(a+b)>1; a=np.where(f,1-a,a); b=np.where(f,1-b,b); q=tri[:,0]+(tri[:,1]-tri[:,0])*a+(tri[:,2]-tri[:,0])*b; ij=((q/24+.5)*R).astype(int).clip(0,R-1); g[ij[:,1],ij[:,0]]=1
for _ in range(3): g=np.maximum(g,(np.roll(g,1,0)+np.roll(g,-1,0)+np.roll(g,1,1)+np.roll(g,-1,1)>2.5))
for _ in range(14): g=(g+np.roll(g,1,0)+np.roll(g,-1,0)+np.roll(g,1,1)+np.roll(g,-1,1))/5
o4=np.zeros((R,R,4),np.float32); o4[...,3]=g; save(mk('s',o4),out+'/f22_shadow.png'); print('DONE jet')
