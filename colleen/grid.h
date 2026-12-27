/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writing the groovebox's patterns: a step is a note, a chord, a rest or a tie. Control flow; it alone writes them, a byte at a
 * time. How they are played: sound.h. Included by main.c. */
#pragma once

static int sq_rec, sq_cur, sq_held, sq_last, sq_sure;        /* sq_last: where the last note went; sq_sure: CLEAR once */
static uint8_t last_note[SY_PART];       /* what a step switched on gets */
static pat_t clip;

static trk_t *trk(void) { return &sq.t[ED]; }
static pat_t *pat(void) { return &trk()->p[trk()->at]; }
static int step_empty(const uint8_t *n) { return !(n[0] | n[1] | n[2] | n[3]); }

static void sq_defaults(void)
{
    uint32_t t, i;
    memset(&sq, 0, sizeof sq);
    sq.tempo = 120;
    for (t = 0; t < SY_PART; t++) {
        sq.t[t].gate = 60;
        last_note[t] = 0;
        for (i = 0; i < SQ_PATS; i++)
            sq.t[t].p[i].len = 16;
    }
}

static int sq_good(const groove_t *g)
{
    uint32_t t, i, k;
    if (g->tempo < 40u || g->tempo > 240u || g->swing > 100u)
        return 0;
    for (t = 0; t < SY_PART; t++) {
        const trk_t *r = &g->t[t];
        if (r->at >= SQ_PATS || r->gate < 10u || r->gate > 100u)
            return 0;
        for (i = 0; i < SQ_PATS; i++) {
            if (!r->p[i].len || r->p[i].len > SQ_LEN)
                return 0;
            for (k = 0; k < SQ_LEN; k++) {
                const uint8_t *n = r->p[i].n[k];
                if (n[0] == SQ_TIE ? (n[1] | n[2] | n[3]) != 0 : (n[0] | n[1] | n[2] | n[3]) > 127u)
                    return 0;
            }
        }
    }
    return 1;
}

static int sq_empty(void)                /* nothing on any track */
{
    uint32_t t, i;
    for (t = 0; t < SY_PART; t++) {
        const pat_t *p = &sq.t[t].p[sq.t[t].at];
        for (i = 0; i < p->len; i++)
            if (!step_empty(p->n[i]) && p->n[i][0] != SQ_TIE)
                return 0;
    }
    return 1;
}

static void sq_wipe(int s)
{
    uint32_t i;
    for (i = 0; i < SQ_POLY; i++)
        pat()->n[s][i] = 0;
}

static int fresh_note(void) { return last_note[ED] ? last_note[ED] : is_kit(ED) ? 60 : 48; }

static void step_toggle(int s)
{
    int on = step_empty(pat()->n[s]);
    sq_wipe(s);
    if (on)
        pat()->n[s][0] = (uint8_t)fresh_note();
    dirty();
}

/* a key while recording. Stopped: onto the step under the cursor, keys held together make a chord, and letting go moves on.
 * Playing: onto the nearest step, beside what is there */
static void sq_key(int note, int on)
{
    static uint32_t count;
    int s = sq_cur, i;
    uint8_t *n;
    if (!on) {
        if (sq_held && !--sq_held && !sq_live)
            sq_cur = (sq_cur + 1) % pat()->len;
        return;
    }
    if (!note)
        return;
    if (sq_live) {
        s = sq_step[ED] % pat()->len;
        if (sq_ph > 0.5f) {
            s = (s + 1) % pat()->len;
            sq_skip = ++count << 16 | ED << 8 | (uint32_t)(s + 1);
        }
        sq_cur = s;
    } else if (!sq_held) {
        sq_wipe(s);
    }
    sq_held++;
    sq_last = s;
    n = pat()->n[s];
    if (n[0] == SQ_TIE)
        n[0] = 0;
    for (i = 0; i < SQ_POLY - 1 && n[i] && n[i] != note; i++)
        ;
    n[i] = (uint8_t)note;
    dirty();
}

