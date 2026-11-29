#!/usr/bin/env python3
"""Fontes da interface a partir da Exo 2 (Google Fonts, licenca OFL: tools/art/fonts_src/OFL_exo2.txt).

Gera assets/fonts/ui_body.png/.json (corpo, SemiBold) e ui_title.png/.json (titulos, Bold) no formato lido
por Gfx::textUi: glifos brancos com alpha (o jogo tinge com a cor do texto), um retangulo por codepoint,
avanco e `yoff` (deslocamento do topo do glifo em relacao ao topo das maiusculas).
Uso: python tools/art/ui_font_ttf.py
"""
import json
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "tools", "art", "fonts_src", "Exo2[wght].ttf")
OUT = os.path.join(ROOT, "assets", "fonts")

CODEPOINTS = sorted(set(list(range(0x20, 0x7F)) + list(range(0xA0, 0x100)) +
                        [0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC]))


def load(size, weight):
    f = ImageFont.truetype(SRC, size)
    f.set_variation_by_axes([weight])
    return f


def build(name, size, weight, gradient, ss=2):
    # supersampling: desenha com ss vezes o tamanho; o jogo reduz na hora de desenhar (texto nitido na janela ampliada)
    size_ui = size
    size = size * ss
    f = load(size, weight)
    cap_top = f.getbbox("H")[1]
    ascent, descent = f.getmetrics()
    pad = 2
    glyphs = []
    for cp in CODEPOINTS:
        ch = chr(cp)
        adv = f.getlength(ch)
        box = f.getbbox(ch)
        if box[2] <= box[0] or box[3] <= box[1]:
            glyphs.append((cp, None, 0, 0, max(1, round(adv))))
            continue
        x0 = min(0, box[0])
        w = max(box[2], round(adv)) - x0 + 1
        h = box[3] - box[1]
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((-x0, -box[1]), ch, font=f, fill=255)
        glyphs.append((cp, im, box[1] - cap_top, x0, max(1, round(adv))))
    # empacota em linhas
    cols_w = 1024
    x = y = row_h = 0
    places = []
    for cp, im, yoff, x0, adv in glyphs:
        if im is None:
            places.append((cp, 0, 0, 0, 0, adv, 0))
            continue
        if x + im.width + pad > cols_w:
            x = 0; y += row_h + pad; row_h = 0
        places.append((cp, x, y, im.width, im.height, adv, yoff))
        row_h = max(row_h, im.height)
        x += im.width + pad
    sheet = Image.new("RGBA", (cols_w, y + row_h + pad), (0, 0, 0, 0))
    meta = []
    k = 0
    for (cp, im, yoff, x0, adv), (_, px, py, w, h, _, _) in zip(glyphs, places):
        if im is not None:
            rgba = Image.new("RGBA", im.size, (0, 0, 0, 0))
            data = []
            for yy in range(im.height):
                for xx in range(im.width):
                    a = im.getpixel((xx, yy))
                    # leve degrade vertical (topo mais claro): ao tingir, o texto ganha volume
                    t = (yy + yoff) / max(1, size)
                    v = 255 - int(gradient * max(0.0, min(1.0, t)))
                    data.append((v, v, 255 if gradient else v, a))
            rgba.putdata(data)
            sheet.paste(rgba, (px, py))
        meta.append({"cp": cp, "x": px, "y": py, "w": w, "h": h, "advance": adv, "yoff": yoff})
        k += 1
    sheet.save(os.path.join(OUT, name + ".png"))
    with open(os.path.join(OUT, name + ".json"), "w", encoding="utf-8") as fp:
        json.dump({"file": "fonts/" + name + ".png", "scale": ss, "lineHeight": (ascent + descent - cap_top) // ss,
                   "baseline": (ascent - cap_top) // ss, "glyphs": meta}, fp, ensure_ascii=False, separators=(",", ":"))
    print("%s: Exo 2 %dpx (folha em %dx) peso %d, %d glifos, folha %dx%d" % (name, size_ui, ss, weight, len(meta), sheet.width, sheet.height))


def main():
    os.makedirs(OUT, exist_ok=True)
    build("ui_body", 11, 600, 0)
    build("ui_title", 17, 700, 40)


if __name__ == "__main__":
    main()
