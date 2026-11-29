#!/usr/bin/env python3
"""Gera toda a arte do mapa Santuario dos Titas (tileset, fundo, decoracao, monstros, engenhocas e luz).

Uso: python tools/art/sanctuary_art.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sanct_bg  # noqa: E402
import sanct_sprites  # noqa: E402
import sanct_tiles  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = os.path.join(ROOT, "assets")


def main():
    sanct_tiles.gen(os.path.join(A, "tilesets", "sanctuary.png"))
    sanct_bg.gen(os.path.join(A, "backgrounds"))
    sanct_sprites.decor_sheet(os.path.join(A, "sprites", "decor_sanctuary.png"))
    sanct_sprites.creature_sheet(os.path.join(A, "sprites", "creatures.png"))
    sanct_sprites.gadget_sheet(os.path.join(A, "sprites", "gadgets.png"))
    sanct_sprites.light(os.path.join(A, "sprites", "light.png"))
    print("arte do Santuario gerada em assets/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
