from pathlib import Path
import math

from PIL import Image, ImageDraw, ImageFont

from sanct_common import Cv, C, h2


ROOT = Path(__file__).resolve().parents[2]
SHEET_PATH = ROOT / "assets" / "sprites" / "hud_icons.png"
REVIEW_PATH = ROOT / "art_review" / "hud_icons_review.png"

CELL = 24
COLS = 8
ROWS = 4
OFF = 3
LIM = 18

INK = C("#0c0a14")
WHITE = C("#ffffff")
HOT = C("#fffbea")

GOLD_D = C("#8f5e26")
GOLD = C("#e3b955")
GOLD_L = C("#ffe596")
WOOD_D = C("#4a2c1d")
WOOD = C("#9a6238")
WOOD_L = C("#c98d54")
STEEL_D = C("#39415a")
STEEL = C("#7d8aa8")
STEEL_L = C("#c3d0e8")
RED_D = C("#8c1f36")
RED = C("#e0344f")
RED_L = C("#ff7282")
VIOLET_D = C("#4c2a80")
VIOLET = C("#9a6ad8")
VIOLET_L = C("#d6b4ff")
PALE_D = C("#7c8294")
PALE = C("#c9cede")
PALE_L = C("#f2f4ff")
CYAN_D = C("#1b5a86")
CYAN = C("#35b8d8")
CYAN_L = C("#9defff")
BONE_D = C("#8b8b9c")
BONE = C("#d6d6e4")
BONE_L = C("#ffffff")
GREEN_D = C("#24503a")
GREEN = C("#5fa64a")
GREEN_L = C("#9fd86a")
EMBER_D = C("#a3302a")
EMBER = C("#f06a2a")
EMBER_L = C("#ffb43c")
BLUE_D = C("#1d4a8c")
BLUE = C("#4aa6ef")
BLUE_L = C("#b8f3ff")
STONE_D = C("#4a4d68")
STONE = C("#8e93b4")
STONE_L = C("#d8dcec")

NAMES = [
    "coin", "supplies", "troops", "heart", "gem", "flag", "clock", "skull",
    "sword", "shield", "ember", "sap", "abyss", "blessing", "castle", "core",
    "cmd_attack", "cmd_defend", "cmd_follow", "cmd_regroup", "wifi", "boss", "lock", "star",
]


def with_alpha(c, a):
    return (c[0], c[1], c[2], max(0, min(255, int(a))))


