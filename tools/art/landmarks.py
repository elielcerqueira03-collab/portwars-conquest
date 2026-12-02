"""Marcos de cada mapa -> assets/sprites/landmarks.png (5 celulas de 192x176, base no rodape).

Ordem: vale (moinho quebrado), floresta (arvore anciao luminosa), santuario (cristal dos titas),
ruinas (cabeca de colosso), arena (portal das espadas). Desenho original por codigo, sem fontes externas.
    python tools/art/landmarks.py
"""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

W, H = 192, 176
OUT = Path(__file__).resolve().parents[2] / "assets" / "sprites" / "landmarks.png"
INK = (20, 15, 38)


def outline(im):
    px = im.load()
    out = im.copy()
    op = out.load()
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y][3] == 0 and any(0 <= x + a < im.width and 0 <= y + b < im.height and px[x + a, y + b][3] > 200
                                        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                op[x, y] = INK + (255,)
    return out


def bricks(d, box, base, r, taper=0):
    x0, y0, x1, y1 = box
    for y in range(y0, y1, 8):
        k = (y - y0) / max(1, y1 - y0)
        a, b = x0 + taper * (1 - k), x1 - taper * (1 - k)
        off = 6 if (y // 8) % 2 else 0
        for x in range(int(x0) - off, int(x1), 12):
            l, rr = max(a, x), min(b, x + 11)
            if rr - l < 2:
                continue
            t = (l - a) / max(1, b - a)
            f = 1.18 - 0.62 * t + r.uniform(-.06, .06)
            c = tuple(max(0, min(255, int(v * f))) for v in base)
            d.rectangle([l, y, rr, y + 7], fill=c)
            d.line([l, y, rr, y], fill=tuple(min(255, int(v * 1.14)) for v in c))
            d.line([l, y + 7, rr, y + 7], fill=tuple(int(v * .7) for v in c))


def moss(im, r, n, cols):
    px = im.load()
    for _ in range(n):
        x = r.randrange(im.width)
        for y in range(im.height):
            if px[x, y][3] > 0:
                for k in range(r.randrange(2, 7)):
                    if y + k < im.height and px[x, y + k][3] > 0:
                        px[x, y + k] = r.choice(cols) + (255,)
                break


def vale():
    r = random.Random(1)
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    bricks(d, (64, 64, 128, H), (126, 112, 132), r, 14)
    d.polygon([(70, 66), (96, 30), (122, 66)], fill=(112, 48, 62))
    d.polygon([(70, 66), (96, 30), (96, 66)], fill=(160, 68, 74))
    for y in range(38, 66, 6):
        d.line([(96 - (y - 30) * .7, y), (96 + (y - 30) * .7, y)], fill=(84, 36, 54))
    d.rectangle([86, 144, 106, H], fill=(52, 34, 40))
    d.pieslice([86, 134, 106, 154], 180, 360, fill=(52, 34, 40))
    d.rectangle([90, 92, 102, 108], fill=(255, 196, 92))
    d.line([96, 92, 96, 108], fill=(70, 44, 44))
    d.line([90, 100, 102, 100], fill=(70, 44, 44))
    cx, cy = 96, 62
    for i, ln in enumerate((58, 58, 34, 58)):   # uma pa quebrada
        a = math.radians(24 + i * 90)
        ux, uy, vx, vy = math.cos(a), math.sin(a), -math.sin(a), math.cos(a)
        d.line([cx, cy, cx + ux * ln, cy + uy * ln], fill=(96, 62, 46), width=4)
        for k in range(16, ln - 3, 7):
            d.polygon([(cx + ux * k, cy + uy * k), (cx + ux * (k + 5), cy + uy * (k + 5)),
                       (cx + ux * (k + 5) + vx * 14, cy + uy * (k + 5) + vy * 14), (cx + ux * k + vx * 14, cy + uy * k + vy * 14)],
                      fill=(206, 190, 170) if k % 2 else (176, 156, 146))
    d.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], fill=(220, 166, 74))
    d.ellipse([cx - 2, cy - 2, cx + 2, cy + 2], fill=INK)
    moss(im, r, 16, [(70, 110, 66), (92, 140, 74)])
    return im


