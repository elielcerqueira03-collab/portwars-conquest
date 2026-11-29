import math
import os

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "sprites")
SS = 4

RING_FRAMES = 12
BEAM = (0, 32, 32, 64)
SOUL = (32, 32, 16, 16, 4)
LINE = (112, 32, 32, 8)
STAR = (112, 40, 8, 8)
FOG = (144, 32, 128, 48)
PETAL = (272, 32, 8, 8)
LEAF = (280, 32, 8, 8)
MOTE = (288, 32, 8, 8)
EMBER = (296, 32, 8, 8)
WISP = (304, 32, 8, 8)
SHARD = (312, 32, 8, 8)


def scaled(w, h):
    im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def finish(canvas, w, h):
    return canvas.resize((w, h), Image.LANCZOS)


def ring_frame(f):
    cell, d = scaled(32, 32)
    cx = cy = 16 * SS
    r = (4.2 + f * 0.92) * SS
    layers = ((4.6 * SS, 42), (2.6 * SS, 105), (1.25 * SS, 245))
    for width, alpha in layers:
        w = max(1, int(width))
        d.ellipse([cx - r - w / 2, cy - r - w / 2, cx + r + w / 2, cy + r + w / 2],
                  outline=(255, 255, 255, alpha), width=w)
    d.arc([cx - r - SS, cy - r - SS, cx + r + SS, cy + r + SS], 196, 276, fill=(255, 255, 255, 255), width=max(1, SS))
    return finish(cell, 32, 32)


def beam_cell():
    cell = Image.new("RGBA", (32 * SS, 64 * SS), (0, 0, 0, 0))
    px = cell.load()
    for y in range(64 * SS):
        v = y / float(64 * SS - 1)
        vertical = (v ** 0.78) * (1.0 - 0.12 * v)
        for x in range(32 * SS):
            u = (x + 0.5) / (32 * SS) - 0.5
            falloff = math.exp(-((u * 2.0) / 0.29) ** 2)
            core = 92 if abs(u) < 0.055 else 0
            a = int(min(255, (falloff * 205 + core) * vertical))
            if a:
                px[x, y] = (255, 255, 255, a)
    return finish(cell, 32, 64)


def soul_frame(f):
    cell, d = scaled(16, 16)
    sway = math.sin(f * 1.9) * 2.1
    for r, a in ((6.2, 26), (4.6, 62), (3.0, 145), (1.8, 245)):
        d.ellipse([(8 - r + sway * 0.3) * SS, (6 - r * 0.86) * SS,
                   (8 + r + sway * 0.3) * SS, (6 + r * 0.86) * SS], fill=(255, 255, 255, a))
    d.polygon([(7.2 * SS, 9 * SS), (8.8 * SS, 9 * SS), (8 * SS + sway * SS, 15 * SS)],
              fill=(255, 255, 255, 120))
    return finish(cell, 16, 16)


def line_cell():
    cell = Image.new("RGBA", (32 * SS, 8 * SS), (0, 0, 0, 0))
    px = cell.load()
    for y in range(8 * SS):
        vy = (y + 0.5) / (8 * SS) - 0.5
        across = math.exp(-((vy * 2) / 0.42) ** 2)
        for x in range(32 * SS):
            u = (x + 0.5) / (32 * SS)
            taper = min(1.0, u / 0.14, (1 - u) / 0.2)
            a = int(255 * across * taper * (0.72 + 0.28 * math.sin(u * math.pi) ** 2))
            if a:
                px[x, y] = (255, 255, 255, a)
    return finish(cell, 32, 8)


def star_cell():
    cell, d = scaled(8, 8)
    d.line([(0, 4 * SS), (8 * SS, 4 * SS)], fill=(255, 255, 255, 210), width=SS)
    d.line([(4 * SS, 0), (4 * SS, 8 * SS)], fill=(255, 255, 255, 210), width=SS)
    d.ellipse([3 * SS, 3 * SS, 5 * SS, 5 * SS], fill=(255, 255, 255, 255))
    return finish(cell, 8, 8)


def fog_cell():
    cell = Image.new("RGBA", (128 * SS, 48 * SS), (0, 0, 0, 0))
    px = cell.load()
    for y in range(48 * SS):
        v = y / float(48 * SS - 1)
        band = math.sin(math.pi * v) ** 1.7
        for x in range(128 * SS):
            u = x / float(128 * SS)
            n = 0.62 + 0.20 * math.sin(u * 17.3 + v * 4.1) + 0.18 * math.sin(u * 7.7 - v * 9.2)
            a = int(max(0, min(255, band * n * 118)))
            if a:
                px[x, y] = (255, 255, 255, a)
    return finish(cell, 128, 48)


