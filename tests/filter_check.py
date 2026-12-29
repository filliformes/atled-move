# compares the discrete VCF with the analogue transfer function of docs/delta-research.md
import sys,numpy as np
g=.2128; worst={}
for L in open(sys.argv[1]):
    a=np.array(L.split(),float); bp,cut,res,fc,K,kb=a[:6]; h=a[6:]
    H=np.fft.rfft(h); f=np.fft.rfftfreq(len(h),1/88200.); m=(f>15)&(f<16000); s=1j*f[m]/fc
    D=(s+1)**4-K*(s**3+2*s**2+2*s-g)
    A=(kb*(s**3+2*s*s+2*s-g) if bp else g)/D
    d=20*np.log10(abs(H[m])/abs(A)); fm=f[m]; w=20*np.log10(abs(A)/abs(A).max())>-50
    pk=fm[abs(H[m]).argmax()]; pa=fm[abs(A).argmax()]
    print(f"{'BP' if bp else 'LP'} cut {cut:4} res {res:3} pole {fc:7.0f}  peak {pk:6.0f}/{pa:6.0f} Hz  peak gain {20*np.log10(abs(H[m]).max()):6.1f}/{20*np.log10(abs(A).max()):6.1f} dB  err<8k {abs(d[w&(fm<8000)]).max():.2f}  err<16k {abs(d[w]).max():.2f} dB")
