"""Base comum da arte do Santuario dos Titas: tela de pixels, paleta e ruido deterministico."""
import math

from PIL import Image


def C(value, alpha=255):
    s = value.lstrip("#")
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), alpha)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (int(a[3] + (b[3] - a[3]) * t),)


def shade(c, k):
    return (max(0, min(255, int(c[0] * k))), max(0, min(255, int(c[1] * k))), max(0, min(255, int(c[2] * k))), c[3])


def alpha(c, a):
    return (c[0], c[1], c[2], a)


def h2(x, y, s=0):
    v = (x * 374761393 + y * 668265263 + s * 2246822519 + 1013904223) & 0xFFFFFFFF
    v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((v ^ (v >> 16)) & 0xFFFF) / 65535.0


def vnoise(x, y, s=0, scale=4.0):
    """Ruido de valor suave (bilinear) em [0,1]."""
    fx, fy = x / scale, y / scale
    ix, iy = int(math.floor(fx)), int(math.floor(fy))
    tx, ty = fx - ix, fy - iy
    tx = tx * tx * (3 - 2 * tx)
    ty = ty * ty * (3 - 2 * ty)
    a = h2(ix, iy, s); b = h2(ix + 1, iy, s); c = h2(ix, iy + 1, s); d = h2(ix + 1, iy + 1, s)
    return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty


def fbm(x, y, s=0, scale=8.0, oct=3):
    v, amp, tot = 0.0, 1.0, 0.0
    for o in range(oct):
        v += vnoise(x, y, s + o * 31, scale / (2 ** o)) * amp
        tot += amp
        amp *= 0.5
    return v / tot


BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def dither(x, y, t):
    """True se o pixel deve usar a cor seguinte num degrade com padrao Bayer 4x4."""
    return t * 16 > BAYER[y & 3][x & 3] + 0.5


class Cv:
    def __init__(self, w, h, wrap=False):
        self.w, self.h, self.wrap = w, h, wrap
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        self.px = self.im.load()

    def get(self, x, y):
        if self.wrap:
            x %= self.w
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.px[x, y]
        return (0, 0, 0, 0)

    def set(self, x, y, c):
        if c is None:
            return
        x, y = int(x), int(y)
        if self.wrap:
            x %= self.w
        if not (0 <= x < self.w and 0 <= y < self.h):
            return
        a = c[3]
        if a >= 255:
            self.px[x, y] = c
            return
        if a <= 0:
            return
        o = self.px[x, y]
        if o[3] == 0:
            self.px[x, y] = c
            return
        na, oa = a / 255.0, o[3] / 255.0
        out = na + oa * (1 - na)
        self.px[x, y] = tuple(int((c[i] * na + o[i] * oa * (1 - na)) / out) for i in range(3)) + (int(out * 255),)

    def clear(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[x, y] = (0, 0, 0, 0)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.set(x, y, c)

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / max(1, n)
            self.set(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t), c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.set(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / max(0.5, rx)) ** 2 + ((y - cy) / max(0.5, ry)) ** 2 <= 1.0:
                    self.set(x, y, c)

    def poly(self, pts, c):
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            xs = []
            n = len(pts)
            for i in range(n):
                (ax, ay), (bx, by) = pts[i], pts[(i + 1) % n]
                if (ay <= y + 0.5 < by) or (by <= y + 0.5 < ay):
                    xs.append(ax + (y + 0.5 - ay) * (bx - ax) / (by - ay))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(round(xs[i])), int(round(xs[i + 1]))):
                    self.set(x, y, c)

    def outline(self, col, diag=False):
        """Contorno de 1 px em volta de tudo que e opaco."""
        src = [[self.px[x, y][3] > 0 for x in range(self.w)] for y in range(self.h)]
        nb = [(1, 0), (-1, 0), (0, 1), (0, -1)] + ([(1, 1), (-1, -1), (1, -1), (-1, 1)] if diag else [])
        for y in range(self.h):
            for x in range(self.w):
                if src[y][x]:
                    continue
                for dx, dy in nb:
                    xx, yy = x + dx, y + dy
                    if self.wrap:
                        xx %= self.w
                    if 0 <= xx < self.w and 0 <= yy < self.h and src[yy][xx]:
                        self.px[x, y] = col
                        break

    def paste(self, other, ox, oy):
        for y in range(other.h):
            for x in range(other.w):
                c = other.px[x, y]
                if c[3]:
                    self.set(ox + x, oy + y, c)

    def save(self, path):
        self.im.save(path)


# ------------------------------------------------ paleta (crepusculo mistico, luzes quentes)
INK = C("#140f1e")
INK2 = C("#231a30")

GRASS_L = C("#b6e86a")
GRASS = C("#74c04c")
GRASS_M = C("#4e9a3e")
GRASS_D = C("#2f6a3a")
DIRT_L = C("#a8774e")
DIRT = C("#7f5439")
DIRT_M = C("#633f2f")
DIRT_D = C("#462b26")
PEBBLE = C("#b99a72")

ROCK_L = C("#8e93b4")
ROCK = C("#636887")
ROCK_M = C("#4a4d68")
ROCK_D = C("#32334a")
MOSS = C("#6f9a42")
MOSS_L = C("#a3cf5e")

STONE_L = C("#d8ccb0")
STONE = C("#ad9f85")
STONE_M = C("#857861")
STONE_D = C("#5b4f43")
MORTAR = C("#3e3530")
GOLD = C("#e3b955")
GOLD_L = C("#ffe596")
GOLD_D = C("#8f5e26")

WOOD_L = C("#c98d54")
WOOD = C("#9a6238")
WOOD_M = C("#744628")
WOOD_D = C("#4a2c1d")
IRON = C("#5d6375")
IRON_L = C("#a2aabf")

CAVE_BK = C("#2b2237")
CAVE_BK2 = C("#35293f")
CAVE_BK3 = C("#211a2b")
BRICK_BK = C("#3a3142")
BRICK_BK2 = C("#2c2534")
BRICK_BKL = C("#4a3f52")

WATER_L = C("#bff2ff")
WATER = C("#4fb3e6")
WATER_M = C("#2d7fc4")
WATER_D = C("#1d4a8c")

CRYSTAL_L = C("#e8fbff")
CRYSTAL = C("#79e2ff")
CRYSTAL_M = C("#3e9be0")
CRYSTAL_D = C("#2a4f9e")

EMBER_L = C("#fff0a0")
EMBER = C("#ffb43c")
EMBER_M = C("#f06a2a")
EMBER_D = C("#a3302a")

LEAF_L = C("#9fd86a")
LEAF = C("#5fa64a")
LEAF_M = C("#3d7a42")
LEAF_D = C("#24503a")
BARK_L = C("#8a6a58")
BARK = C("#5e4438")
BARK_D = C("#3a2a26")

SPORE = C("#c6ff9a")
VIOLET = C("#9a6ad8")
VIOLET_L = C("#d6b4ff")
TEAL = C("#3ecfb0")
