"""Poses dos poderes usados no ar -> assets/sprites/heroes_air/<heroi>.png (7 colunas de 32, 4 equipes).

Cada pose parte da coreografia do proprio heroi no chao (arma, maos, detalhes) e troca as pernas e o tronco:
sem apoio, joelhos encolhidos, capa para cima. Colunas = HeroAirFrame em src/rendering/gfx.h.
    python tools/art/hero_air.py
"""
import sys
from pathlib import Path

from PIL import Image

import hero_hd as H

OUT = Path(__file__).resolve().parents[2] / "assets" / "sprites" / "heroes_air"
# coluna: (pose de base no chao, pernas, inclinacao somada, extras)
TUCK = dict(ffoot=(20.4, 25.8), bfoot=(13.2, 27.4), bob=-1, crouch=0)
SPLIT = dict(ffoot=(22.0, 26.6), bfoot=(10.8, 28.8), bob=-1, crouch=0)
TRAIL = dict(ffoot=(17.6, 28.4), bfoot=(9.6, 27.0), bob=-1, crouch=0)
DIVE = dict(ffoot=(18.6, 27.6), bfoot=(8.8, 24.6), bob=0, crouch=0)
COLS = [("cast_wind", TUCK, -1.0, -2.2), ("cast_release", SPLIT, 0.8, -1.0), ("cast_hold", TRAIL, 0.4, 0.4),
        ("atkA_wind", TUCK, -0.6, -2.0), ("atkA_strike", TRAIL, -0.6, -1.0),
        ("victory", TUCK, 0.0, -3.0), ("heavy_strike", DIVE, 1.0, -2.6)]
HEROES = ["elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for hero in HEROES:
        H.HERO = H.load_hero(hero)
        sheet = Image.new("RGBA", (32 * len(COLS), 128), (0, 0, 0, 0))
        for i, (base, legs, lean, cape) in enumerate(COLS):
            P = H.poses()
            if hasattr(H.HERO, "tweak_poses"):
                H.HERO.tweak_poses(P)
            p = P[base]
            p.update(legs)
            p["lean"] = p.get("lean", 0.0) + lean
            p["cape"] = cape
            for team in range(4):
                sheet.paste(H.frame(base, P, team), (i * 32, team * 32))
        sheet.save(OUT / (hero + ".png"))
        print("ok", hero)


if __name__ == "__main__":
    sys.exit(main())
