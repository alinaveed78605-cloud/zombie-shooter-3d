import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
# makes a street photo without the things that stand up on their own (they are drawn as cut-outs in front)
a=sys.argv[sys.argv.index('--')+1:]; O,name=a
CUT=[[(2500,1340),[(130,290,372),(180,94,427),(490,126,429),(588,120,402),(604,215,275)]],
 [(2500,1340),[(101,560,898),(121,433,899),(180,435,928),(206,436,928),(210,437,898),(590,452,890),(622,446,926),(692,450,926),(720,550,598)]],
 [(2500,1340),[(229,926,970),(250,924,972),(608,912,990),(617,911,993)]],
 [(2500,1340),[(214,1290,1334),(225,1281,1343),(655,1281,1368),(684,1278,1378)]],
 [(1400,1540),[(129,320,400),(150,290,480),(168,212,560),(200,190,680),(228,186,736),(300,182,744),(400,120,790),(480,90,820),(560,190,740)]]]
P=px(bpy.data.images.load(f'{O}/{name}.jpg'))[::-1].copy(); h,w=P.shape[:2]; Q=P.copy(); t=[]
rng=np.random.RandomState(3)
for (ox,oy),rows in CUT:
    R=[(oy+y/3,ox+l/3,ox+r/3) for y,l,r in rows]; t.append(f'{len(R)}'); t+=[f'{(x/w-.5)*200:.4f} {(x2/w-.5)*200:.4f} {(.5-y/h)*124:.4f}' for y,x,x2 in R]
M=np.zeros((h,w),bool)
for (ox,oy),rows in CUT:
    ys=[oy+r[0]/3 for r in rows]
    for y in range(int(ys[0])-4,int(ys[-1])+6):
        l=np.interp(y,ys,[ox+r[1]/3 for r in rows]); r=np.interp(y,ys,[ox+r[2]/3 for r in rows]); M[y,int(l)-5:int(r)+7]=True
for y in np.where(M.any(1))[0]:
    m=M[y]; e=np.flatnonzero(np.diff(np.concatenate([[0],m.astype(int),[0]])))
    for l,r in zip(e[::2],e[1::2]):
        x=np.arange(l,r); n=r-l
        def side(start,step):
            free=[]; c=start
            while len(free)<n and 0<=c<w:
                if not m[c]: free.append(c)
                c+=step
            return np.array(free)
        L=side(l-1,-1)[x-l]; Rr=side(r,1)[r-1-x]; k=np.clip((x-l+.5)/n*1.6-.3,0,1)[:,None]; k=k*k*(3-2*k); Q[y,l:r]=P[y,L]*(1-k)+P[y,Rr]*k
save(mk('bg',Q[::-1]),f'{O}/{name}_bg.jpg',93); open(f'{O}/{name}_cut.txt','w').write(f'{len(CUT)}\n'+'\n'.join(t)+'\n')
save(mk('v',Q[1200:2000,1300:3150][::-1]),f'{O}/../cleanview.png'); print('DONE')
