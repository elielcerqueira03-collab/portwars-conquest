"""Vithur, "Víbora" (assassino de adagas), no padrão HD.

Marcas: capuz verde pontudo com o rosto na sombra e um olho verde brilhando, colete de
couro, corpo magro inclinado para a frente e uma adaga verde-veneno em cada mão.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hero_hd as H  # noqa: E402
from hero_hd import (Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL,  # noqa: E402
                     snap_dir, line_pt, inside, rnd)

RIM_STEEL = C("#2E7D58")
RIM_CAPE = C("#2E7D58")
BLADE_OUT = C("#0E2A1E")
EYE_LEAK = C("#7CFFB0")
SLASH_WHITE = (232, 255, 242)
SLASH_LIGHT = (168, 240, 200)
SLASH_MID = (46, 125, 88)

_HOOD = ["#0C241B", "#174A35", "#26704F", "#3A9A6C", "#6CCB98"]
_LEATHER = ["#2A1A10", "#4A2E1A", "#6B4528", "#8E5E36", "#8E5E36"]
_DARK = ["#14161E", "#20242E", "#323A46", "#4C5866", "#6A7886"]
_SKIN = ["#3A2016", "#6B3F2B", "#9A6040", "#C08458", "#C08458"]
_BLADE = ["#1E6B4A", "#57C48E", "#A8F0C8", "#E8FFF2"]

R = {k: [C(h) for h in v] for k, v in (
    ("hood", _HOOD), ("leather", _LEATHER), ("dark", _DARK), ("skin", _SKIN))}
HOOD, LEATHER, DARK, SKIN = R["hood"], R["leather"], R["dark"], R["skin"]
BLADE = [C(h) for h in _BLADE]
EYE = C("#7CFFB0")
EYE_CORE = C("#E8FFF2")
SHADOW = C("#06100C")
EYE_DARK = SHADOW
TEAM_C = H.TEAM
WEAPON_COLORS = {tuple(c) for c in BLADE} | {tuple(LEATHER[1])}


def extra_ramps(team):
    return dict(R)


# ---------------------------------------------------------------- adaga
def dagger_px(hand, deg, n=4, ctx=None, main=True):
    d = snap_dir(deg)
    h = (rnd(hand[0]), rnd(hand[1]))
    px = {}
    q = line_pt(h, d, -1)                      # pomo
    if inside(q):
        px[(q[1], q[0])] = LEATHER[1]
    pd = (-d[1], d[0])
    g = line_pt(h, d, 1)                       # guarda
    for s in (-1, 0, 1):
        r = line_pt(g, pd, s)
        if inside(r):
            px[(r[1], r[0])] = LEATHER[2] if s else LEATHER[3]
    cols = [BLADE[1], BLADE[2], BLADE[2], BLADE[3], BLADE[3]]
    for i in range(n):
        q = line_pt(h, d, i + 2)
        if inside(q):
            px[(q[1], q[0])] = cols[min(i, len(cols) - 1)] if i < n - 1 else BLADE[3]
    if ctx is not None and main:
        tip = line_pt(h, d, n + 2)
        ctx["blade_px"] = set()
        ctx["hand"] = h
        ctx["blade_len"] = max(6.0, math.hypot(tip[0] - h[0], tip[1] - h[1]))
    return px


# ---------------------------------------------------------------- cabeça
# 0..4 capuz (escuro..claro), z sombra do rosto, E olho, W miolo do olho
_HEAD = (
    ".32......",
    ".1233....",
    "112343...",
    "1123432..",
    "112zzz3..",
    "112zWEz2.",
    "112zzzz2.",
    ".1122zz..",
    "..1122...",
)


def _head_fn(hx, hy, hurt):
    pal = {"0": HOOD[0], "1": HOOD[1], "2": HOOD[2], "3": HOOD[3], "4": HOOD[4],
           "z": SHADOW, "E": EYE, "W": EYE_CORE}
    if hurt:
        pal["E"] = SHADOW
        pal["W"] = HOOD[2]

    def fn(ctx):
        px = {}
        x0, y0 = rnd(hx - 4.0), rnd(hy - 5.2)
        for j, row in enumerate(_HEAD):
            for i, ch in enumerate(row):
                if ch != "." and inside((x0 + i, y0 + j)):
                    px[(y0 + j, x0 + i)] = pal[ch]
        if not hurt:
            ctx["eye"] = (y0 + 5, x0 + 5)
        return px
    return fn


# ---------------------------------------------------------------- peças
def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"] + 0.6
    shy = hipy - 8.0 + p["crouch"] * 0.35 + 0.3
    fsh, bsh = (shx + 1.9, shy + 0.9), (shx - 1.9, shy + 0.9)
    hx = shx + 0.8 + p["head"][0] * 0.8
    hy = shy - 3.4 + p["head"][1] * 0.8
    sway = p.get("cape", 0.5)
    parts = []

    # cachecol da equipe solto para trás
    scarf = Part("team", flat=2, name="scarf")
    scarf.poly([(hx - 2.0, shy - 0.6), (hx - 4.6 - sway * 1.4, shy + 0.8),
                (hx - 5.4 - sway * 1.8, shy + 2.4), (hx - 3.4, shy + 1.6), (hx - 1.2, shy + 0.9)])
    parts.append((scarf, 2.0))

    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    parts.append((PixelPart("dagger2", lambda ctx: dagger_px(bh, p.get("dag2", 160.0), 3, ctx, False)), 0))
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("dark", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.15, 1.0))
    barm.poly(capsule_pts(belb, bh, 1.0, 1.05))
    parts.append((barm, 2.0))
    bhand = Part("leather", back=True, name="bhand")
    bhand.poly(ellipse_pts(bh[0], bh[1], 1.2, 1.15))
    parts.append((bhand, 1.8))

    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.0, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("dark", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.45, 1.2))
    bleg.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.2, 1.05))
    bleg.poly([(bf[0] - 1.3, bf[1] - 1.8), (bf[0] + 1.6, bf[1] - 1.2),
               (bf[0] + 2.7, bf[1] + 0.4), (bf[0] - 1.4, bf[1] + 0.4)])
    parts.append((bleg, 2.4))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.0, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("dark", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.55, 1.3))
    fleg.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.3, 1.1))
    fleg.poly([(ff[0] - 1.4, ff[1] - 1.9), (ff[0] + 1.7, ff[1] - 1.3),
               (ff[0] + 2.9, ff[1] + 0.4), (ff[0] - 1.5, ff[1] + 0.4)])
    parts.append((fleg, 2.6))

    # manto curto verde atrás do tronco
    cloak = Part("hood", back=True, name="cloak")
    cloak.poly([(bsh[0] - 1.2, shy - 0.4), (bsh[0] + 1.0, shy - 0.4),
                (hipx - 0.6, hipy + 1.5), (hipx - 3.0 - sway, hipy + 2.6),
                (bsh[0] - 2.2 - sway * 0.6, shy + 4.0)])
    parts.append((cloak, 4.0))

    torso = Part("leather", big=True, name="torso")
    torso.poly([(bsh[0] - 1.0, shy - 0.1), (fsh[0] + 1.0, shy - 0.2),
                (fsh[0] + 1.1, shy + 2.6), (hipx + 1.7, hipy - 1.2),
                (hipx + 1.9, hipy + 1.6), (hipx - 1.9, hipy + 1.6),
                (hipx - 1.8, hipy - 1.2), (bsh[0] - 1.1, shy + 2.8)])
    torso.paint([(shx - 0.1, shy + 0.2), (fsh[0] + 1.0, shy + 0.1),
                 (fsh[0] + 1.1, shy + 2.4), (hipx + 1.4, hipy - 1.6),
                 (shx - 0.3, hipy - 2.6)], 3)
    parts.append((torso, 5.0))

    def belt_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        yy = rnd(hipy - 0.6)
        if 0 <= yy < CELL:
            xs = [x for x in range(CELL) if occ[yy, x]]
            if xs:
                for x in range(xs[0] + 1, xs[-1]):
                    px[(yy, x)] = TEAM_C[team][2]
                px[(yy, xs[-1] - 1)] = TEAM_C[team][3]
        # alças cruzadas do colete
        for k in range(4):
            q = (rnd(shx - 1.2 + k * 0.8), rnd(shy + 0.6 + k))
            if 0 <= q[1] < CELL and 0 <= q[0] < CELL and occ[q[1], q[0]]:
                px[(q[1], q[0])] = LEATHER[1]
        return px
    parts.append((PixelPart("belt", belt_fn), 0))

    def wraps_fn(ctx):                       # faixas na perna e frascos de veneno no cinto
        px, occ = {}, ctx["occ"]["fleg"]
        for t in (0.25, 0.6):
            x, y = rnd(fkn[0] + (ff[0] - fkn[0]) * t), rnd(fkn[1] + (ff[1] - 1.2 - fkn[1]) * t)
            for ox in (-1, 0, 1):
                if 0 <= y < CELL and 0 <= x + ox < CELL and occ[y, x + ox]:
                    px[(y, x + ox)] = LEATHER[2 if ox >= 0 else 1]
        x, y = rnd(hipx - 1.0), rnd(hipy + 0.4)
        for q, col in (((y, x), BLADE[2]), ((y + 1, x), BLADE[1]), ((y, x + 2), BLADE[2]), ((y + 1, x + 2), BLADE[1])):
            if 0 <= q[0] < CELL and 0 <= q[1] < CELL and ctx["occ"]["torso"][q]:
                px[q] = col
        return px
    parts.append((PixelPart("wraps", wraps_fn), 0))

    # gola do capuz sobre os ombros
    mantle = Part("hood", name="mantle")
    mantle.poly([(hx - 3.2, shy - 0.9), (hx + 2.0, shy - 0.9),
                 (fsh[0] + 0.8, shy + 1.2), (bsh[0] - 1.0, shy + 1.4)])
    parts.append((mantle, 3.0))

    parts.append((PixelPart("head", _head_fn(hx, hy, p["hurt"])), 0))

    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("dark", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.2, 1.05))
    farm.poly(capsule_pts(felb, fh, 1.05, 1.1))
    parts.append((farm, 2.2))
    fcuff = Part("leather", flat=2, name="fcuff")
    fc = (felb[0] + (fh[0] - felb[0]) * 0.65, felb[1] + (fh[1] - felb[1]) * 0.65)
    fcuff.poly(ellipse_pts(fc[0], fc[1], 1.25, 1.2))
    parts.append((fcuff, 1.5))
    fhand = Part("leather", name="fhand")
    fhand.poly(ellipse_pts(fh[0], fh[1], 1.25, 1.2))
    parts.append((PixelPart("dagger", lambda ctx: dagger_px(fh, p["sword"], 4, ctx)), 0))
    parts.append((fhand, 2.0))

    return parts, rnd(hipy)


# ---------------------------------------------------------------- poses
def _tweak_base(P):
    for n in ("idle0", "idle1", "idle2", "idle3"):
        P[n]["lean"] = P[n].get("lean", 0) + 0.8
        P[n]["sword"] = -20.0
        P[n]["dag2"] = 150.0
    for n in ("run0", "run1", "run2", "run3", "run4", "run5", "runstart"):
        if n in P:
            P[n]["lean"] = P[n].get("lean", 0) + 0.6
            P[n]["sword"] = 160.0
            P[n]["dag2"] = 170.0
    for n in ("atkA_strike", "atkA_follow", "atkB_strike", "atkB_follow"):
        if n in P:
            P[n]["dag2"] = 200.0
    P["block"]["sword"] = -90.0
    P["victory"]["sword"] = -90.0


def _render(p, team):
    if H.HERO is None:
        H.HERO = sys.modules["__main__"].HERO
    return H.render(p, team)


def frame_override(name, P, team):
    if name.startswith("roll"):
        return None
    if name == "dead2":
        base = _render(H.pose(ffoot=S(22, 39), bfoot=S(16, 39), fhand=S(23, 30), bhand=S(14, 30),
                              sword=90.0, blen=6.0, glow=0.0, hurt=True), team)
        img = np.array(H.recenter(base.transpose(Image.Transpose.ROTATE_90)))
        img[:, CELL - 1] = (0, 0, 0, 0)
        return Image.fromarray(img, "RGBA")
    p = P[name]
    img = np.array(_render(p, team).convert("RGBA"))
    if p.get("arc"):                           # gotas de veneno no rastro
        ys, xs = np.nonzero(np.all(img[:, :, :3] == SLASH_MID, axis=2))
        for k in range(0, len(ys), max(1, len(ys) // 2)):
            y, x = ys[k] + 1, xs[k]
            if y < CELL and img[y, x, 3] == 0:
                img[y, x] = BLADE[1]
    a = img[:, :, 3] > 0
    pad = np.pad(a, 1)
    nb = pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]
    img[a & ~nb] = (0, 0, 0, 0)
    return Image.fromarray(img, "RGBA")

def _coreo(P):
    """Golpes do Vithur: postura baixa, estocada reta e corte reverso com a segunda adaga."""
    R = H.restyle
    for n in ("atkA_antic", "atkA_wind", "atkA_smear", "atkA_strike", "atkA_follow", "atkB_antic", "atkB_wind", "atkB_smear",
              "atkB_strike", "atkB_follow"):
        if n in P:
            P[n]["crouch"] = P[n].get("crouch", 0) + 2
            P[n]["bob"] = P[n].get("bob", 0) + 2
    R(P, "atkA_antic", lean=-0.8, fhand=(16.6, 23.6), sword=-30.0, dag2=200.0)
    R(P, "atkA_wind", lean=-0.4, fhand=(17.6, 23.4), sword=-10.0, dag2=200.0)
    R(P, "atkA_smear", lean=2.4, dx=-2.0, fhand=(23.4, 22.4), sword=0.0, dag2=190.0, arc=(-20.0, 0.0, 0.6))
    R(P, "atkA_strike", lean=3.4, dx=-3.4, ffoot=(24.2, 31.0), bfoot=(9.6, 31.0), fhand=(26.6, 22.0), sword=0.0, dag2=200.0,
      arc=(-25.0, 5.0, 0.8))
    R(P, "atkA_follow", lean=2.4, fhand=(24.6, 23.6), sword=10.0)
    R(P, "atkB_antic", lean=-1.4, fhand=(17.6, 20.4), bhand=(9.6, 22.4), sword=-120.0, dag2=150.0)
    R(P, "atkB_smear", lean=1.8, fhand=(19.6, 23.6), bhand=(19.6, 21.0), sword=-60.0, dag2=-20.0, arc=(120.0, -20.0, 0.8))
    R(P, "atkB_strike", lean=2.8, dx=-2.6, fhand=(19.0, 24.6), bhand=(24.0, 20.0), sword=-70.0, dag2=-30.0, arc=(110.0, -30.0, 1.0))
    R(P, "atkB_follow", lean=2.0, fhand=(19.6, 25.0), bhand=(23.4, 22.6), sword=-60.0, dag2=10.0)


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(16.6, 17.6), bhand=(10.4, 18.6), sword=-120.0, dag2=150.0)
    R(P, "air_slash", fhand=(23.6, 23.0), bhand=(21.0, 21.0), sword=40.0, dag2=20.0, arc=(-110.0, 40.0, 0.9))
    R(P, "air_follow", fhand=(22.6, 25.0), bhand=(19.6, 24.0), sword=70.0, dag2=60.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
