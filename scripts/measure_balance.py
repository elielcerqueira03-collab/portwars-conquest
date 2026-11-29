"""Mede o balanceamento com partidas so de bots (portwars_headless --headless-local).

Uso: python scripts/measure_balance.py [--exe caminho] [--maps vale,floresta] [--seeds 1-5]
                                       [--time 15] [--difficulty normal] [--jobs 6] [--out arquivo.json]

Para cada partida registra quando cairam torres do castelo, portoes e nucleo (castleKills do
resultado) e como a partida terminou. No fim imprime a tabela e as medias por mapa.
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ST_GATE, ST_CORE, ST_CTOWER = 0, 1, 2


def seeds(spec):
    if "-" in spec:
        a, b = spec.split("-")
        return list(range(int(a), int(b) + 1))
    return [int(x) for x in spec.split(",")]


def run(exe, m, seed, minutes, diff, tmp):
    res = os.path.join(tmp, "%s_%d.json" % (m, seed))
    cmd = [exe, "--headless-local", "--map", m, "--seed", str(seed), "--time-limit", str(minutes),
           "--difficulty", diff, "--data", ROOT, "--mode", "ffa" if m == "ruinas" else "castle", "--result", res]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=900)
    with open(res, encoding="utf-8") as f:
        d = json.load(f)
    kills = d.get("castleKills", [])

    def first(t):
        ts = [k["t"] for k in kills if k["type"] == t]
        return min(ts) if ts else None
    core = first(ST_CORE)
    return {"map": m, "seed": seed, "simSeconds": round(d["simSeconds"]), "winner": d["winner"],
            "towers": sum(1 for k in kills if k["type"] == ST_CTOWER),
            "gates": sum(1 for k in kills if k["type"] == ST_GATE),
            "firstTower": first(ST_CTOWER), "firstGate": first(ST_GATE), "core": core,
            "byCore": core is not None, "boss": d.get("bossKills", []), "bossSpawns": len(d.get("bossSpawns", [])),
            "camps": len(d.get("campKills", []))}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=os.path.join(ROOT, "builds", "windows", "portwars_headless.exe"))
    ap.add_argument("--maps", default="vale,floresta")
    ap.add_argument("--seeds", default="1-5")
    ap.add_argument("--time", type=int, default=15)
    ap.add_argument("--difficulty", default="normal")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    ap.add_argument("--out", default="")
    a = ap.parse_args()
    a.exe = os.path.abspath(a.exe)
    tmp = tempfile.mkdtemp(prefix="pw_balance_")
    jobs = [(m, s) for m in a.maps.split(",") for s in seeds(a.seeds)]
    with ThreadPoolExecutor(a.jobs) as ex:
        rows = list(ex.map(lambda j: run(a.exe, j[0], j[1], a.time, a.difficulty, tmp), jobs))
    fmt = lambda v: "-" if v is None else "%d:%02d" % (v // 60, v % 60)
    print("%-9s %4s %6s %6s %5s %6s %6s %6s %s" % ("mapa", "sem", "fim", "torres", "port", "1aTorre", "1oPort", "nucleo", "boss"))
    for r in rows:
        print("%-9s %4d %6s %6d %5d %7s %6s %6s %s" % (r["map"], r["seed"], fmt(r["simSeconds"]), r["towers"], r["gates"],
              fmt(r["firstTower"]), fmt(r["firstGate"]), fmt(r["core"]),
              ("%d/%d " % (len(r["boss"]), r["bossSpawns"])) + " ".join("%s(T%d)" % (fmt(k["t"]), k["team"]) for k in r["boss"])
              + "  selva:%d" % r["camps"]))
    print()
    for m in a.maps.split(","):
        rs = [r for r in rows if r["map"] == m]
        ft = [r["firstTower"] for r in rs if r["firstTower"] is not None]
        print("%s: %d/%d com torre derrubada (1a em media %s), %d/%d terminaram por nucleo, media de %.1f torres e %.1f portoes" % (
            m, len(ft), len(rs), fmt(sum(ft) // len(ft)) if ft else "-", sum(r["byCore"] for r in rs), len(rs),
            sum(r["towers"] for r in rs) / len(rs), sum(r["gates"] for r in rs) / len(rs)))
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            json.dump(rows, f, indent=1)


if __name__ == "__main__":
    sys.exit(main())