class Icon:
    def __init__(self):
        self.cv = Cv(CELL, CELL)

    def set(self, x, y, c):
        x, y = int(x), int(y)
        if 0 <= x < LIM and 0 <= y < LIM:
            self.cv.set(x + OFF, y + OFF, c)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(min(y0, y1)), int(max(y0, y1)) + 1):
            for x in range(int(min(x0, x1)), int(max(x0, x1)) + 1):
                self.set(x, y, c)

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / max(1, n)
            self.set(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t), c)

    def thick_line(self, x0, y0, x1, y1, c, thick=2):
        dx, dy = x1 - x0, y1 - y0
        ln = max(1.0, math.hypot(dx, dy))
        px, py = -dy / ln, dx / ln
        for k in range(thick):
            off = k - (thick - 1) / 2.0
            self.line(x0 + px * off, y0 + py * off, x1 + px * off, y1 + py * off, c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.set(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / max(0.5, rx)) ** 2 + ((y - cy) / max(0.5, ry)) ** 2 <= 1.0:
                    self.set(x, y, c)

    def ring(self, cx, cy, r0, r1, c):
        for y in range(int(cy - r1 - 1), int(cy + r1 + 2)):
            for x in range(int(cx - r1 - 1), int(cx + r1 + 2)):
                d2 = (x - cx) ** 2 + (y - cy) ** 2
                if r0 * r0 <= d2 <= r1 * r1:
                    self.set(x, y, c)

    def poly(self, pts, c):
        pts = [(p[0] + OFF, p[1] + OFF) for p in pts]
        ys = [p[1] for p in pts]
        if not ys:
            return
        for y in range(max(OFF, int(min(ys))), min(CELL - 1, int(max(ys))) + 1):
            xs = []
            n = len(pts)
            for j in range(n):
                (ax, ay), (bx, by) = pts[j], pts[(j + 1) % n]
                if (ay <= y + 0.5 < by) or (by <= y + 0.5 < ay):
                    xs.append(ax + (y + 0.5 - ay) * (bx - ax) / (by - ay))
            xs.sort()
            for j in range(0, len(xs) - 1, 2):
                for x in range(round(xs[j]), round(xs[j + 1])):
                    self.set(x - OFF, y - OFF, c)

    def arc(self, cx, cy, r, a0, a1, c, thick=1, step=3):
        for deg in range(int(a0), int(a1) + 1, step):
            a = math.radians(deg)
            ca, sa = math.cos(a), math.sin(a)
            for k in range(thick):
                rr = r - 0.7 * k
                self.set(round(cx + rr * ca), round(cy + rr * sa), c)


def star_points(cx, cy, outer, inner):
    pts = []
    for k in range(10):
        a = -math.pi / 2 + k * math.pi / 5
        r = outer if k % 2 == 0 else inner
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def finish(icon, glow_color):
    src = icon.cv
    shape = [[src.px[x, y][3] > 128 for x in range(CELL)] for y in range(CELL)]
    outline = set()
    for y in range(CELL):
        for x in range(CELL):
            if not shape[y][x]:
                continue
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    if dx == 0 and dy == 0:
                        continue
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < CELL and 0 <= yy < CELL and not shape[yy][xx]:
                        outline.add((xx, yy))
    result = Cv(CELL, CELL)
    for y in range(CELL):
        for x in range(CELL):
            if shape[y][x] or (x, y) in outline:
                continue
            best = 100.0
            for sy in range(CELL):
                for sx in range(CELL):
                    if shape[sy][sx]:
                        d2 = (x - sx) ** 2 + (y - sy) ** 2
                        if d2 < best:
                            best = d2
            if best > 6.25:
                continue
            if best <= 4.0:
                a = 52
            elif best <= 5.0:
                a = 34
            else:
                a = 24
            a += int(h2(x, y, 17) * 10) - 5
            result.set(x, y, with_alpha(glow_color, a))
    for y in range(CELL):
        for x in range(CELL):
            if shape[y][x]:
                result.set(x, y, src.px[x, y])
    for x, y in outline:
        result.set(x, y, INK)
    return result


def draw_coin(i):
    cx, cy = 8.5, 8.5
    i.disc(cx, cy, 7.1, GOLD)
    i.ring(cx, cy, 6.1, 7.1, GOLD_D)
    i.disc(cx, cy, 5.3, GOLD)
    i.ring(cx, cy, 4.7, 5.3, GOLD_L)
    i.arc(cx, cy, 5.5, 190, 260, HOT, step=4)
    i.arc(cx, cy, 6.6, 15, 105, GOLD_D, step=4)
    for x, y in [(8, 5), (8, 6), (7, 7), (8, 7), (9, 7), (8, 8), (8, 9), (6, 8), (10, 8), (8, 10)]:
        i.set(x, y, GOLD_L)
    i.set(5, 5, HOT)
    i.set(6, 4, HOT)


def draw_supplies(i):
    i.rect(2, 4, 15, 15, WOOD)
    i.rect(2, 4, 15, 5, WOOD_L)
    i.rect(2, 14, 15, 15, WOOD_D)
    i.line(2, 9, 15, 9, WOOD_D)
    i.line(8, 5, 8, 14, WOOD_D)
    for x0 in (4, 12):
        i.rect(x0, 4, x0 + 1, 15, STEEL)
        i.rect(x0, 4, x0, 15, STEEL_L)
        i.rect(x0 + 1, 4, x0 + 1, 15, STEEL_D)
        for yy in (6, 13):
            i.set(x0, yy, HOT)
    for x, y in [(6, 7), (10, 7), (6, 12), (11, 12)]:
        i.set(x, y, WOOD_L)


def draw_troops(i):
    i.poly([(2, 9), (3, 6), (5, 3), (8, 2), (11, 2), (14, 4), (15, 8), (15, 12), (13, 15), (5, 15), (3, 13)], STEEL)
    i.poly([(11, 3), (14, 4), (15, 8), (15, 12), (13, 15), (10, 15), (11, 10)], STEEL_D)
    i.poly([(3, 7), (5, 3), (8, 2), (10, 2), (8, 4), (6, 6), (4, 8)], STEEL_L)
    i.rect(4, 8, 13, 9, INK)
    i.rect(4, 7, 13, 7, STEEL_L)
    for x in (6, 8, 10):
        i.rect(x, 12, x, 13, INK)
    i.set(6, 3, HOT)
    i.set(7, 3, HOT)


def draw_heart(i):
    rows = {
        3: [(3, 5), (12, 14)],
        4: [(2, 6), (11, 15)],
        5: [(2, 7), (10, 15)],
        6: [(2, 15)],
        7: [(2, 15)],
        8: [(3, 14)],
        9: [(4, 13)],
        10: [(5, 12)],
        11: [(6, 11)],
        12: [(7, 10)],
        13: [(8, 9)],
    }
    pixels = []
    for y, segments in rows.items():
        for x0, x1 in segments:
            for x in range(x0, x1 + 1):
                pixels.append((x, y))
                i.set(x, y, RED)
    for x, y in pixels:
        if x >= 11 or y >= 10:
            i.set(x, y, RED_D)
        elif x <= 5 and y <= 6:
            i.set(x, y, RED_L)
    i.rect(4, 4, 5, 5, HOT)
    i.set(3, 5, HOT)
    i.set(6, 4, HOT)
    i.set(7, 4, HOT)
    i.set(10, 4, RED_L)


def draw_gem(i):
    i.poly([(5, 2), (12, 2), (16, 7), (9, 16), (2, 7)], VIOLET)
    i.poly([(5, 2), (9, 2), (7, 7), (2, 7)], VIOLET_L)
    i.poly([(9, 2), (12, 2), (16, 7), (10, 7)], VIOLET_D)
    i.poly([(2, 7), (7, 7), (9, 16)], VIOLET_D)
    i.poly([(7, 7), (10, 7), (9, 16)], VIOLET)
    i.line(15, 7, 9, 15, VIOLET_L)
    i.line(5, 2, 7, 7, HOT)
    i.set(6, 3, HOT)
    i.set(7, 3, HOT)


def draw_flag(i):
    i.rect(2, 2, 3, 16, STEEL_D)
    i.rect(2, 2, 2, 15, STEEL_L)
    i.disc(2.5, 2.5, 1.4, GOLD)
    i.set(2, 2, HOT)
    i.poly([(4, 3), (8, 3), (11, 4), (14, 3), (16, 3), (16, 8), (13, 9), (10, 8), (7, 9), (4, 9)], PALE)
    i.poly([(4, 7), (7, 8), (10, 7), (13, 8), (16, 8), (16, 9), (13, 10), (10, 9), (7, 10), (4, 10)], PALE_D)
    i.line(4, 4, 8, 4, PALE_L)
    i.line(10, 4, 14, 4, PALE_L)
    i.set(6, 5, HOT)
    i.set(7, 5, HOT)


def draw_clock(i):
    i.rect(2, 2, 15, 3, STEEL)
    i.rect(2, 2, 15, 2, STEEL_L)
    i.rect(2, 14, 15, 15, STEEL)
    i.rect(2, 15, 15, 15, STEEL_D)
    i.poly([(4, 4), (13, 4), (9.5, 8.5), (8, 8.5)], CYAN_D)
    i.poly([(8, 9), (9.5, 9), (13, 14), (4, 14)], CYAN_D)
    i.poly([(5, 5), (12, 5), (9, 8), (8, 8)], CYAN)
    i.poly([(8, 10), (9, 10), (11, 13), (6, 13)], CYAN)
    i.poly([(6, 13), (11, 13), (9, 11), (8, 12)], CYAN_L)
    i.rect(8, 7, 9, 9, CYAN_L)
    i.set(8, 6, HOT)
    i.set(9, 6, HOT)


def draw_skull(i):
    i.ellipse(8.5, 7.5, 6.5, 5.8, BONE)
    i.poly([(3, 10), (14, 10), (13, 13), (5, 13)], BONE_D)
    i.rect(5, 12, 12, 15, BONE)
    i.rect(5, 14, 12, 15, BONE_D)
    for cx in (5.5, 11.5):
        i.disc(cx, 8, 2.1, INK)
    i.poly([(8, 10), (9, 10), (8.5, 12)], INK)
    for x in (7, 9, 11):
        i.rect(x, 13, x, 15, INK)
    i.poly([(3, 6), (5, 3), (8, 2), (10, 2), (7, 4), (5, 7)], BONE_L)
    i.set(5, 6, HOT)
    i.set(4, 8, BONE_L)
    i.set(13, 8, BONE_L)


def draw_sword(i):
    i.poly([(8, 1), (10, 4), (10, 11), (7, 11), (7, 4)], STEEL)
    i.poly([(9, 4), (10, 4), (10, 11), (9, 11)], STEEL_D)
    i.rect(7, 4, 7, 10, STEEL_L)
    i.set(8, 2, HOT)
    i.set(8, 3, HOT)
    i.rect(3, 12, 14, 13, GOLD)
    i.rect(3, 12, 14, 12, GOLD_L)
    i.rect(8, 14, 9, 16, WOOD_D)
    i.rect(8, 14, 8, 16, WOOD)
    i.disc(8.5, 16, 1.4, GOLD)
    i.set(8, 16, HOT)


def draw_shield(i):
    i.poly([(3, 3), (14, 3), (15, 8), (13, 12), (8.5, 16), (4, 12), (2, 8)], BLUE)
    i.poly([(4, 4), (13, 4), (14, 8), (12, 11), (8.5, 14), (5, 11), (3, 8)], BLUE_L)
    i.poly([(9, 4), (13, 4), (14, 8), (12, 11), (8.5, 14), (8.5, 4)], BLUE_D)
    i.poly([(4, 7), (8.5, 10), (13, 7), (13, 9), (8.5, 12), (4, 9)], BLUE)
    i.set(5, 5, HOT)
    i.set(6, 5, HOT)


def draw_ember(i):
    i.poly([(8, 1), (9, 4), (12, 3), (11, 7), (14, 9), (14, 12), (12, 15), (5, 15), (3, 12), (4, 8), (6, 6), (6, 3)], EMBER)
    i.poly([(11, 7), (14, 9), (14, 12), (12, 15), (9, 15), (11, 11)], EMBER_D)
    i.poly([(8, 5), (9, 8), (11, 9), (10, 13), (6, 13), (5, 11), (7, 9)], EMBER_L)
    i.poly([(8, 9), (9, 11), (8, 13), (7, 11)], HOT)
    i.set(8, 7, HOT)


def draw_sap(i):
    i.poly([(2, 15), (2, 10), (4, 6), (8, 3), (13, 2), (16, 3), (15, 7), (12, 11), (7, 14)], GREEN)
    i.poly([(2, 15), (2, 10), (4, 6), (8, 3), (9, 7), (6, 12)], GREEN_L)
    i.poly([(7, 14), (12, 11), (15, 7), (16, 3), (12, 5), (9, 9)], GREEN_D)
    i.line(3, 14, 15, 4, GREEN_L)
    i.line(7, 10, 6, 6, GREEN_D)
    i.line(10, 7, 12, 7, GREEN_D)
    i.set(5, 5, HOT)


def draw_abyss(i):
    i.arc(8.5, 8.5, 7.2, 25, 320, CYAN_D, thick=2, step=1)
    i.arc(8.5, 8.5, 4.9, 110, 405, CYAN, thick=2, step=1)
    i.arc(8.5, 8.5, 2.6, 195, 490, CYAN_L, thick=2, step=1)
    i.disc(8.5, 8.5, 1.2, HOT)
    i.set(2, 3, CYAN_L)
    i.set(15, 14, CYAN_L)


def draw_blessing(i):
    i.rect(5, 12, 12, 16, GOLD_D)
    i.rect(6, 12, 11, 15, GOLD)
    i.poly([(3, 6), (4, 4), (7, 3), (11, 3), (14, 5), (15, 8), (14, 11), (11, 13), (5, 13), (3, 10)], GOLD)
    for x in (4, 7, 10, 13):
        i.rect(x, 4, x + 1, 6, GOLD_L)
        i.set(x, 4, HOT)
    i.poly([(13, 7), (16, 8), (16, 10), (14, 11), (12, 9)], GOLD_L)
    i.poly([(5, 11), (14, 11), (11, 13), (5, 13)], GOLD_D)
    i.set(8, 1, HOT)
    i.set(5, 2, GOLD_L)
    i.set(11, 2, GOLD_L)


def draw_castle(i):
    for x0 in (1, 13):
        i.rect(x0, 7, x0 + 3, 15, STONE)
        i.rect(x0, 7, x0 + 3, 7, STONE_L)
        i.rect(x0 + 3, 8, x0 + 3, 15, STONE_D)
        i.rect(x0, 5, x0 + 1, 7, STONE)
        i.rect(x0 + 3, 5, x0 + 3, 7, STONE)
    i.rect(5, 4, 12, 15, STONE)
    i.rect(5, 4, 5, 15, STONE_L)
    i.rect(12, 4, 12, 15, STONE_D)
    for x in (5, 8, 11):
        i.rect(x, 2, x + 1, 4, STONE)
        i.rect(x, 2, x + 1, 2, STONE_L)
    for x in (6, 11):
        i.rect(x, 8, x, 9, INK)
    i.rect(8, 10, 9, 10, INK)
    i.rect(7, 11, 10, 15, INK)
    i.rect(8, 13, 9, 15, WOOD_D)
    i.set(8, 12, STONE_L)


def draw_core(i):
    i.poly([(8, 2), (12, 6), (12, 11), (8, 15), (4, 11), (4, 6)], BLUE_D)
    i.poly([(8, 3), (11, 7), (8, 13), (5, 7)], BLUE)
    i.poly([(8, 4), (10, 7), (8, 11), (6, 7)], BLUE_L)
    i.rect(7, 7, 9, 9, HOT)
    for x0, y0, x1, y1 in [(8, 0, 8, 1), (8, 16, 8, 17), (0, 8, 1, 8), (16, 8, 17, 8), (2, 2, 3, 3), (14, 2, 15, 3), (2, 14, 3, 15), (14, 14, 15, 15)]:
        i.line(x0, y0, x1, y1, CYAN_L)


def draw_cmd_attack(i):
    i.poly([(7, 7), (14, 7), (16, 8), (14, 10), (7, 10)], STEEL)
    i.rect(7, 7, 14, 7, STEEL_L)
    i.rect(7, 9, 14, 9, STEEL_D)
    i.set(15, 8, HOT)
    i.rect(5, 4, 6, 13, GOLD)
    i.rect(5, 4, 5, 13, GOLD_L)
    i.rect(2, 7, 4, 10, WOOD_D)
    i.rect(2, 8, 4, 9, WOOD)
    i.line(2, 14, 13, 14, CYAN_L)
    i.poly([(13, 12), (16, 14), (13, 16)], CYAN_L)
    i.set(14, 14, HOT)


def draw_cmd_defend(i):
    i.poly([(3, 3), (14, 3), (15, 8), (13, 12), (8.5, 16), (4, 12), (2, 8)], BLUE)
    i.poly([(4, 4), (13, 4), (14, 8), (12, 11), (8.5, 14), (5, 11), (3, 8)], BLUE_L)
    i.poly([(9, 4), (13, 4), (14, 8), (12, 11), (8.5, 14), (8.5, 4)], BLUE_D)
    i.poly(star_points(8.5, 9, 4.4, 1.9), GOLD)
    i.line(8.5, 5.5, 8.5, 12, GOLD_L)
    i.line(5, 8, 12, 10, GOLD_L)
    i.set(8, 7, HOT)


def footprint(i, cx, cy, angle):
    ca, sa = math.cos(angle), math.sin(angle)
    points = []
    for y in range(-4, 5):
        for x in range(-2, 3):
            if (x / 2.3) ** 2 + (y / 3.8) ** 2 <= 1.0:
                xx = round(cx + x * ca - y * sa)
                yy = round(cy + x * sa + y * ca)
                points.append((xx, yy, y))
    for x, y, ly in points:
        i.set(x, y, PALE_D if ly > 3 else PALE)
    for tx, ty in [(-2, -5), (0, -6), (2, -5)]:
        i.set(round(cx + tx * ca - ty * sa), round(cy + tx * sa + ty * ca), PALE_L)
    i.set(round(cx - 1 * ca + 3 * sa), round(cy - 1 * sa + 3 * ca), HOT)


def draw_cmd_follow(i):
    footprint(i, 6, 5, -0.35)
    footprint(i, 12, 13, 0.35)


def draw_cmd_regroup(i):
    cx, cy = 8.5, 8.5
    for x0, y0, x1, y1 in [(2, 2, 7, 7), (15, 2, 10, 7), (8, 16, 8, 10)]:
        i.thick_line(x0, y0, x1, y1, CYAN, 3)
        dx, dy = x1 - x0, y1 - y0
        ln = max(1.0, math.hypot(dx, dy))
        ux, uy = dx / ln, dy / ln
        px, py = -uy, ux
        bx, by = x1 - ux * 3, y1 - uy * 3
        i.poly([(x1, y1), (bx + px * 2.5, by + py * 2.5), (bx - px * 2.5, by - py * 2.5)], CYAN_L)
    i.disc(cx, cy, 1.6, HOT)


def draw_wifi(i):
    cx, cy = 8.5, 15.0
    i.arc(cx, cy, 3.2, 205, 335, CYAN_L, thick=2, step=1)
    i.arc(cx, cy, 6.0, 210, 330, CYAN, thick=2, step=1)
    i.arc(cx, cy, 8.6, 215, 325, CYAN_D, thick=2, step=1)
    i.disc(cx, cy, 1.5, HOT)


def draw_boss(i):
    i.poly([(3, 3), (13, 2), (16, 6), (15, 13), (11, 16), (6, 15), (2, 12), (2, 6)], STONE)
    i.poly([(9, 2), (13, 2), (16, 6), (15, 13), (11, 16), (10, 10)], STONE_D)
    i.poly([(3, 4), (6, 3), (8, 3), (5, 6), (3, 9)], STONE_L)
    i.rect(4, 6, 7, 7, STONE_D)
    i.rect(10, 6, 13, 7, STONE_D)
    i.rect(5, 8, 7, 9, EMBER)
    i.rect(10, 8, 12, 9, EMBER)
    i.set(6, 8, HOT)
    i.set(11, 8, HOT)
    i.line(8, 3, 9, 6, STONE_D)
    i.line(9, 6, 8, 9, STONE_D)
    for x in (6, 8, 10, 12):
        i.rect(x, 12, x, 13, INK)


def draw_lock(i):
    i.arc(8.5, 8.0, 5.2, 180, 360, STEEL_L, thick=2, step=4)
    i.arc(8.5, 8.0, 4.5, 180, 360, STEEL_D, thick=1, step=4)
    i.poly([(3, 8), (14, 8), (15, 10), (15, 15), (13, 16), (4, 16), (2, 15), (2, 10)], GOLD)
    i.rect(3, 9, 14, 9, GOLD_L)
    i.poly([(12, 9), (15, 10), (15, 15), (13, 16), (11, 16), (12, 12)], GOLD_D)
    i.disc(8.5, 11, 1.7, INK)
    i.poly([(8, 12), (9, 12), (9.5, 15), (7.5, 15)], INK)
    i.set(8, 10, HOT)


def draw_star(i):
    pts = star_points(8.5, 8.5, 7.2, 3.1)
    i.poly(pts, GOLD)
    for k, p in enumerate(pts[::2]):
        i.line(8.5, 8.5, p[0], p[1], GOLD_L if k % 2 == 0 else GOLD_D)
    i.set(8, 5, HOT)
    i.set(7, 6, HOT)


DRAW = [
    (draw_coin, GOLD),
    (draw_supplies, WOOD),
    (draw_troops, STEEL),
    (draw_heart, RED),
    (draw_gem, VIOLET),
    (draw_flag, PALE),
    (draw_clock, CYAN),
    (draw_skull, BONE),
    (draw_sword, STEEL),
    (draw_shield, BLUE),
    (draw_ember, EMBER),
    (draw_sap, GREEN),
    (draw_abyss, CYAN),
    (draw_blessing, GOLD),
    (draw_castle, STONE),
    (draw_core, BLUE),
    (draw_cmd_attack, STEEL),
    (draw_cmd_defend, BLUE),
    (draw_cmd_follow, PALE),
    (draw_cmd_regroup, CYAN),
    (draw_wifi, CYAN),
    (draw_boss, EMBER),
    (draw_lock, GOLD),
    (draw_star, GOLD),
]


def build_icons():
    icons = []
    for draw, glow in DRAW:
        icon = Icon()
        draw(icon)
        icons.append(finish(icon, glow))
    return icons


def build_sheet(icons):
    sheet = Image.new("RGBA", (CELL * COLS, CELL * ROWS), (0, 0, 0, 0))
    for index, icon in enumerate(icons):
        x = (index % COLS) * CELL
        y = (index // COLS) * CELL
        sheet.paste(icon.im, (x, y), icon.im)
    return sheet


def load_font(size):
    for name in ("DejaVuSans.ttf", "Consola.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            continue
    return ImageFont.load_default()


def text_width(draw, text, font):
    if hasattr(draw, "textbbox"):
        box = draw.textbbox((0, 0), text, font=font)
        return box[2] - box[0]
    return draw.textsize(text, font=font)[0]


def build_review(icons):
    scale = 4
    cell = CELL * scale
    margin = 12
    top = 46
    label_h = 26
    width = margin * 2 + COLS * cell
    height = top + ROWS * (cell + label_h) + margin
    out = Image.new("RGB", (width, height), (18, 16, 28))
    draw = ImageDraw.Draw(out)
    title_font = load_font(18)
    label_font = load_font(13)
    draw.text((margin, 12), "HUD ICONS 24x24 / 4x", font=title_font, fill=(227, 185, 85))
    for index in range(COLS * ROWS):
        col, row = index % COLS, index // COLS
        x = margin + col * cell
        y = top + row * (cell + label_h)
        draw.rectangle((x, y, x + cell - 1, y + cell - 1), outline=(35, 31, 49))
        if index < len(icons):
            tile = icons[index].im.resize((cell, cell), Image.NEAREST)
            out.paste(tile, (x, y), tile)
            label = "%02d %s" % (index, NAMES[index])
        else:
            label = "%02d vazio" % index
        tw = text_width(draw, label, label_font)
        draw.text((x + (cell - tw) // 2, y + cell + 5), label, font=label_font, fill=((207, 207, 226) if index < len(icons) else (91, 86, 108)))
    return out


def main():
    icons = build_icons()
    SHEET_PATH.parent.mkdir(parents=True, exist_ok=True)
    REVIEW_PATH.parent.mkdir(parents=True, exist_ok=True)
    build_sheet(icons).save(SHEET_PATH)
    build_review(icons).save(REVIEW_PATH)
    print("hud icons: %s (%dx%d), %s" % (SHEET_PATH, CELL * COLS, CELL * ROWS, REVIEW_PATH))


if __name__ == "__main__":
    main()