def floresta():
    r = random.Random(4)
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    for dx, w in ((-40, 12), (-22, 18), (24, 18), (44, 11)):
        d.polygon([(96, 120), (96 + dx - w / 2, H), (96 + dx + w / 2, H)], fill=(58, 42, 52))
    for y in range(58, H):
        k = (y - 58) / (H - 58)
        w = 15 + 14 * k * k + 2 * math.sin(y * .2)
        for x in range(int(96 - w), int(96 + w)):
            t = (x - 96 + w) / (2 * w)
            f = 1.25 - .75 * t + .12 * math.sin(x * 1.1 + y * .13)
            im.putpixel((x, y), tuple(int(v * f) for v in (92, 64, 62)) + (255,))
    for x0, y0, x1, y1, w in ((96, 92, 42, 52, 8), (98, 84, 150, 50, 8), (96, 76, 84, 34, 7)):
        d.line([x0, y0, x1, y1], fill=(78, 54, 56), width=w)
    blobs = [(44, 48, 30), (148, 48, 30), (84, 30, 32), (116, 34, 30), (66, 40, 26), (132, 40, 24), (30, 62, 18), (164, 62, 18)]
    for sh, c in ((5, (18, 58, 68)), (0, (30, 96, 92)), (-5, (46, 140, 118)), (-9, (86, 192, 142))):
        for bx, by, br in blobs:
            q = br * (1 if sh == 5 else .95 if sh == 0 else .66 if sh == -5 else .34)
            for _ in range(int(q * 8)):
                a = r.uniform(0, 6.3)
                m = q * math.sqrt(r.random())
                x, y = bx + math.cos(a) * m + sh * .5, by + math.sin(a) * m * .75 + sh
                d.rectangle([x - 2, y - 1, x + 2, y + 2], fill=c)
    d.ellipse([84, 112, 108, 144], fill=(30, 22, 34))
    d.ellipse([88, 117, 104, 140], fill=(60, 210, 190))
    d.ellipse([92, 122, 100, 135], fill=(220, 255, 240))
    for x, y in ((62, 164), (74, 170), (124, 166), (136, 171)):
        d.ellipse([x - 6, y - 5, x + 6, y + 2], fill=(206, 84, 150))
        d.rectangle([x - 2, y, x + 1, H], fill=(230, 206, 200))
        d.point([(x - 2, y - 3), (x + 2, y - 2)], fill=(255, 220, 240))
    return im


def santuario():
    r = random.Random(7)
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    bricks(d, (44, 152, 148, H), (120, 126, 150), r)
    bricks(d, (58, 138, 134, 152), (136, 142, 166), r)
    for x, t, w, ln in ((66, -14, 14, 60), (126, 14, 14, 58), (78, -5, 18, 86), (114, 6, 17, 80), (96, 0, 25, 122)):
        tip, base = (x + t, 138 - ln), 140
        d.polygon([(x - w, base - 14), (x + t - w * .5, 138 - ln * .72), tip, (x, base)], fill=(150, 226, 255))
        d.polygon([(x + w, base - 14), (x + t + w * .5, 138 - ln * .72), tip, (x, base)], fill=(64, 100, 206))
        d.polygon([(x - w * .25, base - 18), (x + t - w * .15, 138 - ln * .74), tip, (x + w * .2, base - 10)], fill=(98, 164, 244))
        d.line([(x - w * .6, base - 16), (x + t - w * .3, 138 - ln * .74)], fill=(230, 250, 255))
    for x in (52, 138):
        bricks(d, (x - 9, 92, x + 9, 152), (132, 138, 160), r)
        d.rectangle([x - 12, 86, x + 12, 92], fill=(170, 176, 196))
        d.ellipse([x - 5, 74, x + 5, 86], fill=(255, 210, 110))
        d.ellipse([x - 2, 77, x + 2, 82], fill=(255, 250, 220))
    for x in range(60, 134, 14):
        d.rectangle([x, 158, x + 5, 166], fill=(96, 214, 240))
        d.point((x + 2, 160), fill=(240, 255, 255))
    return im


