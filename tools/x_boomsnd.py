import aud,sys,wave,numpy as np
d,out=sys.argv[sys.argv.index('--')+1:]; R=48000; N=int(4.6*R); t=np.arange(N)/R
def get(f,at,gain):
    s=aud.Sound.file(d+'/'+f+'.mp3'); x=s.data(); sr=int(s.specs[0]); x=x if x.shape[1]==2 else np.repeat(x,2,1); x=x[int(at*sr):]; o=np.zeros((N,2))
    for c in (0,1): o[:,c]=np.interp(t*sr,np.arange(len(x)),x[:,c],right=0)
    return o/np.abs(o[:R]).max()*gain
def low(x,f):
    F=np.fft.rfft(x,axis=0); q=np.fft.rfftfreq(N,1/R)[:,None]; return np.fft.irfft(F/(1+(q/f)**4),N,axis=0)
tnt=get('tnt',2.165,1); mix=low(tnt,7000)*1.0+get('close',.095,1.15)+get('rub',0,1.0)
sub=np.sin(2*np.pi*np.cumsum(30+46*np.exp(-t*7))/R)*np.exp(-t/.42)*np.minimum(t*400,1); mix+=sub[:,None]*.75
mix*=(np.clip((4.6-t)/1.6,0,1)*np.minimum(t*3000,1))[:,None]; mix=np.tanh(mix*1.25); mix*=.97/np.abs(mix).max()
w=wave.open(out,'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(R); w.writeframes((mix*32767).astype('<i2').tobytes()); w.close()
print('SND',' '.join('%02d'%int(100*np.sqrt((mix[i:i+R//5]**2).mean())) for i in range(0,N-R//5+1,R//5)))
