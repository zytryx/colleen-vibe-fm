/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See player.h. */
#include "player.h"
#include "osc.h"
#include "rate.h"
#include "cpu/string.h"

#define RELEASE() __atomic_thread_fence(__ATOMIC_RELEASE)
#define ACQUIRE() __atomic_thread_fence(__ATOMIC_ACQUIRE)
#define VOICE 0.30f                      /* a channel at its loudest, top to bottom */
#define NEV 4096u
#define EV_ROOM 1400u                    /* more than one call of a tune that plays samples writes */

player_t pl;
typedef struct { uint32_t cyc, rv; } ev_t;           /* rv: register, value << 8 */
typedef struct {
    uint64_t atari[66000 / 8];           /* sap_t: the Atari's 64 KB and its state */
    ev_t evq[NEV];
    uint32_t ev_w, ev_r, gen, cps, n;    /* gen: the cycle the Atari has come to; n: chips */
} deck_t;
static deck_t deck[2];
#define A(d) ((sap_t *)(void *)(d)->atari)

static deck_t *cur;                      /* the audio's */
static uint32_t frac;
static float sub_ph[CH_N][2], sub_v[CH_N];           /* the sub oscillators; the loudness they follow */

static void put_ev(deck_t *d, uint32_t cycle, uint32_t reg, uint32_t val)
{
    if (d->ev_w - d->ev_r >= NEV)
        return;
    d->evq[d->ev_w % NEV].cyc = d->gen + cycle;
    d->evq[d->ev_w % NEV].rv = reg | val << 8;
    d->ev_w++;
}
static void write0(uint32_t cycle, uint32_t reg, uint32_t val) { put_ev(&deck[0], cycle, reg, val); }
static void write1(uint32_t cycle, uint32_t reg, uint32_t val) { put_ev(&deck[1], cycle, reg, val); }

/* ------------------------------------------------------------- control --- */
void pl_boot(void)
{
    uint32_t i;
    pk_init();
    for (i = 0; i < PL_CHIPS; i++)
        pk_reset(&pl.pk[i]);
    pl.n = 1;
    pl.clock = PK_PAL;
}

int pl_free(void) { return pl.got == pl.put; }

int pl_load(const uint8_t *b, uint32_t n, uint32_t song)
{
    uint32_t next = pl.put + 1u;
    deck_t *d = &deck[next & 1u];
    ACQUIRE();
    if (sap_size() > sizeof d->atari || sap_load(A(d), b, n, next & 1u ? write1 : write0))
        return PL_BAD;
    pl.in = *sap_info(A(d));
    if (!song || song > pl.in.songs)
        song = pl.in.first;
    d->ev_w = d->ev_r = d->gen = 0;
    d->n = pl.in.stereo ? 2u : 1u;
    d->cps = pl.in.ntsc ? rt_ntsc : rt_pal;
    sap_init(A(d), song);
    pl.n = (uint8_t)d->n;
    pl.clock = pl.in.ntsc ? PK_NTSC : PK_PAL;
    pl.song = song;
    pl.loaded = 1;
    RELEASE();
    pl.put = next;
    return PL_OK;
}

uint32_t pl_secs(void) { return pl_free() ? pl.now / pl.clock : 0u; }

