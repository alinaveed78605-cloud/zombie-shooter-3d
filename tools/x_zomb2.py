# (detailed version) Turns a Microsoft Rocketbox person (MIT) into a zombie and renders its game frames: zomb2.py -- avatarDir animDir deadFbxDir outDir id walkAnim runAnim test|all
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

from collections import OrderedDict
# ---- small 3D noise working on points of the body, so patterns run over seams of the picture
def hsh(i,j,k,s): 
    v=(i*374761393+j*668265263+k*2147483647+s*974634777)&0xffffffff; v=((v^(v>>13))*1274126177)&0xffffffff; return ((v^(v>>16))&0xffff).astype(np.float32)/65535
def n3(P,f,s=0):
    q=P*np.asarray(f,np.float32)+100; i=np.floor(q).astype(np.int64); t=(q-i).astype(np.float32); t=t*t*(3-2*t); o=0
    for a in(0,1):
        for b in(0,1):
            for c in(0,1): o=o+(t[:,0] if a else 1-t[:,0])*(t[:,1] if b else 1-t[:,1])*(t[:,2] if c else 1-t[:,2])*hsh(i[:,0]+a,i[:,1]+b,i[:,2]+c,s+sid*31)
    return o
def fbm(P,f,oc=4,s=0,g=.55):
    f=np.asarray(f,np.float32); o=0; a=1; t=0
    for k in range(oc): o=o+a*n3(P,f*2.03**k,s+k*7); t+=a; a*=g
    return o/t
def cells(P,f,s): # distance to the nearest scattered point, and its random number
    q=P*f+100; i=np.floor(q).astype(np.int64); best=np.full(len(P),9,np.float32); rid=np.zeros(len(P),np.float32)
    for a in(-1,0,1):
        for b in(-1,0,1):
            for c in(-1,0,1):
                I,J,K_=i[:,0]+a,i[:,1]+b,i[:,2]+c; d=np.sqrt((I+hsh(I,J,K_,s)-q[:,0])**2+(J+hsh(I,J,K_,s+1)-q[:,1])**2+(K_+hsh(I,J,K_,s+2)-q[:,2])**2).astype(np.float32); m=d<best; best=np.where(m,d,best); rid=np.where(m,hsh(I,J,K_,s+3),rid)
    return best,rid
ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
mx3=lambda A,Bc,t:A*(1-t[:,None])+np.asarray(Bc,np.float32)*t[:,None]
def blur(a,r):
    for ax in(0,1):
        c=np.cumsum(np.concatenate([np.repeat(np.take(a,[0],ax),r+1,ax),a,np.repeat(np.take(a,[-1],ax),r,ax)],ax),ax,dtype=np.float64); n=a.shape[ax]; a=((np.take(c,range(2*r+1,2*r+1+n),ax)-np.take(c,range(0,n),ax))/(2*r+1)).astype(np.float32)
    return a
# ---- the starved shape: sunken eyes, cheeks and temples
me=mesh.data; X=mesh.matrix_world; Xi=X.inverted(); co=np.array([X@v.co for v in me.vertices],np.float32)
eL,eR=rh('Bip01 LEye'),rh('Bip01 REye'); mth=(rh('Bip01 LMouthCorner')+rh('Bip01 RMouthCorner'))/2; hd=rh('Bip01 Head'); nk=rh('Bip01 Neck'); names={x.index:x.name for x in mesh.vertex_groups}
ey=np.zeros(len(co),np.float32); hw=np.zeros(len(co),np.float32)
for i,v in enumerate(me.vertices):
    for q in v.groups:
        n=names.get(q.group,''); 
        if n in('Bip01 LEye','Bip01 REye'): ey[i]+=q.weight
        if n=='Bip01 Head' or 'Mouth' in n or 'Cheek' in n or 'Jaw' in n or 'Brow' in n or 'Lip' in n or 'Nose' in n or 'Lid' in n: hw[i]+=q.weight
