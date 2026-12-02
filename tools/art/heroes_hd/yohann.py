"""Yohann — "Arauto do Inverno" (mago do gelo).

Modulo do heroi para tools/art/hero_hd.py. Usa o mesmo esqueleto de poses e a mesma
geometria de corpo do Elyel (quadril/ombros/cabeca), trocando a identidade:

  * black power grande e redondo, mais largo que a cabeca (~11-12 px);
  * rosto de perfil com olho escuro e boca discreta;
  * casaco azul-marinho longo (ate a canela), gola alta e faixa/cachecol da equipe;
  * cajado de madeira mais alto que o corpo, cristal de gelo ciano no topo;
  * bolinha de gelo na mao de tras nos quadros cast_*.

O cajado substitui a espada: escrevemos a propria funcao de arma (staff_px) e usamos
p["sword"] como angulo, p["blen"] como comprimento. O resto do pipeline (render,
slash_arc, contorno, recenter dos rolls) e o do gerador.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))   # pasta tools/art
import hero_hd as H
from hero_hd import (Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL, SS,
                     TEAM, RAMPS, deco, band, snap_dir, line_pt, light_offset, inside, rnd)

# cores que o render usa no lugar do violeta do Elyel
RIM_STEEL = C("#2E6FA8")          # azul-gelo nas costas/topo do casaco
RIM_CAPE = C("#2E6FA8")
BLADE_OUT = C("#2E6FA8")          # contorno do cristal/cajado (nunca preto)
EYE_LEAK = C("#9BE8FF")           # brilho gelido vazando pelo contorno do olho
SLASH_WHITE = (235, 252, 255)
SLASH_LIGHT = (155, 232, 255)
SLASH_MID = (79, 195, 247)

# ---------------------------------------------------------------- paleta
_SKIN = ["#2A1712", "#4A2A1E", "#6B3F2B", "#8A5638", "#A8704A"]
_HAIR = ["#120C10", "#241A20", "#3A2A32", "#5A434C"]
_COAT = ["#0A0E2A", "#141C48", "#202E6C", "#304A9C", "#5478D0"]
_FUR = ["#6E86B0", "#A8C0DC", "#DCEAF6", "#FFFFFF"]
_MANTLE = ["#0A0820", "#18123C", "#2A1F5C", "#40307E"]
_GOLD = ["#7A5322", "#B98830", "#E5BC57", "#FFE7A1"]
_ICE = ["#3FA7D6", "#7FD4F0", "#C8F2FF"]
_WOOD = ["#3A2414", "#5C3A20", "#7E5430", "#A0703F"]
_CRYS = ["#4FC3F7", "#9BE8FF", "#E6FBFF", "#FFFFFF"]
_BOOT = ["#1E1A30", "#3A2A24", "#5E4230", "#86603E"]

R = {k: [C(h) for h in v] for k, v in (
    ("skin", _SKIN), ("hair", _HAIR), ("coat", _COAT), ("ice", _ICE),
    ("wood", _WOOD), ("crystal", _CRYS), ("boots", _BOOT), ("fur", _FUR), ("mantle", _MANTLE), ("goldy", _GOLD))}
FUR, GOLD = R["fur"], R["goldy"]

SKIN, HAIR, COAT, ICE, WOOD, CRYS, BOOT = (R["skin"], R["hair"], R["coat"], R["ice"],
                                           R["wood"], R["crystal"], R["boots"])

# cores que pertencem a arma (o check ignora no bbox do corpo)
GLOW = C("#9BE8FF", 120)
WEAPON_COLORS = {tuple(c) for c in WOOD + CRYS} | {tuple(GLOW), tuple(ICE[2])}
EYE_DARK = C("#0B0912")            # mesma cor do contorno: olho nao gasta tom novo


def extra_ramps(team):
    return dict(R)


# ---------------------------------------------------------------- arma (cajado)
_CRYSTAL = {
    (0, -3): CRYS[3],
    (-1, -2): CRYS[0], (0, -2): CRYS[2], (1, -2): CRYS[3],
    (-2, -1): CRYS[0], (-1, -1): CRYS[1], (0, -1): CRYS[2], (1, -1): CRYS[3], (2, -1): CRYS[2],
    (-2, 0): CRYS[0], (-1, 0): CRYS[1], (0, 0): CRYS[3], (1, 0): CRYS[2], (2, 0): CRYS[1],
    (-2, 1): CRYS[0], (-1, 1): CRYS[0], (0, 1): CRYS[1], (1, 1): CRYS[2], (2, 1): CRYS[1],
    (-1, 2): CRYS[0], (0, 2): CRYS[1], (1, 2): CRYS[1],
    (0, 3): CRYS[0],
}

for _x, _y, _c in ((-3, -2, 3), (-3, -1, 2), (-3, 0, 1), (-3, 1, 1), (-2, 2, 1), (3, -2, 3), (3, -1, 3), (3, 0, 2), (3, 1, 2), (2, 2, 2), (-1, 3, 1), (1, 3, 2)):
    _CRYSTAL[(_x, _y)] = GOLD[_c]
_CRYSTAL_RING = set()
for _dx, _dy in _CRYSTAL:
    for _ox, _oy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
        _CRYSTAL_RING.add((_dx + _ox, _dy + _oy))
_CRYSTAL_RING -= set(_CRYSTAL)

_SPARKS = ((-4, 0, CRYS[1]), (4, -1, CRYS[3]), (2, -4, CRYS[2]))


def _staff_geom(fh, deg, blen):
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    n = max(3, rnd(blen * major))
    h = (rnd(fh[0]), rnd(fh[1]))
    ext = [(dx, dy) for dx in range(-4, 5) for dy in range(-4, 5)]
    while n > 3:
        c = line_pt(h, d, n + 1)
        if all(inside((c[0] + dx, c[1] + dy)) for dx, dy in ext):
            break
        n -= 1
    return h, d, n, line_pt(h, d, n + 1)


def _old_blade_len(fh, deg, blen):
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    n = max(6, rnd(blen * major))
    h = (rnd(fh[0]), rnd(fh[1]))
    while n > 6:
        if inside(line_pt(h, d, n + 1), 1):
            break
        n -= 1
    c = line_pt(h, d, n + 1)
    return math.hypot(c[0] - h[0], c[1] - h[1])


def staff_px(fh, deg, blen, ctx, boost=False):
    """Cajado de madeira lisa de 2 px, braçadeira prateada e cristal de gelo de 5x7."""
    h, d, n, c = _staff_geom(fh, deg, blen)
    o = light_offset(d)
    px = {}
    for i in range(1, n + 1):
        q = line_pt(h, d, i)
        if inside(q):
            px[(q[1], q[0])] = WOOD[1]
        q2 = (q[0] + o[0], q[1] + o[1])
        if inside(q2):
            px[(q2[1], q2[0])] = WOOD[3]
    for i in (n - 3, n - 4):
        if i < 1:
            continue
        q = line_pt(h, d, i)
        for qq in (q, (q[0] + o[0], q[1] + o[1])):
            if inside(qq):
                px[(qq[1], qq[0])] = GOLD[2] if i == n - 3 else ICE[1]
    for (dx, dy), col in _CRYSTAL.items():
        q = (c[0] + dx, c[1] + dy)
        if inside(q):
            px[(q[1], q[0])] = col
    if boost:
        q = (c[0] + 2, c[1] - 1)
        if inside(q):
            px[(q[1], q[0])] = CRYS[3]
    ctx["blade_px"] = set(px)
    ctx["hand"] = h
    ctx["blade_len"] = max(math.hypot(c[0] - h[0], c[1] - h[1]), _old_blade_len(fh, deg, blen))
    return px


# ---------------------------------------------------------------- rim do casaco
def _rim_fn(ctx, hip_y):
    occ = ctx["occ"]
    union = np.zeros((CELL, CELL), bool)
    for m in occ.values():
        union |= m
    coat = np.zeros((CELL, CELL), bool)
    for nm in ("coat", "collar", "farm", "barm"):
        if nm in occ:
            coat |= occ[nm]
    px = {}
    for y in range(0, min(CELL, int(hip_y) + 1)):
        for x in range(CELL):
            if not coat[y, x]:
                continue
            back = x == 0 or not union[y, x - 1]
            top = y == 0 or not union[y - 1, x]
            if back or (top and (x == 0 or not union[y - 1, x - 1])):
                px[(y, x)] = RIM_STEEL
    return px


_HAIR_TONES = {"0": HAIR[2], "1": HAIR[2], "2": HAIR[2], "3": HAIR[3]}

_HAIR_ROWS = {
    -8: "    12332    ",
    -7: " 011223332   ",
    -6: " 00112223321 ",
    -5: "001122233322 ",
    -4: " 01122233322 ",
    -3: " 01122223322 ",
    -2: " 01122222322 ",
    -1: " 00112222221 ",
     0: " 00111222211 ",
     1: "  0011222211 ",
}

_FRONT_CURLS = {
    -5: ((-4, 2), (-3, 3), (-2, 3), (-1, 2), (0, 3), (1, 3), (2, 2), (3, 1)),
    -4: ((-5, 1), (-4, 2), (-3, 2), (-2, 3), (-1, 3), (0, 2), (1, 3), (2, 3), (3, 2), (4, 1)),
    -3: ((-5, 0), (-4, 1), (-3, 2), (-2, 2), (-1, 1), (0, 2), (1, 1)),
    -2: ((-6, 0), (-5, 1), (-4, 2), (-3, 1)),
    -1: ((-6, 0), (-5, 1), (-4, 1), (-3, 0)),
     0: ((-5, 0), (-4, 1)),
     1: ((-5, 0), (-4, 0)),
}


# black power: nuvem redonda quase preta, borda com calombos de cachos
AFRO = [C("#0B0809"), C("#15101A"), C("#211A26"), C("#33293A")]


def _afro_mask(hx, hy):
    import math
    cx, cy = hx - 1.0, hy - 2.1
    rx, ry = 7.1, 5.3
    out = {}
    for y in range(int(cy - ry - 2), int(cy + ry + 3)):
        for x in range(int(cx - rx - 2), int(cx + rx + 3)):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            ang = math.atan2(dy, dx)
            bump = 1.0 + 0.075 * math.cos(9 * ang + 0.6)
            d = math.hypot(dx, dy) / bump
            if d <= 1.0 and y >= 0:
                out[(x, y)] = (d, dx, dy)
    return out


def _hairback_fn(hx, hy):
    def fn(ctx):
        px = {}
        m = _afro_mask(hx, hy)
        for (x, y), (d, dx, dy) in m.items():
            if not inside((x, y)):
                continue
            lit = dx * 0.45 - dy * 0.89          # para a luz (cima/frente)
            edge = any((x + ox, y + oy) not in m for ox, oy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            curl = ((x * 3 + y * 5) % 7) in (0, 3)   # textura de cachos
            if edge:
                c = AFRO[0]
            elif lit > 0.55 and d > 0.45 and d < 0.92 and curl:
                c = AFRO[3]
            elif lit > 0.05:
                c = AFRO[2] if not curl else AFRO[1]
            else:
                c = AFRO[1] if not curl else AFRO[0]
            px[(y, x)] = c
        return px
    return fn


def _curls_fn(hx, hy):
    def fn(ctx):
        px = {}
        # linha do cabelo sobre a testa (2 calombos)
        for dx, dy, t in ((0, -3, 1), (1, -3, 2), (2, -3, 1), (-1, -3, 1), (-1, -2, 0), (0, -2, 1)):
            q = (rnd(hx + dx), rnd(hy + dy))
            if inside(q):
                px[(q[1], q[0])] = AFRO[t]
        return px
    return fn


# ---------------------------------------------------------------- pecas
def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.3, shy + 0.9), (shx - 2.2, shy + 0.9)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    hem = min(29.2, hipy + 6.6)
    parts = []

    # ---------- manto de arquimago (capa longa, forro da equipe na barra) ----------
    sw = p["cape"] * 0.8
    bot = min(30.0, hipy + 7.0)
    cape = Part("mantle", big=True, deep=True, name="cape")
    cape.poly([(bsh[0] - 0.4, shy - 0.4), (fsh[0] - 0.6, shy - 0.2), (hipx + 0.6, bot - 1.0),
               (hipx - 2.4 - sw * 0.9, bot + 0.2), (hipx - 4.0 - sw * 1.2, bot - 1.0), (hipx - 5.2 - sw * 1.5, bot + 0.4),
               (hipx - 6.6 - sw * 1.9, bot - 1.8), (bsh[0] - 3.4 - sw * 0.9, shy + 4.0), (bsh[0] - 2.2, shy + 0.8)])
    cape.paint([(hipx - 2.4 - sw * 0.9, bot + 0.2), (hipx - 4.0 - sw * 1.2, bot - 1.0), (hipx - 5.2 - sw * 1.5, bot + 0.4),
                (hipx - 6.6 - sw * 1.9, bot - 1.8), (hipx - 6.4 - sw * 1.85, bot - 3.2), (hipx - 5.2 - sw * 1.5, bot - 1.0),
                (hipx - 4.0 - sw * 1.2, bot - 2.4), (hipx - 2.2 - sw * 0.9, bot - 1.2)], 9)
    parts.append((cape, 6.0))
    parts.append(deco("stars", "cape", [(hipx - 3.2 - sw, hipy - 1.0, ICE[1]), (hipx - 4.6 - sw * 1.3, hipy + 2.0, ICE[2]),
                                        (hipx - 2.8 - sw, hipy + 3.6, ICE[0]), (bsh[0] - 2.4, shy + 4.6, ICE[0])]))

    # ---------- braco de tras (manga do casaco + mao de pele) ----------
    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("coat", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.45, 1.2))
    barm.poly(capsule_pts(belb, bh, 1.2, 1.3))
    parts.append((barm, 2.4))
    bcuff = Part("ice", back=True, flat=1, name="bcuff")
    bc = (belb[0] + (bh[0] - belb[0]) * 0.82, belb[1] + (bh[1] - belb[1]) * 0.82)
    bcuff.poly(ellipse_pts(bc[0], bc[1], 1.5, 1.35))
    parts.append((bcuff, 1.6))
    bhand = Part("skin", back=True, name="bhand")
    bhand.poly(ellipse_pts(bh[0], bh[1], 1.4, 1.3))
    parts.append((bhand, 2.2))

    # ---------- pernas/botas (atras do casaco) ----------
    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("coat", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.7, 1.5))
    parts.append((bleg, 2.8))
    bfoot = Part("boots", back=True, name="bfoot")
    bfoot.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.4, 1.25))
    bfoot.poly([(bf[0] - 1.6, bf[1] - 2.0), (bf[0] + 1.8, bf[1] - 1.4),
                (bf[0] + 3.0, bf[1] + 0.4), (bf[0] - 1.7, bf[1] + 0.4)])
    parts.append((bfoot, 2.4))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("coat", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.8, 1.55))
    parts.append((fleg, 3.0))
    fboot = Part("boots", sep=True, name="fboot")
    fboot.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.5, 1.3))
    fboot.poly([(ff[0] - 1.7, ff[1] - 2.1), (ff[0] + 1.9, ff[1] - 1.5),
                (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.8, ff[1] + 0.4)])
    parts.append((fboot, 2.6))
    parts.append(band("bootcuff", "fboot", fkn, (ff[0], ff[1] - 1.2), 0.3, 1.7, [SKIN[1], ICE[0], ICE[1]]))
    parts.append(band("bootstrap", "fboot", fkn, (ff[0], ff[1] - 1.2), 0.85, 1.6, [SKIN[0], SKIN[1]]))

    # ---------- casaco longo (tronco + saia ate a canela) ----------
    coat = Part("coat", big=True, deep=True, maxlv=3, name="coat")
    coat.poly([(bsh[0] - 1.5, shy - 0.2), (fsh[0] + 1.6, shy - 0.3),
               (fsh[0] + 1.9, shy + 2.4), (hipx + 2.4, hipy - 0.8),
               (hipx + 3.9, hem), (hipx + 2.3, hem + 0.5),
               (hipx + 0.3, hem - 0.1), (hipx - 1.9, hem + 0.5),
               (hipx - 3.9, hem), (hipx - 2.5, hipy - 0.8),
               (bsh[0] - 1.7, shy + 2.6)])
    # plano de luz do peito
    coat.paint([(shx - 0.4, shy + 0.2), (fsh[0] + 1.7, shy + 0.1),
                (fsh[0] + 2.0, shy + 2.4), (hipx + 1.9, hipy - 1.2),
                (shx - 0.8, hipy - 2.4)], 3)
    # abertura frontal escura
    coat.paint([(hipx - 0.35, hipy - 0.4), (hipx + 0.35, hipy - 0.4),
                (hipx + 0.7, hem), (hipx - 0.7, hem)], 1)
    parts.append((coat, 6.6))

    # barra de gelo na saia, botoes de prata e runa na frente
    hemdots = []
    for k in range(-4, 5):
        hemdots.append((hipx + k, hem - 0.2, ICE[0] if k < 1 else ICE[1]))
        if k % 2 == 0:
            hemdots.append((hipx + k, hem - 1.2, COAT[4]))
    parts.append(deco("hemtrim", "coat", hemdots))
    parts.append(deco("buttons", "coat", [(shx + 0.8, shy + y, ICE[2]) for y in (2.2, 4.2)]
                      + [(shx - 0.2, shy + y, COAT[1]) for y in (1.2, 2.2, 3.2, 4.2)]
                      + [(shx - 1.2 + k, hipy - 4.0, GOLD[1 if k < 2 else 2]) for k in range(0, 4)]))
    stole = []
    for k in range(0, 9):
        y = hipy - 1.6 + k
        if y > hem - 0.8:
            break
        stole += [(hipx + 0.6, y, GOLD[1]), (hipx + 1.6, y, TEAM[team][3]), (hipx + 2.6, y, TEAM[team][2]), (hipx + 3.6, y, GOLD[2])]
    parts.append(deco("stole", "coat", stole))
    parts.append(deco("rune", "coat", [(hipx + 1.6, hipy + 2.2, ICE[2]), (hipx + 2.6, hipy + 3.2, ICE[2]), (hipx + 1.6, hipy + 4.2, ICE[2])]))

    # gola alta
    collar = Part("coat", name="collar")
    collar.poly([(hx - 3.0, shy - 1.9), (hx + 3.1, shy - 1.9),
                 (hx + 2.7, shy + 0.7), (hx - 2.7, shy + 0.7)])
    parts.append((collar, 3.0))
    trim = Part("ice", flat=2, name="collar_trim")
    trim.poly([(hx - 3.1, shy - 2.0), (hx + 3.2, shy - 2.0),
               (hx + 2.9, shy - 1.35), (hx - 2.9, shy - 1.35)])
    parts.append((trim, 1.0))

    # ---------- cabelo black power (volume de tras) ----------
    parts.append((PixelPart("hairback", _hairback_fn(hx, hy)), 0))

    # ---------- rosto ----------
    face = Part("skin", name="face")
    face.poly(ellipse_pts(hx + 0.7, hy + 0.55, 2.9, 3.35))
    face.paint([(hx + 0.6, hy - 2.1), (hx + 2.5, hy - 1.5),
                (hx + 2.4, hy + 0.4), (hx + 0.9, hy + 0.3)], 3)
    parts.append((face, 4.0))

    # cachos da frente
    parts.append((PixelPart("hairfront", _curls_fn(hx, hy)), 0))

    def crown_fn(ctx):
        px = {}
        cx, cy = rnd(hx), rnd(hy - 2.6)
        for k in range(-4, 5):                           # tiara dourada
            px[(cy, cx + k)] = GOLD[1 if k < -2 else 2 if k < 2 else 3]
        for k, tall in ((-4, 2), (-1, 3), (2, 4)):       # pontas de gelo
            for j in range(1, tall + 1):
                px[(cy - j, cx + k)] = CRYS[3] if j == tall else CRYS[2] if j > 1 else CRYS[1]
            px[(cy - 1, cx + k - 1)] = CRYS[0]
            px[(cy - 1, cx + k + 1)] = CRYS[1]
        px[(cy, cx + 2)] = CRYS[3]
        return {q: c for q, c in px.items() if inside((q[1], q[0]))}
    parts.append((PixelPart("crown", crown_fn), 0))

    def face_fn(ctx):
        px = {}
        ey, ex = rnd(hy - 0.2), rnd(hx + 2.15)
        px[(ey, ex)] = CRYS[2]
        if inside((ex - 1, ey)):
            px[(ey, ex - 1)] = EYE_DARK
        if inside((ex, ey - 1)):
            px[(ey - 1, ex)] = SKIN[1]
        bx, by = rnd(hx + 2.45), rnd(hy + 1.85)
        if inside((bx, by)):
            px[(by, bx)] = EYE_DARK
        nx, ny = rnd(hx + 3.45), rnd(hy + 0.75)
        if inside((nx, ny)):
            px[(ny, nx)] = SKIN[3]
        ctx["eye"] = (ey, ex)
        return px
    parts.append((PixelPart("face", face_fn), 0))

    # ---------- cachecol / faixa da equipe ----------
    scarf = Part("team", flat=2, name="scarf")
    scarf.poly([(hx - 2.8, shy - 0.7), (hx + 3.0, shy - 0.7),
                (hx + 2.6, shy + 0.9), (hx - 2.4, shy + 0.9)])
    scarf.poly([(hx - 2.6, shy + 0.2), (hx - 3.7, shy + 0.8),
                (hx - 4.7 - p["cape"] * 0.4, shy + 2.7),
                (hx - 3.6, shy + 2.2), (hx - 3.0, shy + 1.1)])
    scarf.paint([(hx - 2.5, shy - 0.6), (hx + 3.0, shy - 0.6),
                 (hx + 2.85, shy - 0.15), (hx - 2.35, shy - 0.15)], 3)
    parts.append((scarf, 3.0))

    sash = Part("team", flat=2, name="sash")
    sash.poly([(hipx - 2.7, hipy - 3.3), (hipx + 2.7, hipy - 3.3),
               (hipx + 2.7, hipy - 1.9), (hipx - 2.7, hipy - 1.9)])
    sash.poly([(hipx - 2.5, hipy - 1.9), (hipx - 3.5, hipy - 2.3),
               (hipx - 4.0, hipy + 0.7), (hipx - 2.9, hipy + 0.1)])
    sash.paint([(hipx - 2.6, hipy - 3.2), (hipx + 2.6, hipy - 3.2),
                (hipx + 2.6, hipy - 2.75), (hipx - 2.6, hipy - 2.75)], 3)
    parts.append((sash, 2.6))
    parts.append(deco("buckle", "sash", [(hipx + k, hipy - 2.0, GOLD[1 if k < 0 else 2]) for k in range(-3, 4)]
                      + [(hipx + 1.0, hipy - 2.8, CRYS[2]), (hipx + 1.0, hipy - 2.0, GOLD[3])]))

    # ---------- gola de pele branca sobre os ombros, broche de gelo ----------
    fur = Part("fur", name="fur")
    fur.poly([(bsh[0] - 2.2, shy + 0.4), (bsh[0] - 1.2, shy - 1.2), (hx - 2.0, shy - 1.4), (hx + 2.4, shy - 1.2),
              (fsh[0] + 1.2, shy - 0.9), (fsh[0] + 2.0, shy + 0.8), (fsh[0] + 1.2, shy + 1.8), (shx + 1.0, shy + 1.4),
              (shx - 0.6, shy + 2.0), (bsh[0] - 0.4, shy + 1.6), (bsh[0] - 1.8, shy + 2.2)])
    parts.append((fur, 3.0))
    parts.append(deco("furtex", "fur", [(shx - 2.4, shy + 0.8, FUR[0]), (shx - 0.4, shy + 0.8, FUR[0]), (shx + 2.2, shy + 0.8, FUR[1]),
                                        (shx + 0.8, shy + 0.6, TEAM[team][2]), (shx + 0.8, shy + 1.4, TEAM[team][3]), (shx + 1.6, shy + 0.8, GOLD[2])]))

    # ---------- braco da frente ----------
    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("coat", name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.5, 1.25))
    farm.poly(capsule_pts(felb, fh, 1.25, 1.35))
    parts.append((farm, 2.6))
    # ombreira dourada com cristais de gelo apontando para cima
    spaul = Part("goldy", sep=True, name="spaul")
    spaul.poly(ellipse_pts(fsh[0] + 0.2, fsh[1] + 0.1, 2.2, 1.3, cut=0.9))
    parts.append((spaul, 3.0))

    def spikes_fn(ctx):
        px = {}
        bx, by = rnd(fsh[0] + 0.2), rnd(fsh[1] + 0.4)
        for ox, oy, c in ((-2, 0, CRYS[0]), (-1, 0, CRYS[1]), (0, 0, CRYS[2]), (1, 0, CRYS[1]), (2, 0, CRYS[0]),
                          (3, 0, CRYS[2]), (4, -1, CRYS[3]), (3, 1, CRYS[0])):
            if inside((bx + ox, by + oy)):
                px[(by + oy, bx + ox)] = c
        return px
    parts.append((PixelPart("spikes", spikes_fn), 0))
    fcuff = Part("ice", flat=1, name="fcuff")
    fc = (felb[0] + (fh[0] - felb[0]) * 0.82, felb[1] + (fh[1] - felb[1]) * 0.82)
    fcuff.poly(ellipse_pts(fc[0], fc[1], 1.9, 1.7))
    parts.append((fcuff, 1.6))
    parts.append(deco("cufftrim", "fcuff", [(fc[0] - 1.0, fc[1], GOLD[2]), (fc[0] - 1.0, fc[1] - 1.0, GOLD[2]), (fc[0] - 1.0, fc[1] + 1.0, GOLD[1])]))
    fhand = Part("skin", name="fhand")
    fhand.poly(ellipse_pts(fh[0], fh[1], 1.5, 1.4))
    parts.append((fhand, 2.4))

    # ---------- bolinha de gelo na mao de tras (quadros de magia) ----------
    if p.get("iceball"):
        def iceball_fn(ctx):
            px = {}
            cx, cy = rnd(bh[0]), rnd(bh[1] - 0.2)
            spots = [((cy, cx), CRYS[3]), ((cy - 1, cx), CRYS[2]), ((cy + 1, cx), CRYS[2]),
                     ((cy, cx - 1), CRYS[1]), ((cy, cx + 1), CRYS[1]),
                     ((cy - 1, cx - 1), CRYS[1]), ((cy + 1, cx + 1), CRYS[2])]
            for (yy, xx), col in spots:
                if 0 <= xx < CELL and 0 <= yy < CELL:
                    px[(yy, xx)] = col
            return px
        parts.append((PixelPart("iceball", iceball_fn), 0))

    # ---------- luz de recorte gelo no casaco ----------
    parts.append((PixelPart("rim", lambda ctx: _rim_fn(ctx, hipy)), 0))

    # ---------- cajado ----------
    boost = bool(p.get("crystal_boost"))
    d = snap_dir(p["sword"])
    sh = (fh[0] + 1.1, fh[1]) if d == (0, -1) else fh   # vertical: afasta o cajado do corpo
    staff = (PixelPart("staff", lambda ctx: staff_px(sh, p["sword"], p["blen"], ctx, boost)), 0)
    if d[0] < 0 and d[1] <= 0:
        parts.insert(0, staff)          # erguido para tras: passa atras do corpo/cabelo
    else:
        parts.append(staff)

    # ---------- barreira de gelo no bloqueio ----------
    if p["guard"]:
        shield = Part("ice", flat=1, name="iceshield")
        shield.poly(ellipse_pts(fh[0] + 3.5, fh[1] + 0.8, 1.7, 6.1))
        shield.paint(ellipse_pts(fh[0] + 3.5, fh[1] + 0.8, 0.85, 5.0), 0)
        parts.append((shield, 1.5))

    return parts, rnd(hipy)


# ---------------------------------------------------------------- poses
_IDLE = ("idle0", "idle1", "idle2", "idle3")
_RUN = ("run0", "run1", "run2", "run3", "run4", "run5")
_CAST = ("cast_wind", "cast_release", "cast_hold", "cast_recover")


def _tweak_base(P):
    """Ajusta o angulo do cajado e marca os quadros de magia / cristal forte."""
    angle = {"runstart": -82.0, "jump": -86.0, "apex": -92.0, "fall": -90.0,
             "prejump": -88.0, "land": -84.0, "skid": -96.0, "turn": -92.0,
             "atkA_wind": -120.0, "atkA_recover": -50.0, "atkB_recover": -55.0,
             "heavy_recover": 30.0, "cast_wind": -100.0, "cast_release": -110.0,
             "cast_hold": -110.0, "cast_recover": -80.0, "block": -95.0,
             "hurt0": -140.0, "hurt1": -120.0, "dead0": 0.0, "dead1": 5.0,
             "wall": 63.0, "dash": 0.0, "respawn0": 80.0, "respawn1": -60.0,
             "victory": -94.0}
    for n in _IDLE:
        angle[n] = -88.0
    for n in _RUN:
        angle[n] = -78.0
    for n in angle:
        if n in P:
            P[n]["sword"] = angle[n]
    for n in _CAST:
        P[n]["iceball"] = True
    P["cast_release"]["crystal_boost"] = True
    P["cast_hold"]["crystal_boost"] = True
    P["heavy_wind"]["crystal_boost"] = True
    P["heavy_strike"]["crystal_boost"] = True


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
    fh = (p["fhand"][0] + p["lean"] * 0.4 + p["dx"], p["fhand"][1] + p["bob"] * 0.8)
    sh = (fh[0] + 1.1, fh[1]) if snap_dir(p["sword"]) == (0, -1) else fh
    _, _, _, c = _staff_geom(sh, p["sword"], p["blen"])
    img = np.array(_render(p, team).convert("RGBA"))
    for dx, dy in _CRYSTAL_RING:
        q = (c[0] + dx, c[1] + dy)
        if inside(q):
            img[q[1], q[0]] = GLOW
    if p.get("iceball") or p.get("arc") or p.get("crystal_boost"):
        for dx, dy, col in _SPARKS:
            q = (c[0] + dx, c[1] + dy)
            if inside(q):
                img[q[1], q[0]] = col
    return Image.fromarray(img, "RGBA")

def _coreo(P):
    """Golpes do Yohann: cutucada com o cristal e giro do cajado por cima."""
    R = H.restyle
    R(P, "atkA_antic", lean=-1.6, fhand=(16.0, 21.4), sword=-20.0)
    R(P, "atkA_smear", lean=2.0, dx=-2.0, fhand=(22.6, 20.6), sword=-8.0, arc=(-20.0, -8.0, 0.5))
    R(P, "atkB_antic", lean=-1.2, bob=-1, fhand=(17.6, 13.6), sword=-130.0)
    R(P, "atkB_smear", lean=1.4, fhand=(22.0, 17.6), sword=-50.0, arc=(-130.0, -50.0, 0.9))


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(17.0, 13.6), sword=-130.0)
    R(P, "air_slash", fhand=(23.0, 20.6), sword=20.0, arc=(-130.0, 20.0, 0.9))
    R(P, "air_follow", fhand=(22.6, 23.6), sword=50.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
