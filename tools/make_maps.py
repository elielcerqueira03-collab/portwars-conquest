#!/usr/bin/env python3
"""Gera os tres mapas oficiais do PortWars: Conquest em data/maps/*.json.

Os mapas sao descritos aqui de forma procedural (terreno, castelos, bandeiras,
pontos de construcao e decoracao) e gravados como JSON legivel/editavel.
Depois de gerar, rode tools/map_tool.py validate para conferir.

Legenda dos tiles: '.' vazio, '#' terra, 'S' pedra/castelo, '=' plataforma,
'B' ponte, 'R' rocha, 'W' madeira solida.
Coordenadas de objetos: [coluna, linha], com os pes no topo da linha indicada.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "data", "maps")


class Grid:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.g = [["."] * w for _ in range(h)]

    def fill(self, x0, x1, y0, y1, ch):
        for y in range(max(0, y0), min(self.h, y1 + 1)):
            for x in range(max(0, x0), min(self.w, x1 + 1)):
                self.g[y][x] = ch

    def ground(self, x0, x1, top, ch="#"):
        self.fill(x0, x1, top, self.h - 1, ch)
        self.fill(x0, x1, min(self.h - 1, top + 5), self.h - 1, "R")

    def clear(self, x0, x1, y0, y1):
        self.fill(x0, x1, y0, y1, ".")

    def plat(self, x0, x1, y, ch="="):
        self.fill(x0, x1, y, y, ch)

    def mirror(self):
        """Copia a metade esquerda espelhada para a direita (coluna x -> w-1-x)."""
        for y in range(self.h):
            for x in range(self.w // 2):
                self.g[y][self.w - 1 - x] = self.g[y][x]

    def rows(self):
        return ["".join(r) for r in self.g]


def castle_left(g, fr, x1=16):
    """Castelo voltado para a direita na ponta esquerda, piso na linha fr."""
    g.fill(0, x1, fr, g.h - 1, "S")
    g.fill(0, 1, fr - 12, fr - 1, "S")            # muralha de tras
    g.fill(x1 - 1, x1, fr - 11, fr - 4, "S")      # portaria (abertura de 3 tiles embaixo)
    g.plat(3, 9, fr - 5)                          # passarela interna
    return {
        "x1": 0, "x2": x1, "core": [5, fr], "spawn": [8, fr], "barracks": [11, fr],
        "gates": [[x1, fr]], "towers": [[x1 - 1, fr - 11], [7, fr - 5]], "facing": 1,
    }


def mirror_pos(p, w):
    return [w - 1 - p[0], p[1]]


def mirror_castle(c, w, team):
    m = {
        "team": team, "x1": w - 1 - c["x2"], "x2": w - 1 - c["x1"],
        "core": mirror_pos(c["core"], w), "spawn": mirror_pos(c["spawn"], w),
        "barracks": mirror_pos(c["barracks"], w),
        "gates": [mirror_pos(p, w) for p in c["gates"]],
        "towers": [mirror_pos(p, w) for p in c["towers"]],
        "facing": -c["facing"],
    }
    return m


def mirror_flag_index(i, flags, w):
    p = flags[i]
    mp = mirror_pos(p, w)
    for j, q in enumerate(flags):
        if q == mp:
            return j
    return i


def finish_symmetric(name, g, castle0, flags, spots_left, decor_left, extra):
    """Espelha objetos da metade esquerda (equipe 0) para a direita (equipe 1)."""
    w = g.w
    castles = [dict(castle0, team=0), mirror_castle(castle0, w, 1)]
    spots = []
    for s in spots_left:
        spots.append(s)
        m = dict(s)
        m["at"] = mirror_pos(s["at"], w)
        if "flag" in s:
            m["flag"] = mirror_flag_index(s["flag"], flags, w)
        if "team" in s:
            m["team"] = 1 - s["team"] if s["team"] in (0, 1) else s["team"]
        if m["at"] != s["at"]:
            spots.append(m)
    decor = []
    for d in decor_left:
        decor.append(d)
        m = dict(d)
        m["at"] = mirror_pos(d["at"], w)
        if m["at"] != d["at"]:
            decor.append(m)
    data = {"id": name, "castles": castles, "flags": flags, "spots": spots, "decor": decor}
    data.update(extra)
    data["rows"] = g.rows()
    return data


def vale():
    W, H, F = 149, 26, 20
    g = Grid(W, H)
    g.ground(0, W - 1, F)
    c0 = castle_left(g, F)
    # colinas em degraus de um tile
    g.ground(26, 31, 19); g.ground(32, 35, 18); g.ground(36, 38, 19)
    g.plat(41, 45, 16); g.plat(47, 52, 13)
    # ravina central com ponte e caminho inferior
    g.clear(64, 74, F, 23)
    g.ground(64, 74, 24)
    g.plat(64, 74, F, "B")
    g.plat(64, 65, 22)
    g.plat(69, 71, 22)
    g.mirror()
    flags = [[46, F], [74, F], [102, F]]
    spots = [
        {"at": [18, F], "team": 0, "castle": True},
        {"at": [12, F], "team": 0},
        {"at": [41, F], "flag": 0}, {"at": [51, F], "flag": 0}, {"at": [49, 13], "flag": 0},
        {"at": [70, F], "flag": 1}, {"at": [68, 24], "flag": 1},
    ]
    decor = [
        {"type": "banner", "at": [3, F]}, {"type": "torch", "at": [13, F]}, {"type": "banner", "at": [9, F - 5]},
        {"type": "tree", "at": [22, F]}, {"type": "bush", "at": [25, F]}, {"type": "tree", "at": [33, 18]},
        {"type": "rock", "at": [38, 19]}, {"type": "pine", "at": [55, F]}, {"type": "bush", "at": [58, F]},
        {"type": "tree", "at": [61, F]}, {"type": "fence", "at": [44, F]}, {"type": "mushroom", "at": [67, 24]},
        {"type": "rock", "at": [72, 24]}, {"type": "sign", "at": [20, F]}, {"type": "grass", "at": [30, 19]},
        {"type": "grass", "at": [48, F]}, {"type": "crate", "at": [50, 13]},
    ]
    return finish_symmetric("vale", g, c0, flags, spots, decor, {
        "nameKey": "map.vale", "theme": "valley", "modes": ["castle", "duel", "coop", "training"],
        "advancedRespawn": True,
    })


def floresta():
    W, H, F = 169, 30, 18
    g = Grid(W, H)
    g.ground(0, W - 1, F)
    c0 = castle_left(g, F)
    # copas das arvores (plataformas elevadas)
    g.plat(24, 29, 14); g.plat(31, 35, 11); g.plat(52, 57, 13); g.plat(60, 64, 10)
    # tunel subterraneo com pocos de acesso
    g.clear(36, 84, 21, 24)
    g.clear(37, 38, F, 20)
    g.plat(37, 38, 22); g.plat(37, 38, 19)
    g.clear(66, 67, F, 20)
    g.plat(66, 67, 22); g.plat(66, 67, 19)
    # plataforma central elevada
    g.plat(72, 76, 15)
    g.plat(79, 84, 12)
    g.mirror()
    flags = [[44, F], [84, 12], [124, F]]
    spots = [
        {"at": [18, F], "team": 0, "castle": True},
        {"at": [12, F], "team": 0},
        {"at": [41, F], "flag": 0}, {"at": [48, F], "flag": 0}, {"at": [56, 25], "flag": 0},
        {"at": [81, 12], "flag": 1}, {"at": [74, 15], "flag": 1},
    ]
    decor = [
        {"type": "banner", "at": [3, F]}, {"type": "torch", "at": [13, F]}, {"type": "banner", "at": [9, F - 5]},
        {"type": "pine", "at": [20, F]}, {"type": "pine", "at": [27, F]}, {"type": "tree", "at": [33, F]},
        {"type": "bush", "at": [35, F]}, {"type": "pine", "at": [50, F]}, {"type": "tree", "at": [58, F]},
        {"type": "pine", "at": [63, F]}, {"type": "mushroom", "at": [42, 25]}, {"type": "mushroom", "at": [70, 25]},
        {"type": "rock", "at": [50, 25]}, {"type": "torch", "at": [60, 25]}, {"type": "bush", "at": [70, F]},
        {"type": "grass", "at": [45, F]}, {"type": "sign", "at": [22, F]}, {"type": "mushroom", "at": [78, F]},
    ]
    return finish_symmetric("floresta", g, c0, flags, spots, decor, {
        "nameKey": "map.floresta", "theme": "forest", "modes": ["castle", "duel", "coop", "training"],
        "advancedRespawn": True,
    })


def ruinas():
    W, H, F = 201, 34, 26
    g = Grid(W, H)
    g.ground(0, W - 1, F)
    c0 = castle_left(g, F)
    # planalto flutuante das ruinas (castelo da equipe 2), com passagem por baixo
    P = 14
    g.fill(54, 84, P, P + 3, "S")
    g.fill(58, 59, P - 8, P - 4, "S")     # portaria esquerda (abertura nas 3 linhas de baixo)
    g.fill(79, 80, P - 8, P - 4, "S")     # portaria direita
    g.plat(64, 74, P - 4)
    # escadas de plataformas ate o planalto
    g.plat(47, 50, 23); g.plat(43, 46, 20); g.plat(48, 51, 17)
    g.plat(88, 91, 23); g.plat(92, 95, 20); g.plat(87, 90, 17)
    # torre central com bandeira alta
    g.plat(97, 100, 22); g.plat(93, 96, 19); g.plat(97, 100, 16)
    g.mirror()
    c2 = {
        "team": 2, "x1": 58, "x2": 80, "core": [69, P], "spawn": [66, P], "barracks": [72, P],
        "gates": [[58, P], [80, P]], "towers": [[58, P - 8], [80, P - 8]], "facing": 1,
    }
    c3 = mirror_castle(c2, W, 3)
    c1 = mirror_castle(c0, W, 1)
    flags = [[36, F], [69, F], [100, F], [100, 16], [131, F], [164, F]]
    spots = [
        {"at": [18, F], "team": 0, "castle": True}, {"at": [12, F], "team": 0},
        {"at": [182, F], "team": 1, "castle": True}, {"at": [188, F], "team": 1},
        {"at": [56, P], "team": 2, "castle": True}, {"at": [82, P], "team": 2, "castle": True}, {"at": [64, P], "team": 2},
        {"at": [144, P], "team": 3, "castle": True}, {"at": [118, P], "team": 3, "castle": True}, {"at": [136, P], "team": 3},
        {"at": [32, F], "flag": 0}, {"at": [40, F], "flag": 0},
        {"at": [64, F], "flag": 1}, {"at": [74, F], "flag": 1},
        {"at": [94, F], "flag": 2}, {"at": [106, F], "flag": 2},
        {"at": [126, F], "flag": 4}, {"at": [136, F], "flag": 4},
        {"at": [160, F], "flag": 5}, {"at": [168, F], "flag": 5},
    ]
    decor_left = [
        {"type": "banner", "at": [3, F]}, {"type": "torch", "at": [13, F]},
        {"type": "column", "at": [24, F]}, {"type": "arch", "at": [30, F]}, {"type": "statue", "at": [44, F]},
        {"type": "column", "at": [52, F]}, {"type": "rock", "at": [60, F]}, {"type": "column", "at": [78, F]},
        {"type": "torch", "at": [66, P]}, {"type": "banner", "at": [70, P - 4]}, {"type": "column", "at": [86, F]},
        {"type": "grass", "at": [20, F]}, {"type": "bush", "at": [90, F]}, {"type": "statue", "at": [96, F]},
    ]
    decor = []
    for d in decor_left:
        decor.append(d)
        m = dict(d); m["at"] = mirror_pos(d["at"], W)
        if m["at"] != d["at"]:
            decor.append(m)
    return {
        "id": "ruinas", "nameKey": "map.ruinas", "theme": "ruins", "modes": ["ffa", "coop"],
        "advancedRespawn": True,
        "castles": [dict(c0, team=0), c1, c2, c3], "flags": flags, "spots": spots, "decor": decor,
        "rows": g.rows(),
    }


# arena do boss neutro (Colosso de Basalto), fora da rota principal das tropas
BOSS_ARENAS = {"vale": [74, 24], "floresta": [84, 25], "ruinas": [100, 22]}


def decorate_classic(data):
    """Mapas antigos no visual novo: tileset 'sanctuary' e vegetacao/detalhes procedurais nas superficies."""
    rows = data["rows"]
    h, w = len(rows), len(rows[0])

    def t(x, y):
        return rows[y][x] if 0 <= x < w and 0 <= y < h else "S"

    def rnd(x, y, s=0):
        v = (x * 374761393 + y * 668265263 + s * 2246822519) & 0xFFFFFFFF
        v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((v ^ (v >> 16)) & 0xFFFF) / 65535.0

    taken = set(tuple(d["at"]) for d in data.get("decor", []))
    for s in data.get("spots", []):
        taken.add(tuple(s["at"]))
    for f in data.get("flags", []):
        taken.add(tuple(f))
    extra = []
    for y in range(1, h):
        for x in range(w):
            here, up = t(x, y), t(x, y - 1)
            r = rnd(x, y, 7)
            if (x, y) in taken or (x - 1, y) in taken or (x + 1, y) in taken:
                continue
            if here in "#R" and up == "." and t(x, y - 2) == ".":
                kind = None
                if here == "#":
                    if r < 0.16: kind = "fern"
                    elif r < 0.30: kind = "tallgrass"
                    elif r < 0.38: kind = "flowers"
                    elif r < 0.41 and data["theme"] == "forest": kind = "mushroom"
                else:
                    if r < 0.12: kind = "rocks"
                if kind:
                    extra.append({"type": kind, "at": [x, y]})
            if here in "#R" and t(x, y + 1) == "." and t(x, y + 2) == ".":
                if r > 0.9: extra.append({"type": "roots", "at": [x, y + 1]})
                elif r > 0.82: extra.append({"type": "vines", "at": [x, y + 1]})
    data["decor"] = data.get("decor", []) + extra
    data["tileset"] = "sanctuary"
    return data


def dump(data):
    path = os.path.join(OUT, data["id"] + ".json")
    if data["id"] in BOSS_ARENAS:
        data.setdefault("boss", BOSS_ARENAS[data["id"]])
    layers = [(k, data.pop(k)) for k in ("rows", "back", "water") if k in data]
    text = json.dumps(data, ensure_ascii=False, indent=2)
    # linhas do mapa uma por linha (facilita editar a mao)
    text = text[:-2]
    for k, rows in layers:
        text += ",\n  \"%s\": [\n" % k + ",\n".join('    "%s"' % r for r in rows) + "\n  ]"
    text += "\n}\n"
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    rows = layers[0][1]
    print("gravado", os.path.relpath(path, ROOT), "%dx%d" % (len(rows[0]), len(rows)))


def main():
    os.makedirs(OUT, exist_ok=True)
    for fn in (vale, floresta, ruinas):
        dump(decorate_classic(fn()))
    import map_santuario

    def rnd(x, y):
        v = (x * 374761393 + y * 668265263) & 0xFFFFFFFF
        v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((v ^ (v >> 16)) & 0xFFFF) / 65535.0
    dump(map_santuario.make(rnd))
    return 0


if __name__ == "__main__":
    sys.exit(main())
