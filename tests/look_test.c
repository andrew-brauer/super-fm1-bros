/* SPDX-License-Identifier: MPL-2.0 */
/* Every character in every game, small and big, standing, walking, jumping and swimming: writes OUTDIR/looks_GAME.rgb,
   NLOOKS rows of 8 pictures of 64x64 around the player, for looking at. look_test OUTDIR GAME */
#include <stdio.h>
#include <stdlib.h>
#include "../app/launch.h"
#include "../app/looks.h"
#include "../app/nes.h"
#include "../app/palette.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { (void)s; }
static uint8_t fb[NES_W * NES_H], out[NLOOKS * 64][8 * 64];
int main(int c, char **v)
{
    int g = atoi(v[c - 1]), w, k, i, x, y, moved = all_games.game[g].ram[0] != 0x75f; char p[500]; FILE *f;
    uint16_t SIZE = moved ? 0x3d : 0x754, STATUS = moved ? 0x3e : 0x756;
    launch_init(&all_games);
    for (w = 0; w < NLOOKS; w++) for (k = 0; k < 8; k++) {
        static const uint8_t pad[4] = {0, NES_RIGHT, NES_LEFT, NES_A};
        struct setup s = {.game = (uint8_t)g, .who = (uint8_t)w, .stage = (uint8_t)(all_games.game[g].area[1] == NO_STAGE ? 14 : 2), .cheats = 2};
        if (k == 6) s.cheats |= 1u << 5;                                    /* swimming in place of turning, when big */
        launch(&s);
        for (i = 0; i < 330; i++) nes_frame(0, 0);
        if (k > 3) { nes_poke(SIZE, 0); nes_poke(STATUS, k == 7 ? 2 : 1); }
        for (i = 0; i < 40; i++) nes_frame(0, k & 3 ? NES_RIGHT : 0);
        for (i = 0; i < 14 + w % 3 * 4; i++) nes_frame(fb, k == 6 ? NES_A : pad[k & 3]);
        for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {
            int xx = nes_peek(0x3ad) + x - 24, yy = nes_peek(0xce) + y - 16;
            out[w * 64 + y][k * 64 + x] = xx < 0 || yy < 0 || xx >= NES_W || yy >= NES_H ? 15 : fb[yy * NES_W + xx];
        }
        if (nes_bad_opcode() >= 0) printf("game %d %s: bad opcode %02x\n", g, looks[w].name, (unsigned)nes_bad_opcode());
    }
    sprintf(p, "%s/looks_%d.rgb", v[1], g); f = fopen(p, "wb");
    for (y = 0; y < NLOOKS * 64; y++) for (x = 0; x < 8 * 64; x++) {
        uint32_t q = nes_rgb565be[out[y][x]]; q = (q >> 8 | q << 8) & 0xffff;
        fputc((int)(q >> 11) << 3, f); fputc((int)(q >> 5 & 63) << 2, f); fputc((int)(q & 31) << 3, f);
    }
    return fclose(f);
}
