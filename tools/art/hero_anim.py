import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from generate_art import (
    BROWN_DARK, BROWN_MED, CYAN, EMERALD_L, GOLD, HEROES,
    Pix, STEEL_L, TATTOO, TEAMS, WHITE, C, alpha_scale, draw_cape,
    draw_head, draw_legs, draw_torso, draw_weapon, hero_pose, mix, outline,
)
from sanct_common import alpha

ROOT = Path(__file__).resolve().parents[2]
SHEET_PATH = ROOT / "assets" / "sprites" / "heroes32.png"
REVIEW_PATH = ROOT / "art_review" / "heroes32_review.png"

CELL = 32
COLS = 48
ROWS = 32
SCALE = 3
OX = 4
OY = 8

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

NEW_FRAMES = set(FRAMES[41:])

AIR_FRAMES = {"jump", "apex", "fall"}
EXEMPT_FEET = AIR_FRAMES | {"roll0", "roll1", "roll2", "roll3", "wall", "dead2"}

WEAPON_LIGHT = {
    "elyel": C("#C18AEE"),
    "yohann": CYAN,
    "pedragon": STEEL_L,
    "leonhart": STEEL_L,
    "brunor": STEEL_L,
    "vithur": EMERALD_L,
    "danyel": STEEL_L,
    "carolyna": C("#FF6F91"),
}

