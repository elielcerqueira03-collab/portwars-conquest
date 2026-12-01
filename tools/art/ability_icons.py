"""Icones das habilidades (poderes v2): 8 herois x 5 habilidades, 32x32, um desenho por poder.

Desenha em 4x (128 px) com formas, reduz para 32 px, fixa a transparencia (pixel art) e poe
contorno escuro. Grava assets/sprites/ability_icons.png (colunas = basico, Q, W, ultimate, F;
linhas = herois na ordem do jogo) e art_review/ability_icons_preview.png ampliado.

    python tools/art/ability_icons.py
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
N = 128          # tamanho de desenho
OUT = 32

# ---------------------------------------------------------------- base


def canvas():
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def P(*pts):
    return [(x * N / 32, y * N / 32) for x, y in pts]


def poly(d, pts, c):
    d.polygon(P(*pts), fill=c)


def line(d, a, b, c, w):
    d.line(P(a, b), fill=c, width=int(w * N / 32))


def circle(d, cx, cy, r, c):
    k = N / 32
    d.ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], fill=c)


def ring(d, cx, cy, r, c, w):
    k = N / 32
    d.ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], outline=c, width=int(w * k))


def arc(d, cx, cy, r, a0, a1, c, w):
    k = N / 32
    d.arc([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], a0, a1, fill=c, width=int(w * k))


def finish(im):
    """Reduz para 32 px, deixa a transparencia binaria e poe contorno escuro."""
    small = im.resize((OUT, OUT), Image.LANCZOS)
    px = small.load()
    for y in range(OUT):
        for x in range(OUT):
            r, g, b, a = px[x, y]
            if a < 100:
                px[x, y] = (0, 0, 0, 0)
            else:
                k = 255 / max(a, 1)
                px[x, y] = (min(255, int(r * k)), min(255, int(g * k)), min(255, int(b * k)), 255)
    out = small.copy()
    op = out.load()
    for y in range(OUT):
        for x in range(OUT):
            if px[x, y][3]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < OUT and 0 <= ny < OUT and px[nx, ny][3]:
                    op[x, y] = (12, 9, 20, 255)
                    break
    return out


# ---------------------------------------------------------------- armas e simbolos reutilizaveis


def sword(d, base, tip, blade, edge, guard, w=3.2):
    line(d, base, tip, blade, w)
    line(d, base, tip, edge, w * 0.35)
    bx, by = base
    tx, ty = tip
    ang = math.atan2(ty - by, tx - bx)
    px, py = -math.sin(ang), math.cos(ang)
    line(d, (bx + px * 4, by + py * 4), (bx - px * 4, by - py * 4), guard, 2.6)
    line(d, (bx, by), (bx - math.cos(ang) * 5, by - math.sin(ang) * 5), (90, 60, 40, 255), 2.4)


def crystal(d, cx, cy, s, c1, c2, c3):
    poly(d, [(cx, cy - s * 1.6), (cx + s * 0.8, cy), (cx, cy + s * 1.6), (cx - s * 0.8, cy)], c1)
    poly(d, [(cx, cy - s * 1.6), (cx + s * 0.8, cy), (cx, cy)], c2)
    poly(d, [(cx - s * 0.25, cy - s * 0.9), (cx + s * 0.1, cy - s * 1.2), (cx, cy - s * 0.4)], c3)


def speed_lines(d, c, y0=8, n=3, x0=3, x1=11):
    for i in range(n):
        line(d, (x0 + i * 1.5, y0 + i * 6), (x1 + i * 1.5, y0 + i * 6), c, 1.6)


# ---------------------------------------------------------------- icones por heroi
V = (190, 120, 255, 255); V2 = (110, 60, 200, 255); VL = (235, 215, 255, 255); BLK = (14, 8, 26, 255)
ICE = (110, 200, 245, 255); ICE2 = (60, 130, 210, 255); ICEL = (225, 248, 255, 255)
STL = (210, 215, 228, 255); STL2 = (130, 136, 152, 255); WH = (250, 250, 255, 255)
GOLD = (229, 188, 87, 255); GOLD2 = (170, 120, 40, 255); GOLDL = (255, 238, 170, 255)
RED = (210, 60, 50, 255); ORG = (232, 134, 44, 255); ORG2 = (180, 80, 26, 255); FIRE = (255, 200, 80, 255)
GRN = (87, 196, 142, 255); GRN2 = (30, 110, 70, 255); GRNL = (200, 255, 220, 255)
WOOD = (150, 100, 55, 255); WOOD2 = (100, 65, 35, 255); BRASS = (212, 166, 62, 255)
PINK = (240, 106, 166, 255); PINK2 = (194, 58, 120, 255); PINKL = (255, 215, 235, 255)
BLUE = (70, 130, 230, 255); ROCK = (140, 125, 108, 255); ROCK2 = (95, 84, 72, 255)


def elyel(i, d):
    if i == 0:   # golpe sombrio: espada violeta e rastro
        arc(d, 16, 17, 11, 200, 330, V2, 2.2)
        sword(d, (9, 24), (25, 7), V, VL, GOLD)
    elif i == 1:   # onda sombria: crescente correndo no chao
        poly(d, [(6, 27), (22, 27), (26, 22), (24, 10), (20, 6), (21, 13), (18, 22), (8, 24)], V2)
        poly(d, [(20, 7), (24, 11), (25, 20), (22, 26), (21, 20), (22, 12)], VL)
        line(d, (3, 28), (27, 28), V, 1.6)
    elif i == 2:   # passo das sombras: silhueta e rastro de teleporte
        for k, a in ((0, 90), (1, 150), (2, 255)):
            x = 6 + k * 8
            poly(d, [(x, 26), (x + 2, 12), (x + 5, 9), (x + 7, 12), (x + 8, 26)], (V2[0], V2[1], V2[2], a) if k < 2 else V)
        line(d, (5, 18), (27, 18), VL, 1.4)
    elif i == 3:   # eclipse: sol negro com coroa violeta
        for k in range(12):
            a = k * math.pi / 6
            line(d, (16 + math.cos(a) * 9, 16 + math.sin(a) * 9), (16 + math.cos(a) * 14, 16 + math.sin(a) * 14), V if k % 2 else VL, 2)
        circle(d, 16, 16, 10, V)
        circle(d, 16, 16, 8.2, BLK)
        arc(d, 16, 16, 9, 200, 260, VL, 1.4)
    else:   # guarda sombria: escudo com olho (aparo)
        poly(d, [(16, 4), (27, 8), (25, 20), (16, 28), (7, 20), (5, 8)], V2)
        poly(d, [(16, 7), (24, 10), (22, 19), (16, 25), (10, 19), (8, 10)], (60, 30, 110, 255))
        poly(d, [(10, 16), (16, 12), (22, 16), (16, 20)], VL)
        circle(d, 16, 16, 2, BLK)


def yohann(i, d):
    if i == 0:   # dardo de gelo: cristal pequeno com rastro
        speed_lines(d, ICE2, 11, 3, 3, 12)
        crystal(d, 21, 16, 4, ICE, ICEL, WH)
    elif i == 1:   # estilhaco glacial: cristal estourando em fragmentos
        crystal(d, 14, 16, 5.5, ICE, ICEL, WH)
        for a in (-60, -25, 10, 45, 80):
            r = math.radians(a)
            cx, cy = 16 + math.cos(r) * 11, 16 + math.sin(r) * 11
            poly(d, [(cx, cy - 2), (cx + 2, cy), (cx, cy + 2), (cx - 1.5, cy)], ICEL)
    elif i == 2:   # muralha de cristal: tres pilares
        for x, h in ((8, 14), (16, 20), (24, 12)):
            poly(d, [(x - 4, 28), (x - 3, 28 - h + 3), (x, 28 - h), (x + 3, 28 - h + 3), (x + 4, 28)], ICE)
            poly(d, [(x, 28 - h), (x + 3, 28 - h + 3), (x + 1, 28)], ICEL)
        line(d, (3, 28), (29, 28), ICE2, 2)
    elif i == 3:   # inverno eterno: floco de neve grande
        for k in range(6):
            a = k * math.pi / 3
            ex, ey = 16 + math.cos(a) * 13, 16 + math.sin(a) * 13
            line(d, (16, 16), (ex, ey), ICEL, 2.4)
            for s in (-1, 1):
                b = a + s * 0.6
                mx, my = 16 + math.cos(a) * 8, 16 + math.sin(a) * 8
                line(d, (mx, my), (mx + math.cos(b) * 4, my + math.sin(b) * 4), ICE, 1.8)
        circle(d, 16, 16, 3, ICE)
    else:   # passo de neve: pegada + clone fantasma
        poly(d, [(5, 26), (6, 12), (9, 9), (12, 12), (13, 26)], (ICE[0], ICE[1], ICE[2], 120))
        poly(d, [(15, 26), (16, 12), (19, 9), (22, 12), (23, 26)], ICE2)
        speed_lines(d, ICEL, 12, 3, 24, 30)


def pedragon(i, d):
    if i == 0:   # martelo de ferro
        line(d, (9, 27), (20, 11), WOOD, 3)
        poly(d, [(13, 4), (27, 12), (23, 19), (9, 11)], STL)
        poly(d, [(17, 6), (21, 8), (17, 15), (13, 13)], GOLD)
    elif i == 1:   # quebra-terra: tres pilares de pedra
        for x, h in ((7, 8), (16, 14), (25, 20)):
            poly(d, [(x - 4, 28), (x - 4, 28 - h), (x, 28 - h - 3), (x + 4, 28 - h), (x + 4, 28)], ROCK)
            line(d, (x - 1, 28 - h), (x - 1, 27), ROCK2, 1.2)
        line(d, (2, 28), (30, 28), ROCK2, 2)
    elif i == 2:   # provocacao de ferro: escudo e ondas de grito
        poly(d, [(6, 7), (16, 7), (16, 20), (11, 26), (6, 20)], GOLD)
        poly(d, [(7.5, 8.5), (14.5, 8.5), (14.5, 19), (11, 24), (7.5, 19)], BLUE)
        for r in (6, 10, 14):
            arc(d, 16, 16, r, -45, 45, RED, 1.8)
    elif i == 3:   # juizo do martelo: martelo caindo como meteoro
        for k in range(3):
            line(d, (6 + k * 4, 2), (12 + k * 4, 12), FIRE, 1.6)
        poly(d, [(12, 10), (25, 15), (22, 22), (9, 17)], STL)
        line(d, (17, 19), (14, 27), WOOD, 2.6)
        line(d, (3, 29), (29, 29), ROCK2, 2)
        poly(d, [(8, 29), (12, 25), (15, 29)], GOLDL)
    else:   # bastiao: escudo cravado + seta devolvida
        poly(d, [(9, 4), (23, 4), (23, 22), (16, 29), (9, 22)], GOLD)
        poly(d, [(11, 6), (21, 6), (21, 21), (16, 26), (11, 21)], BLUE)
        circle(d, 16, 13, 2, GOLDL)
        line(d, (28, 12), (24, 16), WH, 1.6)
        poly(d, [(29, 9), (30, 14), (26, 12)], WH)


def leonhart(i, d):
    if i == 0:   # golpe do leao: espada dourada
        arc(d, 16, 17, 11, 200, 330, GOLD2, 2.2)
        sword(d, (9, 24), (25, 7), STL, WH, GOLD)
    elif i == 1:   # bote do leao: tres garras em arco
        for k in range(3):
            line(d, (6 + k * 6, 26), (14 + k * 6, 6), GOLD, 2.4)
            line(d, (6 + k * 6, 26), (14 + k * 6, 6), GOLDL, 0.9)
    elif i == 2:   # danca do rei: anel de cortes giratorios
        for r, c in ((12, GOLD), (8, GOLDL), (4, GOLD2)):
            arc(d, 16, 16, r, 20, 300, c, 2.2)
        poly(d, [(26, 9), (29, 14), (24, 13)], GOLDL)
    elif i == 3:   # rugido do rei: cabeca de leao com juba
        for k in range(14):
            a = k * math.tau / 14
            poly(d, [(16 + math.cos(a - 0.2) * 8, 16 + math.sin(a - 0.2) * 8), (16 + math.cos(a) * 14, 16 + math.sin(a) * 14),
                     (16 + math.cos(a + 0.2) * 8, 16 + math.sin(a + 0.2) * 8)], ORG if k % 2 else GOLD)
        circle(d, 16, 16, 8.5, GOLD)
        circle(d, 12.5, 14, 1.3, BLK); circle(d, 19.5, 14, 1.3, BLK)
        poly(d, [(14, 18), (18, 18), (16, 21)], BLK)
        poly(d, [(12, 22), (20, 22), (16, 25)], RED)
    else:   # rugido do leao (bloqueio): escudo e ondas
        poly(d, [(5, 7), (15, 7), (15, 20), (10, 26), (5, 20)], GOLD)
        poly(d, [(6.5, 8.5), (13.5, 8.5), (13.5, 19), (10, 24), (6.5, 19)], RED)
        for r in (7, 11, 15):
            arc(d, 14, 16, r, -40, 40, GOLDL, 1.8)


def brunor(i, d):
    if i == 0:   # machado
        line(d, (9, 28), (20, 8), WOOD, 3)
        poly(d, [(15, 5), (26, 7), (24, 17), (17, 14)], STL)
        line(d, (25, 7), (23, 17), WH, 1.2)
    elif i == 1:   # demolidor: machado cravado e rachaduras
        line(d, (16, 4), (16, 20), WOOD, 3)
        poly(d, [(10, 16), (22, 16), (24, 23), (8, 23)], STL)
        for x0, x1 in ((16, 5), (16, 27), (14, 9), (18, 23)):
            line(d, (x0, 25), (x1, 29), ROCK2, 1.6)
        line(d, (2, 25), (30, 25), ORG2, 1.6)
    elif i == 2:   # ciclone de machados: espiral e dois machados
        for r in (12, 8, 4):
            arc(d, 16, 16, r, r * 20, r * 20 + 260, ORG, 1.8)
        for a in (0.3, 3.4):
            cx, cy = 16 + math.cos(a) * 11, 16 + math.sin(a) * 11
            poly(d, [(cx - 3, cy - 3), (cx + 3, cy - 2), (cx + 2, cy + 3), (cx - 3, cy + 2)], STL)
    elif i == 3:   # furia do berserker: chamas e olhos vermelhos
        poly(d, [(16, 2), (21, 10), (26, 6), (27, 18), (22, 29), (10, 29), (5, 18), (6, 6), (11, 10)], ORG2)
        poly(d, [(16, 8), (20, 14), (23, 12), (23, 20), (19, 27), (13, 27), (9, 20), (9, 12), (12, 14)], ORG)
        poly(d, [(16, 15), (19, 20), (16, 26), (13, 20)], FIRE)
        circle(d, 12.5, 18, 1.4, RED); circle(d, 19.5, 18, 1.4, RED)
    else:   # ira de ferro: punho blindado
        poly(d, [(8, 12), (24, 12), (25, 24), (9, 26)], STL)
        for k in range(4):
            line(d, (10 + k * 4, 12), (10 + k * 4, 18), STL2, 1.2)
        poly(d, [(8, 22), (14, 22), (14, 29), (8, 29)], STL2)
        poly(d, [(16, 3), (19, 9), (13, 9)], FIRE)


def vithur(i, d):
    if i == 0:   # adagas cruzadas
        line(d, (6, 26), (24, 8), GRN, 2.6); line(d, (6, 26), (24, 8), GRNL, 0.9)
        line(d, (26, 26), (8, 8), GRN, 2.6); line(d, (26, 26), (8, 8), GRNL, 0.9)
        line(d, (4, 28), (8, 24), WOOD, 2.4); line(d, (28, 28), (24, 24), WOOD, 2.4)
    elif i == 1:   # dardo venenoso + gota
        line(d, (4, 12), (22, 12), GRN, 2)
        poly(d, [(22, 10), (28, 12), (22, 14)], GRNL)
        poly(d, [(13, 17), (16, 23), (13, 27), (10, 23)], GRN)
        circle(d, 13, 24, 3, GRN)
        circle(d, 12, 23, 0.9, GRNL)
    elif i == 2:   # passo da vibora: cabeca de serpente
        poly(d, [(6, 24), (12, 14), (22, 10), (28, 14), (24, 20), (14, 22)], GRN2)
        poly(d, [(12, 14), (22, 10), (28, 14), (20, 15)], GRN)
        circle(d, 21, 13, 1.4, (255, 230, 90, 255))
        line(d, (27, 16), (30, 18), RED, 1)
        speed_lines(d, GRNL, 22, 2, 2, 9)
    elif i == 3:   # mil picadas: tres olhos verdes no escuro
        circle(d, 16, 16, 14, (10, 30, 20, 255))
        for x, y in ((9, 13), (23, 13), (16, 22)):
            poly(d, [(x - 4, y), (x, y - 2.5), (x + 4, y), (x, y + 2.5)], GRN)
            circle(d, x, y, 1.2, (10, 20, 14, 255))
    else:   # veu esmeralda: nuvem de fumaca
        for x, y, r in ((10, 19, 6), (17, 15, 7), (23, 20, 6), (15, 22, 6)):
            circle(d, x, y, r, (60, 140, 95, 255))
        for x, y, r in ((12, 18, 3), (18, 14, 3)):
            circle(d, x, y, r, (120, 200, 150, 255))
        line(d, (12, 19), (20, 19), (20, 50, 35, 255), 1.4)


def danyel(i, d):
    if i == 0:   # besta
        line(d, (5, 16), (24, 16), WOOD, 3)
        arc(d, 24, 16, 9, 270 - 75, 270 + 75, (230, 214, 172, 255), 2.4)
        line(d, (20, 8), (20, 24), WH, 0.9)
        line(d, (10, 16), (29, 16), WH, 1.2)
        poly(d, [(28, 14), (31, 16), (28, 18)], STL)
    elif i == 1:   # virote explosivo
        line(d, (3, 18), (18, 18), (230, 214, 172, 255), 1.8)
        circle(d, 22, 18, 6, (70, 60, 55, 255))
        circle(d, 20.5, 16.5, 1.6, (140, 130, 120, 255))
        line(d, (25, 13), (28, 8), WOOD, 1.4)
        poly(d, [(27, 4), (31, 8), (27, 10), (25, 7)], FIRE)
    elif i == 2:   # torreta
        poly(d, [(8, 28), (24, 28), (22, 20), (10, 20)], WOOD)
        poly(d, [(11, 20), (21, 20), (20, 13), (12, 13)], STL2)
        line(d, (18, 15), (29, 12), STL, 2.6)
        circle(d, 16, 16, 2, BRASS)
    elif i == 3:   # bombardeio: mira vermelha e bombas
        ring(d, 16, 18, 10, RED, 2)
        line(d, (16, 6), (16, 30), RED, 1.4); line(d, (4, 18), (28, 18), RED, 1.4)
        for x, y in ((9, 6), (17, 3), (25, 7)):
            circle(d, x, y, 2.6, (60, 52, 48, 255))
    else:   # muralha portatil: escudo de madeira
        for k in range(4):
            poly(d, [(7 + k * 5, 6), (11 + k * 5, 6), (11 + k * 5, 28), (7 + k * 5, 28)], WOOD if k % 2 else WOOD2)
        line(d, (6, 11), (27, 11), STL2, 2); line(d, (6, 22), (27, 22), STL2, 2)
        circle(d, 9, 11, 1, BRASS); circle(d, 24, 22, 1, BRASS)


def carolyna(i, d):
    if i == 0:   # lanca
        line(d, (5, 27), (24, 8), WOOD, 2.2)
        poly(d, [(22, 6), (29, 3), (26, 10)], STL)
        line(d, (21, 11), (18, 13), PINK, 2)
    elif i == 1:   # investida do vento: lanca horizontal com linhas
        speed_lines(d, PINKL, 9, 3, 2, 10)
        line(d, (8, 16), (25, 16), WOOD, 2.2)
        poly(d, [(25, 13), (31, 16), (25, 19)], STL)
        line(d, (21, 17), (19, 20), PINK, 1.6)
    elif i == 2:   # tornado: funil de aneis achatados, largo em cima e fino embaixo
        k4 = N / 32
        for k, (w, y, ox) in enumerate(((24, 5, 0), (20, 10, 1.5), (15, 15, 0.5), (11, 20, -1), (7, 24, 0), (4, 28, 1))):
            cx = 16 + ox
            d.ellipse([(cx - w / 2) * k4, (y - 2.2) * k4, (cx + w / 2) * k4, (y + 2.2) * k4],
                      outline=PINK if k % 2 else PINKL, width=int(1.8 * k4))
    elif i == 3:   # lanca dos ceus: feixe de luz e lanca caindo
        poly(d, [(12, 0), (20, 0), (18, 30), (14, 30)], (255, 215, 235, 150))
        line(d, (16, 2), (16, 22), WOOD, 2)
        poly(d, [(13, 21), (16, 30), (19, 21)], WH)
        arc(d, 16, 29, 10, 180, 360, PINK, 2)
    else:   # esquiva do vento: redemoinho / asa
        arc(d, 16, 16, 11, 200, 470, PINK, 2.4)
        arc(d, 16, 16, 6, 30, 300, PINKL, 2)
        poly(d, [(25, 6), (29, 10), (24, 11)], PINKL)


DRAW = [elyel, yohann, pedragon, leonhart, brunor, vithur, danyel, carolyna]


def main():
    sheet = Image.new("RGBA", (OUT * 5, OUT * 8), (0, 0, 0, 0))
    for r, fn in enumerate(DRAW):
        for c in range(5):
            im, d = canvas()
            fn(c, d)
            sheet.alpha_composite(finish(im), (c * OUT, r * OUT))
    out = ROOT / "assets" / "sprites" / "ability_icons.png"
    sheet.save(out)
    prev = Image.new("RGBA", (OUT * 5 * 4 + 40, OUT * 8 * 4 + 70), (24, 20, 36, 255))
    prev.alpha_composite(sheet.resize((OUT * 5 * 4, OUT * 8 * 4), Image.NEAREST), (20, 50))
    (ROOT / "art_review").mkdir(exist_ok=True)
    prev.save(ROOT / "art_review" / "ability_icons_preview.png")
    print("ok", out)


if __name__ == "__main__":
    main()