def petal_cell():
    cell, d = scaled(8, 8)
    d.ellipse([1.4 * SS, 2.1 * SS, 6.6 * SS, 5.9 * SS], fill=(255, 255, 255, 235))
    d.line([(1.7 * SS, 4 * SS), (6.3 * SS, 4 * SS)], fill=(255, 255, 255, 110), width=max(1, SS // 2))
    return finish(cell, 8, 8)


def leaf_cell():
    cell, d = scaled(8, 8)
    d.polygon([(1 * SS, 4 * SS), (4 * SS, 1 * SS), (7 * SS, 4 * SS), (4 * SS, 7 * SS)],
              fill=(255, 255, 255, 225))
    d.line([(1.5 * SS, 4 * SS), (6.5 * SS, 4 * SS)], fill=(90, 90, 90, 90), width=max(1, SS // 2))
    return finish(cell, 8, 8)


def dot_cell(core=1.5, glow=3.6, alpha=255):
    cell, d = scaled(8, 8)
    for r, a in ((glow, 30), (core + 1.0, 78), (core, alpha)):
        d.ellipse([(4 - r) * SS, (4 - r) * SS, (4 + r) * SS, (4 + r) * SS], fill=(255, 255, 255, a))
    return finish(cell, 8, 8)


def ember_cell():
    cell, d = scaled(8, 8)
    d.ellipse([1.4 * SS, 1.4 * SS, 6.6 * SS, 6.6 * SS], fill=(255, 255, 255, 42))
    d.polygon([(4 * SS, 1 * SS), (6 * SS, 4 * SS), (4 * SS, 7 * SS), (2 * SS, 4 * SS)],
              fill=(255, 255, 255, 238))
    return finish(cell, 8, 8)


def shard_cell():
    cell, d = scaled(8, 8)
    d.polygon([(4 * SS, 0), (7 * SS, 3 * SS), (5 * SS, 8 * SS), (1 * SS, 6 * SS), (0, 2 * SS)],
              fill=(255, 255, 255, 235))
    d.polygon([(4 * SS, 0), (7 * SS, 3 * SS), (5 * SS, 8 * SS)], fill=(255, 255, 255, 105))
    return finish(cell, 8, 8)


def make_sheet():
    im = Image.new("RGBA", (512, 128), (0, 0, 0, 0))
    for f in range(RING_FRAMES):
        im.alpha_composite(ring_frame(f), (f * 32, 0))
    im.alpha_composite(beam_cell(), BEAM[:2])
    for f in range(SOUL[4]):
        im.alpha_composite(soul_frame(f), (SOUL[0] + f * SOUL[2], SOUL[1]))
    im.alpha_composite(line_cell(), LINE[:2])
    im.alpha_composite(star_cell(), STAR[:2])
    im.alpha_composite(fog_cell(), FOG[:2])
    im.alpha_composite(petal_cell(), PETAL[:2])
    im.alpha_composite(leaf_cell(), LEAF[:2])
    im.alpha_composite(dot_cell(), MOTE[:2])
    im.alpha_composite(dot_cell(1.1, 2.8, 235), WISP[:2])
    im.alpha_composite(ember_cell(), EMBER[:2])
    im.alpha_composite(shard_cell(), SHARD[:2])
    im.save(os.path.join(OUT, "fx2_effects.png"))


def make_grade():
    stops = [(0.0, (46, 33, 99)), (0.32, (27, 22, 64)),
             (0.68, (58, 31, 83)), (1.0, (210, 69, 127))]
    im = Image.new("RGBA", (8, 240), (0, 0, 0, 255))
    px = im.load()
    for y in range(240):
        t = y / 239.0
        for i in range(len(stops) - 1):
            t0, c0 = stops[i]
            t1, c1 = stops[i + 1]
            if t <= t1:
                k = (t - t0) / max(0.0001, t1 - t0)
                c = tuple(int(c0[j] + (c1[j] - c0[j]) * k) for j in range(3))
                break
        for x in range(8):
            px[x, y] = c + (255,)
    im.save(os.path.join(OUT, "fx2_grade.png"))


def make_vignette():
    im = Image.new("RGBA", (320, 240), (0, 0, 0, 0))
    px = im.load()
    for y in range(240):
        ny = abs(y - 119.5) / 119.5
        for x in range(320):
            nx = abs(x - 159.5) / 159.5
            d = math.sqrt((nx * 0.86) ** 2 + ny ** 2)
            k = max(0.0, min(1.0, (d - 0.38) / 0.72)) ** 1.55
            a = int(k * 156)
            if a:
                px[x, y] = (15, 11, 36, a)
    im.save(os.path.join(OUT, "fx2_vignette.png"))


if __name__ == "__main__":
    if not os.path.isdir(OUT):
        os.makedirs(OUT)
    make_sheet()
    make_grade()
    make_vignette()
    print("fx2 gerado: fx2_effects.png, fx2_grade.png, fx2_vignette.png")
