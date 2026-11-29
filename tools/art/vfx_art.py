from pathlib import Path

from PIL import Image

from sanct_common import *


ROOT = Path(__file__).resolve().parents[2]
SHEET_PATH = ROOT / "assets" / "sprites" / "vfx.png"
REVIEW_PATH = ROOT / "art_review" / "vfx_review.png"

WHITE = C("#ffffff")
HOT = C("#fffbe0")
PALE = C("#fff0b8")
RUST = C("#b8432c")
VIOLET_D = mix(VIOLET, INK2, 0.45)
ROSE = mix(VIOLET_L, EMBER_L, 0.45)
ROSE_L = mix(ROSE, WHITE, 0.4)
SNOW = C("#f2feff")
FROST = C("#b8f3ff")
DUST_L = mix(STONE_L, DIRT_L, 0.45)
DUST = mix(STONE, DIRT, 0.5)


def fade(c, k):
    return alpha(c, max(0, min(255, int(c[3] * k))))


def band(x, y, t, colors):
    if not colors:
        return None
    t = max(0.0, min(1.0, t))
    u = t * (len(colors) - 1)
    i = int(u)
    if i >= len(colors) - 1:
        return colors[-1]
    if dither(x, y, u - i):
        return colors[i + 1]
    return colors[i]


def glow_ellipse(cv, cx, cy, rx, ry, colors, seed=0, noise=0.0):
    rx, ry = max(0.5, rx), max(0.5, ry)
    for y in range(int(cy - ry - 2), int(cy + ry + 3)):
        for x in range(int(cx - rx - 2), int(cx + rx + 3)):
            dx = (x - cx) / rx
            dy = (y - cy) / ry
            d = math.hypot(dx, dy)
            n = (fbm(x + seed * 13, y - seed * 9, seed * 7 + int(cy), 3.5, 2) - 0.5) * noise
            t = d + n
            if t > 1.02 or t < 0.0:
                continue
            c = band(x, y, max(0.0, min(1.0, t)), colors)
            if c is not None:
                cv.set(x, y, c)


def flame_blob(cv, cx, cy, r, f, seed, colors, updraft=0.0):
    for y in range(int(cy - r - 3), int(cy + r + 3)):
        for x in range(int(cx - r - 3), int(cx + r + 4)):
            dx = x - cx
            dy = y - cy
            lift = max(0.0, -dy / max(1, r))
            dy2 = dy * (1.0 + updraft * lift)
            a = math.atan2(dy2, dx)
            wob = 0.74 + 0.42 * fbm(
                math.cos(a) * 5 + seed * 11,
                math.sin(a) * 5 + f * 7,
                seed * 13 + f,
                3.0,
                2,
            )
            lim = r * wob
            d = math.hypot(dx, dy2)
            if d > lim:
                continue
            n = (fbm(x * 1.3 + seed * 5, y * 1.3 - f * 3, seed * 17 + f, 3.2, 2) - 0.5) * 0.14
            c = band(x, y, max(0.0, min(1.0, d / lim + n)), colors)
            if c is not None:
                cv.set(x, y, c)


def smoke_puff(cv, cx, cy, r, seed, strength=1.0):
    colors = [
        fade(DUST_L, 150 * strength),
        fade(STONE_M, 140 * strength),
        fade(CAVE_BK2, 125 * strength),
        fade(INK2, 90 * strength),
    ]
    for y in range(int(cy - r - 1), int(cy + r + 2)):
        for x in range(int(cx - r - 1), int(cx + r + 2)):
            dx = (x - cx) / max(0.5, r)
            dy = (y - cy) / max(0.5, r * 0.8)
            d = math.hypot(dx, dy)
            n = (fbm(x + seed * 9, y - seed * 5, seed * 3 + int(cx), 3.0, 3) - 0.5) * 0.42
            t = d + n
            if t > 1.0 or t < 0.0:
                continue
            c = band(x, y, t, colors)
            if c is not None:
                cv.set(x, y, c)


def thick_line(cv, x0, y0, x1, y1, c, thick=1):
    dx, dy = x1 - x0, y1 - y0
    ln = max(1.0, math.hypot(dx, dy))
    px, py = -dy / ln, dx / ln
    for k in range(thick):
        off = k - (thick - 1) / 2.0
        cv.line(x0 + px * off, y0 + py * off, x1 + px * off, y1 + py * off, c)


def ring_arc(cv, cx, cy, rx, ry, c, seed=0, gap=0.0, thick=1, phase=0.0):
    for deg in range(0, 360, 2):
        if h2(deg, seed, 11) < gap:
            continue
        a = math.radians(deg + phase)
        ca, sa = math.cos(a), math.sin(a)
        for k in range(thick):
            rr = 0.55 * k
            cv.set(round(cx + rx * ca + rr * ca), round(cy + ry * sa + rr * sa), c)


def star_rays(cv, cx, cy, rays, length, c, core=None, seed=0, phase=0.0, gap=0.0, thick=1):
    for i in range(rays):
        if h2(i, seed, 23) < gap:
            continue
        a = phase + 2 * math.pi * i / rays
        ln = length * (0.78 + 0.32 * h2(i, seed, 31))
        ex = cx + math.cos(a) * ln
        ey = cy + math.sin(a) * ln
        thick_line(cv, cx, cy, ex, ey, c, thick)
        if core is not None:
            cv.line(cx, cy, cx + math.cos(a) * max(1, ln - 2), cy + math.sin(a) * max(1, ln - 2), core)


