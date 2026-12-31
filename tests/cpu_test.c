/* SPDX-License-Identifier: MPL-2.0 */
/* CPU checks that do not need a game: arithmetic flags, addressing, cycle-visible quirks. */
#include <stdio.h>
#include <string.h>
#include "../app/nes.h"
void nes_line_hook(void) {} void nes_audio_sample(int16_t s) { (void)s; }
static uint8_t rom[16 + 0x8000 + 0x2000]; static int fails, checks;
static void run(const uint8_t *code, int n) {
    memset(rom, 0xea, sizeof rom); memcpy(rom, "NES\x1a\2\1\1\0\0\0\0\0\0\0\0\0", 16);
    memcpy(rom + 16, code, n);
    { uint8_t *e = rom + 16 + n; int a = 0x8000 + n; e[0] = 0x4c; e[1] = a; e[2] = a >> 8; }
    rom[16 + 0x7ffc] = 0; rom[16 + 0x7ffd] = 0x80;
    if (nes_load(rom, sizeof rom)) { puts("load"); fails++; } nes_reset(); nes_frame(0, 0);
}
#define EQ(got, want, ...) do { checks++; if ((got) != (want)) { if (fails++ < 10) { printf(__VA_ARGS__); printf(": got %02x want %02x\n", got, want); } } } while (0)
int main(void) {
    int a, b, c;
    for (a = 0; a < 256; a += 5) for (b = 0; b < 256; b += 3) for (c = 0; c < 2; c++) {
        uint8_t add[] = { c ? 0x38 : 0x18, 0xa9, a, 0x69, b, 0x08, 0x85, 0x10, 0x68, 0x85, 0x11 };
        uint8_t sub[] = { c ? 0x38 : 0x18, 0xa9, a, 0xe9, b, 0x08, 0x85, 0x10, 0x68, 0x85, 0x11 };
        int s = a + b + c, sv = (int8_t)a + (int8_t)b + c, d = a - b - !c, dv = (int8_t)a - (int8_t)b - !c;
        run(add, sizeof add);
        EQ(nes_peek(0x10), s & 255, "adc %d %d %d", a, b, c);
        EQ(nes_peek(0x11), 0x34 | (s & 128) | (sv > 127 || sv < -128 ? 64 : 0) | (s & 255 ? 0 : 2) | (s > 255), "adc flags %d %d %d", a, b, c);
        run(sub, sizeof sub);
        EQ(nes_peek(0x10), d & 255, "sbc %d %d %d", a, b, c);
        EQ(nes_peek(0x11), 0x34 | (d & 128) | (dv > 127 || dv < -128 ? 64 : 0) | (d & 255 ? 0 : 2) | (d >= 0), "sbc flags %d %d %d", a, b, c);
    }
    { uint8_t p[] = { 0xa9,0x34, 0x85,0xff, 0xa9,0x02, 0x85,0x00, 0xa9,0x5a, 0x8d,0x36,0x02, 0xa0,0x02, 0xb1,0xff, 0x85,0x20 };
      run(p, sizeof p); EQ(nes_peek(0x20), 0x5a, "(zp),y pointer wraps in zero page"); }
    { uint8_t p[] = { 0xa9,0x40, 0x8d,0xff,0x02, 0xa9,0x80, 0x8d,0x00,0x02, 0x6c,0xff,0x02 };
      run(p, sizeof p); EQ(nes_bad_opcode(), -1, "jmp (xxff)"); }
    { uint8_t p[] = { 0xa2,0x05, 0xa9,0x00, 0x18, 0x69,0x03, 0xca, 0xd0,0xfa, 0x85,0x20 };
      run(p, sizeof p); EQ(nes_peek(0x20), 15, "loop with bne"); }
    { uint8_t p[] = { 0x20,0x08,0x80, 0x85,0x20, 0x4c,0x0b,0x80, 0xa9,0x77, 0x60, 0xe6,0x21 };
      run(p, sizeof p); EQ(nes_peek(0x20), 0x77, "jsr/rts"); EQ(nes_peek(0x21), 1, "after rts"); }
    { uint8_t p[] = { 0x38, 0xa9,0x81, 0x2a, 0x85,0x20, 0x6a, 0x85,0x21, 0xa9,0xf0, 0x85,0x22, 0xa9,0x0f, 0x24,0x22, 0x08, 0x68, 0x85,0x23 };
      run(p, sizeof p); EQ(nes_peek(0x20), 0x03, "rol"); EQ(nes_peek(0x21), 0x81, "ror"); EQ(nes_peek(0x23) & 0xc2, 0xc2, "bit flags"); }
    printf("%d checks, %d failures\n", checks, fails); return fails != 0;
}
