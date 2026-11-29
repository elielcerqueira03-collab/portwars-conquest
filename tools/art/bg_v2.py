"""Gera fundos v2 (320x240, 4 camadas de parallax) para valley, forest e ruins.

Camada 0: opaca (ceu). Camadas 1-3: RGBA transparentes, repetem na horizontal.
Uso: python tools/art/bg_v2.py
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sanct_common import C, Cv, alpha, dither, fbm, h2, mix, shade  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BG = os.path.join(ROOT, "assets", "backgrounds")
REVIEW = os.path.join(ROOT, "art_review")
W, H = 320, 240

# Paleta-mestra (ART_DIRECTION_V2)
NIGHT = C("#0f0b24")
INDIGO = C("#1b1640")
VIOLET = C("#2e2163")
PURPLE = C("#4a2f84")
BLUE = C("#2f5fb3")
BLUE_L = C("#4f8fe0")
CYAN = C("#5fd8ff")
CYAN_ICE = C("#bff4ff")
MAGENTA = C("#d2457f")
PINK = C("#ff79a8")
PINK_P = C("#ffc2d8")
AMBER = C("#ffb347")
GOLD = C("#ffd977")
EMBER = C("#ff6a3d")
RED = C("#ff3b5c")
WHITE_W = C("#fff4e6")
LILAC = C("#9a93b8")
INK = C("#0a0814")


def pfbm(x, y, s=0, scale=8.0, oct=3):
    """FBM com costura horizontal suave (repete em W)."""
    t = x / W
    a = fbm(x, y, s, scale, oct)
    b = fbm(x - W, y, s, scale, oct)
    c = fbm(x + W, y, s, scale, oct)
    if t < 0.5:
        w = t * 2.0
        w = w * w * (3 - 2 * w)
        return b * (1 - w) + a * w
    w = (t - 0.5) * 2.0
    w = w * w * (3 - 2 * w)
    return a * (1 - w) + c * w


def fill_sky(cv, stops):
    for y in range(H):
        t = y / (H - 1)
        for i in range(len(stops) - 1):
            y0, c0 = stops[i]
            y1, c1 = stops[i + 1]
            if t <= y1 or i == len(stops) - 2:
                f = 0.0 if y1 == y0 else max(0.0, min(1.0, (t - y0) / (y1 - y0)))
                for x in range(W):
                    cv.set(x, y, c0 if not dither(x, y, f) else c1)
                break


def put_glow(cv, cx, cy, r, col, a0=90):
    rr = r * r
    for dy in range(-r, r + 1):
        yy = cy + dy
        if yy < 0 or yy >= H:
            continue
        for dx in range(-r, r + 1):
            d2 = dx * dx + dy * dy
            if d2 <= rr:
                t = 1.0 - (d2 / rr)
                a = int(a0 * t * t)
                if a > 2:
                    cv.set(cx + dx, yy, alpha(col, a))


def draw_stars(cv, seed, count, y_max, warm=False):
    for k in range(count):
        x = int(h2(k, 1, seed) * W)
        y = int(h2(k, 2, seed) ** 1.4 * y_max)
        b = h2(k, 3, seed)
        if warm:
            c = WHITE_W if b > 0.85 else PINK_P if b > 0.6 else C("#b8a0d8")
        else:
            c = WHITE_W if b > 0.88 else CYAN_ICE if b > 0.6 else C("#8890c8")
        a = 140 + int(b * 115)
        cv.set(x, y, alpha(c, a))
        if b > 0.93:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                cv.set(x + dx, y + dy, alpha(c, a // 3))


def ridge(cv, base, amp, scale, seed, col, light=None, rim=None, jag=0.0, darken=0.0):
    for x in range(W):
        n = pfbm(x, 0, seed, scale, 4)
        n2 = pfbm(x * 1.7, 5, seed + 17, scale * 0.6, 2)
        top = int(base - n * amp - n2 * jag)
        for y in range(max(0, top), H):
            dy = y - top
            c = col
            if dy < 2 and light:
                c = light
            elif rim and dy < 7 and dither(x, y, 0.45 - dy * 0.05):
                c = rim
            if darken > 0:
                c = mix(c, INK, darken * min(1.0, dy / 80.0))
            cv.set(x, y, c)


def seam_safe(x, margin=10):
    return margin <= x < W - margin


def haze_band(cv, y0, y1, col, a_base=40):
    for y in range(max(0, y0), min(H, y1)):
        t = (y - y0) / max(1, y1 - y0)
        a = int(a_base * (1.0 - abs(t - 0.5) * 1.6))
        if a <= 0:
            continue
        for x in range(W):
            n = pfbm(x, y * 0.5, 700 + y0, 30, 2)
            aa = int(a * (0.6 + n * 0.8))
            if aa > 3:
                cv.set(x, y, alpha(col, min(120, aa)))


def make_seamless(cv, margin=16):
    """Crossfade horizontal edges so layer tiles seamlessly."""
    px = cv.px
    left = [[px[x, y] for x in range(margin)] for y in range(H)]
    right = [[px[W - margin + x, y] for x in range(margin)] for y in range(H)]
    for y in range(H):
        for i in range(margin):
            t = i / float(margin)
            t = t * t * (3 - 2 * t)
            li = i
            ri = W - margin + i
            lc = left[y][i]
            rc = right[y][i]
            avg = tuple((lc[k] + rc[k]) // 2 for k in range(4))
            px[li, y] = tuple(int(avg[k] * (1 - t) + lc[k] * t) for k in range(4))
            px[ri, y] = tuple(int(avg[k] * (1 - t) + rc[k] * t) for k in range(4))
    for y in range(H):
        a = px[0, y]
        b = px[W - 1, y]
        m = tuple((a[k] + b[k]) // 2 for k in range(4))
        px[0, y] = m
        px[W - 1, y] = m

# ----------------------------- VALLEY -----------------------------

def valley_0():
    cv = Cv(W, H, wrap=True)
    fill_sky(cv, [
        (0.00, C("#1a1238")), (0.18, VIOLET), (0.38, PURPLE),
        (0.55, C("#8a3f7a")), (0.70, MAGENTA), (0.82, C("#f07a5a")),
        (0.92, AMBER), (1.00, C("#ffd89a")),
    ])
    draw_stars(cv, 1001, 70, 90, warm=True)
    sx, sy = 168, 168
    for r, a in ((52, 18), (42, 28), (34, 40), (26, 55)):
        put_glow(cv, sx, sy, r, C("#ffcf70"), a)
    put_glow(cv, sx, sy, 22, GOLD, 120)
    cv.disc(sx, sy, 14, C("#fff0bf"))
    cv.disc(sx, sy, 11, WHITE_W)
    for band, (yy, col, aa) in enumerate([(58, C("#6a4588"), 55), (86, C("#b05578"), 65), (112, C("#f0a06a"), 50)]):
        for x in range(W):
            n = pfbm(x, band * 33, 1100 + band, 36, 3)
            th = int(max(0, (n - 0.42)) * 26)
            basey = yy + int(math.sin(x / 45.0 + band) * 3)
            for dy in range(th):
                y = basey - dy // 2
                a = aa - dy * 2
                if a > 0:
                    cv.set(x, y, alpha(col, a))
                    if dy == th - 1:
                        cv.set(x, y - 1, alpha(mix(col, GOLD, 0.35), min(90, a + 20)))
    for k in range(7):
        bx = int(h2(k, 1, 1200) * W)
        by = int(95 + h2(k, 2, 1200) * 45)
        c = alpha(C("#2a1840"), 160)
        cv.set(bx - 2, by, c); cv.set(bx - 1, by - 1, c); cv.set(bx, by - 1, c)
        cv.set(bx + 1, by - 1, c); cv.set(bx + 2, by, c)
    return cv


def valley_1():
    cv = Cv(W, H, wrap=True)
    ridge(cv, 170, 55, 70, 1300, C("#3a3468"), C("#7a6aa0"), C("#ff9a86"), 8, 0.15)
    ridge(cv, 192, 42, 48, 1310, C("#2f2d5a"), C("#665c90"), C("#f0a07a"), 4, 0.2)
    structures = [(38, 152, 18, 'castle'), (112, 158, 14, 'mill'), (214, 150, 20, 'castle'), (282, 160, 12, 'mill')]
    for sx, sy, sh, kind in structures:
        col = C("#2a2548")
        win = C("#ffd27a")
        if kind == 'castle':
            for i, dx in enumerate([-8, 0, 8]):
                h = sh - abs(i - 1) * 4
                cv.rect(sx + dx - 2, sy - h, sx + dx + 2, sy, col)
                cv.set(sx + dx, sy - h - 1, col)
                if h2(sx + dx, sy, 1320) > 0.3:
                    cv.set(sx + dx, sy - h + 4, alpha(win, 200))
                    put_glow(cv, sx + dx, sy - h + 4, 3, AMBER, 35)
            cv.rect(sx - 10, sy - 6, sx + 10, sy, col)
        else:
            cv.rect(sx - 3, sy - sh, sx + 3, sy, col)
            cv.poly([(sx - 6, sy - sh), (sx + 6, sy - sh), (sx, sy - sh - 8)], col)
            cv.set(sx, sy - sh + 5, alpha(win, 190))
            put_glow(cv, sx, sy - sh + 5, 3, AMBER, 30)
    haze_band(cv, 170, 210, PINK_P, 28)
    return cv


def valley_2():
    cv = Cv(W, H, wrap=True)
    ridge(cv, 196, 34, 34, 1400, C("#252446"), C("#4a4670"), C("#7a6a88"), 3, 0.25)
    for k in range(28):
        x = int(h2(k, 1, 1410) * W)
        base = 196 - int(pfbm(x, 0, 1400, 34, 4) * 34)
        h = 6 + int(h2(k, 2, 1410) * 10)
        cv.rect(x, base - h, x + 1, base, C("#1f1d3c"))
        r = 3 + int(h2(k, 3, 1410) * 3)
        cv.disc(x, base - h, r, C("#26244a"))
    haze_band(cv, 188, 230, C("#d89090"), 22)
    for k in range(12):
        x = int(h2(k, 5, 1420) * W)
        y = int(170 + h2(k, 6, 1420) * 50)
        cv.set(x, y, alpha(GOLD, 120))
    return cv


def valley_3():
    cv = Cv(W, H, wrap=True)
    near = C("#14122a")
    ridge(cv, 218, 26, 24, 1500, near, C("#3a3458"), None, 2, 0.15)
    for x in range(W):
        n = pfbm(x, 0, 1510, 10, 3)
        top = int(214 - n * 20)
        for y in range(top, H):
            dy = y - top
            cv.set(x, y, near if dy > 1 else C("#252244"))
    for k in range(18):
        x = int(h2(k, 1, 1520) * W)
        base = 214 - int(pfbm(x, 0, 1510, 10, 3) * 20)
        h = 8 + int(h2(k, 2, 1520) * 14)
        for i in range(h):
            cv.set(x + int(math.sin(i / 5.0 + k) * 1.5), base - i, C("#1d1a34"))
    return cv

# ----------------------------- FOREST -----------------------------

def forest_0():
    cv = Cv(W, H, wrap=True)
    fill_sky(cv, [
        (0.00, C("#071018")), (0.20, C("#0b1622")), (0.45, C("#102433")),
        (0.70, C("#163844")), (0.90, C("#1a4a4a")), (1.00, C("#163f3a")),
    ])
    draw_stars(cv, 2001, 110, 120, warm=False)
    # lua fria
    mx, my = 252, 54
    for r, a in ((30, 12), (24, 20), (19, 30)):
        put_glow(cv, mx, my, r, CYAN_ICE, a)
    cv.disc(mx, my, 13, C("#d8ecff"))
    cv.disc(mx + 3, my - 2, 12, C("#eef7ff"))
    for (cx, cy, r) in [(246, 50, 2), (257, 58, 1), (250, 60, 1)]:
        cv.disc(cx, cy, r, C("#c8ddf0"))
    # n?voa verde-azulada baixa no c?u
    for x in range(W):
        n = pfbm(x, 20, 2100, 50, 3)
        yb = int(150 + n * 30)
        for y in range(yb, H):
            a = int((y - yb) * 0.8)
            if a > 0:
                cv.set(x, y, alpha(C("#163a3a"), min(60, a)))
    return cv


def forest_1():
    cv = Cv(W, H, wrap=True)
    far = C("#14283a")
    rim = C("#3d6f82")
    ridge(cv, 175, 45, 60, 2200, far, C("#2a4f66"), rim, 5, 0.2)
    # copas distantes em camadas
    for x in range(W):
        n = pfbm(x, 0, 2210, 18, 3)
        top = int(160 - n * 40)
        for y in range(top, H):
            dy = y - top
            c = C("#102231") if dy > 3 else C("#1d4252")
            cv.set(x, y, c)
    # raios de luz (god rays) diagonais suaves
    for k in range(5):
        rx = int(60 + k * 55 + h2(k, 1, 2220) * 20)
        for y in range(40, 210):
            x = rx + int((y - 40) * 0.35)
            for w in range(-2, 3):
                xx = x + w
                if 0 <= xx < W:
                    a = max(0, 28 - abs(w) * 8 - int((y - 40) * 0.08))
                    if a > 0:
                        cv.set(xx, y, alpha(C("#8fd8c0"), a))
    haze_band(cv, 165, 210, C("#1a4a4a"), 35)
    return cv


def forest_2():
    cv = Cv(W, H, wrap=True)
    # floresta m?dia com troncos gigantes
    for i, tx in enumerate([35, 95, 155, 215, 275]):
        tw = 8 + int(h2(i, 1, 2300) * 4)
        base_col = C("#0f1d24")
        for y in range(80, H):
            sway = int(math.sin(y / 28.0 + i) * 1.5)
            for dx in range(-tw // 2, tw // 2 + 1):
                c = base_col if dx > -tw // 2 + 1 else C("#1a3340")
                cv.set(tx + dx + sway, y, c)
        # copa
        for k in range(10):
            cx = tx + int((h2(k, 2, 2310 + i) - 0.5) * 50)
            cy = 70 + int(h2(k, 3, 2310 + i) * 40)
            r = 6 + int(h2(k, 4, 2310 + i) * 8)
            cv.disc(cx, cy, r, C("#122836"))
            if k % 3 == 0:
                cv.disc(cx - 1, cy - 1, max(2, r - 3), C("#1a3e46"))
    # copas preenchendo topo
    for x in range(W):
        n = pfbm(x, 0, 2320, 14, 3)
        top = int(118 - n * 36)
        for y in range(top, 170):
            dy = y - top
            c = C("#142a34") if dy > 2 else C("#245058")
            cv.set(x, y, c)
    # cogumelos luminosos ciano ao fundo
    for k in range(10):
        mx = int(h2(k, 1, 2330) * W)
        my = int(185 + h2(k, 2, 2330) * 35)
        cv.set(mx, my, C("#1b3a3a"))
        cv.set(mx, my - 1, C("#5fe0d0"))
        put_glow(cv, mx, my - 1, 4, CYAN, 35)
    haze_band(cv, 150, 210, C("#123838"), 30)
    # vaga-lumes
    for k in range(16):
        x = int(h2(k, 1, 2340) * W)
        y = int(140 + h2(k, 2, 2340) * 80)
        cv.set(x, y, alpha(C("#c8ff8a"), 160))
        if k % 4 == 0:
            put_glow(cv, x, y, 2, C("#b8ff70"), 25)
    return cv


def forest_3():
    cv = Cv(W, H, wrap=True)
    near = C("#0a1218")
    rim = C("#1e3a40")
    for x in range(W):
        n = pfbm(x, 0, 2400, 12, 3)
        top = int(205 - n * 28)
        for y in range(top, H):
            cv.set(x, y, near if y > top + 1 else rim)
    # troncos pr?ximos grandes
    for tx, tw in [(28, 10), (290, 9)]:
        for y in range(30, H):
            sway = int(math.sin(y / 35.0 + tx) * 2)
            for dx in range(-tw // 2, tw // 2 + 1):
                c = near if dx > -tw // 2 else C("#162830")
                cv.set(tx + dx + sway, y, c)
        # raiz/copa escura no topo
        for k in range(8):
            cx = tx + int((h2(k, 1, 2410 + tx) - 0.5) * 36)
            cy = 20 + int(h2(k, 2, 2410 + tx) * 24)
            cv.disc(cx, cy, 5 + int(h2(k, 3, 2410 + tx) * 4), C("#0d1820"))
    # cipos
    for k in range(6):
        x = int(h2(k, 1, 2420) * W)
        ln = 25 + int(h2(k, 2, 2420) * 45)
        for y in range(0, ln):
            xx = x + int(math.sin(y / 8.0 + k) * 2)
            cv.set(xx, y, C("#101c24"))
    return cv

# ----------------------------- RUINS -----------------------------

def ruins_0():
    cv = Cv(W, H, wrap=True)
    fill_sky(cv, [
        (0.00, C("#0c0820")), (0.25, INDIGO), (0.50, C("#241858")),
        (0.72, C("#352070")), (0.90, C("#2a1f55")), (1.00, C("#1a1538")),
    ])
    draw_stars(cv, 3001, 130, 150, warm=False)
    # aurora magenta/ciano
    for x in range(W):
        for band, (basey, col, amp, sc) in enumerate([
            (78, MAGENTA, 26, 28), (98, C("#8a50d0"), 20, 34), (118, CYAN, 18, 24)
        ]):
            n = pfbm(x, band * 20, 3100 + band, sc, 3)
            y = int(basey + (n - 0.5) * amp + math.sin(x / 60.0 + band) * 6)
            for dy in range(-4, 5):
                yy = y + dy
                if 0 <= yy < H:
                    a = max(0, 36 - abs(dy) * 7)
                    a = int(a * (0.5 + n))
                    if a > 2:
                        cv.set(x, yy, alpha(col, a))
    # nuvens finas escuras
    for x in range(W):
        n = pfbm(x, 0, 3120, 40, 2)
        if n > 0.62:
            y = int(130 + (n - 0.62) * 60)
            cv.set(x, y, alpha(C("#1a1538"), 60))
    return cv


def ruins_1():
    cv = Cv(W, H, wrap=True)
    far = C("#201a42")
    rim = C("#5a4a88")
    ridge(cv, 176, 40, 55, 3200, far, C("#352d60"), rim, 4, 0.2)
    # ruinas colossais em silhueta
    col = C("#181433")
    rim2 = C("#4e4080")
    # arco grande
    ax = 150
    for x in range(ax - 34, ax + 35):
        top = int(128 + abs(x - ax) * 0.6)
        for y in range(top, 185):
            if abs(x - ax) < 24 and y < 172:
                continue
            c = col if y > top + 2 else rim2
            cv.set(x, y, c)
    # colunas quebradas
    for cx, h, bw in [(40, 52, 5), (62, 38, 4), (240, 58, 6), (268, 44, 4), (292, 34, 3)]:
        top = 180 - h
        for x in range(cx - bw, cx + bw + 1):
            jag = int(h2(x, 0, 3210 + cx) * 4)
            for y in range(top + jag, 185):
                cv.set(x, y, col)
        cv.rect(cx - bw - 1, top + int(h2(cx, 1, 3210) * 4), cx + bw + 1, top + 3 + int(h2(cx, 1, 3210) * 4), col)
        for y in range(top + 4, top + 12):
            if 0 <= cx - bw < W:
                cv.set(cx - bw, y, rim2)
    # estatuas quebradas
    for sx in [105, 205]:
        cv.rect(sx - 3, 158, sx + 3, 184, col)
        cv.disc(sx, 152, 5, col)
        cv.set(sx - 1, 151, C("#ff6078"))  # olho/brasa
        put_glow(cv, sx - 1, 151, 3, RED, 30)
    haze_band(cv, 165, 205, C("#3a2860"), 30)
    return cv


def ruins_2():
    cv = Cv(W, H, wrap=True)
    mid = C("#15122c")
    rim = C("#3a3260")
    ridge(cv, 194, 30, 30, 3300, mid, rim, None, 3, 0.25)
    # blocos de ruina e arcos menores
    for k in range(14):
        x = int(h2(k, 1, 3310) * W)
        base = 194 - int(pfbm(x, 0, 3300, 30, 4) * 30)
        bw = 4 + int(h2(k, 2, 3310) * 8)
        bh = 6 + int(h2(k, 3, 3310) * 14)
        for xx in range(x - bw // 2, x + bw // 2):
            for y in range(base - bh, base):
                cv.set(xx, y, C("#181434"))
        cv.set(x - bw // 2, base - bh + 2, C("#3a3260"))
    # brasas subindo
    for k in range(18):
        x = int(h2(k, 1, 3320) * W)
        y = int(120 + h2(k, 2, 3320) * 90)
        c = EMBER if k % 3 == 0 else AMBER if k % 3 == 1 else RED
        cv.set(x, y, alpha(c, 170))
        if k % 5 == 0:
            cv.set(x, y - 1, alpha(GOLD, 90))
    haze_band(cv, 185, 225, C("#2a1f50"), 24)
    return cv


def ruins_3():
    cv = Cv(W, H, wrap=True)
    near = C("#100d22")
    rim = C("#2a2448")
    for x in range(W):
        n = pfbm(x, 0, 3400, 11, 3)
        top = int(210 - n * 24)
        for y in range(top, H):
            cv.set(x, y, near if y > top + 1 else rim)
    # pilares pr?ximos escuros
    for px, bw, bh in [(22, 8, 90), (306, 7, 80)]:
        for x in range(px - bw // 2, px + bw // 2 + 1):
            for y in range(H - bh, H):
                c = near if x > px - bw // 2 else C("#201a38")
                cv.set(x, y, c)
        for y in range(H - bh, H - bh + 4):
            cv.rect(px - bw // 2 - 1, y, px + bw // 2 + 1, y, C("#181430"))
    # fragmentos/rochas
    for k in range(10):
        x = int(h2(k, 1, 3410) * W)
        y = int(215 + h2(k, 2, 3410) * 20)
        cv.rect(x, y, x + 2 + int(h2(k, 3, 3410) * 3), y + 1, C("#15122a"))
    # brasas pr?ximas (poucas)
    for k in range(6):
        x = int(h2(k, 1, 3420) * W)
        y = int(180 + h2(k, 2, 3420) * 40)
        cv.set(x, y, alpha(EMBER, 130))
    return cv

# ----------------------------- GERA??O / REVIEW -----------------------------

THEMES = {
    "valley": [valley_0, valley_1, valley_2, valley_3],
    "forest": [forest_0, forest_1, forest_2, forest_3],
    "ruins": [ruins_0, ruins_1, ruins_2, ruins_3],
}


def composite(layers):
    from PIL import Image
    base = layers[0].im.convert("RGBA")
    for cv in layers[1:]:
        base.alpha_composite(cv.im)
    return base


def make_review():
    from PIL import Image, ImageDraw
    scale = 2
    cw, ch = W * scale, H * scale
    pad = 8
    label_h = 18
    names = list(THEMES.keys())
    cols = len(names)
    img = Image.new("RGBA", (cols * cw + (cols + 1) * pad, ch + label_h + 2 * pad), (18, 14, 30, 255))
    draw = ImageDraw.Draw(img)
    for c, name in enumerate(names):
        layers = [f() for f in THEMES[name]]
        comp = composite(layers).resize((cw, ch), Image.NEAREST)
        x = pad + c * (cw + pad)
        y = pad
        img.alpha_composite(comp, (x, y))
        draw.text((x + 4, y + ch + 2), f"{name} - 4 camadas compostas", fill=(220, 215, 235, 255))
    out = os.path.join(REVIEW, "bg_v2_review.png")
    img.convert("RGB").save(out)
    print("review:", out)

    rows = len(names)
    cols2 = 5
    labels = ["composite", "L0 sky", "L1 far", "L2 mid", "L3 near"]
    img2 = Image.new("RGBA", (cols2 * cw + (cols2 + 1) * pad, rows * (ch + label_h) + (rows + 1) * pad), (18, 14, 30, 255))
    draw2 = ImageDraw.Draw(img2)
    ck = Image.new("RGBA", (cw, ch), (30, 26, 44, 255))
    block = Image.new("RGBA", (8, 8), (40, 35, 56, 255))
    for yy in range(0, ch, 16):
        for xx in range(0, cw, 16):
            ck.paste(block, (xx, yy))
            if xx + 8 < cw and yy + 8 < ch:
                ck.paste(block, (xx + 8, yy + 8))
    for r, name in enumerate(names):
        layers = [f() for f in THEMES[name]]
        comps = [composite(layers)] + [cv.im for cv in layers]
        for c2, iml in enumerate(comps):
            thumb = iml.convert("RGBA").resize((cw, ch), Image.NEAREST)
            x = pad + c2 * (cw + pad)
            y = pad + r * (ch + label_h + pad)
            img2.alpha_composite(ck, (x, y))
            img2.alpha_composite(thumb, (x, y))
            draw2.text((x + 3, y + ch + 2), f"{name} {labels[c2]}", fill=(220, 215, 235, 255))
    out2 = os.path.join(REVIEW, "bg_v2_layers.png")
    img2.convert("RGB").save(out2)
    print("review:", out2)


def gen():
    os.makedirs(BG, exist_ok=True)
    os.makedirs(REVIEW, exist_ok=True)
    for name, funcs in THEMES.items():
        for i, f in enumerate(funcs):
            cv = f()
            make_seamless(cv, 14)
            path = os.path.join(BG, f"{name}_{i}.png")
            cv.save(path)
            print("wrote", path)
    make_review()


if __name__ == "__main__":
    gen()
