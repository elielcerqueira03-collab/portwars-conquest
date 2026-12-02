import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hero_hd as H
from hero_hd import Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL, SS, TEAM, RAMPS, deco, band, snap_dir, line_pt, light_offset, inside, rnd

PRAMPS = {
    "steel": [C("#4A4F5E"), C("#737A8C"), C("#A3AABA"), C("#D2D7E2"), C("#F4F6FA")],
    "mail": [C("#17181F"), C("#262833"), C("#383B4A"), C("#4E5468"), C("#4E5468")],
    "leather": [C("#2A1A10"), C("#4A2E1A"), C("#6B4528"), C("#6B4528"), C("#6B4528")],
    "gold": [C("#7A5322"), C("#B98830"), C("#B98830"), C("#E5BC57"), C("#FFE7A1")],
    "visor": [C("#0B0912"), C("#17181F"), C("#262833"), C("#9BD7FF"), C("#C8F2FF")],
}

STEEL_LIGHT = C("#F4F6FA")
STEEL_MID = C("#D2D7E2")
STEEL_BASE = C("#A3AABA")
STEEL_SHADOW = C("#737A8C")
OUTLINE = C("#0B0912")
RIM_STEEL = C("#8A96B0")
RIM_CAPE = C("#8A96B0")
BLADE_OUT = C("#3A2414")
EYE_LEAK = C("#9BD7FF")
SLASH_WHITE = (250, 250, 255)
SLASH_LIGHT = (210, 216, 232)
SLASH_MID = (229, 188, 87)
SLASHES = (SLASH_WHITE, SLASH_LIGHT, SLASH_MID)

SPECIAL = {9: ("team", 2), 10: ("gold", 3), 11: ("gem", 0), 12: ("eye", 0)}
GEMS = {0: STEEL_LIGHT}
EYES = {0: PRAMPS["visor"][3]}
DARK_STEEL = {tuple(PRAMPS["steel"][i]) for i in (0, 1)}
ARMOR = {tuple(c) for k in ("steel", "mail") for c in PRAMPS[k]}
HEAD_COLORS = {tuple(c[:3]) for c in PRAMPS["steel"]} | {tuple(STEEL_LIGHT[:3]), tuple(PRAMPS["gold"][3][:3])}
DUST = (((30, 26), PRAMPS["steel"][1]), ((30, 27), PRAMPS["steel"][2]), ((31, 27), PRAMPS["steel"][1]),
        ((30, 29), PRAMPS["leather"][2]), ((31, 29), PRAMPS["leather"][1]), ((31, 24), PRAMPS["steel"][1]),
        ((30, 24), PRAMPS["steel"][2]))


def extra_ramps(team):
    return {"gold": PRAMPS["gold"], "leather": PRAMPS["leather"], "visor": PRAMPS["visor"]}


def _tweak_base(P):
    P["idle0"]["sword"] = -72.0
    P["idle1"]["sword"] = -72.0
    P["idle2"]["sword"] = -72.0
    P["idle3"]["sword"] = -72.0
    P["heavy_wind"]["sword"] = -142.0
    P["heavy_strike"]["sword"] = 74.0
    P["heavy_strike"]["arc"] = (-160.0, 74.0, 1.0)
    P["heavy_strike"]["dust"] = True
    P["block"]["sword"] = -100.0
    P["victory"]["sword"] = 90.0


