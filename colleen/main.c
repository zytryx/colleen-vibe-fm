/* SPDX-License-Identifier: GPL-3.0-or-later */
/* COLLEEN for the VIBE FM: the FM-1's COLLEEN (an Atari's POKEY as a four-track groovebox, a synth and a tune player) on the
 * VIBE FM's controls and screen.
 *
 * Two flows. vibe_on_audio (sound.h) makes the sound and keeps the time; everything else here is the control flow: the controls,
 * the screens, the patterns, the tunes' files. What passes between them is at the top of sound.h and in player.h. */
#include "vibe.h"
#include "vibe_gfx.h"
#include "player.h"
#include "synth.h"
#include "presets.h"
#include "fastmath.h"
#include "rate.h"
#include "house.h"
#include "look.h"
#include "cpu/string.h"
int strncmp(const char *a, const char *b, size_t n);

VIBE_PARALLEL_AUDIO

#include "sound.h"
#include "params.h"
#include "grid.h"
#include "files.h"

/* ------------------------------------------------------------------- pages --- */
enum { G_SOUND, G_ENV, G_LFO, G_ARP, G_FX, G_SEQ, G_TUNE, NGROUP };
enum { TAB_PLAYER, TAB_FILES, TAB_SUBS };
#define O4(k) {OWN(k), OWN((k) + 1), OWN((k) + 2), OWN((k) + 3)}
#define Q4(k) {(k), (k) + 1, (k) + 2, (k) + 3}
typedef struct { const char *name; int16_t it[4]; } tab_t;
static const tab_t TABS[NGROUP][7] = {
    {{"OSC", O4(S_WAVE)}, {"SUB 1", O4(S_SUB)}, {"SUB 2", O4(S_SUB2)}, {"FILTER", O4(S_CUT)}},
    {{"ENVELOPE", O4(S_ATT)}},
    {{"MOTION", O4(S_RATE)}},
    {{"ARP + PLAY", O4(S_ARP)}},
    {{"EFFECTS", O4(T_DRIVE)}, {"ECHO + ROOM", {P_TIME, P_REPEAT, P_ROOM, OWN(T_TONE)}}, {"TRACK", {OWNM(M_LEVEL), OWNM(M_PAN), OWN(T_CRUSH), OWN(T_PHASER)}}},
    {{"STEP", {Q_NOTE, Q_CHORD, Q_LONG, OWNG}}, {"PATTERN", {Q_PAT, Q_LEN, P_SWING, P_TEMPO}}, {"MIX", {OWNM(M_LEVEL), OWNM(M_PAN), OWN(T_DELAY), OWN(T_REVERB)}}},
    {{"PLAYER", Q4(Q_CV)}, {"FILES", {0, 0, 0, 0}}, {"SUBS", Q4(Q_CH)}, {"CH FX 1", Q4(Q_CH + C_DRIVE)}, {"CH FX 2", Q4(Q_CH + C_DELAY)},
     {"FX 1", Q4(Q_FX)}, {"FX 2", Q4(Q_FX + 4)}}};
static const uint8_t NTAB[NGROUP] = {4, 1, 1, 1, 3, 3, 7};
static const char *const GROUP_NAME[NGROUP] = {"SOUND", "ENV", "LFO", "ARP", "FX", "SEQ", "TUNE"};

static struct {
    uint8_t group, tab[NGROUP], help, boot, dirty;
    char msg[2][24];
    uint32_t msg_until, boot_at, dirty_at;
    float turn[VE_COUNT];
} ui;
static uint8_t st_pre[SY_PART], st_oct[SY_PART];
static uint8_t whose[128], pad_note[16], pad_trk[16];                /* each sounding note's track: another may be chosen when it ends */

static uint32_t ms(void) { return (uint32_t)(vibe_frames() * 1000u / (uint64_t)SR); }
static int tab(void) { return ui.tab[ui.group]; }
static const tab_t *page(void) { return &TABS[ui.group][tab()]; }
static int in_files(void) { return ui.group == G_TUNE && tab() == TAB_FILES; }

static void dirty(void)
{
    ui.dirty = 1;
    ui.dirty_at = ms();
}

