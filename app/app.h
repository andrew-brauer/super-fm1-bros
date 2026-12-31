/* SPDX-License-Identifier: MPL-2.0 */
/* The app's half of the contract with fm1-base (device/unity.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SUPER FM-1"
#define SITE_HOST "andrew-brauer.github.io"
#define SITE_PATH "/super-fm1-bros"
#define APP_SPLASH_RGB RGB(220, 60, 50)
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms */
#define APP_CANVAS_PX (240u * 48u)
#define APP_LOOP

/* Saved: the platform's own panel calibration; the choices and records; the save states. The last two share the three
   sectors no firmware uses, so that a save never overwrites the copy before it. */
enum { OBJ_PANEL, OBJ_CHOICE, OBJ_SAVES, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u, 0xFC000u, 0xFC000u}      /* (the pool's two entries are not used) */
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0xFC000u
#define APP_STORE_POOL_N 3u
#define APP_STORE_POOL_OLD 3u
#define APP_STORE_POOL_OBJ0 OBJ_CHOICE
#define APP_STORE_POOL_OBJN 2u

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_loop(void);
void app_say(const char *a, const char *b);
