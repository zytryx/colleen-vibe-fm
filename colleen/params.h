/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every setting by a number: those the host sees too (0..NPARAM-1, vibe_params: the ids are for ever), then the tune's and the
 * sequencer's own. Control flow only. Included by main.c. */
#pragma once

#define TP 36                            /* a track's: the synth's NSYN, then these */
enum { T_DRIVE = NSYN, T_CHORUS, T_DELAY, T_REVERB, T_TONE, T_CRUSH, T_PHASER };
_Static_assert(T_PHASER + 1 == TP, "a track's settings");
enum { P_MIX = 4 * TP, P_SEL = P_MIX + 16, P_TIME, P_REPEAT, P_ROOM, P_TEMPO, P_SWING, P_GATE, NPARAM = P_GATE + 4,
       Q_FX = 200, Q_CH = 220, Q_CV = 240, Q_NOTE = 250, Q_CHORD, Q_LONG, Q_PAT, Q_LEN };
enum { M_LEVEL, M_PAN, M_MUTE, M_SOLO };
#define OWN(k) (1000 + (k))              /* on a page: the chosen track's */
#define OWNM(k) (1100 + (k))
#define OWNG 1200
#define ED ((uint32_t)ctl.edit)

static const char *const WAVE_NAME[NWAVE] = {"PURE", "BUZZ", "BASS", "REED", "RASP", "DIRT", "NOISE"};
static const char *const SHAPE_NAME[NSHAPE] = {"SQUARE", "SAW", "TRI"};
static const char *const MODE_NAME[NMODE] = {"POLY", "MONO", "UNISON", "KIT"};
static const char *const FILT_NAME[NFILT] = {"OFF", "LOW", "BAND", "HIGH", "POKEY"};
static const char *const ARP_NAME[NARP] = {"OFF", "CHORD", "UP", "DOWN", "UP+DN", "RANDOM"};
static const char *const BELOW_NAME[3] = {"0", "-1", "-2"}, *const TUNE_NAME[NTUNE] = {"16-BIT", "64K", "15K"};
static const char *const STEPS_NAME[2] = {"SMOOTH", "16 STEP"}, *const ONOFF[2] = {"OFF", "ON"}, *const TRK_NAME[4] = {"1", "2", "3", "4"};
#define NCHORD 11
static const char *const CHORD_NAME[NCHORD + 1] = {"ONE", "OCTAVE", "FIFTH", "5TH+8", "MAJOR", "MINOR", "SUS 4", "MAJ 7", "MIN 7", "DOM 7", "DIM", "OWN"};

static const char *const T_NAME[TP] = {
    "WAVE", "OSC 2", "INTERVAL", "DETUNE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "CUTOFF", "RESO", "FILTER", "SWEEP", "RATE", "VIBRATO",
    "WAH", "FALL", "ARP", "SPEED", "GLIDE", "MODE", "SUB 1", "SHAPE", "OCTAVE", "DETUNE", "SUB 2", "SHAPE", "OCTAVE", "TUNING", "LOUDNESS",
    "DRIVE", "CHORUS", "DELAY", "REVERB", "TONE", "CRUSH", "PHASER"};
static const char *const M_NAME[4] = {"VOLUME", "PAN", "MUTE", "SOLO"};
static const char *const FX_NAME[NFX] = {"DRIVE", "CHORUS", "DELAY", "REVERB", "TIME", "REPEAT", "ROOM", "TONE"};
static const char *const C_NAME[C_LEVEL + 1] = {"SUB 1", "SUB 2", "OCT 2", "DETUNE", "DRIVE", "CRUSH", "PHASER", "TREMOLO", "DELAY", "REVERB", "PAN", "VOLUME"};

