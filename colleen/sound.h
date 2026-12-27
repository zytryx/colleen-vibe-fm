/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio flow: everything vibe_on_audio does. Included by main.c.
 *
 * What the control flow says comes over in ctl (settings, it alone writes them; copied at the start of each block of 64 frames),
 * in the queue nq (notes), in sq (the patterns, bytes) and in counters it counts up. What the audio says back are the volatile
 * values under "the audio's". */
#pragma once

#define SQ_PATS 8
#define SQ_LEN 32
#define SQ_POLY 4
#define SQ_TIE 0x80u
typedef struct { uint8_t len, n[SQ_LEN][SQ_POLY]; } pat_t;           /* notes, 0 none; the first SQ_TIE: a tie */
typedef struct { uint8_t at, gate; pat_t p[SQ_PATS]; } trk_t;
typedef struct { uint8_t tempo, swing; trk_t t[SY_PART]; } groove_t;

/* ------------------------------------------------------ the control flow's --- */
typedef struct {
    int16_t set[SY_PART][NSYN], ch[CH_ALL][NCHP], tone[SY_PART], fx[2][NFX];     /* fx 0: with a tune, 1: the tracks' */
    uint8_t mute[SY_PART], solo[SY_PART], edit;
} ctl_t;
static volatile ctl_t ctl;
static volatile float ctl_bend, ctl_mod;
static volatile uint32_t ctl_again[SY_PART], ctl_kill;               /* counted up: the track has another sound; silence */
static groove_t sq;
static volatile uint8_t sq_own, sq_hold;             /* PLAY was pressed; STOP was, though the host plays */
static volatile uint32_t sq_go;                      /* counted up: from the first step */
static volatile uint32_t sq_skip;                    /* a count << 16 | track << 8 | step + 1 whose notes sound already: just played in */

enum { N_OFF, N_ON, N_PEDAL, N_QUIET };
#define NQ 256u
static uint32_t nq[NQ];                  /* what << 24 | track << 16 | note << 8 | velocity 0..127 */
static volatile uint32_t nq_w, nq_r;
static void note_put(uint32_t what, uint32_t trk, uint32_t note, uint32_t vel)
{
    uint32_t w = nq_w;
    if (w - nq_r >= NQ)
        return;
    nq[w % NQ] = what << 24 | trk << 16 | note << 8 | vel;
    VIBE_RELEASE();
    nq_w = w + 1u;
}

/* ------------------------------------------------------------- the audio's --- */
static float SR = 48000.0f;
static volatile uint8_t sq_live, sq_led, sq_step[SY_PART];           /* it plays; the host leads */
static volatile float sq_ph, sq_bpm;     /* how far into the step, 0..1; the tempo it goes at */
#define SCOPE_N 4096u
static int16_t scope[SCOPE_N];           /* the last samples, before the common effects */
static volatile uint32_t scope_w;

static bus_t bus;
static float a_tone[SY_PART], a_gate[SY_PART] = {1.0f, 1.0f, 1.0f, 1.0f}, a_want[SY_PART];
static volatile int16_t a_fx[NFX];

static void take(void)                   /* the settings as they are now, and the notes since */
{
    static uint32_t again[SY_PART], kill;
    uint32_t w = nq_w, r, i, k, any = 0, now[SY_PART], dead = ctl_kill, tune = pl.run;
    for (i = 0; i < SY_PART; i++)
        now[i] = ctl_again[i];
    VIBE_ACQUIRE();
    for (i = 0; i < SY_PART; i++) {
        for (k = 0; k < NSYN; k++)
            sy_set[i][k] = ctl.set[i][k];
        a_tone[i] = 0.01f * (float)ctl.tone[i];
        any |= ctl.solo[i];
        if (now[i] != again[i])
            sy_again[i] = 1;
        again[i] = now[i];
    }
    for (i = 0; i < SY_PART; i++)
        a_want[i] = ctl.mute[i] || (any && !ctl.solo[i]) ? 0.0f : 1.0f;
    for (i = 0; i < CH_ALL; i++)
        for (k = 0; k < NCHP; k++)
            ch_p[i][k] = ctl.ch[i][k];
    for (k = 0; k < NFX; k++)
        a_fx[k] = ctl.fx[tune ? 0 : 1][k];
    sy_edit = ctl.edit;
    sy_bend = ctl_bend;
    sy_mod = ctl_mod;
    if (dead != kill)
        sy_kill = 1;
    kill = dead;
    for (r = nq_r; r != w; r++) {
        uint32_t v = nq[r % NQ], t = v >> 16 & 3u;
        int note = (int)(v >> 8 & 127u);
        switch (v >> 24) {
        case N_ON: sy_on(t, note, (float)(v & 127u) * (1.0f / 127.0f)); break;
        case N_OFF: sy_off(t, note); break;
        case N_PEDAL: sy_pedal(t, (int)(v & 1u)); break;
        default: sy_all_off(t); break;
        }
    }
    VIBE_RELEASE();
    nq_r = r;
}

