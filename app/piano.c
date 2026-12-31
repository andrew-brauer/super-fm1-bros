/* SPDX-License-Identifier: MPL-2.0 */
#include "piano.h"
#include "draw.h"

/* The square wave's loudness over time, one entry per 1/60 s from the end of the table backwards, as the original's music
   code uses it. Both tables are read from the player's ROM. */
#define ENV_LAND  0x7f9a                       /* 8 entries */
#define ENV_WATER 0x7fa2                       /* 40 entries */
static const struct { const char *name; uint8_t queue, water; } SONG[] = {
    { "OVERWORLD", 0x01, 0 }, { "UNDERWATER", 0x02, 1 }, { "STARMAN", 0x40, 0 },
};
#define NSONGS 3
static const char *const BEAT[3] = { "BEAT", "BEAT+BASS", "BEAT OFF" };
static const uint8_t PASS[3] = { NES_NOISE, NES_NOISE | NES_TRIANGLE, 0 };
static uint8_t song, beat, wait;
static uint32_t lit, before;
static uint8_t pop[27];                        /* the coin over each key */
static uint8_t hop;

/* ---- the notes ---------------------------------------------------------- */
#define VOICES 8
static struct voice { uint32_t phase, step; int16_t left; int8_t env; uint8_t key; } voice[VOICES];
static volatile uint8_t water;
static uint32_t down;
static uint8_t next_voice;

static uint32_t pitch(int key)                 /* phase per quarter sample; key 0 = the F below middle C */
{
    static const uint16_t period[12] = { 640, 604, 570, 538, 507, 479, 452, 427, 403, 380, 359, 338 };       /* of the square channel, F3 up */
    uint32_t p = ((uint32_t)period[key % 12] + 1) >> (key / 12);
    return 170155313u / p;                     /* CPU clock / 16 / 44117.647 / 4 * 2^28 */
}

void piano_mix(int32_t *mono, uint32_t n, uint32_t keys)
{
    uint32_t hit = keys & ~down, off = down & ~keys, i, k;
    const uint8_t *env = draw_prg + (water ? ENV_WATER : ENV_LAND);
    down = keys;
    for (k = 0; k < 27; k++) if (hit >> k & 1) {
        struct voice *v = &voice[next_voice++ % VOICES];
        for (i = 0; i < VOICES; i++) if (voice[i].key == k) v = &voice[i];
        v->key = (uint8_t)k; v->step = pitch((int)k); v->env = water ? 39 : 7; v->left = 735;
    }
    for (i = 0; i < VOICES; i++) {
        struct voice *v = &voice[i];
        int level;
        if (v->env < 0) continue;
        if (off >> v->key & 1 && v->env > 7) v->env = 7;               /* let go of a long note: only its end is left */
        level = (env[v->env] & 15) * 246 * 2;
        for (k = 0; k < n; k++) {
            int up = 0, q;
            for (q = 0; q < 4; q++) { v->phase += v->step; up += v->phase >> 27 & 1; }
            mono[k] += level * (up - 2) >> 2;
            if (!--v->left) { v->left = 735; if (--v->env < 0) break; level = (env[v->env] & 15) * 246 * 2; }
        }
    }
}

/* ---- the background: the original's sound code, alone on the NES -------- */
static void start(void)
{
    nes_poke(0x770, 1);                        /* it is silent on the title screen */
    nes_poke(0xfb, SONG[song].queue);
    water = SONG[song].water;
    nes_channels(PASS[beat]);
}

int piano_open(const struct games *g)
{
    static const uint8_t code[] = {
        0x78, 0xd8, 0xa2, 0xff, 0x9a, 0xa9, 0x80, 0x8d, 0x00, 0x20, 0x4c, 0x0a, 0x80, 0xea, 0xea, 0xea,      /* wait for each frame */
        0xad, 0x02, 0x20, 0x20, 0xd0, 0xf2, 0x40 };                                                          /* $8010: play music */
    uint32_t i;
    if (nes_load(g->game[0].rom, g->game[0].size)) return -1;
    for (i = 0; i < sizeof code; i++) nes_patch((uint16_t)(0x8000 + i), -1, code[i]);
    nes_patch(0xfffa, -1, 0x10); nes_patch(0xfffb, -1, 0x80); nes_patch(0xfffc, -1, 0x00); nes_patch(0xfffd, -1, 0x80);
    nes_reset();
    for (i = 0; i < 27; i++) pop[i] = 0;
    for (i = 0; i < VOICES; i++) { voice[i].env = -1; voice[i].key = 0xff; }
    before = ~0u; lit = 0; wait = 3;
    return 0;
}
void piano_close(void) { nes_channels(NES_ALL); }

