/* SPDX-License-Identifier: MPL-2.0 */
/* NES player for a 240x240 LCD and an interrupt-driven DAC.
 *
 * Sound sets the speed: a frame is emulated whenever the audio queue runs low,
 * which gives 60.1 fps without a timer. The LCD is slower than that, so drawing
 * uses two buffers. A frame is only drawn when the LCD has finished with the
 * back buffer; otherwise it is emulated without pixels. Strips that did not
 * change since they were last sent are skipped. The home screen goes the same way. */
#include "player.h"
#include "menu.h"
#include "hal.h"
#include "nes.h"
#include "draw.h"
#include "launch.h"
#include "piano.h"
#include "run.h"
#include "saves.h"

/* Keys, laid out so each hand rests on neighbouring keys. */
#define K(n) (1u << (n))
static const struct { uint32_t key; uint8_t pad; } keymap[] = {
    { K(0),  NES_LEFT  },   /* low F  */
    { K(2),  NES_DOWN  },   /* low G  */
    { K(3),  NES_UP    },   /* low G# */
    { K(4),  NES_RIGHT },   /* low A  */
    { K(5),  NES_SELECT},   /* low A# */
    { K(8),  NES_START },   /* first C# */
    { K(24), NES_B     },   /* high F */
    { K(26), NES_A     },   /* high G */
};
#define KEY_VIEW K(12)      /* middle F: crop / whole picture */

volatile uint32_t player_frames, player_drawn, player_underruns;

/* ---- sound: single producer (main loop), single consumer (interrupt) ---- */
#define RING 2048u
#define LOW_WATER 900u      /* about 20 ms; one frame adds 734 samples */
static int16_t ring[RING];
static volatile uint32_t ring_w, ring_r;
static int32_t last, gain;

void nes_audio_sample(int16_t s)
{
    uint32_t w = ring_w;
    if (w - ring_r >= RING) return;
    ring[w % RING] = s;
    ring_w = w + 1;
}

enum { AT_HOME, IN_GAME, AT_PIANO };
static volatile uint8_t where;

static void render(int32_t *out, uint32_t frames, int32_t *notes);
void player_audio(int32_t *out, uint32_t frames)
{
    int32_t notes[64];
    uint32_t n, i, keys;
    if (where != AT_PIANO) { render(out, frames, 0); return; }
    keys = hal_notes();                            /* the piano is played here: it answers within a few ms */
    for (; frames; frames -= n, out += 2 * n) {
        n = frames < 64 ? frames : 64;
        for (i = 0; i < n; i++) notes[i] = 0;
        piano_mix(notes, n, keys);
        render(out, n, notes);
    }
}

static void render(int32_t *out, uint32_t frames, int32_t *notes)
{
    uint32_t r = ring_r, w = ring_w;
    int32_t target = hal_volume(), dry = 0;
    if (target < 8) target = 0;                    /* knob noise at the bottom */
    while (frames--) {
        if (r != w) last = ring[r++ % RING];
        else { last -= last / 64; dry = 1; }       /* fade out instead of clicking */
        if (gain < target) gain++; else if (gain > target) gain--;
        {
            int32_t v = last;
            if (notes) { v = v * 2 + *notes++; if (v > 32767) v = 32767; else if (v < -32768) v = -32768; }
            out[0] = out[1] = (v * gain) >> 2;     /* 16 bit * 1024 / 4 = Q23 */
        }
        out += 2;
    }
    ring_r = r;
    if (dry && player_frames) player_underruns++;
}

/* ---- picture ------------------------------------------------------------ */
#define STRIPS (LCD_H / STRIP_H)
static NES_BIG uint8_t  fb[2][NES_W * NES_H] __attribute__((aligned(4)));
static NES_BIG uint16_t strip[2][LCD_W * STRIP_H] __attribute__((aligned(4)));
static uint32_t sent[STRIPS];
static uint16_t colours[256];
static uint8_t  back, half, whole, paused;
static uint32_t buttons_was, keys_was;
static struct setup now;                           /* how the running game was started */
static struct choice saved;
static int      showing;                           /* next strip to send; STRIPS = idle */

static uint32_t strip_hash(const uint8_t *p)
{
    const uint32_t *w = (const uint32_t *)p;
    uint32_t i, h = whole ? 0x9e3779b9u : 0x811c9dc5u;
    for (i = 0; i < NES_W * STRIP_H / 4; i++) h = (h ^ w[i]) * 0x01000193u, h ^= h >> 15;
    return h | 1;                                  /* never 0, which means "not sent" */
}

