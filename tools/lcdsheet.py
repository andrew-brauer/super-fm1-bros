# SPDX-License-Identifier: MPL-2.0
"""lcdsheet.py OUT.png COLUMNS SCALE FILE.565 ...: a sheet of the simulator's LCD pictures"""
import sys, array
from PIL import Image
out, cols, scale, files = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]), sys.argv[4:]
n = int(240 * scale); im = Image.new("RGB", (cols * (n + 4), -(-len(files) // cols) * (n + 4)))
for i, f in enumerate(files):
    a = array.array("H", open(f, "rb").read()); a.byteswap()
    t = Image.new("RGB", (240, 240)); t.putdata([((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31) for v in a])
    im.paste(t.resize((n, n), Image.NEAREST if scale == int(scale) else Image.LANCZOS), (i % cols * (n + 4), i // cols * (n + 4)))
im.save(out)
