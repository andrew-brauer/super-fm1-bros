/* SPDX-License-Identifier: MPL-2.0 */
#include "chime.h"

#define KEYS 27
static uint32_t phase[KEYS];
static int32_t level[KEYS];                         /* 0..65535 */
static uint32_t was;

void chime(int32_t *lr, uint32_t n, uint32_t keys, int volume)
{
    static const uint32_t STEP[12] = {              /* F3 .. E4 at 44117.6 samples a second */
        16999135, 18009956, 19080884, 20215493, 21417568, 22691123, 24040408, 25469925, 26984445, 28589024, 30289016, 32090094
    };
    uint32_t i, k, hit = keys & ~was;
    was = keys;
    for (i = 0; i < 2 * n; i++) lr[i] = 0;
    for (k = 0; k < KEYS; k++) {
        uint32_t step = STEP[k % 12] << k / 12, p = phase[k];
        int32_t l = level[k];
        int on = keys >> k & 1;
        if (!on && !l) continue;
        if (hit >> k & 1) l = l > 60000 ? l : 60000;
        for (i = 0; i < n; i++) {
            int32_t t = (int32_t)(p >> 16) - 32768, v;
            v = (t < 0 ? -t : t) - 16384;           /* a triangle ... */
            v += (p >> 30) ? -2048 : 6144;          /* ... and a thin pulse */
            lr[2 * i] += (v >> 2) * (l >> 6) >> 10;
            p += step;
            l -= on ? l >> 15 : (l >> 10) + 1;      /* a slow fade while held, a quick one after */
            if (l < 0) l = 0;
        }
        phase[k] = p; level[k] = l;
    }
    for (i = 0; i < n; i++) {
        int32_t v = lr[2 * i];
        if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
        lr[2 * i] = lr[2 * i + 1] = (v * volume) >> 2;
    }
}
