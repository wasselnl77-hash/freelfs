#!/usr/bin/env python3
# ppm2png.py IN.ppm OUT.png -- binary PPM (P6, 255) to PNG, standard library only.
# SPDX-License-Identifier: Apache-2.0
import struct, sys, zlib

data = open(sys.argv[1], "rb").read()
parts = data.split(b"\n", 3)
assert parts[0] == b"P6" and parts[2] == b"255"
w, h = map(int, parts[1].split())
pix = parts[3]
raw = b"".join(b"\0" + pix[y * w * 3:(y + 1) * w * 3] for y in range(h))

def chunk(tag, body):
    c = struct.pack(">I", len(body)) + tag + body
    return c + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) \
    + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
open(sys.argv[2], "wb").write(png)
