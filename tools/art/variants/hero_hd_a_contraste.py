"""Variante A (CONTRASTE E VALORES) do heroi HD Elyel.

Copia de tools/art/hero_hd.py com outra direcao de arte:
  * estrutura de valores forte: armadura ESCURA puxada para o violeta (blacksteel), malha quase preta,
    capa em violeta-sombra; o claro fica so no visor, no gume da lamina, no topo do elmo/ombreira;
  * pecas de identidade desenhadas DIRETO na grade 32x32 (sem passar pelo HD): visor (fenda violeta com
    olho aceso), lamina violeta longa em angulos limpos (1:0, 2:1, 1:1, 1:2), guarda dourada, alca de couro
    marrom de 2 px em diagonal com fivela, cinto de couro;
  * sombreamento em 3 niveis (sombra/base/luz) + especular so no elmo e na ombreira; pecas de tras um
    nivel mais escuras; sem anel interno (so 1 px de separacao embaixo/atras das pecas da frente);
  * filtro de maioria por peca + despeckle final: sem pixel solto;
  * cor da equipe concentrada em 2 marcas grandes: ponta da crista e barra da capa.

Saida: art_review/hero_hd/variants/a_contraste/ (elyel.png, elyel_review.png, test_fundos.png, ingame.png)
Uso:   python tools/art/variants/hero_hd_a_contraste.py elyel [quadros...]
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "art_review" / "hero_hd" / "variants" / "a_contraste"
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


# rampas: 0 sombra profunda, 1 sombra, 2 base, 3 luz, 4 especular
RAMPS = {
    "steel": [C("#16121F"), C("#28213C"), C("#3A3158"), C("#5A4E88"), C("#A49AD8")],
    "mail": [C("#16121F"), C("#1C1729"), C("#28213C"), C("#3A3158"), C("#3A3158")],
    "cape": [C("#1F0F38"), C("#1F0F38"), C("#33175C"), C("#4C2385"), C("#8D57DA")],
    "leather": [C("#1C120C"), C("#4A2C18"), C("#7D5433"), C("#A8703C"), C("#D09060")],
    "gold": [C("#3B2511"), C("#7A5322"), C("#B98830"), C("#E5BC57"), C("#FFE7A1")],
}
# pecas de tras: rampa deslocada um nivel para baixo (separa por valor, sem contorno)
RAMPS["steel_b"] = [RAMPS["steel"][0], RAMPS["steel"][0], RAMPS["steel"][1], RAMPS["steel"][2], RAMPS["steel"][2]]
RAMPS["mail_b"] = [RAMPS["mail"][0], RAMPS["mail"][0], RAMPS["mail"][1], RAMPS["mail"][1], RAMPS["mail"][1]]

# cores de identidade (pintadas direto na grade)
VIOLET_DK = C("#381A63")
VIOLET = C("#8D57DA")
VIOLET_LT = C("#C29BFF")
EDGE = C("#EBDDFF")
HOT = C("#F6EEFF")
SLIT = C("#1A0D2E")
VIOLET_MD = C("#5E2EA0")
GOLD_DK = C("#B98830")
GOLD = C("#E5BC57")
GOLD_LT = C("#FFE7A1")
LEA_DK = C("#5A3820")
LEA = C("#8A5A34")
LEA_LT = C("#B67D47")

TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
OUTLINE = C("#0B0912")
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


def line_px(x0, y0, x1, y1):
    """Bresenham inteiro."""
    pts = []
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        pts.append((x0, y0))
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy; x0 += sx
        if e2 <= dx:
            err += dx; y0 += sy
    return pts


class Part:
    """Peca desenhada em alta resolucao: mascara + material."""

    def __init__(self, material, flat=None, spec=False, sep=False, maxlv=4, key=None):
        self.material = material
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []
        self.flat = flat
        self.spec = spec          # pode ter especular (nivel 4)
        self.sep = sep            # 1 px escuro embaixo/atras sobre o que ja existe (peca da frente)
        self.maxlv = maxlv
        self.key = key            # nome da mascara final (para camadas de grade que pintam so sobre ela)
        self.post = None          # funcao(lv) -> lv, depois da reducao

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


def shade(mask_np, width_px, spec):
    """3 faixas largas (sombra/base/luz) + sombra profunda e especular so em pecas grandes."""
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
    big = width_px >= 4.5 * SS
    lv[m & ~shifted(-w * 0.42)] = 1                   # sombra larga embaixo/atras
    if big:
        lv[m & ~shifted(-w * 0.12)] = 0               # sombra profunda so em peca grande
    lv[m & ~shifted(w * 0.32)] = 3                    # luz: faixa no topo/frente
    if spec and big:
        lv[m & ~shifted(w * 0.07)] = 4                # especular fino (elmo, ombreira)
    lv[~m] = -1
    return lv


def majority(lv):
    """Pixel cujo nivel nao aparece em nenhum vizinho da mesma peca recebe o nivel mais comum deles."""
    out = lv.copy()
    h, w = lv.shape
    for y in range(h):
        for x in range(w):
            v = lv[y, x]
            if v < 0 or v >= 9:
                continue
            nb = [lv[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                  if 0 <= y + dy < h and 0 <= x + dx < w and 0 <= lv[y + dy, x + dx] < 9]
            if len(nb) >= 2 and v not in nb:
                out[y, x] = np.bincount(np.array(nb, dtype=np.int64)).argmax()
    return out


def reduce_part(part, width_px):
    mnp = np.array(part.mask)
    if part.flat is not None:
        lv = np.where(mnp > 127, part.flat, -1).astype(np.int8)
    else:
        lv = shade(mnp, width_px, part.spec)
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
    thr = 0.5 if width_px >= 4.5 * SS else 0.42
    for y in range(CELL):
        for x in range(CELL):
            if cover[y, x] < thr:
                continue
            vals = blocks[y, x][blocks[y, x] >= 0]
            out[y, x] = np.bincount(vals.astype(np.int64)).argmax()
    if part.flat is None:
        out = majority(out)
    out[(out >= 0) & (out < 9) & (out > part.maxlv)] = part.maxlv
    if part.post:
        out = part.post(out)
    return out


# ------------------------------------------------------------------ poses
BASE = dict(bob=0, lean=0.0, ffoot=(19.8, 31.2), bfoot=(11.8, 30.8), fhand=(19.6, 22.2), bhand=(11.4, 21.6),
            sword=-63.0, glow=0.5, cape=0.0, head=(0, 0), crouch=0, guard=False, hurt=False)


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
    P["idle2"] = pose(bob=1, cape=1.0, fhand=(19.6, 22.6), bhand=(11.4, 22.0), glow=0.8)
    P["idle3"] = pose(cape=0.6, glow=0.6)
    run = [((26, 38), (12, 36), -1, 0.0), ((25, 39), (14, 34), 0, 0.5), ((22, 36), (17, 39), -1, 1.0),
           ((13, 36), (26, 38), -1, 1.5), ((15, 34), (25, 39), 0, 1.0), ((18, 39), (22, 36), -1, 0.5)]
    for k, (ff, bf, bob, cape) in enumerate(run):
        sw = math.sin(k / 6 * math.tau)
        P["run%d" % k] = pose(bob=bob, lean=1.6, ffoot=S(*ff), bfoot=S(*bf), cape=2.2 + cape,
                              fhand=S(23 + 4 * sw, 28), bhand=S(15 - 4 * sw, 27), sword=-28.0 + 8 * sw)
    P["runstart"] = pose(lean=1.2, ffoot=S(25, 39), bfoot=S(14, 37), cape=1.2, fhand=S(26, 28), bhand=S(13, 28), sword=-40.0)
    P["jump"] = pose(bob=-1, lean=0.4, ffoot=S(23, 35), bfoot=S(16, 38), cape=-1.0, fhand=S(27, 24), bhand=S(13, 25), sword=-70.0)
    P["apex"] = pose(bob=-1, ffoot=S(24, 35), bfoot=S(15, 36), cape=0.5, fhand=S(27, 26), bhand=S(13, 24), sword=-50.0)
    P["fall"] = pose(ffoot=S(24, 38), bfoot=S(15, 37), cape=-2.0, fhand=S(28, 23), bhand=S(12, 23), sword=-35.0)
    P["prejump"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), cape=0.5, fhand=S(26, 30), bhand=S(14, 30))
    P["land"] = pose(bob=2, crouch=3, ffoot=S(25, 39), bfoot=S(13, 39), cape=1.5, fhand=S(27, 31), bhand=S(13, 31), sword=-20.0)
    P["skid"] = pose(bob=1, lean=-1.6, ffoot=S(27, 39), bfoot=S(16, 39), cape=2.5, fhand=S(23, 26), bhand=S(12, 25), sword=-80.0)
    P["turn"] = pose(bob=1, ffoot=S(21, 39), bfoot=S(17, 39), cape=-1.0, fhand=S(22, 28), bhand=S(16, 28), sword=-75.0)
    P["atkA_wind"] = pose(lean=-1.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(19, 20), bhand=S(13, 26), sword=-120.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.6, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(24, 24.5), bhand=S(14, 28), sword=-8.0, glow=1.0, cape=1.5)
    P["atkA_follow"] = pose(lean=2.0, bob=1, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(25, 28), bhand=S(15, 28), sword=26.0, glow=0.8, cape=1.8)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(23, 29), bhand=S(14, 28), sword=26.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.6, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(25, 25), bhand=S(15, 27), sword=-26.0, glow=1.0, cape=2.0)
    P["atkB_follow"] = pose(lean=1.6, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-95.0, glow=0.8, cape=1.5)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-2.0, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-150.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.8, bob=2, crouch=3, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(25, 29), bhand=S(23, 29), sword=12.0, glow=1.0, cape=2.5)
    P["heavy_recover"] = pose(lean=1.2, bob=2, crouch=2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(16, 30), sword=25.0, glow=0.7, cape=1.5)
    P["cast_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(17, 28), bhand=S(22, 22), sword=-100.0, glow=0.9)
    P["cast_release"] = pose(lean=1.6, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 24), sword=-110.0, glow=1.0, cape=1.5)
    P["cast_hold"] = pose(lean=1.2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 25), sword=-110.0, glow=1.0, cape=1.2)
    P["cast_recover"] = pose(lean=0.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(21, 28), bhand=S(24, 27), sword=-80.0, glow=0.6)
    P["block"] = pose(lean=-0.8, bob=1, crouch=1, ffoot=S(25, 39), bfoot=S(13, 39), fhand=S(27, 22), bhand=S(25, 26), sword=-95.0, guard=True, glow=1.0)
    P["hurt0"] = pose(lean=-2.4, ffoot=S(23, 39), bfoot=S(14, 39), fhand=S(22, 25), bhand=S(11, 24), sword=-140.0, head=(-1, 0), cape=2.5, hurt=True)
    P["hurt1"] = pose(lean=-1.6, bob=1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(23, 27), bhand=S(12, 26), sword=-120.0, head=(-1, 1), cape=1.5, hurt=True)
    P["dead0"] = pose(lean=-0.8, bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 33), bhand=S(14, 33), sword=20.0, glow=0.2, head=(0, 1))
    P["dead1"] = pose(lean=1.6, bob=5, crouch=6, ffoot=S(25, 39), bfoot=S(15, 39), fhand=S(28, 36), bhand=S(16, 35), sword=5.0, glow=0.1, head=(1, 2))
    P["wall"] = pose(lean=-0.8, ffoot=S(24, 37), bfoot=S(20, 39), fhand=S(26, 24), bhand=S(25, 29), sword=-150.0, cape=-1.5)
    P["dash"] = pose(lean=3.2, bob=2, crouch=2, ffoot=S(28, 38), bfoot=S(10, 37), fhand=S(26, 29), bhand=S(11, 27), sword=8.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(24, 19), bhand=S(13, 28), sword=-90.0, glow=1.0, cape=1.0)
    return P


# ------------------------------------------------------------------ camadas desenhadas na grade final
def snap_dir(deg):
    """Angulo -> passo inteiro limpo (1:0, 2:1, 1:1, 1:2, 0:1 e simetricos)."""
    opts = [(1, 0), (2, 1), (1, 1), (1, 2), (0, 1)]
    a = math.radians(deg)
    ux, uy = math.cos(a), math.sin(a)
    best = None
    for bx, by in opts:
        for sx in (1, -1):
            for sy in (1, -1):
                vx, vy = bx * sx, by * sy
                d = (vx * ux + vy * uy) / math.hypot(vx, vy)
                if best is None or d > best[0]:
                    best = (d, vx, vy)
    return best[1], best[2]


class Grid:
    """Pixels pintados direto na celula final (travados contra a limpeza)."""

    def __init__(self, img, lock, tag):
        self.img, self.lock, self.tag = img, lock, tag

    def put(self, x, y, col, tag=None, only_on=None):
        if 0 <= x < CELL and 0 <= y < CELL:
            if only_on is not None and not only_on[y, x]:
                return
            self.img[y, x] = col
            self.lock[y, x] = True
            self.tag[y, x] = tag or ""


def sgn(v):
    return (v > 0) - (v < 0)


def draw_sword(g, p, fh):
    vx, vy = snap_dir(p["sword"])
    steep = abs(vy) > abs(vx)
    n = max(1, round(14.0 / math.hypot(vx, vy)))          # ~14 px de lamina
    hx, hy = int(round(fh[0])), int(round(fh[1]))
    ux, uy = sgn(vx), sgn(vy)
    # cabo atras da mao e pomo
    g.put(hx - ux, hy - uy, LEA)
    g.put(hx - 2 * ux, hy - 2 * uy, GOLD)
    # lamina comeca 2 passos a frente da mao
    sx, sy = hx + 2 * ux, hy + 2 * uy
    while n > 1 and not (1 <= sx + vx * n <= CELL - 2 and 1 <= sy + vy * n <= CELL - 2):
        n -= 1                                            # a ponta nunca sai da celula
    core = line_px(sx, sy, sx + vx * n, sy + vy * n)
    ln = len(core)
    ed = (1, 0) if steep else (0, -1)                     # lado do gume (para a luz)
    for i, (x, y) in enumerate(core):
        if i == ln - 1:
            g.put(x, y, HOT, "edge")
            continue
        g.put(x, y, VIOLET, "blade")
        if i < ln - 2:
            g.put(x + ed[0], y + ed[1], EDGE, "edge")
        if i < ln * 0.5:
            g.put(x - ed[0], y - ed[1], VIOLET_DK, "blade")
    # guarda perpendicular, 5 px, centro claro
    gx, gy = hx + ux, hy + uy
    if abs(vx) == abs(vy):
        pv = (-uy, ux)
    else:
        pv = (1, 0) if steep else (0, 1)
    for k in range(-2, 3):
        g.put(gx + pv[0] * k, gy + pv[1] * k, GOLD_DK if abs(k) == 2 else GOLD)
    g.put(gx, gy, GOLD_LT)
    return core


def draw_strap(g, a, b, mask):
    """Alca de couro 2 px (claro em cima, base embaixo), so sobre o tronco; fivela 2x2."""
    pts = line_px(int(round(a[0])), int(round(a[1])), int(round(b[0])), int(round(b[1])))
    for x, y in pts:
        g.put(x, y, LEA_LT, only_on=mask)
    for x, y in pts:
        if not g.lock[y + 1, x] or tuple(g.img[y + 1, x]) != LEA_LT:
            g.put(x, y + 1, LEA, only_on=mask)
    mx, my = pts[len(pts) // 2]
    g.put(mx, my, GOLD, only_on=mask); g.put(mx, my + 1, GOLD_DK, only_on=mask)


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def elyel_layers(p, team):
    """Camadas de tras para frente: ('hd', Part, largura) ou ('grid', funcao(g, mascaras))."""
    hipx, hipy = 15.4, 21.4 + p["bob"] * 0.8
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.3
    fsh, bsh = (shx + 2.0, shy + 1.0), (shx - 1.8, shy + 1.0)
    L = []
    info = {}
    # capa escura: violeta-sombra, barra na cor da equipe
    sw = p["cape"] * 0.8
    cape = Part("cape")
    bot = min(30.2, hipy + 6.0)
    cape.poly([(bsh[0] - 0.5, shy - 0.8), (fsh[0], shy - 0.4), (shx + 0.5 - sw * 0.3, bot - 1.5), (shx - 2.5 - sw * 1.2, bot + 0.6),
               (bsh[0] - 3.9 - sw * 1.3, bot), (bsh[0] - 3.0 - sw * 0.7, shy + 3.5)])

    def cape_post(lv):
        occ = lv >= 0
        below = np.zeros_like(occ); below[:-1] = occ[1:]
        hem = occ & ~below
        lv2 = lv.copy()
        lv2[hem] = 9
        above = np.zeros_like(occ); above[:-1] = hem[1:]
        lv2[above & occ & ~hem] = 12
        return lv2
    cape.post = cape_post
    L.append(("hd", cape, 5.0))
    # braco de tras (um nivel mais escuro)
    bh = (p["bhand"][0] + p["lean"] * 0.4, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.5, 1)
    barm = Part("steel_b", maxlv=3)
    barm.poly(capsule_pts(bsh, belb, 1.4, 1.2)); barm.poly(capsule_pts(belb, bh, 1.2, 1.3))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.5, 1.4))
    L.append(("hd", barm, 2.6))
    # perna de tras
    bf = (p["bfoot"][0], p["bfoot"][1] - 0.4)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("mail_b", maxlv=2)
    bleg.poly(capsule_pts(bhip, bkn, 1.6, 1.4))
    L.append(("hd", bleg, 3.0))
    bgr = Part("steel_b", maxlv=3)
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.4, 1.25))
    bgr.poly([(bf[0] - 1.5, bf[1] - 2.2), (bf[0] + 1.8, bf[1] - 1.6), (bf[0] + 2.9, bf[1] + 0.4), (bf[0] - 1.6, bf[1] + 0.4)])
    L.append(("hd", bgr, 2.6))
    # tronco: peito largo, cintura estreita (triangulo invertido), saiote curto
    torso = Part("steel", key="torso")
    torso.poly([(bsh[0] - 1.6, shy), (fsh[0] + 1.2, shy - 0.2), (fsh[0] + 1.9, shy + 2.6), (hipx + 2.1, hipy - 1.2),
                (hipx + 2.6, hipy + 2.2), (hipx - 2.8, hipy + 2.2), (hipx - 2.3, hipy - 1.2), (bsh[0] - 1.9, shy + 3)])
    L.append(("hd", torso, 6.0))

    def g_torso(g, masks):
        tm = masks["torso"]
        by = int(round(hipy - 0.6))
        for x in range(CELL):
            g.put(x, by, LEA_DK, only_on=tm)
        # alca diagonal: ombro da frente -> quadril de tras (forma o X com a lamina)
        draw_strap(g, (fsh[0] + 0.4, shy + 0.6), (hipx - 3.0, hipy + 0.2), tm)
    L.append(("grid", g_torso))
    # perna da frente
    ff = p["ffoot"]
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("mail", maxlv=3, sep=True)
    fleg.poly(capsule_pts(fhip, fkn, 1.7, 1.5))
    L.append(("hd", fleg, 3.2))
    fgr = Part("steel", maxlv=3, sep=True)
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.5, 1.3))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.3), (ff[0] + 1.9, ff[1] - 1.7), (ff[0] + 3.1, ff[1] + 0.4), (ff[0] - 1.7, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.4, 1.2))     # joelheira
    L.append(("hd", fgr, 2.8))
    # elmo de topo reto (great helm), cantos chanfrados, crista para tras
    hx = shx + 0.6 + p["head"][0] * 0.8
    hy = shy - 3.5 + p["head"][1] * 0.8
    crest = Part("cape", flat=2)
    crest.poly([(hx - 0.6, hy - 3.2), (hx + 0.2, hy - 5.3), (hx - 1.0, hy - 6.7), (hx - 2.8, hy - 6.3), (hx - 2.6, hy - 3.2)])
    crest.paint([(hx + 0.4, hy - 5.4), (hx - 1.0, hy - 7.2), (hx - 1.4, hy - 6.2), (hx - 0.2, hy - 4.6)], 3)
    L.append(("hd", crest, 2.0))
    helm = Part("steel", spec=True, key="helm")
    helm.poly([(hx - 3.1, hy + 3.0), (hx - 3.3, hy - 2.4), (hx - 2.4, hy - 3.5), (hx + 2.5, hy - 3.5), (hx + 3.5, hy - 2.5),
               (hx + 3.7, hy + 1.8), (hx + 2.8, hy + 3.1)])
    L.append(("hd", helm, 7.0))

    def g_helm(g, masks):
        hm = masks["helm"]
        tx, ty = int(round(hx - 1.6)), int(round(hy - 6.3))
        g.put(tx, ty, TEAM[team][3]); g.put(tx - 1, ty, TEAM[team][2])
        g.put(tx, ty + 1, TEAM[team][2]); g.put(tx - 1, ty + 1, TEAM[team][1])
        vy = int(round(hy - 0.4))
        x0, x1 = int(round(hx - 2.0)), int(round(hx + 2.9))
        if p["hurt"]:
            for x in range(x0 + 2, x1 + 1):
                g.put(x, vy, VIOLET_DK, only_on=hm)
            g.put(x1, vy, VIOLET, only_on=hm)
            return
        for x in range(x0, x1 + 1):
            g.put(x, vy, VIOLET if x < x1 - 1 else VIOLET_LT, "visor", only_on=hm)
            g.put(x, vy + 1, VIOLET_MD if x < x1 else VIOLET, only_on=hm)
            g.put(x, vy - 1, SLIT, only_on=hm)
        g.put(x1, vy, HOT, "eye", only_on=hm)
        info["eye"] = (x1, vy)
    L.append(("grid", g_helm))
    # braco da frente com ombreira compacta
    fh = (p["fhand"][0] + p["lean"] * 0.4, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.5, 1)
    farm = Part("steel", maxlv=3, sep=True)
    farm.poly(capsule_pts(fsh, felb, 1.45, 1.25)); farm.poly(capsule_pts(felb, fh, 1.25, 1.3))
    L.append(("hd", farm, 2.8))
    paul = Part("steel", spec=True, sep=True)
    paul.poly(ellipse_pts(fsh[0] + 0.1, fsh[1] - 0.3, 2.6, 2.0, cut=1.0))
    L.append(("hd", paul, 4.6))

    def g_sword(g, masks):
        info["blade"] = draw_sword(g, p, fh)
    L.append(("grid", g_sword))
    glove = Part("steel", maxlv=3)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.5, 1.4))
    L.append(("hd", glove, 2.8))
    if p["guard"]:
        def g_shield(g, masks):
            cx, cy = int(round(fh[0] + 3.6)), int(round(fh[1] + 1.0))
            for y in range(cy - 5, cy + 6):
                g.put(cx, y, VIOLET, "edge")
                g.put(cx + 1, y, EDGE if abs(y - cy) < 4 else VIOLET_LT, "edge")
        L.append(("grid", g_shield))
    return L, info


SPECIAL = {9: ("team", 2), 12: ("team", 1), 10: ("gold", 3)}


def render(p, team):
    layers, info = elyel_layers(p, team)
    ramps = dict(RAMPS); ramps["team"] = TEAM[team]
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    lock = np.zeros((CELL, CELL), dtype=bool)
    tag = np.full((CELL, CELL), "", dtype=object)
    masks = {}
    mat = np.full((CELL, CELL), "", dtype=object)
    lvm = np.full((CELL, CELL), -1, dtype=np.int8)
    g = Grid(img, lock, tag)
    for layer in layers:
        if layer[0] == "grid":
            layer[1](g, masks)
            continue
        _, part, width = layer
        lv = reduce_part(part, width * SS)
        occ = lv >= 0
        if part.sep:
            # 1 px escuro so embaixo e atras da peca, onde ja ha outra peca (separacao por valor)
            pad = np.pad(occ, 1)
            ring = (pad[:-2, 1:-1] | pad[1:-1, 2:]) & ~occ & (img[:, :, 3] > 200) & ~lock
            img[ring] = ramps[part.material][0]
        for y, x in zip(*np.nonzero(occ)):
            v = int(lv[y, x])
            if v in SPECIAL:
                rp, lvl = SPECIAL[v]
                img[y, x] = ramps[rp][lvl]
            else:
                ramp = ramps[part.material]
                img[y, x] = ramp[min(v, len(ramp) - 1)]
            lock[y, x] = False
            tag[y, x] = ""
            mat[y, x] = part.material
            lvm[y, x] = v
        if part.key:
            masks[part.key] = occ.copy()
    rim_light(img, lock, mat, lvm, ramps)
    despeckle(img, lock)
    # contorno externo
    solid = img[:, :, 3] > 200
    pad = np.pad(solid, 1)
    near = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~solid
    img[near] = OUTLINE
    # brilho da lamina: 1 px translucido em volta do gume, so fora da silhueta
    amt = p["glow"]
    if amt >= 0.6:
        a = int(110 * amt)
        for y, x in zip(*np.nonzero(tag == "edge")):
            for oy, ox in ((-1, 0), (0, 1), (-1, 1), (1, 0), (0, -1)):
                yy, xx = y + oy, x + ox
                if 0 <= yy < CELL and 0 <= xx < CELL and img[yy, xx, 3] == 0:
                    img[yy, xx] = (180, 120, 255, a)
    cleanup(img)
    return Image.fromarray(img, "RGBA")


def rim_light(img, lock, mat, lvm, ramps):
    """Luz de recorte: pixel de aco/malha na borda de cima ou da frente da silhueta sobe para o nivel 3
    (a armadura escura nunca cola no fundo escuro); capa so na borda de cima."""
    solid = img[:, :, 3] > 200
    pad = np.pad(solid, 1)
    up_open = ~pad[:-2, 1:-1]
    right_open = ~pad[1:-1, 2:]
    for y, x in zip(*np.nonzero(solid & ~lock)):
        m, v = mat[y, x], lvm[y, x]
        if m in ("steel", "mail") and 1 <= v <= 2 and (up_open[y, x] or right_open[y, x]):
            img[y, x] = ramps[m][3]
        elif m == "cape" and 1 <= v <= 2 and up_open[y, x]:
            img[y, x] = ramps[m][3]


def despeckle(img, lock):
    """Pixel do HD cuja cor nao aparece em nenhum dos 4 vizinhos, com 3+ vizinhos iguais, vira a cor deles."""
    h, w = img.shape[:2]
    src = img.copy()
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            if lock[y, x] or src[y, x, 3] < 200:
                continue
            c = tuple(src[y, x])
            nb = [tuple(src[y + dy, x + dx]) for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))]
            if c in nb:
                continue
            cnt = {}
            for n in nb:
                if n[3] > 200:
                    cnt[n] = cnt.get(n, 0) + 1
            if cnt:
                best, k = max(cnt.items(), key=lambda kv: kv[1])
                if k >= 3:
                    img[y, x] = best


def cleanup(img):
    """Pixel de contorno sozinho (sem vizinho opaco de cor) some."""
    a = img[:, :, 3] > 200
    h, w = a.shape
    for y in range(h):
        for x in range(w):
            if a[y, x] and tuple(img[y, x]) == OUTLINE:
                nb = [img[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                      if 0 <= y + dy < h and 0 <= x + dx < w]
                if sum(1 for n in nb if n[3] > 200 and tuple(n) != OUTLINE) == 0:
                    img[y, x] = (0, 0, 0, 0)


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


# ------------------------------------------------------------------ pranchas de conferencia
def test_backgrounds(sheet, names):
    """idle0/run1/atkA_strike/heavy_wind em 1x e 2x sobre 4 fundos do jogo + silhueta 1 bit (linha de baixo)."""
    bgs = [(42, 31, 69), (93, 170, 72), (201, 216, 192), (18, 16, 24)]
    picks = [n for n in ["idle0", "run1", "atkA_strike", "heavy_wind"] if n in names] or names[:4]
    cw = CELL * 3 + 8
    out = Image.new("RGBA", (len(bgs) * len(picks) * cw, CELL * 4 + 24), (128, 128, 128, 255))
    for bi, bg in enumerate(bgs):
        for pi, n in enumerate(picks):
            f = FRAMES.index(n)
            fr = sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))
            x0 = (bi * len(picks) + pi) * cw
            tile = Image.new("RGBA", (cw, CELL * 2 + 16), bg + (255,))
            tile.alpha_composite(fr, (2, 16))
            tile.alpha_composite(fr.resize((CELL * 2, CELL * 2), Image.NEAREST), (CELL + 6, 8))
            out.alpha_composite(tile, (x0, 0))
            if bi == 0:
                a = np.array(fr)[:, :, 3] > 200
                sil = Image.fromarray(np.where(a, 0, 255).astype(np.uint8), "L").convert("RGBA")
                out.alpha_composite(sil.resize((CELL * 2, CELL * 2), Image.NEAREST), (x0 + 4, CELL * 2 + 20))
    return out.resize((out.width * 2, out.height * 2), Image.NEAREST)


def ingame(sheet):
    """Simulacao no jogo, escala 2x (1 px do mundo = 2 px): recortes reais do Vale e do Santuario
    (capturas reduzidas de 6x para 2x, so trechos sem personagens) e um fundo chapado violeta + grama.
    Em cada faixa: Elyel ORIGINAL idle0 | novo idle0 | novo atkA_strike | novo run1."""
    old = Image.open(ROOT / "assets" / "sprites" / "heroes32.png").convert("RGBA")
    frs = [old.crop((0, 0, 32, 32))]
    for n in ("idle0", "atkA_strike", "run1"):
        f = FRAMES.index(n)
        frs.append(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL)))
    frs = [f.resize((64, 64), Image.NEAREST) for f in frs]
    tw, th = 96, 120
    rows = []
    for fn, x0, ground in (("comparacao_vale.png", 370, 108), ("comparacao_santuario.png", 310, 111)):
        path = ROOT / "art_review" / "hero_hd" / fn
        if not path.exists():
            continue
        bg = Image.open(path).convert("RGBA").resize((400, 120), Image.NEAREST)   # 6x -> 2x
        tile = bg.crop((x0 // 3, 0, x0 // 3 + tw, th))
        rows.append((tile, ground))
    flat = Image.new("RGBA", (tw, th), (42, 34, 64, 255))
    ImageDraw.Draw(flat).rectangle((0, 100, tw, th), fill=(78, 138, 58, 255))
    rows.append((flat, 100))
    out = Image.new("RGBA", (tw * len(frs), th * len(rows)), (0, 0, 0, 255))
    for r, (tile, ground) in enumerate(rows):
        for k, fr in enumerate(frs):
            t = tile.copy()
            t.alpha_composite(fr, ((tw - 64) // 2, ground - 64 + 2))
            out.alpha_composite(t, (k * tw, r * th))
    d = ImageDraw.Draw(out)
    for k in range(1, len(frs)):
        d.line((k * tw, 0, k * tw, out.height), fill=(0, 0, 0, 255))
    return out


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
    picks = ["idle0", "run1", "run4", "jump", "atkA_wind", "atkA_strike", "heavy_strike", "cast_release", "block", "hurt0", "dash"]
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
    test_backgrounds(sheet, names).save(OUT / "test_fundos.png")
    if all(n in names for n in ("idle0", "atkA_strike", "run1")):
        ingame(sheet).save(OUT / "ingame.png")
    for n in ("idle0", "atkA_strike"):
        if n in names:
            f = FRAMES.index(n)
            fr = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL)))
            cols = {tuple(c) for c in fr.reshape(-1, 4) if c[3] > 200}
            print("cores %s:" % n, len(cols))
    print("ok")


if __name__ == "__main__":
    main()
