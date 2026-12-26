import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
glb,out=sys.argv[sys.argv.index('--')+1:]; bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=glb); sc=bpy.context.scene
arm=[o for o in sc.objects if o.type=='ARMATURE'][0]; ob=[o for o in sc.objects if o.name.startswith('char')][0]; arm.data.pose_position='REST'; upd()
for m in list(ob.modifiers):
    if m.type=='ARMATURE': ob.modifiers.remove(m)
bpy.context.view_layer.objects.active=ob; w=ob.modifiers.new('w','WELD'); w.merge_threshold=.0001 if max(ob.scale)>.5 else .01
d=ob.modifiers.new('d','DECIMATE'); d.ratio=36000/171000*.5+.03; upd()
dg=bpy.context.evaluated_depsgraph_get(); me=bpy.data.meshes.new_from_object(ob.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); print('SUB decimated',len(me.vertices),len(me.polygons)); o2=bpy.data.objects.new('x',me); sc.collection.objects.link(o2)
idx={n:i for i,n in enumerate(MAPS['sol']) if n}; par={b.name:(b.parent.name if b.parent else None) for b in arm.data.bones}; vg={}
for g in ob.vertex_groups:
    n=g.name
    while n and n not in idx: n=par.get(n)
    vg[g.index]=idx[n] if n else 0
im={i.name:i for i in bpy.data.images}; print('PR',list(im)); c=im['rig_basecolor']; n=im['rig_normal']; r=im['rig_metallic-rig_roughness']; save(c,out+'/soldier.jpg',94)
a=px(n).copy(); rr=px(r); a[...,2]=(1-rr[...,1])*.6; a[...,3]=1; save(mk('n',a,True),out+'/soldier_n.png')
h,rq,A=rest(arm,MAPS['sol']); m3d(out+'/soldier.m3d',mesh_out(None,o2,vg,lambda m:('soldier.jpg','soldier_n.png',0,.2),ob.matrix_world.copy()),(h,A)); print('REST',[(B[i],[round(x,2) for x in h[i]]) for i in (0,5,8,9,10,12,14,17)]); print('DONE soldier')
