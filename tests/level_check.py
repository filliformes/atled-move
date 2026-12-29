import sys,numpy as np
W=sys.argv[1]+'/';sr=44100;k=3.9*.102
r=lambda f:np.fromfile(W+f,np.float32)[::2]
pp=lambda x:np.percentile(x,99.95)-np.percentile(x,.05)
print('service manual target 0.8 Vpp: synth EG %.2f, synth gate %.2f, strings %.2f'%tuple(pp(r(f)[sr:])/k for f in('l_syn.f32','l_gate.f32','l_str.f32')),'| target 3 Vpp noise (6 sigma): %.2f'%(6*r('l_noi.f32')[sr:].std()/k))
#x=r('l_ring.f32')[sr:sr+4000];X=abs(np.fft.rfft(x*np.hanning(4000),65536));f=np.fft.rfftfreq(65536,1/sr);m=f>700;print('ring at mid cutoff, reso 10: %.0f Hz (manual: 1 kHz)'%f[m][X[m].argmax()])
def env(x):
    n=int(sr*.01);return np.array([np.sqrt((x[i:i+n]**2).mean()) for i in range(0,len(x)-n,n//2)])
def tt(e,a,b,up,t0):
    e=e/e.max();i0=int(t0/.005);v=e[i0:];g=lambda q:np.argmax(v>=q) if up else np.argmax(v<=q);return (g(b)-g(a))*.005
for n,p,up,t0 in(('synth attack 10-90%','ea',1,.1),('synth decay to 37%','ed',0,.13),('synth release to 37%','er',0,1),('strings attack 10-90%','sa',1,.1),('strings release to 37%','sr',0,1)):
    print(f'{n:24s}',*[f"@{a}: {tt(env(r(f'{p}{a}.f32')),.1 if up else .95,.9 if up else .37,up,t0):.3f} s" for a in(0,5,10)])
