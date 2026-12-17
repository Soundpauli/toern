"""Render S1–S5 from oscillators and noise. Requires NumPy and SciPy."""
from pathlib import Path
import wave
import numpy as np
from numpy import exp, sin, pi
from scipy import signal

ROOT = Path(__file__).resolve().parents[1] / "SD-CARD-CONTENT" / "kits"
SR = 44100
TAU = 2*pi
C = 261.625565


def clock(duration):
    return np.arange(round(duration*SR))/SR


def band(x, lo, hi):
    return signal.sosfilt(signal.butter(3, [lo, hi], 'bandpass', fs=SR, output='sos'), x)


def noise(t, lo, hi):
    x = band(rng.standard_normal(len(t)), lo, hi)
    return x / x.std()


def space(x, seconds, wet, low=380):
    # Sparse early reflections and a diffuse, dark mono tail.
    t = clock(seconds)
    ir = noise(t, low, 5700)*exp(-6*t/seconds)
    ir[t < .012] = 0
    ir /= np.linalg.norm(ir)
    return x + wet*signal.fftconvolve(x, ir)[:len(x)]


def save(ch, x, peak, low, fade=.00025):
    x = band(x, low, 18000)
    x *= np.minimum(1, clock(len(x)/SR)/fade)
    n = min(len(x)//4, int(SR*.045))
    x[-n:] *= np.cos(np.linspace(0, pi/2, n))**2
    # Velvet's backbeat trails the grid by 11 ms, with hats halfway behind it.
    if k == 1 and ch in (2, 3):
        x = np.pad(x, (round(SR*(.011 if ch == 2 else .005)), 0))
    x *= peak*32767/np.max(abs(x))
    pcm = np.rint(x + rng.random(len(x)) - rng.random(len(x))).astype('<i2')
    pcm[0] = pcm[-1] = 0
    folder = ROOT / str(11+k)
    folder.mkdir(exist_ok=True, parents=True)
    with wave.open(str(folder / f'{ch}.wav'), 'wb') as wav:
        wav.setparams((1, 2, SR, len(x), 'NONE', 'PCM'))
        wav.writeframes(pcm.tobytes())


def drums():
    hz, decay, sweep, drive, snap = [
        (48.99, .112, 145, 2.2, .18), (43.65, .166, 82, 1.65, .10),
        (55, .077, 180, 1.8, .26), (51.91, .104, 120, 1.5, .15),
        (46.25, .143, 59, 1.15, .043)
    ][k]
    t = clock(decay*6)
    p = TAU*(hz*t + sweep*.014*(1-exp(-t/.014)) + .61*(1-exp(-t/.0013)))
    body = sin(p) + .21*sin(2*p+.4)*exp(-t/.052)
    hit = noise(t, 1250, 7700)*exp(-t/.003)
    kick = np.tanh(drive*body*exp(-t/decay) + snap*hit)
    if k == 0:
        kick = space(kick, .32, .12, 100)
    save(1, kick, .83, 24)

    t = clock(.66)
    f = [184, 164, 207, 195, 146][k]
    tone = sin(TAU*(f*t + .84*(1-exp(-t/.009))))
    tone += .44*sin(TAU*f*1.68*t)*exp(-t/.036)
    wires = noise(t, 1300, [9800, 7400, 13600, 10400, 5900][k])
    clap = noise(t, 820, 2020)
    bursts = sum((t >= a)*exp(-np.maximum(t-a, 0)/.007) for a in [0, .009, .019, .031])
    shell = [.65, .7, 1.1, .32, .52][k]*tone*exp(-t/.058)
    air = wires*(.35+.25*exp(-t/.012))*exp(-t/[.062,.085,.064,.071,.11][k])
    x = shell + air + [.29,.21,.08,.51,.19][k]*clap*bursts
    save(2, space(np.tanh(x*1.56), .36, [.11,.09,.07,.17,.35][k]), .71, 105)

    for ch in [3, 4]:
        short = ch == 3
        t = clock(.19 if short else .76)
        # Inharmonic cymbal modes, stick transient, and two noise bands.
        modes = [3511, 4691, 5363, 6251, 7963, 9263, 11551, 12821]
        metal = sum(sin(TAU*f*rng.uniform(.91, 1.08)*t+rng.random()*TAU)
                    *exp(-t/rng.uniform(.06, .3)) for f in modes)/2
        x = [.55,.25,.34,.49,.16][k]*metal + noise(t, 6550, 15700)
        x += .43*noise(t, 3250, 7400)*exp(-t/.035)
        tau = ([.021,.031,.015,.022,.032] if short else [.109,.085,.072,.118,.15])[k]
        env = exp(-t/tau)
        if not short:
            env *= (1-.52*exp(-t/.019))*(1+.12*sin(2*pi*27*t))
        save(ch, np.tanh(.67*x)*env, .355 if short else .38, 3750, .00035 if short else .002)

    t = clock(.55)
    f = [370, 495, 232, 754, 523.25][k]
    ratios = [[1,1.52,2.4], [1,1.8,3.54], [1,1.67,2.1], [1,1.32,2.5], [1,2.01,4.12]][k]
    p = TAU*(f*t + [.33,.07,.89,.24,.02][k]*(1-exp(-t/.006)))
    x = sum(sin(r*p)*exp(-t*r/[.067,.037,.082,.043,.125][k])/r for r in ratios)
    x += .37*noise(t, 1250, 7250)*exp(-t/.008)
    save(5, space(np.tanh(x), .28, .17), .48, 140)


def analog(p, t, cutoff, decay, width=0):
    # Harmonic-domain filter envelope and optional pulse-width modulation.
    x = 0
    for h in range(1, 29):
        level = (1 + (h/cutoff)**4)**(-.5) * (.18 + .82*exp(-t*h/decay))
        if width:
            level *= np.sin(pi*h*(width + .055*sin(TAU*.83*t)))
        x += level*sin(h*p)/h
    return x


def synths():
    t = clock(.91)
    p = TAU*(C/4*t + .052*(1-exp(-t/.009)))
    if k == 0:  # Saturated resonant pluck
        x = analog(p,t,16,.22) + .46*sin(6*p+2*sin(p))*exp(-t/.051)
    elif k == 1:  # Sliding sub
        x = sin(p+.94*exp(-t/.023)) + .24*sin(2*p) + .11*sin(3*p)
    elif k == 2:  # Moving upper saw pair above a phase-stable fundamental
        x = .76*sin(p) + .45*sum(analog(2*p*r,t,13,.83) for r in [.986,1.014])
    elif k == 3:
        x = sin(p + 2.1*exp(-t/.068)*sin(2*p)) + .31*sin(2*p)
    else:
        x = analog(p,t,4,.77,.38) + .34*sin(2.003*p)
    x = np.tanh(1.42*x)*exp(-t/[.112,.207,.158,.121,.216][k])
    save(6, x, .59, 28, .004)

    t = clock(1.52)
    p = TAU*C*t
    if k in (0, 3):
        x = sum(analog(p*r, t, 19, .41, .32 if k == 3 else 0) for r in [.996,1.004])
        x += .42*sin(2*p + 1.6*exp(-t/.11)*sin(3*p))
    else:
        ratio, index = [(0,0), (1,2.5), (3,3.3), (0,0), (2.007,2.1)][k]
        mod = index*exp(-t/.142)*sin(p*ratio+.32*sin(4*p)*exp(-t/.034))
        x = sin(p+mod)+.31*sin(2.003*p+.81*mod)+.13*sin(6.99*p)*exp(-t/.091)
    x *= exp(-t/[.106,.36,.158,.16,.41][k])
    # A sampled repeat changes speed with pitch. Keep the keys dry of rhythmic echoes.
    save(7, space(x, .48, .135), .46, 118, .002)

    t = clock(1.83)
    x = np.zeros_like(t)
    for i, semi in enumerate([0, 7, 10, 14, 15]):  # Open Cm9, C3 at the bottom
        p = TAU*C/2*2**(semi/12)*t + i*1.47
        if k in (1, 4):
            tone = sin(p + 1.1*sin(2.001*p)*exp(-t/.16)) + .34*sin(p*1.005)
        else:
            tone = sum(analog(p*r,t,[9,0,6,12,0][k],1.2,.39) for r in [.994,1.006])
        x += tone*[.83,.56,.81,.62,.75][i]
    x *= exp(-t/[.19,.46,.32,.26,.65][k])
    save(8, space(x,.73,.23), [.48,.53,.48,.56,.58][k], 96, [.005,.009,.038,.004,.088][k])



def character():
    # Override the defining voices of each production. All phases run at audio rate.
    t = clock(2.6)
    p = TAU*C*t
    def hit(ch, body, env, peak, low, attack=.001):
        x = body*env
        active = np.flatnonzero(abs(x) > np.max(abs(x))*.0003)
        save(ch, x[:active[-1]+int(.045*SR)], peak, low, attack)
    if k == 1:  # Dusty break, long 808 and a struck tine piano
        skin = sin(TAU*(162*t+.48*(1-exp(-t/.016)))) + .42*sin(TAU*273*t)
        hit(2, np.tanh(2.3*(skin*exp(-t/.038)+noise(t,800,5400)*exp(-t/.074))),
            exp(-t/.19), .72, 110)
        hit(3, noise(t,2400,8100)*(1+.5*sin(TAU*48*t)), exp(-t/.027), .34, 1600)
        hit(6, np.tanh(1.7*sin(p/4+.85*(1-exp(-t/.022)))), exp(-t/.49), .60, 25,.006)
        tine = sin(p+1.65*exp(-t/.17)*sin(2*p))+.19*sin(7.01*p)*exp(-t/.06)
        hit(7,tine*(1+.18*sin(TAU*4.8*t)),exp(-t/.58),.50,95,.002)
        chord = sum(sin(p*r+.55*sin(2*p*r)*exp(-t/.24)) for r in
                    2**(np.array([-12,-5,-2,3,7])/12))
        hit(8,chord*(1+.16*sin(TAU*4.8*t)),exp(-t/.54),.51,120,.014)
    elif k == 2:  # Cut break transients and sustained, moving Reese bass
        crack = noise(t,1450,12000)*exp(-t/.038)+sin(TAU*224*t)*exp(-t/.072)
        room = np.roll(crack,round(.017*SR))*.42
        hit(2,np.tanh(2.8*(crack+room)),exp(-t/.11),.78,125)
        hit(5,noise(t,560,7800)+sin(TAU*246*t),exp(-t/.031),.5,340)
        reese = sum(sum(sin(h*p*r/4)/h for h in range(1,32)) for r in [.976,1.024])
        hit(6,.65*sin(p/4)+np.tanh(2*reese)*(.52+.28*sin(TAU*3*t)),exp(-t/.68),.65,29,.009)
        hit(7,sin(p+4*exp(-t/.087)*sin(1.5*p)),exp(-t/.097),.51,110)
        wash=sum(sin(p*r+.6*sin(p*r*2.002)) for r in 2**(np.array([0,7,10,14])/12))
        hit(8,wash,(1-exp(-t/.12))*exp(-t/.6),.5,180)
    elif k == 3:  # Warehouse techno, rumble kick and filtered dub stab
        core=sin(TAU*(48*t+2.7*(1-exp(-t/.018))))*exp(-t/.106)
        rumble=band(space(core,.6,.85,58),45,144)
        save(1,np.tanh(2.9*core)+.52*np.roll(rumble,int(.103*SR)),.84,27)
        # Short noise clap with three close transients, a hiss hat, a contact click.
        clap = noise(t, 780, 4100)
        bursts = sum(exp(-np.maximum(t-start,0)/.007)*(t>=start) for start in [0,.009,.021])
        save(2, np.tanh(.75*clap*(bursts+.48*exp(-t/.052))), .69, 180)
        hit(4, noise(t, 4200, 11500), exp(-t/.081), .38, 2500)
        hit(5, noise(t, 950, 5100), exp(-t/.012), .39, 320)
        hit(6, np.tanh(1.7*(sin(p/4)+.36*sin(p/2))), exp(-t/.096), .60, 28)
        # A low filtered pulse and a muted minor dub stab share the bass register.
        pulse = analog(p/2,t,5,.11,.32)
        hit(7, np.tanh(1.35*pulse), exp(-t/.062), .46, 105)
        stab = sum(analog(p*r,t,5,.18,.43) for r in 2**(np.array([-12,-5,3])/12))
        save(8, space(stab*exp(-t/.081),.39,.24), .49, 158,.006)
    else:  # Ambient instrument: felt mallet, brushed noise, droplets, bowed glass
        hit(1,sin(TAU*58*t)+.32*sin(TAU*94*t),exp(-t/.22),.65,30,.022)
        save(2,space(noise(t,480,3300)*exp(-t/.12),.65,.53),.43,280,.028)
        hit(3,noise(t,4100,8800),exp(-t/.087),.31,3300,.019)
        hit(4,noise(t,2300,7600),(1-exp(-t/.17))*exp(-t/.28),.32,1600)
        hit(5,sin(TAU*716*t+.66*exp(-t/.032)*sin(TAU*1977*t)),exp(-t/.23),.42,310)
        hit(6,sin(p/4)+.24*sin(p*.501),exp(-t/.63),.56,26,.074)
        bell=sum(sin(p*r)*exp(-t*r/.97)/r for r in [1,2.01,2.71,4.12])
        save(7,space(bell,.95,.51),.48,120,.013)
        glass=sum(sin(p*r*(1+detune)+.19*sin(TAU*.6*t)) for detune in [-.003,.003]
                  for r in 2**(np.array([-12,-5,2,3,10])/12))
        hit(8,glass,(1-exp(-t/.32))*exp(-t/1.12),.54,95)


if __name__ == '__main__':
    for k in range(5):
        rng = np.random.default_rng(202601+k)
        drums()
        synths()
        if k:
            character()
