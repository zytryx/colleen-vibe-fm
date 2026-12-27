/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See chan.h. One channel at its loudest is about 0.17 of full scale (FULL). */
#include "chan.h"
#include "fastmath.h"

#include "rate.h"
#define RATE rt_hz
#define FULL 0.17f

volatile int16_t ch_p[CH_ALL][NCHP];
volatile uint8_t ch_lite;

typedef struct {
    float a[NCHP], was[NCHP];            /* the settings, 0..1, gliding: at this block's end and at its start */
    float hold, count;                   /* CRUSH: the sample held, and how far to the next */
    float ap[4], back, ph;               /* PHASER */
    float tr;                            /* TREMOLO */
    uint8_t on;
} chan_t;
static chan_t ch[CH_ALL];
static float slow = 0.15f;
void ch_rate(void) { slow = rt_part(0.15f); }

/* a setting that does something by itself (the subs' octave and detune do not) */
static int heard(uint32_t k) { return k != C_OCT2 && k != C_APART; }
/* it is off while the processor is short of time; a part keeps its loudness, its place and its echo */
static int shed(uint32_t c, uint32_t k) { return ch_lite >= 2u && (c < CH_TRK || (k >= C_DRIVE && k <= C_TREM)); }

int ch_begin(uint32_t c)
{
    chan_t *x = &ch[c];
    uint32_t k, any = 0;
    int want = 0;
    for (k = 0; k < NCHP; k++)
        want |= !shed(c, k) && heard(k) && ch_p[c][k] != 0;
    if (!x->on) {
        if (!want)
            return 0;
        x->on = 1;
        x->hold = x->count = x->back = 0.0f;
        for (k = 0; k < 4u; k++)
            x->ap[k] = 0.0f;
        for (k = 0; k < NCHP; k++)
            x->a[k] = 0.0f;
    }
    for (k = 0; k < NCHP; k++) {
        float to = shed(c, k) || (k <= C_SUB2 && ch_lite) || !heard(k) ? 0.0f : 0.01f * (float)ch_p[c][k], d = to - x->a[k];
        x->was[k] = x->a[k];
        x->a[k] = fm_fabsf(d) < 0.001f ? to : x->a[k] + slow * d;
        any |= x->a[k] != 0.0f || x->was[k] != 0.0f;
    }
    if (!any && !want) {
        x->on = 0;
        return 0;
    }
    return 1 | (x->a[C_SUB] > 0.0f || (ch_p[c][C_SUB] && !ch_lite) ? 2 : 0) |
           (x->a[C_SUB2] > 0.0f || (ch_p[c][C_SUB2] && !ch_lite) ? 4 : 0);
}

float ch_low(uint32_t c, uint32_t o)
{
    static const float DOWN[3] = {1.0f, 0.5f, 0.25f};
    float apart = (float)ch_p[c][C_APART] * (0.5f / 1200.0f);                /* half a semitone at most, sub 2 the other way */
    return fm_exp2f(o ? -apart : apart) * DOWN[o ? ch_p[c][C_OCT2] : 1];
}
float ch_sub(uint32_t c, uint32_t o) { return 1.6f * ch[c].a[o ? C_SUB2 : C_SUB]; }    /* low notes sound softer: up to 1.6 */

