# SPDX-License-Identifier: MPL-2.0
"""Write app/palette.h: the 64 NES colours as big-endian RGB565, from the 2C02's composite signal."""
import math, os
LO = (.350, .518, .962, 1.550); HI = (1.094, 1.506, 1.962, 1.962)
BLACK, WHITE = .518, 1.962
def rgb(p):
    c, l = p & 15, p >> 4
    if c > 13: l = 1
    lo, hi = LO[l], HI[l]
    if c == 0: lo = hi
    if c > 12: hi = lo
    y = i = q = 0
    for t in range(12):
        v = ((hi if (c + t) % 12 < 6 else lo) - BLACK) / (WHITE - BLACK)
        a = math.pi * (t + 3.9) / 6
        y += v / 12; i += v * math.cos(a) / 6; q += v * math.sin(a) / 6
    out = (y + .956*i + .619*q, y - .272*i - .647*q, y - 1.106*i + 1.703*q)
    return [min(255, max(0, round(255 * max(0, v) ** (2.2 / 2.0)))) for v in out]
def main():
    vals = []
    for p in range(64):
        r, g, b = rgb(p); v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
        vals.append((v >> 8) | (v & 255) << 8)
    rows = "\n".join("    " + " ".join("0x%04x," % v for v in vals[i:i+8]) for i in range(0, 64, 8))
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "palette.h")
    open(path, "w", newline="\n").write("/* made by tools/palette.py */\nstatic const uint16_t nes_rgb565be[64] = {\n%s\n};\n" % rows)
if __name__ == "__main__": main()