static void say(const char *a, const char *b)
{
    copy(ui.msg[0], a, sizeof ui.msg[0]);
    copy(ui.msg[1], b, sizeof ui.msg[1]);
    ui.msg_until = ms() + 1200u;
}
static void say_n(const char *a, int n, const char *b)
{
    char t[24];
    copy(t, a, 16);
    cat_num(t, n, 1);
    say(t, b);
}

/* ------------------------------------------------------------ tracks, sounds --- */
static void track_set(int t)
{
    ctl.edit = (uint8_t)(t < 0 ? 0 : t >= SY_PART ? SY_PART - 1 : t);
    vibe_keys_octave(st_oct[ED]);
    if (sq_cur >= pat()->len)
        sq_cur = 0;
    sq_held = sq_sure = 0;
    vibe_param_set(P_SEL, (float)ED + 1.0f);
    dirty();
}

static void preset_load(uint32_t t, uint32_t n)      /* the echo and the room are the other tracks' too: they stay when used */
{
    static const uint8_t K[5] = {FX_DRIVE, FX_CHORUS, FX_DELAY, FX_REVERB, FX_TONE};
    uint32_t i, dly = 0, rev = 0;
    st_pre[t] = (uint8_t)n;
    for (i = 0; i < SY_PART; i++)
        if (i != t) {
            dly |= ctl.ch[CH_TRK + i][C_DELAY] > 0;
            rev |= ctl.ch[CH_TRK + i][C_REVERB] > 0;
        }
    for (i = 0; i < NSYN; i++)
        put((int)(TP * t + i), PRESET[n].s[i], 1);
    for (i = 0; i < 5u; i++)
        put((int)(TP * t + T_DRIVE + i), PRESET[n].fx[K[i]], 1);
    put((int)(TP * t + T_CRUSH), 0, 1);
    put((int)(TP * t + T_PHASER), 0, 1);
    if (!dly) {
        put(P_TIME, PRESET[n].fx[FX_TIME], 1);
        put(P_REPEAT, PRESET[n].fx[FX_REPEAT], 1);
    }
    if (!rev)
        put(P_ROOM, PRESET[n].fx[FX_ROOM], 1);
    VIBE_RELEASE();
    ctl_again[t]++;
    dirty();
}

/* --------------------------------------------------------------- what is kept --- */
#define SAVE_MAGIC 0x31564C43u           /* "CLV1" */
typedef struct {
    uint32_t magic, size;
    int16_t set[SY_PART][NSYN], ch[CH_ALL][NCHP], tone[SY_PART], fx[2][NFX];
    uint8_t mute[SY_PART], solo[SY_PART], pre[SY_PART], oct[SY_PART], edit, wide, song, has_tune;
    groove_t sq;
} save_t;
static save_t sv;

static void save(void)
{
    uint32_t i, k;
    memset(&sv, 0, sizeof sv);
    sv.magic = SAVE_MAGIC;
    sv.size = sizeof sv;
    for (i = 0; i < SY_PART; i++) {
        for (k = 0; k < NSYN; k++)
            sv.set[i][k] = ctl.set[i][k];
        sv.tone[i] = ctl.tone[i];
        sv.mute[i] = ctl.mute[i];
        sv.solo[i] = ctl.solo[i];
        sv.pre[i] = st_pre[i];
        sv.oct[i] = st_oct[i];
    }
    for (i = 0; i < CH_ALL; i++)
        for (k = 0; k < NCHP; k++)
            sv.ch[i][k] = ctl.ch[i][k];
    for (k = 0; k < 2u * NFX; k++)
        sv.fx[k / NFX][k % NFX] = ctl.fx[k / NFX][k % NFX];
    sv.edit = ctl.edit;
    sv.wide = pl.wide;
    sv.song = (uint8_t)pl.song;
    sv.has_tune = tune_n > 0;
    sv.sq = sq;
    ui.dirty = 0;
    if (vibe_store_write("colleen.set", &sv, sizeof sv) != 0)
        vibe_log("COLLEEN: the settings could not be kept");
}

