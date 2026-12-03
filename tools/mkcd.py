#!/usr/bin/env python3
"""Genera una imagen BIN/CUE de PlayStation (MODE2/2352) con SYSTEM.CNF y un PS-EXE.

Uso: mkcd.py EXE SALIDA_SIN_EXTENSION [--license-from VOLCADO.bin]
"""
import argparse
import os
import struct

SECTOR = 2352
TOTAL_SECTORS = 600          # relleno para que el lector tenga margen
VOLUME = "GCON45_TEST"
EXE_NAME = "GCONTEST.EXE"
DATE = (2026, 1, 1)          # fecha fija: compilaciones reproducibles

# ---------------------------------------------------------------- EDC / ECC
EDC_LUT, ECC_F, ECC_B = [0] * 256, [0] * 256, [0] * 256
for i in range(256):
    j = ((i << 1) ^ (0x11D if i & 0x80 else 0)) & 0xFF
    ECC_F[i] = j
    ECC_B[i ^ j] = i
    e = i
    for _ in range(8):
        e = (e >> 1) ^ (0xD8018001 if e & 1 else 0)
    EDC_LUT[i] = e


def edc(data):
    e = 0
    for b in data:
        e = (e >> 8) ^ EDC_LUT[(e ^ b) & 0xFF]
    return struct.pack("<I", e)


def ecc_block(sec, major_count, minor_count, major_mult, minor_inc, dest):
    size = major_count * minor_count
    for major in range(major_count):
        index = (major >> 1) * major_mult + (major & 1)
        a = b = 0
        for _ in range(minor_count):
            t = sec[0x0C + index]
            index = (index + minor_inc) % size
            a ^= t
            b ^= t
            a = ECC_F[a]
        a = ECC_B[ECC_F[a] ^ b]
        sec[dest + major] = a
        sec[dest + major + major_count] = a ^ b


