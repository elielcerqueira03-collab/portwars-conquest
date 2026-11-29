#!/usr/bin/env python3
import json
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = os.path.join(ROOT, "assets")


def C(value, alpha=255):
    s = value.lstrip("#")
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), alpha)


def shade(c, k):
    return (max(0, min(255, int(c[0] * k))), max(0, min(255, int(c[1] * k))), max(0, min(255, int(c[2] * k))), c[3])


def mix(a, b, t):
    return (int(a[0] + (b[0] - a[0]) * t), int(a[1] + (b[1] - a[1]) * t), int(a[2] + (b[2] - a[2]) * t), 255)


def hash2(x, y, s=0):
    v = (x * 374761393 + y * 668265263 + s * 2246822519) & 0xFFFFFFFF
    v = ((v ^ (v >> 13)) * 1274126177) & 0xFFFFFFFF
    return (v ^ (v >> 16)) & 0xFFFF


INK = C("#14101C")
STEEL = C("#9BA5AF")
STEEL_D = C("#444954")
STEEL_L = C("#EDE3CE")
WOOD = C("#805032")
WOOD_D = C("#49372C")
WOOD_L = C("#BB8050")
GOLD = C("#D4AE55")
GOLD_L = C("#F4DB8B")
GOLD_D = C("#794B20")
LEATHER = C("#956440")
WHITE = C("#F4EEDC")
CYAN = C("#BCEBF6")
ICE = C("#478BC2")
NAVY = C("#172C4B")
PURPLE = C("#7137A4")
PURPLE_L = C("#C18AEE")
EMERALD = C("#295740")
EMERALD_D = C("#172820")
EMERALD_L = C("#42966C")
RED = C("#A52F38")
BROWN_MED = C("#865539")
BROWN_DARK = C("#4D3025")
TATTOO = C("#263A6B")

TEAMS = [
    (C("#3E6EDC"), C("#8FB8FF"), C("#20356F")),
    (C("#D84444"), C("#FF9B79"), C("#7C2330")),
    (C("#4EAE60"), C("#9BE285"), C("#245A36")),
    (C("#E8B832"), C("#FFE184"), C("#8A6224")),
]
NEUTRAL = (C("#C8C8C8"), C("#F0F0F0"), C("#787878"))

HERO_FRAMES = ["idle0", "idle1", "run0", "run1", "run2", "run3", "jump", "fall", "atk0", "atk1", "atk2", "cast0", "cast1", "block", "hurt", "dead0", "dead1", "roll"]
UNIT_TYPES = ["soldier", "archer", "lancer", "mounted", "healer", "siege"]
UNIT_FRAMES = ["idle0", "idle1", "walk0", "walk1", "walk2", "walk3", "atk0", "atk1", "atk2", "hurt", "dead"]
STRUCT_TYPES = ["gate", "core", "castle_tower", "turret", "barricade", "archer_tower", "magic_tower", "catapult", "ballista", "heal_post", "barracks", "reinforced_gate"]
THEMES = ["valley", "forest", "ruins"]
TILE_KINDS = ["dirt_top", "dirt", "stone_top", "stone", "platform", "bridge", "rock_top", "rock", "wood_top", "wood"]
DECOR_IDS = ["tree", "pine", "bush", "rock", "banner0", "banner1", "banner2", "banner3", "torch0", "torch1", "torch2", "torch3", "mushroom", "column", "arch", "statue", "grass", "fence", "crate", "sign"]
PROJ_IDS = ["arrow", "charged_arrow", "fireball", "ice", "magic_bolt", "rock", "ballista", "tower_arrow", "orb", "rain_arrow", "fireball2", "orb2"]
FX_IDS = ["spark", "dust", "star", "smoke", "fire", "ice", "heal", "chip", "coin"]


class Pix:
    def __init__(self, w, h, wrap=False):
        self.w = w
        self.h = h
        self.wrap = wrap
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        self.px = self.im.load()

    def set(self, x, y, c):
        if c is None:
            return
        xi = int(round(x))
        yi = int(round(y))
        if self.wrap:
            xi %= self.w
        if yi < 0 or yi >= self.h or not 0 <= xi < self.w:
            return
        a = c[3]
        if a >= 255:
            self.px[xi, yi] = c
            return
        if a <= 0:
            return
        old = self.px[xi, yi]
        if old[3] == 0:
            self.px[xi, yi] = c
            return
        oa = old[3] / 255.0
        na = a / 255.0
        outa = na + oa * (1 - na)
        self.px[xi, yi] = tuple(int((c[i] * na + old[i] * oa * (1 - na)) / outa) for i in range(3)) + (int(outa * 255),)

    def put(self, x, y, c):
        self.set(x, y, c)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(round(y0)), int(round(y1)) + 1):
            for x in range(int(round(x0)), int(round(x1)) + 1):
                self.set(x, y, c)

    def hline(self, x0, x1, y, c):
        self.line(x0, y, x1, y, c)

    def vline(self, x, y0, y1, c):
        self.line(x, y0, x, y1, c)

    def line(self, x0, y0, x1, y1, c, thick=1):
        x0, y0, x1, y1 = int(round(x0)), int(round(y0)), int(round(x1)), int(round(y1))
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx - dy
        while True:
            self.set(x0, y0, c)
            if thick > 1:
                self.set(x0 + 1, y0, c)
                self.set(x0, y0 + 1, c)
            if thick > 2:
                self.set(x0 - 1, y0, c)
                self.set(x0, y0 - 1, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 > -dy:
                err -= dy
                x0 += sx
            if e2 < dx:
                err += dx
                y0 += sy

    def poly(self, pts, c):
        ys = [p[1] for p in pts]
        ymin = max(0, int(math.floor(min(ys))))
        ymax = min(self.h - 1, int(math.ceil(max(ys))))
        if ymax < ymin:
            return
        edges = []
        for i in range(len(pts)):
            x0, y0 = pts[i]
            x1, y1 = pts[(i + 1) % len(pts)]
            if y0 != y1:
                edges.append((x0, y0, x1, y1))
        for y in range(ymin, ymax + 1):
            xs = []
            for x0, y0, x1, y1 in edges:
                if min(y0, y1) <= y < max(y0, y1):
                    xs.append(x0 + (y - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(math.ceil(xs[i])), int(math.floor(xs[i + 1])) + 1):
                    self.set(x, y, c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + 0.25:
                    self.set(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / max(0.5, rx)) ** 2 + ((y - cy) / max(0.5, ry)) ** 2 <= 1.02:
                    self.set(x, y, c)

    def ring(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                d = (x - cx) ** 2 + (y - cy) ** 2
                if (r - 0.7) ** 2 <= d <= (r + 0.3) ** 2:
                    self.set(x, y, c)


def outline(im, color=INK):
    src = im.load()
    out = im.copy()
    dst = out.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            if src[x, y][3] > 0:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < w and 0 <= ny < h and src[nx, ny][3] > 0:
                    dst[x, y] = color
                    break
    return out


def alpha_scale(im, k):
    out = im.copy()
    r, g, b, a = out.split()
    a = a.point(lambda v: int(v * k))
    return Image.merge("RGBA", (r, g, b, a))


def save(im, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


HEROES = [
    {
        "key": "elyel", "name": "Elyel", "title": "O Cavaleiro do Eclipse",
        "palette": ["#181620", "#373143", "#7137A4", "#C18AEE"],
        "attributes": {"role": "cavaleiro sombrio", "build": "robusto", "weapon": "espada de duas mãos", "sigil": "eclipse lunar"},
        "skills": [
            {"name": "Eclipse", "description": "Abre um corte violeta que cega e desestabiliza o primeiro alvo.", "glyph": "eclipse"},
            {"name": "Lamina Umbria", "description": "Golpe pesado de duas mãos com antecipação curta e alto impacto.", "glyph": "cleave"},
            {"name": "Muralha Negra", "description": "Ergue a guarda, reduzindo dano frontal e devolvendo parte do impacto.", "glyph": "guard"},
            {"name": "Fenda de Sombra", "description": "Avança pelo campo deixando um rastro de energia violeta.", "glyph": "rift"},
            {"name": "Juramento da Lua", "description": "Jura de sangue que aumenta a pressão sobre estruturas próximas.", "glyph": "oath"}
        ]
    },
    {
        "key": "yohann", "name": "Yohann", "title": "O Portador do Gelo",
        "palette": ["#865539", "#172C4B", "#478BC2", "#BCEBF6"],
        "attributes": {"role": "conjurador glacial", "build": "esbelto", "weapon": "cajado de cristal", "sigil": "cristal de gelo", "skin": "#865539", "hair": "#100D16"},
        "skills": [
            {"name": "Cristal Vivo", "description": "Canaliza o cajado e lança uma lâmina de gelo perfurante.", "glyph": "crystal"},
            {"name": "Frostbite", "description": "Congela o alvo por instantes, quebrando sua cadência.", "glyph": "frost"},
            {"name": "Lanca Glacial", "description": "Projeta uma lança luminosa capaz de atravessar fileiras.", "glyph": "lance"},
            {"name": "Nevasca", "description": "Erige uma coluna de cristais que desacelera todos ao redor.", "glyph": "blizzard"},
            {"name": "Espelho de Gelo", "description": "Cria uma imagem defensiva que desvia o próximo projétil.", "glyph": "mirror"}
        ]
    },
    {
        "key": "pedragon", "name": "Pedragon", "title": "O Paladino de Runas",
        "palette": ["#444954", "#9BA5AF", "#D4AE55", "#EDE3CE"],
        "attributes": {"role": "paladino protetor", "build": "robusto", "weapon": "martelo e escudo monumental", "sigil": "escudo coroado", "skin": "#EDE3CE", "tattoos": "runas medievais nos antebraços"},
        "skills": [
            {"name": "Escudo Coroado", "description": "Interpõe o escudo e absorve o impacto, protegendo aliados próximos.", "glyph": "shield"},
            {"name": "Martelo de Fé", "description": "Martela o solo com peso, atordoando tropas e quebrando barricadas.", "glyph": "hammer"},
            {"name": "Runas de Aço", "description": "Acende as runas dos antebraços, aumentando a resistência da tropa.", "glyph": "rune"},
            {"name": "Guarda Jurada", "description": "Forma uma barreira dourada que intercepta projéteis.", "glyph": "guard"},
            {"name": "Julgamento", "description": "Invoca o brasão coroado e esmaga a estrutura mais próxima.", "glyph": "judgment"}
        ]
    },
    {
        "key": "leonhart", "name": "Leonhart", "title": "O Espadachim Real",
        "palette": ["#794B20", "#E1AF45", "#A52F38", "#F4DB8B"],
        "attributes": {"role": "espadachim real", "build": "ágil", "weapon": "espada ornamentada", "sigil": "leão", "appearance": "provisória"},
        "skills": [
            {"name": "Garras de Ouro", "description": "Ataque rápido com ombreiras de leão, cortando duas vezes.", "glyph": "lion"},
            {"name": "Estocada Real", "description": "Avança em linha reta com a ponta da espada luminosa.", "glyph": "lunge"},
            {"name": "Tornado de Aço", "description": "Gira a espada em arco completo, atingindo todos ao redor.", "glyph": "flurry"},
            {"name": "Brasão Real", "description": "Exibe o brasão e concede ímpeto breve aos aliados.", "glyph": "crown"},
            {"name": "Rugido", "description": "Grita de guerra que desorganiza a linha inimiga.", "glyph": "roar"}
        ]
    },
    {
        "key": "brunor", "name": "Brunor", "title": "O Senhor dos Dois Machados",
        "palette": ["#4D3025", "#805032", "#B87938", "#EA8840"],
        "attributes": {"role": "batedor de linha", "build": "musculoso", "weapon": "dois machados pesados", "sigil": "machados cruzados", "skin": "#4D3025"},
        "skills": [
            {"name": "Machados Cruzados", "description": "Cruzada dupla que abre brecha na formação inimiga.", "glyph": "axes"},
            {"name": "Fenda Bruta", "description": "Golpe descendente com os dois machados, alto dano em estruturas.", "glyph": "cleave"},
            {"name": "Tremor", "description": "Bate os pés e faz o chão estremecer, derrubando tropas leves.", "glyph": "quake"},
            {"name": "Grito de Guerra", "description": "Encoraja tropas próximas e quebra o medo.", "glyph": "warcry"},
            {"name": "Arremesso", "description": "Lança um machado girando contra alvos distantes.", "glyph": "toss"}
        ]
    },
    {
        "key": "vithur", "name": "Vithur", "title": "A Lâmina Esmeralda",
        "palette": ["#172820", "#295740", "#42966C", "#9ACBA2"],
        "attributes": {"role": "assassino", "build": "ágil", "weapon": "duas adagas curvas", "sigil": "adagas cruzadas"},
        "skills": [
            {"name": "Adagas Gêmeas", "description": "Dois cortes curtos e rápidos em sequência.", "glyph": "daggers"},
            {"name": "Véu Verde", "description": "O capuz parece desaparecer, garantindo esquiva momentânea.", "glyph": "veil"},
            {"name": "Passo Sombrio", "description": "Reposiciona-se atrás do alvo sem perder o ritmo.", "glyph": "shadowstep"},
            {"name": "Venal", "description": "Unta as lâminas com veneno que corrói lentamente.", "glyph": "venom"},
            {"name": "Tempestade", "description": "Redemoinho de adagas que atinge todos os corpos próximos.", "glyph": "flurry"}
        ]
    },
    {
        "key": "danyel", "name": "Danyel", "title": "O Inventor de Campo",
        "palette": ["#49372C", "#956440", "#BB8050", "#C8BC89"],
        "attributes": {"role": "engenheiro medieval", "build": "técnico", "weapon": "besta estilizada", "sigil": "engrenagem com martelo"},
        "skills": [
            {"name": "Engrenagem", "description": "Carrega a besta e aumenta a cadência de tiro.", "glyph": "gear"},
            {"name": "Virote Perfurante", "description": "Dispara um virote com ponta reforçada contra armaduras.", "glyph": "bolt"},
            {"name": "Torre Portátil", "description": "Arma uma pequena torre mecânica que atira por instantes.", "glyph": "turret"},
            {"name": "Óculos de Campo", "description": "Ajusta as lentes e revela pontos fracos de estruturas.", "glyph": "goggles"},
            {"name": "Conserto", "description": "Recupera estrutura próxima com ferramentas da mochila.", "glyph": "repair"}
        ]
    },
    {
        "key": "carolyna", "name": "Carolyna", "title": "A Lança do Vento",
        "palette": ["#5A3548", "#C45878", "#FF6F91", "#D9D9E2"],
        "attributes": {"role": "lanceira ágil", "build": "leve", "weapon": "lança longa com ponta de aço", "sigil": "lança com fita coral", "skin": "#F0D2B8", "hair": "#100C16", "freckles": "sardas rosadas nas bochechas", "ponytail": "rabo alto preto que balança"},
        "skills": [
            {"name": "Estocada do Vento", "description": "Estocada longa e baixa com a ponta de aço, em combo de três golpes.", "glyph": "lance"},
            {"name": "Investida da Lança", "description": "Avança em linha reta com a lança, derrubando o primeiro alvo.", "glyph": "lunge"},
            {"name": "Giro da Lança", "description": "Gira a lança em círculo, atingindo todos ao redor.", "glyph": "flurry"},
            {"name": "Chuva de Dardos", "description": "Lança uma chuva de dardos de vento sobre a área marcada.", "glyph": "wind"},
            {"name": "Esquiva Vulnerária", "description": "Desvia de lado com passo leve, escapando do próximo impacto.", "glyph": "plume"}
        ]
    }
]

def hero_pose(frame):
    p = {"bob": 0, "crouch": 0, "lean": 0, "feet": [(0, 0), (0, 0)], "hips": [(0, 0), (0, 0)],
         "cape": 0, "hand": (15, 12), "off": (8, 12), "glow": 0, "hurt": False, "dead": False,
         "roll": False, "slash": 0, "block": False}
    if frame == "idle1":
        p["bob"] = -1
        p["cape"] = 1
        p["hand"] = (15, 11)
    elif frame == "run0":
        p["lean"] = 1
        p["feet"] = [(-2, 0), (2, 2)]
        p["hips"] = [(-1, 0), (1, -1)]
        p["cape"] = 2
        p["hand"] = (16, 11)
    elif frame == "run1":
        p["bob"] = -1
        p["lean"] = 1
        p["feet"] = [(0, 2), (1, 0)]
        p["hips"] = [(0, -1), (0, 0)]
        p["cape"] = 1
        p["hand"] = (14, 10)
    elif frame == "run2":
        p["lean"] = 1
        p["feet"] = [(2, 0), (-2, 2)]
        p["hips"] = [(1, 0), (-1, -1)]
        p["cape"] = 3
        p["hand"] = (16, 13)
    elif frame == "run3":
        p["bob"] = -1
        p["lean"] = 1
        p["feet"] = [(1, 2), (0, 0)]
        p["hips"] = [(0, -1), (0, 0)]
        p["cape"] = 2
        p["hand"] = (14, 12)
    elif frame == "jump":
        p["bob"] = -2
        p["feet"] = [(-1, 3), (2, 4)]
        p["hips"] = [(-1, -1), (1, -2)]
        p["cape"] = 4
        p["hand"] = (15, 8)
        p["off"] = (8, 7)
    elif frame == "fall":
        p["bob"] = -1
        p["feet"] = [(2, 1), (-2, 0)]
        p["hips"] = [(1, 0), (-1, 1)]
        p["cape"] = 4
        p["hand"] = (16, 15)
        p["off"] = (7, 9)
    elif frame == "atk0":
        p["lean"] = -2
        p["bob"] = 1
        p["feet"] = [(-2, 0), (2, 0)]
        p["cape"] = -1
        p["hand"] = (13, 7)
        p["off"] = (9, 11)
    elif frame == "atk1":
        p["lean"] = 2
        p["feet"] = [(-3, 0), (3, 0)]
        p["cape"] = 3
        p["hand"] = (17, 12)
        p["off"] = (10, 12)
        p["slash"] = 1
    elif frame == "atk2":
        p["lean"] = 1
        p["bob"] = 1
        p["feet"] = [(-2, 0), (3, 0)]
        p["cape"] = 2
        p["hand"] = (16, 16)
        p["off"] = (9, 13)
    elif frame == "cast0":
        p["lean"] = -1
        p["hand"] = (16, 8)
        p["off"] = (8, 11)
        p["glow"] = 1
        p["cape"] = 2
    elif frame == "cast1":
        p["lean"] = 1
        p["bob"] = -1
        p["hand"] = (17, 7)
        p["off"] = (8, 11)
        p["glow"] = 2
        p["cape"] = 3
    elif frame == "block":
        p["crouch"] = 2
        p["lean"] = -1
        p["feet"] = [(-2, 0), (3, 0)]
        p["hand"] = (17, 14)
        p["off"] = (10, 13)
        p["cape"] = 1
        p["block"] = True
    elif frame == "hurt":
        p["lean"] = -3
        p["bob"] = 1
        p["feet"] = [(1, 0), (-2, 0)]
        p["hand"] = (13, 8)
        p["off"] = (6, 9)
        p["cape"] = 4
        p["hurt"] = True
    elif frame == "dead0":
        p["dead"] = True
        p["crouch"] = 5
        p["lean"] = -3
        p["feet"] = [(2, 0), (5, 0)]
        p["hand"] = (13, 18)
        p["off"] = (6, 17)
    elif frame == "dead1":
        p["dead"] = True
        p["crouch"] = 5
        p["lean"] = -4
        p["feet"] = [(3, 0), (6, 0)]
        p["hand"] = (12, 19)
        p["off"] = (5, 18)
    elif frame == "roll":
        p["roll"] = True
        p["crouch"] = 4
        p["lean"] = -1
        p["feet"] = [(3, 1), (5, 0)]
        p["hand"] = (14, 17)
        p["off"] = (8, 17)
        p["cape"] = 3
    return p


def draw_cape(P, spec, team, p):
    if spec["key"] == "vithur":
        return
    cape = C(spec["palette"][2])
    dark = shade(cape, 0.62)
    light = shade(cape, 1.18)
    sway = p["cape"]
    ytop = 10 + p["bob"] + p["crouch"]
    ybot = 20 + p["crouch"]
    if p["dead"]:
        P.poly([(9, ytop), (14, ytop), (4, 22), (1, 23), (8, 23)], dark)
        P.poly([(10, ytop + 1), (14, ytop + 1), (6, 22), (2, 23), (9, 22)], cape)
        return
    if p["roll"]:
        P.poly([(8, 17), (14, 16), (4, 22), (2, 22)], dark)
        P.poly([(9, 17), (14, 17), (6, 21), (3, 21)], cape)
        return
    trail = 4 + max(0, sway)
    P.poly([(9 + p["lean"], ytop), (15 + p["lean"], ytop), (12, ybot), (trail, ybot - 1), (trail + 1, ybot - 5)], dark)
    P.poly([(10 + p["lean"], ytop + 1), (14 + p["lean"], ytop + 1), (12, ybot - 1), (trail + 1, ybot - 2), (trail + 2, ybot - 5)], cape)
    P.line(trail + 2, ybot - 5, 5 + sway // 2, ybot - 9, light)
    P.line(12, ybot - 1, trail + 2, ybot - 2, shade(cape, 0.45))
    P.rect(9 + p["lean"], ytop, 14 + p["lean"], ytop + 1, light)
    P.put(6 + sway // 2, ybot - 4, team[0])


def draw_legs(P, spec, team, p):
    key = spec["key"]
    pants = {"elyel": STEEL_D, "yohann": NAVY, "pedragon": STEEL_D, "leonhart": GOLD_D,
             "brunor": LEATHER, "vithur": EMERALD_D, "danyel": WOOD_D, "carolyna": C("#5A3548")}[key]
    boot = {"elyel": C("#181620"), "yohann": NAVY, "pedragon": C("#5A606B"), "leonhart": GOLD_D,
            "brunor": C("#3B2A22"), "vithur": EMERALD_D, "danyel": WOOD_D, "carolyna": C("#3B2A32")}[key]
    if p["dead"] or p["roll"]:
        y = 22 if p["dead"] else 21
        P.poly([(5, y - 1), (12, y - 3), (17, y), (17, y + 1), (6, y + 1)], pants)
        P.poly([(9, y + 1), (18, y - 1), (21, y + 1), (10, y + 2)], shade(pants, 0.75))
        P.rect(4, y, 8, y + 1, boot)
        P.rect(18, y + 1, 21, y + 2, boot)
        return
    for i in range(2):
        fx, lift = p["feet"][i]
        hx, hy = p["hips"][i]
        hx0 = 10 + hx + p["lean"] if i == 0 else 13 + hx + p["lean"]
        fx0 = 10 + fx if i == 0 else 14 + fx
        fy = 23 - lift
        P.poly([(hx0 - 1, 16 + p["crouch"] + hy), (hx0 + 2, 16 + p["crouch"] + hy),
                (fx0 + 1, fy - 2), (fx0 - 1, fy - 2)], shade(pants, 0.82 if i == 0 else 1.0))
        P.line(hx0, 17 + p["crouch"] + hy, fx0, fy - 2, shade(pants, 0.6))
        P.rect(fx0 - 1, fy - 1, fx0 + 2, fy, boot)
        P.put(fx0 + (2 if i == 0 else -1), fy - 1, shade(boot, 1.5))
    P.rect(9 + p["lean"], 16 + p["crouch"], 15 + p["lean"], 17 + p["crouch"], C("#3A2A24"))
    P.put(12 + p["lean"], 16 + p["crouch"], team[0])


def draw_torso(P, spec, team, p):
    key = spec["key"]
    bob = p["bob"] + p["crouch"]
    lean = p["lean"]
    y0 = 10 + bob
    y1 = 17 + bob
    if p["dead"]:
        P.poly([(7, 18), (15, 15), (19, 18), (16, 21), (8, 21)], shade(C(spec["palette"][0]), 0.9))
        return
    if p["roll"]:
        P.poly([(7, 16), (14, 15), (18, 20), (9, 21), (4, 19)], C(spec["palette"][0]))
        return
    if key == "elyel":
        P.poly([(9 + lean, y0), (15 + lean, y0), (17 + lean, y1), (8 + lean, y1)], STEEL_D)
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], C("#181620"))
        P.line(10 + lean, y0 + 2, 14 + lean, y1 - 2, C("#373143"))
        P.line(12 + lean, y0, 12 + lean, y1, shade(PURPLE_L, 0.65))
        P.rect(8 + lean, y0, 10 + lean, y0 + 2, STEEL)
        P.rect(14 + lean, y0, 16 + lean, y0 + 2, STEEL)
    elif key == "yohann":
        P.poly([(9 + lean, y0), (15 + lean, y0), (16 + lean, y1), (8 + lean, y1)], NAVY)
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], shade(NAVY, 1.35))
        P.line(9 + lean, y0 + 1, 14 + lean, y1 - 1, ICE)
        P.line(12 + lean, y0, 11 + lean, y1, shade(WHITE, 0.85))
        P.rect(9 + lean, y1 - 2, 15 + lean, y1 - 1, C("#0E1B31"))
        P.put(12 + lean, y1 - 2, team[1])
    elif key == "pedragon":
        P.poly([(8 + lean, y0), (16 + lean, y0), (18 + lean, y1), (7 + lean, y1)], STEEL)
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], WHITE)
        P.line(12 + lean, y0 + 1, 12 + lean, y1 - 1, GOLD)
        P.rect(8 + lean, y0 - 1, 16 + lean, y0 + 1, shade(STEEL, 1.12))
        P.rect(9 + lean, y1 - 2, 16 + lean, y1 - 1, GOLD_D)
        P.put(12 + lean, y1 - 2, team[0])
    elif key == "leonhart":
        P.poly([(9 + lean, y0), (15 + lean, y0), (16 + lean, y1), (8 + lean, y1)], C("#E1AF45"))
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], GOLD_L)
        P.line(12 + lean, y0, 11 + lean, y1, GOLD_D)
        P.rect(8 + lean, y0 - 1, 10 + lean, y0 + 2, C("#E1AF45"))
        P.rect(14 + lean, y0 - 1, 16 + lean, y0 + 2, C("#E1AF45"))
        P.put(9 + lean, y0, GOLD_L)
        P.put(15 + lean, y0, GOLD_L)
        P.rect(9 + lean, y1 - 2, 15 + lean, y1 - 1, RED)
        P.put(12 + lean, y1 - 2, team[0])
    elif key == "brunor":
        P.poly([(8 + lean, y0), (16 + lean, y0), (17 + lean, y1), (7 + lean, y1)], LEATHER)
        P.poly([(9 + lean, y0 + 1), (15 + lean, y0 + 1), (15 + lean, y1 - 1), (8 + lean, y1 - 1)], C("#B87938"))
        P.line(9 + lean, y0 + 2, 15 + lean, y1 - 2, WOOD_D)
        P.rect(8 + lean, y1 - 2, 16 + lean, y1 - 1, WOOD_D)
        P.rect(7 + lean, y0 - 1, 11 + lean, y0 + 1, C("#805032"))
        P.rect(13 + lean, y0 - 1, 17 + lean, y0 + 1, C("#B87938"))
        P.put(8 + lean, y0, GOLD)
        P.put(16 + lean, y0, GOLD)
        P.put(12 + lean, y1 - 2, team[0])
    elif key == "vithur":
        P.poly([(9 + lean, y0), (15 + lean, y0), (16 + lean, y1), (8 + lean, y1)], EMERALD_D)
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], EMERALD)
        P.line(9 + lean, y0 + 2, 14 + lean, y1 - 2, EMERALD_L)
        P.line(8 + lean, y1 - 1, 15 + lean, y1 - 1, C("#9ACBA2"))
        P.rect(9 + lean, y1 - 3, 15 + lean, y1 - 2, LEATHER)
        P.put(12 + lean, y1 - 3, team[0])
    elif key == "carolyna":
        P.poly([(9 + lean, y0), (15 + lean, y0), (16 + lean, y1), (8 + lean, y1)], LEATHER)
        P.poly([(10 + lean, y0 + 1), (14 + lean, y0 + 1), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], C("#B87938"))
        P.line(10 + lean, y0 + 2, 14 + lean, y1 - 2, WOOD_D)
        P.rect(7 + lean, y0 - 1, 10 + lean, y0 + 1, STEEL)
        P.rect(14 + lean, y0 - 1, 17 + lean, y0 + 1, STEEL)
        P.rect(7 + lean, y0, 8 + lean, y0, shade(STEEL, 1.2))
        P.put(16 + lean, y0, shade(STEEL, 1.2))
        P.rect(10 + lean, y0 + 2, 14 + lean, y0 + 3, C("#FF6F91"))
        P.rect(9 + lean, y1 - 2, 15 + lean, y1 - 1, WOOD_D)
        P.put(12 + lean, y1 - 2, team[0])
    else:
        P.poly([(9 + lean, y0), (15 + lean, y0), (16 + lean, y1), (8 + lean, y1)], LEATHER)
        P.poly([(10 + lean, y0 + 2), (14 + lean, y0 + 2), (15 + lean, y1 - 1), (9 + lean, y1 - 1)], C("#C8BC89"))
        P.line(10 + lean, y1 - 1, 15 + lean, y1 - 1, WOOD_D)
        P.rect(8 + lean, y1 - 2, 16 + lean, y1 - 1, WOOD_D)
        P.put(9 + lean, y1 - 2, STEEL)
        P.put(11 + lean, y1 - 2, GOLD)
        P.put(14 + lean, y1 - 2, STEEL)
        P.rect(7 + lean, y0 + 1, 9 + lean, y1 - 2, LEATHER)
        P.put(12 + lean, y1 - 2, team[0])


