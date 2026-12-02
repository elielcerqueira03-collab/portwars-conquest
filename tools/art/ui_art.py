# -*- coding: utf-8 -*-
"""Gera a arte da abertura e o kit de interface do PortWars: Conquest.

Uso: python tools/art/ui_art.py

Saidas (todas RGBA):
  assets/ui/title_sky.png        ceu em degrade, estrelas, aurora e estrelas cadentes
  assets/ui/title_mountains.png  cadeias de montanhas ao longe
  assets/ui/title_castle.png     castelo no penhasco, telhados, bandeiras e cachoeira
  assets/ui/title_windows.png    halo das janelas quentes (pisca devagar em codigo)
  assets/ui/title_forest.png     floresta media
  assets/ui/title_foreground.png primeiro plano com os herois reais em contraluz
  assets/ui/logo.png             logotipo PortWars / CONQUEST
  assets/ui/ui_kit.png           folha de componentes (48x48 por celula)
  assets/ui/glass_card.png       cartao de vidro inclinavel para os menus
"""
import math
import os
import random

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from ui_font import M as GLYPHS

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = os.path.join(ROOT, "assets", "ui")
SPRITES = os.path.join(ROOT, "assets", "sprites")

W, H = 640, 480

NIGHT = (15, 11, 36)
INDIGO = (27, 22, 64)
VIOLET = (46, 33, 99)
PURPLE = (74, 47, 132)
BLUE = (47, 95, 179)
BLUE_L = (79, 143, 224)
CYAN = (95, 216, 255)
CYAN_ICE = (191, 244, 255)
MAGENTA = (210, 69, 127)
PINK = (255, 121, 168)
PINK_P = (255, 194, 216)
AMBER = (255, 179, 71)
GOLD = (255, 217, 119)
EMBER = (255, 106, 61)
WHITE = (255, 244, 230)
LILAC = (154, 147, 184)
INK = (10, 8, 20)

WINDOWS = []   # centros das janelas do castelo, para o halo animado


def rgba(c, a=255):
    return tuple(c) + (a,)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def new():
    return Image.new("RGBA", (W, H), (0, 0, 0, 0))


def line(d, pts, c, width=1):
    d.line(pts, fill=rgba(c), width=width, joint="curve")


def poly(d, pts, c):
    d.polygon(pts, fill=rgba(c))


