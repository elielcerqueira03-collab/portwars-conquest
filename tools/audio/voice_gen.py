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
import os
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
        "voice": "pt_BR-faber-medium", "semis": -1.0,
        "atk": ["Rá!", "Hah!", "Hiá!"], "hurt": ["Argh!", "Ugh!"], "death": ["Não... ainda não..."],
        "ult": ["Que as trevas te consumam!"], "kill": ["Mais uma sombra.", "Desapareça."],
        "respawn": ["Das sombras, eu retorno."],
    },
    "yohann": {
        "voice": "pt_BR-jeff-medium", "semis": 0.0,
        "atk": ["Hah!", "Tsah!", "Hm!"], "hurt": ["Ugh!", "Ahh!"], "death": ["O frio... me leva..."],
        "ult": ["O inverno chegou!"], "kill": ["Congelado para sempre.", "O gelo não perdoa."],
        "respawn": ["O frio nunca morre."],
    },
    "pedragon": {
        "voice": "pt_BR-cadu-medium", "semis": -1.5,
        "atk": ["Hoh!", "Hrah!", "Hum!"], "hurt": ["Hngh!", "Urgh!"], "death": ["Eu... não recuo..."],
        "ult": ["Sinta o peso do juízo!"], "kill": ["Sou uma muralha.", "Aqui ninguém passa!"],
        "respawn": ["De pé outra vez."],
    },
    "leonhart": {
        "voice": "pt_BR-faber-medium", "semis": 0.5,
        "atk": ["Hah!", "Rá!", "Hiá!"], "hurt": ["Argh!", "Ngh!"], "death": ["O leão... cai..."],
        "ult": ["Pela coroa! Avançar!"], "kill": ["Vitória do leão!", "Ajoelhe-se diante do rei."],
        "respawn": ["O rei retorna!"],
    },
    "brunor": {
        "voice": "pt_BR-cadu-medium", "semis": -1.0,
        "atk": ["Rrah!", "Hah!", "Hoh!"], "hurt": ["Grrh!", "Argh!"], "death": ["Isso... não acabou..."],
        "ult": ["Eu vou te esmagar!"], "kill": ["Fraco demais!", "Próximo!"],
        "respawn": ["De volta pra briga!"],
    },
    "vithur": {
        "voice": "pt_BR-jeff-medium", "semis": -0.5,
        "atk": ["Tss!", "Hm!", "Shh!"], "hurt": ["Ngh!", "Tsk!"], "death": ["Bem jogado..."],
        "ult": ["Mil cortes, sem aviso!"], "kill": ["Silencioso como o veneno.", "Você nem me viu."],
        "respawn": ["Eu nunca fui embora."],
    },
    "danyel": {
        "voice": "pt_BR-jeff-medium", "semis": 1.0,
        "atk": ["Hup!", "Hah!", "Toma!"], "hurt": ["Ai!", "Ugh!"], "death": ["Deu tudo errado..."],
        "ult": ["Alvo na mira. Fogo!"], "kill": ["A engenharia vence.", "Tudo calculado."],
        "respawn": ["Ferramentas prontas."],
    },
    "carolyna": {
        "voice": "es_AR-daniela-high", "semis": 0.5,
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
        # PYTHONUTF8: sem isso o Windows le a entrada em cp1252 e "Não" vira "NÃ£o"
        # (o Piper falava "A til libra" no lugar das letras acentuadas)
        env = dict(os.environ, PYTHONUTF8="1", PYTHONIOENCODING="utf-8")
        subprocess.run(cmd, input=text.encode("utf-8"), check=True, capture_output=True, env=env)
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
    x = x / (np.max(np.abs(x)) + 1e-9)
    return x / (np.max(np.abs(x)) + 1e-9) * peak


def comb(x, ms, fb):
    d = int(SR * ms / 1000)
    y = np.copy(x)
    for i in range(d, len(y)):
        y[i] += fb * y[i - d]
    return y


def presence(x, f, gain):
    """Realce de faixa (soma de passa-faixa): muda a cor sem apagar as consoantes."""
    return x + gain * G.svf(x, f, 0.9, "bp")


def timbre(hero, x, cat):
    """Cor de cada heroi. Tudo leve: a fala tem que continuar entendivel
    (os efeitos fortes da primeira versao - oitava grave, saturacao, chiado, filtro de radio,
    pente metalico - destruiam as palavras)."""
    if hero == "elyel":       # sombrio: corpo grave e eco escuro
        x = x + 0.25 * G.svf(x, 220, 0.7, "lp")
        x = G.reverb(x, 0.9, 0.14, 3000)
    elif hero == "yohann":    # gelado: brilho em cima
        x = presence(x, 6000, 0.35)
        x = G.reverb(x, 0.8, 0.12, 8000)
    elif hero == "pedragon":  # grandalhao: grave cheio, sala pequena
        x = x + 0.3 * G.svf(x, 180, 0.7, "lp")
        x = G.reverb(x, 0.5, 0.1, 3500)
    elif hero == "leonhart":  # nobre: salao
        x = presence(x, 2500, 0.25)
        x = G.reverb(x, 1.2, 0.14, 5000)
    elif hero == "brunor":    # rouco: so um toque de saturacao
        x = np.tanh(x * 1.6) / np.tanh(1.6) * 0.5 + x * 0.5
        x = G.reverb(x, 0.5, 0.08, 4000)
    elif hero == "vithur":    # frio e proximo: seco, com ar
        x = presence(x, 4500, 0.3)
        x = G.reverb(x, 0.35, 0.08, 6000)
    elif hero == "danyel":    # comunicador: meio realcado, sem cortar a faixa
        x = presence(x, 1800, 0.35)
        x = G.reverb(x, 0.3, 0.06, 6000)
    elif hero == "carolyna":  # leve
        x = presence(x, 5000, 0.2)
        x = G.reverb(x, 0.7, 0.12, 7000)
    return x


def make(hero, text, cat, var):
    h = HEROES[hero]
    # tom: so um ajuste pequeno (reamostrar mais que ~1,5 semitom deforma as vogais)
    semis = h["semis"] + (0.5 * var if cat in ("atk", "hurt") else 0.0)
    k = 2 ** (semis / 12.0)
    speed = {"atk": 0.85, "hurt": 0.9, "death": 1.1, "ult": 1.0, "kill": 1.0, "respawn": 1.0}[cat]
    noise = 0.5 if cat in ("atk", "hurt") else 0.4   # menos ruido = articulacao mais limpa
    x = piper(text, h["voice"], length=speed * k, noise=noise)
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