def bcd(n):
    return ((n // 10) << 4) | (n % 10)


def make_sector(lba, data, submode=0x08, sub=None):
    """Sector Mode 2. Form 1 salvo que el submodo tenga el bit 5 (Form 2)."""
    sub = sub if sub is not None else bytes((0, 0, submode, 0))
    form2 = bool(sub[2] & 0x20)
    size = 2324 if form2 else 2048
    data = data.ljust(size, b"\0")
    assert len(data) == size

    sec = bytearray(SECTOR)
    sec[0:12] = b"\x00" + b"\xFF" * 10 + b"\x00"
    sec[16:24] = sub * 2
    sec[24:24 + size] = data
    if form2:
        sec[2348:2352] = edc(sec[16:2348])
    else:
        sec[2072:2076] = edc(sec[16:2072])
        # ECC con la cabecera a cero (Mode 2)
        ecc_block(sec, 86, 24, 2, 86, 0x81C)
        ecc_block(sec, 52, 43, 86, 88, 0x8C8)
    m, rest = divmod(lba + 150, 75 * 60)
    s, f = divmod(rest, 75)
    sec[12:16] = bytes((bcd(m), bcd(s), bcd(f), 2))
    return bytes(sec)


# ---------------------------------------------------------------- ISO 9660
def both16(v):
    return struct.pack("<H", v) + struct.pack(">H", v)


def both32(v):
    return struct.pack("<I", v) + struct.pack(">I", v)


def dir_record(name, lba, size, is_dir=False):
    date = bytes((DATE[0] - 1900, DATE[1], DATE[2], 0, 0, 0, 0))
    pad = b"" if len(name) % 2 else b"\0"
    xa_attr = 0x8D55 if is_dir else 0x0D55
    xa = struct.pack(">HHH2sB5x", 0, 0, xa_attr, b"XA", 0)
    body = (both32(lba) + both32(size) + date + bytes((2 if is_dir else 0, 0, 0))
            + both16(1) + bytes((len(name),)) + name + pad + xa)
    return bytes((2 + len(body), 0)) + body


def dtime(valid=True):
    if not valid:
        return b"0" * 16 + b"\0"
    return b"%04d%02d%02d00000000\0" % DATE


def build(exe, out, license_from=None):
    exe_data = open(exe, "rb").read()
    assert exe_data[:8] == b"PS-X EXE" and len(exe_data) % 2048 == 0

    cnf = ("BOOT=cdrom:\\%s;1\r\nTCB=4\r\nEVENT=10\r\nSTACK=801FFFF0\r\n" % EXE_NAME).encode()

    path_l, path_m, root = 18, 20, 22
    cnf_lba = 23
    exe_lba = cnf_lba + 1
    exe_sectors = len(exe_data) // 2048

    root_dir = (dir_record(b"\x00", root, 2048, True)
                + dir_record(b"\x01", root, 2048, True)
                + dir_record(EXE_NAME.encode() + b";1", exe_lba, len(exe_data))
                + dir_record(b"SYSTEM.CNF;1", cnf_lba, len(cnf)))

    ptl = struct.pack("<BBIHBB", 1, 0, root, 1, 0, 0)
    ptm = struct.pack(">BBIHBB", 1, 0, root, 1, 0, 0)

    def text(s, n):
        return s.encode().ljust(n, b" ")

    pvd = bytearray(2048)
    pvd[0:8] = b"\x01CD001\x01\x00"
    pvd[8:40] = text("PLAYSTATION", 32)
    pvd[40:72] = text(VOLUME, 32)
    pvd[80:88] = both32(TOTAL_SECTORS)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(2048)
    pvd[132:140] = both32(len(ptl))
    pvd[140:148] = struct.pack("<II", path_l, path_l + 1)
    pvd[148:156] = struct.pack(">II", path_m, path_m + 1)
    rr = dir_record(b"\x00", root, 2048, True)[:34]
    pvd[156:190] = bytes((34,)) + rr[1:]
    pvd[190:318] = text(VOLUME, 128)
    pvd[318:446] = text("", 128)
    pvd[446:574] = text("", 128)
    pvd[574:702] = text("PLAYSTATION", 128)
    pvd[702:813] = text("", 111)
    pvd[813:830] = dtime()
    pvd[830:847] = dtime()
    pvd[847:864] = dtime(False)
    pvd[864:881] = dtime(False)
    pvd[881] = 1
    pvd[1024:1032] = b"CD-XA001"

    sectors = [None] * TOTAL_SECTORS

    # Area de sistema (0..15): vacia, o copiada de un volcado propio
    if license_from:
        with open(license_from, "rb") as f:
            raw = f.read(16 * SECTOR)
        if len(raw) != 16 * SECTOR or raw[:12] != b"\x00" + b"\xFF" * 10 + b"\x00":
            raise SystemExit("--license-from necesita un .bin MODE2/2352")
        for n in range(16):
            s = raw[n * SECTOR:(n + 1) * SECTOR]
            form2 = bool(s[18] & 0x20)
            sectors[n] = make_sector(n, s[24:2348 if form2 else 2072], sub=s[16:20])
    else:
        for n in range(16):
            sectors[n] = make_sector(n, b"")

    sectors[16] = make_sector(16, bytes(pvd), 0x09)
    sectors[17] = make_sector(17, b"\xFFCD001\x01", 0x89)
    for n in (path_l, path_l + 1):
        sectors[n] = make_sector(n, ptl, 0x89)
    for n in (path_m, path_m + 1):
        sectors[n] = make_sector(n, ptm, 0x89)
    sectors[root] = make_sector(root, root_dir, 0x89)
    sectors[cnf_lba] = make_sector(cnf_lba, cnf, 0x89)
    for i in range(exe_sectors):
        last = i == exe_sectors - 1
        sectors[exe_lba + i] = make_sector(exe_lba + i, exe_data[i * 2048:(i + 1) * 2048],
                                           0x89 if last else 0x08)
    for n in range(TOTAL_SECTORS):
        if sectors[n] is None:
            sectors[n] = make_sector(n, b"")

    with open(out + ".bin", "wb") as f:
        f.write(b"".join(sectors))
    with open(out + ".cue", "w", newline="\r\n") as f:
        f.write('FILE "%s.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
                % os.path.basename(out))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("exe")
    ap.add_argument("out")
    ap.add_argument("--license-from")
    a = ap.parse_args()
    build(a.exe, a.out, a.license_from)
