"""Gerador da arte dos pets de benção e da Nina, a gata curandeira."""
import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
PETS_PATH = ROOT / "assets" / "sprites" / "pets.png"
NINA_PATH = ROOT / "assets" / "sprites" / "nina.png"
REVIEW_PATH = ROOT / "art_review" / "pets_nina_review.png"


def C(value, alpha=255):
    s = value.lstrip("#")
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), alpha)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (a[3],)


INK = C("#17121f")
WHITE = C("#ffffff")

PET_SPECS = [
    {
        "name": "ember",
        "shadow": C("#5a1418"),
        "body": C("#b33a2b"),
        "light": C("#e05a3a"),
        "eye": C("#ffb347"),
        "eye_light": C("#fff0a0"),
        "accent": C("#ff6a2a"),
        "blush": C("#ff8a9a"),
    },
    {
        "name": "sap",
        "shadow": C("#2b5a2f"),
        "body": C("#5f9f45"),
        "light": C("#93c95d"),
        "eye": C("#b8f05a"),
        "eye_light": C("#efffc0"),
        "accent": C("#7dd35a"),
        "blush": C("#ff9aaa"),
    },
    {
        "name": "abyss",
        "shadow": C("#0f3550"),
        "body": C("#246987"),
        "light": C("#4ea2b8"),
        "eye": C("#67e8ff"),
        "eye_light": C("#d8ffff"),
        "accent": C("#58d2cf"),
        "blush": C("#ff98ad"),
    },
    {
        "name": "bless",
        "shadow": C("#34343d"),
        "body": C("#64646f"),
        "light": C("#90909b"),
        "eye": C("#ffc857"),
        "eye_light": C("#fff2b0"),
        "accent": C("#ff7a3c"),
        "blush": C("#ff97a8"),
    },
]

FUR_D = C("#4d4a57")
FUR_M = C("#777484")
FUR_L = C("#a09cab")
FUR_H = C("#c9c5cf")
STRIPE_D = C("#34303f")
STRIPE_M = C("#464252")
CREAM_D = C("#d8cdb4")
CREAM = C("#f2e8cf")
CREAM_L = C("#fffaf0")
EAR_INNER = C("#c48f95")
NOSE = C("#e8899b")
EYE_D = C("#173a25")
EYE_M = C("#43bd5f")
EYE_L = C("#a4f58f")
COLLAR_D = C("#1d7a45")
COLLAR = C("#35c46a")
COLLAR_L = C("#8bf39a")
GOLD_D = C("#a8772e")
GOLD = C("#ffd977")
GEM = C("#b6ff7a")
AURA = C("#5dff9a", 78)
AURA_IN = C("#b9ffcf", 54)
HEART = C("#6dff8c")
HEART_L = C("#ddffae")
CROSS = C("#8dffb0")


