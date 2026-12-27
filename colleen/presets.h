/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The synth's sounds, each with its effects. A new one goes at the end: the number is what is saved. */
#pragma once
#include "synth.h"
#include "fx.h"

#define SQ SW_SQUARE
static const struct { char name[14]; int16_t s[NSYN], fx[NFX]; } PRESET[] = {
    /* WAVE OSC2 STEP FINE | A D S R | CUT RES FILTER SWEEP | RATE VIB WAH FALL | ARP SPD GLI MODE | SUB SHAPE BELOW APART |
     * SUB2 SHAPE2 BELOW2 TUNE | STEPS || DRV CHO DEL REV TIME REP ROOM TONE */
    {"PURE KEYS",   {W_PURE,  60, 0,  12,  5, 60, 45, 35, 100, 0, F_OFF, 0,    40, 0,  0,  40,  ARP_OFF, 60, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 0}, {0,  35, 15, 25, 60, 35, 40, 100}},
    {"POKEY BASS",  {W_BASS,  0,  0,  0,   0, 55, 40, 20, 100, 0, F_OFF, 0,    40, 0,  0,  40,  ARP_OFF, 60, 0, M_MONO,    0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 1}, {10, 0,  0,  0,  40, 30, 30, 100}},
    {"BUZZ BASS",   {W_BUZZ,  70, 0,  10,  0, 50, 50, 25, 45, 20, F_LOW, 45,   40, 0,  0,  35,  ARP_OFF, 60, 15, M_MONO,   40, SQ, 1, 0, 0, SW_TRI, 1, T_16BIT, 0}, {20, 0,  0,  0,  40, 30, 30, 100}},
    {"LATCH LEAD",  {W_PURE,  0,  0,  9,   0, 50, 75, 30, 100, 0, F_POKEY, 0,  72, 22, 0,  40,  ARP_OFF, 60, 20, M_MONO,   0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 0}, {10, 20, 30, 25, 70, 40, 45, 95}},
    {"SUPER SAW",   {W_PURE,  0,  0,  12,  8, 60, 85, 45, 82, 5, F_LOW, 10,    40, 0,  0,  50,  ARP_OFF, 60, 0, M_POLY,   80, SW_SAW, 0, 34, 80, SW_SAW, 0, T_16BIT, 0}, {0, 45, 20, 35, 65, 35, 55, 100}},
    {"MEGA STACK",  {W_PURE,  70, 12, 34,  5, 60, 85, 45, 80, 5, F_LOW, 15,    74, 10, 0,  50,  ARP_OFF, 60, 15, M_UNISON, 60, SW_SAW, 1, 24, 60, SW_SAW, 0, T_16BIT, 0}, {10, 40, 25, 35, 70, 40, 55, 100}},
    {"8-BIT TRUE",  {W_PURE,  0,  0,  0,   0, 45, 55, 20, 100, 0, F_OFF, 0,    76, 0,  0,  40,  ARP_OFF, 60, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_64K, 1}, {0,  0,  0,  10, 50, 30, 30, 100}},
    {"ARCADE ARP",  {W_PURE,  0,  0,  0,   0, 50, 60, 25, 100, 0, F_OFF, 0,    40, 0,  0,  40,  ARP_CHORD, 100, 0, M_POLY, 0, SQ, 1, 0,  0, SW_TRI, 1, T_64K, 1}, {0,  20, 35, 20, 65, 45, 40, 100}},
    {"REED ORGAN",  {W_REED,  60, 12, 5,   15, 40, 90, 25, 70, 0, F_LOW, 0,    70, 8,  0,  40,  ARP_OFF, 60, 0, M_POLY,   40, SW_TRI, 1, 6, 0, SW_TRI, 1, T_16BIT, 0}, {0, 35, 0,  45, 60, 30, 65, 90}},
    {"STAR PAD",    {W_PURE,  80, 7,  10,  75, 60, 80, 78, 45, 25, F_LOW, 0,   22, 6,  40, 50,  ARP_OFF, 60, 0, M_POLY,   40, SW_SAW, 1, 20, 30, SW_TRI, 0, T_16BIT, 0}, {0, 60, 25, 70, 90, 50, 80, 85}},
    {"ENGINE ROOM", {W_RASP,  60, 0,  25,  10, 60, 70, 40, 40, 40, F_LOW, 20,  30, 0,  30, 50,  ARP_OFF, 60, 25, M_MONO,   60, SQ, 1, 10, 0, SW_TRI, 1, T_16BIT, 0}, {40, 0,  0,  15, 50, 30, 40, 100}},
    {"DIRT LEAD",   {W_DIRT,  0,  0,  0,   0, 55, 70, 25, 65, 25, F_BAND, 20,  76, 20, 0,  40,  ARP_OFF, 60, 20, M_MONO,   60, SW_SAW, 0, 0, 0, SW_TRI, 1, T_16BIT, 0}, {30, 0,  30, 20, 70, 40, 40, 95}},
    {"NOISE DRUM",  {W_NOISE, 0,  0,  0,   0, 32, 0,  25, 100, 0, F_OFF, 0,    50, 0,  0,  20,  ARP_OFF, 60, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 1}, {20, 0,  0,  15, 50, 30, 25, 100}},
    {"LASER ZAP",   {W_PURE,  0,  -12, 40, 0, 45, 0,  40, 35, 80, F_BAND, 65,  85, 70, 0,  30,  ARP_OFF, 60, 0, M_POLY,   50, SW_SAW, 0, 0, 0, SW_TRI, 1, T_16BIT, 0}, {15, 0,  45, 30, 45, 55, 50, 100}},
    {"RUN CYCLE",   {W_BUZZ,  0,  0,  0,   0, 38, 20, 25, 45, 40, F_LOW, 35,   20, 0,  30, 30,  ARP_UPDN, 48, 0, M_POLY,  30, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 1}, {10, 25, 45, 25, 75, 50, 45, 100}},
    {"BEAT BELL",   {W_PURE,  0,  7,  8,   0, 65, 0,  60, 100, 0, F_POKEY, 0,  50, 0,  0,  40,  ARP_OFF, 60, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 0}, {0,  25, 30, 55, 80, 45, 65, 100}},
    {"DEEP DOUBLE", {W_BASS,  0,  0,  0,   0, 58, 60, 25, 40, 25, F_LOW, 35,   30, 0,  0,  40,  ARP_OFF, 60, 0, M_POLY,   60, SQ, 1, 16, 60, SQ, 2, T_16BIT, 0}, {15, 10, 0,  10, 50, 30, 30, 100}},
    {"TAPE LOADER", {W_PURE,  50, 5,  0,   0, 30, 40, 15, 100, 0, F_OFF, 0,    90, 0,  0,  40,  ARP_RANDOM, 78, 0, M_POLY, 0, SQ, 1, 0, 0, SW_TRI, 1, T_15K, 1}, {10, 0,  30, 15, 50, 40, 35, 85}},
    {"HYPER SAW",   {W_PURE,  0,  0,  0,   2, 55, 90, 40, 95, 10, F_LOW, 0,    36, 0,  0,  50,  ARP_OFF, 60, 0, M_POLY,   95, SW_SAW, 0, 58, 95, SW_SAW, 0, T_16BIT, 0}, {20, 60, 25, 40, 70, 40, 60, 100}},
    {"SAW BRASS",   {W_PURE,  0,  0,  0,   28, 55, 75, 32, 30, 15, F_LOW, 45,  66, 6,  0,  62,  ARP_OFF, 60, 0, M_POLY,   80, SW_SAW, 0, 16, 80, SW_SAW, 1, T_16BIT, 0}, {10, 25, 0,  30, 60, 30, 50, 95}},
    {"WARM STRINGS", {W_PURE, 30, 12, 14,  62, 60, 85, 66, 52, 5, F_LOW, 0,    62, 8,  8,  50,  ARP_OFF, 60, 0, M_POLY,   70, SW_SAW, 0, 26, 70, SW_SAW, 1, T_16BIT, 0}, {0, 65, 0,  60, 70, 40, 70, 90}},
    {"GLASS HARP",  {W_PURE,  45, 24, 6,   45, 60, 70, 70, 70, 35, F_BAND, 0,  55, 10, 10, 50,  ARP_OFF, 60, 0, M_POLY,   70, SW_TRI, 0, 8, 0, SW_TRI, 1, T_16BIT, 0}, {0, 40, 40, 70, 85, 50, 80, 100}},
    {"SOFT FLUTE",  {W_PURE,  0,  0,  0,   32, 50, 90, 30, 62, 0, F_LOW, 5,    76, 14, 0,  40,  ARP_OFF, 60, 10, M_MONO,  100, SW_TRI, 0, 6, 60, SW_TRI, 0, T_16BIT, 0}, {0, 15, 25, 45, 65, 35, 55, 90}},
    {"SUB QUAKE",   {W_BASS,  40, 12, 6,   0, 62, 80, 25, 35, 20, F_LOW, 30,   30, 0,  0,  45,  ARP_OFF, 60, 12, M_MONO,  90, SW_TRI, 1, 0, 80, SQ, 2, T_16BIT, 0}, {35, 0,  0,  0,  50, 30, 30, 90}},
    {"ACID BUZZ",   {W_BUZZ,  0,  0,  0,   0, 44, 35, 18, 28, 82, F_LOW, 55,   40, 0,  0,  36,  ARP_OFF, 60, 35, M_MONO,  70, SW_SAW, 0, 0, 0, SW_TRI, 1, T_16BIT, 0}, {45, 0,  30, 10, 55, 40, 35, 100}},
    {"FIFTH STACK", {W_PURE,  75, 7,  10,  3, 55, 75, 38, 72, 10, F_LOW, 15,   50, 6,  0,  45,  ARP_OFF, 60, 0, M_POLY,   60, SW_SAW, 1, 20, 40, SQ, 2, T_16BIT, 0}, {15, 35, 25, 30, 70, 40, 50, 100}},
    {"LATCH SWIRL", {W_PURE,  0,  0,  4,   20, 60, 85, 50, 100, 0, F_POKEY, 0, 22, 5,  0,  40,  ARP_OFF, 60, 0, M_POLY,   30, SW_TRI, 1, 0, 0, SW_TRI, 1, T_16BIT, 0}, {0, 50, 30, 45, 80, 50, 60, 90}},
    {"HIGH SCORE",  {W_PURE,  0,  0,  0,   0, 42, 40, 30, 100, 0, F_OFF, 0,    50, 0,  0,  40,  ARP_UP, 74, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_64K, 1}, {0,  15, 50, 25, 60, 55, 45, 100}},
    {"BOSS LEVEL",  {W_REED,  80, -12, 12, 0, 55, 70, 25, 55, 45, F_LOW, 30,   78, 18, 0,  40,  ARP_OFF, 60, 18, M_MONO,  60, SQ, 1, 10, 0, SW_TRI, 1, T_16BIT, 0}, {55, 0,  25, 20, 60, 40, 40, 95}},
    {"WAH CLAV",    {W_REED,  0,  0,  0,   0, 40, 25, 18, 55, 65, F_BAND, 35,  58, 0,  45, 28,  ARP_OFF, 60, 0, M_POLY,   30, SQ, 0, 0,  0, SW_TRI, 1, T_16BIT, 0}, {35, 20, 15, 10, 45, 35, 35, 100}},
    {"SOLAR WIND",  {W_NOISE, 0,  0,  0,   72, 60, 80, 80, 55, 55, F_BAND, 0,  18, 0,  60, 50,  ARP_OFF, 60, 0, M_POLY,    0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 0}, {0,  45, 30, 70, 90, 55, 85, 85}},
    {"ALIEN RADIO", {W_DIRT,  60, 19, 30,  0, 55, 45, 45, 55, 60, F_BAND, -30, 82, 30, 45, 45,  ARP_RANDOM, 66, 0, M_POLY, 0, SQ, 1, 0, 0, SW_TRI, 1, T_16BIT, 0}, {20, 0,  55, 40, 65, 60, 55, 95}},
    {"DRUM KIT",    {W_PURE,  0,  0,  0,   0, 50, 0,  50, 50, 0, F_OFF, 0,     50, 0,  0,  40,  ARP_OFF, 60, 0, M_KIT,     0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 0}, {10, 0,  0,  6,  50, 30, 30, 100}},
    {"BIT KIT",     {W_PURE,  0,  0,  0,   0, 40, 0,  40, 58, 0, F_OFF, 0,     50, 0,  0,  40,  ARP_OFF, 60, 0, M_KIT,     0, SQ, 1, 0,  0, SW_TRI, 1, T_16BIT, 1}, {35, 0,  0,  0,  50, 30, 30, 100}},
    {"KICK BASS",   {W_PURE,  0,  0,  0,   0, 56, 30, 22, 30, 15, F_LOW, 35,   40, 0,  0,  25,  ARP_OFF, 60, 0, M_MONO,    90, SW_SAW, 0, 0, 40, SQ, 1, T_16BIT, 0}, {30, 0, 0,  0,  50, 30, 30, 100}},
    {"STAB CHORD",  {W_PURE,  60, 7,  12,  0, 42, 0,  30, 55, 20, F_LOW, 40,   40, 0,  0,  35,  ARP_OFF, 60, 0, M_POLY,    70, SW_SAW, 0, 24, 0, SW_TRI, 1, T_16BIT, 0}, {15, 35, 35, 25, 60, 40, 40, 100}},
};
#undef SQ
#define NPRESET (int32_t)(sizeof PRESET / sizeof PRESET[0])