void ch_run(uint32_t c, const float *in, uint32_t n, bus_t *b, uint32_t at, float scale, float pos)
{
    chan_t *x = &ch[c];
    float inv = 1.0f / (float)n, a[NCHP], da[NCHP], pre, post, every, q, iq, t, g, g1, tri, tr1, p;
    uint32_t i, k;
    int drive = x->a[C_DRIVE] + x->was[C_DRIVE] > 0.0f, crush = x->a[C_CRUSH] + x->was[C_CRUSH] > 0.0f;
    int phase = x->a[C_PHASER] + x->was[C_PHASER] > 0.0f, trem = x->a[C_TREM] + x->was[C_TREM] > 0.0f;
    float *l = b->l + at, *r = b->r + at, *dl = b->dly + at, *rv = b->rev + at, *co = b->cho + at;
    float gl, gr, dgl, dgr;
    for (k = 0; k < NCHP; k++) {
        a[k] = x->was[k];
        da[k] = (x->a[k] - x->was[k]) * inv;
    }
    p = fm_clampf(pos + a[C_PAN], -1.0f, 1.0f);
    gl = scale * fm_minf(1.0f, 1.0f - p);
    gr = scale * fm_minf(1.0f, 1.0f + p);
    p = fm_clampf(pos + x->a[C_PAN], -1.0f, 1.0f);
    dgl = (scale * fm_minf(1.0f, 1.0f - p) - gl) * inv;
    dgr = (scale * fm_minf(1.0f, 1.0f + p) - gr) * inv;

    pre = 1.0f + 45.0f * x->a[C_DRIVE] * x->a[C_DRIVE];
    post = FULL / fm_tanhf(FULL * pre);
    every = (1.0f + 23.0f * x->a[C_CRUSH] * x->a[C_CRUSH]) / rt_x;                    /* 44 kHz down to 1.8 kHz */
    q = FULL * fm_exp2f(5.0f * x->a[C_CRUSH] - 7.0f);                        /* 8 bits down to 3 */
    iq = 1.0f / q;
    /* the phaser's sweep, 200 Hz .. 3 kHz, each channel at another place in it; its coefficient goes in a line over the block */
    x->ph += 0.35f * (float)n / RATE;
    x->ph -= fm_floorf(x->ph);
    t = 3.14159265f / RATE * 200.0f * fm_exp2f(1.95f + 1.95f * fm_sin_turns(x->ph + 0.23f * (float)c));
    t += t * t * t * (1.0f / 3.0f);
    g = (1.0f - t) / (1.0f + t);
    tri = 0.5f + 0.5f * fm_sin_turns(x->tr);
    x->tr += 5.5f * (float)n / RATE;
    x->tr -= fm_floorf(x->tr);
    tr1 = (0.5f + 0.5f * fm_sin_turns(x->tr) - tri) * inv;
    g1 = g;

    for (i = 0; i < n; i++) {
        float y = in[i];
        for (k = 0; k < NCHP; k++)
            a[k] += da[k];
        if (drive)
            y += (fm_tanhf(y * pre) * post - y) * fm_minf(1.0f, 8.0f * a[C_DRIVE]);
        if (crush) {
            x->count += 1.0f;
            if (x->count >= every) {
                x->count -= every;
                x->hold = fm_floorf(y * iq + 0.5f) * q;
            }
            y += (x->hold - y) * fm_minf(1.0f, 8.0f * a[C_CRUSH]);
        }
        if (phase) {
            float s = y + 0.5f * a[C_PHASER] * x->back;
            for (k = 0; k < 4u; k++) {
                float o = x->ap[k] - g1 * s;
                x->ap[k] = fm_flush(s + g1 * o);
                s = o;
            }
            x->back = s;
            y += (s - y) * 0.5f * a[C_PHASER];
        }
        if (trem) {
            y *= 1.0f - a[C_TREM] * tri;
            tri += tr1;
        }
        y *= 1.0f + a[C_LEVEL];
        gl += dgl;
        gr += dgr;
        {
            float dry = y * (1.0f - 0.25f * a[C_CHORUS]);
            l[i] += dry * gl;
            r[i] += dry * gr;
        }
        co[i] += y * scale * a[C_CHORUS];
        dl[i] += y * scale * a[C_DELAY];
        rv[i] += y * scale * a[C_REVERB];
    }
    b->dly_amt = fm_maxf(b->dly_amt, x->a[C_DELAY]);
    b->rev_amt = fm_maxf(b->rev_amt, x->a[C_REVERB]);
    b->cho_amt = fm_maxf(b->cho_amt, x->a[C_CHORUS]);
}
