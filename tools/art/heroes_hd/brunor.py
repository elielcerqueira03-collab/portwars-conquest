"""Brunor, "Demolidor" (brutamontes de dois machados), no padrão HD.

Marcas: o mais largo do elenco, todo em laranja e couro, capuz laranja, barba ruiva cheia
e um machado de lâmina dupla em cada mão.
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

RIM_STEEL = C("#C25A1A")
RIM_CAPE = C("#C25A1A")
BLADE_OUT = C("#3A2014")
EYE_LEAK = C("#FFB860")
SLASH_WHITE = (255, 244, 225)
SLASH_LIGHT = (255, 184, 96)
SLASH_MID = (194, 90, 26)

_ORANGE = ["#4A1E0A", "#8A3A12", "#C25A1A", "#E8862C", "#FFB860"]
_LEATHER = ["#2A1A10", "#4A2E1A", "#6B4528", "#8E5E36", "#8E5E36"]
_SKIN = ["#3A2016", "#6B3F2B", "#9A6040", "#C08458", "#C08458"]
_STEEL = ["#3A3F4E", "#737A8C", "#B8BECC", "#F0F3F8"]
_BEARD = ["#2E120C", "#5A2214", "#8A3A1E"]
_BOOT = ["#1E120C", "#1E120C", "#3A2418", "#55361F", "#55361F"]
_PANTS = ["#1C1620", "#2E2632", "#463A46", "#5E505C", "#5E505C"]
_FUR = ["#6E5A44", "#A89070", "#DCC8A4"]
_GOLD = ["#9A7228", "#D4A63E", "#F2D27A"]

R = {k: [C(h) for h in v] for k, v in (
    ("orange", _ORANGE), ("leather", _LEATHER), ("skin", _SKIN), ("boots", _BOOT), ("pants", _PANTS))}
FUR = [C(h) for h in _FUR]
ORANGE, LEATHER, SKIN = R["orange"], R["leather"], R["skin"]
STEEL = [C(h) for h in _STEEL]
BEARD = [C(h) for h in _BEARD]
GOLD = [C(h) for h in _GOLD]
EYE_DARK = C("#120A08")
TEAM_C = H.TEAM
WEAPON_COLORS = {tuple(c) for c in STEEL} | {tuple(LEATHER[1]), tuple(LEATHER[2]), tuple(GOLD[1])}
DUST = ((30, 26, C("#8E5E36")), (31, 27, C("#6B4528")), (30, 28, C("#B8BECC")),
        (31, 29, C("#8E5E36")), (29, 27, C("#6B4528")))


def extra_ramps(team):
    return dict(R)


# ---------------------------------------------------------------- machado de lâmina dupla
# cabo "para cima"; e=gume claro, B=aço, b=aço sombra, k=olho do cabo (latão)
_AXE = (
    "e.......e",
    "eB.....be",
    "eBBBkBbbe",
    "eBBBkBbbe",
    "eB..k..be",
    "e.......e",
)


def axe_px(hand, deg, length, ctx=None, main=True):
    d = snap_dir(deg)
    h = (rnd(hand[0]), rnd(hand[1]))
    n = max(4, rnd(length))
    while n > 4 and not inside(line_pt(h, d, n + 3), 0):
        n -= 1
    px = {}
    for i in range(-1, n + 1):
        q = line_pt(h, d, i)
        if inside(q):
            px[(q[1], q[0])] = LEATHER[2] if i % 3 else LEATHER[1]
    c = line_pt(h, d, n)
    horiz = abs(d[0]) > abs(d[1])
    pal = {"e": STEEL[3], "B": STEEL[2], "b": STEEL[1], "k": GOLD[1]}
    for j, row in enumerate(_AXE):
        for i, ch in enumerate(row):
            if ch == ".":
                continue
            u, v = i - 4, j - 3
            x, y = (c[0] + v, c[1] + u) if horiz else (c[0] + u, c[1] + v)
            if inside((x, y)):
                px[(y, x)] = pal[ch]
    if ctx is not None and main:
        ctx["blade_px"] = set()
        ctx["hand"] = h
        tip = line_pt(h, d, n + 2)
        ctx["blade_len"] = math.hypot(tip[0] - h[0], tip[1] - h[1])
    return px


# ---------------------------------------------------------------- cabeça
# 1/2/3 capuz (sombra/meio/luz), S/m pele, b sobrancelha, e olho, n nariz, r/R/L barba
_HEAD = (
    "..12223..",
    ".1223332.",
    "1122333z.",
    "11zbbSSz.",
    "11zmeSSn.",
    "11rRmSS..",
    ".1rRRRL..",
    "..rRRL...",
)


def _head_fn(hx, hy, hurt):
    pal = {"z": ORANGE[0], "1": ORANGE[1], "2": ORANGE[2], "3": ORANGE[3], "S": SKIN[3], "m": SKIN[2],
           "b": BEARD[0], "e": EYE_DARK, "n": SKIN[3], "r": BEARD[0], "R": BEARD[1], "L": BEARD[2]}
    if hurt:
        pal["e"] = SKIN[1]

    def fn(ctx):
        px = {}
        x0, y0 = rnd(hx - 4.0), rnd(hy - 4.2)
        for j, row in enumerate(_HEAD):
            for i, ch in enumerate(row):
                if ch != "." and inside((x0 + i, y0 + j)):
                    px[(y0 + j, x0 + i)] = pal[ch]
        return px
    return fn


# ---------------------------------------------------------------- peças
def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 3.4, shy + 1.0), (shx - 3.4, shy + 1.0)
    hx = shx + 0.6 + p["head"][0] * 0.8
    hy = shy - 4.2 + p["head"][1] * 0.8
    parts = []

    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx - 0.6, p["bhand"][1] + p["bob"] * 0.8)
    baxe_deg = p.get("axe2", -100.0)
    parts.append((PixelPart("axe2", lambda ctx: axe_px(bh, baxe_deg, 6, ctx, main=False)), 0))

    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("orange", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.8, 1.55))
    parts.append((barm, 3.0))
    bfore = Part("skin", back=True, name="bfore")
    bfore.poly(capsule_pts(belb, bh, 1.5, 1.5))
    parts.append((bfore, 2.8))
    bhand = Part("skin", back=True, name="bhand")
    bhand.poly(ellipse_pts(bh[0], bh[1], 1.6, 1.5))
    parts.append((bhand, 2.6))

    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.5, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("pants", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 2.0, 1.7))
    parts.append((bleg, 3.2))
    bboot = Part("boots", back=True, name="bboot")
    bboot.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.7, 1.5))
    bboot.poly([(bf[0] - 1.9, bf[1] - 2.3), (bf[0] + 2.0, bf[1] - 1.6),
                (bf[0] + 3.2, bf[1] + 0.4), (bf[0] - 1.9, bf[1] + 0.4)])
    parts.append((bboot, 2.8))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.5, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("pants", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 2.1, 1.8))
    parts.append((fleg, 3.4))
    fboot = Part("boots", sep=True, name="fboot")
    fboot.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.8, 1.55))
    fboot.poly([(ff[0] - 2.0, ff[1] - 2.4), (ff[0] + 2.2, ff[1] - 1.7),
                (ff[0] + 3.4, ff[1] + 0.4), (ff[0] - 2.0, ff[1] + 0.4)])
    parts.append((fboot, 3.0))

    torso = Part("orange", big=True, name="torso")
    torso.poly([(bsh[0] - 1.6, shy - 0.1), (fsh[0] + 1.6, shy - 0.2),
                (fsh[0] + 1.9, shy + 3.0), (hipx + 3.0, hipy - 1.0),
                (hipx + 3.1, hipy + 2.2), (hipx - 3.1, hipy + 2.2),
                (hipx - 3.0, hipy - 1.0), (bsh[0] - 1.7, shy + 3.2)])
    torso.paint([(shx - 0.2, shy + 0.2), (fsh[0] + 1.6, shy + 0.1),
                 (fsh[0] + 1.8, shy + 2.8), (hipx + 2.6, hipy - 1.6),
                 (shx - 0.4, hipy - 2.8)], 3)
    parts.append((torso, 7.4))

    def belt_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        top, bot = rnd(shy + 1.4), rnd(hipy - 1.6)          # correia cruzada com fivela
        for yy in range(top, bot + 1):
            xc = rnd(shx - 2.4 + (yy - top) * 4.6 / max(1, bot - top))
            for x in (xc, xc + 1):
                if 0 <= yy < CELL and 0 <= x < CELL and occ[yy, x]:
                    px[(yy, x)] = LEATHER[2] if x == xc else LEATHER[0]
        bx, by = rnd(shx), rnd((top + bot) / 2)
        for q, col in (((by, bx), GOLD[2]), ((by, bx + 1), GOLD[1])):
            if occ[q]:
                px[q] = col
        for i in range(-4, 4):                               # gola de pele de bicho
            q = (rnd(shy + 0.4) + (1 if i % 3 == 0 else 0), rnd(shx) + i)
            for yy in range(rnd(shy - 0.2), q[0] + 1):
                if 0 <= yy < CELL and 0 <= q[1] < CELL and occ[yy, q[1]]:
                    px[(yy, q[1])] = FUR[2 if i > 0 else 1]
            if 0 <= q[0] < CELL and 0 <= q[1] < CELL and occ[q]:
                px[q] = FUR[1 if i > 0 else 0]
        for k, yy in enumerate((rnd(hipy - 1.2), rnd(hipy - 0.2))):
            if not 0 <= yy < CELL:
                continue
            xs = [x for x in range(CELL) if occ[yy, x]]
            if not xs:
                continue
            for x in range(xs[0] + 1, xs[-1]):
                px[(yy, x)] = LEATHER[1] if k else LEATHER[2]
            bx = rnd(hipx + 1.0)
            px[(yy, bx)] = GOLD[2] if k == 0 else GOLD[0]
            px[(yy, bx + 1)] = GOLD[1]
        yy = rnd(hipy + 0.8)                 # faixa da equipe abaixo do cinto
        if 0 <= yy < CELL:
            xs = [x for x in range(CELL) if occ[yy, x]]
            if xs:
                for x in range(xs[0] + 1, xs[-1]):
                    px[(yy, x)] = TEAM_C[team][2]
                px[(yy, xs[-1] - 1)] = TEAM_C[team][3]
        return px
    parts.append((PixelPart("belt", belt_fn), 0))

    parts.append((PixelPart("head", _head_fn(hx, hy, p["hurt"])), 0))

    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("orange", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.9, 1.6))
    ffore = Part("skin", sep=True, name="ffore")
    ffore.poly(capsule_pts(felb, fh, 1.55, 1.6))
    parts.append((ffore, 2.9))
    parts.append((farm, 3.2))

    def pad_fn(ctx):                         # ombreira de aco com rebite
        px = {}
        x0, y0 = rnd(fsh[0]) - 2, rnd(fsh[1]) - 2
        for j, row in enumerate((".hhs.", "hssdk", "sdgdk", ".kkk.")):
            for i, ch in enumerate(row):
                if ch != "." and inside((x0 + i, y0 + j)):
                    px[(y0 + j, x0 + i)] = {"h": STEEL[3], "s": STEEL[2], "d": STEEL[1], "k": STEEL[0], "g": GOLD[2]}[ch]
        return px
    parts.append((PixelPart("pad", pad_fn), 0))
    fcuff = Part("leather", flat=2, name="fcuff")
    fc = (felb[0] + (fh[0] - felb[0]) * 0.7, felb[1] + (fh[1] - felb[1]) * 0.7)
    fcuff.poly(ellipse_pts(fc[0], fc[1], 1.6, 1.5))
    parts.append((fcuff, 1.8))

    fhand = Part("skin", name="fhand")
    fhand.poly(ellipse_pts(fh[0], fh[1], 1.6, 1.5))
    axe = (PixelPart("axe", lambda ctx: axe_px(fh, p["sword"], p["blen"] * 0.7, ctx)), 0)
    d = snap_dir(p["sword"])
    if d[0] < 0 and d[1] <= 0:
        parts.insert(1, axe)
    else:
        parts.append(axe)
    parts.append((fhand, 2.6))

    return parts, rnd(hipy)


# ---------------------------------------------------------------- poses
def _tweak_base(P):
    for n in ("idle0", "idle1", "idle2", "idle3"):
        P[n]["sword"] = -70.0
        P[n]["axe2"] = -110.0
    for n in ("run0", "run1", "run2", "run3", "run4", "run5", "runstart"):
        if n in P:
            P[n]["sword"] = -55.0
            P[n]["axe2"] = -125.0
    P["heavy_wind"]["sword"] = -140.0
    P["heavy_strike"]["sword"] = 70.0
    P["heavy_strike"]["arc"] = (-160.0, 70.0, 1.0)
    P["heavy_strike"]["dust"] = True
    P["heavy_strike"]["axe2"] = 60.0
    P["block"]["sword"] = -95.0
    P["block"]["axe2"] = -85.0
    P["victory"]["sword"] = -90.0
    P["victory"]["axe2"] = -90.0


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
    if p.get("dust"):
        for y, x, c in DUST:
            img[y, x] = c
    a = img[:, :, 3] > 0
    pad = np.pad(a, 1)
    nb = pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]
    img[a & ~nb] = (0, 0, 0, 0)
    return Image.fromarray(img, "RGBA")

def _coreo(P):
    """Golpes do Brunor: gancho largo, machadada dupla por cima e salto esmagador."""
    R = H.restyle
    R(P, "atkA_antic", lean=-2.6, fhand=(13.6, 20.4), sword=175.0, axe2=-140.0, crouch=1)
    R(P, "atkA_wind", lean=-1.8, fhand=(14.6, 19.4), sword=160.0, axe2=-130.0)
    R(P, "atkA_smear", lean=1.6, fhand=(20.4, 18.6), sword=-30.0, axe2=-120.0, arc=(175.0, -30.0, 0.9))
    R(P, "atkA_strike", lean=3.0, dx=-3.0, fhand=(24.4, 20.6), sword=10.0, axe2=-110.0, arc=(160.0, 10.0, 1.0))
    R(P, "atkA_follow", lean=2.2, fhand=(22.6, 25.0), sword=60.0, axe2=-100.0)
    R(P, "atkB_antic", lean=-1.6, bob=-1, crouch=0, fhand=(18.6, 12.6), bhand=(14.4, 13.2), sword=-105.0, axe2=-95.0)
    R(P, "atkB_wind", lean=-1.0, bob=-1, crouch=0, fhand=(19.4, 13.6), bhand=(15.2, 14.0), sword=-100.0, axe2=-95.0)
    R(P, "atkB_smear", lean=1.4, bob=1, crouch=1, fhand=(22.6, 18.4), bhand=(19.6, 19.0), sword=-20.0, axe2=-30.0, arc=(-105.0, -20.0, 0.9))
    R(P, "atkB_strike", lean=2.6, bob=3, crouch=4, fhand=(24.0, 25.4), bhand=(21.0, 25.8), sword=62.0, axe2=70.0, arc=(-100.0, 62.0, 1.0))
    R(P, "atkB_follow", lean=1.6, bob=3, crouch=3, fhand=(24.6, 27.4), bhand=(21.4, 27.6), sword=80.0, axe2=85.0)
    R(P, "heavy_antic", bob=-2, lean=-1.4, fhand=(17.4, 11.6), bhand=(14.0, 12.4), sword=-95.0, axe2=-90.0)
    R(P, "heavy_smear", bob=0, lean=1.6, fhand=(21.6, 16.0), bhand=(18.8, 16.6), sword=-30.0, axe2=-25.0, arc=(-95.0, -30.0, 1.0))
    R(P, "air_slash", sword=40.0, axe2=-60.0, arc=(-120.0, 40.0, 1.0))
    R(P, "hurt_air", axe2=-170.0)
    R(P, "dead_fly", axe2=-175.0)


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(17.0, 12.4), bhand=(13.6, 13.0), sword=-100.0, axe2=-95.0)
    R(P, "air_slash", fhand=(23.6, 22.0), bhand=(20.6, 22.6), sword=50.0, axe2=60.0, arc=(-100.0, 50.0, 1.0))
    R(P, "air_follow", fhand=(23.0, 25.6), bhand=(20.4, 26.0), sword=80.0, axe2=85.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
