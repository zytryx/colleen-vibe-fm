/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A tune's channels through effects of their own, and after them the synth's four parts. A channel with nothing turned up does not come here and costs nothing. */
#pragma once
#include <stdint.h>
#include "fx.h"

#define CH_N 8u                          /* two chips' channels */
#define CH_TRK CH_N                      /* from here on: the synth's parts */
#define CH_ALL (CH_N + 4u)
#define CH_BLOCK 64u
enum { C_SUB, C_SUB2, C_OCT2, C_APART,               /* the subs' levels, sub 2's octave (0 the voice's own, 1, 2 below), detune */
       C_DRIVE, C_CRUSH, C_PHASER, C_TREM, C_DELAY, C_REVERB, C_PAN, C_LEVEL, C_CHORUS, NCHP };
                                         /* 0..100; C_APART, C_PAN, C_LEVEL -100..100; all 0: the channel as it is. C_CHORUS: the parts' only */

extern volatile int16_t ch_p[CH_ALL][NCHP];            /* the main loop's */
extern volatile uint8_t ch_lite;         /* the processor is short of time: 1 no sub oscillators, 2 no channel effects */

/* audio interrupt; every CH_BLOCK frames or fewer, for each channel in use */
int ch_begin(uint32_t c);                /* the settings glide on -> 1: ch_run it, and 2, 4: its sub oscillator 1, 2; 0: as it is */
float ch_sub(uint32_t c, uint32_t o);    /* sub o's (0, 1) level, 1 as loud as the channel */
float ch_low(uint32_t c, uint32_t o);    /* its pitch, 1 the channel's */
/* in: the channel, with its subs; added to b from at on. pos: its place, -1 left .. 1 right */
void ch_run(uint32_t c, const float *in, uint32_t n, bus_t *b, uint32_t at, float scale, float pos);
