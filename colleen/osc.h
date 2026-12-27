/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sub oscillators' waves, -1..1, their corners rounded off so that they do not ring against the sample rate. */
#pragma once
#include <stdint.h>
enum { SW_SQUARE, SW_SAW, SW_TRI, NSHAPE };

/* n samples added to o, at a level that goes from g to g + n dg; d: waves in a sample, below 0.5 */
static inline void osc_add(float *o, uint32_t n, float *phase, float d, int shape, float g, float dg)
{
    float ph = *phase;
    uint32_t i;
    if (shape == SW_TRI) {
        for (i = 0; i < n; i++) {
            ph += d;
            ph = ph >= 1.0f ? ph - 1.0f : ph;
            g += dg;
            o[i] += g * (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph);
        }
    } else {                             /* a step where the phase comes round; the square's, twice as often, up and down */
        int sq = shape == SW_SQUARE;
        float s = sq && ph >= 0.5f ? -1.0f : 1.0f, inv;
        if (sq) {
            ph = s < 0.0f ? 2.0f * ph - 1.0f : 2.0f * ph;
            d += d;
        }
        d = d > 0.98f ? 0.98f : d;
        inv = 1.0f / d;
        for (i = 0; i < n; i++) {
            float y, c = 0.0f;
            ph += d;
            if (ph >= 1.0f) {
                ph -= 1.0f;
                s = -s;
            }
            if (ph < d) {
                c = ph * inv - 1.0f;     /* just after it */
                c = -c * c;
            } else if (ph > 1.0f - d) {
                c = (ph - 1.0f) * inv + 1.0f;                /* just before */
                c = c * c;
            }
            y = sq ? s * (c < 0.0f ? 1.0f + c : 1.0f - c) : 2.0f * ph - 1.0f - c;
            g += dg;
            o[i] += g * y;
        }
        if (sq)
            ph = s < 0.0f ? 0.5f * ph + 0.5f : 0.5f * ph;
    }
    *phase = ph;
}
