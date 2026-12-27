/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screens. From the top: the case's plate with the tracks (y 6..36), the page's tabs (40..66), what the page is about
 * (70..198), the four values of encoders 1-4 (200..280), F1-F6 (284..314). Included by main.c. */
#pragma once

#define COL(k) (10 + 115 * (k))

static void head(void)
{
    char t[16];
    int i, x = 208;
    for (i = 0; i < 26; i++)
        box(10, 9 + i, 58, 1, rainbow((uint32_t)i * 112u / 26u));
    c8(76, 10, 2, 3, 9, "COLLEEN", K_INK);
    for (i = 0; i < SY_PART; i++, x += 38) {
        int k, loud = 0;
        for (k = 0; k < SY_VOX; k++)
            if (sy_of[k] == i && sy_note[k] && sy_level[k] > loud)
                loud = sy_level[k];
        t[0] = (char)('1' + i);
        t[1] = 0;
        cap(x, 9, 34, 26, i == (int)ED);
        c8(x + 5, 13, 2, 2, 1, t, ctl.mute[i] ? K_KEY_LO : K_PRINT);
        box(x + 24, 13, 6, 17, K_WELL);
        box(x + 24, 30 - loud * 17 / 255, 6, loud * 17 / 255, BOW[2 * i]);
        hot(H_TRACK + i, x, 9, 34, 26, 1);
    }
    t[0] = 0;
    cat_num(t, (int)((sq_bpm > 0.0f && (sq_live || sq_led) ? sq_bpm : (float)sq.tempo) + 0.5f), 1);
    c8(366, 10, 1, 2, 3, t, K_MUTE);
    c8(366, 27, 1, 1, 4, sq_led ? "HOST" : "BPM", K_DIM);
    c8(404, 11, 1, 1, 3, "REC", K_MUTE);
    lamp(436, 10, sq_rec && (ms() >> 9 & 1u));
    c8(404, 26, 1, 1, 4, "PLAY", K_MUTE);
    lamp(440, 25, sq_live || pl.run);
    hot(H_PLAY, 400, 8, 70, 28, 0);
    groove(37);
}

static void tabs(void)
{
    int i, n = NTAB[ui.group], x = 10, w = n > 5 ? 65 : 112;
    if (n == 1)
        w = 200;
    for (i = 0; i < n; i++, x += w + 1) {
        key8(x, 42, w - 2, 22, TABS[ui.group][i].name, i == tab());
        hot(H_TAB + i, x, 40, w, 28, 1);
    }
    if (n < 4)
        c8r(470, 46, 1, 2, GROUP_NAME[ui.group], K_DIM);
}

/* what was just done, for a second, or s; big */
static void title(const char *s, int y)
{
    if (ms() < ui.msg_until) {
        int x = ui.msg[0][0] ? c8(10, y, 2, 4, 28, ui.msg[0], K_INK) + 16 : 10;
        c8(x, y, 2, 4, (470 - x) / 16, ui.msg[1], K_ORANGE);
    } else {
        c8(10, y, 2, 4, 28, s, K_INK);
    }
}

static void knobs(void)
{
    char t[16];
    int k, lo, hi;
    for (k = 0; k < 4; k++) {
        int id = page()->it[k], v = get(id), x = COL(k), w, two;
        range(id, &lo, &hi);
        value(id, t);
        two = len8(t) <= 6;
        cap(x, 202, 111, 60, 0);
        c8(x + 8, 206, 1, 2, 12, name(id), K_PRINT2);
        c8(x + 8, 228, two ? 2 : 1, 3, 12, t, K_PRINT);
        v = v < lo ? lo : v > hi ? hi : v;
        w = lo < 0 ? v * 104 / hi / 2 : (v - lo) * 104 / (hi - lo > 0 ? hi - lo : 1);
        if (lo < 0)                      /* either way from the middle */
            bar(x + 4, 267, 104, 11, w < 0 ? 52 + w : 52, w < 0 ? 52 : 52 + w, KNOB_C[k]);
        else
            bar(x + 4, 267, 104, 11, 0, w, KNOB_C[k]);
        vibe_led_ring(VE_1 + k, (float)(v - lo) / (float)(hi - lo > 0 ? hi - lo : 1), lo < 0);
        vibe_link_encoder(VE_1 + k, name(id), t);
        vf_encoder(VE_1 + k, x, 202, 111, 60);
    }
}

