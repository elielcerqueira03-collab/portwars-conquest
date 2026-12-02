"""Trilhas do PortWars, compostas e sintetizadas aqui (sem amostras de terceiros; CC0 como o resto do som).

    python tools/audio/music_gen.py            # gera todas em assets/music/*.ogg (precisa do ffmpeg no PATH)
    python tools/audio/music_gen.py arena      # so uma

Cada faixa: secoes de 8 compassos (intro, tema A, tema B, respiro) com baixo, acordes, arpejo, melodia e bateria.
A cauda de reverberacao do fim e somada no comeco, entao o laco nao tem emenda.
"""
import os
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

SR = 44100
OUT = Path(__file__).resolve().parents[2] / "assets" / "music"
SCALES = {"minor": [0, 2, 3, 5, 7, 8, 10], "dorian": [0, 2, 3, 5, 7, 9, 10], "harm": [0, 2, 3, 5, 7, 8, 11],
          "phryg": [0, 1, 3, 5, 7, 8, 10], "major": [0, 2, 4, 5, 7, 9, 11]}


def hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def env(n, a, d, s, r):
    t = np.arange(n) / SR
    e = np.minimum(1, t / max(a, 1e-4)) * (s + (1 - s) * np.exp(-t / d))
    k = min(n, int(r * SR))
    if k:
        e[-k:] *= np.linspace(1, 0, k)
    return e


def saw(f, n, det=0.0, parts=14):
    t = np.arange(n) / SR
    out = np.zeros(n)
    for k in range(1, parts + 1):
        if f * k > 9000:
            break
        out += np.sin(2 * np.pi * f * k * (1 + det) * t + k) / k ** 1.35
    return out * 0.6


def pluck(f, dur):
    n = int(dur * SR)
    t = np.arange(n) / SR
    out = sum(np.sin(2 * np.pi * f * k * t) * np.exp(-t * (3.5 + 2.2 * k)) / k for k in range(1, 8))
    return out * env(n, 0.003, 0.4, 0.2, 0.03) * 0.5


def lead(f, dur, soft):
    n = int(dur * SR)
    t = np.arange(n) / SR
    vib = 1 + 0.004 * np.sin(2 * np.pi * 5.2 * t) * np.minimum(1, t / 0.25)
    ph = 2 * np.pi * np.cumsum(f * vib) / SR
    if soft:   # flauta
        w = np.sin(ph) + 0.25 * np.sin(2 * ph) + 0.08 * np.sin(3 * ph)
    else:      # metal sintetico
        w = sum(np.sin(k * ph) / k ** 1.5 for k in range(1, 9))
    return w * env(n, 0.03 if soft else 0.012, 0.5, 0.65, 0.06) * 0.4


def pad(f, dur):
    n = int(dur * SR)
    return (saw(f, n, 0.0015, 7) + saw(f, n, -0.0015, 7)) * env(n, 0.25, 2.0, 0.8, 0.3) * 0.22


def bassn(f, dur, drive):
    n = int(dur * SR)
    t = np.arange(n) / SR
    w = np.sin(2 * np.pi * f * t) + 0.5 * np.sin(4 * np.pi * f * t) + 0.25 * np.sin(6 * np.pi * f * t)
    return np.tanh(w * (1 + drive)) * env(n, 0.005, 0.3, 0.5, 0.03) * 0.55


RNG = np.random.default_rng(7)


def kick(p=1.0):
    n = int(0.28 * SR)
    t = np.arange(n) / SR
    return np.sin(2 * np.pi * (46 * t + 5.5 * (1 - np.exp(-t * 28)))) * np.exp(-t * 13) * p


def snare(p=1.0):
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    nz = np.diff(RNG.standard_normal(n + 1))
    return (nz * 0.35 * np.exp(-t * 20) + np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28) * 0.6) * p


def hat(p=1.0, op=False):
    n = int((0.14 if op else 0.05) * SR)
    t = np.arange(n) / SR
    nz = np.diff(RNG.standard_normal(n + 2), 2)
    return nz * 0.14 * np.exp(-t * (24 if op else 75)) * p


def tom(f, p=1.0):
    n = int(0.4 * SR)
    t = np.arange(n) / SR
    return np.sin(2 * np.pi * (f * t + 2.2 * (1 - np.exp(-t * 18)))) * np.exp(-t * 8) * p


