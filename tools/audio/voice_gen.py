"""Vozes dos herois: falas geradas com o Kokoro (voz neural offline, Apache 2.0) + cor propria de cada heroi.

Requer: pip install kokoro-onnx  e os arquivos em third_party/kokoro/ (fora do repositorio):
  kokoro-v1.0.onnx e voices-v1.0.bin  (https://github.com/thewh1teagle/kokoro-onnx/releases, model-files-v1.0)
Cada heroi usa uma mistura de vozes (pm_alex/pm_santa/pf_dora, do portugues do Brasil, com outra do pacote
para mudar o timbre); a pronuncia vem sempre do portugues do Brasil.

Saida: assets/sfx/voice/vo_<heroi>_<categoria>[_vN].wav  (44,1 kHz mono)
  death, ult (fala da ultimate), kill (abate), respawn.
  Esforco e dor ficam por conta dos sons de golpe (sfx_gen.py): grito sintetizado soa falso.
Tambem grava art_review/vozes/<heroi>_amostra.wav com todas as falas do heroi em sequencia.

    python tools/audio/voice_gen.py             # todos
    python tools/audio/voice_gen.py elyel brunor
"""
import sys
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "third_party" / "kokoro"
OUT = ROOT / "assets" / "sfx" / "voice"
REVIEW = ROOT / "art_review" / "vozes"
SR = 44100

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sfx_gen as G  # noqa: E402  (filtro, reverberacao)

# ---------------------------------------------------------------- roteiro
HEROES = {
    "elyel": {
        "mix": [("pm_alex", .6), ("am_onyx", .4)], "semis": -1.0, "speed": 0.92,
        "death": ["Não... ainda não..."], "ult": ["Que as trevas te consumam!"],
        "kill": ["Mais uma sombra.", "Desapareça."], "respawn": ["Das sombras, eu retorno."],
    },
    "yohann": {
        "mix": [("pm_alex", .7), ("am_michael", .3)], "semis": 0.0, "speed": 0.95,
        "death": ["O frio... me leva..."], "ult": ["O inverno chegou!"],
        "kill": ["Congelado para sempre.", "O gelo não perdoa."], "respawn": ["O frio nunca morre."],
    },
    "pedragon": {
        "mix": [("pm_santa", .6), ("am_fenrir", .4)], "semis": -1.5, "speed": 0.9,
        "death": ["Eu... não recuo..."], "ult": ["Sinta o peso do juízo!"],
        "kill": ["Sou uma muralha.", "Aqui ninguém passa!"], "respawn": ["De pé outra vez."],
    },
    "leonhart": {
        "mix": [("pm_alex", .72), ("bm_george", .28)], "semis": 0.0, "speed": 0.95,
        "death": ["Pela coroa... eu caio."], "ult": ["Pela coroa! Avançar!"],
        "kill": ["Vitória do leão!", "Ajoelhe-se diante do rei."], "respawn": ["O rei está de volta!"],
    },
    "brunor": {
        "mix": [("pm_santa", .6), ("bm_lewis", .4)], "semis": -1.0, "speed": 1.0,
        "death": ["Isso... não acabou..."], "ult": ["Eu vou te esmagar!"],
        "kill": ["Fraco demais!", "Próximo!"], "respawn": ["De volta pra briga!"],
    },
    "vithur": {
        "mix": [("pm_alex", .65), ("am_echo", .35)], "semis": -0.5, "speed": 0.9,
        "death": ["Bem jogado..."], "ult": ["Mil cortes. Nenhum aviso."],
        "kill": ["Silencioso como o veneno.", "Você nem me viu."], "respawn": ["Eu nunca fui embora."],
    },
    "danyel": {
        "mix": [("pm_alex", .6), ("am_puck", .4)], "semis": 1.0, "speed": 1.05,
        "death": ["Deu tudo errado..."], "ult": ["Alvo marcado. Fogo!"],
        "kill": ["A engenharia vence.", "Tudo calculado."], "respawn": ["Ferramentas prontas."],
    },
    "carolyna": {
        "mix": [("pf_dora", .75), ("af_bella", .25)], "semis": 0.0, "speed": 1.0,
        "death": ["O vento... silencia..."], "ult": ["Que os céus te julguem!"],
        "kill": ["Leve como o vento.", "Lenta demais."], "respawn": ["O vento me traz de volta."],
    },
}
CATS = ["death", "ult", "kill", "respawn"]


# ---------------------------------------------------------------- sintese
_K = None


def kokoro(text, mix, speed):
    global _K
    if _K is None:
        from kokoro_onnx import Kokoro
        _K = Kokoro(str(MODELS / "kokoro-v1.0.onnx"), str(MODELS / "voices-v1.0.bin"))
    style = sum(_K.get_voice_style(v) * a for v, a in mix)
    x, sr = _K.create(text, voice=style, speed=speed, lang="pt-br")
    x = np.asarray(x, dtype=np.float64)
    n = int(len(x) * SR / sr)   # 24 kHz -> 44,1 kHz
    return np.interp(np.linspace(0, len(x) - 1, n), np.arange(len(x)), x)


def shift(x, semis):
    """Ajuste pequeno de tom por reamostragem (a duracao ja foi compensada na velocidade da fala)."""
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
    return x / (np.max(np.abs(x)) + 1e-9) * peak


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
    k = 2 ** (h["semis"] / 12.0)
    speed = h["speed"] * {"death": 0.9, "ult": 1.0, "kill": 1.0, "respawn": 1.0}[cat] / k
    x = kokoro(text, h["mix"], speed)
    x = shift(trim(x), h["semis"])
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
