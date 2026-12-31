/* SPDX-License-Identifier: MPL-2.0 */
/* What the player needs from the board. host/ simulates it; fm1/ implements it. */
#ifndef HAL_H
#define HAL_H
#include <stdint.h>
#define LCD_W 240
#define LCD_H 240
#define STRIP_H 8

int      hal_lcd_busy(void);                               /* 1 while a strip is being sent */
void     hal_lcd_send(int y, const uint16_t *px);          /* start LCD_W*STRIP_H pixels, high byte first */
uint32_t hal_notes(void);                                  /* bit n = note key n (0 = low F ... 26 = high G) */
enum { HAL_HOME = 1, HAL_SEL = 2, HAL_PLAY = 4, HAL_SAVE = 8, HAL_REC = 16, HAL_DOWN = 32, HAL_UP = 64, HAL_ARP = 128 };
uint32_t hal_buttons(void);                                /* HAL_ bits held */
int      hal_turn(void);                                   /* SELECT knob: detents since the last call */
enum { HAL_CHOICE, HAL_SAVES };                            /* two things are kept, up to 3840 bytes each */
int      hal_load(int what, void *p, uint32_t n);          /* what was saved: its length, or < 0 */
int      hal_save(int what, const void *p, uint32_t n);    /* 0 = saved, and kept without power */
int      hal_volume(void);                                 /* MASTER knob, 0..1023 */
#endif