# acordes em graus da escala por compasso; motivos da melodia: (grau, duracao em colcheias), None = pausa
TRACKS = {
    "title": dict(bpm=88, key=62, scale="dorian", prog_a=[0, 6, 3, 0, 0, 2, 6, 4], prog_b=[5, 6, 0, 0, 3, 6, 4, 4], drums="soft", soft=True, drive=0.0,
                  mot=[[(4, 3), (3, 1), (2, 2), (4, 2)], [(6, 4), (5, 2), (4, 2)], [(7, 3), (6, 1), (4, 2), (2, 2)], [(3, 2), (1, 2), (2, 4)]], arp=2),
    "arena": dict(bpm=150, key=57, scale="minor", prog_a=[0, 0, 5, 6, 0, 0, 3, 4], prog_b=[5, 6, 0, 0, 5, 6, 2, 4], drums="drive", soft=False, drive=1.4,
                  mot=[[(0, 1), (2, 1), (4, 2), (4, 1), (5, 1), (4, 2)], [(7, 2), (6, 1), (5, 1), (4, 4)], [(2, 1), (4, 1), (7, 2), (6, 1), (4, 1), (5, 2)], [(4, 3), (2, 1), (0, 4)]], arp=4),
    "battle": dict(bpm=126, key=50, scale="harm", prog_a=[0, 5, 3, 4, 0, 5, 6, 4], prog_b=[3, 3, 0, 0, 5, 3, 4, 4], drums="march", soft=False, drive=0.7,
                   mot=[[(0, 3), (2, 1), (4, 2), (3, 2)], [(5, 3), (4, 1), (2, 4)], [(7, 2), (6, 2), (5, 2), (4, 2)], [(3, 2), (4, 2), (0, 4)]], arp=2),
    "forest": dict(bpm=108, key=55, scale="dorian", prog_a=[0, 3, 0, 6, 0, 3, 2, 4], prog_b=[2, 6, 3, 0, 2, 6, 4, 4], drums="light", soft=True, drive=0.1,
                   mot=[[(4, 2), (5, 1), (4, 1), (2, 2), (0, 2)], [(1, 2), (2, 2), (4, 4)], [(7, 2), (5, 2), (4, 1), (5, 1), (2, 2)], [(3, 2), (1, 2), (0, 4)]], arp=4),
    "ruins": dict(bpm=96, key=52, scale="phryg", prog_a=[0, 1, 0, 6, 0, 1, 3, 1], prog_b=[5, 6, 0, 1, 3, 1, 0, 0], drums="tribal", soft=True, drive=0.5,
                  mot=[[(0, 4), (1, 2), (0, 2)], [(4, 3), (3, 1), (1, 4)], [(5, 2), (4, 2), (3, 2), (1, 2)], [(0, 6), None and (0, 0) or (1, 2)]], arp=2),
    "boss": dict(bpm=140, key=48, scale="phryg", prog_a=[0, 0, 1, 1, 0, 0, 5, 4], prog_b=[3, 1, 0, 0, 5, 6, 1, 1], drums="drive", soft=False, drive=2.0,
                 mot=[[(0, 1), (0, 1), (1, 2), (0, 1), (0, 1), (3, 2)], [(4, 2), (3, 2), (1, 4)], [(7, 1), (7, 1), (5, 2), (4, 1), (4, 1), (3, 2)], [(1, 4), (0, 4)]], arp=4),
}


