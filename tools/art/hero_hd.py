"""Gerador HD do Elyel (Cavaleiro das Sombras).

Base: variante C (silhueta: elmo de topo reto, pluma, espada grande na grade), com enxertos do juri:
  B (oficio)  -> aco um degrau mais claro no peito/coxas, placa do peito como plano de luz, especular colocado
                 a mao (1-2 px), contorno seletivo (sel-out), bainha no quadril de tras, lamina que se ajusta a celula
                 e passa atras do elmo quando erguida para tras, paleta enxuta;
  D (luz)     -> luz de recorte violeta nas costas/topo (do quadril para cima), olho que vaza 1 px pelo contorno,
                 contorno da lamina em violeta profundo (nunca preto);
  A/D         -> pecas de tras um nivel abaixo, pe de tras mais alto.

Pipeline (por quadro):
  1. pecas grandes sao poligonos suaves em SS x a resolucao final, posicionados por um esqueleto (IK);
  2. sombreado por FAIXAS GRANDES recortadas pela forma (sombra / base / luz); sombra profunda so na capa;
  3. reducao pela cor dominante de cada bloco SSxSS + filtro de maioria (tira px soltos) + especular a mao;
  4. pecas de identidade desenhadas DIRETO na grade 32x32 (lamina, guarda, cabo, visor, alca, cinto, bainha);
  5. separacao por valor + 1 px de sombra sob as pecas da frente; rim violeta; contorno seletivo.

Saida oficial: assets/sprites/heroes_v3/<id>.png (48 colunas x 4 equipes, celula 32)
               art_review/hero_hd/<id>_review.png (nova em cima, original embaixo, 6x)
Conferencia:   art_review/hero_hd/<id>_todos.png (48 quadros da equipe 0, 4x, com nomes)
               art_review/hero_hd/<id>_ingame_sim.png (simulacao 2x sobre o Vale e o Santuario)
               art_review/hero_hd/<id>_teste_fundos.png (1x/2x sobre 4 fundos + silhueta 1 bit)

Uso:   python tools/art/hero_hd.py elyel                         (48 quadros x 4 equipes + pranchas)
       python tools/art/hero_hd.py elyel idle0 atkA_strike run1  (so alguns quadros, equipe azul; nao grava a folha)
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
import os
# variaveis de ambiente para testar variantes sem tocar na arte oficial:
#   HERO_MODULE=caminho/do/modulo.py   ART_OUT=pasta das pranchas   SHEET_OUT=pasta da folha
OUT = Path(os.environ["ART_OUT"]) if os.environ.get("ART_OUT") else ROOT / "art_review" / "hero_hd"
SHEET_DIR = Path(os.environ["SHEET_OUT"]) if os.environ.get("SHEET_OUT") else ROOT / "assets" / "sprites" / "heroes_v3"
if not OUT.is_absolute():
    OUT = ROOT / OUT
if not SHEET_DIR.is_absolute():
    SHEET_DIR = ROOT / SHEET_DIR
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
    # animacao v2 (colunas 48..56): antecipacao e borrao dos golpes, golpe aereo, dor no ar e corpo voando
    "atkA_antic", "atkA_smear", "atkB_antic", "atkB_smear", "heavy_antic", "heavy_smear",
    "air_slash", "hurt_air", "dead_fly",
    # golpe aereo completo (colunas 57..58): preparacao e continuacao com as pernas encolhidas
    "air_antic", "air_follow",
]


def C(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


# rampas: 0 sombra profunda, 1 sombra, 2 base, 3 luz, 4 especular (so colocado a mao)
# aco negro de matiz deslocado (sombra puxa para o violeta, luz esfria), um degrau mais claro que a variante C
RAMPS = {
    "steel": [C("#120F1C"), C("#2A223E"), C("#41395F"), C("#686091"), C("#BAB6EA")],
    "mail": [C("#120F1C"), C("#120F1C"), C("#2A223E"), C("#41395F"), C("#41395F")],
    "leather": [C("#8A5630"), C("#8A5630"), C("#8A5630"), C("#B87A45"), C("#B87A45")],
    "cape": [C("#120F1C"), C("#1F0F38"), C("#33175C"), C("#4C2385"), C("#4C2385")],
    "gold": [C("#C8912E"), C("#C8912E"), C("#C8912E"), C("#E5BC57"), C("#E5BC57")],
    "visor": [C("#1F0F38"), C("#5A3F9E"), C("#8D57DA"), C("#D7BDFF"), C("#F6EEFF")],
}
TEAM = [
    [C("#0E1838"), C("#1E336B"), C("#3765D0"), C("#6A95EE"), C("#A8C4FF")],
    [C("#360E16"), C("#76212E"), C("#BF3739"), C("#E66657"), C("#FFA88A")],
    [C("#0E2817"), C("#225634"), C("#3C914D"), C("#69C571"), C("#AEE99D")],
    [C("#3B280D"), C("#866023"), C("#D4A12B"), C("#F0C84C"), C("#FFE798")],
]
OUTLINE = C("#0B0912")
BLADE_OUT = C("#33175C")           # contorno da lamina: violeta profundo, nunca preto
RIM_STEEL = C("#5A3F9E")           # luz de recorte violeta (costas/topo) no aco
RIM_CAPE = C("#4C2385")            # idem na capa
EYE_LEAK = C("#5A3F9E")            # o olho vaza 1 px pelo contorno da frente
LIGHT = np.array([0.45, -0.89])     # direcao PARA a luz (cima e um pouco para a frente)

# ------------------------------------------------------------------ herois (modulos)
# Elyel mora neste arquivo (elyel_parts). Os outros herois ficam em tools/art/heroes_hd/<id>.py, com a API:
#   parts(p, team) -> (lista de (Part|PixelPart, largura), hip_y)        obrigatorio
#   tweak_poses(P)          ajusta a tabela de poses (dict nome -> pose) opcional
#   extra_ramps(team) -> dict de rampas extras (nome -> lista de C(...)) opcional
#   RIM_STEEL, RIM_CAPE, BLADE_OUT, EYE_LEAK, SLASH_WHITE, SLASH_LIGHT, SLASH_MID   cores opcionais
#   frame_override(name, P, team) -> Image ou None                       opcional (quadros especiais)
HERO_CLS = {"elyel": 0, "yohann": 1, "pedragon": 2, "leonhart": 3, "brunor": 4, "vithur": 5, "danyel": 6, "carolyna": 7}
HERO = None


def hero_style(name, default):
    return getattr(HERO, name, default) if HERO is not None else default


def load_hero(hero):
    import importlib.util
    import types
    if hero == "elyel":
        return types.SimpleNamespace(parts=elyel_parts)
    path = ROOT / "tools" / "art" / "heroes_hd" / ("%s.py" % hero)
    if os.environ.get("HERO_MODULE"):
        path = Path(os.environ["HERO_MODULE"])
        if not path.is_absolute():
            path = ROOT / path
    if not path.exists():
        raise SystemExit("heroi sem modulo: %s" % path)
    spec = importlib.util.spec_from_file_location("hero_%s" % hero, path)
    mod = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = mod
    spec.loader.exec_module(mod)
    return mod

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

    def __init__(self, material, flat=None, back=False, sep=False, big=False, deep=False, maxlv=None, spec=0, name=""):
        self.kind = "hd"
        self.material = material
        self.mask = Image.new("L", (HI, HI), 0)
        self.d = ImageDraw.Draw(self.mask)
        self.detail = []
        self.flat = flat          # nivel fixo (sem sombreado)
        self.back = back          # peca de tras: rampa um nivel abaixo, sem luz
        self.sep = sep            # 1 px de sombra embaixo/atras dela sobre o que ja existe
        self.big = big            # peca grande: cobertura minima maior
        self.deep = deep          # sombra profunda (nivel 0) no lado oposto a luz
        self.maxlv = maxlv
        self.spec = spec          # px de especular (nivel 4) colocados no ponto mais voltado a luz
        self.name = name

    def poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=255)

    def paint(self, pts, level):
        self.detail.append(([(x * SS, y * SS) for x, y in pts], level))


class PixelPart:
    """Peca desenhada direto na grade final: {(y, x): cor}. fn(ctx) gera os px na hora de compor."""

    def __init__(self, name, fn):
        self.kind = "px"
        self.name = name
        self.fn = fn


def shade(mask_np, width_px, deep):
    """Tres faixas grandes: base 2, sombra 1 no lado oposto a luz, luz 3 na borda de cima/frente."""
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
    lv[m & ~shifted(-w * 0.30)] = 1
    lv[m & ~shifted(w * 0.32)] = 3
    if deep:
        lv[m & ~shifted(-w * 0.10)] = 0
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
        lv = shade(mnp, width_px, part.deep)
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
    if part.spec:
        ys, xs = np.nonzero(out == 3)
        if len(ys):
            score = xs * LIGHT[0] + ys * LIGHT[1]
            for i in np.argsort(-score, kind="stable")[:part.spec]:
                out[ys[i], xs[i]] = 4
    return out


# ------------------------------------------------------------------ poses
# idle ereto, base em V, espada erguida para a frente (vazio entre lamina e corpo)
BASE = dict(bob=0, lean=0.0, ffoot=(19.6, 31.0), bfoot=(11.4, 31.0), fhand=(21.4, 20.8), bhand=(11.0, 21.6),
            sword=-63.4, glow=0.5, cape=0.0, head=(0, 0), crouch=0, guard=False, hurt=False, dx=0.0, blen=16.5)


def pose(**kw):
    p = dict(BASE)
    p.update(kw)
    return p


def restyle(P, name, arc=None, **kw):
    """Coreografia propria de um heroi: troca campos de uma pose (coordenadas da celula, nao S())."""
    if name not in P:
        return
    P[name].update(kw)
    if arc is not None:
        P[name]["arc"] = arc


def S(x, y):
    return (x * 0.8, y * 0.8)


def poses():
    P = {}
    P["idle0"] = pose()
    P["idle1"] = pose(cape=0.5, glow=0.6, fhand=(21.4, 21.0))
    P["idle2"] = pose(bob=1, cape=1.0, glow=0.7, fhand=(21.4, 21.0), bhand=(11.0, 22.0))
    P["idle3"] = pose(cape=0.6, glow=0.6)
    run = [((26, 38), (12, 37), -1, 0.0), ((25, 39), (14, 35.5), 0, 0.5), ((22, 37), (17, 39), -1, 1.0),
           ((13, 37), (26, 38), -1, 1.5), ((15, 35.5), (25, 39), 0, 1.0), ((18, 39), (22, 37), -1, 0.5)]
    for k, (ff, bf, bob, cape) in enumerate(run):
        sw = math.sin(k / 6 * math.tau)
        P["run%d" % k] = pose(bob=bob, lean=1.8, ffoot=S(*ff), bfoot=S(*bf), cape=2.4 + cape, dx=-0.6,
                              fhand=S(25 + 3 * sw, 28 - abs(sw)), bhand=S(15 - 4 * sw, 27), sword=-28.0)
    P["runstart"] = pose(lean=1.4, ffoot=S(25, 39), bfoot=S(14, 37), cape=1.2, fhand=S(26, 28), bhand=S(13, 28), sword=-45.0)
    # salto bem legivel: subindo (joelho da frente alto, braco erguido), topo (pernas encolhidas), caindo (pernas soltas, bracos para cima)
    P["jump"] = pose(bob=-1, lean=0.6, ffoot=(20.6, 25.4), bfoot=(12.2, 30.2), cape=-2.2, fhand=(23.4, 16.0), bhand=(9.6, 19.8), sword=-78.0)
    P["apex"] = pose(bob=-1, lean=0.2, ffoot=(19.8, 26.2), bfoot=(13.6, 26.8), cape=0.6, fhand=(23.2, 19.4), bhand=(9.8, 18.6), sword=-52.0)
    P["fall"] = pose(lean=-0.4, ffoot=(19.4, 30.6), bfoot=(13.2, 28.0), cape=-2.6, fhand=(24.6, 16.8), bhand=(8.8, 16.6), sword=-32.0)
    P["prejump"] = pose(bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), cape=0.5, fhand=S(26, 31), bhand=S(14, 31), sword=-50.0)
    P["land"] = pose(bob=2, crouch=3, ffoot=S(25, 39), bfoot=S(13, 39), cape=1.5, fhand=S(27, 31), bhand=S(13, 31), sword=-20.0)
    P["skid"] = pose(bob=1, lean=-1.8, ffoot=S(27, 39), bfoot=S(16, 39), cape=2.5, fhand=S(23, 26), bhand=S(12, 25), sword=-80.0)
    P["turn"] = pose(bob=1, ffoot=S(21, 39), bfoot=S(17, 39), cape=-1.0, fhand=S(22, 28), bhand=S(16, 28), sword=-75.0)
    # golpes: corpo recua (dx) para a lamina caber na celula; estocada horizontal != run
    P["atkA_wind"] = pose(lean=-1.4, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(19, 20), bhand=S(13, 26), sword=-120.0, glow=0.8, cape=-0.5)
    P["atkA_strike"] = pose(lean=2.4, dx=-3.0, ffoot=S(28, 39), bfoot=S(12, 39), fhand=(23.4, 18.2), bhand=S(15, 27), sword=0.0, glow=1.0, cape=2.0)
    P["atkA_follow"] = pose(lean=1.8, bob=1, dx=-1.0, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(15, 28), sword=40.0, glow=0.8, cape=1.8)
    P["atkA_strike"]["arc"] = (-125.0, 0.0, 1.0)
    P["atkA_follow"]["arc"] = (-55.0, 40.0, 0.7)
    P["atkA_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 29), bhand=S(14, 28), sword=-30.0, cape=1.0)
    P["atkB_wind"] = pose(lean=0.4, bob=1, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(25, 32), bhand=S(14, 28), sword=40.0, glow=0.8, cape=0.5)
    P["atkB_strike"] = pose(lean=2.4, dx=-3.0, ffoot=S(28, 39), bfoot=S(12, 39), fhand=(23.0, 17.0), bhand=S(15, 27), sword=-27.0, glow=1.0, cape=2.2)
    P["atkB_follow"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(14, 39), fhand=S(27, 19), bhand=S(15, 27), sword=-95.0, glow=0.8, cape=1.5)
    P["atkB_strike"]["arc"] = (48.0, -27.0, 1.0)
    P["atkB_follow"]["arc"] = (8.0, -95.0, 0.7)
    P["atkB_recover"] = pose(lean=0.8, ffoot=S(25, 39), bfoot=S(14, 39), fhand=S(26, 27), bhand=S(14, 28), sword=-55.0, cape=1.0)
    P["heavy_wind"] = pose(lean=-1.8, bob=1, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(17, 17), bhand=S(19, 18), sword=-150.0, glow=1.0, cape=-1.0)
    P["heavy_strike"] = pose(lean=2.6, bob=2, crouch=3, dx=-3.4, ffoot=S(28, 39), bfoot=S(12, 39), fhand=(22.6, 21.6), bhand=(20.0, 22.6),
                             sword=27.0, glow=1.0, cape=2.5)
    P["heavy_recover"] = pose(lean=1.2, bob=2, crouch=2, dx=-1.0, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(28, 31), bhand=S(16, 30), sword=30.0, glow=0.7, cape=1.5)
    P["heavy_strike"]["arc"] = (-160.0, 27.0, 1.0)
    P["heavy_recover"]["arc"] = (-50.0, 30.0, 0.6)
    # ---- animacao v2: antecipacao exagerada, borrao entre preparacao e golpe, golpe aereo, dor no ar, corpo voando
    P["atkA_antic"] = pose(lean=-2.4, bob=1, crouch=1, ffoot=S(23, 39), bfoot=S(13, 39), fhand=(15.6, 15.6), bhand=S(13, 27),
                           sword=-150.0, glow=0.9, cape=-1.2)
    P["atkA_smear"] = pose(lean=1.2, dx=-1.6, ffoot=S(27, 39), bfoot=S(12, 39), fhand=(21.0, 14.6), bhand=S(14, 27), sword=-62.0,
                           glow=1.0, cape=1.2)
    P["atkA_smear"]["arc"] = (-150.0, -62.0, 0.9)
    P["atkB_antic"] = pose(lean=-0.8, bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(13, 39), fhand=S(23, 34), bhand=S(13, 29),
                           sword=70.0, glow=0.9, cape=0.2)
    P["atkB_smear"] = pose(lean=1.6, bob=1, dx=-1.6, ffoot=S(27, 39), bfoot=S(12, 39), fhand=(23.0, 22.0), bhand=S(15, 28),
                           sword=18.0, glow=1.0, cape=1.6)
    P["atkB_smear"]["arc"] = (70.0, 18.0, 0.9)
    P["heavy_antic"] = pose(lean=-2.8, bob=-1, ffoot=S(23, 39), bfoot=S(14, 39), fhand=(15.0, 13.6), bhand=(17.4, 14.4),
                            sword=-172.0, glow=1.0, cape=-1.8)
    P["heavy_smear"] = pose(lean=1.8, bob=1, crouch=1, dx=-2.2, ffoot=S(27, 39), bfoot=S(12, 39), fhand=(21.4, 15.2), bhand=(19.0, 16.4),
                            sword=-70.0, glow=1.0, cape=1.8)
    P["heavy_smear"]["arc"] = (-172.0, -70.0, 1.0)
    P["air_slash"] = pose(bob=-1, lean=1.6, ffoot=(19.8, 26.4), bfoot=(13.4, 27.4), fhand=(23.6, 19.4), bhand=(11.0, 18.0),
                          sword=24.0, glow=1.0, cape=-1.6)
    P["air_slash"]["arc"] = (-110.0, 24.0, 1.0)
    P["air_antic"] = pose(bob=-1, lean=-1.2, ffoot=(20.2, 26.0), bfoot=(13.0, 27.2), fhand=(15.4, 14.6), bhand=(11.4, 20.6),
                          sword=-150.0, glow=0.9, cape=-2.0)
    P["air_follow"] = pose(bob=-1, lean=1.8, ffoot=(19.4, 26.8), bfoot=(13.8, 27.8), fhand=(24.0, 25.6), bhand=(12.0, 19.4),
                           sword=70.0, glow=0.7, cape=-1.0)
    P["air_follow"]["arc"] = (-40.0, 70.0, 0.6)
    P["hurt_air"] = pose(lean=-3.2, bob=-1, ffoot=(21.4, 28.0), bfoot=(12.6, 26.6), fhand=(20.6, 14.4), bhand=(9.6, 15.4),
                         sword=-160.0, head=(-1, -1), cape=3.0, hurt=True)
    P["dead_fly"] = pose(lean=-3.6, ffoot=(22.4, 27.0), bfoot=(14.0, 29.4), fhand=(22.6, 13.8), bhand=(8.8, 17.0),
                         sword=-175.0, glow=0.1, head=(-1, -1), cape=3.5, hurt=True)
    P["cast_wind"] = pose(lean=-0.8, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(17, 28), bhand=S(22, 22), sword=-100.0, glow=0.9)
    P["cast_release"] = pose(lean=1.8, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 24), sword=-110.0, glow=1.0, cape=1.5)
    P["cast_hold"] = pose(lean=1.4, ffoot=S(26, 39), bfoot=S(13, 39), fhand=S(16, 28), bhand=S(31, 25), sword=-110.0, glow=1.0, cape=1.2)
    P["cast_recover"] = pose(lean=0.4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(21, 28), bhand=S(24, 27), sword=-80.0, glow=0.6)
    P["block"] = pose(lean=-0.8, bob=1, crouch=1, ffoot=S(25, 39), bfoot=S(13, 39), fhand=S(27, 22), bhand=S(25, 26), sword=-95.0, guard=True, glow=1.0)
    P["hurt0"] = pose(lean=-2.4, ffoot=S(23, 39), bfoot=S(14, 39), fhand=S(22, 25), bhand=S(11, 24), sword=-140.0, head=(-1, 0), cape=2.5, hurt=True)
    P["hurt1"] = pose(lean=-1.6, bob=1, ffoot=S(23, 39), bfoot=S(15, 39), fhand=S(23, 27), bhand=S(12, 26), sword=-120.0, head=(-1, 1), cape=1.5, hurt=True)
    P["dead0"] = pose(lean=-0.8, bob=3, crouch=4, ffoot=S(24, 39), bfoot=S(14, 39), fhand=(20.4, 27.4), bhand=S(14, 33), sword=0.0, blen=10.0, glow=0.2, head=(0, 1), hurt=True)
    P["dead1"] = pose(lean=1.6, bob=5, crouch=6, ffoot=S(25, 39), bfoot=S(15, 39), fhand=S(28, 36), bhand=S(16, 35), sword=5.0, glow=0.1, head=(1, 2), hurt=True)
    P["wall"] = pose(lean=-0.8, ffoot=S(24, 37), bfoot=S(20, 39), fhand=S(27, 29), bhand=S(25, 29), sword=63.0, blen=10.0, cape=-1.5)
    P["dash"] = pose(lean=3.4, bob=2, crouch=2, dx=-3.4, ffoot=S(28, 38), bfoot=S(10, 37), fhand=(21.8, 22.2), bhand=S(11, 27), sword=0.0, glow=1.0, cape=4.0)
    P["respawn0"] = pose(bob=4, crouch=5, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(25, 34), bhand=S(15, 33), sword=80.0, glow=1.0)
    P["respawn1"] = pose(bob=2, crouch=2, ffoot=S(24, 39), bfoot=S(14, 39), fhand=S(26, 30), bhand=S(14, 30), sword=-60.0, glow=1.0)
    P["victory"] = pose(bob=-1, ffoot=(19.8, 31.0), bfoot=(11.6, 31.0), fhand=(21.4, 20.0), bhand=(19.8, 20.6), sword=90.0, blen=11.0, glow=1.0, cape=1.4)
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


def inside(q, m=0):
    return m <= q[0] < CELL - m and m <= q[1] < CELL - m


def sword_px(fh, deg, blen, ctx):
    """Espada grande: lamina de 2 px (3 px junto a guarda), gume claro do lado da luz, guarda dourada de 5 px.
    O comprimento encolhe ate a ponta (e o contorno dela) caber na celula."""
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
    # cabo e pomo (atras da mao)
    q = line_pt(h, (-d[0], -d[1]), 2)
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
        if i <= 5:
            px[(q[1] - o[1], q[0] - o[0])] = B_BACK
    t = blade[-1]
    px[(t[1], t[0])] = B_TIP
    # guarda perpendicular (5 px) com centro claro
    pd = snap_dir(math.degrees(math.atan2(d[0], -d[1])))
    for i in range(-2, 3):
        q = line_pt(g, pd, i)
        px[(q[1], q[0])] = RAMPS["gold"][3] if i == 0 else RAMPS["gold"][2]
    ctx["blade_px"] = {(y, x) for (y, x), c in px.items() if c in (B_CORE, B_EDGE, B_TIP, B_BACK)}
    ctx["hand"] = h
    ctx["blade_len"] = math.hypot(t[0] - h[0], t[1] - h[1])
    return px


# ------------------------------------------------------------------ Elyel: cavaleiro das sombras
def deco(name, part, dots):
    """Detalhe pixel a pixel preso a uma peca: dots = [(x, y, cor)]; fora da peca nao pinta."""
    def fn(ctx):
        occ = ctx["occ"].get(part)
        px = {}
        for x, y, c in dots:
            x, y = rnd(x), rnd(y)
            if occ is not None and 0 <= x < CELL and 0 <= y < CELL and occ[y, x]:
                px[(y, x)] = c
        return px
    return (PixelPart(name, fn), 0)


def band(name, part, a, b, t, w, cols):
    """Faixa atravessada numa perna/braco que vai de a ate b, na altura t (0..1)."""
    x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
    ln = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
    nx, ny = -(b[1] - a[1]) / ln, (b[0] - a[0]) / ln
    if nx < 0 or (abs(nx) < 0.01 and ny < 0):
        nx, ny = -nx, -ny
    dots = []
    n = int(w * 4)
    for i in range(-n, n + 1):
        k = i / n
        dots.append((x + nx * w * k, y + ny * w * k, cols[min(len(cols) - 1, int((k + 1) / 2 * len(cols)))]))
    return deco(name, part, dots)


def elyel_parts(p, team):
    """Lista de pecas de tras para frente (Part com largura tipica em px, ou PixelPart)."""
    dx = p["dx"]
    hipx, hipy = 15.4 + dx, 21.4 + p["bob"] * 0.8 + p["crouch"] * 0.3
    shx = hipx + p["lean"]
    shy = hipy - 8.0 + p["crouch"] * 0.35
    fsh, bsh = (shx + 2.3, shy + 0.9), (shx - 2.2, shy + 0.9)
    hx = shx + 0.5 + p["head"][0] * 0.8
    hy = shy - 3.6 + p["head"][1] * 0.8
    parts = []
    sw = p["cape"] * 0.8
    # pluma: base violeta escura saindo do elmo, arco e cauda na cor da equipe (marca de time no topo)
    plume = Part("plume", name="plume")
    pt = sw * 0.35
    plume.poly([(hx + 0.6, hy - 3.6), (hx + 1.3, hy - 4.9), (hx + 0.8, hy - 6.2), (hx - 0.8, hy - 6.9), (hx - 2.9, hy - 6.6),
                (hx - 4.7 - pt * 0.5, hy - 5.5), (hx - 6.0 - pt, hy - 3.6), (hx - 6.6 - pt * 1.6, hy - 1.3 + pt * 0.2),
                (hx - 5.4 - pt, hy - 2.2), (hx - 4.5 - pt * 0.5, hy - 4.2), (hx - 2.7, hy - 5.1), (hx - 1.0, hy - 4.5), (hx - 1.2, hy - 3.6)])
    plume.paint([(hx + 2.0, hy - 3.4), (hx + 2.0, hy - 5.6), (hx - 0.4, hy - 5.6), (hx - 1.6, hy - 3.4)], 12)
    parts.append((plume, 2.2))
    # capa escura, forma dinamica: abre para tras e termina em duas pontas
    cape = Part("cape", name="cape", big=True, deep=True)
    bot = min(30.0, hipy + 6.2)
    cape.poly([(bsh[0] + 0.6, shy - 0.6), (fsh[0] - 0.6, shy - 0.3), (shx - 0.2 - sw * 0.3, hipy + 1.0),
               (shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
               (bsh[0] - 4.6 - sw * 1.9, bot - 2.0), (bsh[0] - 3.0 - sw * 1.0, shy + 3.4), (bsh[0] - 1.2, shy + 0.6)])
    # forro da equipe: faixa continua ao longo da barra
    cape.paint([(shx - 2.0 - sw * 0.9, bot + 0.2), (bsh[0] - 2.6 - sw * 1.3, bot - 1.2), (bsh[0] - 3.9 - sw * 1.6, bot + 0.6),
                (bsh[0] - 4.6 - sw * 1.9, bot - 2.0), (bsh[0] - 4.4 - sw * 1.85, bot - 3.4), (bsh[0] - 3.9 - sw * 1.6, bot - 0.8),
                (bsh[0] - 2.6 - sw * 1.3, bot - 2.6), (shx - 1.8 - sw * 0.9, bot - 1.2)], 9)
    parts.append((cape, 6.0))
    # braco de tras
    bh = (p["bhand"][0] + p["lean"] * 0.4 + dx, p["bhand"][1] + p["bob"] * 0.8)
    belb = ik(bsh, bh, 3.8, 3.4, 1)
    barm = Part("steel", back=True, name="barm")
    barm.poly(capsule_pts(bsh, belb, 1.3, 1.1)); barm.poly(capsule_pts(belb, bh, 1.1, 1.2))
    barm.poly(ellipse_pts(bh[0], bh[1], 1.4, 1.3))
    parts.append((barm, 2.4))
    # perna de tras (um nivel mais escura, pe mais alto)
    bf = (p["bfoot"][0] + dx, p["bfoot"][1] - 0.5)
    bhip = (hipx - 1.2, hipy + 0.4)
    bkn = ik(bhip, (bf[0], bf[1] - 1.2), 5.0, 4.6, -1)
    bleg = Part("mail", back=True, name="bleg")
    bleg.poly(capsule_pts(bhip, bkn, 1.6, 1.4))
    parts.append((bleg, 2.8))
    bgr = Part("steel", back=True, name="bgr")
    bgr.poly(capsule_pts(bkn, (bf[0], bf[1] - 1.2), 1.35, 1.2))
    bgr.poly([(bf[0] - 1.5, bf[1] - 2.1), (bf[0] + 1.7, bf[1] - 1.5), (bf[0] + 2.8, bf[1] + 0.4), (bf[0] - 1.6, bf[1] + 0.4)])
    parts.append((bgr, 2.4))

    # bainha de couro no quadril de tras, caida para tras (fecha o X marrom da original), ponteira dourada
    def sheath_fn(ctx):
        px = {}
        x0, y0 = rnd(hipx - 1.6), rnd(hipy + 0.6)
        n = 6
        for i in range(n):
            x, y = line_pt((x0, y0), (-2, 1), i)
            if i == n - 1:
                px[(y, x)] = RAMPS["gold"][2]
                continue
            px[(y, x)] = RAMPS["leather"][3] if i < 2 else RAMPS["leather"][2]
            px[(y + 1, x)] = RAMPS["leather"][1]
        return px
    parts.append((PixelPart("sheath", sheath_fn), 0))
    # ombreira de tras (alarga os ombros)
    bpaul = Part("steel", back=True, name="bpaul")
    bpaul.poly(ellipse_pts(bsh[0] - 0.4, bsh[1] - 0.5, 2.3, 1.8, cut=0.9))
    parts.append((bpaul, 3.6))
    # tronco: peito largo, cintura estreita (triangulo invertido), saiote curto; placa do peito = plano de luz unico
    torso = Part("steel", big=True, spec=1, name="torso")
    torso.poly([(bsh[0] - 1.2, shy - 0.1), (fsh[0] + 1.3, shy - 0.2), (fsh[0] + 1.6, shy + 2.6), (hipx + 2.1 + p["lean"] * 0.3, hipy - 1.2),
                (hipx + 2.6, hipy + 2.2), (hipx - 2.6, hipy + 2.2), (hipx - 2.2, hipy - 1.2), (bsh[0] - 1.3, shy + 2.8)])
    torso.paint([(shx - 0.2, shy + 0.3), (fsh[0] + 1.6, shy + 0.2), (fsh[0] + 1.8, shy + 2.6),
                 (hipx + 2.0 + p["lean"] * 0.3, hipy - 2.0), (shx - 0.4, hipy - 3.2)], 3)
    parts.append((torso, 6.5))

    # cinto e alca de couro (na grade): alca em '/' do ombro da frente ao quadril de tras + cinto com fivela
    def strap_fn(ctx):
        occ = ctx["occ"]["torso"]
        px = {}
        by = rnd(hipy - 0.6)
        xs = [x for x in range(CELL) if occ[by, x]]
        if xs:
            for x in range(xs[0], xs[-1] + 1):
                px[(by, x)] = RAMPS["leather"][2]
            bx = xs[-1] - 1
            px[(by, bx)] = RAMPS["gold"][3]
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
            mx, my = pts[len(pts) // 2 - 1]
            px[(my, mx)] = RAMPS["gold"][3]
            px[(my, mx + 1)] = RAMPS["gold"][4]
        return px
    parts.append((PixelPart("strap", strap_fn), 0))
    # perna da frente
    ff = (p["ffoot"][0] + dx, p["ffoot"][1])
    fhip = (hipx + 1.2, hipy + 0.4)
    fkn = ik(fhip, (ff[0], ff[1] - 1.2), 5.0, 4.6, -1)
    fleg = Part("steel", sep=True, name="fleg")
    fleg.poly(capsule_pts(fhip, fkn, 1.7, 1.5))
    parts.append((fleg, 3.0))
    fgr = Part("steel", sep=True, spec=1, name="fgr")
    fgr.poly(capsule_pts(fkn, (ff[0], ff[1] - 1.2), 1.45, 1.3))
    fgr.poly([(ff[0] - 1.6, ff[1] - 2.2), (ff[0] + 1.9, ff[1] - 1.6), (ff[0] + 3.2, ff[1] + 0.4), (ff[0] - 1.7, ff[1] + 0.4)])
    fgr.poly(ellipse_pts(fkn[0] + 0.5, fkn[1] - 0.2, 1.3, 1.1))     # joelheira
    parts.append((fgr, 2.6))
    ank = (ff[0], ff[1] - 1.2)
    parts.append(deco("knee", "fgr", [(fkn[0] + 0.4, fkn[1] - 0.2, RAMPS["gold"][3]), (fkn[0] - 0.6, fkn[1] - 0.2, RAMPS["gold"][2])]))
    parts.append(band("greave", "fgr", fkn, ank, 0.78, 1.5, [RAMPS["steel"][1], RAMPS["visor"][1], RAMPS["visor"][2]]))
    # saiote: duas placas com rebite
    parts.append(deco("tasset", "torso", [(hipx - 0.4, hipy + 1.0, RAMPS["steel"][1]), (hipx - 0.4, hipy + 2.0, RAMPS["steel"][1]),
                                          (hipx + 1.6, hipy + 1.0, RAMPS["steel"][4])]))
    # elmo de topo reto (great helm), cantos chanfrados
    helm = Part("steel", big=True, sep=True, spec=2, name="helm")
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
        ctx["eye"] = (vy, x1)
        return px
    parts.append((PixelPart("visor", visor_fn), 0))
    # braco da frente com ombreira
    fh = (p["fhand"][0] + p["lean"] * 0.4 + dx, p["fhand"][1] + p["bob"] * 0.8)
    felb = ik(fsh, fh, 3.8, 3.4, 1)
    farm = Part("steel", sep=True, name="farm")
    farm.poly(capsule_pts(fsh, felb, 1.4, 1.2)); farm.poly(capsule_pts(felb, fh, 1.2, 1.3))
    parts.append((farm, 2.6))
    paul = Part("steel", big=True, sep=True, spec=1, name="paul")
    paul.poly(ellipse_pts(fsh[0] + 0.2, fsh[1] - 0.5, 2.7, 2.0, cut=1.0))
    parts.append((paul, 5.0))
    # friso dourado da ombreira e joia violeta
    parts.append(deco("paultrim", "paul", [(fsh[0] + k, fsh[1] + 0.9, RAMPS["gold"][3 if k > 0 else 2]) for k in (-2, -1, 0, 1, 2)]
                      + [(fsh[0] + 0.2, fsh[1] - 0.6, RAMPS["visor"][3])]))
    parts.append(band("cuff", "farm", felb, fh, 0.45, 1.3, [RAMPS["gold"][2], RAMPS["gold"][3]]))
    # luva e espada grande (na grade, por cima da mao: guarda em cruz sempre visivel)
    glove = Part("steel", name="glove", maxlv=3)
    glove.poly(ellipse_pts(fh[0], fh[1], 1.45, 1.35))
    sword = (PixelPart("sword", lambda ctx: sword_px(fh, p["sword"], p["blen"], ctx)), 0)
    d = snap_dir(p["sword"])
    if d[0] < 0 and d[1] <= 0:
        # lamina erguida para tras (preparacao, dano): passa ATRAS do elmo e da pluma, nao corta o visor
        parts.insert(0, sword)
        parts.append((glove, 2.6))
    else:
        parts.append((glove, 2.6))
        parts.append(sword)
    if p["guard"]:
        shield = Part("visor", flat=1, name="shield")
        shield.poly(ellipse_pts(fh[0] + 3.4, fh[1] + 1.0, 1.4, 6.0))
        shield.paint(ellipse_pts(fh[0] + 3.4, fh[1] + 1.0, 0.7, 5.2), 2)
        shield.paint(ellipse_pts(fh[0] + 3.8, fh[1] - 1.0, 0.45, 2.6), 3)
        parts.append((shield, 1.5))
    ctx_hip = rnd(hipy)
    return parts, ctx_hip


ARMOR = {tuple(c) for k in ("steel", "mail") for c in RAMPS[k]}
DARK_STEEL = {tuple(RAMPS["steel"][i]) for i in (0, 1, 2)}
DARK_CAPE = {tuple(RAMPS["cape"][i]) for i in (0, 1, 2)}

# niveis "especiais" pintados como detalhe: 9 forro da equipe, 12 base violeta da pluma
SPECIAL = {9: ("team", 2), 12: ("cape", 3)}


def render(p, team, hero="elyel"):
    parts, hip_y = HERO.parts(p, team)
    ramps = dict(RAMPS); ramps["team"] = TEAM[team]
    # pluma: lado da sombra em violeta escuro (identidade), base e luz na cor da equipe
    ramps["plume"] = [RAMPS["cape"][3], RAMPS["cape"][3], TEAM[team][2], TEAM[team][3], TEAM[team][3]]
    if hasattr(HERO, "extra_ramps"):
        ramps.update(HERO.extra_ramps(team))
    img = np.zeros((CELL, CELL, 4), dtype=np.uint8)
    lit = np.zeros((CELL, CELL), dtype=bool)      # px de armadura/capa em luz (para o contorno seletivo)
    ctx = {"occ": {}}
    for part, width in parts:
        if part.kind == "px":
            for (y, x), c in part.fn(ctx).items():
                if 0 <= x < CELL and 0 <= y < CELL:
                    img[y, x] = c
                    lit[y, x] = False
            continue
        lv = reduce_part(part, width * SS)
        occ = lv >= 0
        ctx["occ"][part.name] = occ
        if part.sep:
            # 1 px de sombra so embaixo e atras da peca da frente, sobre armadura ja desenhada
            pad = np.pad(occ, 1)
            below = pad[:-2, 1:-1]
            behind = pad[1:-1, 2:]
            sep = (below | behind) & ~occ & (img[:, :, 3] > 0)
            for y, x in zip(*np.nonzero(sep)):
                if tuple(img[y, x]) in ARMOR:
                    img[y, x] = RAMPS["steel"][0]
                    lit[y, x] = False
        ys, xs = np.nonzero(occ)
        for y, x in zip(ys, xs):
            v = int(lv[y, x])
            if v in SPECIAL:
                rp, lvl = SPECIAL[v]
                img[y, x] = ramps[rp][lvl]
                lit[y, x] = False
            else:
                ramp = ramps[part.material]
                img[y, x] = ramp[min(v, len(ramp) - 1)]
                lit[y, x] = v >= 3 and part.material in ("steel", "mail", "cape")
    solid = img[:, :, 3] > 0
    # luz de recorte violeta: borda de tras (e de cima) escura, do quadril para cima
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
            c = tuple(img[y, x])
            if c in DARK_STEEL:
                rim.append((y, x, hero_style("RIM_STEEL", RIM_STEEL)))
            elif c in DARK_CAPE:
                rim.append((y, x, hero_style("RIM_CAPE", RIM_CAPE)))
    for y, x, c in rim:
        img[y, x] = c
    # contorno externo seletivo (4 vizinhos)
    pad = np.pad(solid, 1)
    ring = (pad[:-2, 1:-1] | pad[2:, 1:-1] | pad[1:-1, :-2] | pad[1:-1, 2:]) & ~solid
    blade = {(y, x) for (y, x) in ctx.get("blade_px", ()) if 0 <= y < CELL and 0 <= x < CELL and tuple(img[y, x]) in (B_CORE, B_EDGE, B_TIP, B_BACK)}
    for y, x in zip(*np.nonzero(ring)):
        nbs = [(y + dy, x + dx, dy, dx) for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
               if 0 <= y + dy < CELL and 0 <= x + dx < CELL and solid[y + dy, x + dx]]
        col = OUTLINE
        if any((yy, xx) in blade for yy, xx, _, _ in nbs):
            col = hero_style("BLADE_OUT", BLADE_OUT)
        elif any(lit[yy, xx] and (dy, dx) in ((1, 0), (0, -1)) for yy, xx, dy, dx in nbs):
            col = RAMPS["steel"][1]
        img[y, x] = col
    if p.get("arc") and "hand" in ctx:
        slash_arc(img, ctx, *p["arc"])
    eye = ctx.get("eye")
    if eye is not None and not p["hurt"]:
        ey, ex = eye
        if ex + 1 < CELL and ring[ey, ex + 1]:
            img[ey, ex + 1] = hero_style("EYE_LEAK", EYE_LEAK)
    cleanup(img)
    return Image.fromarray(img, "RGBA")


SLASH_WHITE = (246, 240, 255)
SLASH_LIGHT = (198, 162, 255)
SLASH_MID = (141, 87, 218)


def slash_arc(img, ctx, a_from, a_to, strength):
    """Rastro do corte: crescente em volta da mao, no raio da ponta da lamina, do angulo de onde a espada veio
    ate onde ela esta. Grosso e branco perto da lamina (golpe acontecendo), fino e violeta na cauda."""
    hx, hy = ctx["hand"][0] + 0.5, ctx["hand"][1] + 0.5
    R = ctx["blade_len"] + 1.2
    span = a_to - a_from
    blade = ctx.get("blade_px", set())
    for y in range(CELL):
        for x in range(CELL):
            if (y, x) in blade:
                continue
            vx, vy = x + 0.5 - hx, y + 0.5 - hy
            r = math.hypot(vx, vy)
            if r < 3.0:
                continue
            ang = math.degrees(math.atan2(vy, vx))
            # progresso ao longo da varredura (0 = inicio/cauda, 1 = posicao atual da lamina)
            d = ang - a_from
            while d > 180: d -= 360
            while d < -180: d += 360
            if span < 0:
                d = -d
            t = d / abs(span)
            if t < 0 or t > 1.0:
                # varreduras maiores que 180 graus: tenta a outra volta
                d2 = d + 360 if d < 0 else d - 360
                t = d2 / abs(span)
                if t < 0 or t > 1.0:
                    continue
            thick = (1.6 + 6.0 * t ** 1.1) * (0.5 + 0.5 * strength)
            outer = R + 0.5
            depth = outer - r
            if depth < 0 or depth > thick:
                continue
            fade = min(1.0, t * 2.2) * strength
            sw_, sl_, sm_ = hero_style("SLASH_WHITE", SLASH_WHITE), hero_style("SLASH_LIGHT", SLASH_LIGHT), hero_style("SLASH_MID", SLASH_MID)
            if depth < 1.4 and t > 0.25:
                col, a = sw_, 255 * min(1.0, fade + 0.25)
            elif depth < 3.0:
                col, a = sl_, 240 * fade
            else:
                col, a = sm_, 175 * fade
            if a < 60:
                continue
            old = img[y, x]
            if old[3] > 0:
                k = a / 255.0
                img[y, x] = (int(old[0] * (1 - k) + col[0] * k), int(old[1] * (1 - k) + col[1] * k),
                             int(old[2] * (1 - k) + col[2] * k), 255)
            else:
                img[y, x] = (col[0], col[1], col[2], int(a))


def cleanup(img):
    """Pixel de contorno sem nenhum vizinho de cor some (pontas soltas)."""
    a = img[:, :, 3] > 0
    h, w = a.shape
    outs = {tuple(OUTLINE), tuple(BLADE_OUT), tuple(RAMPS["steel"][1])}
    for y in range(h):
        for x in range(w):
            if a[y, x] and tuple(img[y, x]) in (tuple(OUTLINE),):
                nb = [img[y + dy, x + dx] for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1))
                      if 0 <= y + dy < h and 0 <= x + dx < w]
                if sum(1 for n in nb if n[3] > 0 and tuple(n) not in outs) == 0:
                    img[y, x] = (0, 0, 0, 0)


def recenter(img):
    """Poe a figura com a base na linha 31 e centrada em x=16 (quadro girado nao 'pula' na celula)."""
    a = np.array(img)[:, :, 3] > 0
    ys, xs = np.nonzero(a)
    if not len(ys):
        return img
    dx = 16 - (xs.min() + xs.max() + 1) // 2
    dy = 31 - ys.max()
    out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    out.paste(img, (dx, dy), img)
    return out


def rot90(img, k):
    for _ in range(k % 4):
        img = img.transpose(Image.Transpose.ROTATE_270)
    return img


def frame(name, P, team):
    if hasattr(HERO, "frame_override"):
        img = HERO.frame_override(name, P, team)
        if img is not None:
            return img
    if name.startswith("roll"):
        # bola compacta: joelhos no peito, cabeca baixa, lamina deitada para tras e curta (nao espeta a roda)
        base = render(pose(bob=4, crouch=6, lean=1.6, ffoot=(21.0, 28.6), bfoot=(17.0, 29.4), fhand=(20.4, 24.6),
                           bhand=(17.0, 25.0), sword=180.0, blen=7.0, head=(1, 3), cape=0.6, glow=0.6), team)
        return recenter(rot90(base, int(name[-1])))
    if name == "dead2":
        base = render(pose(ffoot=S(22, 39), bfoot=S(16, 39), fhand=S(23, 30), bhand=S(14, 30), sword=90.0, blen=6.0,
                           glow=0.0, hurt=True), team)
        return recenter(base.transpose(Image.Transpose.ROTATE_90))
    return render(P[name], team)


# ------------------------------------------------------------------ pranchas de conferencia
def cell_of(sheet, n, row=0):
    f = FRAMES.index(n)
    return sheet.crop((f * CELL, row * CELL, f * CELL + CELL, row * CELL + CELL))


def test_sheet(sheet, names):
    """1x e 2x sobre 4 fundos (ceu, grama, lampiao, noite) + silhueta 1 bit."""
    bgs = [C("#2A1F45"), C("#5DAA48"), C("#C9D8C0"), C("#121018")]
    cw = CELL * 3 + 8
    out = Image.new("RGBA", (len(names) * cw, len(bgs) * (CELL * 2 + 4) + CELL * 2 + 4), (60, 60, 60, 255))
    for j, bg in enumerate(bgs):
        for i, n in enumerate(names):
            spr = cell_of(sheet, n)
            tile = Image.new("RGBA", (cw - 4, CELL * 2), bg)
            tile.alpha_composite(spr, (0, CELL // 2))
            tile.alpha_composite(spr.resize((CELL * 2, CELL * 2), Image.NEAREST), (CELL + 2, 0))
            out.alpha_composite(tile, (i * cw, j * (CELL * 2 + 4)))
    y0 = len(bgs) * (CELL * 2 + 4)
    for i, n in enumerate(names):
        spr = np.array(cell_of(sheet, n))
        sil = np.where(spr[:, :, 3:4] > 0, np.array([0, 0, 0, 255], np.uint8), np.array([235, 235, 235, 255], np.uint8))
        out.alpha_composite(Image.fromarray(sil.astype(np.uint8), "RGBA").resize((CELL * 2, CELL * 2), Image.NEAREST), (i * cw, y0))
    return out


def all_frames_sheet(sheet, sc=4):
    """Os 48 quadros da equipe 0 em 4x, 8 por linha, com o nome e a moldura da celula."""
    cols = 8
    rows = (len(FRAMES) + cols - 1) // cols
    cw, chh = CELL * sc + 6, CELL * sc + 16
    out = Image.new("RGBA", (cols * cw, rows * chh), (34, 28, 52, 255))
    d = ImageDraw.Draw(out)
    for i, n in enumerate(FRAMES):
        x, y = (i % cols) * cw, (i // cols) * chh
        bg = Image.new("RGBA", (CELL * sc, CELL * sc), (52, 44, 80, 255))
        bg.alpha_composite(cell_of(sheet, n).resize((CELL * sc, CELL * sc), Image.NEAREST))
        out.alpha_composite(bg, (x + 3, y + 13))
        d.text((x + 4, y + 1), "%d %s" % (i, n), fill=(230, 220, 255, 255))
    return out


def ingame_sim(sheet):
    """Simulacao do jogo: mundo 320x240 (camadas do Vale / Santuario + chao de tiles) ampliado 2x.
    Em cada cena: original (esq.) e nova (dir.) em idle0, run1, atkA_strike e heavy_strike."""
    old = Image.open(ROOT / "assets" / "sprites" / "heroes32.png").convert("RGBA")
    tiles = Image.open(ROOT / "assets" / "tilesets" / "tiles.png").convert("RGBA")
    tile = tiles.crop((0, 0, 16, 16))
    picks = ["idle0", "run1", "atkA_strike", "heavy_strike"]
    scenes = []
    for biome in ("valley", "sanctuary"):
        w = Image.new("RGBA", (320, 240), (0, 0, 0, 255))
        for k in range(4):
            f = ROOT / "assets" / "backgrounds" / ("%s_%d.png" % (biome, k))
            if f.exists():
                w.alpha_composite(Image.open(f).convert("RGBA"))
        gy = 200
        dirt = tile.crop((0, 8, 16, 16))
        for x in range(0, 320, 16):
            w.alpha_composite(tile, (x, gy))
            for y in range(gy + 16, 240, 8):
                w.alpha_composite(dirt, (x, y))
        for i, n in enumerate(picks):
            f = FRAMES.index(n)
            w.alpha_composite(old.crop((f * 32, OLD_ROW * 32, f * 32 + 32, OLD_ROW * 32 + 32)), (14 + i * 36, gy - 32))
            w.alpha_composite(cell_of(sheet, n), (170 + i * 36, gy - 32))
        scenes.append(w.resize((640, 480), Image.NEAREST))
    out = Image.new("RGBA", (1280, 480))
    out.alpha_composite(scenes[0], (0, 0))
    out.alpha_composite(scenes[1], (640, 0))
    return out


OLD_ROW = 0   # linha do heroi na folha antiga heroes32.png (equipe 0 = classe)


def main():
    global HERO, OLD_ROW
    hero = sys.argv[1] if len(sys.argv) > 1 else "elyel"
    only = sys.argv[2:] if len(sys.argv) > 2 else None
    HERO = load_hero(hero)
    OLD_ROW = HERO_CLS[hero]
    P = poses()
    if hasattr(HERO, "tweak_poses"):
        HERO.tweak_poses(P)
    OUT.mkdir(parents=True, exist_ok=True)
    SHEET_DIR.mkdir(parents=True, exist_ok=True)
    names = only or FRAMES
    sheet = Image.new("RGBA", (CELL * len(FRAMES), CELL * 4), (0, 0, 0, 0))
    for team in range(4 if not only else 1):
        for name in names:
            sheet.paste(frame(name, P, team), (FRAMES.index(name) * CELL, team * CELL))
    if not only:
        sheet.save(SHEET_DIR / ("%s.png" % hero))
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
        b = old.crop((f * 32, OLD_ROW * 32, f * 32 + 32, OLD_ROW * 32 + 32)).resize((CELL * sc, CELL * sc), Image.NEAREST)
        rev.alpha_composite(a, (i * CELL * sc, 0))
        rev.alpha_composite(b, (i * CELL * sc, CELL * sc))
    rev.save(OUT / ("%s_review.png" % hero))
    tn = [n for n in ("idle0", "run1", "atkA_strike", "heavy_wind") if n in names]
    if tn:
        test_sheet(sheet, tn).save(OUT / ("%s_teste_fundos.png" % hero))
    if not only:
        all_frames_sheet(sheet).save(OUT / ("%s_todos.png" % hero))
        ingame_sim(sheet).save(OUT / ("%s_ingame_sim.png" % hero))
    cols = []
    for n in names:
        a = np.array(cell_of(sheet, n)).reshape(-1, 4)
        cols.append(len({tuple(c) for c in a if c[3] > 0}))
    print("ok  cores/quadro: max %d  media %.1f" % (max(cols), sum(cols) / len(cols)))


if __name__ == "__main__":
    main()
