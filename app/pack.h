/* SPDX-License-Identifier: MPL-2.0 */
/* The games: one block in the firmware that is published empty. The web page (docs/) or tools/make.mjs fills it with
   games from the player's own files. All numbers little-endian; places are counted from the start of the block. */
#ifndef PACK_H
#define PACK_H
#include "games.h"
#define PACK_ROOM 458752u
#define PACK_MAGIC "FM1GAMES"
#define PACK_VERSION 1
#define PACK_GAMES 10                               /* at most */
struct pack_head { char magic[8]; uint16_t version, n; uint32_t room, used, rgb, dim, cheats, games; };
struct pack_cheat { char name[20], code[12]; };
struct pack_game {
    char name[24], by[28], about[2][32];
    uint32_t rom, size, patch, pic;                 /* pic: 0 = none */
    uint8_t area[NSTAGES], kind[NSTAGES], first[NCHEATS + 1], keep, zero;
    uint16_t ram[5], look[5], zero2;
};
const struct games *pack_open(const uint8_t *pack);  /* 0 if there is no game in it */
#endif
