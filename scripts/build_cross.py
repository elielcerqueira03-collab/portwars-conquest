#!/usr/bin/env python3
"""Compilacao cruzada do PortWars: Conquest com Zig (sem WSL/Docker).

Alvos:
  r36s  -> aarch64-linux-gnu, glibc 2.28 (ArkOS/dArkOS/ROCKNIX/AmberELEC no RK3326)
  linux -> x86_64-linux-gnu, glibc 2.28

As SDL2 do sistema do aparelho sao usadas em tempo de execucao. Para linkar sem um
sysroot completo, geramos bibliotecas "casca" (stubs) a partir dos cabecalhos oficiais
do SDL2, com os mesmos SONAMEs das bibliotecas reais (libSDL2-2.0.so.0 etc.).
libc++ vai embutida estaticamente (o Zig faz isso por padrao), evitando conflito com
a libstdc++ do firmware.

Uso: python scripts/build_cross.py r36s|linux [--jobs N] [--clean]
"""
import argparse
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TP = os.path.join(ROOT, "third_party")
ZIG = os.path.join(TP, "zig-windows-x86_64-0.13.0", "zig.exe" if os.name == "nt" else "zig")
if not os.path.exists(ZIG):
    ZIG = shutil.which("zig") or ZIG

TARGETS = {"r36s": "aarch64-linux-gnu.2.28", "linux": "x86_64-linux-gnu.2.28"}
SDL_INC = os.path.join(TP, "SDL2-2.32.10", "include")
IMG_INC = os.path.join(TP, "SDL2_image-2.8.12", "include")
MIX_INC = os.path.join(TP, "SDL2_mixer-2.8.2", "include")
ENET = os.path.join(TP, "enet-1.3.18")

CORE = ["src/core/json.cpp", "src/core/log.cpp", "src/core/crash.cpp", "src/core/paths.cpp", "src/core/loc.cpp",
        "src/game/balance.cpp", "src/game/map.cpp", "src/game/physics.cpp", "src/game/combat.cpp", "src/game/powers.cpp", "src/game/bot_arena.cpp", "src/game/units.cpp",
        "src/game/structures.cpp", "src/game/bot.cpp", "src/game/boss.cpp", "src/game/jungle.cpp", "src/game/items.cpp", "src/game/sim.cpp", "src/game/snapshot.cpp",
        "src/net/net.cpp", "src/net/session.cpp", "src/net/online.cpp", "src/server/server.cpp", "src/save/save.cpp", "src/headless.cpp"]
GAME = ["src/main.cpp", "src/app.cpp", "src/rendering/gfx.cpp", "src/rendering/hero_skins.cpp", "src/rendering/world_render.cpp", "src/rendering/sanctuary_render.cpp", "src/rendering/particles.cpp",
        "src/rendering/fx_assets.cpp", "src/rendering/fx_effects.cpp", "src/rendering/powers_fx.cpp",
        "src/input/input.cpp", "src/audio/audio.cpp", "src/ui/menus.cpp", "src/ui/hud.cpp", "src/ui/vkeyboard.cpp", "src/ui/pointer.cpp"]
ENET_SRC = ["callbacks.c", "compress.c", "host.c", "list.c", "packet.c", "peer.c", "protocol.c", "unix.c"]
ENET_DEFS = ["-DHAS_SOCKLEN_T=1", "-DHAS_FCNTL=1", "-DHAS_POLL=1", "-DHAS_GETADDRINFO=1", "-DHAS_GETNAMEINFO=1",
             "-DHAS_INET_PTON=1", "-DHAS_INET_NTOP=1", "-DHAS_MSGHDR_FLAGS=1"]

LINUX_SDL_CONFIG = """/* SDL_config.h para compilacao cruzada Linux (gerado por scripts/build_cross.py) */
#ifndef SDL_config_h_
#define SDL_config_h_
#include "SDL_platform.h"
#define SIZEOF_VOIDP 8
#define HAVE_GCC_ATOMICS 1
#define HAVE_LIBC 1
#define STDC_HEADERS 1
#define HAVE_ALLOCA_H 1
#define HAVE_CTYPE_H 1
#define HAVE_FLOAT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LIMITS_H 1
#define HAVE_MALLOC_H 1
#define HAVE_MATH_H 1
#define HAVE_MEMORY_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_STDARG_H 1
#define HAVE_STDDEF_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_WCHAR_H 1
#define HAVE_MALLOC 1
#endif
"""


def run(cmd, cwd=ROOT):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError("falhou: %s\n%s%s" % (" ".join(cmd), r.stdout, r.stderr))
    return r


def prepare_includes(bdir):
    """Copia os cabecalhos SDL e troca o SDL_config.h pelo de Linux."""
    inc = os.path.join(bdir, "include")
    if os.path.exists(inc):
        shutil.rmtree(inc)
    os.makedirs(inc)
    for d in (SDL_INC, IMG_INC, MIX_INC):
        for f in os.listdir(d):
            if f.endswith(".h"):
                shutil.copy(os.path.join(d, f), inc)
    with open(os.path.join(inc, "SDL_config.h"), "w") as f:
        f.write(LINUX_SDL_CONFIG)
    return inc


def stub_lib(bdir, target, inc, lib, headers, soname):
    names = set()
    pat = re.compile(r"extern\s+(?:DECLSPEC|SDL_DECLSPEC)[^;{]*?\bSDLCALL\s+(\w+)\s*\(", re.S)
    for h in headers:
        with open(os.path.join(inc, h), encoding="utf-8", errors="ignore") as f:
            names.update(pat.findall(f.read()))
    src = os.path.join(bdir, "stub_%s.c" % lib)
    with open(src, "w") as f:
        f.write("/* biblioteca casca apenas para linkar; a real vem do sistema */\n")
        for n in sorted(names):
            f.write("void %s(void) {}\n" % n)
    out = os.path.join(bdir, "stubs", "lib%s.so" % lib)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    run([ZIG, "cc", "-target", target, "-shared", "-o", out, src, "-Wl,-soname," + soname])
    return len(names)


