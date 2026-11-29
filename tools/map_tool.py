#!/usr/bin/env python3
"""Ferramenta de mapas do PortWars: Conquest.

  python tools/map_tool.py validate [arquivo.json ...]   valida estrutura, limites e apoio dos objetos
  python tools/map_tool.py preview arquivo.json [saida.png] gera uma imagem do mapa (4 px por tile)

A validacao completa de rotas (cada castelo alcanca bandeiras e portoes inimigos) roda nos
testes automatizados em C++ (teste maps_loaded_and_navigable), que usam o mesmo grafo do jogo.
"""
import glob
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOLID = set("#SRW")
SUPPORT = SOLID | set("=BT")
MODES = {"castle", "duel", "ffa", "coop", "training"}


def load(path):
    with open(path, encoding="utf-8-sig") as f:
        return json.load(f)


def validate(path):
    errs, warns = [], []
    try:
        m = load(path)
    except Exception as e:
        return ["JSON invalido: %s" % e], []
    rows = m.get("rows", [])
    if len(rows) < 8:
        errs.append("poucas linhas")
        return errs, warns
    w = len(rows[0])
    for i, r in enumerate(rows):
        if len(r) != w:
            errs.append("linha %d com largura %d (esperado %d)" % (i, len(r), w))
        bad = set(r) - set(".#SRW=BT")
        if bad:
            errs.append("linha %d com caracteres invalidos: %s" % (i, "".join(sorted(bad))))
    h = len(rows)

    def tile(x, y):
        if x < 0 or x >= w or y < 0 or y >= h:
            return "S"
        return rows[y][x]

    def on_ground(p, what):
        x, y = int(p[0]), int(p[1])
        if not (0 <= x < w and 0 < y < h):
            errs.append("%s fora do mapa em %s" % (what, p))
            return
        if tile(x, y) not in SUPPORT:
            errs.append("%s sem chao em %s (tile '%s')" % (what, p, tile(x, y)))
        if tile(x, y - 1) in SOLID or tile(x, y - 2) in SOLID:
            errs.append("%s dentro de parede em %s" % (what, p))

    for md in m.get("modes", []):
        if md not in MODES:
            errs.append("modo desconhecido: %s" % md)
    castles = m.get("castles", [])
    if len(castles) < 2:
        errs.append("precisa de ao menos 2 castelos")
    teams = sorted(c.get("team", -1) for c in castles)
    if teams != list(range(len(castles))):
        errs.append("equipes dos castelos devem ser 0..%d (encontrado %s)" % (len(castles) - 1, teams))
    if "ffa" in m.get("modes", []) and len(castles) < 4:
        errs.append("modo ffa exige 4 castelos")
    for c in castles:
        t = c.get("team")
        for k in ("core", "spawn", "barracks"):
            if k in c:
                on_ground(c[k], "castelo %s/%s" % (t, k))
        if not c.get("gates"):
            errs.append("castelo %s sem portao" % t)
        for g in c.get("gates", []):
            on_ground(g, "castelo %s/portao" % t)
        if not (c.get("x1", 0) <= c["core"][0] <= c.get("x2", 0)):
            errs.append("nucleo do castelo %s fora dos limites x1..x2" % t)
    flags = m.get("flags", [])
    if not flags:
        warns.append("mapa sem bandeiras")
    if len(flags) > 8:
        errs.append("no maximo 8 bandeiras")
    for i, f in enumerate(flags):
        on_ground(f, "bandeira %d" % i)
    for i, s in enumerate(m.get("spots", [])):
        on_ground(s["at"], "ponto de construcao %d" % i)
        if s.get("flag", -1) >= len(flags):
            errs.append("ponto %d aponta para bandeira inexistente" % i)
        if s.get("flag", -1) < 0 and s.get("team", -1) < 0:
            errs.append("ponto %d sem dono (flag ou team)" % i)
    for d in m.get("decor", []):
        x, y = d["at"]
        if not (0 <= x < w and 0 <= y <= h):
            warns.append("decoracao fora do mapa: %s" % d)
    return errs, warns


def preview(path, out):
    from PIL import Image, ImageDraw
    m = load(path)
    rows = m["rows"]
    S = 4
    im = Image.new("RGB", (len(rows[0]) * S, len(rows) * S), (120, 170, 230))
    d = ImageDraw.Draw(im)
    col = {"#": (120, 85, 50), "S": (150, 150, 165), "R": (90, 86, 96), "W": (150, 98, 56), "=": (200, 160, 90), "B": (190, 150, 80)}
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c in col:
                d.rectangle([x * S, y * S, x * S + S - 1, y * S + (S - 1 if c not in "=B" else 1)], fill=col[c])
    tc = [(60, 112, 220), (212, 60, 60), (60, 170, 76), (228, 182, 44)]
    for c in m["castles"]:
        x, y = c["core"]
        d.rectangle([x * S - 4, y * S - 12, x * S + 4, y * S], fill=tc[c["team"]])
        for g in c["gates"]:
            d.rectangle([g[0] * S, g[1] * S - 12, g[0] * S + 3, g[1] * S], fill=(90, 60, 30))
    for f in m["flags"]:
        d.line([f[0] * S, f[1] * S, f[0] * S, f[1] * S - 12], fill=(255, 255, 255))
        d.rectangle([f[0] * S, f[1] * S - 12, f[0] * S + 6, f[1] * S - 8], fill=(255, 255, 255))
    for s in m["spots"]:
        d.rectangle([s["at"][0] * S - 1, s["at"][1] * S - 3, s["at"][0] * S + 1, s["at"][1] * S - 1], fill=(255, 230, 80))
    im.save(out)
    print("preview gravado em", out)


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("validate", "preview"):
        print(__doc__)
        return 1
    if sys.argv[1] == "preview":
        path = sys.argv[2]
        out = sys.argv[3] if len(sys.argv) > 3 else os.path.splitext(path)[0] + "_preview.png"
        preview(path, out)
        return 0
    files = sys.argv[2:] or sorted(glob.glob(os.path.join(ROOT, "data", "maps", "*.json")))
    total = 0
    for f in files:
        errs, warns = validate(f)
        total += len(errs)
        print("%s %s" % ("OK   " if not errs else "ERRO ", os.path.basename(f)))
        for e in errs:
            print("   erro:", e)
        for w in warns:
            print("   aviso:", w)
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
