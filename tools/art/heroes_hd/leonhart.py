import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import hero_hd as H
from hero_hd import Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL, SS, TEAM, RAMPS, deco, band, snap_dir, line_pt, light_offset, inside, rnd

GOLD = [C("#3B2511"), C("#7A5322"), C("#B98830"), C("#E5BC57"), C("#FFE7A1"), C("#FFF8DC")]
BRONZE = [C("#3B2511"), C("#7A5322"), C("#B98830")]
LEATHER = [C("#2A1216"), C("#4A1C22"), C("#6E2A2E")]
IRON = [C("#1E2030"), C("#363A50"), C("#5A6078"), C("#8C94AC"), C("#C2C8D8")]
RED = [C("#3A0D12"), C("#6E1620"), C("#A3242E"), C("#D2443F"), C("#F07A5A")]
MANE = [C("#5A2A0E"), C("#9A4F17"), C("#D08A2A"), C("#F2B648")]
BLADE = [C("#4A4F5E"), C("#A3AABA"), C("#E6EAF2"), C("#FFFFFF")]
VISOR = [C("#3A0D12"), C("#8A1E2A"), C("#C4312E"), C("#F07A5A"), C("#FFE7A1")]

RIM_STEEL = C("#C77A2A")
RIM_CAPE = C("#8A1E2A")
BLADE_OUT = C("#4A4F5E")
EYE_LEAK = C("#F07A5A")
SLASH_WHITE = (255, 250, 226)
SLASH_LIGHT = (255, 213, 106)
SLASH_MID = (229, 154, 46)

NO_WEAPON = False

H.DARK_STEEL.update({tuple(c) for c in GOLD[:3]})
H.DARK_CAPE.update({tuple(c) for c in RED[:3]})
H.ARMOR.update({tuple(c) for c in GOLD + MANE})
H.B_BACK, H.B_CORE, H.B_EDGE, H.B_TIP = BLADE[0], BLADE[1], BLADE[2], BLADE[3]


def extra_ramps(team):
    return {
        "goldarm": GOLD,
        "redcape": RED,
        "steel": GOLD,
        "iron": IRON,
        "cape": RED,
        "bronze": BRONZE,
        "leather": LEATHER,
        "mane": MANE,
        "blade": BLADE,
        "visor": VISOR,
    }


