import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from x3 import *
f,out=sys.argv[sys.argv.index('--')+1:]; p=px(bpy.data.images.load(f))[::-1][...,:3]; h,w=p.shape[:2]; L=p.min(2); sat=p.max(2)-L
def blur(a,r):
    for ax in (0,1):
        c=np.cumsum(np.pad(a,[(r+1,r) if i==ax else (0,0) for i in (0,1)],mode='edge'),axis=ax); a=(np.take(c,range(2*r+1,c.shape[ax]),ax)-np.take(c,range(0,c.shape[ax]-2*r-1),ax))/(2*r+1)
    return a
base=(L>.50)&(sat<.16)
# sky must be joined to the top edge: grow downward and sideways over a smaller copy
k=4; s=base[:h//k*k,:w//k*k].reshape(h//k,k,w//k,k).mean((1,3))>.45; m=np.zeros_like(s); m[0]=s[0]
for _ in range(4000):
    n=m.copy(); n[1:]|=m[:-1]; n[:-1]|=m[1:]; n[:,1:]|=m[:,:-1]; n[:,:-1]|=m[:,1:]; n&=s
    if (n==m).all(): break
    m=n
big=np.repeat(np.repeat(m,k,0),k,1); big=np.pad(big,((0,h-big.shape[0]),(0,w-big.shape[1]))).astype(np.float32); near=blur(big,14)>.02
ref=blur(np.where(big>0,L,0).astype(np.float32),24)/np.maximum(blur(big,24),1e-3) # brightness of the open sky close by
a=np.clip((L-ref*.62)/(ref*.28),0,1)*near*(1-np.clip((sat-.10)/.10,0,1)); a[int(h*.52):]=0; a=np.nan_to_num(a)
K=w/2439; X=np.arange(w)/K; Y=np.arange(h)[:,None]/K # roof edges and the pipe are as bright as the sky: cut them off by hand
def edge(pts,x0,x1): xs,ys=zip(*pts); e=np.interp(X,xs,ys); a[(Y>e[None])&(X>=x0)[None]&(X<x1)[None]]=0
edge([(1243,622),(1262,610),(1264,597),(1280,570),(1310,568),(1312,530),(1345,488),(1388,490),(1390,438),(1470,357),(1587,385),(1686,331),(1688,133),(1880,66),(2063,22),(2090,68),(2092,32),(2119,32),(2121,75),(2162,73),(2176,145),(2178,207),(2439,214)],1243,2440)
edge([(195,288),(300,294),(420,312),(560,342),(620,372)],195,620)
o=np.ones((h,w,4),np.float32); o[...,:3]=a[...,None]; save(mk('m',o[::-1],True),out+'/street1_sky.png'); print('PR',w,h,a.mean()); print('DONE sky')
