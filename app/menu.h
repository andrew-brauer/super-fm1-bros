/* SPDX-License-Identifier: MPL-2.0 */
/* The home screen: choose a game, a stage and cheats. Draws NES palette indices into a 256x240 picture, using
   the graphics in the player's own ROM (game 0). */
#ifndef MENU_H
#define MENU_H
#include "games.h"
#include "launch.h"
#include "run.h"
#include "saves.h"
#define NBEST 16
struct choice {                                 /* what is kept while the power is off */
    uint32_t magic;
    uint16_t cheats;
    uint8_t  game, whole;
    uint8_t  stage[16];                         /* per game (its keep) */
    uint8_t  code_on[NCODES];
    char     code[NCODES][CODE_LEN + 1];
    uint8_t  who, no_timer;                     /* from here on: new since the second version */
    struct best best[NBEST];                    /* per game (its keep) */
};
#define CHOICE_OLD 56                           /* what the second version kept */
enum { MENU_STAY, MENU_PLAY, MENU_RESUME, MENU_LOAD, MENU_SAVE, MENU_PIANO };
extern struct choice choice;
void menu_init(const struct games *g);          /* checks choice, and sets defaults if it is not valid */
const struct games *menu_games(void);
void menu_open(int can_resume);
/* 60 times a second. pad: NES buttons held, turn: knob detents, save: SAVE was pressed, hidden: the hidden button was */
int  menu_step(uint8_t pad, int turn, int save, int hidden);
int  menu_slot(void);                           /* the save slot chosen, for MENU_LOAD and MENU_SAVE */
void menu_news(const char *s, int good);        /* what came of it */
void menu_draw(uint8_t *fb);
int  menu_sound(void);                          /* next 44.1 kHz sample */
#endif