void piano_step(int turn, int next_beat, uint32_t keys)
{
    int i;
    draw_clock++;
    if (turn) { song = (uint8_t)(((song + turn) % NSONGS + NSONGS) % NSONGS); start(); }
    if (next_beat) { beat = (uint8_t)((beat + 1) % 3); nes_channels(PASS[beat]); }
    if (wait && !--wait) start();
    for (i = 0; i < 27; i++) if (pop[i]) pop[i]--;
    for (i = 0; i < 27; i++) if ((keys & ~before) >> i & 1) { pop[i] = 24; if (!hop) hop = 20; }
    if (hop) hop--;
    before = lit = keys;
    nes_frame(0, 0);
}

/* ---- the picture --------------------------------------------------------- */
static int white(int k) { return !(0x54a >> ((k + 5) % 12) & 1); }         /* key 0 is an F */
static int left(int k)                         /* of a white key, or of the gap a black one covers */
{
    int i, n = 0;
    for (i = 0; i < k; i++) n += white(i);
    return 8 + n * 15;
}

void piano_draw(uint8_t *fb, int who)
{
    static const uint8_t LAND[4] = {0, GOLD, BROWN, BLACK};
    static const char NOTE[] = "C C#D D#E F F#G G#A A#B ";
    int i, k, pass, x, y;
    char s[24];
    draw_fb = fb;
    sky();
    cloud(260 - (int)(draw_clock / 6 % 330), 40, 2); cloud(260 - (int)((draw_clock / 8 + 150) % 330), 64, 1);
    zoomed("MARIO PIANO", 128, 20, 512, WHITE);
    zoomed(SONG[song].name, 128, 44, 384, GOLD);
    for (i = 0; i < 16; i++) block(0x54, i * 16, 136, P_BRICK, 1);
    block(0xc0, 104, 88, LAND, 1); block(0xc0, 136, 88, LAND, 1); block(0x51, 120, 88, P_BRICK, 1);
    y = 136 - (hop ? (20 - hop) * hop * 28 / 100 : 0);
    figure(who, 0, hop ? 1 : beat < 2 ? (int)(draw_clock / 12 & 1) : 0, 128, y, 256);
    /* the keys */
    box(4, 152, 248, 88, BLACK);
    for (pass = 0; pass < 2; pass++) for (k = 0; k < 27; k++) {
        int on = lit >> k & 1;
        if (white(k) == pass) continue;
        x = left(k);
        if (!pass) { box(x + 1, 156, 14, 80, on ? GOLD : WHITE); box(x + 1, 233, 14, 3, on ? BROWN : GREY); }
        else { box(x - 5, 156, 10, 48, BLACK); box(x - 4, 156, 8, 46, on ? 0x16 : 0x2d); }
    }
    for (k = 0; k < 27; k++) if (pop[k]) coin(left(k) + (white(k) ? 4 : -4), 144 - (24 - pop[k]) * pop[k] / 4);
    for (i = k = 0; k < 27 && i < 20; k++) if (lit >> k & 1) {               /* what is being played */
        const char *p = NOTE + (k + 5) % 12 * 2;
        s[i++] = p[0]; if (p[1] != ' ') s[i++] = p[1]; s[i++] = (char)('3' + (k + 5) / 12); s[i++] = ' ';
    }
    s[i] = 0;
    if (i) shadowed(s, 128 - i * 4, 60, WHITE);
    else shadowed("KNOB = SONG   PLAY = BEAT", 28, 60, WHITE);
    shadowed(BEAT[beat], 16, 124, beat < 2 ? GREEN : GREY); shadowed("HOME = EXIT", 152, 124, WHITE);
}