/* --------------------------------------------------------- the groovebox --- */
static uint8_t sq_on[SY_PART][SQ_POLY];  /* what each track has sounding */
static uint32_t skipped;
static void sq_quiet(uint32_t t)
{
    uint32_t i;
    for (i = 0; i < SQ_POLY; i++) {
        if (sq_on[t][i])
            sy_off(t, sq_on[t][i]);
        sq_on[t][i] = 0;
    }
}

static void sq_track(uint32_t t, uint32_t s)         /* step s of track t begins */
{
    const trk_t *k = &sq.t[t];
    uint8_t n[SQ_POLY], old[SQ_POLY], *on = sq_on[t];
    uint32_t i, j, sk = sq_skip;
    int skip = sk != skipped && (sk & 0xffffu) == (t << 8 | (s + 1u));
    for (i = 0; i < SQ_POLY; i++)
        n[i] = k->p[k->at].n[s][i];
    if (n[0] == SQ_TIE)
        return;
    for (i = 0; i < SQ_POLY; i++) {      /* the same note again: it ends first */
        old[i] = on[i];
        on[i] = skip ? 0u : n[i] & 127u;
        for (j = 0; j < SQ_POLY; j++)
            if (old[i] && old[i] == n[j]) {
                if (!skip)
                    sy_off(t, old[i]);
                old[i] = 0;
            }
    }
    for (i = 0; i < SQ_POLY; i++)
        if (on[i])
            sy_on(t, on[i], 0.8f);
    for (i = 0; i < SQ_POLY; i++)        /* the others after: with GATE 100, GLIDE slides */
        if (old[i])
            sy_off(t, old[i]);
}

/* before each 64 frames. The host's beat leads when it plays, else our own count. A track's step is the count since the start,
 * modulo its pattern's length, so tracks of the same length stay together whatever is switched */
static void sq_tick(int lead, double beat, float bpm)
{
    static uint8_t was;
    static float left, all;
    static uint32_t pos, went;
    float swing = (float)sq.swing * (1.0f / 300.0f), six;
    uint32_t t, go = sq_go, next = pos;
    int on = lead ? beat >= 0.0 : sq_own;
    if (!lead && go != went)
        was = 0;
    went = go;
    sq_led = (uint8_t)lead;
    sq_live = (uint8_t)on;
    bpm = bpm > 0.0f ? bpm : (float)sq.tempo;
    sq_bpm = bpm;
    if (!was || !on)
        for (t = 0; t < SY_PART; t++)
            sq_quiet(t);
    if (!on) {
        was = 0;
        return;
    }
    six = SR * 15.0f / bpm;              /* a sixteenth; swing makes the first of two longer, up to 2 : 1 */
    if (lead) {
        double p = beat * 4.0;
        uint32_t two = (uint32_t)(p * 0.5);
        float in = (float)(p - 2.0 * (double)two);
        next = 2u * two + (in >= 1.0f + swing);
        left = ((next & 1u ? 2.0f : 1.0f + swing) - in) * six;
        all = six * (next & 1u ? 1.0f - swing : 1.0f + swing);
    } else {
        if (!was) {
            left = 0.0f;
            pos = ~0u;
        }
        if (left <= 0.0f) {
            next = pos + 1u;
            all = six * (next & 1u ? 1.0f - swing : 1.0f + swing);
            left += all;
        }
    }
    if (!was || next != pos) {
        for (t = 0; t < SY_PART; t++) {
            uint32_t len = sq.t[t].p[sq.t[t].at].len, s = next % (len ? len : 1u);
            sq_track(t, s);
            sq_step[t] = (uint8_t)s;
        }
        skipped = sq_skip;
    }
    was = 1;
    pos = next;
    for (t = 0; t < SY_PART; t++) {
        const trk_t *k = &sq.t[t];
        const pat_t *p = &k->p[k->at];
        uint32_t len = p->len ? p->len : 1u;
        if (k->gate < 100u && left < all * (1.0f - 0.01f * (float)k->gate) && p->n[(sq_step[t] + 1u) % len][0] != SQ_TIE)
            sq_quiet(t);
    }
    sq_ph = 1.0f - left / all;
    left -= (float)SY_BLOCK;
}

