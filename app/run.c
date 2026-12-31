/* SPDX-License-Identifier: MPL-2.0 */
#include "run.h"
#include "nes.h"
struct run run;
enum { R_WORLD, R_AREA, R_LEVEL, R_MODE };
#define PLAYERS 0x77a                           /* the same in every game built in; 1 = two players */

void run_begin(int helped)
{
    run.frames = run.stage_start = 0; run.state = RUN_READY; run.stage = 0; run.whole = 0; run.helped = (uint8_t)helped;
}

int run_frame(const struct game *g, struct best *b, struct split *s)
{
    uint32_t mode = nes_peek(g->ram[R_MODE]), at = nes_peek(g->ram[R_WORLD]) * 4u + nes_peek(g->ram[R_LEVEL]), last = NSTAGES - 1;
    uint32_t took;
    if (!g->ram[R_MODE]) return 0;              /* a game we cannot follow: no timer */
    if (!mode) {                                /* the title screen: ready for another go */
        if (run.state != RUN_READY) run_begin(run.helped & 1);
        return 0;
    }
    if (run.state == RUN_DONE) return 0;
    if (run.state == RUN_READY) {
        run.state = RUN_ON; run.stage = (uint8_t)at; run.whole = at == 0;
        if (nes_peek(PLAYERS)) run.helped |= 2;
    }
    run.frames++;
    while (last && g->area[last] == NO_STAGE) last--;
    s->final = mode == 2 && at / 4 >= last / 4;           /* mode 2: the bridge is falling */
    if (at == run.stage && !s->final) return 0;
    if (mode == 3 || (at < run.stage && !s->final)) { run.stage = (uint8_t)at; run.stage_start = run.frames; return 0; }
    took = run.frames - run.stage_start;
    s->stage = run.stage; s->frames = took; s->record = 0;
    if (!run.helped && run.stage < NSTAGES && took < 65536u && (!b->stage[run.stage] || took < b->stage[run.stage])) {
        b->stage[run.stage] = (uint16_t)took; s->record = 1;
    }
    run.stage = (uint8_t)at; run.stage_start = run.frames;
    if (s->final) {
        run.state = RUN_DONE; s->frames = run.frames; s->record = 0;
        if (!run.helped && run.whole && (!b->game || run.frames < b->game)) { b->game = run.frames; s->record = 1; }
    }
    return 1;
}

void run_text(uint32_t f, char *o)
{
    uint32_t c = f / 122 * 203 + f % 122 * 203 / 122, m = c / 6000;       /* 60.0988 frames a second */
    if (m > 99) { m = 99; c = 5999; }
    c %= 6000;
    if (m > 9) *o++ = (char)('0' + m / 10);
    *o++ = (char)('0' + m % 10); *o++ = ':';
    *o++ = (char)('0' + c / 1000); *o++ = (char)('0' + c / 100 % 10); *o++ = '.';
    *o++ = (char)('0' + c / 10 % 10); *o++ = (char)('0' + c % 10); *o = 0;
}