def spike(px, base, tip, cols):
    n = max(abs(tip[0] - base[0]), abs(tip[1] - base[1]))
    if n < 1:
        return
    x, y = base
    px[(y, x)] = cols[0]
    for i in range(1, n + 1):
        nx = rnd(base[0] + (tip[0] - base[0]) * i / n)
        ny = rnd(base[1] + (tip[1] - base[1]) * i / n)
        lv = min(len(cols) - 1, i * len(cols) // n)
        if nx != x and ny != y:
            px[(y, nx)] = cols[max(0, lv - 1)]
        x, y = nx, ny
        px[(y, x)] = cols[lv]


def mane_tuft_fn(ctx, hx, hy):
    px = {}
    occ = ctx["occ"].get("helm")
    cx, cy = rnd(hx), rnd(hy)
    for base, tip in (((-2, -3), (-5, -5)), ((-3, -1), (-6, -3)), ((-3, 1), (-6, 0)),
                      ((-3, 3), (-5, 3)), ((-2, 4), (-5, 6)), ((-1, 4), (-3, 7)),
                      ((3, -3), (5, -5)), ((3, -1), (6, -2)), ((3, 1), (6, 1)),
                      ((2, 3), (5, 4)), ((-2, -4), (-3, -6)), ((1, -4), (2, -6))):
        q = {}
        spike(q, (cx + base[0], cy + base[1]), (cx + tip[0], cy + tip[1]), MANE)
        for (y, x), c in q.items():
            if occ is not None and 0 <= y < CELL and 0 <= x < CELL and occ[y, x]:
                continue
            px[(y, x)] = c
    return px


def tabard_fn(ctx, team, hipy, fhip, fkn):
    px = {}
    occ_t = ctx["occ"].get("torso")
    occ_l = ctx["occ"].get("fleg")
    occ_g = ctx["occ"].get("fgr")
    y0 = rnd(hipy - 2.0)
    y1 = min(CELL - 1, rnd(hipy + 5.5))
    span = max(1.0, fkn[1] - fhip[1])
    for y in range(y0, y1 + 1):
        t = max(0.0, min(1.0, (y - fhip[1]) / span))
        cx = rnd(fhip[0] + (fkn[0] - fhip[0]) * t)
        for x in range(cx - 1, cx + 3):
            if not (0 <= y < CELL and 0 <= x < CELL):
                continue
            on = ((occ_t is not None and occ_t[y, x]) or (occ_l is not None and occ_l[y, x])
                  or (occ_g is not None and occ_g[y, x]))
            if on:
                px[(y, x)] = TEAM[team][2]
        for x, lv in ((cx - 1, 1), (cx + 2, 3)):
            if 0 <= y < CELL and 0 <= x < CELL and (y, x) in px:
                px[(y, x)] = TEAM[team][lv]
    return px


def lining_fn(ctx, team):
    occ = ctx["occ"].get("cape")
    px = {}
    if occ is None:
        return px
    for x in range(CELL):
        ys = [y for y in range(CELL) if occ[y, x]]
        if not ys:
            continue
        y = max(ys)
        px[(y, x)] = TEAM[team][3]
        if y - 1 >= 0 and occ[y - 1, x]:
            px[(y - 1, x)] = TEAM[team][2]
    return px


def sword_px(fh, deg, blen, ctx):
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    n = max(8, rnd(blen * major))
    h = (rnd(fh[0]), rnd(fh[1]))
    o = light_offset(d)
    while n > 7:
        t = line_pt(h, d, n)
        e = line_pt(h, d, n - 1)
        if inside(t, 1) and inside((e[0] + o[0], e[1] + o[1]), 1):
            break
        n -= 1
    px = {}
    q = line_pt(h, (-d[0], -d[1]), 2)
    px[(q[1], q[0])] = GOLD[2]
    q = line_pt(h, (-d[0], -d[1]), 3)
    px[(q[1], q[0])] = GOLD[4]
    g = line_pt(h, d, 1)
    blade = []
    for i in range(2, n + 1):
        q = line_pt(h, d, i)
        blade.append(q)
        px[(q[1], q[0])] = BLADE[1]
        if i < n:
            px[(q[1] + o[1], q[0] + o[0])] = BLADE[2]
        if i <= 5:
            px[(q[1] - o[1], q[0] - o[0])] = BLADE[0]
    t = blade[-1]
    px[(t[1], t[0])] = BLADE[3]
    pd = snap_dir(math.degrees(math.atan2(d[0], -d[1])))
    for i in range(-3, 4):
        q = line_pt(g, pd, i)
        px[(q[1], q[0])] = GOLD[4] if i == 0 else (GOLD[3] if abs(i) == 1 else GOLD[2])
    ctx["blade_px"] = {(y, x) for (y, x), c in px.items() if c in (BLADE[0], BLADE[1], BLADE[2], BLADE[3])}
    ctx["hand"] = h
    ctx["blade_len"] = math.hypot(t[0] - h[0], t[1] - h[1])
    return px


def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.3, shy + 0.9), (shx - 2.2, shy + 0.9)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    parts = []
    sw = p["cape"] * 0.8

    cape = Part("redcape", big=True, deep=True, name="cape")
    bot = min(30.0, hipy + 6.2)
    cape.poly([(bsh[0] + 0.6, shy - 0.6), (fsh[0] - 0.6, shy - 0.3), (shx - 0.2 - sw * 0.3, hipy + 1.0),
               (shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
               (bsh[0] - 4.6 - sw * 1.9, bot - 2.0), (bsh[0] - 3.0 - sw * 1.0, shy + 3.4), (bsh[0] - 1.2, shy + 0.6)])
    cape.paint([(shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
                (bsh[0] - 4.6 - sw * 1.9, bot - 2.0), (bsh[0] - 4.4 - sw * 1.85, bot - 3.4), (bsh[0] - 3.9 - sw * 1.6, bot - 0.8),
                (bsh[0] - 2.6 - sw * 1.3, bot - 2.6), (shx - 1.8 - sw * 0.9, bot - 1.2)], 9)
    parts.append((cape, 6.0))
    parts.append((PixelPart("lining", lambda ctx: lining_fn(ctx, team)), 0))

    mane_back = Part("mane", back=True, name="mane_back")
    mane_back.poly(ellipse_pts(hx - 1.2, hy - 0.2, 3.2, 3.8))
    mane_back.poly([(hx - 2.6, hy - 3.2), (hx - 4.8, hy - 4.6), (hx - 4.0, hy - 1.8), (hx - 2.8, hy - 0.6)])
    mane_back.poly([(hx + 2.4, hy - 3.0), (hx + 4.4, hy - 4.2), (hx + 3.6, hy - 1.4), (hx + 2.6, hy - 0.4)])
    parts.append((mane_back, 4.2))

    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("iron", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.35, 1.15))
    barm.poly(capsule_pts(belb, bh, 1.15, 1.25))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.4, 1.3))
    parts.append((barm, 2.4))

    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("leather", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.6, 1.4))
    parts.append((bleg, 2.8))
    bgr = Part("iron", back=True, name="bgr")
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.35, 1.2))
    bgr.poly([(bf[0] - 1.5, bf[1] - 2.1), (bf[0] + 1.7, bf[1] - 1.5), (bf[0] + 2.8, bf[1] + 0.4), (bf[0] - 1.6, bf[1] + 0.4)])
    parts.append((bgr, 2.4))

    bpaul = Part("goldarm", back=True, name="bpaul")
    bpaul.poly(ellipse_pts(bsh[0] - 0.4, bsh[1] - 0.5, 2.5, 2.0, cut=0.9))
    parts.append((bpaul, 4.0))

    torso = Part("goldarm", big=True, spec=2, name="torso")
    torso.poly([(bsh[0] - 1.2, shy - 0.1), (fsh[0] + 1.3, shy - 0.2), (fsh[0] + 1.6, shy + 2.6), (hipx + 2.1 + p["lean"] * 0.3, hipy - 1.2),
                (hipx + 2.6, hipy + 2.2), (hipx - 2.6, hipy + 2.2), (hipx - 2.2, hipy - 1.2), (bsh[0] - 1.3, shy + 2.8)])
    torso.paint([(shx - 0.2, shy + 0.3), (fsh[0] + 1.6, shy + 0.2), (fsh[0] + 1.8, shy + 2.6),
                 (hipx + 2.0 + p["lean"] * 0.3, hipy - 2.0), (shx - 0.4, hipy - 3.2)], 3)
    parts.append((torso, 6.5))

    def emblem_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        ex, ey = rnd(shx + 0.2), rnd(shy + 1.6)
        for y in range(rnd(shy + 3.2), rnd(hipy - 1.8)):
            for x in range(rnd(shx - 1.6), rnd(shx + 1.4)):
                if 0 <= x < CELL and 0 <= y < CELL and occ[y, x]:
                    px[(y, x)] = RED[3] if x > shx else RED[2]
        for ox, oy, lv in ((0, 0, 5), (-1, 0, 4), (1, 0, 4), (0, 1, 4), (-1, 1, 3), (1, 1, 3)):
            x, y = ex + ox, ey + oy
            if 0 <= x < CELL and 0 <= y < CELL and occ[y, x]:
                px[(y, x)] = GOLD[lv]
        return px

    parts.append((PixelPart("emblem", emblem_fn), 0))

    def belt_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        by = rnd(hipy - 1.0)
        xs = [x for x in range(CELL) if occ[by, x]]
        if not xs:
            return px
        for x in xs:
            if by - 1 >= 0 and occ[by - 1, x]:
                px[(by - 1, x)] = GOLD[1]
            px[(by, x)] = LEATHER[1] if x == xs[0] else LEATHER[2]
        bx = min(xs[-1] - 1, CELL - 1)
        px[(by, bx)] = GOLD[4]
        if bx - 1 >= xs[0]:
            px[(by, bx - 1)] = GOLD[3]
        return px

    parts.append((PixelPart("belt", belt_fn), 0))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("leather", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.7, 1.5))
    parts.append((fleg, 3.0))
    fgr = Part("iron", sep=True, name="fgr")
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.45, 1.3))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.2), (ff[0] + 1.9, ff[1] - 1.6), (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.7, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.3, 1.1))
    parts.append((fgr, 2.6))
    ank = (ff[0], ff[1] - 1.2)
    parts.append(band("shin", "fgr", fkn, ank, 0.95, 1.7, [GOLD[1], GOLD[2], GOLD[3]]))
    parts.append(deco("kneecap", "fgr", [(fkn[0] + 0.5, fkn[1] - 0.2, GOLD[4]), (fkn[0] - 0.5, fkn[1] - 0.2, GOLD[2]),
                                         (fkn[0] + 1.5, fkn[1] - 0.2, GOLD[3]), (fkn[0] + 0.5, fkn[1] + 0.8, GOLD[2])]))
    parts.append((PixelPart("tabard", lambda ctx: tabard_fn(ctx, team, hipy, fhip, fkn)), 0))

    helm = Part("goldarm", big=True, sep=True, spec=2, name="helm")
    helm.poly([(hx - 3.2, hy + 3.2), (hx - 3.4, hy - 2.7), (hx - 2.4, hy - 3.8), (hx + 2.6, hy - 3.8), (hx + 3.7, hy - 2.7),
               (hx + 3.8, hy + 2.0), (hx + 2.9, hy + 3.3)])
    parts.append((helm, 7.0))
    parts.append((PixelPart("mane_tufts", lambda ctx: mane_tuft_fn(ctx, hx, hy)), 0))

    def crown_fn(ctx):
        px = {}
        occ = ctx["occ"].get("helm")
        base = rnd(hy - 3.5)
        for sx, tip in ((-2.7, -5.1), (-1.0, -6.6), (1.0, -6.5), (2.7, -5.0)):
            x = rnd(hx + sx)
            y0 = base
            if occ is not None and 0 <= y0 < CELL and not occ[y0, x]:
                y0 = min(CELL - 1, y0 + 1)
            y1 = max(0, rnd(hy + tip))
            for i, y in enumerate(range(y1, y0 + 1)):
                px[(y, x)] = GOLD[4] if y == y1 else (GOLD[3] if i else GOLD[2])
            px[(min(CELL - 1, y0 + 1), x)] = RED[4]
        return px

    parts.append((PixelPart("crown", crown_fn), 0))

    mane_front = Part("mane", spec=1, name="mane_front")
    mane_front.poly([(hx - 3.0, hy - 2.5), (hx - 4.5, hy - 3.8), (hx - 4.1, hy - 1.7), (hx - 3.2, hy - 0.2), (hx - 2.8, hy - 2.0)])
    mane_front.poly([(hx + 3.0, hy - 2.6), (hx + 4.2, hy - 3.9), (hx + 3.7, hy - 1.5), (hx + 2.9, hy - 0.3)])
    parts.append((mane_front, 2.4))

    def visor_fn(ctx):
        occ = ctx["occ"]["helm"]
        px = {}
        vy = rnd(hy - 0.6)
        if p["hurt"]:
            xs = [x for x in range(CELL) if occ[vy + 1, x]]
            if xs:
                for x in range(max(xs[0] + 2, xs[-1] - 3), xs[-1] + 1):
                    px[(vy + 1, x)] = VISOR[1]
            return px
        xs = [x for x in range(CELL) if occ[vy, x]]
        if not xs:
            return px
        x0, x1 = max(xs[0] + 1, rnd(hx - 1.6)), xs[-1]
        for x in range(x0, x1 + 1):
            px[(vy, x)] = VISOR[2]
            if occ[vy + 1, x] and x < x1:
                px[(vy + 1, x)] = VISOR[0]
        px[(vy, x1)] = VISOR[4]
        px[(vy, x1 - 1)] = VISOR[3]
        ctx["eye"] = (vy, x1)
        return px

    parts.append((PixelPart("visor", visor_fn), 0))

    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("iron", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.4, 1.2))
    farm.poly(capsule_pts(felb, fh, 1.2, 1.3))
    parts.append((farm, 2.6))
    paul = Part("goldarm", big=True, sep=True, spec=1, name="paul")
    paul.poly(ellipse_pts(fsh[0] + 0.2, fsh[1] - 0.5, 2.9, 2.1, cut=1.0))
    parts.append((paul, 5.0))
    parts.append(deco("paultrim", "paul", [(fsh[0] + 0.2 + k, fsh[1] + 0.9, RED[2 if k < 0 else 3]) for k in range(-3, 4)]
                      + [(fsh[0] + 0.6, fsh[1] - 0.7, RED[3])]))
    parts.append(band("cuff", "farm", felb, fh, 0.55, 1.4, [GOLD[2], GOLD[3]]))

    glove = Part("iron", name="glove")
    glove.poly(ellipse_pts(fh[0], fh[1], 1.45, 1.35))
    sword = (PixelPart("sword", lambda ctx: sword_px(fh, p["sword"], p["blen"], ctx)), 0)
    d = snap_dir(p["sword"])
    if not NO_WEAPON:
        if d[0] < 0 and d[1] <= 0:
            parts.insert(0, sword)
            parts.append((glove, 2.6))
        else:
            parts.append((glove, 2.6))
            parts.append(sword)
    else:
        parts.append((glove, 2.6))
    return parts, rnd(hipy)