def build(c):
    beat = 60.0 / c["bpm"]
    bar = beat * 4
    sections = ["intro", "a", "a2", "b", "a", "b2"]
    total = int(len(sections) * 8 * bar * SR)
    tail = int(2.5 * SR)
    ch = {k: np.zeros(total + tail + SR) for k in ("dry", "wet")}
    right = np.zeros(total + tail + SR)   # canal lateral do arpejo (estereo)
    sc = SCALES[c["scale"]]

    def deg(d, base):
        return base + sc[d % 7] + 12 * (d // 7)

    def put(x, t, g, bus="dry"):
        i = int(t * SR)
        ch[bus][i:i + len(x)] += x * g

    for si, sec in enumerate(sections):
        prog = c["prog_b"] if sec[0] == "b" else c["prog_a"]
        for b in range(8):
            t0 = (si * 8 + b) * bar
            root = prog[b]
            for k in (0, 2, 4):
                m = deg(root + k, c["key"] + 12)
                while m > c["key"] + 24:
                    m -= 12
                put(pad(hz(m), bar * 1.02), t0, 0.5 if sec != "intro" else 0.65, "wet")
            bm = deg(root, c["key"])
            while bm > 50:
                bm -= 12
            while bm < 33:
                bm += 12
            if c["drums"] in ("drive", "march"):
                pat = [0, 1, 2, 3, 4, 5, 6, 7] if c["drums"] == "drive" else [0, 1.5, 2, 4, 5.5, 6]
            else:
                pat = [0, 3, 4, 6] if c["drums"] != "soft" else [0, 4]
            for s in pat:
                put(bassn(hz(bm + (12 if s in (3, 7) and c["drums"] == "drive" else 0)), beat * (0.45 if len(pat) > 6 else 0.8), c["drive"]), t0 + s * beat / 2, 0.62)
            # arpejo
            if sec != "intro" or b >= 4:
                steps = c["arp"] * 4
                for s in range(steps):
                    d = root + [0, 2, 4, 7, 4, 2][s % 6]
                    x = pluck(hz(deg(d, c["key"] + 12)), 0.5)
                    i = int((t0 + s * bar / steps) * SR)
                    g = 0.16
                    if s % 2:
                        right[i:i + len(x)] += x * g
                    else:
                        right[i:i + len(x)] -= x * g
                    ch["wet"][i:i + len(x)] += x * g
            # melodia: motivo de 4 compassos; a2/b2 sobem uma oitava no fim
            if sec in ("a", "a2", "b", "b2") and not (sec == "a" and si == 1 and b < 0):
                mot = c["mot"][b % 4]
                t = t0
                for d, ln in mot:
                    dd = d + (root if sec[0] == "b" and b % 2 == 0 else 0) % 7
                    octv = 24 if (sec in ("a2", "b2") and b >= 4) else 12
                    m = deg(dd, c["key"] + octv)
                    while m > 88:
                        m -= 12
                    put(lead(hz(m), ln * beat / 2 * 0.96, c["soft"]), t, 0.42, "wet")
                    t += ln * beat / 2
            # bateria
            fill = b == 7
            for s in range(16):
                t = t0 + s * beat / 4
                dr = c["drums"]
                if dr == "soft":
                    if sec == "intro":
                        continue
                    if s in (0, 10):
                        put(kick(0.5), t, 1)
                    if s == 8:
                        put(snare(0.35), t, 1, "wet")
                    if s % 4 == 2:
                        put(hat(0.5), t, 1)
                elif dr == "light":
                    if s in (0, 6, 8):
                        put(kick(0.55), t, 1)
                    if s in (4, 12) and sec != "intro":
                        put(snare(0.4), t, 1, "wet")
                    if s % 2 == 0:
                        put(hat(0.5 + 0.2 * (s % 4 == 2)), t, 1)
                elif dr == "march":
                    if s in (0, 6, 8):
                        put(kick(0.85), t, 1)
                    if s in (4, 12) or (s in (14, 15) and b % 2):
                        put(snare(0.6 if s in (4, 12) else 0.35), t, 1, "wet")
                    if s % 2 == 0 and sec != "intro":
                        put(hat(0.5), t, 1)
                    if fill and s >= 8 and s % 2 == 0:
                        put(tom(150 - s * 5, 0.5), t, 1, "wet")
                elif dr == "tribal":
                    if s in (0, 3, 6, 10):
                        put(tom(70, 0.75), t, 1, "wet")
                    if s in (4, 12, 14):
                        put(tom(125, 0.5), t, 1, "wet")
                    if s % 4 == 2 and sec != "intro":
                        put(hat(0.5, True), t, 1)
                else:
                    if s % 4 == 0 or s == 14:
                        put(kick(0.9), t, 1)
                    if s in (4, 12) or (fill and s >= 12):
                        put(snare(0.7), t, 1, "wet")
                    if sec != "intro" or b >= 4:
                        put(hat(0.6, s % 4 == 2), t, 1)
    # reverberacao curta por convolucao no barramento "wet"
    n = int(1.6 * SR)
    ir_l = np.random.default_rng(1).standard_normal(n) * np.exp(-np.arange(n) / SR * 4.2)
    ir_r = np.random.default_rng(2).standard_normal(n) * np.exp(-np.arange(n) / SR * 4.2)
    size = 1
    while size < len(ch["wet"]) + n:
        size *= 2
    W = np.fft.rfft(ch["wet"], size)
    outs = []
    for ir, sgn in ((ir_l, 1), (ir_r, -1)):
        rv = np.fft.irfft(W * np.fft.rfft(ir / np.sqrt((ir ** 2).sum()), size), size)[:len(ch["wet"])]
        x = ch["dry"] + ch["wet"] * 0.9 + rv * 0.28 + sgn * right * 0.7
        x[:tail] += x[total:total + tail]   # cauda volta para o comeco: laco sem emenda
        outs.append(x[:total])
    st = np.stack(outs, 1)
    st -= st.mean(0)
    st = np.tanh(st / np.percentile(np.abs(st), 99.5) * 0.9)
    return st / np.abs(st).max() * 0.82


def main():
    names = sys.argv[1:] or list(TRACKS)
    OUT.mkdir(parents=True, exist_ok=True)
    for nm in names:
        st = build(TRACKS[nm])
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "x.wav")
            with wave.open(p, "wb") as w:
                w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
                w.writeframes((st * 32767).astype("<i2").tobytes())
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", p, "-c:a", "libvorbis", "-q:a", "3", str(OUT / (nm + ".ogg"))], check=True)
        rms = 20 * np.log10(np.sqrt((st ** 2).mean()))
        print("%-7s %5.1f s  rms %.1f dB  emenda %.3f" % (nm, len(st) / SR, rms, abs(st[0] - st[-1]).max()))


if __name__ == "__main__":
    main()
