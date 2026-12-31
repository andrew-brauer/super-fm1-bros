/* SPDX-License-Identifier: MPL-2.0 */
/* The games, stages and cheats, as pack.c finds them in the firmware. */
#ifndef GAMES_H
#define GAMES_H
#include <stdint.h>
#define NCHEATS 11
#define NSTAGES 32
#define NO_STAGE 0xffu
#define PIC_W 128
#define PIC_H 112
struct patch { uint16_t addr; uint8_t was, val; };
struct cheat { const char *name, *code; };          /* code: the first Game Genie code, for display */
struct game {
    const char *name, *by, *about[2];
    const uint8_t *rom; uint32_t size;
    uint8_t area[NSTAGES];                          /* AreaNumber that world*4+level starts at, or NO_STAGE */
    uint8_t kind[NSTAGES];                          /* 0 water, 1 ground, 2 underground, 3 castle */
    const struct patch *patch;
    uint8_t first[NCHEATS + 1];                     /* cheat c: patch[first[c]] .. patch[first[c+1]-1]; none = not here */
    uint16_t ram[5];                                /* where it keeps world, area, level, mode, task; 0 = not known */
    uint16_t look[5];                               /* Mario's poses, mirroring routine, colours, step between them, name; 0 = not known */
    const uint8_t *pic;                             /* preview, packed (draw.c), or 0 */
    uint8_t keep;                                   /* 0..15: where its records are kept, the same whatever else is added */
};
struct games {
    const struct game *game; const struct cheat *cheat; int n;
    const uint16_t *pic_rgb; const uint8_t *pic_dim;         /* the previews' 128 colours, and a darker one for each */
};
#endif