class Cv:
    def __init__(self, w, h):
        self.w = w
        self.h = h
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        self.px = self.im.load()

    def get(self, x, y):
        x = int(round(x))
        y = int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.px[x, y]
        return (0, 0, 0, 0)

    def set(self, x, y, color):
        if color is None:
            return
        x = int(round(x))
        y = int(round(y))
        if not (0 <= x < self.w and 0 <= y < self.h):
            return
        if color[3] >= 255:
            self.px[x, y] = color
            return
        if color[3] <= 0:
            return
        old = self.px[x, y]
        if old[3] == 0:
            self.px[x, y] = color
            return
        na = color[3] / 255.0
        oa = old[3] / 255.0
        out = na + oa * (1 - na)
        self.px[x, y] = tuple(
            int((color[i] * na + old[i] * oa * (1 - na)) / out) for i in range(3)
        ) + (int(out * 255),)

    def rect(self, x0, y0, x1, y1, color):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.set(x, y, color)

    def line(self, x0, y0, x1, y1, color):
        steps = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(steps + 1):
            t = i / steps
            self.set(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, color)

    def ellipse(self, cx, cy, rx, ry, color):
        rx = max(0.5, rx)
        ry = max(0.5, ry)
        for y in range(max(0, int(cy - ry - 1)), min(self.h, int(cy + ry + 2))):
            for x in range(max(0, int(cx - rx - 1)), min(self.w, int(cx + rx + 2))):
                dx = (x + 0.5 - cx) / rx
                dy = (y + 0.5 - cy) / ry
                if dx * dx + dy * dy <= 1.0:
                    self.set(x, y, color)

    def disc(self, cx, cy, r, color):
        self.ellipse(cx, cy, r, r, color)

    def poly(self, points, color):
        ys = [p[1] for p in points]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            xs = []
            for i in range(len(points)):
                ax, ay = points[i]
                bx, by = points[(i + 1) % len(points)]
                if (ay <= y + 0.5 < by) or (by <= y + 0.5 < ay):
                    xs.append(ax + (y + 0.5 - ay) * (bx - ax) / (by - ay))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(round(xs[i])), int(round(xs[i + 1])) + 1):
                    self.set(x, y, color)

    def outline(self, color, threshold=128):
        solid = [[self.px[x, y][3] >= threshold for x in range(self.w)] for y in range(self.h)]
        for y in range(self.h):
            for x in range(self.w):
                if solid[y][x]:
                    continue
                if (
                    (x > 0 and solid[y][x - 1])
                    or (x < self.w - 1 and solid[y][x + 1])
                    or (y > 0 and solid[y - 1][x])
                    or (y < self.h - 1 and solid[y + 1][x])
                ):
                    self.px[x, y] = color

    def paste(self, other, ox, oy):
        for y in range(other.h):
            for x in range(other.w):
                color = other.px[x, y]
                if color[3]:
                    self.set(ox + x, oy + y, color)


def stroke(cv, points, radii, color):
    for i in range(len(points) - 1):
        x0, y0 = points[i]
        x1, y1 = points[i + 1]
        steps = max(2, int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1)
        for step in range(steps + 1):
            t = step / steps
            x = x0 + (x1 - x0) * t
            y = y0 + (y1 - y0) * t
            r = radii[i] + (radii[i + 1] - radii[i]) * t
            cv.disc(x, y, r, color)


def paint_if_filled(cv, x, y, color):
    if cv.get(x, y)[3] >= 128:
        cv.set(x, y, color)


def tail_stripes(cv, points, count, color):
    lengths = []
    total = 0.0
    for i in range(len(points) - 1):
        dx = points[i + 1][0] - points[i][0]
        dy = points[i + 1][1] - points[i][1]
        ln = math.hypot(dx, dy)
        lengths.append(ln)
        total += ln
    for k in range(count):
        target = total * (k + 0.5) / count
        acc = 0.0
        for i, ln in enumerate(lengths):
            if acc + ln >= target or i == len(lengths) - 1:
                t = (target - acc) / max(0.001, ln)
                x = points[i][0] + (points[i + 1][0] - points[i][0]) * t
                y = points[i][1] + (points[i + 1][1] - points[i][1]) * t
                dx = points[i + 1][0] - points[i][0]
                dy = points[i + 1][1] - points[i][1]
                norm = max(0.001, math.hypot(dx, dy))
                nx, ny = -dy / norm, dx / norm
                for d in (-1, 0, 1):
                    paint_if_filled(cv, x + nx * d * 1.3, y + ny * d * 1.3, color)
                break
            acc += ln


def draw_pet_ears(cv, spec, cx, cy, rx, ry, bob):
    name = spec["name"]
    y = cy - int(ry) - 1 + bob
    if name == "ember":
        cv.poly([(cx - 4, y + 2), (cx - 4, y - 1), (cx - 2, y + 1)], spec["shadow"])
        cv.poly([(cx + 2, y + 1), (cx + 4, y - 1), (cx + 4, y + 2)], spec["shadow"])
        cv.set(cx - 4, y - 1, spec["accent"])
        cv.set(cx + 4, y - 1, spec["accent"])
    elif name == "sap":
        for ex in (cx - 3, cx + 3):
            cv.ellipse(ex, y, 1.4, 1.8, spec["shadow"])
            cv.ellipse(ex, y, 0.7, 1.0, spec["light"])
    elif name == "abyss":
        cv.poly([(cx - 5, y + 2), (cx - 6, y - 1), (cx - 3, y)], spec["light"])
        cv.poly([(cx + 3, y), (cx + 6, y - 1), (cx + 5, y + 2)], spec["light"])
    else:
        cv.rect(cx - 4, y - 1, cx - 3, y + 2, spec["shadow"])
        cv.rect(cx + 3, y - 1, cx + 4, y + 2, spec["shadow"])
        cv.set(cx - 4, y - 1, spec["light"])
        cv.set(cx + 4, y - 1, spec["light"])