/* ------------------------------------------------------------ the host's list --- */
#define V(t, i, n) { "t" t "_" i, "T" t " " n, 0.0f, 100.0f, 0.0f, "", 0, 0 }
#define B(t, i, n, r) { "t" t "_" i, "T" t " " n, -r, r, 0.0f, "", 0, 0 }
#define L(t, i, n, names, c) { "t" t "_" i, "T" t " " n, 0.0f, (c) - 1.0f, 0.0f, "", c, names }
#define TRACK_P(t) \
    L(t, "wave", "Wave", WAVE_NAME, NWAVE), V(t, "osc2", "Osc 2"), B(t, "interval", "Interval", 24.0f), V(t, "detune", "Detune"), \
    V(t, "attack", "Attack"), V(t, "decay", "Decay"), V(t, "sustain", "Sustain"), V(t, "release", "Release"), \
    V(t, "cutoff", "Cutoff"), V(t, "reso", "Reso"), L(t, "filter", "Filter", FILT_NAME, NFILT), B(t, "sweep", "Sweep", 100.0f), \
    V(t, "lfo_rate", "LFO rate"), V(t, "vibrato", "Vibrato"), V(t, "wah", "Wah"), V(t, "fall", "Fall"), \
    L(t, "arp", "Arp", ARP_NAME, NARP), V(t, "arp_speed", "Arp speed"), V(t, "glide", "Glide"), L(t, "mode", "Mode", MODE_NAME, NMODE), \
    V(t, "sub1", "Sub 1"), L(t, "sub1_shape", "Sub 1 shape", SHAPE_NAME, NSHAPE), L(t, "sub1_oct", "Sub 1 octave", BELOW_NAME, 3), \
    B(t, "sub_detune", "Sub detune", 100.0f), \
    V(t, "sub2", "Sub 2"), L(t, "sub2_shape", "Sub 2 shape", SHAPE_NAME, NSHAPE), L(t, "sub2_oct", "Sub 2 octave", BELOW_NAME, 3), \
    L(t, "tuning", "Tuning", TUNE_NAME, NTUNE), L(t, "loudness", "Loudness", STEPS_NAME, 2), \
    V(t, "drive", "Drive"), V(t, "chorus", "Chorus"), V(t, "delay", "Delay"), V(t, "reverb", "Reverb"), V(t, "tone", "Tone"), \
    V(t, "crush", "Crush"), V(t, "phaser", "Phaser")
#define MIX_P(t) \
    { "mix_" t "_level", "Track " t " level", 0.0f, 1.0f, 0.5f, "", 0, 0 }, { "mix_" t "_pan", "Track " t " pan", -1.0f, 1.0f, 0.0f, "", 0, 0 }, \
    { "mix_" t "_mute", "Track " t " mute", 0.0f, 1.0f, 0.0f, "", 2, ONOFF }, { "mix_" t "_solo", "Track " t " solo", 0.0f, 1.0f, 0.0f, "", 2, ONOFF }
#define GATE_P(t) { "t" t "_gate", "T" t " Gate", 10.0f, 100.0f, 60.0f, "%", 0, 0 }
static const vibe_param PARAMS[NPARAM] = {
    TRACK_P("1"), TRACK_P("2"), TRACK_P("3"), TRACK_P("4"), MIX_P("1"), MIX_P("2"), MIX_P("3"), MIX_P("4"),
    { "mix_select", "Track", 1.0f, 4.0f, 1.0f, "", 4, TRK_NAME },
    { "echo_time", "Delay time", 0.0f, 100.0f, 50.0f, "", 0, 0 }, { "echo_repeat", "Delay repeat", 0.0f, 100.0f, 30.0f, "", 0, 0 },
    { "room", "Reverb room", 0.0f, 100.0f, 30.0f, "", 0, 0 },
    { "tempo", "Tempo", 40.0f, 240.0f, 120.0f, "BPM", 0, 0 }, { "swing", "Swing", 0.0f, 100.0f, 0.0f, "%", 0, 0 },
    GATE_P("1"), GATE_P("2"), GATE_P("3"), GATE_P("4")
};
#undef V
#undef B
#undef L
#define G4(t, n) t " · " n, t " · " n, t " · " n, t " · " n
#define TRACK_G(t) G4(t, "OSC"), G4(t, "ENVELOPE"), G4(t, "FILTER"), G4(t, "MOTION"), G4(t, "PLAY"), G4(t, "SUB 1"), t " · SUB 2", t " · SUB 2", \
    t " · SUB 2", t " · OSC", t " · OSC", G4(t, "EFFECTS"), t " · EFFECTS", t " · EFFECTS", t " · EFFECTS"
static const char *const GROUPS[NPARAM] = {
    TRACK_G("1"), TRACK_G("2"), TRACK_G("3"), TRACK_G("4"), G4("MIX", "TRACK 1"), G4("MIX", "TRACK 2"), G4("MIX", "TRACK 3"), G4("MIX", "TRACK 4"),
    "MIX · GROOVE", "MIX · DELAY + REVERB", "MIX · DELAY + REVERB", "MIX · DELAY + REVERB", "MIX · GROOVE", "MIX · GROOVE",
    G4("MIX", "GROOVE")
};
static const vibe_card CARDS[] = { { "OSC", 6, "a whole POKEY for each voice" }, { "ENVELOPE", 6, 0 }, { "FILTER", 6, "POKEY: the chip's own latch" },
    { "MOTION", 6, 0 }, { "PLAY", 4, 0 }, { "SUB 1", 4, 0 }, { "SUB 2", 4, 0 }, { "EFFECTS", 12, "this track's own" } };

