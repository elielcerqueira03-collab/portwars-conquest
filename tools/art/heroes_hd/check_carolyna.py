"""Conferencia numerica da Carolyna (o autor nao ve imagens).

Compara contra o Elyel (assets/sprites/heroes_v3/elyel.png, linha 0) e contra as metas
da tarefa OC_HEROIS_LOTE1:

  * altura do corpo (sem a arma) de idle0, run1, atkA_strike e heavy_strike: +-2 px;
  * cores por quadro da paleta base (sem o rastro do golpe): meta ~20, maximo 28;
  * px soltos (opaco sem vizinho opaco): 0 em todos os quadros/equipes;
  * nenhum quadro vazio; corpo nao encosta nas bordas (fora a arma);
  * as 4 equipes diferem apenas nas cores da equipe;
  * contraste de luminancia do corpo >= 120.

Uso: python tools/art/heroes_hd/check_carolyna.py
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
ART = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ART))

import hero_hd as H          # noqa: E402
import carolyna as Y           # noqa: E402

FR = H.FRAMES
CELL = H.CELL
EYE_DARK = Y.EYE_DARK


def lum(c):
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def cell_of(sheet, name, team=0):
    i = FR.index(name)
    return sheet[team * CELL:(team + 1) * CELL, i * CELL:(i + 1) * CELL]


def weapon_mask(cell, colors):
    wm = np.zeros(cell.shape[:2], bool)
    for col in colors:
        wm |= np.all(cell == np.array(col, np.uint8), axis=2)
    return wm


def dilate4(m):
    p = np.pad(m, 1)
    out = m.copy()
    out |= p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return out


def body_mask(cell, colors):
    """Opaco sem a arma e sem o contorno colado nela."""
    a = cell[:, :, 3] > 0
    wm = weapon_mask(cell, colors)
    if wm.any():
        a &= ~dilate4(wm)
    return a


def bbox(mask):
    ys, xs = np.nonzero(mask)
    if not len(ys):
        return None
    return (int(xs.min()), int(xs.max()), int(ys.min()), int(ys.max()),
            int(ys.max() - ys.min() + 1), int(xs.max() - xs.min() + 1))


def main():
    P = H.poses()
    Y.tweak_poses(P)
    H.HERO = Y

    sheet = np.array(Image.open(ROOT / "assets" / "sprites" / "heroes_v3" / "carolyna.png").convert("RGBA"))
    elyel = np.array(Image.open(ROOT / "assets" / "sprites" / "heroes_v3" / "elyel.png").convert("RGBA"))

    eweap = {tuple(c) for c in (H.B_BACK, H.B_CORE, H.B_EDGE, H.B_TIP, H.BLADE_OUT)}
    eweap |= {tuple(c) for c in H.RAMPS["gold"] + H.RAMPS["leather"]}
    yweap = set(Y.WEAPON_COLORS)

    arcnames = {n for n in P if P[n].get("arc")}

    def frame_cell(name, team=0, suppress_arc=False):
        if suppress_arc:
            p = dict(P[name])
            p.pop("arc", None)
            return np.array(H.render(p, team).convert("RGBA"))
        return cell_of(sheet, name, team)

    ok = True

    # ---------------- altura do corpo (sem arma) ----------------
    print("== altura do corpo (sem arma) ==")
    for name in ("idle0", "run1", "atkA_strike", "heavy_strike"):
        eb = bbox(body_mask(cell_of(elyel, name), eweap))
        yb = bbox(body_mask(cell_of(sheet, name), yweap))
        dh = yb[4] - eb[4]
        dw = yb[5] - eb[5]
        good = abs(dh) <= 2
        ok &= good
        print("  %-12s  elyel H=%2d W=%2d | carolyna H=%2d W=%2d | dH=%+d %s"
              % (name, eb[4], eb[5], yb[4], yb[5], dh, "OK" if good else "FALHOU"))
        print("               carolyna bbox y=%d..%d x=%d..%d" % (yb[2], yb[3], yb[0], yb[1]))

    # ---------------- cores por quadro (sem o rastro) ----------------
    print("== cores por quadro (sem rastro do golpe) ==")
    counts = []
    for name in FR:
        cell = frame_cell(name, 0, suppress_arc=(name in arcnames))
        k = len({tuple(v) for v in cell.reshape(-1, 4) if v[3] > 0})
        counts.append((k, name))
    kmax, nmax = max(counts)
    mean = sum(k for k, _ in counts) / len(counts)
    good = kmax <= 28 and mean <= 24
    ok &= good
    print("  maximo %d (%s)  media %.2f  | meta ~20, teto 28 %s"
          % (kmax, nmax, mean, "OK" if good else "FALHOU"))
    raw = [len({tuple(v) for v in cell_of(sheet, n).reshape(-1, 4) if v[3] > 0}) for n in FR]
    print("  (incluindo o rastro: max %d; o Elyel tambem passa de 28 nos golpes)" % max(raw))

    # ---------------- px soltos / vazios ----------------
    print("== px soltos e quadros vazios (4 equipes) ==")
    loose = 0
    empty = 0
    for team in range(4):
        for name in FR:
            cell = cell_of(sheet, name, team)
            a = cell[:, :, 3] > 0
            if not a.any():
                empty += 1
                continue
            p = np.pad(a, 1)
            nb = p[:-2, 1:-1].astype(int) + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]
            loose += int((a & (nb == 0)).sum())
    ok &= (loose == 0 and empty == 0)
    print("  soltos %d  vazios %d  %s" % (loose, empty, "OK" if loose == 0 and empty == 0 else "FALHOU"))

    # ---------------- bordas ----------------
    print("== bordas da celula (corpo sem arma; rastro suprimido) ==")
    bad = []
    for name in FR:
        cell = frame_cell(name, 0, suppress_arc=(name in arcnames))
        bm = body_mask(cell, yweap)
        ys, xs = np.nonzero(bm)
        if not len(ys):
            bad.append(name + ":corpo-vazio")
            continue
        if xs.min() < 1 or xs.max() > CELL - 2 or ys.min() < 1:
            bad.append("%s:x%d..%d,y%d" % (name, xs.min(), xs.max(), ys.min()))
    ok &= not bad
    print("  %s" % ("OK (nenhum corpo em x=0/x=31/y=0)" if not bad else "FALHOU: " + ", ".join(bad)))

    # ---------------- equipes ----------------
    print("== equipes (diferenca so nas cores da equipe) ==")
    for t in range(1, 4):
        allowed = {tuple(c) for c in H.TEAM[0]} | {tuple(c) for c in H.TEAM[t]}
        total = 0
        bad_cols = set()
        for name in FR:
            a = cell_of(sheet, name, 0)
            b = cell_of(sheet, name, t)
            diff = np.any(a != b, axis=2) & ((a[:, :, 3] > 0) | (b[:, :, 3] > 0))
            total += int(diff.sum())
            for v in b[diff]:
                if tuple(v) not in allowed and v[3] > 0:
                    bad_cols.add(tuple(v))
            for v in a[diff]:
                if tuple(v) not in allowed and v[3] > 0:
                    bad_cols.add(tuple(v))
        good = total > 0 and not bad_cols
        ok &= good
        print("  equipe %d: %d px diferentes, cores fora da equipe: %s %s"
              % (t, total, sorted(bad_cols) if bad_cols else "nenhuma", "OK" if good else "FALHOU"))

    # ---------------- contraste ----------------
    print("== contraste do corpo ==")
    cols = set()
    for name in FR:
        cell = frame_cell(name, 0, suppress_arc=(name in arcnames))
        bm = body_mask(cell, yweap)
        for v in cell[bm]:
            cols.add(tuple(int(q) for q in v))
    lums = sorted((lum(c), c) for c in cols)
    lo, hi = lums[0], lums[-1]
    contrast = hi[0] - lo[0]
    good = contrast >= 120
    ok &= good
    print("  luminancia %.1f %s ... %.1f %s = %.1f %s"
          % (lo[0], lo[1], hi[0], hi[1], contrast, "OK" if good else "FALHOU"))

    print()
    print("RESULTADO:", "PASSOU" if ok else "FALHOU")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
