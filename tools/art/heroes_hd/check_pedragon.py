import sys
import types
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hero_hd as H
import pedragon as P

H.HERO = P
SHEET = np.array(Image.open(ROOT / "assets" / "sprites" / "heroes_v3" / "pedragon.png").convert("RGBA"))
E_HERO = types.SimpleNamespace(parts=H.elyel_parts)
E_POSES = H.poses()
P_POSES = H.poses()
P.tweak_poses(P_POSES)
NAMES = ("idle0", "run1", "atkA_strike", "heavy_strike")
TEAM_COLORS = {tuple(c[:3]) for ramp in H.TEAM for c in ramp}
WEAPON = set()
_ORIGINAL_HAMMER = P.hammer_px


def _traced_hammer(*args, **kw):
    px = _ORIGINAL_HAMMER(*args, **kw)
    WEAPON.update(px)
    return px


P.hammer_px = _traced_hammer
DUST_POS = {(y, x) for (y, x), _ in P.DUST}


def body_colors(hero):
    if hero == "p":
        base = {tuple(c[:3]) for k in ("steel", "mail", "gold") for c in P.PRAMPS[k]}
        base |= {tuple(P.STEEL_MID[:3]), tuple(P.STEEL_LIGHT[:3]), tuple(P.STEEL_BASE[:3]), tuple(P.STEEL_SHADOW[:3]), tuple(P.RIM_STEEL[:3])}
        base |= TEAM_COLORS
    else:
        base = {tuple(c[:3]) for k in ("steel", "mail", "gold") for c in H.RAMPS[k]}
        base |= {tuple(H.RIM_STEEL[:3])}
    return base


def cell(hero, name, team=0):
    if hero == "p":
        H.HERO = P
        return SHEET[team * 32:team * 32 + 32, H.FRAMES.index(name) * 32:H.FRAMES.index(name) * 32 + 32]
    H.HERO = E_HERO
    return np.array(H.frame(name, E_POSES, team))


def traced_cell(name, team=0):
    global WEAPON
    H.HERO = P
    WEAPON = set()
    img = np.array(P.frame_override(name, P_POSES, team))
    if not np.array_equal(img, cell("p", name, team)):
        raise SystemExit("folha desatualizada: %s (equipe %d)" % (name, team))
    if name in P_POSES:
        plain = dict(P_POSES[name])
    elif name.startswith("roll"):
        plain = H.pose(bob=4, crouch=6, lean=1.6, ffoot=(21.0, 28.6), bfoot=(17.0, 29.4),
                       fhand=(20.4, 24.6), bhand=(17.0, 25.0), sword=180.0, blen=7.0,
                       head=(1, 3), cape=0.6, glow=0.6)
    else:
        plain = H.pose(ffoot=H.S(22, 39), bfoot=H.S(16, 39), fhand=H.S(23, 30), bhand=H.S(14, 30),
                       sword=90.0, blen=6.0, glow=0.0, hurt=True)
    plain["arc"] = None
    arc = np.any(img != np.array(P.render_ped(plain, team)), axis=2)
    return img, set(WEAPON), arc


def mask_body(img, weapon=(), arc=None):
    allowed = body_colors("p")
    out = np.zeros((32, 32), bool)
    for y in range(32):
        for x in range(32):
            if img[y, x, 3] == 0 or (y, x) in weapon or (y, x) in DUST_POS:
                continue
            if arc is not None and arc[y, x]:
                continue
            if tuple(img[y, x, :3]) in allowed:
                out[y, x] = True
    return out


def bbox(mask):
    ys, xs = np.nonzero(mask)
    if not len(ys):
        return None
    return (int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max()))


def isolated_count(img):
    a = img[:, :, 3] > 0
    n = 0
    for y in range(32):
        for x in range(32):
            if a[y, x] and not any(a[yy, xx] for yy, xx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1))
                                   if 0 <= yy < 32 and 0 <= xx < 32):
                n += 1
    return n


def lum(c):
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


