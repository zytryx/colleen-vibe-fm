/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A .sap file: an Atari 8-bit tune, a few lines of text and then the program that plays it. The program runs here on an
 * emulated 6502 (cpu/cpu6510.h, by Joakim Eriksson) with what such programs need of an Atari around it: 64 KB of RAM,
 * POKEY's timers and RANDOM, the line counter, WSYNC, the cycles ANTIC takes for refresh. Its POKEY writes are reported with
 * their cycle.
 * Types B, C, D, S and R, one POKEY or two (STEREO), PAL and NTSC, FASTPLAY. Not: COVOX. */
#pragma once
#include <stdint.h>

typedef struct {
    char name[34], author[34], date[34]; /* the first 33 letters */
    uint8_t type, songs, first;          /* 'B' ...; the default song, from 1 */
    uint8_t stereo, ntsc;
    uint16_t lines;                      /* between two calls of the player: 312 are a PAL frame */
    int32_t init, player, music;         /* -1: none */
} sap_info_t;

/* the text at a file's start -> where the program begins, 0: not a tune this can play */
uint32_t sap_head(const uint8_t *b, uint32_t n, sap_info_t *in);

/* a POKEY write: cycle from this call's start; reg 0..15, | 16 the second chip */
typedef void (*sap_write_fn)(uint32_t cycle, uint32_t reg, uint32_t val);
typedef struct psid sap_t;
uint32_t sap_size(void);
int sap_load(sap_t *p, const uint8_t *b, uint32_t n, sap_write_fn wr);      /* 0: good */
const sap_info_t *sap_info(const sap_t *p);
void sap_init(sap_t *p, uint32_t song);  /* after each sap_load, once; song from 1 */
uint32_t sap_play(sap_t *p);             /* on to the next call of the player -> the cycles that is */