def crystal_shard(cv, cx, cy, a, length, width, body, edge, tip=None):
    ux, uy = math.cos(a), math.sin(a)
    px, py = -uy, ux
    bx, by = cx - ux * 1.5, cy - uy * 1.5
    p1 = (cx + ux * length + px * width, cy + uy * length + py * width)
    p2 = (cx + ux * (length + 1.5), cy + uy * (length + 1.5))
    p3 = (cx + ux * length - px * width, cy + uy * length - py * width)
    cv.poly([(bx, by), p1, p2, p3], body)
    cv.line(bx, by, p2[0], p2[1], edge)
    if tip is not None:
        cv.set(round(p2[0]), round(p2[1]), tip)


def rotate_points(pts, cx, cy, a):
    ca, sa = math.cos(a), math.sin(a)
    return [
        (cx + (x - cx) * ca - (y - cy) * sa, cy + (x - cx) * sa + (y - cy) * ca)
        for x, y in pts
    ]


def smear_color(x, y, s, width, pal, strength=255):
    w = max(0.4, width)
    t = s / (2.0 * w)
    if t > 1 - 1.0 / w:
        c = pal[0]
    elif t > 0.62:
        c = pal[1] if dither(x, y, (t - 0.62) / 0.2) else pal[2]
    elif t > 0.32:
        c = pal[2] if dither(x, y, (t - 0.32) / 0.3) else pal[3]
    elif t > 0.12:
        c = pal[3] if dither(x, y, (t - 0.12) / 0.2) else pal[4]
    else:
        c = pal[4] if dither(x, y, t / 0.12) else pal[5]
    return fade(c, strength)


