import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
pano,yaw,out,fx=sys.argv[sys.argv.index('--')+1:]; yaw=float(yaw); bpy.ops.wm.read_factory_settings(use_empty=True)
P=px(bpy.data.images.load(pano))[::-1][...,:3].copy(); h,w=P.shape[:2]; HL,VL=100,62
c0=int(round(((yaw/360+.5)%1)*w)); n=int(w*HL/360); cols=np.arange(c0-n,c0+n)%w; r0=int(h*(90-VL)/180); r1=int(h*(90+VL)/180); C=P[r0:r1][:,cols]; o=np.ones((*C.shape[:2],4),np.float32); o[...,:3]=C; save(mk('p',o[::-1]),out+'/street1.jpg',93)
S=P[::16,::16]**2.2; hh,ww=S.shape[:2]; lat=(.5-(np.arange(hh)+.5)/hh)*math.pi; lon=((np.arange(ww)+.5)/ww-.5)*2*math.pi-math.radians(yaw); la,lo=np.meshgrid(lat,lon,indexing='ij'); D=np.stack([np.cos(la)*np.sin(lo),np.sin(la),-np.cos(la)*np.cos(lo)],-1); wt=np.cos(la); A=[]
for d in((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)): k=np.clip(D@np.array(d),0,1)*wt; A.append((S*k[...,None]).sum((0,1))/k.sum())
open(out+'/street1.txt','w').write('%g %g\n'%(HL,VL)+'\n'.join('%.4f %.4f %.4f'%tuple(a) for a in A)+'\n'); print('PR amb',[tuple(round(float(x),3) for x in a) for a in A])
W_,H_=1024,2048; gx=np.linspace(-8,8,W_)[None]*np.ones((H_,1)); gz=np.linspace(1,33,H_)[:,None]*np.ones((1,W_))
def noise(X,Y,s,seed):
    G=np.random.default_rng(seed).random((256,256),dtype=np.float32); o=0; amp=1; tot=0
    for q in range(6):
        x=X*s*2**q; y=Y*s*2**q; i=np.floor(x).astype(int); j=np.floor(y).astype(int); fx=x-i; fy=y-j; fx=fx*fx*(3-2*fx); fy=fy*fy*(3-2*fy); o=o+amp*((G[j%256,i%256]*(1-fx)+G[j%256,(i+1)%256]*fx)*(1-fy)+(G[(j+1)%256,i%256]*(1-fx)+G[(j+1)%256,(i+1)%256]*fx)*fy); tot+=amp; amp*=.55
    return o/tot
n1=noise(gx+50,gz+50,1.7,1); n2=noise(gx+20,gz+90,.45,10); f=noise(gx+7,gz+3,7,6); bl=np.zeros_like(gx)
for x,z,r in [(1.2,7.4,.8),(-1.5,10.5,1.1),(.6,14,1.3),(-2.2,6.1,.5),(2.4,17,1.4),(-.4,20,1.5)]: d=np.hypot(gx-x,(gz-z)*.75)/r; bl=np.maximum(bl,np.clip((1.02-d+(n1-.5)*2.1+(f-.5)*.6)*4,0,1)*np.clip((1.6-d)*3,0,1))
sm=np.clip((.2-np.abs(gx+1.5-.35*np.sin(gz*.8))+(n1-.5)*.4+(f-.5)*.3)*9,0,1)*((gz>10.5)&(gz<16)); bl=np.maximum(bl,sm*.7); gr=np.clip((n2-.45)*3,0,1)*.32
a=bl*.93+(1-bl*.93)*gr; col=(np.array([.045,.004,.003])**(1/2.2))[None,None]*(bl*.93)[...,None]; col=col/np.maximum(a,1e-4)[...,None]; o=np.zeros((H_,W_,4),np.float32); o[...,:3]=np.clip(col,0,1); o[...,3]=a; save(mk('d',o[::-1]),out+'/street1_marks.png')
for n in ('Flame02/Flame02_16x4','Explosion01/Explosion01_5x5','Explosion02/Explosion02_5x5','WispySmoke01/WispySmoke01_8x8','FireBall03/FireBall03_8x8'):
    i=bpy.data.images.load(f'{fx}/{n}.tga'); p=px(i).copy(); print('PR',n,i.size[:],p[...,3].min(),p[...,3].max()); save(mk('f',p),out+'/fx_'+n.split('/')[1].split('_')[0]+'.png')
print('DONE env')