static void convert(const uint8_t *p, uint16_t *o)
{
    int y, x;
    for (y = 0; y < STRIP_H; y++, p += NES_W) {
        if (!whole) {                              /* 8 pixels off each side, 1:1 */
            for (x = 0; x < LCD_W; x++) *o++ = colours[p[x + 8]];
        } else {                                   /* 256 -> 240: drop every 16th column */
            const uint8_t *s = p;
            for (x = 0; x < 16; x++, s += 16) {
                int k;
                for (k = 0; k < 15; k++) *o++ = colours[s[k]];
            }
        }
    }
}

static void lcd_poll(void)
{
    const uint8_t *front = fb[back ^ 1];
    if (showing >= STRIPS || hal_lcd_busy()) return;
    while (showing < STRIPS) {
        const uint8_t *p = front + showing * STRIP_H * NES_W;
        uint32_t h = strip_hash(p);
        int y = showing++;
        if (h == sent[y]) continue;
        sent[y] = h;
        convert(p, strip[half]);
        hal_lcd_send(y * STRIP_H, strip[half]);
        half ^= 1;
        return;
    }
}

void nes_line_hook(void) { lcd_poll(); }

void player_redraw(void)
{
    int i;
    for (i = 0; i < STRIPS; i++) sent[i] = 0;
}

/* ---- what is written over the game --------------------------------------- */
static struct { char text[28]; uint8_t colour; uint16_t left; } note;
static uint8_t slot, keep_in;                      /* save slot; frames until new records are written to flash */

