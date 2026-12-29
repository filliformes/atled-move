import sys,numpy as np
def rd(f): return np.fromfile(sys.argv[1]+'/'+f,np.float32)[::2]
sr=44100
def f0(x,lo,hi):
    n=len(x);X=abs(np.fft.rfft(x*np.hanning(n),8*n));f=np.fft.rfftfreq(8*n,1/sr);m=(f>lo)&(f<hi);return f[m][X[m].argmax()]
print('-- tuning (8 foot square), cents from equal temperament')
for n in (36,45,48,54,59,69,84):
    x=rd(f'n{n}.f32')[int(.5*sr):int(2.4*sr)];t=440*2**((n-69)/12);print(n,round(1200*np.log2(f0(x,t*.9,t*1.1)/t),1),end='  ')
print('\n-- aliasing: strongest line not on a harmonic, dB below the fundamental')
for n in (84,96):
    x=rd(f'a{n}.f32')[int(.5*sr):int(2.4*sr)];X=20*np.log10(abs(np.fft.rfft(x*np.blackman(len(x))))+1e-9);f=np.fft.rfftfreq(len(x),1/sr)
    b=440*2**((n-69)/12);b=f0(x,b*.45,b*1.1);h=abs(f/b*2-np.round(f/b*2))*b/2;X-=X.max();print(n,round(b,1),round(X[(h>12)&(f>30)].max(),1))
