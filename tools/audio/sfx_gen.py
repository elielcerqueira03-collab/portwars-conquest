"""Efeitos sonoros "maduros" do PortWars (44,1 kHz, mono 16 bits), sintetizados com numpy.

Substitui os bipes de onda quadrada de tools/gen_assets.py nos sons de combate. Usa camadas de:
- ruído filtrado com corte variável (lâmina cortando o ar, vento, fogo);
- parciais inarmônicos com decaimento próprio (metal, sino, gelo);
- grave com queda de afinação (pancada, boom);
- reverberação por convolução com uma resposta sintética.

Cada som de golpe/impacto sai em 3 variações (nome.wav, nome_v2.wav, nome_v3.wav) e o jogo
sorteia uma a cada vez, para não repetir.

    python tools/audio/sfx_gen.py            # gera tudo em assets/sfx
    python tools/audio/sfx_gen.py hit_cut    # só os nomes indicados
"""
import math
import sys
import wave
from pathlib import Path

import numpy as np

SR = 44100
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "sfx"


# ---------------------------------------------------------------- base
def tt(dur):
    return np.arange(int(SR * dur)) / SR


def noise(dur, rng, color="white"):
    n = rng.standard_normal(int(SR * dur))
    if color == "pink":
        f = np.fft.rfft(n)
        k = np.arange(len(f)); k[0] = 1
        n = np.fft.irfft(f / np.sqrt(k), len(n))
    elif color == "brown":
        n = np.cumsum(n); n -= np.linspace(n[0], n[-1], len(n))
    return n / (np.max(np.abs(n)) + 1e-9)


def svf(x, cutoff, q=0.7, mode="bp"):
    """Filtro de estado variável TPT (Zavalishin), estável em qualquer corte; cutoff escalar ou vetor."""
    cut = np.broadcast_to(np.asarray(cutoff, dtype=float), x.shape)
    g = np.tan(np.pi * np.clip(cut, 20, SR * 0.45) / SR)
    k = 1.0 / max(q, 0.05)
    a1 = 1.0 / (1.0 + g * (g + k))
    a2 = g * a1
    a3 = g * a2
    ic1 = ic2 = 0.0
    out = np.empty_like(x)
    sel = {"lp": 0, "bp": 1, "hp": 2}[mode]
    xs = x.tolist(); A1 = a1.tolist(); A2 = a2.tolist(); A3 = a3.tolist()
    for i in range(len(xs)):
        v3 = xs[i] - ic2
        v1 = A1[i] * ic1 + A2[i] * v3
        v2 = ic2 + A2[i] * ic1 + A3[i] * v3
        ic1 = 2 * v1 - ic1
        ic2 = 2 * v2 - ic2
        out[i] = v2 if sel == 0 else (v1 if sel == 1 else xs[i] - k * v1 - v2)
    return out


def env_exp(dur, attack=0.003, decay=0.2, n=None):
    t = tt(dur) if n is None else np.arange(n) / SR
    a = np.clip(t / max(attack, 1e-4), 0, 1)
    return a * np.exp(-np.maximum(t - attack, 0) / max(decay, 1e-4))


def bell(dur, peak=0.4, sharp=2.0):
    t = tt(dur) / dur
    return np.clip(np.sin(np.pi * np.clip(t, 0, 1) ** (math.log(0.5) / math.log(peak))) ** sharp, 0, 1)


def sweep_sine(f0, f1, dur, curve=3.0):
    t = tt(dur)
    fr = f1 + (f0 - f1) * np.exp(-t * curve / dur * 3)
    return np.sin(2 * np.pi * np.cumsum(fr) / SR)


def partials(freqs, decays, amps, dur, rng, detune=0.0):
    t = tt(dur)
    out = np.zeros_like(t)
    for f, d, a in zip(freqs, decays, amps):
        f *= 1 + rng.uniform(-detune, detune)
        out += a * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28)) * np.exp(-t / d)
    return out


