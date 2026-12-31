/* SPDX-License-Identifier: MPL-2.0 */
/* Playable characters: other sprites from the player's own ROM (or other colours) in place of Mario's. Looks only. */
#ifndef LOOKS_H
#define LOOKS_H
#include "games.h"
enum { MARIO, LUIGI, WARIO, WALUIGI, TOAD, PEACH, KOOPA, HAMMER_BRO, LAKITU, GOOMBA, BUZZY, SPINY, BLOOPER, CHEEP, NLOOKS };
struct look { const char *name, *hud; uint8_t colour[2][3]; };   /* hud: 5 letters; colours 1-3, normal and fiery */
extern const struct look looks[NLOOKS];
/* A 16x32 picture of the character, colours 0-3, standing on the bottom row, facing right. step 0 or 1. */
void look_draw(const uint8_t *chr, int who, int large, int step, uint8_t px[32][16]);
void look_apply(const struct game *g, const uint8_t *chr, int who);       /* to the loaded game; chr: game 0's pictures */
#endif