static void keys(void)                   /* F1..F6 */
{
    static const char *const SEQ[6] = {"REST", "TIE", "MUTE", "CLEAR", "COPY", "PASTE"};
    char t[8];
    int k, lit;
    for (k = 0; k < 6; k++) {
        const char *s = "";
        lit = 0;
        if (ui.group == G_SEQ) {
            s = SEQ[k];
            lit = k == 2 && ctl.mute[ED];
        } else if (in_files()) {
            s = k == 0 ? "UP" : k == 4 && can_add ? "ADD" : k == 5 ? "OPEN" : "";
        } else if (ui.group == G_TUNE) {
            if (k < 4) {
                copy(t, "CH ", sizeof t);
                cat_num(t, (chan & 4) + k + 1, 1);
                s = t;
                lit = !(pl.mute >> ((chan & 4) + k) & 1);
            } else {
                s = k == 4 ? "WIDE" : tab() >= TAB_SUBS && tab() < TAB_SUBS + 3 ? "CLEAR" : "START";
                lit = k == 4 && pl.wide;
            }
        } else if (k < 4) {
            copy(t, "MUTE ", sizeof t);
            cat_num(t, k + 1, 1);
            s = t;
            lit = ctl.mute[k];
        } else {
            s = k == 4 ? "SOLO" : "16 STEP";
            lit = k == 4 ? ctl.solo[ED] : ctl.set[ED][S_STEPS];
        }
        key8(2 + 80 * k + (k == 0 ? 4 : 0), 285, k == 0 || k == 5 ? 72 : 76, 28, s, lit);
        vibe_label(VB_F1 + k, s);
        vibe_led_button(VB_F1 + k, C_ORANGE, lit ? 1.0f : 0.15f);
        if (*s)
            vf_key(VB_F1 + k, 4 + 80 * k, 285, 72, 28);
    }
}

/* the sound, a line as fine as the screen: two samples a column, its colour by its height, the colours running slowly up. It
 * starts where the wave comes up through the middle, so a steady note stands still */
#define BAND 5
static void draw_scope(int x, int y, int w, int h)
{
    const int W = w - 6, H = h - 6, need = 2 * W;
    int i, k, last, mid = 0;
    uint32_t at = scope_w - (uint32_t)need - 16u, look = SCOPE_N - (uint32_t)need - 900u, j;   /* (900: the audio writes on) */
    uint16_t band[32];
    for (j = 0; j < 32u; j++)
        band[j] = rainbow(j * 8u + ms() / 64u);
    for (j = 0; j < look; j++)
        mid += scope[(at - j) % SCOPE_N];
    mid /= (int)look;
    for (j = 0; j < look; j++)
        if (scope[(at - j) % SCOPE_N] - mid >= 0 && scope[(at - j - 1u) % SCOPE_N] - mid < 0) {
            at -= j;
            break;
        }
    well(x, y, w, h);
    for (i = 3; i < w - 3; i += 6)       /* the middle, faint */
        box(x + i, y + h / 2, 3, 1, K_CASE_HI);
#define UP(s) (H / 2 - scope[(s) % SCOPE_N] * H / 14000)
#define IN(v) ((v) < 0 ? 0 : (v) > H - 1 ? H - 1 : (v))
    last = IN(UP(at));
    for (i = 0; i < W; i++) {
        int lo = last, hi = last;        /* the column covers its samples and joins the one before */
        for (k = 0; k < 2; k++) {
            last = IN(UP(at + (uint32_t)(2 * i + k)));
            lo = last < lo ? last : lo;
            hi = last > hi ? last : hi;
        }
        hi = hi == lo ? lo + 1 : hi;
        while (lo <= hi) {
            int end = lo / BAND * BAND + BAND - 1;
            end = end > hi ? hi : end;
            box(x + 3 + i, y + 3 + lo, 1, end - lo + 1, band[lo / BAND & 31]);
            lo = end + 1;
        }
    }
}

