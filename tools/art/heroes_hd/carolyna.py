"""Carolyna, "Lança do Vento" (lanceira ágil), no padrão HD.

Marcas: rabo de cavalo preto preso por faixa rosa, rosto de perfil desenhado pixel a pixel
(pele clara, sem blush), ombreira prateada, roupa roxo-escura e lança longa com fita rosa.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hero_hd as H  # noqa: E402
from hero_hd import (Part, PixelPart, deco, band, capsule_pts, ellipse_pts, ik, C, S, CELL,  # noqa: E402
                     snap_dir, line_pt, light_offset, inside, rnd)

RIM_STEEL = C("#8A91A3")
RIM_CAPE = C("#C23A78")
BLADE_OUT = C("#4A2E3A")
EYE_LEAK = C("#F06AA6")
SLASH_WHITE = (255, 240, 248)
SLASH_LIGHT = (255, 179, 212)
SLASH_MID = (240, 106, 166)

# ---------------------------------------------------------------- paleta
_SKIN = ["#5A3428", "#A0684E", "#D29A78", "#F2C4A0", "#F2C4A0"]
_HAIR = ["#0F0A12", "#211A2A", "#352A42", "#544468"]
_PINK = ["#7A1E48", "#C23A78", "#F06AA6", "#FFB3D4"]
_CLOTH = ["#1E1030", "#3A2050", "#5A3478", "#8052A4", "#A276C6"]
_SILVER = ["#4A4F5E", "#8A91A3", "#C4CAD6", "#F0F3F8", "#F0F3F8"]
_BOOT = ["#24141A", "#46262E", "#6E3E42", "#96605A", "#96605A"]
_WOOD = ["#3A2414", "#6B4528", "#8E5E36"]
_TIP = ["#8A91A3", "#C4CAD6", "#F0F3F8", "#FFFFFF"]

R = {k: [C(h) for h in v] for k, v in (
    ("skin", _SKIN), ("hairr", _HAIR), ("pink", _PINK), ("cloth", _CLOTH),
    ("silver", _SILVER), ("boots", _BOOT))}
SKIN, HAIR, PINK, CLOTH, SILVER = R["skin"], R["hairr"], R["pink"], R["cloth"], R["silver"]
WOOD = [C(h) for h in _WOOD]
TIP = [C(h) for h in _TIP]
EYE_DARK = C("#1A0E22")
WEAPON_COLORS = {tuple(c) for c in WOOD + TIP} | {tuple(PINK[2]), tuple(PINK[3])}


def extra_ramps(team):
    return dict(R)


# ---------------------------------------------------------------- lança
def _spear_geom(fh, deg, blen):
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    n = max(6, rnd((blen + 6.0) * major))
    h = (rnd(fh[0]), rnd(fh[1]))
    while n > 6:
        if inside(line_pt(h, d, n + 4), 1):
            break
        n -= 1
    return h, d, n


def spear_px(fh, deg, blen, ctx):
    """Haste de 1 px (com luz), cabo atrás da mão, fita rosa e ponta de aço de 4 px."""
    h, d, n = _spear_geom(fh, deg, blen)
    o = light_offset(d)
    px = {}
    back = 6
    for i in range(-back, n + 1):
        q = line_pt(h, d, i)
        if inside(q):
            px[(q[1], q[0])] = WOOD[1] if i > -back else WOOD[0]
    # luz na haste só no trecho da frente (fica fina e legivel)
    for i in range(1, n - 2, 2):
        q = line_pt(h, d, i)
        q2 = (q[0] + o[0], q[1] + o[1])
        if inside(q2) and (q2[1], q2[0]) not in px:
            pass
    # fita rosa logo abaixo da ponta (2 px na haste + 2 px soltos ao vento, para tras)
    for i in (n - 1, n):
        q = line_pt(h, d, i)
        if inside(q):
            px[(q[1], q[0])] = PINK[2]
    q = line_pt(h, d, n - 1)
    for k, col in ((1, PINK[3]), (2, PINK[1])):
        r = (q[0] - k, q[1] + (1 if k == 2 else 0))
        if inside(r):
            px[(r[1], r[0])] = col
    # ponta: triangulo solido de 4 px (largo na base, fino na ponta)
    diag = d[0] != 0 and d[1] != 0
    pd = (-d[1], d[0])
    for i, col in ((n + 1, TIP[1]), (n + 2, TIP[2]), (n + 3, TIP[3]), (n + 4, TIP[2])):
        q = line_pt(h, d, i)
        if inside(q):
            px[(q[1], q[0])] = col
    for i in (n + 1, n + 2):
        q = line_pt(h, d, i)
        if diag:
            side = [((q[0] + d[0], q[1]), TIP[2]), ((q[0], q[1] + d[1]), TIP[0])]
        else:
            side = [((q[0] + pd[0], q[1] + pd[1]), TIP[2]), ((q[0] - pd[0], q[1] - pd[1]), TIP[0])] if i == n + 1 else []
        for r, col in side:
            if inside(r):
                px[(r[1], r[0])] = col
    end = line_pt(h, d, n + 4)
    ctx["blade_px"] = set()
    ctx["hand"] = h
    ctx["blade_len"] = math.hypot(end[0] - h[0], end[1] - h[1])
    return px


# ---------------------------------------------------------------- cabelo e rosto
def _disk(px, cx, cy, r, col):
    for y in range(int(cy - r - 1), int(cy + r + 2)):
        for x in range(int(cx - r - 1), int(cx + r + 2)):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r and inside((x, y)):
                px[(y, x)] = col


def _hairback_fn(hx, hy, sway):
    """Calota de cabelo atrás da cabeça e rabo de cavalo que balança."""
    def fn(ctx):
        px = {}
        # rabo: sai do alto/atrás da cabeça e cai para trás em curva
        pts = []
        for k in range(9):
            t = k / 8
            x = hx - 2.6 - t * (3.4 + sway * 1.6)
            y = hy - 3.4 + t * 6.2 - math.sin(t * math.pi) * 1.4
            pts.append((x, y, 1.55 - t * 0.75))
        for x, y, r in pts:
            _disk(px, x, y, r, HAIR[1])
        for x, y, r in pts[1:-1]:          # brilho no lado de cima do rabo
            q = (rnd(x - 0.3), rnd(y - r + 0.3))
            if (q[1], q[0]) in px:
                px[(q[1], q[0])] = HAIR[2]
        return px
    return fn


# cabeça de perfil (para a direita), 9x8 px, desenhada à mão.
# r/p/P faixa rosa, k/h/s cabelo, b sobrancelha, e olho, S/m/d pele (luz/meio/sombra), n nariz
_HEAD = (
    "..rpPpp..",
    ".rkhshhk.",
    "kkhhhhhk.",
    "kkkkkkkS.",
    "kkkdmbSS.",
    "kkkdmeSSn",
    ".kkdmSmd.",
    "..k.dmm..",
)


def _head_fn(hx, hy, hurt):
    pal = {"r": PINK[1], "p": PINK[2], "P": PINK[3], "k": HAIR[1], "h": HAIR[2], "s": HAIR[3],
           "b": HAIR[0], "e": EYE_DARK, "S": SKIN[3], "m": SKIN[2], "d": SKIN[1], "n": SKIN[3]}
    if hurt:
        pal["e"] = SKIN[1]
        pal["b"] = SKIN[2]

    def fn(ctx):
        px = {}
        x0, y0 = rnd(hx - 4.0), rnd(hy - 4.4)
        for j, row in enumerate(_HEAD):
            for i, ch in enumerate(row):
                if ch != "." and inside((x0 + i, y0 + j)):
                    px[(y0 + j, x0 + i)] = pal[ch]
        if hurt and inside((x0 + 4, y0 + 5)):
            px[(y0 + 5, x0 + 4)] = EYE_DARK      # olho fechado: traço de 2 px
            px[(y0 + 5, x0 + 5)] = EYE_DARK
        return px
    return fn


# ---------------------------------------------------------------- peças
def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.0, shy + 0.9), (shx - 2.0, shy + 0.9)
    hx = shx + 0.4 + p["head"][0] * 0.8
    hy = shy - 3.5 + p["head"][1] * 0.8
    sway = p.get("cape", 0.5)
    parts = []

    parts.append((PixelPart("hairback", _hairback_fn(hx, hy, sway)), 0))

    # braço de trás
    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("cloth", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.25, 1.05))
    barm.poly(capsule_pts(belb, bh, 1.05, 1.1))
    parts.append((barm, 2.2))
    bhand = Part("skin", back=True, name="bhand")
    bhand.poly(ellipse_pts(bh[0], bh[1], 1.25, 1.2))
    parts.append((bhand, 2.0))

    # pernas
    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.0, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("cloth", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.5, 1.25))
    parts.append((bleg, 2.6))
    bboot = Part("boots", back=True, name="bboot")
    bboot.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.25, 1.1))
    bboot.poly([(bf[0] - 1.4, bf[1] - 1.9), (bf[0] + 1.7, bf[1] - 1.3),
                (bf[0] + 2.8, bf[1] + 0.4), (bf[0] - 1.5, bf[1] + 0.4)])
    parts.append((bboot, 2.2))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.0, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("cloth", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.6, 1.35))
    parts.append((fleg, 2.8))
    fboot = Part("boots", sep=True, name="fboot")
    fboot.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.35, 1.15))
    fboot.poly([(ff[0] - 1.5, ff[1] - 2.0), (ff[0] + 1.8, ff[1] - 1.4),
                (ff[0] + 3.0, ff[1] + 0.4), (ff[0] - 1.6, ff[1] + 0.4)])
    parts.append((fboot, 2.4))
    ank = (ff[0], ff[1] - 1.2)
    parts.append(band("bootcuff", "fboot", fkn, ank, 0.12, 1.6, [SILVER[1], SILVER[2], SILVER[3]]))
    parts.append(band("bootlace", "fboot", fkn, ank, 0.75, 1.5, [PINK[1], PINK[2]]))
    parts.append(band("garter", "fleg", fhip, fkn, 0.7, 1.6, [PINK[0], PINK[1]]))

    # tronco justo + saia curta
    torso = Part("cloth", big=True, name="torso")
    torso.poly([(bsh[0] - 1.2, shy - 0.2), (fsh[0] + 1.2, shy - 0.3),
                (fsh[0] + 1.3, shy + 2.6), (hipx + 1.7, hipy - 1.6),
                (hipx + 3.1, hipy + 2.4), (hipx + 0.4, hipy + 2.0),
                (hipx - 2.8, hipy + 2.4), (hipx - 1.9, hipy - 1.6),
                (bsh[0] - 1.3, shy + 2.8)])
    torso.paint([(shx - 0.2, shy + 0.2), (fsh[0] + 1.2, shy + 0.1),
                 (fsh[0] + 1.3, shy + 2.4), (hipx + 1.4, hipy - 1.8),
                 (shx - 0.4, hipy - 2.6)], 3)
    parts.append((torso, 5.6))

    # debrum rosa na saia, costura e fecho do colete
    hem = [(hipx + k, hipy + 2.2, PINK[1] if k < 1 else PINK[2]) for k in range(-3, 4)] + \
          [(hipx + k, hipy + 1.4, CLOTH[1]) for k in (-1, 1)]
    parts.append(deco("skirthem", "torso", hem))
    parts.append(deco("vest", "torso", [(shx + 0.6, shy + y, SILVER[2]) for y in (2.0, 4.0)]
                      + [(shx - 0.4, shy + y, CLOTH[1]) for y in (1.4, 2.4, 3.4, 4.4)]
                      + [(shx + 1.6, shy + 1.2, PINK[2]), (shx + 0.6, shy + 1.0, PINK[2])]))

    # faixa da cintura na cor da equipe, com ponta solta atrás
    sash = Part("team", flat=2, name="sash")
    sash.poly([(hipx - 2.1, hipy - 1.9), (hipx + 2.0, hipy - 1.9),
               (hipx + 2.1, hipy - 0.7), (hipx - 2.2, hipy - 0.7)])
    sash.poly([(hipx - 2.0, hipy - 1.2), (hipx - 3.0 - sway * 0.6, hipy + 1.4),
               (hipx - 2.2, hipy + 1.2)])
    sash.paint([(hipx - 2.0, hipy - 1.85), (hipx + 2.0, hipy - 1.85),
                (hipx + 2.0, hipy - 1.45), (hipx - 2.0, hipy - 1.45)], 3)
    parts.append((sash, 2.2))

    # gola rosa (detalhe do original)
    collar = Part("pink", flat=2, name="collar")
    collar.poly([(hx - 1.8, shy - 0.9), (hx + 2.2, shy - 0.9),
                 (hx + 1.8, shy + 0.3), (hx - 1.5, shy + 0.3)])
    parts.append((collar, 2.0))

    # cabeça (molde pixel a pixel)
    parts.append((PixelPart("head", _head_fn(hx, hy, p["hurt"])), 0))

    # braço da frente + ombreira prateada grande
    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("cloth", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.3, 1.1))
    farm.poly(capsule_pts(felb, fh, 1.1, 1.2))
    parts.append((farm, 2.4))
    paul = Part("silver", sep=True, maxlv=2, name="paul")
    paul.poly(ellipse_pts(fsh[0] - 0.4, fsh[1] + 0.3, 2.1, 1.5, cut=1.0))
    parts.append((paul, 4.0))
    parts.append(deco("paultrim", "paul", [(fsh[0] - 0.4 + k, fsh[1] + 1.1, SILVER[0] if k < 0 else PINK[1]) for k in (-2, -1, 0, 1, 2)]
                      + [(fsh[0] - 0.2, fsh[1] - 0.2, PINK[2])]))
    bracer = Part("silver", flat=2, name="bracer")
    bc = (felb[0] + (fh[0] - felb[0]) * 0.6, felb[1] + (fh[1] - felb[1]) * 0.6)
    bracer.poly(ellipse_pts(bc[0], bc[1], 1.35, 1.3))
    parts.append((bracer, 1.6))

    fhand = Part("skin", name="fhand")
    fhand.poly(ellipse_pts(fh[0], fh[1], 1.3, 1.25))
    spear = (PixelPart("spear", lambda ctx: spear_px(fh, p["sword"], p["blen"], ctx)), 0)
    d = snap_dir(p["sword"])
    if d[0] < 0 and d[1] <= 0:
        parts.insert(1, spear)
        parts.append((fhand, 2.2))
    else:
        parts.append(spear)
        parts.append((fhand, 2.2))

    if p["guard"]:
        def guard_fn(ctx):
            px = {}
            for k in range(-4, 5):
                q = (rnd(fh[0] + 3.2), rnd(fh[1] + k))
                if inside(q):
                    px[(q[1], q[0])] = PINK[3] if abs(k) < 3 else PINK[2]
            return px
        parts.append((PixelPart("wind_guard", guard_fn), 0))

    return parts, rnd(hipy)


# ---------------------------------------------------------------- poses
def _tweak_base(P):
    """Lança: diagonal para cima no repouso, horizontal nas estocadas."""
    angle = {"idle0": -62.0, "idle1": -62.0, "idle2": -62.0, "idle3": -62.0,
             "atkA_wind": -170.0, "atkA_strike": 0.0, "atkA_follow": 0.0, "atkA_recover": -30.0,
             "atkB_wind": -160.0, "atkB_strike": 0.0, "atkB_follow": 5.0, "atkB_recover": -35.0,
             "block": -90.0, "victory": -90.0, "jump": -55.0, "apex": -50.0, "fall": -45.0}
    for n in ("run0", "run1", "run2", "run3", "run4", "run5", "runstart"):
        angle[n] = -20.0
    for n, a in angle.items():
        if n in P:
            P[n]["sword"] = a
    for n in ("atkA_strike", "atkB_strike"):
        if n in P:
            P[n]["arc"] = (-12.0, 12.0, 0.8)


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
    img = np.array(_render(P[name], team).convert("RGBA"))
    a = img[:, :, 3] > 0
    pad = np.pad(a, 1)
    nb = pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]
    img[a & ~nb] = (0, 0, 0, 0)          # pixel solto (ponta do rastro na borda)
    return Image.fromarray(img, "RGBA")

def _coreo(P):
    """Golpes da Carolyna: estocada longa com as duas maos e varrida baixa."""
    R = H.restyle
    R(P, "atkA_antic", lean=-1.6, fhand=(15.4, 22.0), bhand=(11.0, 22.6), sword=-5.0)
    R(P, "atkA_wind", lean=-1.0, fhand=(16.6, 22.0), bhand=(12.0, 22.6), sword=0.0)
    R(P, "atkA_smear", lean=2.4, dx=-2.4, fhand=(22.6, 21.4), bhand=(17.6, 21.8), sword=0.0, arc=(-10.0, 0.0, 0.5))
    R(P, "atkA_strike", lean=3.4, dx=-3.4, ffoot=(25.4, 31.0), bfoot=(9.4, 31.0), fhand=(25.6, 21.0), bhand=(20.6, 21.4), sword=0.0,
      arc=(-12.0, 3.0, 0.8))
    R(P, "atkA_follow", lean=2.4, fhand=(24.0, 22.0), bhand=(19.4, 22.4), sword=4.0)
    R(P, "atkB_antic", lean=-1.0, bob=2, crouch=2, fhand=(14.6, 24.0), sword=150.0)
    R(P, "atkB_smear", lean=1.6, bob=2, crouch=2, fhand=(20.6, 26.0), sword=60.0, arc=(150.0, 60.0, 0.9))
    R(P, "atkB_strike", lean=2.2, bob=3, crouch=3, fhand=(23.6, 26.4), sword=25.0, arc=(140.0, 25.0, 1.0))
    R(P, "atkB_follow", lean=1.6, bob=2, crouch=2, fhand=(23.0, 24.0), sword=-10.0)


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(15.6, 18.6), bhand=(11.4, 19.6), sword=-20.0)
    R(P, "air_slash", fhand=(24.6, 24.0), bhand=(19.6, 22.6), sword=38.0, arc=(5.0, 38.0, 0.6))
    R(P, "air_follow", fhand=(23.4, 25.4), bhand=(18.6, 24.0), sword=45.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