static char *add(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static void say(const char *a, const char *b, uint8_t colour, int frames)
{
    add(add(note.text, a), b);
    note.colour = colour; note.left = (uint16_t)frames;
}
static void say_slot(const char *a, int n, const char *b, uint8_t colour)
{
    char t[12];
    t[0] = (char)('1' + n); t[1] = 0; add(add(t + 1, " "), b);
    say(a, t, colour, 90);
}

static void overlay(uint8_t *to)
{
    draw_fb = to;
    if (note.left) { box(10, 226, length(note.text) * 8 + 4, 11, BLACK); text(note.text, 12, 228, note.colour); }
    if (!choice.no_timer && run.state != RUN_READY) {
        char t[9];
        int x;
        run_text(run.frames, t);
        x = 244 - length(t) * 8;
        box(x - 2, 226, length(t) * 8 + 4, 11, BLACK);
        text(t, x, 228, run.state == RUN_DONE ? GREEN : run.helped ? GREY : WHITE);       /* grey: does not count */
    }
}

static void timed(void)
{
    struct split s;
    if (run_frame(&menu_games()->game[now.game], &choice.best[menu_games()->game[now.game].keep], &s)) {
        char t[9], a[16];
        run_text(s.frames, t);
        if (s.final) add(a, s.record ? "BEST RUN " : "FINISH ");
        else { a[0] = (char)('1' + s.stage / 4); a[1] = '-'; a[2] = (char)('1' + s.stage % 4); add(a + 3, s.record ? " BEST " : " "); }
        if (!choice.no_timer) say(a, t, s.record ? GOLD : WHITE, 240);
        if (!run.helped) keep_in = 45;             /* the black screen between stages hides the pause */
    }
}

/* ---- main loop ---------------------------------------------------------- */
static void open_home(void)
{
    whole = 0;                                     /* the home screen is laid out for the cropped view */
    menu_open(paused);
    hal_turn();
}

int player_init(const struct games *games)
{
    uint32_t i, n;
    int got;
    showing = STRIPS;
    where = AT_HOME; paused = 0; note.left = 0; keep_in = 0; slot = 0;
    draw_init(games, colours);
    launch_init(games);
    n = sizeof choice;
    got = hal_load(HAL_CHOICE, &choice, n);
    if (got < CHOICE_OLD) { choice.magic = 0; got = 0; }
    for (i = (uint32_t)got; i < n; i++) ((uint8_t *)&choice)[i] = 0;               /* saved by an older version: the rest is new */
    menu_init(games);
    saves_init();
    saved = choice;
    open_home();
    return 0;
}

static void keep(void)                             /* write choices and records to flash, if they changed */
{
    const uint8_t *a = (const uint8_t *)&saved, *b = (const uint8_t *)&choice;
    uint32_t i;
    for (i = 0; i < sizeof saved && a[i] == b[i]; i++) {}
    if (i < sizeof saved && hal_save(HAL_CHOICE, &choice, sizeof choice) == 0) saved = choice;
}

static void play(void) { whole = choice.whole; where = IN_GAME; paused = 0; note.left = 0; }

static void leave_home(int action)
{
    int i, j, n;
    if (action == MENU_SAVE) {
        n = saves_put(menu_slot(), &now);
        menu_news(n < 0 ? "DID NOT FIT" : n ? "KEPT UNTIL SWITCHED OFF" : "SAVED", n == 0);
        return;
    }
    if (action == MENU_LOAD) {
        if (saves_get(menu_slot(), &now)) { menu_news("CANNOT LOAD THIS ONE", 0); paused = 0; open_home(); return; }
        slot = (uint8_t)menu_slot();
        play();
        return;
    }
    if (action == MENU_PIANO) {
        if (paused) saves_hold();
        if (piano_open(menu_games())) { open_home(); return; }
        where = AT_PIANO;
        return;
    }
    keep();
    if (action == MENU_PLAY) {
        now.game = choice.game; now.stage = choice.stage[menu_games()->game[choice.game].keep]; now.who = choice.who; now.cheats = choice.cheats;
        for (i = n = 0; i < NCODES; i++) {
            for (j = 0; j <= CODE_LEN; j++) now.code[i][j] = choice.code_on[i] ? choice.code[i][j] : 0;
            n += choice.code_on[i];
        }
        for (i = 0; i < NCHEATS; i++) n += now.cheats >> i & 1 && cheat_here(&menu_games()->game[now.game], i);
        if (launch(&now)) { paused = 0; open_home(); return; }
        run_begin(n > 0);
    }
    play();
}

static void leave_piano(void)
{
    where = AT_HOME;
    piano_close();
    if (paused && saves_release(&now)) paused = 0;
    open_home();
}

static void game_buttons(uint32_t hit)
{
    if (hit & (HAL_DOWN | HAL_UP)) {
        const struct save *s;
        slot = (uint8_t)((slot + (hit & HAL_UP ? 1 : NSAVES - 1)) % NSAVES);
        s = saves_info(slot);
        say_slot("SLOT ", slot, s->used ? "FULL" : "EMPTY", WHITE);
    }
    if (hit & HAL_SAVE) {
        int n = saves_put(slot, &now);
        say_slot(n < 0 ? "NO ROOM IN " : "SAVED ", slot, n > 0 ? "UNTIL OFF" : "", n ? GOLD : GREEN);
    } else if (hit & HAL_REC) {
        if (!saves_info(slot)->used) say_slot("NOTHING IN ", slot, "", GOLD);
        else if (saves_get(slot, &now)) { paused = 0; where = AT_HOME; open_home(); }
        else say_slot("LOADED ", slot, "", GREEN);
    }
}

void player_step(void)
{
    uint32_t keys, buttons, hit, i;
    uint8_t pad = 0;
    int draw;

    lcd_poll();
    if (ring_w - ring_r > LOW_WATER) return;

    keys = hal_notes(); buttons = hal_buttons();
    for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
        if (keys & keymap[i].key) pad |= keymap[i].pad;
    if (buttons & HAL_PLAY) pad |= NES_START;
    hit = buttons & ~buttons_was;
    buttons_was = buttons;
    draw = showing >= STRIPS;

    if (where == AT_PIANO) {
        if (hit & HAL_HOME) { leave_piano(); return; }
        piano_step(hal_turn(), (hit & HAL_PLAY) != 0, keys);
        player_frames++;
        if (draw) piano_draw(fb[back], choice.who);
    } else if (where == AT_HOME) {
        int action;
        if (buttons & HAL_SEL) pad |= NES_A;
        if (hit & HAL_HOME && !paused) open_home();        /* back to its first page */
        action = hit & HAL_HOME && paused ? MENU_RESUME : menu_step(pad, hal_turn(), (hit & HAL_SAVE) != 0, (hit & HAL_ARP) != 0);
        if (action != MENU_STAY) { leave_home(action); return; }
        for (i = 0; i < 735; i++) nes_audio_sample((int16_t)menu_sound());
        if (draw) menu_draw(fb[back]);
    } else {
        if (hit & HAL_HOME) { where = AT_HOME; paused = 1; keep_in = 0; keep(); open_home(); return; }
        if (keys & ~keys_was & KEY_VIEW) choice.whole = whole ^= 1;
        game_buttons(hit);
        if (where != IN_GAME) return;
        launch_before_frame(pad);
        nes_frame(draw ? fb[back] : 0, pad);
        timed();
        if (keep_in && !--keep_in) keep();
        if (note.left) note.left--;
        if (draw) overlay(fb[back]);
        player_frames++;
    }
    keys_was = keys;
    if (draw) { back ^= 1; showing = 0; player_drawn++; }
}

int player_mode(void) { return where == AT_HOME ? PLAYER_HOME : where == IN_GAME ? PLAYER_GAME : PLAYER_PIANO; }