static int within(int v, int lo, int hi) { return v >= lo && v <= hi; }
static int save_good(void)
{
    uint32_t i, k;
    if (sv.magic != SAVE_MAGIC || sv.size != sizeof sv || !sq_good(&sv.sq) || sv.edit >= SY_PART || sv.wide > 1u)
        return 0;
    for (i = 0; i < SY_PART; i++) {
        for (k = 0; k < NSYN; k++)
            if (!within(sv.set[i][k], (int)PARAMS[k].min, (int)PARAMS[k].max))
                return 0;
        if (!within(sv.tone[i], 0, 100) || sv.mute[i] > 1u || sv.solo[i] > 1u || sv.pre[i] >= NPRESET || sv.oct[i] > 7u)
            return 0;
    }
    for (i = 0; i < CH_ALL; i++)
        for (k = 0; k < NCHP; k++)
            if (!within(sv.ch[i][k], k == C_APART || k == C_PAN || k == C_LEVEL ? -100 : 0, k == C_OCT2 ? 2 : 100))
                return 0;
    for (k = 0; k < 2u * NFX; k++)
        if (!within(sv.fx[k / NFX][k % NFX], 0, 100))
            return 0;
    return 1;
}

static int load(void)                    /* 1: there was something; the tune's song */
{
    uint32_t i, k;
    if (vibe_store_read("colleen.set", &sv, sizeof sv) != (int)sizeof sv || !save_good())
        return 0;
    for (i = 0; i < SY_PART; i++) {
        for (k = 0; k < NSYN; k++)
            ctl.set[i][k] = sv.set[i][k];
        ctl.tone[i] = sv.tone[i];
        ctl.mute[i] = sv.mute[i];
        ctl.solo[i] = sv.solo[i];
        st_pre[i] = sv.pre[i];
        st_oct[i] = sv.oct[i];
    }
    for (i = 0; i < CH_ALL; i++)
        for (k = 0; k < NCHP; k++)
            ctl.ch[i][k] = sv.ch[i][k];
    for (k = 0; k < 2u * NFX; k++)
        ctl.fx[k / NFX][k % NFX] = sv.fx[k / NFX][k % NFX];
    sq = sv.sq;
    ctl.edit = sv.edit;
    pl.wide = sv.wide;
    if (sv.has_tune) {
        tune_n = vibe_store_read("tune.sap", tune, TUNE_MAX);
        tune_n = tune_n < 0 ? 0 : tune_n;
    }
    return 1;
}

/* the Editor's small picture: the envelope of the tab's track */
static int env_curve(const char *t, const char *card, float *p, int max)
{
    const volatile int16_t *q = ctl.set[*t >= '1' && *t <= '4' ? *t - '1' : 0];
    int i, a = 2 + q[S_ATT] / 8, d = 4 + q[S_DEC] / 7, r = 4 + q[S_REL] / 7, n = max < 60 ? max : 60;
    float s = 0.01f * (float)q[S_SUS], y = 0.0f;
    (void)card;
    for (i = 0; i < n; i++) {
        y = i < a ? (float)(i + 1) / (float)a : i < 40 ? s + (y - s) * (1.0f - 3.0f / (float)d * 0.7f) : y * (1.0f - 3.0f / (float)r * 0.7f);
        p[i] = y < 0.0f ? 0.0f : y > 1.0f ? 1.0f : y;
    }
    return n;
}

void vibe_on_init(float sample_rate)
{
    static const int16_t FX0[NFX] = {0, 0, 0, 0, 60, 35, 40, 100};   /* a tune as it is; the lengths ready to use */
    static const struct { uint8_t preset, oct; } FIRST[SY_PART] = {{0, 1}, {1, 0}, {35, 1}, {32, 1}};       /* PURE KEYS, POKEY BASS, STAB CHORD, DRUM KIT */
    uint32_t i;
    int had;
    SR = sample_rate;
    rt_set(sample_rate);
    pl_boot();
    sq_defaults();
    vibe_notes(VIBE_NOTES | VIBE_NOTES_OWN_OCTAVE);
    vibe_params(PARAMS, NPARAM);
    vibe_param_groups(GROUPS);
    vibe_editor_cards(CARDS, sizeof CARDS / sizeof CARDS[0]);
    vibe_editor_accent(C_ORANGE);
    vibe_editor_curve("ENVELOPE", env_curve);
    for (i = 0; i < SY_PART; i++)
        vibe_editor_tab_color(TRK_NAME[i], TRK_RGB[i]);
    for (i = 0; i < NFX; i++) {
        ctl.fx[0][i] = FX0[i];
        ctl.fx[1][i] = i == FX_TONE ? 100 : 0;
    }
    for (i = 0; i < SY_PART; i++) {
        preset_load(i, FIRST[i].preset);
        st_oct[i] = FIRST[i].oct;
    }
    had = load();
    for (i = 0; i < NPARAM; i++)
        vibe_param_set((int)i, seen((int)i));
    vibe_keys_octave(st_oct[ED]);
    vf_mode(VF_ON_HOLD);
    can_add = vibe_media_add(0) == 1;
    files_poll();
    tune_open(had ? sv.song : 0);        /* ready: PLAY starts it, nothing else */
    (void)files_dropped();
    ui.boot = 1;
    ui.boot_at = 0;
    ui.dirty = 0;
    ui.msg_until = 0;
}

