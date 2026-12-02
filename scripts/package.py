#!/usr/bin/env python3
"""Monta os pacotes de distribuicao do PortWars: Conquest em dist/.

  PortWars-Conquest-R36S-ARM64.zip    (estrutura PortMaster: ports/PortWars Conquest.sh + ports/portwarsconquest/)
  PortWars-Conquest-Windows-x64.zip
  PortWars-Conquest-Linux-x64.tar.gz
  PortWars-Conquest-Switch.zip        (homebrew .nro para Atmosphere, dados no romfs; scripts/switch/build_switch.py)
  PortWars-Server-ARM64.tar.gz        (servidor dedicado Linux ARM64, quando builds/r36s/portwars_server existir)
  PortWars-Conquest-Source.zip

Pre-requisitos: builds/windows (scripts/build_windows.ps1), builds/r36s e builds/linux (scripts/build_cross.py).
"""
import json
import os
import shutil
import sys
import tarfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIST = os.path.join(ROOT, "dist")
VERSION = "0.16.0"
DESC = ("Jogo original de acao e estrategia medieval 2D: ate 4 jogadores na LAN (cada um no seu aparelho) "
        "disputam bandeiras, recrutam tropas, constroem defesas e invadem castelos. Modos 2x2, 1x1, todos contra todos, cooperativo e Arena PvP.")


def copytree(src, dst):
    shutil.copytree(os.path.join(ROOT, src), dst, dirs_exist_ok=True)


def common_files(dst):
    copytree("assets", os.path.join(dst, "assets"))
    copytree("data", os.path.join(dst, "data"))
    os.makedirs(os.path.join(dst, "licenses"), exist_ok=True)
    for f in os.listdir(os.path.join(ROOT, "licenses")):
        shutil.copy(os.path.join(ROOT, "licenses", f), os.path.join(dst, "licenses", f))
    for f in ("README.md", "LICENSE", "CHANGELOG.md"):
        shutil.copy(os.path.join(ROOT, f), dst)
    os.makedirs(os.path.join(dst, "docs"), exist_ok=True)
    for f in ("INSTALACAO.md", "CONTROLES.md", "SERVIDOR_ONLINE.md"):
        src = os.path.join(ROOT, "docs", f)
        if os.path.exists(src):
            shutil.copy(src, os.path.join(dst, "docs", f))


def zipdir(src_dir, zip_path, arc_root=""):
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        for base, _, files in os.walk(src_dir):
            for f in files:
                full = os.path.join(base, f)
                rel = os.path.relpath(full, src_dir)
                info = zipfile.ZipInfo.from_file(full, os.path.join(arc_root, rel).replace("\\", "/"))
                if f in ("portwarsconquest", "portwars_headless") or f.endswith(".sh"):
                    info.external_attr = (0o755 << 16)
                with open(full, "rb") as fh:
                    z.writestr(info, fh.read(), zipfile.ZIP_DEFLATED)