def draw_head(P, spec, team, p):
    key = spec["key"]
    bob = p["bob"] + p["crouch"]
    lean = p["lean"]
    if p["dead"] or p["roll"]:
        cx, cy = 7, 17
    else:
        cx, cy = 12 + lean, 6 + bob
    eye = INK if not p["hurt"] else WHITE
    if key == "elyel":
        P.poly([(cx - 4, cy - 3), (cx + 4, cy - 3), (cx + 5, cy + 2), (cx + 3, cy + 4), (cx - 4, cy + 3)], C("#181620"))
        P.rect(cx - 4, cy - 4, cx + 3, cy - 2, C("#373143"))
        P.line(cx - 3, cy - 2, cx + 4, cy - 2, shade(STEEL, 0.85))
        P.rect(cx - 2, cy, cx + 3, cy + 1, PURPLE)
        P.put(cx + 2, cy, PURPLE_L)
        P.rect(cx - 4, cy + 1, cx - 2, cy + 4, STEEL_D)
        P.line(cx, cy - 5, cx + 2, cy - 7, PURPLE_L)
        P.put(cx + 1, cy - 6, team[0])
    elif key == "yohann":
        P.disc(cx - 1, cy - 1, 4.1, BROWN_MED)
        P.rect(cx + 1, cy + 1, cx + 3, cy + 3, BROWN_MED)
        P.put(cx + 3, cy + 1, shade(BROWN_MED, 0.75))
        P.put(cx + 3, cy, eye)
        P.put(cx + 2, cy - 1, shade(BROWN_MED, 0.6))
        for hx, hy, hr in ((cx - 4, cy - 3, 2.5), (cx - 1, cy - 5, 2.8), (cx + 2, cy - 4, 2.6),
                           (cx - 5, cy, 2.3), (cx + 3, cy - 1, 2.1), (cx, cy - 2, 3.0)):
            P.disc(hx, hy, hr, C("#100D16"))
        P.put(cx - 3, cy - 5, C("#282132"))
        P.put(cx + 1, cy - 6, C("#282132"))
        P.put(cx - 4, cy - 1, C("#282132"))
    elif key == "pedragon":
        P.disc(cx, cy, 3.7, STEEL)
        P.poly([(cx - 4, cy - 2), (cx + 4, cy - 2), (cx + 3, cy + 3), (cx - 3, cy + 3)], STEEL_D)
        P.rect(cx - 2, cy - 1, cx + 3, cy, C("#29303B"))
        P.put(cx + 2, cy - 1, GOLD_L)
        P.line(cx - 4, cy - 2, cx + 4, cy - 2, WHITE)
        P.line(cx, cy - 3, cx, cy + 2, GOLD)
        P.poly([(cx + 1, cy + 3), (cx + 4, cy + 3), (cx + 3, cy + 5), (cx, cy + 4)], WHITE)
    elif key == "leonhart":
        P.disc(cx, cy, 3.5, C("#E8CFA0"))
        P.put(cx + 2, cy, eye)
        P.poly([(cx - 4, cy - 2), (cx + 4, cy - 2), (cx + 3, cy + 1), (cx - 3, cy + 1)], C("#E1AF45"))
        P.line(cx - 4, cy - 2, cx + 4, cy - 2, GOLD_L)
        P.line(cx - 3, cy + 2, cx + 3, cy + 2, GOLD_D)
        for hx, hy in ((cx - 3, cy - 4), (cx, cy - 5), (cx + 3, cy - 4)):
            P.put(hx, hy, GOLD_L)
        P.rect(cx - 2, cy - 3, cx - 1, cy - 2, RED)
    elif key == "brunor":
        P.disc(cx, cy, 3.8, BROWN_DARK)
        P.rect(cx + 1, cy + 2, cx + 3, cy + 3, BROWN_DARK)
        P.put(cx + 3, cy, eye)
        P.put(cx + 2, cy - 1, shade(BROWN_DARK, 1.25))
        P.line(cx + 1, cy + 2, cx + 3, cy + 2, shade(BROWN_DARK, 0.6))
        P.rect(cx - 4, cy - 3, cx + 3, cy - 2, C("#B87938"))
        P.rect(cx - 4, cy - 2, cx - 3, cy + 2, C("#805032"))
        P.put(cx - 3, cy - 1, GOLD)
        P.line(cx - 2, cy - 4, cx + 2, cy - 4, C("#EA8840"))
    elif key == "vithur":
        P.poly([(cx - 4, cy + 3), (cx - 4, cy - 3), (cx, cy - 5), (cx + 4, cy - 2), (cx + 4, cy + 1), (cx + 2, cy + 3)], EMERALD)
        P.poly([(cx - 3, cy - 2), (cx + 3, cy - 2), (cx + 3, cy + 1), (cx + 1, cy + 2), (cx - 3, cy + 2)], C("#0E1B15"))
        P.rect(cx + 1, cy - 1, cx + 3, cy, EMERALD_L)
        P.line(cx - 4, cy - 1, cx - 2, cy + 3, C("#9ACBA2"))
        P.put(cx + 2, cy - 1, WHITE)
    elif key == "carolyna":
        hair = C("#100C16")
        hair_l = C("#282032")
        sway = -1 if p["lean"] <= 0 else 1
        tail = (cx - 2 + sway, cy - 2)
        P.line(cx + 1, cy - 2, tail[0], tail[1], hair, 2)
        P.disc(tail[0], tail[1] + 1, 3.0, hair)
        P.line(tail[0] - 2, tail[1], tail[0] - 4, tail[1] + 2 + sway, hair)
        P.line(tail[0] - 1, tail[1] + 1, tail[0] - 4, tail[1] + 4 + sway, hair_l)
        P.disc(cx, cy, 3.6, C("#F0D2B8"))
        P.poly([(cx - 4, cy), (cx - 4, cy - 3), (cx - 1, cy - 5), (cx + 3, cy - 4), (cx + 4, cy - 1), (cx + 3, cy - 2), (cx, cy - 3), (cx - 3, cy - 1)], hair)
        P.rect(cx - 1, cy - 5, cx + 3, cy - 4, C("#FF6F91"))
        P.put(cx + 2, cy, eye)
        P.put(cx + 1, cy - 1, shade(C("#F0D2B8"), 0.85))
        P.put(cx - 2, cy + 1, C("#D98A96"))
        P.put(cx - 1, cy + 2, C("#D98A96"))
        P.put(cx + 3, cy + 1, C("#D98A96"))
        P.put(cx + 2, cy + 2, C("#D98A96"))
    else:
        P.disc(cx, cy, 3.6, C("#C79A76"))
        P.put(cx + 2, cy, eye)
        P.poly([(cx - 4, cy - 2), (cx + 4, cy - 2), (cx + 3, cy + 1), (cx - 3, cy + 1)], LEATHER)
        P.rect(cx, cy - 3, cx + 3, cy - 2, STEEL)
        P.rect(cx + 1, cy - 3, cx + 2, cy - 2, CYAN)
        P.line(cx - 4, cy + 2, cx + 3, cy + 2, WOOD_D)
        P.put(cx + 3, cy - 1, WOOD_D)
    if p["hurt"]:
        P.put(cx + 2, cy - 1, WHITE)
        P.put(cx + 3, cy, WHITE)
    if p["dead"]:
        P.put(cx + 2, cy - 1, INK)
        P.put(cx + 3, cy, INK)


