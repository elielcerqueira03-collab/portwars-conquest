"""Tileset do Santuario (assets/tilesets/sanctuary.png), 16x16 com autotile por vizinhos.

Linhas (16 px cada), 32 colunas:
  0-1 terra (mascara 0..15, variantes A/B)   2-3 rocha   4-5 pedra do templo   6-7 madeira
  8  plataforma L,M,M,R,S | ponte L,M,M,R,S | alcapao fechado L,M,R | aberto L,M,R
  9  fundo: caverna 0-3, tijolo 4-7, madeira 8-11
  10 bordas de cima (capim/musgo) por material, 4 variantes cada (terra 0-3, rocha 4-7, pedra 8-11, madeira 12-15)
  11 bordas de baixo (raizes/pingos) idem
  12 cantos internos (NW, NE, SW, SE) por material
  13 agua: superficie 0-3, funda 4-5, cachoeira 6-9, espuma 10-13
Mascara: 1 = cima aberto, 2 = direita aberta, 4 = baixo aberto, 8 = esquerda aberta.
"""
from sanct_common import *

MATS = ["earth", "rock", "stone", "wood"]


def tex(mat, x, y, var):
    """Textura interna (x, y em coordenadas do tile, var desloca o ruido)."""
    X, Y = x + var * 16, y
    if mat == "earth":
        n = fbm(X, Y, 3, 6.0)
        c = DIRT_M if n < 0.42 else DIRT if n < 0.62 else DIRT_L
        if dither(x, y, (n - 0.40) * 6) and c is DIRT_M:
            c = DIRT
        p = h2(X // 2, Y // 2, 9)
        if p > 0.93:
            c = PEBBLE if h2(X, Y, 2) > 0.4 else DIRT_L
        elif p < 0.05:
            c = DIRT_D
        # raizinhas
        if h2(X // 5, Y // 3, 17) > 0.86 and (x + y + var) % 5 == 0:
            c = DIRT_D
        return c
    if mat == "rock":
        # facetas: celulas irregulares com fendas escuras
        cx, cy = (X + int(vnoise(X, Y, 5, 3) * 3)) // 6, (Y + int(vnoise(Y, X, 6, 3) * 3)) // 5
        t = h2(cx, cy, 11)
        c = ROCK_M if t < 0.35 else ROCK if t < 0.8 else ROCK_L
        cxl = (X - 1 + int(vnoise(X - 1, Y, 5, 3) * 3)) // 6
        cyu = (Y - 1 + int(vnoise(Y - 1, X, 6, 3) * 3)) // 5
        if cxl != cx or cyu != cy:
            c = ROCK_D
        elif (X + int(vnoise(X, Y, 5, 3) * 3)) % 6 == 1 or (Y + int(vnoise(Y, X, 6, 3) * 3)) % 5 == 1:
            c = mix(c, ROCK_L, 0.35)
        if fbm(X, Y, 40, 5) > 0.68:
            c = MOSS if h2(X, Y, 4) > 0.3 else MOSS_L
        return c
    if mat == "stone":
        row = y // 8
        off = 8 if (row % 2) else 0
        bx = (x + off) % 16
        by = y % 8
        if by == 7 or bx == 15:
            return MORTAR
        c = STONE
        if by == 0 or bx == 0:
            c = STONE_L
        elif by >= 5 or bx >= 13:
            c = STONE_M
        n = fbm(X, Y, 21, 4)
        if n > 0.66:
            c = mix(c, STONE_D, 0.45)
        if n < 0.3 and dither(x, y, 0.3):
            c = mix(c, STONE_L, 0.3)
        # rachaduras e musgo
        if h2((X + off) // 16, (Y // 8), 3) > 0.8 and abs((bx - 4) - (by * 1.2)) < 0.6:
            c = STONE_D
        if fbm(X, Y, 77, 5) > 0.72 and by < 3:
            c = MOSS
        return c
    if mat == "wood":
        by = y % 5
        if by == 4:
            return WOOD_D
        c = WOOD if by != 0 else WOOD_L
        if by == 3:
            c = WOOD_M
        seam = ((x + (y // 5) * 7 + var * 3) % 13) == 0
        if seam:
            c = WOOD_D
        if h2(X, Y // 5, 6) > 0.9:
            c = WOOD_M
        if (x + (y // 5) * 7) % 13 == 2 and by == 2:
            c = IRON_L
        return c
    return (255, 0, 255, 255)


EDGE = {
    "earth": (DIRT_L, DIRT_D), "rock": (ROCK_L, ROCK_D), "stone": (STONE_L, STONE_D), "wood": (WOOD_L, WOOD_D),
}


def solid_tile(mat, mask, var):
    cv = Cv(16, 16)
    N, E, S, Wd = mask & 1, mask & 2, mask & 4, mask & 8
    light, dark = EDGE[mat]
    for y in range(16):
        for x in range(16):
            c = tex(mat, x, y, var)
            # sombreado de borda (luz de cima/esquerda)
            if S and y >= 13:
                c = mix(c, dark, 0.35 if y == 13 else 0.6)
            if E and x >= 14:
                c = mix(c, dark, 0.45)
            if Wd and x <= 1:
                c = mix(c, light, 0.25)
            cv.set(x, y, c)
    # capim no topo da terra
    if mat == "earth" and N:
        for x in range(16):
            d = 3 + int(h2(x + var * 16, 1, 33) * 2.2)
            if h2(x + var * 16, 2, 34) > 0.82:
                d += 2
            for y in range(d + 1):
                c = GRASS_L if y == 0 else GRASS if y == 1 else GRASS_M if y < d - 1 else GRASS_D
                if y == 1 and h2(x, var, 8) > 0.7:
                    c = GRASS_L
                cv.set(x, y, c)
            cv.set(x, d + 1, mix(tex(mat, x, d + 1, var), GRASS_D, 0.5))
    elif mat == "rock" and N:
        for x in range(16):
            cv.set(x, 0, ROCK_L)
            if fbm(x + var * 16, 0, 50, 4) > 0.5:
                cv.set(x, 0, MOSS_L); cv.set(x, 1, MOSS)
                if h2(x, var, 3) > 0.5:
                    cv.set(x, 2, MOSS)
    elif mat == "stone" and N:
        for x in range(16):
            cv.set(x, 0, STONE_L)
            cv.set(x, 1, mix(STONE_L, GOLD_L, 0.25))
            cv.set(x, 2, STONE)
            cv.set(x, 3, MORTAR if (x + var) % 16 != 7 else STONE_M)
        # friso dourado gasto
        for x in range(16):
            if (x + var * 5) % 8 in (2, 3):
                cv.set(x, 1, GOLD)
    elif mat == "wood" and N:
        for x in range(16):
            cv.set(x, 0, WOOD_L)
    # contorno nas faces abertas
    for i in range(16):
        if N:
            cv.set(i, 0, mix(cv.get(i, 0), INK, 0.0))
        if S:
            cv.set(i, 15, INK)
        if E:
            cv.set(15, i, INK)
        if Wd:
            cv.set(0, i, INK)
    if N and mat != "earth":
        for i in range(16):
            cv.set(i, 0, mix(cv.get(i, 0), INK, 0.15))
    # cantos arredondados
    def corner(cx, cy, sx, sy):
        cv.clear(cx, cy)
        cv.set(cx + sx, cy, INK)
        cv.set(cx, cy + sy, INK)
        cv.set(cx + sx, cy + sy, INK if not (mat == "earth" and sy > 0) else cv.get(cx + sx, cy + sy))
    if N and Wd: corner(0, 0, 1, 1)
    if N and E: corner(15, 0, -1, 1)
    if S and Wd: corner(0, 15, 1, -1)
    if S and E: corner(15, 15, -1, -1)
    return cv


def cap_tile(mat, var):
    """Borda desenhada na celula de cima (conteudo nas linhas de baixo)."""
    cv = Cv(16, 16)
    s = var * 37
    if mat == "earth":
        for x in range(16):
            r = h2(x, s, 61)
            hgt = 1 if r < 0.45 else 2 if r < 0.75 else 3 if r < 0.92 else 4
            for k in range(hgt):
                c = GRASS_L if k == hgt - 1 else GRASS if k > 0 else GRASS_M
                lean = 1 if (h2(x, s, 62) > 0.7 and k == hgt - 1 and hgt > 2) else 0
                cv.set(x + lean, 15 - k, c)
        if var in (1, 3):
            fx = 3 + int(h2(var, 5, 63) * 10)
            fc = [C("#ffe27a"), C("#ff8fb1"), C("#b3e7ff"), C("#ffffff")][var % 4]
            cv.set(fx, 11, fc); cv.set(fx - 1, 12, fc); cv.set(fx + 1, 12, fc); cv.set(fx, 13, C("#ffd34d"))
            cv.set(fx, 14, GRASS_M)
    elif mat == "rock":
        for x in range(16):
            if fbm(x + var * 16, 0, 64, 4) > 0.55:
                cv.set(x, 15, MOSS)
                if h2(x, s, 65) > 0.6:
                    cv.set(x, 14, MOSS_L)
    elif mat == "stone":
        for x in range(16):
            if fbm(x + var * 16, 0, 66, 3) > 0.62:
                cv.set(x, 15, MOSS)
                if h2(x, s, 67) > 0.7:
                    cv.set(x, 14, GRASS)
    elif mat == "wood":
        pass
    return cv


def lip_tile(mat, var):
    """Borda desenhada na celula de baixo (raizes, pingos, musgo pendurado)."""
    cv = Cv(16, 16)
    s = var * 41
    for x in range(16):
        r = h2(x, s, 71)
        if mat == "earth":
            if r > 0.78:
                ln = 2 + int(h2(x, s, 72) * 6)
                for k in range(ln):
                    xx = x + (1 if k > ln // 2 and h2(x, k, 73) > 0.6 else 0)
                    cv.set(xx, k, BARK if k < ln - 1 else BARK_L)
            elif r > 0.55:
                cv.set(x, 0, DIRT_D)
                if r > 0.7:
                    cv.set(x, 1, DIRT_M)
        elif mat == "rock":
            if r > 0.86:
                ln = 2 + int(h2(x, s, 74) * 4)
                for k in range(ln):
                    w = 1 if k < ln - 1 else 0
                    cv.set(x, k, ROCK_M if k < ln - 1 else ROCK_L)
                    if w and k < ln // 2:
                        cv.set(x + 1, k, ROCK_D)
            elif r > 0.7:
                cv.set(x, 0, ROCK_D)
        elif mat == "stone":
            if r > 0.88:
                for k in range(2 + int(h2(x, s, 75) * 5)):
                    cv.set(x, k, MOSS if k % 3 else LEAF_M)
        elif mat == "wood":
            if r > 0.9:
                cv.set(x, 0, WOOD_D)
    return cv


def inner_corner(mat, which):
    cv = Cv(16, 16)
    light, dark = EDGE[mat]
    pts = {"NW": (0, 0, 1, 1), "NE": (15, 0, -1, 1), "SW": (0, 15, 1, -1), "SE": (15, 15, -1, -1)}[which]
    x, y, sx, sy = pts
    cv.set(x, y, INK)
    if mat == "earth" and which in ("NW", "NE"):
        cv.set(x + sx, y, GRASS_D)
        cv.set(x, y + sy, GRASS_D)
    else:
        cv.set(x + sx, y, dark)
        cv.set(x, y + sy, dark)
    return cv


def platform_piece(kind, part, var=0):
    cv = Cv(16, 16)
    if kind == "plat":
        for x in range(16):
            cv.set(x, 0, INK)
            cv.set(x, 1, WOOD_L)
            cv.set(x, 2, WOOD)
            cv.set(x, 3, WOOD_M if (x + var * 5) % 9 else WOOD_D)
            cv.set(x, 4, WOOD_D)
            cv.set(x, 5, INK)
        for x in range(16):
            if (x + var * 5) % 9 == 0:
                cv.set(x, 1, WOOD); cv.set(x, 2, WOOD_D)
        if part in ("L", "S"):
            for y in range(6):
                cv.set(0, y, INK)
            # suporte em diagonal
            for k in range(6):
                cv.set(1 + k // 2, 6 + k, WOOD_D)
            cv.set(2, 2, IRON_L)
        if part in ("R", "S"):
            for y in range(6):
                cv.set(15, y, INK)
            for k in range(6):
                cv.set(14 - k // 2, 6 + k, WOOD_D)
            cv.set(13, 2, IRON_L)
        if part == "M" and var == 1:
            for k in range(4):
                cv.set(7, 6 + k, INK2)
    elif kind == "bridge":
        # tabuas com frestas, corda por baixo
        for x in range(16):
            gap = (x % 4) == 3
            cv.set(x, 0, INK if not gap else (0, 0, 0, 0))
            cv.set(x, 1, WOOD_L if not gap else INK2)
            cv.set(x, 2, WOOD if not gap else (0, 0, 0, 0))
            cv.set(x, 3, WOOD_D if not gap else (0, 0, 0, 0))
            cv.set(x, 4, INK if not gap else (0, 0, 0, 0))
        for x in range(16):
            sag = int(1.5 + 1.5 * math.sin((x + (8 if var else 0)) / 16 * math.pi))
            cv.set(x, 5 + sag, C("#c9a46a"))
            cv.set(x, 6 + sag, C("#7a5a3a"))
        if part in ("L", "S"):
            for y in range(0, 12):
                cv.set(1, y, WOOD_D); cv.set(2, y, WOOD_M)
            cv.set(1, 0, INK); cv.set(2, 0, INK)
        if part in ("R", "S"):
            for y in range(0, 12):
                cv.set(13, y, WOOD_M); cv.set(14, y, WOOD_D)
    elif kind == "trap":
        closed = part[0] == "c"
        p = part[1]
        if closed:
            for x in range(16):
                for y in range(6):
                    c = WOOD_M if y in (2, 3) else WOOD if y == 1 else WOOD_D
                    if y == 0 or y == 5:
                        c = INK
                    cv.set(x, y, c)
                if x % 5 == 0:
                    cv.set(x, 2, IRON); cv.set(x, 3, IRON)
            for x in range(16):
                cv.set(x, 1, IRON_L if x % 5 == 0 else WOOD_L)
            if p == "L":
                for y in range(6):
                    cv.set(0, y, INK)
                cv.rect(1, 1, 3, 4, IRON); cv.set(2, 2, IRON_L)
            if p == "R":
                for y in range(6):
                    cv.set(15, y, INK)
                cv.rect(12, 1, 14, 4, IRON); cv.set(13, 2, IRON_L)
            # marca de perigo
            if p == "M":
                cv.set(7, 2, C("#e0b040")); cv.set(8, 3, C("#e0b040"))
        else:
            if p == "L":
                for y in range(15):
                    cv.set(0, y, INK); cv.set(1, y, WOOD_D); cv.set(2, y, WOOD); cv.set(3, y, WOOD_M); cv.set(4, y, INK)
                    if y % 5 == 2:
                        cv.set(2, y, IRON_L)
                cv.rect(0, 0, 3, 1, IRON)
            if p == "R":
                for y in range(15):
                    cv.set(15, y, INK); cv.set(14, y, WOOD_D); cv.set(13, y, WOOD); cv.set(12, y, WOOD_M); cv.set(11, y, INK)
                    if y % 5 == 2:
                        cv.set(13, y, IRON_L)
                cv.rect(12, 0, 15, 1, IRON)
    return cv


def back_tile(kind, var):
    cv = Cv(16, 16)
    for y in range(16):
        for x in range(16):
            X, Y = x + var * 16, y
            if kind == "cave":
                n = fbm(X, Y, 90, 6)
                c = CAVE_BK3 if n < 0.4 else CAVE_BK if n < 0.62 else CAVE_BK2
                if h2(X // 3, Y // 2, 91) > 0.92:
                    c = CAVE_BK2
                if fbm(X, Y, 92, 3) > 0.74:
                    c = mix(c, C("#3c4a3c"), 0.5)
            elif kind == "brick":
                row = y // 4
                off = 4 if row % 2 else 0
                bx = (x + off + var * 3) % 8
                c = BRICK_BK
                if y % 4 == 3 or bx == 7:
                    c = BRICK_BK2
                elif y % 4 == 0 and bx < 6:
                    c = BRICK_BKL if h2(X // 8, row, 93) > 0.5 else BRICK_BK
                if fbm(X, Y, 94, 4) > 0.7:
                    c = mix(c, CAVE_BK3, 0.5)
            else:
                c = C("#3a2a26") if (x + var) % 6 else C("#2a1f1c")
                if y % 8 == 0:
                    c = C("#46342c")
            cv.set(x, y, c)
    return cv


def water_tile(kind, f):
    cv = Cv(16, 16)
    if kind == "surface":
        for y in range(16):
            for x in range(16):
                wave = math.sin((x + f * 4) / 16 * 2 * math.pi) * 1.2
                top = 2 + wave
                if y < top:
                    continue
                if y < top + 1:
                    c = alpha(WATER_L, 230)
                elif y < top + 3:
                    c = alpha(WATER, 170)
                else:
                    c = alpha(WATER_M, 150)
                if y > top + 3 and h2(x + f * 3, y, 95) > 0.93:
                    c = alpha(WATER, 170)
                cv.set(x, y, c)
    elif kind == "deep":
        for y in range(16):
            for x in range(16):
                c = alpha(WATER_M if f == 0 else WATER_D, 160)
                if h2(x, y, 96 + f) > 0.95:
                    c = alpha(WATER, 170)
                cv.set(x, y, c)
    elif kind == "fall":
        for y in range(16):
            for x in range(16):
                if x < 2 or x > 13:
                    continue
                s = (x * 7 + (y - f * 4) * 1) % 16
                c = alpha(WATER, 190)
                if s < 3:
                    c = alpha(WATER_L, 210)
                elif s > 12:
                    c = alpha(WATER_M, 180)
                if x in (2, 13):
                    c = alpha(WATER_L, 150)
                cv.set(x, y, c)
    elif kind == "splash":
        for k in range(10):
            a = h2(k, f, 97) * math.pi
            r = 3 + h2(k, f, 98) * 5
            x = 8 + math.cos(a) * r * (1 if k % 2 else -1)
            y = 13 - math.sin(a) * r * 0.8 - f
            cv.set(x, y, alpha(WATER_L, 220))
        cv.rect(1, 14, 14, 15, alpha(WATER_L, 120))
    return cv


def gen(path):
    sheet = Cv(512, 224)
    for mi, mat in enumerate(MATS):
        for var in range(2):
            for mask in range(16):
                sheet.paste(solid_tile(mat, mask, var), mask * 16, (mi * 2 + var) * 16)
    # linha 8: plataformas, ponte, alcapao
    parts = [("plat", "L", 0), ("plat", "M", 0), ("plat", "M", 1), ("plat", "R", 0), ("plat", "S", 0),
             ("bridge", "L", 0), ("bridge", "M", 0), ("bridge", "M", 1), ("bridge", "R", 0), ("bridge", "S", 0),
             ("trap", "cL", 0), ("trap", "cM", 0), ("trap", "cR", 0), ("trap", "oL", 0), ("trap", "oM", 0), ("trap", "oR", 0)]
    for i, (k, p, v) in enumerate(parts):
        sheet.paste(platform_piece(k, p, v), i * 16, 8 * 16)
    for v in range(4):
        sheet.paste(back_tile("cave", v), v * 16, 9 * 16)
        sheet.paste(back_tile("brick", v), (4 + v) * 16, 9 * 16)
        sheet.paste(back_tile("wood", v), (8 + v) * 16, 9 * 16)
    for mi, mat in enumerate(MATS):
        for v in range(4):
            sheet.paste(cap_tile(mat, v), (mi * 4 + v) * 16, 10 * 16)
            sheet.paste(lip_tile(mat, v), (mi * 4 + v) * 16, 11 * 16)
        for wi, wh in enumerate(["NW", "NE", "SW", "SE"]):
            sheet.paste(inner_corner(mat, wh), (mi * 4 + wi) * 16, 12 * 16)
    for f in range(4):
        sheet.paste(water_tile("surface", f), f * 16, 13 * 16)
        sheet.paste(water_tile("fall", f), (6 + f) * 16, 13 * 16)
        sheet.paste(water_tile("splash", f), (10 + f) * 16, 13 * 16)
    for f in range(2):
        sheet.paste(water_tile("deep", f), (4 + f) * 16, 13 * 16)
    sheet.save(path)
