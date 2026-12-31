/* SPDX-License-Identifier: MPL-2.0 */
/* Runs the real player on a PC against a simulated FM-1 LCD bus and DAC interrupt.
   host OUTDIR SECONDS LCD_MBIT US_PER_LINE [step:notesHex[:buttonsHex] | step:shot | step:turn=N | step:off ...]   (60 steps a second)
   Writes the LCD contents at each shot (raw RGB565BE) and the sound (s16 mono). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../app/player.h"
#include "../app/hal.h"
#include "../app/nes.h"
#include "pack_data.h"
#define all_games (*pack_open(pack_data))
static double now, lcd_free, next_irq, strip_us, line_us;
static uint16_t lcd[LCD_W * LCD_H];
static uint32_t notes; static FILE *snd;
#define IRQ_US (128.0 * 544 / 24)
static void advance(double us) {
    now += us;
    while (now >= next_irq) {
        int32_t b[256]; int16_t o[128]; int i;
        player_audio(b, 128);
        for (i = 0; i < 128; i++) o[i] = (int16_t)(b[i * 2] >> 8);
        fwrite(o, 2, 128, snd); next_irq += IRQ_US;
    }
}
int hal_lcd_busy(void) { advance(line_us); return now < lcd_free; }
void hal_lcd_send(int y, const uint16_t *px) {
    if (now < lcd_free) { puts("BUG: send while busy"); exit(2); }
    memcpy(lcd + y * LCD_W, px, LCD_W * STRIP_H * 2); lcd_free = now + strip_us;
}
static uint32_t buttons, saves; static int turned; static uint8_t store[2][3840]; static int stored[2] = {-1, -1};
uint32_t hal_notes(void) { return notes; }
uint32_t hal_buttons(void) { return buttons; }
int hal_turn(void) { int t = turned; turned = 0; return t; }
int hal_load(int w, void *p, uint32_t n) { if (stored[w] < 0) return -1; if ((uint32_t)stored[w] < n) n = (uint32_t)stored[w]; memcpy(p, store[w], n); return (int)n; }
int hal_save(int w, const void *p, uint32_t n) { if (n > 3840) { puts("BUG: too big"); exit(2); } memcpy(store[w], p, n); stored[w] = (int)n; saves++; advance(120000); return 0; }
int hal_volume(void) { return 1023; }
int main(int c, char **v) {
    char path[600]; FILE *f; uint32_t done = 0; int i;
    double secs = atof(v[2]);
    strip_us = LCD_W * STRIP_H * 16 / atof(v[3]); line_us = atof(v[4]);
    sprintf(path, "%s/sound.raw", v[1]); snd = fopen(path, "wb");
    player_init(&all_games);
    while (now < secs * 1e6) {
        player_step(); advance(1);
        if ((uint32_t)(now * 60 / 1e6) != done) {
            done = (uint32_t)(now * 60 / 1e6);
            for (i = 5; i < c; i++) {
                unsigned fr, k, b = 0; int t;
                if (sscanf(v[i], "%u:", &fr) != 1 || fr != done) continue;
                if (strstr(v[i], ":shot")) { sprintf(path, "%s/s%05u.565", v[1], done); f = fopen(path, "wb"); fwrite(lcd, 1, sizeof lcd, f); fclose(f); }
                else if (strstr(v[i], ":off")) player_init(&all_games);                     /* off and on */
                else if (sscanf(v[i], "%u:turn=%d", &fr, &t) == 2) turned += t;
                else if (sscanf(v[i], "%u:%x:%x", &fr, &k, &b) >= 2) { notes = k; buttons = b; }
            }
        }
    }
    printf("game frames %u, drawn %u (%.2f a second), underruns %u, saves %u, bad opcode %d\n",
           player_frames, player_drawn, player_drawn / secs, player_underruns, saves, nes_bad_opcode());
    fclose(snd); return 0;
}