def pkg_r36s():
    stage = os.path.join(DIST, "r36s")
    shutil.rmtree(stage, ignore_errors=True)
    game = os.path.join(stage, "ports", "portwarsconquest")
    os.makedirs(game)
    shutil.copy(os.path.join(ROOT, "builds", "r36s", "portwarsconquest"), game)
    shutil.copy(os.path.join(ROOT, "builds", "r36s", "portwars_headless"), game)
    srv = os.path.join(ROOT, "builds", "r36s", "portwars_server")
    if os.path.exists(srv):
        shutil.copy(srv, game)
    common_files(game)
    os.makedirs(os.path.join(game, "conf"), exist_ok=True)
    open(os.path.join(game, "conf", ".keep"), "w").close()
    os.makedirs(os.path.join(game, "libs.aarch64"), exist_ok=True)
    with open(os.path.join(game, "libs.aarch64", "LEIA-ME.txt"), "w", encoding="utf-8") as f:
        f.write("Pasta opcional: coloque aqui libSDL2_image-2.0.so.0 / libSDL2_mixer-2.0.so.0 (aarch64)\n"
                "somente se o seu firmware nao tiver essas bibliotecas. ArkOS e PortMaster normalmente ja tem.\n")
    shutil.copy(os.path.join(ROOT, "scripts", "portmaster", "PortWars Conquest.sh"), os.path.join(stage, "ports", "PortWars Conquest.sh"))
    with open(os.path.join(stage, "ports", "PortWars Conquest.sh"), "rb") as f:
        sh = f.read().replace(b"\r\n", b"\n")
    with open(os.path.join(stage, "ports", "PortWars Conquest.sh"), "wb") as f:
        f.write(sh)
    for img in ("screenshot.png", "cover.png"):
        src = os.path.join(ROOT, "docs", "screenshots", "gameplay.png" if img == "screenshot.png" else "title.png")
        if os.path.exists(src):
            shutil.copy(src, os.path.join(game, img))
    shutil.copy(os.path.join(ROOT, "assets", "port", "icon.png"), os.path.join(game, "icon.png"))
    port = {
        "version": 2, "name": "portwarsconquest.zip", "items": ["PortWars Conquest.sh", "portwarsconquest"], "items_opt": [],
        "attr": {"title": "PortWars: Conquest", "porter": ["PortWars: Conquest"], "desc": DESC,
                 "inst": "Pronto para jogar. Multiplayer LAN exige Wi-Fi (adaptador USB no R36S).",
                 "genres": ["action", "strategy"], "image": {"screenshot": "screenshot.png", "cover": "cover.png"},
                 "rtr": True, "exp": True, "runtime": None, "reqs": [], "arch": ["aarch64"]}}
    with open(os.path.join(game, "port.json"), "w", encoding="utf-8") as f:
        json.dump(port, f, indent=2, ensure_ascii=False)
    with open(os.path.join(game, "gameinfo.xml"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0"?>\n<gameList>\n  <game>\n    <path>./PortWars Conquest.sh</path>\n'
                '    <name>PortWars: Conquest</name>\n    <desc>%s</desc>\n    <image>./portwarsconquest/screenshot.png</image>\n'
                '    <genre>Ação / Estratégia</genre>\n    <players>1-4</players>\n  </game>\n</gameList>\n' % DESC)
    out = os.path.join(DIST, "PortWars-Conquest-R36S-ARM64.zip")
    zipdir(stage, out)
    return out


def pkg_windows():
    stage = os.path.join(DIST, "windows", "PortWarsConquest")
    shutil.rmtree(os.path.join(DIST, "windows"), ignore_errors=True)
    os.makedirs(stage)
    b = os.path.join(ROOT, "builds", "windows")
    for f in os.listdir(b):
        if f.endswith((".exe", ".dll")) and f != "pwtests.exe":
            shutil.copy(os.path.join(b, f), stage)
    common_files(stage)
    if os.path.exists(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md")):
        shutil.copy(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md"), os.path.join(stage, "docs", "SERVIDOR_ONLINE.md"))
    out = os.path.join(DIST, "PortWars-Conquest-Windows-x64.zip")
    zipdir(os.path.join(DIST, "windows"), out)
    return out


def pkg_linux():
    stage = os.path.join(DIST, "linux", "portwarsconquest")
    shutil.rmtree(os.path.join(DIST, "linux"), ignore_errors=True)
    os.makedirs(stage)
    for f in ("portwarsconquest", "portwars_headless", "portwars_server"):
        p = os.path.join(ROOT, "builds", "linux", f)
        if os.path.exists(p):
            shutil.copy(p, stage)
    common_files(stage)
    if os.path.exists(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md")):
        shutil.copy(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md"), os.path.join(stage, "docs", "SERVIDOR_ONLINE.md"))
    with open(os.path.join(stage, "portwarsconquest.sh"), "w", newline="\n") as f:
        f.write('#!/bin/sh\n# requer libsdl2-2.0-0, libsdl2-image-2.0-0 e libsdl2-mixer-2.0-0\ncd "$(dirname "$0")"\nexec ./portwarsconquest "$@"\n')
    out = os.path.join(DIST, "PortWars-Conquest-Linux-x64.tar.gz")
    with tarfile.open(out, "w:gz") as t:
        def mode(ti):
            if ti.name.endswith(("portwarsconquest", "portwars_headless", ".sh")):
                ti.mode = 0o755
            return ti
        t.add(stage, arcname="portwarsconquest", filter=mode)
    return out


def pkg_source():
    out = os.path.join(DIST, "PortWars-Conquest-Source.zip")
    include = ["src", "include", "data", "assets", "tools", "scripts", "tests", "docs", "licenses",
               "CMakeLists.txt", "README.md", "LICENSE", "CHANGELOG.md", "DEVELOPMENT.md", "third_party/enet-1.3.18", "third_party/README.md"]
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for item in include:
            p = os.path.join(ROOT, item)
            if os.path.isfile(p):
                z.write(p, "PortWarsConquest/" + item)
                continue
            for base, dirs, files in os.walk(p):
                dirs[:] = [d for d in dirs if d not in ("__pycache__", ".git", ".github", "tmp")]   # tmp: rascunhos (gitignored)
                for f in files:
                    full = os.path.join(base, f)
                    z.write(full, "PortWarsConquest/" + os.path.relpath(full, ROOT).replace("\\", "/"))
    return out


def pkg_server_arm64():
    stage = os.path.join(DIST, "server-arm64", "portwars-server")
    shutil.rmtree(os.path.join(DIST, "server-arm64"), ignore_errors=True)
    os.makedirs(stage)
    shutil.copy(os.path.join(ROOT, "builds", "r36s", "portwars_server"), stage)
    copytree("data", os.path.join(stage, "data"))
    copytree("scripts/server", os.path.join(stage, "scripts", "server"))
    os.makedirs(os.path.join(stage, "docs"), exist_ok=True)
    shutil.copy(os.path.join(ROOT, "docs", "SERVIDOR_ONLINE.md"), os.path.join(stage, "docs", "SERVIDOR_ONLINE.md"))
    for f in ("README.md", "LICENSE", "CHANGELOG.md"):
        p = os.path.join(ROOT, f)
        if os.path.exists(p):
            shutil.copy(p, stage)
    out = os.path.join(DIST, "PortWars-Server-ARM64.tar.gz")
    with tarfile.open(out, "w:gz") as t:
        def mode(ti):
            if ti.name.endswith(("portwars_server", ".sh")):
                ti.mode = 0o755
            return ti
        t.add(stage, arcname="portwars-server", filter=mode)
    return out


def pkg_switch():
    """Switch homebrew: o .nro ja traz os dados no romfs; basta copiar a pasta switch/ para a raiz do cartao SD."""
    stage = os.path.join(DIST, "switch")
    shutil.rmtree(stage, ignore_errors=True)
    game = os.path.join(stage, "switch", "PortWarsConquest")
    os.makedirs(game)
    shutil.copy(os.path.join(ROOT, "builds", "switch", "PortWarsConquest.nro"), game)
    with open(os.path.join(stage, "LEIA-ME.txt"), "w", encoding="utf-8", newline="\r\n") as f:
        f.write("PortWars: Conquest %s - Nintendo Switch (homebrew)\n\n"
                "Requer um Switch com Atmosphere (Homebrew Menu).\n"
                "1. Copie a pasta switch/ deste zip para a raiz do cartao SD.\n"
                "2. Abra o Homebrew Menu (segure R ao abrir um jogo, ou pelo album) e escolha PortWars: Conquest.\n"
                "Saves e log ficam em sdmc:/switch/PortWarsConquest/.\n"
                "Online e LAN usam o Wi-Fi do console. Licencas: pasta licenses/.\n" % VERSION)
    os.makedirs(os.path.join(stage, "licenses"), exist_ok=True)
    for f in os.listdir(os.path.join(ROOT, "licenses")):
        shutil.copy(os.path.join(ROOT, "licenses", f), os.path.join(stage, "licenses", f))
    out = os.path.join(DIST, "PortWars-Conquest-Switch.zip")
    zipdir(stage, out)
    return out


def main():
    os.makedirs(DIST, exist_ok=True)
    made = []
    for name, fn, need in (("R36S", pkg_r36s, "builds/r36s/portwarsconquest"), ("Windows", pkg_windows, "builds/windows/portwarsconquest.exe"),
                           ("Linux", pkg_linux, "builds/linux/portwarsconquest"), ("Switch", pkg_switch, "builds/switch/PortWarsConquest.nro"),
                           ("Servidor ARM64", pkg_server_arm64, "builds/r36s/portwars_server"),
                           ("Fonte", pkg_source, "src")):
        if not os.path.exists(os.path.join(ROOT, need)):
            print("pulado (%s ausente): %s" % (need, name))
            continue
        out = fn()
        made.append(out)
        print("ok: %-40s %6.1f MB" % (os.path.basename(out), os.path.getsize(out) / 1e6))
    return 0 if made else 1


if __name__ == "__main__":
    sys.exit(main())
