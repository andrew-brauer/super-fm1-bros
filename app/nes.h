/* SPDX-License-Identifier: MPL-2.0 */
/* Small NES core for the M-VAVE FM-1: NTSC, mapper 0 (NROM), no libc needed. */
#ifndef NES_CORE_H
#define NES_CORE_H
#include <stdint.h>

/* large zeroed buffers: the FM-1 has a separate 336 KB region for them */
#ifdef NES_ON_FM1
#define NES_BIG __attribute__((section(".pool")))
#else
#define NES_BIG
#endif

#define NES_W 256
#define NES_H 240

enum { NES_A = 1, NES_B = 2, NES_SELECT = 4, NES_START = 8,
       NES_UP = 16, NES_DOWN = 32, NES_LEFT = 64, NES_RIGHT = 128 };

enum { NES_OK = 0, NES_ERR_HEADER = -1, NES_ERR_MAPPER = -2, NES_ERR_SIZE = -3 };

/* Load an iNES / NES 2.0 image. PRG and CHR are copied to RAM. */
int  nes_load(const uint8_t *rom, uint32_t size);
void nes_reset(void);

/* Emulate one video frame. fb is NES_W*NES_H palette indices (0..63), or 0 to
   skip drawing; game logic is identical either way. */
void nes_frame(uint8_t *fb, uint8_t pad);

/* Provided by the application. */
void nes_line_hook(void);          /* once per scanline: keep the LCD fed */
void nes_audio_sample(int16_t s);  /* mono, 44117.647 Hz */

/* Which sound channels are heard; they all keep running. */
enum { NES_SQUARES = 1, NES_TRIANGLE = 2, NES_NOISE = 4, NES_ALL = 7 };
void nes_channels(uint8_t mask);

/* Copy the running game to buf (load 0) or back (load 1), between frames; returns the size. With load -1 only
   the size: under NES_STATE_MAX. The same program must be loaded. */
#define NES_STATE_MAX 4800
uint32_t nes_state(uint8_t *buf, int load);

/* First unsupported opcode that was executed, or -1. */
int  nes_bad_opcode(void);

/* RAM and program code, for stage select and Game Genie codes. nes_patch changes the
   loaded copy of the program; was < 0 means any value, else it must match. */
uint8_t nes_peek(uint16_t addr);
void nes_poke(uint16_t addr, uint8_t v);
int  nes_patch(uint16_t addr, int was, uint8_t v);
void nes_tile(uint16_t t, const uint8_t *data);    /* replace a loaded 8x8 picture (16 bytes, 0-511) */
#endif
