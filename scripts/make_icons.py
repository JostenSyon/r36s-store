#!/usr/bin/env python3
"""Genera l'icona di System Info (256x256, barre colorate su fondo verde acqua scuro). Solo libreria standard."""
import struct, zlib, sys

S = 256
BG, CARD, EDGE = (10, 63, 61), (16, 88, 84), (127, 209, 203)
BARS = [(0.42, (120, 214, 140)), (0.72, (240, 195, 106)), (0.30, (120, 214, 140)), (0.88, (235, 110, 110))]


def pixel(x, y):
    # cornice arrotondata semplice
    m = 18
    if not (m <= x < S - m and m <= y < S - m):
        return BG
    if x < m + 3 or x >= S - m - 3 or y < m + 3 or y >= S - m - 3:
        return EDGE
    # barre
    bw, gap, left, base, top = 34, 14, 46, 200, 60
    for i, (h, col) in enumerate(BARS):
        x0 = left + i * (bw + gap)
        if x0 <= x < x0 + bw:
            y0 = base - int((base - top) * h)
            if y0 <= y < base:
                return col
    if y == base + 2 or y == base + 3:
        return EDGE
    return CARD


def png(path):
    rows = []
    for y in range(S):
        row = bytearray(b"\0")
        for x in range(S):
            row += bytes(pixel(x, y))
        rows.append(bytes(row))
    def ch(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    data = (b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", S, S, 8, 2, 0, 0, 0))
            + ch(b"IDAT", zlib.compress(b"".join(rows), 9)) + ch(b"IEND", b""))
    open(path, "wb").write(data)


if __name__ == "__main__":
    png(sys.argv[1] if len(sys.argv) > 1 else "src/sysinfo/sysinfo/icon.png")
