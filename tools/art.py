# SPDX-License-Identifier: MPL-2.0
"""art.py: draws the web page's pixel art, docs/art/*.png. All of it is made here, from shapes and the small maps
below; nothing is taken from a game."""
import os
from PIL import Image
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "art")
rgb = lambda h: tuple(int(h[i:i+2], 16) for i in (0, 2, 4)) + (255,)
INK = rgb("14102a")
def new(w, h, c=None): return Image.new("RGBA", (w, h), rgb(c) if c else (0, 0, 0, 0))
def save(im, name): im.save(os.path.join(OUT, name + ".png"), optimize=True)
def sheet(frames):
    im = new(sum(f.width for f in frames), frames[0].height); x = 0
    for f in frames: im.paste(f, (x, 0)); x += f.width
    return im
def drawn(rows, colours):
    im = new(len(rows[0]), len(rows))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != " ": im.putpixel((x, y), colours[c])
    return im

def bricks(name, face, light, dark, seam):          # 16x16: two courses, half a brick apart
    im = new(16, 16, seam)
    for course in range(2):
        for x in range(16):
            for y in range(7):
                k = (x + 5 * course) % 16
                if k == 15: continue
                c = light if y == 0 or k == 0 else dark if y == 6 or k == 14 else face
                im.putpixel((x, y + course * 8), rgb(c))
    for x, y in ((4, 3), (5, 3), (10, 4), (3, 12), (11, 11), (12, 11)): im.putpixel((x, y), rgb(dark))
    save(im, name)
def stone(name, face, light, dark, seam):           # 16x16: one cut stone
    im = new(16, 16, seam)
    for y in range(15):
        for x in range(15):
            c = light if x < 2 or y < 2 else dark if x > 12 or y > 12 else face
            if x + y == 14 and (x < 2 or y < 2): c = face
            im.putpixel((x, y), rgb(c))
    for x, y in ((5, 5), (6, 6), (6, 7), (7, 8), (9, 4), (4, 10), (10, 9), (10, 10)): im.putpixel((x, y), rgb(dark))
    save(im, name)

def blob(w, h, circles, face, shade, floor=None):   # overlapping circles with an outline and a shaded underside
    floor = h if floor is None else floor
    inside = lambda x, y: y < floor and any((x + .5 - a) ** 2 + (y + .5 - b) ** 2 < r * r for a, b, r in circles)
    im = new(w, h)
    for y in range(h):
        for x in range(w):
            if not inside(x, y): continue
            edge = any(not inside(x + i, y + j) for i, j in ((1, 0), (-1, 0), (0, -1)) if y + j < floor)
            low = any(not inside(x + i, y + j) for i, j in ((0, 3), (2, 2))) and y > h // 3
            im.putpixel((x, y), INK if edge or (y == floor - 1 and floor < h) else rgb(shade if low else face))
    return im
def hill(name, w, h, face, dot):
    im = new(w, h)
    top = lambda x: h * (1 - (1 - ((x + .5) / (w / 2) - 1) ** 2) ** .8)
    for x in range(w):
        for y in range(h):
            if y < top(x): continue
            im.putpixel((x, y), INK if y - 1 < top(x) or y < min(top(max(x - 1, 0)), h) or y < min(top(min(x + 1, w - 1)), h) else rgb(face))
    for cx, cy in ((.42, .42), (.6, .56), (.3, .74), (.72, .82), (.5, .86)):
        for i, j in ((0, 0), (1, 0), (0, 1), (1, 1), (0, 2)): im.putpixel((int(w * cx) + i, int(h * cy) + j), rgb(dot))
    save(im, name)

def pipe():
    tones = ["14102a", "0d6b2e", "5fe06a", "5fe06a", "b6f7a0", "5fe06a", "2fb84a", "2fb84a"]
    def column(x, w):
        d = min(x, w - 1 - x)
        if d == 0: return tones[0]
        t = x / w
        return tones[2] if t < .14 else tones[4] if t < .26 else tones[5] if t < .5 else tones[6] if t < .78 else tones[1]
    body = new(28, 8); cap = new(32, 14)
    for x in range(28):
        for y in range(8): body.putpixel((x, y), rgb(column(x, 28)))
    for x in range(32):
        for y in range(14): cap.putpixel((x, y), INK if y in (0, 13) else rgb("b6f7a0") if y == 1 and 0 < x < 31 else rgb(column(x, 32)))
    im = new(32, 46)
    for y in range(14, 46, 8): im.paste(body, (2, y))
    im.paste(cap, (0, 0)); save(im, "pipe")

def block():                                        # a prize block, three shades of shine, and the empty one
    mark = ["  ####  ", " ##  ## ", "     ## ", "    ##  ", "   ##   ", "        ", "   ##   "]
    out = []
    for face in ("ffb52e", "ffc95c", "f09a1a", None):
        im = new(16, 16, "14102a")
        f = rgb(face or "a8623a"); hi = rgb("fff0b0" if face else "cf8a5c"); lo = rgb("a85a10" if face else "6e3a20")
        for y in range(1, 15):
            for x in range(1, 15): im.putpixel((x, y), hi if x == 1 or y == 1 else lo if x == 14 or y == 14 else f)
        for x, y in ((3, 3), (12, 3), (3, 12), (12, 12)): im.putpixel((x, y), lo)
        if face:
            for y, r in enumerate(mark):
                for x, c in enumerate(r):
                    if c == "#": im.putpixel((x + 5, y + 5), lo); im.putpixel((x + 4, y + 4), rgb("ffffff"))
        out.append(im)
    save(sheet(out[:3] + [out[1]]), "block"); save(out[0].resize((64, 64), 0), "icon"); save(out[3], "block-used")
