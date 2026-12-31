# SPDX-License-Identifier: MPL-2.0
"""pack_data.py OUT.h: the block of games as a C array. Empty, as published, unless FM1_PACK names a file that
tools/make.mjs --pack wrote (for the tests on a PC)."""
import os, re, struct, sys
here = os.path.dirname(os.path.abspath(__file__))
h = open(here + "/../app/pack.h", encoding="utf-8").read()
room, version = (int(re.search(rf"#define {n} (\d+)", h)[1]) for n in ("PACK_ROOM", "PACK_VERSION"))
f = os.environ.get("FM1_PACK")
d = open(f, "rb").read() if f else struct.pack("<8sHHIIIIII", b"FM1GAMES", version, 0, room, 36, 0, 0, 0, 0)
if len(d) > room or d[:8] != b"FM1GAMES": sys.exit("pack_data: not a block of games")
d += b"\xff" * (room - len(d))
rows = "\n".join(",".join(map(str, d[i:i+64])) + "," for i in range(0, room, 64))
open(sys.argv[1], "w", newline="\n").write(f'#include "pack.h"\nstatic const uint8_t pack_data[PACK_ROOM] __attribute__((aligned(4))) = {{\n{rows}\n}};\n')
print("games:", struct.unpack_from("<H", d, 10)[0])