static void sq_poll(void)                /* a key held on into the next step: tied */
{
    if (sq_rec && sq_live && sq_held && !is_kit(ED)) {
        int s = sq_step[ED];
        if (s == (sq_last + 1) % pat()->len && sq_ph > 0.6f && step_empty(pat()->n[s])) {
            pat()->n[s][0] = SQ_TIE;
            sq_last = sq_cur = s;
            dirty();
        }
    }
}

/* ---------------------------------------- the step under the cursor, by the knobs --- */
static const int8_t CHORDS[NCHORD][SQ_POLY] = {{0}, {0, 12}, {0, 7}, {0, 7, 12}, {0, 4, 7}, {0, 3, 7}, {0, 5, 7}, {0, 4, 7, 11}, {0, 3, 7, 10},
                                               {0, 4, 7, 10}, {0, 3, 6}};
static int lowest(const uint8_t *n)
{
    int i, l = 0;
    for (i = 0; i < SQ_POLY; i++)
        if (n[i] && n[i] != SQ_TIE && (!l || n[i] < l))
            l = n[i];
    return l;
}
static int has(const uint8_t *n, int note)
{
    int i;
    for (i = 0; i < SQ_POLY; i++)
        if (n[i] == note)
            return 1;
    return 0;
}

static int chord_of(const uint8_t *n)
{
    int k, i, low = lowest(n), count = 0;
    if (!low)
        return 0;
    for (i = 0; i < SQ_POLY; i++)
        count += n[i] != 0;
    for (k = 0; k < NCHORD; k++) {
        int size = 1, all = 1;
        for (i = 1; i < SQ_POLY; i++)
            if (CHORDS[k][i]) {
                size++;
                all &= has(n, low + CHORDS[k][i]);
            }
        if (all && size == count)
            return k;
    }
    return NCHORD;
}

static void chord_put(uint8_t *n, int low, int k)
{
    int i;
    for (i = 0; i < SQ_POLY; i++) {
        int v = low + CHORDS[k][i];
        n[i] = (uint8_t)((i && !CHORDS[k][i]) || v > 127 ? 0 : v);
    }
}

static int step_get(int id)
{
    const uint8_t *n = pat()->n[sq_cur];
    int s;
    switch (id) {
    case Q_NOTE: return n[0] == SQ_TIE ? (int)SQ_TIE : lowest(n);
    case Q_CHORD: return chord_of(n);
    case Q_LONG:
        for (s = sq_cur + 1; s < pat()->len && pat()->n[s][0] == SQ_TIE; s++)
            ;
        return s - sq_cur;
    case Q_PAT: return trk()->at + 1;
    case Q_LEN: return pat()->len;
    default: return 0;
    }
}

static void step_put(int id, int v)
{
    uint8_t *n = pat()->n[sq_cur];
    int i, low = lowest(n), s;
    switch (id) {
    case Q_NOTE:
        if (!v) {
            sq_wipe(sq_cur);
        } else if (!low) {               /* (a rest: what was put in last) */
            sq_wipe(sq_cur);
            n[0] = (uint8_t)fresh_note();
        } else {
            for (i = 0; i < SQ_POLY; i++)
                if (n[i])
                    n[i] = (uint8_t)(n[i] + v - low > 127 ? 127 : n[i] + v - low);
            last_note[ED] = (uint8_t)v;
        }
        break;
    case Q_CHORD: chord_put(n, low ? low : fresh_note(), v); break;
    case Q_LONG:
        for (s = sq_cur + 1; s < pat()->len; s++) {
            uint8_t *x = pat()->n[s];
            if (s < sq_cur + v && step_empty(x))
                x[0] = SQ_TIE;
            else if (s >= sq_cur + v && x[0] == SQ_TIE)
                x[0] = 0;
            else if (x[0] != SQ_TIE)     /* another note: no longer than to there */
                break;
        }
        break;
    case Q_PAT: trk()->at = (uint8_t)(v - 1); break;
    case Q_LEN: pat()->len = (uint8_t)v; break;
    default: break;
    }
    if (sq_cur >= pat()->len)
        sq_cur = 0;
}
