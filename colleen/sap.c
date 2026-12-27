/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See sap.h. A unit of its own at -O2 (fm1.toml o2). */
#include "sap.h"
#include "pokey.h"
#include "cpu/string.h"
typedef struct psid psid_t;              /* (the 6502's name for the machine it is in) */
#define CPU6510_TYPES_ONLY
#include "cpu/cpu6510.h"

#define LINE 114u                        /* cycles */
#define T0 (1u << 16)                     /* p->t at the start of a sap_play */
#define OURS 0xD700u                     /* our own few bytes of program: no RAM and no chip is there on an Atari */
#define IDLE (OURS + 0u)
#define BACK (OURS + 3u)
#define IRQ (OURS + 0x10u)

struct psid {
    uint8_t mem[65536];
    cpu6510_t cpu;
    uint32_t stall_at, stall_end;        /* the CPU stands still: ANTIC refreshes the memory */
    uint32_t t, line_at, line;           /* now; the line's first cycle, and which */
    uint32_t since, held;                /* cycles from when the noise registers were let go to T0; held: they are not */
    uint32_t tick[4], per[4], again[4];  /* POKEY's timers */
    uint8_t f[4], ctl, irqen, irqst, quiet;
    uint8_t in_init;                     /* the init routine runs: its writes count as at the song's start */
    sap_write_fn wr;
    sap_info_t in;
    uint32_t dump_n, dump_at;            /* type R: its bytes are in mem */
};
#undef CPU6510_TYPES_ONLY
#include "cpu/cpu6510.h"                 /* again: the code */

uint32_t sap_size(void) { return sizeof(psid_t); }
const sap_info_t *sap_info(const psid_t *p) { return &p->in; }

/* -------------------------------------------------------------- the text --- */
static int starts(const uint8_t *b, uint32_t n, const char *s)       /* the line's first word is s */
{
    uint32_t i;
    for (i = 0; s[i]; i++)
        if (i >= n || b[i] != (uint8_t)s[i])
            return 0;
    return i == n || b[i] == ' ';
}

static void quoted(char *d, const uint8_t *b, uint32_t n)
{
    uint32_t i = 0, k = 0;
    while (i < n && b[i] != '"')
        i++;
    for (i++; i < n && b[i] != '"' && k < 33u; i++)
        d[k++] = (char)b[i];
    d[k] = 0;
}

static int32_t number(const uint8_t *b, uint32_t n, int32_t base)
{
    int32_t v = -1;
    uint32_t i = 0;
    while (i < n && b[i] != ' ')
        i++;
    while (i < n && b[i] == ' ')
        i++;
    for (; i < n; i++) {
        int32_t c = b[i] >= 'a' ? b[i] - 'a' + 10 : b[i] >= 'A' ? b[i] - 'A' + 10 : b[i] - '0';
        if (c < 0 || c >= base || v > 65535)
            break;
        v = (v < 0 ? 0 : v) * base + c;
    }
    return v;
}

uint32_t sap_head(const uint8_t *b, uint32_t n, sap_info_t *in)
{
    uint32_t i, first = 1;
    int32_t songs = 1, def = 0, lines = 0;
    memset(in, 0, sizeof *in);
    in->init = in->player = in->music = -1;
    if (n < 8u || b[0] != 'S' || b[1] != 'A' || b[2] != 'P')
        return 0;
    for (i = 0; i < n && b[i] != 0xFFu;) {
        const uint8_t *s = b + i;
        uint32_t k = 0, len;
        while (i + k < n && s[k] != '\n')
            if (++k > 256u)
                return 0;
        if (i + k >= n)
            return 0;
        i += k + 1u;
        len = k && s[k - 1u] == '\r' ? k - 1u : k;
        if (first && len != 3u)
            return 0;
        first = 0;
        if (starts(s, len, "NAME"))
            quoted(in->name, s, len);
        else if (starts(s, len, "AUTHOR"))
            quoted(in->author, s, len);
        else if (starts(s, len, "DATE"))
            quoted(in->date, s, len);
        else if (starts(s, len, "SONGS"))
            songs = number(s, len, 10);
        else if (starts(s, len, "DEFSONG"))
            def = number(s, len, 10);
        else if (starts(s, len, "STEREO"))
            in->stereo = 1;
        else if (starts(s, len, "NTSC"))
            in->ntsc = 1;
        else if (starts(s, len, "COVOX"))
            return 0;
        else if (starts(s, len, "FASTPLAY"))
            lines = number(s, len, 10);
        else if (starts(s, len, "INIT"))
            in->init = number(s, len, 16);
        else if (starts(s, len, "PLAYER"))
            in->player = number(s, len, 16);
        else if (starts(s, len, "MUSIC"))
            in->music = number(s, len, 16);
        else if (starts(s, len, "TYPE") && len > 5u)
            in->type = s[5];
        if (in->type == 'R') {           /* its data need not start with $FF: they do where there is no word */
            for (k = 0; k < 4u && i + k < n && b[i + k] >= 'A' && b[i + k] <= 'Z'; k++)
                ;
            if (k < 4u)
                break;
        }
    }
    if (i + 4u >= n || songs < 1 || songs > 255 || def < 0 || def >= songs || lines < 0 || lines > 312)
        return 0;
    in->songs = (uint8_t)songs;
    in->first = (uint8_t)(def + 1);
    in->lines = (uint16_t)(lines ? lines : in->type == 'S' ? 78 : in->ntsc ? 262 : 312);
    if (!(in->type == 'B' ? in->init >= 0 && in->player >= 0 : in->type == 'C' ? in->music >= 0 && in->player >= 0 :
          in->type == 'D' || in->type == 'S' ? in->init >= 0 : in->type == 'R'))
        return 0;
    return i;
}