static void page_synth(void)
{
    char t[24] = "";
    int i;
    title(PRESET[st_pre[ED]].name, 71);
    cat_num(t, st_pre[ED] + 1, 1);
    cat(t, "/");
    cat_num(t, NPRESET, 1);
    if (ms() >= ui.msg_until) {
        c8r(470, 71, 1, 2, t, K_MUTE);
        c8r(470, 90, 1, 1, is_kit(ED) ? "DRUMS" : ctl.set[ED][S_MODE] == M_POLY ? "8 VOICES" : "1 NOTE", K_DIM);
    }
    vf_encoder(VE_B, 10, 70, 300, 34);
    draw_scope(10, 106, 460, 72);
    for (i = 0; i < SY_VOX; i++) {       /* each voice: its note, its level, in its track's colour */
        int x = 10 + i * 58, n = sy_note[i], of = sy_of[i] & 3;
        t[0] = 0;
        if (n && is_kit((uint32_t)of))
            cat(t, DRUM_N[n % SY_DRUMS]);
        else if (n)
            cat_note(t, n);
        box(x, 181, 54, 17, K_CASE_LO);
        c8(x + 2, 182, 1, 1, 6, t, K_INK);
        box(x + 2, 192, 50, 4, K_WELL);
        box(x + 2, 192, sy_level[i] * 50 / 255, 4, BOW[2 * of]);
    }
}

static void page_seq(void)
{
    char t[40] = "";
    const uint8_t *n = pat()->n[sq_cur];
    int i, tr, k, from = sq_cur & 16;
    cat(t, "STEP ");
    cat_num(t, sq_cur + 1, 1);
    cat(t, " ");
    if (n[0] == SQ_TIE)
        cat(t, "TIE");
    else if (step_empty(n))
        cat(t, "REST");
    else
        for (i = 0; i < SQ_POLY; i++)
            if (n[i]) {
                if (is_kit(ED))
                    cat(t, DRUM_N[n[i] % SY_DRUMS]);
                else
                    cat_note(t, n[i]);
                cat(t, " ");
            }
    if (ms() < ui.msg_until) {
        i = c8(10, 71, 2, 2, 20, ui.msg[0], K_INK) + 16;
        c8(i, 71, 2, 2, (330 - i) / 16, ui.msg[1], K_ORANGE);
    } else {
        c8(10, 71, 2, 2, 20, t, K_ORANGE);
    }
    t[0] = 0;
    cat(t, "PATTERN ");
    cat_num(t, trk()->at + 1, 1);
    cat(t, "  ");
    cat_num(t, from + 1, 1);
    cat(t, "-");
    cat_num(t, from + 16 < pat()->len ? from + 16 : pat()->len, 1);
    cat(t, "/");
    cat_num(t, pat()->len, 1);
    c8r(470, 71, 1, 2, t, K_MUTE);
    for (tr = 0; tr < SY_PART; tr++) {
        const pat_t *p = &sq.t[tr].p[sq.t[tr].at];
        int y = 92 + tr * 26, mine = tr == (int)ED;
        uint16_t c = ctl.mute[tr] ? K_DIM : BOW[2 * tr];
        char d[2] = {(char)('1' + tr), 0};
        cap(10, y + 1, 26, 23, mine);
        c8(15, y + 5, 2, 2, 1, d, K_PRINT);
        for (i = 0; i < 16; i++) {
            int s = from + i, x = 39 + i * 27, m = 0;
            if (s >= p->len)
                continue;
            n = p->n[s];
            if (mine && s == sq_cur)
                box(x, y, 27, 25, K_ORANGE);
            box(x + 2, y + 2, 23, 21, s & 3 ? K_CASE_LO : K_CASE_HI);        /* each fourth step stands out */
            box(x + 3, y + 3, 21, 19, K_WELL);
            if (n[0] == SQ_TIE)
                box(x - 3, y + 9, 26, 5, c);
            else if (!step_empty(n)) {
                box(x + 3, y + 3, 21, 14, c);
                for (k = 0; k < SQ_POLY; k++)
                    m += n[k] != 0;
                for (k = 0; k < m && m > 1; k++)     /* a chord: how many notes */
                    box(x + 6 + k * 4, y + 8, 2, 5, K_PRINT);
            }
            if (sq_live && s == sq_step[tr])
                box(x + 3, y + 18, 21, 4, RGB(255, 255, 255));
            hot(H_STEP + 16 * tr + i, x, y, 27, 26, 0);
        }
    }
}

/* what channel c's register makes of a tone of w cycles: the 4-bit register's tones differ by the pitch */
static const char *sound_of(const pokey_t *p, uint32_t c, uint32_t w)
{
    if (!p->c[c])
        return "-";                      /* not touched */
    if (p->c[c] & 0x10u)
        return "LEVEL";                  /* volume only: a sample player's */
    switch (p->c[c] >> 5) {
    case 0: return "GRAVEL";
    case 1:
    case 3: return "RASP";
    case 2: return "DIRT";
    case 4: return "NOISE";
    case 6: return w == 5u * p->per[c] ? "BASS" : w == 3u * p->per[c] ? "REED" : "BUZZ";
    default: return "PURE";
    }
}

