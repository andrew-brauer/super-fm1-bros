/* SPDX-License-Identifier: MPL-2.0 */
/* A small keyboard for the firmware without a game: 27 keys, one voice each, made in code. */
#ifndef CHIME_H
#define CHIME_H
#include <stdint.h>
void chime(int32_t *lr, uint32_t n, uint32_t keys, int volume);       /* n stereo samples, Q23; volume 0..1023 */
#endif
