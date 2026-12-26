# Turns a Microsoft Rocketbox person (MIT) into a zombie and renders its game frames: zomb2.py -- avatarDir animDir deadFbxDir outDir id walkAnim runAnim test|all
import sys,os,glob,random; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *
import numpy as np
from x3 import B,PAR,MAPS,rest,mesh_out,m3d,save,px,mk
a=sys.argv[sys.argv.index('--')+1:]; av,an_dir,dead,out,sid,walk,run_,test=a[:8]; sid=int(sid); test=test=='test'; W,H=384,448
rng=np.random.default_rng(100+sid); random.seed(sid)
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
def imp(f):
    b=set(bpy.data.objects); bpy.ops.wm.fbx_import(filepath=f); n=[o for o in bpy.data.objects if o not in b]; upd(); arm=[o for o in n if o.type=='ARMATURE'][0]
    for o in n:
        if f!=avf: o.hide_render=True
    return n,arm
avf=glob.glob(av+'/*.fbx')[0]; objs,arm=imp(avf); arm.animation_data_clear()
for p in arm.pose.bones: p.matrix_basis=M()
upd(); mesh=[o for o in objs if o.type=='MESH'][0]; mw=arm.matrix_world
def rh(n): return mw@arm.data.bones[n].head_local
# ---- textures: rotten skin, dirty clothes
def noise(n,oct,seed):
    r=np.random.default_rng(seed); o=np.zeros((n,n),np.float32); amp=1; tot=0
    for k in oct:
        g=r.random((k,k),dtype=np.float32); x=np.arange(n)*k/n; i=x.astype(int); f=(x-i); f=f*f*(3-2*f); j=(i+1)%k
        t=g[i]*(1-f)[:,None]+g[j]*f[:,None]; t=t[:,i]*(1-f)+t[:,j]*f; o+=t*amp; tot+=amp; amp*=.6
    return o/tot
def tex(path,kind):
    i=bpy.data.images.load(path)
    if kind=='raw': i.colorspace_settings.name='Non-Color'; return i
    w,h=i.size; p=np.empty(w*h*4,np.float32); i.pixels.foreach_get(p); p=p.reshape(h,w,4); c=p[...,:3]; mx=c.max(-1); mn=c.min(-1); d=mx-mn+1e-5; L=(c*[.3,.59,.11]).sum(-1)
    hue=np.where((c[...,0]>=mx-1e-6),(c[...,1]-c[...,2])/d,9); sat=d/(mx+1e-5); skin=np.clip((hue-.05)*8,0,1)*np.clip((1.0-hue)*6,0,1)*np.clip((sat-.18)*7,0,1)*np.clip((.86-sat)*8,0,1)*np.clip((mx-.16)*6,0,1)
    if kind=='body': skin*=np.clip((.95-hue)*5,0,1)
    if kind in('gear','opacity'): skin=skin*0
    n1=noise(w,(6,13,29,61,127),sid*7+1)[:h,:w]; n2=noise(w,(9,23,51,111,223),sid*7+2)[:h,:w]
    tone=np.array([(.80,.81,.71),(.83,.79,.76),(.75,.79,.72),(.84,.78,.69)][sid%4]); l=np.clip(L*1.0+.03,0,1)**1.2
    z=l[...,None]*tone; pat=np.clip((n1-.52)*7,0,1)[...,None]; z=z*(1-pat*.42)+np.array([.20,.17,.20])*pat*.30*l[...,None]; vein=np.clip(1-np.abs(n2-.5)*26,0,1)[...,None]; z*=1-vein*.22
    cl=c*.66+L[...,None]*np.array([.17,.155,.13]); dirt=np.clip((n1*.6+n2*.4-.43)*5,0,1)[...,None]; cl=cl*(1-dirt*.58)+np.array([.22,.16,.10])*dirt*.26; s=(skin*.95)[...,None]
    p[...,:3]=np.clip(z*s+cl*(1-s),0,1); i.pixels.foreach_set(p.ravel()); i.update(); i.pack(); return i
