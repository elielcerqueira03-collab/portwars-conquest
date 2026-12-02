"""Danyel, "Engenheiro de Cerco" (besteiro construtor), no padrão HD.

Marcas: gorro de couro com óculos de lente ciano, avental bege, mochila de ferramentas com
chave inglesa e uma besta grande clara e dourada apontada para a frente, nas duas mãos.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hero_hd as H  # noqa: E402
from hero_hd import (Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL,  # noqa: E402
                     snap_dir, inside, rnd)

RIM_STEEL = C("#B8864E")
RIM_CAPE = C("#B8864E")
BLADE_OUT = C("#3A2414")
EYE_LEAK = C("#4FC3F7")
SLASH_WHITE = (255, 250, 230)
SLASH_LIGHT = (242, 210, 122)
SLASH_MID = (212, 166, 62)

_LEATHER = ["#2A1A10", "#4A2E1A", "#6E4626", "#94643A", "#B8864E"]
_APRON = ["#5A4A30", "#8E7A52", "#C2AE80", "#E6D6AC", "#E6D6AC"]
_SKIN = ["#3A2016", "#6B3F2B", "#9A6040", "#C08458", "#C08458"]
_BOOT = ["#1E120C", "#1E120C", "#3A2418", "#55361F", "#55361F"]
_SHIRT = ["#27383C", "#3B5458", "#577A7C", "#7FA3A0", "#A9C6BE"]
_PANTS = ["#1A2028", "#2A323E", "#3F4A58", "#586676", "#586676"]
_BRASS = ["#5A3E16", "#9A7228", "#D4A63E", "#F2D27A"]
_LENS = ["#1E6E8C", "#4FC3F7", "#C8F2FF"]
_BOW = ["#6B4528", "#A0703F", "#E6D6AC", "#FFFFFF"]
_STEEL = ["#4A4F5E", "#8A91A3", "#C4CAD6"]

R = {k: [C(h) for h in v] for k, v in (
    ("leather", _LEATHER), ("apron", _APRON), ("skin", _SKIN), ("boots", _BOOT),
    ("shirt", _SHIRT), ("pants", _PANTS))}
LEATHER, APRON, SKIN = R["leather"], R["apron"], R["skin"]
BRASS = [C(h) for h in _BRASS]
LENS = [C(h) for h in _LENS]
BOW = [C(h) for h in _BOW]
STEEL = [C(h) for h in _STEEL]
EYE_DARK = C("#120A08")
TEAM_C = H.TEAM
WEAPON_COLORS = {tuple(c) for c in BOW + BRASS}


def extra_ramps(team):
    return dict(R)

# ---------------------------------------------------------------- besta
# apontada para a direita; coluna 0 = mão da frente. w/W coronha, b arco, t ponta dourada,
# c corda, v virote, m trava de latão
_XBOW = (
    "........t.",
    ".......cb.",
    "......c.b.",
    ".....c..b.",
    "wwWWWWmWvv",
    "w....c..b.",
    "......c.b.",
    ".......cb.",
    "........t.",
)
_XBOW_X0, _XBOW_Y0 = -3, -4


def xbow_px(hand, deg, ctx=None, flash=False):
    h = (rnd(hand[0]), rnd(hand[1]))
    d = snap_dir(deg)
    vertical = abs(d[1]) > abs(d[0])
    sx = -1 if d[0] < 0 else 1
    sy = -1 if d[1] < 0 else 1
    pal = {"w": BOW[0], "W": BOW[1], "b": BOW[2], "t": BRASS[3], "c": BOW[3],
           "v": BOW[3], "m": BRASS[2]}
    px = {}
    tip = h
    for j, row in enumerate(_XBOW):
        for i, ch in enumerate(row):
            if ch == ".":
                continue
            u, v = i + _XBOW_X0, j + _XBOW_Y0
            if vertical:
                x, y = h[0] + v, h[1] + sy * u
            else:
                x, y = h[0] + sx * u, h[1] + v
            if inside((x, y)):
                px[(y, x)] = pal[ch]
            if ch == "v":
                tip = (x, y)
    if flash:
        fx, fy = (tip[0], tip[1] + sy) if vertical else (tip[0] + sx, tip[1])
        for ox, oy, col in ((0, 0, BOW[3]), (0, -1, BRASS[3]), (0, 1, BRASS[3]),
                            (sx if not vertical else 0, 0 if not vertical else sy, BRASS[2])):
            q = (fx + ox, fy + oy)
            if inside(q):
                px[(q[1], q[0])] = col
    if ctx is not None:
        ctx["blade_px"] = set()
        ctx["hand"] = h
        ctx["blade_len"] = max(6.0, math.hypot(tip[0] - h[0], tip[1] - h[1]))
    return px


# ---------------------------------------------------------------- cabeça
# 1/2/3 gorro, o alça de latão, g/G lente, S/m/d pele, e olho, n nariz
_HEAD = (
    "..1222...",
    ".122332..",
    "1122333..",
    "11oogGo..",
    "11dmSSS..",
    "11dmeSSn.",
    ".1dmmSm..",
    "..dmmd...",
)


def _head_fn(hx, hy, hurt):
    pal = {"1": LEATHER[0], "2": LEATHER[1], "3": LEATHER[2], "o": BRASS[2], "g": LENS[1],
           "G": LENS[2], "S": SKIN[3], "m": SKIN[2], "d": SKIN[1], "e": EYE_DARK, "n": SKIN[3]}
    if hurt:
        pal["e"] = SKIN[1]
        pal["G"] = LENS[0]

    def fn(ctx):
        px = {}
        x0, y0 = rnd(hx - 4.0), rnd(hy - 5.0)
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
    fsh, bsh = (shx + 2.4, shy + 1.0), (shx - 2.4, shy + 1.0)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.4 + p["head"][1] * 0.8
    parts = []

    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    two_hand = p.get("two_hand", True)
    d = snap_dir(p["sword"])
    if two_hand:
        if abs(d[1]) > abs(d[0]):
            bh = (fh[0] - 0.4, fh[1] - 2.6 * (-1 if d[1] < 0 else 1))
        else:
            bh = (fh[0] - 2.6 * (1 if d[0] >= 0 else -1), fh[1] + 0.4)
    else:
        bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)

    # mochila com chave inglesa
    pack = Part("leather", back=True, name="pack")
    pack.poly([(bsh[0] - 3.2, shy + 0.2), (bsh[0] - 0.2, shy - 0.2),
               (bsh[0] + 0.2, shy + 5.4), (bsh[0] - 3.4, shy + 5.6)])
    parts.append((pack, 3.6))

    def wrench_fn(ctx):
        px = {}
        x, y = rnd(bsh[0] - 2.2), rnd(shy - 0.2)
        for k in range(3):
            if inside((x, y - k)):
                px[(y - k, x)] = STEEL[1] if k < 2 else STEEL[2]
        for ox in (-1, 1):
            if inside((x + ox, y - 3)):
                px[(y - 3, x + ox)] = STEEL[2]
        bx, by = rnd(bsh[0] - 1.6), rnd(shy + 2.4)
        for ox in (0, 1):
            if inside((bx + ox, by)):
                px[(by, bx + ox)] = BRASS[2]
        return px
    parts.append((PixelPart("wrench", wrench_fn), 0))

    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("shirt", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.4, 1.2))
    barm.poly(capsule_pts(belb, bh, 1.2, 1.25))
    parts.append((barm, 2.4))

    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("pants", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.7, 1.45))
    parts.append((bleg, 2.8))
    bboot = Part("boots", back=True, name="bboot")
    bboot.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.45, 1.3))
    bboot.poly([(bf[0] - 1.6, bf[1] - 2.0), (bf[0] + 1.8, bf[1] - 1.4),
                (bf[0] + 3.0, bf[1] + 0.4), (bf[0] - 1.7, bf[1] + 0.4)])
    parts.append((bboot, 2.4))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("pants", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.8, 1.55))
    parts.append((fleg, 3.0))
    fboot = Part("boots", sep=True, name="fboot")
    fboot.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.55, 1.35))
    fboot.poly([(ff[0] - 1.7, ff[1] - 2.1), (ff[0] + 1.9, ff[1] - 1.5),
                (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.8, ff[1] + 0.4)])
    parts.append((fboot, 2.6))

    torso = Part("shirt", big=True, name="torso")
    torso.poly([(bsh[0] - 1.3, shy - 0.1), (fsh[0] + 1.3, shy - 0.2),
                (fsh[0] + 1.5, shy + 2.8), (hipx + 2.3, hipy - 1.0),
                (hipx + 2.4, hipy + 1.8), (hipx - 2.4, hipy + 1.8),
                (hipx - 2.3, hipy - 1.0), (bsh[0] - 1.4, shy + 3.0)])
    torso.paint([(shx - 0.2, shy + 0.2), (fsh[0] + 1.3, shy + 0.1),
                 (fsh[0] + 1.4, shy + 2.6), (hipx + 2.0, hipy - 1.4),
                 (shx - 0.4, hipy - 2.6)], 3)
    parts.append((torso, 6.0))

    apron = Part("apron", name="apron")
    apron.poly([(shx - 0.2, shy + 2.0), (fsh[0] + 1.0, shy + 2.0),
                (hipx + 2.6, hipy + 2.6), (hipx - 0.6, hipy + 2.8)])
    parts.append((apron, 3.6))

    def belt_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        for k in range(3):                                   # alca da mochila
            q = (rnd(shy) + k, rnd(shx - 1.4))
            if 0 <= q[0] < CELL and 0 <= q[1] < CELL and occ[q]:
                px[q] = LEATHER[2]
        ap, ay, ax = ctx["occ"]["apron"], rnd(hipy + 0.8), rnd(hipx + 0.6)
        for i, col in ((0, APRON[0]), (1, APRON[0]), (2, APRON[0])):   # bolso com ferramenta
            if 0 <= ay < CELL and 0 <= ax + i < CELL and ap[ay, ax + i]:
                px[(ay, ax + i)] = col
        if 0 < ay < CELL and ap[ay - 1, ax + 1]:
            px[(ay - 1, ax + 1)] = STEEL[2]
        yy = rnd(hipy - 1.0)
        if 0 <= yy < CELL:
            xs = [x for x in range(CELL) if occ[yy, x]]
            if xs:
                for x in range(xs[0] + 1, xs[-1]):
                    px[(yy, x)] = TEAM_C[team][2]
                px[(yy, xs[-1] - 1)] = TEAM_C[team][3]
                px[(yy, rnd(hipx - 1.0))] = BRASS[2]
                px[(yy + 1, rnd(hipx - 1.0))] = BRASS[1]
        return px
    parts.append((PixelPart("belt", belt_fn), 0))

    parts.append((PixelPart("head", _head_fn(hx, hy, p["hurt"])), 0))

    flash = bool(p.get("flash"))
    parts.append((PixelPart("xbow", lambda ctx: xbow_px(fh, p["sword"], ctx, flash)), 0))

    bhand = Part("skin", name="bhand")
    bhand.poly(ellipse_pts(bh[0], bh[1], 1.3, 1.25))
    parts.append((bhand, 2.2))

    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("shirt", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.45, 1.25))
    farm.poly(capsule_pts(felb, fh, 1.25, 1.3))
    parts.append((farm, 2.6))
    fhand = Part("skin", name="fhand")
    fhand.poly(ellipse_pts(fh[0], fh[1], 1.35, 1.3))
    parts.append((fhand, 2.4))

    return parts, rnd(hipy)


# ---------------------------------------------------------------- poses
def _tweak_base(P):
    for n in P:
        P[n]["sword"] = 0.0
    for n in ("atkA_strike", "atkB_strike", "heavy_strike", "cast_release"):
        if n in P:
            P[n]["flash"] = True
            P[n]["dx"] = P[n].get("dx", 0) - 0.6
    for n in P:
        P[n]["arc"] = None
    for n in ("block", "victory", "jump", "apex"):
        if n in P:
            P[n]["sword"] = -90.0
    for n in ("hurt0", "hurt1", "dead0", "dead1", "wall", "respawn0", "respawn1"):
        if n in P:
            P[n]["two_hand"] = False
            P[n]["sword"] = 30.0


def _render(p, team):
    if H.HERO is None:
        H.HERO = sys.modules["__main__"].HERO
    return H.render(p, team)


def frame_override(name, P, team):
    if name.startswith("roll"):
        return None
    if name == "dead2":
        base = _render(H.pose(ffoot=S(22, 39), bfoot=S(16, 39), fhand=S(23, 30), bhand=S(14, 30),
                              sword=90.0, blen=6.0, glow=0.0, hurt=True, two_hand=False), team)
        img = np.array(H.recenter(base.transpose(Image.Transpose.ROTATE_90)))
        img[:, CELL - 1] = (0, 0, 0, 0)
        return Image.fromarray(img, "RGBA")
    img = np.array(_render(P[name], team).convert("RGBA"))
    a = img[:, :, 3] > 0
    pad = np.pad(a, 1)
    nb = pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]
    img[a & ~nb] = (0, 0, 0, 0)
    return Image.fromarray(img, "RGBA")

def _coreo(P):
    """Disparo do Danyel: mira firme na antecipacao e recuo forte no tiro."""
    for n, dxx, ln in (("atkA_antic", 0.6, -0.6), ("atkB_antic", 0.6, -0.6), ("heavy_antic", 0.8, -0.8),
                       ("atkA_smear", -0.8, 0.4), ("atkB_smear", -0.8, 0.4), ("heavy_smear", -1.0, 0.6)):
        if n in P:
            P[n]["dx"] = P[n].get("dx", 0) + dxx
            P[n]["lean"] = ln
            P[n]["sword"] = 0.0
            P[n]["arc"] = None
    for n in ("atkA_smear", "atkB_smear", "heavy_smear"):
        if n in P:
            P[n]["flash"] = True


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)