/* ------------------------------------------------------------------- by number --- */
static void dirty(void);
static void track_set(int t);
static int step_get(int id);
static void step_put(int id, int v);
static int chan;                         /* the tune's channel at the panel, 0..7 */

static int real(int id)
{
    return id == OWNG ? P_GATE + (int)ED : id >= OWNM(0) ? P_MIX + 4 * (int)ED + id - OWNM(0) : id >= OWN(0) ? TP * (int)ED + id - OWN(0) : id;
}

static volatile int16_t *where(int id)   /* 0: not one of the 16-bit ones */
{
    static const uint8_t CHP[4] = {C_DRIVE, C_CHORUS, C_DELAY, C_REVERB};
    if (id < P_MIX) {
        int t = id / TP, k = id % TP;
        return k < NSYN ? &ctl.set[t][k] : k <= T_REVERB ? &ctl.ch[CH_TRK + (uint32_t)t][CHP[k - T_DRIVE]] : k == T_TONE ? &ctl.tone[t] :
               &ctl.ch[CH_TRK + (uint32_t)t][k == T_CRUSH ? C_CRUSH : C_PHASER];
    }
    if (id < P_SEL)
        return (id & 3) == M_LEVEL ? &ctl.ch[CH_TRK + (uint32_t)(id - P_MIX) / 4u][C_LEVEL] :
               (id & 3) == M_PAN ? &ctl.ch[CH_TRK + (uint32_t)(id - P_MIX) / 4u][C_PAN] : 0;
    if (id >= P_TIME && id <= P_ROOM)
        return &ctl.fx[1][FX_TIME + id - P_TIME];
    if (id >= Q_FX && id < Q_FX + NFX)
        return &ctl.fx[0][id - Q_FX];
    if (id >= Q_CH && id <= Q_CH + C_LEVEL)
        return &ctl.ch[chan][id - Q_CH];
    if (id >= Q_CV && id < Q_CV + 4)
        return &ctl.ch[(chan & 4) + id - Q_CV][C_LEVEL];
    return 0;
}
_Static_assert((P_MIX & 3) == 0, "id & 3 is which of the mixer's four");

static int get(int id)
{
    volatile int16_t *p;
    id = real(id);
    if ((p = where(id)) != 0)
        return *p;
    if (id >= P_MIX && id < P_SEL)
        return (id & 3) == M_MUTE ? ctl.mute[(id - P_MIX) / 4] : ctl.solo[(id - P_MIX) / 4];
    if (id >= P_GATE && id < NPARAM)
        return sq.t[id - P_GATE].gate;
    return id == P_SEL ? (int)ED + 1 : id == P_TEMPO ? sq.tempo : id == P_SWING ? sq.swing : step_get(id);
}

static const char *const *names(int id, int *n)      /* a setting with names, not numbers: them */
{
    id = real(id);
    if (id < P_MIX && PARAMS[id].choices) {
        *n = PARAMS[id].steps;
        return PARAMS[id].choices;
    }
    if (id == Q_CH + C_OCT2) {
        *n = 3;
        return BELOW_NAME;
    }
    if (id == Q_CHORD) {
        *n = NCHORD + 1;
        return CHORD_NAME;
    }
    return 0;
}

static void range(int id, int *lo, int *hi)
{
    int n, k = id - Q_CH;
    id = real(id);
    *lo = 0;
    *hi = 100;
    if (names(id, &n))
        *hi = id == Q_CHORD ? NCHORD - 1 : n - 1;
    else if (id < P_MIX)
        *lo = (int)PARAMS[id].min, *hi = (int)PARAMS[id].max;
    else if (id < P_SEL)
        (id & 3) >= M_MUTE ? (*hi = 1) : (*lo = -100);
    else if (id == P_SEL)
        *lo = 1, *hi = SY_PART;
    else if (id == P_TEMPO)
        *lo = 40, *hi = 240;
    else if (id >= P_GATE && id < NPARAM)
        *lo = 10;
    else if ((id >= Q_CH && id <= Q_CH + C_LEVEL && (k == C_APART || k == C_PAN || k == C_LEVEL)) || (id >= Q_CV && id < Q_CV + 4))
        *lo = -100;
    else if (id == Q_NOTE)
        *hi = 127;
    else if (id == Q_LONG)
        *lo = 1, *hi = SQ_LEN;
    else if (id == Q_PAT)
        *lo = 1, *hi = SQ_PATS;
    else if (id == Q_LEN)
        *lo = 1, *hi = SQ_LEN;
}

