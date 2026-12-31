/* SPDX-License-Identifier: MPL-2.0 */
/* Packs save states: a small context-mixing coder, about 20 ms per state on the FM-1. */
#ifndef SQUEEZE_H
#define SQUEEZE_H
#include <stdint.h>
uint32_t squeeze(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t max);       /* packed size, 0 = does not fit */
void     unsqueeze(const uint8_t *in, uint32_t size, uint8_t *out, uint32_t n);    /* reads at most size bytes, writes n */
#endif
