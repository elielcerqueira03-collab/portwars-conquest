"""Sprites do Santuario: decoracao (64x64), monstros da selva (80x56), engenhocas e luz.

decor_sanctuary.png: 8 por linha, ordem em DECOR (ancoradas pelo pe no centro de baixo; as penduradas,
  marcadas com *, pelo topo)
creatures.png: linhas boar, beetle, salamander, brute, wyrm; quadros idle0 idle1 walk0 walk1 atk0 atk1
gadgets.png: portal 6 quadros 32x48 (y 0); respiro do geiser 4 quadros 32x16 (y 48); jato 3 quadros 16x48
  (x 128, y 48); alavanca 2 estados 16x24 (y 96)
light.png: brilho radial 64x64 (mistura aditiva)
"""
from sanct_common import *

DECOR = ["tree", "fern", "flowers", "tallgrass", "crystal", "mushroom", "rocks", "roots*", "vines*", "chains*",
         "torch0", "torch1", "torch2", "torch3", "lantern0", "lantern1", "banner0", "banner1", "banner2", "banner3",
         "statue", "pillar", "shrine", "bones"]
CREATURES = ["boar", "beetle", "salamander", "brute", "wyrm"]


# ------------------------------------------------------------------ decoracao
def d_tree(cv):
    # tronco retorcido com raizes e copa em camadas
    for y in range(30, 64):
        w = 3 + (2 if y > 56 else 0) + (y - 30) // 16
        sx = int(math.sin(y / 9) * 1.5)
        for x in range(32 - w + sx, 32 + w + sx + 1):
            c = BARK if x > 32 + sx - w + 1 else BARK_L
            if x >= 32 + sx + w - 1:
                c = BARK_D
            if h2(x, y, 1) > 0.85:
                c = BARK_D
            cv.set(x, y, c)
    for k, (dx, ln) in enumerate([(-1, 9), (1, 8), (-1, 5)]):
        for i in range(ln):
            cv.set(32 + dx * (4 + i), 62 - (i // 3) + (k == 2) * 1, BARK if i < ln - 1 else BARK_D)
    blobs = [(32, 22, 15), (20, 28, 10), (44, 27, 11), (26, 14, 9), (39, 13, 9), (32, 8, 7)]
    for (cx, cy, r) in blobs:
        cv.disc(cx, cy, r, LEAF_D)
    for (cx, cy, r) in blobs:
        cv.disc(cx - 1, cy - 2, r - 2, LEAF_M)
    for (cx, cy, r) in blobs:
        cv.disc(cx - 2, cy - 4, r - 5, LEAF)
    for k in range(40):
        x, y = 14 + h2(k, 1, 7) * 36, 2 + h2(k, 2, 7) * 26
        if cv.get(int(x), int(y))[3] and h2(k, 3, 7) > 0.4:
            cv.set(x, y, LEAF_L)
    for k in range(6):   # frutos luminosos
        x, y = 16 + h2(k, 4, 7) * 32, 14 + h2(k, 5, 7) * 20
        if cv.get(int(x), int(y))[3]:
            cv.set(x, y, EMBER_L)
    cv.outline(INK)


def d_fern(cv):
    for k in range(7):
        a = math.pi * (0.15 + 0.7 * k / 6)
        ln = 10 + (3 - abs(k - 3)) * 3
        for i in range(ln):
            t = i / ln
            x = 32 + math.cos(a) * i * (1.1 if k < 3 else 1.1) * (-1 if k < 3 else 1) * (1 if k != 3 else 0)
            x = 32 + math.cos(a) * i * 1.2
            y = 63 - math.sin(a) * i + t * t * 6
            cv.set(x, y, LEAF if i < ln - 2 else LEAF_L)
            if i % 2 == 0 and i > 2:
                cv.set(x, y + 1, LEAF_M)
    cv.outline(alpha(INK, 200))


def d_flowers(cv):
    cols = [C("#ff8fb1"), C("#ffe27a"), C("#b3e7ff"), C("#d6b4ff")]
    for k in range(6):
        x = 22 + int(h2(k, 1, 9) * 20)
        h = 3 + int(h2(k, 2, 9) * 6)
        for y in range(64 - h, 64):
            cv.set(x, y, GRASS_M)
        c = cols[k % 4]
        cv.set(x, 63 - h, c); cv.set(x - 1, 64 - h, c); cv.set(x + 1, 64 - h, c); cv.set(x, 65 - h - 2, c)
        cv.set(x, 64 - h, C("#fff6c0"))
    for x in range(20, 44):
        if h2(x, 0, 10) > 0.4:
            cv.set(x, 63, GRASS)


def d_tallgrass(cv):
    for k in range(14):
        x = 20 + int(h2(k, 1, 11) * 24)
        h = 5 + int(h2(k, 2, 11) * 9)
        lean = (h2(k, 3, 11) - 0.5) * 6
        for i in range(h):
            cv.set(x + lean * i / h, 63 - i, GRASS_L if i > h - 3 else GRASS if i > h // 2 else GRASS_M)


def d_crystal(cv):
    shards = [(32, 18, 5), (25, 10, 3), (39, 12, 4), (20, 6, 2), (44, 6, 2)]
    for (x, h, w) in shards:
        top = 63 - h * 2
        lean = (x - 32) * 0.25
        pts = [(x - w, 63), (x + w, 63), (x + w * 0.6 + lean, top + 4), (x + lean, top), (x - w * 0.6 + lean, top + 4)]
        cv.poly(pts, CRYSTAL_M)
        cv.poly([(x - w + 1, 63), (x, 63), (x + lean - 0.5, top + 1), (x - w * 0.6 + lean, top + 4)], CRYSTAL)
        cv.line(x + lean * 0.3 - 1, 61, x + lean - 1, top + 3, CRYSTAL_L)
    cv.outline(CRYSTAL_D)
    cv.rect(18, 63, 46, 63, ROCK_D)


def d_mushroom(cv):
    for (x, h, r, col) in [(28, 10, 7, TEAL), (38, 6, 5, VIOLET), (22, 4, 3, TEAL)]:
        cv.rect(x - 1, 63 - h, x + 1, 63, C("#d9d2c0"))
        cv.ellipse(x, 63 - h, r, r * 0.55, col)
        cv.ellipse(x - 1, 63 - h - 1, r - 2, r * 0.3, mix(col, C("#ffffff"), 0.45))
        for k in range(3):
            cv.set(x - r + 2 + k * r * 0.6, 63 - h + 1, C("#fffbe0"))
    cv.outline(INK)


def d_rocks(cv):
    for (x, y, rx, ry) in [(28, 60, 7, 4), (37, 61, 5, 3), (22, 62, 3, 2)]:
        cv.ellipse(x, y, rx, ry, ROCK_M)
        cv.ellipse(x - 1, y - 1, rx - 2, ry - 1.5, ROCK)
        cv.set(x - rx + 2, y - 1, ROCK_L)
    for x in range(24, 34):
        if h2(x, 1, 12) > 0.5:
            cv.set(x, 57 + int(h2(x, 2, 12) * 2), MOSS)
    cv.outline(INK)


def d_roots(cv):
    for k in range(7):
        x = 22 + h2(k, 1, 13) * 20
        ln = 10 + h2(k, 2, 13) * 28
        for i in range(int(ln)):
            xx = x + math.sin(i / 6 + k) * 2
            cv.set(xx, i, BARK if i < ln - 3 else BARK_L)
            if i < ln * 0.4:
                cv.set(xx + 1, i, BARK_D)
            if h2(k, i, 14) > 0.9:
                cv.set(xx - 1, i, BARK_D)


def d_vines(cv):
    for k in range(4):
        x = 24 + k * 5 + h2(k, 1, 15) * 3
        ln = 16 + h2(k, 2, 15) * 30
        for i in range(int(ln)):
            xx = x + math.sin(i / 5 + k * 2) * 1.5
            cv.set(xx, i, LEAF_M)
            if i % 4 == 2:
                cv.set(xx + 1, i, LEAF); cv.set(xx + 2, i - 1, LEAF_L)
            if i % 4 == 0 and i > 3:
                cv.set(xx - 1, i, LEAF)
        if k % 2 == 0:
            cv.set(x, ln, C("#ff9ac0")); cv.set(x + 1, ln, C("#ff9ac0"))


def d_chains(cv):
    for k, x in enumerate((28, 36)):
        ln = 18 + k * 10
        for i in range(ln):
            c = IRON if (i // 2) % 2 else IRON_L
            cv.set(x + ((i // 2) % 2), i, c)
        cv.rect(x - 2, ln, x + 2, ln + 2, IRON)
        cv.set(x, ln + 3, IRON_L)


def d_torch(cv, f):
    cv.rect(30, 46, 33, 63, WOOD_M)
    cv.rect(30, 46, 30, 63, WOOD_L)
    cv.rect(28, 44, 35, 47, IRON)
    cv.rect(28, 44, 35, 44, IRON_L)
    flick = [0, 1, -1, 1][f]
    cv.ellipse(32 + flick * 0.5, 39, 4, 6, EMBER_M)
    cv.ellipse(32 + flick, 40, 3, 4, EMBER)
    cv.ellipse(32 + flick, 41, 1.5, 2.5, EMBER_L)
    cv.set(32 + flick * 2, 31 - f % 2, EMBER)
    cv.outline(alpha(INK, 220))


def d_lantern(cv, f):
    # poste com lanterna de pedra (luz azulada)
    cv.rect(31, 34, 33, 63, STONE_M)
    cv.rect(31, 34, 31, 63, STONE_L)
    cv.rect(27, 60, 37, 63, STONE_D)
    cv.rect(26, 22, 38, 24, STONE_D)
    cv.rect(27, 25, 37, 33, STONE_M)
    cv.rect(29, 26, 35, 32, CRYSTAL if f == 0 else CRYSTAL_L)
    cv.rect(30, 27, 34, 31, CRYSTAL_L)
    cv.poly([(25, 22), (39, 22), (32, 15)], STONE)
    cv.set(32, 14, GOLD)
    cv.outline(INK)


def d_banner(cv, f):
    cv.rect(31, 6, 32, 63, WOOD_M)
    cv.rect(24, 6, 40, 7, GOLD)
    for y in range(8, 36):
        wave = math.sin(y / 5 + f * 1.6) * 1.5
        for x in range(25, 39):
            c = C("#5b3a8c") if 26 < x < 38 else C("#3c2660")
            if 30 <= x <= 33 and 14 <= y <= 22:
                c = GOLD
            cv.set(x + wave * (y - 8) / 28, y, c)
    for x in range(25, 39, 2):
        cv.set(x + math.sin(36 / 5 + f * 1.6) * 1.5, 36, C("#3c2660"))
    cv.outline(INK)


def d_statue(cv):
    # guardiao de pedra ajoelhado com espada
    st, sl, sd = STONE, STONE_L, STONE_D
    cv.rect(18, 56, 46, 63, sd); cv.rect(18, 56, 46, 57, sl)
    cv.rect(24, 30, 40, 55, st)
    cv.rect(24, 30, 26, 55, sl)
    cv.ellipse(32, 24, 6, 7, st); cv.ellipse(31, 22, 3, 3, sl)
    cv.rect(26, 16, 38, 18, sd)
    cv.rect(41, 6, 43, 50, IRON_L); cv.rect(38, 42, 46, 44, GOLD); cv.rect(41, 6, 41, 50, C("#ffffff"))
    cv.rect(36, 36, 44, 40, st)
    for k in range(12):
        x, y = 20 + h2(k, 1, 16) * 24, 30 + h2(k, 2, 16) * 26
        cv.set(x, y, MOSS)
    cv.set(30, 24, CRYSTAL); cv.set(34, 24, CRYSTAL)
    cv.outline(INK)


def d_pillar(cv):
    cv.rect(24, 58, 40, 63, STONE_D); cv.rect(24, 58, 40, 58, STONE_L)
    cv.rect(27, 20, 37, 57, STONE)
    for x in (29, 32, 35):
        cv.rect(x, 22, x, 56, STONE_M)
    cv.rect(27, 20, 27, 57, STONE_L)
    # topo quebrado
    for x in range(26, 39):
        cut = 20 - int(h2(x, 0, 17) * 4) - (6 if x < 31 else 0)
        for y in range(cut, 21):
            cv.set(x, y, STONE)
    for k in range(10):
        cv.set(27 + h2(k, 1, 18) * 10, 24 + h2(k, 2, 18) * 30, MOSS)
    cv.outline(INK)


def d_shrine(cv):
    cv.rect(20, 54, 44, 63, STONE_D); cv.rect(20, 54, 44, 55, STONE_L)
    cv.rect(24, 36, 40, 53, STONE)
    cv.rect(24, 36, 40, 37, STONE_L)
    cv.ellipse(32, 44, 4, 5, CRYSTAL_M); cv.ellipse(32, 43, 2, 3, CRYSTAL_L)
    cv.poly([(20, 36), (44, 36), (32, 26)], STONE_M)
    cv.line(20, 36, 32, 26, STONE_L)
    for x in range(22, 43, 4):
        cv.set(x, 60, GOLD)
    cv.outline(INK)


def d_bones(cv):
    cv.ellipse(30, 60, 4, 3, C("#e8e0cc")); cv.set(29, 60, INK); cv.set(31, 60, INK)
    cv.rect(34, 62, 44, 62, C("#d8d0bc")); cv.rect(22, 62, 27, 63, C("#d8d0bc"))
    cv.set(44, 61, C("#e8e0cc")); cv.set(34, 61, C("#e8e0cc"))
    cv.outline(alpha(INK, 200))


def decor_sheet(path):
    sheet = Cv(64 * 8, 64 * 3)
    for i, name in enumerate(DECOR):
        cv = Cv(64, 64)
        n = name.rstrip("*")
        if n.startswith("torch"):
            d_torch(cv, int(n[-1]))
        elif n.startswith("lantern"):
            d_lantern(cv, int(n[-1]))
        elif n.startswith("banner"):
            d_banner(cv, int(n[-1]))
        else:
            globals()["d_" + n](cv)
        sheet.paste(cv, (i % 8) * 64, (i // 8) * 64)
    sheet.save(path)


# ------------------------------------------------------------------ monstros
def boar(cv, f):
    # javali de espinhos: corpo baixo, crina de espinhos cristalinos
    bob = [0, 1, 0, 1, 0, 0][f]
    step = [0, 0, 1, -1, 0, 0][f]
    lunge = [0, 0, 0, 0, -1, 3][f]
    bx, by = 40 + lunge, 50 + bob
    for (lx, ph) in ((-6, 1), (-2, -1), (5, 1), (9, -1)):
        o = step * ph
        cv.rect(bx + lx + o, by, bx + lx + o + 1, by + 5, BARK_D)
    cv.ellipse(bx, by - 2, 11, 6, C("#7a4a3a"))
    cv.ellipse(bx - 1, by - 4, 9, 3, C("#9c6448"))
    cv.ellipse(bx + 10, by - 1, 5, 4, C("#7a4a3a"))       # cabeca
    cv.rect(bx + 13, by, bx + 15, by + 1, C("#d9a080"))     # focinho
    cv.set(bx + 15, by - 3, C("#f0e6d0")); cv.set(bx + 16, by - 4, C("#f0e6d0"))  # presa
    cv.set(bx + 11, by - 3, C("#ffde6a"))                   # olho
    for k in range(6):
        x = bx - 8 + k * 3
        h = 3 + (k % 2) * 2 + (2 if f == 4 else 0)
        cv.line(x, by - 7, x - 1, by - 7 - h, CRYSTAL)
        cv.set(x - 1, by - 7 - h, CRYSTAL_L)
    cv.set(bx - 11, by - 3, BARK_D)
    cv.outline(INK)


def beetle(cv, f):
    bob = [0, 1, 0, 0, 0, 0][f]
    step = [0, 0, 1, -1, 0, 0][f]
    lunge = [0, 0, 0, 0, -2, 3][f]
    bx, by = 40 + lunge, 52 + bob
    for k in range(3):
        x = bx - 5 + k * 5 + (step if k % 2 else -step)
        cv.line(x, by - 2, x - 2, by + 3, INK2)
    cv.ellipse(bx, by - 5, 9, 6, C("#3b2f6e"))
    cv.ellipse(bx - 1, by - 7, 7, 3, C("#5a4aa8"))
    cv.line(bx, by - 11, bx, by, INK2)
    # cristal nas costas
    cv.poly([(bx - 4, by - 9), (bx, by - 19 - (2 if f >= 4 else 0)), (bx + 3, by - 9)], CRYSTAL_M)
    cv.line(bx - 1, by - 10, bx, by - 17, CRYSTAL_L)
    cv.ellipse(bx + 9, by - 4, 3, 3, C("#2c2350"))
    cv.line(bx + 11, by - 6, bx + 15 + (2 if f == 5 else 0), by - 9, C("#c8b8ff"))   # chifre
    cv.set(bx + 10, by - 5, C("#9affe0"))
    cv.outline(INK)


def salamander(cv, f):
    bob = [0, 1, 0, 1, 0, 0][f]
    step = [0, 0, 1, -1, 0, 0][f]
    bx, by = 38, 51 + bob
    head = [0, 0, 0, 0, -2, 4][f]
    # cauda em brasa
    for i in range(16):
        x = bx - 10 - i
        y = by - 3 - math.sin(i / 4 + f * 0.8) * 2 - i * 0.15
        cv.disc(x, y, max(0.6, 3 - i * 0.18), EMBER_M if i < 10 else EMBER)
    for (lx, ph) in ((-6, 1), (6, -1)):
        o = step * ph
        cv.line(bx + lx + o, by - 1, bx + lx + o - 2, by + 4, C("#7a2a22"))
        cv.line(bx + lx + o + 2, by - 1, bx + lx + o + 2, by + 4, C("#7a2a22"))
    cv.ellipse(bx, by - 3, 12, 5, EMBER_D)
    cv.ellipse(bx - 1, by - 5, 10, 2.5, EMBER_M)
    for k in range(5):   # placas brilhantes
        cv.set(bx - 8 + k * 4, by - 7, EMBER_L)
        cv.set(bx - 8 + k * 4, by - 6, EMBER)
    hx = bx + 13 + head
    cv.ellipse(hx, by - 4, 6, 4, EMBER_D)
    cv.ellipse(hx, by - 5, 4, 2, EMBER_M)
    cv.set(hx + 2, by - 6, C("#fff7b0"))
    if f == 5:
        for k in range(6):
            cv.disc(hx + 8 + k * 2, by - 4 + math.sin(k) * 1.5, 2.4 - k * 0.3, EMBER if k % 2 else EMBER_L)
    cv.outline(INK)


def brute(cv, f):
    # brutamonte de musgo: golem corcunda de pedra, bracos longos, costas cobertas de musgo e cogumelos
    bob = [0, 1, 0, 1, 0, 0][f]
    step = [0, 0, 2, -2, 0, 0][f]
    raise_ = [0, 0, 0, 0, -9, 4][f]
    bx, by = 38, 55
    # pernas curtas
    cv.rect(bx - 8 + step, by - 8, bx - 3 + step, by, ROCK_M); cv.rect(bx - 9 + step, by - 1, bx - 2 + step, by, ROCK_D)
    cv.rect(bx + 3 - step, by - 8, bx + 8 - step, by, ROCK_M); cv.rect(bx + 2 - step, by - 1, bx + 9 - step, by, ROCK_D)
    # tronco corcunda
    cv.ellipse(bx - 1, by - 18 + bob, 13, 11, ROCK_M)
    cv.ellipse(bx - 2, by - 21 + bob, 11, 8, ROCK)
    cv.ellipse(bx - 4, by - 24 + bob, 6, 3, ROCK_L)
    # musgo pendendo nas costas
    for x in range(bx - 14, bx + 9):
        top = by - 30 + bob + int(((x - (bx - 3)) ** 2) / 22)
        d = 3 + int(fbm(x, 0, 30, 3) * 4)
        for y in range(top, top + d):
            if cv.get(x, y)[3]:
                cv.set(x, y, MOSS_L if y == top else MOSS)
        if h2(x, 1, 31) > 0.7:
            for k in range(2 + int(h2(x, 2, 31) * 4)):
                cv.set(x, top + d + k, LEAF_M)
    # cabeca baixa a frente, olhos de esporo
    hx, hy = bx + 11, by - 17 + bob
    cv.ellipse(hx, hy, 5, 4, ROCK_M)
    cv.ellipse(hx, hy - 1, 4, 2, ROCK)
    cv.set(hx + 2, hy - 1, SPORE); cv.set(hx + 4, hy - 1, SPORE)
    cv.rect(hx + 1, hy + 2, hx + 4, hy + 2, ROCK_D)
    # braco da frente (punho de rocha) e braco de tras
    ax, ay = bx + 8, by - 18 + bob + raise_
    cv.line(bx + 4, by - 22 + bob, ax + 4, ay + 6, ROCK_M)
    cv.line(bx + 5, by - 22 + bob, ax + 5, ay + 6, ROCK_M)
    cv.ellipse(ax + 6, ay + 9 + (5 if f == 5 else 0), 5, 4, ROCK)
    cv.set(ax + 4, ay + 7 + (5 if f == 5 else 0), ROCK_L)
    cv.line(bx - 8, by - 18 + bob, bx - 11, by - 6, ROCK_D)
    cv.ellipse(bx - 11, by - 5, 3, 3, ROCK_M)
    # cogumelos e flor nas costas
    cv.ellipse(bx - 9, by - 30 + bob, 3, 2, TEAL); cv.set(bx - 9, by - 31 + bob, C("#c8fff0")); cv.rect(bx - 9, by - 29 + bob, bx - 9, by - 28 + bob, C("#d9d2c0"))
    cv.ellipse(bx - 2, by - 31 + bob, 2, 1.5, VIOLET); cv.set(bx - 2, by - 30 + bob, C("#d9d2c0"))
    cv.set(bx + 3, by - 28 + bob, C("#ff9ac0"))
    cv.outline(INK)


def wyrm(cv, f):
    # serpe abissal: serpente aquatica com barbatanas e marcas bioluminescentes
    bob = [0, 1, 0, 1, 0, 0][f]
    rise = [0, 0, 0, 0, -6, 2][f]
    body = C("#1f4f6e"); bodyl = C("#3a86a8"); belly = C("#a8d8c0"); glow = C("#7affe6")
    pts = []
    for i in range(30):
        t = i / 29
        x = 8 + t * 52
        y = 50 - math.sin(t * math.pi * 1.1 + f * 0.5) * 6 * (1 - t) - t * t * 18 + rise * t * t + bob * (1 - t)
        r = 3 + t * 7 - t * t * 2
        pts.append((x, y, r))
    for (x, y, r) in pts:
        cv.disc(x, y, r, body)
    for (x, y, r) in pts:
        cv.disc(x - 0.5, y - r * 0.4, r * 0.55, bodyl)
    for (x, y, r) in pts[4:]:
        cv.set(x, y + r - 1, belly)
    for k, (x, y, r) in enumerate(pts[3::4]):
        cv.set(x, y - r + 1, glow)
        cv.line(x, y - r, x - 2, y - r - 3, C("#2a6a8a"))   # barbatanas
    hx, hy, hr = pts[-1]
    hx += 4; hy -= 1
    cv.ellipse(hx, hy, 8, 6, body)
    cv.ellipse(hx - 1, hy - 2, 6, 3, bodyl)
    jaw = 3 if f == 5 else 0
    cv.ellipse(hx + 6, hy + 2 + jaw, 6, 2, body)
    cv.rect(hx + 3, hy + 1, hx + 10, hy + 1 + jaw, C("#2a0e1e")) if jaw else None
    for k in range(3):
        cv.set(hx + 4 + k * 2, hy + 1, C("#f0f0e0"))
    cv.set(hx + 2, hy - 2, C("#ffe96a")); cv.set(hx + 3, hy - 2, C("#ff9a3a"))
    for k in range(3):   # chifres
        cv.line(hx - 4 + k * 2, hy - 5, hx - 7 + k * 2, hy - 10 - k, C("#c8e8f0"))
    cv.outline(INK)


def creature_sheet(path):
    CW, CH = 80, 56
    sheet = Cv(CW * 6, CH * len(CREATURES))
    for r, name in enumerate(CREATURES):
        for f in range(6):
            cv = Cv(CW, CH)
            globals()[name](cv, f)
            sheet.paste(cv, f * CW, r * CH)
    sheet.save(path)


# ------------------------------------------------------------------ engenhocas e luz
def portal(cv, f):
    cx, cy = 16, 26
    for y in range(48):
        for x in range(32):
            dx, dy = (x - cx) / 10.0, (y - cy) / 19.0
            d = math.sqrt(dx * dx + dy * dy)
            if d > 1.0:
                continue
            a = math.atan2(dy, dx)
            sw = math.sin(a * 3 + d * 9 - f * math.pi / 3)
            if d > 0.86:
                c = C("#f0d8ff")
            elif sw > 0.45:
                c = C("#c79bff")
            elif sw > -0.2:
                c = C("#7a4ad8")
            else:
                c = C("#3a1f7a")
            if d < 0.3:
                c = mix(c, C("#ffffff"), 0.6 - d)
            cv.set(x, y, alpha(c, 235))
    # moldura de pedra
    for y in range(4, 48):
        for x in (3, 4, 27, 28):
            if abs((x - cx) / 13.0) ** 2 + ((y - cy) / 22.0) ** 2 >= 0.75:
                cv.set(x, y, STONE_M if x in (3, 28) else STONE)
    cv.rect(2, 45, 29, 47, STONE_D); cv.rect(2, 45, 29, 45, STONE_L)
    for k in range(4):
        a = f * 0.5 + k * math.pi / 2
        cv.set(cx + math.cos(a) * 12, cy + math.sin(a) * 21, C("#ffffff"))


def vent(cv, f):
    cv.rect(6, 10, 25, 15, ROCK_M); cv.rect(6, 10, 25, 10, ROCK_L)
    cv.rect(10, 8, 21, 10, ROCK_D)
    cv.rect(11, 9, 20, 9, C("#1a1428"))
    for k in range(3):
        a = f * 1.3 + k * 2.1
        x = 15 + math.sin(a) * 4
        y = 7 - ((f + k) % 4) * 1.6
        cv.disc(x, y, 1.2, alpha(WATER_L, 200))
    cv.set(8, 11, MOSS); cv.set(23, 11, MOSS); cv.set(9, 11, MOSS_L)


def jet(cv, f):
    for y in range(48):
        w = 3 + math.sin(y / 3 + f * 2) * 1.5 + (48 - y) / 24
        for x in range(16):
            dx = abs(x - 8)
            if dx <= w:
                c = WATER_L if dx < w * 0.4 else WATER
                cv.set(x, y, alpha(c, 200 - int(y * 2.5) if f < 2 else 120))


def lever(cv, on):
    cv.rect(5, 18, 11, 23, IRON); cv.rect(5, 18, 11, 18, IRON_L)
    if not on:
        cv.line(8, 19, 3, 6, WOOD_M); cv.disc(3, 5, 2, C("#d84040"))
    else:
        cv.line(8, 19, 13, 6, WOOD_M); cv.disc(13, 5, 2, C("#40d870"))
    cv.outline(INK)


def gadget_sheet(path):
    sheet = Cv(224, 120)
    for f in range(6):
        cv = Cv(32, 48); portal(cv, f); sheet.paste(cv, f * 32, 0)
    for f in range(4):
        cv = Cv(32, 16); vent(cv, f); sheet.paste(cv, f * 32, 48)
    for f in range(3):
        cv = Cv(16, 48); jet(cv, f); sheet.paste(cv, 128 + f * 16, 48)
    for s in range(2):
        cv = Cv(16, 24); lever(cv, s); sheet.paste(cv, s * 16, 96)
    sheet.save(path)


def light(path):
    cv = Cv(64, 64)
    for y in range(64):
        for x in range(64):
            d = math.sqrt((x - 31.5) ** 2 + (y - 31.5) ** 2) / 32.0
            if d < 1:
                a = (1 - d) ** 2
                cv.px[x, y] = (255, 255, 255, int(a * 255))
    cv.save(path)
