/* SPDX-License-Identifier: MPL-2.0 */
/* Every bit is predicted from several contexts (the bytes before it, and those one row up in the game's maps); the
 * predictions are mixed, and the bit is coded with 32-bit arithmetic. Packing and unpacking run the same model. */
#include "squeeze.h"
#include "nes.h"
#define NCTX 6
#define SLOTS 2048u
static NES_BIG uint16_t guess[NCTX][SLOTS];      /* 12 bits of probability, 4 of count */
static NES_BIG int16_t  stretch_tab[1024];
static NES_BIG uint16_t seen[1024];              /* where these three bytes last were, + 1 */

static int squash(int d)
{
    static const int16_t t[33] = { 1,2,3,6,10,16,27,45,73,120,194,310,488,747,1101,1546,2047,2549,2994,3348,3607,3785,3901,
                                   3975,4022,4050,4068,4079,4085,4089,4092,4093,4094 };
    int w = d & 127;
    if (d > 2047) return 4095;
    if (d < -2047) return 1;
    d = (d >> 7) + 16;
    return (t[d] * (128 - w) + t[d + 1] * w + 64) >> 7;
}

/* One routine does both, so they cannot disagree: with out it packs in, without it unpacks into in. */
static uint32_t code(uint8_t *in, uint32_t n, uint8_t *out, const uint8_t *from, uint32_t max)
{
    uint32_t lo = 0, hi = 0xffffffffu, x = 0, o = 0, i, k, match = 0, run = 0;
    int32_t weight[2][NCTX + 1];
    int d, pi = 0;
    for (d = -2047; d <= 2047; d++) { int v = squash(d) >> 2; while (pi <= v) stretch_tab[pi++] = (int16_t)d; }
    while (pi < 1024) stretch_tab[pi++] = 2047;
    for (k = 0; k < NCTX; k++) for (i = 0; i < SLOTS; i++) guess[k][i] = 2048 << 4;
    for (i = 0; i < 1024; i++) seen[i] = 0;
    for (i = 0; i <= NCTX; i++) weight[0][i] = weight[1][i] = 20000;
    if (!out) for (k = 0; k < 4; k++) x = x << 8 | (o < max ? from[o] : 0), o++;
    for (i = 0; i < n; i++) {
        uint32_t c1 = i > 0 ? in[i-1] : 0, c2 = i > 1 ? in[i-2] : 0, up = i > 31 ? in[i-32] : 0, half = i > 15 ? in[i-16] : 0;
        uint32_t base[NCTX], part = 1;
        int bit;
        base[0] = 0; base[1] = c1 * 0x9e35u + 1; base[2] = (c1 | c2 << 8) * 0x9e3779b1u >> 7;
        base[3] = up * 0x6f4fu + 3; base[4] = (half | c1 << 8) * 0x85ebca77u >> 9; base[5] = (up | c1 << 8) * 0xc2b2ae3du >> 8;
        if (match && i > 2) {
            if (in[match - 1] == c1) { run++; match++; } else match = run = 0;
        }
        if (i > 2) {
            uint32_t h = (c1 * 33u ^ c2 * 1031u ^ in[i-3] * 271u) & 1023;
            if (!match && seen[h]) { match = seen[h]; run = 1; }
            seen[h] = (uint16_t)(i + 1);
        }
        for (k = 0; k < 8; k++) {
            uint16_t *g[NCTX];
            int in_[NCTX + 1], p, err, j;
            int32_t sum = 0, *w = weight[match != 0];
            uint32_t mid;
            for (j = 0; j < NCTX; j++) {
                g[j] = &guess[j][(base[j] + part * 0x2f1du) & (SLOTS - 1)];
                in_[j] = stretch_tab[*g[j] >> 6];
            }
            in_[NCTX] = 0;
            if (match) {
                uint32_t e = in[match - 1] | 256u;
                if (e >> (8 - k) == part) { int s = (int)(run > 30 ? 30 : run) * 40 + 100; in_[NCTX] = e >> (7 - k) & 1 ? s : -s; }
            }
            for (j = 0; j <= NCTX; j++) sum += (in_[j] * (w[j] >> 2)) >> 6;
            p = squash(sum >> 8);
            mid = lo + (hi - lo >> 12) * (uint32_t)p;
            bit = out ? in[i] >> (7 - k) & 1 : x <= mid;
            if (bit) hi = mid; else lo = mid + 1;
            err = ((bit << 12) - p) * 10;
            for (j = 0; j <= NCTX; j++) w[j] += (in_[j] * err + 0x2000) >> 14;
            for (j = 0; j < NCTX; j++) {
                int v = *g[j] >> 4, c = *g[j] & 15, t = (bit ? 4095 : 0) - v;
                v += t * 2 / (2 * c + 3);
                *g[j] = (uint16_t)(v << 4 | (c < 14 ? c + 1 : c));
            }
            part = part << 1 | (uint32_t)bit;
            while (!((lo ^ hi) & 0xff000000u)) {
                if (out) { if (o >= max) return 0; out[o++] = (uint8_t)(hi >> 24); }
                else { x = x << 8 | (o < max ? from[o] : 0); o++; }
                lo <<= 8; hi = hi << 8 | 255;
            }
        }
        if (!out) in[i] = (uint8_t)part;
    }
    if (out) for (k = 0; k < 4; k++) { if (o >= max) return 0; out[o++] = (uint8_t)(lo >> 24); lo <<= 8; if (!k) lo |= 0xffffffu; }
    return o;
}

uint32_t squeeze(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t max) { return code((uint8_t *)in, n, out, 0, max); }
void unsqueeze(const uint8_t *in, uint32_t size, uint8_t *out, uint32_t n) { code(out, n, 0, in, size); }
