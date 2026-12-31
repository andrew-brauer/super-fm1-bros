/* SPDX-License-Identifier: MPL-2.0 */
/* The speedrun timer: plays 1-1 of each game to its end, then checks splits, records, the finish and the clock's format. */
#include <stdio.h>
#include <string.h>
#include "../app/launch.h"
#include "../app/run.h"
#include "../app/nes.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { (void)s; }
static int bad;
#define CHECK(x) do { if (!(x)) { printf("line %d, game %d: %s\n", __LINE__, g, #x); bad++; } } while (0)
int main(void)
{
    int g, i, n; char t[9];
    launch_init(&all_games);
    for (g = 0; g < all_games.n; g++) {
        const struct game *q = &all_games.game[g]; struct best b; struct split s; int got = 0, frames = 0;
        struct setup on = {.game = (uint8_t)g, .cheats = 1u << 1 | 1u << 8 | 1u << 6};
        memset(&b, 0, sizeof b); launch(&on); run_begin(0);
        for (i = 0; i < 90; i++) { nes_frame(0, 0); CHECK(!run_frame(q, &b, &s)); }
        CHECK(run.state == RUN_READY && run.frames == 0);
        for (i = 0; i < 9000 && !got; i++) {
            nes_frame(0, (uint8_t)(i < 4 ? NES_START : i < 200 ? 0 : NES_RIGHT | NES_B | (i % 48 < 30 ? NES_A : 0)));
            got = run_frame(q, &b, &s); frames += run.state == RUN_ON;
        }
        if (!got) { printf("%s: 1-1 not finished by the script (world %d level %d)\n", q->name, nes_peek(q->ram[0]) + 1, nes_peek(q->ram[2]) + 1); }
        else {
            CHECK(s.stage == 0 && s.record && !s.final && b.stage[0] == s.frames && (int)s.frames == frames && run.stage == 1);
            run_text(s.frames, t); printf("%s: 1-1 in %s\n", q->name, t);
        }
        for (n = NSTAGES - 1; n && q->area[n] == NO_STAGE; n--) {}
        nes_poke(q->ram[0], (uint8_t)(n / 4)); nes_poke(q->ram[2], (uint8_t)(n % 4)); run_frame(q, &b, &s);
        nes_poke(q->ram[3], 2); CHECK(run_frame(q, &b, &s) && s.final && s.record && b.game == run.frames && run.state == RUN_DONE);
        CHECK(!run_frame(q, &b, &s));                                       /* it stops there */
        nes_poke(q->ram[3], 0); run_frame(q, &b, &s); CHECK(run.state == RUN_READY && !run.frames);
        run_begin(1); nes_poke(q->ram[3], 1); nes_poke(q->ram[0], 0); nes_poke(q->ram[2], 0); b.stage[0] = 0;
        run_frame(q, &b, &s); nes_poke(q->ram[2], 1); CHECK(run_frame(q, &b, &s) && !s.record && !b.stage[0]);       /* with cheats: no record */
    }
    g = -1;
    run_text(3606, t); CHECK(!strcmp(t, "1:00.00"));
    for (i = 0; i < 300000; i += 7) {
        int m, sec, cs; double want = i / 60.0988 * 100, is; run_text((uint32_t)i, t); sscanf(t, "%d:%d.%d", &m, &sec, &cs);
        is = m * 6000 + sec * 100 + cs; CHECK(is > want - 3.5 && is < want + 3.5);
    }
    printf("%d wrong\n", bad); return bad != 0;
}
