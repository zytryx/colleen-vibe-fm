/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See pokey.h. A unit of its own at -O2. */
#include "pokey.h"
#include "pokey_tables.h"                /* generated: tools/gen_tables.py */
#include "rate.h"

#define N9 511u
#define N17 131071u
static float leak = 0.99886f;            /* 8 Hz: the capacitor after the chip */
void pk_rate(void) { leak = 1.0f - rt_part(1.0f - 0.99886f); }
static uint8_t r9[N9 / 8u + 2u];
static uint32_t r17[N17 / 32u + 2u];

static inline uint32_t bit17(uint32_t i) { return r17[i >> 5] >> (i & 31u) & 1u; }
static inline uint32_t bit9(uint32_t i) { return (uint32_t)r9[i >> 3] >> (i & 7u) & 1u; }

void pk_init(void)
{
    uint32_t i, s = 0x1FFu;
    for (i = 0; i < sizeof r9; i++)
        r9[i] = 0;
    for (i = 0; i < N9; i++) {
        r9[i >> 3] |= (uint8_t)((s & 1u) << (i & 7u));
        s = s >> 1 | ((s ^ s >> 5) & 1u) << 8;
    }
    for (i = 0; i < N17 / 32u + 2u; i++)
        r17[i] = 0;
    for (i = 0, s = 0x1FFFFu; i < N17; i++) {
        r17[i >> 5] |= (s & 1u) << (i & 31u);
        s = s >> 1 | ((s ^ s >> 5) & 1u) << 16;
    }
}

uint32_t pk_random(uint32_t cycles, int nine)
{
    uint32_t i, v = 0;
    for (i = 0; i < 8u; i++)
        v |= (nine ? bit9((cycles + i) % N9) : bit17((cycles % N17 + i) % N17)) << i;
    return v;
}

void pk_periods(const uint8_t f[4], uint32_t ctl, uint32_t per[4], uint32_t again[4])
{
    uint32_t div = ctl & 1u ? 114u : 28u, i;
    for (i = 0; i < 4u; i += 2u) {
        uint32_t lo = f[i], hi = f[i + 1u], fast = ctl & (i ? 0x20u : 0x40u);
        if (ctl & (i ? 0x08u : 0x10u)) {
            per[i] = fast ? 256u : 256u * div;
            again[i] = fast ? lo + 7u : div * (lo + 1u);
            per[i + 1u] = fast ? (hi << 8) + lo + 7u : div * ((hi << 8) + lo + 1u);
        } else {
            per[i] = fast ? lo + 4u : div * (lo + 1u);
            again[i] = 0;
            per[i + 1u] = div * (hi + 1u);
        }
        again[i + 1u] = 0;
    }
}

void pk_reset(pokey_t *p)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        p->f[i] = p->c[i] = p->out[i] = 0;
        p->at[i] = 0;
    }
    p->latch[0] = p->latch[1] = 0;
    p->ctl = p->rest = 0;
    p->mid = p->duty = 0.0f;
    p->follow = 0;
    p->sk = 3;
    pk_periods(p->f, 0, p->per, p->again);
    for (i = 0; i < 4u; i++)
        p->next[i] = p->per[i];
}

/* an edge: channel c's level goes to v at cycle t */
static void edge(pokey_t *p, uint32_t c, uint32_t t, float v)
{
    float d = v - p->lev[c], *b;
    const float *k;
    uint32_t at, i;
    if (d == 0.0f)
        return;
    p->lev[c] = v;
    at = (uint32_t)(((float)t - p->phase) * p->k + 32.0f);           /* (32: a sample later, so that it is never below 0) */
    b = &p->buf[c][at >> 5];
    k = PK_KERNEL[at & 31u];
    for (i = 0; i < PK_TAPS; i++)
        b[i] += d * k[i];
}

