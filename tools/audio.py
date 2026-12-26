import sys,wave,numpy as np
a=sys.argv[sys.argv.index('--')+1:]; src,out=a
def load(p):
    w=wave.open(p); x=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,w.getnchannels()).astype(np.float32)/32768; return x,w.getframerate()
def save(n,x,sr):
    x=x/max(1e-6,np.abs(x).max())*.92; x=(x*32767).astype(np.int16); w=wave.open(out+'/'+n+'.wav','wb'); w.setnchannels(1 if x.ndim==1 else x.shape[1]); w.setsampwidth(2); w.setframerate(sr); w.writeframes(x.tobytes()); w.close()
def shots(n,ln,mx):
    x,sr=load(f'{src}/{n}.wav'); m=np.abs(x).max(1); b=sr//200; e=m[:len(m)//b*b].reshape(-1,b).max(1); th=e.max()*.45; on=[]; last=-999
    for i,v in enumerate(e):
        if v>th and i-last>60: on.append(i)
        if v>th: last=i
    print('ONSETS',n,[round(i/200,2) for i in on]); r=[]
    for i in on[:mx]:
        s=max(0,i*b-b); y=x[s:s+int(ln*sr)].copy(); k=len(y); y*=np.minimum(1,(np.linspace(1,0,k)*1.6))[:,None]**1.5; r.append(y)
    return r,sr
r,sr=shots('sks',.6,3)
for i,y in enumerate(r): save(f'rifle{i}',y,sr)
r,sr=shots('shotty',.7,1); save('shotgun',r[0],sr)
r,sr=shots('mosin',1.1,1); y=r[0]; 
rng=np.random.default_rng(4); S=44100
def env(n,d): return np.exp(-np.arange(n)/S/d)
def lp(x,k):
    c=np.cumsum(np.concatenate([np.zeros(k),x])); return (c[k:]-c[:-k])/k
n=int(1.8*S); no=rng.normal(size=n); boom=lp(lp(no,60),60)*env(n,.45)*9+lp(no,8)*env(n,.09)*1.2+np.sin(2*np.pi*np.cumsum(70*np.exp(-np.arange(n)/S*2.2)+28)/S)*env(n,.5)*1.3; save('explosion',np.tanh(boom*1.4),S)
def click(f,d,g=1): n=int(.09*S); return (rng.normal(size=n)*env(n,d)+np.sin(2*np.pi*f*np.arange(n)/S)*env(n,d*1.6)*.7)*g
def place(L,ev):
    x=np.zeros(int(L*S))
    for t,y in ev: i=int(t*S); y=y[:len(x)-i]; x[i:i+len(y)]+=y
    return x
save('reload',place(1.3,[(.05,click(900,.006)),(.13,click(420,.012,.8)),(.62,click(520,.012)),(.70,click(1300,.005,.8)),(1.02,click(1900,.006)),(1.12,click(1100,.01,1.1))]),S)
save('empty',click(1700,.005),S); save('swap',place(.3,[(0,click(700,.01)),(.12,click(1200,.007))]),S)
n=int(.12*S); save('step',lp(rng.normal(size=n),14)*env(n,.022),S)
n=int(.22*S); save('hit',np.tanh(lp(rng.normal(size=n),24)*env(n,.03)*7+np.sin(2*np.pi*95*np.arange(n)/S)*env(n,.04)),S)
n=int(.3*S); q=lp(rng.normal(size=n),5); save('head',np.tanh(q*env(n,.035)*3+lp(rng.normal(size=n),40)*env(n,.09)*9),S)
n=int(.42*S); t=np.arange(n)/S; f=150-60*t/.42; ph=2*np.pi*np.cumsum(f)/S; g=sum(np.sin(k*ph)*w for k,w in((1,1),(2,.8),(3,.7),(4,.5),(5,.45),(7,.25))); save('hurt',np.tanh((g*.6+lp(rng.normal(size=n),6)*.9)*np.sin(np.pi*t/.42)**.6),S)
n=int(.5*S); t=np.arange(n)/S; save('pickup',(np.sin(2*np.pi*660*t)*(t<.12)+np.sin(2*np.pi*990*t)*(t>=.12))*np.exp(-t*7),S)
n=int(2.6*S); t=np.arange(n)/S; save('wave',np.tanh(sum(np.sin(2*np.pi*f*t+np.sin(2*np.pi*5*t)*.15) for f in(55,82.5,110,116.5,165))*np.minimum(t*6,1)*np.exp(-t*1.4)),S)
# music: tense 100bpm loop, 16 bars
bt=.6; L=bt*64; n=int(L*S); t=np.arange(n)/S; m=np.zeros(n)
for f,g in((55,.5),(55.4,.4),(110.3,.16),(164.6,.07)): f=round(f*L)/L; m+=np.sin(2*np.pi*f*t)*g*(1+.3*np.sin(2*np.pi*t/L*4))
def add(at,y,g):
    i=int(at*S)%n; k=np.arange(i,i+len(y))%n; m[k]+=y*g
kn=int(.35*S); kick=np.sin(2*np.pi*np.cumsum(120*np.exp(-np.arange(kn)/S*28)+42)/S)*env(kn,.11); hn=int(.06*S); hat=np.diff(rng.normal(size=hn+1))*env(hn,.012); sn=int(.4*S); tom=np.sin(2*np.pi*np.cumsum(90*np.exp(-np.arange(sn)/S*9)+58)/S)*env(sn,.14)
notes=[55,55,65.41,55,55,58.27,51.91,55]
for b in range(64):
    bar=b//4; add(b*bt,kick,.95 if b%4 in(0,2) else .45); add((b+.5)*bt,hat,.10); add((b+.25)*bt,hat,.05); add((b+.75)*bt,hat,.06)
    if b%4==3: add((b+.5)*bt,tom,.7); add((b+.75)*bt,tom,.5)
    for h in range(2):
        bn=int(.28*S); f=notes[(bar%8)]*(2 if (b+h)%8==7 else 1); tt=np.arange(bn)/S; y=sum(np.sin(2*np.pi*f*k*tt)/k*np.exp(-tt*k*3.2) for k in range(1,9)); add((b+h*.5)*bt,np.tanh(y*1.4)*env(bn,.13),.34)
for bar,f in((4,220),(6,207.65),(8,220),(10,233.08),(12,261.63),(13,246.94),(14,233.08),(15,207.65)):
    vn=int(bt*4*S); tt=np.arange(vn)/S; y=sum(np.sin(2*np.pi*f*d*tt+.4*np.sin(2*np.pi*4.6*tt)) for d in(1,1.004,.5))*np.sin(np.pi*tt/(bt*4))**.8; add(bar*4*bt,y,.075)
save('music',np.tanh(m*.7),S)
