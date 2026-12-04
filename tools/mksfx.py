#!/usr/bin/env python3
"""Sintetiza los efectos de sonido y los codifica en SPU-ADPCM.

Uso: mksfx.py SALIDA.h

Todo se genera por formula (no hay muestras de terceros). El resultado es
determinista, para que dos compilaciones den el mismo binario.
"""
import math
import struct
import sys

RATE = 22050                  # Hz (PITCH de la SPU = 0800h)

# Filtros de prediccion de la SPU (psx-spx), en 1/64
F0 = (0, 60, 115, 98, 122)
F1 = (0, 0, -52, -55, -60)


# ---------------------------------------------------------------- sintesis
def noise_source(seed=0x1D87):
    state = seed

    def next_value():
        nonlocal state
        bit = (state ^ (state >> 2) ^ (state >> 3) ^ (state >> 5)) & 1
        state = (state >> 1) | (bit << 15)
        return state / 32768.0 - 1.0

    return next_value


def samples(seconds):
    return [i / RATE for i in range(int(RATE * seconds))]


def shot():
    """Detonacion: ruido filtrado que decae deprisa mas un golpe grave."""
    noise = noise_source()
    out, low = [], 0.0
    for t in samples(0.30):
        low += 0.45 * (noise() - low)
        crack = noise() * math.exp(-t / 0.012)
        body = low * math.exp(-t / 0.070)
        thump = math.sin(2 * math.pi * (140 - 260 * t) * t) * math.exp(-t / 0.060)
        out.append(0.55 * crack + 0.80 * body + 0.55 * thump)
    return out


def hit():
    """Campanilla metalica al acertar."""
    return [(0.55 * math.sin(2 * math.pi * 1568 * t) + 0.30 * math.sin(2 * math.pi * 2349 * t)
             + 0.15 * math.sin(2 * math.pi * 3729 * t)) * math.exp(-t / 0.075)
            for t in samples(0.28)]


def click(noise, t, freq):
    if t < 0:
        return 0.0
    return (0.6 * noise() + 0.4 * math.sin(2 * math.pi * freq * t)) * math.exp(-t / 0.004)


def empty():
    """Percutor sin bala."""
    noise = noise_source(0x3C11)
    return [0.7 * click(noise, t, 2400) for t in samples(0.05)]


def reload():
    """Dos chasquidos: cargador y corredera."""
    noise = noise_source(0x5A5A)
    return [0.8 * (click(noise, t, 900) if t < 0.11 else click(noise, t - 0.11, 1500))
            for t in samples(0.18)]


def melody(notes, step):
    out = []
    for freq in notes:
        for t in samples(step):
            square = 1.0 if (t * freq) % 1.0 < 0.5 else -1.0
            env = min(1.0, t / 0.004) * math.exp(-t / (step * 0.8))
            out.append(0.40 * square * env)
    return out


def start():
    return melody((523.25, 659.26, 783.99, 1046.50), 0.08)


def over():
    return melody((783.99, 659.26, 523.25, 392.00), 0.14)


def bad():
    """Zumbido grave al acertar a un objeto prohibido."""
    out = []
    for t in samples(0.35):
        square = 1.0 if (t * (150 - 120 * t)) % 1.0 < 0.5 else -1.0
        out.append(0.50 * square * min(1.0, t / 0.004) * math.exp(-t / 0.22))
    return out


def level():
    """Fanfarria de nivel superado."""
    return melody((659.26, 783.99, 659.26, 783.99, 1046.50, 1318.51), 0.07)


# El orden coincide con el enum de src/snd.h
EFFECTS = (("SHOT", shot), ("HIT", hit), ("EMPTY", empty), ("RELOAD", reload),
           ("START", start), ("OVER", over), ("BAD", bad), ("LEVEL", level))


# ---------------------------------------------------------------- ADPCM
def clamp16(v):
    return -32768 if v < -32768 else 32767 if v > 32767 else v


def encode_block(block, old, older):
    """Prueba todos los filtros y desplazamientos y se queda con el mejor."""
    best = None
    for filt in range(5):
        for shift in range(13):
            s1, s2, error, nibbles = old, older, 0, []
            for target in block:
                predicted = (s1 * F0[filt] + s2 * F1[filt] + 32) >> 6
                step = 1 << (12 - shift)
                n = max(-8, min(7, (target - predicted + step // 2) // step))
                value = clamp16(n * step + predicted)
                error += (target - value) ** 2
                if best and error >= best[0]:
                    break
                nibbles.append(n & 15)
                s2, s1 = s1, value
            else:
                best = (error, shift | (filt << 4), nibbles, s1, s2)
    return best[1], best[2], best[3], best[4]


def encode(signal):
    pcm = [clamp16(int(round(v * 28000))) for v in signal]
    pcm += [0] * (-len(pcm) % 28)
    data, old, older = bytearray(), 0, 0
    count = len(pcm) // 28
    for i in range(count):
        header, nibbles, old, older = encode_block(pcm[i * 28:(i + 1) * 28], old, older)
        flags = 0x01 if i == count - 1 else 0x00      # fin: la voz se silencia
        data += bytes((header, flags))
        data += bytes(nibbles[j] | (nibbles[j + 1] << 4) for j in range(0, 28, 2))
    return bytes(data)


# ---------------------------------------------------------------- salida
def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    bank, offsets = bytearray(), []
    for _, make in EFFECTS:
        offsets.append(len(bank))
        bank += encode(make())
    bank += bytes(-len(bank) % 64)                     # bloques DMA de 16 palabras
    words = struct.unpack("<%dI" % (len(bank) // 4), bank)

    lines = ["/* Generado por tools/mksfx.py: no editar */",
             "#define SFX_PITCH 0x%04X" % (RATE * 4096 // 44100),
             "#define SFX_BANK_WORDS %d" % len(words),
             "static const uint16_t sfx_offset[%d] = {" % len(offsets),
             "    " + ", ".join(str(o) for o in offsets),
             "};",
             "static const uint32_t sfx_bank[SFX_BANK_WORDS] = {"]
    for i in range(0, len(words), 6):
        lines.append("    " + " ".join("0x%08X," % w for w in words[i:i + 6]))
    lines.append("};")
    with open(sys.argv[1], "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("Sonido: %d efectos, %d bytes" % (len(offsets), len(bank)))


if __name__ == "__main__":
    main()