def arc_smear(cv, style, f):
    """Meia-lua de golpe (lamina varrendo de cima para baixo), estilo acao: borda de ataque branca,
    miolo claro, cauda quente com dither e dissolucao em tiras nos ultimos quadros."""
    heavy = style == 1
    cx, cy = (8, 16)
    rx, ry = (30.0, 15.5) if heavy else (27.0, 15.0)
    ro = 1.0
    tmax = 8.0 if heavy else 5.5
    a0, a1 = math.radians(-78), math.radians(80)
    spans = [(0.0, 0.38), (0.0, 0.86), (0.04, 1.0), (0.30, 1.0), (0.58, 1.0)]
    thin = [0.55, 1.0, 1.0, 0.65, 0.38][f]
    u0, u1 = spans[f]
    WHITE = C("#ffffff")
    PALE = C("#fff6c8")
    CORE = C("#ffe08a") if not heavy else C("#ffd36a")
    WARM = C("#ffb45a") if not heavy else C("#ff9440")
    DEEP = C("#d8682e") if not heavy else C("#c2462a")
    for y in range(32):
        for x in range(48):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            r = math.hypot(dx, dy)
            a = math.atan2(dy, dx)
            if a < a0 or a > a1:
                continue
            u = (a - a0) / (a1 - a0)
            if u < u0 or u > u1:
                continue
            # espessura: maxima perto da ponta que avanca (u1), afinando para tras
            lead = (u - u0) / max(0.01, (u1 - u0))
            prof = math.sin(math.pi * min(1.0, u * 1.05)) ** 0.5
            t = tmax * thin * prof * (0.55 + 0.45 * lead)
            if t < 0.8:
                continue
            d = (ro - r) / (t / 15.0)  # 0 = borda externa (ataque), 1 = borda interna
            if d < 0 or d > 1:
                continue
            # dissolucao nos quadros finais: tiras radiais e furos
            if f >= 3:
                stripe = (int(a * 30) + f) % 4 == 0
                if stripe or h2(x, y, 40 + f) < (0.12 if f == 3 else 0.35) * (1 - lead * 0.5):
                    continue
            if d < 0.16:
                c = WHITE
            elif d < 0.38:
                c = PALE if lead > 0.35 else CORE
            elif d < 0.66:
                c = CORE if not dither(x, y, (d - 0.38) * 3.5) else WARM
            else:
                if not dither(x, y, 1.0 - (d - 0.66) * 2.6):
                    continue
                c = WARM if d < 0.82 else DEEP
            if f >= 3 and c is WHITE:
                c = PALE
            cv.set(x, y, c)
    # faiscas na ponta (golpe pesado) e fiapos soltos na cauda
    tipa = a0 + (a1 - a0) * u1
    tx, ty = cx + math.cos(tipa) * (rx - 1), cy + math.sin(tipa) * (ry - 1)
    if f in (1, 2):
        n = 5 if heavy else 2
        for k in range(n):
            ang = tipa + math.pi / 2 + (h2(k, f, 7) - 0.5) * 1.4
            ln = 2 + int(h2(k, f, 8) * (5 if heavy else 3))
            for i in range(ln):
                cv.set(tx + math.cos(ang) * (i + 1), ty + math.sin(ang) * (i + 1), WHITE if i < ln // 2 else CORE)
    if f >= 2:
        for k in range(6 if f > 2 else 3):
            ang = a0 + (a1 - a0) * (u0 + h2(k, f, 9) * (u1 - u0))
            rr = 1.0 - (h2(k, f, 10) * tmax + 2) / 15.0
            cv.set(cx + math.cos(ang) * rr * rx - (f - 1), cy + math.sin(ang) * rr * ry, CORE if k % 2 else WARM)


def thrust_smear(cv, f):
    if f < 3:
        pal = [WHITE, HOT, PALE, GOLD_L, EMBER, fade(EMBER_M, 190)]
    elif f == 3:
        pal = [HOT, PALE, GOLD_L, EMBER, fade(EMBER_M, 180), fade(EMBER_D, 120)]
    else:
        pal = [PALE, GOLD_L, EMBER, fade(EMBER_M, 180), fade(EMBER_D, 130), fade(EMBER_M, 95)]
    x0, x1, half, strength = [
        (4, 25, 1.6, 255),
        (2, 46, 4.0, 255),
        (2, 47, 3.8, 255),
        (8, 44, 2.5, 185),
        (14, 40, 1.3, 125),
    ][f]
    yc = 16 + [0, 0, 1, 1, 0][f]
    gap = [0.0, 0.0, 0.05, 0.26, 0.5][f]
    for x in range(x0, x1 + 1):
        q = (x - x0) / max(1, x1 - x0)
        h = half * (1 - q) ** 0.62
        if h < 0.45:
            continue
        if gap and h2(int(q * 38), f * 13, 239) < gap:
            continue
        top = yc - h
        for y in range(round(top), round(yc + h) + 1):
            s = y - top
            if s < 0 or s > 2 * h:
                continue
            cv.set(x, y, smear_color(x, y, s, h, pal, strength))
    if f in (1, 2):
        cv.line(x0 + 2, round(yc), x1 - 3, round(yc), fade(HOT, 255))
    if f < 2:
        cv.set(x1, round(yc), fade(WHITE, strength))
    for k in range([2, 5, 6, 4, 2][f]):
        if f >= 3 and h2(k, f, 251) < 0.35:
            continue
        side = -1 if k % 2 == 0 else 1
        sy = round(yc + side * (5 + int(h2(k, f, 241) * 6)))
        sx = 3 + int(h2(k, f, 243) * 8)
        ln = 6 + int(h2(k, f, 247) * 12)
        col = [PALE, GOLD_L, HOT, EMBER_L][k % 4]
        for xx in range(sx, min(cv.w, sx + ln)):
            if f >= 3 and h2(xx // 3, f, 253) < 0.35:
                continue
            cv.set(xx, sy, fade(col, strength))


def impact_cut(cv, f):
    cx = cy = 16
    lens = [5, 9, 12, 10, 6, 3]
    counts = [6, 8, 8, 7, 5, 4]
    strength = 255 if f < 3 else (190 if f == 3 else 130)
    pal = [WHITE, HOT, GOLD_L, fade(EMBER_L, 160)] if f < 3 else [HOT, GOLD_L, fade(EMBER, 150), fade(EMBER_M, 90)]
    star_rays(
        cv, cx, cy, counts[f], lens[f], fade(pal[1], strength),
        core=fade(pal[0], strength), seed=f + 3, phase=f * 0.17,
        gap=0.0 if f < 3 else (0.2 if f == 3 else 0.4), thick=2 if f in (1, 2) else 1,
    )
    r = [2, 3, 3, 2, 1, 1][f]
    cv.poly([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fade(pal[0], strength))
    cv.set(cx, cy, fade(WHITE, strength))
    for k in range([2, 4, 6, 4, 2, 1][f]):
        a = h2(k, f, 5) * 2 * math.pi
        rr = lens[f] + 2 + h2(k, f, 9) * 4
        x, y = round(cx + math.cos(a) * rr), round(cy + math.sin(a) * rr)
        cv.set(x, y, fade(pal[k % len(pal)], strength))


def impact_blunt(cv, f):
    cx = cy = 16
    r = [4, 7, 10, 12, 13, 14][f]
    strength = [220, 220, 190, 150, 110, 80][f]
    gap = [0, 0.05, 0.12, 0.3, 0.5, 0.7][f]
    ring_arc(cv, cx, cy, r, r, fade(DUST_L, strength), seed=f + 11, gap=gap,
             thick=2 if f < 3 else 1, phase=f * 7)
    ring_arc(cv, cx, cy, r * 0.64, r * 0.64, fade(STONE_L, min(255, strength + 30)),
             seed=f + 13, gap=min(0.8, gap + 0.12), thick=1, phase=f * 11)
    star_rays(cv, cx, cy, 4, [4, 6, 7, 5, 3, 2][f], fade(EMBER_L, strength),
              core=fade(WHITE, strength) if f < 3 else fade(HOT, strength),
              seed=f + 17, phase=math.pi / 4 + f * 0.13, thick=2 if f in (1, 2) else 1)
    for k in range([3, 7, 10, 9, 6, 3][f]):
        a = h2(k, f, 19) * 2 * math.pi
        rr = r + h2(k, f, 23) * 5
        x, y = round(cx + math.cos(a) * rr), round(cy + math.sin(a) * rr)
        c = [DUST_L, DUST, STONE_L, DIRT][k % 4]
        cv.set(x, y, fade(c, strength))
        if f < 3 and k % 3 == 0:
            cv.set(x + 1, y, fade(HOT, strength))


def impact_ice(cv, f):
    cx = cy = 16
    mist_r = [4, 7, 9, 8, 5, 3][f]
    glow_ellipse(cv, cx, cy, mist_r, mist_r,
                 [fade(SNOW, 190), fade(FROST, 150), fade(CRYSTAL_M, 100), fade(WATER, 60)],
                 seed=f + 13, noise=0.16)
    count = [4, 6, 8, 6, 4, 2][f]
    length = [5, 8, 11, 10, 7, 4][f]
    strength = 255 if f < 3 else (190 if f == 3 else 130)
    body = CRYSTAL_M if f < 4 else CRYSTAL_D
    for k in range(count):
        if f >= 3 and h2(k, f, 41) > (0.82 if f == 3 else 0.66):
            continue
        a = 2 * math.pi * k / count + f * 0.24
        crystal_shard(
            cv, cx, cy, a, length, 2 if f < 3 else 1,
            fade(body, strength), fade(FROST if f < 4 else CRYSTAL, strength),
            fade(SNOW, strength) if f < 4 else None,
        )
    r = [2, 3, 3, 2, 1, 1][f]
    cv.poly([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fade(CRYSTAL, strength))
    cv.line(cx, cy - r, cx, cy + r, fade(SNOW, strength))
    for k in range([2, 5, 7, 5, 3, 1][f]):
        x = 5 + int(h2(k, f, 43) * 22)
        y = 5 + int(h2(k, f, 47) * 22)
        cv.set(x, y, fade([SNOW, FROST, CRYSTAL, CRYSTAL_M][k % 4], strength))


def impact_fire(cv, f):
    cx = cy = 16
    pals = [
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 180)],
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_D, 160)],
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 160)],
        [HOT, EMBER_L, EMBER, fade(EMBER_M, 150), fade(INK2, 80)],
        [EMBER_L, EMBER, fade(EMBER_M, 130), fade(INK2, 110), fade(STONE_M, 90)],
        [EMBER, fade(EMBER_M, 100), fade(STONE_M, 90), fade(INK2, 70)],
    ]
    r = [4, 7, 9, 8, 6, 4][f]
    flame_blob(cv, cx, cy, r, f, f + 19, pals[f], updraft=0.18)
    if f <= 3:
        for k in range(3 + f):
            a = h2(k, f, 47) * 2 * math.pi
            ln = r * (0.95 + 0.35 * h2(k, f, 53))
            ex, ey = cx + math.cos(a) * ln, cy + math.sin(a) * ln
            thick_line(cv, cx, cy, ex, ey, fade(EMBER if k % 2 else EMBER_L, 230), 1)
            cv.set(round(ex), round(ey), fade(HOT, 230))
    if f >= 3:
        base_r = 5 - (f - 3)
        puffs = [
            (16, 10 - (f - 3) * 2, base_r),
            (21 + (f % 2), 12 - (f - 3), max(2, base_r - 1)),
            (12 - (f % 2), 13 - (f - 3), max(2, base_r - 1)),
        ]
        for k, (px, py, pr) in enumerate(puffs[:2 if f == 5 else 3]):
            smoke_puff(cv, px, py, pr, f + 31 + k, 0.75 - 0.1 * (f - 3))
    for k in range([2, 4, 6, 4, 2, 1][f]):
        a = h2(k, f, 59) * 2 * math.pi
        rr = r + 2 + h2(k, f, 61) * 5
        x, y = round(cx + math.cos(a) * rr), round(cy + math.sin(a) * rr)
        cv.set(x, y, fade([HOT, EMBER_L, EMBER, EMBER_M][k % 4], 220 - f * 20))