def pad(x, dur):
    n = int(SR * dur)
    return np.pad(x, (0, max(0, n - len(x))))[:n] if len(x) < n else x[:n]


def mix(*layers):
    n = max(len(l) for l in layers)
    out = np.zeros(n)
    for l in layers:
        out[:len(l)] += l
    return out


def at(x, delay):
    return np.concatenate([np.zeros(int(SR * delay)), x])


def reverb(x, size=0.8, mix_=0.25, damp=3000, seed=7):
    rng = np.random.default_rng(seed)
    n = int(SR * size)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / (SR * size / 6.5))
    ir = svf(ir, damp, 0.5, "lp")
    ir[: int(SR * 0.012)] *= np.linspace(0, 1, int(SR * 0.012))
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
    m = len(x) + n
    nfft = 1 << (m - 1).bit_length()
    wet = np.fft.irfft(np.fft.rfft(x, nfft) * np.fft.rfft(ir, nfft), nfft)[:m]
    dry = np.pad(x, (0, n))
    return dry * (1 - mix_ * 0.4) + wet * mix_


def finish(x, peak=0.89, fade=0.02, trim=True):
    x = np.tanh(x / (np.max(np.abs(x)) + 1e-9) * 1.4) / np.tanh(1.4)
    if trim:   # corta o silêncio do fim
        a = np.abs(x)
        idx = np.nonzero(a > 0.002)[0]
        if len(idx):
            x = x[: idx[-1] + int(SR * 0.01)]
    k = min(len(x), int(SR * fade))
    x[-k:] *= np.linspace(1, 0, k)
    return x / (np.max(np.abs(x)) + 1e-9) * peak


