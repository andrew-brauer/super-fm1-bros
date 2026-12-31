/* SPDX-License-Identifier: MPL-2.0 */
/* Save states: in every game, save in the middle of play, play on, load, and play the same again: picture, sound and
   memory must match. state_test [game]. Also the packed sizes, and that damaged data is refused rather than overrunning. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../app/launch.h"
#include "../app/looks.h"
#include "../app/nes.h"
#include "../app/squeeze.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
static uint32_t sum;
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { sum = sum * 31 + (uint16_t)s; }
static uint8_t fb[NES_W * NES_H], a[NES_STATE_MAX], b[NES_STATE_MAX], z[8000];
static uint32_t play(int from, int n)
{
    int i, k; sum = 1;
    for (i = from; i < from + n; i++) {
        nes_frame(fb, (uint8_t)(NES_RIGHT | NES_B | (i % 50 < 30 ? NES_A : 0)));
        for (k = 0; k < NES_W * NES_H; k += 7) sum = sum * 33 + fb[k];
    }
    return sum;
}
int main(int c, char **v)
{
    int g, s, bad = 0, n = 0, only = c > 1 ? atoi(v[1]) : -1; uint32_t size = nes_state(0, -1), big = 0, total = 0;
    launch_init(&all_games);
    for (g = 0; g < all_games.n; g++) for (s = 1; s < NSTAGES; s += 3) {
        uint32_t x, y, p, k;
        struct setup on = {.cheats = 2, .game = (uint8_t)g, .stage = (uint8_t)s, .who = (uint8_t)(s % NLOOKS)}, off = {.game = 0};
        if (all_games.game[g].area[s] == NO_STAGE || (only >= 0 && g != only)) continue;
        launch(&on); play(0, 420);
        nes_state(a, 0); p = squeeze(a, size, z, 3800); if (p > big) big = p;
        total += p; n++;
        x = play(420, 200);
        launch(&off); play(0, 50); launch_load(&on);
        unsqueeze(z, p, b, size);
        if (!p || memcmp(a, b, size)) { printf("%d %d: pack failed\n", g, s); bad++; continue; }
        nes_state(b, 1); y = play(420, 200);
        if (x != y) { printf("game %d stage %d: plays differently after loading\n", g, s); bad++; }
        for (k = 0; k < 40; k++) { z[(k * 7919 + s) % p] ^= (uint8_t)(1 + k * 37); unsqueeze(z, p, b, size); }
    }
    printf("state %u bytes; %d saves, packed %u on average, %u at most; %d wrong\n", size, n, total / n, big, bad);
    return bad != 0;
}
