/* SPDX-License-Identifier: MPL-2.0 */
/* Drawing into a 256x240 picture of colour numbers: the NES's 64, and the preview pictures' 128.
   Uses the graphics and block tables in the player's own ROM (game 0). */
#ifndef DRAW_H
#define DRAW_H
#include "games.h"
#include "looks.h"
#include "nes.h"
enum { SKY = 0x22, BLACK = 0x0f, WHITE = 0x30, GREY = 0x10, DARK = 0x00, PINK = 0x36, BROWN = 0x17, GOLD = 0x27, GREEN = 0x2a };
extern const uint8_t P_GREEN[4], P_BRICK[4], P_CLOUD[4];
extern uint8_t *draw_fb;                                     /* set before drawing */
extern const uint8_t *draw_prg, *draw_chr;
extern uint32_t draw_clock;                                  /* counts pictures: blinking and walking go by it */
void draw_init(const struct games *g, uint16_t colours[256]);        /* fills in what each number looks like on the LCD */
void box(int x, int y, int w, int h, uint8_t c);
void tile(int t, int x, int y, const uint8_t *pal, int flip, int solid);     /* colour 0 is see-through unless solid */
void block(int id, int x, int y, const uint8_t *pal, int solid);     /* 16x16, by the game's own number for it */
void sprite(const uint8_t *t, int x, int y, const uint8_t *pal, int flip, int mirror);
int  big(const char *s, int x, int y, uint8_t c, int sx, int sy);
int  text(const char *s, int x, int y, uint8_t c);
int  length(const char *s);
void centre(const char *s, int y, uint8_t c);
void shadowed(const char *s, int x, int y, uint8_t c);
void number(int n, int x, int y, uint8_t c);
void stage_name(int s, int x, int y, uint8_t c);
void zoomed(const char *s, int cx, int cy, int size, uint8_t c);     /* size 256 = 8 pixels a letter; with a shadow */
uint8_t shine(void);
void coin(int x, int y);
void cursor(int x, int y);
void cloud(int x, int y, int n);
void ground(void);
void sky(void);                                              /* the whole picture */
void picture(int game, int cx, int cy, int w, int h, int dim);
void figure(int who, int large, int step, int cx, int foot, int size);      /* a character; size 256 = 16x32 */
struct wheel { int at; };                                    /* entry in the middle, times 256 */
void wheel_turn(struct wheel *w, int target, int n);         /* once a picture: glide towards entry target of n */
int  wheel_away(const struct wheel *w, int i, int n);        /* how far entry i is from the middle, times 256 */
#endif