def write(name, x):
    OUT.mkdir(parents=True, exist_ok=True)
    data = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(str(OUT / f"{name}.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(data.tobytes())


def pitch(x, k):
    """Muda a afinação (e a duração) por reamostragem: variações de um mesmo som."""
    idx = np.arange(0, len(x) - 1, k)
    return np.interp(idx, np.arange(len(x)), x)


# ---------------------------------------------------------------- camadas reutilizáveis
def whoosh(dur, f0, f1, f2, q=1.2, rng=None, peak=0.45, color="pink"):
    """Ar cortado: ruído com passa-banda que sobe (f0->f1) e cai (f1->f2) acompanhando a força."""
    n = noise(dur, rng, color)
    t = tt(dur) / dur
    cut = np.where(t < peak, f0 + (f1 - f0) * np.clip(t / peak, 0, 1) ** 1.5, f1 + (f2 - f1) * np.clip((t - peak) / (1 - peak), 0, 1) ** 0.7)
    return svf(n, cut, q, "bp") * bell(dur, peak, 1.6)


def thump(f0, f1, dur, rng, click=0.3):
    body = sweep_sine(f0, f1, dur, 4.0) * env_exp(dur, 0.002, dur / 3.5)
    c = svf(noise(0.02, rng), 2500, 0.8, "bp") * env_exp(0.02, 0.0005, 0.004)
    return mix(body, c * click)


def metal(base, dur, rng, bright=1.0, decay=0.35):
    ratios = [1.0, 2.76, 5.40, 8.93, 13.34, 3.9]
    freqs = [base * r for r in ratios]
    decs = [decay * k for k in (1.0, 0.7, 0.45, 0.3, 0.2, 0.55)]
    amps = [1.0, 0.7 * bright, 0.5 * bright, 0.32 * bright, 0.2 * bright, 0.4]
    ring = partials(freqs, decs, amps, dur, rng, 0.01)
    tr = svf(noise(0.03, rng), 4000, 0.7, "hp") * env_exp(0.03, 0.0003, 0.006)
    return mix(ring * 0.5, tr * 0.8)


def crackle(dur, rng, rate=900, hp=3000):
    n = int(SR * dur)
    x = np.zeros(n)
    k = int(rate * dur)
    pos = rng.integers(0, n, k)
    x[pos] = rng.uniform(-1, 1, k)
    x *= np.exp(-np.arange(n) / (SR * dur / 3))
    return svf(x, hp, 0.7, "hp")


def formant_voice(dur, f0, formants, rng, growl=0.0, breath=0.4):
    """Voz rouca/rugido: pulso glotal grave filtrado por formantes, com tremolo de rosnado."""
    t = tt(dur)
    vib = 1 + 0.03 * np.sin(2 * np.pi * 5 * t)
    fr = f0 * vib * (1 + 0.25 * np.exp(-t * 6))
    ph = np.cumsum(fr) / SR
    src = 2 * (ph % 1) - 1
    src = src * (1 - breath) + noise(dur, rng) * breath
    if growl:
        src *= 1 + growl * np.sin(2 * np.pi * 34 * t)
    out = np.zeros_like(t)
    for f, a in formants:
        out += svf(src, f, 4.0, "bp") * a
    return out


def riser(dur, rng, f0=300, f1=6000):
    n = noise(dur, rng)
    t = tt(dur) / dur
    return svf(n, f0 + (f1 - f0) * t ** 2, 1.5, "bp") * (t ** 2.2)


def boom(dur, rng, f0=90, f1=32):
    sub = sweep_sine(f0, f1, dur, 2.0) * env_exp(dur, 0.004, dur / 3)
    body = svf(noise(dur, rng, "brown"), 400, 0.7, "lp") * env_exp(dur, 0.002, dur / 5)
    return mix(sub * 1.0, body * 0.8)


def brass_stab(dur, notes, rng, cutoff=1400):
    t = tt(dur)
    out = np.zeros_like(t)
    for f in notes:
        for det in (-0.004, 0.0, 0.005):
            ph = np.cumsum(np.full_like(t, f * (1 + det))) / SR
            out += 2 * (ph % 1) - 1
    e = env_exp(dur, 0.02, dur / 2.5)
    return svf(out, cutoff * (0.4 + 0.6 * e), 0.8, "lp") * e


# ---------------------------------------------------------------- receitas
def r_swing(kind, rng):
    if kind == "sword":
        x = whoosh(0.22, 450, 2600, 700, 1.4, rng)
        x = mix(x, svf(noise(0.22, rng), 4500, 1.0, "bp") * bell(0.22, 0.45, 3) * 0.06)
    elif kind == "dagger":
        x = mix(whoosh(0.13, 900, 3800, 1500, 1.6, rng), at(whoosh(0.1, 1100, 4200, 1800, 1.6, rng) * 0.5, 0.05))
    elif kind == "spear":
        x = whoosh(0.24, 700, 2600, 1200, 2.4, rng, 0.35)
        x = mix(x, sweep_sine(900, 600, 0.24, 2) * bell(0.24, 0.35, 2) * 0.12)
    elif kind == "staff":
        x = whoosh(0.26, 250, 1500, 400, 1.0, rng, 0.5, "brown")
        x = mix(x * 1.2, svf(noise(0.26, rng), 2200, 3, "bp") * bell(0.26, 0.5, 2) * 0.2)
    elif kind == "hammer":
        x = mix(whoosh(0.36, 120, 900, 200, 0.9, rng, 0.6, "brown") * 1.4,
                sweep_sine(70, 50, 0.36, 1) * bell(0.36, 0.6, 2) * 0.35)
    elif kind == "axe":
        x = mix(whoosh(0.28, 220, 1900, 500, 1.1, rng, 0.5), at(whoosh(0.22, 260, 2100, 600, 1.1, rng, 0.5) * 0.7, 0.09))
    elif kind == "heavy":
        x = mix(whoosh(0.34, 180, 1400, 300, 0.9, rng, 0.55, "brown") * 1.3,
                whoosh(0.34, 800, 3600, 1200, 1.4, rng, 0.55) * 0.5)
    return finish(reverb(x, 0.4, 0.15), 0.8)


def r_xbow(rng):
    t = tt(0.35)
    ks = np.zeros(len(t)); per = int(SR / 165)
    buf = rng.uniform(-1, 1, per)
    for i in range(len(t)):
        v = buf[i % per]
        buf[i % per] = 0.5 * (v + buf[(i + 1) % per]) * 0.996
        ks[i] = v
    click = svf(noise(0.015, rng), 3000, 0.8, "bp") * env_exp(0.015, 0.0003, 0.003)
    wood = thump(260, 160, 0.08, rng, 0.6)
    fly = at(whoosh(0.18, 900, 2800, 1500, 2.0, rng, 0.3) * 0.35, 0.03)
    ks = svf(ks, 2200, 0.7, "lp")
    return finish(reverb(mix(ks * env_exp(0.35, 0.001, 0.09) * 1.1, click * 0.6, wood * 0.9, fly * 0.5), 0.35, 0.12), 0.85)


def r_hit(kind, rng):
    if kind == "cut":
        slice_ = svf(noise(0.12, rng), np.linspace(5500, 1800, int(SR * 0.12)), 1.2, "bp") * env_exp(0.12, 0.001, 0.035)
        flesh = svf(noise(0.09, rng, "pink"), 900, 1.0, "bp") * env_exp(0.09, 0.001, 0.03)
        x = mix(slice_ * 0.9, flesh * 0.8, thump(140, 60, 0.12, rng, 0.2) * 0.9)
        return finish(reverb(x, 0.3, 0.12), 0.88)
    if kind == "blunt":
        crunch = svf(noise(0.08, rng), 1400, 1.4, "bp") * env_exp(0.08, 0.001, 0.02)
        x = mix(thump(110, 38, 0.3, rng, 0.5) * 1.3, crunch * 0.6,
                svf(noise(0.2, rng, "brown"), 500, 0.7, "lp") * env_exp(0.2, 0.002, 0.05) * 0.9)
        return finish(reverb(x, 0.45, 0.16), 0.92)
    if kind == "metal":
        x = mix(metal(rng.uniform(430, 520), 0.6, rng, 1.0, 0.25), thump(160, 80, 0.08, rng, 0.4) * 0.5)
        return finish(reverb(x, 0.6, 0.22), 0.86)
    if kind == "ice":
        x = mix(crackle(0.25, rng, 1400, 1500) * 0.6,
                partials([2300, 3510, 4870, 6200], [0.18, 0.12, 0.1, 0.07], [1, .7, .5, .3], 0.4, rng, 0.03) * 0.35,
                thump(200, 120, 0.06, rng, 0.6) * 0.5)
        return finish(reverb(x, 0.5, 0.2, 6000), 0.85)
    if kind == "magic":
        zap = sweep_sine(1800, 300, 0.25, 3) * env_exp(0.25, 0.002, 0.08)
        fm = np.sin(2 * np.pi * np.cumsum(600 + 400 * np.sin(2 * np.pi * 37 * tt(0.25))) / SR) * env_exp(0.25, 0.002, 0.07)
        x = mix(zap * 0.6, fm * 0.4, svf(noise(0.2, rng), 3000, 1, "bp") * env_exp(0.2, 0.001, 0.04) * 0.5)
        return finish(reverb(x, 0.5, 0.25), 0.82)
    if kind == "fire":
        roar = svf(noise(0.4, rng, "pink"), np.linspace(2500, 600, int(SR * 0.4)), 0.8, "lp") * env_exp(0.4, 0.004, 0.12)
        x = mix(roar, crackle(0.4, rng, 500, 2000) * 0.5, thump(120, 50, 0.15, rng, 0.2) * 0.7)
        return finish(reverb(x, 0.5, 0.2), 0.88)


def r_hit_low(rng):
    """Camada grave curta: vai embaixo de todo golpe em heroi (o soco no peito)."""
    x = mix(thump(95, 34, 0.24, rng, 0.25) * 1.3, svf(noise(0.1, rng, "brown"), 320, 0.8, "lp") * env_exp(0.1, 0.001, 0.03) * 0.8)
    return finish(x, 0.9)


def r_ko(rng):
    """Golpe que derruba: estalo, pancada grave e um ar que some."""
    crack = svf(noise(0.06, rng), 2600, 1.2, "bp") * env_exp(0.06, 0.0005, 0.014)
    x = mix(boom(0.7, rng, 120, 30) * 1.2, r_hit("blunt", rng) * 0.8, crack * 0.8, at(whoosh(0.4, 900, 500, 160, 0.9, rng, 0.2) * 0.35, 0.04))
    return finish(reverb(x, 0.7, 0.22), 0.94)


def r_crit(rng):
    x = mix(r_hit("cut", rng) * 0.9, metal(rng.uniform(600, 700), 0.8, rng, 1.2, 0.3) * 0.45,
            boom(0.5, rng, 80, 35) * 0.7)
    return finish(reverb(x, 0.8, 0.25), 0.92)


def r_block(rng):
    x = mix(metal(rng.uniform(340, 400), 0.7, rng, 0.8, 0.3), thump(200, 120, 0.06, rng, 0.8) * 0.5,
            svf(noise(0.05, rng), 2500, 1, "bp") * env_exp(0.05, 0.0005, 0.01) * 0.6)
    return finish(reverb(x, 0.7, 0.28), 0.88)


def r_death(rng):
    """Herói caindo: golpe final abafado, corpo batendo no chão duas vezes, armadura chacoalhando e o ar saindo."""
    fall1 = at(thump(95, 40, 0.35, rng, 0.4) * 1.2, 0.18)
    fall2 = at(thump(120, 50, 0.2, rng, 0.3) * 0.55, 0.42)
    clat = np.zeros(int(SR * 0.9))
    for k in range(7):
        m = metal(rng.uniform(700, 1500), 0.25, rng, 0.8, 0.06) * rng.uniform(0.15, 0.35)
        clat = mix(clat, at(m, 0.2 + k * rng.uniform(0.03, 0.07)))
    breath = svf(noise(0.7, rng, "pink"), np.linspace(900, 250, int(SR * 0.7)), 1.2, "bp") * bell(0.7, 0.2, 1.5) * 0.35
    soul = at(sweep_sine(420, 140, 1.0, 1.0) * env_exp(1.0, 0.05, 0.4) * 0.12, 0.25)
    x = mix(breath, fall1, fall2, clat, soul, boom(0.6, rng, 70, 30) * 0.35)
    return finish(reverb(x, 1.4, 0.35), 0.92)


def r_unit_die(rng):
    x = mix(thump(130, 55, 0.25, rng, 0.4), at(thump(150, 60, 0.15, rng, 0.3) * 0.4, 0.12),
            svf(noise(0.3, rng, "pink"), 700, 1, "bp") * bell(0.3, 0.2, 1.5) * 0.25)
    return finish(reverb(x, 0.7, 0.22), 0.8)


def r_explosion(rng, big=False):
    d = 1.6 if big else 1.0
    body = svf(noise(d, rng, "brown"), np.linspace(2500, 200, int(SR * d)), 0.7, "lp") * env_exp(d, 0.004, d / 4)
    x = mix(boom(d, rng, 70, 25) * 1.3, body, crackle(d * 0.6, rng, 700, 1500) * 0.4)
    return finish(reverb(x, 1.2 if big else 0.8, 0.25), 0.95)


def r_destroy(rng):
    x = r_explosion(rng)
    deb = np.zeros(int(SR * 1.2))
    for k in range(10):
        deb = mix(deb, at(thump(rng.uniform(200, 400), 120, 0.08, rng, 0.8) * rng.uniform(0.2, 0.4), 0.15 + k * 0.07))
    return finish(reverb(mix(x, deb), 1.0, 0.25), 0.95)


def r_dodge(rng):
    return finish(reverb(whoosh(0.2, 400, 2500, 800, 1.0, rng, 0.35), 0.3, 0.1), 0.6)


def r_jump(rng):
    return finish(mix(whoosh(0.12, 300, 1600, 600, 0.9, rng, 0.3) * 0.6, thump(180, 100, 0.06, rng, 0.4) * 0.5), 0.5)


def r_arrow(rng):
    t = whoosh(0.2, 1500, 4500, 2500, 2.2, rng, 0.25)
    pl = sweep_sine(330, 300, 0.12, 1) * env_exp(0.12, 0.001, 0.03)
    return finish(reverb(mix(pl * 0.5, t), 0.3, 0.1), 0.7)


def r_ice_cast(rng):
    x = mix(partials([1800, 2700, 3900, 5300], [0.3, 0.22, 0.16, 0.1], [1, .7, .5, .3], 0.6, rng, 0.02) * 0.5,
            whoosh(0.4, 800, 4000, 2000, 1.4, rng, 0.3) * 0.7, crackle(0.3, rng, 600, 4000) * 0.4)
    return finish(reverb(x, 0.8, 0.3, 7000), 0.8)


def r_cine(rng):
    """Entrada da ultimate: ar sendo sugado (riser reverso) e um baque grave com metais."""
    rise = riser(0.45, rng, 200, 7000) * 0.9
    hit = at(mix(boom(1.4, rng, 75, 28) * 1.3, brass_stab(1.0, [55, 82.4, 110], rng, 1100) * 0.45,
                 metal(220, 1.4, rng, 0.6, 0.7) * 0.25), 0.45)
    return finish(reverb(mix(rise, hit), 1.6, 0.3), 0.95)


def r_ult(cls, rng):
    if cls == "elyel":      # eclipse: gongo grave, rasgo de sombra e sussurro reverso
        gong = metal(98, 2.5, rng, 0.7, 1.2) * 0.6
        tear = whoosh(0.6, 150, 3000, 400, 0.8, rng, 0.7, "brown") * 1.1
        x = mix(tear, at(gong, 0.4), at(boom(1.0, rng, 60, 30), 0.45))
        return finish(reverb(x, 2.0, 0.4, 2500), 0.95)
    if cls == "yohann":     # cristal crescendo + estalo enorme + vento
        shim = partials([1500, 2250, 3010, 4120, 5300, 6800], [0.8] * 6, [1, .8, .6, .5, .4, .3], 1.2, rng, 0.03)
        shim *= np.linspace(0.2, 1, len(shim))
        crack = at(mix(crackle(0.6, rng, 2500, 2000) * 1.2, boom(1.2, rng, 90, 30) * 1.1), 1.1)
        wind = svf(noise(2.0, rng, "pink"), 900, 1.2, "bp") * bell(2.0, 0.6, 1.2) * 0.4
        return finish(reverb(mix(shim * 0.3, crack, wind), 1.8, 0.4, 5000), 0.95)
    if cls == "pedragon":   # meteoro caindo (assobio descendo) e impacto colossal com tremor
        fall = sweep_sine(2200, 300, 0.7, 1.0) * np.linspace(0.1, 1, int(SR * 0.7)) * 0.3
        fall = mix(fall, whoosh(0.7, 300, 2500, 1500, 1.0, rng, 0.95) * 0.6)
        imp = at(mix(boom(2.0, rng, 60, 22) * 1.6, r_hit("blunt", rng) * 0.8, crackle(1.0, rng, 400, 800) * 0.6), 1.16)
        return finish(reverb(mix(at(fall, 0.46), imp), 1.6, 0.35), 0.97)
    if cls == "leonhart":   # rugido de leão + acorde de metais
        roar = formant_voice(1.4, 95, [(320, 1.0), (850, 0.8), (2400, 0.35)], rng, growl=0.5, breath=0.5)
        roar *= bell(1.4, 0.25, 1.2)
        brass = at(brass_stab(1.3, [110, 138.6, 164.8, 220], rng, 1800) * 0.5, 0.15)
        return finish(reverb(mix(roar * 1.2, brass, boom(0.8, rng, 70, 35) * 0.6), 1.5, 0.35), 0.95)
    if cls == "brunor":     # grito de guerra grave + fogo + batidas de coração
        cry = formant_voice(1.2, 80, [(280, 1.0), (700, 0.9), (2000, 0.3)], rng, growl=0.8, breath=0.45) * bell(1.2, 0.3, 1.3)
        fire = svf(noise(1.5, rng, "pink"), 1200, 0.7, "lp") * bell(1.5, 0.4, 1) * 0.5
        beats = mix(*[at(thump(70, 40, 0.25, rng, 0.2), 0.3 + k * 0.42) for k in range(3)])
        return finish(reverb(mix(cry * 1.1, fire, beats * 0.9), 1.2, 0.3), 0.95)
    if cls == "vithur":     # sibilo de serpente + sussurro + golpes rápidos
        hiss = svf(noise(1.0, rng), 4500, 1.4, "bp") * bell(1.0, 0.3, 1.2) * 0.7
        hiss *= 1 + 0.4 * np.sin(2 * np.pi * 11 * tt(1.0))
        rev = riser(0.6, rng, 400, 3000)[::-1] * 0.4
        return finish(reverb(mix(hiss, rev, at(boom(0.7, rng, 90, 40) * 0.6, 0.5)), 1.5, 0.4), 0.9)
    if cls == "danyel":     # bipes de mira travando + assobio de morteiro
        beeps = mix(*[at(np.sin(2 * np.pi * 1760 * tt(0.06)) * env_exp(0.06, 0.002, 0.03), k * 0.14) for k in range(5)])
        lock = at(np.sin(2 * np.pi * 2350 * tt(0.25)) * env_exp(0.25, 0.002, 0.1), 0.72)
        whistle = at(sweep_sine(2600, 700, 0.8, 0.8) * np.linspace(0.2, 1, int(SR * 0.8)) * 0.3, 0.9)
        return finish(reverb(mix(beeps * 0.35, lock * 0.4, whistle), 1.0, 0.3), 0.88)
    if cls == "carolyna":   # rajada de vento crescente + silvo agudo + impacto
        gust = svf(noise(1.2, rng, "pink"), np.linspace(300, 2200, int(SR * 1.2)), 1.5, "bp") * bell(1.2, 0.7, 1.2)
        whistle = sweep_sine(1200, 2600, 0.9, -1) * bell(0.9, 0.8, 2) * 0.2
        imp = at(mix(boom(1.2, rng, 80, 30) * 1.2, r_hit("cut", rng) * 0.7), 1.2)
        return finish(reverb(mix(gust, whistle, imp), 1.4, 0.35), 0.95)


def r_power(name, rng):
    if name == "teleport":
        x = mix(riser(0.25, rng, 300, 5000)[::-1] * 0.8, sweep_sine(1200, 200, 0.25, 2) * env_exp(0.25, 0.002, 0.08) * 0.4)
        return finish(reverb(x, 0.6, 0.3), 0.75)
    if name == "quake":
        x = mix(boom(1.2, rng, 55, 25) * 1.3, crackle(0.9, rng, 300, 600) * 0.8,
                svf(noise(1.2, rng, "brown"), 300, 0.7, "lp") * env_exp(1.2, 0.01, 0.4))
        return finish(reverb(x, 1.0, 0.25), 0.95)
    if name == "wind":
        x = svf(noise(0.6, rng, "pink"), np.linspace(500, 2500, int(SR * 0.6)), 1.6, "bp") * bell(0.6, 0.4, 1.2)
        return finish(reverb(x, 0.6, 0.2), 0.75)
    if name == "poison":
        bub = mix(*[at(sweep_sine(rng.uniform(300, 600), rng.uniform(700, 1100), 0.06, -1) * env_exp(0.06, 0.002, 0.02),
                       k * 0.05) for k in range(8)])
        x = mix(bub * 0.5, svf(noise(0.5, rng), 3200, 1.2, "bp") * bell(0.5, 0.3, 1.5) * 0.35)
        return finish(reverb(x, 0.5, 0.2), 0.7)
    if name == "roar":
        x = formant_voice(0.7, 110, [(330, 1.0), (900, 0.7), (2500, 0.3)], rng, growl=0.4, breath=0.5) * bell(0.7, 0.2, 1.2)
        return finish(reverb(x, 0.9, 0.3), 0.85)
    if name == "bomb":
        x = mix(sweep_sine(2000, 500, 0.5, 0.8) * np.linspace(0.1, 1, int(SR * 0.5)) * 0.3,
                at(r_explosion(rng) * 0.9, 0.48))
        return finish(x, 0.9)
    if name == "freeze":
        return r_ice_cast(rng)
    if name == "fury":
        return r_ult("brunor", rng)


# ---------------------------------------------------------------- catálogo
def catalog():
    c = {}
    for w in ("sword", "dagger", "spear", "staff", "hammer", "axe", "heavy"):
        c[f"swing_{w}"] = (lambda rng, w=w: r_swing(w, rng), 3)
    c["swing"] = (lambda rng: r_swing("sword", rng), 3)
    c["xbow"] = (r_xbow, 2)
    for k in ("cut", "blunt", "metal", "ice", "magic", "fire"):
        c[f"hit_{k}"] = (lambda rng, k=k: r_hit(k, rng), 3)
    c["hit_low"] = (r_hit_low, 3)
    c["ko"] = (r_ko, 2)
    c["hit"] = (lambda rng: r_hit("cut", rng), 3)
    c["hit_heavy"] = (lambda rng: r_hit("blunt", rng), 3)
    c["crit"] = (r_crit, 2)
    c["block"] = (r_block, 3)
    c["death"] = (r_death, 2)
    c["unit_die"] = (r_unit_die, 3)
    c["explosion"] = (lambda rng: r_explosion(rng), 2)
    c["destroy"] = (r_destroy, 1)
    c["dodge"] = (r_dodge, 3)
    c["jump"] = (r_jump, 2)
    c["arrow"] = (r_arrow, 3)
    c["ice"] = (r_ice_cast, 2)
    c["magic"] = (lambda rng: r_hit("magic", rng), 2)
    c["fireball"] = (lambda rng: r_hit("fire", rng), 2)
    c["ult_cine"] = (r_cine, 1)
    for h in ("elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"):
        c[f"ult_{h}"] = (lambda rng, h=h: r_ult(h, rng), 1)
    for p in ("teleport", "quake", "wind", "poison", "roar", "bomb", "freeze"):
        c[f"pw_{p}"] = (lambda rng, p=p: r_power(p, rng), 2 if p in ("teleport", "wind") else 1)
    return c


def main(names):
    cat = catalog()
    for name, (fn, variants) in cat.items():
        if names and name not in names:
            continue
        for v in range(variants):
            rng = np.random.default_rng(sum(map(ord, name)) * 31 + v * 977)
            x = fn(rng)
            if v:
                pk = float(np.max(np.abs(x)))
                x = finish(pitch(x, 1.0 + (0.06 if v == 1 else -0.05)), pk, trim=False)
            write(name if v == 0 else f"{name}_v{v + 1}", x)
        print("ok", name, variants)


if __name__ == "__main__":
    main(sys.argv[1:])
