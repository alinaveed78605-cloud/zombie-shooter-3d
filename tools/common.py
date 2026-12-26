import bpy,math,mathutils,sys,os,json
from mathutils import Vector as V, Matrix as M, Quaternion as Q
def upd(): bpy.context.view_layer.update()
class Rig:
    def __init__(s,arm): s.a=arm; s.pb=arm.pose.bones; s.mw=arm.matrix_world
    def head(s,n): return s.a.matrix_world@s.pb[n].head
    def rot(s,n,q,piv=None):
        p=piv or s.head(n); w=s.a.matrix_world; m=M.Translation(p)@q.to_matrix().to_4x4()@M.Translation(-p)@(w@s.pb[n].matrix); s.pb[n].matrix=w.inverted()@m; upd()
    def yaw(s,n,d): s.rot(n,Q((0,0,1),math.radians(d)))
    def aim(s,n,child,tgt):
        h=s.head(n); s.rot(n,(s.head(child)-h).rotation_difference(tgt-h))
    def ik(s,u,f,h,tgt,pole):
        A=s.head(u); l1=(s.head(f)-A).length; l2=(s.head(h)-s.head(f)).length; d=tgt-A; L=min(d.length,(l1+l2)*.995); dn=d.normalized()
        x=(l1*l1-l2*l2+L*L)/(2*L); y=math.sqrt(max(0,l1*l1-x*x)); pv=(pole-A); pv=(pv-dn*pv.dot(dn)).normalized(); s.aim(u,f,A+dn*x+pv*y); s.aim(f,h,A+dn*L)
def freeze(sc,arm,act,fr):
    ad=arm.animation_data or arm.animation_data_create()
    for t in ad.nla_tracks: t.mute=True
    ad.action=act
    if act.slots: ad.action_slot=act.slots[0]
    sc.frame_set(int(fr),subframe=fr-int(fr)); b={p.name:p.matrix_basis.copy() for p in arm.pose.bones}; ad.action=None
    for p in arm.pose.bones: p.matrix_basis=b[p.name]
    upd()
def stage(sc,rx,ry,samples):
    w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; b=w.node_tree.nodes['Background']; b.inputs[0].default_value=(.78,.88,1,1); b.inputs[1].default_value=.85
    r=sc.render; r.engine='CYCLES'; r.film_transparent=True; r.resolution_x=rx; r.resolution_y=ry; r.image_settings.file_format='PNG'; r.image_settings.color_mode='RGBA'; sc.cycles.samples=samples; sc.cycles.use_denoising=False; sc.view_settings.view_transform='Standard'; r.use_persistent_data=True
    cd=bpy.data.cameras.new('c'); co=bpy.data.objects.new('c',cd); sc.collection.objects.link(co); sc.camera=co; cd.clip_start=.01; cd.clip_end=100
    return co,cd
def sun(sc,frm,e,col=(1,.95,.86)):
    l=bpy.data.lights.new('s','SUN'); l.energy=e; l.color=col; l.angle=.03; o=bpy.data.objects.new('s',l); o.rotation_euler=V(frm).to_track_quat('Z','Y').to_euler(); sc.collection.objects.link(o)
