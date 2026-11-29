#!/usr/bin/env python3
"""Gera todos os assets originais do PortWars: Conquest (pixel art, fonte, sons e musica).

Nada e baixado: personagens, tiles, fundos, icones, fonte bitmap, efeitos sonoros e
trilhas chiptune sao desenhados/sintetizados por este script (autoria propria, CC0).
Requer Python 3 + Pillow.  Uso: python tools/gen_assets.py

Os layouts das folhas de sprites sao fixos e espelhados em src/rendering/gfx.h.
"""
import json
import math
import os
import random
import struct
import sys
import wave

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
A = os.path.join(ROOT, "assets")

# ------------------------------------------------------------------ paleta
OUTLINE = (24, 16, 32, 255)
SKIN = (240, 190, 150, 255)
SKIN_D = (196, 132, 100, 255)
STEEL = (178, 190, 204, 255)
STEEL_D = (110, 122, 140, 255)
STEEL_L = (230, 238, 246, 255)
WOOD = (150, 98, 56, 255)
WOOD_D = (98, 60, 36, 255)
WOOD_L = (196, 140, 84, 255)
LEATHER = (124, 78, 48, 255)
CLOTH = (96, 120, 70, 255)
WHITE = (244, 244, 236, 255)
GOLD = (250, 200, 60, 255)
GOLD_D = (180, 120, 30, 255)
CYAN = (110, 230, 255, 255)
BOOT = (70, 48, 40, 255)
EYE = (30, 24, 40, 255)

TEAMS = [  # principal, claro, escuro
    ((60, 112, 220, 255), (120, 170, 255, 255), (32, 60, 140, 255)),
    ((212, 60, 60, 255), (255, 130, 110, 255), (128, 28, 36, 255)),
    ((60, 170, 76, 255), (130, 226, 120, 255), (30, 90, 42, 255)),
    ((228, 182, 44, 255), (255, 226, 120, 255), (138, 98, 20, 255)),
]
NEUTRAL = ((200, 200, 200, 255), (240, 240, 240, 255), (120, 120, 120, 255))


def img(w, h):
    return Image.new("RGBA", (w, h), (0, 0, 0, 0))