def _coreo(P):
    """Golpes do Leonhart: estocada em avanco longo e corte ascendente."""
    R = H.restyle
    R(P, "atkA_antic", lean=-1.6, ffoot=(19.4, 31.0), bfoot=(11.0, 31.0), fhand=(16.4, 20.4), sword=-10.0)
    R(P, "atkA_wind", lean=-1.0, fhand=(17.4, 20.6), sword=-5.0)
    R(P, "atkA_smear", lean=2.4, dx=-2.4, ffoot=(23.0, 31.0), fhand=(22.6, 20.0), sword=0.0, arc=(-12.0, 0.0, 0.5))
    R(P, "atkA_strike", lean=3.6, dx=-3.6, ffoot=(25.6, 31.0), bfoot=(9.0, 31.0), fhand=(26.4, 19.6), sword=0.0, arc=(-15.0, 3.0, 0.8))
    R(P, "atkA_follow", lean=2.6, ffoot=(24.6, 31.0), fhand=(24.6, 21.4), sword=8.0)
    R(P, "atkB_antic", lean=-0.6, bob=2, crouch=2, fhand=(20.6, 27.6), sword=75.0)
    R(P, "atkB_smear", lean=1.4, fhand=(23.0, 21.0), sword=-10.0, arc=(75.0, -10.0, 0.9))
    R(P, "atkB_strike", lean=2.0, bob=-1, fhand=(23.6, 14.6), sword=-85.0, arc=(70.0, -85.0, 1.0))
    R(P, "atkB_follow", lean=1.2, bob=-1, fhand=(22.6, 14.0), sword=-100.0)


def tweak_poses(P):
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(16.0, 15.0), sword=-140.0)
    R(P, "air_slash", fhand=(24.4, 21.4), sword=30.0, arc=(-140.0, 30.0, 1.0))
    R(P, "air_follow", fhand=(23.6, 24.6), sword=65.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