def draw_pet_accessory(cv, spec, cx, cy, rx, bob):
    name = spec["name"]
    top = cy - int(rx) - 1 + bob
    if name == "ember":
        cv.poly([(cx, top - 1), (cx - 2, top + 2), (cx, top + 1), (cx + 2, top + 2)], spec["accent"])
        cv.set(cx, top, spec["eye_light"])
    elif name == "sap":
        cv.poly([(cx + 1, top + 1), (cx + 4, top - 1), (cx + 6, top), (cx + 4, top + 2)], spec["accent"])
        cv.line(cx + 2, top + 1, cx + 5, top, spec["light"])
    elif name == "abyss":
        cv.poly([(cx + 4, cy - 1 + bob), (cx + 7, cy - 4 + bob), (cx + 6, cy + 2 + bob)], spec["light"])
        cv.line(cx + 6, cy - 1 + bob, cx + 6, cy - 3 + bob, spec["eye"])
    else:
        cv.line(cx, top + 1, cx - 1, top + 3, spec["accent"])
        cv.line(cx - 1, top + 3, cx + 1, top + 4, spec["accent"])
        cv.set(cx, top + 2, spec["eye_light"])


def draw_pet(cv, spec, frame):
    bob = [0, -1, 0, 0][frame]
    stretch = frame == 1
    cx = 8
    cy = 9 + bob
    rx = 5.5 if not stretch else 5.2
    ry = 5.5 if not stretch else 5.9

    draw_pet_ears(cv, spec, cx, cy, rx, ry, bob)
    cv.ellipse(cx, cy, rx, ry, spec["shadow"])
    cv.ellipse(cx, cy, rx - 0.9, ry - 0.9, spec["body"])
    cv.ellipse(cx - 1.2, cy - 1.4, rx - 2.4, ry - 2.4, spec["light"])
    cv.ellipse(cx + 1.8, cy + 2.0, rx - 3.8, ry - 3.8, spec["shadow"])

    draw_pet_accessory(cv, spec, cx, cy, rx, bob)

    if frame == 3:
        for ex in (cx - 3, cx + 1):
            cv.line(ex, cy + 1, ex + 2, cy + 1, INK)
            cv.line(ex, cy + 2, ex + 2, cy + 2, spec["eye"])
    else:
        for ex in (cx - 3, cx + 1):
            cv.rect(ex, cy - 1, ex + 2, cy + 2, spec["eye"])
            cv.set(ex, cy - 1, WHITE)
            cv.set(ex + 1, cy, spec["eye_light"])
            cv.set(ex + 2, cy + 2, mix(spec["eye"], spec["shadow"], 0.35))

    cv.set(cx, cy + 3, INK)
    cv.set(cx - 4, cy + 2, spec["blush"])
    cv.set(cx + 4, cy + 2, spec["blush"])
    cv.outline(INK)


def build_pets():
    sheet = Cv(64, 64)
    for row, spec in enumerate(PET_SPECS):
        for frame in range(4):
            cv = Cv(16, 16)
            draw_pet(cv, spec, frame)
            sheet.paste(cv, frame * 16, row * 16)
    return sheet.im


def draw_sparkle(cv, x, y, color):
    cv.set(x, y - 2, color)
    cv.set(x, y + 2, color)
    cv.set(x - 2, y, color)
    cv.set(x + 2, y, color)
    cv.set(x, y, WHITE)
    cv.set(x - 1, y, color)
    cv.set(x + 1, y, color)
    cv.set(x, y - 1, color)
    cv.set(x, y + 1, color)


def draw_heart(cv, x, y, color):
    rows = ["01110", "11111", "11111", "01110", "00100"]
    for yy, row in enumerate(rows):
        for xx, flag in enumerate(row):
            if flag == "1":
                cv.set(x + xx, y + yy, color)
    cv.set(x + 1, y + 1, WHITE)