static void page_tune(void)
{
    char t[40];
    int s = (int)pl_secs();
    uint32_t v, first = (uint32_t)chan & 4u;
    const pokey_t *p = &pl.pk[first >> 2];
    title(rd.on ? "READING" : rd.bad == 1 ? "FILE IS GONE" : rd.bad ? "NOT A .SAP TUNE" : tune_err ? "CANNOT PLAY" : t_name[0] ? t_name : "UNTITLED", 71);
    c8(10, 106, 1, 2, 33, t_author, K_ORANGE);
    t[0] = 0;
    cat(t, "SONG ");
    cat_num(t, (int)pl.song, 1);
    cat(t, "/");
    cat_num(t, pl.in.songs, 1);
    cat(t, "  ");
    cat_num(t, s / 60, 1);
    cat(t, ":");
    cat_num(t, s % 60, 2);
    c8r(470, 106, 1, 2, t, pl.run ? K_INK : K_MUTE);
    for (v = 0; v < 4u; v++) {
        int y = 125 + (int)v * 18, off = pl.mute >> (first + v) & 1, vol = p->c[v] & 15, ctl_ = p->ctl;
        uint32_t wave = pk_wave(p, v);
        t[0] = (char)('1' + first + v);
        t[1] = 0;
        key8(10, y, 22, 17, t, (int)(first + v) == chan);
        c8(40, y + 1, 1, 2, 9, off ? "OFF" : sound_of(p, v, wave), off || !vol ? K_DIM : K_INK);
        t[0] = 0;
        if (!off && vol && wave)
            cat_note(t, (int)(69.5f + 12.0f * fm_log2f((float)pl.clock / ((float)wave * 440.0f))));
        c8(110, y + 1, 1, 2, 4, t, K_ORANGE);
        /* joined with the one before; through the high-pass latch */
        c8(152, y + 5, 1, 1, 3, (v == 1u && (ctl_ & 0x10)) || (v == 3u && (ctl_ & 8)) ? "16B" : (v == 0u && (ctl_ & 4)) || (v == 1u && (ctl_ & 2)) ? "HP" : "", K_MUTE);
        bar(186, y + 2, 280, 12, 0, off ? 0 : vol * 280 / 15, BOW[v * 2u]);
    }
}

#define ROWS 7
static void page_files(void)
{
    char t[40];
    int i;
    c8(10, 71, 1, 2, 57, folder[0] ? folder : "TUNES", K_ORANGE);
    if (sel < top)
        top = sel;
    if (sel >= top + ROWS)
        top = sel - ROWS + 1;
    for (i = 0; i < ROWS && top + i < nrow; i++) {
        int y = 92 + i * 24, at = top + i;
        if (at == sel)
            box(10, y, 460, 23, K_CASE_HI);
        if (row[at].dir)
            box(16, y + 8, 12, 9, K_ORANGE), box(16, y + 5, 6, 3, K_ORANGE);
        else
            c8(16, y + 4, 1, 2, 1, at == playing_row ? ">" : "", K_INK);
        c8(36, y + 4, 1, 2, 53, row_name(at), at == sel ? K_INK : K_MUTE);
        hot(H_ROW + i, 10, y, 460, 24, 0);
    }
    if (list_want)
        c8(36, 100, 1, 2, 40, "READING...", K_MUTE);
    else if (!nrow)
        c8(36, 100, 1, 2, 40, "NO .SAP TUNES HERE", K_MUTE);
    if (!folder[0] && nrow == 1)
        c8(10, 262, 1, 1, 58, no_media || !can_add ? "A FOLDER, CARD OR STICK WITH .SAP FILES SHOWS HERE" : "ADD: A FOLDER WITH .SAP FILES", K_DIM);
    t[0] = 0;
    cat_num(t, nrow ? sel + 1 : 0, 1);
    cat(t, "/");
    cat_num(t, nrow, 1);
    c8r(470, 71, 1, 2, t, K_MUTE);
}

