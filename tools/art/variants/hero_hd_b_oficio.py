"""Variante B (oficio de pixel art) do gerador HD do Elyel.

Mesma ideia do tools/art/hero_hd.py (pecas suaves em 8x reduzidas por cor dominante), mas com o
acabamento de pixel art feito em regras:
  * paleta fixa e enxuta (~18 cores) com rampas de matiz deslocado (sombra puxa para violeta, luz para azul frio);
  * sombreamento por FAIXAS GRANDES: 3 niveis (sombra, base, luz); especular so em 1-2 px escolhidos por peca;
  * sem anel interno por peca: separacao por VALOR (pecas de tras um nivel abaixo) e por sombra projetada
    de 1 px so na borda de baixo/tras da peca da frente quando ela cobre o mesmo material;
  * pecas finas de identidade desenhadas DIRETO na grade 32x32 (lamina, guarda, cabo, alca, cinto, visor),
    com angulos travados em declives limpos (0, 1:2, 1:1, 2:1, 90 graus) -> degraus regulares, sem jaggies;
  * filtro de maioria por peca + despeckle global (pixel cuja cor nao existe em nenhum vizinho), com lista branca
    de acentos; correcao de esporas e entalhes de 1 px na silhueta;
  * contorno externo seletivo: quase preto na sombra, tom escuro do material onde a borda recebe luz, violeta
    profundo em volta da lamina; brilho translucido so por fora.

Saida: art_review/hero_hd/variants/b_oficio/ (elyel.png, elyel_review.png, ingame.png, fundos.png)
Uso:   python tools/art/variants/hero_hd_b_oficio.py elyel [quadros...]
"""
import math
import sys
from collections import Counter
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "art_review" / "hero_hd" / "variants" / "b_oficio"
CELL = 32
SS = 8
HI = CELL * SS

FRAMES = [
    "idle0", "idle1", "idle2", "idle3",
    "run0", "run1", "run2", "run3", "run4", "run5",
    "jump", "apex", "fall", "land",
    "atkA_wind", "atkA_strike", "atkA_follow", "atkA_recover",
    "atkB_wind", "atkB_strike", "atkB_follow", "atkB_recover",
    "heavy_wind", "heavy_strike", "heavy_recover",
    "cast_wind", "cast_release", "cast_hold", "cast_recover",
    "block", "hurt0", "hurt1", "dead0", "dead1", "dead2",
    "roll0", "roll1", "roll2", "roll3", "wall", "dash",
    "prejump", "skid", "turn", "runstart", "respawn0", "respawn1", "victory",
]


