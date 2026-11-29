# -*- coding: utf-8 -*-
"""Gera as fontes bitmap de interface (largura variavel) do PortWars: Conquest.

Uso: python tools/art/ui_font.py

Os glifos sao desenhados aqui, pixel a pixel, a partir de matrizes proprias
(nao ha dependencia de fontes do sistema).  Duas folhas sao produzidas:

  assets/fonts/ui_body.png  / .json   corpo (linha 12 px, capita 7 px)
  assets/fonts/ui_title.png / .json   titulo (linha 24 px, capita 14 px,
                                       contorno escuro embutido e peso forte)

O JSON associa cada codepoint a x, y, largura, altura e avanco na folha,
alem da altura da linha e da linha de base.
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = os.path.join(ROOT, "assets", "fonts")

# Matrizes 5x7 desenhadas a mao.  '#' = pixel de tinta, '.' = vazio.
M = {
    'A': ".###./#...#/#...#/#####/#...#/#...#/#...#",
    'B': "####./#...#/#...#/####./#...#/#...#/####.",
    'C': ".###./#...#/#..../#..../#..../#...#/.###.",
    'D': "####./#...#/#...#/#...#/#...#/#...#/####.",
    'E': "#####/#..../#..../####./#..../#..../#####",
    'F': "#####/#..../#..../####./#..../#..../#....",
    'G': ".###./#...#/#..../#.###/#...#/#...#/.###.",
    'H': "#...#/#...#/#...#/#####/#...#/#...#/#...#",
    'I': "#####/..#../..#../..#../..#../..#../#####",
    'J': "..###/...#./...#./...#./...#./#..#./.##..",
    'K': "#...#/#..#./#.#../##.../#.#../#..#./#...#",
    'L': "#..../#..../#..../#..../#..../#..../#####",
    'M': "#...#/##.##/#.#.#/#.#.#/#...#/#...#/#...#",
    'N': "#...#/##..#/##..#/#.#.#/#..##/#..##/#...#",
    'O': ".###./#...#/#...#/#...#/#...#/#...#/.###.",
    'P': "####./#...#/#...#/####./#..../#..../#....",
    'Q': ".###./#...#/#...#/#...#/#.#.#/#..#./.##.#",
    'R': "####./#...#/#...#/####./#.#../#..#./#...#",
    'S': ".####/#..../#..../.###./....#/....#/####.",
    'T': "#####/..#../..#../..#../..#../..#../..#..",
    'U': "#...#/#...#/#...#/#...#/#...#/#...#/.###.",
    'V': "#...#/#...#/#...#/#...#/#...#/.#.#./..#..",
    'W': "#...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#",
    'X': "#...#/#...#/.#.#./..#../.#.#./#...#/#...#",
    'Y': "#...#/#...#/.#.#./..#../..#../..#../..#..",
    'Z': "#####/....#/...#./..#../.#.../#..../#####",
    'a': "...../...../.###./....#/.####/#...#/.####",
    'b': "#..../#..../#.##./##..#/#...#/#...#/####.",
    'c': "...../...../.###./#..../#..../#..../.###.",
    'd': "....#/....#/.###./#...#/#...#/#...#/.####",
    'e': "...../...../.###./#...#/#####/#..../.###.",
    'f': "..##./.#..#/.#.../####./.#.../.#.../.#...",
    'g': "...../...../.####/#...#/.####/....#/.###.",
    'h': "#..../#..../#####/#...#/#...#/#...#/#...#",
    'i': "..#../...../..#../..#../..#../..#../..#..",
    'j': "....#/...../...##/....#/....#/#...#/.###.",
    'k': "#..../#..../#..#./#.#../##.../#.#../#..#.",
    'l': "##.../.#.../.#.../.#.../.#.../.#.../###..",
    'm': "...../...../##.##/#.#.#/#.#.#/#...#/#...#",
    'n': "...../...../####./#...#/#...#/#...#/#...#",
    'o': "...../...../.###./#...#/#...#/#...#/.###.",
    'p': "...../...../####./#...#/####./#..../#....",
    'q': "...../...../.####/#...#/.####/....#/....#",
    'r': "...../...../#.##./##.../#..../#..../#....",
    's': "...../...../.####/#..../.###./....#/####.",
    't': ".#.../.#.../#####/.#.../.#.../.#.../.###.",
    'u': "...../...../#...#/#...#/#...#/#..#./.##.#",
    'v': "...../...../#...#/#...#/#...#/.#.#./..#..",
    'w': "...../...../#...#/#...#/#.#.#/#.#.#/.#.#.",
    'x': "...../...../#...#/.#.#./..#../.#.#./#...#",
    'y': "...../...../#...#/#...#/.####/....#/.###.",
    'z': "...../...../#####/...#./..#../.#.../#####",
    '0': ".###./#...#/#..##/#.#.#/##..#/#...#/.###.",
    '1': "..#../.##../..#../..#../..#../..#../###..",
    '2': ".###./#...#/....#/...#./..#../.#.../#####",
    '3': "####./....#/....#/.###./....#/....#/####.",
    '4': "...#./..##./.#.#./#..#./#####/...#./...#.",
    '5': "#####/#..../#..../####./....#/....#/####.",
    '6': ".###./#..../#..../####./#...#/#...#/.###.",
    '7': "#####/....#/...#./..#../.#.../.#.../.#...",
    '8': ".###./#...#/#...#/.###./#...#/#...#/.###.",
    '9': ".###./#...#/#...#/.####/....#/...#./.##..",
    ' ': "...../...../...../...../...../...../.....",
    '!': "..#../..#../..#../..#../..#../...../..#..",
    '"': ".#.#./.#.#./...../...../...../...../.....",
    '#': ".#.#./.#.#./#####/.#.#./#####/.#.#./.#.#.",
    '$': "..#../.####/#.#../.###./..#.#/####./..#..",
    '%': "##..#/##..#/...#./..#../.#.../#..##/#..##",
    '&': ".##../#..#./#.#../.#.../#.#.#/#..#./.##.#",
    "'": "..#../..#../...../...../...../...../.....",
    '(': "...#./..#../.#.../.#.../.#.../..#../...#.",
    ')': ".#.../..#../...#./...#./...#./..#../.#...",
    '*': "...../.#.#./..#../#####/..#../.#.#./.....",
    '+': "...../..#../..#../#####/..#../..#../.....",
    ',': "...../...../...../...../...../..#../.#...",
    '-': "...../...../...../#####/...../...../.....",
    '.': "...../...../...../...../...../..#../..#..",
    '/': "....#/....#/...#./..#../.#.../#..../#....",
    ':': "...../..#../..#../...../..#../..#../.....",
    ';': "...../..#../..#../...../..#../..#../.#...",
    '<': "...#./..#../.#.../#..../.#.../..#../...#.",
    '=': "...../...../#####/...../#####/...../.....",
    '>': ".#.../..#../...#./....#/...#./..#../.#...",
    '?': ".###./#...#/....#/...#./..#../...../..#..",
    '@': ".###./#...#/#.###/#.#.#/#.###/#..../.###.",
    '[': ".###./.#.../.#.../.#.../.#.../.#.../.###.",
    '\\': "#..../#..../.#.../..#../...#./....#/....#",
    ']': ".###./...#./...#./...#./...#./...#./.###.",
    '^': "..#../.#.#./#...#/...../...../...../.....",
    '_': "...../...../...../...../...../...../#####",
    '`': ".#.../#..../...../...../...../...../.....",
    '{': "...#./..#../.#.../##.../.#.../..#../...#.",
    '|': "..#../..#../..#../..#../..#../..#../..#..",
    '}': ".#.../..#../...#./...##/...#./..#../.#...",
    '~': "...../...../.##.#/#..#./...../...../.....",
}

# Acentos desenhados sobre a matriz base (linhas extras acima/abaixo do glifo).
ACCENTS = {
    'acute':  ["...#.", "..#..", "....."],
    'grave':  [".#...", "..#..", "....."],
    'circ':   [".#...", "#.#.#", "....."],
    'tilde':  [".#.#.", "#.#.#", "....."],
    'diaer':  ["#...#", ".....", "....."],
    'ring':   [".###.", "#...#", "....."],
    'cedilla':[".....", ".....", "..#..", ".#..."],
    'macron': ["#####", ".....", "....."],
    'caron':  ["#.#.#", ".#.#.", "....."],
    'breve':  ["#...#", "##.##", "....."],
    'dot':    ["..#..", ".....", "....."],
}

# codepoint -> (base, acento).  Latin-1 completo (A0-FF) e some caracteres
# tipograficos usados nas traducoes (travessao, aspas curvas, reticencias).
LATIN = {
    0xC0: ('A', 'grave'), 0xC1: ('A', 'acute'), 0xC2: ('A', 'circ'), 0xC3: ('A', 'tilde'),
    0xC4: ('A', 'diaer'), 0xC5: ('A', 'ring'), 0xC6: ('AE', None), 0xC7: ('C', 'cedilla'),
    0xC8: ('E', 'grave'), 0xC9: ('E', 'acute'), 0xCA: ('E', 'circ'), 0xCB: ('E', 'diaer'),
    0xCC: ('I', 'grave'), 0xCD: ('I', 'acute'), 0xCE: ('I', 'circ'), 0xCF: ('I', 'diaer'),
    0xD0: ('D', None), 0xD1: ('N', 'tilde'), 0xD2: ('O', 'grave'), 0xD3: ('O', 'acute'),
    0xD4: ('O', 'circ'), 0xD5: ('O', 'tilde'), 0xD6: ('O', 'diaer'), 0xD7: ('x', None),
    0xD8: ('O', None), 0xD9: ('U', 'grave'), 0xDA: ('U', 'acute'), 0xDB: ('U', 'circ'),
    0xDC: ('U', 'diaer'), 0xDD: ('Y', 'acute'), 0xDE: ('P', None), 0xDF: ('B', None),
    0xE0: ('a', 'grave'), 0xE1: ('a', 'acute'), 0xE2: ('a', 'circ'), 0xE3: ('a', 'tilde'),
    0xE4: ('a', 'diaer'), 0xE5: ('a', 'ring'), 0xE6: ('ae', None), 0xE7: ('c', 'cedilla'),
    0xE8: ('e', 'grave'), 0xE9: ('e', 'acute'), 0xEA: ('e', 'circ'), 0xEB: ('e', 'diaer'),
    0xEC: ('i', 'grave'), 0xED: ('i', 'acute'), 0xEE: ('i', 'circ'), 0xEF: ('i', 'diaer'),
    0xF0: ('d', None), 0xF1: ('n', 'tilde'), 0xF2: ('o', 'grave'), 0xF3: ('o', 'acute'),
    0xF4: ('o', 'circ'), 0xF5: ('o', 'tilde'), 0xF6: ('o', 'diaer'), 0xF7: ('-', None),
    0xF8: ('o', None), 0xF9: ('u', 'grave'), 0xFA: ('u', 'acute'), 0xFB: ('u', 'circ'),
    0xFC: ('u', 'diaer'), 0xFD: ('y', 'acute'), 0xFE: ('p', None), 0xFF: ('y', 'diaer'),
    0xA1: ('!', None), 0xA2: ('c', None), 0xA3: ('L', None), 0xA4: ('o', None),
    0xA5: ('Y', None), 0xA6: ('|', None), 0xA7: ('S', None), 0xA8: ('"', None),
    0xA9: ('c', 'circ'), 0xAA: ('a', 'ring'), 0xAB: ('"', 'grave'), 0xAC: ('-', None),
    0xAD: ('-', None), 0xAE: ('r', 'ring'), 0xAF: ('-', 'acute'), 0xB0: ('o', 'ring'),
    0xB1: ('+', None), 0xB2: ('2', None), 0xB3: ('3', None), 0xB4: ("'", None),
    0xB5: ('u', None), 0xB6: ('p', None), 0xB7: ('.', None), 0xB8: (',', 'cedilla'),
    0xB9: ('1', None), 0xBA: ('o', None), 0xBB: ('"', 'acute'), 0xBC: ('1', None),
    0xBD: ('1', None), 0xBE: ('3', None), 0xBF: ('?', None), 0xA0: (' ', None),
}
EXTRA = {
    0x2013: ('-', None), 0x2014: ('-', 'macron'), 0x2018: ("'", None), 0x2019: ("'", None),
    0x201C: ('"', None), 0x201D: ('"', None), 0x201E: ('"', 'grave'),
    0x2022: ('.', 'ring'), 0x2026: ('.', 'macron'), 0x20AC: ('C', None),
    0x2122: ('T', None), 0x00B7: ('.', None),
}

LAST_FILL = set()   # pixels do traco (sem o contorno) do ultimo glifo desenhado

STARTS = []
STARTS += [c for c in range(0x20, 0x7F)]
STARTS += [c for c in range(0xA0, 0x100)]
STARTS += [c for c in sorted(EXTRA)]
STARTS = sorted(set(STARTS))


def glyph_matrix(cp):
    """Matriz 5x7 (com possiveis linhas de acento acima/abaixo)."""
    if chr(cp) in M:
        base, acc = chr(cp), None
    elif cp in LATIN:
        base, acc = LATIN[cp]
    elif cp in EXTRA:
        base, acc = EXTRA[cp]
    else:
        base, acc = '?', None
    if len(base) == 2:  # AE / ae ligados, desenhados lado a lado
        a, b = M[base[0]].split('/'), M[base[1]].split('/')
        rows = [aa + '#' + bb for aa, bb in zip(a, b)]
    else:
        rows = M.get(base, M['?']).split('/')
    first = 0   # linha da grade (0 = topo das maiusculas) onde comeca rows[0]
    if acc:
        marks = ACCENTS[acc]
        if acc == 'cedilla':
            rows = rows + ['.....'] + marks
        else:
            rows = marks + rows
            first = -len(marks)
    return rows, first


GLYPH_YOFF = {}   # cp -> deslocamento vertical do glifo recortado em relacao ao topo das maiusculas


def render_glyph(cp, scale, bold=False, outline=False):
    rows, first = glyph_matrix(cp)
    if scale == 1:
        pix = [(x, y) for y, row in enumerate(rows) for x, ch in enumerate(row) if ch == '#']
    else:
        pix = []
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch != '#':
                    continue
                for yy in range(y * 2, y * 2 + 2):
                    for xx in range(x * 2, x * 2 + 2):
                        pix.append((xx, yy))
        if bold:
            extra = set()
            for x, y in pix:
                if x > 0 and y > 0:
                    extra.add((x - 1, y - 1))
            pix = list(set(pix) | extra)
    if not pix:
        return [], 0, 0, 0, 0
    minx = min(p[0] for p in pix)
    maxx = max(p[0] for p in pix)
    miny = min(p[1] for p in pix)
    maxy = max(p[1] for p in pix)
    GLYPH_YOFF[cp] = first * scale + miny - (1 if outline else 0)
    pts = set((x - minx, y - miny) for x, y in pix)
    fill = set(pts)
    if outline:
        border = set()
        for x, y in pts:
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-1, 1), (1, 1)):
                q = (x + dx, y + dy)
                if q not in pts:
                    border.add(q)
        pts |= border
        minx = min(p[0] for p in pts)
        miny = min(p[1] for p in pts)
        pts = set((x - minx, y - miny) for x, y in pts)
        fill = set((x - minx, y - miny) for x, y in fill)
    w = max(p[0] for p in pts) + 1
    h = max(p[1] for p in pts) + 1
    LAST_FILL.clear()
    LAST_FILL.update(fill)
    return sorted(pts), w, h, minx, miny


def build(name, scale, cell_w, cell_h, line_h, baseline, bold, outline, cols, colors):
    from PIL import Image, ImageDraw

    entries = []
    for cp in STARTS:
        pts, w, h, _, _ = render_glyph(cp, scale, bold, outline)
        entries.append([cp, pts, w, h, set(LAST_FILL)])

    rows = (len(entries) + cols - 1) // cols
    img = Image.new("RGBA", (cols * cell_w, rows * cell_h), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    meta = []
    for i, (cp, pts, w, h, fill) in enumerate(entries):
        LAST_FILL.clear()
        LAST_FILL.update(fill)
        ox = (i % cols) * cell_w + 1
        oy = (i // cols) * cell_h
        for x, y in pts:
            if ox + x >= img.width or oy + y >= img.height:
                continue
            col = colors(x, y, w, h, cp)
            draw.point((ox + x, oy + y), fill=col)
        adv = max(1, w + (1 if scale == 1 else 2))
        if cp == 0x20:
            adv = 3 * scale
        meta.append({"cp": cp, "x": ox, "y": oy, "w": w, "h": h, "advance": adv, "yoff": GLYPH_YOFF.get(cp, 0)})

    png = os.path.join(A, name + ".png")
    js = os.path.join(A, name + ".json")
    img.save(png)
    with open(js, "w", encoding="utf-8") as f:
        json.dump({"file": "fonts/" + name + ".png", "cellW": cell_w, "cellH": cell_h,
                   "lineHeight": line_h, "baseline": baseline, "glyphs": meta}, f,
                  ensure_ascii=False, separators=(",", ":"))
    print("%s: %d glifos, folha %dx%d" % (name, len(meta), img.width, img.height))


def body_color(x, y, w, h, cp):
    if y >= h - 2 and cp not in (0x5F,):
        return (150, 140, 190, 255)
    if x == 0 and y < 3:
        return (255, 244, 230, 255)
    return (232, 226, 246, 255)


def title_color(x, y, w, h, cp):
    # contorno embutido: so os pixels do contorno real ficam escuros; o traco vai do frio ao quente
    edge = (x, y) not in LAST_FILL
    if edge:
        return (18, 10, 34, 255)
    t = max(0.0, min(1.0, (x / max(1, w - 1)) * 0.65 + (y / max(1, h - 1)) * 0.35))
    r = int(95 + 160 * t)
    g = int(216 - 60 * t)
    b = int(255 - 120 * t)
    if y < 4 and x < w * 0.7:
        r, g, b = min(255, r + 35), min(255, g + 20), min(255, b + 10)
    return (r, g, b, 255)


def main():
    # a interface agora usa a Exo 2 (tools/art/ui_font_ttf.py); a fonte de pixel 5x7 abaixo fica so como referencia
    import ui_font_ttf
    ui_font_ttf.main()
    return


def main_pixel():
    if not os.path.isdir(A):
        os.makedirs(A)
    build("ui_body", 1, 10, 12, 12, 9, False, False, 16, body_color)
    build("ui_title", 2, 24, 24, 24, 17, True, True, 12, title_color)
    print("fontes de interface geradas em assets/fonts/")


if __name__ == "__main__":
    main()
