/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rate.h"
#include "fastmath.h"

float rt_hz = RT_FM1, rt_x = 1.0f;
uint32_t rt_pal = 2634480u, rt_ntsc = 2658732u, rt_rest = 6400u;
uint8_t rt_least = 8;

float rt_part(float c)
{
    return rt_x == 1.0f ? c : 1.0f - fm_exp2f(rt_x * fm_log2f(1.0f - c));
}

void rt_set(float hz)
{
    double k;
    hz = fm_clampf(hz, 22050.0f, 192000.0f);
    rt_hz = hz;
    rt_x = RT_FM1 / hz;
    k = (double)RT_FM1 / (double)hz;
    rt_pal = (uint32_t)(2634480.0 * k + 0.5);
    rt_ntsc = (uint32_t)(2658732.0 * k + 0.5);
    rt_rest = (uint32_t)(6400.0 / k);
    rt_least = (uint8_t)(8.0 / k + 0.5);
    pk_rate();
    fx_rate();
    ch_rate();
}
