/* SPDX-License-Identifier: MPL-2.0 */
#include "looks.h"
#include "nes.h"

const struct look looks[NLOOKS] = {
    { "MARIO",       "MARIO", { {0x16, 0x27, 0x18}, {0x37, 0x27, 0x16} } },
    { "LUIGI",       "LUIGI", { {0x30, 0x27, 0x19}, {0x37, 0x27, 0x1a} } },
    { "WARIO",       "WARIO", { {0x28, 0x27, 0x04}, {0x37, 0x27, 0x14} } },
    { "WALUIGI",     "WALUI", { {0x14, 0x36, 0x0c}, {0x37, 0x27, 0x03} } },
    { "TOAD",        "TOAD ", { {0x16, 0x30, 0x27}, {0x12, 0x30, 0x27} } },
    { "PEACH",       "PEACH", { {0x27, 0x25, 0x36}, {0x16, 0x30, 0x36} } },
    { "KOOPA",       "KOOPA", { {0x1a, 0x30, 0x27}, {0x16, 0x30, 0x27} } },
    { "HAMMER BRO",  "H BRO", { {0x1a, 0x30, 0x27}, {0x16, 0x30, 0x27} } },
    { "LAKITU",      "LAKIT", { {0x1a, 0x30, 0x27}, {0x16, 0x30, 0x27} } },
    { "GOOMBA",      "GOOMB", { {0x0f, 0x36, 0x17}, {0x0f, 0x37, 0x16} } },
    { "BUZZY",       "BUZZY", { {0x0c, 0x30, 0x1c}, {0x16, 0x30, 0x27} } },
    { "SPINY",       "SPINY", { {0x16, 0x30, 0x27}, {0x12, 0x30, 0x27} } },
    { "BLOOPER",     "BLOOP", { {0x12, 0x30, 0x27}, {0x16, 0x37, 0x27} } },
    { "CHEEP CHEEP", "CHEEP", { {0x16, 0x30, 0x27}, {0x12, 0x30, 0x27} } },
};

/* Two steps of up to 3 rows of 2 tiles, as the game puts its characters together. */
#define F 0x100u                                 /* this tile mirrored */
#define NONE 0xfcu
static const struct { uint8_t rows, turn, one; uint16_t t[2][6]; uint32_t keep; } body[NLOOKS - TOAD] = {
    /* keep: which of the 24 rows the small one has (bit 23 = top) */
    { 3, 0, 1, { {0xcd, 0xcd|F, 0xce, 0xce|F, 0xcf, 0xcf|F} }, 0xffe00f },
    { 3, 0, 1, { {0x7a, 0x7b, 0xda, 0xdb, 0xd8, 0xd8|F} }, 0xffe00f },
    { 3, 0, 0, { {NONE, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9}, {NONE, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4} }, 0xfe0ff8 },
    { 3, 0, 0, { {0x7c, 0x7d, 0xd1, 0x8c, 0xd3, 0xd2}, {0x7c, 0x7d, 0x89, 0x88, 0x8b, 0x8a} }, 0xffc03f },
    { 3, 0, 1, { {0xb9, 0xb8, 0xbb, 0xba, 0xbc, 0xbc|F} }, 0xffe00f },
    { 2, 0, 0, { {0x70, 0x71, 0x72, 0x73}, {0x71|F, 0x70|F, 0x73|F, 0x72|F} }, 0 },
    { 2, 0, 0, { {0xaa, 0xab, 0xac, 0xad}, {0xae, 0xaf, 0xb0, 0xb1} }, 0 },
    { 2, 0, 0, { {0x96, 0x97, 0x98, 0x99}, {0x9a, 0x9b, 0x9c, 0x9d} }, 0 },
    { 2, 0, 1, { {0xdc, 0xdc|F, 0xdf, 0xdf|F} }, 0 },
    { 2, 0, 0, { {0xb2, 0xb3, 0xb4, 0xb5}, {0xb6, 0xb3, 0xb7, 0xb5} }, 0 },
};

static uint8_t dot(const uint8_t *chr, int who, int step, int x, int y)
{
    uint32_t t = body[who - TOAD].t[step][(y >> 3) * 2 + (x >> 3)];
    const uint8_t *s = chr + (t & 0xff) * 16 + (y & 7);
    int bit = t & F ? x & 7 : 7 - (x & 7);
    return (uint8_t)((s[0] >> bit & 1) | (s[8] >> bit & 1) << 1);
}