class Pix:
    """Desenho em pixels com coordenadas inteiras."""

    def __init__(self, w, h):
        self.im = img(w, h)
        self.px = self.im.load()
        self.w, self.h = w, h

    def put(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h and c is not None:
            self.px[x, y] = c

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.put(x, y, c)

    def line(self, x0, y0, x1, y1, c, thick=1):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / max(1, n)
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            self.put(x, y, c)
            if thick > 1:
                self.put(x + 1, y, c)
                self.put(x, y + 1, c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + 0.3:
                    self.put(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / max(rx, 0.5)) ** 2 + ((y - cy) / max(ry, 0.5)) ** 2 <= 1.05:
                    self.put(x, y, c)

    def tri(self, pts, c):
        xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            for x in range(int(min(xs)), int(max(xs)) + 1):
                if inside_tri((x + 0.5, y + 0.5), pts):
                    self.put(x, y, c)


def inside_tri(p, t):
    def s(a, b, c):
        return (a[0] - c[0]) * (b[1] - c[1]) - (b[0] - c[0]) * (a[1] - c[1])
    d1, d2, d3 = s(p, t[0], t[1]), s(p, t[1], t[2]), s(p, t[2], t[0])
    neg = d1 < 0 or d2 < 0 or d3 < 0
    pos = d1 > 0 or d2 > 0 or d3 > 0
    return not (neg and pos)


def outline(im, color=OUTLINE):
    """Contorno escuro de 1 px em volta das areas opacas (visual de pixel art)."""
    w, h = im.size
    src = im.load()
    out = im.copy()
    o = out.load()
    for y in range(h):
        for x in range(w):
            if src[x, y][3] > 0:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and src[nx, ny][3] > 0:
                    o[x, y] = color
                    break
    return out


def shade(c, k):
    return (max(0, min(255, int(c[0] * k))), max(0, min(255, int(c[1] * k))), max(0, min(255, int(c[2] * k))), c[3])


def rot(im, deg):
    return im.rotate(deg, resample=Image.NEAREST, expand=False)


# ------------------------------------------------------------------ herois
HERO_FRAMES = ["idle0", "idle1", "run0", "run1", "run2", "run3", "jump", "fall", "atk0", "atk1", "atk2",
               "cast0", "cast1", "block", "hurt", "dead0", "dead1", "roll"]


def pose(frame):
    p = {"bob": 0, "lean": 0, "legs": (0, 0), "lift": (0, 0), "arm": 30, "back": 40, "crouch": 0, "eyes": "o"}
    if frame == "idle1":
        p["bob"] = 1
    elif frame.startswith("run"):
        i = int(frame[3])
        p["bob"] = [0, 1, 0, 1][i]
        p["legs"] = [(-2, 2), (0, 0), (2, -2), (0, 0)][i]
        p["lift"] = [(0, 1), (1, 0), (1, 0), (0, 1)][i]
        p["arm"] = [10, 30, 50, 30][i]
        p["lean"] = 1
    elif frame == "jump":
        p["legs"] = (-1, 2); p["lift"] = (2, 1); p["arm"] = -40; p["back"] = -20
    elif frame == "fall":
        p["legs"] = (1, -1); p["arm"] = -70; p["back"] = -60
    elif frame == "atk0":
        p["arm"] = -120; p["lean"] = -1
    elif frame == "atk1":
        p["arm"] = -15; p["lean"] = 2; p["legs"] = (-2, 2)
    elif frame == "atk2":
        p["arm"] = 60; p["lean"] = 2; p["legs"] = (-2, 3); p["bob"] = 1
    elif frame == "cast0":
        p["arm"] = -60; p["back"] = -60
    elif frame == "cast1":
        p["arm"] = -10; p["back"] = -20; p["lean"] = 1
    elif frame == "block":
        p["crouch"] = 1; p["arm"] = 20; p["lean"] = -1
    elif frame == "hurt":
        p["lean"] = -2; p["eyes"] = "x"; p["arm"] = 70; p["back"] = 80
    return p


def draw_body(P, cls, team, p, flash=False):
    main, light, dark = team
    bob, lean, cr = p["bob"], p["lean"], p["crouch"]
    by = bob + cr
    hx = 12 + lean
    # pernas
    la, lb = p["legs"]
    ua, ub = p["lift"]
    pants = {0: STEEL_D, 1: LEATHER, 2: dark, 3: WOOD_D}[cls]
    if cls != 2:
        P.rect(10 + la, 18 + cr - ua, 11 + la, 21 - ua, pants); P.rect(10 + la, 22 - ua, 12 + la, 23 - ua, BOOT)
        P.rect(13 + lb, 18 + cr - ub, 14 + lb, 21 - ub, shade(pants, 0.85)); P.rect(13 + lb, 22 - ub, 15 + lb, 23 - ub, BOOT)
    # braco de tras
    sx, sy = hx - 3, 12 + by
    ang = math.radians(p["back"])
    P.line(sx, sy, sx + math.cos(ang) * 4, sy + math.sin(ang) * 4, shade(SKIN, 0.85), 2)
    # tronco
    if cls == 0:
        P.rect(hx - 3, 11 + by, hx + 3, 17 + by, STEEL)
        P.rect(hx - 1, 12 + by, hx + 2, 17 + by, main)          # tabardo
        P.rect(hx - 3, 16 + by, hx + 3, 17 + by, LEATHER)       # cinto
        P.put(hx, 16 + by, GOLD)
    elif cls == 1:
        P.rect(hx - 3, 11 + by, hx + 2, 17 + by, CLOTH)
        P.rect(hx - 3, 11 + by, hx - 2, 17 + by, main)
        P.line(hx - 3, 11 + by, hx + 2, 17 + by, LEATHER)       # alca da aljava
        P.rect(hx - 6, 10 + by, hx - 4, 16 + by, LEATHER)       # aljava
        for k in range(3):
            P.put(hx - 6 + k, 9 + by, WHITE)
    elif cls == 2:
        P.tri([(hx - 3, 11 + by), (hx + 3, 11 + by), (hx + 6, 23)], main)
        P.tri([(hx - 3, 11 + by), (hx + 3, 11 + by), (hx - 6, 23)], main)
        P.rect(hx - 3, 11 + by, hx + 3, 23, main)
        P.rect(hx - 5, 21, hx + 5, 23, dark)
        P.rect(hx - 3, 16 + by, hx + 3, 16 + by, GOLD)
    else:
        P.rect(hx - 3, 11 + by, hx + 3, 17 + by, (210, 120, 50, 255))   # macacao
        P.rect(hx - 2, 12 + by, hx + 2, 15 + by, (230, 150, 70, 255))
        P.rect(hx - 3, 16 + by, hx + 3, 17 + by, LEATHER)
        P.put(hx - 2, 16 + by, STEEL); P.put(hx + 1, 16 + by, GOLD)
        P.rect(hx - 6, 11 + by, hx - 4, 16 + by, WOOD_D)                 # mochila
    # cabeca (grande, estilo caricato)
    cy = 7 + by
    P.disc(hx, cy, 4.2, SKIN)
    P.rect(hx - 1, cy + 3, hx + 3, cy + 4, SKIN_D)
    if p["eyes"] == "x":
        P.put(hx + 2, cy - 1, EYE); P.put(hx + 3, cy, EYE); P.put(hx + 3, cy - 1, EYE); P.put(hx + 2, cy, EYE)
    else:
        P.put(hx + 2, cy, EYE); P.put(hx + 2, cy - 1, EYE)
    P.put(hx + 4, cy + 1, SKIN_D)  # nariz
    if cls == 0:
        P.rect(hx - 4, cy - 5, hx + 3, cy - 1, STEEL)
        P.rect(hx - 4, cy - 1, hx - 2, cy + 3, STEEL_D)
        P.rect(hx - 4, cy - 5, hx + 3, cy - 5, STEEL_L)
        P.rect(hx - 1, cy - 8, hx + 1, cy - 6, main); P.put(hx - 2, cy - 7, light); P.put(hx - 3, cy - 6, main)  # pluma
    elif cls == 1:
        P.disc(hx - 1, cy - 1, 4.4, main)
        P.disc(hx + 1, cy + 1, 3.2, SKIN)
        P.put(hx + 2, cy, EYE); P.put(hx + 2, cy - 1, EYE)
        P.tri([(hx - 5, cy - 1), (hx - 9, cy + 3), (hx - 4, cy + 3)], dark)
    elif cls == 2:
        P.tri([(hx - 6, cy - 2), (hx + 6, cy - 2), (hx - 2, cy - 12)], main)
        P.rect(hx - 6, cy - 2, hx + 6, cy - 2, dark)
        P.put(hx - 1, cy - 7, GOLD); P.put(hx, cy - 5, GOLD)
        P.tri([(hx - 1, cy + 2), (hx + 4, cy + 2), (hx + 1, cy + 7)], WHITE)  # barba
    else:
        P.rect(hx - 4, cy - 5, hx + 3, cy - 3, main)
        P.rect(hx, cy - 3, hx + 5, cy - 3, dark)  # aba do bone
        P.rect(hx - 3, cy - 2, hx + 3, cy - 2, LEATHER)
        P.rect(hx + 1, cy - 2, hx + 3, cy - 1, GOLD)  # oculos
        P.put(hx + 2, cy - 2, CYAN)
    return hx, by


def weapon(P, cls, team, p, hx, by, frame):
    main, light, dark = team
    sx, sy = hx + 3, 12 + by
    ang = math.radians(p["arm"])
    ex, ey = sx + math.cos(ang) * 4, sy + math.sin(ang) * 4
    P.line(sx, sy, ex, ey, SKIN, 2)
    if cls == 0:
        L = 9
        tx, ty = ex + math.cos(ang - 1.3) * L, ey + math.sin(ang - 1.3) * L
        if frame.startswith("atk"):
            tx, ty = ex + math.cos(ang) * L, ey + math.sin(ang) * L
        P.line(ex, ey, tx, ty, STEEL_L, 2)
        P.line(ex - 1, ey + 1, ex + 1, ey - 1, GOLD_D)
        # escudo
        if frame == "block":
            P.ellipse(hx + 6, 14 + by, 3, 5, main); P.ellipse(hx + 6, 14 + by, 1.5, 3, light); P.put(hx + 6, 14 + by, GOLD)
        else:
            P.ellipse(hx - 4, 14 + by, 3, 4, main); P.ellipse(hx - 4, 14 + by, 1.2, 2.5, light)
        if frame == "atk1":
            for k in range(5):
                a = math.radians(-100 + k * 30)
                P.put(sx + math.cos(a) * 11, sy + math.sin(a) * 11, (255, 255, 255, 160))
    elif cls == 1:
        bx = ex + 1
        drawn = frame in ("atk0", "atk1", "cast0")
        for t in range(-6, 7):
            yy = ey + t
            xx = bx + (2.5 - abs(t) * 0.35 if not drawn else 3.5 - abs(t) * 0.5)
            P.put(xx, yy, WOOD)
        P.line(bx, ey - 6, bx - (2 if drawn else 0), ey, WHITE)
        P.line(bx - (2 if drawn else 0), ey, bx, ey + 6, WHITE)
        if drawn:
            P.line(bx - 3, ey, bx + 7, ey, WOOD_L)
            P.put(bx + 8, ey, STEEL_L)
    elif cls == 2:
        top = ey - 9
        P.line(ex, ey + 6, ex, top, WOOD, 1)
        glow = frame in ("cast0", "cast1", "atk1")
        P.disc(ex, top - 1, 2.4 if glow else 1.6, CYAN if glow else light)
        if glow:
            for k in range(6):
                a = k * math.pi / 3 + (0.5 if frame == "cast1" else 0)
                P.put(ex + math.cos(a) * 4.5, top - 1 + math.sin(a) * 4.5, (220, 250, 255, 200))
    else:
        L = 7
        a2 = ang - (1.2 if not frame.startswith("atk") else 0)
        tx, ty = ex + math.cos(a2) * L, ey + math.sin(a2) * L
        P.line(ex, ey, tx, ty, WOOD_L, 1)
        px_, py_ = -math.sin(a2), math.cos(a2)
        for k in range(-3, 4):
            P.line(tx + px_ * k, ty + py_ * k, tx + math.cos(a2) * 2 + px_ * k, ty + math.sin(a2) * 2 + py_ * k, STEEL_D if abs(k) > 1 else STEEL)


def hero_frame(cls, team, frame):
    P = Pix(24, 24)
    base = frame
    if frame in ("dead0", "dead1", "roll"):
        base = "hurt" if frame != "roll" else "jump"
    p = pose(base)
    hx, by = draw_body(P, cls, team, p)
    weapon(P, cls, team, p, hx, by, base)
    im = outline(P.im)
    if frame.startswith("dead"):
        im = rot(im, 90).transform((24, 24), Image.AFFINE, (1, 0, 0, 0, 1, -5), resample=Image.NEAREST)
        if frame == "dead1":
            r, g, b, a = im.split()
            a = a.point(lambda v: int(v * 0.55))
            im = Image.merge("RGBA", (r, g, b, a))
    elif frame == "roll":
        im = rot(im, -90).transform((24, 24), Image.AFFINE, (1, 0, 0, 0, 1, -3), resample=Image.NEAREST)
    return im


def gen_heroes():
    sheet = img(24 * len(HERO_FRAMES), 24 * 16)
    for t in range(4):
        for c in range(4):
            for i, f in enumerate(HERO_FRAMES):
                sheet.paste(hero_frame(c, TEAMS[t], f), (i * 24, (t * 4 + c) * 24))
    sheet.save(os.path.join(A, "sprites", "heroes.png"))


# ------------------------------------------------------------------ tropas
UNIT_FRAMES = ["idle0", "idle1", "walk0", "walk1", "walk2", "walk3", "atk0", "atk1", "atk2", "hurt", "dead"]


def unit_frame(ut, team, frame):
    main, light, dark = team
    P = Pix(32, 24)
    bob = 1 if frame in ("idle1", "walk1", "walk3") else 0
    step = {"walk0": (-2, 2), "walk2": (2, -2)}.get(frame, (0, 0))
    swing = {"atk0": -110, "atk1": -10, "atk2": 50}.get(frame, 20)
    cx = 16
    if ut == 5:  # maquina de cerco (catapulta sobre rodas)
        P.rect(6, 15, 26, 18, WOOD)
        P.rect(6, 15, 26, 15, WOOD_L)
        for wx in (9, 23):
            P.disc(wx, 20, 3, WOOD_D); P.disc(wx, 20, 1, STEEL)
        arm = {"atk0": 30, "atk1": -40, "atk2": -80}.get(frame, 20)
        a = math.radians(180 + arm)
        P.line(16, 14, 16 + math.cos(a) * 11, 14 + math.sin(a) * 11, WOOD_L, 2)
        bx, byy = 16 + math.cos(a) * 11, 14 + math.sin(a) * 11
        P.disc(bx, byy - 1, 2, STEEL_D)
        P.rect(14, 10, 18, 14, WOOD_D)
        P.rect(4, 12, 6, 16, main); P.rect(4, 12, 6, 12, light)  # estandarte
        im = outline(P.im)
    elif ut == 3:  # cavaleiro montado
        hy = bob
        P.ellipse(16, 15 + hy, 8, 3.5, (210, 200, 190, 255))  # cavalo
        P.rect(22, 9 + hy, 25, 14 + hy, (210, 200, 190, 255)); P.rect(24, 8 + hy, 27, 11 + hy, (210, 200, 190, 255))
        P.put(26, 9 + hy, EYE)
        P.rect(19, 9 + hy, 21, 11 + hy, (90, 70, 60, 255))  # crina
        for k, lx in enumerate((10, 13, 19, 22)):
            off = step[k % 2]
            P.rect(lx + off // 2, 18 + hy, lx + 1 + off // 2, 23, (170, 160, 150, 255))
        P.rect(12, 12 + hy, 20, 15 + hy, main)  # manta
        P.rect(14, 5 + hy, 18, 11 + hy, STEEL)
        P.disc(16, 3 + hy, 2.6, STEEL); P.rect(15, 2 + hy, 18, 2 + hy, STEEL_D)
        P.rect(14, 0 + hy, 16, 0 + hy, main)
        a = math.radians(swing)
        P.line(18, 7 + hy, 18 + math.cos(a) * 10, 7 + hy + math.sin(a) * 10, STEEL_L, 1)
        im = outline(P.im)
    else:
        hy = bob
        la, lb = step
        P.rect(14 + la // 2, 17, 15 + la // 2, 22, LEATHER); P.rect(17 + lb // 2, 17, 18 + lb // 2, 22, shade(LEATHER, 0.8))
        P.rect(14 + la // 2, 23, 16 + la // 2, 23, BOOT); P.rect(17 + lb // 2, 23, 19 + lb // 2, 23, BOOT)
        body = {0: STEEL, 1: CLOTH, 2: STEEL_D, 4: WHITE}[ut]
        P.rect(13, 11 + hy, 19, 17 + hy, body)
        P.rect(15, 12 + hy, 17, 17 + hy, main)
        P.disc(16, 7 + hy, 3.4, SKIN)
        P.put(18, 7 + hy, EYE)
        if ut in (0, 2):
            P.rect(13, 3 + hy, 19, 6 + hy, STEEL); P.rect(13, 3 + hy, 19, 3 + hy, STEEL_L)
        elif ut == 1:
            P.disc(15, 6 + hy, 3.6, dark); P.disc(17, 8 + hy, 2.4, SKIN); P.put(18, 7 + hy, EYE)
        else:
            P.rect(13, 3 + hy, 19, 4 + hy, light); P.put(16, 2 + hy, light)
        a = math.radians(swing)
        sx, sy = 19, 12 + hy
        if ut == 0:
            P.line(sx, sy, sx + math.cos(a) * 7, sy + math.sin(a) * 7, STEEL_L)
            P.ellipse(12, 14 + hy, 2, 3, main)
        elif ut == 1:
            for t in range(-5, 6):
                P.put(21 + 2.5 - abs(t) * 0.4, 12 + hy + t, WOOD)
            P.line(21, 7 + hy, 21, 17 + hy, WHITE)
            if frame in ("atk0", "atk1"):
                P.line(18, 12 + hy, 26, 12 + hy, WOOD_L)
        elif ut == 2:
            sp = 0 if not frame.startswith("atk") else {"atk0": -3, "atk1": 3, "atk2": 6}[frame]
            P.line(9 + sp, 12 + hy, 28 + sp, 12 + hy, WOOD)
            P.tri([(28 + sp, 10 + hy), (28 + sp, 14 + hy), (31 + sp, 12 + hy)], STEEL_L)
        else:
            P.line(20, 4 + hy, 20, 20, WOOD)
            P.disc(20, 4 + hy, 1.8, (120, 230, 120, 255))
            P.put(15, 14 + hy, (60, 170, 76, 255)); P.put(16, 13 + hy, (60, 170, 76, 255)); P.put(17, 14 + hy, (60, 170, 76, 255))
        im = outline(P.im)
    if frame == "hurt":
        im = rot(im, 12)
    if frame == "dead":
        im = rot(im, 90).transform((32, 24), Image.AFFINE, (1, 0, 0, 0, 1, -6), resample=Image.NEAREST)
    return im


def gen_units():
    sheet = img(32 * len(UNIT_FRAMES), 24 * 24)
    for t in range(4):
        for u in range(6):
            for i, f in enumerate(UNIT_FRAMES):
                sheet.paste(unit_frame(u, TEAMS[t], f), (i * 32, (t * 6 + u) * 24))
    sheet.save(os.path.join(A, "sprites", "units.png"))


# ------------------------------------------------------------------ estruturas (48x64, pes no centro inferior)
def struct_image(st, team):
    main, light, dark = team
    P = Pix(48, 64)
    B = 63
    if st in (0, 11):  # portao / portao reforcado
        iron = st == 11
        P.rect(17, B - 47, 30, B, WOOD_D if not iron else STEEL_D)
        for x in range(18, 30, 3):
            P.rect(x, B - 46, x + 1, B, WOOD if not iron else STEEL)
        for y in (B - 40, B - 24, B - 8):
            P.rect(17, y, 30, y + 1, STEEL_D if not iron else (70, 76, 90, 255))
        P.rect(19, B - 47, 28, B - 41, main); P.tri([(19, B - 41), (28, B - 41), (23.5, B - 37)], main)
        P.put(23, B - 44, GOLD)
    elif st == 1:  # nucleo: cristal
        P.rect(14, B - 6, 33, B, (120, 120, 130, 255)); P.rect(16, B - 9, 31, B - 6, (150, 150, 160, 255))
        P.tri([(23.5, B - 31), (16, B - 18), (23.5, B - 9)], main)
        P.tri([(23.5, B - 31), (31, B - 18), (23.5, B - 9)], light)
        P.line(23.5, B - 29, 23.5, B - 11, (255, 255, 255, 200))
    elif st in (2, 3):  # torre do castelo / torre temporaria
        if st == 2:
            P.rect(17, B - 15, 30, B, (150, 150, 160, 255))
            for x in (17, 21, 25, 29):
                P.rect(x, B - 18, x + 1, B - 15, (150, 150, 160, 255))
            P.tri([(15, B - 18), (32, B - 18), (23.5, B - 24)], main)
            P.rect(22, B - 11, 25, B - 6, (40, 30, 40, 255))
        else:
            P.line(18, B, 23, B - 9, WOOD); P.line(29, B, 24, B - 9, WOOD); P.line(23.5, B, 23.5, B - 9, WOOD_D)
            P.rect(19, B - 14, 28, B - 10, WOOD_L); P.line(17, B - 13, 31, B - 13, STEEL); P.rect(22, B - 17, 25, B - 14, main)
    elif st == 4:  # barricada
        for x in (16, 21, 26, 31):
            P.tri([(x - 2, B), (x + 2, B), (x, B - 15)], WOOD)
            P.put(x, B - 14, STEEL_L)
        P.rect(15, B - 7, 32, B - 6, WOOD_D)
        P.rect(22, B - 12, 25, B - 9, main)
    elif st in (5, 6):  # torre de arqueiros / magica
        stone = st == 6
        col = (140, 140, 160, 255) if stone else WOOD
        P.rect(18, B - 33, 29, B, col)
        for y in range(B - 30, B, 5):
            P.rect(18, y, 29, y, shade(col, 0.75))
        P.rect(16, B - 37, 31, B - 33, shade(col, 1.15))
        P.tri([(14, B - 37), (33, B - 37), (23.5, B - 46 if stone else B - 44)], main)
        P.rect(22, B - 31, 25, B - 27, (40, 30, 40, 255))
        if stone:
            P.disc(23.5, B - 49, 2.5, CYAN)
        else:
            P.line(23.5, B - 44, 23.5, B - 50, WOOD_D); P.rect(24, B - 50, 28, B - 48, main)
    elif st == 7:  # catapulta
        P.rect(10, B - 8, 37, B - 5, WOOD)
        for wx in (14, 33):
            P.disc(wx, B - 3, 3, WOOD_D); P.put(wx, B - 3, STEEL)
        P.rect(21, B - 16, 26, B - 8, WOOD_D)
        P.line(23, B - 14, 38, B - 22, WOOD_L, 2)
        P.disc(38, B - 23, 2.5, LEATHER)
        P.rect(11, B - 12, 14, B - 8, main)
    elif st == 8:  # balista
        P.line(14, B, 23, B - 9, WOOD); P.line(33, B, 24, B - 9, WOOD)
        P.rect(13, B - 13, 36, B - 11, WOOD_L)
        P.line(20, B - 18, 20, B - 6, WOOD_D); P.line(20, B - 18, 30, B - 12, STEEL); P.line(20, B - 6, 30, B - 12, STEEL)
        P.tri([(36, B - 14), (36, B - 10), (39, B - 12)], STEEL_L)
        P.rect(22, B - 9, 25, B - 6, main)
    elif st == 9:  # posto de cura: fonte com folha
        P.rect(14, B - 6, 33, B, (150, 150, 165, 255)); P.rect(16, B - 7, 31, B - 6, (110, 190, 240, 255))
        P.rect(22, B - 18, 25, B - 6, (150, 150, 165, 255))
        P.disc(23.5, B - 21, 4, (110, 210, 110, 255)); P.line(23.5, B - 25, 23.5, B - 17, (40, 120, 50, 255))
        P.rect(14, B - 9, 15, B - 6, main); P.rect(32, B - 9, 33, B - 6, main)
    elif st == 10:  # quartel
        P.rect(8, B - 20, 39, B, WOOD)
        for y in range(B - 18, B, 4):
            P.rect(8, y, 39, y, WOOD_D)
        P.tri([(5, B - 20), (42, B - 20), (23.5, B - 31)], main)
        P.tri([(9, B - 21), (38, B - 21), (23.5, B - 28)], light)
        P.rect(20, B - 11, 27, B, (50, 34, 30, 255))
        P.line(36, B - 31, 36, B - 40, WOOD_D); P.rect(37, B - 40, 42, B - 36, main)
    return outline(P.im)


def damage(im, seed):
    rnd = random.Random(seed)
    out = im.copy()
    px = out.load()
    w, h = out.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a:
                px[x, y] = (int(r * 0.7), int(g * 0.65), int(b * 0.65), a)
    P = Pix(w, h); P.im = out; P.px = px
    for _ in range(6):
        x, y = rnd.randint(14, 33), rnd.randint(20, 60)
        for k in range(4):
            if px[min(w - 1, x), min(h - 1, y)][3]:
                px[min(w - 1, x), min(h - 1, y)] = OUTLINE
            x += rnd.choice((-1, 0, 1)); y += 1
    return out


def scaffold(im):
    out = img(*im.size)
    r, g, b, a = im.split()
    a = a.point(lambda v: int(v * 0.45))
    ghost = Image.merge("RGBA", (r, g, b, a))
    out.alpha_composite(ghost)
    P = Pix(*im.size); P.im = out; P.px = out.load()
    bbox = im.getbbox() or (14, 30, 34, 63)
    x0, y0, x1, y1 = bbox
    for x in range(x0, x1, 6):
        P.line(x, y1 - 1, x, y0, WOOD_L)
    for y in range(y1 - 1, y0, -8):
        P.line(x0, y, x1 - 1, y, WOOD)
        P.line(x0, y, min(x1 - 1, x0 + 8), y - 8, WOOD_D)
    return out


def gen_structures():
    sheet = img(48 * 12, 64 * 12)
    for t in range(4):
        for st in range(12):
            base = struct_image(st, TEAMS[t])
            sheet.paste(base, (st * 48, (t * 3 + 0) * 64))
            sheet.paste(scaffold(base), (st * 48, (t * 3 + 1) * 64))
            sheet.paste(damage(base, st * 7 + t), (st * 48, (t * 3 + 2) * 64))
    sheet.save(os.path.join(A, "sprites", "structures.png"))


# ------------------------------------------------------------------ tiles e fundos
THEMES = {
    "valley": {"grass": (92, 180, 72), "dirt": (150, 100, 62), "rock": (96, 92, 104), "stone": (160, 160, 172),
               "sky": [(120, 180, 255), (200, 230, 255)], "far": (150, 170, 210), "mid": (90, 150, 110), "near": (60, 120, 70)},
    "forest": {"grass": (60, 140, 70), "dirt": (110, 76, 52), "rock": (80, 78, 90), "stone": (130, 136, 140),
               "sky": [(40, 70, 110), (120, 160, 150)], "far": (50, 80, 90), "mid": (36, 70, 56), "near": (24, 50, 36)},
    "ruins": {"grass": (170, 160, 90), "dirt": (170, 130, 90), "rock": (120, 100, 100), "stone": (190, 176, 150),
              "sky": [(250, 150, 90), (255, 220, 160)], "far": (190, 120, 120), "mid": (150, 100, 90), "near": (110, 76, 70)},
}
TILE_COLS = ["dirt_top", "dirt", "stone_top", "stone", "platform", "bridge", "rock_top", "rock", "wood_top", "wood"]


def rgba(c, a=255):
    return (c[0], c[1], c[2], a)


def noise_fill(P, x0, y0, base, rnd, amount=0.12):
    for y in range(16):
        for x in range(16):
            k = 1 + rnd.uniform(-amount, amount)
            P.put(x0 + x, y0 + y, rgba(shade(rgba(base), k)))


def gen_tiles():
    sheet = img(16 * len(TILE_COLS), 16 * len(THEMES))
    P = Pix(*sheet.size); P.im = sheet; P.px = sheet.load()
    for row, (name, th) in enumerate(THEMES.items()):
        rnd = random.Random(row * 31 + 7)
        y0 = row * 16
        for col, kind in enumerate(TILE_COLS):
            x0 = col * 16
            if kind.startswith("dirt"):
                noise_fill(P, x0, y0, th["dirt"], rnd)
                for _ in range(5):
                    P.put(x0 + rnd.randint(1, 14), y0 + rnd.randint(4, 14), rgba(shade(rgba(th["rock"]), 1.1)))
                if kind == "dirt_top":
                    for x in range(16):
                        hgt = 4 + (1 if (x * 7) % 5 == 0 else 0)
                        for y in range(hgt):
                            P.put(x0 + x, y0 + y, rgba(shade(rgba(th["grass"]), 1.15 if y == 0 else 1 - y * 0.05)))
                        if x % 3 == 0:
                            P.put(x0 + x, y0 + hgt, rgba(shade(rgba(th["grass"]), 0.8)))
            elif kind.startswith("stone"):
                noise_fill(P, x0, y0, th["stone"], rnd, 0.06)
                mort = rgba(shade(rgba(th["stone"]), 0.6))
                for y in (0, 8):
                    P.rect(x0, y0 + y, x0 + 15, y0 + y, mort)
                for x in (0, 8):
                    P.rect(x0 + x, y0, x0 + x, y0 + 7, mort)
                for x in (4, 12):
                    P.rect(x0 + x, y0 + 8, x0 + x, y0 + 15, mort)
                if kind == "stone_top":
                    P.rect(x0, y0, x0 + 15, y0 + 1, rgba(shade(rgba(th["stone"]), 1.25)))
            elif kind.startswith("rock"):
                noise_fill(P, x0, y0, th["rock"], rnd, 0.15)
                for _ in range(3):
                    cx, cy = rnd.randint(2, 13), rnd.randint(2, 13)
                    P.disc(x0 + cx, y0 + cy, 1.5, rgba(shade(rgba(th["rock"]), 0.75)))
                if kind == "rock_top":
                    P.rect(x0, y0, x0 + 15, y0 + 1, rgba(shade(rgba(th["rock"]), 1.3)))
            elif kind.startswith("wood"):
                noise_fill(P, x0, y0, (150, 98, 56), rnd, 0.06)
                for y in (3, 7, 11, 15):
                    P.rect(x0, y0 + y, x0 + 15, y0 + y, WOOD_D)
                if kind == "wood_top":
                    P.rect(x0, y0, x0 + 15, y0 + 1, WOOD_L)
            elif kind == "platform":
                P.rect(x0, y0, x0 + 15, y0 + 4, WOOD)
                P.rect(x0, y0, x0 + 15, y0, WOOD_L)
                P.rect(x0, y0 + 4, x0 + 15, y0 + 4, WOOD_D)
                for x in (2, 13):
                    P.line(x0 + x, y0 + 5, x0 + x + (3 if x == 2 else -3), y0 + 10, WOOD_D)
                P.put(x0 + 4, y0 + 2, STEEL_D); P.put(x0 + 11, y0 + 2, STEEL_D)
            elif kind == "bridge":
                for x in range(0, 16, 4):
                    P.rect(x0 + x, y0, x0 + x + 2, y0 + 3, WOOD_L if x % 8 == 0 else WOOD)
                P.rect(x0, y0 + 3, x0 + 15, y0 + 3, WOOD_D)
                P.line(x0, y0 + 6, x0 + 15, y0 + 6, (190, 170, 120, 255))
                for x in (0, 15):
                    P.line(x0 + x, y0 + 3, x0 + x, y0 + 7, (190, 170, 120, 255))
    sheet.save(os.path.join(A, "tilesets", "tiles.png"))


def periodic(x, period, seeds, amps):
    v = 0
    for s, a in zip(seeds, amps):
        v += a * math.sin(2 * math.pi * x * s / period + s * 1.7)
    return v


def gen_backgrounds():
    W, H = 320, 240
    for name, th in THEMES.items():
        sky = img(W, H)
        px = sky.load()
        top, bot = th["sky"]
        for y in range(H):
            t = y / (H - 1)
            c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3))
            for x in range(W):
                # leve pontilhado para dar textura retro
                d = 6 if (x + y) % 4 == 0 and (y % 8) < 4 else 0
                px[x, y] = (min(255, c[0] + d), min(255, c[1] + d), min(255, c[2] + d), 255)
        rnd = random.Random(len(name))
        P = Pix(W, H); P.im = sky; P.px = px
        if name == "forest":
            for _ in range(40):
                P.put(rnd.randint(0, W - 1), rnd.randint(0, 90), (255, 255, 230, 255))
            P.disc(250, 40, 10, (240, 240, 210, 255))
        else:
            P.disc(250 if name == "valley" else 80, 50 if name == "valley" else 120, 14 if name == "valley" else 22,
                   (255, 250, 210, 255) if name == "valley" else (255, 200, 120, 255))
            for k in range(5):
                cx, cy = rnd.randint(0, W), rnd.randint(20, 90)
                for j in range(5):
                    P.ellipse((cx + j * 9) % W, cy + (j % 2) * 3, 10, 5, (255, 255, 255, 190))
        sky.save(os.path.join(A, "backgrounds", f"{name}_0.png"))
        layers = [("far", 110, 40, (3, 5, 7), (18, 10, 5)), ("mid", 150, 30, (2, 6, 11), (14, 8, 4)), ("near", 185, 22, (4, 9, 13), (10, 6, 3))]
        for li, (key, base, amp, seeds, amps) in enumerate(layers, start=1):
            L = img(W, H)
            lp = L.load()
            col = th[key]
            for x in range(W):
                top_y = base + periodic(x, W, seeds, amps)
                if name == "ruins" and key == "mid" and (x // 18) % 5 == 0:
                    top_y -= 26  # colunas em ruinas
                if name == "forest" and key != "far":
                    top_y -= abs(periodic(x, W, (17, 23), (8, 6)))
                for y in range(max(0, int(top_y)), H):
                    k = 1 - (y - top_y) / 400
                    lp[x, y] = (int(col[0] * k), int(col[1] * k), int(col[2] * k), 255)
            if key == "near" and name != "ruins":
                LP = Pix(W, H); LP.im = L; LP.px = lp
                for i in range(12):
                    tx = (i * 29 + 7) % W
                    ty = int(base + periodic(tx, W, seeds, amps)) - 2
                    tcol = shade(rgba(col), 0.8)
                    if name == "forest":
                        LP.tri([(tx - 6, ty), (tx + 6, ty), (tx, ty - 26)], tcol)
                    else:
                        LP.disc(tx, ty - 8, 7, tcol)
                        LP.rect(tx - 1, ty - 2, tx + 1, ty + 2, shade(tcol, 0.7))
            L.save(os.path.join(A, "backgrounds", f"{name}_{li}.png"))


# ------------------------------------------------------------------ decoracao, bandeiras, projeteis, efeitos, icones
DECOR = ["tree", "pine", "bush", "rock", "banner0", "banner1", "banner2", "banner3", "torch0", "torch1", "torch2", "torch3",
         "mushroom", "column", "arch", "statue", "grass", "fence", "crate", "sign"]


def decor_image(name):
    P = Pix(48, 48)
    B = 47
    if name == "tree":
        P.rect(22, B - 14, 25, B, WOOD_D)
        for cx, cy, r in ((24, B - 22, 9), (17, B - 17, 6), (31, B - 17, 6), (24, B - 29, 6)):
            P.disc(cx, cy, r, (70, 150, 70, 255))
        for cx, cy in ((20, B - 25), (28, B - 22), (24, B - 31)):
            P.disc(cx, cy, 2, (120, 200, 100, 255))
    elif name == "pine":
        P.rect(23, B - 8, 25, B, WOOD_D)
        for k in range(4):
            P.tri([(24 - 11 + k * 2, B - 6 - k * 9), (24 + 11 - k * 2, B - 6 - k * 9), (24, B - 18 - k * 9)], (40, 110, 70, 255))
    elif name == "bush":
        for cx, r in ((18, 6), (26, 7), (32, 5)):
            P.disc(cx, B - r, r, (80, 160, 70, 255))
        P.put(22, B - 9, (230, 80, 90, 255)); P.put(29, B - 6, (230, 80, 90, 255))
    elif name == "rock":
        P.ellipse(24, B - 5, 9, 6, (130, 126, 140, 255)); P.ellipse(21, B - 7, 4, 3, (170, 168, 180, 255))
    elif name.startswith("banner"):
        f = int(name[-1])
        P.rect(23, B - 30, 24, B, WOOD_D)
        for y in range(10):
            wv = int(round(math.sin((y + f * 2) * 0.8) * 1.5))
            P.rect(25 + wv, B - 29 + y, 33 + wv, B - 29 + y, (200, 60, 60, 255) if y < 8 else (150, 40, 40, 255))
        P.put(29, B - 25, GOLD)
    elif name.startswith("torch"):
        f = int(name[-1])
        P.rect(23, B - 12, 24, B, WOOD_D)
        P.disc(23.5, B - 15 - (f % 2), 2.5 + (f % 3) * 0.3, (255, 150, 40, 255))
        P.disc(23.5, B - 15 - (f % 2), 1.2, (255, 240, 150, 255))
    elif name == "mushroom":
        P.rect(23, B - 5, 24, B, WHITE); P.ellipse(23.5, B - 6, 5, 3, (210, 60, 70, 255))
        P.put(21, B - 7, WHITE); P.put(26, B - 6, WHITE)
    elif name == "column":
        P.rect(19, B - 30, 28, B, (200, 190, 170, 255))
        for x in (21, 24, 27):
            P.line(x, B - 28, x, B - 2, (160, 150, 130, 255))
        P.rect(17, B - 33, 30, B - 30, (220, 210, 190, 255)); P.rect(17, B - 2, 30, B, (220, 210, 190, 255))
        P.tri([(28, B - 33), (31, B - 33), (31, B - 28)], (0, 0, 0, 0))
    elif name == "arch":
        for x0 in (6, 37):
            P.rect(x0, B - 30, x0 + 5, B, (190, 176, 150, 255))
        for a in range(0, 181, 3):
            r = math.radians(a)
            for rr in range(16, 21):
                P.put(24 + math.cos(r) * rr, B - 30 - math.sin(r) * rr * 0.6, (190, 176, 150, 255))
    elif name == "statue":
        P.rect(17, B - 6, 30, B, (150, 150, 160, 255))
        P.rect(21, B - 20, 26, B - 6, (180, 180, 190, 255)); P.disc(23.5, B - 23, 3, (180, 180, 190, 255))
        P.line(26, B - 18, 31, B - 30, (180, 180, 190, 255))
    elif name == "grass":
        for x in range(16, 32, 2):
            P.line(x, B, x + (1 if x % 4 else -1), B - 4 - (x % 3), (100, 190, 80, 255))
    elif name == "fence":
        for x in (14, 22, 30):
            P.rect(x, B - 10, x + 1, B, WOOD)
        P.rect(13, B - 8, 32, B - 7, WOOD_L); P.rect(13, B - 4, 32, B - 3, WOOD_L)
    elif name == "crate":
        P.rect(17, B - 12, 30, B, WOOD); P.rect(17, B - 12, 30, B - 11, WOOD_L)
        P.line(17, B - 12, 30, B, WOOD_D); P.line(30, B - 12, 17, B, WOOD_D)
    elif name == "sign":
        P.rect(23, B - 8, 24, B, WOOD_D); P.rect(16, B - 15, 31, B - 8, WOOD)
        P.line(18, B - 12, 28, B - 12, WOOD_D); P.tri([(31, B - 15), (31, B - 8), (34, B - 11.5)], WOOD)
    return outline(P.im)


def gen_decor():
    sheet = img(48 * len(DECOR), 48)
    for i, n in enumerate(DECOR):
        sheet.paste(decor_image(n), (i * 48, 0))
    sheet.save(os.path.join(A, "sprites", "decor.png"))


def gen_flags():
    sheet = img(16 * 4, 32 * 5)
    for t in range(5):
        col = TEAMS[t] if t < 4 else NEUTRAL
        for f in range(4):
            P = Pix(16, 32)
            P.rect(2, 2, 3, 31, WOOD_D); P.put(2, 1, GOLD); P.put(3, 1, GOLD)
            for y in range(9):
                wv = int(round(math.sin((y + f * 2.2) * 0.7) * 1.2))
                P.rect(4, 3 + y, 12 + wv, 3 + y, col[0] if y < 7 else col[2])
            P.put(8, 6, col[1]); P.put(9, 6, col[1]); P.put(8, 7, col[1])
            P.rect(0, 29, 6, 31, (120, 110, 100, 255))
            sheet.paste(outline(P.im), (f * 16, t * 32))
    sheet.save(os.path.join(A, "sprites", "flags.png"))


def gen_projectiles():
    sheet = img(16 * 12, 16)
    defs = []
    for i in range(12):
        P = Pix(16, 16)
        if i in (0, 7, 9):  # flechas (normal, torre, chuva)
            P.line(3, 8, 12, 8, WOOD_L); P.tri([(12, 6), (12, 10), (15, 8)], STEEL_L)
            P.put(3, 7, WHITE); P.put(3, 9, WHITE); P.put(4, 7, WHITE); P.put(4, 9, WHITE)
        elif i == 1:  # flecha carregada
            P.line(1, 8, 12, 8, GOLD); P.tri([(12, 5), (12, 11), (15, 8)], (255, 255, 200, 255))
            for x in range(1, 10, 3):
                P.put(x, 6, (255, 240, 150, 200)); P.put(x + 1, 10, (255, 240, 150, 200))
        elif i in (2, 10):  # bola de fogo (2 quadros)
            r = 4.2 if i == 2 else 3.6
            P.disc(8, 8, r, (255, 110, 30, 255)); P.disc(9, 8, r - 1.6, (255, 220, 90, 255))
            P.put(2, 7 if i == 2 else 9, (255, 140, 40, 200)); P.put(3, 10 if i == 2 else 6, (255, 140, 40, 200))
        elif i == 3:  # gelo
            P.tri([(3, 8), (13, 5), (13, 11)], (170, 230, 255, 255)); P.line(6, 8, 14, 8, WHITE)
        elif i == 4:  # raio magico
            P.disc(9, 8, 2.6, CYAN); P.put(9, 8, WHITE); P.line(3, 8, 7, 8, (110, 230, 255, 140))
        elif i == 5:  # pedra
            P.disc(8, 8, 3.5, (130, 120, 120, 255)); P.disc(7, 7, 1.2, (180, 170, 170, 255))
        elif i == 6:  # virote de balista
            P.line(0, 8, 12, 8, WOOD_D, 2); P.tri([(12, 5), (12, 11), (16, 8)], STEEL_L)
        elif i in (8, 11):  # orbe da torre magica (2 quadros)
            P.disc(8, 8, 3.2 if i == 8 else 2.6, (200, 120, 255, 255)); P.put(8, 7, WHITE)
        sheet.paste(outline(P.im) if i not in (4, 8, 11) else P.im, (i * 16, 0))
    sheet.save(os.path.join(A, "sprites", "projectiles.png"))


def gen_fx():
    sheet = img(8 * 9, 8)
    for i in range(9):
        P = Pix(8, 8)
        if i == 0:  # faisca
            P.line(1, 4, 6, 4, (255, 250, 200, 255)); P.line(4, 1, 4, 6, (255, 250, 200, 255)); P.put(4, 4, WHITE)
        elif i == 1:  # poeira
            P.disc(4, 4, 2.5, (220, 210, 190, 200))
        elif i == 2:  # estrela de impacto
            P.tri([(4, 0), (5, 4), (3, 4)], WHITE); P.tri([(0, 4), (4, 3), (4, 5)], WHITE); P.tri([(8, 4), (4, 3), (4, 5)], WHITE); P.tri([(4, 8), (5, 4), (3, 4)], WHITE)
        elif i == 3:  # fumaca
            P.disc(4, 4, 3, (120, 120, 130, 170))
        elif i == 4:  # fogo
            P.disc(4, 4, 2.8, (255, 140, 40, 230)); P.disc(4, 4, 1.4, (255, 240, 150, 255))
        elif i == 5:  # gelo
            P.line(1, 1, 6, 6, (200, 240, 255, 255)); P.line(6, 1, 1, 6, (200, 240, 255, 255))
        elif i == 6:  # cura (folha/brilho verde)
            P.rect(3, 1, 4, 6, (120, 240, 120, 255)); P.rect(1, 3, 6, 4, (120, 240, 120, 255))
        elif i == 7:  # lasca de madeira
            P.rect(2, 3, 5, 4, WOOD_L)
        else:  # moeda
            P.disc(4, 4, 2.6, GOLD); P.put(4, 4, GOLD_D)
        sheet.paste(P.im, (i * 8, 0))
    sheet.save(os.path.join(A, "sprites", "fx.png"))


HERO_KEYS = ["elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"]
HERO_COLORS = [
    (126, 86, 210, 255), (110, 196, 236, 255), (156, 168, 188, 255), (238, 190, 62, 255),
    (182, 104, 58, 255), (78, 196, 126, 255), (214, 148, 76, 255), (255, 111, 145, 255),
]

ICONS = (["gold", "supplies", "heart", "skull", "sword", "flag", "castle", "clock"] +
         ["cls%d" % c for c in range(4)] + ["ab%d_%d" % (c, s) for c in range(4) for s in range(5)] +
         ["unit%d" % u for u in range(6)] + ["st%d" % s for s in range(4, 12)] +
         ["cmd_attack", "cmd_defend", "cmd_follow", "cmd_regroup", "lock", "star", "wifi", "bot", "crown", "cape", "plume", "shield"] +
         ["blank%d" % i for i in range(6)] + ["hero_%s" % k for k in HERO_KEYS] +
         ["ab_%s_%d" % (k, s) for k in HERO_KEYS for s in range(5)] + ["blank%d" % i for i in range(7, 23)])


def icon(name):
    P = Pix(16, 16)
    t = TEAMS[0]
    if name == "gold":
        P.disc(8, 8, 5, GOLD); P.disc(8, 8, 3, GOLD_D); P.rect(7, 5, 8, 10, GOLD)
    elif name == "supplies":
        P.rect(3, 5, 12, 13, WOOD); P.rect(3, 5, 12, 6, WOOD_L); P.line(3, 9, 12, 9, WOOD_D); P.rect(7, 3, 8, 5, STEEL)
    elif name == "heart":
        P.disc(5.5, 6, 2.8, (230, 60, 70, 255)); P.disc(10.5, 6, 2.8, (230, 60, 70, 255)); P.tri([(3, 7), (13, 7), (8, 13)], (230, 60, 70, 255))
    elif name == "skull":
        P.disc(8, 7, 4.5, WHITE); P.rect(6, 10, 10, 13, WHITE); P.disc(6, 7, 1.2, EYE); P.disc(10, 7, 1.2, EYE)
    elif name == "sword":
        P.line(4, 12, 12, 4, STEEL_L, 2); P.line(3, 9, 7, 13, GOLD_D); P.put(3, 13, WOOD)
    elif name == "flag":
        P.rect(4, 2, 4, 14, WOOD_D); P.rect(5, 3, 12, 8, t[0])
    elif name == "castle":
        P.rect(3, 6, 12, 13, (170, 170, 180, 255))
        for x in (3, 6, 9, 12):
            P.rect(x, 4, x, 6, (170, 170, 180, 255))
        P.rect(7, 9, 8, 13, (50, 40, 50, 255))
    elif name == "clock":
        P.disc(8, 8, 5.5, WHITE); P.line(8, 8, 8, 4, EYE); P.line(8, 8, 11, 9, EYE)
    elif name.startswith("hero_"):
        key = name[5:]
        c = HERO_KEYS.index(key) if key in HERO_KEYS else 0
        col = HERO_COLORS[c]
        P.disc(8, 8, 6, shade(col, 0.45)); P.rect(6, 4, 10, 13, shade(col, 0.8))
        P.rect(5, 11, 11, 13, shade(col, 0.35)); P.disc(8, 7, 2, EYE)
        return outline(P.im)
    elif name.startswith("ab_"):
        parts = name.split("_")
        key = parts[1] if len(parts) > 1 else HERO_KEYS[0]
        c = HERO_KEYS.index(key) if key in HERO_KEYS else 0
        s = int(parts[2]) if len(parts) > 2 and parts[2].isdigit() else 0
        col = HERO_COLORS[c]
        P.disc(8, 8, 6.5, shade(col, 0.45)); P.disc(8, 8, 5.5, shade(col, 0.75))
        if s == 0:
            P.line(4, 12, 12, 4, STEEL_L, 2); P.line(3, 9, 7, 13, GOLD_D)
        elif s == 1:
            P.disc(8, 8, 3, WHITE); P.line(8, 8, 12, 6, GOLD, 2)
        elif s == 2:
            P.ellipse(8, 8, 5, 6, shade(col, 0.9)); P.ellipse(8, 8, 2.5, 4, shade(col, 0.5))
        elif s == 3:
            P.tri([(8, 2), (4, 9), (12, 9)], GOLD); P.rect(7, 9, 9, 13, GOLD)
        else:
            P.line(3, 12, 13, 12, WHITE, 2); P.line(4, 9, 12, 9, shade(col, 0.9), 2)
    elif name.startswith("cls"):
        c = int(name[3:])
        f = hero_frame(c, t, "idle0").crop((4, 0, 20, 16))
        return f
    elif name.startswith("ab"):
        c, s = int(name[2]), int(name[4])
        cols = [(230, 230, 240, 255), (255, 190, 80, 255), (120, 200, 255, 255), (255, 110, 200, 255), (150, 240, 150, 255)]
        P.disc(8, 8, 6.5, shade(cols[s], 0.45)); P.disc(8, 8, 5.5, shade(cols[s], 0.75))
        if c == 0:
            [lambda: P.line(4, 12, 12, 4, STEEL_L, 2), lambda: (P.rect(5, 4, 11, 7, STEEL), P.line(8, 7, 8, 13, WOOD)),
             lambda: (P.line(3, 8, 12, 8, WHITE), P.tri([(10, 5), (10, 11), (14, 8)], WHITE)),
             lambda: [P.put(8 + math.cos(a / 3) * 4, 8 + math.sin(a / 3) * 4, WHITE) for a in range(19)],
             lambda: (P.ellipse(8, 8, 4, 5, t[0]), P.put(8, 8, GOLD))][s]()
        elif c == 1:
            [lambda: (P.line(3, 8, 12, 8, WOOD_L), P.tri([(11, 6), (11, 10), (14, 8)], STEEL_L)),
             lambda: (P.line(2, 8, 12, 8, GOLD, 2), P.tri([(11, 5), (11, 11), (15, 8)], WHITE)),
             lambda: [P.line(3, 8, 12, 8 + d, WOOD_L) for d in (-3, 0, 3)],
             lambda: [P.line(x, 3, x - 2, 11, WOOD_L) for x in (5, 8, 11)],
             lambda: (P.disc(8, 9, 3, WHITE), P.line(3, 12, 13, 12, WHITE))][s]()
        elif c == 2:
            [lambda: P.disc(8, 8, 2.5, CYAN),
             lambda: (P.disc(8, 8, 3.5, (255, 120, 30, 255)), P.disc(9, 8, 2, (255, 230, 90, 255))),
             lambda: (P.line(3, 3, 13, 13, (200, 240, 255, 255)), P.line(13, 3, 3, 13, (200, 240, 255, 255)), P.line(8, 2, 8, 14, WHITE)),
             lambda: [P.line(8, 8, 8 + math.cos(a) * 6, 8 + math.sin(a) * 6, (255, 240, 150, 255)) for a in [k * 0.785 for k in range(8)]],
             lambda: [P.put(8 + math.cos(a / 4) * 5, 8 + math.sin(a / 4) * 5, CYAN) for a in range(26)]][s]()
        else:
            [lambda: (P.line(4, 12, 10, 6, WOOD_L), P.rect(8, 3, 13, 6, STEEL)),
             lambda: (P.rect(4, 7, 12, 9, WHITE), P.rect(7, 4, 9, 12, WHITE)),
             lambda: (P.line(5, 13, 8, 7, WOOD), P.line(11, 13, 8, 7, WOOD), P.rect(5, 5, 11, 7, STEEL)),
             lambda: (P.tri([(8, 2), (4, 9), (12, 9)], GOLD), P.rect(7, 9, 9, 13, GOLD)),
             lambda: (P.disc(8, 9, 3, WHITE), P.line(3, 12, 13, 12, WHITE))][s]()
    elif name.startswith("unit"):
        u = int(name[4:])
        f = unit_frame(u, t, "idle0").crop((8, 6, 24, 22) if u not in (3, 5) else (4, 4, 28, 24)).resize((16, 16), Image.NEAREST)
        return f
    elif name.startswith("st") and name[2:].isdigit():
        s = int(name[2:])
        im = struct_image(s, t)
        bb = im.getbbox() or (0, 0, 48, 64)
        crop = im.crop(bb)
        k = 15 / max(crop.size)
        crop = crop.resize((max(1, int(crop.size[0] * k)), max(1, int(crop.size[1] * k))), Image.NEAREST)
        out = img(16, 16)
        out.paste(crop, ((16 - crop.size[0]) // 2, 16 - crop.size[1]))
        return out
    elif name == "cmd_attack":
        P.line(3, 13, 12, 4, STEEL_L, 2); P.tri([(10, 2), (14, 2), (14, 6)], STEEL_L)
    elif name == "cmd_defend":
        P.ellipse(8, 8, 5, 6, t[0]); P.ellipse(8, 8, 2.5, 4, t[1])
    elif name == "cmd_follow":
        P.tri([(3, 4), (3, 12), (9, 8)], WHITE); P.tri([(8, 4), (8, 12), (14, 8)], WHITE)
    elif name == "cmd_regroup":
        P.rect(4, 7, 12, 13, (170, 170, 180, 255)); P.tri([(2, 7), (14, 7), (8, 2)], t[0])
    elif name == "lock":
        P.rect(4, 8, 11, 13, GOLD_D); P.rect(5, 3, 6, 8, STEEL); P.rect(9, 3, 10, 8, STEEL); P.rect(5, 3, 10, 4, STEEL)
    elif name == "star":
        P.tri([(8, 1), (5, 13), (14, 5)], GOLD); P.tri([(8, 1), (11, 13), (2, 5)], GOLD)
    elif name == "wifi":
        for r in (2, 4.5, 7):
            for a in range(225, 316, 6):
                P.put(8 + math.cos(math.radians(a)) * r, 12 + math.sin(math.radians(a)) * r, WHITE)
    elif name == "bot":
        P.rect(4, 5, 11, 12, STEEL); P.put(6, 8, CYAN); P.put(9, 8, CYAN); P.line(7, 2, 7, 5, STEEL_D)
    elif name == "crown":
        P.rect(3, 9, 12, 12, GOLD); P.tri([(3, 9), (5, 9), (3, 4)], GOLD); P.tri([(7, 9), (9, 9), (8, 3)], GOLD); P.tri([(10, 9), (12, 9), (12, 4)], GOLD)
    elif name == "cape":
        P.tri([(5, 2), (11, 2), (13, 14)], (190, 40, 60, 255)); P.tri([(5, 2), (3, 14), (13, 14)], (150, 30, 50, 255))
    elif name == "plume":
        P.line(5, 14, 11, 2, (240, 240, 255, 255), 2); P.line(7, 10, 12, 6, (200, 200, 230, 255))
    elif name == "shield":
        P.ellipse(8, 8, 5, 6, STEEL); P.ellipse(8, 8, 3, 4, t[0])
    return outline(P.im)


def gen_icons():
    sheet = img(16 * 16, 16 * ((len(ICONS) + 15) // 16))
    for i, n in enumerate(ICONS):
        sheet.paste(icon(n), ((i % 16) * 16, (i // 16) * 16))
    sheet.save(os.path.join(A, "sprites", "icons.png"))
    return ICONS


# ------------------------------------------------------------------ fonte bitmap 5x7 com acentos
GLCD = {
    " ": "0000000000", "!": "00005F0000", '"': "0007000700", "#": "147F147F14", "$": "242A7F2A12", "%": "2313086462",
    "&": "3649562050", "'": "0008070300", "(": "001C224100", ")": "0041221C00", "*": "2A1C7F1C2A", "+": "08083E0808",
    ",": "0080703000", "-": "0808080808", ".": "0000606000", "/": "2010080402", "0": "3E5149453E", "1": "00427F4000",
    "2": "7249494946", "3": "2141494D33", "4": "1814127F10", "5": "2745454539", "6": "3C4A494931", "7": "4121110907",
    "8": "3649494936", "9": "464949291E", ":": "0000140000", ";": "0040340000", "<": "0008142241", "=": "1414141414",
    ">": "0041221408", "?": "0201590906", "@": "3E415D594E", "A": "7C1211127C", "B": "7F49494936", "C": "3E41414122",
    "D": "7F4141413E", "E": "7F49494941", "F": "7F09090901", "G": "3E41415173", "H": "7F0808087F", "I": "00417F4100",
    "J": "2040413F01", "K": "7F08142241", "L": "7F40404040", "M": "7F021C027F", "N": "7F0408107F", "O": "3E4141413E",
    "P": "7F09090906", "Q": "3E4151215E", "R": "7F09192946", "S": "2649494932", "T": "03017F0103", "U": "3F4040403F",
    "V": "1F2040201F", "W": "3F4038403F", "X": "6314081463", "Y": "0304780403", "Z": "6159494D43", "[": "007F414141",
    "\\": "0204081020", "]": "004141417F", "^": "0402010204", "_": "4040404040", "`": "0003070800", "a": "2054547840",
    "b": "7F28444438", "c": "3844444428", "d": "384444287F", "e": "3854545418", "f": "00087E0902", "g": "18A4A49C78",
    "h": "7F08040478", "i": "00447D4000", "j": "2040403D00", "k": "7F10284400", "l": "00417F4000", "m": "7C04780478",
    "n": "7C08040478", "o": "3844444438", "p": "FC18242418", "q": "18242418FC", "r": "7C08040408", "s": "4854545424",
    "t": "04043F4424", "u": "3C4040207C", "v": "1C2040201C", "w": "3C4030403C", "x": "4428102844", "y": "4C9090907C",
    "z": "4464544C44", "{": "0008364100", "|": "0000770000", "}": "0041360800", "~": "0201020402",
}
ACC = {"acute": ["...#.", "..#.."], "grave": [".#...", "..#.."], "circ": ["..#..", ".#.#."], "tilde": [".##.#", "#..#."]}
ACCENTED = {"Á": ("A", "acute"), "À": ("A", "grave"), "Â": ("A", "circ"), "Ã": ("A", "tilde"), "É": ("E", "acute"),
            "Ê": ("E", "circ"), "Í": ("I", "acute"), "Ó": ("O", "acute"), "Ô": ("O", "circ"), "Õ": ("O", "tilde"),
            "Ú": ("U", "acute"), "Ç": ("C", "ced"), "á": ("a", "acute"), "à": ("a", "grave"), "â": ("a", "circ"),
            "ã": ("a", "tilde"), "é": ("e", "acute"), "ê": ("e", "circ"), "í": ("ı", "acute"), "ó": ("o", "acute"),
            "ô": ("o", "circ"), "õ": ("o", "tilde"), "ú": ("u", "acute"), "ç": ("c", "ced"), "º": ("o", "ord"), "ª": ("a", "ord")}
CW, CH = 6, 11  # celula: 2 linhas de acento + 8 de glifo + 1


def glyph_rows(ch):
    cols = GLCD[ch]
    bits = [int(cols[i * 2:i * 2 + 2], 16) for i in range(5)]
    return [[(bits[x] >> y) & 1 for x in range(5)] for y in range(8)]


def gen_font():
    chars = [chr(c) for c in range(32, 127)] + list(ACCENTED.keys())
    sheet = img(CW * 16, CH * ((len(chars) + 15) // 16))
    px = sheet.load()
    for i, ch in enumerate(chars):
        ox, oy = (i % 16) * CW, (i // 16) * CH
        cell = [[0] * 5 for _ in range(CH)]
        if ch in GLCD:
            for y, row in enumerate(glyph_rows(ch)):
                cell[y + 2] = row[:]
        else:
            base, acc = ACCENTED[ch]
            rows = glyph_rows("i" if base == "ı" else base)
            if base == "ı":
                rows[0] = [0] * 5  # i sem pingo
            for y, row in enumerate(rows):
                cell[y + 2] = row[:]
            upper = base.isupper()
            if acc in ACC:
                ay = 0 if upper else 2
                for y, s in enumerate(ACC[acc]):
                    for x, c in enumerate(s):
                        cell[ay + y][x] = 1 if c == "#" else 0
            elif acc == "ced":
                cell[9] = [0, 0, 1, 0, 0]
                cell[10] = [0, 1, 1, 0, 0]
            elif acc == "ord":
                # versao elevada e pequena (sobrescrito) + traco
                small = [r[:] for r in cell]
                cell = [[0] * 5 for _ in range(CH)]
                for y in range(4, 9):
                    cell[(y - 4) // 2 + 2] = [max(a, b) for a, b in zip(cell[(y - 4) // 2 + 2], small[y])]
                cell[6] = [1, 1, 1, 1, 0]
        for y in range(CH):
            for x in range(5):
                if cell[y][x]:
                    px[ox + x, oy + y] = (255, 255, 255, 255)
    sheet.save(os.path.join(A, "fonts", "font.png"))
    with open(os.path.join(A, "fonts", "font.json"), "w", encoding="utf-8") as f:
        json.dump({"file": "fonts/font.png", "cw": CW, "ch": CH, "advance": 6, "chars": "".join(chars)}, f, ensure_ascii=False)


# ------------------------------------------------------------------ audio
SR = 22050


def write_wav(path, samples):
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        frames = bytearray()
        for s in samples:
            v = int(max(-1.0, min(1.0, s)) * 30000)
            frames += struct.pack("<h", v)
        w.writeframes(bytes(frames))


def env(i, n, a=0.01, r=0.6):
    t = i / SR
    total = n / SR
    if t < a:
        return t / a
    return max(0.0, 1 - (t - a) / max(0.001, (total - a))) ** (1 / max(0.05, r))


def tone(freq_fn, dur, wave_="square", vol=0.5, noise=0.0, seed=1, a=0.005, r=0.6):
    n = int(SR * dur)
    rnd = random.Random(seed)
    out = []
    ph = 0.0
    for i in range(n):
        f = freq_fn(i / n)
        ph += f / SR
        x = ph % 1.0
        if wave_ == "square":
            s = 1.0 if x < 0.5 else -1.0
        elif wave_ == "tri":
            s = 4 * abs(x - 0.5) - 1
        elif wave_ == "saw":
            s = 2 * x - 1
        else:
            s = math.sin(2 * math.pi * x)
        if noise:
            s = s * (1 - noise) + rnd.uniform(-1, 1) * noise
        out.append(s * vol * env(i, n, a, r))
    return out


def mix(*tracks):
    n = max(len(t) for t in tracks)
    out = [0.0] * n
    for t in tracks:
        for i, s in enumerate(t):
            out[i] += s
    return out


def cat(*tracks):
    out = []
    for t in tracks:
        out += t
    return out


def gen_sfx():
    d = os.path.join(A, "sfx")
    S = {
        "swing": tone(lambda t: 900 - 600 * t, 0.12, "sine", 0.25, noise=0.7, seed=2),
        "hit": tone(lambda t: 220 - 120 * t, 0.10, "square", 0.35, noise=0.5, seed=3),
        "hit_heavy": tone(lambda t: 140 - 80 * t, 0.22, "square", 0.45, noise=0.6, seed=4),
        "crit": mix(tone(lambda t: 300 - 150 * t, 0.15, "square", 0.3, noise=0.4, seed=5), tone(lambda t: 1200, 0.15, "sine", 0.15)),
        "block": mix(tone(lambda t: 1500 + 300 * t, 0.12, "tri", 0.3), tone(lambda t: 2400, 0.08, "sine", 0.15, noise=0.3, seed=6)),
        "arrow": tone(lambda t: 1600 - 1000 * t, 0.12, "sine", 0.2, noise=0.6, seed=7),
        "magic": tone(lambda t: 500 + 900 * t, 0.25, "tri", 0.3, r=1.2),
        "fireball": tone(lambda t: 200 + 200 * t, 0.3, "saw", 0.3, noise=0.5, seed=8),
        "explosion": tone(lambda t: 90 - 50 * t, 0.6, "square", 0.55, noise=0.85, seed=9, r=0.4),
        "ice": mix(tone(lambda t: 2000 - 800 * t, 0.3, "tri", 0.2), tone(lambda t: 2600, 0.3, "sine", 0.12, noise=0.3, seed=10)),
        "jump": tone(lambda t: 300 + 400 * t, 0.10, "square", 0.18),
        "death": tone(lambda t: 400 - 330 * t, 0.5, "square", 0.35, r=0.8),
        "unit_die": tone(lambda t: 260 - 180 * t, 0.25, "square", 0.25, noise=0.3, seed=11),
        "capture": cat(tone(lambda t: 523, 0.1, "square", 0.3), tone(lambda t: 659, 0.1, "square", 0.3), tone(lambda t: 784, 0.25, "square", 0.3, r=1.3)),
        "neutral": cat(tone(lambda t: 523, 0.1, "tri", 0.3), tone(lambda t: 392, 0.2, "tri", 0.3)),
        "build_start": cat(*[tone(lambda t: 180, 0.05, "square", 0.3, noise=0.6, seed=12 + k) + [0.0] * 1500 for k in range(3)]),
        "build_done": cat(tone(lambda t: 392, 0.08, "tri", 0.35), tone(lambda t: 523, 0.08, "tri", 0.35), tone(lambda t: 659, 0.2, "tri", 0.35)),
        "destroy": tone(lambda t: 120 - 80 * t, 0.8, "square", 0.55, noise=0.8, seed=13, r=0.5),
        "levelup": cat(*[tone(lambda t, f=f: f, 0.07, "square", 0.25) for f in (523, 659, 784, 1046)]),
        "respawn": tone(lambda t: 300 + 600 * t, 0.35, "tri", 0.3, r=1.4),
        "menu_move": tone(lambda t: 880, 0.04, "square", 0.15),
        "menu_select": cat(tone(lambda t: 660, 0.05, "square", 0.2), tone(lambda t: 990, 0.08, "square", 0.2)),
        "menu_back": cat(tone(lambda t: 660, 0.05, "square", 0.2), tone(lambda t: 440, 0.08, "square", 0.2)),
        "coin": cat(tone(lambda t: 988, 0.06, "square", 0.22), tone(lambda t: 1319, 0.15, "square", 0.22)),
        "alarm": cat(*[tone(lambda t: 880 if k % 2 == 0 else 660, 0.12, "square", 0.25) for k in range(4)]),
        "heal": tone(lambda t: 700 + 500 * math.sin(t * 12), 0.3, "sine", 0.22, r=1.3),
        "dodge": tone(lambda t: 600 - 300 * t, 0.15, "sine", 0.2, noise=0.7, seed=14),
        "error": cat(tone(lambda t: 200, 0.08, "square", 0.25), tone(lambda t: 150, 0.12, "square", 0.25)),
        "victory": cat(*[tone(lambda t, f=f: f, dd, "square", 0.3, r=1.2) for f, dd in ((523, 0.15), (659, 0.15), (784, 0.15), (1046, 0.5), (784, 0.15), (1046, 0.7))]),
        "defeat": cat(*[tone(lambda t, f=f: f, dd, "tri", 0.35, r=1.0) for f, dd in ((392, 0.3), (349, 0.3), (330, 0.3), (262, 0.9))]),
    }
    for name, s in S.items():
        write_wav(os.path.join(d, name + ".wav"), s)
    return list(S.keys())


NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def nfreq(n):
    if n in ("-", "."):
        return 0
    name, octv = n[:-1], int(n[-1])
    semi = NOTE[name[0]] + (1 if "#" in name else 0) - (1 if "b" in name[1:] else 0)
    return 440.0 * 2 ** ((semi - 9) / 12 + (octv - 4))


def render_song(bpm, lead, bass, drums, bars_repeat=1, lead_wave="square"):
    step = 60.0 / bpm / 2  # colcheias
    n_steps = len(lead)
    total = int(SR * step * n_steps) * bars_repeat
    out = [0.0] * total
    def add(start, samples):
        for i, s in enumerate(samples):
            if start + i < total:
                out[start + i] += s
    for rep in range(bars_repeat):
        base = int(SR * step * n_steps) * rep
        for i in range(n_steps):
            t0 = base + int(SR * step * i)
            if lead[i] not in ("-", "."):
                f = nfreq(lead[i])
                ln = 1
                while i + ln < n_steps and lead[i + ln] == "-":
                    ln += 1
                add(t0, tone(lambda t, f=f: f * (1 + 0.004 * math.sin(t * 40)), step * ln * 0.95, lead_wave, 0.16, r=0.9))
            if bass[i] not in ("-", "."):
                f = nfreq(bass[i])
                add(t0, tone(lambda t, f=f: f, step * 0.9, "tri", 0.28, r=0.7))
            dch = drums[i % len(drums)]
            if dch == "K":
                add(t0, tone(lambda t: 120 - 80 * t, 0.12, "sine", 0.45, r=0.4))
            elif dch == "S":
                add(t0, tone(lambda t: 200, 0.10, "square", 0.18, noise=0.9, seed=i, r=0.4))
            elif dch == "h":
                add(t0, tone(lambda t: 6000, 0.03, "square", 0.06, noise=1.0, seed=i))
    return out


def gen_music():
    d = os.path.join(A, "music")
    # tema de titulo: modo dorico, clima de aventura medieval
    lead = ("D5 - F5 G5 A5 - G5 F5 E5 - C5 D5 E5 - - - "
            "D5 - F5 G5 A5 - C6 A5 G5 - E5 F5 D5 - - - "
            "A5 - G5 F5 G5 - A5 C6 D6 - C6 A5 G5 - - - "
            "F5 - E5 D5 E5 - C5 E5 D5 - - - - - - - ").split()
    bass = ("D3 . A3 . D3 . A3 . C3 . G3 . C3 . G3 . "
            "D3 . A3 . D3 . A3 . C3 . G3 . A3 . E3 . "
            "F3 . C4 . F3 . C4 . G3 . D4 . G3 . D4 . "
            "A3 . E4 . A3 . E4 . D3 . A3 . D3 . A3 . ").split()
    title = render_song(96, lead, bass, "K.h.S.h.K.hKS.h.", 2, "square")
    write_wav(os.path.join(d, "title.wav"), title)
    # tema de batalha: mais rapido, menor harmonico
    lead2 = ("A4 C5 E5 A5 G5 E5 F5 E5 D5 - E5 C5 B4 - - - "
             "A4 C5 E5 A5 B5 A5 G#5 - A5 - E5 - C5 - - - "
             "F5 - E5 D5 C5 - D5 E5 F5 - G5 F5 E5 - - - "
             "D5 E5 F5 E5 D5 C5 B4 C5 A4 - - - E4 - G#4 - ").split()
    bass2 = ("A2 A3 A2 A3 A2 A3 A2 A3 G2 G3 G2 G3 E2 E3 E2 E3 "
             "A2 A3 A2 A3 F2 F3 F2 F3 E2 E3 E2 E3 A2 A3 A2 A3 "
             "D3 D4 D3 D4 C3 C4 C3 C4 F2 F3 F2 F3 C3 C4 C3 C4 "
             "D3 D4 D3 D4 E2 E3 E2 E3 A2 A3 A2 A3 E2 E3 E2 E3 ").split()
    battle = render_song(132, lead2, bass2, "KhShKhShKhShKKSh", 3, "square")
    write_wav(os.path.join(d, "battle.wav"), battle)


# ------------------------------------------------------------------ icone do port / logotipo
def gen_port_art():
    d = os.path.join(A, "port")
    os.makedirs(d, exist_ok=True)
    ic = img(64, 64)
    P = Pix(64, 64); P.im = ic; P.px = ic.load()
    P.rect(0, 0, 63, 63, (40, 60, 110, 255))
    P.rect(0, 44, 63, 63, (70, 130, 60, 255))
    P.rect(14, 20, 49, 46, (170, 170, 185, 255))
    for x in range(14, 50, 7):
        P.rect(x, 15, x + 3, 20, (170, 170, 185, 255))
    P.rect(27, 32, 36, 46, (60, 40, 40, 255))
    P.rect(30, 4, 31, 16, WOOD_D); P.rect(32, 5, 42, 11, TEAMS[0][0]); P.rect(32, 5, 42, 5, TEAMS[0][1])
    ic = outline(ic)
    ic.save(os.path.join(d, "icon.png"))


def gen_manifest():
    manifest = {
        "heroFrames": HERO_FRAMES,
        "heroRows": ["equipe*8+heroi", len(HERO_KEYS)],
        "unitFrames": UNIT_FRAMES,
        "decor": DECOR,
        "icons": ICONS,
        "tiles": TILE_COLS,
        "themes": list(THEMES.keys()),
        "iconColumns": 16,
        "portraitSlots": [64 + i for i in range(len(HERO_KEYS))],
        "skillSlots": [[72 + i * 5 + s for s in range(5)] for i in range(len(HERO_KEYS))],
    }
    with open(os.path.join(A, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)


def main():
    for sub in ("sprites", "tilesets", "backgrounds", "fonts", "sfx", "music"):
        os.makedirs(os.path.join(A, sub), exist_ok=True)
    steps = [("sons", gen_sfx), ("musica", gen_music)]
    for name, fn in steps:
        fn()
        print("ok:", name)
    gen_manifest()
    return 0


if __name__ == "__main__":
    sys.exit(main())