/* --------------------------------------------------------------- the controls --- */
static void go(int g)                    /* a page's key: to it, and on it to its next tab */
{
    ui.tab[g] = ui.group == g ? (uint8_t)((ui.tab[g] + 1u) % NTAB[g]) : ui.tab[g];
    ui.group = (uint8_t)g;
    sq_sure = 0;
}

static void groove_stop(void)
{
    sq_own = 0;
    sq_held = 0;
}

static void groove_play(void)
{
    const vibe_transport_info *tp = vibe_transport();
    int host = tp->has && tp->playing;
    if (sq_live) {
        sq_hold = (uint8_t)host;         /* (the host may go on without it) */
        groove_stop();
        if (tp->has)
            vibe_transport_ask_play(0);
        say("STOPPED", "");
        return;
    }
    if (sq_empty() && !sq_rec) {
        say("NO NOTES", "PRESS REC");
        return;
    }
    pl.run = 0;                          /* one of the two */
    sq_hold = 0;
    sq_held = 0;
    if (!host) {
        sq_go++;
        VIBE_RELEASE();
        sq_own = 1;
        if (tp->has)
            vibe_transport_ask_play(1);
    }
    say("PLAY", "");
}

static void tune_play(void)
{
    if (tune_err) {
        say("CANNOT PLAY", "");
        return;
    }
    if (!pl.run) {
        groove_stop();
        sq_hold = 1;
    }
    pl.run = !pl.run;
    say(pl.run ? "PLAY" : "PAUSE", "");
}

static void stop_all(void)               /* STOP; once more: silence */
{
    uint32_t i;
    int was = sq_live || pl.run;
    const vibe_transport_info *tp = vibe_transport();
    if (sq_live) {
        sq_hold = tp->has && tp->playing;
        if (tp->has)
            vibe_transport_ask_play(0);
    }
    groove_stop();
    if (pl.run || ui.group == G_TUNE) {  /* back to its start */
        pl.run = 0;
        tune_open((int)pl.song);
    }
    for (i = 0; i < SY_PART; i++)
        note_put(N_QUIET, i, 0, 0);
    if (!was)
        ctl_kill++;
    say("STOPPED", "");
}

static void note(int n, int down, float vel)         /* the chosen track plays it; recording, it is written too */
{
    uint32_t v = (uint32_t)(vel * 127.0f + 0.5f);
    n &= 127;
    if (down) {
        whose[n] = ctl.edit;
        note_put(N_ON, ED, (uint32_t)n, v < 1u ? 1u : v > 127u ? 127u : v);
        if (n)
            last_note[ED] = (uint8_t)n;
    } else {
        note_put(N_OFF, whose[n], (uint32_t)n, 0);
    }
    if (sq_rec)
        sq_key(n, down);
}

static void midi(const uint8_t *m)
{
    uint32_t i;
    if ((m[0] & 0xF0u) == 0xE0u)
        ctl_bend = ((float)(m[2] << 7 | m[1]) - 8192.0f) * (2.0f / 8192.0f);
    if ((m[0] & 0xF0u) != 0xB0u)
        return;
    if (m[1] == 1u)
        ctl_mod = (float)m[2] * (1.0f / 127.0f);
    for (i = 0; i < SY_PART; i++) {
        if (m[1] == 64u && (m[2] < 64u || i == ED))  /* down for this track, up for all */
            note_put(N_PEDAL, i, 0, m[2] >= 64u);
        if (m[1] == 120u || m[1] == 123u)
            note_put(N_QUIET, i, 0, 0);
    }
}