def hammer_px(fh, deg, blen, ctx):
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    # cabeça enorme (~9 comprimento x 7 altura): encurta cabo, não a cabeça
    n = max(6, rnd(blen * major))
    h = (rnd(fh[0]), rnd(fh[1]))
    pd = snap_dir(math.degrees(math.atan2(d[0], -d[1])))
    o = light_offset(d)
    # eixo-alinhado para bloco quase quadrado legível
    if abs(d[0]) > abs(d[1]):
        d, pd = ((1 if d[0] > 0 else -1), 0), (0, (1 if pd[1] >= 0 else -1))
    else:
        d, pd = (0, (1 if d[1] > 0 else -1)), ((1 if pd[0] >= 0 else -1), 0)
    while n > 5:
        center = line_pt(h, d, n)
        corners = []
        for j in (-3, 3):
            for i in (-4, 4):
                corners.append(line_pt(line_pt(center, d, j), pd, i))
        if all(inside(q, 0) for q in corners):
            break
        n -= 1
    px = {}
    # cabo 2px
    for i in range(1, n - 2):
        q = line_pt(h, d, i)
        q2 = line_pt(q, o, 1)
        px[(q[1], q[0])] = PRAMPS["leather"][2]
        if inside(q2, 0):
            px[(q2[1], q2[0])] = PRAMPS["leather"][3] if i < n - 4 else PRAMPS["leather"][2]
    for i in range(1, 3):
        q = line_pt(h, (-d[0], -d[1]), i)
        q2 = line_pt(q, o, 1)
        px[(q[1], q[0])] = PRAMPS["leather"][1]
        if inside(q2, 0):
            px[(q2[1], q2[0])] = PRAMPS["leather"][2]

    center = line_pt(h, d, n)
    head = set()
    for j in range(-3, 4):      # 7 px altura
        for i in range(-4, 5):  # 9 px comprimento
            if abs(j) == 3 and abs(i) == 4:
                continue  # quinas chanfradas
            q = line_pt(line_pt(center, d, j), pd, i)
            if not inside(q, 0):
                continue
            if i in (-1, 0):
                col = PRAMPS["gold"][3]  # faixa dourada larga 2px no meio
            elif j == -3 or abs(i) == 4:
                col = STEEL_SHADOW
            elif j == 3:
                col = STEEL_LIGHT
            elif j >= 1:
                col = STEEL_MID if i > 0 else STEEL_BASE
            else:
                col = STEEL_BASE if i > 0 else STEEL_SHADOW
            px[(q[1], q[0])] = col
            head.add((q[1], q[0]))
    # brilho quase branco no topo
    for i in range(-2, 3):
        q = line_pt(line_pt(center, d, -2), pd, i)
        if (q[1], q[0]) in head and i not in (-1, 0):
            px[(q[1], q[0])] = STEEL_LIGHT
    tip = line_pt(center, d, 3)
    ctx["blade_px"] = head
    ctx["hand"] = h
    ctx["blade_len"] = math.hypot(tip[0] - h[0], tip[1] - h[1])
    return px


def shield_pixels(bsh, shy, team, front=False):
    # escudo retangular ~7x10, preso ao braço de trás, sempre visível
    sx = rnd(bsh[0] - 5.2)
    sy = rnd(shy - 0.8)
    px = {}
    for y in range(sy, sy + 10):
        for x in range(sx, sx + 7):
            if (x in (sx, sx + 6)) and (y in (sy, sy + 9)):
                continue
            if not inside((x, y), 0):
                continue
            border = x in (sx, sx + 6) or y in (sy, sy + 9)
            if border:
                col = PRAMPS["gold"][3] if (x + y) % 2 == 0 else PRAMPS["gold"][2]
            else:
                col = TEAM[team][2]
                if x == sx + 1 or y == sy + 8:
                    col = TEAM[team][1]
                if x == sx + 5 and y < sy + 5:
                    col = TEAM[team][3]
            px[(y, x)] = col
    rx, ry = sx + 3, sy + 4
    if inside((rx, ry), 0):
        px[(ry, rx)] = STEEL_LIGHT
    if inside((rx + 1, ry), 0):
        px[(ry, rx + 1)] = STEEL_MID
    return px


