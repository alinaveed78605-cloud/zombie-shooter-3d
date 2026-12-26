import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
# filmed fire (Mixkit clip 52284) -> looping sheet of 160 pictures, 16 x 10
a=sys.argv[sys.argv.index('--')+1:]; src,out=a[0],a[1]; NF,CF,W,H=160,24,192,340
import glob
F=[]
for f in sorted(glob.glob(src+'_*.png')):
    i=bpy.data.images.load(f); i.scale(W,H); F.append(px(i)[::-1,:,:3].copy()); bpy.data.images.remove(i)
F=np.stack(F); lum=F.max(3); print('INFO',F.shape)
side=lum[:,:, :10].mean((1,2))+lum[:,:,-10:].mean((1,2)); base=lum[:,-60:,40:-40].mean((1,2)); full=lum.mean((1,2))
best=None
for s in range(0,len(F)-NF-CF):
    e=slice(s,s+NF+CF); c=side[e].mean()*3+max(0,.2-base[e].min())*2+full[e].std()*1.5-full[e].mean()*.8
    if best is None or c<best[0]: best=(c,s)
s=best[1]; print('INFO start',s,best[0],'full',full[s:s+NF].min(),full[s:s+NF].max(),'base min',base[s:s+NF].min())
L=F[s:s+NF].copy()
for k in range(CF): t=(k+.5)/CF; t=t*t*(3-2*t); L[k]=np.maximum(F[s+NF+k]*np.sqrt(1-t),F[s+k]*np.sqrt(t)) # the end melts into the start
x=np.linspace(0,1,W); y=np.linspace(1,0,H); sm=lambda v:np.clip(v,0,1)**2*(3-2*np.clip(v,0,1))
fade=sm(x/.12)*sm((1-x)/.12)*(sm(y/.07)*sm((1-y)/.22))[:,None]
L=np.clip((L-.03)/.97,0,1); m=L.max(3); al=np.clip(m*1.05,0,1)*fade; c=L/np.maximum(m,1e-3)[...,None]
S=np.zeros((H*10,W*16,4),np.float32)
for k in range(NF): r,q=divmod(k,16); S[r*H:(r+1)*H,q*W:(q+1)*W,:3]=c[k]; S[r*H:(r+1)*H,q*W:(q+1)*W,3]=al[k]
save(mk('fire',S[::-1]),out); print('DONE',S.shape)