/* ---------------------------------------------------------- the machine --- */
static void timers(psid_t *p, uint32_t now)          /* POKEY's 1, 2 and 4 up to now, those that may interrupt */
{
    static const uint8_t BIT[4] = {1, 2, 0, 4};
    uint32_t i;
    for (i = 0; i < 4u; i++)
        if (p->irqen & BIT[i])
            while (p->tick[i] <= now) {
                p->tick[i] += p->per[i];
                p->irqst &= (uint8_t)~BIT[i];
            }
}

static uint32_t reg_of(const psid_t *p, uint32_t ad) { return ad & (p->in.stereo ? 31u : 15u); }

static uint8_t cpu_rd_io(psid_t *p, uint16_t ad, uint32_t cycle)
{
    if (ad >= OURS)
        return p->mem[ad];
    switch (ad >> 8) {
    case 0xD2:
        switch (ad & 15u) {
        case 10: return p->held ? 0xFFu : (uint8_t)pk_random(p->since + (cycle - T0), p->ctl >> 7);
        case 14: timers(p, cycle); return p->irqst;
        default: return 0xFF;
        }
    case 0xD4: {
        uint32_t l = p->line + (cycle - p->line_at) / LINE, all = p->in.ntsc ? 262u : 312u;
        return (ad & 15u) == 11u ? (uint8_t)((l >= all ? l - all : l) >> 1) : 0xFFu;
    }
    case 0xD0: return (ad & 31u) == 0x14u ? (p->in.ntsc ? 15u : 1u) : (ad & 31u) == 0x1Fu ? 7u : 1u;
    default: return 0xFF;
    }
}

static void restart(psid_t *p, uint32_t now, uint32_t i)
{
    p->tick[i] = now + (p->again[i] ? p->again[i] : p->per[i]);
}

static void cpu_wr_io(psid_t *p, uint16_t ad, uint8_t v, uint32_t cycle)
{
    uint32_t r, i;
    if (ad >= 0xD800u) {
        p->mem[ad] = v;
        return;
    }
    if (ad >> 8 == 0xD4u && (ad & 15u) == 10u) {     /* WSYNC: the CPU stands still to the line's end */
        uint32_t to = p->line_at + 105u;
        while (to <= cycle)
            to += LINE;
        p->cpu.d += to - cycle;
        return;
    }
    if (ad >> 8 != 0xD2u)
        return;
    r = reg_of(p, ad);
    if (r < 9u || r == PK_STIMER || r == PK_SKCTL || (r >= 16u && (r < 26u || r == 31u)))
        p->wr(p->in_init ? 0u : cycle - T0, r, v);
    if (r < 8u && !(r & 1u))
        p->f[r >> 1] = v;
    else if (r == PK_CTL)
        p->ctl = v;
    else if (r == PK_STIMER)
        for (i = 0; i < 4u; i++)
            restart(p, cycle, i);
    else if (r == 14u) {                 /* IRQEN */
        timers(p, cycle);
        for (i = 0; i < 4u; i++)         /* one that was off: from here (its true place is lost) */
            if ((v & ~p->irqen) & (i == 3u ? 4u : i == 2u ? 0u : i + 1u) && p->tick[i] <= cycle)
                restart(p, cycle, i);
        p->irqen = v;
        p->irqst |= (uint8_t)~v;
    } else if (r == PK_SKCTL) {
        if (p->held && (v & 3u))
            p->since = 0u - (cycle - T0);
        p->held = !(v & 3u);
    }
    if (r <= PK_CTL)
        pk_periods(p->f, p->ctl, p->per, p->again);
}

static void push(psid_t *p, uint32_t v) { p->mem[0x100u | p->cpu.s--] = (uint8_t)v; }