/* ------------------------------------------------------------- the sound --- */
static void track(uint32_t t)
{
    static float x[SY_BLOCK], low[SY_PART];
    const float in = 0.34f;              /* (chan.c takes 0.17 for loud, a track 0.5) */
    float tone = a_tone[t], g = a_gate[t], dg = (a_want[t] - g) * 0.35f;
    uint32_t k;
    for (k = 0; k < SY_BLOCK; k++)
        x[k] = 0.0f;
    sy_part(t, x);
    if (g != 1.0f || dg != 0.0f) {       /* muted, or on its way */
        if (dg < 1e-4f && dg > -1e-4f)
            dg = a_want[t] - g;
        for (k = 0; k < SY_BLOCK; k++)
            x[k] *= g + dg * (float)(k + 1u) * (1.0f / (float)SY_BLOCK);
        a_gate[t] = g + dg;
    }
    if (tone < 1.0f) {
        tone = 1.0f - fm_expf(-6.2831853f * 300.0f / SR * fm_exp2f(6.0f * tone));
        for (k = 0; k < SY_BLOCK; k++)
            x[k] = low[t] = fm_flush(low[t] + (x[k] - low[t]) * tone);
    } else {
        low[t] = x[SY_BLOCK - 1u];
    }
    if (ch_begin(CH_TRK + t)) {
        for (k = 0; k < SY_BLOCK; k++)
            x[k] *= in;
        ch_run(CH_TRK + t, x, SY_BLOCK, &bus, 0, 1.0f / in, 0.0f);
    } else {
        for (k = 0; k < SY_BLOCK; k++) {
            bus.l[k] += x[k];
            bus.r[k] += x[k];
        }
    }
}

static void sound(float *l, float *r, int lead, double beat, float bpm)
{
    uint32_t i, w = scope_w;
    take();
    bus_clear(&bus, SY_BLOCK);
    pl_render(&bus, SY_BLOCK);
    sq_tick(lead, beat, bpm);
    sy_begin();
    for (i = 0; i < SY_PART; i++)
        track(i);
    for (i = 0; i < SY_BLOCK; i++) {
        float x = 0.5f * (bus.l[i] + bus.r[i]);
        scope[w++ % SCOPE_N] = (int16_t)(32767.0f * (x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x));
    }
    scope_w = w;
    fx_render(&bus, l, r, SY_BLOCK, a_fx, 1.0f);
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames)
{
    static float l[SY_BLOCK], r[SY_BLOCK];
    static uint32_t at = SY_BLOCK;       /* the sound is made 64 frames at a time, whatever the host asks for */
    const vibe_transport_info *tp = vibe_transport();
    float bpm = tp->has && tp->bpm > 0.0f ? tp->bpm : 0.0f;
    int i, lead = bpm > 0.0f && tp->playing && !sq_hold && !pl.run;
    double beat = tp->beat, per = (double)bpm / 60.0 / (double)SR;
    (void)in;
    for (i = 0; i < frames; i++) {
        if (at >= SY_BLOCK) {
            sound(l, r, lead, beat + per * (double)i, bpm);
            at = 0;
        }
        out_l[i] = l[at];
        out_r[i] = r[at++];
    }
}