def draw_cross(cv, x, y, color):
    rows = ["00100", "00100", "11111", "00100", "00100"]
    for yy, row in enumerate(rows):
        for xx, flag in enumerate(row):
            if flag == "1":
                cv.set(x + xx, y + yy, color)
    cv.set(x + 2, y + 2, WHITE)


def draw_eye(cv, ex, ey, closed=False):
    if closed:
        cv.line(ex - 3, ey + 1, ex, ey, INK)
        cv.line(ex, ey, ex + 3, ey + 1, INK)
        cv.set(ex - 2, ey + 2, CREAM_L)
        return
    cv.ellipse(ex, ey, 3.5, 4, INK)
    cv.ellipse(ex, ey + 0.5, 2.6, 3, EYE_M)
    cv.ellipse(ex - 0.6, ey - 0.5, 1.5, 1.8, EYE_L)
    cv.ellipse(ex + 0.8, ey + 0.8, 1, 1.7, EYE_D)
    cv.set(ex - 1, ey - 2, WHITE)
    cv.set(ex - 1, ey - 1, WHITE)


def draw_cat_ears(cv, cx, cy):
    cv.poly([(cx - 11, cy - 5), (cx - 13, cy - 15), (cx - 3, cy - 9)], FUR_M)
    cv.poly([(cx - 10, cy - 6), (cx - 12, cy - 13), (cx - 5, cy - 9)], EAR_INNER)
    cv.poly([(cx + 3, cy - 9), (cx + 13, cy - 15), (cx + 11, cy - 5)], FUR_M)
    cv.poly([(cx + 5, cy - 9), (cx + 12, cy - 13), (cx + 10, cy - 6)], EAR_INNER)


def draw_head(cv, cx, cy, closed=False):
    draw_cat_ears(cv, cx, cy)
    cv.ellipse(cx, cy, 12, 10, FUR_M)
    cv.ellipse(cx - 2, cy - 3, 9, 6, FUR_L)
    cv.ellipse(cx + 4, cy + 4, 7, 4.5, FUR_D)
    cv.ellipse(cx - 6, cy + 3, 4, 3, CREAM)

    cv.line(cx - 1, cy - 9, cx, cy - 5, STRIPE_D)
    cv.line(cx, cy - 9, cx + 1, cy - 5, STRIPE_D)
    cv.line(cx - 9, cy - 6, cx - 7, cy - 3, STRIPE_D)
    cv.line(cx - 10, cy - 3, cx - 8, cy, STRIPE_M)
    cv.line(cx + 9, cy - 6, cx + 7, cy - 3, STRIPE_D)
    cv.line(cx + 10, cy - 3, cx + 8, cy, STRIPE_M)

    cv.ellipse(cx, cy + 5, 7, 4, CREAM)
    cv.ellipse(cx - 4, cy + 5, 3, 2.5, CREAM_L)
    cv.ellipse(cx + 4, cy + 5, 3, 2.5, CREAM_L)
    draw_eye(cv, cx - 6, cy - 1, closed)
    draw_eye(cv, cx + 6, cy - 1, closed)

    cv.poly([(cx - 1, cy + 3), (cx + 1, cy + 3), (cx, cy + 5)], NOSE)
    cv.line(cx, cy + 5, cx - 2, cy + 7, STRIPE_D)
    cv.line(cx, cy + 5, cx + 2, cy + 7, STRIPE_D)
    cv.line(cx - 7, cy + 5, cx - 14, cy + 3, FUR_H)
    cv.line(cx - 7, cy + 7, cx - 14, cy + 8, FUR_H)
    cv.line(cx + 7, cy + 5, cx + 14, cy + 3, FUR_H)
    cv.line(cx + 7, cy + 7, cx + 14, cy + 8, FUR_H)


def draw_collar(cv, cx, y):
    cv.rect(cx - 11, y, cx + 11, y + 2, COLLAR_D)
    cv.rect(cx - 10, y, cx + 10, y + 1, COLLAR)
    cv.rect(cx - 8, y, cx + 5, y, COLLAR_L)
    cv.ellipse(cx, y + 4, 3, 3, GOLD_D)
    cv.ellipse(cx, y + 4, 2, 2, GOLD)
    cv.set(cx, y + 4, GEM)


