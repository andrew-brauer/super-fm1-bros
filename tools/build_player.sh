#!/bin/sh
# Builds docs/player.wasm, the emulator the web page draws previews with. Needs clang and wasm-ld (LLVM), nothing else.
cd "$(dirname "$0")/.." && ${CC:-clang} --target=wasm32 -O2 -ffreestanding -nostdlib -mbulk-memory -w -Iapp \
  -Wl,--no-entry,--strip-all app/nes.c app/launch.c app/looks.c app/pack.c tools/player.c -o docs/player.wasm
