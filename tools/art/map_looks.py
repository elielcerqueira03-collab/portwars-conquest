"""Cara propria de cada mapa: chao (tilesets/sanctuary_<nome>.png) e natureza (sprites/decor_<nome>.png).

Parte das folhas do Santuario (que continua com a cara dele), troca as cores por faixa, muda o desenho da terra
e redesenha arvores, pinheiros e arbustos. Linha 4 da decoracao (novas em todos): pinheiro, arbusto, cerca, caixa, placa.
    python tools/art/map_looks.py
"""
import colorsys
import math
import random
from pathlib import Path

from PIL import Image

R = Path(__file__).resolve().parents[2] / "assets"
OUT = (14, 10, 20, 255)


def hx(s):
    return [tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) for c in s.split()]


# rampas do escuro ao claro
LOOKS = {
    "sanctuary": dict(leaf=hx("#123A2A #1F5C34 #2F8A3E #5CB84A #A4E25C"), tree="round", bark=hx("#2E1C18 #4E3024 #74492F")),
    "valley": dict(grass=hx("#5E5A1C #8E8A28 #C2B23C #E6D65C #FBF0A0"), dirt=hx("#3E2016 #6A3A22 #96582E #BC7C42 #DEA868"),
                   rock=hx("#4A4048 #6E6068 #958488 #BCAAA4 #DCCEBE"), stone=hx("#6A5A52 #958070 #BCA68C #DCCAA8 #F4E8C8"),
                   wood=hx("#3A1E12 #64381E #8E562C #B87A42 #DCA468"), leaf=hx("#5A1E14 #96381A #D0661E #F09A34 #FFD06A"),
                   bark=hx("#4A3A38 #A89C92 #E8E0D2"), tree="birch", pat="strata"),
    "forest": dict(grass=hx("#0C2E34 #12504A #1C7A62 #3CAA7C #8CE0A4"), dirt=hx("#17131E #2A2230 #413444 #5C4A58 #7C6674"),
                   rock=hx("#1C2C34 #2E4650 #46646A #648682 #8CAA9A"), stone=hx("#28343A #3E5054 #5A6E6C #7E9288 #A8B8A4"),
                   wood=hx("#1E1418 #38262A #543A3A #74544C #967262"), leaf=hx("#082428 #0E3E3C #166052 #2A8866 #62BC84"),
                   bark=hx("#1A1218 #34242A #52383A"), tree="giant", pat="roots"),
    "ruins": dict(grass=hx("#4A3A1E #6E5A2A #948040 #B8A660 #D8CC90"), dirt=hx("#33201E #573230 #7E4A40 #A66A56 #CC9478"),
                  rock=hx("#3A2E40 #564662 #786484 #9C88A4 #C2B0C2"), stone=hx("#58403E #845E54 #AE8270 #D2A890 #F0CEB4"),
                  wood=hx("#2C1A1A #4C2E2A #6E463A #94664E #BA8C6C"), leaf=hx("#3A2A1C #5E4424 #866636 #AC8C50 #D0B878"),
                  bark=hx("#241A1C #46363A #6C5658"), tree="dead", pat="cracks"),
    "arena": dict(grass=hx("#7A4E22 #A8742E #D2A248 #EEC870 #FFE8A8"), dirt=hx("#5A3620 #8A5A30 #B88448 #DCAE6C #F6D69A"),
                  rock=hx("#4E3A34 #765A4C #A08068 #C6A688 #E6CCA8"), stone=hx("#6A4636 #9A6C4C #C69870 #E6C298 #FCE6C4"),
                  wood=hx("#3A1418 #681E20 #962E28 #C04C38 #E07A58"), leaf=hx("#22381C #3A5A26 #5C8034 #86A64A #BCD07A"),
                  bark=hx("#3A2A20 #5E4632 #86684A"), tree="cypress", pat="slabs"),
}
PLAIN_WOOD = hx("#3A1E12 #64381E #8E562C #B87A42 #DCA468")


def lum(c):
    return (c[0] * .3 + c[1] * .59 + c[2] * .11) / 255


def pick(ramp, t):
    t = max(0.0, min(1.0, t)) * (len(ramp) - 1)
    return ramp[min(len(ramp) - 1, int(t + .5))]


def is_green(c):
    h, s, v = colorsys.rgb_to_hsv(*[x / 255 for x in c[:3]])
    return .17 < h < .45 and s > .28


def recolor(im, L, row_ramp):
    im = im.copy()
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            c = px[x, y]
            if c[3] == 0 or lum(c) < .085:
                continue
            if is_green(c):
                px[x, y] = pick(L["grass"], (lum(c) - .18) / .62) + (c[3],)
                continue
            ramp = row_ramp(x, y)
            if ramp:
                px[x, y] = pick(L[ramp], (lum(c) - .10) / .62) + (c[3],)
    return im


