#!/usr/bin/env python3
"""Gera dist/PortWars-Server-ARM64.tar.gz a partir de builds/r36s/portwars_server."""
import os
import shutil
import tarfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DIST = os.path.join(ROOT, "dist")


def main():
    src_bin = os.path.join(ROOT, "builds", "r36s", "portwars_server")
    if not os.path.exists(src_bin):
        print("ausente:", src_bin)
        return 1
    stage_root = os.path.join(DIST, "server-arm64")
    stage = os.path.join(stage_root, "portwars-server")
    shutil.rmtree(stage_root, ignore_errors=True)
    os.makedirs(stage, exist_ok=True)
    shutil.copy(src_bin, stage)
    shutil.copytree(os.path.join(ROOT, "data"), os.path.join(stage, "data"))
    shutil.copytree(os.path.join(ROOT, "scripts", "server"), os.path.join(stage, "scripts", "server"))
    os.makedirs(os.path.join(stage, "docs"), exist_ok=True)
    shutil.copy(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md"), os.path.join(stage, "docs", "SERVIDOR_ONLINE.md"))
    for f in ("README.md", "LICENSE", "CHANGELOG.md"):
        p = os.path.join(ROOT, f)
        if os.path.exists(p):
            shutil.copy(p, stage)
    os.makedirs(DIST, exist_ok=True)
    out = os.path.join(DIST, "PortWars-Server-ARM64.tar.gz")
    with tarfile.open(out, "w:gz") as t:
        def mode(ti):
            if ti.name.endswith(("portwars_server", ".sh")):
                ti.mode = 0o755
            return ti
        t.add(stage, arcname="portwars-server", filter=mode)
    print("ok:", out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
