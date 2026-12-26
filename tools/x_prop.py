import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
src,out,names=sys.argv[sys.argv.index('--')+1:]
for n in names.split(','):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f'{src}/{n}/{n}.gltf'); upd(); ms=[o for o in bpy.data.objects if o.type=='MESH']; subs=[]; info={}
    c=[o.matrix_world@V(q) for o in ms for q in o.bound_box]; lo=V([min(q[i] for q in c) for i in range(3)]); hi=V([max(q[i] for q in c) for i in range(3)]); T=M.Translation(-V(((lo.x+hi.x)/2,(lo.y+hi.y)/2,lo.z)))
    def mi(m):
        if m is None: return ('','',0,.2)
        if m.name in info: return info[m.name]
        nt=m.node_tree; b=[x for x in nt.nodes if x.type=='BSDF_PRINCIPLED'][0]
        def img(sock):
            l=b.inputs[sock].links; 
            if not l: return None
            st=[l[0].from_node]
            while st:
                k=st.pop()
                if k.type=='TEX_IMAGE': return k.image
                for i in k.inputs: st+=[q.from_node for q in i.links]
        ci,ni,ri=img('Base Color'),img('Normal'),img('Roughness'); k=len(info); t=u=''
        if ci: t=f'{n}{k}.jpg'; save(ci.copy(),f'{out}/{t}')
        if ni:
            a=px(ni).copy(); g=np.full(a.shape[:2],.35)
            if ri: r2=ri.copy(); r2.scale(*ni.size); g=1-px(r2)[...,1]
            a[...,2]=g*.8; a[...,3]=1; u=f'{n}{k}_n.png'; save(mk('n',a,True),f'{out}/{u}')
        info[m.name]=(t,u,0,.3); return info[m.name]
    for o in ms:
        me=o.data; tr=sum(len(p.vertices)-2 for p in me.polygons)
        if tr>9000: d=o.modifiers.new('d','DECIMATE'); d.ratio=9000/tr; upd()
        dg=bpy.context.evaluated_depsgraph_get(); e=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); x=bpy.data.objects.new('x',e); subs+=mesh_out(None,x,None,mi,T@o.matrix_world)
    m3d(f'{out}/{n}.m3d',subs); print('PR',n,[round(q,2) for q in hi-lo])
print('DONE props')
