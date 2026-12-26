import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
out,ual1,ual2,rb,dead=sys.argv[sys.argv.index('--')+1:]; clips=[]
def grab(arm,mp,frames,Y=None):
    sc=bpy.context.scene; Y=Y or Q(); h,r,A=rest(arm,mp,Y); hh=h[0].z; rows=[]
    for f in frames:
        sc.frame_set(int(math.floor(f)),subframe=f-math.floor(f)); w=arm.matrix_world; q=[]
        for i,n in enumerate(mp):
            if r[i] is None: q.append(q[5].copy()); continue
            d=(Y@((w@arm.pose.bones[n].matrix).to_quaternion()))@r[i].inverted(); q.append((d@A[i]).normalized())
        rows.append(((Y@(w@arm.pose.bones[mp[0]].head)-h[0])/hh,q))
    return rows
def add(name,rows,fps,loop):
    for i in range(1,len(rows)):
        for j in range(len(B)):
            if rows[i][1][j].dot(rows[i-1][1][j])<0: rows[i][1][j].negate()
    clips.append((name,fps,loop,rows)); print('CLIP',name,len(rows),fps,[round(x,2) for x in rows[0][0]],[round(x,2) for x in rows[-1][0]])
def ual(f,mp,want):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f); arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]; ad=arm.animation_data or arm.animation_data_create()
    for t in ad.nla_tracks: t.mute=True
    for n,o in want.items():
        a=bpy.data.actions[n]; ad.action=a
        if a.slots: ad.action_slot=a.slots[0]
        lp=n.endswith('_Loop'); f0,f1=int(a.frame_range[0]),int(a.frame_range[1]); add(o,grab(arm,MAPS[mp],list(range(f0,f1+(0 if lp else 1)))),24,lp)
ual(ual1,'ual1',{'Idle_Loop':'idle','Walk_Loop':'walk','Jog_Fwd_Loop':'jog','Sprint_Loop':'sprint','Death01':'death1','Hit_Chest':'hitchest','Hit_Head':'hithead','Roll':'roll','Pistol_Idle_Loop':'pistol','Crouch_Idle_Loop':'crouch'})
ual(ual2,'ual2',{'Zombie_Walk_Fwd_Loop':'zwalk','Zombie_Idle_Loop':'zidle','Zombie_Scratch':'zscratch','Hit_Knockback':'knock','LayToIdle':'getup'})
def fbx(f):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.wm.fbx_import(filepath=f); upd(); return [o for o in bpy.data.objects if o.type=='ARMATURE'][0]
def cyc(rows):
    J=[15,19,16,20,1,8,12]; n=len(rows); best=(9e9,0,0); an=lambda a,b:sum(rows[a][1][j].rotation_difference(rows[b][1][j]).angle**2 for j in J)
    if n<34: return 0,n-1
    for p in range(22,min(52,n-7)):
        for i in range(5,n-p):
            e=(an(i,i+p)+an(i-3,i+p-3))*(1+.002*p)
            if e<best[0]: best=(e,i,p)
    return best[1],best[2]
for n in ('m_walk_drunk','m_walk_bruised','f_walk_injured','f_walk_drunk','m_run_injured','f_run_injured','m_walk_slow_01'):
    a=fbx(f'{rb}/{n}.max.fbx'); ac=a.animation_data.action; f0,f1=ac.frame_range; rows=grab(a,MAPS['bip'],list(range(int(f0),int(f1)+1))); t=np.arange(len(rows)); sx,sy=[np.polyfit(t,[r[0][i] for r in rows],1)[0] for i in(0,1)]; print('PR drift',n,round(sx,4),round(sy,4))
    rows=[(V((r[0].x-sx*i,r[0].y-sy*i,r[0].z)),r[1]) for i,r in enumerate(rows)]; s,p=cyc(rows); R=[]
    for k in range(p):
        c=rows[s+k]; u=k/p
        if u>.72 and s+k-p>=0: t=(u-.72)/.28; b=rows[s+k-p]; c=(c[0].lerp(b[0],t),[x.slerp(y,t) for x,y in zip(c[1],b[1])])
        R.append(c)
    m=sum((r[0] for r in R),V())/len(R); R=[(V((r[0].x-m.x,r[0].y-m.y,r[0].z)),r[1]) for r in R]; add(n,R,30,True)
a=fbx(dead+'/dead.FBX'); rows=grab(a,MAPS['bip'],list(range(80,125)),Q((0,0,1),math.radians(90))); o=rows[0][0]; add('death2',[(V((r[0].x-o.x,r[0].y-o.y,r[0].z)),r[1]) for r in rows],30,False)
with open(out,'wb') as f:
    f.write(b'ANI1'); f.write(struct.pack('<ii',len(clips),len(B)))
    for n,fps,lp,rows in clips:
        wstr(f,n,32); f.write(struct.pack('<iif',len(rows),int(lp),fps))
        for p,q in rows:
            f.write(struct.pack('<3f',*gv(p)))
            for x in q: f.write(struct.pack('<4f',*gq(x)))
print('DONE')