def draw_paw(cv, cx, cy, rx, ry, raised=False):
    cv.ellipse(cx, cy, rx, ry, FUR_M)
    cv.ellipse(cx - 0.8, cy - 1, rx - 1, ry - 1, FUR_L)
    cv.ellipse(cx, cy + ry - 1.2, rx - 1.2, ry - 1, CREAM)
    cv.line(cx - rx + 1, cy - 1, cx - 1, cy - 1, STRIPE_D)
    cv.line(cx + 1, cy - 1, cx + rx - 1, cy - 1, STRIPE_D)
    if raised:
        cv.set(cx - 1, cy + ry - 1, CREAM_L)
        cv.set(cx + 1, cy + ry - 1, CREAM_L)


def draw_cat_tail(cv, points, radii):
    stroke(cv, points, radii, FUR_M)
    highlight = [(x - 1, y - 1) for x, y in points]
    for i in range(len(points) - 1):
        x0, y0 = highlight[i]
        x1, y1 = highlight[i + 1]
        steps = max(2, int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1)
        for step in range(steps + 1):
            t = step / steps
            x = x0 + (x1 - x0) * t
            y = y0 + (y1 - y0) * t
            r = max(0.5, radii[i] - 1)
            for dy in range(-2, 3):
                for dx in range(-2, 3):
                    if dx * dx + dy * dy <= r * r:
                        paint_if_filled(cv, x + dx, y + dy, FUR_L)
    tail_stripes(cv, points, 4, STRIPE_D)


def draw_healing_fx(cv, strong):
    cv.ellipse(24, 30, 20 if strong else 17, 17 if strong else 14, AURA)
    cv.ellipse(24, 30, 15 if strong else 12, 12 if strong else 9, AURA_IN)


def draw_sitting(cv, frame):
    healing = frame in (4, 5)
    if healing:
        draw_healing_fx(cv, frame == 5)

    sway = -2 if frame == 2 else 2 if frame == 3 else 0
    tail = [(35, 40), (39, 41), (42, 38), (41, 33), (39 + sway, 29)]
    draw_cat_tail(cv, tail, [3, 3, 2.4, 2, 1.5])

    cv.ellipse(24, 36, 13, 9, FUR_M)
    cv.ellipse(22, 33, 10, 6, FUR_L)
    cv.ellipse(27, 39, 9, 5, FUR_D)
    cv.ellipse(24, 38, 7.5, 7, CREAM)
    cv.ellipse(23, 36, 5, 4, CREAM_L)

    draw_paw(cv, 16, 43, 5, 2.5)
    draw_paw(cv, 32, 43, 5, 2.5)
    draw_head(cv, 24, 21, frame in (0, 5))
    draw_collar(cv, 24, 29)

    if healing:
        draw_paw(cv, 12, 29, 4, 3, True)
        draw_paw(cv, 36, 29, 4, 3, True)
        draw_heart(cv, 7, 14, HEART)
        draw_cross(cv, 36, 15, CROSS)
        draw_heart(cv, 21, 7, HEART_L)
        if frame == 5:
            draw_cross(cv, 4, 27, CROSS)
            draw_heart(cv, 40, 25, HEART)
            draw_sparkle(cv, 15, 10, HEART_L)
            draw_sparkle(cv, 33, 9, HEART_L)
    elif frame == 7:
        draw_paw(cv, 17, 42, 4, 2.5)
        draw_paw(cv, 38, 26, 4, 3.5, True)
        cv.line(42, 21, 43, 19, FUR_H)
        cv.line(42, 24, 44, 24, FUR_H)
        cv.line(42, 27, 43, 29, FUR_H)
    else:
        draw_paw(cv, 18, 42, 4, 2.5)
        draw_paw(cv, 30, 42, 4, 2.5)
        if frame == 0:
            draw_sparkle(cv, 8, 16, CREAM_L)
            draw_sparkle(cv, 40, 14, CREAM_L)
        elif frame == 1:
            draw_sparkle(cv, 24, 5, HEART_L)