def ruinas():
    r = random.Random(9)
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    for y in range(26, H):
        k = (y - 26) / (H - 26)
        w = 50 + 12 * math.sin(k * 2.6) - (14 if k < .12 else 0)
        for x in range(int(96 - w), int(96 + w)):
            t = (x - 96 + w) / (2 * w)
            n = r.uniform(-.04, .04) + .05 * math.sin(x * .35 + y * .22)
            f = 1.2 - .7 * t + n
            im.putpixel((x, y), tuple(int(v * f) for v in (138, 124, 128)) + (255,))
    d.rectangle([40, 44, 152, 60], fill=(168, 128, 74))
    d.rectangle([40, 44, 152, 47], fill=(226, 182, 104))
    d.rectangle([40, 58, 152, 60], fill=(102, 72, 56))
    for x in range(46, 150, 15):
        d.polygon([(x, 44), (x + 5, 28), (x + 10, 44)], fill=(190, 146, 82))
        d.line([(x + 1, 44), (x + 5, 29)], fill=(236, 196, 120))
    d.polygon([(58, 74), (88, 80), (86, 88), (58, 82)], fill=(82, 70, 82))
    d.polygon([(134, 74), (106, 80), (108, 88), (134, 82)], fill=(70, 60, 76))
    d.rectangle([64, 87, 84, 96], fill=(36, 26, 44))
    d.rectangle([110, 87, 130, 96], fill=(36, 26, 44))
    for x in (71, 117):
        d.rectangle([x, 88, x + 6, 95], fill=(255, 132, 60))
        d.rectangle([x + 2, 90, x + 4, 93], fill=(255, 226, 150))
    d.polygon([(92, 86), (102, 86), (110, 120), (84, 120)], fill=(156, 140, 140))
    d.polygon([(99, 86), (102, 86), (110, 120), (100, 120)], fill=(88, 76, 88))
    d.rectangle([70, 134, 124, 140], fill=(48, 36, 52))
    d.line([70, 141, 124, 141], fill=(176, 160, 156))
    for pts in ([(120, 60), (126, 78), (118, 92), (130, 112), (122, 136)], [(60, 110), (70, 122), (62, 146)]):
        d.line(pts, fill=(46, 36, 52), width=2)
    d.polygon([(34, 60), (34, 26), (70, 24), (48, 40)], fill=(0, 0, 0, 0))
    moss(im, r, 46, [(66, 88, 70), (88, 116, 74), (54, 74, 66)])
    for _ in range(20):
        x, s = r.randrange(18, 170), r.randrange(5, 15)
        c = r.randrange(70, 120)
        d.polygon([(x - s, H), (x - s * .6, H - s * .8), (x + s * .4, H - s), (x + s, H)], fill=(c, c - 8, c + 4))
    return im


def arena():
    r = random.Random(11)
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    for x in (34, 130):
        bricks(d, (x, 62, x + 28, H), (136, 110, 116), r)
        d.rectangle([x - 4, 56, x + 32, 63], fill=(186, 150, 132))
        d.rectangle([x - 4, 166, x + 32, H], fill=(110, 86, 98))
    for a in range(180, 361, 2):
        t = math.radians(a)
        for q in range(34, 62):
            x, y = 96 + math.cos(t) * q, 62 + math.sin(t) * q * .82
            f = 1.2 - .5 * (x - 34) / 124 - (.28 if (a // 14) % 2 else 0)
            d.rectangle([x, y, x + 1, y + 1], fill=tuple(int(v * f) for v in (150, 120, 120)))
    for s in (1, -1):   # espadas cruzadas
        x0, y0, x1, y1 = 96 - 30 * s, 64, 96 + 28 * s, 6
        d.line([x0, y0, x1, y1], fill=(198, 206, 226), width=6)
        d.line([x0 - 1, y0 - 1, x1 - 1, y1 - 1], fill=(250, 252, 255), width=1)
        d.line([x0 - 4 * s, y0 - 18, x0 + 18 * s, y0 + 1], fill=(224, 170, 74), width=5)
        d.line([x0, y0, x0 - 8 * s, y0 + 9], fill=(112, 60, 52), width=6)
    d.ellipse([86, 22, 106, 42], fill=(180, 44, 66))
    d.ellipse([89, 25, 99, 35], fill=(244, 110, 110))
    for x in (40, 136):
        d.polygon([(x, 74), (x + 16, 74), (x + 16, 128), (x + 8, 118), (x, 128)], fill=(150, 34, 58))
        d.line([x + 1, 75, x + 1, 124], fill=(214, 72, 84))
        d.ellipse([x + 4, 86, x + 12, 94], fill=(240, 190, 90))
    moss(im, r, 18, [(80, 112, 70), (104, 140, 80)])
    return im


def main():
    sheet = Image.new("RGBA", (W * 5, H), (0, 0, 0, 0))
    for i, f in enumerate((vale, floresta, santuario, ruinas, arena)):
        sheet.paste(outline(f()), (i * W, 0))
    sheet.save(OUT)


if __name__ == "__main__":
    main()
