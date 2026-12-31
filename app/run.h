/* SPDX-License-Identifier: MPL-2.0 */
/* The speedrun timer. Counts game frames, from the moment play starts until the last axe. */
#ifndef RUN_H
#define RUN_H
#include "games.h"
enum { RUN_READY, RUN_ON, RUN_DONE };
struct run {                                    /* kept in save states too */
    uint32_t frames, stage_start;
    uint8_t  state, stage, helped;              /* helped: cheats, a save state or two players, so no records */
    uint8_t  whole;                             /* started at the first stage */
};
struct best { uint32_t game; uint16_t stage[NSTAGES]; };             /* in frames; 0 = none yet */
struct split { uint8_t stage, record, final; uint32_t frames; };     /* a stage that was just finished */
extern struct run run;
void run_begin(int helped);                     /* a game was started */
int  run_frame(const struct game *g, struct best *b, struct split *s);     /* after every game frame; 1 = *s is news */
void run_text(uint32_t frames, char out[9]);    /* "M:SS.CC", or "MM:SS.CC" */
#endif