/* up to cycle to, or (idle) until the program comes back to IDLE */
static void run(psid_t *p, uint32_t to, int idle)
{
    while (p->t < to && !(idle && p->cpu.pc == IDLE)) {
        uint8_t poll;
        uint32_t i;
        if (p->cpu.jam) {
            p->t = to;
            return;
        }
        while (p->t - p->line_at >= LINE) {
            p->line_at += LINE;
            if (++p->line >= (p->in.ntsc ? 262u : 312u))
                p->line = 0;
            p->stall_at = p->line_at + 25u;          /* nine cycles of refresh, taken together */
            p->stall_end = p->line_at + 34u;
        }
        p->cpu.c0 = p->t;
        if (p->irqen & 7u) {
            timers(p, p->t);
            if ((~p->irqst & p->irqen & 7u) && !(p->cpu.p & F_I)) {
                p->t += cpu_interrupt(p, 0xFFFE, 0);
                continue;
            }
        }
        if (p->cpu.pc == IDLE) {         /* nothing to do until the next timer, or the end */
            uint32_t next = to;
            for (i = 0; i < 4u; i++)
                if ((p->irqen & (i == 3u ? 4u : i == 2u ? 0u : i + 1u)) && !(p->cpu.p & F_I) && p->tick[i] < next)
                    next = p->tick[i];
            if (next > p->t) {
                p->t = next;
                while (p->t - p->line_at >= LINE) {
                    p->line_at += LINE;
                    p->line = p->line + 1u >= (p->in.ntsc ? 262u : 312u) ? 0u : p->line + 1u;
                }
                continue;
            }
        }
        p->t += cpu_step(p, &poll);
    }
}

static void call(psid_t *p, uint32_t ad, uint32_t a, uint32_t x, uint32_t y)
{
    p->cpu.a = (uint8_t)a;
    p->cpu.x = (uint8_t)x;
    p->cpu.y = (uint8_t)y;
    push(p, (IDLE - 1u) >> 8);
    push(p, (IDLE - 1u) & 255u);
    p->cpu.pc = (uint16_t)ad;
}

int sap_load(psid_t *p, const uint8_t *b, uint32_t n, sap_write_fn wr)
{
    /* IDLE: JMP IDLE. BACK, after the player interrupted a program: PLA TAY PLA TAX PLA RTI.
     * IRQ, as the Atari's own ROM: which timer it was, that one cleared, on through its vector with A on the stack */
    static const uint8_t PRG[] = {
        0x4C, IDLE & 255u, IDLE >> 8, 0x68, 0xA8, 0x68, 0xAA, 0x68, 0x40, 0, 0, 0, 0, 0, 0, 0,
        0x6C, 0x16, 0x02, 0x48, 0xAD, 0x0E, 0xD2, 0x4A, 0x90, 0x08, 0x4A, 0x90, 0x12, 0x4A, 0x90, 0x1C, 0x68, 0x40,   /* $D710 */
        0xA9, 0xFE, 0x8D, 0x0E, 0xD2, 0xA5, 0x10, 0x8D, 0x0E, 0xD2, 0x6C, 0x10, 0x02,             /* $D722: timer 1 */
        0xA9, 0xFD, 0x8D, 0x0E, 0xD2, 0xA5, 0x10, 0x8D, 0x0E, 0xD2, 0x6C, 0x12, 0x02,             /* $D72F: timer 2 */
        0xA9, 0xFB, 0x8D, 0x0E, 0xD2, 0xA5, 0x10, 0x8D, 0x0E, 0xD2, 0x6C, 0x14, 0x02};            /* $D73C: timer 4 */
    uint32_t at = sap_head(b, n, &p->in), i;
    p->wr = wr;
    if (!at)
        return -1;
    memset(p->mem, 0, sizeof p->mem);
    memcpy(p->mem + OURS, PRG, sizeof PRG);
    for (i = 0x210u; i < 0x216u; i += 2u) {          /* the timers' vectors: PLA RTI */
        p->mem[i] = (OURS + 7u) & 255u;
        p->mem[i + 1u] = OURS >> 8;
    }
    p->mem[0x216] = (IRQ + 3u) & 255u;
    p->mem[0x217] = OURS >> 8;
    p->mem[0xFFFE] = IRQ & 255u;
    p->mem[0xFFFF] = OURS >> 8;
    p->mem[0xE45C] = 0x60;                           /* SETVBV; XITVBV, as BACK */
    p->mem[0xE45F] = p->mem[0xE462] = 0x4C;
    p->mem[0xE460] = p->mem[0xE463] = BACK & 255u;
    p->mem[0xE461] = p->mem[0xE464] = OURS >> 8;
    if (p->in.type == 'R') {
        if (b[at] == 0xFFu && b[at + 1u] == 0xFFu)
            at += 2u;
        p->dump_n = n - at > 65536u ? 65536u : n - at;
        memcpy(p->mem, b + at, p->dump_n);
        return p->dump_n >= 9u ? 0 : -1;
    }
    if (b[at] != 0xFFu || b[at + 1u] != 0xFFu)
        return -1;
    while (at + 4u < n) {                            /* Atari's own format: $FFFF, then first and last address, bytes */
        uint32_t lo, hi;
        if (b[at] == 0xFFu && b[at + 1u] == 0xFFu) {
            at += 2u;
            continue;
        }
        lo = b[at] | (uint32_t)b[at + 1u] << 8;
        hi = b[at + 2u] | (uint32_t)b[at + 3u] << 8;
        at += 4u;
        if (hi < lo || hi - lo >= n - at)
            return -1;
        memcpy(p->mem + lo, b + at, hi - lo + 1u);
        at += hi - lo + 1u;
    }
    return 0;
}

