#!/usr/bin/env python3
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, HERE)

from generate_art import A, ROOT as ART_ROOT, HEROES, HERO_FRAMES, UNIT_FRAMES, STRUCT_TYPES, THEMES, TILE_KINDS, DECOR_IDS, PROJ_IDS, FX_IDS

EXPECTED = {
    "sprites/heroes.png": (18 * 24, 28 * 24),
    "sprites/units.png": (11 * 32, 24 * 24),
    "sprites/structures.png": (12 * 48, 12 * 64),
    "sprites/boss.png": (6 * 48, 56),
    "tilesets/sanctuary.png": (512, 224),
    "sprites/decor_sanctuary.png": (512, 192),
    "sprites/creatures.png": (480, 280),
    "sprites/gadgets.png": (224, 120),
    "sprites/light.png": (64, 64),
    "backgrounds/sanctuary_0.png": (320, 240),
    "backgrounds/sanctuary_1.png": (320, 240),
    "backgrounds/sanctuary_2.png": (320, 240),
    "backgrounds/sanctuary_3.png": (320, 240),
    "tilesets/tiles.png": (10 * 16, 3 * 16),
    "sprites/decor.png": (20 * 48, 48),
    "sprites/flags.png": (4 * 16, 5 * 32),
    "sprites/projectiles.png": (12 * 16, 16),
    "sprites/fx.png": (9 * 8, 8),
    "sprites/icons.png": (16 * 16, 8 * 16),
    "port/icon.png": (64, 64),
}

REVIEW = {
    "art_review/art_direction_board.png": (1280, 720),
    "art_review/hero_roster.png": (160 + 18 * 48, 50 + 28 * 48),
    "art_review/tileset_review.png": (200 + 10 * 64, 80 + 3 * 64),
    "art_review/animation_review.png": (240 + 9 * 72, 80 + 7 * 96),
}


def load_sheet(errors, rel, size):
    path = os.path.join(A, rel)
    if not os.path.isfile(path):
        errors.append(f"Arquivo ausente: {path}")
        return None
    im = Image.open(path).convert("RGBA")
    if im.size != size:
        errors.append(f"Tamanho incorreto em {rel}: {im.size}, esperado {size}")
    return im


def nonempty(im, x, y, w, h):
    return im.crop((x, y, x + w, y + h)).getchannel("A").getextrema()[1] > 0


def check_cells(errors, im, rel, cols, rows, cw, ch, skip=None):
    if im is None:
        return
    for row in range(rows):
        for col in range(cols):
            if skip and skip(row, col):
                continue
            if not nonempty(im, col * cw, row * ch, cw, ch):
                errors.append(f"Célula vazia em {rel}: col={col} row={row}")


def check_backgrounds(errors):
    for theme in THEMES:
        for layer in range(4):
            rel = f"backgrounds/{theme}_{layer}.png"
            im = load_sheet(errors, rel, (320, 240))
            if im is None:
                continue
            alpha = im.getchannel("A").getextrema()
            if layer == 0 and alpha != (255, 255):
                errors.append(f"Fundo opaco inválido em {rel}: alpha={alpha}")
            if layer > 0 and alpha[0] != 0:
                errors.append(f"Camada transparente inválida em {rel}: alpha={alpha}")


def check_identity(errors, heroes):
    if heroes is None:
        return
    samples = [(1, 13, 8, "#865539"), (4, 11, 6, "#4D3025"), (2, 8, 13, "#263A6B"), (1, 9, 3, "#100D16")]
    for hid, x, y, expected in samples:
        values = []
        for team in range(4):
            row = team * 7 + hid
            values.append(heroes.getpixel((x, row * 24 + y))[:3])
        if any(v != values[0] for v in values):
            errors.append(f"Identidade muda por equipe no herói {hid}: {values}")
        target = tuple(int(expected[i:i + 2], 16) for i in (1, 3, 5))
        if values[0] != target:
            errors.append(f"Cor de identidade incorreta no herói {hid}: {values[0]}, esperado {target}")


def check_metadata(errors):
    for hid, spec in enumerate(HEROES):
        folder = os.path.join(A, "heroes", spec["key"])
        meta_path = os.path.join(folder, "metadata.json")
        if not os.path.isfile(meta_path):
            errors.append(f"Metadata ausente: {meta_path}")
            continue
        with open(meta_path, "r", encoding="utf-8") as f:
            meta = json.load(f)
        if meta.get("id") != hid or meta.get("name") != spec["name"]:
            errors.append(f"Metadata inválida: {meta_path}")
        if meta.get("icon_slot") != 64 + hid:
            errors.append(f"Slot de retrato inválido: {meta_path}")
        if meta.get("skill_slots") != [72 + hid * 5 + i for i in range(5)]:
            errors.append(f"Slots de habilidade inválidos: {meta_path}")
        if len(meta.get("skills", [])) != 5:
            errors.append(f"Quantidade de habilidades inválida: {meta_path}")
        for name, size in (("portrait.png", (96, 96)), ("emblem.png", (32, 32))):
            path = os.path.join(folder, name)
            if not os.path.isfile(path):
                errors.append(f"Arquivo ausente: {path}")
                continue
            im = Image.open(path).convert("RGBA")
            if im.size != size:
                errors.append(f"Tamanho incorreto em {path}: {im.size}, esperado {size}")


def check_review(errors):
    for rel, size in REVIEW.items():
        path = os.path.join(ROOT, rel)
        if not os.path.isfile(path):
            errors.append(f"Arquivo ausente: {path}")
            continue
        im = Image.open(path).convert("RGBA")
        if im.size != size:
            errors.append(f"Tamanho incorreto em {rel}: {im.size}, esperado {size}")


def main():
    errors = []
    sheets = {}
    for rel, size in EXPECTED.items():
        sheets[rel] = load_sheet(errors, rel, size)
    check_cells(errors, sheets["sprites/heroes.png"], "sprites/heroes.png", 18, 28, 24, 24)
    check_cells(errors, sheets["sprites/units.png"], "sprites/units.png", 11, 24, 32, 24)
    check_cells(errors, sheets["sprites/structures.png"], "sprites/structures.png", 12, 12, 48, 64)
    check_cells(errors, sheets["tilesets/tiles.png"], "tilesets/tiles.png", 10, 3, 16, 16)
    check_cells(errors, sheets["sprites/decor.png"], "sprites/decor.png", 20, 1, 48, 48)
    check_cells(errors, sheets["sprites/flags.png"], "sprites/flags.png", 4, 5, 16, 32)
    check_cells(errors, sheets["sprites/projectiles.png"], "sprites/projectiles.png", 12, 1, 16, 16)
    check_cells(errors, sheets["sprites/fx.png"], "sprites/fx.png", 9, 1, 8, 8)
    icons = sheets["sprites/icons.png"]
    if icons is not None:
        for slot in range(128):
            x = (slot % 16) * 16
            y = (slot // 16) * 16
            if not nonempty(icons, x, y, 16, 16):
                errors.append(f"Slot de ícone vazio: {slot}")
    check_backgrounds(errors)
    check_identity(errors, sheets["sprites/heroes.png"])
    check_metadata(errors)
    check_review(errors)
    if ART_ROOT != ROOT:
        errors.append("ROOT inconsistente entre gerador e validador")
    if errors:
        for error in errors:
            print(f"ERRO: {error}")
        print(f"Validação falhou com {len(errors)} problema(s).")
        sys.exit(1)
    print("Validação concluída: layouts, metadados, fundos, ícones e pranchas OK.")


if __name__ == "__main__":
    main()