def pattern(im, L):
    """Muda o desenho da terra por dentro (a grama e o contorno ficam)."""
    px = im.load()
    d = L["dirt"]
    dirt = set(d)
    for y in range(32):
        for x in range(im.width):
            c = px[x, y]
            if c[3] == 0 or tuple(c[:3]) not in dirt:
                continue
            u, v, i = x % 16, y % 16, 2
            if L["pat"] == "strata":
                w = (v + round(1.2 * math.sin(u * math.pi / 8))) % 8
                i = 3 if w == 5 else 1 if w in (0, 1) else 2
                if (u * 7 + v * 5) % 29 == 0:
                    i -= 1
            elif L["pat"] == "roots":
                r = (u + round(2 * math.sin(v * math.pi / 8))) % 16
                i = 3 if r == 4 else 2 if r in (5, 12) else 1 if (u * 5 + v * 11) % 17 else 0
            elif L["pat"] == "cracks":
                k = (u * 3 + v * 2 + (v // 5) * 4) % 16
                i = 0 if k == 3 and v % 5 else 3 if (u * 11 + v * 7) % 37 == 0 else 2
            elif L["pat"] == "slabs":
                off = 0 if v < 8 else 8
                i = 1 if v % 8 == 7 or (u + off) % 16 == 15 else 3 if v % 8 == 0 else 2
                if (u * 13 + v * 5) % 41 == 0:
                    i = 1
            px[x, y] = d[i] + (c[3],)


# ------------------------------------------------------------------ plantas (celulas de 64, base em y=63)
class Cell:
    def __init__(self):
        self.p = {}

    def put(self, x, y, c):
        if 0 <= x < 64 and 0 <= y < 64:
            self.p[int(x), int(y)] = c if len(c) == 4 else c + (255,)

    def blob(self, cx, cy, rx, ry, ramp, seed, dith=.55):
        rnd = random.Random(seed)
        for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                dx, dy = (x - cx) / rx, (y - cy) / ry
                if dx * dx + dy * dy + rnd.uniform(-.10, .10) <= 1:
                    self.put(x, y, pick(ramp, .5 - dx * .28 - dy * .45 + rnd.uniform(-dith, dith) * .22))

    def trunk(self, x0, x1, y0, y1, ramp, flare=2):
        for y in range(y0, y1 + 1):
            f = max(0, flare - (y1 - y))
            for x in range(x0 - f, x1 + f + 1):
                t = (x - x0 + f) / max(1, x1 - x0 + 2 * f)
                self.put(x, y, ramp[2] if t < .35 else ramp[1] if t < .75 else ramp[0])

    def image(self):
        o = {}
        for (x, y) in self.p:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (x + dx, y + dy)
                if q not in self.p and 0 <= q[0] < 64 and 0 <= q[1] < 64:
                    o[q] = OUT
        self.p.update(o)
        im = Image.new("RGBA", (64, 64))
        for q, c in self.p.items():
            im.putpixel(q, c)
        return im


def tree(L):
    c, leaf, bark = Cell(), L["leaf"], L["bark"]
    k = L["tree"]
    if k == "birch":
        c.trunk(30, 33, 22, 63, bark)
        for y in (30, 37, 41, 48, 55):
            c.put(30 + y % 3, y, bark[0])
            c.put(31 + y % 2, y, bark[0])
        for i, (x, y, rx, ry) in enumerate(((24, 24, 11, 9), (41, 22, 11, 9), (32, 14, 13, 11), (32, 27, 10, 7))):
            c.blob(x, y, rx, ry, leaf, i)
    elif k == "giant":
        c.trunk(27, 36, 20, 63, bark, 5)
        for y in range(26, 60, 3):
            c.put(28 + (y * 7) % 8, y, bark[0])
            c.put(28 + (y * 7) % 8, y + 1, bark[0])
        for i, (x, y, rx, ry) in enumerate(((14, 25, 12, 8), (50, 24, 12, 8), (23, 13, 14, 10), (42, 12, 14, 10), (32, 22, 17, 9))):
            c.blob(x, y, rx, ry, leaf, i + 9)
        for x in (8, 13, 19, 45, 51, 56):                      # cipos pendurados
            for y in range(30, 36 + (x * 5) % 9):
                c.put(x, y, leaf[2 if y % 3 else 3])
    elif k == "dead":
        c.trunk(30, 34, 26, 63, bark, 3)
        for x, y, vx, n in ((31, 30, -1, 14), (33, 27, 1, 13), (32, 36, 1, 9), (31, 42, -1, 8), (32, 26, 0, 14)):
            fx = float(x)
            for i in range(n):
                fx += vx * .9 + (.4 if vx == 0 and i % 3 == 0 else 0)
                for t in range(2 if i < n * .6 else 1):
                    c.put(round(fx) + t, y - i, bark[1 if t else 2])
        for i, (x, y) in enumerate(((20, 18), (45, 16), (34, 12), (41, 29))):
            c.blob(x, y, 3, 2.2, leaf, i)
    else:                                                      # cipreste
        c.trunk(30, 33, 52, 63, bark)
        c.blob(32, 30, 8, 27, leaf, 4)
    return c.image()


def pine(L):
    c, leaf = Cell(), L["leaf"]
    c.trunk(30, 33, 50, 63, L["bark"])
    rnd = random.Random(5)
    for top, h, w in ((36, 20, 20), (24, 22, 17), (12, 20, 13), (2, 18, 9)):
        for y in range(top, top + h):
            r = w * (y - top) / h - (y % 3 == 0) * 1.2
            for x in range(int(32 - r), int(32 + r) + 1):
                c.put(x, y, pick(leaf, .85 - (x - 32 + r) / (2 * r + .1) * .5 - (y - top) / h * .38 + rnd.uniform(-.1, .1)))
    return c.image()


def bush(name, L):
    c = Cell()
    for i, (x, y, rx, ry) in enumerate(((22, 57, 9, 7), (42, 58, 9, 6), (32, 54, 11, 9))):
        c.blob(x, y, rx, ry, L["leaf"], i + 30)
    rnd = random.Random(8)
    berry = {"valley": (150, 30, 60), "forest": (170, 130, 250), "ruins": (230, 120, 60), "arena": (250, 240, 220)}.get(name, (255, 150, 190))
    for _ in range(9):
        q = rnd.randrange(16, 48), rnd.randrange(47, 61)
        if q in c.p:
            c.put(q[0], q[1], berry)
    return c.image()


def fence(w):
    c = Cell()
    for x0 in (12, 30, 48):
        for y in range(44, 64):
            for i in range(4):
                c.put(x0 + i, y, w[3 if i == 0 else 2 if i < 3 else 1])
    for y0 in (48, 56):
        for x in range(8, 58):
            for i in range(3):
                c.put(x, y0 + i, w[4 if i == 0 else 2 if i == 1 else 1])
    return c.image()


def crate(w):
    c = Cell()
    for y in range(44, 64):
        for x in range(22, 42):
            e = x in (22, 23, 40, 41) or y in (44, 45, 62, 63)
            d = abs((x - 22) - (y - 44)) < 2
            c.put(x, y, w[4] if e and (y < 46 or x < 24) else w[3] if e or d else w[1] if (y - 44) % 5 == 0 else w[2])
    return c.image()


def sign(w):
    c = Cell()
    c.trunk(30, 33, 46, 63, w, 0)
    for y in range(38, 50):
        for x in range(20, 48 - abs(y - 44) // 2):
            c.put(x, y, w[4] if y == 38 else w[2] if y < 48 else w[1])
    for x in range(24, 40):
        c.put(x, 42, w[0])
        if x < 35:
            c.put(x, 45, w[0])
    return c.image()


def ramp_tiles(x, y):
    mats = ("dirt", "rock", "stone", "wood")
    r = y // 16
    if r < 8:
        return mats[r // 2]
    if r == 8:
        return "wood"
    return mats[min(3, x // 64)] if r in (10, 11, 12) else None


def ramp_deco(x, y):
    i = (y // 64) * 8 + x // 64
    return "rock" if i == 6 else "wood" if i == 7 else "stone" if i in (20, 21, 22) else None


def main():
    tiles = Image.open(R / "tilesets/sanctuary.png").convert("RGBA")
    deco = Image.open(R / "sprites/decor_sanctuary.png").convert("RGBA").crop((0, 0, 512, 192))
    for name, L in LOOKS.items():
        base = name == "sanctuary"
        wood = L.get("wood", PLAIN_WOOD)
        d = Image.new("RGBA", (512, 256))
        d.paste(deco if base else recolor(deco, L, ramp_deco), (0, 0))
        if not base:
            t = recolor(tiles, L, ramp_tiles)
            pattern(t, L)
            t.save(R / ("tilesets/sanctuary_%s.png" % name))
            d.paste(tree(L), (0, 0))
        for i, im in enumerate((pine(L), bush(name, L), fence(wood), crate(wood), sign(wood))):
            d.paste(im, (i * 64, 192))
        d.save(R / ("sprites/decor_sanctuary%s.png" % ("" if base else "_" + name)))
        print("ok", name)


if __name__ == "__main__":
    main()