def impact_arcane(cv, f):
    cx = cy = 16
    base = [4, 7, 10, 12, 13, 14][f]
    gap = [0, 0.04, 0.08, 0.2, 0.38, 0.58][f]
    strength = [255, 255, 230, 180, 130, 90][f]
    ring_arc(cv, cx, cy, base * 0.55, base * 0.55, fade(VIOLET_L, strength),
             seed=f + 63, gap=gap, thick=1, phase=f * 9)
    ring_arc(cv, cx, cy, base * 0.82, base * 0.82, fade(VIOLET, strength),
             seed=f + 67, gap=min(0.85, gap + 0.08), thick=1, phase=f * 13)
    if f < 5:
        ring_arc(cv, cx, cy, base, base, fade(VIOLET_D, min(255, strength + 20)),
                 seed=f + 71, gap=min(0.85, gap + 0.14), thick=1, phase=f * 17)
    count = [6, 8, 8, 6, 4, 2][f]
    for k in range(count):
        a = 2 * math.pi * k / count + f * 0.31
        rr = base * (0.55 + 0.25 * (k % 3))
        x = round(cx + math.cos(a) * rr)
        y = round(cy + math.sin(a) * rr)
        cv.set(x, y, fade(VIOLET_L, strength))
        tx, ty = -math.sin(a), math.cos(a)
        cv.line(x - tx, y - ty, x + tx, y + ty, fade(ROSE_L if k % 2 else VIOLET, strength))
    r = [2, 2, 3, 3, 2, 1][f]
    cv.poly([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fade(VIOLET_L, strength))
    cv.set(cx, cy, fade(WHITE, strength))


def impact_heal(cv, f):
    rise = [0, -1, -2, -4, -6, -8][f]
    size = [2, 3, 4, 3, 2, 1][f]
    strength = 255 if f < 3 else (190 if f == 3 else 130)
    glow_ellipse(cv, 16, 16 + rise, [3, 5, 7, 7, 5, 3][f], [4, 6, 8, 7, 5, 3][f],
                 [fade(SPORE, 170), fade(GRASS_L, 140), fade(TEAL, 80), fade(GOLD_L, 60)],
                 seed=f + 73, noise=0.12)
    cy = 16 + rise
    cv.line(16, cy - size, 16, cy + size, fade(SPORE, strength))
    cv.line(16 - size, cy, 16 + size, cy, fade(GOLD_L, strength))
    cv.line(16, cy - size, 16, cy, fade(HOT, strength))
    cv.set(16, cy, fade(WHITE, strength))
    for k in range([2, 4, 6, 5, 4, 2][f]):
        x = 8 + int(h2(k, f, 79) * 16)
        y = 8 + int(h2(k, f, 83) * 14) + rise
        c = [SPORE, GOLD_L, GRASS_L, TEAL][k % 4]
        cv.set(x, y, fade(c, strength))
        if f < 3 and k % 3 == 0:
            cv.set(x, y - 1, fade(HOT, strength))


def explosion(cv, f):
    cx, cy = 24, 26
    r = [4, 8, 12, 16, 18, 17, 13, 9][f]
    shock = [0, 8, 14, 19, 23, 25, 26, 24][f]
    shock_a = [0, 180, 170, 150, 110, 80, 50, 30][f]
    if f >= 1:
        ring_arc(cv, cx, cy, shock, shock * 0.72, fade(GOLD_L, shock_a),
                 seed=f + 89, gap=0.06 * f, thick=2 if f in (1, 2) else 1, phase=f * 5)
    pals = [
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 180)],
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_D, 160)],
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 160)],
        [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 150)],
        [HOT, EMBER_L, EMBER, fade(EMBER_M, 140), fade(EMBER_D, 110)],
        [EMBER_L, EMBER, fade(EMBER_M, 120), fade(EMBER_D, 90)],
        [EMBER, fade(EMBER_M, 90), fade(EMBER_D, 70)],
        [fade(EMBER_M, 80), fade(EMBER_D, 60)],
    ]
    flame_blob(cv, cx, cy, r, f, f + 97, pals[f], updraft=0.28)
    if f <= 5:
        tongues = [3, 5, 8, 8, 6, 3][f]
        for k in range(tongues):
            a = 2 * math.pi * k / tongues + f * 0.21
            ln = r * (1.0 + 0.35 * h2(k, f, 101))
            ex, ey = cx + math.cos(a) * ln, cy + math.sin(a) * ln
            thick_line(cv, cx, cy, ex, ey, fade(EMBER if k % 2 else EMBER_L, 230 - f * 18), 1)
            cv.set(round(ex), round(ey), fade(HOT, 220 - f * 20))
    if f >= 3:
        base_r = 7 - (f - 3)
        puffs = [
            (24, 14 - (f - 3) * 2, base_r),
            (18 - (f % 2), 17 - (f - 3), max(2, base_r - 1)),
            (30 + (f % 2), 15 - (f - 3), max(2, base_r - 1)),
            (24 + (f % 3 - 1) * 4, 8 - max(0, f - 5) * 2, max(2, base_r - 2)),
        ]
        for k, (px, py, pr) in enumerate(puffs[:2 if f == 7 else 4]):
            smoke_puff(cv, px, py, pr, f + 103 + k, 0.75 - 0.08 * (f - 3))
    for k in range([0, 4, 8, 10, 10, 8, 6, 3][f]):
        a = h2(k, 3, 107) * 2 * math.pi
        sp = [0, 7, 11, 15, 18, 20, 21, 22][f]
        x = round(cx + math.cos(a) * sp)
        y = round(cy + math.sin(a) * sp + max(0, f - 2) * 0.8)
        c = fade(ROCK_L if k % 3 == 0 else ROCK, 220 - f * 14)
        cv.set(x, y, c)
        if k % 4 == 0:
            cv.set(x, y - 1, fade(GOLD_L, 180 - f * 12))
    for k in range([3, 6, 8, 7, 5, 4, 3, 2][f]):
        a = h2(k, f, 109) * 2 * math.pi
        rr = r + 3 + h2(k, f, 113) * 8
        x, y = round(cx + math.cos(a) * rr), round(cy + math.sin(a) * rr)
        cv.set(x, y, fade([HOT, EMBER_L, EMBER, EMBER_M][k % 4], 230 - f * 22))


