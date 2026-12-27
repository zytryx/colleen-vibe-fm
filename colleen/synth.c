/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See synth.h. Each voice's POKEY is played as an Atari program does, by its registers, only more often: every 64 frames
 * (1.5 ms).
 *
 * A part's keys go through its list of the notes held (it serves the pedal, last-note priority and the arpeggio); under it
 * are the voices, any part's: POLY gives each note one, MONO has one for all, UNISON plays four as one sound, KIT is a drum
 * on each key. When all eight are busy, a note let go gives way first, then the oldest of the part that has the most. */
#include "synth.h"
#include "pokey.h"
#include "fastmath.h"

#define SUB PK_BLOCK
#include "rate.h"
#define RATE rt_hz
#define DT ((float)SUB / RATE)
#define CPS rt_pal                       /* the chip's cycles in a frame, 16 bits of fraction */
#define VOICE 0.24f                      /* an oscillator at its loudest, top to bottom */
#define NHELD 16
#define NUNI 4u

volatile int16_t sy_set[SY_PART][NSYN];
volatile uint8_t sy_edit, sy_voices = SY_VOX, sy_kill, sy_nosub, sy_again[SY_PART];
volatile uint8_t sy_note[SY_VOX], sy_level[SY_VOX], sy_of[SY_VOX];
float sy_bend, sy_mod;

typedef struct {
    pokey_t pk;
    int16_t note;
    uint8_t part, uni, drum;             /* whose; which of UNISON's; KIT: the drum + 1 */
    uint8_t gate, rising, fresh;         /* rising: in its attack; fresh: a note starts */
    uint8_t least;                       /* blocks it still sounds for, though its key is up: the shortest tap is heard */
    uint32_t age, idle;
    float pitch, vel, env, fenv;         /* the envelope; the filter's sweep */
    float g[4];                          /* gliding levels: the oscillators, the subs */
    float ph[2], s1, s2;                 /* the subs; the filter */
} vox_t;
static vox_t vox[SY_VOX];
typedef struct {
    struct { uint8_t note, down; } held[NHELD];      /* down 0: let go, but the pedal holds it */
    uint32_t nheld;
    uint8_t pedal;
    int last_mode, last_arp, arp_at, arp_note;       /* arp_note: what the arpeggio plays, -1 nothing */
    float arp_t, lfo, tri, vib, last_pitch, last_vel;
} part_t;
static part_t parts[SY_PART];
static uint32_t age, frac, ahead, cyc, seed = 0x1234567u;
static uint8_t made;
#define LEAST rt_least                   /* 12 ms */
#define REST rt_rest                     /* silent so many frames: the voice rests */

/* the drums: C kick, C# rim, D snare, D# clap, E low tom, F mid tom, F# closed hat, G high tom, G# cowbell, A crash, A# open
 * hat, B zap. drop: how many semitones higher it starts, falling with FALL */
