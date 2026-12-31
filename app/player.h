/* SPDX-License-Identifier: MPL-2.0 */
#ifndef PLAYER_H
#define PLAYER_H
#include <stdint.h>
#include "games.h"
int  player_init(const struct games *games);          /* opens the home screen */
enum { PLAYER_HOME, PLAYER_GAME, PLAYER_PIANO };
int  player_mode(void);
void player_step(void);                               /* call from the main loop */
void player_redraw(void);                          /* send the whole screen again */
void player_audio(int32_t *out, uint32_t frames);     /* call from the audio interrupt: stereo Q23 */

/* counters for diagnostics */
extern volatile uint32_t player_frames, player_drawn, player_underruns;
#endif
