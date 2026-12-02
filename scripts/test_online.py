#!/usr/bin/env python3
"""Testes online de ponta a ponta com processos reais (servidor + 3 clientes).

Uso: python scripts/test_online.py [--headless caminho] [--server caminho] [--only nome]
"""
import argparse
import json
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "builds", "online_tests")
MASTER = 48200
FIRST = 48201


def default_exe(names):
    for name in names:
        for p in ("builds/windows/" + name, "builds/linux/" + name, "build/" + name):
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


def wait_for_text(path, text, seconds=10):
    end = time.time() + seconds
    while time.time() < end:
        try:
            with open(path, encoding="utf-8", errors="replace") as f:
                if text in f.read():
                    return True
        except Exception:
            pass
        time.sleep(0.1)
    return False


def write_config():
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, "server.json")
    cfg = {
        "masterPort": MASTER,
        "firstRoomPort": FIRST,
        "maxRooms": 4,
        "motd": "Servidor de teste online",
        "badWords": "data/server/badwords.txt",
        "logFile": os.path.join(OUT, "server.log"),
        "fixedRooms": [],
    }
    with open(path, "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=2, ensure_ascii=False)
    return path


def start_server(server_exe):
    cfg = write_config()
    log_path = os.path.join(OUT, "server_stdout.log")
    proc, log = launch(server_exe, ["--config", cfg], "server_stdout")
    if not wait_for_text(log_path, "servidor pronto", 10):
        proc.kill()
        log.close()
        raise RuntimeError("servidor nao iniciou; veja " + log_path)
    return proc, log


def stop(procs):
    for proc, log in procs:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
        log.close()


def evaluate(name, checks, stats):
    ok = all(c["ok"] for c in checks)
    return {"scenario": name, "ok": ok, "checks": checks, "stats": stats}


def scenario_status(headless, server):
    checks = []
    result = os.path.join(OUT, "status.json")

    def check(desc, ok):
        checks.append({"check": desc, "ok": bool(ok)})

    p, log = launch(headless, ["--online", "127.0.0.1:%d" % MASTER, "--result", result], "status")
    try:
        p.wait(timeout=15)
    except subprocess.TimeoutExpired:
        p.kill()
    log.close()
    data = read_result(result)
    check("headless consultou o status", p.returncode == 0 and data is not None and data.get("ok") is True)
    if data:
        st = data.get("status", {})
        check("versao do servidor", st.get("version") == "0.16.0")
        check("nenhuma sala antes da criacao", st.get("rooms") == 0)
        check("motd recebida", st.get("motd") == "Servidor de teste online")
    return evaluate("status", checks, {"status": data})


def scenario_match(headless):
    checks = []
    procs = []
    results = {}

    def check(desc, ok):
        checks.append({"check": desc, "ok": bool(ok)})

    creator_result = os.path.join(OUT, "creator.json")
    args = ["--online", "127.0.0.1:%d" % MASTER, "--create-room", "Sala Online", "--name", "Ana",
            "--owner-start", "--start-delay", "5", "--quit-after", "8", "--result", creator_result]
    creator, log = launch(headless, args, "creator")
    procs.append((creator, log))
    results["creator"] = creator_result
    time.sleep(0.5)

    for i in range(2):
        result = os.path.join(OUT, "client%d.json" % i)
        args = ["--online", "127.0.0.1:%d" % MASTER, "--join-room", "Sala Online", "--name", "Cli%d" % i,
                "--quit-after", "8", "--result", result]
        p, l = launch(headless, args, "client%d" % i)
        procs.append((p, l))
        results["client%d" % i] = result
        time.sleep(0.3)

    deadline = time.time() + 40
    for p, log in procs:
        try:
            p.wait(timeout=max(1, deadline - time.time()))
        except subprocess.TimeoutExpired:
            p.kill()
    stop(procs)
    data = {k: read_result(v) for k, v in results.items()}
    for k, v in data.items():
        check("%s gerou resultado de cliente" % k, v is not None and v.get("role") == "client")
        check("%s recebeu snapshots" % k, v is not None and v.get("snapshots", 0) > 20)
        check("%s viu 3 herois" % k, v is not None and v.get("heroesSeen") == 3)
    creator_data = data.get("creator") or {}
    check("criador ficou no slot 0", creator_data.get("slot") == 0)
    stats = {k: {x: v.get(x) for x in ("slot", "snapshots", "heroesSeen", "pingMs", "predErrAvg")} for k, v in data.items() if v}
    return evaluate("match", checks, stats)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--headless", default=default_exe(["portwars_headless.exe", "portwars_headless"]))
    ap.add_argument("--server", default=default_exe(["portwars_server.exe", "portwars_server"]))
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    if not args.headless or not args.server:
        print("executaveis nao encontrados; compile antes")
        return 2
    os.makedirs(OUT, exist_ok=True)
    report = []
    server, server_log = start_server(args.server)
    try:
        scenarios = []
        if not args.only or "status" in args.only:
            scenarios.append(("status", lambda: scenario_status(args.headless, server)))
        if not args.only or "match" in args.only:
            scenarios.append(("match", lambda: scenario_match(args.headless)))
        for name, fn in scenarios:
            t0 = time.time()
            r = fn()
            r["wallSeconds"] = round(time.time() - t0, 1)
            report.append(r)
            print("[%s] %-8s %5.1fs  %s" % ("OK" if r["ok"] else "FALHA", name, r["wallSeconds"], json.dumps(r["stats"])), flush=True)
            for c in r["checks"]:
                if not c["ok"]:
                    print("    falhou:", c["check"], flush=True)
    finally:
        stop([(server, server_log)])
    path = os.path.join(ROOT, "builds", "test_online_report.json")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2, ensure_ascii=False)
    failed = [r for r in report if not r["ok"]]
    print("\nCenarios aprovados: %d  reprovados: %d" % (len(report) - len(failed), len(failed)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
