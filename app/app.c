/* SPDX-License-Identifier: MPL-2.0 */
/* The FM-1 side of the NES player: hal.h on fm1-base. Part of its unity build. */
#include "hal.h"
#include "player.h"
#include "chime.h"
#include "pack_data.h"

static volatile uint8_t running;
static volatile int volume;
static uint32_t lcd_t0, say_until;
static uint8_t empty;                    /* no game in this firmware yet */

/* A strip is 3,840 bytes: about 0.7 ms at the panel's 44 MHz. lcd_blit waits by itself if the
 * transfer is still going, so this only has to be close; it keeps the emulator from idling. */
#define STRIP_TICKS (24u * 700u)
int hal_lcd_busy(void)
{
    if (plat_ms() < say_until) return 1;
#ifdef PLAT_HOST
    return 0;                            /* the simulator's tick is the PC's clock, not simulated time */
#else
    return plat_ticks24() - lcd_t0 < STRIP_TICKS;
#endif
}
void hal_lcd_send(int y, const uint16_t *px)
{
    lcd_blit(0, (uint32_t)y, LCD_W, STRIP_H, px);
    lcd_t0 = plat_ticks24();
}
uint32_t hal_notes(void) { return plat_keys(); }
int hal_volume(void) { return volume; }

uint32_t hal_buttons(void)
{
    uint32_t b = plat_buttons();
    return (b >> B_HOME & 1 ? HAL_HOME : 0) | (b >> B_SEL & 1 ? HAL_SEL : 0) | (b >> B_PLAY & 1 ? HAL_PLAY : 0)
         | (b >> B_SAVE & 1 ? HAL_SAVE : 0) | (b >> B_REC & 1 ? HAL_REC : 0) | (b >> B_OCTDN & 1 ? HAL_DOWN : 0)
         | (b >> B_OCTUP & 1 ? HAL_UP : 0) | (b >> B_ARP & 1 ? HAL_ARP : 0);
}
int hal_turn(void) { return (int)plat_enc(EN_SELECT); }
int hal_load(int what, void *p, uint32_t n) { return plat_store_load(what == HAL_SAVES ? OBJ_SAVES : OBJ_CHOICE, p, n); }
int hal_save(int what, const void *p, uint32_t n) { return plat_store_save(what == HAL_SAVES ? OBJ_SAVES : OBJ_CHOICE, p, n); }

void app_init(void)
{
    const struct games *g = pack_open(pack_data);
    empty = !g;
    if (g) player_init(g);
}

/* ---- without a game: how to add one, and a keyboard to play meanwhile ---- */
static void middle(int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text((240 - text_w(f, s)) / 2, y, f, s, c); }
static void how_to(void)
{
    static const char *const CART[] = {            /* a blank cartridge */
        "  ##############  ", " #aaaaaaaaaaaaaa# ", "#aabbbbbbbbbbbbaa#", "#aabccccccccccbaa#", "#aabccccddccccbaa#", "#aabccccddccccbaa#",
        "#aabccddddddccbaa#", "#aabccddddddccbaa#", "#aabccccddccccbaa#", "#aabccccddccccbaa#", "#aabccccccccccbaa#", "#aabbbbbbbbbbbbaa#",
        "#aaaaaaaaaaaaaaaa#", " ##aaaaaaaaaaaa## ", "  #a#a#a##a#a#a#  ", "  ##############  " };
    int k, y, x, i, long_ = text_w(&FONT_B, SITE_HOST SITE_PATH) > 228;
    for (k = 0; k < 5; k++) {
        cv_begin(240, 48, RGB(22, 24, 54));
        for (i = 0; i < 24; i++) cv_rect(i * 53 % 240, i * 97 % 232 - k * 48, 2, 2, i % 3 ? RGB(70, 76, 130) : RGB(150, 156, 210));
        y = -k * 48;
        middle(y + 12, &FONT_L, "SUPER FM-1 BROS", RGB(255, 206, 84));
        for (i = 0; i < 16; i++) for (x = 0; x < 18; x++) {
            char c = CART[i][x];
            if (c != ' ') cv_rect(84 + x * 4, y + 48 + i * 4, 4, 4, c == '#' ? RGB(10, 10, 24) : c == 'a' ? RGB(150, 154, 170) : c == 'b' ? RGB(96, 100, 120)
                                  : c == 'c' ? RGB(38, 150, 140) : C_WHITE);
        }
        middle(y + 124, &FONT_B, "ADD YOUR OWN GAME", C_WHITE);
        middle(y + 146, &FONT_S, long_ ? "On a computer, open this page:" : "On a computer, open", RGB(170, 176, 220));
        middle(y + 162, &FONT_B, long_ ? SITE_HOST : SITE_HOST SITE_PATH, RGB(120, 230, 170));
        if (long_) middle(y + 178, &FONT_B, SITE_PATH, RGB(120, 230, 170));
        else middle(y + 184, &FONT_S, "and install the file it makes.", RGB(170, 176, 220));
        cv_rect(0, y + 206, 240, 34, RGB(12, 13, 32));
        middle(y + 216, &FONT_S, "Until then: play the keys!", RGB(255, 206, 84));
        cv_blit(0, (uint32_t)k * 48);
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t pkt, i;
    int port;
    while (plat_midi_in(&pkt, &port)) {}
    volume = (int)(master_q12 >> 2);
    if (running && empty) { chime(lr, n, plat_keys(), volume); return; }
    if (running) { player_audio(lr, n); return; }
    for (i = 0; i < 2u * n; i++) lr[i] = 0;
}

void app_panic(void) { running = 0; }

void app_say(const char *a, const char *b)
{
    cv_begin(240, 32, C_BLACK);
    cv_text(cv_text(10, 6, &FONT_B, a ? a : "", C_WHITE) + 8, 6, &FONT_B, b ? b : "", C_HI);
    cv_blit(0, 104);
    say_until = plat_ms() + 1300u;
    if (!empty) player_redraw();
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, 0);
    if (empty) how_to(); else player_redraw();
    running = 1;
}

void app_loop(void)
{
    if (!running) return;
    if (!empty) { player_step(); return; }
    if (say_until && plat_ms() >= say_until) { say_until = 0; how_to(); }       /* after a message on the screen */
}
void app_input_only(void) {}

void app_frame(void)
{
    /* light the keys that do something: they are the controller */
    static const uint32_t pad = 1u << 0 | 1u << 2 | 1u << 3 | 1u << 4 | 1u << 5 | 1u << 8 | 1u << 24 | 1u << 26;
    static const uint32_t buttons[] = {
        [PLAYER_HOME] = 1u << B_HOME | 1u << B_SEL | 1u << B_PLAY,
        [PLAYER_GAME] = 1u << B_HOME | 1u << B_PLAY | 1u << B_SAVE | 1u << B_REC | 1u << B_OCTDN | 1u << B_OCTUP,
        [PLAYER_PIANO] = 1u << B_HOME | 1u << B_PLAY,
    };
    int mode = player_mode();
    if (empty) { plat_lights(0, plat_keys(), 0, (1u << 27) - 1u, 1); return; }
    uint32_t keys = mode == PLAYER_PIANO ? (1u << 27) - 1u : pad;
    plat_lights(plat_buttons() & buttons[mode], plat_keys() & keys, buttons[mode], keys, 1);
}
