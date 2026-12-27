/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A .sap file played: the Atari's code (sap.c) and the chip (pokey.c), both in the audio flow, the Atari never further ahead
 * than one call of its player. A tune has one POKEY or two, left and right. Each of its channels can go through chan.c's effects.
 *
 * There are two Atari: the audio plays one while the control flow loads a tune into the other and hands it over (pl.put); the
 * audio takes it at its next block and says so (pl.got). Nobody waits. */
#pragma once
#include <stdint.h>
#include "pokey.h"
#include "sap.h"
#include "chan.h"

#define PL_CHIPS 2u
enum { PL_OK = 0, PL_BAD = -1 };         /* PL_BAD: not a tune this can play */

typedef struct {
    /* the audio's; the screen reads them */
    pokey_t pk[PL_CHIPS];
    volatile uint32_t now;               /* the chip's time, cycles since the song's start */
    volatile uint32_t got;
    /* the control flow's */
    volatile uint32_t put;               /* tunes handed over so far */
    volatile uint8_t run, wide, mute;    /* run: 0 paused; wide: one POKEY's channels spread over left and right; mute: 8 channels */
    uint8_t n, loaded;                   /* the chips the tune has */
    uint32_t song, clock;                /* from 1; the chip's cycles in a second */
    sap_info_t in;
} player_t;
extern player_t pl;

/* control flow */
void pl_boot(void);                      /* once, first */
int pl_free(void);                       /* the last tune was taken: the next can be loaded */
int pl_load(const uint8_t *file, uint32_t n, uint32_t song);     /* pl_free only. song from 1, 0: the file's first. Ready at its start */
uint32_t pl_secs(void);
/* audio */
void pl_render(bus_t *b, uint32_t n);    /* n frames added */
