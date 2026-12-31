/* SPDX-License-Identifier: MPL-2.0 */
/* Checks in every game that each cheat does what its name says, against the same script without it.
   cheat_test OUTDIR [game [stage]]   (saves pictures for the cheats that only change how things look) */
#include <stdio.h>
#include <stdlib.h>
#include "../app/launch.h"
#include "../app/nes.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
void nes_line_hook(void) {}
void nes_audio_sample(int16_t s) { (void)s; }
static uint8_t fb[NES_W * NES_H];
static const struct game *g; static int moved, stage, LIVES, SIZE, STATUS, SWIM;
enum { LIFE, INV, JUMP, MOON, KEEP, SWIMC, TIME, WALL, PIT, FREEZE, CLOUD };
static int alive(void) { return nes_peek(g->ram[3]) == 1 && nes_peek(g->ram[4]) == 3; }
static void run(int n, int pad) { while (n--) nes_frame(fb, (uint8_t)pad); }
static void begin(uint32_t mask)
{
    int i; launch_init(&all_games); launch(&(struct setup){.cheats = (uint16_t)mask, .game = (uint8_t)(g - all_games.game), .stage = (uint8_t)stage});
    if (!stage) { run(60, 0); run(4, NES_START); }
    for (i = 0; i < 400 && !alive(); i++) nes_frame(0, 0);
    run(60, 0);
}
static int xpos(void) { return nes_peek(0x6d) * 256 + nes_peek(0x86); }
static int measure(int k, uint32_t mask, int *bad)
{
    int i, r = 0, y, e;
    begin(mask); y = nes_peek(0xce);
    switch (k) {
    case LIFE: r = nes_peek((uint16_t)LIVES); for (i = 0; i < 900 && alive(); i++) run(1, NES_RIGHT); run(200, 0); r = (r - nes_peek((uint16_t)LIVES)) & 255; break;
    case INV: for (i = 0; i < 500 && alive(); i++) run(1, NES_RIGHT); r = i; break;
    case JUMP: r = 255; for (i = 0; i < 80; i++) { run(1, NES_A); if (nes_peek(0xce) < r) r = nes_peek(0xce); } r = y - r; break;
    case MOON: for (i = 0; i < 200; i++) { run(1, i < 40 ? NES_A : 0); r += nes_peek(0xce) < y; } break;
    case KEEP: nes_poke((uint16_t)STATUS, 2); nes_poke((uint16_t)SIZE, 0); for (i = 0; i < 400; i++) run(1, NES_RIGHT); r = nes_peek((uint16_t)STATUS); break;
    case SWIMC: r = nes_peek((uint16_t)SWIM); break;
    case TIME: nes_poke(0x7f8, 0); nes_poke(0x7f9, 0); nes_poke(0x7fa, 1); for (i = 0; i < 600 && alive(); i++) run(1, 0); r = i; break;
    case WALL: for (i = 0; i < 700 && alive(); i++) { run(1, NES_RIGHT); if (xpos() > r) r = xpos(); } break;
    case PIT: for (i = 0; i < 1100 && alive(); i++) run(1, NES_RIGHT | NES_B | (i % 50 < 30 ? NES_A : 0)); r = i; break;
    case FREEZE: for (i = 0; i < 400 && !nes_peek(0x0f); i++) run(1, NES_RIGHT); e = nes_peek(0x87); run(60, 0); r = e - nes_peek(0x87); break;
    default: run(20, 0);
    }
    if (nes_bad_opcode() >= 0) *bad = nes_bad_opcode();
    return r;
}
int main(int c, char **v)
{
    int i, k, fails = 0; char p[500];
    for (i = 0; i < all_games.n; i++) {
        g = &all_games.game[i]; moved = g->ram[0] != 0x75f;
        LIVES = moved ? 0x34 : 0x75a; SIZE = moved ? 0x3d : 0x754; STATUS = moved ? 0x3e : 0x756; SWIM = moved ? 0x2c : 0x704;
        stage = g->area[1] == NO_STAGE ? 14 : 0;        /* Goes Underground starts in a room with nothing in it */
        if (c > 2 && atoi(v[2]) != i) continue;
        if (c > 3) stage = atoi(v[3]);
        printf("%s\n", g->name);
        for (k = 0; k < NCHEATS; k++) {
            int bad = -1, a, b, ok; uint32_t m = 1u << k, with = k == WALL ? 1u << INV : 0;
            static const char *const what[] = {"lives lost", "frames alive", "jump height", "frames in air", "power after hit", "swimming", "frames alive", "furthest x", "frames alive", "enemy moved", "look"};
            if (!cheat_here(g, k)) { printf("   %-16s not in this game\n", all_games.cheat[k].name); continue; }
            a = measure(k, with, &bad); bad = -1; b = measure(k, with | m, &bad);
            ok = k == LIFE ? a == 1 && b == 0 : k == FREEZE ? a > 5 && b == 0 : k >= CLOUD ? 1 : b > a;
            if (k >= CLOUD) { FILE *f; sprintf(p, "%s/%s_%d.fb", v[1], "cloud", i); f = fopen(p, "wb"); fwrite(fb, 1, sizeof fb, f); fclose(f); }
            if (bad >= 0) ok = 0;
            fails += !ok;
            printf("%s %-16s %s: %d -> %d%s\n", ok ? "ok" : "??", all_games.cheat[k].name, what[k], a, b, bad >= 0 ? "  BAD OPCODE" : "");
        }
    }
    printf("%d to look at\n", fails); return 0;
}