static void pad(int id, int down, float vel)
{
    if (ui.group == G_SEQ && !sq_rec) {              /* the sixteen steps shown */
        int s = (sq_cur & 16) + id;
        if (down && s < pat()->len) {
            sq_cur = s;
            step_toggle(s);
        }
        return;
    }
    if (down) {
        vibe_scale_info sc;
        (void)vibe_scale(&sc);
        pad_note[id] = (uint8_t)(is_kit(ED) ? 48 + id : vibe_scale_note(&sc, id, 12 * st_oct[ED] + 36) & 127);
        pad_trk[id] = ctl.edit;
        note(pad_note[id], 1, vel);
    } else if (pad_note[id]) {
        whose[pad_note[id]] = pad_trk[id];
        note(pad_note[id], 0, 0.0f);
        pad_note[id] = 0;
    }
}

static void open_row(int i)
{
    if (row_open(i))
        ui.tab[G_TUNE] = TAB_PLAYER;
    else if (i < nrow)
        sel = 0;
}

static void mute(int t)
{
    put(P_MIX + 4 * t + M_MUTE, !ctl.mute[t], 1);
    say_n("TRACK ", t + 1, ctl.mute[t] ? "MUTED" : "ON");
}

static void soft(int k)                  /* F1..F6 */
{
    int sure = sq_sure, i;
    sq_sure = 0;
    if (ui.group == G_SEQ) {
        switch (k) {
        case 0:                          /* a rest */
        case 1:                          /* a tie: what sounds goes on */
            sq_wipe(sq_cur);
            if (k)
                pat()->n[sq_cur][0] = SQ_TIE;
            sq_cur = (sq_cur + 1) % pat()->len;
            dirty();
            break;
        case 2: mute((int)ED); break;
        case 3:
            if (!sure) {
                sq_sure = 1;
                say("CLEAR AGAIN", "TO WIPE");
                break;
            }
            for (i = 0; i < SQ_LEN; i++)
                sq_wipe(i);
            sq_cur = 0;
            dirty();
            say("WIPED", "");
            break;
        case 4: clip = *pat(); say("COPIED", ""); break;
        default:
            if (!clip.len) {
                say("NOTHING", "COPIED");
                break;
            }
            for (i = 0; i < SQ_LEN * SQ_POLY; i++)
                pat()->n[i / SQ_POLY][i % SQ_POLY] = clip.n[i / SQ_POLY][i % SQ_POLY];
            pat()->len = clip.len;
            if (sq_cur >= clip.len)
                sq_cur = 0;
            dirty();
            say("PASTED", "");
            break;
        }
        return;
    }
    if (in_files()) {
        if (k == 0 && !folder_up())
            ui.tab[G_TUNE] = TAB_PLAYER;
        if (k == 4 && (!can_add || vibe_media_add(1) != 1))
            say("NOT HERE", "");
        if (k == 5)
            open_row(sel);
        return;
    }
    if (ui.group == G_TUNE) {
        if (k < 4) {
            uint8_t b = (uint8_t)(1u << ((chan & 4) + k));
            pl.mute ^= b;
            say_n("CHANNEL ", (chan & 4) + k + 1, pl.mute & b ? "OFF" : "ON");
        } else if (k == 4) {
            pl.wide ^= 1u;
            say(pl.wide ? "WIDE" : "AS THE TUNE", "");
            dirty();
        } else if (tab() >= TAB_SUBS && tab() < TAB_SUBS + 3) {      /* this channel as it was */
            for (i = 0; i < NCHP; i++)
                ctl.ch[chan][i] = 0;
            dirty();
            say_n("CHANNEL ", chan + 1, "AS IT WAS");
        } else {
            tune_open((int)pl.song);
            say("FROM THE START", "");
        }
        return;
    }
    if (k < 4) {
        mute(k);
    } else if (k == 4) {
        put(OWNM(M_SOLO), !ctl.solo[ED], 1);
        say_n("TRACK ", (int)ED + 1, ctl.solo[ED] ? "SOLO" : "NO SOLO");
    } else {
        put(OWN(S_STEPS), !ctl.set[ED][S_STEPS], 1);
        say("LOUDNESS", STEPS_NAME[ctl.set[ED][S_STEPS]]);
    }
}

static void octave(int d)
{
    char t[8] = "";
    int o = st_oct[ED] + d;
    st_oct[ED] = (uint8_t)(o < 0 ? 0 : o > 6 ? 6 : o);
    vibe_keys_octave(st_oct[ED]);
    cat_num(t, st_oct[ED] - 1, 1);
    dirty();
    say("OCTAVE", t);
}