POSES = {
    "idle0": ("idle0", {}),
    "idle1": ("idle1", {}),
    "idle2": ("idle0", {"cape": 2, "off": (8, 13)}),
    "idle3": ("idle1", {"bob": 0, "cape": 1, "hand": (15, 12)}),
    "run0": ("run0", {}),
    "run1": ("run1", {}),
    "run2": ("run2", {}),
    "run3": ("run3", {}),
    "run4": ("run0", {"cape": 4, "hand": (17, 11)}),
    "run5": ("run1", {"cape": 3, "hand": (15, 10)}),
    "jump": ("jump", {}),
    "apex": ("jump", {"bob": -1, "feet": [(0, 3), (1, 3)], "hips": [(0, -1), (0, -1)],
                      "cape": 5, "hand": (14, 9), "off": (8, 8)}),
    "fall": ("fall", {}),
    "land": ("idle0", {"bob": 1, "crouch": 3, "feet": [(-2, 0), (3, 0)],
                       "hips": [(-1, 1), (1, 1)], "cape": 5,
                       "hand": (14, 16), "off": (7, 16)}),
    "atkA_wind": ("atk0", {}),
    "atkA_strike": ("atk1", {"hand": (14, 12)}),
    "atkA_follow": ("atk2", {"hand": (15, 14), "cape": 3}),
    "atkA_recover": ("idle0", {"hand": (14, 12), "off": (9, 13), "cape": 2,
                               "feet": [(-1, 0), (2, 0)]}),
    "atkB_wind": ("idle0", {"crouch": 1, "lean": -1, "hand": (12, 14),
                            "off": (9, 13), "cape": -1, "feet": [(-2, 0), (2, 0)],
                            "hips": [(-1, 0), (1, 0)]}),
    "atkB_strike": ("idle0", {"bob": -1, "lean": 1, "hand": (15, 11),
                              "off": (9, 13), "cape": 3, "feet": [(-2, 0), (2, 0)],
                              "slash": 1}),
    "atkB_follow": ("idle0", {"lean": 1, "hand": (17, 10), "off": (9, 12),
                              "cape": 4, "feet": [(-2, 0), (3, 0)], "slash": 1}),
    "atkB_recover": ("atk2", {"hand": (15, 13), "cape": 2}),
    "heavy_wind": ("atk0", {"crouch": 1, "hand": (11, 6), "off": (8, 10),
                            "cape": -2, "feet": [(-3, 0), (3, 0)],
                            "hips": [(-1, 1), (1, 1)]}),
    "heavy_strike": ("atk2", {"bob": 1, "crouch": 2, "lean": 1, "hand": (13, 13),
                              "off": (9, 15), "cape": 6, "feet": [(-3, 0), (4, 0)],
                              "hips": [(-1, 1), (1, 1)], "slash": 1}),
    "heavy_recover": ("fall", {"crouch": 1, "hand": (15, 14), "cape": 3}),
    "cast_wind": ("cast0", {}),
    "cast_release": ("cast1", {}),
    "cast_hold": ("cast1", {"bob": 0, "hand": (16, 8)}),
    "cast_recover": ("idle0", {"hand": (15, 12), "cape": 2, "glow": 1}),
    "block": ("block", {}),
    "hurt0": ("hurt", {}),
    "hurt1": ("hurt", {"bob": 0, "crouch": 1, "lean": -2, "hand": (12, 10),
                       "off": (6, 10), "cape": 3, "feet": [(1, 0), (-1, 0)]}),
    "dead0": ("dead0", {}),
    "dead1": ("dead1", {}),
    "dead2": ("dead1", {}),
    "roll0": ("roll", {}),
    "roll1": ("roll", {}),
    "roll2": ("roll", {}),
    "roll3": ("roll", {}),
    "wall": ("jump", {"bob": -1, "lean": -1, "hand": (20, 7), "off": (12, 7),
                      "cape": 4, "feet": [(4, 0), (5, 2)], "hips": [(1, 0), (1, 0)]}),
    "dash": ("atk1", {"bob": -1, "lean": 3, "hand": (13, 11), "off": (11, 13),
                      "cape": 6, "feet": [(-3, 0), (3, 0)], "slash": 1}),
    "prejump": ("atk0", {"bob": 1, "crouch": 3, "lean": -1, "hand": (12, 14),
                         "off": (6, 15), "cape": -1, "feet": [(0, 0), (4, 0)],
                         "hips": [(0, 1), (1, 1)]}),
    "skid": ("idle0", {"bob": 1, "crouch": 2, "lean": -2, "hand": (18, 13),
                       "off": (4, 12), "cape": 6, "feet": [(-4, 0), (5, 0)],
                       "hips": [(-1, 1), (2, 1)]}),
    "turn": ("idle1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 12),
                       "off": (7, 12), "cape": 1, "feet": [(-1, 0), (2, 0)],
                       "hips": [(0, 0), (0, 0)]}),
    "runstart": ("run0", {"bob": -1, "crouch": 0, "lean": 2, "hand": (13, 11),
                          "off": (8, 10), "cape": 5, "feet": [(-3, 0), (2, 2)],
                          "hips": [(-1, 0), (1, -1)]}),
    "respawn0": ("idle0", {"bob": 2, "crouch": 3, "lean": -1, "hand": (11, 11),
                           "off": (6, 13), "cape": -2, "feet": [(0, 0), (4, 1)],
                           "hips": [(0, 2), (2, 2)]}),
    "respawn1": ("idle0", {"bob": -1, "crouch": 0, "lean": 1, "hand": (14, 7),
                           "off": (7, 11), "cape": 4, "feet": [(-2, 0), (3, 0)],
                           "hips": [(-1, 0), (1, 0)]}),
    "victory": ("cast1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 6),
                          "off": (7, 13), "cape": 5, "feet": [(-3, 0), (3, 0)],
                          "hips": [(-1, 0), (1, 0)], "glow": 1}),
}