def blade(P, x0, y0, angle, length, width, col, tip):
    a = math.radians(angle)
    dx, dy = math.cos(a), math.sin(a)
    px, py = -dy, dx
    pts = [
        (x0 + px * width, y0 + py * width),
        (x0 + dx * length + px * width * 0.6, y0 + dy * length + py * width * 0.6),
        (x0 + dx * (length + 2), y0 + dy * (length + 2)),
        (x0 + dx * length - px * width * 0.6, y0 + dy * length - py * width * 0.6),
        (x0 - px * width, y0 - py * width)
    ]
    P.poly(pts, col)
    P.line(x0 + px * width * 0.2, y0 + py * width * 0.2, x0 + dx * (length + 1), y0 + dy * (length + 1), tip)

def draw_weapon(P, spec, team, p, frame):
    key = spec["key"]
    hx, hy = p["hand"]
    hx += p["lean"]
    hy += p["bob"] + p["crouch"]
    if p["dead"]:
        hx, hy = 13, 19
    elif p["roll"]:
        hx, hy = 14, 18
    if key == "elyel":
        ang = {"idle0": -55, "idle1": -50, "run0": -35, "run1": -70, "run2": -28, "run3": -60,
               "jump": -85, "fall": 40, "atk0": -110, "atk1": -2, "atk2": 35, "cast0": -90, "cast1": -95,
               "block": -70, "hurt": -120}.get(frame, -55)
        if p["dead"] or p["roll"]:
            ang = 28
        blade(P, hx, hy, ang, 9 if frame != "atk2" else 7, 2, C("#373143"), PURPLE_L)
        P.line(hx - 3, hy + 1, hx + 3, hy - 1, GOLD_D, 2)
        P.rect(hx - 1, hy + 2, hx + 1, hy + 4, WOOD_D)
        if p["slash"]:
            P.line(18, 6, 22, 11, WHITE)
            P.line(19, 5, 22, 9, PURPLE_L)
    elif key == "yohann":
        topx = hx + (1 if p["glow"] else 0)
        P.line(hx, hy + 6, topx, 4, WOOD_D, 2)
        P.line(hx, hy + 6, topx + 1, 4, WOOD_L)
        P.poly([(topx - 2, 4), (topx + 1, 0), (topx + 4, 4), (topx + 1, 8)], ICE)
        P.poly([(topx - 1, 3), (topx + 1, 1), (topx + 3, 4), (topx + 1, 6)], CYAN)
        P.put(topx + 1, 3, WHITE)
        if p["glow"]:
            P.ring(topx + 1, 4, 4 if p["glow"] == 1 else 5, CYAN)
            for a in range(0, 360, 60):
                P.put(topx + 1 + math.cos(math.radians(a)) * 6, 4 + math.sin(math.radians(a)) * 6, WHITE)
            P.rect(hx - 1, hy + 5, hx + 1, hy + 6, GOLD)
    elif key == "pedragon":
        ang = {"idle0": -60, "idle1": -55, "run0": -40, "run1": -70, "run2": -30, "run3": -65,
               "jump": -85, "fall": 35, "atk0": -110, "atk1": -15, "atk2": 40, "cast0": -75, "cast1": -80,
               "block": -40, "hurt": -120}.get(frame, -60)
        if p["dead"] or p["roll"]:
            ang = 30
        ex = hx + math.cos(math.radians(ang)) * 6
        ey = hy + math.sin(math.radians(ang)) * 6
        P.line(hx, hy, ex, ey, WOOD_D, 2)
        P.poly([(ex - 3, ey - 3), (ex + 4, ey - 4), (ex + 5, ey + 2), (ex - 3, ey + 3)], STEEL)
        P.rect(ex - 2, ey - 2, ex + 3, ey + 1, STEEL_L)
        P.put(ex + 3, ey, team[0])
        if p["block"]:
            P.poly([(18, 8), (22, 10), (22, 18), (18, 20), (16, 14)], GOLD)
            P.poly([(18, 9), (21, 11), (21, 17), (18, 19), (17, 14)], WHITE)
            P.line(19, 11, 19, 17, team[0])
            P.put(19, 14, GOLD)
        else:
            P.poly([(6, 10), (10, 11), (9, 18), (6, 17)], shade(STEEL, 0.8))
            P.line(7, 12, 8, 16, GOLD)
        if p["glow"]:
            P.ring(hx + 2, hy - 2, 3, GOLD_L)
    elif key == "leonhart":
        ang = {"idle0": -50, "idle1": -45, "run0": -35, "run1": -65, "run2": -25, "run3": -55,
               "jump": -80, "fall": 38, "atk0": -105, "atk1": 0, "atk2": 32, "cast0": -85, "cast1": -90,
               "block": -65, "hurt": -115}.get(frame, -50)
        if p["dead"] or p["roll"]:
            ang = 30
        blade(P, hx, hy, ang, 8, 1, STEEL_L, GOLD_L)
        P.line(hx - 2, hy + 1, hx + 2, hy - 1, GOLD)
        P.rect(hx - 1, hy + 2, hx, hy + 4, RED)
        if p["slash"]:
            P.line(17, 7, 22, 12, WHITE)
            P.line(18, 6, 22, 10, GOLD_L)
        if p["block"]:
            P.poly([(17, 9), (21, 11), (20, 18), (17, 19)], RED)
            P.put(19, 14, team[1])
    elif key == "brunor":
        for side in (-1, 1):
            ax = hx + (2 if side > 0 else -6)
            ay = hy + (0 if side > 0 else 1)
            if p["dead"] or p["roll"]:
                ax, ay = 12 + side * 4, 19
            P.line(ax, ay, ax + side * 3, ay - 6, WOOD_D, 2)
            headx = ax + side * 3
            heady = ay - 6
            P.poly([(headx - 3, heady - 2), (headx + 2, heady - 3), (headx + 4, heady + 1), (headx - 2, heady + 3)], STEEL)
            P.line(headx - 2, heady - 1, headx + 2, heady, STEEL_L)
            P.put(headx + 2, heady, team[0])
        if p["slash"]:
            P.line(18, 5, 22, 10, WHITE)
            P.line(19, 4, 22, 8, C("#EA8840"))
    elif key == "vithur":
        for side in (-1, 1):
            ax = hx + (1 if side > 0 else -5)
            ay = hy + (1 if side > 0 else 0)
            if p["dead"] or p["roll"]:
                ax, ay = 12 + side * 3, 19
            tipx = ax + (5 if side > 0 else -4)
            tipy = ay - 7
            P.poly([(ax - 1, ay), (ax + 1, ay), (tipx + 1, tipy + 1), (tipx, tipy)], C("#9ACBA2"))
            P.line(ax, ay + 1, ax + (1 if side > 0 else -1), ay - 2, LEATHER)
            P.put(tipx, tipy + 1, WHITE)
        if p["glow"]:
            P.ring(hx + 2, hy - 2, 3, EMERALD_L)
        if p["slash"]:
            P.line(18, 7, 22, 11, WHITE)
    elif key == "carolyna":
        ang = {"idle0": -50, "idle1": -45, "run0": -30, "run1": -58, "run2": -25, "run3": -52,
               "jump": -78, "fall": 32, "atk0": -100, "atk1": -4, "atk2": 28, "cast0": -84, "cast1": -90,
               "block": -60, "hurt": -112}.get(frame, -50)
        if p["dead"] or p["roll"]:
            ang = 28
        a = math.radians(ang)
        dx, dy = math.cos(a), math.sin(a)
        px, py = -dy, dx
        tip = (hx + dx * 11, hy + dy * 11)
        tail = (hx - dx * 5, hy - dy * 5)
        P.line(tail[0], tail[1], hx + dx * 8, hy + dy * 8, WOOD_D, 2)
        P.line(tail[0] + px, tail[1] + py, hx + dx * 8 + px, hy + dy * 8 + py, WOOD_L)
        P.poly([(tip[0] + px * 2, tip[1] + py * 2),
                (tip[0] + dx * 3, tip[1] + dy * 3),
                (tip[0] - px * 2, tip[1] - py * 2),
                (hx + dx * 7 + px, hy + dy * 7 + py)], STEEL_L)
        P.line(tip[0], tip[1], tip[0] + dx * 3, tip[1] + dy * 3, WHITE)
        P.line(hx + dx * 6, hy + dy * 6, hx + dx * 8, hy + dy * 8, C("#FF6F91"), 2)
        P.put(hx + dx * 8 + px * 2, hy + dy * 8 + py * 2, C("#FF6F91"))
        P.put(hx + dx * 8 - px * 2, hy + dy * 8 - py * 2, C("#FF6F91"))
        P.rect(int(hx - 2), int(hy - 1), int(hx + 1), int(hy + 1), STEEL)
        if p["slash"]:
            P.line(18, 5, 22, 10, WHITE)
            P.line(19, 4, 22, 8, C("#FF6F91"))
        if p["glow"]:
            P.ring(int(tip[0]), int(tip[1]), 4, C("#FF6F91"))
    else:
        P.poly([(hx - 2, hy - 2), (hx + 4, hy - 3), (hx + 6, hy), (hx + 3, hy + 2), (hx - 2, hy + 1)], WOOD)
        P.line(hx + 1, hy - 2, hx + 5, hy + 2, STEEL_D)
        P.line(hx + 4, hy - 4, hx + 4, hy + 4, WOOD_D)
        P.poly([(hx + 5, hy - 5), (hx + 8, hy), (hx + 5, hy + 5), (hx + 6, hy)], STEEL_L)
        P.line(hx + 8, hy - 5, hx + 8, hy + 5, WHITE)
        P.rect(hx - 3, hy - 1, hx - 1, hy + 2, STEEL)
        P.put(hx - 2, hy, CYAN)
        if p["dead"] or p["roll"]:
            P.poly([(10, 20), (16, 19), (18, 22), (11, 22)], WOOD_D)
        if p["glow"]:
            P.ring(hx + 3, hy, 4, C("#C8BC89"))
        if p["slash"]:
            P.put(21, 8, WHITE)


def hero_frame(hid, team_idx, frame):
    spec = HEROES[hid]
    team = TEAMS[team_idx]
    p = hero_pose(frame)
    P = Pix(24, 24)
    draw_cape(P, spec, team, p)
    draw_legs(P, spec, team, p)
    draw_torso(P, spec, team, p)
    bx, by = p["off"][0] + p["lean"], p["off"][1] + p["bob"] + p["crouch"]
    if p["dead"]:
        bx, by = 6, 18
    elif p["roll"]:
        bx, by = 8, 18
    P.line(bx, by, bx - 2, by + 4, BROWN_MED if hid != 4 else BROWN_DARK, 2)
    P.put(bx - 2, by + 4, C("#B87938"))
    draw_head(P, spec, team, p)
    draw_weapon(P, spec, team, p, frame)
    if hid == 2 and not p["dead"]:
        for rx, ry in ((8, 13), (9, 14), (7, 15)):
            P.put(rx + p["lean"], ry + p["bob"] + p["crouch"], TATTOO)
        if p["glow"]:
            P.put(8 + p["lean"], 12 + p["bob"], GOLD)
    if hid == 4 and not p["dead"]:
        P.rect(7 + p["lean"], 12 + p["bob"], 9 + p["lean"], 15 + p["bob"], BROWN_DARK)
        P.line(7 + p["lean"], 13 + p["bob"], 9 + p["lean"], 14 + p["bob"], C("#B87938"))
    im = outline(P.im)
    if frame == "dead1":
        im = alpha_scale(im, 0.72)
    return im


def gen_heroes():
    sheet = Image.new("RGBA", (24 * 18, 24 * 32), (0, 0, 0, 0))
    for t in range(4):
        for hid in range(8):
            for i, frame in enumerate(HERO_FRAMES):
                sheet.paste(hero_frame(hid, t, frame), (i * 24, (t * 8 + hid) * 24))
    save(sheet, os.path.join(A, "sprites", "heroes.png"))


def unit_pose(frame):
    bob = -1 if frame in ("idle1", "walk1", "walk3") else 0
    step = {"walk0": (-2, 2), "walk1": (0, 1), "walk2": (2, -2), "walk3": (1, 0)}.get(frame, (0, 0))
    atk = {"atk0": -1, "atk1": 1, "atk2": 2}.get(frame, 0)
    return {"bob": bob, "step": step, "atk": atk, "hurt": frame == "hurt", "dead": frame == "dead"}


