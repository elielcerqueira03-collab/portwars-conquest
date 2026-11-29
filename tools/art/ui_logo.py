#!/usr/bin/env python3
"""Logotipo do jogo (assets/ui/logo.png, 520x190) com a Exo 2 (OFL) no peso maximo.

"PortWars" grande em degrade ciano-gelo -> azul -> rosa, contorno grosso, brilho na aresta de cima e sombra
violeta; "CONQUEST" espacado em ouro; friso com losango. Gerado depois de tools/art/ui_art.py (sobrescreve
o logotipo de pixel). Uso: python tools/art/ui_logo.py
"""
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT = os.path.join(ROOT, "tools", "art", "fonts_src", "Exo2[wght].ttf")
OUT = os.path.join(ROOT, "assets", "ui", "logo.png")
W, H = 520, 190


def font(size, weight):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_axes([weight])
    return f


def mask_text(text, f, spacing=0, stroke=0):
    """Mascara (L) do texto centralizado no canvas, com espacamento extra entre letras."""
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    widths = [f.getlength(c) for c in text]
    total = sum(widths) + spacing * (len(text) - 1)
    return m, d, (W - total) / 2, widths


def draw_spaced(d, x, y, text, f, widths, spacing, fill, stroke=0, stroke_fill=0):
    for c, w in zip(text, widths):
        d.text((x, y), c, font=f, fill=fill, stroke_width=stroke, stroke_fill=stroke_fill)
        x += w + spacing


def vgrad(h, stops):
    """Degrade vertical (lista de (t, (r,g,b)))."""
    col = Image.new("RGB", (1, h))
    for y in range(h):
        t = y / max(1, h - 1)
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t0 <= t <= t1:
                k = (t - t0) / max(1e-6, t1 - t0)
                col.putpixel((0, y), tuple(int(c0[i] + (c1[i] - c0[i]) * k) for i in range(3)))
                break
    return col.resize((W, h))


def layer_text(text, size, weight, y, spacing, stops, stroke, stroke_col, shadow_off, shadow_col):
    f = font(size, weight)
    base, d, x0, widths = mask_text(text, f, spacing)
    draw_spaced(d, x0, y, text, f, widths, spacing, 255)
    outer = Image.new("L", (W, H), 0)
    draw_spaced(ImageDraw.Draw(outer), x0, y, text, f, widths, spacing, 255, stroke, 255)
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    # sombra projetada
    sh = Image.new("RGBA", (W, H), shadow_col + (0,))
    sh.putalpha(ImageChops.offset(outer, *shadow_off))
    out = Image.alpha_composite(out, sh)
    # contorno
    ol = Image.new("RGBA", (W, H), stroke_col + (0,))
    ol.putalpha(outer)
    out = Image.alpha_composite(out, ol)
    # preenchimento em degrade (so na faixa do texto)
    bbox = base.getbbox()
    g = Image.new("RGB", (W, H))
    g.paste(vgrad(bbox[3] - bbox[1], stops), (0, bbox[1]))
    fill = g.convert("RGBA")
    fill.putalpha(base)
    out = Image.alpha_composite(out, fill)
    # brilho na aresta superior das letras
    edge = ImageChops.subtract(base, ImageChops.offset(base, 0, 3))
    hl = Image.new("RGBA", (W, H), (255, 255, 255, 0))
    hl.putalpha(edge.point(lambda v: int(v * 0.85)))
    return Image.alpha_composite(out, hl), outer


def main():
    title, title_mask = layer_text("PortWars", 100, 900, 6, 2,
                                   [(0.0, (232, 252, 255)), (0.45, (110, 196, 255)), (0.75, (196, 120, 240)), (1.0, (255, 121, 168))],
                                   7, (18, 10, 40), (0, 8), (74, 40, 130))
    sub, sub_mask = layer_text("CONQUEST", 32, 800, 136, 14,
                               [(0.0, (255, 240, 180)), (0.55, (255, 205, 110)), (1.0, (255, 150, 60))],
                               4, (30, 14, 20), (0, 4), (90, 30, 60))
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    # aura suave atras do titulo
    glow = Image.new("RGBA", (W, H), (120, 90, 255, 0))
    glow.putalpha(title_mask.filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * 0.45)))
    img = Image.alpha_composite(img, glow)
    img = Image.alpha_composite(img, title)
    # friso com losango entre as linhas
    d = ImageDraw.Draw(img)
    fy = 129
    for x0, x1 in ((70, 238), (282, 450)):
        d.line([(x0, fy), (x1, fy)], fill=(255, 190, 110, 200), width=2)
    d.polygon([(260, fy - 7), (267, fy), (260, fy + 7), (253, fy)], fill=(255, 220, 140, 255), outline=(30, 14, 20, 255))
    img = Image.alpha_composite(img, sub)
    img.save(OUT)
    print("logotipo gerado em assets/ui/logo.png")


if __name__ == "__main__":
    main()
