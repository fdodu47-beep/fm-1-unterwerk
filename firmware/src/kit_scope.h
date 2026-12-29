/* SPDX-License-Identifier: GPL-3.0-only */
/* The editor's oscilloscope (kit_edit.h, message 6), the same as Pochwerk's. Include it before app_audio, end app_audio with
 *     if (sc_st == 1u || sc_st == 2u) scope(out, n);
 * and give kit_edit.h  #define EDIT_SCOPE(d, div) scope_take(d, div). Needs clampi */
#pragma once

/* the editor's oscilloscope: SC_N points of sc_div frames each (their mean), from where the sound rises through 0, or
 * after 50 ms without that. The main loop arms it (sc_st 1) and takes the points (3) */
#define SC_N 160u
static uint8_t sc_buf[SC_N];
static volatile uint32_t sc_st, sc_div = 4;
static uint32_t sc_n, sc_c, sc_wait;
static int32_t sc_sum, sc_last;
static void scope(const int32_t *o, uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n && sc_st < 3u; j++) {
        int32_t x = (o[2u * j] + o[2u * j + 1u]) >> 1;
        if (sc_st == 1u) {
            if ((sc_last < 0 && x >= 0) || ++sc_wait > 2205u) { sc_st = 2; sc_n = sc_c = 0; sc_sum = 0; }
            sc_last = x;
        }
        if (sc_st == 2u) {
            sc_sum += x;
            if (++sc_c >= sc_div) {
                sc_buf[sc_n] = (uint8_t)clampi((sc_sum / (int32_t)sc_c >> 9) + 64, 0, 127);
                sc_c = 0; sc_sum = 0;
                if (++sc_n >= SC_N) sc_st = 3;
            }
        }
    }
}
static uint32_t scope_take(uint8_t *d, uint32_t div)   /* (main loop) the points -> d, how many (0: not there yet) */
{
    uint32_t st = sc_st, i;
    if (st == 3u) for (i = 0; i < SC_N; i++) d[i] = sc_buf[i];
    if (st == 3u || !st) { sc_div = div ? div : 1u; sc_wait = 0; sc_last = 0; sc_st = 1; }
    return st == 3u ? SC_N : 0u;
}
