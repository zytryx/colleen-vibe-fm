/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See fx.h. The reverb is TANGLE's. */
#include "fx.h"
#include "fastmath.h"
#include "rate.h"

#define RATE rt_hz
#define CH_N 4096u                       /* (all of them long enough for 192 kHz) */
static float ch_buf[CH_N];
#define DL_N 262144u
static int16_t dl_buf[DL_N];   /* one line, read at TIME for the left ear and at twice that for the right */
#define DL_ONE 16384.0f
#define RV_N 16384u
#define AP_N 2048u
static float rv_buf[4][RV_N], ap_buf[4][AP_N];
static uint32_t RV_LEN[4] = {1433, 1867, 2371, 3119}, AP_LEN[4] = {142, 379, 107, 277};
static uint32_t w;                       /* every line's write place */
static float rv_lp[4], lp[2], ch_ph, dl_t = 8000.0f, now_gain, amt[4], rv_md = 8.0f, rv_ph;
static float dl_wet, rv_wet;              /* how much of the two is heard: the delay by its largest amount, the reverb all or none */
static uint8_t on[4];
static float one = 1.0f, c2 = 0.002f, c3 = 0.0003f, c4 = 0.004f, c10 = 0.01f, damp = 0.6f;     /* lengths; how fast things follow */
static uint32_t dl_all = DL_N, ch_all = CH_N;          /* what of the lines is ever read */
void fx_rate(void)
{
    static const uint16_t RV[4] = {1433, 1867, 2371, 3119}, AP[4] = {142, 379, 107, 277};
    uint32_t k;
    one = 1.0f / rt_x;
    for (k = 0; k < 4u; k++) {
        RV_LEN[k] = (uint32_t)((float)RV[k] * one + 0.5f);
        AP_LEN[k] = (uint32_t)((float)AP[k] * one + 0.5f);
    }
    c2 = rt_part(0.002f), c3 = rt_part(0.0003f), c4 = rt_part(0.004f), c10 = rt_part(0.01f), damp = rt_part(0.6f);
    dl_t = 8000.0f * one;
    dl_all = (uint32_t)(33000.0f * one) + 4u;
    dl_all = dl_all > DL_N ? DL_N : dl_all;
    ch_all = (uint32_t)(500.0f * one) + 4u;
}

static float allpass(int k, float x)
{
    float d = ap_buf[k][(w - AP_LEN[k]) & (AP_N - 1u)], y = d - 0.6f * x;
    ap_buf[k][w & (AP_N - 1u)] = x + 0.6f * y;
    return y;
}

static inline float ch_tap(float t)
{
    uint32_t k = (uint32_t)t;
    float f = t - (float)k, a = ch_buf[(w - k) & (CH_N - 1u)];
    return a + (ch_buf[(w - k - 1u) & (CH_N - 1u)] - a) * f;
}

static inline float dl_tap(float t)
{
    uint32_t k = (uint32_t)t;
    float f = t - (float)k, a = (float)dl_buf[(w - k) & (DL_N - 1u)];
    return (a + ((float)dl_buf[(w - k - 1u) & (DL_N - 1u)] - a) * f) * (1.0f / DL_ONE);
}

static inline float limit(float x)       /* as it is up to 0.85, then rounder and never over 1 */
{
    float a = fm_fabsf(x);
    if (a <= 0.85f)
        return x;
    a = 0.85f + 0.15f * fm_tanhf((a - 0.85f) * (1.0f / 0.15f));
    return x < 0.0f ? -a : a;
}

/* an effect turned up from 0 starts empty, not with what it held when it was turned down */
static void wake(int k, int want)
{
    uint32_t i, j;
    if (want && !on[k]) {
        if (k == FX_CHORUS)
            for (i = 0; i <= ch_all; i++)
                ch_buf[(w - i) & (CH_N - 1u)] = 0.0f;
        else if (k == FX_DELAY)
            for (i = 0; i <= dl_all; i++)
                dl_buf[(w - i) & (DL_N - 1u)] = 0;
        else if (k == FX_REVERB)
            for (j = 0; j < 4u; j++) {
                rv_lp[j] = 0.0f;
                for (i = 0; i <= RV_LEN[3]; i++)
                    rv_buf[j][(w - i) & (RV_N - 1u)] = 0.0f;
                for (i = 0; i <= AP_LEN[1]; i++)
                    ap_buf[j][(w - i) & (AP_N - 1u)] = 0.0f;
            }
    }
    on[k] = (uint8_t)want;
}

void bus_clear(bus_t *b, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        b->l[i] = b->r[i] = b->dly[i] = b->rev[i] = b->cho[i] = 0.0f;
    b->dly_amt = b->rev_amt = b->cho_amt = 0.0f;
}

static inline float driven(float x, float pre, float post)
{
    return x + (fm_tanhf(x * pre) * post - x) * fm_minf(1.0f, 10.0f * amt[FX_DRIVE]);
}

