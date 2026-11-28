#!/usr/bin/env python3
"""Testes de rede de ponta a ponta com processos reais (host + 3 clientes na mesma maquina).

Cenarios: base, descoberta por broadcast, latencias 20/100/200 ms, perda 1% e 5% com jitter,
queda e reconexao de cliente e encerramento do host. Gera builds/test_lan_report.json.
Uso: python scripts/test_lan.py [--exe caminho/portwars_headless] [--only nome]
"""
import argparse
import json
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "builds", "lan_tests")


def default_exe():
    for p in ("builds/windows/portwars_headless.exe", "builds/linux/portwars_headless", "build/portwars_headless"):
        if os.path.exists(os.path.join(ROOT, p)):
            return os.path.join(ROOT, p)
    return None


def launch(exe, args, name):
    log = open(os.path.join(OUT, name + ".log"), "w", encoding="utf-8")
    env = dict(os.environ, PORTWARS_DATA=ROOT)
    return subprocess.Popen([exe] + args, stdout=log, stderr=subprocess.STDOUT, env=env, cwd=ROOT), log


def read_result(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return None


def run_scenario(exe, name, port, seconds=30, latency=0, jitter=0, loss=0, discover=False, reconnect=False, kill_host=False):
    os.makedirs(OUT, exist_ok=True)
    procs = []
    disc_port = port + 1
    host_res = os.path.join(OUT, name + "_host.json")
    for f in os.listdir(OUT):
        if f.startswith(name + "_") and f.endswith(".json"):
            os.remove(os.path.join(OUT, f))
    host_args = ["--headless-host", "--port", str(port), "--disc-port", str(disc_port), "--wait", "3", "--max-seconds", str(seconds),
                 "--result", host_res, "--seed", "7", "--start-delay", "1"]
    hp, hl = launch(exe, host_args, name + "_host")
    procs.append((hp, hl))
    time.sleep(0.8)
    target_port = port
    proxy = None
    if latency or jitter or loss:
        target_port = port + 10
        proxy = subprocess.Popen([sys.executable, os.path.join(ROOT, "tools", "netsim_proxy.py"), "--listen", str(target_port),
                                  "--target", "127.0.0.1:%d" % port, "--latency", str(latency / 2.0), "--jitter", str(jitter),
                                  "--loss", str(loss), "--duration", str(seconds + 60)],
                                 stdout=open(os.path.join(OUT, name + "_proxy.log"), "w"), stderr=subprocess.STDOUT)
        time.sleep(0.8)
    clients = []
    for i in range(3):
        res = os.path.join(OUT, "%s_c%d.json" % (name, i))
        args = ["--headless-client", "--name", "Cli%d" % i, "--result", res, "--disc-port", str(disc_port)]
        if discover and i == 0:
            args += ["--discover", "--port", str(port)]
        else:
            args += ["--connect", "127.0.0.1:%d" % target_port]
        if reconnect and i == 1:
            args += ["--quit-after", "6"]
        p, l = launch(exe, args, "%s_c%d" % (name, i))
        clients.append((p, l, res))
        procs.append((p, l))
        time.sleep(0.3)
    reconnect_res = None
    if reconnect:
        # espera o cliente 1 sair e reconecta com o token recebido
        clients[1][0].wait(timeout=60)
        r1 = read_result(clients[1][2])
        tok = str(int(r1["token"])) if r1 else "0"
        time.sleep(2.0)
        reconnect_res = os.path.join(OUT, name + "_c1b.json")
        p, l = launch(exe, ["--headless-client", "--name", "Cli1", "--connect", "127.0.0.1:%d" % target_port, "--token", tok,
                            "--result", reconnect_res], name + "_c1b")
        procs.append((p, l))
    if kill_host:
        time.sleep(seconds / 2)
        hp.kill()
    deadline = time.time() + seconds + 90
    for p, l in procs:
        try:
            p.wait(timeout=max(1, deadline - time.time()))
        except subprocess.TimeoutExpired:
            p.kill()
        l.close()
    if proxy:
        proxy.terminate()
    host = read_result(host_res)
    cres = [read_result(c[2]) for c in clients]
    rec = read_result(reconnect_res) if reconnect_res else None
    return evaluate(name, host, cres, rec, seconds, kill_host, reconnect, discover)


def evaluate(name, host, clients, rec, seconds, kill_host, reconnect, discover):
    checks = []

    def check(desc, ok):
        checks.append({"check": desc, "ok": bool(ok)})

    if kill_host:
        for i, c in enumerate(clients):
            check("cliente %d recebeu partida antes da queda do host" % i, c and c["snapshots"] > 20)
            check("cliente %d detectou queda do host" % i, c and c["closed"] and c["closeReason"] == "net.host_lost")
    else:
        check("host gerou resultado", host is not None)
        if host:
            check("host simulou ~%d s" % seconds, host["simSeconds"] >= seconds - 1)
            humans = sum(1 for s in host["slots"] if s["kind"] == 1)
            check("4 jogadores humanos no host (host + 3 clientes)", humans == 4)
        expected = seconds * 15 * 0.5
        for i, c in enumerate(clients):
            if reconnect and i == 1:
                check("cliente 1 saiu de proposito", c is not None and c["snapshots"] > 10)
                continue
            check("cliente %d recebeu snapshots (>= %d)" % (i, expected), c and c["snapshots"] >= expected)
            check("cliente %d viu 4 herois" % i, c and c["heroesSeen"] == 4)
            check("cliente %d erro medio de predicao < 16 px" % i, c and c.get("predErrAvg", 0) < 16)
        if discover:
            check("cliente 0 encontrou a sala por broadcast", clients[0] is not None and clients[0].get("snapshots", 0) > 0)
        if reconnect:
            check("cliente reconectado recebeu o mesmo slot", rec is not None and clients[1] is not None and rec["slot"] == clients[1]["slot"])
            check("cliente reconectado voltou a receber snapshots", rec is not None and rec["snapshots"] > 30)
            if host:
                kinds = [e["type"] for e in host.get("events", [])]
                check("host registrou saida e volta", "left" in kinds and "back" in kinds)
    lat = LATENCY.get(name, 0)
    if lat and not kill_host:
        for i, c in enumerate(clients):
            if c and not (reconnect and i == 1):
                check("cliente %d mediu ping coerente com %d ms (>= %d)" % (i, lat, int(lat * 0.8)), c.get("pingMs", 0) >= lat * 0.8)
    ok = all(c["ok"] for c in checks)
    stats = {}
    if host:
        stats["snapshotBytes"] = host.get("snapshotBytes")
    for i, c in enumerate(clients):
        if c:
            stats["c%d" % i] = {k: (round(c[k], 1) if isinstance(c.get(k), float) else c.get(k))
                                for k in ("snapshots", "pingMs", "pingMax", "predErrAvg", "predErrMax")}
    return {"scenario": name, "ok": ok, "checks": checks, "stats": stats}


LATENCY = {"lat20": 20, "lat100": 100, "lat200": 200, "perda1_jitter": 40, "perda5_jitter": 60}

SCENARIOS = [
    ("base", dict()),
    ("descoberta", dict(discover=True)),
    ("lat20", dict(latency=20)),
    ("lat100", dict(latency=100)),
    ("lat200", dict(latency=200)),
    ("perda1_jitter", dict(latency=40, jitter=15, loss=1)),
    ("perda5_jitter", dict(latency=60, jitter=25, loss=5)),
    ("reconexao", dict(reconnect=True, seconds=36)),
    ("queda_host", dict(kill_host=True)),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=default_exe())
    ap.add_argument("--only", default="")
    ap.add_argument("--seconds", type=int, default=30)
    args = ap.parse_args()
    if not args.exe:
        print("executavel headless nao encontrado; compile antes")
        return 2
    report = []
    port = 48100
    for name, kw in SCENARIOS:
        if args.only and args.only not in name:
            continue
        kw = dict(kw)
        kw.setdefault("seconds", args.seconds)
        t0 = time.time()
        r = run_scenario(args.exe, name, port, **kw)
        r["wallSeconds"] = round(time.time() - t0, 1)
        report.append(r)
        print("[%s] %-15s %5.1fs  %s" % ("OK" if r["ok"] else "FALHA", name, r["wallSeconds"], json.dumps(r["stats"])), flush=True)
        for c in r["checks"]:
            if not c["ok"]:
                print("    falhou:", c["check"], flush=True)
        port += 40
    os.makedirs(os.path.join(ROOT, "builds"), exist_ok=True)
    with open(os.path.join(ROOT, "builds", "test_lan_report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2, ensure_ascii=False)
    failed = [r for r in report if not r["ok"]]
    print("\nCenarios aprovados: %d  reprovados: %d" % (len(report) - len(failed), len(failed)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
