"""Fundo em camadas do Santuario (assets/backgrounds/sanctuary_0..3.png, 320x240, repetem na horizontal).

0 ceu do crepusculo com lua e estrelas | 1 montanhas e o titã distante | 2 ilhas flutuantes, cascatas e
floresta com bruma | 3 silhuetas proximas (troncos e folhagem escura)
"""
from sanct_common import *

W, H = 320, 240

SKY = [C("#120f2a"), C("#1d1840"), C("#2d2257"), C("#4a2c6b"), C("#74396f"), C("#a8506c"), C("#d77a62"), C("#f2b06a")]


def layer0():
    cv = Cv(W, H, wrap=True)
    for y in range(H):
        t = y / (H - 1)
        f = t * (len(SKY) - 1) * 0.92
        i = int(f)
        for x in range(W):
            c = SKY[i] if not dither(x, y, f - i) else SKY[min(i + 1, len(SKY) - 1)]
            cv.set(x, y, c)
    # estrelas
    for k in range(140):
        x, y = int(h2(k, 1, 200) * W), int(h2(k, 2, 200) ** 1.6 * H * 0.6)
        b = h2(k, 3, 200)
        c = C("#ffffff") if b > 0.85 else C("#cfd4ff") if b > 0.5 else C("#8a86c0")
        cv.set(x, y, c)
        if b > 0.93:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                cv.set(x + dx, y + dy, alpha(C("#cfd4ff"), 120))
    # lua com halo
    mx_, my_ = 236, 52
    for r in range(34, 16, -3):
        cv.disc(mx_, my_, r, alpha(C("#f6d9b0"), 10))
    cv.disc(mx_, my_, 15, C("#fbeccc"))
    cv.disc(mx_ + 4, my_ - 3, 14, C("#fff7e4"))
    for (cx, cy, r) in [(229, 47, 3), (240, 58, 2), (233, 59, 1.5), (243, 46, 1.5)]:
        cv.disc(cx, cy, r, C("#efdcb8"))
    # nuvens finas
    for band, (yy, col, a) in enumerate([(70, C("#7a4d86"), 140), (96, C("#b0607a"), 120), (120, C("#e0886e"), 110)]):
        for x in range(W):
            n = fbm(x, band * 30, 210 + band, 24)
            th = int((n - 0.45) * 22)
            for y in range(max(0, th)):
                cv.set(x, yy - y // 2 + int(math.sin(x / 40 + band) * 3), alpha(col, a))
            if th > 0:
                cv.set(x, yy - th // 2 - 1 + int(math.sin(x / 40 + band) * 3), alpha(mix(col, C("#ffd9b0"), 0.4), a))
    return cv


def ridge(cv, base, amp, scale, seed, col, light, jag=0.0):
    """Cordilheira que repete: topo por fbm + facetas iluminadas a esquerda."""
    for x in range(W):
        n = fbm(x, 0, seed, scale)
        n2 = fbm(x + W, 0, seed, scale)
        t = x / W
        n = n * (1 - t) + fbm(x - W, 0, seed, scale) * t  # costura suave
        top = int(base - n * amp - (h2(x // 3, 0, seed) * jag))
        for y in range(top, H):
            c = col
            if y < top + 2:
                c = light
            elif (x + y) % 7 == 0 and y < top + 10 and fbm(x, y, seed + 5, 6) > 0.55:
                c = mix(col, light, 0.5)
            cv.set(x, y, c)


def layer1():
    cv = Cv(W, H, wrap=True)
    ridge(cv, 168, 70, 60, 300, C("#3a2e62"), C("#6a5a98"), 6)
    # tita distante (silhueta de estatua colossal sentada)
    tx, base = 92, 150
    col, rim = C("#251f45"), C("#7a5c9c")
    cv.rect(tx - 16, base - 44, tx + 16, base, col)                 # tronco
    cv.ellipse(tx, base - 52, 9, 10, col)                           # cabeca
    cv.rect(tx - 12, base - 66, tx + 12, base - 62, col)            # coroa
    for k in range(-12, 13, 6):
        cv.rect(tx + k - 1, base - 72, tx + k + 1, base - 66, col)
    cv.rect(tx - 30, base - 40, tx - 17, base - 34, col)            # bracos
    cv.rect(tx + 17, base - 40, tx + 30, base - 34, col)
    cv.rect(tx - 34, base - 40, tx - 28, base - 6, col)
    cv.rect(tx + 28, base - 40, tx + 34, base - 6, col)
    cv.rect(tx - 40, base - 8, tx + 40, base + 10, col)             # trono
    edge = [(x, y) for y in range(base - 72, base + 10) for x in range(tx - 41, tx + 42)
            if cv.get(x, y) == col and (cv.get(x - 1, y) != col or cv.get(x, y - 1) != col)]
    for (x, y) in edge:
        cv.set(x, y, rim)
    cv.set(tx - 3, base - 53, C("#ffd27a")); cv.set(tx + 3, base - 53, C("#ffd27a"))   # olhos acesos
    ridge(cv, 196, 46, 40, 310, C("#2a2550"), C("#544a86"), 3)
    # pinaculos de templo
    for px_ in (210, 236, 262):
        h = 30 + int(h2(px_, 0, 320) * 20)
        cv.rect(px_ - 3, 180 - h, px_ + 3, 182, C("#2a2550"))
        cv.poly([(px_ - 5, 180 - h), (px_ + 5, 180 - h), (px_, 180 - h - 9)], C("#2a2550"))
        cv.set(px_, 178 - h, C("#ffcf70"))
    return cv


def island(cv, cx, top, w, col, light, under, seed):
    for x in range(cx - w, cx + w + 1):
        d = abs(x - cx) / w
        depth = int((1 - d * d) * (w * 0.9)) + int(h2(x, 0, seed) * 3)
        for y in range(top, top + depth):
            c = col if y > top + 1 else light
            if y > top + depth * 0.5:
                c = under
            cv.set(x, y + int(d * 2), c)
    # raizes penduradas
    for k in range(6):
        x = cx - w + int(h2(k, 1, seed) * w * 2)
        d = abs(x - cx) / w
        y0 = top + int((1 - d * d) * (w * 0.9))
        for y in range(y0, y0 + 4 + int(h2(k, 2, seed) * 8)):
            cv.set(x, y, under)


def layer2():
    cv = Cv(W, H, wrap=True)
    # bruma
    for y in range(140, H):
        for x in range(W):
            t = (y - 140) / 100
            if dither(x, y, t * 0.6):
                cv.set(x, y, alpha(C("#5b4a86"), 90))
    island(cv, 60, 70, 26, C("#3a3a6a"), C("#6e6aa6"), C("#2e2c56"), 400)
    island(cv, 250, 96, 18, C("#3a3a6a"), C("#6e6aa6"), C("#2e2c56"), 401)
    island(cv, 168, 54, 12, C("#3a3a6a"), C("#6e6aa6"), C("#2e2c56"), 402)
    # cascatas das ilhas
    for (x, y0) in [(52, 86), (64, 88), (252, 108)]:
        for y in range(y0, 200):
            a = max(0, 170 - (y - y0) * 1)
            cv.set(x, y, alpha(C("#9fc8ff"), a))
            cv.set(x + 1, y, alpha(C("#cfe4ff"), a // 2))
    # ruinas no alto da ilha grande
    for k, x in enumerate((48, 56, 70)):
        h = 10 + k * 4
        cv.rect(x, 70 - h, x + 2, 70, C("#4a4a7e"))
        cv.set(x + 1, 70 - h, C("#8a86c0"))
    # floresta media com topo arredondado
    for x in range(W):
        n = fbm(x, 0, 410, 14)
        top = int(176 - n * 34)
        for y in range(top, H):
            c = C("#26244a")
            if y < top + 2:
                c = C("#3e3c70")
            elif dither(x, y, 0.15) and y < top + 6:
                c = C("#322f5e")
            cv.set(x, y, c)
    # vagalumes distantes
    for k in range(30):
        x, y = int(h2(k, 1, 420) * W), int(150 + h2(k, 2, 420) * 80)
        cv.set(x, y, C("#d8ff9a"))
    return cv


def layer3():
    cv = Cv(W, H, wrap=True)
    # troncos e folhagem escura na base, com contorno levemente iluminado
    trunk, leaf, rim = C("#17142a"), C("#1b1a33"), C("#3b3466")
    for (x, w) in [(30, 7), (250, 6)]:
        for y in range(40, H):
            sway = int(math.sin(y / 30 + x) * 2)
            cv.rect(x - w // 2 + sway, y, x + w // 2 + sway, y, trunk)
            cv.set(x - w // 2 + sway - 1, y, rim)
        # copa
        for k in range(16):
            cx = x - 30 + h2(k, 1, 500 + x) * 60
            cy = 18 + h2(k, 2, 500 + x) * 34
            r = 5 + h2(k, 3, 500 + x) * 8
            cv.disc(cx, cy, r, leaf)
        for k in range(12):
            cx = x - 28 + h2(k, 4, 500 + x) * 56
            cy = 14 + h2(k, 5, 500 + x) * 22
            cv.set(cx, cy, rim); cv.set(cx + 1, cy, rim)
    for x in range(W):
        n = fbm(x, 3, 510, 10)
        top = int(214 - n * 26)
        for y in range(top, H):
            cv.set(x, y, leaf if y > top else rim)
    # cipos pendurados no alto
    for k in range(9):
        x = int(h2(k, 1, 520) * W)
        ln = 20 + int(h2(k, 2, 520) * 50)
        for y in range(0, ln):
            cv.set(x + int(math.sin(y / 9 + k) * 2), y, trunk)
        cv.disc(x + int(math.sin(ln / 9 + k) * 2), ln, 2, leaf)
    return cv


def gen(dirpath):
    import os
    for i, f in enumerate((layer0, layer1, layer2, layer3)):
        f().save(os.path.join(dirpath, "sanctuary_%d.png" % i))
