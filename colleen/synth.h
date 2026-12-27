/* SPDX-License-Identifier: GPL-3.0-or-later */
/* POKEY as an instrument in four parts, each with a sound of its own; they share eight voices, each a whole POKEY (pokey.c). Its channels 1 and 2 are joined for
 * the note, 3 and 4 for a second oscillator, which can also clock the note's high-pass latch, POKEY's own filter. Two clean
 * sub oscillators and a filter POKEY never had come after it.
 * Everything here runs in the audio interrupt, but sy_set, sy_edit, sy_voices, sy_nosub and sy_kill, which the main loop sets. */
#pragma once
#include <stdint.h>
#include "osc.h"

enum { S_WAVE, S_OSC2, S_STEP, S_FINE,            /* the second oscillator: level, semitones from the first, detune */
       S_ATT, S_DEC, S_SUS, S_REL, S_CUT, S_RES, S_FILT, S_SWEEP,
       S_RATE, S_VIB, S_WAH, S_FALL, S_ARP, S_SPEED, S_GLIDE, S_MODE,
       S_SUB, S_SHAPE, S_BELOW, S_APART,          /* sub 1: its level, wave, octaves; the detune: sub 1 by it, sub 2 the other way */
       S_SUB2, S_SHAPE2, S_BELOW2, S_TUNE,        /* sub 2; how finely the chip is tuned */
       S_STEPS, NSYN };                           /* the loudness: 0 smooth, 1 in the chip's 16 steps */
enum { W_PURE, W_BUZZ, W_BASS, W_REED, W_RASP, W_DIRT, W_NOISE, NWAVE };
enum { M_POLY, M_MONO, M_UNISON, M_KIT, NMODE };
enum { F_OFF, F_LOW, F_BAND, F_HIGH, F_POKEY, NFILT };
enum { ARP_OFF, ARP_CHORD, ARP_UP, ARP_DOWN, ARP_UPDN, ARP_RANDOM, NARP };
enum { T_16BIT, T_64K, T_15K, NTUNE };            /* 16-bit dividers, or 8 bits after the 64 or the 15 kHz clock: out of tune higher up */
#define SY_VOX 8
#define SY_PART 4
#define SY_DRUMS 12                       /* M_KIT: a drum on each key of an octave, their sounds synth.c's; of the part's settings
                                          * DECAY and CUTOFF count, 50 as they are */

extern volatile int16_t sy_set[SY_PART][NSYN];
extern volatile uint8_t sy_edit;         /* the part at the panel, the one that bends */
#define sy_p sy_set[sy_edit]
extern volatile uint8_t sy_voices;       /* POLY's voices: 8, or 4 */
extern volatile uint8_t sy_nosub;        /* the processor is short of time: no sub oscillators */
extern volatile uint8_t sy_again[SY_PART];           /* 1: the part has another sound: the keys held start anew with it */
extern volatile uint8_t sy_kill;         /* silence at once */
extern volatile uint8_t sy_note[SY_VOX]; /* what each voice plays, for the screen; 0: nothing */
extern volatile uint8_t sy_level[SY_VOX];            /* and how loud, 0..255 */
extern volatile uint8_t sy_of[SY_VOX];   /* and for which part */
extern float sy_bend, sy_mod;            /* semitones; 0..1, more vibrato */

void sy_on(uint32_t part, int note, float velocity);  /* 0..1 */
void sy_off(uint32_t part, int note);
void sy_pedal(uint32_t part, int down);
void sy_all_off(uint32_t part);
/* a block of 64 frames: sy_begin once (the arpeggios and LFOs, and which voice is whose), then sy_part for each part, in any order
 * and on either core: a part's voices are its own until the next sy_begin, sy_on or sy_off. It is added to out */
#define SY_BLOCK 64u
void sy_begin(void);
void sy_part(uint32_t part, float *out);
uint32_t sy_cost(uint32_t part);         /* about how much work it is now; 0: it rests */
void sy_render(float *out, uint32_t stride, uint32_t n);          /* all of it, part p at out + p * stride; n: whole blocks */