# ---- per-vertex data in the rest pose
me=mesh.data; X=mesh.matrix_world; co=np.array([X@v.co for v in me.vertices],np.float32)
at=me.attributes.new('rest','FLOAT_VECTOR','POINT'); at.data.foreach_set('vector',co.ravel())
dist=lambda p:np.linalg.norm(co-np.array(p,np.float32),axis=1)
eL,eR=rh('Bip01 LEye'),rh('Bip01 REye'); mth=(rh('Bip01 LMouthCorner')+rh('Bip01 RMouthCorner'))/2; hd=rh('Bip01 Head'); nk=rh('Bip01 Neck')
g=lambda p,r:np.exp(-(dist(p)/r)**2)
bl=.42*g(mth+V((0,-.02,-.02)),.055)+.30*g(mth+V((0,0,-.10)),.09)+.24*g(nk+V((.03,-.12,-.16)),.16)+.26*g(rh('Bip01 L Hand')+V((.05,-.03,-.06)),.11)+.26*g(rh('Bip01 R Hand')+V((-.05,-.03,-.06)),.11)
for _ in range(4): bl+=rng.uniform(.10,.24)*g((rng.uniform(-.25,.25),-.1,rng.uniform(.35,1.35)),rng.uniform(.08,.17))
ey=np.zeros(len(co),np.float32); names={x.index:x.name for x in mesh.vertex_groups}
for i,v in enumerate(me.vertices):
    for q in v.groups:
        if names.get(q.group) in('Bip01 LEye','Bip01 REye'): ey[i]+=q.weight
feet=np.clip((.13-co[:,2])/.03,0,1); sock=np.maximum(g(eL,.026),g(eR,.026))*(ey<.5)
for nme,arr in(('feet',feet),('bl',bl),('ey',ey),('sock',sock)): t=me.attributes.new(nme,'FLOAT','POINT'); t.data.foreach_set('value',arr.astype(np.float32))
print('EYEV',int((ey>.5).sum()),'MESH',len(co))
for s in mesh.material_slots:
    nm=s.material.name.split('.')[0].split('_')[-1]; m=bpy.data.materials.new('z_'+nm); m.use_nodes=True; nt=m.node_tree; N=nt.nodes; K=nt.links.new; b=N['Principled BSDF']; b.inputs['Specular IOR Level'].default_value=.25
    cp=[f for f in glob.glob(av+'/*_color.tga') if f'_{nm}_' in f][0]; ti=N.new('ShaderNodeTexImage'); ti.image=tex(cp,{'head':'head','body':'body','opacity':'opacity'}.get(nm,'gear'))
    def at_(n): x=N.new('ShaderNodeAttribute'); x.attribute_name=n; return x
    def mth_(op,x,y): q=N.new('ShaderNodeMath'); q.operation=op; q.use_clamp=False; [K(v,q.inputs[j]) if hasattr(v,'links') else setattr(q.inputs[j],'default_value',v) for j,v in((0,x),(1,y))]; return q.outputs[0]
    def mix(f,A,B):
        q=N.new('ShaderNodeMix'); q.data_type='RGBA'; K(f,q.inputs[0]); K(A,q.inputs[6]); 
        if hasattr(B,'links'): K(B,q.inputs[7])
        else: q.inputs[7].default_value=(*B,1)
        return q.outputs[2]
    no=N.new('ShaderNodeTexNoise'); no.inputs['Scale'].default_value=13; no.inputs['Detail'].default_value=7; no.inputs['Roughness'].default_value=.62; K(at_('rest').outputs['Vector'],no.inputs['Vector'])
    raw=mth_('ADD',no.outputs['Fac'],at_('bl').outputs['Fac']); q=N.new('ShaderNodeMapRange'); q.interpolation_type='SMOOTHSTEP'; q.inputs[1].default_value=.70; q.inputs[2].default_value=.79; K(raw,q.inputs[0]); blood=q.outputs[0]
    col=mix(mth_('MULTIPLY',at_('feet').outputs['Fac'],.88),ti.outputs[0],(.045,.035,.028)); col=mix(mth_('MULTIPLY',at_('sock').outputs['Fac'],.86),col,(.03,.014,.018)); col=mix(mth_('MULTIPLY',blood,.93),col,(.075,.003,.003)); col=mix(at_('ey').outputs['Fac'],col,(.80,.80,.62)); K(col,b.inputs['Base Color'])
    r=N.new('ShaderNodeMapRange'); r.inputs[3].default_value=.82; r.inputs[4].default_value=.32; K(blood,r.inputs[0]); K(r.outputs[0],b.inputs['Roughness'])
    if nm=='opacity': K(ti.outputs['Alpha'],b.inputs['Alpha'])
    nf=[f for f in glob.glob(av+'/*_normal.tga') if f'_{nm}_' in f]
    if nf: ni=N.new('ShaderNodeTexImage'); ni.image=tex(nf[0],'raw'); q=N.new('ShaderNodeNormalMap'); q.inputs[0].default_value=1.0; K(ni.outputs[0],q.inputs[1]); K(q.outputs[0],b.inputs['Normal'])
    s.material=m