def coin():
    out = []
    for w in (5, 3.4, 1.2, 3.4):
        im = new(16, 16)
        for y in range(16):
            for x in range(16):
                d = ((x - 7.5) / w) ** 2 + ((y - 7.5) / 7) ** 2
                if d < 1: im.putpixel((x, y), rgb("a85a10") if d > .72 and w > 2 else rgb("fff0b0") if x < 7 and w > 2 else rgb("ffb52e"))
        if w > 3:
            for y in range(5, 11): im.putpixel((7, y), rgb("a85a10")); im.putpixel((8, y), rgb("a85a10")) if w > 4 else None
        out.append(im)
    save(sheet(out), "coin")

def hero():                                         # a pocket synth out for a walk
    body = ["                ", "       kk       ", "  kkkkkkkkkkkk  ", " kwwwwwwwwwwwwk ", " kwkkkkkkkkkrwk ", " kwktttkttttkwwk"[:16], " kwktktktkttkrwk", " kwktttttttkkwwk"[:16],
            " kwkkkkkkkkkwwk ", " kwwwwwwwwwwwwk ", " kwkwkwkwkwkwwk ", " kwkwkwkwkwkwwk ", "  kkkkkkkkkkkk  "]
    legs = [["   kk    kk     ", "  kk      kk    ", " rrr      rrr   "], ["     kk kk      ", "     kk kk      ", "    rrrrrr      "]]
    c = {"k": INK, "w": rgb("f4f1e4"), "t": rgb("63dcc6"), "r": rgb("ff6b57")}
    save(sheet([drawn([r.ljust(16)[:16] for r in body + l], c) for l in legs]), "hero")
def lava():
    im = new(8, 16)
    for x in range(8):
        top = (3, 2, 1, 1, 2, 3, 4, 4)[x]
        for y in range(top, 16): im.putpixel((x, y), rgb("ffe08a" if y < top + 2 else "ff7a2e" if y < top + 5 else "d8321e"))
    save(im, "lava")
def flag():
    im = new(12, 112)
    for y in range(8, 112):
        for x, c in ((4, INK), (5, rgb("b6f7a0")), (6, rgb("2fb84a")), (7, INK)): im.putpixel((x, y), c)
    for y in range(9):
        for x in range(1, 11):
            d = (x - 5.5) ** 2 + (y - 4) ** 2
            if d < 20: im.putpixel((x, y), INK if d > 12 else rgb("ffb52e"))
    save(im, "pole")
    im = new(18, 17)                                # the flag has a musical note on it
    for y in range(17):
        for x in range(abs(y - 8), 18): im.putpixel((x, y), rgb("ff6b57"))
    for x, y in ((12, 3), (13, 3), (14, 4), (12, 4), (12, 5), (12, 6), (12, 7), (12, 8), (12, 9), (12, 10), (11, 10), (10, 10), (11, 11), (10, 11), (12, 11), (11, 9)): im.putpixel((x, y), rgb("ffffff"))
    save(im, "flag")
def castle():
    im = new(80, 72); wall, light, dark = rgb("c96f3b"), rgb("ffcf9e"), rgb("7e3d1c")
    def room(x0, y0, w, h):
        for y in range(h):
            for x in range(w):
                c = dark if y % 6 == 5 or (x + 4 * (y // 6 % 2)) % 9 == 8 else light if y % 6 == 0 else wall
                im.putpixel((x0 + x, y0 + y), INK if x in (0, w - 1) else c)
        for x in range(w):                          # battlements
            if x // 5 % 2 == 0:
                for y in range(5): im.putpixel((x0 + x, y0 - 5 + y), INK if y == 0 or x in (0, w - 1) or x % 5 in (0, 4) else wall)
    room(20, 14, 40, 26); room(0, 40, 80, 32)
    for x in range(80):
        for y in range(72):
            if (32 <= x < 48 and y > 50 and ((x - 39.5) ** 2 + max(0, 58 - y) ** 2 < 64)) or (y in range(22, 32) and (27 <= x < 32 or 48 <= x < 53)): im.putpixel((x, y), INK)
    save(im, "castle")

os.makedirs(OUT, exist_ok=True)
bricks("brick", "c4602c", "ffb48a", "7e3214", "14102a"); bricks("brick-cave", "1c7f9c", "7be0ea", "0b4560", "03060f"); bricks("brick-castle", "8d8d9b", "d6d6e0", "555565", "0b0b14")
stone("ground", "c8703c", "ffc79c", "80401c", "14102a")
save(blob(48, 26, [(11, 17, 9), (22, 12, 11), (35, 16, 10), (26, 20, 6), (6, 20, 5.5), (42, 20, 5.5)], "ffffff", "a9d4ff"), "cloud")
save(blob(56, 20, [(11, 18, 10), (26, 13, 12.5), (43, 17, 11)], "5fd35a", "2f9e44"), "bush")
hill("hill", 96, 44, "3fae4e", "1f7a35"); pipe(); block(); coin(); hero(); lava(); flag(); castle()
