/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host's sample rate, and what hangs on it. COLLEEN was made for the FM-1's 44117.647 Hz; there everything here is as it was. */
#pragma once
#include <stdint.h>

#define RT_FM1 44117.647f
extern float rt_hz, rt_x;                /* the rate; the FM-1's rate in it */
extern uint32_t rt_pal, rt_ntsc;         /* POKEY's cycles in a frame, 16 bits of fraction */
extern uint32_t rt_rest;
extern uint8_t rt_least;
void rt_set(float hz);                   /* once, before anything sounds */
float rt_part(float c);                  /* a filter that goes c of the way in a frame of the FM-1's: how much in one of ours */

void pk_rate(void);
void fx_rate(void);
void ch_rate(void);
