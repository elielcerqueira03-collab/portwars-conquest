import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import hero_hd as H

hero = H.load_hero("leonhart")
H.HERO = hero
P = H.poses()
if hasattr(hero, "tweak_poses"):
    hero.tweak_poses(P)

sheet = np.array(Image.open(ROOT / "assets" / "sprites" / "heroes_v3" / "leonhart.png").convert("RGBA"))
elyel = np.array(Image.open(ROOT / "assets" / "sprites" / "heroes_v3" / "elyel.png").convert("RGBA"))
SAMPLES = ["idle0", "run1", "atkA_strike", "heavy_strike"]
FAILS = []


def check(label, ok, detail):
    print(("PASS " if ok else "FAIL ") + label + ": " + detail)
    if not ok:
        FAILS.append(label)


def cell(img, name, team=0):
    col = H.FRAMES.index(name)
    return img[team * H.CELL:(team + 1) * H.CELL, col * H.CELL:(col + 1) * H.CELL]


def rgb3(c):
    return tuple(int(v) for v in c[:3])


def palette(team):
    colors = {H.OUTLINE[:3], hero.RIM_STEEL[:3], hero.RIM_CAPE[:3], hero.BLADE_OUT[:3], hero.EYE_LEAK[:3]}
    colors.update(hero.SLASH_WHITE, hero.SLASH_LIGHT, hero.SLASH_MID)
    for ramp in (hero.GOLD, hero.RED, hero.MANE, hero.BLADE, hero.VISOR, H.TEAM[team]):
        colors.update(rgb3(c) for c in ramp)
    return colors


def body_img(name):
    saved = P[name].get("arc") if name in P else None
    if name in P:
        P[name].pop("arc", None)
    hero.NO_WEAPON = True
    try:
        img = H.frame(name, P, 0)
    finally:
        hero.NO_WEAPON = False
        if saved is not None:
            P[name]["arc"] = saved
    return np.array(img)


def body_mask(name):
    return body_img(name)[:, :, 3] > 0


def visual_mask(name):
    c = cell(sheet, name)
    excluded = {rgb3(v) for v in hero.BLADE} | {hero.SLASH_WHITE, hero.SLASH_LIGHT, hero.SLASH_MID}
    mask = np.zeros((H.CELL, H.CELL), bool)
    for y in range(H.CELL):
        for x in range(H.CELL):
            if c[y, x, 3] > 0 and rgb3(c[y, x]) not in excluded:
                mask[y, x] = True
    return mask


def bbox(mask):
    ys, xs = np.nonzero(mask)
    if not len(ys):
        return None
    return int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())


ELYEL_BLADE = {(76, 35, 92), (141, 87, 218), (215, 189, 255), (246, 238, 255)}
ELYEL_ARC = {(246, 240, 255), (198, 162, 255) }


def elyel_body(name):
    c = cell(elyel, name)
    mask = np.zeros((H.CELL, H.CELL), bool)
    for y in range(H.CELL):
        for x in range(H.CELL):
            if c[y, x, 3] > 0 and rgb3(c[y, x]) not in ELYEL_BLADE and rgb3(c[y, x]) not in ELYEL_ARC:
                mask[y, x] = True
    return mask