#define HAT_SHUT 7u
#define HAT_OPEN 11u
static const struct { int8_t pitch, drop; float gain; int16_t q[NSYN]; } KIT[SY_DRUMS] = {
    /* WAVE OSC2 STEP FINE | A D S R | CUT RES FILTER SWEEP | RATE VIB WAH FALL | ARP SPD GLI MODE | SUB SHAPE BELOW APART |
     * SUB2 SHAPE2 BELOW2 TUNE | STEPS */
    {33, 34, 1.7f, {W_PURE,  0,   0, 0,  0, 50, 0, 50, 34, 0,  F_LOW,  30, 0, 0, 0, 12, 0, 0, 0, 0, 100, SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {86, 0,  1.6f, {W_PURE,  60,  6, 0,  0, 16, 0, 16, 66, 40, F_BAND, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {80, 5,  1.5f, {W_NOISE, 0,   0, 0,  0, 42, 0, 42, 86, 10, F_LOW,  10, 0, 0, 0, 14, 0, 0, 0, 0, 70,  SW_TRI, 2, 0, 0, 0, 1, 0, 0}},
    {86, 0,  2.0f, {W_NOISE, 0,   0, 0,  6, 40, 0, 40, 62, 35, F_BAND, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {43, 9,  1.5f, {W_PURE,  0,   0, 0,  0, 52, 0, 52, 42, 0,  F_LOW,  25, 0, 0, 0, 26, 0, 0, 0, 0, 90,  SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {48, 9,  1.5f, {W_PURE,  0,   0, 0,  0, 50, 0, 50, 46, 0,  F_LOW,  25, 0, 0, 0, 26, 0, 0, 0, 0, 90,  SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {108, 0, 1.6f, {W_NOISE, 0,   0, 0,  0, 22, 0, 22, 84, 15, F_HIGH, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {55, 9,  1.5f, {W_PURE,  0,   0, 0,  0, 48, 0, 48, 50, 0,  F_LOW,  25, 0, 0, 0, 26, 0, 0, 0, 0, 90,  SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {73, 0,  1.4f, {W_PURE,  100, 7, 0,  0, 42, 0, 42, 60, 30, F_BAND, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {104, 0, 1.5f, {W_NOISE, 0,   0, 0,  0, 74, 0, 74, 76, 5,  F_HIGH, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {108, 0, 1.6f, {W_NOISE, 0,   0, 0,  0, 52, 0, 52, 82, 15, F_HIGH, 0,  0, 0, 0, 20, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
    {52, 48, 1.1f, {W_PURE,  0,   0, 0,  0, 50, 0, 50, 80, 0,  F_LOW,  0,  0, 0, 0, 36, 0, 0, 0, 0, 0,   SW_TRI, 0, 0, 0, 0, 1, 0, 0}},
};

static float pc(const volatile int16_t *q, int i) { return (float)q[i] * 0.01f; }

/* --------------------------------------------------------------- voices --- */
static void start(uint32_t v, uint32_t p, uint32_t uni, int note)
{
    vox_t *x = &vox[v];
    x->note = (int16_t)note;
    x->part = (uint8_t)p;
    x->uni = (uint8_t)uni;
    x->drum = sy_set[p][S_MODE] == M_KIT ? (uint8_t)((uint32_t)note % SY_DRUMS + 1u) : 0u;
    x->pk.mid = x->drum ? 0.0f : 0.5f;   /* (a drum's thump is part of it) */
    x->gate = x->rising = x->fresh = 1;
    x->least = LEAST;
    x->age = ++age;
    x->pitch = sy_set[p][S_GLIDE] ? parts[p].last_pitch : (float)note;
    x->vel = 0.25f + 0.75f * parts[p].last_vel;
    x->fenv = 1.0f;
    x->idle = 0;
}

static void release(uint32_t v) { vox[v].gate = 0; }     /* (envelope does the rest) */

static uint32_t pick(void)               /* a voice for a new note: a silent one, one let go, one of the part with the most */
{
    uint32_t i, best = 0, most = 0, has[SY_PART] = {0}, max = sy_voices;
    for (i = 0; i < max; i++)
        has[vox[i].part] += vox[i].gate;
    for (i = 0; i < max; i++) {
        const vox_t *x = &vox[i];
        uint32_t old = age - x->age, k;
        old = old > 0xFFFFFFu ? 0xFFFFFFu : old;
        k = (x->gate ? has[x->part] << 24 : x->env > 0.0f ? 0x40000000u : 0x80000000u) | old;
        if (!i || k > most) {
            most = k;
            best = i;
        }
    }
    return best;
}

static void play(uint32_t p, int note)
{
    int mode = sy_set[p][S_MODE];
    uint32_t i, u, max = sy_voices;
    if (mode == M_MONO || mode == M_UNISON) {
        for (u = mode == M_UNISON ? NUNI : 1u; u--;) {          /* (the first one last: it is the last to be taken) */
            for (i = 0; i < max; i++)
                if (vox[i].part == p && vox[i].uni == u && (vox[i].gate || vox[i].env > 0.0f))
                    break;
            start(i < max ? i : pick(), p, u, note);
        }
    } else {
        for (i = 0; i < max; i++)
            if (vox[i].gate && vox[i].part == p && vox[i].note == note)
                break;
        start(i < max ? i : pick(), p, 0, note);
        if (mode == M_KIT && (uint32_t)note % SY_DRUMS + 1u == HAT_SHUT)
            for (i = 0; i < SY_VOX; i++)
                if (vox[i].part == p && vox[i].drum == HAT_OPEN) {
                    release(i);
                    vox[i].env = 0.0f;
                    vox[i].least = vox[i].rising = 0;
                }
    }
    parts[p].last_pitch = (float)note;
}

static void stop(uint32_t p, int note)
{
    uint32_t i;
    for (i = 0; i < SY_VOX; i++)
        if (vox[i].gate && vox[i].part == p && vox[i].note == note)
            release(i);
}

static int slide(uint32_t p, int from, int to)       /* a sounding note goes on as another -> it did sound */
{
    uint32_t i;
    int any = 0;
    for (i = 0; i < SY_VOX; i++)
        if (vox[i].gate && vox[i].part == p && vox[i].note == from) {
            vox[i].note = (int16_t)to;
            any = 1;
        }
    if (any)
        parts[p].last_pitch = (float)to;
    return any;
}

/* ----------------------------------------------------------------- keys --- */
static int poly(uint32_t p) { return sy_set[p][S_MODE] == M_POLY || sy_set[p][S_MODE] == M_KIT; }

static void drop(uint32_t p, uint32_t i) /* note i out of the list */
{
    part_t *a = &parts[p];
    int note = a->held[i].note;
    for (a->nheld--; i < a->nheld; i++)
        a->held[i] = a->held[i + 1u];
    if (sy_set[p][S_ARP] != ARP_OFF) {
        if (!a->nheld && a->arp_note >= 0) {
            stop(p, a->arp_note);
            a->arp_note = -1;
        } else if (!a->nheld) {          /* up again before the arpeggio came to it */
            play(p, note);
            stop(p, note);
        }
    } else if (poly(p) || !a->nheld) {
        stop(p, note);
    } else {
        (void)slide(p, note, a->held[a->nheld - 1u].note);      /* back to the note held before */
    }
}

void sy_on(uint32_t p, int note, float velocity)
{
    part_t *a = &parts[p];
    uint32_t i;
    a->last_vel = velocity;
    for (i = 0; i < a->nheld; i++)
        if (a->held[i].note == note)
            break;
    if (i == a->nheld) {
        if (a->nheld == NHELD)
            return;
        a->nheld++;
    }
    a->held[i].note = (uint8_t)note;
    a->held[i].down = 1;
    if (sy_set[p][S_ARP] == ARP_OFF)
        play(p, note);
    else if (a->arp_note < 0) {
        a->arp_t = 1.0f;                 /* the first note starts it at once */
        a->arp_at = -1;
    }
}

void sy_off(uint32_t p, int note)
{
    part_t *a = &parts[p];
    uint32_t i;
    for (i = 0; i < a->nheld; i++)
        if (a->held[i].note == note) {
            a->held[i].down = 0;
            if (!a->pedal)
                drop(p, i);
            return;
        }
}

void sy_pedal(uint32_t p, int down)
{
    part_t *a = &parts[p];
    uint32_t i;
    a->pedal = (uint8_t)down;
    for (i = a->nheld; !down && i > 0u; i--)
        if (!a->held[i - 1u].down)
            drop(p, i - 1u);
}

void sy_all_off(uint32_t p)
{
    uint32_t i;
    parts[p].nheld = 0;
    parts[p].pedal = 0;
    parts[p].arp_note = -1;
    for (i = 0; i < SY_VOX; i++)
        if (vox[i].gate && vox[i].part == p)
            release(i);
}

/* another sound, MODE or ARP: what sounds ends, and the keys still held start with the new one */
static void again(uint32_t p)
{
    part_t *a = &parts[p];
    uint32_t i;
    for (i = 0; i < SY_VOX; i++)
        if (vox[i].gate && vox[i].part == p)
            release(i);
    a->arp_note = -1;
    a->arp_at = -1;
    a->arp_t = 1.0f;
    if (sy_set[p][S_ARP] != ARP_OFF || !a->nheld)
        return;
    for (i = poly(p) ? 0u : a->nheld - 1u; i < a->nheld; i++)
        play(p, a->held[i].note);
}

static int sorted(const part_t *a, uint32_t k)       /* the k-th lowest note held */
{
    uint32_t i, j;
    for (i = 0; i < a->nheld; i++) {
        uint32_t below = 0;
        for (j = 0; j < a->nheld; j++)
            below += a->held[j].note < a->held[i].note;
        if (below == k)
            return a->held[i].note;
    }
    return a->held[0].note;
}

static void arpeggio(uint32_t p)
{
    part_t *a = &parts[p];
    int kind = sy_set[p][S_ARP], n = (int)a->nheld, k, note;
    if (kind == ARP_OFF || !n)
        return;
    a->arp_t += DT * 2.0f * fm_exp2f(4.65f * pc(sy_set[p], S_SPEED));        /* 2 .. 50 steps a second: 50 is an Atari's own */
    if (a->arp_t < 1.0f)
        return;
    a->arp_t -= (float)(int)a->arp_t;
    a->arp_at++;
    if (kind == ARP_DOWN)
        k = n - 1 - a->arp_at % n;
    else if (kind == ARP_UPDN && n > 1) {
        k = a->arp_at % (2 * n - 2);
        if (k >= n)
            k = 2 * n - 2 - k;
    } else if (kind == ARP_RANDOM) {
        seed = seed * 1664525u + 1013904223u;
        k = (int)((seed >> 16) % (uint32_t)n);
    } else
        k = a->arp_at % n;
    note = sorted(a, (uint32_t)k);
    /* CHORD, the old machines': one voice, its pitch changed too fast to follow (a new one if another part has taken it) */
    if (kind != ARP_CHORD || a->arp_note < 0 || !slide(p, a->arp_note, note)) {
        if (a->arp_note >= 0)
            stop(p, a->arp_note);
        play(p, note);
    }
    a->arp_note = note;
}

/* ------------------------------------------------------------ the sound --- */
static const uint8_t AUDC[NWAVE] = {0xA0, 0xC0, 0xC0, 0xC0, 0x20, 0x40, 0x80};
/* ticks in one wave. The 4-bit register read at every n-th step goes round in 15, in 5 where 3 divides n, in 3 where 5
 * does: three sounds of one setting, and it is the pitch that picks one. The noise has none: 16 is how fast it runs */
static const uint8_t TICKS[NWAVE] = {2, 15, 5, 3, 62, 31, 16};

static int right(uint32_t n, int wave)   /* n cycles a tick make this sound */
{
    switch (wave) {
    case W_BUZZ: return n % 3u && n % 5u;
    case W_BASS: return n % 3u == 0u && n % 5u;
    case W_REED: return n % 3u && n % 5u == 0u;
    case W_RASP: return n % 31u != 0u;
    case W_DIRT: return n % 31u && n % 15u;
    default: return 1;
    }
}

/* the cycles between ticks for a note, as near as the chip can be tuned with that sound */
static uint32_t cycles(float pitch, int wave, int tune)
{
    static const uint8_t UNIT[NTUNE] = {1, 28, 114};
    uint32_t u = UNIT[tune], max = u == 1u ? 65535u : 256u, min = u == 1u ? 7u : 1u, k;
    float want = (float)PK_PAL / (440.0f * fm_exp2f((pitch - 69.0f) * (1.0f / 12.0f)) * (float)TICKS[wave] * (float)u);
    int32_t m = (int32_t)(want + 0.5f), side = want > (float)m ? 1 : -1;
    for (k = 0; k < 13u; k++) {          /* m, then its neighbours, the nearer side first */
        int32_t at = m + (k & 1u ? side : -side) * (int32_t)((k + 1u) >> 1);
        if (at >= (int32_t)min && at <= (int32_t)max && right((uint32_t)at * u, wave))
            return (uint32_t)at * u;
    }
    m = m < (int32_t)min ? (int32_t)min : m > (int32_t)max ? (int32_t)max : m;
    while (wave != W_PURE && wave != W_RASP && wave != W_NOISE && (uint32_t)m * u % 15u == 0u && m > 1)
        m--;                             /* (nothing would be heard) */
    return (uint32_t)m * u;
}

static void motion(uint32_t p)           /* every SUB frames, for a part */
{
    part_t *a = &parts[p];
    const volatile int16_t *q = sy_set[p];
    if (sy_again[p] || q[S_MODE] != a->last_mode || q[S_ARP] != a->last_arp) {
        sy_again[p] = 0;
        again(p);
        a->last_mode = q[S_MODE];
        a->last_arp = q[S_ARP];
    }
    arpeggio(p);
    a->lfo += DT * 0.1f * fm_exp2f(7.0f * pc(q, S_RATE));    /* 0.1 .. 13 a second */
    a->lfo -= fm_floorf(a->lfo);
    a->tri = a->lfo < 0.5f ? 4.0f * a->lfo - 1.0f : 3.0f - 4.0f * a->lfo;
    a->vib = a->tri * fm_minf(1.0f, pc(q, S_VIB) * pc(q, S_VIB) + (p == sy_edit ? 0.3f * sy_mod : 0.0f));
}

static void envelope(vox_t *x, const volatile int16_t *q, float longer)
{
    int on = x->gate || x->least;
    if (x->least)
        x->least--;
    if (!on)
        x->rising = 0;
    if (x->rising) {
        x->env += DT / (0.002f * fm_exp2f(10.0f * pc(q, S_ATT)));            /* 2 ms .. 2 s */
        if (x->env >= 1.0f) {
            x->env = 1.0f;
            x->rising = 0;
        }
    } else {
        float to = on ? pc(q, S_SUS) : 0.0f;
        x->env = to + (x->env - to) * fm_expf(-DT / (0.006f * fm_exp2f(9.5f * (longer + pc(q, on ? S_DEC : S_REL)))));  /* 6 ms .. 4 s */
        if (to == 0.0f && x->env < 0.0005f)
            x->env = 0.0f;
    }
}

/* a voice's 64 frames, len of the chip's cycles, added to out */
static void voice(uint32_t v, float *out, uint32_t len)
{
    static float work[SY_PART][2][SUB];  /* (a part's: the two cores may be here at once) */
    vox_t *x = &vox[v];
    float *o1 = work[x->part][0], *o2 = work[x->part][1];
    const part_t *a = &parts[x->part];
    const volatile int16_t *own = sy_set[x->part], *q = x->drum ? KIT[x->drum - 1u].q : own;
    pokey_t *p = &x->pk;
    int wave = q[S_WAVE], filt = q[S_FILT], mode = q[S_MODE], steps = own[S_STEPS], tune = q[S_TUNE];
    float glide = q[S_GLIDE] ? 1.0f - fm_expf(-DT / (0.004f * fm_exp2f(7.0f * pc(q, S_GLIDE)))) : 1.0f;
    float pitch, lev, l2 = pc(q, S_OSC2), sub[2], norm, to[4], d[2], f = 0.0f, k = 0.0f, h = 0.0f, one = 1.0f / (float)SUB, hz;
    uint32_t i, n1, n2, v1, v2;
    float brighter = x->drum ? pc(own, S_CUT) - 0.5f : 0.0f;
    x->pitch += ((float)x->note - x->pitch) * glide;
    pitch = x->drum ? (float)KIT[x->drum - 1u].pitch + (float)KIT[x->drum - 1u].drop * x->fenv : x->pitch + a->vib + (x->part == sy_edit ? sy_bend : 0.0f);
    if (mode == M_UNISON)
        pitch += ((float)x->uni - 1.5f) * (1.0f / 1.5f) * 0.5f * pc(q, S_FINE);
    envelope(x, q, x->drum ? pc(own, S_DEC) - 0.5f : 0.0f);
    lev = x->env * x->vel;
    sub[0] = sy_nosub ? 0.0f : 1.6f * pc(q, S_SUB);
    sub[1] = sy_nosub ? 0.0f : 1.6f * pc(q, S_SUB2);
    if (mode == M_UNISON)                /* one pair of them is enough */
        sub[0] *= x->uni ? 0.0f : 2.0f, sub[1] *= x->uni ? 0.0f : 2.0f;
    norm = VOICE / (1.0f + 0.5f * (l2 + sub[0] + sub[1])) * (mode == M_UNISON ? 0.6f : 1.0f) * (x->drum ? KIT[x->drum - 1u].gain : 1.0f);

    n1 = cycles(pitch, wave, tune) - 7u;
    n2 = cycles(pitch + (float)q[S_STEP] + 0.5f * pc(q, S_FINE), wave, tune) - 7u;
    v1 = steps ? (uint32_t)(lev * 15.0f + 0.5f) : lev > 0.0f ? 15u : 0u;
    v2 = steps ? (uint32_t)(lev * l2 * 15.0f + 0.5f) : lev * l2 > 0.0f ? 15u : 0u;
    p->follow = filt == F_POKEY && wave == W_PURE && q[S_STEP] == 0;
    pk_begin(p, (float)frac * (1.0f / 65536.0f), 65536.0f / (float)CPS);
    pk_write(p, PK_CTL, 0x78u | (filt == F_POKEY ? 2u : 0u), 0);             /* both pairs joined, after the full clock */
    pk_write(p, 0, n1 & 255u, 0);
    pk_write(p, 2, n1 >> 8, 0);
    pk_write(p, 4, n2 & 255u, 0);
    pk_write(p, 6, n2 >> 8, 0);
    pk_write(p, 3, AUDC[wave] | v1, 0);
    pk_write(p, 7, AUDC[wave] | v2, 0);
    if (x->fresh) {                      /* the registers and the dividers from their start: each note sounds the same */
        pk_write(p, PK_SKCTL, 0, 0);
        pk_write(p, PK_SKCTL, 3, 0);
        pk_write(p, PK_STIMER, 0, 0);
        if (p->follow)                   /* the latch's pulse starts at half its width, its loudest, not from nothing */
            p->next[3] += p->per[3] / 2u;
        x->fresh = 0;
    }
    pk_run(p, 0, len);
    pk_end(p, len);
    pk_out(p, 1, o1, SUB);
    if (l2 > 0.0f || x->g[1] != 0.0f)
        pk_out(p, 3, o2, SUB);
    else {                               /* no second oscillator */
        pk_hush(p, 3);
        for (i = 0; i < SUB; i++)
            o2[i] = 0.0f;
    }

    to[0] = norm * (steps ? 1.0f : lev);
    to[1] = l2 > 0.0f ? norm * (steps ? 1.0f : lev * l2) : 0.0f;
    if (steps)
        lev = (float)v1 * (1.0f / 15.0f);
    to[2] = 0.5f * norm * lev * sub[0];
    to[3] = 0.5f * norm * lev * sub[1];
    hz = 440.0f / RATE * fm_exp2f((pitch - 69.0f) * (1.0f / 12.0f));
    for (i = 0; i < 2u; i++) {
        static const float DOWN[3] = {1.0f, 0.5f, 0.25f};
        d[i] = fm_minf(0.45f, hz * DOWN[q[i ? S_BELOW2 : S_BELOW]] * fm_exp2f(pc(q, S_APART) * (i ? -0.5f / 12.0f : 0.5f / 12.0f)));
    }
    for (i = 0; i < SUB; i++) {
        float t = (float)(i + 1u) * one;
        o1[i] = o1[i] * (x->g[0] + (to[0] - x->g[0]) * t) + o2[i] * (x->g[1] + (to[1] - x->g[1]) * t);
    }
    for (n1 = 0; n1 < 2u; n1++) {
        float g = x->g[2u + n1], dg = (to[2u + n1] - g) * one;
        if (g != 0.0f || dg != 0.0f)
            osc_add(o1, SUB, &x->ph[n1], d[n1], q[n1 ? S_SHAPE2 : S_SHAPE], g, dg);
    }
    for (i = 0; i < 4u; i++)
        x->g[i] = to[i];
    if (filt != F_OFF && filt != F_POKEY) {
        float c = fm_clampf(pc(q, S_CUT) + 0.4f * pc(q, S_WAH) * a->tri + brighter + pc(q, S_SWEEP) * x->fenv, 0.0f, 1.0f);
        f = fm_tanf(FM_PI / RATE * 30.0f * fm_exp2f(9.2f * c));              /* 30 Hz .. 17.6 kHz */
        k = 2.0f - 1.9f * pc(q, S_RES);
        h = 1.0f / (1.0f + f * (f + k));
        for (i = 0; i < SUB; i++) {
            float in = o1[i], hp = (in - (k + f) * x->s1 - x->s2) * h, bp = f * hp + x->s1, lp = f * bp + x->s2;
            x->s1 = f * hp + bp;
            x->s2 = f * bp + lp;
            o1[i] = filt == F_LOW ? lp : filt == F_BAND ? bp : hp;
        }
        x->s1 = fm_flush(x->s1);
        x->s2 = fm_flush(x->s2);
    } else {
        x->s1 = x->s2 = 0.0f;
    }
    x->fenv *= fm_expf(-DT / (0.02f * fm_exp2f(7.0f * pc(q, S_FALL))));
    for (i = 0; i < SUB; i++)
        out[i] += o1[i];
}

static void reset(void)
{
    uint32_t i, k;
    for (i = 0; i < SY_VOX; i++) {
        vox_t *x = &vox[i];
        pk_reset(&x->pk);
        x->pk.mid = 0.5f;
        x->pk.rest = 5;                  /* the low halves of the pairs: only the high ones are heard */
        for (k = 0; k < 4u; k++) {
            uint32_t j;
            x->pk.lev[k] = x->pk.acc[k] = x->g[k] = 0.0f;
            for (j = 0; j < sizeof x->pk.buf[0] / sizeof(float); j++)
                x->pk.buf[k][j] = 0.0f;
        }
        x->gate = x->rising = x->fresh = x->least = 0;
        x->age = 0;
        x->part = x->uni = x->drum = 0;
        x->env = x->s1 = x->s2 = 0.0f;
        x->note = 60;
        x->idle = 1u << 20;
    }
    for (i = 0; i < SY_PART; i++) {
        parts[i].nheld = 0;
        parts[i].pedal = 0;
        parts[i].arp_note = -1;
        if (!made) {
            parts[i].last_pitch = 60.0f;
            parts[i].last_vel = 1.0f;
        }
    }
}

void sy_begin(void)
{
    uint32_t i;
    if (!made || sy_kill) {
        reset();
        made = 1;
        sy_kill = 0;
    }
    frac = ahead & 0xffffu;
    ahead = frac + SUB * CPS;
    cyc = ahead >> 16;
    for (i = 0; i < SY_PART; i++)
        motion(i);
}

static int resting(const vox_t *x) { return !x->gate && x->env <= 0.0f && x->idle >= REST; }

uint32_t sy_cost(uint32_t p)
{
    uint32_t v, sum = 0, each = 6u;
    const volatile int16_t *q = sy_set[p];
    if (q[S_MODE] != M_KIT)
        each = 4u + (q[S_OSC2] || q[S_FILT] == F_POKEY ? 2u : 0u) + (q[S_SUB] && !sy_nosub ? 1u : 0u) + (q[S_SUB2] && !sy_nosub ? 1u : 0u) +
               (q[S_FILT] != F_OFF && q[S_FILT] != F_POKEY ? 1u : 0u);
    for (v = 0; v < SY_VOX; v++)
        sum += vox[v].part == p && !resting(&vox[v]) ? each : 0u;
    return sum;
}

void sy_part(uint32_t p, float *out)
{
    uint32_t v;
    for (v = 0; v < SY_VOX; v++) {
        vox_t *x = &vox[v];
        if (x->part != p)
            continue;
        if (v >= sy_voices)              /* fewer from now on: the others' notes end at once */
            x->gate = x->rising = x->least = 0, x->env *= 0.8f;
        if (resting(x)) {
            sy_note[v] = sy_level[v] = 0;
            continue;                    /* nothing sounds any more: the chip rests */
        }
        x->idle = x->gate || x->env > 0.0f ? 0u : x->idle + SUB;
        voice(v, out, cyc);
        sy_level[v] = (uint8_t)(255.0f * x->env * x->vel);
        sy_of[v] = x->part;
        sy_note[v] = (uint8_t)(x->gate || sy_level[v] > 4u ? x->note : 0);
        if (x->idle && x->g[0] == 0.0f && x->g[1] == 0.0f && x->g[2] == 0.0f && x->g[3] == 0.0f && fm_fabsf(x->s1) < 1e-5f && fm_fabsf(x->s2) < 1e-5f) {
            pk_hush(&x->pk, 1);          /* silent already: no need to wait. Its next note starts the chip anew */
            pk_hush(&x->pk, 3);
            x->s1 = x->s2 = 0.0f;
            x->idle = REST;
        }
    }
}

void sy_render(float *out, uint32_t stride, uint32_t n)
{
    uint32_t p;
    for (; n >= SY_BLOCK; n -= SY_BLOCK, out += SY_BLOCK) {
        sy_begin();
        for (p = 0; p < SY_PART; p++)
            sy_part(p, out + p * stride);
    }
}
