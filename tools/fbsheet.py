# SPDX-License-Identifier: MPL-2.0
"""fbsheet.py OUT.png COLUMNS FILE.fb ...: a contact sheet of raw 256x240 palette pictures"""
import re, sys, os
from PIL import Image, ImageDraw
here = os.path.dirname(os.path.abspath(__file__))
be = [int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{4})", open(here + "/../app/palette.h").read())][:64]
pal = []
for v in be:
    v = (v & 255) << 8 | v >> 8
    pal += [(v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31]
out, cols, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
im = Image.new("RGB", (cols * 130, -(-len(files) // cols) * 134)); d = ImageDraw.Draw(im)
for i, f in enumerate(files):
    t = Image.frombytes("P", (256, 240), open(f, "rb").read()); t.putpalette(pal)
    x, y = i % cols * 130, i // cols * 134
    im.paste(t.convert("RGB").resize((128, 120)), (x, y + 12)); d.text((x, y), os.path.basename(f)[:-3], fill="white")
im.save(out)