# ---- bake the look into textures
sc.render.engine='CYCLES'; sc.cycles.samples=4; sc.cycles.device='CPU'; sc.render.bake.margin=6; imgs={}
for s in mesh.material_slots:
    m=s.material; nt=m.node_tree; N=nt.nodes; b=N['Principled BSDF']; nm=m.name[2:]; src=[n for n in N if n.type=='TEX_IMAGE'][0].image; em=N.new('ShaderNodeEmission'); nt.links.new(b.inputs['Base Color'].links[0].from_socket,em.inputs[0]); o=[n for n in N if n.type=='OUTPUT_MATERIAL'][0]; nt.links.new(em.outputs[0],o.inputs[0])
    sz=1024 if nm in('body','head') else 512; im=bpy.data.images.new('b_'+nm,sz,sz,alpha=True); im.colorspace_settings.name='sRGB'; t=N.new('ShaderNodeTexImage'); t.image=im; N.active=t; imgs[nm]=(im,src,m,em,b.inputs['Roughness'].links[0].from_socket)
[o.select_set(False) for o in sc.objects]; bpy.context.view_layer.objects.active=mesh; mesh.select_set(True); bpy.ops.object.bake(type='EMIT'); info={}
for nm,(im,src,m,em,ro) in imgs.items():
    p=px(im); fl=0
    if nm=='opacity': s2=src.copy(); s2.scale(*im.size); p[...,3]=px(s2)[...,3]; fl=1
    else: p[...,3]=1
    f=f'z{sid}_{nm}.'+('png' if fl else 'jpg'); save(mk('o',p),f'{out}/{f}'); info['z_'+nm]=[f,'',fl,.2]
    ro2=m.node_tree.links.new(ro,em.inputs[0]); im.colorspace_settings.name='Non-Color'
bpy.ops.object.bake(type='EMIT')
for nm,(im,src,m,em,ro) in imgs.items():
    g=1-px(im)[...,0]; nf=[f for f in glob.glob(av+'/*_normal.tga') if f'_{nm}_' in f]; h_,w_=g.shape
    if nf: i=bpy.data.images.load(nf[0]); i.colorspace_settings.name='Non-Color'; i.scale(w_,h_); n=px(i)
    else: n=np.full((h_,w_,4),.5,np.float32)
    n=n.copy(); n[...,2]=np.clip(g,0,1); n[...,3]=1; f=f'z{sid}_{nm}_n.png'; save(mk('n',n,True),f'{out}/{f}'); info['z_'+nm][1]=f
# ---- claw the fingers, then make that the resting shape
def tree(b,l): l.append(b); [tree(c,l) for c in b.children]; return l
for s,sg in(('L',1),('R',-1)):
    for b in tree(arm.data.bones[f'Bip01 {s} Hand'],[])[1:]:
        ch=b.children[0].head_local if b.children else b.tail_local; w=arm.matrix_world; d=((w@arm.pose.bones[b.children[0].name].head if b.children else w@arm.pose.bones[b.name].tail)-w@arm.pose.bones[b.name].head).normalized()
        ax=d.cross(V((0,0,-1))); 
        if ax.length<.2 or 'Finger0' in b.name: continue
        p=arm.pose.bones[b.name]; pv=w@p.head; q=Q(ax.normalized(),math.radians(random.uniform(16,38))); p.matrix=w.inverted()@(M.Translation(pv)@q.to_matrix().to_4x4()@M.Translation(-pv)@(w@p.matrix)); upd()
par={b.name:(b.parent.name if b.parent else None) for b in arm.data.bones}; idx={n:i for i,n in enumerate(MAPS['bip'])}; vg={}
for g_ in mesh.vertex_groups:
    n=g_.name
    while n and n not in idx: n=par.get(n)
    vg[g_.index]=idx[n] if n else 0
dg=bpy.context.evaluated_depsgraph_get(); ev=mesh.evaluated_get(dg); nm2=bpy.data.meshes.new_from_object(ev,preserve_all_data_layers=True,depsgraph=dg); ob=bpy.data.objects.new('x',nm2); sc.collection.objects.link(ob); mwx=mesh.matrix_world.copy()
h,r,A=rest(arm,MAPS['bip']); subs=mesh_out(None,ob,vg,lambda m:tuple(info[m.name]),mwx); m3d(f'{out}/zombie{sid}.m3d',subs,(h,A)); print('REST',[ (B[i],[round(x,2) for x in h[i]]) for i in (0,5,6,8,9,10,17,18)]); print('DONE',sid)