def parts(p, team):
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 3.8, shy + 0.9), (shx - 3.8, shy + 0.9)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    parts = []

    # escudo sempre visível: atrás do corpo por padrão, à frente no bloqueio
    if not p["guard"]:
        parts.append((PixelPart("bshield", lambda ctx, b=bsh, s=shy, t=team: shield_pixels(b, s, t)), 0))

    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("steel", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.7, 1.45))
    barm.poly(capsule_pts(belb, bh, 1.45, 1.55))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.7, 1.6))
    parts.append((barm, 2.8))

    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.5, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("mail", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 2.0, 1.75))
    parts.append((bleg, 3.2))
    bgr = Part("steel", back=True, name="bgr")
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.7, 1.5))
    bgr.poly([(bf[0] - 1.9, bf[1] - 2.3), (bf[0] + 2.0, bf[1] - 1.6), (bf[0] + 3.2, bf[1] + 0.4),
              (bf[0] - 1.9, bf[1] + 0.4)])
    parts.append((bgr, 3.0))

    bpaul = Part("steel", back=True, name="bpaul")
    bpaul.poly(ellipse_pts(bsh[0] - 0.5, bsh[1] - 0.6, 3.2, 2.3, cut=1.0))
    parts.append((bpaul, 4.4))

    torso = Part("steel", big=True, spec=1, name="torso")
    torso.poly([(bsh[0] - 1.8, shy - 0.2), (fsh[0] + 1.9, shy - 0.3), (fsh[0] + 2.2, shy + 2.8),
                (hipx + 3.2 + p["lean"] * 0.3, hipy - 1.2), (hipx + 3.3, hipy + 2.4),
                (hipx - 3.3, hipy + 2.4), (hipx - 2.9, hipy - 1.2), (bsh[0] - 1.9, shy + 3.0)])
    torso.paint([(shx - 0.5, shy + 0.2), (fsh[0] + 2.0, shy + 0.2), (fsh[0] + 2.2, shy + 2.8),
                 (hipx + 2.8 + p["lean"] * 0.3, hipy - 2.0), (shx - 0.7, hipy - 3.2)], 4)
    torso.paint([(shx - 1.2, shy + 0.6), (shx + 1.8, shy + 0.6), (shx + 2.0, shy + 2.2),
                 (shx - 1.4, shy + 2.2)], 11)
    torso.paint([(shx - 2.2, shy - 0.2), (shx + 2.6, shy - 0.2), (shx + 2.8, shy + 0.4),
                 (shx - 2.4, shy + 0.4)], 10)
    parts.append((torso, 8.0))

    def sash_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        by = rnd(hipy + 0.8)
        # tabardo da equipe no peito, com debrum dourado
        for y in range(rnd(shy + 2.6), by):
            t = (y - shy) / max(1.0, hipy - shy)
            cx = rnd(shx + 0.8 + (hipx + 0.8 - shx - 0.8) * t)
            for x in range(cx - 1, cx + 3):
                if 0 <= y < CELL and 0 <= x < CELL and occ[y, x]:
                    px[(y, x)] = PRAMPS["gold"][3] if x == cx + 2 else PRAMPS["gold"][1] if x == cx - 1 else TEAM[team][2 if x == cx else 3]
        if 0 <= by < CELL:
            xs = [x for x in range(CELL) if occ[by, x]]
            if xs:
                for x in range(xs[0] + 1, xs[-1]):
                    px[(by, x)] = TEAM[team][2]
                px[(by, xs[-1] - 1)] = TEAM[team][3]
                # saiote de placas sob a faixa
                for yy in (by + 1, by + 2):
                    for x in range(xs[0], xs[-1] + 1):
                        if yy < CELL and occ[yy, x]:
                            px[(yy, x)] = STEEL_SHADOW if (x - xs[0]) % 3 == 0 else STEEL_BASE if yy > by + 1 else STEEL_MID
        return px
    parts.append((PixelPart("sash", sash_fn), 0))

    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.5, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("mail", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 2.1, 1.85))
    parts.append((fleg, 3.6))
    fgr = Part("steel", sep=True, spec=1, name="fgr")
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.8, 1.6))
    fgr.poly([(ff[0] - 2.0, ff[1] - 2.4), (ff[0] + 2.2, ff[1] - 1.7), (ff[0] + 3.4, ff[1] + 0.4),
              (ff[0] - 2.0, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.65, 1.4))
    parts.append((fgr, 3.2))
    GD = PRAMPS["gold"]
    ank = (ff[0], ff[1] - 1.2)
    parts.append(band("kneetrim", "fgr", fkn, ank, 0.28, 2.0, [GD[0], GD[1], GD[3]]))
    parts.append(deco("kneegem", "fgr", [(fkn[0] + 0.5, fkn[1] - 0.4, GD[4])]))
    parts.append(band("bootband", "fgr", fkn, ank, 0.95, 2.0, [STEEL_SHADOW, STEEL_SHADOW, STEEL_BASE]))
    # malha: pontinhos na coxa
    parts.append(deco("mailtex", "fleg", [(fhip[0] + (fkn[0] - fhip[0]) * t + o, fhip[1] + (fkn[1] - fhip[1]) * t, STEEL_SHADOW)
                                          for t, o in ((0.2, 0.0), (0.45, 1.0), (0.45, -1.0), (0.7, 0.0))]))

    helm = Part("steel", big=True, sep=True, spec=2, name="helm")
    helm.poly([(hx - 4.0, hy + 3.2), (hx - 4.2, hy - 2.6), (hx - 3.0, hy - 4.1), (hx + 3.1, hy - 4.1),
               (hx + 4.2, hy - 2.6), (hx + 4.2, hy + 2.0), (hx + 3.2, hy + 3.3)])
    parts.append((helm, 8.2))

    def crest_fn(ctx):
        occ = ctx["occ"]["helm"]
        px = {}
        x = rnd(hx)
        for y in range(rnd(hy - 3.7), rnd(hy - 1.2)):
            if 0 <= y < CELL and 0 <= x < CELL and occ[y, x]:
                px[(y, x)] = PRAMPS["gold"][4] if y < rnd(hy - 2.5) else PRAMPS["gold"][3]
        return px
    parts.append((PixelPart("crest", crest_fn), 0))

    def visor_fn(ctx):
        occ = ctx["occ"]["helm"]
        px = {}
        vy = rnd(hy - 0.6)
        if p["hurt"]:
            xs = [x for x in range(CELL) if occ[vy + 1, x]]
            if xs:
                for x in range(max(xs[0] + 1, xs[-1] - 4), xs[-1] + 1):
                    px[(vy + 1, x)] = PRAMPS["visor"][1]
            return px
        xs = [x for x in range(CELL) if occ[vy, x]]
        if not xs:
            return px
        x0 = max(xs[0] + 1, rnd(hx - 2.4))
        x1 = max(x0, xs[-1] - 1)
        for x in range(x0, x1 + 1):
            px[(vy, x)] = PRAMPS["visor"][0]
        vx = rnd(hx)
        for y in range(vy, rnd(hy + 1.8)):
            if 0 <= y < CELL and 0 <= vx < CELL and occ[y, vx]:
                px[(y, vx)] = PRAMPS["visor"][0]
        ex = max(x1, vx + 2)
        ex = min(ex, xs[-1])
        px[(vy, ex)] = PRAMPS["visor"][3]
        if ex > x0:
            px[(vy, ex - 1)] = PRAMPS["visor"][2]
        ctx["eye"] = (vy, ex)
        return px
    parts.append((PixelPart("visor", visor_fn), 0))

    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("steel", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.75, 1.5))
    farm.poly(capsule_pts(felb, fh, 1.5, 1.6))
    parts.append((farm, 3.0))
    paul = Part("steel", big=True, sep=True, spec=1, name="paul")
    paul.poly(ellipse_pts(fsh[0] + 0.4, fsh[1] - 0.6, 3.6, 2.5, cut=1.1))
    parts.append((paul, 5.8))
    parts.append(deco("paultrim", "paul", [(fsh[0] + 0.4 + k, fsh[1] + 1.2, PRAMPS["gold"][1 if k < -1 else 3 if k < 2 else 4]) for k in range(-3, 4)]
                      + [(fsh[0] + 0.4 + k, fsh[1] + 0.2, STEEL_SHADOW) for k in range(-2, 3)]
                      + [(fsh[0] - 1.0, fsh[1] - 1.2, STEEL_LIGHT), (fsh[0], fsh[1] - 1.2, STEEL_LIGHT)]))
    parts.append(band("elbow", "farm", felb, fh, 0.3, 1.7, [PRAMPS["gold"][1], PRAMPS["gold"][3]]))
    # ventarolas e friso do elmo
    parts.append(deco("helmtrim", "helm", [(hx + k, hy + 2.6, PRAMPS["gold"][1 if k < 0 else 3]) for k in range(-4, 5)]
                      + [(hx + 2.0, hy + 1.0, STEEL_SHADOW), (hx + 3.0, hy + 1.0, STEEL_SHADOW),
                         (hx - 2.6, hy + 0.2, STEEL_SHADOW), (hx - 2.6, hy + 1.2, STEEL_SHADOW)]))

    glove = Part("steel", name="glove", maxlv=3)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.7, 1.6))
    hammer = (PixelPart("hammer", lambda ctx: hammer_px(fh, p["sword"], p["blen"], ctx)), 0)
    d = snap_dir(p["sword"])
    if d[0] < 0 and d[1] <= 0:
        parts.insert(0, hammer)
        parts.append((glove, 2.8))
    else:
        parts.append((glove, 2.8))
        parts.append(hammer)

    if p["guard"]:
        parts.append((PixelPart("fshield", lambda ctx, b=bsh, s=shy, t=team: shield_pixels(b, s, t, front=True)), 0))

    return parts, rnd(hipy)