static void button(int b)
{
    if (b == VB_HOME) {
        ui.help = !ui.help;
        return;
    }
    if (ui.help && b == VB_RETURN) {
        ui.help = 0;
        return;
    }
    if (b >= VB_K1 && b <= VB_K6) {
        ui.help = 0;
        go(b - VB_K1);
        return;
    }
    if (b <= VB_F6) {
        soft(b);
        return;
    }
    switch (b) {
    case VB_MENU: ui.help = 0; go(G_TUNE); break;
    case VB_RETURN:
        if (in_files() && folder_up())
            break;
        ui.group = G_SOUND;
        ui.tab[G_SOUND] = 0;
        break;
    case VB_LEFT:
    case VB_RIGHT:
        if (ui.group == G_TUNE)
            tune_step(b == VB_LEFT ? -1 : 1);
        else
            put(P_SEL, (int)ED + (b == VB_LEFT ? 0 : 2), 1);
        break;
    case VB_OCT_DOWN: octave(-1); break;
    case VB_OCT_UP: octave(1); break;
    case VB_PLAY:
        if (ui.group == G_TUNE)
            tune_play();
        else
            groove_play();
        break;
    case VB_STOP: stop_all(); break;
    case VB_REC:
        if (!sq_rec) {
            ui.group = G_SEQ;
            pl.run = 0;
        }
        sq_rec = !sq_rec;
        sq_held = 0;
        say("REC", sq_rec ? "ON" : "OFF");
        break;
    case VB_ENTER:
    case VB_DATA_PUSH:
        if (ui.group == G_SEQ)
            step_toggle(sq_cur);
        else if (in_files())
            open_row(sel);
        break;
    default: break;
    }
}

static void turn(int k, int e)
{
    char t[16];
    int id, lo, hi, n;
    if (k <= VE_4) {
        if (in_files())
            return;
        id = page()->it[k];
        range(id, &lo, &hi);
        put(id, get(id) + e * (!names(id, &n) && hi == 100 && lo <= 10 ? 2 : 1), 1);
        if (real(id) == P_TEMPO && vibe_transport()->has)
            vibe_transport_ask_tempo((float)sq.tempo);
        if (real(id) == OWN(0) - 1000 + (int)ED * TP + S_CUT && e < 0 && ctl.set[ED][S_FILT] == F_OFF && !is_kit(ED))
            put(OWN(S_FILT), F_LOW, 1);  /* so that it does something */
        value(id, t);
        say(name(id), t);
        return;
    }
    if (ui.group == G_TUNE) {
        if (k == VE_A) {
            chan = chan + e < 0 ? 0 : chan + e >= 4 * pl.n ? 4 * pl.n - 1 : chan + e;
            say_n("CHANNEL ", chan + 1, "");
        } else if (in_files()) {
            sel = sel + e < 0 ? 0 : sel + e >= nrow ? (nrow ? nrow - 1 : 0) : sel + e;
        } else if (k == VE_B) {
            tune_step(e < 0 ? -1 : 1);
        } else if (!tune_err) {
            int s = (int)pl.song + e;
            s = s < 1 ? 1 : s > pl.in.songs ? pl.in.songs : s;
            if (s != (int)pl.song)
                tune_open(s);
            dirty();
            say_n("SONG ", s, "");
        }
        return;
    }
    if (ui.group == G_SEQ && k != VE_DATA) {
        if (k == VE_A) {
            int l = pat()->len;
            sq_cur = ((sq_cur + e) % l + l) % l;
            sq_held = 0;
        } else {
            put(Q_NOTE, get(Q_NOTE) + e, 1);
            value(Q_NOTE, t);
            say("NOTE", t);
        }
        return;
    }
    if (k == VE_A) {
        put(P_SEL, (int)ED + 1 + e, 1);
        say_n("TRACK ", (int)ED + 1, PRESET[st_pre[ED]].name);
    } else if (k == VE_B) {
        preset_load(ED, (uint32_t)(((int)st_pre[ED] + e) % NPRESET + NPRESET) % (uint32_t)NPRESET);
    } else {
        put(Q_PAT, get(Q_PAT) + e, 1);
        say_n("PATTERN ", get(Q_PAT), "");
    }
}

