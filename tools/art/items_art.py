"""Icones da loja -> assets/sprites/items.png (7 colunas = linhas, 3 fileiras = niveis, 24x24).
    python tools/art/items_art.py
"""
import math
from pathlib import Path

from PIL import Image

OUT = Path(__file__).resolve().parents[2] / "assets" / "sprites" / "items.png"
K = (14, 10, 22, 255)


def H(s):
    return tuple(int(s[i:i + 2], 16) for i in (1, 3, 5)) + (255,)


# por nivel: sombra, meio, luz, brilho  (ferro, azul-aco, ouro)
METAL = [[H("#4A4F60"), H("#7D8498"), H("#B4BBCB"), H("#E6EAF2")],
         [H("#1E4A8C"), H("#3A86D8"), H("#7CC4FF"), H("#E0F4FF")],
         [H("#8A4A10"), H("#D8861E"), H("#FFC84A"), H("#FFF4C0")]]
WOOD = [H("#3A2214"), H("#6A4226"), H("#9A6A3E"), H("#C8965A")]
GEMS = [H("#A8B4C8"), H("#4FE0FF"), H("#FF5A6E")]


class Ic:
    def __init__(self):
        self.p = {}

    def put(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 1 <= x < 23 and 1 <= y < 23:
            self.p[x, y] = c

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.put(x, y, c)

    def line(self, x0, y0, x1, y1, w, r):
        """Barra grossa com sombra embaixo e luz em cima."""
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        dx, dy = x1 - x0, y1 - y0
        ln = math.hypot(dx, dy) or 1
        nx, ny = -dy / ln, dx / ln
        for i in range(n + 1):
            for k in range(-w, w + 1):
                t = k / 2
                x, y = x0 + dx * i / n + nx * t, y0 + dy * i / n + ny * t
                self.put(x, y, r[2] if t < 0 else r[1] if t == 0 else r[0])

    def disc(self, cx, cy, rad, r):
        for y in range(24):
            for x in range(24):
                d = math.hypot(x - cx, y - cy)
                if d <= rad:
                    s = .5 - (x - cx) / rad * .3 - (y - cy) / rad * .4
                    self.put(x, y, r[max(0, min(3, int(s * 4)))])

    def poly(self, rows, r):
        """rows: {y: (x0, x1)}"""
        for y, (a, b) in rows.items():
            for x in range(a, b + 1):
                t = (x - a) / max(1, b - a)
                self.put(x, y, r[3] if t < .12 else r[2] if t < .45 else r[1] if t < .8 else r[0])

    def spark(self, x, y, c):
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            self.put(x + dx, y + dy, c)

    def image(self):
        o = {}
        for (x, y) in self.p:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if (x + dx, y + dy) not in self.p:
                    o[x + dx, y + dy] = K
        self.p.update(o)
        im = Image.new("RGBA", (24, 24))
        for (x, y), c in self.p.items():
            if 0 <= x < 24 and 0 <= y < 24:
                im.putpixel((x, y), c)
        return im


def sword(t):
    c, m = Ic(), METAL[t]
    c.line(9, 14, 20 if t else 18, 3 if t else 5, 2 + t, m)
    c.line(5, 12, 11, 18, 2, METAL[2] if t else WOOD)
    c.line(3, 20, 7, 16, 2, WOOD)
    if t:
        c.spark(8, 15, GEMS[t])
    return c


def shield(t):
    c, m = Ic(), METAL[t] if t else [WOOD[0], WOOD[1], WOOD[2], WOOD[3]]
    if t < 2:
        c.poly({y: (4 + max(0, y - 11) * 8 // 11, 19 - max(0, y - 11) * 8 // 11) for y in range(3, 22)}, m)
        c.rect(11, 4, 12, 19, METAL[0][2] if not t else m[3])
        c.rect(6, 9, 17, 10, METAL[0][2] if not t else m[3])
    else:                                    # couraca
        c.poly({y: ((3, 20) if y < 8 else (6, 17)) for y in range(4, 20)}, m)
        c.rect(9, 3, 14, 5, K)
        c.rect(11, 8, 12, 18, m[0])
        c.rect(7, 13, 16, 13, m[0])
        c.spark(11, 10, GEMS[2])
    return c


def orb(t):
    c = Ic()
    g = [[H("#2A4A7A"), H("#4A86C8"), H("#8CC4F0"), H("#E8F8FF")], [H("#3A1E7A"), H("#6E3ED8"), H("#A884FF"), H("#F0E4FF")],
         [H("#6A0E5A"), H("#C82AA8"), H("#FF72DC"), H("#FFE4FA")]][t]
    if t == 0:
        c.poly({y: (12 - min(y - 2, 21 - y, 6), 12 + min(y - 2, 21 - y, 6)) for y in range(3, 21)}, g)
    elif t == 1:
        c.line(4, 21, 14, 9, 2, WOOD)
        c.disc(16, 7, 5, g)
        c.spark(15, 5, g[3])
    else:
        c.disc(12, 11, 8, g)
        for a in range(0, 360, 6):
            c.put(12 + 10.5 * math.cos(math.radians(a)), 12 + 4 * math.sin(math.radians(a)) + 2, METAL[2][2 if a < 180 else 0])
        c.spark(9, 7, g[3])
    return c


def dagger(t):
    c, m = Ic(), METAL[t]
    if t == 1:
        for i in range(3):
            c.line(6 + i * 4, 19, 10 + i * 4, 4 + i, 1, m)
        c.rect(4, 18, 17, 21, WOOD[1])
    else:
        c.line(10, 13, 18, 5, 2, m)
        c.line(7, 12, 12, 17, 1, m)
        c.line(4, 20, 8, 16, 2, WOOD)
        if t:
            c.line(13, 13, 6, 5, 1, m)
            c.spark(9, 14, GEMS[2])
    return c


def chalice(t):
    c, m = Ic(), METAL[t]
    if t == 0:
        for a in range(0, 360, 5):
            c.put(12 + 6 * math.cos(math.radians(a)), 8 + 6 * math.sin(math.radians(a)), METAL[2][1])
        c.disc(12, 17, 4, [H("#145A3A"), H("#2A9A5A"), H("#5AE08A"), H("#D8FFE4")])
    elif t == 1:
        c.poly({y: (5 + max(0, y - 8), 18 - max(0, y - 8)) for y in range(4, 13)}, METAL[2])
        c.rect(7, 4, 16, 5, H("#FF5A6E"))
        c.rect(11, 13, 12, 18, METAL[2][1])
        c.rect(7, 19, 16, 20, METAL[2][2])
    else:
        g = [H("#0E5A34"), H("#1EA85A"), H("#62F09A"), H("#E4FFF0")]
        c.disc(8, 9, 5, g)
        c.disc(15, 9, 5, g)
        c.poly({y: (4 + (y - 10), 19 - (y - 10)) for y in range(10, 19)}, g)
        c.spark(8, 7, g[3])
    return c


def hammer(t):
    c, m = Ic(), METAL[t]
    c.line(5, 21, 15, 9, 2, WOOD)
    if t == 1:
        c.rect(6, 4, 19, 11, m[1])
        c.rect(6, 4, 19, 5, m[2])
        c.rect(18, 3, 21, 12, m[0])
    else:
        c.poly({y: (8 - t * 2, 19 + t) for y in range(4, 11 + t)}, m)
        if t:
            c.spark(13, 8, GEMS[2])
    return c


def boots(t):
    c = Ic()
    r = [WOOD, [H("#1E5A4A"), H("#2E9A7A"), H("#62DCB4"), H("#DCFFF2")], [H("#5A4A0E"), H("#C8A01E"), H("#FFE04A"), H("#FFFBD0")]][t]
    c.poly({y: (9, 15) for y in range(3, 15)}, r)
    c.poly({y: (9, 20) for y in range(14, 19)}, r)
    c.rect(8, 19, 21, 20, WOOD[0])
    c.rect(8, 3, 16, 5, METAL[t][2])
    if t:
        for i in range(3 + t):
            c.line(7, 8 + i * 2, 2, 5 + i * 2, 1, METAL[1])
    return c


def main():
    im = Image.new("RGBA", (24 * 7, 24 * 3))
    for i, f in enumerate((sword, shield, orb, dagger, chalice, hammer, boots)):
        for t in range(3):
            im.paste(f(t).image(), (i * 24, t * 24))
    im.save(OUT)


if __name__ == "__main__":
    main()