/* a tone too high to hear and to put out: its middle, as an ear and a loudspeaker make of it */
static int beyond(const pokey_t *p, uint32_t c)
{
    return (p->c[c] & 0x20u) && (p->c[c] & 0x80u) && p->per[c] < 40u && !(c < 2u && (p->ctl & (c ? 2u : 4u)));
}

static float level(const pokey_t *p, uint32_t c)
{
    uint32_t v = p->c[c] & 15u;
    float mid = c == 1u && p->follow ? p->duty : p->mid;
    if (!v || (p->mute >> c & 1u))
        return 0.0f;
    if (p->c[c] & 0x10u)
        return (float)v * (1.0f / 15.0f);
    if (beyond(p, c))
        return (float)v * (1.0f / 15.0f) * (0.5f - mid);
    return (p->out[c] ^ (c < 2u ? p->latch[c] : 0u)) & 1u ? (float)v * (1.0f / 15.0f) * (1.0f - mid) : (float)v * (-1.0f / 15.0f) * mid;
}

/* the flip-flop after a tick at cycle t */
static inline uint32_t tick(const pokey_t *p, uint32_t c, uint32_t t, uint32_t out)
{
    uint32_t k = p->c[c];
    t += 3u - c;                         /* the channels see the registers one cycle after another */
    if (!(k & 0x80u) && !(PK_R5 >> (p->at[1] + t) % 31u & 1u))
        return out;
    if (k & 0x20u)
        return out ^ 1u;
    if (k & 0x40u)
        return PK_R4 >> (p->at[0] + t) % 15u & 1u;
    if (p->ctl & 0x80u)
        return bit9((p->at[2] + t) % N9);
    t += p->at[3];
    return bit17(t >= N17 ? t - N17 : t);
}

void pk_run(pokey_t *p, uint32_t from, uint32_t to)
{
    uint32_t c, was[4];
    (void)from;
    for (c = 0; c < 4u; c++)
        was[c] = p->next[c];
    for (c = 0; c < 4u; c++) {
        uint32_t t = was[c], per = p->per[c], out = p->out[c], low = p->again[c], filt = c < 2u && (p->ctl & (c ? 2u : 4u));
        int silent;
        if (p->rest >> c & 1u)
            continue;
        silent = !(p->c[c] & 15u) || (p->c[c] & 0x10u) || (p->mute >> c & 1u);
        if (!low && !filt && (silent || beyond(p, c))) {             /* nothing to hear of its ticks: only where they are */
            if (t < to) {
                uint32_t n = (to - 1u - t) / per + 1u;
                t += n * per;
                p->out[c] = (uint8_t)(p->c[c] & 0x20u ? out ^ (n & 1u) : tick(p, c, t - per, out));
                p->next[c] = t;
            }
            continue;
        }
        if (!low && !filt) {
            float v = (float)(p->c[c] & 15u) * (1.0f / 15.0f), up = v * (1.0f - p->mid), down = -v * p->mid;
            for (; t < to; t += per) {
                uint32_t o = tick(p, c, t, out);
                if (o != out) {
                    out = o;
                    edge(p, c, t, o ? up : down);
                }
            }
        } else {                         /* with the pair it is in, or the channel that clocks its latch */
            uint32_t pt = low ? was[c + 1u] : 0xFFFFFFFFu, ft = filt ? was[c + 2u] : 0xFFFFFFFFu;
            float one = 1.0f / (float)per;
            for (;;) {
                uint32_t m = t < pt ? t : pt;
                m = ft < m ? ft : m;
                if (m >= to)
                    break;
                if (m == ft) {
                    p->latch[c] = (uint8_t)out;
                    ft += p->per[c + 2u];
                }
                if (m == t) {
                    out = tick(p, c, t, out);
                    t += per;
                    if (p->follow && filt) {         /* up from here to the latch's next tick */
                        float d = (float)(ft - m) * one;
                        p->duty = d > 1.0f ? 1.0f : d;
                    }
                }
                if (m == pt) {
                    t = m + low;
                    pt += p->per[c + 1u];
                }
                p->out[c] = (uint8_t)out;
                edge(p, c, m, level(p, c));
            }
        }
        p->out[c] = (uint8_t)out;
        p->next[c] = t;
    }
}