def _newest_header():
    # Os objetos dependem dos cabecalhos do projeto: se algum .h mudou, recompila.
    newest = 0.0
    for d, _, files in os.walk(os.path.join(ROOT, "src")):
        for f in files:
            if f.endswith((".h", ".hpp")):
                newest = max(newest, os.path.getmtime(os.path.join(d, f)))
    return newest


NEWEST_HEADER = _newest_header()


def compile_one(args):
    src, obj, cmd = args
    if os.path.exists(obj) and os.path.getmtime(obj) >= max(os.path.getmtime(src), NEWEST_HEADER):
        return None
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    run(cmd)
    return src


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("target", choices=sorted(TARGETS))
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    a = ap.parse_args()
    triple = TARGETS[a.target]
    bdir = os.path.join(ROOT, "builds", a.target)
    if a.clean and os.path.exists(bdir):
        shutil.rmtree(bdir)
    os.makedirs(bdir, exist_ok=True)
    print("zig:", run([ZIG, "version"]).stdout.strip(), "| alvo:", triple)
    inc = prepare_includes(bdir)
    sdl_headers = [f for f in os.listdir(inc) if (f.startswith("SDL_") or f == "SDL.h") and not f.startswith(("SDL_image", "SDL_mixer"))]
    n1 = stub_lib(bdir, triple, inc, "SDL2", sdl_headers, "libSDL2-2.0.so.0")
    n2 = stub_lib(bdir, triple, inc, "SDL2_image", ["SDL_image.h"], "libSDL2_image-2.0.so.0")
    n3 = stub_lib(bdir, triple, inc, "SDL2_mixer", ["SDL_mixer.h"], "libSDL2_mixer-2.0.so.0")
    print("stubs: SDL2 %d, SDL2_image %d, SDL2_mixer %d funcoes" % (n1, n2, n3))
    common = ["-target", triple, "-O2", "-g0", "-fno-sanitize=undefined", "-ffunction-sections", "-fdata-sections"]
    jobs = []
    objdir = os.path.join(bdir, "obj")
    for s in ENET_SRC:
        src = os.path.join(ENET, s)
        obj = os.path.join(objdir, "enet_" + s + ".o")
        jobs.append((src, obj, [ZIG, "cc"] + common + ENET_DEFS + ["-I", os.path.join(ENET, "include"), "-c", src, "-o", obj]))
    for s in CORE + GAME:
        src = os.path.join(ROOT, s)
        obj = os.path.join(objdir, s.replace("/", "_") + ".o")
        jobs.append((src, obj, [ZIG, "c++"] + common + ["-std=c++17", "-I", os.path.join(ROOT, "src"), "-I", os.path.join(ROOT, "include"),
                                                       "-I", inc, "-I", os.path.join(ENET, "include"), "-D_REENTRANT", "-c", src, "-o", obj]))
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for done in ex.map(compile_one, jobs):
            if done:
                print("  compilado", os.path.relpath(done, ROOT))
    objs = [j[1] for j in jobs]
    core_objs = [o for o in objs if "_src_main.cpp" not in o and not any(g.replace("/", "_") in o for g in GAME)]
    game_objs = [o for o in objs if o not in core_objs or True]
    out = os.path.join(bdir, "portwarsconquest")
    link = [ZIG, "c++", "-target", triple, "-o", out] + game_objs + [
        "-L", os.path.join(bdir, "stubs"), "-lSDL2_mixer", "-lSDL2_image", "-lSDL2", "-lpthread", "-lm", "-ldl",
        "-Wl,--gc-sections", "-Wl,-rpath,$ORIGIN/libs", "-s"]
    run(link)
    # executavel sem video (testes de rede no aparelho)
    hl_src = os.path.join(ROOT, "src", "headless_main.cpp")
    hl_obj = os.path.join(objdir, "headless_main.o")
    compile_one((hl_src, hl_obj, [ZIG, "c++"] + common + ["-std=c++17", "-I", os.path.join(ROOT, "src"), "-c", hl_src, "-o", hl_obj]))
    enet_objs = [o for o in objs if os.path.basename(o).startswith("enet_")]
    core_only = [os.path.join(objdir, s.replace("/", "_") + ".o") for s in CORE]
    run([ZIG, "c++", "-target", triple, "-o", os.path.join(bdir, "portwars_headless"), hl_obj] + core_only + enet_objs + ["-lpthread", "-lm", "-s"])
    # servidor dedicado (sem SDL)
    sv_src = os.path.join(ROOT, "src", "server", "main.cpp")
    sv_obj = os.path.join(objdir, "server_main.o")
    compile_one((sv_src, sv_obj, [ZIG, "c++"] + common + ["-std=c++17", "-I", os.path.join(ROOT, "src"), "-I", os.path.join(ROOT, "include"), "-I", inc, "-I", os.path.join(ENET, "include"), "-c", sv_src, "-o", sv_obj]))
    run([ZIG, "c++", "-target", triple, "-o", os.path.join(bdir, "portwars_server"), sv_obj] + core_only + enet_objs + ["-lpthread", "-lm", "-s"])
    print("OK:", os.path.relpath(out, ROOT), "%.1f MB" % (os.path.getsize(out) / 1e6))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except RuntimeError as e:
        print(e)
        sys.exit(1)
