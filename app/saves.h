/* SPDX-License-Identifier: MPL-2.0 */
/* Save states: three slots, kept in flash. Each holds the game, how it was started, the timer and the machine. */
#ifndef SAVES_H
#define SAVES_H
#include "launch.h"
#include "run.h"
#define NSAVES 3
struct save { struct setup setup; struct run run; uint8_t used, at; };     /* at: world*4+level when saved */
void saves_init(void);                              /* reads them back */
const struct save *saves_info(int slot);            /* ->used = 0: empty */
int  saves_put(int slot, const struct setup *s);    /* the running game: 0 = saved and kept without power, 1 = kept until then */
int  saves_get(int slot, struct setup *s);          /* load it: *s and run are set too. 0 = done */
void saves_hold(void);                              /* keep the running game in memory while something else runs */
int  saves_release(const struct setup *s);          /* ... and go back to it. 0 = done */
#endif
