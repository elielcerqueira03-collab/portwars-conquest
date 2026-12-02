#!/usr/bin/env python3
"""Compila o PortWars: Conquest para Nintendo Switch (homebrew .nro, roda via Atmosphere / Homebrew Menu).

Usa o devkitPro baixado por scripts/switch/fetch_devkitpro.py (third_party/devkitpro), sem msys2 nem instalador.
Os dados (data/ e assets/) vao no romfs do .nro: um arquivo so para copiar em sdmc:/switch/.

    python scripts/switch/build_switch.py [--jobs N] [--clean]

Saida: builds/switch/PortWarsConquest.nro
"""
import argparse
import concurrent.futures
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import build_cross as BC  # noqa: E402  (lista de fontes e da ENet)

DKP = os.path.join(ROOT, "third_party", "devkitpro")
BIN = os.path.join(DKP, "devkitA64", "bin")
EXE = ".exe" if os.name == "nt" else ""
CC = os.path.join(BIN, "aarch64-none-elf-gcc" + EXE)
CXX = os.path.join(BIN, "aarch64-none-elf-g++" + EXE)
TOOLS = os.path.join(DKP, "tools", "bin")
PORT = os.path.join(DKP, "portlibs", "switch")
LIBNX = os.path.join(DKP, "libnx")
VERSION = "0.16.0"

ARCH = ["-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-fPIE"]
CFLAGS = ["-O2", "-g0", "-ffunction-sections", "-fdata-sections", "-D__SWITCH__", "-D_REENTRANT", "-ftls-model=local-exec"] + ARCH + [
    "-isystem", os.path.join(LIBNX, "include"), "-I", os.path.join(PORT, "include"), "-I", os.path.join(PORT, "include", "SDL2")]
LIBS = ["-L" + os.path.join(PORT, "lib"), "-L" + os.path.join(LIBNX, "lib"),
        "-lSDL2_mixer", "-lopusfile", "-lopus", "-lmodplug", "-lmpg123", "-lvorbisidec", "-logg",
        "-lSDL2_image", "-lpng16", "-ljpeg", "-lwebp", "-lz",
        "-lSDL2", "-lEGL", "-lglapi", "-ldrm_nouveau", "-lstdc++", "-lnx", "-lpthread", "-lm"]
# ENet sobre os sockets BSD do libnx
ENET_DEFS = ["-DHAS_SOCKLEN_T=1", "-DHAS_FCNTL=1", "-DHAS_POLL=1", "-DHAS_GETADDRINFO=1", "-DHAS_GETNAMEINFO=1",
             "-DHAS_INET_PTON=1", "-DHAS_INET_NTOP=1"]


def env():
    e = dict(os.environ)
    e["DEVKITPRO"] = DKP.replace("\\", "/")
    e["PATH"] = BIN + os.pathsep + TOOLS + os.pathsep + e.get("PATH", "")
    return e


def run(cmd):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, env=env())
    if r.returncode != 0:
        raise RuntimeError("falhou: %s\n%s%s" % (" ".join(cmd), r.stdout, r.stderr))
    return r


def compile_one(args):
    src, obj, cmd = args
    if os.path.exists(obj) and os.path.getmtime(obj) >= max(os.path.getmtime(src), BC.NEWEST_HEADER):
        return None
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    run(cmd)
    return src


def make_icon(path):
    """Icone 256x256 (JPEG) a partir do logo e do castelo da tela de titulo."""
    from PIL import Image
    ui = os.path.join(ROOT, "assets", "ui")
    bg = Image.open(os.path.join(ui, "title_sky.png")).convert("RGB")
    for layer in ("title_mountains.png", "title_castle.png"):
        p = os.path.join(ui, layer)
        if os.path.exists(p):
            im = Image.open(p).convert("RGBA").resize(bg.size, Image.NEAREST)
            bg.paste(im, (0, 0), im)
    s = min(bg.size)
    bg = bg.crop(((bg.width - s) // 2, bg.height - s, (bg.width + s) // 2, bg.height)).resize((256, 256), Image.NEAREST)
    logo = Image.open(os.path.join(ui, "logo.png")).convert("RGBA")
    k = 236 / logo.width
    logo = logo.resize((236, max(1, int(logo.height * k))), Image.NEAREST)
    bg.paste(logo, (10, 14), logo)
    bg.save(path, "JPEG", quality=95)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    a = ap.parse_args()
    if not os.path.exists(CXX):
        print("devkitPro ausente: rode python scripts/switch/fetch_devkitpro.py")
        return 1
    bdir = os.path.join(ROOT, "builds", "switch")
    if a.clean and os.path.exists(bdir):
        shutil.rmtree(bdir)
    objdir = os.path.join(bdir, "obj")
    os.makedirs(objdir, exist_ok=True)
    print(run([CXX, "--version"]).stdout.splitlines()[0])
    jobs = []
    for s in BC.ENET_SRC:
        src = os.path.join(BC.ENET, s)
        obj = os.path.join(objdir, "enet_" + s + ".o")
        jobs.append((src, obj, [CC] + CFLAGS + ENET_DEFS + ["-I", os.path.join(BC.ENET, "include"), "-c", src, "-o", obj]))
    for s in BC.CORE + BC.GAME:
        src = os.path.join(ROOT, s)
        obj = os.path.join(objdir, s.replace("/", "_") + ".o")
        jobs.append((src, obj, [CXX] + CFLAGS + ["-std=gnu++17", "-I", os.path.join(ROOT, "src"), "-I", os.path.join(ROOT, "include"),
                                                  "-I", os.path.join(BC.ENET, "include"), "-c", src, "-o", obj]))
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for done in ex.map(compile_one, jobs):
            if done:
                print("  compilado", os.path.relpath(done, ROOT))
    elf = os.path.join(bdir, "PortWarsConquest.elf")
    run([CXX, "-specs=" + os.path.join(LIBNX, "switch.specs")] + ARCH + ["-Wl,--gc-sections", "-o", elf] + [j[1] for j in jobs] + LIBS)
    # romfs: dados e assets
    romfs = os.path.join(bdir, "romfs")
    if os.path.exists(romfs):
        shutil.rmtree(romfs)
    for d in ("data", "assets"):
        shutil.copytree(os.path.join(ROOT, d), os.path.join(romfs, d))
    icon = os.path.join(bdir, "icon.jpg")
    make_icon(icon)
    nacp = os.path.join(bdir, "PortWarsConquest.nacp")
    run([os.path.join(TOOLS, "nacptool" + EXE), "--create", "PortWars: Conquest", "PortWars", VERSION, nacp])
    nro = os.path.join(bdir, "PortWarsConquest.nro")
    run([os.path.join(TOOLS, "elf2nro" + EXE), elf, nro, "--icon=" + icon, "--nacp=" + nacp, "--romfsdir=" + romfs])
    print("OK:", os.path.relpath(nro, ROOT), "%.1f MB" % (os.path.getsize(nro) / 1e6))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except RuntimeError as e:
        print(e)
        sys.exit(1)