eyec=[co[(ey>.5)&(co[:,0]*sg>0)] for sg in(1,-1)]; EC=[(c.min(0)+c.max(0))/2 if len(c) else np.array(e) for c,e in zip(eyec,(eL,eR))]; ER=[(np.ptp(c,0)[0]/2 if len(c) else .012) for c in eyec]; print('EYES',EC,ER,'mouth',list(mth),'head',list(hd))
g=lambda C,p,r:np.exp(-(((C-np.array(p,np.float32))/np.asarray(r,np.float32))**2).sum(1)); skinv=ey<.5; d=np.zeros_like(co)
for e,sg in zip(EC,(1,-1)):
    d[:,1]+=.0045*g(co,e+[0.004*sg,-.012,-.018],(.018,.02,.011))+.003*g(co,e+[-.012*sg,-.01,.004],(.009,.02,.012)) # under and inside the eye
    ck=np.array([e[0]+.014*sg,mth.y+.02,(mth.z+e[2])/2-.006]); w=g(co,ck,(.019,.035,.022)); d[:,0]-=sg*.0085*w; d[:,1]+=.0065*w
    tm=np.array([e[0]+.034*sg,e[1]+.03,e[2]+.022]); w=g(co,tm,(.02,.026,.022)); d[:,0]-=sg*.0055*w
co2=co+d*skinv[:,None]
for v,p in zip(me.vertices,co2): v.co=Xi@V(p.tolist())
co=co2; me.update()
t=me.attributes.new('rest','FLOAT_VECTOR','POINT'); t.data.foreach_set('vector',(co/4+.5).astype(np.float32).ravel())
# pieces of the picture: on the head the biggest piece is the face, the others are eyes and the inside of the mouth
nl=len(me.loops); lv=np.empty(nl,np.int64); me.loops.foreach_get('vertex_index',lv); uv=np.empty(nl*2,np.float32); me.uv_layers.active.data.foreach_get('uv',uv); uv=np.round(uv.reshape(-1,2)*4096).astype(np.int64); up=list(range(len(me.polygons)))
def fd(a):
    while up[a]!=a: up[a]=up[up[a]]; a=up[a]
    return a
seen={}; small=np.zeros(nl,np.float32); area={}
for p in me.polygons:
    for l in p.loop_indices:
        k=(p.material_index,lv[l],uv[l][0],uv[l][1]); 
        if k in seen: up[fd(p.index)]=fd(seen[k])
        else: seen[k]=p.index
for p in me.polygons: k=(p.material_index,fd(p.index)); area[k]=area.get(k,0)+p.area
bigp={}
for (m_,r_),a in area.items():
    if a>bigp.get(m_,(0,0))[0]: bigp[m_]=(a,r_)
for p in me.polygons:
    if fd(p.index)!=bigp[p.material_index][1]: small[list(p.loop_indices)]=1
t=me.attributes.new('mk','FLOAT_VECTOR','CORNER'); t.data.foreach_set('vector',np.stack([ey[lv],hw[lv],small],1).astype(np.float32).ravel())
# ---- bake where every picture point lies on the body, and how hidden it is
SZ=512 if test else 2048
sc.render.engine='CYCLES'; sc.cycles.device='CPU'; sc.render.bake.margin=12; mats=OrderedDict()
def bake(kind,attr,samples,scale=1):
    r={}; sc.cycles.samples=samples
    for nm,(m,sz) in mats.items():
        nt=m.node_tree; nt.nodes.clear(); o=nt.nodes.new('ShaderNodeOutputMaterial'); z=max(256,int(sz*scale)); im=bpy.data.images.new('t_'+nm+kind+attr,z,z,alpha=False,float_buffer=True,is_data=True)
        if kind=='EMIT': e=nt.nodes.new('ShaderNodeEmission'); t=nt.nodes.new('ShaderNodeAttribute'); t.attribute_name=attr; nt.links.new(t.outputs['Vector'],e.inputs[0]); nt.links.new(e.outputs[0],o.inputs[0])
        else: e=nt.nodes.new('ShaderNodeBsdfDiffuse'); nt.links.new(e.outputs[0],o.inputs[0])
        t=nt.nodes.new('ShaderNodeTexImage'); t.image=im; nt.nodes.active=t; r[nm]=im
    [x.select_set(False) for x in sc.objects]; bpy.context.view_layer.objects.active=mesh; mesh.select_set(True); bpy.ops.object.bake(type=kind)
    return {k:px(v)[...,:3].copy() for k,v in r.items()}
