/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Does the Vibe FM's engine sound as the FM-1's? Built twice, with -DOLD against colleen/ and without against colleen_vibe/colleen/;
 * both write the same scene (every sound in turn, with its effects, and the built-in tune) as 24-bit numbers: compare.py. */
#include <stdio.h>
#include <stdlib.h>
#include "player.h"
#include "synth.h"
#include "fx.h"
#include "presets.h"
#include "house.h"
#ifndef OLD
#include "rate.h"
#endif

static bus_t bus;
static int32_t out[2u * 64u];
static FILE *f;
static void end(const volatile int16_t *p)
{
#ifdef OLD
    fx_render(&bus, out, 64u, p, 1.0f);
#else
    float l[64], r[64];
    int i;
    fx_render(&bus, l, r, 64u, p, 1.0f);
    for (i = 0; i < 64; i++) {
        out[2 * i] = (int32_t)(l[i] * 8388352.0f);
        out[2 * i + 1] = (int32_t)(r[i] * 8388352.0f);
    }
#endif
    fwrite(out, 1, sizeof out, f);
}

int main(int argc, char **argv)
{
    static const int CHORD[3] = {48, 55, 63};
    double hz = argc > 2 ? atof(argv[2]) : 44117.647;
    int n, b, i, k, sec = (int)(hz / 64.0);
    f = fopen(argv[1], "wb");
#ifndef OLD
    rt_set((float)hz);
#endif
    pl_boot();
    for (n = 0; n < NPRESET; n++) {
        volatile int16_t fx[NFX];
        for (i = 0; i < NSYN; i++)
            sy_set[0][i] = PRESET[n].s[i];
        for (i = 0; i < NFX; i++)
            fx[i] = PRESET[n].fx[i];
        for (b = 0; b < sec * 3 / 2; b++) {
            float x[64] = {0};
            if (b == 0 || b == sec / 2)
                for (i = 0; i < 3; i++)
                    sy_on(0, CHORD[i] + (b ? 12 : 0), 0.8f);
            if (b == sec / 3 || b == sec)
                for (i = 0; i < 3; i++)
                    sy_off(0, CHORD[i] + (b == sec ? 12 : 0));
            bus_clear(&bus, 64u);
            sy_begin();
            for (k = 0; k < SY_PART; k++)
                sy_part((uint32_t)k, x);
            for (i = 0; i < 64; i++)
                bus.l[i] = bus.r[i] = x[i];
            end(fx);
        }
    }
    for (n = 0; n < 2; n++) {            /* the tune, plain and with its channels' effects */
        static volatile int16_t fx[NFX] = {0, 0, 0, 0, 60, 35, 40, 100};
        for (i = 0; n && i < 4; i++)
            for (k = 0; k < NCHP - 1; k++)
                ch_p[i][k] = (int16_t)(k == C_OCT2 ? 1 : 10 + 7 * i + 3 * k);
#ifdef OLD
        pl_load(HOUSE, sizeof HOUSE);
        pl_start(0, 1);
#else
        pl_load(HOUSE, sizeof HOUSE, 0);
        pl.run = 1;
#endif
        for (b = 0; b < sec * 20; b++) {
#ifdef OLD
            pl_pump();
#endif
            bus_clear(&bus, 64u);
            pl_render(&bus, 64u);
            end(fx);
        }
    }
    fclose(f);
    return 0;
}
