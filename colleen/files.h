/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tunes: the built-in one, .sap files from the host's folders (vibe_media_*), files dropped on its window. The one chosen is
 * kept in the firmware's own storage, so a DAW's project has it. Nothing waits: what the host does not have yet is asked for
 * again from the next draw or VIBE_MEDIA_EV_READY. Control flow. Included by main.c. */
#pragma once

#define TUNE_MAX 98304                   /* (type R's can be longer than the Atari's memory: cut) */
static uint8_t tune[TUNE_MAX], coming[TUNE_MAX];     /* the one that is loaded; the one being read */
static int tune_n;                       /* its bytes, 0: the built-in one */
static int tune_err;                     /* it does not play */
static int tune_want, song_want;         /* to be loaded as soon as the audio has taken the one before */
static char t_name[34], t_author[34], t_date[34];

#define LIST_MAX 24576
#define ROWS_MAX 400
static char list[LIST_MAX];              /* the folder's lines, their tabs and ends made 0 */
static struct { uint16_t at; uint8_t dir; } row[ROWS_MAX];
static int nrow, sel, top, list_n, skip_n;
static char folder[VIBE_MEDIA_PATH];     /* "": the sources, and the built-in tune before them */
static int src_want = 1, list_want, no_media, can_add, playing_row = -1;
static struct { char path[VIBE_MEDIA_PATH]; int n, on, bad; } rd;            /* the file being read */