def draw_unit(P, uid, team, frame):
    main, light, dark = team
    p = unit_pose(frame)
    bob = p["bob"]
    la, lb = p["step"]
    if p["dead"]:
        P.poly([(5, 19), (18, 16), (27, 19), (27, 22), (6, 22)], shade(main, 0.6))
        P.rect(3, 20, 8, 22, WOOD_D)
        P.disc(9, 18, 2, C("#C79A76"))
        return
    if uid == 5:
        P.rect(6, 16 + bob, 26, 19 + bob, WOOD)
        P.rect(6, 16 + bob, 26, 16 + bob, WOOD_L)
        P.line(7, 17 + bob, 25, 17 + bob, WOOD_D)
        for wx in (10, 23):
            P.disc(wx, 21, 3, WOOD_D)
            P.ring(wx, 21, 2, STEEL_D)
        arm = {-1: 35, 0: 15, 1: -35, 2: -70}.get(p["atk"], 15)
        a = math.radians(180 + arm)
        ex, ey = 16 + math.cos(a) * 12, 15 + math.sin(a) * 12
        P.line(16, 15 + bob, ex, ey, WOOD_L, 2)
        P.disc(ex, ey - 1, 2, C("#8A827C"))
        P.rect(14, 11 + bob, 18, 15 + bob, WOOD_D)
        P.rect(4, 12 + bob, 6, 18 + bob, main)
        P.poly([(6, 12 + bob), (10, 13 + bob), (6, 15 + bob)], light)
        return
    if uid == 3:
        hy = bob
        P.ellipse(15, 15 + hy, 8, 4, C("#B9A89A"))
        P.poly([(21, 12 + hy), (25, 8 + hy), (28, 9 + hy), (26, 14 + hy)], C("#C7B6A6"))
        P.poly([(19, 8 + hy), (22, 6 + hy), (23, 9 + hy)], C("#5A3E32"))
        P.put(26, 10 + hy, INK)
        for k, lx in enumerate((9, 13, 19, 23)):
            off = la if k % 2 else lb
            P.rect(lx + off // 2, 18 + hy, lx + 1 + off // 2, 23, C("#A08F82"))
        P.poly([(12, 11 + hy), (20, 11 + hy), (22, 15 + hy), (11, 15 + hy)], main)
        P.poly([(14, 5 + hy), (19, 5 + hy), (20, 11 + hy), (13, 11 + hy)], STEEL)
        P.disc(16, 4 + hy, 2.6, STEEL_L)
        P.rect(15, 2 + hy, 18, 2 + hy, main)
        ang = {-1: -110, 0: 20, 1: -10, 2: 45}.get(p["atk"], 20)
        P.line(19, 8 + hy, 19 + math.cos(math.radians(ang)) * 9, 8 + hy + math.sin(math.radians(ang)) * 9, STEEL_L, 2)
        return
    legc = {0: STEEL_D, 1: LEATHER, 2: STEEL_D, 4: C("#E5DFC8")}[uid]
    P.poly([(14 + la // 2, 17), (16 + la // 2, 17), (16 + la // 2, 22), (13 + la // 2, 22)], shade(legc, 0.82))
    P.poly([(17 + lb // 2, 17), (19 + lb // 2, 17), (20 + lb // 2, 22), (17 + lb // 2, 22)], legc)
    P.rect(13 + la // 2, 22, 16 + la // 2, 23, WOOD_D)
    P.rect(17 + lb // 2, 22, 20 + lb // 2, 23, WOOD_D)
    if uid == 0:
        P.poly([(13, 10 + bob), (19, 10 + bob), (20, 17 + bob), (12, 17 + bob)], STEEL)
        P.rect(15, 11 + bob, 17, 17 + bob, main)
        P.rect(12, 16 + bob, 20, 17 + bob, LEATHER)
        P.put(16, 16 + bob, GOLD)
        P.poly([(11, 9 + bob), (17, 8 + bob), (17, 11 + bob), (11, 12 + bob)], STEEL_L)
        P.disc(16, 6 + bob, 3, C("#C79A76"))
        P.put(18, 6 + bob, INK)
        P.rect(13, 3 + bob, 19, 4 + bob, STEEL)
        ang = {-1: -100, 0: 25, 1: -10, 2: 50}.get(p["atk"], 25)
        P.line(20, 12 + bob, 20 + math.cos(math.radians(ang)) * 8, 12 + bob + math.sin(math.radians(ang)) * 8, STEEL_L, 2)
        P.poly([(9, 11 + bob), (14, 12 + bob), (13, 18 + bob), (9, 17 + bob)], main)
        P.line(11, 13 + bob, 11, 16 + bob, light)
    elif uid == 1:
        P.poly([(13, 10 + bob), (19, 10 + bob), (19, 17 + bob), (12, 17 + bob)], C("#3E5E45"))
        P.rect(14, 11 + bob, 17, 17 + bob, main)
        P.line(14, 11 + bob, 18, 16 + bob, LEATHER)
        P.disc(16, 6 + bob, 3, C("#C79A76"))
        P.disc(15, 5 + bob, 3.4, shade(C("#3E5E45"), 1.1))
        P.put(18, 6 + bob, INK)
        P.rect(10, 10 + bob, 12, 16 + bob, LEATHER)
        for k in range(3):
            P.line(10 + k, 10 + bob, 10 + k, 7 + bob, WHITE)
        for t in range(-6, 7):
            P.put(22 + 2.5 - abs(t) * 0.4, 12 + bob + t, WOOD_L)
        P.line(22, 6 + bob, 22, 18 + bob, WOOD)
        if p["atk"] >= 0:
            P.line(19, 12 + bob, 28, 12 + bob, WOOD_D)
    elif uid == 2:
        P.poly([(13, 10 + bob), (19, 10 + bob), (20, 17 + bob), (12, 17 + bob)], STEEL_D)
        P.rect(14, 11 + bob, 17, 17 + bob, main)
        P.rect(12, 16 + bob, 20, 17 + bob, GOLD_D)
        P.disc(16, 6 + bob, 3, C("#C79A76"))
        P.poly([(13, 4 + bob), (19, 4 + bob), (18, 7 + bob), (14, 7 + bob)], STEEL)
        P.line(16, 3 + bob, 14, 0 + bob, RED)
        P.put(18, 6 + bob, INK)
        sp = {-1: -3, 0: 0, 1: 4, 2: 7}.get(p["atk"], 0)
        P.line(8 + sp, 12 + bob, 29 + sp, 12 + bob, WOOD_D)
        P.poly([(29 + sp, 10 + bob), (29 + sp, 14 + bob), (31 + sp, 12 + bob)], STEEL_L)
        P.poly([(9, 10 + bob), (14, 11 + bob), (13, 18 + bob), (9, 17 + bob)], main)
        P.line(11, 13 + bob, 11, 16 + bob, light)
    else:
        P.poly([(13, 10 + bob), (19, 10 + bob), (21, 18 + bob), (11, 18 + bob)], C("#E5DFC8"))
        P.rect(15, 11 + bob, 17, 18 + bob, main)
        P.line(14, 14 + bob, 19, 14 + bob, shade(C("#E5DFC8"), 0.75))
        P.disc(16, 6 + bob, 3, C("#C79A76"))
        P.rect(13, 4 + bob, 19, 5 + bob, C("#D8C98A"))
        P.put(18, 6 + bob, INK)
        P.line(20, 6 + bob, 20, 18 + bob, WOOD_D)
        P.disc(20, 5 + bob, 2, GOLD)
        P.put(20, 4 + bob, C("#9BE285"))
        P.put(15, 14 + bob, C("#42966C"))
        P.put(16, 13 + bob, C("#9BE285"))
        P.put(17, 14 + bob, C("#42966C"))
    if p["hurt"]:
        P.put(18, 6 + bob, WHITE)
        P.line(12, 10 + bob, 9, 8 + bob, WHITE)


# ---------------------------------------------------------------- boss neutro: Colosso de Basalto
# Golem original de rocha vulcanica com rachaduras de magma (sem referencia a personagens de outros
# jogos). Folha 6 x 48x56, virado para a direita, pes na base: idle0, idle1, windup, slam, punch, dormant.
BOSS_FRAMES = ["idle0", "idle1", "windup", "slam", "punch", "dormant"]
BASALT = C("#3B3542")
BASALT_L = C("#625A6C")
BASALT_D = C("#221D28")
MAGMA = C("#F2672A")
MAGMA_L = C("#FFC45C")
MAGMA_D = C("#8E2A1C")


def boss_frame(frame):
    P = Pix(48, 56)
    dormant = frame == "dormant"
    bob = 1 if frame == "idle1" else 0
    crouch = {"slam": 7, "dormant": 14, "windup": -1}.get(frame, 0)
    glow = MAGMA_L if frame in ("windup", "slam", "punch") else MAGMA
    if dormant:
        glow = MAGMA_D
    cx = 23
    top = 8 + bob + crouch          # topo dos ombros
    base = 55
    # pernas grossas
    for lx in (cx - 8, cx + 5):
        P.rect(lx, top + 26, lx + 5, base, BASALT_D)
        P.rect(lx + 1, top + 26, lx + 4, base - 2, BASALT)
        P.rect(lx - 1, base - 3, lx + 6, base, BASALT_D)
    # tronco em blocos facetados
    P.poly([(cx - 13, top + 4), (cx + 13, top + 4), (cx + 10, top + 28), (cx - 10, top + 28)], BASALT)
    P.poly([(cx - 13, top + 4), (cx - 2, top + 4), (cx - 5, top + 28), (cx - 10, top + 28)], BASALT_L)
    P.rect(cx - 10, top + 25, cx + 10, top + 29, BASALT_D)
    # nucleo de magma e rachaduras
    P.disc(cx + 1, top + 14, 4, MAGMA_D)
    P.disc(cx + 1, top + 14, 3, glow)
    if not dormant:
        P.put(cx + 1, top + 13, WHITE)
    for (x0, y0, x1, y1) in ((cx + 1, top + 17, cx - 4, top + 26), (cx + 4, top + 12, cx + 9, top + 6),
                             (cx - 2, top + 11, cx - 9, top + 8), (cx + 3, top + 18, cx + 7, top + 25)):
        P.line(x0, y0, x1, y1, glow)
    # cabeca pequena entre os ombros
    hy = top - 6
    P.rect(cx - 5, hy, cx + 6, hy + 8, BASALT)
    P.rect(cx - 5, hy, cx - 1, hy + 8, BASALT_L)
    P.rect(cx - 6, hy + 6, cx + 7, hy + 9, BASALT_D)
    if not dormant:
        P.rect(cx + 1, hy + 3, cx + 2, hy + 4, MAGMA_L)
        P.rect(cx + 4, hy + 3, cx + 5, hy + 4, MAGMA_L)
    # ombreiras de rocha com cristais
    for sx, sgn in ((cx - 15, -1), (cx + 11, 1)):
        P.rect(sx, top, sx + 7, top + 8, BASALT_L if sgn < 0 else BASALT)
        P.rect(sx, top + 6, sx + 7, top + 9, BASALT_D)
        P.line(sx + 3, top, sx + 2 + sgn, top - 4, C("#9A7FB8"))
    # bracos: tras (esquerda) e frente (direita) conforme a pose
    def arm(sx, sy, ex, ey, fist):
        P.line(sx, sy, ex, ey, BASALT_D, 6)
        P.line(sx, sy, ex, ey, BASALT, 4)
        P.disc(ex, ey, fist, BASALT_D)
        P.disc(ex - 1, ey - 1, fist - 2, BASALT_L)
        P.put(ex, ey, glow)
    if frame == "windup":
        arm(cx - 12, top + 4, cx - 16, top - 12, 5)
        arm(cx + 14, top + 4, cx + 18, top - 12, 5)
    elif frame == "slam":
        arm(cx - 12, top + 5, cx - 18, base - 4, 5)
        arm(cx + 14, top + 5, cx + 19, base - 4, 5)
        for k in range(6):
            P.put(cx - 22 + k * 9, base - (k % 2), MAGMA_L)
    elif frame == "punch":
        arm(cx - 12, top + 5, cx - 16, top + 22, 5)
        arm(cx + 13, top + 6, cx + 22, top + 8, 6)
    elif dormant:
        arm(cx - 12, top + 4, cx - 15, base - 3, 5)
        arm(cx + 14, top + 4, cx + 17, base - 3, 5)
    else:
        arm(cx - 12, top + 5, cx - 15, top + 24 + bob, 5)
        arm(cx + 14, top + 5, cx + 17, top + 24 + bob, 5)
    im = outline(P.im)
    if dormant:
        im = alpha_scale(im, 0.9)
    return im


def gen_boss():
    sheet = Image.new("RGBA", (48 * len(BOSS_FRAMES), 56), (0, 0, 0, 0))
    for i, f in enumerate(BOSS_FRAMES):
        sheet.paste(boss_frame(f), (i * 48, 0))
    save(sheet, os.path.join(A, "sprites", "boss.png"))


def gen_units():
    sheet = Image.new("RGBA", (32 * 11, 24 * 24), (0, 0, 0, 0))
    for t in range(4):
        for uid in range(6):
            for i, frame in enumerate(UNIT_FRAMES):
                P = Pix(32, 24)
                draw_unit(P, uid, TEAMS[t], frame)
                sheet.paste(outline(P.im), (i * 32, (t * 6 + uid) * 24))
    save(sheet, os.path.join(A, "sprites", "units.png"))

def structure_base(P, st, team):
    main, light, dark = team
    stone = C("#8890A0")
    stone_l = C("#B7BDC8")
    stone_d = C("#545B70")
    B = 63
    if st in (0, 11):
        iron = st == 11
        w = 14
        x0 = 24 - w // 2
        material = stone_d if iron else stone
        P.rect(x0 - 5, B - 50, x0 + w + 4, B - 46, stone)
        for x in range(x0 - 5, x0 + w + 5, 4):
            P.rect(x, B - 54, x + 1, B - 50, stone_l)
        P.rect(x0 - 4, B - 46, x0 + w + 3, B, material)
        P.rect(x0 - 5, B - 48, x0 - 4, B, stone_l)
        P.rect(x0 + w + 3, B - 48, x0 + w + 4, B, stone_d)
        P.poly([(x0, B - 9), (x0, B - 22), (24, B - 34), (x0 + w, B - 22), (x0 + w, B - 9)], C("#3A2B24"))
        for x in range(x0 + 1, x0 + w, 3):
            P.vline(x, B - 24, B - 3, WOOD if not iron else STEEL_D)
        for y in (B - 33, B - 22, B - 11):
            P.hline(x0, x0 + w - 1, y, GOLD_D if not iron else STEEL)
        P.poly([(x0 + 2, B - 37), (x0 + w - 2, B - 37), (24, B - 30)], main)
        P.put(24, B - 35, light)
        P.line(x0 - 5, B - 46, x0 + w + 4, B - 46, dark)
        for yy in (B - 43, B - 40):
            for xx in range(x0 - 4, x0 + w + 4, 4):
                P.put(xx, yy, stone_l)
        if iron:
            P.ring(24, B - 36, 3, STEEL_L)
            P.line(17, B - 50, 31, B - 50, main)
    elif st == 1:
        P.poly([(12, 63), (17, 52), (31, 52), (36, 63)], stone_d)
        P.rect(15, 50, 33, 53, stone_l)
        P.rect(18, 53, 30, 62, stone)
        P.poly([(24, 19), (18, 33), (24, 46), (30, 33)], main)
        P.poly([(24, 19), (18, 33), (24, 33)], light)
        P.poly([(24, 46), (30, 33), (24, 33)], dark)
        P.line(24, 22, 24, 43, WHITE)
        P.ring(24, 33, 6, C("#4A3A6A"))
        for a in range(0, 360, 60):
            P.put(24 + math.cos(math.radians(a)) * 8, 33 + math.sin(math.radians(a)) * 8, light)
        for x in (15, 33):
            P.rect(x - 1, 48, x + 1, 63, stone_d)
            P.put(x, 49, main)
    elif st == 2:
        x0 = 16
        P.rect(x0, B - 22, x0 + 16, B, stone)
        P.rect(x0, B - 22, x0 + 16, B - 20, stone_l)
        for x in range(x0, x0 + 17, 4):
            P.rect(x, B - 26, x + 2, B - 22, stone_l)
        for y in range(B - 18, B, 6):
            P.hline(x0 + 1, x0 + 15, y, stone_d)
        P.rect(21, B - 15, 27, B - 8, C("#25202E"))
        P.poly([(21, B - 8), (27, B - 8), (24, B - 12)], C("#25202E"))
        P.rect(22, B - 14, 26, B - 9, dark)
        P.put(24, B - 11, main)
        P.rect(18, B - 22, 21, B - 19, C("#5F6B74"))
        P.put(19, B - 20, light)
        P.line(19, B - 27, 19, B - 33, WOOD_D)
        P.poly([(20, B - 33), (26, B - 31), (20, B - 29)], main)
        P.line(19, B - 33, 25, B - 31, light)
    elif st == 3:
        P.line(18, B, 23, B - 12, WOOD_D)
        P.line(29, B, 25, B - 12, WOOD)
        P.line(23, B, 24, B - 12, WOOD_L)
        P.rect(18, B - 17, 29, B - 12, WOOD_L)
        P.rect(18, B - 17, 29, B - 16, WOOD)
        P.line(16, B - 16, 30, B - 16, STEEL_D)
        P.poly([(21, B - 21), (27, B - 21), (27, B - 18), (21, B - 18)], main)
        P.line(23, B - 21, 23, B - 25, WOOD_D)
        P.poly([(24, B - 25), (29, B - 23), (24, B - 22)], light)
        P.rect(19, B - 7, 27, B - 5, LEATHER)
    elif st == 4:
        for x in (14, 19, 24, 29, 34):
            P.poly([(x - 3, B), (x + 2, B), (x + 1, B - 18), (x - 1, B - 21)], WOOD)
            P.line(x - 1, B - 17, x, B - 3, WOOD_L)
            P.put(x, B - 20, STEEL_L)
        P.rect(12, B - 9, 36, B - 7, WOOD_D)
        P.rect(12, B - 9, 36, B - 8, WOOD_L)
        P.poly([(21, B - 16), (27, B - 16), (27, B - 10), (21, B - 10)], main)
        P.line(24, B - 15, 24, B - 11, light)
        P.line(18, B - 7, 18, B, STEEL_D)
    elif st in (5, 6):
        magic = st == 6
        col = stone if magic else WOOD
        P.rect(17, B - 40, 31, B, col)
        if magic:
            for y in range(B - 38, B, 7):
                P.hline(17, 31, y, stone_d)
            P.rect(18, B - 40, 30, B - 36, stone_l)
        else:
            for y in range(B - 37, B, 6):
                P.hline(17, 31, y, WOOD_D)
            P.rect(17, B - 42, 31, B - 38, WOOD_L)
        P.poly([(15, B - 42), (33, B - 42), (33, B - 46), (15, B - 46)], shade(col, 1.15))
        for x in (15, 19, 23, 27, 31):
            P.rect(x, B - 50, x + 1, B - 46, shade(col, 1.1))
        P.rect(21, B - 34, 27, B - 27, C("#211D29"))
        if magic:
            P.poly([(24, B - 61), (19, B - 52), (24, B - 44), (29, B - 52)], main)
            P.poly([(24, B - 61), (19, B - 52), (24, B - 52)], light)
            P.ring(24, B - 52, 4, light)
        else:
            P.line(24, B - 46, 24, B - 54, WOOD_D)
            P.poly([(25, B - 54), (31, B - 52), (25, B - 50)], main)
        P.rect(16, B - 5, 32, B - 2, shade(col, 0.7))
        P.put(20, B - 12, main)
        P.put(28, B - 12, main)
    elif st == 7:
        P.rect(9, B - 9, 39, B - 5, WOOD)
        P.rect(9, B - 9, 39, B - 8, WOOD_L)
        P.line(10, B - 5, 38, B - 5, WOOD_D)
        for wx in (14, 34):
            P.disc(wx, B - 3, 3, WOOD_D)
            P.ring(wx, B - 3, 2, STEEL_D)
            P.put(wx, B - 3, STEEL_L)
        P.rect(21, B - 18, 27, B - 9, WOOD_D)
        P.line(24, B - 16, 39, B - 26, WOOD_L, 2)
        P.disc(39, B - 27, 3, C("#7E746C"))
        P.put(38, B - 28, C("#B7BDC8"))
        P.rect(9, B - 14, 13, B - 9, main)
        P.poly([(10, B - 13), (12, B - 13), (11, B - 11)], light)
        P.line(31, B - 24, 39, B - 26, LEATHER)
    elif st == 8:
        P.line(13, B, 23, B - 11, WOOD_D, 2)
        P.line(35, B, 25, B - 11, WOOD)
        P.rect(11, B - 14, 37, B - 11, WOOD_L)
        P.rect(11, B - 14, 37, B - 13, WOOD)
        P.line(20, B - 19, 20, B - 6, WOOD_D)
        P.poly([(20, B - 20), (28, B - 14), (20, B - 8)], STEEL_L)
        P.line(20, B - 18, 28, B - 14, WHITE)
        P.line(20, B - 8, 28, B - 14, WHITE)
        P.line(20, B - 19, 37, B - 12, LEATHER)
        P.rect(21, B - 10, 25, B - 6, main)
        P.put(23, B - 8, light)
    elif st == 9:
        P.poly([(13, B), (17, B - 8), (31, B - 8), (35, B)], stone_d)
        P.rect(16, B - 10, 32, B - 7, stone_l)
        P.rect(20, B - 21, 28, B - 9, stone)
        P.rect(21, B - 20, 27, B - 11, C("#7FBFC7"))
        P.disc(24, B - 26, 5, GOLD)
        P.ring(24, B - 26, 3, C("#9BE285"))
        P.put(24, B - 26, WHITE)
        for a in range(0, 360, 90):
            P.put(24 + math.cos(math.radians(a)) * 6, B - 26 + math.sin(math.radians(a)) * 6, light)
        P.rect(14, B - 11, 16, B - 8, main)
        P.rect(32, B - 11, 34, B - 8, main)
        P.line(24, B - 31, 24, B - 35, GOLD)
    else:
        P.rect(7, B - 22, 41, B, WOOD)
        for y in range(B - 19, B, 5):
            P.hline(7, 41, y, WOOD_D)
        P.poly([(4, B - 22), (44, B - 22), (40, B - 28), (8, B - 28)], main)
        P.poly([(9, B - 28), (39, B - 28), (36, B - 32), (12, B - 32)], light)
        P.rect(19, B - 12, 29, B, C("#3A2B24"))
        P.line(19, B - 12, 29, B, WOOD_D)
        P.line(29, B - 12, 19, B, WOOD_D)
        P.line(36, B - 32, 36, B - 42, WOOD_D)
        P.poly([(37, B - 42), (43, B - 39), (37, B - 36)], main)
        P.line(37, B - 42, 42, B - 39, light)
        for x in (11, 15, 32, 37):
            P.rect(x, B - 19, x + 2, B - 16, C("#6F8194"))
            P.put(x + 1, B - 18, WHITE)
        P.line(9, B, 39, B, WOOD_D)


def struct_state(im, st, state, team):
    if state == 0:
        return im
    if state == 1:
        r, g, b, a = im.split()
        ghost = Image.merge("RGBA", (r, g, b, a.point(lambda v: int(v * 0.34))))
        out = Image.new("RGBA", (48, 64), (0, 0, 0, 0))
        out.alpha_composite(ghost)
        Q = Pix(48, 64)
        Q.im = out
        Q.px = out.load()
        x0, y0, x1, y1 = im.getbbox() or (8, 20, 40, 63)
        for x in range(max(0, x0 - 1), min(48, x1 + 2), 6):
            Q.line(x, y1 - 1, x, y0, WOOD_L)
        for y in range(y1 - 1, y0 - 1, -8):
            Q.line(x0, y, x1 - 1, y, WOOD)
            Q.line(x0, y, min(x1 - 1, x0 + 8), y - 7, WOOD_D)
        Q.rect(x0, y1 - 1, x1 - 1, y1, WOOD_D)
        Q.poly([(x0 + 2, y1 - 1), (x1 - 3, y1 - 1), (x1 - 6, y1 - 7), (x0 + 5, y1 - 7)], team[0])
        return outline(Q.im)
    out = im.copy()
    px = out.load()
    for y in range(64):
        for x in range(48):
            if px[x, y][3]:
                px[x, y] = (int(px[x, y][0] * 0.68), int(px[x, y][1] * 0.63), int(px[x, y][2] * 0.66), px[x, y][3])
    Q = Pix(48, 64)
    Q.im = out
    Q.px = px
    for crack in (((14, 26), (17, 31), (15, 36), (19, 41)), ((32, 20), (29, 27), (31, 32), (27, 38)), ((22, 44), (24, 49), (21, 54), (25, 59))):
        for i in range(len(crack) - 1):
            Q.line(crack[i][0], crack[i][1], crack[i + 1][0], crack[i + 1][1], INK)
    for x, y in ((17, 22), (34, 42), (12, 51)):
        Q.disc(x, y, 2, INK)
        Q.put(x, y - 1, shade(STEEL_D, 0.8))
    for x, y in ((30, 8), (35, 12), (28, 4)):
        Q.put(x, y, C("#6B6B78"))
        Q.put(x + 1, y - 1, C("#8E8E9A"))
    return out


def gen_structures():
    sheet = Image.new("RGBA", (48 * 12, 64 * 12), (0, 0, 0, 0))
    for t in range(4):
        for st in range(12):
            P = Pix(48, 64)
            structure_base(P, st, TEAMS[t])
            base = outline(P.im)
            for state in range(3):
                sheet.paste(struct_state(base, st, state, TEAMS[t]), (st * 48, (t * 3 + state) * 64))
    save(sheet, os.path.join(A, "sprites", "structures.png"))


THEME_TILES = {
    "valley": {"dirt": C("#8E6040"), "dirt_d": C("#5E3E2E"), "grass": C("#5F9E4E"), "grass_l": C("#8ACB62"),
               "stone": C("#9AA0AA"), "stone_d": C("#626A78"), "rock": C("#7C7886"), "wood": WOOD,
               "wood_l": WOOD_L, "wood_d": WOOD_D, "accent": C("#D8B45E")},
    "forest": {"dirt": C("#46382E"), "dirt_d": C("#2A231F"), "grass": C("#35684A"), "grass_l": C("#599272"),
               "stone": C("#68727C"), "stone_d": C("#3C4854"), "rock": C("#4E5360"), "wood": C("#5B4534"),
               "wood_l": C("#856248"), "wood_d": C("#34271F"), "accent": C("#7FD3A6")},
    "ruins": {"dirt": C("#8E7552"), "dirt_d": C("#5A4935"), "grass": C("#9B9457"), "grass_l": C("#C6BB72"),
              "stone": C("#A6B4C2"), "stone_d": C("#647584"), "rock": C("#7D8C9C"), "wood": C("#6C4A35"),
              "wood_l": C("#98704B"), "wood_d": C("#403026"), "accent": C("#C07854")}
}


def y_var(x, row):
    return ((x * 7 + row * 11) % 5) < 2


def tile_cell(theme, kind, row):
    th = THEME_TILES[theme]
    P = Pix(16, 16)
    if kind.startswith("dirt"):
        P.rect(0, 0, 15, 15, th["dirt"])
        for y in range(2, 16, 3):
            for x in range((y // 3) % 3, 16, 4):
                P.put(x, y, th["dirt_d"])
        for x, y, r in ((2, 6, 2), (9, 11, 2), (13, 4, 1)):
            P.disc(x, y, r, shade(th["dirt"], 1.12))
            P.put(x - 1, y - 1, th["dirt_d"])
        if theme == "forest":
            for x in (1, 5, 10, 14):
                P.line(x, 15, x + 1, 9 + (x % 3), th["grass_l"])
        if kind == "dirt_top":
            for x in range(16):
                h = 3 + (1 if x % 5 in (0, 1) else 0)
                P.rect(x, 0, x, h - 1, th["grass"] if y_var(x, row) else th["grass_l"])
                P.put(x, h, shade(th["grass"], 0.7))
            P.hline(0, 15, 0, th["grass_l"])
            for x in (2, 7, 12):
                P.line(x, 1, x - 1, 4, th["grass_l"])
    elif kind.startswith("stone"):
        P.rect(0, 0, 15, 15, th["stone"])
        P.hline(0, 15, 0, th["stone_d"])
        P.hline(0, 15, 8, th["stone_d"])
        P.vline(0, 0, 7, th["stone_d"])
        P.vline(8, 0, 7, th["stone_d"])
        P.vline(4, 8, 15, th["stone_d"])
        P.vline(12, 8, 15, th["stone_d"])
        for x in range(1, 16, 3):
            P.put(x, 4 + (x % 2), shade(th["stone"], 1.15))
            P.put(x, 12 + (x % 3 == 0), shade(th["stone"], 0.82))
        if theme == "ruins":
            P.line(3, 5, 6, 7, th["stone_d"])
            P.line(10, 11, 13, 9, th["stone_d"])
        if kind == "stone_top":
            P.rect(0, 0, 15, 2, shade(th["stone"], 1.2))
            P.hline(0, 15, 2, th["stone_d"])
            for x in (1, 6, 11):
                P.put(x, 0, WHITE)
    elif kind.startswith("rock"):
        P.rect(0, 0, 15, 15, th["rock"])
        for x, y in ((2, 3), (8, 2), (13, 6), (5, 10), (11, 13)):
            P.poly([(x - 2, y + 1), (x - 1, y - 2), (x + 2, y - 1), (x + 2, y + 2)], shade(th["rock"], 0.75))
            P.put(x - 1, y - 1, shade(th["rock"], 1.2))
        if theme == "forest":
            for x in (1, 9):
                P.line(x, 15, x + 2, 8, C("#599272"))
        if kind == "rock_top":
            P.rect(0, 0, 15, 2, shade(th["rock"], 1.3))
            P.hline(0, 15, 3, shade(th["rock"], 0.6))
            for x in (3, 8, 13):
                P.put(x, 1, WHITE)
    elif kind.startswith("wood"):
        P.rect(0, 0, 15, 15, th["wood"])
        for y in (3, 7, 11, 15):
            P.hline(0, 15, y, th["wood_d"])
        for x in (2, 10):
            P.vline(x, 4, 6, th["wood_l"])
            P.vline(x + 4, 12, 14, th["wood_l"])
        for x in (5, 13):
            P.disc(x, 9, 1, th["wood_d"])
        if theme == "ruins":
            P.line(3, 5, 5, 4, th["accent"])
        if kind == "wood_top":
            P.rect(0, 0, 15, 2, th["wood_l"])
            P.hline(0, 15, 2, th["wood_d"])
            for x in (3, 11):
                P.put(x, 1, WHITE)
    elif kind == "platform":
        P.rect(0, 1, 15, 4, th["wood"])
        P.rect(0, 0, 15, 0, th["wood_l"])
        P.hline(0, 15, 4, th["wood_d"])
        for x in range(1, 16, 4):
            P.put(x, 2, th["wood_d"])
        P.line(2, 5, 5, 10, th["wood_d"])
        P.line(13, 5, 10, 10, th["wood_d"])
        P.rect(5, 7, 10, 8, th["accent"])
        P.put(7, 7, WHITE)
        P.put(8, 8, WHITE)
    else:
        for x in range(0, 16, 4):
            P.rect(x, 0, x + 3, 3, th["wood_l"] if x % 8 == 0 else th["wood"])
            P.put(x + 1, 1, th["wood_d"])
        P.hline(0, 15, 4, th["wood_d"])
        P.hline(0, 15, 7, th["accent"])
        for x in (0, 8, 15):
            P.line(x, 4, x, 9, th["wood_d"])
        for x in (3, 11):
            P.put(x, 6, WHITE)
    return P.im


def gen_tiles():
    sheet = Image.new("RGBA", (160, 48), (0, 0, 0, 0))
    for r, theme in enumerate(THEMES):
        for c, kind in enumerate(TILE_KINDS):
            sheet.paste(tile_cell(theme, kind, r), (c * 16, r * 16))
    save(sheet, os.path.join(A, "tilesets", "tiles.png"))

BG_PAL = {
    "valley": {"sky0": C("#3F4A69"), "sky1": C("#8E6A73"), "sky2": C("#E6B268"), "sun": C("#FFE2A0"),
               "far": C("#5C627C"), "mid": C("#4A5A58"), "near": C("#2F4238"), "detail": C("#6D8C5A"), "stone": C("#8B856F")},
    "forest": {"sky0": C("#101C33"), "sky1": C("#1E3D4B"), "sky2": C("#3C5E5D"), "sun": C("#C8E8C8"),
               "far": C("#234754"), "mid": C("#183E36"), "near": C("#0E2A24"), "detail": C("#62D2A6"), "stone": C("#4C5E68")},
    "ruins": {"sky0": C("#3A2440"), "sky1": C("#8A4448"), "sky2": C("#C98D64"), "sun": C("#EED9A0"),
              "far": C("#6E6478"), "mid": C("#56566C"), "near": C("#353348"), "detail": C("#C07854"), "stone": C("#8A9CAC")}
}


def banded_sky(P, theme):
    pal = BG_PAL[theme]
    bands = [pal["sky0"], mix(pal["sky0"], pal["sky1"], 0.45), pal["sky1"], mix(pal["sky1"], pal["sky2"], 0.55), pal["sky2"]]
    for y in range(240):
        idx = min(len(bands) - 1, y // 48)
        col = bands[idx]
        P.hline(0, 319, y, col)
        if y % 12 in (3, 7):
            for x in range(0, 320, 4):
                if (x // 4 + y // 3) % 3:
                    P.put(x + (y // 12) % 3, y, shade(col, 1.08))
    if theme == "valley":
        for r, col in ((22, C("#FFF0BA")), (17, pal["sun"]), (12, C("#F6C878"))):
            P.disc(250, 58, r, col)
        for x in range(232, 270, 6):
            P.line(x, 58, x + 6, 58, shade(pal["sun"], 0.92))
    elif theme == "forest":
        for x in range(24, 320, 47):
            P.disc(x, 38, 5, C("#D9F2D0"))
            P.disc(x + 1, 37, 2, WHITE)
    else:
        for r, col in ((20, C("#F2D9A6")), (15, pal["sun"])):
            P.disc(86, 96, r, col)
        for x in range(74, 100, 5):
            P.line(x, 96, x + 3, 96, shade(pal["sun"], 0.9))


def mountain(P, x, base, height, width, col, facet, snow=None):
    pts = [(x - width, base), (x - width // 2, base - height // 3), (x - width // 3, base - height * 2 // 3),
           (x, base - height), (x + width // 3, base - height * 3 // 4), (x + width // 2, base - height // 4), (x + width, base)]
    P.poly(pts, col)
    P.poly([(x, base - height), (x + width // 3, base - height * 3 // 4), (x + width // 2, base - height // 4),
            (x + width // 4, base - height // 3)], facet)
    P.line(x - width // 2, base - height // 3, x, base - height, shade(col, 1.2))
    if snow:
        P.poly([(x - 4, base - height + 5), (x, base - height), (x + 5, base - height + 7), (x + 2, base - height + 5),
                (x, base - height + 7), (x - 2, base - height + 5)], snow)


def castle_far(P, x, base, col, flag_col):
    P.rect(x - 10, base - 22, x + 10, base, col)
    for xx in range(x - 11, x + 12, 4):
        P.rect(xx, base - 26, xx + 2, base - 22, col)
    P.rect(x - 15, base - 32, x - 7, base, shade(col, 0.88))
    P.rect(x + 7, base - 32, x + 15, base, shade(col, 0.88))
    for xx in (x - 15, x - 11, x + 7, x + 11):
        P.rect(xx, base - 35, xx + 2, base - 32, flag_col)
    P.poly([(x - 3, base), (x - 3, base - 11), (x, base - 15), (x + 3, base - 11), (x + 3, base)], shade(col, 0.6))
    for xx in (x - 5, x + 4):
        P.rect(xx, base - 18, xx + 1, base - 14, flag_col)
    P.line(x, base - 35, x, base - 44, col)
    P.poly([(x + 1, base - 44), (x + 8, base - 41), (x + 1, base - 38)], flag_col)


def tree_far(P, x, base, h, col, light=None):
    P.rect(x - 1, base - h // 3, x + 1, base, shade(col, 0.7))
    for xx, yy, rr in ((x - 5, base - h // 2, 5), (x + 4, base - h // 2, 5), (x, base - h + 4, 6)):
        P.disc(xx, yy, rr, col)
        if light:
            P.put(xx - 1, yy - 2, light)


def bg0(theme):
    P = Pix(320, 240, wrap=True)
    pal = BG_PAL[theme]
    banded_sky(P, theme)
    if theme == "valley":
        for cx in (20, 150, 290):
            mountain(P, cx, 156, 72, 60, pal["far"], shade(pal["far"], 1.22), C("#C8C6D0"))
        for cx in (75, 205, 335):
            mountain(P, cx, 180, 48, 48, pal["mid"], shade(pal["mid"], 1.18))
        for cx in (40, 170, 300):
            castle_far(P, cx, 176, shade(pal["mid"], 0.9), pal["stone"])
        for cx in (105, 245):
            for px in range(cx - 38, cx + 39, 8):
                P.line(px, 184, px + 4, 190, pal["stone"])
            P.line(cx - 40, 183, cx + 40, 183, pal["stone"])
        for x in range(0, 320, 26):
            tree_far(P, x + (x // 26) % 3, 216, 40 + (x % 3) * 8, pal["near"], pal["detail"])
        for x in (15, 90, 190, 270):
            P.poly([(x, 216), (x + 5, 196), (x + 11, 216)], shade(pal["near"], 0.75))
        P.hline(0, 319, 239, shade(pal["near"], 0.55))
    elif theme == "forest":
        for cx in (30, 160, 290):
            mountain(P, cx, 142, 96, 70, pal["far"], shade(pal["far"], 1.15))
        for x in range(-20, 340, 52):
            P.rect(x + 12, 40, x + 18, 220, shade(pal["mid"], 0.85))
            P.rect(x + 8, 40, x + 22, 46, pal["mid"])
            for yy in range(60, 210, 24):
                P.put(x + 15, yy, pal["detail"])
        for x in (50, 130, 220, 300):
            P.disc(x, 174, 9, C("#14262E"))
            P.ring(x, 174, 8, pal["stone"])
            for a in range(0, 360, 45):
                P.put(x + math.cos(math.radians(a)) * 11, 174 + math.sin(math.radians(a)) * 8, pal["mid"])
        for x in range(0, 320, 34):
            tree_far(P, x + 5, 226, 60 + (x % 4) * 7, pal["near"], C("#2E5A48"))
        for x in (26, 112, 198, 286):
            P.line(x, 220, x - 5, 200, pal["detail"])
            P.disc(x - 5, 198, 3, pal["detail"])
            P.put(x - 5, 197, WHITE)
    else:
        for cx in (20, 145, 275):
            mountain(P, cx, 150, 82, 66, pal["far"], shade(pal["far"], 1.2))
        for x in (18, 96, 184, 268):
            castle_far(P, x, 182, pal["mid"], pal["stone"])
        for x in (50, 140, 230, 310):
            P.rect(x - 2, 150, x + 2, 202, pal["stone"])
            P.rect(x - 6, 148, x + 6, 152, shade(pal["stone"], 1.15))
            P.rect(x - 5, 200, x + 5, 204, shade(pal["stone"], 0.8))
        for x in (78, 168, 258):
            P.ring(x, 186, 16, pal["stone"])
            P.rect(x - 16, 186, x + 16, 202, pal["stone"])
            P.rect(x - 12, 186, x + 12, 198, shade(pal["mid"], 0.9))
        for x in (30, 118, 210, 296):
            P.line(x, 214, x, 184, pal["stone"])
            P.poly([(x - 3, 184), (x + 3, 184), (x + 2, 175), (x - 2, 175)], pal["detail"])
            P.disc(x, 172, 3, C("#EFA45C"))
        for x in range(0, 320, 24):
            P.line(x, 239, x + 3, 222, shade(pal["near"], 1.1))
        P.hline(0, 319, 239, shade(pal["near"], 0.7))
    return P.im


def bg_layer(theme, layer):
    P = Pix(320, 240, wrap=True)
    pal = BG_PAL[theme]
    if theme == "valley":
        if layer == 1:
            for x in (10, 90, 170, 250):
                tree_far(P, x, 222, 70, pal["mid"], pal["detail"])
            for x in (55, 195):
                mountain(P, x, 224, 55, 46, shade(pal["mid"], 0.9), shade(pal["mid"], 1.15))
        elif layer == 2:
            for x in (25, 105, 185, 265):
                P.poly([(x - 12, 230), (x - 8, 196), (x + 8, 196), (x + 12, 230)], pal["near"])
                for xx in range(x - 9, x + 10, 5):
                    P.rect(xx, 190, xx + 2, 197, pal["near"])
                P.rect(x - 2, 206, x + 2, 214, shade(pal["detail"], 0.6))
            for x in (70, 230):
                P.rect(x - 14, 228, x + 14, 231, pal["stone"])
                P.line(x - 14, 231, x - 10, 240, pal["stone"])
                P.line(x + 14, 231, x + 10, 240, pal["stone"])
        else:
            for x in range(-10, 330, 40):
                P.line(x, 240, x + 8, 202, shade(pal["near"], 0.75), 2)
                P.line(x + 8, 202, x + 18, 224, shade(pal["near"], 0.75), 2)
            for x in (45, 165, 285):
                P.poly([(x, 240), (x + 4, 220), (x + 9, 239)], shade(pal["near"], 0.5))
    elif theme == "forest":
        if layer == 1:
            for x in (0, 80, 160, 240):
                P.rect(x + 22, 0, x + 32, 240, pal["mid"])
                for y in range(12, 230, 30):
                    P.line(x + 27, y, x + 8, y + 18, pal["mid"], 2)
                    P.line(x + 27, y, x + 46, y + 16, pal["mid"], 2)
            for x in (46, 126, 206, 286):
                P.disc(x, 130, 4, C("#2B665C"))
                P.put(x, 129, pal["detail"])
        elif layer == 2:
            for x in (25, 105, 185, 265):
                P.rect(x - 4, 0, x + 4, 240, pal["near"])
                P.rect(x - 12, 30, x + 12, 36, shade(pal["near"], 1.1))
                for y in range(60, 230, 42):
                    P.line(x, y, x - 14, y + 20, pal["near"], 2)
                P.line(x - 4, 220, x - 18, 240, pal["near"])
                P.line(x + 4, 218, x + 20, 240, pal["near"])
            for x in (64, 144, 224, 304):
                P.rect(x, 154, x + 1, 172, C("#9FD9B6"))
                P.poly([(x - 4, 154), (x + 5, 154), (x, 147)], C("#7FD3A6"))
                P.put(x, 150, WHITE)
        else:
            for x in (-20, 60, 140, 220, 300):
                P.poly([(x, 0), (x + 44, 0), (x + 20, 30), (x + 6, 26)], shade(pal["near"], 0.55))
                P.line(x + 40, 0, x + 26, 52, shade(pal["near"], 0.55), 2)
            for x in (30, 110, 190, 270):
                P.line(x, 240, x - 16, 214, shade(pal["near"], 0.8), 2)
                P.line(x + 10, 240, x + 20, 220, shade(pal["near"], 0.8), 2)
    else:
        if layer == 1:
            for x in (10, 100, 190, 280):
                P.rect(x - 9, 90, x + 9, 232, pal["mid"])
                for xx in range(x - 11, x + 12, 4):
                    P.rect(xx, 84, xx + 2, 90, pal["stone"])
                P.rect(x - 4, 112, x + 4, 122, shade(pal["near"], 0.8))
                P.line(x, 90, x, 62, pal["stone"])
                P.poly([(x + 1, 62), (x + 10, 66), (x + 1, 70)], pal["detail"])
            for x in (55, 145, 235):
                P.ring(x, 190, 14, pal["stone"])
                P.rect(x - 14, 190, x + 14, 200, pal["stone"])
        elif layer == 2:
            for x in (36, 116, 196, 276):
                P.rect(x - 3, 0, x + 3, 240, pal["stone"])
                P.line(x, 20, x + 18, 34, pal["stone"])
                P.line(x + 18, 34, x + 18, 62, pal["stone"])
                P.put(x + 18, 64, C("#EFA45C"))
                P.rect(x - 7, 226, x + 7, 231, shade(pal["near"], 0.9))
            for x in (76, 156, 236):
                P.poly([(x - 8, 230), (x - 5, 202), (x + 5, 202), (x + 8, 230)], pal["stone"])
                P.disc(x, 198, 4, pal["stone"])
                P.line(x + 3, 204, x + 10, 214, pal["stone"])
        else:
            for x in (20, 90, 160, 230, 300):
                P.line(x, 0, x, 90, pal["stone"])
                for y in range(12, 88, 9):
                    P.put(x, y, shade(pal["stone"], 0.8))
                P.line(x, 88, x + 8, 98, pal["stone"])
            for x in (50, 130, 210, 290):
                P.rect(x - 6, 226, x + 6, 240, shade(pal["near"], 0.8))
                P.rect(x - 4, 220, x + 4, 226, pal["stone"])
                P.put(x, 218, C("#EFA45C"))
    return P.im


def gen_backgrounds():
    for theme in THEMES:
        save(bg0(theme), os.path.join(A, "backgrounds", f"{theme}_0.png"))
        for layer in (1, 2, 3):
            save(bg_layer(theme, layer), os.path.join(A, "backgrounds", f"{theme}_{layer}.png"))

def decor_image(idx):
    P = Pix(48, 48)
    B = 47
    name = DECOR_IDS[idx]
    if name == "tree":
        P.rect(22, B - 17, 26, B, WOOD_D)
        P.line(24, B - 11, 17, B - 17, WOOD_D, 2)
        P.line(24, B - 14, 31, B - 20, WOOD_D, 2)
        for x, y, r, c in ((24, 24, 10, C("#3F7A48")), (16, 29, 7, C("#356B3F")), (32, 28, 7, C("#47884E")),
                           (24, 14, 7, C("#4C9253")), (20, 20, 4, C("#68B165")), (29, 18, 3, C("#68B165"))):
            P.disc(x, y, r, c)
        for x, y in ((18, 22), (27, 16), (30, 27), (21, 11)):
            P.put(x, y, C("#9ED37C"))
    elif name == "pine":
        P.rect(22, B - 9, 25, B, WOOD_D)
        for k in range(5):
            base = B - 6 - k * 8
            top = base - 14
            P.poly([(24, top), (11 + k * 2, base), (37 - k * 2, base)], C("#2E6244") if k % 2 else C("#3B7A4C"))
            P.line(24, top, 16 + k, base - 1, C("#65A35C"))
    elif name == "bush":
        for x, y, r, c in ((14, 40, 7, C("#356B3F")), (24, 38, 9, C("#447F49")), (34, 41, 6, C("#3A7443")),
                           (20, 33, 5, C("#559355")), (29, 33, 5, C("#4C8B50"))):
            P.disc(x, y, r, c)
        for x, y in ((17, 37), (26, 34), (32, 39)):
            P.put(x, y, C("#C76162"))
            P.put(x + 1, y, WHITE)
    elif name == "rock":
        P.poly([(8, 47), (11, 33), (20, 27), (34, 30), (40, 41), (38, 47)], C("#747886"))
        P.poly([(11, 33), (20, 27), (22, 40), (8, 47)], C("#9AA0AC"))
        P.poly([(22, 40), (34, 30), (40, 41), (38, 47)], C("#5D6270"))
        P.line(20, 29, 25, 41, C("#B4BAC4"))
        P.put(14, 35, C("#6CBF7A"))
        P.put(15, 34, C("#6CBF7A"))
    elif name.startswith("banner"):
        f = int(name[-1])
        P.rect(11, 4, 13, 47, WOOD_D)
        P.put(12, 3, GOLD)
        P.put(11, 5, GOLD)
        wave = [0, 1, 2, 1][f]
        for y in range(8, 36):
            off = int(round(math.sin((y + f * 2) * 0.35) * 2)) + wave // 2
            c = WHITE if y < 29 else C("#C8C8C8")
            P.rect(14, y, 38 + off, y, c)
            if y in (9, 17, 25, 33):
                P.put(38 + off, y, C("#8C8C8C"))
        P.poly([(19, 14), (33, 14), (33, 26), (26, 30), (19, 26)], C("#5C5C64"))
        P.disc(26, 20, 4, C("#B4B4BC"))
        P.rect(25, 16, 27, 24, C("#5C5C64"))
        P.line(14, 35, 38 + wave // 2, 35, C("#8C8C8C"))
    elif name.startswith("torch"):
        f = int(name[-1])
        P.rect(22, 22, 25, 47, WOOD_D)
        P.rect(21, 20, 26, 23, STEEL_D)
        P.rect(20, 18, 27, 20, GOLD_D)
        sway = (0, -1, 1, 0)[f]
        P.poly([(23 + sway, 3), (28 + sway, 12), (26 + sway, 18), (19 + sway, 18), (17 + sway, 12)], C("#E56A22"))
        P.poly([(23 + sway, 7), (26 + sway, 14), (20 + sway, 16), (19 + sway, 12)], C("#FFC24A"))
        P.disc(23 + sway, 13, 2, C("#FFF0A0"))
        if f in (1, 3):
            P.put(30 + sway, 8, C("#FFD06A"))
            P.put(16 + sway, 10, C("#FFD06A"))
    elif name == "mushroom":
        P.rect(22, 34, 25, 47, C("#E8E0C8"))
        P.poly([(12, 34), (16, 21), (31, 21), (36, 34)], C("#3A6A58"))
        P.ellipse(24, 32, 12, 4, C("#4C836A"))
        for x, y in ((18, 27), (27, 25), (31, 30), (22, 31)):
            P.disc(x, y, 2, C("#A8E8BA"))
            P.put(x, y, WHITE)
    elif name == "column":
        P.rect(17, 12, 30, 47, C("#A9ACB4"))
        for x in (20, 24, 28):
            P.vline(x, 14, 45, C("#888D99"))
        P.rect(15, 8, 32, 12, C("#C4C7CE"))
        P.rect(15, 45, 32, 48, C("#C4C7CE"))
        P.poly([(29, 8), (35, 8), (35, 16), (30, 13)], C("#888D99"))
        P.put(23, 24, C("#6F7A84"))
        P.line(19, 30, 27, 32, C("#6F7A84"))
    elif name == "arch":
        for x0 in (5, 37):
            P.rect(x0, 16, x0 + 6, 47, C("#A6A9B3"))
            P.rect(x0 - 1, 13, x0 + 7, 17, C("#C4C7CE"))
            for y in range(22, 46, 6):
                P.hline(x0, x0 + 5, y, C("#888D99"))
        for a in range(0, 181, 4):
            r = math.radians(a)
            for rr in (16, 17, 18):
                P.put(24 + math.cos(r) * rr, 16 - math.sin(r) * rr * 0.65, C("#A6A9B3"))
                P.put(24 + math.cos(r) * (rr - 1), 16 - math.sin(r) * (rr - 1) * 0.65, C("#C4C7CE"))
        P.rect(17, 17, 31, 19, C("#C4C7CE"))
        P.put(24, 4, C("#6CBF7A"))
    elif name == "statue":
        P.rect(14, 42, 34, 47, C("#7E8794"))
        P.rect(16, 39, 32, 42, C("#A9ACB4"))
        P.poly([(19, 18), (29, 18), (31, 39), (17, 39)], C("#A9ACB4"))
        P.poly([(19, 18), (24, 18), (22, 39), (17, 39)], C("#C4C7CE"))
        P.disc(24, 13, 5, C("#A9ACB4"))
        P.poly([(19, 11), (21, 6), (27, 6), (29, 11)], C("#C4C7CE"))
        P.line(29, 21, 38, 12, C("#A9ACB4"), 2)
        P.poly([(38, 12), (44, 10), (41, 17)], C("#8A6B4A"))
        P.put(26, 13, INK)
    elif name == "grass":
        for x in range(12, 36, 2):
            h = 5 + (x % 3)
            P.line(x, 47, x + (1 if x % 4 else -1), 47 - h, C("#4E8F52") if x % 4 else C("#6DB465"))
        for x in (15, 25, 33):
            P.put(x, 43, C("#D8B45E"))
    elif name == "fence":
        for x in (13, 22, 31):
            P.poly([(x - 1, 47), (x - 1, 32), (x + 1, 29), (x + 3, 32), (x + 3, 47)], WOOD)
            P.line(x, 33, x, 45, WOOD_L)
        P.rect(11, 34, 35, 36, WOOD_L)
        P.rect(11, 41, 35, 43, WOOD_L)
        P.line(11, 37, 35, 37, WOOD_D)
    elif name == "crate":
        P.rect(13, 32, 35, 47, WOOD)
        P.rect(13, 32, 35, 34, WOOD_L)
        P.rect(13, 45, 35, 47, WOOD_D)
        P.line(13, 32, 35, 47, WOOD_D)
        P.line(35, 32, 13, 47, WOOD_D)
        P.rect(20, 38, 28, 40, GOLD_D)
        P.put(24, 39, GOLD)
    else:
        P.rect(22, 35, 24, 47, WOOD_D)
        P.rect(10, 25, 35, 35, WHITE)
        P.rect(10, 25, 35, 26, C("#D8D8D0"))
        P.rect(10, 34, 35, 35, C("#B8B8B0"))
        P.poly([(35, 25), (41, 30), (35, 35)], WHITE)
        P.line(14, 29, 27, 29, C("#5C5C64"))
        P.line(14, 32, 23, 32, C("#5C5C64"))
        P.put(30, 30, C("#5C5C64"))
        P.put(31, 31, C("#5C5C64"))
    return outline(P.im)


def gen_decor():
    sheet = Image.new("RGBA", (48 * 20, 48), (0, 0, 0, 0))
    for i in range(20):
        sheet.paste(decor_image(i), (i * 48, 0))
    save(sheet, os.path.join(A, "sprites", "decor.png"))


FLAG_SYMBOLS = ["crescent", "flame", "leaf", "sun", "rune"]


def flag_symbol(P, cx, cy, kind, col):
    if kind == "crescent":
        P.ring(cx, cy, 4, col)
        P.disc(cx + 2, cy - 1, 4, (0, 0, 0, 0))
    elif kind == "flame":
        P.poly([(cx, cy - 5), (cx + 4, cy), (cx + 2, cy + 4), (cx - 3, cy + 4), (cx - 4, cy)], col)
        P.put(cx, cy + 1, WHITE)
    elif kind == "leaf":
        P.ellipse(cx, cy, 4, 3, col)
        P.line(cx - 4, cy + 4, cx + 4, cy - 4, col)
        P.put(cx + 3, cy - 3, WHITE)
    elif kind == "sun":
        P.disc(cx, cy, 3, col)
        for a in range(0, 360, 45):
            P.line(cx + math.cos(math.radians(a)) * 4, cy + math.sin(math.radians(a)) * 4,
                   cx + math.cos(math.radians(a)) * 6, cy + math.sin(math.radians(a)) * 6, col)
    else:
        P.line(cx - 3, cy - 4, cx + 3, cy + 4, col)
        P.line(cx + 3, cy - 4, cx - 3, cy + 4, col)
        P.put(cx, cy, WHITE)


def gen_flags():
    sheet = Image.new("RGBA", (16 * 4, 32 * 5), (0, 0, 0, 0))
    for row in range(5):
        for f in range(4):
            P = Pix(16, 32)
            P.rect(2, 1, 3, 31, WOOD_D)
            P.put(2, 0, GOLD)
            P.put(3, 0, GOLD)
            P.line(0, 30, 6, 30, STEEL_D)
            for y in range(9):
                wave = int(round(math.sin((y + f * 1.7) * 0.8) * 1.4))
                xend = 13 + wave
                P.rect(4, 3 + y, xend, 3 + y, WHITE if y < 7 else C("#C8C8C8"))
                if y in (0, 4, 8):
                    P.put(xend, 3 + y, C("#8C8C8C"))
            flag_symbol(P, 8 + (f % 2), 7, FLAG_SYMBOLS[row], C("#4A4A54"))
            P.line(4, 12, 13, 12, C("#8C8C8C"))
            sheet.paste(outline(P.im), (f * 16, row * 32))
    save(sheet, os.path.join(A, "sprites", "flags.png"))


def gen_projectiles():
    sheet = Image.new("RGBA", (16 * 12, 16), (0, 0, 0, 0))
    for i, name in enumerate(PROJ_IDS):
        P = Pix(16, 16)
        if name in ("arrow", "tower_arrow", "rain_arrow"):
            color = WOOD_L if name == "arrow" else (GOLD if name == "tower_arrow" else C("#C8BC89"))
            P.line(1, 8, 11, 8, color, 2)
            P.poly([(11, 5), (11, 11), (15, 8)], STEEL_L)
            P.line(2, 5, 4, 8, WHITE)
            P.line(2, 11, 4, 8, WHITE)
        elif name == "charged_arrow":
            P.line(0, 8, 11, 8, GOLD, 2)
            P.poly([(11, 4), (11, 12), (15, 8)], WHITE)
            for x in range(1, 11, 3):
                P.put(x, 5, C("#FFF0A0"))
                P.put(x + 1, 11, C("#FFF0A0"))
        elif name in ("fireball", "fireball2"):
            r = 4.4 if name == "fireball" else 3.7
            P.disc(8, 8, r, C("#D84924"))
            P.disc(9, 8, r - 1, C("#FFA23A"))
            P.disc(9, 7, 2, C("#FFF0A0"))
            P.put(2, 7 if name == "fireball" else 9, C("#FF8A30"))
            P.put(3, 10 if name == "fireball" else 6, C("#FF8A30"))
        elif name == "ice":
            P.poly([(2, 8), (8, 2), (14, 8), (8, 14)], CYAN)
            P.poly([(2, 8), (8, 2), (8, 8)], WHITE)
            P.line(3, 13, 13, 3, WHITE)
        elif name == "magic_bolt":
            P.line(1, 8, 7, 8, C("#6F8BE0"))
            P.line(4, 5, 10, 11, CYAN)
            P.disc(11, 8, 3, C("#9A6BE0"))
            P.put(12, 7, WHITE)
        elif name == "rock":
            P.poly([(4, 3), (10, 2), (14, 7), (12, 13), (5, 14), (2, 9)], C("#77717C"))
            P.poly([(4, 3), (10, 2), (8, 8), (2, 9)], C("#A39AA0"))
            P.put(6, 5, C("#C8C0C4"))
        elif name == "ballista":
            P.line(0, 8, 12, 8, WOOD_D, 2)
            P.poly([(12, 4), (12, 12), (15, 8)], STEEL_L)
            P.poly([(3, 6), (6, 6), (5, 10)], STEEL)
        elif name in ("orb", "orb2"):
            r = 4 if name == "orb" else 3.2
            P.disc(8, 8, r, C("#A766D8"))
            P.disc(8, 7, r - 1.5, C("#D9A6F0"))
            P.put(8, 7, WHITE)
            if name == "orb":
                P.ring(8, 8, 6, C("#6F4AA8"))
        sheet.paste(outline(P.im), (i * 16, 0))
    save(sheet, os.path.join(A, "sprites", "projectiles.png"))


def gen_fx():
    sheet = Image.new("RGBA", (8 * 9, 8), (0, 0, 0, 0))
    for i, name in enumerate(FX_IDS):
        P = Pix(8, 8)
        if name == "spark":
            P.line(1, 4, 6, 4, C("#FFF0A0"))
            P.line(4, 1, 4, 6, C("#FFF0A0"))
            P.put(4, 4, WHITE)
        elif name == "dust":
            P.disc(4, 5, 2, C("#D8D0C0"))
            P.put(2, 3, C("#F0E8D8"))
            P.put(6, 4, C("#F0E8D8"))
        elif name == "star":
            for a in range(0, 360, 45):
                P.line(4, 4, 4 + math.cos(math.radians(a)) * 4, 4 + math.sin(math.radians(a)) * 4, WHITE)
            P.put(4, 4, C("#FFF0A0"))
        elif name == "smoke":
            P.disc(3, 4, 2, C("#B8B8C0"))
            P.disc(5, 4, 2, C("#D8D8E0"))
            P.put(4, 2, WHITE)
        elif name == "fire":
            P.poly([(4, 0), (7, 5), (5, 7), (2, 6), (1, 3)], C("#F5D0A0"))
            P.put(4, 4, WHITE)
        elif name == "ice":
            P.line(1, 1, 6, 6, CYAN)
            P.line(6, 1, 1, 6, WHITE)
            P.put(4, 4, WHITE)
        elif name == "heal":
            P.poly([(4, 0), (7, 4), (4, 7), (1, 4)], C("#D8F0C8"))
            P.line(4, 2, 4, 5, WHITE)
            P.line(3, 4, 5, 4, WHITE)
        elif name == "chip":
            P.poly([(1, 5), (4, 1), (7, 3), (5, 6)], C("#E0C8A0"))
            P.line(2, 5, 5, 3, WHITE)
        else:
            P.disc(4, 4, 3, C("#F4DB8B"))
            P.ring(4, 4, 2, C("#D4AE55"))
            P.put(4, 4, WHITE)
        sheet.paste(P.im, (i * 8, 0))
    save(sheet, os.path.join(A, "sprites", "fx.png"))

def icon_frame(P, col=None):
    P.rect(0, 0, 15, 15, C("#1A1624"))
    P.rect(1, 1, 14, 14, C("#2A2438"))
    P.rect(0, 0, 15, 0, C("#4A4058"))
    P.rect(0, 15, 15, 15, C("#0F0D16"))
    if col:
        P.put(2, 2, col)
        P.put(13, 13, col)


def glyph(P, name, accent):
    if name in ("eclipse", "veil", "shadowstep"):
        P.ring(8, 8, 5, accent)
        P.disc(10, 7, 4, C("#1A1624"))
        P.put(7, 6, WHITE)
    elif name in ("cleave", "axes", "daggers", "flurry", "toss"):
        for ang in (35, 145) if name != "flurry" else (0, 60, 120):
            a = math.radians(ang)
            P.line(8 - math.cos(a) * 5, 8 - math.sin(a) * 5, 8 + math.cos(a) * 6, 8 + math.sin(a) * 6, STEEL_L, 2)
            P.put(8 + math.cos(a) * 6, 8 + math.sin(a) * 6, accent)
    elif name in ("guard", "shield", "mirror", "judgment"):
        P.poly([(8, 2), (13, 4), (12, 11), (8, 14), (4, 11), (3, 4)], shade(accent, 0.65))
        P.poly([(8, 3), (12, 5), (11, 10), (8, 12), (5, 10), (4, 5)], accent)
        P.line(8, 5, 8, 10, WHITE)
    elif name in ("rift", "quake", "warcry", "roar"):
        P.line(2, 12, 6, 6, accent, 2)
        P.line(6, 6, 9, 10, WHITE, 2)
        P.line(9, 10, 14, 3, accent, 2)
    elif name == "wind":
        for y, x0, x1 in ((4, 2, 11), (8, 4, 14), (12, 2, 10)):
            P.line(x0, y, x1, y, accent, 2)
            P.line(x1 - 1, y - 1, x1, y, WHITE)
            P.line(x0, y + 1, x0 + 2, y + 1, WHITE)
        P.line(7, 2, 10, 13, STEEL_L)
    elif name == "plume":
        P.line(8, 14, 9, 3, STEEL_L, 2)
        for y, x in ((3, 9), (5, 7), (6, 11), (9, 6), (10, 12)):
            P.put(x, y, accent)
        P.put(9, 2, WHITE)
    elif name in ("oath", "crown", "rune"):
        P.poly([(2, 12), (3, 5), (6, 9), (8, 3), (10, 9), (13, 5), (14, 12)], accent)
        P.rect(2, 12, 14, 13, shade(accent, 0.6))
        P.put(8, 6, WHITE)
    elif name in ("crystal", "frost", "lance", "blizzard", "ice", "bolt"):
        P.poly([(8, 1), (4, 7), (8, 14), (12, 7)], CYAN)
        P.poly([(8, 1), (4, 7), (8, 7)], WHITE)
        P.line(2, 12, 14, 4, accent)
    elif name in ("hammer", "gear", "repair"):
        P.line(4, 12, 10, 5, WOOD_L, 2)
        P.rect(8, 2, 14, 6, accent)
        P.put(11, 4, WHITE)
        if name != "hammer":
            for a in range(0, 360, 60):
                P.put(6 + math.cos(math.radians(a)) * 5, 11 + math.sin(math.radians(a)) * 5, accent)
    elif name in ("lion", "lunge", "bolt", "turret"):
        P.poly([(3, 12), (5, 7), (8, 9), (11, 5), (14, 12)], accent)
        P.line(8, 12, 8, 3, WHITE)
        P.put(8, 4, WHITE)
    elif name in ("goggles", "venom", "potion"):
        P.rect(2, 6, 7, 10, STEEL_D)
        P.rect(9, 6, 14, 10, STEEL_D)
        P.rect(3, 7, 6, 9, CYAN)
        P.rect(10, 7, 13, 9, CYAN)
        P.line(7, 8, 9, 8, accent)
    else:
        P.ring(8, 8, 5, accent)
        P.disc(8, 8, 2, WHITE)


AB_GLYPHS = ["fire", "frost", "bolt", "guard", "rune", "cleave", "lance", "shield", "flurry", "venom",
             "quake", "potion", "crystal", "eclipse", "goggles", "hammer", "crown", "gear", "mirror", "rift"]
GENERAL_GLYPHS = ["gold", "supplies", "heart", "skull", "sword", "flag", "castle", "clock",
                  "helm", "tome", "bow", "anvil", "lock", "star", "wifi", "bot", "crown", "cape", "plume", "shield",
                  "compass", "map", "key", "book", "gear", "hourglass",
                  "axes", "cleave", "quake", "warcry", "toss",
                  "gate", "core", "tower", "barricade", "catapult", "ballista", "heal", "barracks",
                  "attack", "defend", "follow", "regroup",
                  "crown", "cape", "plume", "shield", "banner", "potion", "rune", "gem",
                  "ember", "frost", "spark", "target", "sigil", "forge", "anvil", "bolt", "bolt", "rune", "gem", "banner", "crest"]


def draw_general_icon(P, slot):
    name = GENERAL_GLYPHS[slot]
    if slot == 0:
        P.disc(8, 8, 6, GOLD)
        P.ring(8, 8, 4, GOLD_D)
        P.rect(7, 4, 9, 12, GOLD_L)
    elif slot == 1:
        P.rect(3, 5, 12, 13, WOOD)
        P.rect(3, 5, 12, 6, WOOD_L)
        P.line(3, 9, 12, 9, WOOD_D)
        P.rect(7, 3, 8, 6, STEEL)
    elif slot == 2:
        for x, y in ((5, 6), (11, 6)):
            P.disc(x, y, 3, C("#D8444C"))
        P.poly([(3, 7), (13, 7), (8, 14)], C("#D8444C"))
        P.put(5, 5, WHITE)
    elif slot == 3:
        P.disc(8, 7, 5, WHITE)
        P.rect(6, 10, 10, 14, WHITE)
        P.disc(6, 7, 1.4, INK)
        P.disc(10, 7, 1.4, INK)
        P.line(7, 12, 9, 12, INK)
    elif slot == 4:
        P.line(3, 13, 12, 4, STEEL_L, 2)
        P.poly([(11, 2), (14, 2), (14, 5)], WHITE)
        P.line(2, 10, 6, 14, GOLD_D, 2)
        P.put(3, 14, WOOD)
    elif slot == 5:
        P.rect(3, 1, 4, 14, WOOD_D)
        P.poly([(5, 2), (13, 4), (13, 10), (5, 12)], TEAMS[0][0])
        P.put(9, 6, WHITE)
    elif slot == 6:
        P.rect(2, 6, 13, 13, C("#9AA0AA"))
        for x in (2, 5, 8, 11):
            P.rect(x, 4, x + 1, 6, C("#B7BDC8"))
        P.rect(6, 9, 9, 13, C("#352D3A"))
    elif slot == 7:
        P.ring(8, 8, 6, WHITE)
        P.line(8, 8, 8, 4, INK)
        P.line(8, 8, 11, 10, INK)
    elif slot == 8:
        P.poly([(3, 6), (13, 6), (11, 13), (5, 13)], STEEL)
        P.rect(6, 2, 10, 5, STEEL_L)
        P.rect(5, 8, 11, 9, INK)
    elif slot == 9:
        P.rect(3, 2, 12, 13, C("#5E4C72"))
        P.rect(4, 3, 11, 12, C("#D8C8A0"))
        for y in (5, 7, 9):
            P.line(5, y, 10, y, INK)
    elif slot == 10:
        P.line(4, 2, 4, 13, WOOD_L)
        for y in range(3, 14, 2):
            P.line(4, y, 12, y + 1, WHITE)
    elif slot == 11:
        P.rect(3, 9, 13, 12, STEEL_D)
        P.rect(5, 4, 11, 9, GOLD_D)
        P.put(8, 3, WHITE)
    elif slot == 12:
        P.rect(4, 8, 11, 13, GOLD_D)
        P.rect(5, 3, 6, 8, STEEL)
        P.rect(9, 3, 10, 8, STEEL)
        P.rect(5, 3, 10, 4, STEEL)
    elif slot == 13:
        for a in range(0, 360, 45):
            P.line(8, 8, 8 + math.cos(math.radians(a)) * 6, 8 + math.sin(math.radians(a)) * 6, GOLD_L)
        P.put(8, 8, WHITE)
    elif slot == 14:
        for r in (2, 4, 6):
            for a in range(225, 316, 8):
                P.put(8 + math.cos(math.radians(a)) * r, 13 + math.sin(math.radians(a)) * r, WHITE)
    elif slot == 15:
        P.rect(4, 5, 11, 12, STEEL)
        P.put(6, 8, CYAN)
        P.put(9, 8, CYAN)
        P.line(8, 2, 8, 5, STEEL_D)
    elif slot in (16, 43, 58, 62):
        glyph(P, "crown", GOLD_L)
    elif slot in (17, 44, 59):
        P.poly([(5, 2), (11, 2), (14, 14), (2, 14)], RED)
        P.line(5, 3, 4, 12, C("#D8444C"))
    elif slot in (18, 45, 60):
        P.line(4, 14, 10, 2, WHITE, 2)
        P.line(7, 10, 13, 5, C("#C8C8D8"))
    elif slot in (19, 46):
        glyph(P, "shield", TEAMS[0][0])
    elif slot in (20, 64, 65, 66, 67, 68, 69, 70):
        P.disc(8, 8, 5, C("#C8BC89"))
        P.line(8, 7, 8, 3, INK)
        P.line(8, 8, 12, 10, INK)
    elif slot in (21, 57):
        P.poly([(2, 5), (13, 5), (11, 14), (4, 14)], C("#8E7552"))
        P.line(4, 8, 11, 12, C("#C6BB72"))
        P.line(11, 8, 4, 12, C("#C6BB72"))
    elif slot == 22:
        P.ring(8, 8, 2, GOLD_L)
        P.poly([(7, 3), (9, 3), (10, 6), (7, 6)], GOLD)
        P.poly([(7, 10), (9, 10), (10, 13), (7, 13)], GOLD)
    elif slot == 23:
        P.rect(3, 3, 12, 12, C("#8E7552"))
        P.line(5, 5, 10, 5, INK)
        P.line(5, 8, 10, 8, INK)
        P.line(5, 11, 10, 11, INK)
    elif slot in (24, 61):
        P.disc(8, 8, 4, C("#9AA0AA"))
        for a in range(0, 360, 60):
            P.put(8 + math.cos(math.radians(a)) * 6, 8 + math.sin(math.radians(a)) * 6, C("#D4AE55"))
    elif slot == 25:
        P.poly([(4, 2), (12, 2), (12, 14), (4, 14)], C("#D8C8A0"))
        P.line(8, 3, 8, 12, INK)
        P.put(8, 7, C("#EFA45C"))
    elif slot in (26, 31):
        glyph(P, AB_GLYPHS[slot - 12], accent_for(slot))
    elif slot == 27:
        glyph(P, "axes", C("#B87938"))
    elif slot == 28:
        glyph(P, "cleave", C("#4D3025"))
    elif slot == 29:
        glyph(P, "quake", C("#956440"))
    elif slot == 30:
        glyph(P, "warcry", C("#EA8840"))
    elif slot == 32:
        glyph(P, "gate", GOLD_D)
    elif slot == 33:
        glyph(P, "crystal", PURPLE_L)
    elif slot == 34:
        glyph(P, "tower", STEEL)
    elif slot == 35:
        P.rect(3, 7, 12, 12, WOOD)
        for x in (4, 8, 12):
            P.line(x, 12, x - 1, 5, WOOD_L)
    elif slot == 36:
        P.disc(4, 12, 2, WOOD_D)
        P.disc(12, 12, 2, WOOD_D)
        P.line(4, 12, 12, 4, WOOD_L)
        P.disc(12, 4, 2, C("#7E746C"))
    elif slot == 37:
        P.rect(2, 8, 13, 10, WOOD_L)
        P.line(8, 8, 14, 3, STEEL_L)
        P.line(8, 8, 2, 3, STEEL_L)
    elif slot == 38:
        glyph(P, "heal", C("#9BE285"))
    elif slot == 39:
        P.rect(2, 5, 13, 13, WOOD)
        P.poly([(1, 5), (14, 5), (11, 2), (4, 2)], RED)
        P.rect(6, 9, 9, 13, WOOD_D)
    elif slot == 40:
        P.line(2, 7, 11, 13, WHITE, 2)
        P.poly([(10, 11), (14, 11), (14, 15)], WHITE)
    elif slot == 41:
        glyph(P, "guard", TEAMS[1][0])
    elif slot == 42:
        P.poly([(2, 4), (2, 12), (9, 8)], WHITE)
        P.poly([(8, 4), (8, 12), (15, 8)], WHITE)
    elif slot == 47:
        P.rect(3, 9, 12, 13, C("#5C5C64"))
        P.line(4, 8, 11, 4, GOLD_L)
        P.line(11, 4, 14, 2, WHITE)
    elif slot == 48:
        P.disc(8, 8, 4, C("#D8C8A0"))
        P.line(5, 6, 11, 10, INK)
        P.line(11, 6, 5, 10, INK)
    elif slot == 49:
        P.poly([(6, 4), (10, 4), (13, 13), (3, 13)], C("#C07854"))
        P.disc(8, 7, 2, C("#F4DB8B"))
    elif slot == 50:
        P.poly([(5, 3), (11, 3), (14, 13), (2, 13)], C("#C07854"))
        P.disc(8, 6, 2, WHITE)
    elif slot == 51:
        P.poly([(8, 3), (13, 8), (8, 13), (3, 8)], C("#478BC2"))
        P.put(8, 8, WHITE)
    elif slot == 52:
        P.disc(8, 8, 5, C("#4A3A6A"))
        for a in range(0, 360, 60):
            P.put(8 + math.cos(math.radians(a)) * 3, 8 + math.sin(math.radians(a)) * 3, PURPLE_L)
    elif slot == 53:
        P.poly([(4, 2), (12, 2), (14, 8), (8, 14), (2, 8)], C("#478BC2"))
        P.poly([(4, 2), (8, 2), (8, 14), (2, 8)], CYAN)
    elif slot == 54:
        P.poly([(3, 3), (7, 2), (12, 5), (13, 12), (8, 14), (3, 11)], C("#6FCA8A"))
        P.line(5, 10, 11, 5, WHITE)
    elif slot == 55:
        P.disc(8, 8, 5, C("#8E6A73"))
        P.line(8, 3, 8, 13, WHITE)
        P.line(3, 8, 13, 8, WHITE)
    elif slot == 56:
        P.rect(7, 2, 9, 6, STEEL_L)
        P.disc(8, 9, 4, GOLD_L)
        P.put(8, 9, GOLD_D)
    elif slot in (63, 71):
        P.rect(3, 3, 12, 12, C("#3A3450"))
        P.put(8, 8, C("#8B7FB0"))


def accent_for(slot):
    palette = [PURPLE_L, CYAN, GOLD_L, GOLD_L, C("#EA8840"), EMERALD_L, C("#C8BC89"), C("#FF6F91")]
    return palette[slot % len(palette)]

def portrait_image(hid):
    spec = HEROES[hid]
    accent = C(spec["palette"][2])
    im = Image.new("RGBA", (96, 96), C("#15121F"))
    P = Pix(96, 96)
    for y in range(96):
        t = y / 95
        col = mix(C("#241B34"), C("#0E0C16"), t)
        P.rect(0, y, 95, y, col)
    for i in range(28):
        x = hash2(i, hid, 3) % 96
        y = hash2(i, hid, 7) % 96
        P.put(x, y, C("#3A304C"))
    P.ring(48, 49, 38, shade(accent, 0.45))
    P.ring(48, 49, 36, shade(accent, 0.7))
    sprite = hero_frame(hid, 0, "idle0").crop((3, 1, 21, 21)).resize((72, 80), Image.Resampling.NEAREST)
    im.paste(sprite, (12, 9), sprite)
    Q = Pix(96, 96)
    Q.im = im
    Q.px = im.load()
    Q.rect(0, 0, 95, 3, shade(accent, 0.8))
    Q.rect(0, 92, 95, 95, shade(accent, 0.5))
    Q.rect(0, 0, 3, 95, C("#0D0B13"))
    Q.rect(92, 0, 95, 95, C("#0D0B13"))
    for x in (5, 90):
        for y in (8, 48, 88):
            Q.put(x, y, GOLD_L)
    return outline(im, C("#0A0810"))


EMBLEM_GLYPHS = ["eclipse", "crystal", "shield", "lion", "axes", "daggers", "gear", "lance"]


def emblem_image(hid):
    spec = HEROES[hid]
    accent = C(spec["palette"][2])
    tmp = Pix(16, 16)
    tmp.disc(8, 8, 7, accent)
    glyph(tmp, EMBLEM_GLYPHS[hid], accent)
    out = outline(tmp.im).resize((32, 32), Image.Resampling.NEAREST)
    P = Pix(32, 32)
    P.im = out
    P.px = out.load()
    P.ring(16, 16, 15, GOLD_D)
    P.rect(0, 0, 31, 1, GOLD_L)
    P.rect(0, 30, 31, 31, GOLD_D)
    return out


def gen_hero_assets():
    for hid, spec in enumerate(HEROES):
        folder = os.path.join(A, "heroes", spec["key"])
        os.makedirs(folder, exist_ok=True)
        save(portrait_image(hid), os.path.join(folder, "portrait.png"))
        save(emblem_image(hid), os.path.join(folder, "emblem.png"))
        meta = {
            "id": hid,
            "key": spec["key"],
            "name": spec["name"],
            "title": spec["title"],
            "palette": spec["palette"],
            "attributes": spec["attributes"],
            "skills": spec["skills"],
            "icon_slot": 64 + hid,
            "skill_slots": [72 + hid * 5 + i for i in range(5)],
            "frame_order": HERO_FRAMES,
            "frame_count": len(HERO_FRAMES)
        }
        with open(os.path.join(folder, "metadata.json"), "w", encoding="utf-8") as f:
            json.dump(meta, f, ensure_ascii=False, indent=2)
            f.write("\n")


def icon_portrait(hid):
    spec = HEROES[hid]
    P = Pix(16, 16)
    icon_frame(P, C(spec["palette"][2]))
    sprite = hero_frame(hid, 0, "idle0").crop((5, 3, 19, 17)).resize((14, 14), Image.Resampling.NEAREST)
    P.im.paste(sprite, (1, 1), sprite)
    P.px = P.im.load()
    P.rect(0, 0, 15, 0, C(spec["palette"][3]))
    P.rect(0, 15, 15, 15, C(spec["palette"][0]))
    return P.im


def icon_skill(hid, sid):
    spec = HEROES[hid]
    skill = spec["skills"][sid]
    P = Pix(16, 16)
    icon_frame(P, C(spec["palette"][3]))
    glyph(P, skill["glyph"], C(spec["palette"][2]))
    P.put(1, 14, C(spec["palette"][0]))
    P.put(14, 1, C(spec["palette"][3]))
    return P.im


def icon_blank(slot):
    P = Pix(16, 16)
    icon_frame(P)
    if slot % 3 == 0:
        P.line(4, 11, 11, 4, C("#3E3554"))
    elif slot % 3 == 1:
        P.put(8, 8, C("#3E3554"))
    else:
        P.disc(8, 8, 2, C("#3E3554"))
    return P.im


def gen_icons():
    sheet = Image.new("RGBA", (16 * 16, 8 * 16), (0, 0, 0, 0))
    for slot in range(128):
        P = Pix(16, 16)
        icon_frame(P, accent_for(slot) if slot < 64 else None)
        if slot < 64:
            draw_general_icon(P, slot)
        sheet.paste(P.im, ((slot % 16) * 16, (slot // 16) * 16))
    for hid in range(8):
        slot = 64 + hid
        sheet.paste(icon_portrait(hid), ((slot % 16) * 16, (slot // 16) * 16))
    for hid in range(8):
        for sid in range(5):
            slot = 72 + hid * 5 + sid
            sheet.paste(icon_skill(hid, sid), ((slot % 16) * 16, (slot // 16) * 16))
    for slot in range(112, 128):
        sheet.paste(icon_blank(slot), ((slot % 16) * 16, (slot // 16) * 16))
    save(sheet, os.path.join(A, "sprites", "icons.png"))


def gen_port_icon():
    P = Pix(64, 64)
    P.rect(0, 0, 63, 63, C("#15121F"))
    P.ring(32, 32, 29, C("#6F4A2A"))
    P.ring(32, 32, 27, GOLD_L)
    for i in range(48):
        a = math.radians(i * 7.5)
        P.put(32 + math.cos(a) * 31, 32 + math.sin(a) * 31, C("#3A2A42"))
    P.poly([(12, 14), (52, 14), (49, 45), (32, 57), (15, 45)], GOLD_D)
    P.poly([(15, 17), (49, 17), (46, 42), (32, 53), (18, 42)], GOLD)
    P.poly([(19, 20), (45, 20), (43, 39), (32, 48), (21, 39)], C("#20356F"))
    P.rect(30, 24, 34, 45, C("#8FB8FF"))
    P.rect(22, 32, 42, 35, C("#8FB8FF"))
    P.disc(32, 32, 4, WHITE)
    P.line(20, 51, 26, 45, STEEL_L, 2)
    P.line(44, 51, 38, 45, STEEL_L, 2)
    P.poly([(18, 53), (25, 45), (27, 50)], STEEL_L)
    P.poly([(46, 53), (39, 45), (37, 50)], STEEL_L)
    P.put(32, 9, GOLD_L)
    P.put(26, 11, WHITE)
    P.put(38, 11, WHITE)
    save(P.im, os.path.join(A, "port", "icon.png"))

def scaled(im, k):
    return im.resize((im.width * k, im.height * k), Image.Resampling.NEAREST)


def board_base(w, h, title):
    im = Image.new("RGBA", (w, h), C("#12101A"))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, w - 1, h - 1), outline=C("#6F4A2A"), width=3)
    d.text((16, 12), title, fill=WHITE)
    d.line((16, 30, w - 16, 30), fill=GOLD_D, width=2)
    return im, d


def gen_art_direction_board():
    im, d = board_base(1280, 720, "PortWars Conquest - Direcao de Arte Pixel (referencia visual apenas)")
    x0 = 24
    for hid, spec in enumerate(HEROES):
        y = 48 + hid * 74
        d.text((x0, y), f"{hid} {spec['name']} - {spec['title']}", fill=WHITE)
        for i, col in enumerate(spec["palette"]):
            d.rectangle((x0 + 360 + i * 44, y, x0 + 400 + i * 44, y + 20), fill=C(col))
            d.rectangle((x0 + 360 + i * 44, y, x0 + 400 + i * 44, y + 20), outline=INK)
        d.text((x0, y + 22), spec["attributes"]["weapon"], fill=C("#B8B0C8"))
    heroes = Image.open(os.path.join(A, "sprites", "heroes.png")).convert("RGBA")
    for hid in range(8):
        im.paste(scaled(heroes.crop((0, hid * 24, 48, hid * 24 + 24)), 3), (700, 44 + hid * 86))
    struct = Image.open(os.path.join(A, "sprites", "structures.png")).convert("RGBA")
    for i in range(6):
        im.paste(scaled(struct.crop((i * 48, 0, i * 48 + 48, 64)), 2), (16 + i * 106, 600))
    tiles = Image.open(os.path.join(A, "tilesets", "tiles.png")).convert("RGBA")
    im.paste(scaled(tiles, 3), (700, 630))
    d.text((700, 606), "Paleta de equipes: azul, vermelho, verde, ouro; neutro cinza", fill=WHITE)
    save(im, os.path.join(ROOT, "art_review", "art_direction_board.png"))


def gen_hero_roster_board():
    heroes = Image.open(os.path.join(A, "sprites", "heroes.png")).convert("RGBA")
    im, d = board_base(160 + 18 * 48, 50 + 32 * 48, "Todos os herois - todas as equipes e frames")
    for team in range(4):
        for hid in range(8):
            row = team * 8 + hid
            y = 40 + row * 48
            d.text((8, y + 14), f"T{team} {HEROES[hid]['name'][:6]}", fill=WHITE)
            for frame in range(18):
                im.paste(scaled(heroes.crop((frame * 24, row * 24, frame * 24 + 24, row * 24 + 24)), 2),
                         (160 + frame * 48, y))
    save(im, os.path.join(ROOT, "art_review", "hero_roster.png"))


def gen_tileset_board():
    tiles = Image.open(os.path.join(A, "tilesets", "tiles.png")).convert("RGBA")
    im, d = board_base(200 + 10 * 64, 80 + 3 * 64, "Tileset - valle / forest / ruins")
    for row, theme in enumerate(THEMES):
        d.text((8, 48 + row * 64), theme, fill=WHITE)
        for kind in range(10):
            im.paste(scaled(tiles.crop((kind * 16, row * 16, kind * 16 + 16, row * 16 + 16)), 4),
                     (200 + kind * 64, 40 + row * 64))
            d.text((200 + kind * 64, 104 + row * 64), str(kind), fill=C("#D8D0C0"))
    save(im, os.path.join(ROOT, "art_review", "tileset_review.png"))


def gen_animation_board():
    heroes = Image.open(os.path.join(A, "sprites", "heroes.png")).convert("RGBA")
    picks = [0, 2, 4, 8, 9, 11, 13, 15, 17]
    im, d = board_base(240 + len(picks) * 72, 80 + 8 * 96, "Animacoes - antecipacao, impacto e recuperacao")
    for i, frame in enumerate(picks):
        d.text((240 + i * 72, 38), HERO_FRAMES[frame], fill=C("#D8D0C0"))
    for hid in range(8):
        row = hid
        y = 48 + hid * 96
        d.text((8, y + 32), HEROES[hid]["name"], fill=WHITE)
        for i, frame in enumerate(picks):
            im.paste(scaled(heroes.crop((frame * 24, row * 24, frame * 24 + 24, row * 24 + 24)), 3),
                     (240 + i * 72, y))
    save(im, os.path.join(ROOT, "art_review", "animation_review.png"))


def gen_review_boards():
    os.makedirs(os.path.join(ROOT, "art_review"), exist_ok=True)
    gen_art_direction_board()
    gen_hero_roster_board()
    gen_tileset_board()
    gen_animation_board()


def main():
    if sys.argv[1:] == ["boss"]:   # so o Colosso (nao mexe no restante da arte)
        gen_boss()
        return
    gen_heroes()
    gen_boss()
    gen_units()
    gen_structures()
    gen_tiles()
    gen_backgrounds()
    import bg_v2   # fundos atmosfericos v2 substituem os antigos (valley/forest/ruins)
    bg_v2.gen()
    gen_decor()
    gen_flags()
    gen_projectiles()
    gen_fx()
    gen_icons()
    gen_port_icon()
    gen_hero_assets()
    gen_review_boards()
    print("Arte pixel gerada com sucesso.")


if __name__ == "__main__":
    main()