void sap_init(psid_t *p, uint32_t song)
{
    uint32_t i;
    memset(&p->cpu, 0, sizeof p->cpu);
    p->cpu.s = 0xFF;
    p->cpu.p = F_U;
    p->t = p->line_at = T0;
    p->line = 0;
    p->stall_at = p->stall_end = 0xFFFFFFFFu;
    p->since = p->held = 0;
    p->ctl = p->irqen = 0;
    p->irqst = 0xFF;
    p->dump_at = 0;
    for (i = 0; i < 4u; i++)
        p->f[i] = 0;
    pk_periods(p->f, 0, p->per, p->again);
    for (i = 0; i < 4u; i++)
        restart(p, T0, i);
    p->in_init = 1;
    song--;
    if (p->in.type == 'B' || p->in.type == 'C') {
        const uint32_t MOST = T0 + 8u * PK_PAL;     /* some unpack for seconds */
        if (p->in.type == 'B') {
            call(p, (uint32_t)p->in.init, song, 0, 0);
            run(p, MOST, 1);
        } else {
            call(p, (uint32_t)p->in.player + 3u, 0x70, (uint32_t)p->in.music & 255u, (uint32_t)p->in.music >> 8);
            run(p, MOST, 1);
            call(p, (uint32_t)p->in.player + 3u, 0, song, 0);
            run(p, MOST, 1);
        }
        p->since += p->t - T0;
        for (i = 0; i < 4u; i++)         /* the song starts now */
            p->tick[i] = p->tick[i] > p->t ? p->tick[i] - p->t + T0 : T0 + p->per[i];
        p->t = p->line_at = T0;
        p->line = 0;
        p->stall_at = 0xFFFFFFFFu;
    } else if (p->in.type != 'R') {
        call(p, (uint32_t)p->in.init, song, 0, 0);
    }
    p->in_init = 0;
}

uint32_t sap_play(psid_t *p)
{
    uint32_t len = p->in.lines * LINE, i;
    switch (p->in.type) {
    case 'R':
        for (i = 0; i < 9u && p->dump_at + i < p->dump_n; i++)
            p->wr(0, i, p->mem[p->dump_at + i]);
        p->dump_at += 9u;
        if (p->dump_at + 9u > p->dump_n)
            p->dump_at = 0;
        return len;
    case 'B':
    case 'C':
        if (p->t < T0 + len) {           /* (the last call may still run) */
            if (p->cpu.pc == IDLE)
                call(p, (uint32_t)p->in.player + (p->in.type == 'C' ? 6u : 0u), 0, 0, 0);
            run(p, T0 + len, 0);
        }
        break;
    case 'S':                            /* SoftSynth's way: a counter its program watches */
        if (!--p->mem[0x45])
            p->mem[0xB07B]++;
        run(p, T0 + len, 0);
        break;
    default:                             /* D: a program of its own, the player as an interrupt over it */
        if (p->in.player >= 0) {
            push(p, p->cpu.pc >> 8);
            push(p, p->cpu.pc & 255u);
            push(p, (p->cpu.p & ~F_B) | F_U);
            push(p, p->cpu.a);
            push(p, p->cpu.x);
            push(p, p->cpu.y);
            push(p, (BACK - 1u) >> 8);
            push(p, (BACK - 1u) & 255u);
            p->cpu.pc = (uint16_t)p->in.player;
        }
        run(p, T0 + len, 0);
        break;
    }
    timers(p, T0 + len);
    p->t -= len;
    p->line_at -= len;
    p->stall_at = p->stall_at == 0xFFFFFFFFu ? p->stall_at : p->stall_at - len;
    p->stall_end -= len;
    p->since += len;
    for (i = 0; i < 4u; i++)
        p->tick[i] = p->tick[i] > len ? p->tick[i] - len : 0u;
    return len;
}
