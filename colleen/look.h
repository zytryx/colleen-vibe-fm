/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The look of the 8-bit Atari the firmware is named after (Colleen was the 800's name while it was made): a cream case round a
 * dark brown panel, brushed metal keys, orange, and its many colours. COLLEEN's from the FM-1 (atarilook.h), on 480 x 320. */
#pragma once
#include "vibe.h"
#include "font8.h"

#define RGB(r, g, b) VIBE_RGB(r, g, b)
#define K_SHELL RGB(212, 200, 172)
#define K_SHELL_HI RGB(240, 232, 210)
#define K_SHELL_LO RGB(150, 138, 112)
#define K_CASE RGB(46, 38, 34)
#define K_CASE_HI RGB(88, 74, 66)
#define K_CASE_LO RGB(18, 14, 12)
#define K_INK RGB(242, 232, 208)         /* print on the panel */
#define K_MUTE RGB(180, 160, 138)
#define K_DIM RGB(116, 102, 90)
#define K_ORANGE RGB(248, 148, 52)
#define K_KEY RGB(184, 182, 176)
#define K_KEY_HI RGB(230, 228, 222)
#define K_KEY_LO RGB(92, 90, 86)
#define K_KEY_LINE RGB(174, 172, 166)
#define K_PRINT RGB(28, 22, 18)          /* print on the keys */
#define K_PRINT2 RGB(96, 44, 8)
#define K_WELL RGB(10, 8, 8)
#define K_RED RGB(255, 72, 40)
#define K_REDOFF RGB(92, 30, 20)
#define C_ORANGE 0xF89434u               /* for the SDK: lights, the focus frame */

static const uint16_t BOW[8] = {RGB(236, 76, 56), RGB(248, 148, 44), RGB(248, 216, 72), RGB(124, 208, 80), RGB(60, 196, 176),
                                RGB(80, 146, 244), RGB(154, 110, 236), RGB(232, 100, 184)};
static const uint32_t TRK_RGB[4] = {0xEC4C38, 0xF8D848, 0x3CC4B0, 0x9A6EEC};         /* the tracks' colours, as BOW[0, 2, 4, 6] */
static const uint16_t KNOB_C[4] = {RGB(236, 76, 56), RGB(248, 216, 72), RGB(124, 208, 80), RGB(80, 146, 244)};

static uint16_t *FB;

static void box(int x, int y, int w, int h, uint16_t c)
{
    int i;
    if (x < 0)
        w += x, x = 0;
    if (y < 0)
        h += y, y = 0;
    w = x + w > VIBE_SCREEN_W ? VIBE_SCREEN_W - x : w;
    h = y + h > VIBE_SCREEN_H ? VIBE_SCREEN_H - y : h;
    for (; h > 0; h--, y++) {
        uint16_t *p = FB + y * VIBE_SCREEN_W + x;
        for (i = 0; i < w; i++)
            p[i] = c;
    }
}

static int len8(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

/* the colour of a line in a rainbow: 128 steps from red round to red, bright; n counts on for ever */
static uint16_t rainbow(uint32_t n)
{
    uint32_t i = n >> 4 & 7u, f = n & 15u, a = BOW[i], b = BOW[(i + 1u) & 7u];
    uint32_t r = (a >> 11) * (16u - f) + (b >> 11) * f, g = (a >> 5 & 63u) * (16u - f) + (b >> 5 & 63u) * f, u = (a & 31u) * (16u - f) + (b & 31u) * f;
    return (uint16_t)(r >> 4 << 11 | g >> 4 << 5 | u >> 4);
}

/* up to n letters in capitals, each pixel sx x sy; returns the end x */
static int c8(int x, int y, int sx, int sy, int n, const char *s, uint16_t c)
{
    for (; *s && n; s++, n--, x += 8 * sx) {
        uint32_t ch = (uint8_t)*s;
        int j, i, k;
        if (ch >= 'a' && ch <= 'z')
            ch -= 32u;
        if (ch < 32u || ch > 126u)
            ch = '?';
        for (j = 0; j < 8; j++) {
            uint32_t row = C8[ch - 32u][j];
            for (i = 0; i < 8; i = k + 1) {          /* a run of lit pixels at a time */
                for (k = i; k < 8 && (row & 0x80u >> k); k++)
                    ;
                if (k > i)
                    box(x + i * sx, y + j * sy, (k - i) * sx, sy, c);
            }
        }
    }
    return x;
}
static int c8r(int x, int y, int sx, int sy, const char *s, uint16_t c) { return c8(x - 8 * sx * len8(s), y, sx, sy, 99, s, c); }

/* a brushed metal key: its light edge up and left, its dark one down and right; lit: orange */
static void cap(int x, int y, int w, int h, int lit)
{
    int i;
    box(x, y, w, h, lit ? RGB(130, 62, 10) : K_KEY_LO);
    box(x, y, w - 1, h - 1, lit ? RGB(255, 206, 140) : K_KEY_HI);
    box(x + 1, y + 1, w - 2, h - 2, lit ? K_ORANGE : K_KEY);
    for (i = y + 3; i < y + h - 2; i += 3)
        box(x + 1, i, w - 2, 1, lit ? RGB(238, 138, 44) : K_KEY_LINE);
}
/* one with a name in its middle, tall letters */
static void key8(int x, int y, int w, int h, const char *s, int lit)
{
    int n = len8(s);
    cap(x, y, w, h, lit);
    c8(x + (w - 8 * n) / 2, y + (h - 14) / 2, 1, 2, 99, s, K_PRINT);
}

static void groove(int y)
{
    box(6, y, VIBE_SCREEN_W - 12, 1, K_CASE_LO);
    box(6, y + 1, VIBE_SCREEN_W - 12, 1, K_CASE_HI);
}

/* a bar of blocks, w wide, lit from a to b */
static void bar(int x, int y, int w, int h, int a, int b, uint16_t c)
{
    int i;
    for (i = 0; i < w; i += 8) {
        int lo = a > i ? a : i, hi = b < i + 7 ? b : i + 7;
        box(x + i, y, 7, h, K_WELL);
        if (hi > lo)
            box(x + lo, y, hi - lo, h, c);
    }
}
static void well(int x, int y, int w, int h)
{
    box(x, y, w, h, K_CASE_HI);
    box(x, y, w - 1, h - 1, K_CASE_LO);
    box(x + 1, y + 1, w - 2, h - 2, K_WELL);
}
static void lamp(int x, int y, int lit)
{
    box(x, y, 14, 10, K_CASE_LO);
    box(x + 1, y + 1, 12, 8, lit ? K_RED : K_REDOFF);
    if (lit)
        box(x + 2, y + 2, 5, 3, RGB(255, 200, 170));
}

static void panel(void)
{
    box(0, 0, 480, 320, K_SHELL);
    box(0, 0, 480, 1, K_SHELL_HI);
    box(0, 0, 1, 320, K_SHELL_HI);
    box(0, 319, 480, 1, K_SHELL_LO);
    box(479, 0, 1, 320, K_SHELL_LO);
    box(4, 4, 472, 312, K_CASE_LO);
    box(5, 5, 470, 310, K_CASE);
}

/* the start, as an Atari cartridge of 1983 showed itself: the symbol, its colours running down it, the name in large letters, a
 * line in one colour at a time; the FM-1's, a third larger */
#include "logo.h"
#define BOOT_MS 4500u
static void boot_draw(uint32_t ms)
{
    uint32_t y, step = 0, down = ms * 45u / 1000u, top = 100u * LOGO_COLS - down, k;
    int x, j, i;
    const char *s = "SYNTHESIZER";
    box(0, 0, 480, 320, 0);
    for (y = 0; y < LOGO_H * 3u / 2u; y++) {
        uint32_t l = y * 2u / 3u;
        uint16_t c = LOGO_COL[(top + l) % LOGO_COLS];
        int a, b;
        while (step + 1u < sizeof LOGO_LEG / sizeof LOGO_LEG[0] && LOGO_LEG[step + 1u][0] <= l)
            step++;
        a = LOGO_LEG[step][1] * 3 / 2;
        b = LOGO_LEG[step][2] * 3 / 2;
        box(240 - a, 24 + (int)y, a - b, 1, c);
        box(240 + b, 24 + (int)y, a - b, 1, c);
        box(228, 24 + (int)y, 24, 1, c);
    }
    for (j = 0; j < NAME_H; j++)
        for (i = 0; i < NAME_W; i++)
            if (LOGO_NAME[j][i >> 3] >> (7 - (i & 7)) & 1u)
                box(240 - 3 * NAME_W / 2 + 3 * i, 202 + 5 * j / 2, 3, 3, RGB(255, 255, 255));
    for (x = 240 - (16 * 11 - 4) / 2; *s; s++, x += 16)
        for (k = 0; k < sizeof LOGO_SMALL / sizeof LOGO_SMALL[0]; k++)
            if (LOGO_SMALL[k].c == *s)
                for (j = 0; j < 6; j++)
                    for (i = 0; i < 6; i++)
                        if (LOGO_SMALL[k].row[j] >> (5 - i) & 1u)
                            box(x + 2 * i, 274 + 2 * j, 2, 2, LOGO_COL[(top - 1u) % LOGO_COLS]);
}
