/* SPDX-License-Identifier: MPL-2.0 */
/* Starts every game at every stage, checks the game's own world and level, and saves a picture of each.
   stage_test OUTDIR [cheat mask, hex [game]]   (build with the folder of the generated pack_data.h on the include path) */
#include <stdio.h>
#include <stdlib.h>
#include "../app/launch.h"
#include "../app/nes.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { (void)s; }
int main(int c, char **v)
{
    static uint8_t fb[NES_W * NES_H]; int g, s, i, bad = 0, n = 0; char p[500];
    uint32_t mask = c > 2 ? (uint32_t)strtoul(v[2], 0, 16) : 0;
    for (g = 0; g < all_games.n; g++) {
        const struct game *q = &all_games.game[g];
        if (c > 3 && atoi(v[3]) != g) continue;
        for (s = 0; s < NSTAGES; s++) {
            FILE *f; int w, l;
            if (q->area[s] == NO_STAGE) continue;
            if ((launch_init(&all_games), launch(&(struct setup){.cheats = (uint16_t)mask, .game = (uint8_t)g, .stage = (uint8_t)s}))) { printf("%s: load failed\n", q->name); return 1; }
            if (!s) { for (i = 0; i < 60; i++) nes_frame(0, 0); for (i = 0; i < 4; i++) nes_frame(0, NES_START); }
            for (i = 0; i < 230; i++) nes_frame(fb, 0);
            w = nes_peek(q->ram[0]); l = nes_peek(q->ram[2]); n++;
            if (w != s / 4 || l != s % 4 || nes_peek(q->ram[3]) != 1 || nes_bad_opcode() >= 0) {
                bad++; printf("%s %d-%d: world %d level %d mode %d task %d opcode %d\n", q->name, s / 4 + 1, s % 4 + 1, w + 1, l + 1, nes_peek(q->ram[3]), nes_peek(q->ram[4]), nes_bad_opcode());
            }
            sprintf(p, "%s/g%d_%02d.fb", v[1], g, s); f = fopen(p, "wb"); fwrite(fb, 1, sizeof fb, f); fclose(f);
        }
    }
    printf("%d stages started, %d wrong\n", n, bad); return bad != 0;
}