/* a text as the plain letters the font has */
static void plain(char *d, const char *s)
{
    static const char HI[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo-ouuuuypy";
    uint32_t i;
    for (i = 0; i < 32u && s[i]; i++) {
        uint32_t c = (uint8_t)s[i];
        d[i] = c >= 0xC0u ? HI[c - 0xC0u] : c >= 0x20u && c < 0x7Fu ? (char)c : c >= 0xA0u ? '.' : ' ';
    }
    d[i] = 0;
}

static void tune_poll(void)
{
    sap_info_t in;
    const uint8_t *f = tune_n ? tune : HOUSE;
    uint32_t n = tune_n ? (uint32_t)tune_n : (uint32_t)sizeof HOUSE;
    if (!tune_want || !pl_free())
        return;
    tune_want = 0;
    t_name[0] = t_author[0] = t_date[0] = 0;
    (void)sap_head(f, n, &in);
    plain(t_name, in.name);
    plain(t_author, in.author);
    plain(t_date, in.date);
    tune_err = pl_load(f, n, (uint32_t)song_want) != PL_OK;
    if (tune_err)
        pl.run = 0;
    if (chan >= 4 * pl.n)
        chan &= 3;
}
static void tune_open(int song)          /* 0: the tune's first. It goes on playing if one plays; it never starts by itself */
{
    tune_want = 1;
    song_want = song;
    tune_poll();
}

/* ----------------------------------------------------------------- folders --- */
static int copy(char *d, const char *s, int max)
{
    int n = 0;
    while (s[n] && n < max - 1) {
        d[n] = s[n];
        n++;
    }
    d[n] = 0;
    return n;
}

static int is_sap(const char *s)
{
    int n = len8(s);
    return n > 4 && s[n - 4] == '.' && (s[n - 3] | 32) == 's' && (s[n - 2] | 32) == 'a' && (s[n - 1] | 32) == 'p';
}

static void row_add(const char *s, int dir)
{
    int n = len8(s) + 1;
    if (nrow >= ROWS_MAX || list_n + n > LIST_MAX)
        return;
    memcpy(list + list_n, s, (size_t)n);
    row[nrow].at = (uint16_t)list_n;
    row[nrow++].dir = (uint8_t)dir;
    list_n += n;
}
static const char *row_name(int i) { return list + row[i].at; }

static char *cut(char **p, char at)      /* the text to the next at, which becomes 0 */
{
    char *s = *p, *e = s;
    while (*e && *e != at)
        e++;
    *p = *e ? e + 1 : e;
    *e = 0;
    return s;
}

static void rows_new(void)
{
    nrow = list_n = skip_n = 0;
    playing_row = -1;
}

static void files_poll(void)
{
    static char buf[8192];
    int r, i;
    char *p;
    if (src_want) {
        src_want = 0;
        r = vibe_media_sources(buf, sizeof buf - 1);
        no_media = r < 0;
        buf[r > 0 ? r : 0] = 0;
        if (folder[0]) {                 /* is the one we are in still there? */
            int there = 0;
            for (p = buf; *p;) {
                char *line = cut(&p, '\n'), *key = cut(&line, '\t');
                i = len8(key);
                there |= !strncmp(folder, key, (size_t)i) && (folder[i] == '/' || !folder[i]);
            }
            if (!there) {
                folder[0] = 0;
                src_want = 1;
                sel = top = 0;
            }
        } else {
            rows_new();
            row_add("COLLEEN (BUILT IN)", 0);
            for (p = buf; *p;) {         /* key, 0, what it is called: row_name is the name, the key comes after it */
                char *line = cut(&p, '\n'), *key = cut(&line, '\t'), *label;
                (void)cut(&line, '\t');
                label = cut(&line, '\t');
                r = nrow;
                row_add(*label ? label : key, 1);
                if (nrow > r && list_n + len8(key) + 1 <= LIST_MAX) {
                    memcpy(list + list_n, key, (size_t)len8(key) + 1u);
                    list_n += len8(key) + 1;
                } else {
                    nrow = r;
                }
            }
        }
    }
    for (i = 0; list_want && i < 8; i++) {
        r = vibe_media_list(folder, skip_n, buf, sizeof buf - 1);
        if (r == VIBE_MEDIA_PENDING)
            break;
        if (r <= 0) {
            list_want = 0;
            if (r < 0) {
                folder[0] = 0;
                src_want = 1;
                sel = top = 0;
            }
            break;
        }
        buf[r] = 0;
        for (p = buf; *p; skip_n++) {
            char *line = cut(&p, '\n'), *kind = cut(&line, '\t');
            (void)cut(&line, '\t');
            if (*kind == 'd' || is_sap(line))
                row_add(line, *kind == 'd');
        }
        if (nrow >= ROWS_MAX)
            list_want = 0;
    }
    for (i = 0; rd.on && i < 16; i++) {
        r = vibe_media_read(rd.path, (uint64_t)rd.n, coming + rd.n, TUNE_MAX - rd.n);
        if (r == VIBE_MEDIA_PENDING)
            break;
        if (r < 0) {
            rd.on = 0;
            rd.bad = 1;
        } else if (r > 0 && rd.n + r < TUNE_MAX) {
            rd.n += r;
        } else {
            sap_info_t in;
            rd.n += r;
            rd.on = 0;
            if (!sap_head(coming, (uint32_t)rd.n, &in)) {
                rd.bad = 2;              /* the tune before it stays */
            } else {
                memcpy(tune, coming, (size_t)rd.n);
                tune_n = rd.n;
                (void)vibe_store_write("tune.sap", tune, tune_n);
                dirty();
                tune_open(0);
            }
        }
    }
    if (sel >= nrow)
        sel = nrow ? nrow - 1 : 0;
}

static void read_file(const char *path)
{
    copy(rd.path, path, sizeof rd.path);
    rd.n = rd.bad = 0;
    rd.on = 1;
    files_poll();
}

static int row_open(int i)               /* 1: a tune, 0: a folder or nothing */
{
    static char path[VIBE_MEDIA_PATH];
    int n;
    if (i < 0 || i >= nrow)
        return 0;
    sel = i;
    if (!folder[0]) {
        if (!row[i].dir) {
            tune_n = 0;
            (void)vibe_store_delete("tune.sap");
            dirty();
            playing_row = i;
            tune_open(0);
            return 1;
        }
        copy(folder, row_name(i) + len8(row_name(i)) + 1, sizeof folder);
    } else {
        n = copy(path, folder, sizeof path);
        if (n < VIBE_MEDIA_PATH - 1)
            path[n++] = '/';
        copy(path + n, row_name(i), (int)sizeof path - n);
        if (!row[i].dir) {
            playing_row = i;
            read_file(path);
            return 1;
        }
        copy(folder, path, sizeof folder);
    }
    rows_new();
    sel = top = 0;
    list_want = 1;
    files_poll();
    return 0;
}

static int folder_up(void)               /* 0: there is none above */
{
    int n = len8(folder);
    if (!n)
        return 0;
    while (n > 0 && folder[n - 1] != '/')
        n--;
    folder[n > 0 ? n - 1 : 0] = 0;
    rows_new();
    sel = top = 0;
    if (folder[0])
        list_want = 1;
    else
        src_want = 1, list_want = 0;
    files_poll();
    return 1;
}

static void tune_step(int d)             /* the next tune of the list */
{
    int i = playing_row < 0 ? sel : playing_row + d, k;
    for (k = 0; k < nrow; k++, i += d < 0 ? -1 : 1) {
        i = (i % nrow + nrow) % nrow;
        if (!row[i].dir) {
            if (i != playing_row)
                (void)row_open(i);
            return;
        }
    }
}

static int files_dropped(void)           /* 1: one was let go on the window */
{
    static char path[VIBE_MEDIA_PATH];
    int any = 0;
    while (vibe_media_dropped(path, sizeof path, 0, 0, 0) == 1)
        if (is_sap(path)) {
            read_file(path);
            any = 1;
        }
    return any;
}