def C(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


# ------------------------------------------------------------------ paleta fixa (matiz deslocado)
OUTLINE = C("#0D0A16")
RAMPS = {
    # aco negro: sombra puxa para violeta, luz esfria para azul-lavanda; 4 = especular (poucos px)
    "steel": [C("#17121F"), C("#2A223E"), C("#41395F"), C("#686091"), C("#BAB6EA")],
    # capa: niveis 1/2 = pano escuro, 3 = rim violeta (borda iluminada)
    "cape": [C("#17121F"), C("#17121F"), C("#21103A"), C("#5229A8")],
    # violeta de identidade (visor, lamina, brilho): unico violeta saturado do sprite
    "violet": [C("#1C0B38"), C("#3A1A78"), C("#6236C8"), C("#9C6CFF"), C("#E6D6FF")],
    "leather": [C("#3E2415"), C("#8A5428"), C("#C38647")],
    "gold": [C("#B4802C"), C("#F4D36E")],
}
TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
MATS = ["steel", "cape", "violet", "leather", "gold", "team"]
MID = {m: i for i, m in enumerate(MATS)}
LIGHT = np.array([0.45, -0.89])          # direcao PARA a luz (cima e um pouco para a frente)


# ------------------------------------------------------------------ geometria
def capsule_pts(a, b, ra, rb, n=10):
    ax, ay = a; bx, by = b
    ang = math.atan2(by - ay, bx - ax)
    pts = []
    for i in range(n + 1):
        t = ang + math.pi / 2 + math.pi * i / n
        pts.append((bx + math.cos(t - math.pi) * rb, by + math.sin(t - math.pi) * rb))
    for i in range(n + 1):
        t = ang + math.pi / 2 + math.pi * i / n
        pts.append((ax + math.cos(t) * ra, ay + math.sin(t) * ra))
    return pts


def ellipse_pts(cx, cy, rx, ry, rot=0.0, n=24, cut=None):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        x, y = math.cos(t) * rx, math.sin(t) * ry
        if cut is not None and y > cut:
            y = cut
        c, s = math.cos(rot), math.sin(rot)
        pts.append((cx + x * c - y * s, cy + x * s + y * c))
    return pts


def ik(a, b, l1, l2, bend):
    dx, dy = b[0] - a[0], b[1] - a[1]
    d = min(math.hypot(dx, dy), l1 + l2 - 0.01)
    if d < 0.01:
        return (a[0], a[1] + l1)
    ang = math.atan2(dy, dx)
    cosv = max(-1.0, min(1.0, (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)))
    off = math.acos(cosv) * bend
    return (a[0] + math.cos(ang + off) * l1, a[1] + math.sin(ang + off) * l1)


# declives "limpos" de pixel art: (passo maior, passo menor) -> degraus sempre iguais
CLEAN_DIRS = []
for _mx, _my in ((1, 0), (2, 1), (1, 1), (1, 2), (0, 1)):
    for _sx in (1, -1):
        for _sy in (1, -1):
            _v = (_mx * _sx, _my * _sy)
            if _v not in CLEAN_DIRS:
                CLEAN_DIRS.append(_v)


def snap_dir(deg):
    a = math.radians(deg)
    return max(CLEAN_DIRS, key=lambda v: (math.cos(a) * v[0] + math.sin(a) * v[1]) / math.hypot(*v))


def clean_line(x0, y0, step, n):
    """n pixels a partir de (x0,y0) no declive inteiro `step`: degraus regulares (1-1-1 / 2-2-2)."""
    sx, sy = step
    mj = max(abs(sx), abs(sy))
    out = []
    for i in range(n):
        if abs(sx) >= abs(sy):
            k = (i * abs(sy)) // mj
            out.append((x0 + i * (1 if sx > 0 else -1), y0 + k * (1 if sy > 0 else -1)))
        else:
            k = (i * abs(sx)) // mj
            out.append((x0 + k * (1 if sx > 0 else -1), y0 + i * (1 if sy > 0 else -1)))
    return out


def lit_offset(step):
    """Deslocamento de 1 px para o lado da lamina que encara a luz (largura 2 sem buracos)."""
    sx, sy = step
    nx, ny = -sy, sx
    if nx * LIGHT[0] + ny * LIGHT[1] < 0:
        nx, ny = -nx, -ny
    if abs(sx) >= abs(sy):          # lamina deitada: segunda fileira em cima/baixo
        return (0, 1 if ny > 0 else -1)
    return (1 if nx > 0 else -1, 0)


class Part:
    """Peca em alta resolucao: mascara + material. back=True -> rampa um nivel abaixo, sem luz forte."""

    def __init__(self, name, material, width, back=False, flat=None, spec=0, cast=False, maxlv=3):
        self.name = name
        self.material = material
        self.width = width
        self.back = back
        self.flat = flat
        self.spec = spec          # px de especular (nivel 4) pintados no ponto mais voltado a luz
        self.cast = cast          # projeta 1 px de sombra no mesmo material que cobre
        self.maxlv = maxlv
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


class Pix:
    """Peca desenhada direto na grade final: lista de (x, y, material, nivel, protegido)."""

    def __init__(self, name):
        self.name = name
        self.px = []
        self.blade = None
        self.eye = None

    def put(self, x, y, mat, lv, prot=True):
        self.px.append((int(x), int(y), mat, lv, prot))


def shade(mask_np, width_px):
    """3 faixas grandes: 1 sombra (lado oposto a luz), 2 base, 3 luz (lado da luz)."""
    m = mask_np > 127
    lv = np.full(m.shape, 2, dtype=np.int8)

    def shifted(dist):
        dx, dy = int(round(LIGHT[0] * dist)), int(round(LIGHT[1] * dist))
        s = np.zeros_like(m)
        ys = slice(max(0, dy), m.shape[0] + min(0, dy)); yd = slice(max(0, -dy), m.shape[0] + min(0, -dy))
        xs = slice(max(0, dx), m.shape[1] + min(0, dx)); xd = slice(max(0, -dx), m.shape[1] + min(0, -dx))
        s[yd, xd] = m[ys, xs]
        return s

    w = max(SS * 1.0, width_px)
    lv[m & ~shifted(-w * 0.26)] = 1
    lv[m & ~shifted(w * (0.34 if width_px >= 3.5 * SS else 0.28))] = 3
    lv[~m] = -1
    return lv


def majority(lv):
    """Filtro de maioria dentro da peca: px cujo nivel difere dos 4 vizinhos (e >=2 concordam) vira a maioria."""
    out = lv.copy()
    h, w = lv.shape
    for y in range(h):
        for x in range(w):
            v = lv[y, x]
            if v < 0:
                continue
            nb = [lv[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                  if 0 <= y + dy < h and 0 <= x + dx < w and lv[y + dy, x + dx] >= 0]
            if len(nb) >= 3 and v not in nb:
                val, cnt = Counter(nb).most_common(1)[0]
                if cnt >= 2:
                    out[y, x] = val
    return out


def reduce_part(part):
    mnp = np.array(part.mask)
    if part.flat is not None:
        lv = np.where(mnp > 127, part.flat, -1).astype(np.int8)
    else:
        lv = shade(mnp, part.width * SS)
    if part.detail:
        dm = Image.new("L", (HI, HI), 255)
        dd = ImageDraw.Draw(dm)
        for pts, level in part.detail:
            dd.polygon(pts, fill=level)
        dnp = np.array(dm)
        sel = (dnp != 255) & (lv >= 0)
        lv[sel] = dnp[sel]
    out = np.full((CELL, CELL), -1, dtype=np.int8)
    blocks = lv.reshape(CELL, SS, CELL, SS).transpose(0, 2, 1, 3).reshape(CELL, CELL, SS * SS)
    cover = (blocks >= 0).mean(axis=2)
    thr = 0.5 if part.width >= 4 else 0.42
    for y in range(CELL):
        for x in range(CELL):
            if cover[y, x] < thr:
                continue
            vals = blocks[y, x][blocks[y, x] >= 0]
            out[y, x] = np.bincount(vals.astype(np.int64)).argmax()
    if part.flat is None:
        out = majority(out)
        out[out > part.maxlv] = part.maxlv
        if part.back:
            sel = out >= 0
            out[sel] = np.minimum(np.maximum(out[sel] - 1, 0), 1)
    if part.spec:
        ys, xs = np.nonzero(out >= 0)
        if len(ys):
            score = -ys * 1.0 + xs * 0.55
            for i in np.argsort(-score, kind="stable")[:part.spec]:
                out[ys[i], xs[i]] = 4
    return out


# ------------------------------------------------------------------ poses
BASE = dict(bob=0, lean=0.0, ffoot=(19.4, 31.0), bfoot=(11.8, 30.6), fhand=(20.6, 22.4), bhand=(11.4, 22.0),
            sword=-63.4, glow=0.5, cape=0.0, head=(0, 0), crouch=0, guard=False, hurt=False)


def pose(**kw):
    p = dict(BASE)
    p.update(kw)
    return p


def S(x, y):
    return (x * 0.8, y * 0.8)


def poses():
    P = {}
    P["idle0"] = pose()
    P["idle1"] = pose(cape=0.5, glow=0.6)
    P["idle2"] = pose(bob=1, cape=1.0, glow=0.9)
    P["idle3"] = pose(cape=0.6, glow=0.6)
    run = [((26, 38), (12, 36), -1, 0.0), ((25, 39), (14, 34), 0, 0.5), ((22, 36), (17, 39), -1, 1.0),
           ((13, 36), (26, 38), -1, 1.5), ((15, 34), (25, 39), 0, 1.0), ((18, 39), (22, 36), -1, 0.5)]
    for k, (ff, bf, bob, cape) in enumerate(run):
        sw = math.sin(k / 6 * math.tau)
        P["run%d" % k] = pose(bob=bob, lean=1.4, ffoot=S(*ff), bfoot=S(*bf), cape=2.2 + cape,
                              fhand=S(24 + 3 * sw, 28), bhand=S(15 - 4 * sw, 27), sword=-30.0 + 6 * sw)
    P["runstart"] = pose(lean=1.2, ffoot=S(25, 39), bfoot=S(14, 37), cape=1.2, fhand=S(26, 28), bhand=S(13, 28), sword=-40.0)
    P["jump"] = pose(bob=-1, lean=0.4, ffoot=S(23, 35), bfoot=S(16, 38), cape=-1.0, fhand=S(27, 24), bhand=S(13, 25), sword=-70.0)
    P["apex"] = pose(bob=-1, ffoot=S(24, 35), bfoot=S(15, 36), cape=0.5, fhand=S(27, 26), bhand=S(13, 24), sword=-50.0)
    P["fall"] = pose(ffoot=S(24, 38), bfoot=S(15, 37), cape=-2.0, fhand=S(28, 23), bhand=S(12, 23), sword=-35.0)
    P["prejump"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), cape=0.5, fhand=S(26, 30), bhand=S(14, 30))
    P["land"] = pose(bob=2, crouch=3, ffoot=S(25, 39), bfoot=S(13, 39), cape=1.5, fhand=S(27, 31), bhand=S(13, 31), sword=-20.0)
    P["skid"] = pose(bob=1, lean=-1.6, ffoot=S(27, 39), bfoot=S(16, 39), cape=2.5, fhand=S(23, 26), bhand=S(12, 25), sword=-80.0)
    P["turn"] = pose(bob=1, ffoot=S(21, 39), bfoot=S(17, 39), cape=-1.0, fhand=S(22, 28), bhand=S(16, 28), sword=-75.0)
    P["atkA_wind"] = pose(lean=-1.5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(19, 19), bhand=S(13, 26), sword=-135.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.2, ffoot=S(27, 39), bfoot=S(13, 39), fhand=S(23, 25), bhand=S(14, 28), sword=0.0, glow=1.0, cape=1.5)
    P["atkA_follow"] = pose(lean=1.8, bob=1, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(15, 28), sword=30.0, glow=0.8, cape=1.8)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(25, 32), bhand=S(14, 28), sword=40.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.2, ffoot=S(27, 39), bfoot=S(13, 39), fhand=S(25, 25), bhand=S(15, 27), sword=-30.0, glow=1.0, cape=2.0)
    P["atkB_follow"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-90.0, glow=0.8, cape=1.5)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-1.8, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-153.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.6, bob=2, crouch=3, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(24, 30), bhand=S(21, 30), sword=0.0, glow=1.0, cape=2.5)
    P["heavy_recover"] = pose(lean=1.2, bob=2, crouch=2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(16, 30), sword=26.6, glow=0.7, cape=1.5)
    P["cast_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(17, 28), bhand=S(22, 22), sword=-100.0, glow=0.9)
    P["cast_release"] = pose(lean=1.6, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 24), sword=-110.0, glow=1.0, cape=1.5)
    P["cast_hold"] = pose(lean=1.2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 25), sword=-110.0, glow=1.0, cape=1.2)
    P["cast_recover"] = pose(lean=0.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(21, 28), bhand=S(24, 27), sword=-80.0, glow=0.6)
    P["block"] = pose(lean=-0.8, bob=1, crouch=1, ffoot=S(25, 39), bfoot=S(13, 39), fhand=S(27, 22), bhand=S(25, 26), sword=-90.0, guard=True, glow=1.0)
    P["hurt0"] = pose(lean=-2.4, ffoot=S(23, 39), bfoot=S(14, 39), fhand=S(22, 25), bhand=S(11, 24), sword=-140.0, head=(-1, 0), cape=2.5, hurt=True)
    P["hurt1"] = pose(lean=-1.6, bob=1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(23, 27), bhand=S(12, 26), sword=-120.0, head=(-1, 1), cape=1.5, hurt=True)
    P["dead0"] = pose(lean=-0.8, bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 33), bhand=S(14, 33), sword=20.0, glow=0.2, head=(0, 1))
    P["dead1"] = pose(lean=1.6, bob=5, crouch=6, ffoot=S(25, 39), bfoot=S(15, 39), fhand=S(28, 36), bhand=S(16, 35), sword=5.0, glow=0.1, head=(1, 2))
    P["wall"] = pose(lean=-0.8, ffoot=S(24, 37), bfoot=S(20, 39), fhand=S(26, 24), bhand=S(25, 29), sword=-150.0, cape=-1.5)
    P["dash"] = pose(lean=3.2, bob=2, crouch=2, ffoot=S(28, 38), bfoot=S(10, 37), fhand=S(22, 29), bhand=S(11, 27), sword=0.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(25, 13), bhand=S(13, 28), sword=-90.0, glow=1.0, cape=1.0)
    return P


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def elyel_parts(p, team):
    """Lista de pecas (Part em alta resolucao ou Pix na grade final), de tras para frente."""
    hipx, hipy = 15.4, 21.4 + p["bob"] * 0.8
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.0, shy + 1.0), (shx - 1.8, shy + 1.0)
    parts = []
    # capa escura (sombra) com rim violeta
    sw = p["cape"] * 0.8
    cape = Part("cape", "cape", 5.0, flat=2)
    bot = min(30.0, hipy + 5.8)
    hem_l = (bsh[0] - 4.0 - sw * 1.4, bot)
    cape.poly([(bsh[0] - 0.5, shy - 0.8), (fsh[0] - 0.4, shy - 0.4), (shx + 0.2 - sw * 0.3, bot - 1.5), (shx - 3 - sw * 1.2, bot + 0.5),
               hem_l, (bsh[0] - 2.8 - sw * 0.8, shy + 4)])
    # duas dobras verticais (1 px de sombra) que acompanham o vento da capa
    for k, fx in enumerate((bsh[0] - 1.2, bsh[0] - 2.8)):
        top = shy + 2.5 + k * 1.5
        cape.paint([(fx - 0.45, top), (fx + 0.45, top), (fx + 0.45 - sw * (0.8 + 0.6 * k), bot - 0.2),
                    (fx - 0.45 - sw * (0.8 + 0.6 * k), bot - 0.2)], 1)
    cape.rim = True
    parts.append(cape)
    # braco de tras (um nivel mais escuro)
    bh = (p["bhand"][0] + p["lean"] * 0.4, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.6, 3.4, 1)
    barm = Part("barm", "steel", 2.6, back=True)
    barm.poly(capsule_pts(bsh, belb, 1.4, 1.2)); barm.poly(capsule_pts(belb, bh, 1.2, 1.3))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.5, 1.4))
    parts.append(barm)
    # bainha de couro pendurada no quadril de tras, em 45 graus (forma o X com a alca)
    sc = Pix("scabbard")
    s0 = (int(round(hipx - 1.0)), int(round(hipy + 0.0)))
    sl_ = clean_line(s0[0], s0[1], (-1, 1), 7)
    for i, (x, y) in enumerate(sl_):
        last = i == len(sl_) - 1
        sc.put(x, y, "gold" if last else "leather", 0 if last else 1, prot=False)
        if not last:
            sc.put(x - 1, y, "leather", 2 if i < 2 else 1, prot=False)
    parts.append(sc)
    # perna de tras (inteira um nivel abaixo)
    bf = p["bfoot"]
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("bleg", "steel", 3.0, back=True)
    bleg.poly(capsule_pts(bhip, bkn, 1.7, 1.5))
    bleg.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.45, 1.3))
    bleg.poly([(bf[0] - 1.6, bf[1] - 2.2), (bf[0] + 1.8, bf[1] - 1.6), (bf[0] + 3.0, bf[1] + 0.4), (bf[0] - 1.7, bf[1] + 0.4)])
    parts.append(bleg)
    # tronco: peito largo, cintura estreita (triangulo invertido) e saiote
    torso = Part("torso", "steel", 6.0)
    torso.poly([(bsh[0] - 1.5, shy), (fsh[0] + 1.0, shy - 0.2), (fsh[0] + 1.7, shy + 2.6), (hipx + 2.2, hipy - 1.2),
                (hipx + 2.6, hipy + 2.4), (hipx - 2.6, hipy + 2.4), (hipx - 2.2, hipy - 1.2), (bsh[0] - 1.8, shy + 3)])
    # placa do peito: plano de luz grande (le como volume sem chuvisco)
    torso.paint([(shx - 0.6, shy + 0.2), (fsh[0] + 1.0, shy + 0.0), (fsh[0] + 1.5, shy + 2.6), (shx + 1.6, shy + 3.6), (shx - 0.6, shy + 2.2)], 3)
    parts.append(torso)
    # cinto de couro + fivela (no lugar da faixa da equipe) -- direto na grade
    belt = Pix("belt")
    by_ = int(round(hipy - 0.6))
    xl, xr = int(round(hipx - 2.4)), int(round(hipx + 2.2))
    for x in range(xl, xr + 1):
        belt.put(x, by_, "leather", 1, prot=False)
    belt.put(int(round(hipx + 0.6)), by_, "gold", 0)
    parts.append(belt)
    # alca de couro diagonal 45 graus, 2 px (marca do Elyel) + fivela 2x2 -- direto na grade
    strap = Pix("strap")
    sx0, sy0 = int(round(bsh[0] - 1.2)), int(round(shy + 0.0))
    n = max(3, by_ - sy0)
    sl = clean_line(sx0, sy0, (1, 1), n)
    for (x, y) in sl:
        strap.put(x + 1, y, "leather", 2, prot=False)
        strap.put(x, y, "leather", 1, prot=False)
    mx, my = sl[n // 2]
    strap.put(mx, my, "gold", 1); strap.put(mx + 1, my, "gold", 0)
    strap.put(mx, my + 1, "gold", 0); strap.put(mx + 1, my + 1, "gold", 0)
    parts.append(strap)
    # perna da frente
    ff = p["ffoot"]
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("fleg", "steel", 3.2, cast=True)
    fleg.poly(capsule_pts(fhip, fkn, 1.8, 1.6))
    parts.append(fleg)
    fgr = Part("fgr", "steel", 2.8, cast=True, spec=1)
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.55, 1.35))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.3), (ff[0] + 1.9, ff[1] - 1.7), (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.8, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.4, 1.2))     # joelheira
    parts.append(fgr)
    # elmo de topo reto (great helm) com cantos chanfrados
    hx = shx + 0.6 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    helm = Part("helm", "steel", 7.0, cast=True, spec=2)
    helm.poly([(hx - 3.4, hy - 2.6), (hx - 2.4, hy - 3.8), (hx + 2.8, hy - 3.8), (hx + 3.8, hy - 2.8), (hx + 3.8, hy + 2.6),
               (hx + 2.8, hy + 3.4), (hx - 2.4, hy + 3.4), (hx - 3.4, hy + 2.4)])
    parts.append(helm)
    # crista (pluma da equipe) saindo do topo para tras
    crest = Part("crest", "team", 1.8, maxlv=3)
    crest.poly([(hx - 1.2, hy - 3.4), (hx - 0.2, hy - 5.6), (hx - 1.4, hy - 7.2), (hx - 3.4, hy - 6.6), (hx - 2.8, hy - 5.4), (hx - 2.6, hy - 3.4)])
    parts.append(crest)
    # visor: fenda escura com luz violeta e olho aceso na frente -- direto na grade
    vis = Pix("visor")
    vy = int(math.floor(hy - 0.6))
    vx0, vx1 = int(round(hx - 2.2)), int(round(hx + 3.4))
    if p["hurt"]:
        for x in range(vx0 + 2, vx1 + 1):
            vis.put(x, vy, "violet", 1)
    else:
        for x in range(vx0, vx1 + 1):
            front = x >= vx1 - 1
            vis.put(x, vy, "violet", 3 if front else 2)
            vis.put(x, vy + 1, "violet", 2 if front else 1)
        vis.put(vx1, vy, "violet", 4)
        vis.eye = (vx1, vy)
    parts.append(vis)
    # braco da frente com ombreira
    fh = (p["fhand"][0] + p["lean"] * 0.4, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.6, 3.4, 1)
    farm = Part("farm", "steel", 2.8, cast=True)
    farm.poly(capsule_pts(fsh, felb, 1.5, 1.3)); farm.poly(capsule_pts(felb, fh, 1.3, 1.4))
    parts.append(farm)
    paul = Part("paul", "steel", 4.4, cast=True, spec=1)
    paul.poly(ellipse_pts(fsh[0] + 0.1, fsh[1] - 0.4, 2.5, 1.9, cut=0.9))
    parts.append(paul)
    # espada: lamina, guarda, cabo e pomo -- direto na grade, declive travado
    step = snap_dir(p["sword"])
    hxi, hyi = int(round(fh[0])), int(round(fh[1]))
    sw_ = Pix("sword")
    off = lit_offset(step)
    # comprimento adaptativo: a ponta (forma da lamina) tem de caber na celula; ate 15 px
    L = 15
    full = clean_line(hxi, hyi, step, L + 2)
    while L > 8:
        x, y = full[L + 1]
        if 0 <= x < CELL - 1 and 1 <= y < CELL - 1 and 0 <= x + off[0] < CELL - 1 and 1 <= y + off[1] < CELL - 1:
            break
        L -= 1
    line = full[:L + 2]
    blade_px = []
    for i, (x, y) in enumerate(line[2:]):
        if i == L - 1:
            sw_.put(x, y, "violet", 4)
            blade_px.append((x, y))
            continue
        core = 1 if i == 0 else 2
        edge = 1 if i == 0 else (4 if i in (L - 2, L // 2 - 1) else 3)
        sw_.put(x, y, "violet", core)
        sw_.put(x + off[0], y + off[1], "violet", edge)
        blade_px += [(x, y), (x + off[0], y + off[1])]
    # guarda perpendicular de 5 px (dourado, centro claro)
    gx, gy = line[1]
    perp = (-step[1], step[0])
    pm = max(abs(perp[0]), abs(perp[1]))
    pu = (int(round(perp[0] / pm)), int(round(perp[1] / pm)))
    for k in (-2, -1, 0, 1, 2):
        sw_.put(gx + pu[0] * k, gy + pu[1] * k, "gold", 1 if k == 0 else 0)
    # cabo (2 px) e pomo
    back = clean_line(hxi, hyi, (-step[0], -step[1]), 4)
    for (x, y) in back[1:3]:
        sw_.put(x, y, "leather", 1)
    sw_.put(back[3][0], back[3][1], "gold", 1)
    sw_.blade = blade_px
    if step[0] < 0 and step[1] <= 0:
        # lamina erguida para tras (preparacao, dano): passa ATRAS do elmo e da crista, nao corta o visor
        idx = next(i for i, q in enumerate(parts) if q.name == "helm")
        parts.insert(idx, sw_)
    else:
        parts.append(sw_)
    # luva por cima do cabo
    glove = Part("glove", "steel", 2.8)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.45, 1.35))
    parts.append(glove)
    if p["guard"]:
        shield = Part("shield", "violet", 1.5, flat=2)
        shield.poly(ellipse_pts(fh[0] + 3.6, fh[1] + 1.0, 1.4, 6.0))
        shield.paint(ellipse_pts(fh[0] + 3.2, fh[1] + 1.0, 0.6, 5.2), 3)
        parts.append(shield)
    return parts