static float seen(int id)                /* as the host has it */
{
    float v = (float)get(id);
    return id >= P_MIX && id < P_SEL ? (id & 3) == M_LEVEL ? (v + 100.0f) * 0.005f : (id & 3) == M_PAN ? v * 0.01f : v : v;
}

/* tell: the host is to know (it was not the host's doing) */
static void put(int id, int v, int tell)
{
    volatile int16_t *p;
    int lo, hi;
    id = real(id);
    range(id, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == get(id))
        return;
    if ((p = where(id)) != 0)
        *p = (int16_t)v;
    else if (id >= P_MIX && id < P_SEL)
        *((id & 3) == M_MUTE ? &ctl.mute[(id - P_MIX) / 4] : &ctl.solo[(id - P_MIX) / 4]) = (uint8_t)v;
    else if (id >= P_GATE && id < NPARAM)
        sq.t[id - P_GATE].gate = (uint8_t)v;
    else if (id == P_TEMPO)
        sq.tempo = (uint8_t)v;
    else if (id == P_SWING)
        sq.swing = (uint8_t)v;
    else if (id == P_SEL)
        track_set(v - 1);
    else
        step_put(id, v);
    dirty();
    if (tell && id < NPARAM && id != P_SEL)
        vibe_param_set(id, seen(id));
}

static void from_host(int id, float v)
{
    if (id >= NPARAM)
        return;
    if (id >= P_MIX && id < P_SEL)
        v = (id & 3) == M_LEVEL ? v * 200.0f - 100.0f : (id & 3) == M_PAN ? v * 100.0f : v;
    put(id, (int)(v < 0.0f ? v - 0.5f : v + 0.5f), 0);
}

static const char *name(int id)
{
    id = real(id);
    return id < P_MIX ? T_NAME[id % TP] : id < P_SEL ? M_NAME[id & 3] : id == P_SEL ? "TRACK" : id < P_TEMPO ? FX_NAME[FX_TIME + id - P_TIME] :
           id == P_TEMPO ? "TEMPO" : id == P_SWING ? "SWING" : id < NPARAM ? "GATE" : id < Q_CH ? FX_NAME[id - Q_FX] : id < Q_CV ? C_NAME[id - Q_CH] :
           id < Q_NOTE ? (const char *const[4]){"CH 1 VOL", "CH 2 VOL", "CH 3 VOL", "CH 4 VOL"}[id - Q_CV] :
           (const char *const[5]){"NOTE", "CHORD", "LONG", "PATTERN", "LENGTH"}[id - Q_NOTE];
}

/* -------------------------------------------------------------------- text --- */
static void cat(char *d, const char *s)
{
    while (*d)
        d++;
    while ((*d++ = *s++) != 0)
        ;
}
static void cat_num(char *d, int v, int digits)
{
    char t[12];
    int n = 0;
    while (*d)
        d++;
    if (v < 0)
        *d++ = '-', v = -v;
    do
        t[n++] = (char)('0' + v % 10);
    while (((v /= 10) || n < digits) && n < 11);
    while (n)
        *d++ = t[--n];
    *d = 0;
}

static const char NOTE_N[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char DRUM_N[SY_DRUMS][6] = {"KICK", "RIM", "SNARE", "CLAP", "TOM L", "TOM M", "HAT", "TOM H", "BELL", "CRASH", "OPEN", "ZAP"};
static void cat_note(char *t, int n)     /* a MIDI note's name */
{
    if (n < 0 || n > 131)
        return;
    cat(t, NOTE_N[n % 12]);
    cat_num(t, n / 12 - 1, 1);
}
static int is_kit(uint32_t t) { return ctl.set[t][S_MODE] == M_KIT; }

static void value(int id, char *t)
{
    int n, v = get(id);
    const char *const *nm = names(id, &n);
    t[0] = 0;
    if (nm)
        cat(t, nm[v < 0 ? 0 : v >= n ? n - 1 : v]);
    else if (id == Q_NOTE) {
        if (v == 0 || v == (int)SQ_TIE)
            cat(t, v ? "TIE" : "REST");
        else if (is_kit(ED))
            cat(t, DRUM_N[v % SY_DRUMS]);
        else
            cat_note(t, v);
    } else
        cat_num(t, v, 1);
}
