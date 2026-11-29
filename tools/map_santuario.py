#!/usr/bin/env python3
"""Santuario dos Titas: mapa grande de tres rotas em camadas (estilo MOBA), com selva entre elas.

  Rota Alta   (linha 16): Aqueduto Celeste, com o Colosso de Basalto no santuario acima do centro.
  Rota do Meio (linha 35): vale com o rio no centro (ponte) e grades que levam a selva de baixo.
  Rota Baixa  (linha 54): cripta submersa; a Serpe Abissal dorme no fosso sob a ponte do centro.
  Selva de cima: ilhas flutuantes (Salamandra Rubra, Javalis). Selva de baixo: cavernas
  (Brutamonte de Musgo, Besouros de Cristal). Portais em diagonal ligam as selvas dos dois lados,
  geiseres lancam de uma camada para a outra e alcapoes (com alavanca) derrubam quem passa.

O lado esquerdo (equipe 0) e desenhado aqui e espelhado para a direita (equipe 1).
Chamado por tools/make_maps.py.
"""

W, H = 199, 64
T, M, B = 16, 35, 54          # pisos das tres rotas
MID = W // 2                  # coluna central (99)


def mx(x):
    return W - 1 - x


class G:
    def __init__(self):
        self.t = [["."] * W for _ in range(H)]
        self.b = [["."] * W for _ in range(H)]   # parede de fundo: c caverna, b tijolo, w madeira
        self.wt = [["."] * W for _ in range(H)]  # agua: ~ superficie, w funda, | cachoeira

    def fill(self, x0, x1, y0, y1, ch, layer=None):
        L = self.t if layer is None else layer
        for y in range(max(0, y0), min(H, y1 + 1)):
            for x in range(max(0, x0), min(W, x1 + 1)):
                L[y][x] = ch

    def back(self, x0, x1, y0, y1, ch):
        self.fill(x0, x1, y0, y1, ch, self.b)

    def water(self, x0, x1, y0, y1, ch):
        self.fill(x0, x1, y0, y1, ch, self.wt)

    def mirror(self):
        for L in (self.t, self.b, self.wt):
            for y in range(H):
                for x in range(W // 2):
                    L[y][mx(x)] = L[y][x]

    def get(self, x, y):
        if 0 <= x < W and 0 <= y < H:
            return self.t[y][x]
        return "S"


def build():
    g = G()
    # ------------------------------------------------ massa de terra: do meio para baixo
    g.fill(0, W - 1, M, H - 1, "#")
    g.fill(0, W - 1, B + 1, H - 1, "R")          # rocha embaixo da cripta
    g.fill(0, W - 1, 47, 47, "R")                # teto da cripta em rocha
    # colinas suaves no meio (degraus de um tile)
    for (x0, x1, top) in [(25, 32, M - 1), (27, 30, M - 2), (84, 89, M - 1), (86, 88, M - 2)]:
        g.fill(x0, x1, top, M - 1, "#")

    # ------------------------------------------------ castelo esquerdo (x 0..18)
    g.fill(0, 18, 2, H - 1, "S")
    g.fill(2, 16, 3, B - 1, ".")                  # interior oco
    g.back(2, 16, 3, B - 1, "b")
    g.fill(2, 16, T, T, "S"); g.fill(3, 5, T, T, "=")          # piso de cima (escada a esquerda)
    g.fill(2, 16, M, M, "S"); g.fill(3, 5, M, M, "=")          # piso do meio
    for y in (M + 3, M + 6, M + 9, M + 12, M + 15, B - 2):        # escada interna meio -> baixo
        g.fill(3, 5, y, y, "=")
    for y in (M - 3, M - 6, M - 9, M - 12, M - 15, T + 2):        # escada interna meio -> cima
        g.fill(3, 5, y, y, "=")
    # muralha da frente com as tres portarias (aberturas de 3 tiles)
    g.fill(17, 18, 2, B - 1, "S")
    for fl in (T, M, B):
        g.fill(17, 18, fl - 3, fl - 1, ".")
        g.back(17, 18, fl - 3, fl - 1, "b")
    g.fill(0, 18, 0, 1, ".")

    # ------------------------------------------------ rota alta: aqueduto celeste (linhas 16-17)
    g.fill(19, MID, T, T + 1, "S")
    for x in range(22, MID, 9):                    # pilares em arco abaixo do aqueduto
        g.fill(x, x + 1, T + 2, T + 4, "S")
    g.fill(36, 39, T + 1, T + 1, "."); g.fill(36, 39, T, T, "=")   # grade sobre o geiser da ilha dos javalis
    g.fill(82, 86, T + 1, T + 1, "."); g.fill(82, 86, T, T, "=")   # grade sob o mirante (geiser do santuario)
    # santuario do Colosso, acima do centro da rota alta
    g.fill(88, MID, 9, 10, "S")
    g.fill(82, 85, 13, 13, "=")                    # degraus de subida
    g.fill(85, 87, 11, 11, "=")
    # alcapao da rota alta: cai na toca da Salamandra
    g.fill(62, 65, T + 1, T + 1, "."); g.fill(62, 65, T, T, "T")

    # ------------------------------------------------ selva de cima: ilhas flutuantes
    def island(x0, x1, top, depth):
        g.fill(x0, x1, top, top + depth - 1, "#")
        g.fill(x0 + 1, x1 - 1, top + depth, top + depth, "#")   # base arredondada
        g.fill(x0 + 3, x1 - 3, top + depth + 1, top + depth + 1, "R")
    island(23, 38, 24, 3)                          # ilha dos javalis
    island(55, 73, 27, 3)                          # toca da Salamandra Rubra
    island(80, 86, 22, 2)                          # mirante proximo ao santuario
    for (x0, x1, y) in [(44, 47, 32), (48, 51, 29), (40, 43, 29), (40, 43, 26),
                        (77, 80, 32), (74, 77, 29), (75, 78, 25)]:
        g.fill(x0, x1, y, y, "=")

    # ------------------------------------------------ rota do meio: rio no centro
    g.fill(92, MID, M, M + 3, ".")
    g.fill(92, MID, M + 4, M + 4, "R")
    g.fill(91, MID, M, M, "B")
    g.water(92, MID, M + 1, M + 1, "~"); g.water(92, MID, M + 2, M + 3, "w")
    # grades (plataformas) que levam a selva de baixo
    for (x0, x1) in [(34, 36), (80, 82)]:
        g.fill(x0, x1, M, M + 3, ".")
        g.fill(x0, x1, M, M, "=")
        g.back(x0, x1, M + 1, M + 3, "c")
    # alcapao do meio sobre o poco do Brutamonte (alavanca acima do chao)
    g.fill(56, 59, M, M + 3, ".")
    g.fill(56, 59, M, M, "T")
    g.back(56, 59, M + 1, M + 3, "c")

    # ------------------------------------------------ selva de baixo: cavernas (39..45, chao 46)
    g.fill(21, 88, 39, 45, ".")
    g.back(21, 88, 38, 46, "c")
    g.fill(21, 88, 38, 38, "#")
    for (x0, x1) in [(34, 36), (56, 59), (80, 82)]:       # pocos ligando ao meio
        g.fill(x0, x1, 38, 38, ".")
    for (x0, x1, y) in [(34, 36, 38), (34, 36, 41), (34, 36, 44), (80, 82, 38), (80, 82, 41), (80, 82, 44)]:
        g.fill(x0, x1, y, y, "=")
    # pilares de rocha dividindo os bolsoes
    for (x0, x1, y0) in [(45, 47, 39), (70, 72, 39)]:
        g.fill(x0, x1, y0, 42, "R")
    g.fill(46, 46, 43, 43, "R"); g.fill(71, 71, 43, 43, "R")
    g.fill(21, 22, 39, 45, "#")                     # parede junto ao castelo
    g.fill(87, 88, 39, 45, "#")
    g.fill(84, 86, 39, 40, "#")
    # geiser da selva de baixo: atravessa a grade do meio ate a toca da Salamandra
    g.fill(76, 78, 38, 38, ".")
    g.fill(76, 78, M, M + 3, ".")
    g.fill(76, 78, M, M, "=")
    g.back(76, 78, M + 1, M + 3, "c")

    # ------------------------------------------------ rota baixa: cripta (48..53, chao 54)
    g.fill(19, MID, 48, B - 1, ".")
    g.back(19, MID, 47, B, "b")
    for x in range(26, MID, 12):                    # colunas da cripta (meia altura, so decoracao de teto)
        g.fill(x, x + 1, 48, 48, "S")
    # pocos da selva de baixo para a cripta
    for (x0, x1) in [(40, 42), (64, 66)]:
        g.fill(x0, x1, 46, 47, ".")
        g.fill(x0, x1, 46, 46, "=")
        g.fill(x0, x1, 48, 48, "=")
        g.fill(x0, x1, 51, 51, "=")
        g.back(x0, x1, 46, 47, "c")
    # fosso da Serpe Abissal sob a ponte central
    g.fill(86, MID, B, 59, ".")
    g.fill(86, MID, 60, H - 1, "R")
    g.fill(85, MID, B, B, "B")
    g.back(86, MID, B, 59, "c")
    g.water(88, MID, 58, 58, "~"); g.water(88, MID, 59, 59, "w")

    # cachoeiras decorativas
    g.water(44, 44, T + 2, M - 1, "|")
    g.water(53, 53, 30, M - 1, "|")

    g.mirror()
    return g


def objects():
    """Objetos do lado esquerdo e os centrais; o espelho e feito em make()."""
    castle = {
        "x1": 0, "x2": 18, "core": [9, M], "spawn": [11, M], "barracks": [13, M],
        "gates": [[18, T], [18, M], [18, B]],
        "towers": [[17, 2], [22, T], [22, M], [22, B], [47, T], [42, M], [47, B]],
        "facing": 1,
    }
    flags_left = [[56, T], [50, M], [56, B]]
    spots = [
        {"at": [20, M], "team": 0, "castle": True},
        {"at": [14, T], "team": 0},
        {"at": [14, B], "team": 0},
        {"at": [52, T], "flag": "t"}, {"at": [59, T], "flag": "t"},
        {"at": [46, M], "flag": "m"}, {"at": [54, M], "flag": "m"},
        {"at": [52, B], "flag": "b"}, {"at": [60, B], "flag": "b"},
        {"at": [95, M], "flag": "c"},
    ]
    portals = [
        {"a": [12, M], "b": [12, T]},              # castelo: meio <-> cima
        {"a": [7, M], "b": [7, B]},                # castelo: meio <-> baixo
        {"a": [25, 46], "b": [mx(25), 24]},        # selva de baixo (esq.) -> ilha dos javalis (dir.)
    ]
    pads = [
        {"at": [37, 24], "to": [39, T]},           # ilha dos javalis -> rota alta (pela grade)
        {"at": [77, 46], "to": [71, 27]},          # selva de baixo -> toca da Salamandra (pela grade do meio)
        {"at": [87, 60], "to": [80, B]},           # fosso da Serpe -> cripta
        {"at": [83, 22], "to": [92, 9]},           # mirante -> santuario do Colosso
    ]
    traps = [
        {"row": T, "x0": 62, "x1": 65, "lever": [67, T - 2]},
        {"row": M, "x0": 56, "x1": 59, "lever": [61, M - 2]},
    ]
    camps = [
        {"type": "boar", "at": [27, 24]}, {"type": "boar", "at": [32, 24]},
        {"type": "salamander", "at": [64, 27]},
        {"type": "beetle", "at": [30, 46]}, {"type": "beetle", "at": [39, 46]},
        {"type": "brute", "at": [62, 46]},
    ]
    lanes = [
        [[16, T], [56, T], [MID, T], [mx(56), T], [mx(16), T]],
        [[16, M], [50, M], [MID, M], [mx(50), M], [mx(16), M]],
        [[16, B], [56, B], [MID, B], [mx(56), B], [mx(16), B]],
    ]
    return castle, flags_left, spots, portals, pads, traps, camps, lanes


def decorate(g, rnd):
    """Decoracao procedural: vegetacao nas superficies, raizes e cipos nos tetos, luzes na cripta."""
    out = []
    t = g.t

    def solid(x, y):
        return g.get(x, y) in "#SRW"

    def free(x, y):
        return g.get(x, y) == "."

    for x in range(19, MID + 1):
        for y in range(1, H - 1):
            here = t[y][x]
            r = rnd(x, y)
            if here == "#" and free(x, y - 1) and free(x, y - 2):
                inside = g.b[y - 1][x] != "."
                if inside:
                    if r < 0.10: out.append({"type": "crystal", "at": [x, y]})
                    elif r < 0.22: out.append({"type": "mushroom", "at": [x, y]})
                    elif r < 0.30: out.append({"type": "rocks", "at": [x, y]})
                else:
                    if r < 0.05: out.append({"type": "tree", "at": [x, y]})
                    elif r < 0.20: out.append({"type": "fern", "at": [x, y]})
                    elif r < 0.30: out.append({"type": "flowers", "at": [x, y]})
                    elif r < 0.38: out.append({"type": "tallgrass", "at": [x, y]})
            if here == "R" and free(x, y - 1) and r < 0.12 and g.b[y - 1][x] != ".":
                out.append({"type": "rocks", "at": [x, y]})
            # tetos: raizes e cipos (pendurados no tile solido de cima)
            if solid(x, y) and free(x, y + 1) and free(x, y + 2) and here in "#R":
                if r > 0.86: out.append({"type": "roots", "at": [x, y + 1]})
                elif r > 0.72: out.append({"type": "vines", "at": [x, y + 1]})
            if here == "S" and free(x, y + 1) and r > 0.9 and 48 <= y + 1 <= 53:
                out.append({"type": "chains", "at": [x, y + 1]})
    # cripta: tochas regulares
    for x in range(24, MID, 8):
        out.append({"type": "torch", "at": [x, 52]})
    # castelo: estandartes e tochas
    for (x, y) in [(5, T), (9, M), (14, M), (5, B), (10, B), (9, T)]:
        out.append({"type": "banner", "at": [x, y]})
    for (x, y) in [(15, T), (16, M), (15, B), (2 + 1, M)]:
        out.append({"type": "torch", "at": [x, y]})
    # rota alta: lanternas no aqueduto e estatuas
    for x in range(24, MID - 6, 10):
        out.append({"type": "lantern", "at": [x, T]})
    out += [{"type": "statue", "at": [90, 9]}, {"type": "pillar", "at": [94, 9]}, {"type": "lantern", "at": [97, 9]},
            {"type": "statue", "at": [70, M - 2]}, {"type": "pillar", "at": [40, M]},
            {"type": "pillar", "at": [88, M]}, {"type": "lantern", "at": [90, M]},
            {"type": "bones", "at": [92, 60]}, {"type": "crystal", "at": [90, 60]}, {"type": "crystal", "at": [96, 60]},
            {"type": "shrine", "at": [52, 46]}, {"type": "tree", "at": [60, 27]}, {"type": "tree", "at": [26, 24]}]
    return out


def make(rnd):
    g = build()
    castle, flags_left, spots_l, portals_l, pads_l, traps_l, camps_l, lanes = objects()
    # bandeiras: esquerda, centro e direita; ordem por rota
    flags = [flags_left[0], [mx(flags_left[0][0]), T],
             flags_left[1], [MID, M], [mx(flags_left[1][0]), M],
             flags_left[2], [mx(flags_left[2][0]), B]]
    fidx = {"t": (0, 1), "m": (2, 4), "b": (5, 6), "c": (3, 3)}

    def mp(p):
        return [mx(p[0]), p[1]]

    c0 = dict(castle, team=0)
    c1 = {"team": 1, "x1": mx(castle["x2"]), "x2": mx(castle["x1"]), "core": mp(castle["core"]),
          "spawn": mp(castle["spawn"]), "barracks": mp(castle["barracks"]),
          "gates": [mp(p) for p in castle["gates"]], "towers": [mp(p) for p in castle["towers"]], "facing": -1}
    spots = []
    for s in spots_l:
        a = dict(s)
        if "flag" in s:
            li, ri = fidx[s["flag"]]
            a["flag"] = li
            spots.append(a)
            b = dict(s); b["at"] = mp(s["at"]); b["flag"] = ri
            if b["at"] != a["at"]:
                spots.append(b)
        else:
            spots.append(a)
            b = dict(s); b["at"] = mp(s["at"]); b["team"] = 1
            spots.append(b)
    portals = list(portals_l[:2]) + [{"a": mp(p["a"]), "b": mp(p["b"])} for p in portals_l[:2]]
    portals += [portals_l[2], {"a": mp(portals_l[2]["a"]), "b": mp(portals_l[2]["b"])}]
    pads = []
    for p in pads_l:
        pads.append(p)
        pads.append({"at": mp(p["at"]), "to": mp(p["to"])})
    traps = []
    for tr in traps_l:
        traps.append(tr)
        traps.append({"row": tr["row"], "x0": mx(tr["x1"]), "x1": mx(tr["x0"]), "lever": mp(tr["lever"])})
    camps = []
    for c in camps_l:
        camps.append(c)
        camps.append({"type": c["type"], "at": mp(c["at"])})
    camps.append({"type": "wyrm", "at": [MID, 60]})
    decor = []
    for d in decorate(g, rnd):
        decor.append(d)
        m = dict(d); m["at"] = mp(d["at"])
        if m["at"] != d["at"]:
            decor.append(m)
    data = {
        "id": "santuario", "nameKey": "map.santuario", "theme": "sanctuary", "tileset": "sanctuary",
        "modes": ["castle", "duel", "coop", "training"], "advancedRespawn": True, "unitCap": 18, "laneCap": 5, "structHpMult": 1.8,
        "castles": [c0, c1], "flags": flags, "boss": [MID, 9], "spots": spots,
        "lanes": lanes, "portals": portals, "pads": pads, "traps": traps, "camps": camps,
        "decor": decor,
        "rows": ["".join(r) for r in g.t],
        "back": ["".join(r) for r in g.b],
        "water": ["".join(r) for r in g.wt],
    }
    return data