for s in mesh.material_slots:
    nm=s.material.name.split('.')[0].split('_')[-1]; m=bpy.data.materials.new('z_'+nm); m.use_nodes=True; mats[nm]=(m,SZ if nm in('body','head') else SZ//2); s.material=m
pos,mk_,ao=bake('EMIT','rest',1),bake('EMIT','mk',1),bake('AO','x',24,.5)
# ---- where the hurt places are (left-right, height); every zombie differs
rs=np.random.default_rng(900+sid*17); sd1=rs.choice((-1,1)); zs_=lambda b:rh('Bip01 '+b)
sh,el,ha=[zs_(('L' if sd1>0 else 'R')+' '+n) for n in('UpperArm','Forearm','Hand')]; sh2,el2,ha2=[zs_(('R' if sd1>0 else 'L')+' '+n) for n in('UpperArm','Forearm','Hand')]
E0=EC[0] if sd1>0 else EC[1]
WF=[((E0[0]+.016*sd1,mth.y+.02,mth.z*.55+E0[2]*.45),(.021,.05,.030),1.0),((-sd1*.030,EC[0][1]-.0,EC[0][2]+.045),(.034,.05,.0042),1.0),((-sd1*.045,nk.y-.03,nk.z+.02),(.026,.06,.036),1.0)]
WF=[(p,r,w) for (p,r,w),k in zip(WF,[(1,0,1),(1,1,0),(1,0,1),(1,0,0),(1,1,0),(0,1,1),(1,0,1),(1,1,1)][sid]) if k]; NW=((-sd1*.045,nk.y-.03,nk.z+.02),(.026,.06,.036),1.0); W0=WF[0]
if sid==6: WF.append(((sd1*.035,EC[0][1]+.045,EC[0][2]+.075),(.034,.05,.028),1.0))
if sid==1: WF.append(((-sd1*.02,mth.y-.0,mth.z-.028),(.026,.04,.016),.9))
WA=[(sh*.45+el*.55,(.045,.05,.045),.95),(el*.45+ha*.55,(.05,.05,.040),1.0),(el2*.55+ha2*.45,(.055,.05,.03),.9),(sh2*.8+el2*.2,(.05,.06,.035),.8)]
hipz=rh('Bip01 Pelvis').z; kn=zs_('L Calf').z
TEAR=[((rs.uniform(-.13,.13),-.12,rs.uniform(hipz+.10,hipz+.42)),(rs.uniform(.05,.09),.09,.018),rs.uniform(-.6,.6)) for _ in range(4)]+[((zs_('L Calf').x+.0,-.06,kn+.01),(.055,.09,.030),.1),((zs_('R Thigh').x,-.08,kn+.24),(.045,.09,.014),.35),((sd1*.17,-.02,hipz+.44),(.04,.12,.05),.4),((sd1*.05,.12,hipz+.33),(.09,.08,.025),-.5)]
def paint(nm,cp,nf):
    m,sz=mats[nm]; src=bpy.data.images.load(cp); full=px(src) if tuple(src.size)==(sz,sz) else None
    if full is None: src.scale(sz,sz); full=px(src)
    full=full.copy(); Pm=pos[nm]; val=(Pm.sum(-1)>.05).ravel(); P=((Pm.reshape(-1,3)[val]-.5)*4).astype(np.float32); K=mk_[nm].reshape(-1,3)[val]; eye=K[:,0]>.5; c0=full[...,:3]; c=c0.reshape(-1,3)[val].astype(np.float32)
    A=ao[nm][...,0]; ai=bpy.data.images.new('ao',A.shape[1],A.shape[0],float_buffer=True,is_data=True); q=np.ones((*A.shape,4),np.float32); q[...,:3]=A[...,None]; ai.pixels.foreach_set(q.ravel()); ai.scale(sz,sz); a_=np.clip(px(ai)[...,0].ravel()[val],0,1)
    Lf=(c0*[.3,.59,.11]).sum(-1).astype(np.float32); L=Lf.ravel()[val]; Lb=blur(Lf,max(2,sz//170)).ravel()[val]; det=L-Lb; Lw=blur(Lf,max(4,sz//40)).ravel()[val]
    mx=c.max(1); mn=c.min(1); dd=mx-mn+1e-5; hue=np.where(c[:,0]>=mx-1e-6,(c[:,1]-c[:,2])/dd,9); sat=dd/(mx+1e-5)
    sk=ss(.02,.12,hue)*ss(1.05,.85,hue)*ss(.16,.27,sat)*ss(.88,.76,sat)*ss(.12,.24,mx)
    if nm=='body': sk*=ss(1.0,.75,hue)
    if nm not in('body','head'): sk*=0
    if nm=='body': sk*=ss(.12,.17,P[:,2])
    hairm=np.zeros(len(P),np.float32)
    if nm=='head': # hair: clearly darker than the cheeks, on top, at the sides and behind
        ck=np.abs(P[:,0])<.06; ck&=(P[:,2]>mth.z)&(P[:,2]<EC[0][2])&(P[:,1]<EC[0][1]+.02); fm=np.median(Lw[ck]); front=ss(.062,.045,np.abs(P[:,0]))*ss(EC[0][2]+.040,EC[0][2]+.028,P[:,2])*ss(EC[0][1]+.07,EC[0][1]+.05,P[:,1]); hairm=ss(.86,.66,Lw/fm)*(1-front)*ss(mth.z-.03,mth.z-.005,P[:,2])*(~eye); sk*=1-hairm; 
        if sid==5: hairm=np.maximum(hairm,ss(.055,.068,P[:,2]-EC[0][2]+.9*np.maximum(0,P[:,1]-EC[0][1]-.03))*(~eye)); sk*=1-hairm
        print('FACE',fm,'hair',hairm.mean())
    F=np.zeros((sz,sz),np.float32); F.ravel()[val]=sk; sk=ss(.35,.62,blur(F,max(1,sz//512)).ravel()[val]); isH=nm=='head'
    h=np.zeros(len(P),np.float32); wet=np.zeros(len(P),np.float32); z=P[:,2]
    nA,nB,nC=fbm(P,9,4,1),fbm(P,26,4,2),fbm(P,85,3,3); nD=fbm(P,420,2,4)
    # dead skin: photo detail stays, colour drains, blotches of livor, bruise and rot
    y_=.30+.62*Lw**.8; t=np.clip(L/np.maximum(Lw,.05),.45,1.45); y_=y_*.80; base=y_[:,None]*np.array([(1.0,.93,.80),(1.0,.92,.82),(.96,.95,.82),(1.0,.91,.80)][sid%4],np.float32); S=base*(.30+.70*t[:,None]**1.35); S=S*.90+c*.10
    S=mx3(S,S*np.array([.66,.56,.60]),ss(.50,.68,nA)*.62); S=mx3(S,S*np.array([.74,.76,.60]),ss(.52,.74,fbm(P,14,4,11))*.55); S=mx3(S,S*np.array([.80,.60,.54]),ss(.52,.74,nB)*.40); S*=(.80+.40*nC)[:,None]; S*=(.93+.14*nD)[:,None]
    wv=P+(np.stack([fbm(P,30,3,k) for k in(21,22,23)],1)-.5)*.045; ve=1-np.abs(n3(wv,34,24)-.5)*2; vn=ss(.86,1.0,ve)*ss(.52,.70,fbm(P,11,2,25)); S=mx3(S,S*np.array([.58,.60,.68]),vn*.42); h+=vn*.0002*sk
    wr=fbm(P+(nC[:,None]-.5)*.012,(110,110,520),3,31); h+=sk*(-.00045*ss(.52,.75,wr)+det*.0030+(nD-.5)*.00022); S*=(1-.10*ss(.52,.75,wr))[:,None]
    sp,ri=cells(P,75,41); lm=ss(.20,.10,sp)*(ri>.90); S=mx3(S,S*np.array([.42,.27,.24]),lm*.8) # sores
    # clothes: photo colour, worn, dirty in the folds, mud below
    C=c*(.80+.35*nC)[:,None]; gy=(C*[.3,.59,.11]).sum(1); ct=C.max(1)-C.min(1); C=C*.60+gy[:,None]*np.array([.38,.35,.30]); C*=(1-.34*ss(.35,.85,gy)-.18*ss(.2,.5,ct))[:,None]; dirt=np.clip(ss(.44,.66,nA*.55+nB*.45)*.75+ss(.75,.30,a_)*.55,0,1); C=mx3(C,C*np.array([.42,.35,.27])+np.array([.028,.021,.013]),dirt*.85); C=mx3(C,(.15,.115,.08),ss(.55,.05,z+(nB-.5)*.5)*.72*ss(.30,.60,nC+.12)); h+=(1-sk)*(det*.0030+(nD-.5)*.0004)
    col=S*sk[:,None]+C*(1-sk[:,None]); hair=np.zeros(len(P),np.float32); teeth=hair
    dm=np.linalg.norm((P-np.array([0,mth.y+.012,mth.z],np.float32))/np.array([.030,.040,.022],np.float32),axis=1)
    if isH:
        ins=(K[:,2]>.5)&(~eye)&(np.linalg.norm(P-np.array([0,mth.y+.03,mth.z],np.float32),axis=1)<.075); print('ISLANDS mouth part',ins.mean(),'L',np.percentile(L[ins],(5,50,95)) if ins.any() else 0,'sat',np.percentile(sat[ins],(5,50,95)) if ins.any() else 0)
        teeth=ins*ss(.24,.36,L)*ss(.62,.45,sat); hairm=hairm*(1-ins)*(1-ss(.60,.68,fbm(P,(22,22,16),4,57)+.25*(nC-.5))*.85); sk*=1-ins; hair=hairm; col=mx3(col,np.array([.16,.030,.026])*(.5+1.8*L)[:,None],ins.astype(np.float32)); a_[ins]=np.maximum(a_[ins],.70); sk=np.where(ins,0,np.maximum(sk,ss(.5,.9,Lw/fm)*0+(1-hairm)*(1-ins)*(~eye))); 
        hc=(c*.45+L[:,None]*np.array([.52,.49,.45])*.55)*.55*(.55+.9*nB)[:,None]; hc=mx3(hc,(.075,.060,.045),ss(.45,.7,nA)*.55); col=mx3(col,hc,hair); h+=hair*det*.0045; col=mx3(col,np.array([.50,.42,.27])*(.45+.9*L)[:,None]*(.6+.6*nC)[:,None],teeth)
        for e in EC: 
            r=np.linalg.norm((P-(e+np.array([0,-.006,-.003])))/np.array([.026,.034,.021]),axis=1); q=ss(1.25,.30,r+(nC-.5)*.35)*sk; col=mx3(col,col*np.array([.30,.17,.17]),q*.88); q2=ss(.62,.40,r)*sk; col=mx3(col,(.12,.022,.018),q2*.55); wet=np.maximum(wet,q2*.6) # dark sockets, red lids
        lip=ss(1.0,.7,np.linalg.norm((P-np.array([0,mth.y-.004,mth.z],np.float32))/np.array([.030,.022,.013],np.float32),axis=1))*sk; col=mx3(col,col*np.array([.40,.22,.22]),lip*.8); h-=lip*.0007*ss(.55,.75,n3(P,(420,420,60),51))
    # open wounds: bruise, curled edge, wet flesh, dark centre
    def wound(p,r,pw,on):
        nonlocal col,h,wet
        q=np.linalg.norm((P-np.asarray(p,np.float32))/np.asarray(r,np.float32),axis=1)
        if q.min()>1.8: return
        q=q+(nB-.5)*1.9+(nC-.5)*.8+(fbm(P,14,2,60)-.5)*1.3+(1-pw)*.25; br=ss(1.75,.95,q)*on; col=mx3(col,col*np.array([.46,.27,.33]),br*.80); ed=ss(1.12,.98,q)*ss(.80,.94,q)*on; col=mx3(col,(.105,.030,.020),ed*.85); h+=ed*.0011
        fl=ss(.96,.84,q)*on; fib=fbm(P+(nC[:,None]-.5)*.012,(330,330,70),3,61); fc=np.array([.185,.026,.019])*(.40+1.15*fib)[:,None]; fc=mx3(fc,(.30,.17,.10),ss(.64,.78,fbm(P,120,3,62))*.55); fc=mx3(fc,(.035,.004,.004),ss(.55,.12,q)*.85); col=col*(1-fl[:,None])+fc*fl[:,None]; h+=fl*(-.0024*ss(.98,.45,q)+(fib-.5)*.0019); wet=np.maximum(wet,fl*.92)
    if isH: [wound(p,r,w,np.maximum(sk,hair)) for p,r,w in WF]
    if nm=='body':
        [wound(p,r,w,sk) for p,r,w in WA+[NW]]
        # torn cloth: ragged slits, loose pale threads at the rim, bruised or bleeding skin below
        for k,(p,r,ang) in enumerate(TEAR):
            D_=P-np.asarray(p,np.float32); ca,sa=math.cos(ang),math.sin(ang); D_=np.stack([D_[:,0]*ca+D_[:,2]*sa,D_[:,1],-D_[:,0]*sa+D_[:,2]*ca],1); q=np.linalg.norm(D_/np.asarray(r,np.float32),axis=1)
            if q.min()>1.6: continue
            q=q+(nB-.5)*.75+(fbm(P,(160,160,40),3,70+k)-.5)*.85; on=(1-sk); hole=ss(.99,.90,q)*on; rim=ss(1.16,1.0,q)*ss(.86,.97,q)*on; thr=ss(.60,.72,n3(P,(700,700,60),80+k)); in_=S*(.50+.3*nB)[:,None]*np.array([.80,.58,.52]); in_=mx3(in_,(.17,.016,.012),ss(.75,.25,q+(nC-.5)*.8)*(.9 if k%2 else .45)); in_*=(1-.62*ss(.70,.97,q))[:,None]
            sha=ss(1.45,1.0,q)*on*(1-hole); col=mx3(col,col*.55+.01,sha*.5); col=col*(1-hole[:,None])+in_*hole[:,None]; col=mx3(col,gy[:,None]*.5+np.array([.17,.15,.12]),rim*thr*.8); h+=-.0030*hole+rim*.0016*(.4+thr); wet=np.maximum(wet,hole*ss(.6,.2,q)*.8); sk=np.maximum(sk,hole)
    # blood: ran down from the mouth and wounds, dried brown at the rim, thin and wet in the middle; small splashes
    src_=[((0,mth.y,mth.z-.008),(.027,.05,.026),.80),((0,mth.y+.02,mth.z-.075),(.040,.09,.075),.62),((.02*sd1,nk.y-.12,nk.z-.17),(.085,.14,.13),.66),((-.05*sd1,nk.y-.12,nk.z-.33),(.07,.14,.16),.46),(ha,(.09,.09,.10),.70),(ha2,(.09,.09,.10),.62),*[((p[0],p[1],p[2]-.018),(.022,.045,.045),.58) for p,_,_ in WF],((NW[0][0],nk.y-.04,nk.z-.05),(.05,.08,.10),.6)]+[((rs.uniform(-.2,.2),-.08,rs.uniform(.45,hipz+.35)),(rs.uniform(.05,.10),.12,rs.uniform(.08,.18)),rs.uniform(.38,.55)) for _ in range(5)]
    am=np.zeros(len(P),np.float32)
    for p,r,w in src_: am=np.maximum(am,w*np.exp(-(((P-np.asarray(p,np.float32))/np.asarray(r,np.float32))**2).sum(1)))
    run=fbm(P+(nC[:,None]-.5)*np.array([.012,.012,0]),(75,75,9),4,91); f_=am*1.05+(run-.5)*1.25+(nB-.5)*.45; bl=ss(.47,.56,f_)*(~eye); rimb=bl*ss(.70,.52,f_); thick=ss(.60,.85,f_)
    dp,rd=cells(P,46,95); drop=ss(.13+.10*rd,.07,dp)*(rd>.45)*ss(.10,.30,am); dp2,rd2=cells(P,130,97); drop=np.maximum(drop,ss(.22,.12,dp2)*(rd2>.55)*ss(.12,.34,am))*(~eye); bl=np.maximum(bl,drop)*(1-.55*teeth)*(1-.8*(ins if isH else 0))
    bc=np.array([.135,.012,.009])*(.65+.7*nC)[:,None]; bc=mx3(bc,(.052,.011,.008),np.clip(rimb*.9+ss(.5,.7,nA)*.5,0,1)); bc=mx3(bc,(.070,.004,.004),thick*.6); op=bl*(.70+.27*thick); col=col*(1-op[:,None])+(bc*.86+col*bc*.9)*op[:,None]; wet=np.maximum(wet*(1-bl*.3),bl*(.18+.62*thick)); h+=bl*(.00018+.0005*thick)
    # cloudy dead eyes
    if eye.any():
        for e,rr in zip(EC,ER):
            D_=P-np.asarray(e,np.float32); q=eye&(np.linalg.norm(D_,axis=1)<rr*2.2); 
            if not q.any(): continue
            D_=D_[q]; D_/=np.linalg.norm(D_,axis=1,keepdims=True)+1e-9; f=np.array([.05*np.sign(e[0]),-1,.02]); f/=np.linalg.norm(f); an=np.arccos(np.clip(D_@f,-1,1)); u=P[q]; vv=ss(.80,.97,1-np.abs(n3(u+(fbm(u,260,2,5)[:,None]-.5)*.006,420,6)-.5)*2)
            ec=np.tile(np.array([.50,.41,.30],np.float32),(len(u),1)); ec=mx3(ec,(.30,.07,.05),vv*ss(.30,1.0,an)*.75); ec=mx3(ec,(.30,.12,.08),ss(.75,1.3,an)*.7); ir=ss(.52,.46,an); ic=np.array([.37,.385,.36])*(.70+.6*n3(np.stack([np.arctan2(D_[:,0],D_[:,2])*6,an*3,an*0],1),1,7))[:,None]; ic=mx3(ic,(.10,.11,.11),ss(.38,.50,an)*.8); ic=mx3(ic,(.13,.14,.14),ss(.22,.15,an)*.75); ec=ec*(1-ir[:,None])+ic*ir[:,None]; ec=mx3(ec,(.52,.52,.46),.34*np.ones(len(u),np.float32)); ec*=(1-.55*ss(.0,.75,D_[:,2]))[:,None]; col[q]=ec*.82; wet[q]=.95; sk[q]=1
    col*=(.38+.62*ss(0,.85,a_))[:,None]
    O=np.ones((sz,sz,4),np.float32); O[...,:3]=.1; O.reshape(-1,4)[val,:3]=np.clip(col,.004,1); O[...,3]=full[...,3] if nm=='opacity' else 1
    f=f'z{sid}_{nm}.'+('png' if nm=='opacity' else 'jpg'); save(mk('o'+nm,O),f'{out}/{f}',94)
    # bumps -> tilt
    H=np.zeros((sz,sz),np.float32); H.ravel()[val]=h; V_=val.reshape(sz,sz); Q_=(Pm-.5)*4; ok=V_.copy()
    for ax in(0,1): ok&=np.roll(V_,1,ax)&np.roll(V_,-1,ax)
    gd=[]
    for ax in(1,0): d_=np.linalg.norm(np.roll(Q_,-1,ax)-np.roll(Q_,1,ax),axis=-1); good=ok&(d_<.02)&(d_>1e-5); gd.append(np.where(good,np.clip((np.roll(H,-1,ax)-np.roll(H,1,ax))/np.maximum(d_,2e-4),-1.1,1.1),0))
    if nf: i=bpy.data.images.load(nf); i.colorspace_settings.name='Non-Color'; i.scale(sz,sz); n=px(i).copy()
    else: n=np.full((sz,sz,4),.5,np.float32)
    nx=(n[...,0]*2-1)*1.25-gd[0]; ny=(n[...,1]*2-1)*1.25-gd[1]; ln=np.sqrt(nx*nx+ny*ny+1); n[...,0]=nx/ln*.5+.5; n[...,1]=ny/ln*.5+.5
    G_=np.full(sz*sz,.2,np.float32); k_=np.zeros(sz*sz,np.float32); base_g=.30*sk+.10*(1-sk)+-hair*.04+teeth*.45+sk*(nD-.5)*.25+(det*1.2*sk); wet=wet*(ss(.15,.6,a_)*.8+.2); G_[val]=np.clip(base_g*(1-wet)+wet*(.80),.02,.98)
    if isH: q=np.zeros(sz*sz,bool); q[np.flatnonzero(val)[ins]]=True; G_[q]=np.minimum(G_[q],.5)
    k_[val]=np.clip(sk*(1-hair),0,1); n[...,2]=G_.reshape(sz,sz); n[...,3]=k_.reshape(sz,sz)*.75+.25
    N2=mk('n'+nm,n,True); N2.alpha_mode='CHANNEL_PACKED'; N2.scale(max(256,sz//2),max(256,sz//2)); f2=f'z{sid}_{nm}_n.png'; save(N2,f'{out}/{f2}'); info['z_'+nm]=[f,f2,(1 if nm=='opacity' else 0)|2,.2]
info={}
for nm in mats: paint(nm,[f for f in glob.glob(av+'/*_color.tga') if f'_{nm}_' in f][0],next((f for f in glob.glob(av+'/*_normal.tga') if f'_{nm}_' in f),None)); print('PAINTED',nm)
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
