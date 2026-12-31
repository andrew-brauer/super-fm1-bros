/* SPDX-License-Identifier: MPL-2.0 */
/* The hidden piano: the 27 keys play the original's instrument while its own music code plays the drums. */
#ifndef PIANO_H
#define PIANO_H
#include "games.h"
int  piano_open(const struct games *g);                    /* takes over the NES; 0 = ready */
void piano_close(void);
void piano_step(int turn, int beat, uint32_t keys);        /* 60 times a second: also makes that much background sound */
void piano_draw(uint8_t *fb, int who);
/* From the audio interrupt: adds the notes held to n samples. */
void piano_mix(int32_t *mono, uint32_t n, uint32_t keys);
#endif
