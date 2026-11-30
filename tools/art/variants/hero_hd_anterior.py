"""Herois "HD": desenho em alta resolucao (formas suaves) reduzido para pixel art.

Pipeline (por quadro):
  1. cada peca (elmo, peitoral, ombreiras, bracos, pernas, capa, espada) e um poligono suave desenhado
     em SS x a resolucao final (SS = 8), posicionado por um esqueleto (quadril, ombros, maos, pes, IK);
  2. luz vinda de cima/frente: faixas de sombra e brilho recortadas pela propria forma da peca
     (o pixel e sombra se, andando na direcao da luz, sai da peca; brilho no lado oposto);
  3. reducao para a celula final pela COR DOMINANTE de cada bloco SSxSS (sem misturar cores);
     cobertura minima decide se o pixel existe;
  4. contorno escuro por peca (sel-out), composicao de tras para frente e limpeza de pixels soltos.

Saida: assets/sprites/heroes_v3/<id>.png (48 colunas x 4 equipes, celula 32 = mesmo tamanho dos outros herois)
Uso:   python tools/art/hero_hd.py elyel
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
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


# rampas: 0 sombra profunda, 1 sombra, 2 base, 3 luz, 4 brilho (5 especular quando existir)
RAMPS = {
    "steel": [C("#24212F"), C("#3A3749"), C("#555366"), C("#7A7A8E"), C("#A4A6B8"), C("#D6D8E6")],
    "mail": [C("#16131F"), C("#22202D"), C("#2F2C3D"), C("#423F55"), C("#5A576F")],
    "leather": [C("#1C120C"), C("#3A2416"), C("#5B3A22"), C("#7D5433"), C("#A06E45")],
    "violet": [C("#1A0D2E"), C("#381A63"), C("#5E2EA0"), C("#8D57DA"), C("#C29BFF"), C("#EBDDFF")],
    "gold": [C("#3B2511"), C("#7A5322"), C("#B98830"), C("#E5BC57"), C("#FFE7A1")],
    "visor": [C("#7A3FD0"), C("#B27BFF"), C("#DCC0FF"), C("#F6EEFF"), C("#FFFFFF")],
    "blade": [C("#1B1530"), C("#3A2E66"), C("#7E66D6"), C("#C3AEFF"), C("#F4EEFF")],
}
TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
OUTLINE = C("#0B0912")
LIGHT = np.array([0.45, -0.89])          # direcao PARA a luz (cima e um pouco para a frente)
EMISSIVE = {"visor"}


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


class Part:
    """Peca desenhada em alta resolucao: mascara + material. levels opcionais (desenhos internos)."""

    def __init__(self, material, emissive=False, outline=True, flat=None):
        self.material = material
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []          # (poligono, nivel fixo) pintados por cima do sombreado
        self.emissive = emissive
        self.outline = outline
        self.flat = flat          # nivel fixo (sem sombreado)

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


def shade(mask_np, width_px):
    """Niveis 0..4 por pixel em alta resolucao, a partir da forma: lado da luz claro, lado oposto escuro."""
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
    toward_small = shifted(w * 0.16)       # andando um pouco para a luz ainda esta dentro?
    toward_big = shifted(w * 0.42)
    away_small = shifted(-w * 0.14)
    away_big = shifted(-w * 0.36)
    lv[m & ~away_big] = 1                  # faixa de sombra (lado oposto a luz)
    lv[m & ~away_small] = 0                # sombra profunda na borda de baixo/tras
    lv[m & ~toward_big] = 3                # luz no lado de cima/frente
    lv[m & ~toward_small] = 4              # brilho fino na borda iluminada
    lv[~m] = -1
    return lv


def reduce_part(part, width_px):
    """Alta resolucao -> celula: cobertura minima e nivel dominante de cada bloco."""
    mnp = np.array(part.mask)
    if part.flat is not None:
        lv = np.where(mnp > 127, part.flat, -1).astype(np.int8)
    else:
        lv = shade(mnp, width_px)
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
            if cover[y, x] < 0.42:
                continue
            vals = blocks[y, x][blocks[y, x] >= 0]
            out[y, x] = np.bincount(vals.astype(np.int64)).argmax()
    return out


# ------------------------------------------------------------------ poses (mesma tabela das 48 animacoes)
BASE = dict(bob=0, lean=0.0, ffoot=(19.2, 31.2), bfoot=(12.0, 31.2), fhand=(20.8, 21.6), bhand=(11.2, 21.6),
            sword=-62.0, glow=0.5, cape=0.0, head=(0, 0), crouch=0, guard=False, hurt=False)


def pose(**kw):
    p = dict(BASE)
    p.update(kw)
    return p


def S(x, y):
    return (x * 0.8, y * 0.8)


def poses():
    P = {}
    P["idle0"] = pose()
    P["idle1"] = pose(bob=1, cape=0.5, fhand=S(26, 28), bhand=S(14, 28))
    P["idle2"] = pose(bob=1, cape=1.0, fhand=S(26, 28), bhand=S(14, 28), glow=0.8)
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
    P["atkA_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(20, 20), bhand=S(13, 26), sword=-120.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.0, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(30, 26), bhand=S(14, 28), sword=-8.0, glow=1.0, cape=1.5)
    P["atkA_follow"] = pose(lean=1.6, bob=1, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(15, 28), sword=38.0, glow=0.8, cape=1.8)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(25, 32), bhand=S(14, 28), sword=40.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.0, ffoot=S(27, 39), bfoot=S(13, 39), fhand=S(31, 24), bhand=S(15, 27), sword=-35.0, glow=1.0, cape=2.0)
    P["atkB_follow"] = pose(lean=1.2, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-95.0, glow=0.8, cape=1.5)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-1.6, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-150.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.4, bob=2, crouch=3, ffoot=S(27, 39), bfoot=S(12, 39), fhand=S(30, 31), bhand=S(27, 31), sword=12.0, glow=1.0, cape=2.5)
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
    P["dash"] = pose(lean=3.2, bob=2, crouch=2, ffoot=S(28, 38), bfoot=S(10, 37), fhand=S(30, 30), bhand=S(11, 27), sword=8.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(25, 13), bhand=S(13, 28), sword=-90.0, glow=1.0, cape=1.0)
    return P


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def elyel_parts(p, team):
    """Lista de (Part, largura tipica em px finais) de tras para frente."""
    hipx, hipy = 15.4, 22.2 + p["bob"] * 0.8
    shx = hipx + p["lean"]
    shy = hipy - 7.2 + p["crouch"] * 0.25
    fsh, bsh = (shx + 2.0, shy + 1.0), (shx - 1.8, shy + 1.0)
    parts = []
    # capa violeta da classe, com forro na cor da equipe aparecendo na borda
    sw = p["cape"] * 0.8
    cape = Part("violet")
    bot = min(30.5, hipy + 7.5)
    cape.poly([(bsh[0] - 0.5, shy - 0.8), (fsh[0], shy - 0.4), (shx + 0.5 - sw * 0.3, bot - 1.5), (shx - 3 - sw * 1.2, bot + 0.6),
               (bsh[0] - 6.5 - sw * 1.6, bot), (bsh[0] - 4.5 - sw * 0.8, shy + 4)])
    cape.paint([(bsh[0] - 5.5 - sw * 1.5, bot - 0.5), (bsh[0] - 4.3 - sw * 1.4, bot - 1.6), (shx - 2.6 - sw * 1.2, bot - 1.3),
                (shx - 3 - sw * 1.2, bot)], 9)
    parts.append((cape, 5.0))
    # braco de tras
    bh = (p["bhand"][0] + p["lean"] * 0.4, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.6, 3.4, 1)
    barm = Part("steel")
    barm.poly(capsule_pts(bsh, belb, 1.4, 1.2)); barm.poly(capsule_pts(belb, bh, 1.2, 1.3))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.5, 1.4))
    parts.append((barm, 2.6))
    # perna de tras
    bf = p["bfoot"]
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 4.7, 4.4, -1)
    bleg = Part("mail")
    bleg.poly(capsule_pts(bhip, bkn, 1.7, 1.5))
    parts.append((bleg, 3.0))
    bgr = Part("steel")
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.45, 1.3))
    bgr.poly([(bf[0] - 1.6, bf[1] - 2.2), (bf[0] + 1.8, bf[1] - 1.6), (bf[0] + 3.0, bf[1] + 0.4), (bf[0] - 1.7, bf[1] + 0.4)])
    parts.append((bgr, 2.6))
    # tronco: peitoral com quilha, cintura, saiote de placas (tassets) e faixa da equipe
    torso = Part("steel")
    torso.poly([(bsh[0] - 1.9, shy), (fsh[0] + 1.4, shy - 0.2), (fsh[0] + 2.3, shy + 2.6), (hipx + 2.6, hipy - 1.2),
                (hipx + 2.8, hipy + 2.6), (hipx - 3.0, hipy + 2.6), (hipx - 2.7, hipy - 1.2), (bsh[0] - 2.2, shy + 3)])
    torso.paint([(shx + 0.4, shy + 0.6), (shx + 1.0, shy + 0.6), (hipx + 0.9, hipy - 1.5), (hipx + 0.3, hipy - 1.5)], 1)  # quilha
    torso.paint([(shx + 1.6, shy + 1.2), (shx + 2.8, shy + 2.4), (shx + 1.6, shy + 3.6), (shx + 0.4, shy + 2.4)], 11)  # emblema violeta
    parts.append((torso, 6.0))
    sash = Part("team", flat=None)
    sash.poly([(hipx - 2.9, hipy - 1.4), (hipx + 2.8, hipy - 1.6), (hipx + 2.9, hipy - 0.1), (hipx - 3.0, hipy + 0.1)])
    parts.append((sash, 1.6))
    # alca de couro em diagonal (marca do Elyel)
    strap = Part("leather")
    strap.poly([(bsh[0] - 0.6, shy + 0.2), (bsh[0] + 0.7, shy - 0.1), (hipx + 2.6, hipy - 1.3), (hipx + 1.6, hipy - 0.9)])
    strap.paint(ellipse_pts(shx + 0.6, shy + 3.2, 0.7, 0.7), 10)   # fivela dourada
    parts.append((strap, 1.2))
    # perna da frente
    ff = p["ffoot"]
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 4.7, 4.4, -1)
    fleg = Part("mail")
    fleg.poly(capsule_pts(fhip, fkn, 1.8, 1.6))
    parts.append((fleg, 3.2))
    fgr = Part("steel")
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.55, 1.35))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.3), (ff[0] + 1.9, ff[1] - 1.7), (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.8, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.4, 1.2))     # joelheira
    parts.append((fgr, 2.8))
    # elmo: domo com aba frontal, fenda do visor brilhando e crista violeta
    hx = shx + 0.6 + p["head"][0] * 0.8
    hy = shy - 3.9 + p["head"][1] * 0.8
    helm = Part("steel")
    helm.poly([(hx - 3.6, hy + 2.6), (hx - 3.9, hy - 0.8), (hx - 2.6, hy - 3.6), (hx + 0.2, hy - 4.4), (hx + 2.8, hy - 3.6),
               (hx + 4.1, hy - 1.2), (hx + 4.3, hy + 1.9), (hx + 3.2, hy + 3.4), (hx - 2.0, hy + 3.6)])
    helm.paint([(hx - 0.4, hy - 4.3), (hx + 0.4, hy - 4.3), (hx + 0.6, hy + 3.4), (hx - 0.3, hy + 3.4)], 1)   # nervura central
    for k in range(3):   # furos de respiro
        helm.paint(ellipse_pts(hx + 2.6, hy + 1.6 + k * 0.0 + 0.0, 0.0 + 0.45, 0.45), 0) if k == 0 else None
    parts.append((helm, 7.0))
    crest = Part("violet")
    crest.poly([(hx - 2.0, hy - 3.6), (hx - 1.6, hy - 6.0), (hx - 0.2, hy - 7.6), (hx + 1.2, hy - 7.2), (hx + 0.9, hy - 4.2)])
    crest.paint([(hx - 0.4, hy - 7.4), (hx + 1.2, hy - 7.2), (hx + 0.9, hy - 4.6), (hx + 0.2, hy - 4.6)], 4)
    parts.append((crest, 1.6))
    visor = Part("visor", flat=2, outline=False)
    if p["hurt"]:
        visor.poly([(hx + 0.2, hy - 0.2), (hx + 4.2, hy - 0.5), (hx + 4.2, hy + 0.3), (hx + 0.2, hy + 0.5)])
    else:
        visor.poly([(hx - 2.2, hy - 1.3), (hx + 4.4, hy - 1.6), (hx + 4.4, hy + 0.9), (hx - 2.2, hy + 0.9)])
        visor.paint([(hx + 1.6, hy - 1.4), (hx + 4.4, hy - 1.6), (hx + 4.4, hy + 0.9), (hx + 1.6, hy + 0.9)], 3)
        visor.paint([(hx + 3.0, hy - 1.0), (hx + 4.4, hy - 1.0), (hx + 4.4, hy + 0.2), (hx + 3.0, hy + 0.2)], 4)
    parts.append((visor, 1.0))
    # braco da frente com ombreira grande
    fh = (p["fhand"][0] + p["lean"] * 0.4, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.6, 3.4, 1)
    farm = Part("steel")
    farm.poly(capsule_pts(fsh, felb, 1.5, 1.3)); farm.poly(capsule_pts(felb, fh, 1.3, 1.4))
    farm.poly(ellipse_pts(fh[0], fh[1], 1.6, 1.5))
    parts.append((farm, 2.8))
    paul = Part("steel")
    paul.poly(ellipse_pts(fsh[0] + 0.1, fsh[1] - 0.4, 2.9, 2.2, cut=1.0))
    paul.paint([(fsh[0] - 2.7, fsh[1] + 0.2), (fsh[0] + 2.9, fsh[1] + 0.2), (fsh[0] + 2.9, fsh[1] + 0.7), (fsh[0] - 2.7, fsh[1] + 0.7)], 11)
    parts.append((paul, 4.4))
    # espada: lamina violeta com gume claro, guarda e cabo
    glow = []
    ang = math.radians(p["sword"])
    dx, dy = math.cos(ang), math.sin(ang)
    px_, py_ = -dy, dx
    L = 12.5
    blade = Part("blade")
    tipx, tipy = fh[0] + dx * (L + 2), fh[1] + dy * (L + 2)
    b0 = (fh[0] + dx * 1.6, fh[1] + dy * 1.6)
    blade.poly([(b0[0] + px_ * 0.95, b0[1] + py_ * 0.95), (tipx - dx * 2 + px_ * 0.7, tipy - dy * 2 + py_ * 0.7), (tipx, tipy),
                (tipx - dx * 2 - px_ * 0.6, tipy - dy * 2 - py_ * 0.6), (b0[0] - px_ * 0.85, b0[1] - py_ * 0.85)])
    # gume: faixa clara do lado de cima da lamina
    blade.paint([(b0[0] + px_ * 0.95, b0[1] + py_ * 0.95), (tipx - dx * 2 + px_ * 0.7, tipy - dy * 2 + py_ * 0.7), (tipx, tipy),
                 (tipx - dx * 2 + px_ * 0.1, tipy - dy * 2 + py_ * 0.1), (b0[0] + px_ * 0.2, b0[1] + py_ * 0.2)], 4)
    for t in range(2, int(L) + 2):
        glow.append((fh[0] + dx * t, fh[1] + dy * t))
    guard = Part("gold")
    gc = (fh[0] + dx * 1.3, fh[1] + dy * 1.3)
    guard.poly(capsule_pts((gc[0] + px_ * 2.1, gc[1] + py_ * 2.1), (gc[0] - px_ * 2.1, gc[1] - py_ * 2.1), 0.55, 0.55))
    grip = Part("leather")
    grip.poly(capsule_pts((fh[0] - dx * 0.5, fh[1] - dy * 0.5), (fh[0] - dx * 2.4, fh[1] - dy * 2.4), 0.55, 0.55))
    grip.poly(ellipse_pts(fh[0] - dx * 2.9, fh[1] - dy * 2.9, 0.75, 0.75))
    parts.append((grip, 1.0))
    parts.append((blade, 1.8))
    parts.append((guard, 1.0))
    # mao da frente por cima do cabo (luva)
    glove = Part("steel")
    glove.poly(ellipse_pts(fh[0], fh[1], 1.55, 1.45))
    parts.append((glove, 2.8))
    if p["guard"]:
        shield = Part("visor", flat=2, outline=False)
        shield.poly(ellipse_pts(fh[0] + 3.6, fh[1] + 1.0, 1.4, 6.0))
        shield.paint(ellipse_pts(fh[0] + 3.2, fh[1] + 1.0, 0.6, 5.2), 4)
        parts.append((shield, 1.5))
    return parts, glow


# niveis "especiais" pintados como detalhe: 9 forro da equipe, 10 dourado, 11 friso violeta
SPECIAL = {9: ("team", 2), 10: ("gold", 3), 11: ("violet", 3)}


def render(p, team, hero="elyel"):
    parts, glow = elyel_parts(p, team)
    ramps = dict(RAMPS); ramps["team"] = TEAM[team]
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    for part, width in parts:
        lv = reduce_part(part, width * SS)
        ys, xs = np.nonzero(lv >= 0)
        if part.outline:
            # contorno interno no tom mais escuro do proprio material (separa as pecas sem virar mancha preta)
            occ = lv >= 0
            pad = np.pad(occ, 1)
            ring = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~occ
            img[ring] = ramps[part.material][0]
        for y, x in zip(ys, xs):
            v = int(lv[y, x])
            if v in SPECIAL:
                rp, lvl = SPECIAL[v]
                img[y, x] = ramps[rp][lvl]
            else:
                ramp = ramps[part.material]
                img[y, x] = ramp[min(v, len(ramp) - 1)]
    # brilho da lamina (por baixo das bordas transparentes proximas)
    amt = p["glow"]
    for gx, gy in glow:
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                x, y = int(round(gx + ox)), int(round(gy + oy))
                if 0 <= x < CELL and 0 <= y < CELL and img[y, x, 3] == 0:
                    img[y, x] = (180, 120, 255, int(70 * amt))
    # silhueta externa: contorno quase preto so por fora (o que encosta no transparente)
    solid = img[:, :, 3] > 200
    pad = np.pad(solid, 1)
    edge = solid & ~(pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:])
    ring_mat = {tuple(r[0]) for r in ramps.values()}
    for y, x in zip(*np.nonzero(edge)):
        if tuple(img[y, x]) in ring_mat:
            img[y, x] = OUTLINE
    cleanup(img)
    return Image.fromarray(img, "RGBA")


def cleanup(img):
    """Pixel de contorno sozinho (sem vizinho opaco de cor) some; buraco de 1 px no meio da peca e preenchido."""
    a = img[:, :, 3] > 200
    h, w = a.shape
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            if a[y, x] and tuple(img[y, x]) == OUTLINE:
                nb = [img[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))]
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


def main():
    hero = sys.argv[1] if len(sys.argv) > 1 else "elyel"
    only = sys.argv[2:] if len(sys.argv) > 2 else None
    P = poses()
    out_dir = ROOT / "assets" / "sprites" / "heroes_v3"
    rev_dir = ROOT / "art_review" / "hero_hd"
    out_dir.mkdir(parents=True, exist_ok=True)
    rev_dir.mkdir(parents=True, exist_ok=True)
    names = only or FRAMES
    sheet = Image.new("RGBA", (CELL * len(FRAMES), CELL * 4), (0, 0, 0, 0))
    for team in range(4 if not only else 1):
        for name in names:
            sheet.paste(frame(name, P, team), (FRAMES.index(name) * CELL, team * CELL))
    if not only:
        sheet.save(out_dir / ("%s.png" % hero))
    # prancha: novo (cima) x original (baixo), 6x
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
    rev.save(rev_dir / ("%s_review.png" % hero))
    print("ok")


if __name__ == "__main__":
    main()
