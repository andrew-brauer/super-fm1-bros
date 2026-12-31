/* SPDX-License-Identifier: MPL-2.0 */
#include "draw.h"
#include "palette.h"

uint8_t *draw_fb;
const uint8_t *draw_prg, *draw_chr;
uint32_t draw_clock;
static const struct games *G;

/* ---- colours: 0-63 the NES's, 128-255 the preview pictures' ---- */
void draw_init(const struct games *g, uint16_t colours[256])
{
    int i;
    G = g; draw_prg = g->game[0].rom + 16; draw_chr = draw_prg + 0x8000;
    for (i = 0; i < 64; i++) colours[i] = nes_rgb565be[i];
    for (; i < 128; i++) colours[i] = 0;
    for (i = 0; i < 128; i++) colours[128 + i] = g->pic_rgb[i];
}

void sky(void) { box(0, 0, NES_W, NES_H, SKY); }

/* ---- preview pictures: packed in flash, the last few used unpacked in memory ---- */
#define KEPT 4
static NES_BIG uint8_t pic[KEPT][PIC_W * PIC_H];
static int8_t pic_of[KEPT] = {-1, -1, -1, -1};
static uint32_t pic_used[KEPT];

/* c < 0x80: c+1 bytes as they are; else (c & 0x7f) + 4 bytes again, from 1 + (next two bytes) back */
static void unpack(const uint8_t *in, uint8_t *out, uint32_t size)
{
    uint32_t o = 0, c, l, back;
    while (o < size) {
        c = *in++;
        if (c < 0x80) { for (l = c + 1; l && o < size; l--) out[o++] = *in++; continue; }
        l = (c & 0x7f) + 4; back = 1u + in[0] + ((uint32_t)in[1] << 8); in += 2;
        for (; l && o < size; l--, o++) out[o] = back <= o ? out[o - back] : 0;
    }
}

void picture(int game, int cx, int cy, int w, int h, int dim)
{
    int i, k = 0, x, y;
    const uint8_t *p;
    for (i = 0; i < KEPT; i++) if (pic_of[i] == game) break;
    if (i < KEPT) k = i;
    else {
        for (i = 1; i < KEPT; i++) if (pic_used[i] < pic_used[k]) k = i;
        pic_of[k] = (int8_t)game;
        if (G->game[game].pic) unpack(G->game[game].pic, pic[k], PIC_W * PIC_H);
        else for (i = 0; i < PIC_W * PIC_H; i++) pic[k][i] = 0;
    }
    pic_used[k] = draw_clock + 1;
    p = pic[k];
    if (w < 8 || h < 8) return;
    for (y = 0; y < h; y++) {
        int yy = cy - h / 2 + y;
        const uint8_t *s = p + y * PIC_H / h * PIC_W;
        if (yy < 0 || yy >= NES_H) continue;
        for (x = 0; x < w; x++) {
            int xx = cx - w / 2 + x;
            uint8_t c = s[x * PIC_W / w];
            if (xx >= 0 && xx < NES_W) draw_fb[yy * NES_W + xx] = (uint8_t)(128 + (dim ? G->pic_dim[c] : c));
        }
    }
}

/* ---- the game's own graphics ---- */
const uint8_t P_GREEN[4] = {SKY, 0x29, 0x1a, BLACK}, P_BRICK[4] = {SKY, PINK, BROWN, BLACK}, P_CLOUD[4] = {SKY, WHITE, 0x21, BLACK};

void box(int x, int y, int w, int h, uint8_t c)
{
    int i, j;
    for (j = y < 0 ? 0 : y; j < y + h && j < NES_H; j++)
        for (i = x < 0 ? 0 : x; i < x + w && i < NES_W; i++) draw_fb[j * NES_W + i] = c;
}

/* one 8x8 tile; colour 0 is see-through unless solid */
void tile(int t, int x, int y, const uint8_t *pal, int flip, int solid)
{
    const uint8_t *s = draw_chr + t * 16;
    int r, i;
    for (r = 0; r < 8; r++) {
        uint8_t a = s[r], b = s[r + 8];
        if (y + r < 0 || y + r >= NES_H) continue;
        for (i = 0; i < 8; i++) {
            int bit = flip ? i : 7 - i, v = (a >> bit & 1) | (b >> bit & 1) << 1, xx = x + i;
            if ((v || solid) && xx >= 0 && xx < NES_W) draw_fb[(y + r) * NES_W + xx] = pal[v];
        }
    }
}

/* a 16x16 block by the game's own number for it, from its block tables */
void block(int id, int x, int y, const uint8_t *pal, int solid)
{
    int set = id >> 6, k;
    const uint8_t *t = draw_prg + ((draw_prg[0xb08 + set] | draw_prg[0xb0c + set] << 8) - 0x8000) + (id & 63) * 4;
    for (k = 0; k < 4; k++) tile(0x100 + t[k], x + (k >> 1) * 8, y + (k & 1) * 8, pal, 0, solid);
}

void sprite(const uint8_t *t, int x, int y, const uint8_t *pal, int flip, int mirror)   /* mirror: bottom right */
{
    int k;
    for (k = 0; k < 4; k++) tile(t[k], x + ((k & 1) ^ flip) * 8, y + (k >> 1) * 8, pal, flip ^ (mirror && k == 3), 0);
}

