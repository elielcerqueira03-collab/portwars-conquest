"""Retratos 96x96 (seleção de herói e HUD) a partir das folhas HD.

Usa o mesmo fundo, anel e moldura de generate_art.portrait_image, mas recorta o
busto do quadro idle0 (equipe 0) de assets/sprites/heroes_v3/<id>.png.
Só refaz o retrato de quem já tem folha HD.

    python tools/art/hd_portraits.py            # todos os HD
    python tools/art/hd_portraits.py carolyna   # só esses
"""
import os
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import generate_art as GA  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
KEYS = ["elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"]
CROP_W, CROP_H, SCALE = 18, 20, 4
# ajuste horizontal do recorte (px da celula): rabo de cavalo puxa o centro para tras
SHIFT = {"carolyna": 3}


def bust(hid):
    sheet = Image.open(ROOT / "assets/sprites/heroes_v3" / f"{KEYS[hid]}.png").convert("RGBA")
    cell = sheet.height // 4
    fr = sheet.crop((0, 0, cell, cell))
    a = fr.getchannel("A").load()
    top = next(y for y in range(cell) if any(a[x, y] for x in range(cell)))
    # centro da cabeca: media das colunas opacas nas 8 linhas de cima (sem a arma, que fica nas bordas)
    xs = [x for y in range(top, min(cell, top + 8)) for x in range(4, cell - 4) if a[x, y]]
    cx = round(sum(xs) / len(xs)) if xs else cell // 2
    cx += SHIFT.get(KEYS[hid], 0)
    x0 = max(0, min(cell - CROP_W, cx - CROP_W // 2))
    y0 = max(0, top - 1)
    crop = fr.crop((x0, y0, x0 + CROP_W, y0 + CROP_H))
    return crop.resize((CROP_W * SCALE, CROP_H * SCALE), Image.Resampling.NEAREST)


def portrait(hid):
    spec = GA.HEROES[hid]
    accent = GA.C(spec["palette"][2])
    im = Image.new("RGBA", (96, 96), GA.C("#15121F"))
    P = GA.Pix(96, 96)
    for y in range(96):
        P.rect(0, y, 95, y, GA.mix(GA.C("#241B34"), GA.C("#0E0C16"), y / 95))
    for i in range(28):
        P.put(GA.hash2(i, hid, 3) % 96, GA.hash2(i, hid, 7) % 96, GA.C("#3A304C"))
    P.ring(48, 49, 38, GA.shade(accent, 0.45))
    P.ring(48, 49, 36, GA.shade(accent, 0.7))
    im = P.im.copy()
    sprite = bust(hid)
    im.paste(sprite, (12, 9), sprite)
    Q = GA.Pix(96, 96)
    Q.im = im
    Q.px = im.load()
    Q.rect(0, 0, 95, 3, GA.shade(accent, 0.8))
    Q.rect(0, 92, 95, 95, GA.shade(accent, 0.5))
    Q.rect(0, 0, 3, 95, GA.C("#0D0B13"))
    Q.rect(92, 0, 95, 95, GA.C("#0D0B13"))
    for x in (5, 90):
        for y in (8, 48, 88):
            Q.put(x, y, GA.GOLD_L)
    return GA.outline(im, GA.C("#0A0810"))


def main(names):
    for hid, key in enumerate(KEYS):
        if names and key not in names:
            continue
        if not (ROOT / "assets/sprites/heroes_v3" / f"{key}.png").exists():
            continue
        out = ROOT / "assets/heroes" / key / "portrait.png"
        portrait(hid).save(out)
        print("retrato", out.relative_to(ROOT))


if __name__ == "__main__":
    main(sys.argv[1:])