# ------------------------------------------------------------------ composicao + pos-processamento
def color_of(mat, lv, team):
    if mat == "cape" and lv == 5:
        return TEAM[team][2]
    if mat == "team":
        return TEAM[team][min(4, lv)]
    r = RAMPS[mat]
    return r[max(0, min(lv, len(r) - 1))]


def render(p, team):
    parts = elyel_parts(p, team)
    mat = np.full((CELL, CELL), -1, dtype=np.int8)
    lvm = np.full((CELL, CELL), -1, dtype=np.int8)
    pid = np.full((CELL, CELL), -1, dtype=np.int16)
    prot = np.zeros((CELL, CELL), dtype=bool)
    blade, eye = [], None
    for k, part in enumerate(parts):
        if isinstance(part, Pix):
            for x, y, m, v, pr in part.px:
                if 0 <= x < CELL and 0 <= y < CELL:
                    mat[y, x] = MID[m]; lvm[y, x] = v; pid[y, x] = k; prot[y, x] = pr
            if part.blade is not None:
                blade = part.blade
            if part.eye is not None:
                eye = part.eye
            continue
        lv = reduce_part(part)
        occ = lv >= 0
        if getattr(part, "rim", False):
            # rim violeta na borda externa de tras/cima (luz de recorte) e forro da equipe na barra
            pad = np.pad(occ, 1)
            left_open = ~pad[1:-1, :-2]
            up_open = ~pad[:-2, 1:-1]
            down_open = ~pad[2:, 1:-1]
            lv[occ & (left_open | up_open) & ~down_open] = 3
            lv[occ & down_open] = 5
        if part.cast:
            # sombra projetada de 1 px no mesmo material, logo abaixo / atras da peca da frente
            pad = np.pad(occ, 1)
            below = pad[:-2, 1:-1]
            behind = pad[1:-1, 2:]
            sh = (below | behind) & ~occ & (mat == MID[part.material]) & (pid != k) & ~prot
            lvm[sh] = np.minimum(lvm[sh], 0)
        mat[occ] = MID[part.material]; lvm[occ] = lv[occ]; pid[occ] = k; prot[occ] = (lv[occ] == 4) | ((part.material == "cape") & (lv[occ] >= 3))
    despeckle(mat, lvm, prot)
    fix_silhouette(mat, lvm, prot)
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    for y, x in zip(*np.nonzero(mat >= 0)):
        img[y, x] = color_of(MATS[mat[y, x]], int(lvm[y, x]), team)
    outline(img, mat, lvm, set(blade), eye, p["glow"])
    return Image.fromarray(img, "RGBA")


