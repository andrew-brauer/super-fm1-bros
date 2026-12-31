/* SPDX-License-Identifier: MPL-2.0 */
/* Plays a game by a fixed script and keeps the last picture, for the pictures on the game wheel. Built for web pages:
   tools/build_player.sh makes docs/player.wasm, which docs/player.js runs. */
#include "launch.h"
#include "nes.h"
#include "pack.h"
#include "palette.h"
#define EXPORT(n) __attribute__((export_name(#n))) n
static uint8_t block[PACK_ROOM] __attribute__((aligned(4))), fb[NES_W * NES_H], out[NES_W * NES_H * 4];
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { (void)s; }
uint8_t *EXPORT(room)(void) { return block; }
uint8_t *EXPORT(picture)(void) { return out; }
int EXPORT(play)(int game, int stage, int n)        /* n < 0: the title screen after that many frames */
{
    const struct games *g = pack_open(block);
    struct setup s = { .cheats = 1u << 1 | 1u << 8, .game = (uint8_t)game, .stage = (uint8_t)stage };
    int i, title = n < 0;
    if (!g || game >= g->n) return 1;
    launch_init(g);
    if (launch(&s)) return 1;
    if (title) n = -n;
    else if (!s.stage) { for (i = 0; i < 60; i++) nes_frame(0, 0); for (i = 0; i < 4; i++) nes_frame(0, NES_START); }
    for (i = 0; i < n; i++) nes_frame(fb, (uint8_t)(title || i < 200 ? 0 : NES_RIGHT | (i % 60 < 28 ? NES_A : 0)));
    if (nes_bad_opcode() >= 0) return 1;
    for (i = 0; i < NES_W * NES_H; i++) {
        uint32_t p = nes_rgb565be[fb[i]]; p = (p >> 8 | p << 8) & 0xffff;
        out[i * 4] = (uint8_t)((p >> 11) * 255 / 31); out[i * 4 + 1] = (uint8_t)((p >> 5 & 63) * 255 / 63);
        out[i * 4 + 2] = (uint8_t)((p & 31) * 255 / 31); out[i * 4 + 3] = 255;
    }
    return 0;
}
