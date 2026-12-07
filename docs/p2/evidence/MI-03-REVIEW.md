# MI-03 reviewed: MI-03's measure on three interpolators, and the same measure higher in the band

**2026-12-07, before MIC's code.** Development evidence for [MIC-INPUT.md](../MIC-INPUT.md) §5, not a test of WILDBAND's code: a simulation in numpy (2.5.5), outside the build.

**Method.** A tone at −6 dBFS, generated at the writer's rate, read at the reader's with the ratio 200 ppm fast (the writer's clock), 32768 output samples. Three interpolators: a 4-point cubic Hermite; a 5-point Lagrange (4th order); a 64-tap Kaiser-windowed sinc (β 9), its cutoff 0.97 of the lower rate's Nyquist frequency. MI-03's measure: the energy within 24 bins of the tone over everything else from 20 Hz to 20 kHz (a Kaiser window, β 24). The tones: 997 Hz (MI-03's), then 5, 15 and 19 kHz (not in MI-03). The last line is the measure's floor: the tone generated at the reader's rate, with no conversion.

```
   997 Hz  44-> 48 kHz  hermite   89.6  lagrange5  133.6  kaiser-sinc64  113.9 dB
   997 Hz  44-> 96 kHz  hermite  107.7  lagrange5  146.7  kaiser-sinc64  127.3 dB
   997 Hz  48-> 44 kHz  hermite   91.8  lagrange5  137.3  kaiser-sinc64  105.8 dB
   997 Hz  48-> 96 kHz  hermite  144.7  lagrange5  172.3  kaiser-sinc64  138.4 dB
   997 Hz  96-> 44 kHz  hermite  109.9  lagrange5  167.4  kaiser-sinc64  109.1 dB
   997 Hz  96-> 48 kHz  hermite  127.7  lagrange5  179.7  kaiser-sinc64  110.9 dB
  5000 Hz  44-> 48 kHz  hermite   46.5  lagrange5   63.8  kaiser-sinc64  115.8 dB
  5000 Hz  44-> 96 kHz  hermite   66.2  lagrange5   77.5  kaiser-sinc64  127.4 dB
  5000 Hz  48-> 44 kHz  hermite   48.9  lagrange5   67.5  kaiser-sinc64  106.3 dB
  5000 Hz  48-> 96 kHz  hermite  103.6  lagrange5  103.1  kaiser-sinc64  138.3 dB
  5000 Hz  96-> 44 kHz  hermite   67.6  lagrange5   97.5  kaiser-sinc64  109.3 dB
  5000 Hz  96-> 48 kHz  hermite   85.8  lagrange5  109.8  kaiser-sinc64  110.9 dB
 15000 Hz  44-> 48 kHz  hermite   13.8  lagrange5   17.5  kaiser-sinc64  104.7 dB
 15000 Hz  44-> 96 kHz  hermite   57.7  lagrange5   41.6  kaiser-sinc64  136.3 dB
 15000 Hz  48-> 44 kHz  hermite   16.5  lagrange5   21.0  kaiser-sinc64  106.2 dB
 15000 Hz  48-> 96 kHz  hermite   82.4  lagrange5   61.2  kaiser-sinc64  148.2 dB
 15000 Hz  96-> 44 kHz  hermite   37.6  lagrange5   51.0  kaiser-sinc64  137.5 dB
 15000 Hz  96-> 48 kHz  hermite   60.6  lagrange5   65.0  kaiser-sinc64  132.9 dB
 19000 Hz  44-> 48 kHz  hermite   47.6  lagrange5   25.4  kaiser-sinc64  125.4 dB
 19000 Hz  44-> 96 kHz  hermite   53.2  lagrange5   33.1  kaiser-sinc64  129.8 dB
 19000 Hz  48-> 44 kHz  hermite    8.7  lagrange5   11.0  kaiser-sinc64  101.9 dB
 19000 Hz  48-> 96 kHz  hermite   81.6  lagrange5   53.8  kaiser-sinc64  138.7 dB
 19000 Hz  96-> 44 kHz  hermite   30.5  lagrange5   40.1  kaiser-sinc64  108.3 dB
 19000 Hz  96-> 48 kHz  hermite   55.8  lagrange5   56.0  kaiser-sinc64  111.6 dB
measurement floor (the tone generated at the output rate, no conversion): 202.5 dB
```

## The script

```python
# MI-03 review: what common variable-ratio interpolators give on MI-03's measure (997 Hz at -6 dBFS; everything else, 20 Hz-20 kHz,
# relative to the tone), and the same measure at higher frequencies, which a single 997 Hz tone does not see. Development only.
import numpy as np
from numpy.fft import rfft
def tone(f, fs, n, ph=0.3): return 0.5 * np.sin(2*np.pi*f*np.arange(n)/fs + ph)
def hermite(x, pos):
    i = np.floor(pos).astype(int); t = pos - i
    xm1, x0, x1, x2 = x[i-1], x[i], x[i+1], x[i+2]
    c1 = 0.5*(x1-xm1); c2 = xm1 - 2.5*x0 + 2*x1 - 0.5*x2; c3 = 0.5*(x2-xm1) + 1.5*(x0-x1)
    return ((c3*t + c2)*t + c1)*t + x0
def lagrange5(x, pos):      # 4th order, points -2..2 around the nearest
    i = np.floor(pos).astype(int); t = pos - i; y = 0
    pts = range(-2, 3)
    for k in pts:
        w = np.ones_like(t)
        for m in pts:
            if m != k: w *= (t - m) / (k - m)
        y = y + w * x[i+k]
    return y
def sinc(x, pos, half=32, beta=9.0, cut=1.0):
    i = np.floor(pos).astype(int); t = pos - i; y = 0
    for k in range(-half+1, half+1):
        d = k - t
        w = np.i0(beta*np.sqrt(np.clip(1-(d/half)**2, 0, None))) / np.i0(beta)
        y = y + x[i+k] * cut*np.sinc(cut*d) * w
    return y
def measure(y, fs, f):
    n = len(y); w = np.kaiser(n, 24.0)      # sidelobes far below the figures measured
    p = np.abs(rfft(y*w))**2; fr = np.arange(len(p))*fs/n
    near = np.abs(fr - f) <= 24*fs/n
    band = (fr >= 20) & (fr <= 20000)
    return 10*np.log10(p[near].sum() / max(p[band & ~near].sum(), 1e-300))
rates = [44100, 48000, 96000]
for f in [997.0, 5000.0, 15000.0, 19000.0]:
    for fin in rates:
        for fout in rates:
            if fin == fout: continue
            r = fin/fout * (1 + 200e-6); n = 1 << 15
            x = tone(f, fin, int(n*r) + 200)
            pos = 100 + np.arange(n)*r
            res = [measure(m(x, pos), fout, f) for m in (hermite, lagrange5)]
            res.append(measure(sinc(x, pos, cut=min(1.0, 1/r)*0.97), fout, f))
            print("%6.0f Hz %3.0f->%3.0f kHz  hermite %6.1f  lagrange5 %6.1f  kaiser-sinc64 %6.1f dB" % (f, fin/1000, fout/1000, *res))

print("measurement floor (the tone generated at the output rate, no conversion): %.1f dB" % measure(tone(997.0, 48000, 1 << 15), 48000, 997.0))
```