void fx_render(const bus_t *in, float *ol, float *or, uint32_t n, const volatile int16_t *p, float gain)
{
    float drive = 0.01f * (float)p[FX_DRIVE], pre = 1.0f + 15.0f * drive * drive, post = 0.5f / fm_tanhf(0.5f * pre);
    float fb = 0.009f * (float)p[FX_REPEAT], time = (1764.0f + 145.0f * (float)p[FX_TIME]) * one;   /* 40 .. 369 ms */
    float rt = 0.4f * fm_exp2f(0.046f * (float)p[FX_ROOM]), g[4], cl = 0.0f, cr = 0.0f, mod;   /* 0.4 .. 10 s */
    float tone = p[FX_TONE] >= 100 ? 1.0f : 1.0f - fm_expf(-6.2831853f * 300.0f * fm_exp2f(0.06f * (float)p[FX_TONE]) / RATE);
    float dl_to = fm_maxf(0.01f * (float)p[FX_DELAY], in->dly_amt), rv_to = p[FX_REVERB] > 0 || in->rev_amt > 0.0f ? 1.0f : 0.0f;
    uint32_t i, k;
    for (k = 0; k < 4u; k++) {
        wake((int)k, k == FX_DELAY ? dl_to > 0.0f || dl_wet > 0.0005f : k == FX_REVERB ? rv_to > 0.0f || rv_wet > 0.0005f
                                   : p[k] > 0 || amt[k] > 0.0005f || (k == FX_CHORUS && in->cho_amt > 0.0005f));
        g[k] = fm_exp2f(-9.96578428f * (float)RV_LEN[k] / (RATE * rt));
    }
    rv_ph += 0.37f * (float)n / RATE;
    rv_ph -= fm_floorf(rv_ph);
    mod = 8.0f + 7.0f * fm_sin_turns(rv_ph);
    for (i = 0; i < n; i++) {
        float x, l = in->l[i], r = in->r[i];
        for (k = 0; k < 4u; k++)         /* the amounts glide: no steps in the sound */
            amt[k] += (0.01f * (float)p[k] - amt[k]) * c2;
        if (on[FX_DRIVE]) {
            float both = l == r;
            l = driven(l, pre, post);
            r = both ? l : driven(r, pre, post);
        }
        x = 0.5f * (l + r);
        if (on[FX_CHORUS]) {             /* two readers, one going nearer while the other goes away */
            if (!(i & 15u)) {
                float s;
                ch_ph += 16.0f * 0.6f / RATE;
                ch_ph -= fm_floorf(ch_ph);
                s = 130.0f * one * fm_sin_turns(ch_ph);
                cl = 350.0f * one + s;
                cr = 350.0f * one - s;
            }
            ch_buf[w & (CH_N - 1u)] = x * amt[FX_CHORUS] + in->cho[i];
            {
                float s = (float)(i & 15u) * (130.0f * one * 6.2831853f * 0.6f / RATE) * fm_sin_turns(ch_ph + 0.25f), a = amt[FX_CHORUS];
                l += 0.75f * ch_tap(cl + s) - 0.25f * a * l;
                r += 0.75f * ch_tap(cr - s) - 0.25f * a * r;
            }
        }
        if (on[FX_DELAY]) {
            float a, b, y;
            dl_wet += (dl_to - dl_wet) * c2;
            dl_t += (time - dl_t) * c3;
            a = dl_tap(dl_t);
            b = dl_tap(2.0f * dl_t);
            y = (0.9f * (x * amt[FX_DELAY] + in->dly[i]) / (fm_maxf(dl_wet, dl_to) + 1e-5f) + fb * b) * DL_ONE;
            y = y > 32767.0f ? 32767.0f : y < -32768.0f ? -32768.0f : y;
            dl_buf[w & (DL_N - 1u)] = (int16_t)y;
            l += dl_wet * a;
            r += dl_wet * b;
        }
        if (on[FX_REVERB]) {
            float d[4], s = 0.45f * amt[FX_REVERB], u = 0.45f * in->rev[i], il, ir;
            uint32_t at = w & (RV_N - 1u);
            rv_md += (mod - rv_md) * c10;
            for (k = 0; k < 4u; k++) {
                float y = rv_buf[k][(w - RV_LEN[k]) & (RV_N - 1u)];
                if (k < 2u) {            /* two of the lines read at a slowly moving place: the tail does not ring */
                    float m = k ? 16.0f - rv_md : rv_md, f;
                    uint32_t j = (uint32_t)m;
                    f = m - (float)j;
                    y = rv_buf[k][(w - RV_LEN[k] + j) & (RV_N - 1u)];
                    y += (rv_buf[k][(w - RV_LEN[k] + j + 1u) & (RV_N - 1u)] - y) * f;
                }
                rv_lp[k] = fm_flush(rv_lp[k] + (y - rv_lp[k]) * damp);
                d[k] = rv_lp[k] * g[k];
            }
            il = allpass(1, allpass(0, l * s + u));
            ir = allpass(3, allpass(2, r * s + u));
            rv_buf[0][at] = il + 0.5f * (d[0] + d[1] + d[2] + d[3]);
            rv_buf[1][at] = ir + 0.5f * (d[0] - d[1] + d[2] - d[3]);
            rv_buf[2][at] = il + 0.5f * (d[0] + d[1] - d[2] - d[3]);
            rv_buf[3][at] = ir + 0.5f * (d[0] - d[1] - d[2] + d[3]);
            rv_wet += (rv_to - rv_wet) * c2;
            l += rv_wet * (d[0] + d[2]);
            r += rv_wet * (d[1] + d[3]);
        }
        w++;
        if (tone < 1.0f) {
            l = lp[0] = fm_flush(lp[0] + (l - lp[0]) * tone);
            r = lp[1] = fm_flush(lp[1] + (r - lp[1]) * tone);
        } else {
            lp[0] = l;
            lp[1] = r;
        }
        now_gain += (gain - now_gain) * c4;
        ol[i] = limit(l) * now_gain;
        or[i] = limit(r) * now_gain;
    }
}
