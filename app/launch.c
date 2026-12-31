/* SPDX-License-Identifier: MPL-2.0 */
#include "launch.h"
#include "looks.h"
#include "nes.h"

static const struct games *all;
static const struct game *cur;
static int cur_stage;
enum { R_WORLD, R_AREA, R_LEVEL, R_MODE, R_TASK };

static int letter(char c)
{
    static const char set[] = "APZLGITYEOXUKSVN";
    int i;
    for (i = 0; i < 16; i++) if (set[i] == c) return i;
    return -1;
}

int gg_decode(const char *s, uint16_t *addr, uint8_t *val, int *was)
{
    int n[8], i;
    for (i = 0; i < 8 && s[i]; i++) if ((n[i] = letter(s[i])) < 0) return 0;
    if (i != 6 && i != 8) return 0;
    *addr = (uint16_t)(0x8000 | (n[3] & 7) << 12 | (n[5] & 7) << 8 | (n[4] & 8) << 8 | (n[2] & 7) << 4
                       | (n[1] & 8) << 4 | (n[4] & 7) | (n[3] & 8));
    *val = (uint8_t)((n[1] & 7) << 4 | (n[0] & 8) << 4 | (n[0] & 7) | (n[i - 1] & 8));
    *was = i == 8 ? ((n[7] & 7) << 4 | (n[6] & 8) << 4 | (n[6] & 7) | (n[5] & 8)) : -1;
    return 1;
}

int cheat_here(const struct game *g, int c) { return g->first[c + 1] > g->first[c]; }

static int at_title(void) { return nes_peek(cur->ram[R_MODE]) == 0 && nes_peek(cur->ram[R_TASK]) == 3; }

static void set_stage(void)
{
    uint8_t world = (uint8_t)(cur_stage >> 2), level = (uint8_t)(cur_stage & 3), area = cur->area[cur_stage];
    nes_poke(cur->ram[R_WORLD], world);
    nes_poke(cur->ram[R_AREA], area);
    nes_poke(cur->ram[R_LEVEL], level);
    if (cur->ram[R_WORLD] == 0x75f) {              /* the second player's copy */
        nes_poke(0x766, world); nes_poke(0x767, area); nes_poke(0x763, level);
    }
}

void launch_before_frame(uint8_t pad)
{
    if (cur && cur_stage && (pad & NES_START) && at_title()) set_stage();
}

void launch_init(const struct games *g) { all = g; cur = 0; }

int launch_load(const struct setup *s)
{
    const struct game *g = &all->game[s->game];
    int c, i, r = nes_load(g->rom, g->size);
    cur = 0;
    if (r) return r;
    look_apply(g, all->game[0].rom + 0x8010, s->who);
    for (c = 0; c < NCHEATS; c++)
        if (s->cheats >> c & 1)
            for (i = g->first[c]; i < g->first[c + 1]; i++) nes_patch(g->patch[i].addr, g->patch[i].was, g->patch[i].val);
    for (i = 0; i < NCODES; i++) {
        uint16_t a; uint8_t v; int was;
        if (gg_decode(s->code[i], &a, &v, &was)) nes_patch(a, was, v);
    }
    nes_reset();
    cur = g;
    cur_stage = s->stage < NSTAGES && g->area[s->stage] != NO_STAGE ? s->stage : 0;
    return 0;
}

int launch(const struct setup *s)
{
    int i, r = launch_load(s);
    if (r || !cur_stage) return r;
    for (i = 0; i < 300 && !at_title(); i++) nes_frame(0, 0);
    for (i = 0; i < 4; i++) nes_frame(0, 0);
    for (i = 0; i < 8 && at_title(); i++) { launch_before_frame(NES_START); nes_frame(0, NES_START); }
    return 0;
}