static const uint8_t EXTRA[][9] = {             /* characters the game's font does not have */
    {'/', 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0}, {'+', 0x00, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x00, 0},
    {',', 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30, 0}, {'=', 0x00, 0x00, 0x7e, 0x00, 0x7e, 0x00, 0x00, 0},
    {'.', 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0}, {'<', 0x0c, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0c, 0},
    {'>', 0x60, 0x30, 0x18, 0x0c, 0x18, 0x30, 0x60, 0}, {'_', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7e, 0},
    {'x', 0x00, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0}, {'-', 0x00, 0x00, 0x00, 0x7e, 0x00, 0x00, 0x00, 0},
    {':', 0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0}, {'!', 0x18, 0x3c, 0x3c, 0x18, 0x18, 0x00, 0x18, 0},
};
static uint8_t glyph(char c, int r)
{
    const uint8_t *s;
    uint32_t i;
    int t = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1;
    if (t >= 0) { s = draw_chr + (0x100 + t) * 16; return (uint8_t)(s[r] | s[r + 8]); }
    for (i = 0; i < sizeof EXTRA / sizeof EXTRA[0]; i++) if (EXTRA[i][0] == (uint8_t)c) return EXTRA[i][1 + r];
    return 0;
}
int big(const char *s, int x, int y, uint8_t c, int sx, int sy)
{
    int r, i;
    for (; *s; s++, x += 8 * sx)
        for (r = 0; r < 8; r++) {
            uint8_t g = glyph(*s, r);
            for (i = 0; i < 8; i++) if (g << i & 0x80) box(x + i * sx, y + r * sy, sx, sy, c);
        }
    return x;
}
int text(const char *s, int x, int y, uint8_t c) { return big(s, x, y, c, 1, 1); }
int length(const char *s) { int n = 0; while (s[n]) n++; return n; }
void centre(const char *s, int y, uint8_t c) { text(s, 128 - length(s) * 4, y, c); }
void shadowed(const char *s, int x, int y, uint8_t c) { text(s, x + 1, y + 1, BLACK); text(s, x, y, c); }
void number(int n, int x, int y, uint8_t c)
{
    char b[3]; b[0] = (char)(n < 10 ? ' ' : '0' + n / 10 % 10); b[1] = (char)('0' + n % 10); b[2] = 0; text(b, x, y, c);
}
void stage_name(int s, int x, int y, uint8_t c)
{
    char b[4]; b[0] = (char)('1' + s / 4); b[1] = '-'; b[2] = (char)('1' + s % 4); b[3] = 0; text(b, x, y, c);
}

uint8_t shine(void)                      /* the coins' and ? blocks' blink */
{
    static const uint8_t c[6] = {GOLD, GOLD, GOLD, BROWN, 0x07, BROWN};
    return c[draw_clock / 8 % 6];
}
void coin(int x, int y) { uint8_t p[4] = {0, 0, 0, BLACK}; p[1] = p[2] = shine(); tile(0x12e, x, y, p, 0, 0); }
void cursor(int x, int y) { static const uint8_t p[4] = {0, PINK, BROWN, BLACK}; tile(0x1ce, x, y, p, 0, 0); }
void cloud(int x, int y, int n)
{
    int i;
    block(0x80, x, y, P_CLOUD, 0); block(0x83, x, y + 16, P_CLOUD, 0);
    for (i = 1; i <= n; i++) { block(0x81, x + i * 16, y, P_CLOUD, 0); block(0x84, x + i * 16, y + 16, P_CLOUD, 0); }
    block(0x82, x + i * 16, y, P_CLOUD, 0); block(0x85, x + i * 16, y + 16, P_CLOUD, 0);
}
void ground(void)
{
    int x;
    for (x = 0; x < 256; x += 16) { block(0x54, x, 208, P_BRICK, 1); block(0x54, x, 224, P_BRICK, 1); }
}

void zoomed(const char *s, int cx, int cy, int size, uint8_t c)      /* size: 256 = 8 pixels a letter */
{
    int n = length(s), w = n * 8 * size >> 8, h = size >> 5, x, y, k;
    for (k = 1; k >= 0; k--) {                                       /* its shadow first */
        int off = k ? 1 + (size > 384) : 0;
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            int sx = (x * 256 + 128) / size, sy = (y * 256 + 128) / size, xx = cx - w / 2 + x + off, yy = cy - h / 2 + y + off;
            if (sx < n * 8 && sy < 8 && xx >= 0 && xx < NES_W && yy >= 0 && yy < NES_H && glyph(s[sx >> 3], sy) << (sx & 7) & 0x80)
                draw_fb[yy * NES_W + xx] = k ? BLACK : c;
        }
    }
}

void figure(int who, int large, int step, int cx, int foot, int size)
{
    uint8_t px[32][16];
    int x, y, w = 16 * size >> 8, h = 32 * size >> 8;
    look_draw(draw_chr, who, large, step, px);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        uint8_t v = px[(y * 256 + 128) / size & 31][(x * 256 + 128) / size & 15];
        int xx = cx - w / 2 + x, yy = foot - h + y;
        if (v && xx >= 0 && xx < NES_W && yy >= 0 && yy < NES_H) draw_fb[yy * NES_W + xx] = looks[who].colour[0][v - 1];
    }
}

/* ---- wheels: a list that turns, with the middle entry drawn larger ---- */
void wheel_turn(struct wheel *w, int target, int n)
{
    int d = target * 256 - w->at, full = n * 256;
    d = ((d % full) + full) % full;
    if (d > full / 2) d -= full;
    w->at += d / 4 + (d & 3 ? (d > 0) - (d < 0) : 0);
    w->at = (w->at % full + full) % full;
}
int wheel_away(const struct wheel *w, int i, int n)
{
    int full = n * 256, d = ((i * 256 - w->at) % full + full) % full;
    return d > full / 2 ? d - full : d;
}