/* --------------------------------------------------------------- audio --- */
static void block(bus_t *b, uint32_t at, uint32_t n)
{
    static const float WIDE[4] = {-0.6f, 0.6f, -0.3f, 0.3f};
    static uint32_t chips = 1;           /* (stopped, the last tune's go on fading, whatever was loaded since) */
    static float o[PK_BLOCK];
    deck_t *d = cur;
    uint32_t i, c, k, j, now = pl.now, run = pl.run && d, cps = d ? d->cps : rt_pal, len = 0, seen[PL_CHIPS] = {0, 0}, wide = pl.wide;
    float scale;
    for (c = 0; c < PL_CHIPS; c++)
        pl.pk[c].mute = (uint8_t)(pl.mute >> (4u * c) & 15u);
    if (run) {
        uint32_t all = frac + n * cps;   /* 64 x 5.3 M at most: below 2^32 */
        chips = d->n;
        len = all >> 16;
        while ((int32_t)(d->gen - now) < (int32_t)len && d->ev_w - d->ev_r < NEV - EV_ROOM)
            d->gen += sap_play(A(d));
        for (c = 0; c < chips; c++)
            pk_begin(&pl.pk[c], (float)frac * (1.0f / 65536.0f), 65536.0f / (float)cps);
        for (; d->ev_r != d->ev_w; d->ev_r++) {
            const ev_t *e = &d->evq[d->ev_r % NEV];
            int32_t to = (int32_t)(e->cyc - now);
            uint32_t reg = e->rv & 31u;
            if (to >= (int32_t)len)
                break;
            c = reg >> 4;
            if (c >= chips)
                continue;
            if (to > (int32_t)seen[c]) {
                pk_run(&pl.pk[c], seen[c], (uint32_t)to);
                seen[c] = (uint32_t)to;
            }
            pk_write(&pl.pk[c], reg & 15u, e->rv >> 8, seen[c]);
        }
        for (c = 0; c < chips; c++) {
            pk_run(&pl.pk[c], seen[c], len);
            pk_end(&pl.pk[c], len);
        }
        frac = all & 0xffffu;
    }
    scale = chips > 1u ? 0.75f : 1.0f;
    for (k = 0; k < 4u * chips; k++) {
        pokey_t *p = &pl.pk[k >> 2];
        float pos = chips > 1u ? (k < 4u ? -0.75f : 0.75f) : wide ? WIDE[k] : 0.0f;
        uint32_t how = (uint32_t)ch_begin(k);
        c = k & 3u;
        pk_out(p, c, o, n);
        for (i = 0; i < n; i++)
            o[i] *= VOICE;
        if (how & 6u) {                  /* the subs: a clean wave under what the channel plays */
            uint32_t wave = run ? pk_wave(p, c) : 0u;
            float v = sub_v[k], to = wave && !(p->mute >> c & 1u) ? 0.5f * VOICE / 15.0f * (float)(p->c[c] & 15u) : 0.0f, dv;
            static float hz[CH_N];       /* waves in a sample: the last ones, for the way out */
            if (wave)
                hz[k] = (float)cps / 65536.0f / (float)wave;
            dv = (to - v) * 0.7f / (float)n;             /* (most of the way in a block: no click) */
            for (j = 0; j < 2u; j++) {
                float f = hz[k] * ch_low(k, j), g = ch_sub(k, j);
                if (how & 2u << j)
                    osc_add(o, n, &sub_ph[k][j], f > 0.45f ? 0.45f : f, SW_SQUARE, v * g, dv * g);
            }
            sub_v[k] = v + dv * (float)n;
        }
        if (how) {
            ch_run(k, o, n, b, at, scale, pos);
        } else {
            float l = scale * (pos > 0.0f ? 1.0f - pos : 1.0f), rr = scale * (pos < 0.0f ? 1.0f + pos : 1.0f);
            for (i = 0; i < n; i++) {
                b->l[at + i] += o[i] * l;
                b->r[at + i] += o[i] * rr;
            }
        }
    }
    if (run)
        pl.now = now + len;
}

void pl_render(bus_t *b, uint32_t n)
{
    uint32_t at, k, put = pl.put;
    if (put != pl.got) {                 /* the next tune: from its start */
        ACQUIRE();
        cur = &deck[put & 1u];
        for (k = 0; k < PL_CHIPS; k++)
            pk_reset(&pl.pk[k]);
        frac = 0;
        pl.now = 0;
        RELEASE();
        pl.got = put;
    }
    for (at = 0; at < n; at += k) {
        k = n - at < PK_BLOCK ? n - at : PK_BLOCK;
        block(b, at, k);
    }
}