def despeckle(mat, lvm, prot):
    """Px opaco cuja cor nao aparece em nenhum dos 4 vizinhos recebe a cor majoritaria (mesmo material)."""
    h, w = mat.shape
    for _ in range(2):
        code = np.where(mat >= 0, mat.astype(np.int16) * 16 + lvm, -1)
        for y in range(h):
            for x in range(w):
                c = code[y, x]
                if c < 0 or prot[y, x]:
                    continue
                nb = [code[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                      if 0 <= y + dy < h and 0 <= x + dx < w]
                nb = [n for n in nb if n >= 0]
                if len(nb) < 3 or c in nb:
                    continue
                same = [n for n in nb if n // 16 == c // 16]
                if len(same) >= 2:
                    v, _cnt = Counter(same).most_common(1)[0]
                    lvm[y, x] = v % 16


def fix_silhouette(mat, lvm, prot):
    """Esporas de 1 px (so 1 vizinho opaco) somem; entalhes de 1 px (3+ vizinhos opacos) sao preenchidos."""
    h, w = mat.shape
    soft = (MID["steel"], MID["cape"])
    for _ in range(2):
        a = mat >= 0
        for y in range(h):
            for x in range(w):
                nbs = [(y + dy, x + dx) for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= y + dy < h and 0 <= x + dx < w]
                on = [(yy, xx) for yy, xx in nbs if a[yy, xx]]
                if a[y, x] and not prot[y, x] and len(on) <= 1 and mat[y, x] in soft:
                    mat[y, x] = -1; lvm[y, x] = -1
                elif not a[y, x] and len(on) >= 3:
                    ms = [(int(mat[yy, xx]), int(lvm[yy, xx])) for yy, xx in on if not prot[yy, xx] and mat[yy, xx] in soft]
                    if len(ms) >= 3:
                        m, v = Counter(ms).most_common(1)[0][0]
                        mat[y, x] = m; lvm[y, x] = v


def outline(img, mat, lvm, blade, eye, glow):
    """Contorno externo seletivo + brilho translucido da lamina e do olho por fora."""
    a = img[:, :, 3] > 0
    h, w = a.shape
    dark_of = {MID["steel"]: RAMPS["steel"][1], MID["cape"]: RAMPS["violet"][0]}
    ring = []
    for y in range(h):
        for x in range(w):
            if a[y, x]:
                continue
            nb = {}
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < h and 0 <= xx < w and a[yy, xx]:
                    nb[(dy, dx)] = (yy, xx)
            if not nb:
                continue
            col = OUTLINE
            inside = list(nb.values())
            if any((xx, yy) in blade for yy, xx in inside) and all(
                    (xx, yy) in blade or mat[yy, xx] in (MID["violet"], MID["gold"]) for yy, xx in inside):
                col = RAMPS["violet"][0]      # lamina: contorno violeta profundo
            else:
                # sel-out: borda de cima/frente encostada em px iluminado -> tom escuro do material
                for (dy, dx), (yy, xx) in nb.items():
                    if (dy, dx) in ((1, 0), (0, -1)) and mat[yy, xx] in dark_of and lvm[yy, xx] >= 3:
                        col = dark_of[int(mat[yy, xx])]
                        break
            ring.append((y, x, col))
    for y, x, col in ring:
        img[y, x] = col
    if eye is not None:
        ex, ey = eye
        if ex + 1 < w and tuple(img[ey, ex + 1]) == OUTLINE:
            img[ey, ex + 1] = RAMPS["violet"][1]
    # brilho translucido fora do contorno (1 px, so em ataque/magia)
    if glow >= 0.6:
        # halo continuo: px transparente encostado (4-viz.) no contorno violeta da lamina
        al = int(80 * glow)
        solid = img[:, :, 3] > 0
        vrim = np.all(img == np.array(RAMPS["violet"][0], np.uint8), axis=2)
        pad = np.pad(vrim, 1)
        near = pad[:-2, 1:-1] | pad[1:-1, :-2]            # so acima / a frente do contorno (lado da luz)
        img[near & ~solid] = (140, 96, 240, al)
    if eye is not None and glow >= 0.5:
        ex, ey = eye
        xx = ex + 2
        if 0 <= xx < w and img[ey, xx, 3] == 0:
            img[ey, xx] = (156, 108, 255, 90)


def rot90(img, k):
    for _ in range(k % 4):
        img = img.transpose(Image.Transpose.ROTATE_270)
    return img


def frame(name, P, team):
    if name.startswith("roll"):
        base = render(pose(bob=4, crouch=6, ffoot=S(24, 39), bfoot=S(16, 39), fhand=S(25, 31), bhand=S(16, 31),
                           sword=-170.0, head=(1, 3), cape=0.5, glow=0.6), team)
        return rot90(base, int(name[-1]))
    if name == "dead2":
        base = render(pose(ffoot=S(22, 39), bfoot=S(16, 39), fhand=S(25, 30), bhand=S(14, 30), sword=80.0, glow=0.0), team)
        lying = base.transpose(Image.Transpose.ROTATE_90)
        out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
        out.paste(lying, (1, 9), lying)
        return out
    return render(P[name], team)


# ------------------------------------------------------------------ pranchas de revisao
def bg_strip(path, x0, x1):
    """Recorte 1x (as capturas estao em 6x) de um trecho limpo de fundo."""
    im = Image.open(path).convert("RGBA")
    small = im.resize((im.width // 6, im.height // 6), Image.NEAREST)
    return small.crop((x0, 0, x1, small.height))


def ingame(sheet, names=("idle0", "atkA_strike", "run1")):
    """Simulacao no jogo: 3 quadros originais (esq.) e 3 novos (dir.) sobre fundos reais e chapados; salva em 2x."""
    frames = [sheet.crop((FRAMES.index(n) * CELL, 0, FRAMES.index(n) * CELL + CELL, CELL)) for n in names]
    old = Image.open(ROOT / "assets" / "sprites" / "heroes32.png").convert("RGBA")
    oldf = [old.crop((FRAMES.index(n) * 32, 0, FRAMES.index(n) * 32 + 32, 32)) for n in names]
    src = ROOT / "art_review" / "hero_hd"
    W = 8 + 34 * 6
    rows = []
    for fn, x0, x1, gnd in (("comparacao_vale.png", 87, 127, 53), ("comparacao_santuario.png", 80, 99, 54)):
        strip = bg_strip(src / fn, x0, x1)
        panel = Image.new("RGBA", (W, strip.height), (0, 0, 0, 255))
        x, flip = 0, False
        mirror = strip.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        while x < W:      # repeticao espelhada: sem emendas duras de gradiente
            panel.alpha_composite(mirror if flip else strip, (x, 0)); x += strip.width; flip = not flip
        rows.append((panel, gnd))
    flat = Image.new("RGBA", (W, 60), C("#2A2240"))
    ImageDraw.Draw(flat).rectangle((0, 53, W, 60), fill=C("#4E8A3A"))
    rows.append((flat, 53))
    out = Image.new("RGBA", (W, sum(r.height for r, _ in rows)), (0, 0, 0, 255))
    y = 0
    for r, gnd in rows:
        out.alpha_composite(r, (0, y))
        gy = y + gnd - CELL
        for i, f in enumerate(oldf):
            out.alpha_composite(f, (2 + i * 34, gy))
        for i, f in enumerate(frames):
            out.alpha_composite(f, (6 + (i + 3) * 34, gy))
        y += r.height
    out.resize((out.width * 2, out.height * 2), Image.NEAREST).save(OUT / "ingame.png")
    out.resize((out.width * 5, out.height * 5), Image.NEAREST).save(OUT / "ingame_5x.png")


def fundos(sheet):
    """Teste de leitura: 4 quadros em 1x e 2x sobre 4 fundos + silhueta em 1 bit (salvo em 2x)."""
    picks = ["idle0", "run1", "atkA_strike", "heavy_wind"]
    bgs = ["#2A1F45", "#5DAA48", "#C9D8C0", "#121018"]
    fr = [sheet.crop((FRAMES.index(n) * CELL, 0, FRAMES.index(n) * CELL + CELL, CELL)) for n in picks]
    cw = 34 * 4 + 68 * 4
    out = Image.new("RGBA", (cw, 70 * 5), (0, 0, 0, 255))
    for r, b in enumerate(bgs):
        ImageDraw.Draw(out).rectangle((0, r * 70, cw, r * 70 + 69), fill=C(b))
        for i, f in enumerate(fr):
            out.alpha_composite(f, (1 + i * 34, r * 70 + 19))
            out.alpha_composite(f.resize((64, 64), Image.NEAREST), (34 * 4 + i * 68, r * 70 + 3))
    ImageDraw.Draw(out).rectangle((0, 280, cw, 349), fill=(255, 255, 255, 255))
    for i, f in enumerate(fr):
        a = np.array(f)[:, :, 3] > 200
        sil = np.zeros((CELL, CELL, 4), np.uint8); sil[a] = (0, 0, 0, 255)
        s = Image.fromarray(sil, "RGBA")
        out.alpha_composite(s, (1 + i * 34, 299))
        out.alpha_composite(s.resize((64, 64), Image.NEAREST), (34 * 4 + i * 68, 283))
    out.resize((out.width * 2, out.height * 2), Image.NEAREST).save(OUT / "fundos.png")


def main():
    hero = sys.argv[1] if len(sys.argv) > 1 else "elyel"
    only = sys.argv[2:] if len(sys.argv) > 2 else None
    P = poses()
    OUT.mkdir(parents=True, exist_ok=True)
    names = only or FRAMES
    sheet = Image.new("RGBA", (CELL * len(FRAMES), CELL * 4), (0, 0, 0, 0))
    for team in range(4 if not only else 1):
        for name in names:
            sheet.paste(frame(name, P, team), (FRAMES.index(name) * CELL, team * CELL))
    if not only:
        sheet.save(OUT / ("%s.png" % hero))
    picks = ["idle0", "run1", "run4", "jump", "atkA_wind", "atkA_strike", "heavy_wind", "heavy_strike",
             "cast_release", "block", "hurt0", "dash"]
    if only:
        picks = only
    sc = 6
    old = Image.open(ROOT / "assets" / "sprites" / "heroes32.png").convert("RGBA")
    rev = Image.new("RGBA", (len(picks) * CELL * sc, CELL * sc * 2), (38, 30, 60, 255))
    for i, n in enumerate(picks):
        f = FRAMES.index(n)
        a = sheet.crop((f * CELL, 0, f * CELL + CELL, CELL)).resize((CELL * sc, CELL * sc), Image.NEAREST)
        b = old.crop((f * 32, 0, f * 32 + 32, 32)).resize((CELL * sc, CELL * sc), Image.NEAREST)
        rev.alpha_composite(a, (i * CELL * sc, 0))
        rev.alpha_composite(b, (i * CELL * sc, CELL * sc))
    rev.save(OUT / ("%s_review.png" % hero))
    for n in picks:
        f = FRAMES.index(n)
        px = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))).reshape(-1, 4)
        cols = {tuple(c) for c in px if c[3] == 255}
        print("%-14s %2d cores" % (n, len(cols)))
    if not only or "idle0" in names and "atkA_strike" in names and "run1" in names:
        ingame(sheet)
    if not only:
        fundos(sheet)
    print("ok")


if __name__ == "__main__":
    main()