palettes = [palette(t) for t in range(4)]
color_counts = []
total_counts = []
empty = 0
loose = 0
for team in range(4):
    for name in H.FRAMES:
        c = cell(sheet, name, team)
        a = c[:, :, 3] > 0
        if not a.any():
            empty += 1
        rgbs = [rgb3(v) for v, vis in zip(c.reshape(-1, 4), a.reshape(-1)) if vis]
        color_counts.append(len({v for v in rgbs if v in palettes[team]}))
        total_counts.append(len(set(rgbs)))
        for y, x in zip(*np.nonzero(a)):
            if not any(0 <= y + dy < H.CELL and 0 <= x + dx < H.CELL and a[y + dy, x + dx]
                       for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                loose += 1

check("quadros vazios", empty == 0, "%d vazios de %d" % (empty, len(H.FRAMES) * 4))
check("pixels soltos", loose == 0, "%d pixels sem vizinho" % loose)
check("cores por quadro (paleta)", max(color_counts) <= 28 and sum(color_counts) / len(color_counts) <= 24,
      "max %d, media %.1f, faixa %d-%d" % (max(color_counts), sum(color_counts) / len(color_counts),
                                           min(color_counts), max(color_counts)))
print("INFO cores brutas (com rastro/transparencia): max %d, media %.1f" % (max(total_counts), sum(total_counts) / len(total_counts)))

heights = []
widths = []
for name in SAMPLES:
    ref = bbox(elyel_body(name))
    ours = bbox(visual_mask(name))
    dh = (ours[3] - ours[1] + 1) - (ref[3] - ref[1] + 1)
    dw = (ours[2] - ours[0] + 1) - (ref[2] - ref[0] + 1)
    heights.append(abs(dh))
    widths.append(abs(dw))
    check("caixa " + name, abs(dh) <= 2 and abs(dw) <= 2,
          "corpo %dx%d vs elyel %dx%d (altura %+d, largura %+d)" %
          (ours[2] - ours[0] + 1, ours[3] - ours[1] + 1, ref[2] - ref[0] + 1, ref[3] - ref[1] + 1, dh, dw))
check("altura do corpo", max(heights) <= 2, "pior desvio %d px" % max(heights))

borders = []
for name in H.FRAMES:
    m = body_mask(name)
    bad = [(int(x), int(y)) for y, x in zip(*np.nonzero(m[:, 0] | m[:, -1] | m[0, :]))]
    if bad:
        borders.append((name, len(bad)))
check("bordas da celula", not borders, str(borders[:6]) if borders else "nenhum pixel do corpo nas bordas laterais/topo")

contrasts = []
for name in SAMPLES:
    m = body_mask(name)
    c = cell(sheet, name)
    lum = 0.2126 * c[:, :, 0].astype(float) + 0.7152 * c[:, :, 1].astype(float) + 0.0722 * c[:, :, 2].astype(float)
    v = lum[m & (c[:, :, 3] > 0)]
    contrasts.append((name, round(float(v.max() - v.min()), 1)))
check("contraste do corpo", min(v for _, v in contrasts) >= 120, str(contrasts))

team_ok = True
team_bad = []
team_rgb = [{rgb3(c) for c in H.TEAM[t]} for t in range(4)]
for i, name in enumerate(H.FRAMES):
    a0 = sheet[0:H.CELL, i * H.CELL:(i + 1) * H.CELL]
    for t in range(1, 4):
        at = sheet[t * H.CELL:(t + 1) * H.CELL, i * H.CELL:(i + 1) * H.CELL]
        if not np.array_equal(a0[:, :, 3] > 0, at[:, :, 3] > 0):
            team_ok = False
            team_bad.append((name, t, "silhueta"))
            continue
        diff = (a0[:, :, 3] == 255) & (at[:, :, 3] == 255) & np.any(a0[:, :, :3] != at[:, :, :3], axis=2)
        for y, x in zip(*np.nonzero(diff)):
            if rgb3(a0[y, x]) not in team_rgb[0] or rgb3(at[y, x]) not in team_rgb[t]:
                team_ok = False
                team_bad.append((name, t, (int(x), int(y))))
check("equipes", team_ok, str(team_bad[:6]) if team_bad else "4 equipes com a mesma silhueta, so as cores de time mudam")

mane_cols = {rgb3(c) for c in hero.MANE}
team_cols = {rgb3(c) for c in H.TEAM[0]}
bright_cols = {rgb3(c) for c in hero.GOLD[3:]}
mane_min, team_min, hem_frames, bright_low = 99, 99, 0, 0
for name in H.FRAMES:
    c = cell(sheet, name, 0)
    q = P.get(name, {})
    waist = H.rnd(21.4 + q.get("bob", 0) * 0.8 + q.get("crouch", 0) * 0.3) + 4
    mane_n = team_n = hem_n = 0
    for y in range(H.CELL):
        for x in range(H.CELL):
            if c[y, x, 3] == 0:
                continue
            k = rgb3(c[y, x])
            if k in mane_cols:
                mane_n += 1
            if k in team_cols:
                team_n += 1
                if y >= waist:
                    hem_n += 1
    mane_min = min(mane_min, mane_n)
    team_min = min(team_min, team_n)
    hem_frames += 1 if hem_n >= 1 else 0
    if name.startswith("roll") or name == "dead2":
        continue
    b = body_img(name)
    bright_low = max(bright_low, sum(1 for y in range(waist - 3, H.CELL) for x in range(H.CELL)
                                     if b[y, x, 3] > 0 and rgb3(b[y, x]) in bright_cols))
check("juba em todos os quadros", mane_min >= 24, "minimo %d px de juba por quadro" % mane_min)
check("cor da equipe em todos os quadros", team_min >= 8, "minimo %d px de time por quadro" % team_min)
check("forro da capa na barra", hem_frames >= 44, "%d de %d quadros com forro na barra" % (hem_frames, len(H.FRAMES)))
check("ouro claro so no peitoral/ombreiras/elmo", bright_low == 0, "%d px claros abaixo da cintura" % bright_low)

print(" RESULTADO: %s" % ("OK" if not FAILS else "FALHOU: " + ", ".join(FAILS)))
sys.exit(1 if FAILS else 0)