static void help(void)
{
    static const char *const SYNTH[] = {"KEYS, PADS", "play the chosen track", "1 - 4", "the values shown", "A", "track", "B", "sound",
        "DATA", "the track's pattern", "K1 - K6", "page; again: next tab", "MENU", "Atari tunes (.sap)", "F1 - F4", "mute track 1 - 4",
        "F5", "solo this track", "F6", "16-step loudness", "- / +", "octave", "< / >", "track", "PLAY / STOP", "the groovebox", "REC", "write a pattern",
        "RETURN", "the first page", "ENTER held", "DATA: move"};
    static const char *const SEQ[] = {"PADS", "steps on / off", "KEYS", "play; REC: write", "A", "step", "B", "its note", "DATA", "pattern 1 - 8",
        "ENTER", "step on / off", "1 - 4", "the values shown", "< / >", "track", "F1", "rest, and on", "F2", "tie, and on", "F3", "mute the track",
        "F4", "wipe it (press twice)", "F5 / F6", "copy / paste", "PLAY / STOP", "the groovebox", "REC", "write with the keys", "K6", "the next tab"};
    static const char *const TUNE[] = {"PLAY", "play / pause the tune", "STOP", "back to its start", "A", "channel", "B, < / >", "tune", "DATA", "song in the tune",
        "1 - 4", "the values shown", "F1 - F4", "channels on / off", "F5", "wide", "F6", "start / channel as it was", "MENU", "the next tab",
        "KEYS", "play over the tune", "RETURN", "the synth"};
    static const char *const FILES[] = {"DATA, B", "choose", "DATA push, ENTER, F6", "open", "F1, RETURN", "a folder up", "F5", "add a folder", "MENU", "the next tab"};
#define H(t, r) vg_controls(t, r, (int)(sizeof r / sizeof r[0] / 2))
    if (in_files())
        H("COLLEEN - FILES", FILES);
    else if (ui.group == G_TUNE)
        H("COLLEEN - TUNES", TUNE);
    else if (ui.group == G_SEQ)
        H("COLLEEN - SEQUENCER", SEQ);
    else
        H("COLLEEN", SYNTH);
}

static void lights(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        vibe_label(VB_K1 + i, GROUP_NAME[i]);
        vibe_led_button(VB_K1 + i, C_ORANGE, ui.group == i ? 1.0f : 0.15f);
    }
    vibe_label(VB_MENU, "TUNE");
    vibe_led_button(VB_MENU, C_ORANGE, ui.group == G_TUNE ? 1.0f : 0.15f);
    vibe_led_button(VB_PLAY, 0x40D050, sq_live || pl.run ? 1.0f : 0.15f);
    vibe_led_button(VB_REC, 0xFF4020, sq_rec ? 1.0f : 0.15f);
    for (i = 0; i < 16; i++) {
        int s = (sq_cur & 16) + i;
        if (ui.group == G_SEQ && !sq_rec)
            vibe_led_pad(i, sq_live && sq_step[ED] == s ? 0xFFFFFF : TRK_RGB[ED], s >= pat()->len ? 0.0f : sq_live && sq_step[ED] == s ? 1.0f :
                         step_empty(pat()->n[s]) ? 0.08f : 0.8f);
        else
            vibe_led_pad(i, TRK_RGB[ED], pad_note[i] ? 1.0f : is_kit(ED) && i >= SY_DRUMS ? 0.08f : 0.25f);
    }
}

void vibe_on_draw(uint16_t *fb)
{
    char t[20];
    FB = fb;
    files_poll();
    tune_poll();
    sq_poll();
    if (ui.dirty && ms() - ui.dirty_at > 2000u)
        save();
    lights();
    if (ui.boot) {
        if (ui.boot == 1) {              /* the first picture: from now */
            ui.boot = 2;
            ui.boot_at = ms();
        }
        if (ms() - ui.boot_at < BOOT_MS) {
            boot_draw(ms() - ui.boot_at);
            nhit = 0;
            return;
        }
        ui.boot = 0;
    }
    nhit = 0;
    if (ui.help) {
        help();
        return;
    }
    copy(t, GROUP_NAME[ui.group], sizeof t);
    cat(t, " ");
    cat(t, page()->name);
    vibe_link_page(t);
    vf_begin();
    panel();
    head();
    tabs();
    if (in_files())
        page_files();
    else {
        if (ui.group == G_SEQ)
            page_seq();
        else if (ui.group == G_TUNE)
            page_tune();
        else
            page_synth();
        knobs();
    }
    keys();
    vf_end(0xFFFFFF);
}