def drop_isolated(img):
    a = img[:, :, 3] > 0
    for y in range(CELL):
        for x in range(CELL):
            if not a[y, x]:
                continue
            n = sum(1 for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                    if 0 <= y + dy < CELL and 0 <= x + dx < CELL and a[y + dy, x + dx])
            if n == 0:
                img[y, x] = (0, 0, 0, 0)


def render_ped(p, team):
    pieces, hip_y = parts(p, team)
    ramps = dict(PRAMPS)
    ramps["team"] = TEAM[team]
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    lit = np.zeros((CELL, CELL), dtype=bool)
    ctx = {"occ": {}}
    for part, width in pieces:
        if part.kind == "px":
            for (y, x), c in part.fn(ctx).items():
                if 0 <= x < CELL and 0 <= y < CELL:
                    img[y, x] = c
                    lit[y, x] = False
            continue
        lv = H.reduce_part(part, width * SS)
        occ = lv >= 0
        ctx["occ"][part.name] = occ
        if part.sep:
            pad = np.pad(occ, 1)
            below = pad[:-2, 1:-1]
            behind = pad[1:-1, 2:]
            sep = (below | behind) & ~occ & (img[:, :, 3] > 0)
            for y, x in zip(*np.nonzero(sep)):
                if tuple(img[y, x]) in ARMOR:
                    img[y, x] = PRAMPS["steel"][0]
                    lit[y, x] = False
        for y, x in zip(*np.nonzero(occ)):
            v = int(lv[y, x])
            if v in SPECIAL:
                key, lvl = SPECIAL[v]
                if key in ramps:
                    img[y, x] = ramps[key][lvl]
                elif key == "gem":
                    img[y, x] = GEMS[lvl]
                else:
                    img[y, x] = EYES[lvl]
                lit[y, x] = False
            else:
                ramp = ramps[part.material]
                img[y, x] = ramp[min(v, len(ramp) - 1)]
                lit[y, x] = v >= 3 and part.material in ("steel", "mail")
    solid = img[:, :, 3] > 0
    rim = []
    for y in range(CELL):
        if y > hip_y:
            break
        for x in range(CELL):
            if not solid[y, x]:
                continue
            back_open = x == 0 or not solid[y, x - 1]
            top_open = y == 0 or not solid[y - 1, x]
            if not (back_open or (top_open and x > 0 and not solid[y - 1, x - 1])):
                continue
            if tuple(img[y, x]) in DARK_STEEL:
                rim.append((y, x, RIM_STEEL))
    for y, x, c in rim:
        img[y, x] = c

    pad = np.pad(solid, 1)
    ring = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~solid
    head = {(y, x) for (y, x) in ctx.get("blade_px", ()) if 0 <= y < CELL and 0 <= x < CELL and tuple(img[y, x]) in HEAD_COLORS}
    for y, x in zip(*np.nonzero(ring)):
        nbs = [(y + dy, x + dx, dy, dx) for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
               if 0 <= y + dy < CELL and 0 <= x + dx < CELL and solid[y + dy, x + dx]]
        col = OUTLINE
        if any((yy, xx) in head for yy, xx, _, _ in nbs):
            col = BLADE_OUT
        elif any(lit[yy, xx] and (dy, dx) in ((1, 0), (0, -1)) for yy, xx, dy, dx in nbs):
            col = PRAMPS["steel"][1]
        img[y, x] = col

    if p.get("arc") and "hand" in ctx:
        H.HERO = sys.modules[__name__]
        before = img.copy()
        H.slash_arc(img, ctx, *p["arc"])
        changed = np.any(img != before, axis=2)
        for y, x in zip(*np.nonzero(changed)):
            if img[y, x, 3] == 0:
                continue
            c = img[y, x, :3].astype(int)
            col = min(SLASHES, key=lambda s: int(np.sum((c - np.array(s)) ** 2)))
            img[y, x] = (col[0], col[1], col[2], 255)
            lit[y, x] = False

    if p.get("dust"):
        for (y, x), c in DUST:
            img[y, x] = c

    H.cleanup(img)
    drop_isolated(img)
    eye = ctx.get("eye")
    if eye is not None and not p["hurt"]:
        ey, ex = eye
        if ex + 1 < CELL and img[ey, ex + 1, 3] == 0:
            img[ey, ex + 1] = EYE_LEAK
    drop_isolated(img)
    return Image.fromarray(img, "RGBA")


