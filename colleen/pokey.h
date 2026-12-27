/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Atari's POKEY sound chip, written for COLLEEN from the chip's published behaviour. It goes from tick to tick, not cycle
 * by cycle: four channels with their dividers (8 bits, or two joined to 16), the 4, 5, 9 and 17-bit noise registers, the
 * two high-pass latches, volume-only sound. Each channel comes out by itself, its edges band-limited.
 * Not: the two-tone (cassette) mode, and the small loss of loudness when several channels are loud together. */
#pragma once
#include <stdint.h>

#define PK_PAL 1773447u                  /* the chip's clock: the Atari's 6502 has the same */
#define PK_NTSC 1789772u
#define PK_BLOCK 64u
#define PK_TAPS 12u
enum { PK_CTL = 8, PK_STIMER = 9, PK_SKCTL = 15 };   /* registers; 0..7: AUDF1, AUDC1, AUDF2, ... */

typedef struct {
    uint8_t f[4], c[4], ctl, sk;         /* AUDF, AUDC, AUDCTL, SKCTL */
    uint8_t out[4], latch[2];            /* each channel's flip-flop; the high-pass latches of 1 and 2 */
    uint8_t mute;                        /* bits 0..3: channels kept silent (the player's, not the chip's) */
    uint8_t rest;                        /* the synth's, to save time: bits 0..3: channels that stand still, never heard or asked for */
    float mid;                           /* the synth's: 0.5: a wave swings about 0, so that a note does not start and end with a thump;
                                          * 0: from 0 up, as the chip's (the tunes) */
    float duty;                          /* the synth's, in place of mid for channel 2 with its latch on: how much of the time it is up.
                                          * Two pitches close together make a pulse that widens until it is all of the wave, then starts
                                          * from nothing: about its own middle it is silent there, and does not jump */
    uint8_t follow;                      /* 1: so */
    uint32_t next[4], per[4], again[4];  /* cycles from the block's start to each channel's next tick; between ticks; for the
                                          * low half of a joined pair, to its first tick after the pair's */
    uint32_t at[4];                      /* where the 4, 5, 9, 17-bit registers are at the block's start */
    float phase, k;                      /* the block's start within its first cycle; output samples in a cycle, x 32 */
    float lev[4], acc[4];                /* the level last put out; the output */
    float buf[4][PK_BLOCK + PK_TAPS + 2];
} pokey_t;

void pk_init(void);                      /* the noise tables, once */
void pk_reset(pokey_t *p);               /* silence; what still sounds fades */
/* ticks between a channel's outputs, per; again: see above */
void pk_periods(const uint8_t f[4], uint32_t ctl, uint32_t per[4], uint32_t again[4]);
/* RANDOM's 8 bits so many cycles after the registers were let go; nine: from the 9-bit one */
uint32_t pk_random(uint32_t cycles, int nine);

/* a block: pk_begin; pk_run and pk_write in the order of time, cycles from the block's start; pk_end */
void pk_begin(pokey_t *p, float phase, float samples_per_cycle);
void pk_run(pokey_t *p, uint32_t from, uint32_t to);
void pk_write(pokey_t *p, uint32_t reg, uint32_t val, uint32_t now);
void pk_end(pokey_t *p, uint32_t cycles);
/* n (PK_BLOCK at most) samples of channel c: a square at volume 15 is 1.0 from top to bottom. The middle comes to 0 in 20 ms */
void pk_out(pokey_t *p, uint32_t c, float *o, uint32_t n);
void pk_hush(pokey_t *p, uint32_t c);    /* in place of pk_out, for a channel whose volume has been 0: what is left of it goes */
/* cycles in one wave of channel c as it is set, 0: noise, or nothing with a pitch */
uint32_t pk_wave(const pokey_t *p, uint32_t c);