VICTORY_POSES = {
    "elyel": ("cast1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 6),
                        "off": (7, 13), "cape": 5, "feet": [(-3, 0), (3, 0)],
                        "hips": [(-1, 0), (1, 0)], "glow": 1}),
    "yohann": ("cast1", {"bob": 0, "crouch": 0, "lean": 0, "hand": (16, 7),
                         "off": (7, 12), "cape": 4, "feet": [(-2, 0), (3, 0)],
                         "hips": [(-1, 0), (1, 0)], "glow": 2}),
    "pedragon": ("cast1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 9),
                           "off": (9, 12), "cape": 4, "feet": [(-3, 0), (3, 0)],
                           "hips": [(-1, 0), (1, 0)], "glow": 1, "block": True}),
    "leonhart": ("cast1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 6),
                           "off": (7, 12), "cape": 5, "feet": [(-3, 0), (3, 0)],
                           "hips": [(-1, 0), (1, 0)], "glow": 1}),
    "brunor": ("idle0", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 9),
                         "off": (7, 12), "cape": 4, "feet": [(-3, 0), (3, 0)],
                         "hips": [(-1, 0), (1, 0)]}),
    "vithur": ("idle0", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 8),
                         "off": (7, 11), "cape": 0, "feet": [(-2, 0), (3, 0)],
                         "hips": [(-1, 0), (1, 0)], "glow": 1}),
    "danyel": ("cast1", {"bob": 0, "crouch": 0, "lean": 0, "hand": (14, 8),
                          "off": (7, 12), "cape": 4, "feet": [(-2, 0), (3, 0)],
                          "hips": [(-1, 0), (1, 0)], "glow": 2}),
    "carolyna": ("cast1", {"bob": -1, "crouch": 0, "lean": 0, "hand": (15, 6),
                           "off": (7, 12), "cape": 5, "feet": [(-3, 0), (3, 0)],
                           "hips": [(-1, 0), (1, 0)], "glow": 1}),
}

SMEARS = {
    "atkA_strike": (-105, -2, 9),
    "atkB_strike": (40, -60, 9),
    "heavy_strike": (-100, 45, 10),
}

GLOW_FRAMES = {"cast_release"}

SKIN = {
    "elyel": C("#373143"),
    "yohann": BROWN_MED,
    "pedragon": C("#EDE3CE"),
    "leonhart": C("#E8CFA0"),
    "brunor": BROWN_DARK,
    "vithur": C("#0E1B15"),
    "danyel": C("#C79A76"),
    "carolyna": C("#F0D2B8"),
}


class OffsetPix(Pix):
    def __init__(self, w, h, ox, oy):
        super().__init__(w, h)
        self.ox = ox
        self.oy = oy
        self.clipped = 0

    def set(self, x, y, c):
        px, py = x + self.ox, y + self.oy
        if c is not None and c[3] > 0 and not (0 <= px < self.w and 0 <= py < self.h):
            self.clipped += 1
        super().set(px, py, c)


def pose_base(frame, hid=None):
    if frame == "victory" and hid is not None:
        return VICTORY_POSES[HEROES[hid]["key"]][0]
    return POSES[frame][0]


