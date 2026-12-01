"""Vozes dos herois: falas geradas com Piper (voz neural offline) + timbre proprio de cada heroi.

Requer: pip install piper-tts  (>= 1.3) e os modelos em third_party/piper_dl/ (fora do repositorio):
  pt_BR-faber-medium, pt_BR-cadu-medium, pt_BR-jeff-medium (CC0) e es_AR-daniela-high (CC BY-SA 4.0).

Saida: assets/sfx/voice/vo_<heroi>_<categoria>[_vN].wav  (44,1 kHz mono)
  atk (esforco no golpe), hurt (golpe forte), death, ult (fala da ultimate), kill (abate), respawn.
Tambem grava art_review/vozes/<heroi>_amostra.wav com todas as falas do heroi em sequencia.

    python tools/audio/voice_gen.py             # todos
    python tools/audio/voice_gen.py elyel brunor
"""
import math
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "third_party" / "piper_dl"
OUT = ROOT / "assets" / "sfx" / "voice"
REVIEW = ROOT / "art_review" / "vozes"
SR = 44100

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sfx_gen as G  # noqa: E402  (filtro, reverberacao)

# ---------------------------------------------------------------- roteiro
# (texto, variacoes) por categoria; o texto e o que o Piper le (pontuacao muda a entonacao)
HEROES = {
    "elyel": {
        "voice": "pt_BR-faber-medium", "semis": -2.0,
        "atk": ["Rá!", "Hah!", "Hiá!"], "hurt": ["Argh!", "Ugh!"], "death": ["Não... ainda não..."],
        "ult": ["Que o eclipse te consuma!"], "kill": ["Mais uma sombra.", "Desapareça."],
        "respawn": ["Das sombras, eu retorno."],
    },
    "yohann": {
        "voice": "pt_BR-jeff-medium", "semis": 0.0,
        "atk": ["Hah!", "Tsah!", "Hm!"], "hurt": ["Ugh!", "Ahh!"], "death": ["O frio... me leva..."],
        "ult": ["O inverno chegou!"], "kill": ["Congelado para sempre.", "Gelo não perdoa."],
        "respawn": ["O frio não morre."],
    },
    "pedragon": {
        "voice": "pt_BR-cadu-medium", "semis": -4.5,
        "atk": ["Hoh!", "Hrah!", "Hum!"], "hurt": ["Hngh!", "Urgh!"], "death": ["Eu... não recuo..."],
        "ult": ["Sinta o peso do juízo!"], "kill": ["Inabalável.", "Ninguém passa."],
        "respawn": ["De pé outra vez."],
    },
    "leonhart": {
        "voice": "pt_BR-faber-medium", "semis": 0.5,
        "atk": ["Hah!", "Rá!", "Hiá!"], "hurt": ["Argh!", "Ngh!"], "death": ["O leão... cai..."],
        "ult": ["Pela coroa! Avante!"], "kill": ["Vitória do leão!", "Ajoelhe-se."],
        "respawn": ["O rei retorna!"],
    },
    "brunor": {
        "voice": "pt_BR-cadu-medium", "semis": -3.0,
        "atk": ["Rrah!", "Hah!", "Hoh!"], "hurt": ["Grrh!", "Argh!"], "death": ["Maldição..."],
        "ult": ["Eu vou te esmagar!"], "kill": ["Fraco!", "Próximo!"],
        "respawn": ["De volta pra briga!"],
    },
    "vithur": {
        "voice": "pt_BR-jeff-medium", "semis": -1.5,
        "atk": ["Tss!", "Hm!", "Shh!"], "hurt": ["Ngh!", "Tsk!"], "death": ["Bem jogado..."],
        "ult": ["Mil picadas. Nenhum aviso."], "kill": ["Silencioso como o veneno.", "Nem me viu."],
        "respawn": ["Eu nunca saí."],
    },
    "danyel": {
        "voice": "pt_BR-jeff-medium", "semis": 1.0,
        "atk": ["Hup!", "Hah!", "Toma!"], "hurt": ["Ai!", "Ugh!"], "death": ["Projeto... falhou..."],
        "ult": ["Alvo marcado. Fogo!"], "kill": ["A engenharia vence.", "Calculado."],
        "respawn": ["Ferramentas prontas."],
    },
    "carolyna": {
        "voice": "es_AR-daniela-high", "semis": 0.8,
        "atk": ["Ha!", "Hia!", "Hm!"], "hurt": ["Ah!", "Ay!"], "death": ["El viento... se calla..."],
        "ult": ["¡Que los cielos te juzguen!"], "kill": ["Leve como el viento.", "Demasiado lento."],
        "respawn": ["El viento me trae de vuelta."],
    },
}
CATS = ["atk", "hurt", "death", "ult", "kill", "respawn"]


