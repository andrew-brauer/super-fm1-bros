/* SPDX-License-Identifier: MPL-2.0 */
/* Starting a game: cheats, Game Genie codes, the character and the chosen stage. */
#ifndef LAUNCH_H
#define LAUNCH_H
#include "games.h"
#define CODE_LEN 8
#define NCODES 3
/* Decode a Game Genie code of 6 or 8 letters. Returns 0 if it is not one. *was is -1 without a compare value. */
int  gg_decode(const char *code, uint16_t *addr, uint8_t *val, int *was);
int  cheat_here(const struct game *g, int c);              /* 1 if cheat c exists for this game */
/* What a game is started with. Stage 0 stops at the game's own title screen; any other (world*4+level) goes
   straight in. code: Game Genie codes in use, "" = none. */
struct setup { uint16_t cheats; uint8_t game, stage, who; char code[NCODES][CODE_LEN + 1]; };
void launch_init(const struct games *g);
int  launch_load(const struct setup *s);                   /* only load it, switched on: 0 or a NES_ERR_ code */
int  launch(const struct setup *s);                        /* load it and get to the stage */
void launch_before_frame(uint8_t pad);                     /* every game frame: Start on the title keeps the stage */
#endif
