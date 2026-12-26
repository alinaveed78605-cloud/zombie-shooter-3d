# shared: writes models (.m3d) and movement clips for the 3D game. Coordinates: Blender (z up, facing -y) -> game (y up, facing +z)
import bpy,sys,os,glob,math,struct
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *
import numpy as np
B=['pelvis','spine','spine1','spine2','neck','head','jaw','Lclav','Luarm','Lfarm','Lhand','Rclav','Ruarm','Rfarm','Rhand','Lthigh','Lcalf','Lfoot','Ltoe','Rthigh','Rcalf','Rfoot','Rtoe']
PAR=[-1,0,1,2,3,4,5,3,7,8,9,3,11,12,13,0,15,16,17,0,19,20,21]
CHILD={8:9,9:10,12:13,13:14,15:16,16:17,19:20,20:21}
CANON={8:(1,0,0),9:(1,0,0),10:(1,0,0),12:(-1,0,0),13:(-1,0,0),14:(-1,0,0),15:(0,0,-1),16:(0,0,-1),19:(0,0,-1),20:(0,0,-1)}
BIP=['Pelvis','Spine','Spine1','Spine2','Neck','Head','MJaw','L Clavicle','L UpperArm','L Forearm','L Hand','R Clavicle','R UpperArm','R Forearm','R Hand','L Thigh','L Calf','L Foot','L Toe0','R Thigh','R Calf','R Foot','R Toe0']
MAPS={'bip':['Bip01 '+n for n in BIP],
'ual1':['DEF-hips','DEF-spine.001','DEF-spine.002','DEF-spine.003','DEF-neck','DEF-head',None]+[f'DEF-{n}.{s}' for s in 'LR' for n in('shoulder','upper_arm','forearm','hand')]+[f'DEF-{n}.{s}' for s in 'LR' for n in('thigh','shin','foot','toe')],
'ual2':['pelvis','spine_01','spine_02','spine_03','neck_01','Head',None]+[f'{n}_{s}' for s in 'lr' for n in('clavicle','upperarm','lowerarm','hand')]+[f'{n}_{s}' for s in 'lr' for n in('thigh','calf','foot','ball')],
'sol':['Hips','Spine02','Spine01','Spine','neck','Head',None]+[s+n for s in('Left','Right') for n in('Shoulder','Arm','ForeArm','Hand')]+[s+n for s in('Left','Right') for n in('UpLeg','Leg','Foot','ToeBase')]}
gv=lambda v:(v[0],v[2],-v[1])
gq=lambda q:(q.x,q.z,-q.y,q.w)
def rest(arm,mp,Y=None):
    Y=Y or Q(); w=arm.matrix_world; h=[]; r=[]
    for i,n in enumerate(mp):
        if n is None or n not in arm.data.bones: h.append(h[5].copy()); r.append(None); continue
        b=arm.data.bones[n]; h.append(Y@(w@b.head_local)); r.append(Y@((w@b.matrix_local).to_quaternion()))
    A=[Q() for _ in B] # rotation from the shared T-pose to this model's rest pose
    for i,d in CANON.items():
        if i in(10,14): A[i]=A[i-1].copy()
        else: A[i]=V(d).rotation_difference((h[CHILD[i]]-h[i]).normalized())
    return h,r,A
def wstr(f,s,n=64): f.write(s.encode()[:n-1].ljust(n,b'\0'))
def mesh_out(f,ob,vgmap=None,matinfo=None,xf=None):
    """ob: evaluated triangle mesh object; vgmap: vertex group index -> bone; matinfo(material)->(tex,nrm,flags,gloss)"""
    me=ob.data; me.calc_loop_triangles(); uvl=me.uv_layers.active; W=xf if xf is not None else ob.matrix_world; N3=W.to_3x3().inverted().transposed()
    nl=len(me.loops); pos=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',pos); pos=pos.reshape(-1,3); M4=np.array(W); pos=pos@M4[:3,:3].T+M4[:3,3]
    vi=np.empty(nl,np.int32); me.loops.foreach_get('vertex_index',vi); nr=np.empty(nl*3,np.float32); me.corner_normals.foreach_get('vector',nr); nr=nr.reshape(-1,3)@np.array(N3).T; nr/=np.linalg.norm(nr,axis=1,keepdims=True)+1e-9
    uv=np.zeros(nl*2,np.float32); 
    if uvl: uvl.data.foreach_get('uv',uv)
    uv=uv.reshape(-1,2);
    conv=lambda a:np.stack([a[:,0],a[:,2],-a[:,1]],1)
    cols=[conv(pos[vi]),conv(nr),np.stack([uv[:,0],1-uv[:,1]],1)]
    if vgmap is not None:
        bw=np.zeros((len(me.vertices),len(B)),np.float32)
        for v in me.vertices:
            for g in v.groups:
                if g.group in vgmap: bw[v.index,vgmap[g.group]]+=g.weight
        o=np.argsort(-bw,1)[:,:4]; w=np.take_along_axis(bw,o,1); w/=w.sum(1,keepdims=True)+1e-9; cols+=[o[vi].astype(np.float32),w[vi]]
    D=np.concatenate([c.astype(np.float32) for c in cols],1); lt=len(me.loop_triangles); tl=np.empty(lt*3,np.int32); me.loop_triangles.foreach_get('loops',tl); tm=np.empty(lt,np.int32); me.loop_triangles.foreach_get('material_index',tm); tl=tl.reshape(-1,3); out=[]
    for k in sorted(set(tm.tolist())):
        L=tl[tm==k].ravel(); vv,inv=np.unique(np.round(D[L],5),axis=0,return_inverse=True); tx,nn,fl,gl=matinfo(me.materials[k] if me.materials else None)
        b=struct.pack('<ifii',fl,gl,len(vv),len(inv)); out.append((tx,nn,b,vv.astype('<f4').tobytes(),inv.ravel().astype('<u4').tobytes())); print('SUB',tx,len(vv),len(inv)//3)
    return out
def m3d(path,subs,sk=None):
    with open(path,'wb') as f:
        f.write(b'M3D1'); f.write(struct.pack('<ii',len(subs),len(B) if sk else 0))
        if sk:
            h,A=sk
            for i in range(len(B)): f.write(struct.pack('<i3f4f',PAR[i],*gv(h[i]),*gq(A[i].inverted())))
        for t,n,b,v,i in subs: wstr(f,t); wstr(f,n); f.write(b); f.write(v); f.write(i)
def save(img,path,q=92,size=None):
    if size and tuple(img.size)!=size: img.scale(*size)
    img.filepath_raw=path; img.file_format='JPEG' if path.endswith('jpg') else 'PNG'; bpy.context.scene.render.image_settings.quality=q; img.save()
def px(img): w,h=img.size; p=np.empty(w*h*4,np.float32); img.pixels.foreach_get(p); return p.reshape(h,w,4)
def mk(name,p,data=False): i=bpy.data.images.new(name,p.shape[1],p.shape[0],alpha=True,is_data=data); i.pixels.foreach_set(p.astype(np.float32).ravel()); i.update(); return i