# ---------------------------------------------------------------- sintese
def piper(text, voice, length=1.0, noise=0.6):
    with tempfile.TemporaryDirectory(dir=str(ROOT / "tools" / "art" / "heroes_hd" / "tmp")) as td:
        out = Path(td) / "o.wav"
        cmd = [sys.executable, "-m", "piper", "-m", str(MODELS / f"{voice}.onnx"), "-f", str(out),
               "--length-scale", f"{length:.3f}", "--noise-scale", f"{noise:.3f}", "--sentence-silence", "0"]
        subprocess.run(cmd, input=text.encode("utf-8"), check=True, capture_output=True)
        with wave.open(str(out)) as w:
            sr = w.getframerate()
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float64) / 32768.0
    # 22,05 kHz -> 44,1 kHz
    n = int(len(x) * SR / sr)
    return np.interp(np.linspace(0, len(x) - 1, n), np.arange(len(x)), x)


def shift(x, semis):
    """Muda o tom (e os formantes) por reamostragem: o Piper ja gerou mais lento/rapido para compensar a duracao."""
    if abs(semis) < 0.01:
        return x
    k = 2 ** (semis / 12.0)
    idx = np.arange(0, len(x) - 1, k)
    return np.interp(idx, np.arange(len(x)), x)


def trim(x, thr=0.01):
    a = np.abs(x)
    idx = np.nonzero(a > thr)[0]
    if not len(idx):
        return x
    return x[max(0, idx[0] - 300): idx[-1] + 2000]


def norm(x, peak=0.9):
    x = np.tanh(x / (np.max(np.abs(x)) + 1e-9) * 1.2) / np.tanh(1.2)
    return x / (np.max(np.abs(x)) + 1e-9) * peak


def comb(x, ms, fb):
    d = int(SR * ms / 1000)
    y = np.copy(x)
    for i in range(d, len(y)):
        y[i] += fb * y[i - d]
    return y


def timbre(hero, x, cat):
    """Efeito de cada heroi (aplicado depois do tom)."""
    rng = np.random.default_rng(len(x))
    if hero == "elyel":       # sombrio: camada uma oitava abaixo + eco escuro
        low = shift(x, -12.0)
        low = np.pad(low, (0, max(0, len(x) - len(low))))[:len(x)]
        x = x + 0.28 * G.svf(low, 900, 0.7, "lp")
        x = G.reverb(x, 1.1, 0.32, 2200)
    elif hero == "yohann":    # gelado: brilho agudo e reverberacao cristalina
        x = x + 0.35 * G.svf(x, 5000, 0.8, "hp")
        x = G.reverb(x, 0.9, 0.28, 8000)
    elif hero == "pedragon":  # gigante dentro do elmo: ressonancia metalica curta
        x = comb(x, 3.1, 0.35)
        x = G.reverb(x, 0.6, 0.2, 3000)
    elif hero == "leonhart":  # nobre: voz cheia e salao
        x = x + 0.2 * G.svf(x, 250, 0.8, "lp")
        x = G.reverb(x, 1.4, 0.3, 4500)
    elif hero == "brunor":    # rouco: saturacao de grito de guerra
        x = np.tanh(x * 3.2) * 0.6 + x * 0.4
        x = G.reverb(x, 0.6, 0.18, 3500)
    elif hero == "vithur":    # sussurro: chiado no lugar do corpo da voz, eco curto
        env = np.abs(G.svf(x, 30, 0.7, "lp")) * 4
        hiss = G.svf(rng.standard_normal(len(x)), 4000, 1.0, "bp") * env
        x = 0.55 * x + 0.5 * hiss
        x = G.reverb(x, 0.5, 0.35, 5000)
    elif hero == "danyel":    # radio de engenheiro: faixa estreita
        x = 0.65 * G.svf(x, 1800, 0.9, "bp") * 2.2 + 0.35 * x
        x = G.reverb(x, 0.4, 0.15, 5000)
    elif hero == "carolyna":  # brisa leve
        x = G.reverb(x, 0.8, 0.25, 7000)
    if cat in ("atk", "hurt"):
        x = x * np.minimum(1.0, np.linspace(1.6, 0.9, len(x)))   # ataque mais "cuspido"
    return x


def make(hero, text, cat, var):
    h = HEROES[hero]
    semis = h["semis"] + (0.6 * var if cat in ("atk", "hurt") else 0.0)   # variacoes com tom diferente
    k = 2 ** (semis / 12.0)
    speed = {"atk": 0.8, "hurt": 0.85, "death": 1.15, "ult": 0.95, "kill": 1.0, "respawn": 1.0}[cat]
    x = piper(text, h["voice"], length=speed * k, noise=0.55 + 0.1 * var)
    x = trim(x)
    x = shift(x, semis)
    x = timbre(hero, x, cat)
    return norm(trim(x, 0.004), 0.92 if cat == "ult" else 0.85)


def write(path, x):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(data.tobytes())


def main(names):
    for hero, h in HEROES.items():
        if names and hero not in names:
            continue
        sample = []
        for cat in CATS:
            for var, text in enumerate(h[cat]):
                x = make(hero, text, cat, var)
                name = f"vo_{hero}_{cat}" + ("" if var == 0 else f"_v{var + 1}")
                write(OUT / f"{name}.wav", x)
                sample += [x, np.zeros(int(SR * 0.35))]
        write(REVIEW / f"{hero}_amostra.wav", np.concatenate(sample))
        print("ok", hero)


if __name__ == "__main__":
    main(sys.argv[1:])
