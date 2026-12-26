import aud,sys,wave,numpy as np
d,out=sys.argv[sys.argv.index('--')+1:]; R=44100; PASS=5.5; LEN=16.0; N=int(LEN*R)
def get(f,at,gain):
    s=aud.Sound.file(d+'/'+f+'.mp3'); x=s.data(); assert int(s.specs[0])==R; x=x if x.shape[1]==2 else np.repeat(x,2,1); o=np.zeros((N,2),np.float32); a=int((at-PASS)*R); src=np.arange(N)+a; ok=(src>=0)&(src<len(x)); o[ok]=x[src[ok]]; return o/np.sqrt((o[int((PASS-1)*R):int((PASS+3)*R)]**2).mean())*gain
t=np.arange(N)/R-PASS
mix=get('lr',9.5,.55)+get('f15',8.6,.42)+get('jet',4.2,.42)
rng=np.random.default_rng(3); n=rng.standard_normal((N,2)); F=np.fft.rfft(n,axis=0); f=np.fft.rfftfreq(N,1/R)[:,None]; F*=np.exp(-((f-62)/34)**2); low=np.fft.irfft(F,N,axis=0); low/=low.std() # deep thunder felt in the chest
env=np.where(t<0,np.exp(t/.55),np.exp(-t/2.6)); mix+=low*env[:,None]*.38
cr=rng.random(N)<(11/R); k=np.zeros(N); k[cr]=rng.uniform(.4,1,cr.sum())*np.sign(rng.standard_normal(cr.sum())); h=np.exp(-np.arange(1800)/260.)*np.sin(np.arange(1800)/R*2*np.pi*150); k=np.convolve(k,h)[:N]; mix+=(k*np.where((t>.1)&(t<5),np.exp(-t/2.),0)*.9)[:,None] # afterburner crackle
g=np.where(t<0,.22+.78*np.exp(t/1.5),1.)*np.clip((t+PASS)/.8,0,1)*np.clip((LEN-PASS-t)/4.5,0,1); mix*=g[:,None]; mix=np.tanh(mix*1.15/np.percentile(np.abs(mix),99.7))*.93
w=wave.open(out,'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(R); w.writeframes((mix*32767).astype('<i2').tobytes()); w.close()
print('SND',' '.join('%02d'%int(100*np.sqrt((mix[i:i+R//2]**2).mean())) for i in range(0,N-R//2+1,R//2)))