def muzzle_flash(cv, f):
    cx = cy = 16
    rays, ln = [6, 6, 5, 4][f], [13, 11, 8, 5][f]
    strength = [255, 255, 220, 160][f]
    glow_ellipse(cv, cx, cy, [9, 8, 6, 4][f], [9, 8, 6, 4][f],
                 [fade(HOT, 190), fade(GOLD_L, 140), fade(EMBER_L, 80)],
                 seed=f + 127, noise=0.08)
    star_rays(cv, cx, cy, rays, ln, fade(GOLD_L, strength),
              core=fade(WHITE, strength), seed=f + 131,
              phase=math.radians(15 + f * 11), thick=2 if f < 2 else 1)
    cv.line(cx, cy, cx + ln - 2, cy, fade(WHITE, strength))
    cv.line(cx - ln + 3, cy, cx, cy, fade(HOT, strength))
    r = [3, 2, 2, 1][f]
    cv.poly([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fade(WHITE, strength))
    for k in range([4, 4, 3, 1][f]):
        a = h2(k, f, 137) * 2 * math.pi
        rr = ln + h2(k, f, 139) * 3
        cv.set(round(cx + math.cos(a) * rr), round(cy + math.sin(a) * rr), fade(EMBER_L, strength))


def arrow_projectile(cv, f):
    y = [12, 11, 13, 10][f]
    cv.line(3, y - 1, 20, y - 1, INK)
    cv.line(3, y + 1, 20, y + 1, INK)
    cv.poly([(19, y - 3), (23, y), (19, y + 3)], INK)
    cv.poly([(3, y), (7, y - 4 + (f % 2)), (8, y - 1)], INK)
    cv.poly([(3, y), (7, y + 4 - (f % 2)), (8, y + 1)], INK)
    cv.line(4, y, 20, y, WOOD)
    cv.line(5, y - 1, 18, y - 1, WOOD_L)
    cv.line(5, y + 1, 17, y + 1, WOOD_M)
    cv.rect(6, y - 1, 7, y + 1, GOLD)
    cv.poly([(20, y - 2), (23, y), (20, y + 2)], IRON)
    cv.line(20, y, 23, y, IRON_L)
    cv.set(23, y, WHITE)
    cv.poly([(3, y), (6 + (f % 2), y - 3), (7, y - 1)], GOLD_L if f % 2 else IRON_L)
    cv.poly([(3, y), (6, y + 3 - (f % 2)), (7, y + 1)], IRON)


def charged_projectile(cv, f):
    y = 12
    pulse = [5, 7, 6, 5][f]
    glow_ellipse(cv, 14, y, 11, pulse,
                 [fade(WHITE, 230), fade(CRYSTAL_L, 190), fade(CRYSTAL, 130), fade(CRYSTAL_M, 70)],
                 seed=f + 149, noise=0.1)
    cv.poly([(3, y), (8, y - 3), (19, y - 2), (23, y), (19, y + 2), (8, y + 3)], CRYSTAL_M)
    cv.poly([(5, y), (9, y - 2), (18, y - 1), (22, y), (18, y + 1), (9, y + 2)], CRYSTAL)
    cv.line(5, y, 21, y, WHITE)
    cv.line(9, y - 1, 17, y - 1, SNOW)
    cv.poly([(19, y - 2), (23, y), (19, y + 2)], CRYSTAL_L)
    cv.set(22, y, WHITE)
    for k in range([2, 4, 5, 3][f]):
        a = h2(k, f, 151) * 2 * math.pi
        rr = 9 + h2(k, f, 157) * 3
        cv.set(round(14 + math.cos(a) * rr), round(y + math.sin(a) * pulse * 0.9),
               fade([SNOW, CRYSTAL_L, CRYSTAL][k % 3], 210))


def fireball_projectile(cv, f):
    cy = 12 + [0, -1, 0, 1][f]
    tails = [
        [(10, cy - 3, 3, cy - 5, 5, cy - 1), (10, cy + 2, 2, cy + 5, 5, cy + 1)],
        [(11, cy - 3, 2, cy - 6, 4, cy - 2), (10, cy + 3, 4, cy + 6, 5, cy + 1)],
        [(10, cy - 2, 1, cy - 5, 4, cy), (11, cy + 3, 3, cy + 6, 6, cy + 1)],
        [(11, cy - 3, 4, cy - 4, 3, cy - 1), (10, cy + 2, 2, cy + 5, 4, cy + 1)],
    ]
    for k, (bx, by, tx, ty, ex, ey) in enumerate(tails[f]):
        cv.poly([(bx, by), (tx, ty), (ex, ey)], EMBER_M if k == 0 else EMBER_D)
        cv.poly([(bx, by + (1 if k == 0 else -1)), (ex, ey), (bx + 3, cy)], EMBER if k == 0 else EMBER_M)
        cv.line(bx, cy, ex, ey, fade(GOLD_L, 220))
    flame_blob(cv, 16, cy, 5 + (f % 2), f, f + 163,
               [WHITE, HOT, EMBER_L, EMBER, fade(EMBER_M, 170)], updraft=0.14)
    cv.disc(16, cy, 2, HOT)
    cv.set(17, cy - 1, WHITE)
    for k in range(2 + f % 2):
        x = 6 + int(h2(k, f, 167) * 8)
        y = cy + int(h2(k, f, 169) * 8) - 4
        cv.set(x, y, fade(EMBER_L if k % 2 else GOLD_L, 200))


def ice_projectile(cv, f):
    cx, cy, r = 13.0, 12.0, 7.4
    rot = f * math.pi / 5
    for k in range(6):
        x = 1 + int(h2(k, f, 263) * 5)
        y = cy + int((h2(k, f, 267) - 0.5) * 10)
        c = [FROST, CRYSTAL_L, CRYSTAL, SNOW][k % 4]
        cv.set(x, y, fade(c, 150 + int(h2(k, f, 269) * 90)))
        if k % 2 == 0 and x > 0:
            cv.set(x - 1, y, fade(FROST, 120))
    cv.line(1, round(cy - 4), 4, round(cy - 5), fade(FROST, 110))
    cv.line(2, round(cy + 5), 5, round(cy + 4), fade(CRYSTAL, 120))
    for k in range(4):
        a = rot + math.radians(12 + k * 90)
        ux, uy = math.cos(a), math.sin(a)
        px, py = -uy, ux
        bx, by = cx + ux * (r - 2), cy + uy * (r - 2)
        length = r + 3.0 + h2(k, f, 271) * 0.8
        tx, ty = cx + ux * length, cy + uy * length
        cv.poly([(bx, by), (tx + px * 1.8, ty + py * 1.8), (tx, ty), (tx - px * 1.8, ty - py * 1.8)], CRYSTAL_M)
        cv.line(bx, by, tx, ty, FROST)
        cv.set(round(tx), round(ty), SNOW)
    for y in range(3, 21):
        for x in range(4, 23):
            dx, dy = x - cx, y - cy
            d = math.hypot(dx, dy)
            if d > r + 0.8:
                continue
            if d > r - 0.9:
                cv.set(x, y, CRYSTAL_D)
                continue
            a = math.atan2(dy, dx) + rot * 0.5
            sector = int((a + math.pi) / (2 * math.pi) * 8) % 8
            if d > r - 2.6:
                c = [CRYSTAL, CRYSTAL_M, FROST, CRYSTAL_L, CRYSTAL_M, WATER, CRYSTAL, FROST][sector]
            else:
                c = [CRYSTAL_L, CRYSTAL, FROST, SNOW, CRYSTAL, CRYSTAL_M, CRYSTAL_L, CRYSTAL][sector]
            if dx < -1 and dy < -1 and d < r - 2:
                c = SNOW if dither(x, y, 0.35) else FROST
            if dx > 2 and dy > 1 and d > r - 3:
                c = CRYSTAL_D if dither(x, y, 0.45) else CRYSTAL_M
            cv.set(x, y, c)
    for k in range(8):
        a = rot * 0.5 + (2 * k + 1) * math.pi / 8
        ex = round(cx + math.cos(a) * (r - 1.2))
        ey = round(cy + math.sin(a) * (r - 1.2))
        cv.line(cx, cy, ex, ey, fade(CRYSTAL_M if k % 2 else FROST, 140))
    cv.disc(round(cx - 2), round(cy - 2), 2, SNOW)
    cv.set(round(cx - 3), round(cy - 3), WHITE)


def bolt_projectile(cv, f):
    paths = [
        [(3, 12), (7, 9), (11, 14), (15, 10), (19, 13), (22, 11)],
        [(3, 13), (6, 10), (10, 15), (14, 11), (18, 14), (22, 12)],
        [(3, 11), (8, 14), (12, 9), (16, 13), (20, 10), (22, 12)],
        [(3, 12), (7, 15), (11, 10), (15, 14), (19, 11), (22, 12)],
    ]
    path = paths[f]
    for i in range(len(path) - 1):
        x0, y0 = path[i]
        x1, y1 = path[i + 1]
        thick_line(cv, x0, y0, x1, y1, VIOLET_D, 3)
        thick_line(cv, x0, y0, x1, y1, VIOLET, 2)
        cv.line(x0, y0, x1, y1, VIOLET_L)
        if i % 2 == 0:
            cv.line(x0, y0, x1, y1, WHITE)
    mx, my = path[2]
    cv.poly([(mx, my - 2), (mx + 3, my), (mx, my + 2)], VIOLET_L)
    cv.set(mx + 1, my, WHITE)
    for k in range([2, 3, 2, 3][f]):
        x = 5 + int(h2(k, f, 173) * 14)
        y = path[max(0, min(len(path) - 1, k % len(path)))][1]
        cv.set(x, y + (3 if k % 2 else -3), fade(ROSE_L, 200))


def rock_projectile(cv, f):
    cx, cy = 12.0, 12.0
    ang = f * math.pi / 2
    for k in range(3):
        x = 2 + int(h2(k, f, 179) * 6)
        y = 13 + int(h2(k, f, 181) * 8)
        c = [DIRT_L, DIRT, PEBBLE][k % 3]
        cv.set(x, y, fade(c, 190))
        if k == 0 and x > 0:
            cv.set(x - 1, y, fade(DIRT, 120))
    def spin(points):
        return rotate_points([(cx + x, cy + y) for x, y in points], cx, cy, ang)

    base = [(-2, -6), (2, -6), (5, -4), (6, 0), (5, 4), (2, 6), (-2, 6), (-5, 4), (-6, 0), (-5, -4)]
    pts = spin(base)
    cv.poly([(cx + (x - cx) * 1.16, cy + (y - cy) * 1.16) for x, y in pts], INK)
    cv.poly(pts, ROCK_M)
    cv.poly(spin([(-2, -6), (2, -6), (1, -1), (-3, -1), (-5, -3)]), ROCK_L)
    cv.poly(spin([(1, -1), (5, -4), (6, 0), (3, 2), (0, 1)]), ROCK)
    cv.poly(spin([(0, 1), (3, 2), (2, 6), (-2, 6), (-3, 3)]), ROCK_D)
    for seg in [[(-3, -2), (-1, 0), (-2, 2), (1, 3)], [(1, 3), (3, 1), (4, 2)]]:
        crack = spin(seg)
        for i in range(len(crack) - 1):
            cv.line(crack[i][0], crack[i][1], crack[i + 1][0], crack[i + 1][1], INK)
    edge = spin([(-5, -4), (-2, -6), (2, -6)])
    for i in range(len(edge) - 1):
        cv.line(edge[i][0], edge[i][1], edge[i + 1][0], edge[i + 1][1], STONE_L)


def ballista_projectile(cv, f):
    y = 12 + [0, -1, 1, 0][f]
    b1, b2 = 7 + (f % 2), 14 + ((f + 1) % 2)
    cv.rect(2, y - 3, 20, y + 3, INK)
    cv.poly([(18, y - 4), (23, y), (18, y + 4)], INK)
    cv.rect(3, y - 2, 18, y + 2, WOOD)
    cv.rect(4, y - 1, 17, y + 1, WOOD_L)
    cv.line(5, y + 1, 16, y + 1, WOOD_M)
    cv.rect(b1, y - 2, b1 + 1, y + 2, IRON)
    cv.rect(b2, y - 2, b2 + 1, y + 2, IRON)
    cv.set(b1 + 1, y - 1, IRON_L)
    cv.poly([(18, y - 3), (22, y), (18, y + 3)], IRON)
    cv.poly([(18, y - 2), (21, y), (18, y)], IRON_L)
    cv.set(22, y, WHITE)
    cv.poly([(3, y), (6, y - 4), (7, y - 2)], IRON_L)
    cv.poly([(3, y), (6, y + 4), (7, y + 2)], IRON)


def towerarrow_projectile(cv, f):
    y = 12 + [0, -1, 1, -2][f]
    cv.line(3, y - 1, 20, y - 1, INK)
    cv.line(3, y + 1, 20, y + 1, INK)
    cv.poly([(19, y - 3), (23, y), (19, y + 3)], INK)
    cv.line(4, y, 20, y, WOOD_L)
    cv.line(5, y + 1, 18, y + 1, WOOD_M)
    cv.rect(7, y - 1, 8, y + 1, IRON)
    cv.poly([(19, y - 2), (22, y), (19, y + 2)], GOLD)
    cv.poly([(19, y - 1), (21, y), (19, y + 1)], GOLD_L)
    cv.set(22, y, HOT)
    cv.poly([(3, y), (6 + (f % 2), y - 3), (7, y - 1)], SNOW)
    cv.poly([(3, y), (6, y + 3 - (f % 2)), (7, y + 1)], IRON_L)


def orb_projectile(cv, f):
    cx, cy = 12, 12
    glow_ellipse(cv, cx, cy, 6, 6,
                 [fade(WHITE, 220), fade(VIOLET_L, 180), fade(VIOLET, 120), fade(VIOLET_D, 70)],
                 seed=f + 187, noise=0.12)
    for ring, (rx, ry, aoff, col) in enumerate([
        (10, 4, 0, ROSE_L),
        (9, 5, 60, VIOLET_L),
    ]):
        phase = f * math.pi / 4 + math.radians(aoff)
        for deg in range(0, 360, 12):
            if h2(deg, f + ring * 7, 191) < 0.2:
                continue
            a = math.radians(deg)
            ox = math.cos(a) * rx
            oy = math.sin(a) * ry
            x = round(cx + ox * math.cos(phase) - oy * math.sin(phase))
            y = round(cy + ox * math.sin(phase) + oy * math.cos(phase))
            cv.set(x, y, fade(col, 230))
    cv.disc(cx, cy, 4, VIOLET)
    cv.disc(cx - 1, cy - 1, 3, VIOLET_L)
    cv.disc(cx - 1, cy - 1, 2, ROSE_L)
    cv.set(cx - 1, cy - 1, WHITE)
    for k in range(4):
        a = k * math.pi / 2 + f * math.pi / 4
        cv.set(round(cx + math.cos(a) * 5), round(cy + math.sin(a) * 5), fade(SNOW, 220))


def rain_projectile(cv, f):
    y = 14 + [0, -1, 1, -2][f]
    for k in range([3, 4, 3, 2][f]):
        tx = 3 + k * 2
        ty = 3 + k * 2 + (f % 2)
        cv.line(tx, ty, tx + 2, ty + 2, fade(IRON_L, 140))
        cv.set(tx + 2, ty + 2, fade(SNOW, 180))
    cv.line(3, y - 1, 20, y - 1, INK)
    cv.line(3, y + 1, 20, y + 1, INK)
    cv.poly([(19, y - 3), (23, y), (19, y + 3)], INK)
    cv.line(4, y, 20, y, WOOD)
    cv.line(5, y - 1, 18, y - 1, WOOD_L)
    cv.rect(6, y - 1, 7, y + 1, GOLD)
    cv.poly([(19, y - 2), (22, y), (19, y + 2)], IRON_L)
    cv.line(19, y, 22, y, WHITE)
    cv.poly([(3, y), (6, y - 3), (7, y - 1)], GOLD_L)
    cv.poly([(3, y), (6, y + 3), (7, y + 1)], IRON)


PROJECTILES = [
    arrow_projectile,
    charged_projectile,
    fireball_projectile,
    ice_projectile,
    bolt_projectile,
    rock_projectile,
    ballista_projectile,
    towerarrow_projectile,
    orb_projectile,
    rain_projectile,
]

IMPACTS = [
    impact_cut,
    impact_blunt,
    impact_ice,
    impact_fire,
    impact_arcane,
    impact_heal,
]


def build_sheet():
    sheet = Cv(768, 512)
    for style in range(3):
        for f in range(5):
            cell = Cv(48, 32)
            if style == 2:
                thrust_smear(cell, f)
            else:
                arc_smear(cell, style, f)
            sheet.paste(cell, (style * 5 + f) * 48, 0)
    for kind, draw in enumerate(IMPACTS):
        for f in range(6):
            cell = Cv(32, 32)
            draw(cell, f)
            sheet.paste(cell, f * 32, 32 + kind * 32)
    for f in range(8):
        cell = Cv(48, 48)
        explosion(cell, f)
        sheet.paste(cell, f * 48, 224)
    for f in range(4):
        cell = Cv(32, 32)
        muzzle_flash(cell, f)
        sheet.paste(cell, 384 + f * 32, 224)
    for kind, draw in enumerate(PROJECTILES):
        for f in range(4):
            cell = Cv(24, 24)
            draw(cell, f)
            sheet.paste(cell, f * 24, 272 + kind * 24)
    return sheet


def make_review(sheet):
    w, h = sheet.size
    bg = Image.new("RGBA", (w * 3, h * 3), C("#1a1626"))
    big = sheet.resize((w * 3, h * 3), Image.Resampling.NEAREST)
    bg.alpha_composite(big)
    bg.convert("RGB").save(REVIEW_PATH)


def main():
    sheet = build_sheet()
    sheet.save(SHEET_PATH)
    make_review(sheet.im)
    print("vfx gerado")


if __name__ == "__main__":
    main()
