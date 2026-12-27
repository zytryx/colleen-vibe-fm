/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The effects after the chips, for tunes and the synth alike: drive, chorus, a delay that goes from side to side, a
 * reverb, tone. One that is at 0 costs nothing. The delay and the reverb also take what single channels send them
 * (chan.c). Audio interrupt only. */
#pragma once
#include <stdint.h>

enum { FX_DRIVE, FX_CHORUS, FX_DELAY, FX_REVERB, FX_TIME, FX_REPEAT, FX_ROOM, FX_TONE, NFX };

#define BUS_N 256u
typedef struct {
    float l[BUS_N], r[BUS_N];            /* the sound */
    float dly[BUS_N], rev[BUS_N], cho[BUS_N];    /* sent to the delay, the reverb, the chorus besides, each at its own amount */
    float dly_amt, rev_amt, cho_amt;            /* the largest of those amounts, 0..1; 0: nothing is sent */
} bus_t;
void bus_clear(bus_t *b, uint32_t n);

/* n frames of b to stereo, -1..1; p: the eight settings, 0..100; gain 0..1 */
void fx_render(const bus_t *b, float *ol, float *or, uint32_t n, const volatile int16_t *p, float gain);