# ----------------------------------------------------------------------------
# Camada 0: ceu
# ----------------------------------------------------------------------------
def shooting_star(img, x, y, dx, dy, length, color):
    rnd = random.Random(int(x) * 31 + int(y))
    d = ImageDraw.Draw(img)
    for i in range(length):
        t = i / max(1, length - 1)
        px = int(x + dx * t)
        py = int(y + dy * t)
        a = int(185 * (1.0 - t) ** 1.7)
        d.point((px, py), fill=rgba(color, a))
        if i < 5:
            d.point((px, py + 1), fill=rgba(CYAN_ICE, a // 4))
    hx, hy = int(x + dx), int(y + dy)
    halo = new()
    hd = ImageDraw.Draw(halo)
    hd.ellipse((hx - 5, hy - 5, hx + 5, hy + 5), fill=rgba(CYAN, 120))
    img.alpha_composite(halo.filter(ImageFilter.GaussianBlur(3)))
    d = ImageDraw.Draw(img)
    d.point((hx, hy), fill=rgba(WHITE, 245))
    d.point((hx - 1, hy), fill=rgba(CYAN_ICE, 170))
    if rnd.random() < 0.5:
        d.point((hx, hy - 1), fill=rgba(CYAN_ICE, 110))


def sky_layer():
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    px = img.load()
    stops = [(0.00, NIGHT), (0.28, INDIGO), (0.55, VIOLET), (0.76, PURPLE), (0.90, MAGENTA), (1.00, (58, 26, 60))]
    for y in range(H):
        t = y / (H - 1)
        col = stops[-1][1]
        for i in range(len(stops) - 1):
            if stops[i][0] <= t <= stops[i + 1][0]:
                u = (t - stops[i][0]) / (stops[i + 1][0] - stops[i][0])
                col = mix(stops[i][1], stops[i + 1][1], u)
                break
        if y % 4 == 0:
            col = mix(col, WHITE, 0.012)
        c = rgba(col)
        for x in range(W):
            px[x, y] = c

    d = ImageDraw.Draw(img)
    rnd = random.Random(1701)
    for _ in range(190):
        x = rnd.randrange(W)
        y = rnd.randrange(10, 290)
        if y > 235 and rnd.random() < 0.6:
            continue
        b = rnd.random()
        c = mix(LILAC, CYAN_ICE, b)
        a = int(55 + 175 * b)
        if b > 0.9:
            px[x, y] = rgba(WHITE, a)
            if x + 1 < W:
                px[x + 1, y] = rgba(c, a // 3)
        else:
            px[x, y] = rgba(c, a)

    # lua crescente alta, a esquerda
    moon = new()
    md = ImageDraw.Draw(moon)
    md.ellipse((84, 50, 132, 98), fill=rgba(PINK_P, 235))
    md.ellipse((97, 44, 143, 92), fill=(0, 0, 0, 0))
    img.alpha_composite(moon.filter(ImageFilter.GaussianBlur(1.0)))
    glow = new()
    gd = ImageDraw.Draw(glow)
    gd.ellipse((64, 30, 152, 118), fill=rgba(PINK, 44))
    img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(16)))

    # aurora: tres fitas largas e um nucleo mais fino, ciano e rosa
    aur = new()
    ad = ImageDraw.Draw(aur)
    for k, (base_col, phase) in enumerate(((CYAN, 0.0), (PINK, 1.9))):
        for band in range(4):
            top, bot = [], []
            for x in range(-30, W + 30, 6):
                y = (66 + band * 29 + k * 16 + math.sin(x * 0.010 + phase + band * 0.7) * 23
                     + math.sin(x * 0.028 + band * 1.3) * 8)
                top.append((x, y))
                bot.append((x, y + 13 + band * 3))
            ad.polygon(top + list(reversed(bot)), fill=rgba(base_col, 26 + band * 4))
    aur = aur.filter(ImageFilter.GaussianBlur(9))
    img.alpha_composite(aur)
    core = new()
    cd = ImageDraw.Draw(core)
    for k, base_col in enumerate((CYAN_ICE, PINK_P)):
        pts_t, pts_b = [], []
        for x in range(-20, W + 20, 5):
            y = 104 + k * 48 + math.sin(x * 0.012 + k * 2.1) * 21
            pts_t.append((x, y))
            pts_b.append((x, y + 4))
        cd.polygon(pts_t + list(reversed(pts_b)), fill=rgba(base_col, 34))
    img.alpha_composite(core.filter(ImageFilter.GaussianBlur(5)))

    # estrelas cadentes raras, finas e frias (nada de riscos vermelhos)
    shooting_star(img, 438, 62, 34, 21, 20, CYAN_ICE)
    shooting_star(img, 196, 118, 24, 15, 15, CYAN)

    # brilho crepuscular no horizonte, pontual e discreto
    hor = new()
    hd = ImageDraw.Draw(hor)
    hd.ellipse((316, 258, 664, 472), fill=rgba(MAGENTA, 24))
    hd.ellipse((372, 296, 612, 436), fill=rgba(EMBER, 13))
    img.alpha_composite(hor.filter(ImageFilter.GaussianBlur(28)))

    rnd = random.Random(88)
    for _ in range(80):
        x, y = rnd.randrange(W), rnd.randrange(40, 330)
        px[x, y] = rgba(mix(CYAN_ICE, GOLD, rnd.random()), rnd.randrange(22, 75))
    img.save(os.path.join(A, "title_sky.png"))


# ----------------------------------------------------------------------------
# Camada 1: montanhas
# ----------------------------------------------------------------------------
def ridge(d, x0, top, amp, step, col, seed, sharp=False):
    rnd = random.Random(seed)
    pts = [(x0, H + 10)]
    x = x0
    y = top
    while x <= W + step:
        if sharp and rnd.random() < 0.28:
            y += rnd.choice((-1, 1)) * amp * 1.8
        else:
            y += rnd.uniform(-amp, amp)
        y = max(top - amp * 2, min(top + amp * 2, y))
        pts.append((x, int(y)))
        x += step
    pts += [(W + step, H + 10)]
    poly(d, pts, col)
    return pts[1:-1]


def mountains_layer():
    img = new()
    d = ImageDraw.Draw(img)
    far_col = mix(INDIGO, PURPLE, 0.62)
    mid_col = mix(INDIGO, VIOLET, 0.82)
    far = ridge(d, -10, 266, 11, 25, far_col, 41, True)
    for i in range(0, len(far) - 1, 3):
        if far[i][1] < 274:
            line(d, [far[i], far[i + 1]], mix(PINK, LILAC, 0.55), 1)
    mid = ridge(d, -10, 318, 15, 21, mid_col, 92, True)
    for i in range(0, len(mid) - 1, 4):
        x, y = mid[i]
        line(d, [(x, y), (x + 9, y + 2)], mix(BLUE_L, VIOLET, 0.5), 1)
    img.save(os.path.join(A, "title_mountains.png"))


# ----------------------------------------------------------------------------
# Camada 2: castelo no penhasco
# ----------------------------------------------------------------------------
def crenels(d, x0, x1, y, col):
    for x in range(x0, x1 - 1, 12):
        d.rectangle((x, y, x + 7, y + 6), fill=rgba(col))


def cone_roof(d, cx, ybase, half, col, rim):
    d.polygon([(cx - half - 4, ybase), (cx, ybase - 42), (cx + half + 4, ybase)], fill=rgba(mix(col, INK, 0.35)))
    d.polygon([(cx, ybase - 42), (cx + half + 4, ybase), (cx + half, ybase)], fill=rgba(mix(col, INK, 0.6)))
    line(d, [(cx - half - 4, ybase), (cx, ybase - 42), (cx + half + 4, ybase)], rim, 2)
    d.ellipse((cx - 2, ybase - 47, cx + 2, ybase - 42), fill=rgba(GOLD))


def window_at(d, x, y, w=6, h=8):
    WINDOWS.append((x + w // 2, y + h // 2))
    d.rectangle((x - 2, y - 2, x + w + 1, y + h + 1), fill=rgba(mix(VIOLET, INK, 0.55)))
    d.rectangle((x, y, x + w - 1, y + h - 1), fill=rgba(GOLD))
    d.rectangle((x + 1, y + 1, x + 2, y + h - 2), fill=rgba(WHITE, 210))
    d.line((x + w // 2, y, x + w // 2, y + h - 1), fill=rgba(mix(EMBER, VIOLET, 0.65)))


def castle_layer():
    global WINDOWS
    WINDOWS = []
    img = new()
    d = ImageDraw.Draw(img)

    # penhasco facetado e cachoeira fina
    cliff = [(350, 356), (562, 356), (596, H), (318, H)]
    poly(d, cliff, mix(INK, INDIGO, 0.42))
    poly(d, [(350, 356), (448, 356), (422, H), (318, H)], mix(INDIGO, INK, 0.28))
    poly(d, [(512, 356), (562, 356), (596, H), (540, H)], mix(VIOLET, INK, 0.58))
    line(d, [(350, 356), (562, 356)], mix(BLUE_L, VIOLET, 0.55), 2)
    for k in range(9):
        x = 352 + k * 24
        line(d, [(x, 358), (x - 14, H)], mix(INDIGO, INK, 0.42), 1)
    # queda d'agua estreita, com brilho e neblina na base
    fall = [(553, 360), (560, 360), (567, H), (548, H)]
    poly(d, fall, mix(BLUE_L, CYAN_ICE, 0.28))
    for k in range(6):
        x = 554 + (k % 3) * 3
        d.line([(x, 364 + k * 19), (x + 2, 392 + k * 19)], fill=rgba(CYAN_ICE, 150), width=1)
    mist = new()
    md = ImageDraw.Draw(mist)
    md.ellipse((530, 448, 590, 480), fill=rgba(CYAN_ICE, 60))
    img.alpha_composite(mist.filter(ImageFilter.GaussianBlur(9)))

    stone = mix(VIOLET, INDIGO, 0.28)
    stone_l = mix(stone, BLUE_L, 0.36)
    stone_d = mix(stone, INK, 0.55)
    roof = mix(PURPLE, INDIGO, 0.22)

    # muralha principal com ameias
    d.rectangle((392, 316, 540, 356), fill=rgba(stone))
    crenels(d, 388, 544, 309, stone_l)
    d.rectangle((392, 316, 397, 356), fill=rgba(stone_l))
    d.rectangle((535, 316, 540, 356), fill=rgba(stone_d))
    for y in (326, 344):
        for x in range(398, 538, 16):
            d.point((x, y), fill=rgba(mix(stone_d, INK, 0.3)))

    # torre esquerda
    d.rectangle((384, 268, 424, 320), fill=rgba(mix(stone, stone_d, 0.18)))
    crenels(d, 382, 426, 262, stone_l)
    cone_roof(d, 404, 260, 23, roof, mix(CYAN_ICE, VIOLET, 0.55))
    d.rectangle((384, 268, 388, 320), fill=rgba(stone_l))
    window_at(d, 392, 282, 6, 9)
    window_at(d, 407, 282, 6, 9)
    window_at(d, 399, 302, 6, 8)

    # torre direita
    d.rectangle((504, 264, 542, 320), fill=rgba(mix(stone, stone_d, 0.32)))
    crenels(d, 502, 544, 258, stone_l)
    cone_roof(d, 522, 256, 22, roof, mix(PINK_P, VIOLET, 0.6))
    d.rectangle((504, 264, 508, 320), fill=rgba(stone_l))
    window_at(d, 512, 278, 6, 9)
    window_at(d, 527, 278, 6, 9)

    # torre central, mais alta
    d.rectangle((438, 230, 486, 320), fill=rgba(stone))
    crenels(d, 436, 488, 224, stone_l)
    cone_roof(d, 462, 222, 27, mix(roof, BLUE, 0.16), mix(CYAN_ICE, BLUE_L, 0.35))
    d.rectangle((438, 230, 443, 320), fill=rgba(stone_l))
    d.rectangle((481, 230, 486, 320), fill=rgba(stone_d))
    window_at(d, 446, 244, 7, 10)
    window_at(d, 467, 244, 7, 10)
    window_at(d, 446, 270, 7, 10)
    window_at(d, 467, 270, 7, 10)
    window_at(d, 456, 296, 7, 9)

    # portao com arco
    d.rectangle((448, 330, 476, 356), fill=rgba(stone_d))
    d.ellipse((448, 318, 476, 346), fill=rgba(stone_d))
    d.rectangle((454, 332, 470, 356), fill=rgba(mix(INK, VIOLET, 0.25)))
    d.ellipse((454, 324, 470, 340), fill=rgba(mix(INK, VIOLET, 0.25)))
    line(d, [(448, 356), (448, 332), (454, 324), (470, 324), (476, 332), (476, 356)], stone_l, 2)

    # estandartes presos as torres (sem tracos soltos)
    line(d, [(424, 270), (440, 270)], mix(LILAC, WHITE, 0.28), 1)
    d.polygon([(438, 264), (468, 268), (438, 280)], fill=rgba(MAGENTA))
    d.polygon([(438, 268), (458, 270), (438, 274)], fill=rgba(PINK_P, 170))
    line(d, [(502, 264), (488, 264)], mix(LILAC, WHITE, 0.28), 1)
    d.polygon([(488, 258), (462, 263), (488, 274)], fill=rgba(AMBER))
    d.polygon([(488, 262), (470, 264), (488, 268)], fill=rgba(GOLD, 170))
    # bandeira no topo da torre central
    line(d, [(462, 174), (462, 156)], mix(LILAC, WHITE, 0.35), 2)
    d.polygon([(463, 157), (492, 164), (463, 172)], fill=rgba(PINK))
    d.polygon([(463, 160), (480, 163), (463, 167)], fill=rgba(CYAN_ICE, 190))

    halo = new()
    hd = ImageDraw.Draw(halo)
    for cx, cy in WINDOWS:
        hd.ellipse((cx - 12, cy - 12, cx + 12, cy + 12), fill=rgba(AMBER, 42))
    img.alpha_composite(halo.filter(ImageFilter.GaussianBlur(8)))
    img.save(os.path.join(A, "title_castle.png"))

    # halo separado para o cintilar lento das janelas
    win = new()
    wd = ImageDraw.Draw(win)
    for cx, cy in WINDOWS:
        wd.ellipse((cx - 9, cy - 9, cx + 9, cy + 9), fill=rgba(GOLD, 120))
    win = win.filter(ImageFilter.GaussianBlur(5))
    win.save(os.path.join(A, "title_windows.png"))


# ----------------------------------------------------------------------------
# Camada 3: floresta media
# ----------------------------------------------------------------------------
def pine(d, x, y, h, col, lit=False):
    w = int(h * 0.34)
    d.polygon([(x, y - h), (x - w // 2, y - h // 3), (x + w // 2, y - h // 3)], fill=rgba(col))
    d.polygon([(x, y - int(h * 0.72)), (x - w * 0.62, y), (x + w * 0.62, y)], fill=rgba(col))
    if lit:
        d.line([(x, y - h), (x - 2, y - int(h * 0.7))], fill=rgba(mix(col, BLUE_L, 0.55)), width=1)


def forest_layer():
    img = new()
    d = ImageDraw.Draw(img)
    rnd = random.Random(510)
    for x in range(-20, W + 30, 12):
        h = rnd.randrange(42, 96)
        y = 398 + rnd.randrange(-8, 22)
        pine(d, x, y, h, mix(INDIGO, INK, 0.38), rnd.random() < 0.22)
    d.rectangle((0, 402, W, H), fill=rgba(mix(INDIGO, INK, 0.24)))
    for x in range(0, W, 8):
        d.line((x, 404, x - 4, 414), fill=rgba(mix(VIOLET, INK, 0.5)))
    img.save(os.path.join(A, "title_forest.png"))


# ----------------------------------------------------------------------------
# Camada 4: primeiro plano e herois (sprites reais em silhueta)
# ----------------------------------------------------------------------------
def hero_from_sheet(team, hero, accent, flip=False):
    sheet_path = os.path.join(SPRITES, "heroes32.png")
    if not os.path.isfile(sheet_path):
        return None
    sheet = Image.open(sheet_path).convert("RGBA")
    row = team * 8 + hero
    spr = sheet.crop((0, row * 32, 32, row * 32 + 32)).resize((96, 96), Image.Resampling.NEAREST)
    if flip:
        spr = spr.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    alpha = spr.getchannel("A").point(lambda v: 255 if v > 24 else 0)
    # contraluz: as cores reais do heroi bem escurecidas e puxadas para o violeta (le como personagem, nao fantasma)
    sil = spr.copy()
    px = sil.load()
    vio = mix(INK, VIOLET, 0.5)
    for yy in range(sil.height):
        for xx in range(sil.width):
            r, g, b, a = px[xx, yy]
            if a:
                px[xx, yy] = (int(r * 0.32 + vio[0] * 0.45), int(g * 0.32 + vio[1] * 0.45), int(b * 0.36 + vio[2] * 0.5), 255)
    sil.putalpha(alpha)
    # rim light: bordas superiores/laterais recebem a luz fria/quente
    rim = ImageChops.lighter(
        ImageChops.subtract(alpha, ImageChops.offset(alpha, 0, 2)),
        ImageChops.lighter(ImageChops.subtract(alpha, ImageChops.offset(alpha, 2, 0)),
                           ImageChops.subtract(alpha, ImageChops.offset(alpha, -2, 0))))
    rim = rim.point(lambda v: 255 if v > 60 else 0)
    edge = Image.new("RGBA", spr.size, rgba(accent))
    edge.putalpha(rim)
    out = Image.alpha_composite(sil, edge)
    # brilho suave atras da silhueta
    glow = Image.new("RGBA", spr.size)
    gpx = glow.load()
    apx = alpha.load()
    for y in range(spr.height):
        for x in range(spr.width):
            if apx[x, y]:
                gpx[x, y] = rgba(accent, 20)
    return Image.alpha_composite(glow.filter(ImageFilter.GaussianBlur(5)), out)


def hero_fallback(d, x, y, col, accent, pose):
    d.polygon([(x - 10, y), (x - 7, y - 22), (x - 2, y - 30), (x + 5, y - 28),
               (x + 9, y - 18), (x + 10, y)], fill=rgba(col))
    d.ellipse((x - 4, y - 38, x + 4, y - 30), fill=rgba(col))
    d.polygon([(x - 6, y - 33), (x, y - 41), (x + 6, y - 33)], fill=rgba(col))
    d.polygon([(x - 5, y - 30), (x - 15 + pose, y - 4), (x - 4, y - 8)], fill=rgba(mix(col, accent, 0.25)))
    d.line((x + 8, y - 30, x + 14, y - 50), fill=rgba(mix(accent, WHITE, 0.3)), width=3)
    d.line((x + 5, y - 28, x + 9, y - 18, x + 10, y), fill=rgba(mix(AMBER, accent, 0.35)), width=1)


def foreground_layer():
    img = new()
    d = ImageDraw.Draw(img)
    dark = mix(INK, INDIGO, 0.3)
    d.polygon([(0, 456), (42, 438), (92, 444), (136, 418), (188, 430), (226, 406),
               (268, 424), (322, 404), (382, 420), (452, 398), (524, 414), (586, 432), (W, 456),   # termina na altura do comeco: na tela larga a faixa se repete sem degrau
              
               (W, H), (0, H)], fill=rgba(dark))
    # facetas do cume e grama recortada
    d.polygon([(86, 448), (136, 418), (188, 430), (166, 452)], fill=rgba(mix(dark, VIOLET, 0.2)))
    d.polygon([(226, 406), (268, 424), (322, 404), (298, 442)], fill=rgba(mix(dark, VIOLET, 0.16)))
    rnd = random.Random(77)
    for _ in range(170):
        x = rnd.randrange(W)
        y = rnd.randrange(408, H)
        d.line((x, y, x + rnd.randrange(-3, 4), y - rnd.randrange(3, 10)), fill=rgba(mix(INDIGO, INK, 0.24)))

    # tres herois reais (idle, quadro 0), ampliados 3x em contraluz
    for hero, x, feet, accent, flip in ((0, 116, 436, PINK, False),
                                        (1, 172, 421, CYAN_ICE, True),
                                        (2, 232, 432, CYAN, False)):
        spr = hero_from_sheet(0, hero, accent, flip)
        if spr:
            img.alpha_composite(spr, (x - 48, feet - 91))
        else:
            hero_fallback(d, x, feet - 12, dark, accent, hero)
        d.ellipse((x - 16, feet - 3, x + 16, feet + 3), fill=rgba(mix(VIOLET, INK, 0.5), 130))

    # tocha no primeiro plano: unico ponto quente perto dos herois
    d.ellipse((288, 408, 294, 414), fill=rgba(GOLD))
    d.polygon([(291, 412), (286, 398), (291, 388), (297, 397), (294, 412)], fill=rgba(EMBER, 225))
    d.polygon([(290, 408), (288, 398), (291, 392), (295, 399), (293, 408)], fill=rgba(GOLD, 200))
    halo = new()
    hd = ImageDraw.Draw(halo)
    hd.ellipse((270, 382, 312, 424), fill=rgba(AMBER, 60))
    img.alpha_composite(halo.filter(ImageFilter.GaussianBlur(11)))
    img.save(os.path.join(A, "title_foreground.png"))


# ----------------------------------------------------------------------------
# Logotipo: letras geometricas grossas, contorno, degrade e brilho
# ----------------------------------------------------------------------------
THICK = {
    'P': "..####./.#...#/.#...#/.#...#/..####./.#...../.#...../.#...../.#.....",
    'o': "......./......./..###../.#...#/.#...#/.#...#/..###../......./.......",
    'r': "......./......./.#.##../.#..#../.#..#../.###.../.#..#../.#...#./.......",
    't': "..#..../..#..../.###.../..#..../..#..../..#..../..#..../..###../.......",
    'W': ".#...#./.#...#./.#...#./.#...#./.#.#.#./.#.#.#./..#.#../..#.#../.......",
    'a': "......./......./..###../.....#./..####./.#...#./.#...#./..####./.......",
    's': "......./......./..####./.#...../..###../.....#./####.../......./.......",
    'C': "..####./.#...#./.#...../.#...../.#...../.#...../.#...#./..####./.......",
    'O': "..####./.#...#./.#...#./.#...#./.#...#./.#...#./.#...#./..####./.......",
    'N': ".#...#./.##..#./.##..#./.#.#.#./.#.#.#./.#..##./.#..##./.#...#./.......",
    'Q': "..####./.#...#./.#...#./.#...#./.#...#./.#.#.#./.#..#../..##.#./.......",
    'U': ".#...#./.#...#./.#...#./.#...#./.#...#./.#...#./.#...#./..####./.......",
    'E': ".####../.#...../.#...../.###.../.#...../.#...../.#...../.####../.......",
    'S': "..####./.#...../.#...../..###../.....#./.....#./.#...#./..####./.......",
    'T': ".####../..#..../..#..../..#..../..#..../..#..../..#..../..#..../.......",
}


def thick_mask(text, scale, tracking, x0=0, y0=0):
    width = 0
    for ch in text:
        width += 7 * scale + tracking
    width = max(0, width - tracking)
    img = Image.new("L", (width + 4, 9 * scale + 4), 0)
    d = ImageDraw.Draw(img)
    x = 0
    for ch in text:
        rows = THICK.get(ch, THICK['?'] if '?' in THICK else THICK['C']).split('/')
        for y, row in enumerate(rows):
            for i, cell in enumerate(row):
                if cell == '#':
                    d.rectangle((x + i * scale, y * scale, x + (i + 1) * scale - 1, (y + 1) * scale - 1), fill=255)
        x += 7 * scale + tracking
    del x0, y0
    return img


def tinted(mask, fn):
    out = Image.new("RGBA", mask.size)
    mp, op = mask.load(), out.load()
    for y in range(mask.height):
        for x in range(mask.width):
            if mp[x, y]:
                op[x, y] = fn(x, y)
    return out


def stamp(canvas, mask, xy, fill_fn, shadow=True, highlight=True):
    border = ImageChops.subtract(mask.filter(ImageFilter.MaxFilter(5)), mask)
    if shadow:
        sh = tinted(border, lambda x, y: rgba(PURPLE, 205))
        canvas.alpha_composite(sh, (xy[0] + 5, xy[1] + 7))
    canvas.alpha_composite(tinted(border, lambda x, y: rgba((14, 9, 28), 255)), xy)
    canvas.alpha_composite(tinted(mask, fill_fn), xy)
    if highlight:
        top = ImageChops.subtract(mask, ImageChops.offset(mask, 0, 2))
        canvas.alpha_composite(tinted(top, lambda x, y: rgba(WHITE, 205)), xy)


def crown_mask():
    img = Image.new("L", (96, 70), 0)
    d = ImageDraw.Draw(img)
    d.polygon([(4, 48), (13, 9), (34, 31), (50, 4), (66, 31), (86, 9), (94, 48)], fill=255)
    d.rectangle((9, 46, 90, 61), fill=255)
    return img


def logo():
    w, h = 520, 190
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))

    halo = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    hd = ImageDraw.Draw(halo)
    hd.ellipse((24, 8, 500, 142), fill=rgba(MAGENTA, 34))
    img.alpha_composite(halo.filter(ImageFilter.GaussianBlur(19)))

    # emblema: coroa integrada a esquerda do nome
    crown = crown_mask()
    stamp(img, crown, (14, 26),
          lambda x, y: rgba(mix(GOLD, AMBER, min(1.0, y / 62.0))))
    d = ImageDraw.Draw(img)
    for cx, cy, col in ((27, 48, CYAN), (50, 43, PINK), (73, 48, CYAN_ICE)):
        d.ellipse((cx - 4, cy - 4, cx + 4, cy + 4), fill=rgba((14, 9, 28)))
        d.ellipse((cx - 3, cy - 3, cx + 3, cy + 3), fill=rgba(col))
    d.rectangle((16, 58, 84, 60), fill=rgba(PINK_P, 150))

    # PortWars: traco de 6 px, contorno de 2 px, ciano-gelo -> magenta/rosa
    main = thick_mask("PortWars", 6, 8)
    stamp(img, main, (112, 24),
          lambda x, y: rgba(mix(CYAN_ICE, PINK, min(1.0, (x / max(1, main.width - 1)) * 0.28 + y / max(1, main.height - 1) * 0.72))))
    # brilho extra na aresta superior esquerda
    shine = ImageChops.subtract(main, ImageChops.offset(main, 1, 3))
    img.alpha_composite(tinted(shine, lambda x, y: rgba(WHITE, 90)), (113, 25))

    # CONQUEST: menor, espacado, ouro/ambar com contorno
    sub = thick_mask("CONQUEST", 3, 6)
    sx = (w - sub.width) // 2
    stamp(img, sub, (sx, 116),
          lambda x, y: rgba(mix(GOLD, EMBER, y / max(1, sub.height - 1))), highlight=True)
    img.save(os.path.join(A, "logo.png"))


# ----------------------------------------------------------------------------
# Kit de componentes (celulas 48x48)
# ----------------------------------------------------------------------------
def kit():
    img = Image.new("RGBA", (48 * 8, 48 * 4), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def cell(i):
        return ((i % 8) * 48, (i // 8) * 48)

    def glass(i, fill, border):
        ox, oy = cell(i)
        d.rectangle((ox + 2, oy + 2, ox + 45, oy + 45), fill=rgba(fill))
        d.line((ox + 2, oy + 2, ox + 45, oy + 2), fill=rgba(border), width=1)
        d.line((ox + 2, oy + 45, ox + 45, oy + 45), fill=rgba(border), width=1)
        d.line((ox + 2, oy + 2, ox + 2, oy + 45), fill=rgba(border), width=1)
        d.line((ox + 45, oy + 2, ox + 45, oy + 45), fill=rgba(border), width=1)

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (1, -1), (-1, -1))):
        ox, oy = cell(i)
        pts = [(ox + (4 if sx > 0 else 44), oy + (2 if sy > 0 else 46)),
               (ox + 44 if sx > 0 else ox + 4, oy + 2 if sy > 0 else oy + 46),
               (ox + 46 if sx > 0 else ox + 2, oy + 4 if sy > 0 else oy + 44),
               (ox + 46 if sx > 0 else ox + 2, oy + 46 if sy > 0 else oy + 2)]
        d.polygon(pts, fill=rgba(mix(INDIGO, INK, 0.35)))
        d.line(pts[:3], fill=rgba(mix(CYAN_ICE, LILAC, 0.4)), width=1)

    ox, oy = cell(4)
    for k in range(2):
        x = ox + 6 + k * 6
        d.polygon([(x, oy + 12), (x + 10, oy + 24), (x, oy + 36), (x + 4, oy + 24)], fill=rgba(GOLD))
        d.polygon([(x + 2, oy + 15), (x + 7, oy + 24), (x + 2, oy + 33)], fill=rgba(WHITE, 190))

    for i, flip in ((5, False), (6, True)):
        ox, oy = cell(i)
        p = [(ox + 30, oy + 10), (ox + 14, oy + 24), (ox + 30, oy + 38)] if flip else [(ox + 18, oy + 10), (ox + 34, oy + 24), (ox + 18, oy + 38)]
        d.polygon(p, fill=rgba(WHITE))
        d.line(p, fill=rgba(CYAN_ICE), width=2)

    for i, on in ((7, False), (8, True)):
        ox, oy = cell(i)
        d.rounded_rectangle((ox + 5, oy + 15, ox + 43, oy + 33), radius=9,
                            fill=rgba(mix(VIOLET, INK, 0.4)), outline=rgba(mix(LILAC, CYAN_ICE, 0.3 if not on else 0.7)), width=2)
        d.ellipse((ox + (28 if on else 8), oy + 17, ox + (40 if on else 20), oy + 31),
                  fill=rgba(GOLD if on else LILAC))
        if on:
            d.ellipse((ox + 31, oy + 20, ox + 36, oy + 25), fill=rgba(WHITE, 190))

    ox, oy = cell(9)
    d.rounded_rectangle((ox + 3, oy + 21, ox + 45, oy + 27), radius=3, fill=rgba(mix(INDIGO, INK, 0.3)))
    d.rounded_rectangle((ox + 3, oy + 21, ox + 30, oy + 27), radius=3, fill=rgba(mix(BLUE_L, CYAN, 0.4)))
    ox, oy = cell(10)
    d.polygon([(ox + 14, oy + 10), (ox + 34, oy + 10), (ox + 38, oy + 24), (ox + 24, oy + 38), (ox + 10, oy + 24)],
              fill=rgba(GOLD))
    d.line((ox + 16, oy + 14, ox + 30, oy + 14), fill=rgba(WHITE, 220), width=2)

    ox, oy = cell(11)
    d.rectangle((ox + 8, oy + 18, ox + 40, oy + 40), fill=rgba(BLUE_L))
    for k in range(4):
        d.rectangle((ox + 7 + k * 9, oy + 12, ox + 13 + k * 9, oy + 19), fill=rgba(CYAN_ICE))
    d.rectangle((ox + 21, oy + 29, ox + 27, oy + 40), fill=rgba(INK))
    d.rectangle((ox + 13, oy + 24, ox + 17, oy + 29), fill=rgba(GOLD))
    d.rectangle((ox + 31, oy + 24, ox + 35, oy + 29), fill=rgba(GOLD))

    ox, oy = cell(12)
    d.line((ox + 10, oy + 10, ox + 38, oy + 38), fill=rgba(CYAN_ICE), width=4)
    d.line((ox + 38, oy + 10, ox + 10, oy + 38), fill=rgba(PINK), width=4)
    d.line((ox + 8, oy + 12, ox + 14, oy + 6), fill=rgba(GOLD), width=3)
    d.line((ox + 34, oy + 6, ox + 40, oy + 12), fill=rgba(GOLD), width=3)

    ox, oy = cell(13)
    for k, c in enumerate((BLUE_L, (212, 60, 60), (60, 170, 76), GOLD)):
        x = ox + 8 + (k % 2) * 18
        y = oy + 8 + (k // 2) * 18
        d.line((x, y + 14, x, y), fill=rgba(LILAC), width=2)
        d.polygon([(x, y), (x + 11, y + 3), (x, y + 7)], fill=rgba(c))

    ox, oy = cell(14)
    for x in (ox + 13, ox + 29):
        d.ellipse((x - 4, oy + 9, x + 4, oy + 17), fill=rgba(CYAN_ICE))
        d.polygon([(x - 6, oy + 38), (x - 5, oy + 19), (x + 5, oy + 19), (x + 6, oy + 38)], fill=rgba(BLUE_L))
    d.polygon([(ox + 24, oy + 27), (ox + 40, oy + 27), (ox + 40, oy + 36), (ox + 32, oy + 43), (ox + 24, oy + 36)],
              fill=rgba(mix(GOLD, MAGENTA, 0.3)))

    ox, oy = cell(15)
    for r, c in ((16, MAGENTA), (11, WHITE), (6, EMBER), (2, GOLD)):
        d.ellipse((ox + 24 - r, oy + 25 - r, ox + 24 + r, oy + 25 + r), outline=rgba(c), width=2)
    d.line((ox + 6, oy + 6, ox + 42, oy + 44), fill=rgba(mix(LILAC, INK, 0.2)), width=1)

    ox, oy = cell(16)
    d.polygon([(ox + 24, oy + 5), (ox + 29, oy + 20), (ox + 43, oy + 25), (ox + 29, oy + 30),
               (ox + 24, oy + 43), (ox + 19, oy + 30), (ox + 5, oy + 25), (ox + 19, oy + 20)], fill=rgba(GOLD))
    for i, lab in ((17, "A"), (18, "B"), (19, "L")):
        ox, oy = cell(i)
        d.rounded_rectangle((ox + 8, oy + 8, ox + 40, oy + 40), radius=6, fill=rgba(mix(INDIGO, INK, 0.3)),
                            outline=rgba(CYAN_ICE), width=2)
        rows = GLYPHS[lab].split('/')
        pts = [(xx, yy) for yy, row in enumerate(rows) for xx, c in enumerate(row) if c == '#']
        for px, py in pts:
            d.rectangle((ox + 16 + px * 2, oy + 14 + py * 2, ox + 17 + px * 2, oy + 15 + py * 2), fill=rgba(WHITE))
    ox, oy = cell(21)
    d.line((ox + 8, oy + 25, ox + 20, oy + 37, ox + 41, oy + 12), fill=rgba(mix(CYAN, WHITE, 0.3)), width=5)
    ox, oy = cell(22)
    d.arc((ox + 12, oy + 6, ox + 36, oy + 30), 180, 360, fill=rgba(LILAC), width=4)
    d.rectangle((ox + 10, oy + 24, ox + 38, oy + 42), fill=rgba(mix(LILAC, GOLD, 0.3)))
    d.ellipse((ox + 22, oy + 30, ox + 27, oy + 35), fill=rgba(INK))

    img.save(os.path.join(A, "ui_kit.png"))


def glass_card():
    cw, ch = 280, 250
    img = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    pts = [(13, 0), (cw - 13, 0), (cw - 1, 12), (cw - 1, ch - 12),
           (cw - 13, ch - 1), (13, ch - 1), (0, ch - 12), (0, 12)]
    d.polygon(pts, fill=rgba(mix(INDIGO, INK, 0.22), 176))
    d.line(pts + [pts[0]], fill=rgba(mix(CYAN_ICE, LILAC, 0.35), 110), width=2)
    d.polygon([(14, 2), (cw - 14, 2), (cw - 4, 12), (cw - 4, 34), (18, 96)], fill=rgba(CYAN_ICE, 12))
    d.line((13, 2, 72, 2), fill=rgba(AMBER, 215), width=3)
    d.line((13, 2, 13, 30), fill=rgba(CYAN_ICE, 150), width=2)
    d.line((14, ch - 3, 96, ch - 3), fill=rgba(MAGENTA, 110), width=2)
    img.save(os.path.join(A, "glass_card.png"))


def main():
    if not os.path.isdir(A):
        os.makedirs(A)
    sky_layer()
    mountains_layer()
    castle_layer()
    forest_layer()
    foreground_layer()
    logo()
    import ui_logo   # logotipo final (Exo 2) substitui o de pixel
    ui_logo.main()
    kit()
    glass_card()
    print("arte de abertura, logotipo e kit de UI gerados em assets/ui/")


if __name__ == "__main__":
    main()