def frame_override(name, P, team):
    if name.startswith("roll"):
        base = render_ped(H.pose(bob=4, crouch=6, lean=1.6, ffoot=(21.0, 28.6), bfoot=(17.0, 29.4),
                                 fhand=(20.4, 24.6), bhand=(17.0, 25.0), sword=180.0, blen=7.0,
                                 head=(1, 3), cape=0.6, glow=0.6), team)
        return H.recenter(H.rot90(base, int(name[-1])))
    if name == "dead2":
        base = render_ped(H.pose(ffoot=S(22, 39), bfoot=S(16, 39), fhand=S(23, 30), bhand=S(14, 30),
                                 sword=90.0, blen=6.0, glow=0.0, hurt=True), team)
        return H.recenter(base.transpose(Image.Transpose.ROTATE_90))
    return render_ped(P[name], team)

def _coreo(P):
    """Golpes do Pedragon: martelada lateral larga e martelada por cima que crava no chao."""
    R = H.restyle
    R(P, "atkA_antic", lean=-2.6, fhand=(13.4, 21.4), sword=172.0, crouch=1)
    R(P, "atkA_wind", lean=-2.0, fhand=(14.4, 20.6), sword=160.0)
    R(P, "atkA_smear", lean=1.4, fhand=(20.6, 19.0), sword=-20.0, arc=(172.0, -20.0, 1.0))
    R(P, "atkA_strike", lean=2.8, dx=-3.2, fhand=(24.0, 20.6), sword=12.0, arc=(160.0, 12.0, 1.0))
    R(P, "atkB_antic", lean=-1.6, bob=-1, crouch=0, fhand=(18.0, 12.4), bhand=(16.0, 13.4), sword=-100.0)
    R(P, "atkB_wind", lean=-1.0, bob=-1, crouch=0, fhand=(18.6, 13.4), bhand=(16.6, 14.2), sword=-98.0)
    R(P, "atkB_smear", lean=1.2, bob=1, crouch=1, fhand=(22.0, 17.6), bhand=(19.4, 18.4), sword=-20.0, arc=(-100.0, -20.0, 1.0))
    R(P, "atkB_strike", lean=2.4, bob=3, crouch=4, fhand=(23.6, 25.0), bhand=(21.0, 25.4), sword=70.0, arc=(-100.0, 70.0, 1.0))
    R(P, "atkB_follow", lean=1.6, bob=3, crouch=3, fhand=(24.0, 27.0), bhand=(21.6, 27.2), sword=85.0)


def tweak_poses(P):
    _tweak_base(P)
    _coreo(P)


def _air(P):
    """Golpe aereo proprio: preparacao, impacto e continuacao com as pernas encolhidas."""
    R = H.restyle
    R(P, "air_antic", fhand=(17.4, 12.4), bhand=(15.4, 13.2), sword=-100.0)
    R(P, "air_slash", fhand=(23.4, 22.4), bhand=(21.0, 22.8), sword=60.0, arc=(-100.0, 60.0, 1.0))
    R(P, "air_follow", fhand=(23.0, 25.8), bhand=(21.0, 26.2), sword=85.0)


_tweak_ground = tweak_poses


def tweak_poses(P):
    _tweak_ground(P)
    _air(P)
