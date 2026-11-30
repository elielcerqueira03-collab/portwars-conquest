"""Variante C (silhueta e proporcoes) do gerador HD do Elyel.

Copia de tools/art/hero_hd.py, trabalhada so aqui. Saidas em art_review/hero_hd/variants/c_silhueta/.

Pipeline (por quadro):
  1. pecas grandes (capa, tronco, elmo, pluma, ombreiras, membros) sao poligonos suaves em SS x a resolucao final,
     posicionados por um esqueleto (quadril, ombros, maos, pes, IK);
  2. sombreado por FAIXAS GRANDES recortadas pela forma (3 niveis em peca fina, ate 5 so em peca grande);
  3. reducao pela cor dominante de cada bloco SSxSS + filtro de maioria (tira px soltos);
  4. pecas de identidade desenhadas DIRETO na grade 32x32 (lamina, guarda, cabo, visor, alca, cinto),
     com angulos limpos (0, 2:1, 1:1, 1:2, 90);
  5. sem anel interno: separacao so por valor (pecas de tras um nivel mais escuras) e por 1 px de sombra
     embaixo/atras das pecas da frente; contorno externo #0B0912 e brilho violeta no contorno da lamina.

Uso:   python tools/art/variants/hero_hd_c_silhueta.py elyel            (48 quadros x 4 equipes + pranchas)
       python tools/art/variants/hero_hd_c_silhueta.py elyel idle0 run1 (so alguns quadros, equipe azul)
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "art_review" / "hero_hd" / "variants" / "c_silhueta"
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


# rampas: 0 sombra profunda, 1 sombra, 2 base, 3 luz, 4 brilho
# armadura NEGRA puxada para o violeta: o corpo vive nos niveis 1-2, a luz e so uma borda
RAMPS = {
    "steel": [C("#120F1C"), C("#211C33"), C("#342E4E"), C("#544A78"), C("#8E85BE"), C("#B9B4E0")],
    "mail": [C("#120F1C"), C("#120F1C"), C("#211C33"), C("#342E4E"), C("#342E4E")],
    "leather": [C("#1C120C"), C("#4A2C18"), C("#8A5630"), C("#B87A45"), C("#D69A62")],
    "cape": [C("#0E0718"), C("#1F0F38"), C("#33175C"), C("#4C2385"), C("#8D57DA")],
    "violet": [C("#1A0D2E"), C("#381A63"), C("#5E2EA0"), C("#8D57DA"), C("#C29BFF"), C("#EBDDFF")],
    "gold": [C("#3B2511"), C("#9A6A26"), C("#C8912E"), C("#E5BC57"), C("#FFE7A1")],
    "visor": [C("#1A0D2E"), C("#5E2EA0"), C("#8D57DA"), C("#D7BDFF"), C("#F6EEFF")],
}
TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
OUTLINE = C("#0B0912")
BLADE_GLOW = C("#33175C")          # contorno aceso em volta da lamina nos ataques
LIGHT = np.array([0.45, -0.89])     # direcao PARA a luz (cima e um pouco para a frente)

# cores da lamina (faixas chapadas)
B_BACK, B_CORE, B_EDGE, B_TIP = C("#4C2385"), C("#8D57DA"), C("#D7BDFF"), C("#F6EEFF")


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


def rnd(v):
    """Arredonda metade para longe do zero (desenho simetrico na grade)."""
    return int(math.floor(abs(v) + 0.5)) * (1 if v >= 0 else -1)


class Part:
    """Peca desenhada em alta resolucao: mascara + material."""

    def __init__(self, material, flat=None, back=False, sep=False, big=False, maxlv=None, name=""):
        self.kind = "hd"
        self.material = material
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []
        self.flat = flat          # nivel fixo (sem sombreado)
        self.back = back          # peca de tras: rampa um nivel abaixo, sem luz
        self.sep = sep            # 1 px de sombra embaixo/atras dela sobre o que ja existe
        self.big = big            # peca grande: pode ter sombra profunda e brilho
        self.maxlv = maxlv
        self.name = name

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


class PixelPart:
    """Peca desenhada direto na grade final: {(y, x): cor}. fn(ctx) pode gerar os px na hora de compor."""

    def __init__(self, name, fn):
        self.kind = "px"
        self.name = name
        self.fn = fn


def shade(mask_np, width_px, big):
    """Niveis por faixas grandes: base 2, sombra 1 no lado oposto a luz, luz 3 na borda de cima/frente.
    Pecas grandes ganham sombra profunda 0 e um fio de brilho 4."""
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
    lv[m & ~shifted(-w * 0.34)] = 1
    lv[m & ~shifted(w * (0.30 if big else 0.34))] = 3
    if big:
        lv[m & ~shifted(-w * 0.10)] = 0
        if width_px >= 5 * SS:
            lv[m & ~shifted(w * 0.07)] = 4
    lv[~m] = -1
    return lv


def despeckle(lv):
    """Px cujo nivel nao aparece em nenhum vizinho da mesma peca recebe o nivel da maioria dos vizinhos."""
    out = lv.copy()
    h, w = lv.shape
    for y in range(h):
        for x in range(w):
            v = lv[y, x]
            if v < 0 or v >= 9:
                continue
            nb = [lv[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                  if 0 <= y + dy < h and 0 <= x + dx < w and 0 <= lv[y + dy, x + dx] < 9]
            if len(nb) >= 3 and v not in nb:
                out[y, x] = np.bincount(np.array(nb, dtype=np.int64)).argmax()
    return out


def reduce_part(part, width_px):
    """Alta resolucao -> celula: cobertura minima e nivel dominante de cada bloco."""
    mnp = np.array(part.mask)
    if part.flat is not None:
        lv = np.where(mnp > 127, part.flat, -1).astype(np.int8)
    else:
        lv = shade(mnp, width_px, part.big)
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
    thr = 0.5 if part.big else 0.42
    for y in range(CELL):
        for x in range(CELL):
            if cover[y, x] < thr:
                continue
            vals = blocks[y, x][blocks[y, x] >= 0]
            out[y, x] = np.bincount(vals.astype(np.int64)).argmax()
    if part.flat is None:
        out = despeckle(out)
    if part.back:
        sel = (out >= 0) & (out < 9)
        out[sel] = np.clip(out[sel] - 1, 0, 2)
    if part.maxlv is not None:
        sel = (out >= 0) & (out < 9)
        out[sel] = np.minimum(out[sel], part.maxlv)
    return out


# ------------------------------------------------------------------ poses
# idle ereto, base em V, espada erguida para a frente (vazio entre lamina e corpo)
BASE = dict(bob=0, lean=0.0, ffoot=(19.6, 31.0), bfoot=(11.4, 31.0), fhand=(21.4, 20.8), bhand=(11.0, 21.6),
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
    P["idle1"] = pose(cape=0.5, glow=0.6, fhand=(21.4, 21.2))
    P["idle2"] = pose(bob=1, cape=1.0, glow=0.8, fhand=(21.4, 21.4), bhand=(11.0, 22.4))
    P["idle3"] = pose(cape=0.6, glow=0.6)
    run = [((26, 38), (12, 37), -1, 0.0), ((25, 39), (14, 35), 0, 0.5), ((22, 37), (17, 39), -1, 1.0),
           ((13, 37), (26, 38), -1, 1.5), ((15, 35), (25, 39), 0, 1.0), ((18, 39), (22, 37), -1, 0.5)]
    for k, (ff, bf, bob, cape) in enumerate(run):
        sw = math.sin(k / 6 * math.tau)
        P["run%d" % k] = pose(bob=bob, lean=1.8, ffoot=S(*ff), bfoot=S(*bf), cape=2.4 + cape,
                              fhand=S(25 + 4 * sw, 28), bhand=S(15 - 4 * sw, 27), sword=-30.0 + 8 * sw)
    P["runstart"] = pose(lean=1.4, ffoot=S(25, 39), bfoot=S(14, 37), cape=1.2, fhand=S(26, 28), bhand=S(13, 28), sword=-40.0)
    P["jump"] = pose(bob=-1, lean=0.4, ffoot=S(23, 35), bfoot=S(16, 38), cape=-1.0, fhand=S(27, 24), bhand=S(13, 25), sword=-70.0)
    P["apex"] = pose(bob=-1, ffoot=S(24, 35), bfoot=S(15, 36), cape=0.5, fhand=S(27, 26), bhand=S(13, 24), sword=-50.0)
    P["fall"] = pose(ffoot=S(24, 38), bfoot=S(15, 37), cape=-2.0, fhand=S(28, 23), bhand=S(12, 23), sword=-35.0)
    P["prejump"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), cape=0.5, fhand=S(26, 30), bhand=S(14, 30))
    P["land"] = pose(bob=2, crouch=3, ffoot=S(25, 39), bfoot=S(13, 39), cape=1.5, fhand=S(27, 31), bhand=S(13, 31), sword=-20.0)
    P["skid"] = pose(bob=1, lean=-1.8, ffoot=S(27, 39), bfoot=S(16, 39), cape=2.5, fhand=S(23, 26), bhand=S(12, 25), sword=-80.0)
    P["turn"] = pose(bob=1, ffoot=S(21, 39), bfoot=S(17, 39), cape=-1.0, fhand=S(22, 28), bhand=S(16, 28), sword=-75.0)
    P["atkA_wind"] = pose(lean=-1.4, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(19, 20), bhand=S(13, 26), sword=-120.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.4, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(26.5, 24), bhand=S(14, 28), sword=-22.0, glow=1.0, cape=2.0)
    P["atkA_follow"] = pose(lean=1.8, bob=1, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(15, 28), sword=38.0, glow=0.8, cape=1.8)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(25, 32), bhand=S(14, 28), sword=40.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.4, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(30, 24), bhand=S(15, 27), sword=-30.0, glow=1.0, cape=2.2)
    P["atkB_follow"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-95.0, glow=0.8, cape=1.5)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-1.8, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-150.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.6, bob=2, crouch=3, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(29, 31), bhand=S(26, 31), sword=12.0, glow=1.0, cape=2.5)
    P["heavy_recover"] = pose(lean=1.2, bob=2, crouch=2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(16, 30), sword=25.0, glow=0.7, cape=1.5)
    P["cast_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(17, 28), bhand=S(22, 22), sword=-100.0, glow=0.9)
    P["cast_release"] = pose(lean=1.8, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 24), sword=-110.0, glow=1.0, cape=1.5)
    P["cast_hold"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 25), sword=-110.0, glow=1.0, cape=1.2)
    P["cast_recover"] = pose(lean=0.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(21, 28), bhand=S(24, 27), sword=-80.0, glow=0.6)
    P["block"] = pose(lean=-0.8, bob=1, crouch=1, ffoot=S(25, 39), bfoot=S(13, 39), fhand=S(27, 22), bhand=S(25, 26), sword=-95.0, guard=True, glow=1.0)
    P["hurt0"] = pose(lean=-2.4, ffoot=S(23, 39), bfoot=S(14, 39), fhand=S(22, 25), bhand=S(11, 24), sword=-140.0, head=(-1, 0), cape=2.5, hurt=True)
    P["hurt1"] = pose(lean=-1.6, bob=1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(23, 27), bhand=S(12, 26), sword=-120.0, head=(-1, 1), cape=1.5, hurt=True)
    P["dead0"] = pose(lean=-0.8, bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 33), bhand=S(14, 33), sword=20.0, glow=0.2, head=(0, 1))
    P["dead1"] = pose(lean=1.6, bob=5, crouch=6, ffoot=S(25, 39), bfoot=S(15, 39), fhand=S(28, 36), bhand=S(16, 35), sword=5.0, glow=0.1, head=(1, 2))
    P["wall"] = pose(lean=-0.8, ffoot=S(24, 37), bfoot=S(20, 39), fhand=S(26, 24), bhand=S(25, 29), sword=-150.0, cape=-1.5)
    P["dash"] = pose(lean=3.4, bob=2, crouch=2, ffoot=S(28, 38), bfoot=S(10, 37), fhand=S(27, 30), bhand=S(11, 27), sword=-18.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(25, 13), bhand=S(13, 28), sword=-90.0, glow=1.0, cape=1.0)
    return P


# ------------------------------------------------------------------ desenho na grade (pecas de identidade)
DIRS = [(1, 0), (2, 1), (1, 1), (1, 2), (0, 1), (-1, 2), (-1, 1), (-2, 1),
        (-1, 0), (-2, -1), (-1, -1), (-1, -2), (0, -1), (1, -2), (1, -1), (2, -1)]


def snap_dir(deg):
    a = math.radians(deg)
    v = (math.cos(a), math.sin(a))
    return max(DIRS, key=lambda d: (d[0] * v[0] + d[1] * v[1]) / math.hypot(*d))


def line_pt(p0, d, i):
    """i-esimo px de uma linha de declive limpo (2-2-2 / 1-1-1) a partir de p0."""
    dx, dy = d
    if abs(dx) >= abs(dy):
        return (p0[0] + i * (1 if dx > 0 else -1), p0[1] + rnd(i * dy / abs(dx)) if dy else p0[1])
    return (p0[0] + rnd(i * dx / abs(dy)) if dx else p0[0], p0[1] + i * (1 if dy > 0 else -1))


def light_offset(d):
    """Deslocamento de 1 px (horizontal ou vertical) para o lado da luz, perpendicular a linha."""
    dx, dy = d
    perp = (-dy, dx)
    if perp[0] * LIGHT[0] + perp[1] * LIGHT[1] < 0:
        perp = (dy, -dx)
    if abs(dx) > abs(dy):
        return (0, 1 if perp[1] > 0 else -1)
    if abs(dy) > abs(dx):
        return (1 if perp[0] > 0 else -1, 0)
    cand = [(1 if perp[0] > 0 else -1, 0), (0, 1 if perp[1] > 0 else -1)]
    return max(cand, key=lambda o: o[0] * LIGHT[0] + o[1] * LIGHT[1])


def sword_px(fh, deg, ctx):
    """Espada grande: lamina de 2 px (3 px junto a guarda), gume claro do lado da luz, guarda dourada de 5 px."""
    d = snap_dir(deg)
    u = math.hypot(*d)
    major = max(abs(d[0]), abs(d[1])) / u
    n = max(8, rnd(16.5 * major))            # ~16 px de comprimento em qualquer angulo
    h = (rnd(fh[0]), rnd(fh[1]))
    o = light_offset(d)
    px = {}
    # cabo e pomo (atras da mao)
    for i in (2,):
        q = line_pt(h, (-d[0], -d[1]), i)
        px[(q[1], q[0])] = RAMPS["leather"][2]
    q = line_pt(h, (-d[0], -d[1]), 3)
    px[(q[1], q[0])] = RAMPS["gold"][3]
    # lamina
    g = line_pt(h, d, 1)
    blade = []
    for i in range(2, n + 1):
        q = line_pt(h, d, i)
        blade.append(q)
        px[(q[1], q[0])] = B_CORE
        if i < n:
            px[(q[1] + o[1], q[0] + o[0])] = B_EDGE
        if i <= 6:
            px[(q[1] - o[1], q[0] - o[0])] = B_BACK
    t = blade[-1]
    px[(t[1], t[0])] = B_TIP
    # guarda perpendicular (5 px) com centro claro
    pd = snap_dir(math.degrees(math.atan2(d[0], -d[1])))
    for i in range(-2, 3):
        q = line_pt(g, pd, i)
        px[(q[1], q[0])] = RAMPS["gold"][3] if i == 0 else RAMPS["gold"][2]
    ctx["blade_px"] = {(y, x) for (y, x), c in px.items() if c in (B_CORE, B_EDGE, B_TIP)}
    return px


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def elyel_parts(p, team):
    """Lista de pecas de tras para frente (Part com largura tipica em px, ou PixelPart)."""
    hipx, hipy = 15.4, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.3, shy + 0.9), (shx - 2.2, shy + 0.9)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    parts = []
    sw = p["cape"] * 0.8
    # pluma da equipe: grande, varrida para tras (o ponto mais alto do sprite = cor do time)
    plume = Part("team", name="plume")
    pt = sw * 0.35
    plume.poly([(hx + 0.6, hy - 3.6), (hx + 1.4, hy - 5.3), (hx + 0.9, hy - 6.9), (hx - 0.8, hy - 7.8), (hx - 3.0, hy - 7.5),
                (hx - 5.0 - pt * 0.5, hy - 6.1), (hx - 6.4 - pt, hy - 3.8), (hx - 7.0 - pt * 1.6, hy - 1.0 + pt * 0.2),
                (hx - 5.7 - pt, hy - 2.0), (hx - 4.8 - pt * 0.5, hy - 4.5), (hx - 2.8, hy - 5.6), (hx - 1.0, hy - 4.8), (hx - 1.2, hy - 3.6)])
    parts.append((plume, 2.2))
    # capa escura, forma dinamica: abre para tras e termina em duas pontas
    cape = Part("cape", name="cape", big=True)
    bot = min(30.0, hipy + 6.6)
    cape.poly([(bsh[0] + 0.6, shy - 0.6), (fsh[0] - 0.6, shy - 0.3), (shx - 0.2 - sw * 0.3, hipy + 1.0),
               (shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
               (bsh[0] - 4.8 - sw * 1.9, bot - 2.0), (bsh[0] - 3.4 - sw * 1.0, shy + 3.4), (bsh[0] - 1.4, shy + 0.4)])
    # forro da equipe: faixa continua ao longo da barra
    cape.paint([(shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
                (bsh[0] - 4.8 - sw * 1.9, bot - 2.0), (bsh[0] - 4.6 - sw * 1.85, bot - 3.4), (bsh[0] - 3.9 - sw * 1.6, bot - 0.8),
                (bsh[0] - 2.6 - sw * 1.3, bot - 2.6), (shx - 1.8 - sw * 0.9, bot - 1.2)], 9)
    parts.append((cape, 6.0))
    # braco de tras
    bh = (p["bhand"][0] + p["lean"] * 0.4, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("steel", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.3, 1.1)); barm.poly(capsule_pts(belb, bh, 1.1, 1.2))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.4, 1.3))
    parts.append((barm, 2.4))
    # perna de tras (um nivel mais escura, pe 1 px mais alto)
    bf = (p["bfoot"][0], p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("mail", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.6, 1.4))
    parts.append((bleg, 2.8))
    bgr = Part("steel", back=True, name="bgr")
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.35, 1.2))
    bgr.poly([(bf[0] - 1.5, bf[1] - 2.1), (bf[0] + 1.7, bf[1] - 1.5), (bf[0] + 2.8, bf[1] + 0.4), (bf[0] - 1.6, bf[1] + 0.4)])
    parts.append((bgr, 2.4))
    # ombreira de tras (alarga os ombros)
    bpaul = Part("steel", back=True, name="bpaul")
    bpaul.poly(ellipse_pts(bsh[0] - 0.4, bsh[1] - 0.5, 2.3, 1.8, cut=0.9))
    parts.append((bpaul, 3.6))
    # tronco: peito largo, cintura estreita (triangulo invertido), saiote curto
    torso = Part("steel", big=True, name="torso")
    torso.poly([(bsh[0] - 1.2, shy - 0.1), (fsh[0] + 1.3, shy - 0.2), (fsh[0] + 1.6, shy + 2.6), (hipx + 2.1 + p["lean"] * 0.3, hipy - 1.2),
                (hipx + 2.6, hipy + 2.2), (hipx - 2.6, hipy + 2.2), (hipx - 2.2, hipy - 1.2), (bsh[0] - 1.3, shy + 2.8)])
    parts.append((torso, 6.5))

    # cinto e alca de couro (na grade): alca em 45 graus do ombro de tras ao quadril da frente + cinto com fivela
    def strap_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        by = rnd(hipy - 0.6)
        xs = [x for x in range(CELL) if occ[by, x]]
        if xs:
            for x in range(xs[0], xs[-1] + 1):
                px[(by, x)] = RAMPS["leather"][2]
        x0, y0 = rnd(fsh[0] + 0.2), rnd(shy + 0.4)
        pts = []
        for i in range(0, 14):
            x, y = x0 - i, y0 + i
            if y >= by:
                break
            if occ[y, x]:
                px[(y, x)] = RAMPS["leather"][2]
                pts.append((x, y))
            if occ[y, x + 1]:
                px[(y, x + 1)] = RAMPS["leather"][3]
        if len(pts) >= 4:
            mx, my = pts[len(pts) // 2]
            px[(my, mx)] = RAMPS["gold"][4]
            px[(my, mx + 1)] = RAMPS["gold"][3]
            px[(my + 1, mx)] = RAMPS["gold"][2]
            px[(my + 1, mx - 1 + 1)] = RAMPS["gold"][2]
        return px
    parts.append((PixelPart("strap", strap_fn), 0))
    # perna da frente
    ff = p["ffoot"]
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("steel", sep=True, maxlv=2, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.7, 1.5))
    parts.append((fleg, 3.0))
    fgr = Part("steel", sep=True, name="fgr")
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.45, 1.3))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.2), (ff[0] + 1.9, ff[1] - 1.6), (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.7, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.3, 1.1))     # joelheira
    parts.append((fgr, 2.6))
    # elmo de topo reto (great helm), cantos chanfrados
    helm = Part("steel", big=True, sep=True, name="helm")
    helm.poly([(hx - 3.2, hy + 3.2), (hx - 3.4, hy - 2.7), (hx - 2.4, hy - 3.8), (hx + 2.6, hy - 3.8), (hx + 3.7, hy - 2.7),
               (hx + 3.8, hy + 2.0), (hx + 2.9, hy + 3.3)])
    parts.append((helm, 7.0))

    # visor: fenda escura com luz violeta dentro e o olho aceso na frente
    def visor_fn(ctx):
        occ = ctx["occ"]["helm"]
        px = {}
        vy = rnd(hy - 0.6)
        if p["hurt"]:
            xs = [x for x in range(CELL) if occ[vy + 1, x]]
            if xs:
                for x in range(max(xs[0] + 2, xs[-1] - 3), xs[-1] + 1):
                    px[(vy + 1, x)] = RAMPS["visor"][1]
            return px
        xs = [x for x in range(CELL) if occ[vy, x]]
        if not xs:
            return px
        x0, x1 = max(xs[0] + 1, rnd(hx - 1.6)), xs[-1]
        for x in range(x0, x1 + 1):
            px[(vy, x)] = RAMPS["visor"][2]
            if occ[vy + 1, x] and x < x1:
                px[(vy + 1, x)] = RAMPS["visor"][0]
        px[(vy, x1)] = RAMPS["visor"][4]
        px[(vy, x1 - 1)] = RAMPS["visor"][3]
        px[(vy, x1 - 2)] = RAMPS["visor"][3]
        ctx["eye"] = (vy, x1)
        return px
    parts.append((PixelPart("visor", visor_fn), 0))
    # braco da frente com ombreira grande
    fh = (p["fhand"][0] + p["lean"] * 0.4, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("steel", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.4, 1.2)); farm.poly(capsule_pts(felb, fh, 1.2, 1.3))
    parts.append((farm, 2.6))
    paul = Part("steel", big=True, sep=True, name="paul")
    paul.poly(ellipse_pts(fsh[0] + 0.2, fsh[1] - 0.5, 2.8, 2.1, cut=1.0))
    parts.append((paul, 5.0))
    # luva e espada grande (na grade, por cima da mao: guarda em cruz sempre visivel)
    glove = Part("steel", name="glove", maxlv=3)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.45, 1.35))
    parts.append((glove, 2.6))
    parts.append((PixelPart("sword", lambda ctx: sword_px(fh, p["sword"], ctx)), 0))
    if p["guard"]:
        shield = Part("visor", flat=1, name="shield")
        shield.poly(ellipse_pts(fh[0] + 3.4, fh[1] + 1.0, 1.4, 6.0))
        shield.paint(ellipse_pts(fh[0] + 3.4, fh[1] + 1.0, 0.7, 5.2), 2)
        shield.paint(ellipse_pts(fh[0] + 3.8, fh[1] - 1.0, 0.45, 2.6), 3)
        parts.append((shield, 1.5))
    return parts


ARMOR = {tuple(c) for k in ("steel", "mail") for c in RAMPS[k]}

# niveis "especiais" pintados como detalhe: 9 forro da equipe, 10 rebite dourado, 11 emblema violeta
SPECIAL = {9: ("team", 2), 10: ("gold", 3), 11: ("violet", 3)}


def render(p, team, hero="elyel"):
    parts = elyel_parts(p, team)
    ramps = dict(RAMPS); ramps["team"] = TEAM[team]
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    ctx = {"occ": {}}
    for part, width in parts:
        if part.kind == "px":
            for (y, x), c in part.fn(ctx).items():
                if 0 <= x < CELL and 0 <= y < CELL:
                    img[y, x] = c
            continue
        lv = reduce_part(part, width * SS)
        occ = lv >= 0
        ctx["occ"][part.name] = occ
        if part.sep:
            # 1 px de sombra so embaixo e atras da peca da frente, sobre o que ja estava desenhado
            pad = np.pad(occ, 1)
            below = pad[:-2, 1:-1]            # px logo abaixo de um px da peca
            behind = pad[1:-1, 2:]            # px logo atras (a esquerda) de um px da peca
            sep = (below | behind) & ~occ & (img[:, :, 3] > 0)
            for y, x in zip(*np.nonzero(sep)):
                if tuple(img[y, x]) in ARMOR:      # nunca risca alca, lamina, capa ou visor
                    img[y, x] = RAMPS["steel"][0]
        ys, xs = np.nonzero(occ)
        for y, x in zip(ys, xs):
            v = int(lv[y, x])
            if v in SPECIAL:
                rp, lvl = SPECIAL[v]
                img[y, x] = ramps[rp][lvl]
            else:
                ramp = ramps[part.material]
                img[y, x] = ramp[min(v, len(ramp) - 1)]
    # contorno externo (4 vizinhos)
    solid = img[:, :, 3] > 0
    pad = np.pad(solid, 1)
    ring = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~solid
    img[ring] = OUTLINE
    # lamina acesa: o contorno que encosta na lamina vira violeta escuro nos ataques
    if p["glow"] >= 0.8:
        for (y, x) in ctx.get("blade_px", ()):
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < CELL and 0 <= xx < CELL and ring[yy, xx]:
                    img[yy, xx] = BLADE_GLOW
    cleanup(img)
    return Image.fromarray(img, "RGBA")


def cleanup(img):
    """Pixel de contorno sem nenhum vizinho de cor some (pontas soltas)."""
    a = img[:, :, 3] > 0
    h, w = a.shape
    for y in range(h):
        for x in range(w):
            if a[y, x] and tuple(img[y, x]) == OUTLINE:
                nb = [img[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                      if 0 <= y + dy < h and 0 <= x + dx < w]
                if sum(1 for n in nb if n[3] > 0 and tuple(n) != OUTLINE) == 0:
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


def test_sheet(sheet, names):
    """1x e 2x sobre 4 fundos (ceu, grama, lampiao, noite) + silhueta 1 bit."""
    bgs = [C("#2A1F45"), C("#5DAA48"), C("#C9D8C0"), C("#121018")]
    cw = CELL * 3 + 8
    out = Image.new("RGBA", (len(names) * cw, len(bgs) * (CELL * 2 + 4) + CELL * 2 + 4), (60, 60, 60, 255))
    for j, bg in enumerate(bgs):
        for i, n in enumerate(names):
            f = FRAMES.index(n)
            spr = sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))
            tile = Image.new("RGBA", (cw - 4, CELL * 2), bg)
            tile.alpha_composite(spr, (0, CELL // 2))
            tile.alpha_composite(spr.resize((CELL * 2, CELL * 2), Image.NEAREST), (CELL + 2, 0))
            out.alpha_composite(tile, (i * cw, j * (CELL * 2 + 4)))
    y0 = len(bgs) * (CELL * 2 + 4)
    for i, n in enumerate(names):
        f = FRAMES.index(n)
        spr = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL)))
        sil = np.where(spr[:, :, 3:4] > 0, np.array([0, 0, 0, 255], np.uint8), np.array([235, 235, 235, 255], np.uint8))
        out.alpha_composite(Image.fromarray(sil.astype(np.uint8), "RGBA").resize((CELL * 2, CELL * 2), Image.NEAREST), (i * cw, y0))
    return out


def ingame(sheet):
    """Simulacao no jogo: idle0, atkA_strike e run1 a 2x do jogo (6 px de tela por px do mundo nas capturas)
    sobre recortes reais do Vale e do Santuario + fundo liso violeta/grama a 2x."""
    picks = ["idle0", "atkA_strike", "run1"]
    sprs = [sheet.crop((FRAMES.index(n) * CELL, 0, FRAMES.index(n) * CELL + CELL, CELL)) for n in picks]
    panels = []
    for cap, feet in (("comparacao_vale.png", 322), ("comparacao_santuario.png", 334)):
        src = Image.open(ROOT / "art_review" / "hero_hd" / cap).convert("RGBA")
        strip = src.crop((400, 0, 600, 360))
        bg = Image.new("RGBA", (strip.width * 3, 360))
        for k in range(3):
            bg.paste(strip if k != 1 else strip.transpose(Image.Transpose.FLIP_LEFT_RIGHT), (k * strip.width, 0))
        for k, s in enumerate(sprs):
            big = s.resize((CELL * 6, CELL * 6), Image.NEAREST)
            bg.alpha_composite(big, (k * strip.width + 4, feet - CELL * 6 + 6))
        panels.append(bg)
    # fundo liso a 2x real (64 px por quadro)
    flat = Image.new("RGBA", (panels[0].width, 200), C("#2A2240"))
    ImageDraw.Draw(flat).rectangle((0, 150, flat.width, 200), fill=C("#4E8A3A"))
    for k, s in enumerate(sprs):
        flat.alpha_composite(s.resize((CELL * 2, CELL * 2), Image.NEAREST), (20 + k * 76, 150 - 62))
        flat.alpha_composite(s.resize((CELL * 4, CELL * 4), Image.NEAREST), (250 + k * 110, 150 - 124))
    out = Image.new("RGBA", (panels[0].width, sum(pn.height for pn in panels) + flat.height), (0, 0, 0, 255))
    y = 0
    for pn in panels + [flat]:
        out.alpha_composite(pn, (0, y))
        y += pn.height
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
    tn = [n for n in ("idle0", "run1", "atkA_strike", "heavy_wind") if n in names]
    if tn:
        test_sheet(sheet, tn).save(OUT / ("%s_teste_fundos.png" % hero))
    if not only or all(n in names for n in ("idle0", "atkA_strike", "run1")):
        ingame(sheet).save(OUT / "ingame.png")
    if not only:
        # todos os quadros das 4 equipes, 3x, para conferir a folha inteira
        full = sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST)
        bgf = Image.new("RGBA", full.size, (42, 34, 64, 255))
        bgf.alpha_composite(full)
        bgf.save(OUT / ("%s_folha_3x.png" % hero))
    # contagem de cores por quadro
    cols = []
    for n in names:
        f = FRAMES.index(n)
        a = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))).reshape(-1, 4)
        cols.append(len({tuple(c) for c in a if c[3] > 0}))
    print("ok  cores/quadro: max %d  media %.1f" % (max(cols), sum(cols) / len(cols)))


if __name__ == "__main__":
    main()
