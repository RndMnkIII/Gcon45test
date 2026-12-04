#!/usr/bin/env python3
"""GCON45 TEST 1.2: compila y genera build/gcon45test.bin + .cue (Windows, Linux o macOS).

  python build.py [--prefix mipsel-none-elf-] [--license-from VOLCADO.bin]
"""
import argparse
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
LOAD = 0x80010000

CFLAGS = """-march=r3000 -mabi=32 -mfp32 -msoft-float -EL -mno-abicalls -fno-pic -G0
-ffreestanding -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns
-fno-asynchronous-unwind-tables -mno-check-zero-division -O2 -std=gnu11
-Wall -Wextra""".split()


def find_prefix():
    for p in ("mipsel-none-elf-", "mipsel-linux-gnu-", "mipsel-unknown-elf-"):
        if shutil.which(p + "gcc"):
            return p
    sys.exit("No encuentro un GCC para MIPS little-endian (usa --prefix)")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--prefix")
    ap.add_argument("--license-from")
    a = ap.parse_args()
    prefix = a.prefix or find_prefix()

    out = ROOT / "build"
    out.mkdir(exist_ok=True)
    elf, raw, exe = out / "gcontest.elf", out / "gcontest.raw", out / "GCONTEST.EXE"

    subprocess.check_call([sys.executable, str(ROOT / "tools" / "mksfx.py"),
                           str(out / "sfx_data.h")])

    names = ("start.S", "main.c", "ui.c", "game.c", "levels.c", "card.c", "gpu.c",
             "joy.c", "snd.c")
    sources = [str(ROOT / "src" / n) for n in names]
    subprocess.check_call([prefix + "gcc", *CFLAGS, "-I", str(out), "-nostdlib", "-static",
                           "-T", str(ROOT / "src" / "psexe.ld"), "-Wl,--build-id=none",
                           "-o", str(elf), *sources])
    subprocess.check_call([prefix + "objcopy", "-O", "binary", str(elf), str(raw)])

    data = raw.read_bytes()
    data += b"\0" * (-len(data) % 2048)
    header = bytearray(2048)
    header[0:8] = b"PS-X EXE"
    struct.pack_into("<I", header, 0x10, LOAD)          # PC inicial
    struct.pack_into("<II", header, 0x18, LOAD, len(data))
    struct.pack_into("<I", header, 0x30, 0x801FFFF0)    # pila
    exe.write_bytes(bytes(header) + data)
    raw.unlink()

    cmd = [sys.executable, str(ROOT / "tools" / "mkcd.py"), str(exe), str(out / "gcon45test")]
    if a.license_from:
        cmd += ["--license-from", a.license_from]
    subprocess.check_call(cmd)
    print("OK:", out / "gcon45test.cue")


if __name__ == "__main__":
    main()