ok_all = True
print("== caixas (px) ==")
for name in NAMES:
    a, weapon, arc = traced_cell(name)
    b = cell("e", name)
    am, bm = a[:, :, 3] > 0, b[:, :, 3] > 0
    bc = body_colors("e")
    ab = mask_body(a, weapon, arc)
    bb = np.zeros((32, 32), bool)
    for y in range(32):
        for x in range(32):
            bb[y, x] = bm[y, x] and tuple(b[y, x, :3]) in bc
    ba, ea = bbox(ab), bbox(bb)
    fa, fe = bbox(am), bbox(bm)
    ah, eh = ba[3] - ba[1] + 1, ea[3] - ea[1] + 1
    aw, ew = ba[2] - ba[0] + 1, ea[2] - ea[0] + 1
    good = abs(ah - eh) <= 2 and abs(aw - ew) <= 5
    ok_all &= good
    print("%-13s ped body=%s h=%d w=%d | ely body h=%d w=%d | full ped=%s ely=%s | %s"
          % (name, ba, ah, aw, eh, ew, fa, fe, "PASS" if good else "FAIL"))

print("== cores, pixels soltos, quadros vazios ==")
counts = []
iso_total = 0
empty = []
body_all = []
for team in range(4):
    for name in H.FRAMES:
        img = cell("p", name, team)
        solid = img[:, :, 3] > 0
        colors = {tuple(v[:3]) for v in img.reshape(-1, 4) if v[3] > 0}
        counts.append(len(colors))
        iso_total += isolated_count(img)
        if solid.sum() < 50:
            empty.append((name, team, int(solid.sum())))
        for y, x in zip(*np.nonzero(solid)):
            if tuple(img[y, x, :3]) in body_colors("p"):
                body_all.append(int(lum(img[y, x, :3])))
print("cores/quadro: max %d media %.1f (meta ~20, max 28) -> %s" % (max(counts), sum(counts) / len(counts),
                                                                   "PASS" if max(counts) <= 28 else "FAIL"))
ok_all &= max(counts) <= 28
print("pixels soltos: %d -> %s" % (iso_total, "PASS" if iso_total == 0 else "FAIL"))
ok_all &= iso_total == 0
print("quadros vazios: %d -> %s" % (len(empty), "PASS" if not empty else "FAIL"))
ok_all &= not empty
if empty:
    print(empty[:10])

print("== bordas da celula (corpo, fora arma) ==")
edge = []
for name in H.FRAMES:
    img, weapon, arc = traced_cell(name)
    mb = mask_body(img, weapon, arc)
    for y in range(32):
        for x in range(32):
            if mb[y, x] and (x in (0, 31) or y == 0):
                edge.append((name, x, y, tuple(img[y, x, :3])))
print("px de corpo na borda: %d -> %s" % (len(edge), "PASS" if not edge else "FAIL"))
ok_all &= not edge
if edge:
    print(edge[:10])

print("== equipes (so cores de equipe podem mudar) ==")
bad_teams = []
missing = []
for name in H.FRAMES:
    a = cell("p", name, 0)
    for team in (1, 2, 3):
        b = cell("p", name, team)
        ma, mb = a[:, :, 3] > 0, b[:, :, 3] > 0
        if not np.array_equal(ma, mb):
            bad_teams.append((name, team, "silhueta"))
        for y, x in zip(*np.nonzero(ma & mb)):
            ca, cb = tuple(a[y, x, :3]), tuple(b[y, x, :3])
            if ca != cb and not (ca in TEAM_COLORS and cb in TEAM_COLORS):
                bad_teams.append((name, team, (y, x), ca, cb))
                break
    if not any(tuple(a[y, x, :3]) in TEAM_COLORS for y in range(32) for x in range(32) if a[y, x, 3] > 0):
        missing.append(name)
print("divergencias de equipe: %d, sem cor de equipe: %d -> %s"
      % (len(bad_teams), len(missing), "PASS" if not bad_teams and not missing else "FAIL"))
ok_all &= not bad_teams and not missing
if bad_teams:
    print(bad_teams[:8])
if missing:
    print(missing[:8])

print("== contraste do corpo ==")
mn, mx = min(body_all), max(body_all)
print("luminancia min %d max %d delta %d -> %s" % (mn, mx, mx - mn, "PASS" if mx - mn >= 120 else "FAIL"))
ok_all &= mx - mn >= 120

print("RESULTADO: %s" % ("PASS" if ok_all else "FAIL"))
sys.exit(0 if ok_all else 1)
