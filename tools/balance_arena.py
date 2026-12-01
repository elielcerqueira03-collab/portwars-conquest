"""Ajuste fino de balanceamento pela arena de duelos (bot contra bot).

Roda o teste balance_arena (pwtests com PW_BALANCE=1), le a taxa de vitoria de cada heroi e
corrige vida e ataque em data/classes/*.json: quem passa de 50% perde um pouco, quem fica
abaixo ganha. Repete ate todos ficarem dentro da faixa ou acabarem as rodadas.

    python tools/balance_arena.py [rodadas] [sementes]
"""
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "builds" / "iter2" / "pwtests.exe"
KEYS = ["elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"]
BASE = json.loads((Path(__file__).resolve().parent / "balance_base.json").read_text())
NAMES = ["Elyel", "Yohann", "Pedragon", "Leonhart", "Brunor", "Vithur", "Danyel", "Carolyna"]


def run(seeds):
    env = dict(os.environ, PW_BALANCE="1", PW_BALANCE_SEEDS=str(seeds))
    out = subprocess.run([str(EXE), "--data", str(ROOT), "balance_arena"], env=env, capture_output=True, text=True,
                         encoding="utf-8", errors="replace").stdout
    wr = {}
    for n in NAMES:
        m = re.search(rf"{n}\s+([\d.]+)%", out)
        wr[n] = float(m.group(1)) / 100 if m else 0.5
    return wr


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    seeds = int(sys.argv[2]) if len(sys.argv) > 2 else 16
    for r in range(rounds):
        wr = run(seeds)
        spread = max(wr.values()) - min(wr.values())
        print(f"rodada {r}: " + "  ".join(f"{n[:4]} {wr[n]*100:4.0f}%" for n in NAMES) + f"  | faixa {spread*100:.0f} pts")
        if all(0.40 <= v <= 0.60 for v in wr.values()):
            break
        for k, n in zip(KEYS, NAMES):
            p = ROOT / "data" / "classes" / f"{k}.json"
            d = json.loads(p.read_text(encoding="utf-8"))
            f = 1 + 0.30 * (0.5 - wr[n])           # 80% -> -9%; 20% -> +9%
            b = BASE[k]
            # vida e defesa presas perto do original (identidade do heroi); o ataque absorve o resto
            d["hp"] = int(round(min(b["hp"] * 1.15, max(b["hp"] * 0.85, d["hp"] * f))))
            d["defense"] = int(round(min(b["defense"] * 1.25, max(b["defense"] * 0.75, d["defense"] * f))))
            d["attack"] = round(min(b["attack"] * 1.3, max(b["attack"] * 0.75, d["attack"] * (1 + (f - 1) * 0.8))), 1)
            p.write_text(json.dumps(d, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    wr = run(seeds * 2)
    print("final:   " + "  ".join(f"{n[:4]} {wr[n]*100:4.0f}%" for n in NAMES))


if __name__ == "__main__":
    main()