def anim_pose(frame, lag=0, hid=None):
    if frame == "victory" and hid is not None:
        base, changes = VICTORY_POSES[HEROES[hid]["key"]]
    else:
        base, changes = POSES[frame]
    p = hero_pose(base)
    p.update(changes)
    p["cape"] = max(-3, min(7, p["cape"] + lag // 2))
    return p


def hand_xy(p):
    if p["dead"]:
        return 13 + OX, 19 + OY
    if p["roll"]:
        return 14 + OX, 18 + OY
    return (p["hand"][0] + p["lean"] + OX,
            p["hand"][1] + p["bob"] + p["crouch"] + OY)


def draw_back_arm(P, p, hid):
    bx = p["off"][0] + p["lean"]
    by = p["off"][1] + p["bob"] + p["crouch"]
    if p["dead"]:
        bx, by = 6, 18
    elif p["roll"]:
        bx, by = 8, 18
    P.line(bx, by, bx - 2, by + 4, BROWN_DARK if hid == 4 else BROWN_MED, 2)
    P.put(bx - 2, by + 4, C("#B87938"))


def draw_details(P, spec, p):
    key = spec["key"]
    if key == "pedragon" and not p["dead"]:
        for rx, ry in ((8, 13), (9, 14), (7, 15)):
            P.put(rx + p["lean"], ry + p["bob"] + p["crouch"], TATTOO)
        if p["glow"]:
            P.put(8 + p["lean"], 12 + p["bob"], GOLD)
    elif key == "brunor" and not p["dead"]:
        P.rect(7 + p["lean"], 12 + p["bob"], 9 + p["lean"], 15 + p["bob"], BROWN_DARK)
        P.line(7 + p["lean"], 13 + p["bob"], 9 + p["lean"], 14 + p["bob"], C("#B87938"))
    elif key == "carolyna" and not p["dead"]:
        cx = int(OX + 12 + p["lean"] + p["bob"] * 0)
        cy = int(OY + 6 + p["bob"] + p["crouch"])
        for x, y in ((cx - 2, cy + 1), (cx - 1, cy + 2), (cx + 3, cy + 1), (cx + 2, cy + 2)):
            P.put(x, y, C("#D98A96"))
        sway = 1 if p["lean"] >= 0 else -1
        tx = int(OX + 8 + p["lean"] - sway)
        ty = int(OY + 4 + p["bob"] + p["crouch"])
        P.line(tx, ty, tx - 3 - sway, ty + 4 + sway // 2, C("#282032"))


def rotate_pixels(im, step, source=(16, 27), target=(16, 21)):
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    src = im.load()
    dst = out.load()
    angle = step * 90
    for y in range(im.height):
        for x in range(im.width):
            c = src[x, y]
            if c[3] == 0:
                continue
            dx, dy = x - source[0], y - source[1]
            if angle == 90:
                rx, ry = -dy, dx
            elif angle == 180:
                rx, ry = -dx, -dy
            elif angle == 270:
                rx, ry = dy, -dx
            else:
                rx, ry = dx, dy
            nx, ny = int(target[0] + rx), int(target[1] + ry)
            if 0 <= nx < im.width and 0 <= ny < im.height:
                dst[nx, ny] = c
    return out


def squash_pixels(im, k=0.58, pivot=31):
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    src = im.load()
    dst = out.load()
    for y in range(im.height):
        ny = int(round(pivot - (pivot - y) * k))
        if not 0 <= ny < im.height:
            continue
        for x in range(im.width):
            c = src[x, y]
            if c[3] > 0:
                dst[x, ny] = c
    return out


def squeeze_x(im, k=0.78, pivot=16):
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    src = im.load()
    dst = out.load()
    for y in range(im.height):
        for x in range(im.width):
            c = src[x, y]
            if c[3] == 0:
                continue
            nx = int(round(pivot + (x - pivot) * k))
            if 0 <= nx < im.width:
                dst[nx, y] = c
    return out


def draw_smear(fx, spec, p, frame):
    if frame not in SMEARS:
        return
    light = WEAPON_LIGHT[spec["key"]]
    hx, hy = hand_xy(p)
    if frame == "dash":
        for dy in (-2, 0, 2):
            y = int(hy + dy)
            fx.line(max(1, hx - 17), y, int(hx) - 2, y, light, 2)
            fx.line(max(1, hx - 15), y, int(hx) - 5, y, WHITE)
        return
    a0, a1, radius = SMEARS[frame]
    steps = 16
    for i in range(steps):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        for k in range(3):
            r = radius - k
            c = light if k == 0 else (mix(light, WHITE, 0.5) if k == 1 else WHITE)
            fx.set(hx + math.cos(a) * r, hy + math.sin(a) * r, c)


def draw_glow(fx, spec, p, frame):
    if frame not in GLOW_FRAMES:
        return
    color = C(spec["palette"][3])
    hx, hy = hand_xy(p)
    key = spec["key"]
    if key == "yohann":
        hx += 2
        hy -= 6
    elif key == "danyel":
        hx += 7
    else:
        hx += 2
        hy -= 1
    hx, hy = int(round(hx)), int(round(hy))
    fx.set(hx, hy, WHITE)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        fx.set(hx + dx, hy + dy, color)
    for dx, dy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        fx.set(hx + dx, hy + dy, alpha(color, 150))


def draw_impacts(fx, team, frame):
    if frame not in ("land", "heavy_strike"):
        return
    for x in (8, 9, 22, 23):
        fx.set(x, 31, alpha(team[1], 210))
        fx.set(x, 30, alpha(WHITE, 150))


def draw_wall(fx, spec, frame):
    if frame != "wall":
        return
    color = C(spec["palette"][3])
    for y in (12, 13, 26, 27):
        fx.set(31, y, alpha(color, 190))


def draw_new_fx(fx, spec, team, p, frame, hid):
    if frame not in ("prejump", "skid", "turn", "runstart", "respawn0", "respawn1", "victory"):
        return
    key = spec["key"]
    accent = C(spec["palette"][2])
    light = C(spec["palette"][3])
    hx, hy = hand_xy(p)
    if frame == "prejump":
        for x, y in ((7, 31), (8, 30), (9, 31), (23, 31)):
            fx.set(x, y, alpha(team[1], 150))
        fx.set(8, 29, alpha(WHITE, 120))
        fx.set(6, 27, alpha(accent, 150))
        fx.set(5, 28, alpha(accent, 110))
        bx = int(OX + p["off"][0] + p["lean"])
        by = int(OY + p["off"][1] + p["bob"] + p["crouch"])
        fx.line(bx, by, bx + 3, by - 2, alpha(SKIN[key], 230))
        fx.set(bx, by, alpha(SKIN[key], 250))
        fx.set(bx - 1, by, alpha(WHITE, 120))
    elif frame == "skid":
        for x, y in ((21, 31), (23, 31), (24, 30), (25, 31), (26, 30)):
            fx.set(x, y, alpha(team[1], 190))
        fx.set(24, 29, alpha(WHITE, 140))
        for y in (23, 26, 29):
            fx.set(3, y, alpha(light, 150))
            fx.set(4, y, alpha(light, 90))
        fx.set(16, 29, alpha(accent, 120))
        fx.set(12, 31, alpha(accent, 110))
    elif frame == "turn":
        cx = int(round(16 + p["lean"] * 0.78))
        cy = OY + 6 + p["bob"] + p["crouch"]
        if key == "elyel":
            fx.set(cx - 2, cy, alpha(light, 220))
            fx.set(cx - 1, cy + 1, alpha(light, 160))
            fx.set(cx, cy, alpha(C("#181620"), 200))
        elif key == "yohann":
            fx.set(cx - 2, cy, BROWN_DARK)
            fx.set(cx - 3, cy - 1, alpha(BROWN_DARK, 180))
            fx.set(cx - 4, cy - 4, alpha(C("#282132"), 190))
        elif key == "pedragon":
            fx.set(cx - 1, cy, GOLD)
            fx.set(cx - 2, cy - 1, alpha(WHITE, 200))
        elif key == "leonhart":
            fx.set(cx - 2, cy, BROWN_DARK)
            fx.set(cx, cy - 4, alpha(GOLD, 190))
        elif key == "brunor":
            fx.set(cx - 2, cy, BROWN_DARK)
            fx.set(cx - 3, cy - 1, alpha(BROWN_MED, 190))
        elif key == "vithur":
            fx.set(cx - 2, cy, EMERALD_L)
            fx.set(cx - 2, cy - 1, alpha(WHITE, 180))
        elif key == "carolyna":
            fx.set(cx - 2, cy, alpha(C("#FF6F91"), 220))
            fx.set(cx - 3, cy - 1, alpha(WHITE, 190))
            fx.set(cx + 1, cy - 4, alpha(C("#100C16"), 200))
        else:
            fx.rect(cx - 3, cy - 3, cx - 2, cy - 2, alpha(STEEL_L, 220))
            fx.rect(cx - 3, cy - 3, cx - 3, cy - 2, CYAN)
        ty = OY + 10 + p["bob"] + p["crouch"]
        fx.set(11, ty + 1, alpha(C(spec["palette"][1]), 200))
        fx.set(10, ty + 2, alpha(C(spec["palette"][0]), 190))
        fx.set(9, ty + 5, alpha(SKIN[key], 170))
        for x, y in ((7, 18), (6, 20), (7, 22)):
            fx.set(x, y, alpha(team[1], 110))
    elif frame == "runstart":
        for y in (21, 24, 27):
            fx.set(2, y, alpha(light, 170))
            fx.set(3, y, alpha(light, 110))
        fx.set(4, 26, alpha(accent, 140))
        for x, y in ((7, 31), (8, 30), (9, 31), (10, 30)):
            fx.set(x, y, alpha(team[1], 170))
        fx.set(8, 29, alpha(WHITE, 120))
    elif frame == "respawn0":
        for x, y, a in ((9, 27, 110), (12, 23, 90), (21, 25, 100),
                        (24, 20, 80), (14, 18, 70), (17, 21, 90)):
            fx.set(x, y, alpha(team[1], a))
        fx.set(12, 30, alpha(C(spec["palette"][0]), 210))
        fx.set(13, 31, alpha(C(spec["palette"][0]), 210))
        fx.set(20, 29, alpha(C(spec["palette"][1]), 200))
        fx.set(21, 30, alpha(C(spec["palette"][1]), 200))
    elif frame == "respawn1":
        for dx, dy in ((0, -3), (2, -4), (-2, -2), (4, -1)):
            fx.set(int(hx + dx), int(hy + dy), alpha(light, 180))
        fx.set(int(hx + 1), int(hy - 2), alpha(WHITE, 140))
        fx.set(10, 31, alpha(team[1], 150))
    elif key == "elyel":
        fx.ring(18, 7, 4, alpha(C("#7137A4"), 170))
        fx.set(18, 3, alpha(light, 220))
        fx.set(14, 7, alpha(GOLD, 190))
        fx.set(22, 8, alpha(light, 160))
    elif key == "yohann":
        for x, y in ((18, 10), (24, 9), (25, 15), (17, 16), (23, 6)):
            fx.set(x, y, alpha(light, 210))
        fx.set(21, 12, alpha(WHITE, 160))
    elif key == "pedragon":
        for x, y in ((19, 8), (24, 13), (27, 16), (25, 22), (21, 26)):
            fx.set(x, y, alpha(GOLD, 200))
        fx.set(25, 15, alpha(WHITE, 150))
    elif key == "leonhart":
        for x, y in ((14, 7), (16, 6), (18, 7), (12, 9)):
            fx.set(x, y, alpha(GOLD, 220))
        fx.set(16, 7, alpha(WHITE, 170))
    elif key == "brunor":
        for x, y in ((10, 12), (13, 10), (21, 11), (24, 13), (17, 8)):
            fx.set(x, y, alpha(C("#EA8840"), 200))
        fx.set(19, 12, alpha(WHITE, 140))
    elif key == "vithur":
        for x, y in ((12, 12), (15, 9), (22, 10), (24, 14), (18, 7)):
            fx.set(x, y, alpha(EMERALD_L, 200))
        fx.set(17, 11, alpha(WHITE, 150))
    elif key == "carolyna":
        accent = C("#FF6F91")
        for x, y in ((14, 8), (18, 6), (23, 8), (26, 12), (20, 16)):
            fx.set(x, y, alpha(accent, 190))
        for x, y in ((11, 13), (16, 11), (21, 14)):
            fx.set(x, y, alpha(WHITE, 140))
    else:
        for x, y in ((14, 12), (18, 10), (22, 12), (25, 16), (20, 18)):
            fx.set(x, y, alpha(CYAN, 190))
        fx.set(16, 14, alpha(GOLD, 180))


def render_frame(hid, team_idx, frame, lag=0):
    spec = HEROES[hid]
    team = TEAMS[team_idx]
    p = anim_pose(frame, lag, hid)
    P = OffsetPix(CELL, CELL, OX, OY)
    draw_cape(P, spec, team, p)
    draw_legs(P, spec, team, p)
    draw_torso(P, spec, team, p)
    draw_back_arm(P, p, hid)
    draw_head(P, spec, team, p)
    draw_weapon(P, spec, team, p, pose_base(frame, hid))
    draw_details(P, spec, p)
    im = P.im
    if frame.startswith("roll"):
        im = rotate_pixels(im, int(frame[-1]))
    elif frame == "dead2":
        im = squash_pixels(im)
    elif frame == "turn":
        im = squeeze_x(im)
    body = metrics(im)
    im = outline(im)
    fx = Pix(CELL, CELL)
    draw_smear(fx, spec, p, frame)
    draw_glow(fx, spec, p, frame)
    draw_impacts(fx, team, frame)
    draw_wall(fx, spec, frame)
    draw_new_fx(fx, spec, team, p, frame, hid)
    im = Image.alpha_composite(im, fx.im)
    if frame == "dead1":
        im = alpha_scale(im, 0.72)
    elif frame == "respawn0":
        im = alpha_scale(im, 0.86)
    return im, body, P.clipped


def metrics(im):
    px = im.load()
    pts = [(x, y) for y in range(im.height) for x in range(im.width)
           if px[x, y][3] > 0]
    if not pts:
        return None
    xs = [x for x, _ in pts]
    ys = [y for _, y in pts]
    mass = sum(px[x, y][3] for x, y in pts)
    return {
        "x0": min(xs), "x1": max(xs), "y0": min(ys), "y1": max(ys),
        "w": max(xs) - min(xs) + 1, "h": max(ys) - min(ys) + 1,
        "cx": sum(x * px[x, y][3] for x, y in pts) / mass,
        "cy": sum(y * px[x, y][3] for x, y in pts) / mass,
        "n": len(pts),
    }


def build_sheet():
    sheet = Image.new("RGBA", (CELL * COLS, CELL * ROWS), (0, 0, 0, 0))
    bodies = [[None] * COLS for _ in range(ROWS)]
    clips = [[0] * COLS for _ in range(ROWS)]
    for team_idx in range(4):
        for hid in range(8):
            row = team_idx * 8 + hid
            lag = 0
            for col, frame in enumerate(FRAMES):
                im, body, clipped = render_frame(hid, team_idx, frame, lag)
                sheet.paste(im, (col * CELL, row * CELL))
                bodies[row][col] = body
                clips[row][col] = clipped
                lag = anim_pose(frame, hid=hid)["cape"]
    return sheet, bodies, clips


def build_review(sheet):
    try:
        font = ImageFont.truetype("DejaVuSans.ttf", 10)
        small = ImageFont.truetype("DejaVuSans.ttf", 13)
    except OSError:
        font = ImageFont.load_default()
        small = ImageFont.load_default()
    head = 24
    gutter = 84
    w = gutter + COLS * CELL * SCALE
    h = head + 8 * CELL * SCALE
    out = Image.new("RGBA", (w, h), C("#2A2438"))
    d = ImageDraw.Draw(out)
    for col, name in enumerate(FRAMES):
        x = gutter + col * CELL * SCALE
        d.text((x + 2, 5), name, font=font, fill=(190, 178, 214, 255))
        d.line((x, 0, x, head), fill=(63, 54, 82, 255), width=1)
    d.line((0, head - 1, w, head - 1), fill=(96, 80, 126, 255), width=1)
    for hid in range(8):
        y = head + hid * CELL * SCALE
        d.text((4, y + 40), HEROES[hid]["name"], font=small, fill=(230, 214, 255, 255))
        d.text((4, y + 58), HEROES[hid]["attributes"]["role"][:14], font=font,
               fill=(150, 138, 178, 255))
        for col in range(COLS):
            tile = sheet.crop((col * CELL, hid * CELL, (col + 1) * CELL, (hid + 1) * CELL))
            tile = tile.resize((CELL * SCALE, CELL * SCALE), Image.Resampling.NEAREST)
            out.paste(tile, (gutter + col * CELL * SCALE, y), tile)
        d.line((0, y, w, y), fill=(63, 54, 82, 255), width=1)
    return out


def validate(sheet, bodies, clips):
    errors = []
    print("sheet:", sheet.size, "cells:", COLS, "x", ROWS)
    print("heroes:", len(HEROES), "frames:", len(FRAMES), "teams:", len(TEAMS))
    for row in range(ROWS):
        hid = row % 8
        idle = [bodies[row][c] for c in range(4)]
        ih = [m["h"] for m in idle]
        iw = [m["w"] for m in idle]
        icx = [m["cx"] for m in idle]
        if not (18 <= ih[0] <= 26):
            errors.append(f"idle height row={row} h={ih[0]}")
        if not (11 <= iw[0] <= 24):
            errors.append(f"idle width row={row} w={iw[0]}")
        if not (13 <= icx[0] <= 19):
            errors.append(f"idle center row={row} cx={icx[0]:.1f}")
        if max(ih) - min(ih) > 3 or max(iw) - min(iw) > 4:
            errors.append(f"idle constancy row={row} h={ih} w={iw}")
        for col, frame in enumerate(FRAMES):
            tile = sheet.crop((col * CELL, row * CELL, (col + 1) * CELL, (row + 1) * CELL))
            m = metrics(tile)
            if m is None:
                errors.append(f"empty row={row} col={col} frame={frame}")
                continue
            if frame not in EXEMPT_FEET and m["y1"] != 31:
                errors.append(f"feet row={row} frame={frame} y1={m['y1']}")
            if frame not in EXEMPT_FEET | {"dead0", "dead1"} and not (10 <= m["w"] <= 32 and 12 <= m["h"] <= 32):
                errors.append(f"bbox row={row} frame={frame} w={m['w']} h={m['h']}")
            m_body = bodies[row][col]
            if frame not in EXEMPT_FEET | {"dead0", "dead1"} and not (10 <= m_body["cx"] <= 22):
                errors.append(f"mass row={row} frame={frame} cx={m_body['cx']:.1f}")
            if frame in NEW_FRAMES and frame != "respawn0" and not (13 <= m_body["cx"] <= 19):
                errors.append(f"center row={row} frame={frame} cx={m_body['cx']:.1f}")
            if clips[row][col] > 24:
                errors.append(f"clip row={row} frame={frame} px={clips[row][col]}")
        widths = [m["w"] for m in bodies[row]]
        heights = [m["h"] for m in bodies[row]]
        print(f"{row // 8}/{HEROES[hid]['key']:<9} idle {iw[0]:>2}x{ih[0]:<2} "
              f"cx {icx[0]:4.1f} body {min(widths):>2}-{max(widths):<2}x"
              f"{min(heights):>2}-{max(heights):<2} clip max {max(clips[row])}")
    print("errors:", len(errors))
    for e in errors[:40]:
        print(" ", e)
    if errors:
        raise SystemExit(1)


def main():
    sheet, bodies, clips = build_sheet()
    # quadro de parede: limpa a coluna da borda (marcador solto que sobrava ali)
    px = sheet.load()
    for row in range(sheet.size[1]):
        for dx in (30, 31):
            x = 39 * 32 + dx
            r, g, b, a = px[x, row]
            if a and (px[x - 1, row][3] == 0 or dx == 31):
                px[x, row] = (0, 0, 0, 0)
    sheet.save(SHEET_PATH)
    build_review(sheet).save(REVIEW_PATH)
    validate(sheet, bodies, clips)
    print("saved:", SHEET_PATH.relative_to(ROOT).as_posix(), SHEET_PATH.stat().st_size, "bytes")
    print("saved:", REVIEW_PATH.relative_to(ROOT).as_posix(), REVIEW_PATH.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