def draw_lying(cv):
    tail = [(34, 34), (39, 37), (42, 37)]
    draw_cat_tail(cv, tail, [2.8, 2.2, 1.5])

    cv.ellipse(25, 34, 14, 9, FUR_M)
    cv.ellipse(23, 31, 11, 6, FUR_L)
    cv.ellipse(28, 38, 10, 4, FUR_D)
    cv.ellipse(25, 35, 10, 6.5, CREAM)
    cv.ellipse(24, 34, 7, 4, CREAM_L)
    for x in (18, 24, 30):
        cv.line(x, 26, x + 1, 29, STRIPE_D)

    draw_cat_ears(cv, 13, 29)
    cv.ellipse(13, 29, 9, 8, FUR_M)
    cv.ellipse(11, 27, 7, 5, FUR_L)
    cv.ellipse(15, 32, 5, 3, FUR_D)
    cv.line(11, 22, 12, 26, STRIPE_D)
    cv.line(16, 22, 15, 26, STRIPE_D)
    cv.ellipse(13, 33, 6, 3.5, CREAM)
    draw_eye(cv, 10, 28, True)
    draw_eye(cv, 17, 28, True)
    cv.poly([(12, 32), (14, 32), (13, 34)], NOSE)
    cv.line(13, 34, 11, 36, STRIPE_D)
    cv.line(13, 34, 15, 36, STRIPE_D)
    cv.line(7, 34, 2, 33, FUR_H)
    cv.line(7, 36, 2, 38, FUR_H)

    cv.rect(20, 25, 22, 33, COLLAR_D)
    cv.rect(20, 25, 21, 32, COLLAR)
    cv.rect(20, 25, 20, 30, COLLAR_L)
    cv.ellipse(21, 34, 3, 3, GOLD_D)
    cv.ellipse(21, 34, 2, 2, GOLD)
    cv.set(21, 34, GEM)

    draw_paw(cv, 8, 39, 4, 2.5)
    draw_paw(cv, 17, 22, 3.5, 2.5)
    draw_paw(cv, 32, 25, 4, 2.5)
    draw_paw(cv, 34, 42, 4, 2.5)


def draw_nina(cv, frame):
    if frame == 6:
        temp = Cv(44, 48)
        draw_lying(temp)
        cv.paste(temp, 2, 0)
    else:
        draw_sitting(cv, frame)
    cv.outline(INK)


def build_nina():
    sheet = Cv(48 * 8, 48)
    for frame in range(8):
        cv = Cv(48, 48)
        draw_nina(cv, frame)
        sheet.paste(cv, frame * 48, 0)
    return sheet.im


def build_review(pets, nina):
    scale = 4
    bg = C("#1a1626")[:3]
    border = 24
    label_h = 24
    gap = 32
    pets_w = pets.width * scale
    pets_h = pets.height * scale
    nina_w = nina.width * scale
    nina_h = nina.height * scale
    width = max(pets_w, nina_w) + border * 2
    height = border + label_h + pets_h + gap + label_h + nina_h + border
    out = Image.new("RGB", (width, height), bg)
    draw = ImageDraw.Draw(out)

    draw.text((border, border), "pets.png  64x64  4x  (ember / sap / abyss / bless)", fill=(255, 225, 150))
    pets_big = pets.resize((pets_w, pets_h), Image.Resampling.NEAREST)
    out.paste(pets_big, (border, border + label_h), pets_big)

    y = border + label_h + pets_h + gap
    draw.text((border, y), "nina.png  384x48  4x  (0-1 entrada / 2-3 sentada / 4-5 curando / 6 espreguicando / 7 acenando)", fill=(255, 225, 150))
    nina_big = nina.resize((nina_w, nina_h), Image.Resampling.NEAREST)
    out.paste(nina_big, (border, y + label_h), nina_big)
    return out


def main():
    PETS_PATH.parent.mkdir(parents=True, exist_ok=True)
    REVIEW_PATH.parent.mkdir(parents=True, exist_ok=True)
    pets = build_pets()
    nina = build_nina()
    pets.save(PETS_PATH)
    nina.save(NINA_PATH)
    build_review(pets, nina).save(REVIEW_PATH)
    print("pets:", pets.size, "nina:", nina.size, "review:", REVIEW_PATH.name)


if __name__ == "__main__":
    main()