void pk_begin(pokey_t *p, float phase, float samples_per_cycle)
{
    uint32_t c;
    p->phase = phase;
    p->k = 32.0f * samples_per_cycle;
    for (c = 0; c < 4u; c++)
        edge(p, c, 0, level(p, c));      /* muted, or started again */
}

void pk_write(pokey_t *p, uint32_t reg, uint32_t val, uint32_t now)
{
    uint32_t c;
    if (reg < 8u) {
        c = reg >> 1;
        if (reg & 1u) {
            p->c[c] = (uint8_t)val;
            edge(p, c, now, level(p, c));
        } else {
            p->f[c] = (uint8_t)val;
            pk_periods(p->f, p->ctl, p->per, p->again);
        }
    } else if (reg == PK_CTL && p->ctl != (uint8_t)val) {
        p->ctl = (uint8_t)val;
        pk_periods(p->f, p->ctl, p->per, p->again);
        for (c = 0; c < 4u; c++) {
            if (p->next[c] > now + p->per[c])        /* it was counting something slower */
                p->next[c] = now + p->per[c];
            if (c < 2u && !(val & (c ? 2u : 4u)))
                p->latch[c] = 0;
            edge(p, c, now, level(p, c));
        }
    } else if (reg == PK_STIMER) {
        for (c = 0; c < 4u; c++)
            p->next[c] = now + (p->again[c] ? p->again[c] : p->per[c]);
    } else if (reg == PK_SKCTL) {
        static const uint32_t N[4] = {15u, 31u, N9, N17};
        if (!(p->sk & 3u) && (val & 3u))             /* the registers, held at their start, let go */
            for (c = 0; c < 4u; c++)
                p->at[c] = N[c] - now % N[c];
        p->sk = (uint8_t)val;
    }
}

void pk_end(pokey_t *p, uint32_t cycles)
{
    static const uint32_t N[4] = {15u, 31u, N9, N17};
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        p->next[c] -= cycles;
        p->at[c] = (p->at[c] + cycles) % N[c];
    }
}

void pk_out(pokey_t *p, uint32_t c, float *o, uint32_t n)
{
    float a = p->acc[c], *b = p->buf[c];
    uint32_t i;
    for (i = 0; i < n; i++) {
        a = a * leak + b[i];
        o[i] = a;
    }
    p->acc[c] = a < 1e-9f && a > -1e-9f ? 0.0f : a;
    for (i = 0; i < PK_TAPS + 2u; i++)
        b[i] = b[i + n];
    for (; i < PK_BLOCK + PK_TAPS + 2u; i++)
        b[i] = 0.0f;
}

void pk_hush(pokey_t *p, uint32_t c)
{
    uint32_t i;
    p->acc[c] = 0.0f;
    for (i = 0; i < PK_TAPS + 2u; i++)
        p->buf[c][i] = 0.0f;
}

uint32_t pk_wave(const pokey_t *p, uint32_t c)
{
    uint32_t k = p->c[c], per = p->per[c], n;
    if (!(k & 15u) || (k & 0x10u) || p->again[c])
        return 0;
    if (!(k & 0x80u))                    /* through the 5-bit register: its 31 steps let 15 turns through, so twice round */
        return k & 0x60u && per % 31u ? per * (k & 0x20u ? 62u : 31u) : 0u;
    if (k & 0x20u)
        return 2u * per;
    if (k & 0x40u) {                     /* the 4-bit one read at every per-th step */
        n = (per % 3u ? 3u : 1u) * (per % 5u ? 5u : 1u);
        return n == 1u ? 0u : per * n;
    }
    return 0;
}
