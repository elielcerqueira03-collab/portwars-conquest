#!/usr/bin/env python3
"""Baixa o devkitPro minimo para compilar o PortWars para Nintendo Switch (homebrew .nro), sem instalador.

Le os bancos de pacotes do pacman do devkitPro (os mesmos que o dkp-pacman usa), resolve as dependencias
e extrai tudo em third_party/devkitpro (equivale ao /opt/devkitpro). Requer Python >= 3.14 (zstd nativo).

    python scripts/switch/fetch_devkitpro.py
"""
import io
import os
import re
import shutil
import sys
import tarfile
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEST = os.path.join(ROOT, "third_party", "devkitpro")
CACHE = os.path.join(ROOT, "third_party", "_downloads", "devkitpro")
BASE = "https://pkg.devkitpro.org/packages"
REPOS = {"windows": f"{BASE}/windows/x86_64", "libs": BASE}
DBS = {"windows": "dkp-windows.db", "libs": "dkp-libs.db"}
UA = "pacman/6.0.1 (MSYS_NT-10.0 x86_64) libalpm/13.0.1"
WANT = ["devkita64-gcc", "devkita64-binutils", "general-tools", "switch-tools", "libnx", "dkp-toolchain-vars",
        "switch-sdl2", "switch-sdl2_image", "switch-sdl2_mixer", "switch-pkg-config"]
# dependencias do ambiente msys2 que nao precisamos (o git bash / cmd ja servem)
SKIP = {"devkit-env", "devkitpro-keyring", "dkp-cmake-common-utils", "msys2-runtime", "bash", "pkg-config", "pacman"}


def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    with urllib.request.urlopen(req, timeout=300) as r:
        return r.read()


def load_db(repo):
    path = os.path.join(CACHE, DBS[repo])
    os.makedirs(CACHE, exist_ok=True)
    if not os.path.exists(path):
        open(path, "wb").write(get(f"{REPOS[repo]}/{DBS[repo]}"))
    pk = {}
    with tarfile.open(path) as t:
        for m in t.getmembers():
            if not m.name.endswith("/desc"):
                continue
            txt = t.extractfile(m).read().decode()
            f = dict(re.findall(r"%(\w+)%\n(.*?)(?:\n\n|\Z)", txt, re.S))
            name = f["NAME"].strip()
            deps = [re.split(r"[<>=]", d)[0] for d in f.get("DEPENDS", "").split("\n") if d.strip()]
            provides = [re.split(r"[<>=]", d)[0] for d in f.get("PROVIDES", "").split("\n") if d.strip()]
            info = {"name": name, "file": f["FILENAME"].strip(), "repo": repo, "deps": deps}
            pk[name] = info
            for p in provides:
                pk.setdefault(p, info)
    return pk


def main():
    pk = {}
    for repo in ("libs", "windows"):   # windows por cima: o compilador e as ferramentas sao do host
        pk.update(load_db(repo))
    todo, seen = list(WANT), []
    while todo:
        n = todo.pop()
        if n in SKIP or n in [s["name"] for s in seen]:
            continue
        if n not in pk:
            print("  (sem pacote, ignorado):", n)
            continue
        p = pk[n]
        if p in seen:
            continue
        seen.append(p)
        todo += p["deps"]
    os.makedirs(DEST, exist_ok=True)
    for p in seen:
        local = os.path.join(CACHE, p["file"])
        if not os.path.exists(local):
            print("baixando", p["file"])
            open(local, "wb").write(get(f"{REPOS[p['repo']]}/{p['file']}"))
        links = []
        with tarfile.open(local, mode="r:*") as t:
            for m in t.getmembers():
                if m.name.startswith(".") or not m.name.startswith("opt/devkitpro/"):
                    continue
                m.name = m.name[len("opt/devkitpro/"):]
                if not m.name:
                    continue
                if m.issym() or m.islnk():
                    links.append(m)   # Windows sem permissao de link: copia o alvo depois
                    continue
                t.extract(m, DEST, filter="data")
        for _ in range(3):   # links que apontam para outros links
            for m in list(links):
                if m.issym():
                    src = os.path.normpath(os.path.join(os.path.dirname(os.path.join(DEST, m.name)), m.linkname))
                else:
                    ln = m.linkname[len("opt/devkitpro/"):] if m.linkname.startswith("opt/devkitpro/") else m.linkname
                    src = os.path.join(DEST, ln)
                dst = os.path.join(DEST, m.name)
                if os.path.isfile(src):
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    shutil.copyfile(src, dst)
                    links.remove(m)
                elif os.path.isdir(src):
                    shutil.copytree(src, dst, dirs_exist_ok=True)
                    links.remove(m)
        for m in links:
            print("  link sem alvo:", m.name, "->", m.linkname)
        print("ok", p["name"])
    print("pronto:", DEST, f"({len(seen)} pacotes)")


if __name__ == "__main__":
    sys.exit(main())
