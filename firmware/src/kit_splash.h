/* SPDX-License-Identifier: GPL-3.0-only */
/* The logo at power-on, the version below it: 1.5 s, or until something is touched. Only the drawing of the pages waits:
 * the keys, MIDI and the sound are there from the first moment. The picture: gen/<name>_splash.h (tools/<name>_splash.py). */
#pragma once
#define SPLASH_MS 1500u
#define SPLASH_BAND 60u                         /* rows at a time: the canvas holds 64 */

static uint32_t splash_on, splash_t;

static void splash_start(void)
{
    uint32_t i = 0, left = 0, c = 0, x, y, y0, h;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (y0 = 0; y0 < SPLASH_H; y0 += SPLASH_BAND) {
        h = SPLASH_H - y0 < SPLASH_BAND ? SPLASH_H - y0 : SPLASH_BAND;
        cv_begin(SPLASH_W, h, C_BLACK);
        for (y = 0; y < h; y++)
            for (x = 0; x < SPLASH_W; x++) {
                if (!left) {
                    if (i >= sizeof SPLASH) break;
                    c = SPLASH[i] >> 4; left = (SPLASH[i] & 15u) + 1u; i++;
                }
                left--;
                if (c) cv_pset((int32_t)x, (int32_t)y, SPLASH_PAL[c]);
            }
        cv_blit(SPLASH_X, SPLASH_Y + y0);
    }
    draw_text_box(0, 204, 240, &FONT_M, APP_VER, RGB(170, 170, 170), 1);
    splash_on = 1;
    splash_t = fm1_ms;
}

/* 1: the logo still stands, draw nothing */
static int splash_poll(uint32_t touched)
{
    if (!splash_on) return 0;
    if (!touched && fm1_ms - splash_t < SPLASH_MS) return 1;
    splash_on = 0;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    return 0;
}