/* what can be touched: noted as it is drawn */
enum { H_TRACK = 1, H_TAB = 10, H_PLAY = 20, H_PRESET, H_ROW = 30, H_STEP = 100 };
static struct { int16_t id, x, y, w, h; } hit[96];
static int nhit;
static void hot(int id, int x, int y, int w, int h, int focus)
{
    if (nhit < 96) {
        hit[nhit].id = (int16_t)id;
        hit[nhit].x = (int16_t)x;
        hit[nhit].y = (int16_t)y;
        hit[nhit].w = (int16_t)w;
        hit[nhit++].h = (int16_t)h;
    }
    if (focus)
        vf_button(id, x, y, w, h);
}

static void press(int id)
{
    if (id >= H_STEP) {
        int t = (id - H_STEP) / 16, s = (sq_cur & 16) + (id - H_STEP) % 16;
        if (t != (int)ED)
            put(P_SEL, t + 1, 1);
        if (s < pat()->len) {
            sq_cur = s;
            step_toggle(s);
        }
    } else if (id >= H_ROW) {
        open_row(top + id - H_ROW);
    } else if (id == H_PLAY) {
        button(VB_PLAY);
    } else if (id == H_PRESET) {
        turn(VE_B, 1);
    } else if (id >= H_TAB) {
        ui.tab[ui.group] = (uint8_t)(id - H_TAB);
        sq_sure = 0;
    } else {
        put(P_SEL, id - H_TRACK + 1, 1);
    }
}

void vibe_on_event(const vibe_event *e)
{
    int id = 0, r, i;
    if (e->type == VIBE_EV_PAD || e->type == VIBE_EV_BUTTON || e->type == VIBE_EV_ENCODER || e->type == VIBE_EV_NOTE || e->type == VIBE_EV_TOUCH) {
        if (ui.boot && (e->type == VIBE_EV_ENCODER || e->down))
            ui.boot = 0;                 /* the start's screen goes; what was touched does its work all the same */
    }
    r = vf_event(e, &id);
    if (r == VF_PRESS)
        press(id);
    if (r != VF_NO)
        return;
    switch (e->type) {
    case VIBE_EV_NOTE: note(e->id, e->down, e->value); break;
    case VIBE_EV_PAD:
        if (e->id < 16)
            pad(e->id, e->down, e->value);
        break;
    case VIBE_EV_MIDI: midi(e->midi); break;
    case VIBE_EV_PEDAL:
        if (e->id == VIBE_PEDAL_SWITCH)
            midi((const uint8_t[3]){0xB0, 64, e->down ? 127 : 0});
        break;
    case VIBE_EV_BUTTON:
        if (e->down)
            button(e->id);
        break;
    case VIBE_EV_ENCODER:
        if (e->id >= VE_COUNT)
            break;
        ui.turn[e->id] += e->value;
        i = (int)ui.turn[e->id];
        ui.turn[e->id] -= (float)i;
        if (i)
            turn(e->id, i);
        break;
    case VIBE_EV_TOUCH:
        if (e->id != VIBE_TOUCH_DOWN)
            break;
        if (ui.help) {
            ui.help = 0;
            break;
        }
        for (i = 0; i < nhit; i++)
            if (VIBE_TOUCH_X(e) >= hit[i].x && VIBE_TOUCH_X(e) < hit[i].x + hit[i].w && VIBE_TOUCH_Y(e) >= hit[i].y &&
                VIBE_TOUCH_Y(e) < hit[i].y + hit[i].h) {
                press(hit[i].id);
                break;
            }
        break;
    case VIBE_EV_PARAM: from_host(e->id, e->value); break;
    case VIBE_EV_TRANSPORT:
        if (e->id == VIBE_TRANSPORT_PLAY) {
            sq_hold = 0;
            if (!e->down)
                sq_own = 0;
        }
        break;
    case VIBE_EV_MEDIA:
        if (e->id == VIBE_MEDIA_EV_SOURCES)
            src_want = 1;
        if (e->id == VIBE_MEDIA_EV_DROPPED && files_dropped()) {
            ui.group = G_TUNE;
            ui.tab[G_TUNE] = TAB_PLAYER;
        }
        files_poll();
        tune_poll();
        break;
    case VIBE_EV_SAVE: save(); break;
    default: break;
    }
}

#include "screens.h"