void look_draw(const uint8_t *chr, int who, int large, int step, uint8_t px[32][16])
{
    int x, y, up = 0, rows, to;
    for (y = 0; y < 32; y++) for (x = 0; x < 16; x++) px[y][x] = 0;
    if (who < TOAD) {                            /* Mario's own */
        static const uint8_t t[2][2][8] = { { {0xfc,0xfc,0xfc,0xfc,0x32,0x33,0x34,0x35}, {0xfc,0xfc,0xfc,0xfc,0x36,0x37,0x38,0x39} },
                                            { {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07}, {0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f} } };
        for (y = 0; y < 32; y++) for (x = 0; x < 16; x++) {
            const uint8_t *s = chr + t[large][step][(y >> 3) * 2 + (x >> 3)] * 16 + (y & 7);
            px[y][x] = (uint8_t)((s[0] >> (7 - (x & 7)) & 1) | (s[8] >> (7 - (x & 7)) & 1) << 1);
        }
        return;
    }
    if (body[who - TOAD].one) { up = step; step = 0; }                    /* one picture: it hops along */
    rows = body[who - TOAD].rows * 8;
    for (y = rows - 1, to = 31 - up; y >= 0; y--) {
        if (rows == 24 && !large && !(body[who - TOAD].keep >> (23 - y) & 1)) continue;
        for (x = 0; x < 16; x++) {
            uint8_t v = dot(chr, who, step, body[who - TOAD].turn ? 15 - x : x, y);
            px[to][x] = v;
            if (rows == 16 && large && to >= 16) px[to - 16][x] = v;     /* the big one: two of them, stacked */
        }
        to--;
    }
}

/* tiles x,y .. of a picture into the game, from tile `to` on */
static void put(uint8_t px[32][16], int row, int n, uint32_t to, int upside)
{
    int i, r, x;
    for (i = 0; i < n; i++) {
        uint8_t t[16];
        for (r = 0; r < 8; r++) {
            int y = row + (i >> 1) * 8 + r;
            uint8_t a = 0, b = 0;
            if (upside) y = 31 - (y - row);
            for (x = 0; x < 8; x++) { uint8_t v = px[y][(i & 1) * 8 + x]; a = (uint8_t)(a << 1 | (v & 1)); b = (uint8_t)(b << 1 | v >> 1); }
            t[r] = a; t[r + 8] = b;
        }
        nes_tile((uint16_t)(to + (uint32_t)i), t);
    }
}

void look_apply(const struct game *g, const uint8_t *chr, int who)
{
    /* the game's 26 poses, by which of ours they get: big step 1 / 2, small step 1 / 2, small in a big box, dead */
    static const char pose[27] = "ABABAAAAABcAabaabaaaabdacA";
    static uint8_t px[32][16];
    uint32_t i, k;
    if (who <= MARIO || who >= NLOOKS || !g->look[0]) return;
    for (k = 0; k < 2; k++) for (i = 0; i < 3; i++)
        nes_patch((uint16_t)(g->look[2] + k * 2u * g->look[3] + i), -1, looks[who].colour[k][i]);
    if (g->look[4]) for (i = 0; i < 5; i++) {
        char c = looks[who].hud[i];
        nes_patch((uint16_t)(g->look[4] + i), -1, c == ' ' ? 0x24 : (uint8_t)(c - 'A' + 10));
    }
    if (who < TOAD) return;
    for (i = 0; i < 2; i++) {
        look_draw(chr, who, 1, (int)i, px); put(px, 0, 8, i * 8, 0);
        if (!i) put(px, 24, 1, 0x31, 0);         /* the swimming foot */
        look_draw(chr, who, 0, (int)i, px); put(px, 16, 4, 16 + i * 4, 0);
        if (!i) { put(px, 24, 1, 0x46, 0); put(px, 16, 4, 24, 1); }
    }
    for (i = 0; i < 26; i++) {
        char p = pose[i];
        for (k = 0; k < 8; k++) {
            uint32_t t = NONE;
            if (p == 'A' || p == 'B') t = (p == 'B' ? 8u : 0u) + k;
            else if (k >= 4) t = (p == 'b' ? 20u : p == 'd' ? 24u : 16u) + k - 4;
            nes_patch((uint16_t)(g->look[0] + i * 8 + k), -1, (uint8_t)t);
        }
    }
    nes_patch(g->look[1], -1, 0x60);             /* no half-mirrored poses: our tiles are mirrored already */
}
