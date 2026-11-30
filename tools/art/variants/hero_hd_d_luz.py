"""Herois "HD" - variante D (LUZ E MATERIAIS).

Pipeline (por quadro):
  1. pecas organicas (elmo, peitoral, ombreira, bracos, pernas, capa) sao poligonos suaves em SS x a
     resolucao final, posicionados por um esqueleto (quadril, ombros, maos, pes, IK);
  2. sombreado pela forma em POUCOS niveis (sombra / base / luz; brilho fino so em pecas grandes);
     pecas de tras descem um nivel na rampa (separacao por valor, sem contorno interno);
  3. reducao para a celula final pela cor dominante + despeckle por peca;
  4. pecas finas de identidade (lamina, guarda, cabo, alca, cinto, visor) desenhadas DIRETO na grade
     final, com declives limpos (0, 1:2, 1:1, 2:1, 90 graus) e cores chapadas;
  5. passes de luz sobre a composicao: oclusao nas juntas (peca da frente sombreia a de tras),
     luz de borda violeta no lado oposto a luz principal, especulares pontuais no aco polido,
     emissivos (visor e lamina) que vazam 1 px sobre o aco vizinho e para fora da silhueta;
  6. contorno externo quase preto (violeta escuro em volta da lamina) e limpeza.

Saida (variante): art_review/hero_hd/variants/d_luz/elyel.png e elyel_review.png
Uso:   python tools/art/variants/hero_hd_d_luz.py elyel [quadros...]
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "art_review" / "hero_hd" / "variants" / "d_luz"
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


# rampas: 0 oclusao, 1 sombra, 2 base, 3 luz, 4 brilho, 5 especular
RAMPS = {
    # aco negro polido, frio e puxado ao violeta
    "steel": [C("#0F0C18"), C("#1D1A2B"), C("#2D2842"), C("#524B73"), C("#8079AA"), C("#D3CCF5")],
    # malha / acolchoado das pernas: mais fosco, sem brilho
    "mail": [C("#0F0C18"), C("#1D1A2B"), C("#252036"), C("#2D2842"), C("#524B73")],
    # tecido da capa: escuro, sem especular
    "cape": [C("#0E0718"), C("#1F0F38"), C("#33175C"), C("#4C2385"), C("#8D57DA")],
    # couro quente (alca, cinto, cabo)
    "leather": [C("#1C0F08"), C("#4A2814"), C("#7A4522"), C("#A8673A"), C("#D09060")],
    "gold": [C("#3B2511"), C("#7A5322"), C("#C8912E"), C("#E5BC57"), C("#FFE7A1")],
    # emissivos
    "visor": [C("#1A0D2E"), C("#4C2385"), C("#8D57DA"), C("#C29BFF"), C("#F6EEFF")],
    "blade": [C("#2A1350"), C("#4C2385"), C("#8D57DA"), C("#E6D4FF"), C("#FFFFFF")],
}
TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
OUTLINE = C("#0B0912")
GLOW_LINE = C("#2A1350")            # contorno em volta dos emissivos (luz caindo, nao linha preta)
# luz de borda violeta (contraluz) por material: vem de tras/cima, lado oposto a luz principal
RIM = {"steel": C("#5A3F9E"), "mail": C("#5A3F9E"), "cape": C("#8D57DA")}
# brilho que vaza dos emissivos sobre o aco: 2 tons fixos (sombra / luz), compartilhados com outras rampas
SPILL = (C("#4C2385"), C("#5A3F9E"))
LIGHT = np.array([0.45, -0.89])     # direcao PARA a luz principal (cima e um pouco para a frente)
EMISSIVE = {"visor", "blade"}
SHADED = {"steel", "mail", "cape", "leather"}
NO_CAST = {"crest", "belt", "guard", "pommel", "grip"}   # pecas finas que nao projetam oclusao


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


SLOPES = [(1, 0), (2, 1), (1, 1), (1, 2), (0, 1)]


def snap_dir(deg):
    """Angulo -> passo inteiro de declive limpo (sx, sy)."""
    a = math.radians(deg)
    ux, uy = math.cos(a), math.sin(a)
    best, bd = None, -9
    for sx, sy in SLOPES:
        for mx in (1, -1):
            for my in (1, -1):
                vx, vy = sx * mx, sy * my
                d = (vx * ux + vy * uy) / math.hypot(vx, vy)
                if d > bd:
                    bd, best = d, (vx, vy)
    return best


def nax_guess(step):
    n1 = (step[1], -step[0]); n2 = (-step[1], step[0])
    nl = n1 if n1[0] * LIGHT[0] + n1[1] * LIGHT[1] > n2[0] * LIGHT[0] + n2[1] * LIGHT[1] else n2
    return (1 if nl[0] > 0 else -1, 0) if abs(nl[0]) > abs(nl[1]) else (0, 1 if nl[1] > 0 else -1)


def line_px(x0, y0, step, n):
    """n pixels a partir de (x0,y0) num declive limpo: degraus regulares."""
    sx, sy = step
    out = []
    for i in range(n):
        if abs(sx) >= abs(sy):
            x = x0 + i * (1 if sx > 0 else -1)
            y = y0 + (math.floor(i * abs(sy) / abs(sx)) * (1 if sy > 0 else -1) if sy else 0)
        else:
            y = y0 + i * (1 if sy > 0 else -1)
            x = x0 + (math.floor(i * abs(sx) / abs(sy)) * (1 if sx > 0 else -1) if sx else 0)
        out.append((x, y))
    return out


class Part:
    """Peca desenhada em alta resolucao (mascara) com material; sombreada pela forma."""

    def __init__(self, name, material, width, flat=None, back=False, big=False, spec=0, cover=0.5,
                 emissive=False):
        self.kind = "hd"
        self.name = name
        self.material = material
        self.width = width
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []
        self.flat = flat
        self.back = back
        self.big = big
        self.spec = spec            # quantos px especulares no ponto mais voltado para a luz
        self.cover = cover
        self.emissive = emissive or material in EMISSIVE

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


class Grid:
    """Peca desenhada direto na grade final: lista de (x, y, nivel)."""

    def __init__(self, name, material, clip=None, emissive=False):
        self.kind = "grid"
        self.name = name
        self.material = material
        self.px = []
        self.gold = []
        self.clip = clip            # so aparece onde outra peca ja composta esta (ex.: alca sobre o tronco)
        self.emissive = emissive or material in EMISSIVE

    def put(self, x, y, lv):
        self.px.append((int(x), int(y), lv))


def shade(mask_np, width_px, big):
    """sombra (1) / base (2) / luz (3) pela forma; fio de brilho (4) so em pecas grandes."""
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
    lv[m & ~shifted(-w * 0.22)] = 1         # faixa de baixo/tras em sombra
    lv[m & ~shifted(w * 0.34)] = 3          # plano de luz
    if big:
        lv[m & ~shifted(max(SS * 0.9, w * 0.09))] = 4   # fio de brilho na quina iluminada
    lv[~m] = -1
    return lv


def despeckle(lv):
    """px cujo nivel difere de todos os vizinhos da mesma peca vira o da maioria."""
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
                vals, cnt = np.unique(nb, return_counts=True)
                if cnt.max() >= 2:
                    out[y, x] = vals[cnt.argmax()]
    return out


def reduce_part(part):
    mnp = np.array(part.mask)
    if part.flat is not None:
        lv = np.where(mnp > 127, part.flat, -1).astype(np.int8)
    else:
        lv = shade(mnp, part.width * SS, part.big)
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
    for y in range(CELL):
        for x in range(CELL):
            if cover[y, x] < part.cover:
                continue
            vals = blocks[y, x][blocks[y, x] >= 0]
            out[y, x] = np.bincount(vals.astype(np.int64)).argmax()
    if part.flat is None:
        out = despeckle(out)
    if part.back:
        sel = out >= 0
        out[sel] = np.clip(out[sel] - 1, 1, 2)
    if part.spec and part.flat is None:
        ys, xs = np.nonzero(out >= 3)
        if len(ys):
            score = xs * LIGHT[0] + ys * LIGHT[1]
            order = np.argsort(-score)
            for k in order[:part.spec]:
                out[ys[k], xs[k]] = 5
    return out


# ------------------------------------------------------------------ poses (mesma tabela das 48 animacoes)
BASE = dict(bob=0, lean=0.0, ffoot=(19.4, 31.2), bfoot=(12.2, 31.2), fhand=(19.8, 22.6), bhand=(11.4, 22.0),
            sword=-63.4, glow=0.6, cape=0.0, head=(0, 0), crouch=0, guard=False, hurt=False)


def pose(**kw):
    p = dict(BASE)
    p.update(kw)
    return p


def S(x, y):
    return (x * 0.8, y * 0.8)


def poses():
    P = {}
    P["idle0"] = pose()
    P["idle1"] = pose(cape=0.4, glow=0.7)
    P["idle2"] = pose(bob=1, cape=0.8, glow=0.9, fhand=(19.8, 23.0), bhand=(11.4, 22.4))
    P["idle3"] = pose(cape=0.5, glow=0.7)
    run = [((26, 38), (12, 36), -1, 0.0), ((25, 39), (14, 34), 0, 0.5), ((22, 36), (17, 39), -1, 1.0),
           ((13, 36), (26, 38), -1, 1.5), ((15, 34), (25, 39), 0, 1.0), ((18, 39), (22, 36), -1, 0.5)]
    for k, (ff, bf, bob, cape) in enumerate(run):
        sw = math.sin(k / 6 * math.tau)
        P["run%d" % k] = pose(bob=bob, lean=1.6, ffoot=S(*ff), bfoot=S(*bf), cape=2.2 + cape,
                              fhand=S(24 + 4 * sw, 28), bhand=S(15 - 4 * sw, 27), sword=-28.0 + 8 * sw)
    P["runstart"] = pose(lean=1.2, ffoot=S(25, 39), bfoot=S(14, 37), cape=1.2, fhand=S(26, 28), bhand=S(13, 28), sword=-40.0)
    P["jump"] = pose(bob=-1, lean=0.4, ffoot=S(23, 35), bfoot=S(16, 38), cape=-1.0, fhand=S(27, 24), bhand=S(13, 25), sword=-70.0)
    P["apex"] = pose(bob=-1, ffoot=S(24, 35), bfoot=S(15, 36), cape=0.5, fhand=S(27, 26), bhand=S(13, 24), sword=-50.0)
    P["fall"] = pose(ffoot=S(24, 38), bfoot=S(15, 37), cape=-2.0, fhand=S(28, 23), bhand=S(12, 23), sword=-35.0)
    P["prejump"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), cape=0.5, fhand=S(26, 30), bhand=S(14, 30))
    P["land"] = pose(bob=2, crouch=3, ffoot=S(25, 39), bfoot=S(13, 39), cape=1.5, fhand=S(27, 31), bhand=S(13, 31), sword=-20.0)
    P["skid"] = pose(bob=1, lean=-1.6, ffoot=S(27, 39), bfoot=S(16, 39), cape=2.5, fhand=S(23, 26), bhand=S(12, 25), sword=-80.0)
    P["turn"] = pose(bob=1, ffoot=S(21, 39), bfoot=S(17, 39), cape=-1.0, fhand=S(22, 28), bhand=S(16, 28), sword=-75.0)
    P["atkA_wind"] = pose(lean=-1.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(19, 20), bhand=S(13, 26), sword=-120.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.4, ffoot=S(27, 39), bfoot=S(13, 39), fhand=S(30, 25), bhand=S(14, 28), sword=-4.0, glow=1.0, cape=1.5)
    P["atkA_follow"] = pose(lean=1.8, bob=1, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(29, 31), bhand=S(15, 28), sword=38.0, glow=0.8, cape=1.8)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(25, 32), bhand=S(14, 28), sword=40.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.4, ffoot=S(27, 39), bfoot=S(13, 39), fhand=S(31, 24), bhand=S(15, 27), sword=-35.0, glow=1.0, cape=2.0)
    P["atkB_follow"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-95.0, glow=0.8, cape=1.5)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-1.8, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-150.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.6, bob=2, crouch=3, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(30, 31), bhand=S(27, 31), sword=12.0, glow=1.0, cape=2.5)
    P["heavy_recover"] = pose(lean=1.2, bob=2, crouch=2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(16, 30), sword=25.0, glow=0.7, cape=1.5)
    P["cast_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(17, 28), bhand=S(22, 22), sword=-100.0, glow=0.9)
    P["cast_release"] = pose(lean=1.6, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 24), sword=-110.0, glow=1.0, cape=1.5)
    P["cast_hold"] = pose(lean=1.2, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 25), sword=-110.0, glow=1.0, cape=1.2)
    P["cast_recover"] = pose(lean=0.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(21, 28), bhand=S(24, 27), sword=-80.0, glow=0.6)
    P["block"] = pose(lean=-0.8, bob=1, crouch=1, ffoot=S(25, 39), bfoot=S(13, 39), fhand=S(27, 22), bhand=S(25, 26), sword=-95.0, guard=True, glow=1.0)
    P["hurt0"] = pose(lean=-2.4, ffoot=S(23, 39), bfoot=S(14, 39), fhand=S(22, 25), bhand=S(11, 24), sword=-140.0, head=(-1, 0), cape=2.5, hurt=True, glow=0.3)
    P["hurt1"] = pose(lean=-1.6, bob=1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(23, 27), bhand=S(12, 26), sword=-120.0, head=(-1, 1), cape=1.5, hurt=True, glow=0.3)
    P["dead0"] = pose(lean=-0.8, bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 33), bhand=S(14, 33), sword=20.0, glow=0.2, head=(0, 1))
    P["dead1"] = pose(lean=1.6, bob=5, crouch=6, ffoot=S(25, 39), bfoot=S(15, 39), fhand=S(28, 36), bhand=S(16, 35), sword=5.0, glow=0.1, head=(1, 2))
    P["wall"] = pose(lean=-0.8, ffoot=S(24, 37), bfoot=S(20, 39), fhand=S(26, 24), bhand=S(25, 29), sword=-150.0, cape=-1.5)
    P["dash"] = pose(lean=3.2, bob=2, crouch=2, ffoot=S(28, 38), bfoot=S(10, 37), fhand=S(30, 30), bhand=S(11, 27), sword=8.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(25, 13), bhand=S(13, 28), sword=-90.0, glow=1.0, cape=1.0)
    return P


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def elyel_parts(p, team):
    """Lista de pecas (Part/Grid) de tras para frente."""
    FY = -1.0                                   # pes 1 px acima da base: sobra a linha do contorno
    hipx, hipy = 15.4, 20.6 + p["bob"] * 0.8
    shx = hipx + p["lean"]
    shy = hipy - 7.6 + p["crouch"] * 0.3
    fsh, bsh = (shx + 1.9, shy + 1.0), (shx - 1.7, shy + 1.0)
    parts = []

    # --- capa: tecido escuro atras do corpo, barra com faixa continua na cor da equipe
    sw = p["cape"] * 0.8
    bot = min(28.6, hipy + 5.4)
    cape = Part("cape", "cape", 5.0, cover=0.5)
    cape.poly([(bsh[0] - 0.2, shy - 0.6), (fsh[0] - 0.4, shy - 0.4), (shx + 0.6 - sw * 0.3, bot - 1.6),
               (shx - 2.6 - sw * 1.2, bot + 0.4), (bsh[0] - 4.6 - sw * 1.5, bot), (bsh[0] - 3.4 - sw * 0.8, shy + 3.6)])
    cape.hem = True
    parts.append(cape)

    # --- braco de tras (um nivel mais escuro)
    bh = (p["bhand"][0] + p["lean"] * 0.4, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.6, 3.4, 1)
    barm = Part("barm", "steel", 2.4, back=True)
    barm.poly(capsule_pts(bsh, belb, 1.3, 1.1)); barm.poly(capsule_pts(belb, bh, 1.1, 1.2))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.4, 1.3))
    parts.append(barm)

    # --- perna de tras: malha + greva, um nivel mais escura, pe 0.6 px mais alto
    bf = (p["bfoot"][0], p["bfoot"][1] + FY - 0.6)
    bhip = (hipx - 1.3, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 4.4, 4.2, -1)
    bleg = Part("bleg", "mail", 3.0, back=True)
    bleg.poly(capsule_pts(bhip, bkn, 1.6, 1.4))
    parts.append(bleg)
    bgr = Part("bgr", "steel", 2.6, back=True)
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.35, 1.25))
    bgr.poly([(bf[0] - 1.5, bf[1] - 2.2), (bf[0] + 1.6, bf[1] - 1.6), (bf[0] + 2.8, bf[1] + 0.4), (bf[0] - 1.6, bf[1] + 0.4)])
    parts.append(bgr)

    # --- tronco: peitoral em triangulo invertido (peito largo, cintura fina) + saiote curto
    torso = Part("torso", "steel", 6.0, spec=1)
    torso.poly([(bsh[0] - 1.4, shy), (fsh[0] + 1.0, shy - 0.2), (fsh[0] + 1.6, shy + 2.6), (hipx + 2.2, hipy - 1.2),
                (hipx + 2.6, hipy + 2.2), (hipx - 2.8, hipy + 2.2), (hipx - 2.3, hipy - 1.2), (bsh[0] - 1.6, shy + 3)])
    # placa do peito: plano de cima pega a luz principal (aco polido), quilha central em sombra
    torso.paint([(shx - 1.6, shy + 1.2), (fsh[0] + 1.2, shy + 1.0), (fsh[0] + 1.4, shy + 3.0), (shx - 1.2, shy + 3.6)], 3)
    parts.append(torso)

    # --- cinto de couro com fivela (grade final, so sobre o tronco)
    belt = Grid("belt", "leather", clip="torso")
    by_ = int(round(hipy - 0.6))
    for x in range(int(hipx) - 4, int(hipx) + 5):
        belt.put(x, by_, 2)
    parts.append(belt)

    # --- alca diagonal de couro, 2 px (marca do Elyel): do quadril de tras ao ombro da frente, 45 graus
    strap = Grid("strap", "leather", clip="torso")
    sx0, sy0 = int(round(hipx - 2.8)), int(round(hipy - 0.4))
    n = int(round(hipy - 0.4 - shy)) + 1
    pts = line_px(sx0, sy0, (1, -1), n)
    for x, y in pts:
        strap.put(x, y - 1, 4)        # fileira de cima pega luz
        strap.put(x, y, 3)
    mid = pts[len(pts) // 2]
    strap.gold = [(mid[0], mid[1] - 1, 4), (mid[0] + 1, mid[1] - 1, 3), (mid[0], mid[1], 3), (mid[0] + 1, mid[1], 2)]
    parts.append(strap)

    # --- perna da frente
    ff = (p["ffoot"][0], p["ffoot"][1] + FY)
    fhip = (hipx + 1.1, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 4.4, 4.2, -1)
    fleg = Part("fleg", "mail", 3.2)
    fleg.poly(capsule_pts(fhip, fkn, 1.7, 1.5))
    parts.append(fleg)
    fgr = Part("fgr", "steel", 3.0, spec=1)
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.45, 1.3))
    fgr.poly([(ff[0] - 1.5, ff[1] - 2.3), (ff[0] + 1.8, ff[1] - 1.7), (ff[0] + 3.0, ff[1] + 0.4), (ff[0] - 1.7, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.4, fkn[1] - 0.2, 1.3, 1.1))     # joelheira
    parts.append(fgr)

    # --- elmo de topo reto (great helm), cantos chanfrados
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    helm = Part("helm", "steel", 7.0, big=True, spec=2, cover=0.5)
    helm.poly([(hx - 3.2, hy + 3.3), (hx - 3.5, hy - 2.6), (hx - 2.5, hy - 3.8), (hx + 2.8, hy - 3.8),
               (hx + 3.9, hy - 2.7), (hx + 4.1, hy + 2.3), (hx + 3.1, hy + 3.4)])
    # aco polido: testa (acima da fenda) pega a luz principal; topo da frente mais claro; nuca na sombra
    helm.paint([(hx - 3.6, hy - 3.0), (hx + 4.2, hy - 3.0), (hx + 4.2, hy - 1.6), (hx - 3.6, hy - 1.6)], 3)
    helm.paint([(hx - 0.6, hy - 4.0), (hx + 2.9, hy - 4.0), (hx + 4.0, hy - 2.8), (hx - 0.6, hy - 2.8)], 4)
    helm.paint([(hx - 2.6, hy - 4.0), (hx - 0.6, hy - 4.0), (hx - 0.6, hy - 2.8), (hx - 3.6, hy - 2.8)], 3)
    helm.paint([(hx - 3.7, hy + 0.6), (hx - 2.2, hy + 0.6), (hx - 2.2, hy + 3.5), (hx - 3.7, hy + 3.5)], 1)
    parts.append(helm)

    # --- crista: barbatana escura arqueada para tras, ponta na cor da equipe
    crest = Part("crest", "cape", 1.8, cover=0.45)
    crest.poly([(hx - 0.6, hy - 3.6), (hx + 0.6, hy - 3.6), (hx + 0.2, hy - 5.6), (hx - 1.2, hy - 6.8),
                (hx - 2.6, hy - 7.0), (hx - 1.6, hy - 5.6)])
    crest.tip = (int(math.floor(hx - 2.0)), int(math.floor(hy - 6.6)))
    parts.append(crest)

    # --- visor: fenda (grade final) com luz violeta dentro; olho aceso na frente
    visor = Grid("visor", "visor", clip="helm")
    gx0, gx1 = int(round(hx - 2.4)), int(round(hx + 3.6))
    gy = int(round(hy - 1.0))
    # a fenda vai ate a borda da frente do elmo (recortada pelo elmo); a ponta acende no render
    visor.hurt = p["hurt"]
    visor.row = gy
    if p["hurt"]:
        for x in range(gx0 + 2, gx1 + 3):
            visor.put(x, gy, 1)
    else:
        for x in range(gx0, gx1 + 3):
            visor.put(x, gy, 2)
            visor.put(x, gy + 1, 1)
    parts.append(visor)

    # --- braco da frente com ombreira
    fh = (p["fhand"][0] + p["lean"] * 0.4, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.6, 3.4, 1)
    farm = Part("farm", "steel", 2.8)
    farm.poly(capsule_pts(fsh, felb, 1.4, 1.2)); farm.poly(capsule_pts(felb, fh, 1.2, 1.3))
    parts.append(farm)
    paul = Part("paul", "steel", 4.6, spec=1)
    paul.poly(ellipse_pts(fsh[0] + 0.1, fsh[1] + 0.2, 2.4, 1.9, cut=0.9))
    parts.append(paul)

    # --- espada (grade final): lamina violeta 2-3 px, gume claro do lado da luz, guarda dourada, cabo, pomo
    step = snap_dir(p["sword"])
    ox, oy = int(round(fh[0])), int(round(fh[1]))
    L = 15.0
    ux, uy = step[0] / math.hypot(*step), step[1] / math.hypot(*step)
    count = int(round(L * max(abs(ux), abs(uy))))
    line = line_px(ox, oy, step, count + 3)
    # lamina nao sai da celula (encurta so quando a ponta + halo cairiam fora)
    while count > 8 and not (1 <= line[-1][0] + nax_guess(step)[0] <= CELL - 2 and 1 <= line[-1][1] <= CELL - 2):
        count -= 1
        line = line_px(ox, oy, step, count + 3)
    n1 = (step[1], -step[0]); n2 = (-step[1], step[0])
    nl = n1 if n1[0] * LIGHT[0] + n1[1] * LIGHT[1] > n2[0] * LIGHT[0] + n2[1] * LIGHT[1] else n2
    if abs(nl[0]) > abs(nl[1]):
        nax = (1 if nl[0] > 0 else -1, 0)
    else:
        nax = (0, 1 if nl[1] > 0 else -1)
    blade = Grid("blade", "blade")
    bl = line[3:]
    for i, (x, y) in enumerate(bl):
        if i == len(bl) - 1:
            blade.put(x, y, 3)
            continue
        blade.put(x, y, 2)
        blade.put(x + nax[0], y + nax[1], 3 if i < len(bl) - 2 else 2)
        if i < 4:
            blade.put(x - nax[0], y - nax[1], 1)
    blade.edge = [(x + nax[0], y + nax[1]) for x, y in bl[:-1]] + [bl[-1]]
    guard = Grid("guard", "gold")
    gx, gy2 = line[2]
    pstep = (step[1], -step[0])
    for sgn in (1, -1):
        for k, (x, y) in enumerate(line_px(gx, gy2, (pstep[0] * sgn, pstep[1] * sgn), 3)):
            guard.put(x, y, 4 if k == 0 else (3 if k == 1 else 2))
    grip = Grid("grip", "leather")
    back = line_px(ox, oy, (-step[0], -step[1]), 3)
    grip.put(*line[1], 2)
    grip.put(*back[1], 2)
    pommel = Grid("pommel", "gold")
    pommel.put(*back[2], 3)
    # luva da frente por cima do cabo; guarda e lamina saem da mao
    glove = Part("glove", "steel", 2.6, cover=0.45)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.4, 1.3))
    parts += [grip, pommel, glove, blade, guard]
    if p["guard"]:
        shield = Part("shield", "visor", 1.5, flat=1, emissive=True)
        shield.poly(ellipse_pts(fh[0] + 3.6, fh[1] + 1.0, 1.3, 6.0))
        shield.paint(ellipse_pts(fh[0] + 3.3, fh[1] + 1.0, 0.55, 5.2), 3)
        parts.append(shield)
    meta = dict(glow=p["glow"], team=team, rim_y=int(round(hipy + 1.0)))
    return parts, meta


# ------------------------------------------------------------------ composicao + passes de luz
def render(p, team, hero="elyel"):
    parts, meta = elyel_parts(p, team)
    ramps = dict(RAMPS); ramps["team"] = TEAM[team]
    mats = list(ramps.keys())
    mat = np.full((CELL, CELL), -1, dtype=np.int16)
    lvl = np.full((CELL, CELL), -1, dtype=np.int16)
    zid = np.full((CELL, CELL), -1, dtype=np.int16)
    emis = np.zeros((CELL, CELL), dtype=bool)
    occ_by = {}
    edge_px = []
    eye = None

    def setpx(x, y, m, v, z, e):
        if 0 <= x < CELL and 0 <= y < CELL:
            mat[y, x] = mats.index(m); lvl[y, x] = v; zid[y, x] = z; emis[y, x] = e

    for z, part in enumerate(parts):
        if part.kind == "hd":
            lv = reduce_part(part)
            occ_by[part.name] = lv >= 0
            ys, xs = np.nonzero(lv >= 0)
            for y, x in zip(ys, xs):
                setpx(x, y, part.material, int(lv[y, x]), z, part.emissive)
            if getattr(part, "hem", False):
                # faixa da equipe: as 2 linhas de baixo de cada coluna da capa
                m = lv >= 0
                for x in range(CELL):
                    col = np.nonzero(m[:, x])[0]
                    if len(col) >= 3:
                        yb = col.max()
                        for y, v in ((yb, 2),):
                            setpx(x, y, "team", v, z, False)
            if part.name == "crest":
                tx, ty = part.tip
                for (dx, dy, v) in ((0, 0, 3), (1, 0, 2), (0, 1, 2), (1, 1, 2)):
                    setpx(tx + dx, ty + dy, "team", v, z, False)
        else:
            clip = occ_by.get(part.clip) if part.clip else None
            occ = np.zeros((CELL, CELL), dtype=bool)
            for x, y, v in part.px:
                if not (0 <= x < CELL and 0 <= y < CELL):
                    continue
                if clip is not None and not clip[y, x]:
                    continue
                setpx(x, y, part.material, v, z, part.emissive)
                occ[y, x] = True
            for x, y, v in part.gold:
                if 0 <= x < CELL and 0 <= y < CELL and (clip is None or clip[y, x]):
                    setpx(x, y, "gold", v, z, False)
                    occ[y, x] = True
            occ_by[part.name] = occ
            if part.name == "blade":
                edge_px = [(x, y) for x, y in part.edge if 0 <= x < CELL and 0 <= y < CELL]
            if part.name == "visor":
                top = sorted(x for x in range(CELL) if occ[part.row, x])
                bot = sorted(x for x in range(CELL) if part.row + 1 < CELL and occ[part.row + 1, x])
                if top and not part.hurt:
                    for x in top[-3:]:
                        lvl[part.row, x] = 3
                    lvl[part.row, top[-1]] = 4            # olho aceso na ponta da fenda
                    for x in bot[-2:]:
                        lvl[part.row + 1, x] = 2
                    eye = (top[-1], part.row)
                elif top:
                    lvl[part.row, top[-1]] = 2

    solid = mat >= 0
    # 1) oclusao nas juntas: peca da frente sombreia a de tras logo abaixo dela e atras dela
    ao = np.zeros_like(solid)
    for y in range(CELL):
        for x in range(CELL):
            if not solid[y, x] or emis[y, x] or mats[mat[y, x]] not in SHADED:
                continue
            for dx, dy in ((0, -1),):
                X, Y = x + dx, y + dy
                if 0 <= X < CELL and 0 <= Y < CELL and solid[Y, X] and zid[Y, X] > zid[y, x] \
                        and not emis[Y, X] and parts[zid[Y, X]].name not in NO_CAST:
                    ao[y, x] = True
    for y, x in zip(*np.nonzero(ao)):
        lvl[y, x] = 0 if lvl[y, x] <= 2 else 1

    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    for y, x in zip(*np.nonzero(solid)):
        r = ramps[mats[mat[y, x]]]
        img[y, x] = r[min(int(lvl[y, x]), len(r) - 1)]

    # 2) luz de borda violeta: borda da silhueta no lado oposto a luz (tras)
    for y in range(min(CELL - 4, meta["rim_y"])):
        for x in range(CELL):
            if not solid[y, x]:
                continue
            m = mats[mat[y, x]]
            if m not in RIM or ao[y, x] or lvl[y, x] < 1:
                continue
            left_open = x == 0 or not solid[y, x - 1]
            upleft_open = x > 0 and y > 0 and not solid[y - 1, x - 1] and not solid[y - 1, x]
            if left_open or upleft_open:
                img[y, x] = RIM[m]

    # 3) emissivos vazam 1 px sobre o aco vizinho
    glow = meta["glow"]
    sources = list(edge_px) + ([eye] if eye else [])
    for sx_, sy_ in sources:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            X, Y = sx_ + dx, sy_ + dy
            if 0 <= X < CELL and 0 <= Y < CELL and solid[Y, X] and not emis[Y, X] \
                    and mats[mat[Y, X]] in ("steel", "mail", "cape"):
                if glow >= 0.3:
                    img[Y, X] = SPILL[1] if (lvl[Y, X] >= 3 or glow >= 0.9) else SPILL[0]

    # 4) contorno externo: quase preto; em volta so de emissivos vira violeta escuro (luz caindo)
    pad = np.pad(solid, 1)
    ring = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~solid
    epad = np.pad(solid & ~emis, 1)
    near_body = (epad[:-2, 1:-1] | epad[2:, 1:-1] | epad[1:-1, :-2] | epad[1:-1, 2:])
    for y, x in zip(*np.nonzero(ring)):
        img[y, x] = OUTLINE if near_body[y, x] else GLOW_LINE
    # 5) halo do brilho: 1 px translucido alem do contorno, ao longo do gume e na frente do olho
    if glow >= 0.55:
        full = img[:, :, 3] > 0
        a = int(min(255, 120 * glow))
        for sx_, sy_ in edge_px:
            for dx, dy in ((0, -2), (2, 0), (1, -1), (-1, -1), (1, 1), (0, -1), (1, 0)):
                X, Y = sx_ + dx, sy_ + dy
                if 0 <= X < CELL and 0 <= Y < CELL and not full[Y, X]:
                    img[Y, X] = (176, 120, 255, a)
                    full[Y, X] = True
    if eye:
        ex, ey = eye
        if ex + 1 < CELL and tuple(img[ey, ex + 1]) in (OUTLINE, GLOW_LINE):
            img[ey, ex + 1] = C("#8D57DA")          # o olho vaza 1 px pela borda do elmo
            if ex + 2 < CELL and img[ey, ex + 2, 3] == 0 and glow >= 0.55:
                img[ey, ex + 2] = (176, 120, 255, 80)
    cleanup(img)
    return Image.fromarray(img, "RGBA")


def cleanup(img):
    """Pixel de contorno sozinho (sem vizinho opaco de cor) some."""
    a = img[:, :, 3] > 200
    h, w = a.shape
    for y in range(h):
        for x in range(w):
            if a[y, x] and tuple(img[y, x]) in (OUTLINE, GLOW_LINE):
                nb = [img[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                      if 0 <= y + dy < h and 0 <= x + dx < w]
                if sum(1 for n in nb if n[3] > 200 and tuple(n) not in (OUTLINE, GLOW_LINE)) == 0:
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


# ------------------------------------------------------------------ pranchas de revisao
def test_sheet(sheet, path):
    """idle0/run1/atkA_strike/heavy_wind em 1x e 2x sobre 4 fundos + silhueta 1 bit."""
    picks = ["idle0", "run1", "atkA_strike", "heavy_wind"]
    bgs = [C("#2A1F45"), C("#5DAA48"), C("#C9D8C0"), C("#121018")]
    w = len(picks) * 104 + 8
    h = len(bgs) * 72 + 72
    out = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    for r, bg in enumerate(bgs):
        ImageDraw.Draw(out).rectangle([0, r * 72, w, r * 72 + 71], fill=bg)
        for i, n in enumerate(picks):
            f = FRAMES.index(n)
            c = sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))
            x0 = 8 + i * 104
            out.alpha_composite(c, (x0, r * 72 + 36))
            out.alpha_composite(c.resize((64, 64), Image.NEAREST), (x0 + 36, r * 72 + 4))
    y0 = len(bgs) * 72
    ImageDraw.Draw(out).rectangle([0, y0, w, h], fill=(235, 235, 235, 255))
    for i, n in enumerate(picks):
        f = FRAMES.index(n)
        c = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL)))
        m = np.zeros((CELL, CELL, 4), dtype=np.uint8)
        m[c[:, :, 3] > 200] = (0, 0, 0, 255)
        out.alpha_composite(Image.fromarray(m, "RGBA").resize((64, 64), Image.NEAREST), (8 + i * 104 + 36, y0 + 4))
    out.resize((out.width * 2, out.height * 2), Image.NEAREST).save(path)


def ingame(sheet, path):
    """Simulacao no jogo, escala 2x: recortes reais (vale/santuario) + fundo chapado violeta e grama."""
    picks = ["idle0", "atkA_strike", "run1"]
    old = Image.open(ROOT / "assets" / "sprites" / "heroes32.png").convert("RGBA")
    rows = []
    # as capturas estao a 6 px por px do mundo; 2x no jogo = 1/3 delas
    for fname, x0, ground in (("comparacao_vale.png", 525, 312), ("comparacao_santuario.png", 306, 330)):
        src = Image.open(ROOT / "art_review" / "hero_hd" / fname).convert("RGBA")
        crop = src.crop((x0, 0, x0 + 234, 360)).resize((78, 120), Image.NEAREST)
        rows.append((crop, ground // 3))
    flat = Image.new("RGBA", (78, 120), C("#2A2240"))
    ImageDraw.Draw(flat).rectangle([0, 98, 78, 120], fill=C("#4E8A3A"))
    ImageDraw.Draw(flat).rectangle([0, 98, 78, 99], fill=C("#6FB04F"))
    rows.append((flat, 98))
    cols = len(picks) + 1
    out = Image.new("RGBA", (cols * 78, len(rows) * 120), (0, 0, 0, 255))
    for r, (bg, ground) in enumerate(rows):
        for c in range(cols):
            out.alpha_composite(bg, (c * 78, r * 120))
            if c < len(picks):
                f = FRAMES.index(picks[c])
                spr = sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))
            else:
                spr = old.crop((0, 0, 32, 32))      # original (referencia)
            spr = spr.resize((64, 64), Image.NEAREST)
            out.alpha_composite(spr, (c * 78 + 7, r * 120 + ground - 62))
        ImageDraw.Draw(out).line([(cols - 1) * 78, r * 120, (cols - 1) * 78, r * 120 + 119], fill=(0, 0, 0, 255))
    out.save(path)
    out.resize((out.width * 2, out.height * 2), Image.NEAREST).save(path.with_name("ingame_zoom.png"))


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
    for n in picks[:4]:
        f = FRAMES.index(n)
        c = np.array(sheet.crop((f * CELL, 0, f * CELL + CELL, CELL))).reshape(-1, 4)
        c = c[c[:, 3] > 200]
        print(n, "cores:", len({tuple(v) for v in c}))
    if all(k in names for k in ("idle0", "run1", "atkA_strike", "heavy_wind")):
        test_sheet(sheet, OUT / "teste_fundos.png")
        ingame(sheet, OUT / "ingame.png")
    print("ok")


if __name__ == "__main__":
    main()
