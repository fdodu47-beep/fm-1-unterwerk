/* SPDX-License-Identifier: GPL-3.0-only */
/* Effects after the voice: a tape-like drive, a stereo chorus, a delay in the clock's tempo, a reverb. Mono in (L = R as the voices of this
 * family render), stereo out. Both follow the effects of MES (github.com/fdodu47-beep/MES-ESP32, main/synth.c, MIT,
 * Copyright (c) 2026 Frank (fdodu47-beep)), here in integers. Include it after kit_clock.h (the delay asks clock_quarter() for the tempo).
 *
 *   vfx[NFX]                 the settings as the ISR reads them (the main loop writes; FX_LO..FX_DEF below)
 *   fx_audio(out, n, on)     the audio ISR, after the voice: n frames (a multiple of FX_N) in place; on: the voice
 *                            sounds. -> 1 while anything sounds, the echoes too: nothing may stall the sound (a flash
 *                            write) before it says 0
 *   fx_hush = 1              (main loop) once the voice is silent the echoes fade in ~6 ms: a SAVE waits
 *   fx_in[i], fx_on          (the audio ISR, before fx_audio) what cables add to setting i, knob steps in Q8, and one bit for
 *                            each setting a cable goes to: an effect whose MIX has one runs on while the cable is at 0.
 *                            Not TIME and PING. It moves softly: 11 ms, DEPTH 46 ms (else the pitch would jump)
 *
 * With every MIX at 0, or in silence, it costs a few compares and leaves out as it is, bit for bit. */
#pragma once

enum { X_TIME, X_FB, X_TONE, X_DMIX, X_RATE, X_DEPTH, X_CMIX, X_PING, X_SIZE, X_DAMP, X_RMIX, X_DRIVE, NFX };
static const uint8_t FX_HI[NFX] = {7, 127, 127, 127, 127, 127, 127, 1, 127, 127, 127, 31};
static const uint8_t FX_DEF[NFX] = {6, 56, 80, 0, 40, 64, 0, 1, 76, 51, 0, 0};   /* every MIX and DRIVE at 0: off */
static const uint8_t FX_TICKS[8] = {3, 4, 6, 8, 9, 12, 18, 24};    /* TIME, MIDI clocks (24 a quarter) */

#define FX_N 32u                                /* frames a control step */
#define DL_LEN 65536u                           /* frames, a power of 2: 1.49 s */
#define CH_LEN 1024u
static int16_t dl_buf[DL_LEN] __attribute__((section(".pool")));
static int16_t ch_buf[CH_LEN] __attribute__((section(".pool")));
static volatile uint8_t vfx[NFX];
static volatile uint32_t fx_hush;
static int32_t fx_in[NFX], fx_m[NFX], fx_e[NFX];   /* the cables' share, as it glides; the setting with it, 0 .. 127 in Q8 */
static uint32_t fx_on;
static int32_t fx_set(uint32_t i) { return fx_e[i] >> 8; }
static void fx_glide_set(void)                  /* every FX_N frames */
{
    uint32_t i;
    for (i = 0; i < NFX; i++) {
        int32_t d = (fx_in[i] * 16 - fx_m[i]), v;
        fx_m[i] += d / (i == X_DEPTH ? 64 : 16);
        if (d > -64 && d < 64) fx_m[i] = fx_in[i] * 16;
        v = (int32_t)vfx[i] * 256 + fx_m[i] / 16;
        fx_e[i] = v < 0 ? 0 : v > FX_HI[i] * 256 ? FX_HI[i] * 256 : v;
    }
}
static uint32_t dl_w, dl_n, dl_t1, dl_t2, dl_n1, dl_n2, dl_xf, dl_quiet;   /* write, frames kept; the taps, the next ones, the crossfade */
static int32_t dl_g, dl_l1, dl_l2, dl_hp, dl_in;   /* the MIX gain as it glides, Q15; the line's filters; the input's fade in */
static uint32_t ch_w, ch_n, ch_ph, ch_tail, ch_fill;
static int32_t ch_g, ch_d[2];
static int32_t fx_lim = 32768;                  /* the limiter's gain, Q15 */

static int32_t fx_glide(int32_t g, int32_t to)  /* a gain's next value, FX_N frames on: full scale in ~6 ms */
{
    int32_t d = to - g;
    return d > 4096 ? g + 4096 : d < -4096 ? g - 4096 : to;
}
static int32_t fx_knee(int32_t v)               /* linear up to 0.97, then rounded towards 1 */
{
    int32_t a = v < 0 ? -v : v;
    if (a <= 31800) return v;
    a -= 31800;
    if (a > 65535) a = 65535;
    a = 31800 + a * 967 / (a + 967);
    return v < 0 ? -a : a;
}
static int32_t fx_sat(int32_t x)                /* tape: x - 4/27 x^3, Q15 */
{
    int32_t x2;
    if (x > 49152) x = 49152; else if (x < -49152) x = -49152;
    x2 = ((x >> 1) * (x >> 1)) >> 13;
    return x - ((((x2 * (x >> 1)) >> 14) * 4855) >> 15);
}
static uint32_t fx_chz(uint32_t v) { return 5u + v * v * 495u / 16129u; }   /* the chorus RATE, 1/100 Hz: 0.05 .. 5 */
/* FX_N frames of a line (mask: its length - 1), read at a delay that moves from d0 to d1 (Q16 frames), through a 4-point
 * cubic: a straight line between two frames would dull the highs, and more so the further the delay is between them */
static void fx_tap(int32_t *out, const int16_t *b, uint32_t mask, uint32_t w, int32_t d0, int32_t d1)
{
    int32_t dd = (d1 - d0) / (int32_t)FX_N;
    uint32_t j;
    for (j = 0; j < FX_N; j++) {
        uint32_t i;
        int32_t f, y0, y1, y2, y3, c;
        d0 += dd;
        i = w + j - ((uint32_t)d0 >> 16); f = (d0 & 65535) >> 3;   /* Q13 */
        y0 = b[(i + 1u) & mask]; y1 = b[i & mask]; y2 = b[(i - 1u) & mask]; y3 = b[(i - 2u) & mask];
        c = 3 * (y1 - y2) + y3 - y0;            /* Catmull-Rom, by Horner; >> 1 along the way: no overflow */
        c = 2 * y0 - 5 * y1 + 4 * y2 - y3 + (((c >> 3) * f) >> 10);
        c = y2 - y0 + (((c >> 3) * f) >> 10);
        out[j] = y1 + (((c >> 2) * f) >> 12);
    }
}

/* the drive, a tape pushed too hard: DRIVE is the gain in dB into a soft clip that bends one side a little earlier (even
 * harmonics), at twice the rate against aliasing; the output comes down as it goes up. The highs give way with it. Mono */
static int32_t dr_x[3], dr_y, dr_lp, dr_dc, dr_g, dr_k = 4096, dr_o = 32768;
static int32_t dr_gain(int32_t x, int32_t k) { int64_t y = ((int64_t)x * k) >> 12; return y > 60000 ? 60000 : y < -60000 ? -60000 : (int32_t)y; }
static void fx_drive(int32_t *o, int32_t db)    /* db: Q8 */
{
    static const int32_t G[8] = {4096, 7284, 12953, 23034, 40960, 72838, 129527, 230334};   /* 5 dB apart, Q12 */
    static const int32_t O[8] = {32768, 25600, 20500, 17000, 15000, 13800, 13000, 12500};   /* the way back, Q15 */
    int32_t g = dr_g, g1 = fx_glide(g, db ? 32768 : 0), dg = (g1 - g) / (int32_t)FX_N, i = db / 1280, f = db % 1280, k, ot, dk, dq, kk = dr_k, oo = dr_o;
    int32_t a = 32767 - db * 2, x0 = dr_x[0], x1 = dr_x[1], x2 = dr_x[2], yl = dr_y, lp = dr_lp, dc = dr_dc;
    uint32_t j;
    k = G[i] + (G[i + 1] - G[i]) / 1280 * f; ot = O[i] + (O[i + 1] - O[i]) * f / 1280;
    dk = (k - kk) / (int32_t)FX_N; dq = (ot - oo) / (int32_t)FX_N;
    for (j = 0; j < FX_N; j++) {
        int32_t x = o[2u * j], m, y1, y2, v;
        g += dg; kk += dk; oo += dq;
        m = (9 * (x1 + x0) - x2 - x) >> 4;      /* half way between x1 and x0, the two frames before this one */
        y1 = fx_sat(dr_gain(m, kk) + 4000);
        y2 = fx_sat(dr_gain(x0, kk) + 4000);
        v = ((yl + 2 * y1 + y2) >> 2) - 3992;   /* (3992: fx_sat(4000), silence stays silence) */
        yl = y2;
        lp += (int32_t)(((int64_t)(v * 16 - lp) * a) >> 15);
        dc += (lp * 64 - dc) / 1024;              /* ~7 Hz: what the crooked bend leaves of DC */
        v = (((lp - dc / 64) / 16) * (oo >> 1)) >> 14;
        v = x + (((v - x) * (g >> 1)) >> 14);   /* (fades in and out against the sound as it is) */
        x2 = x1; x1 = x0; x0 = x;
        o[2u * j] = o[2u * j + 1u] = v;
    }
    dr_x[0] = x0; dr_x[1] = x1; dr_x[2] = x2; dr_y = yl; dr_lp = lp; dr_dc = dc; dr_g = g1; dr_k = k; dr_o = ot;
}

/* the chorus, as MES has it after the Juno-60: one line, read by two taps that sweep against each other in a triangle
 * around 3.5 ms, one a side. RATE 40, DEPTH 64 is about its chorus I (0.5 Hz, +-1.85 ms), RATE 51 its II */
static void fx_chorus(int32_t *o, int32_t to)
{
    uint32_t j, w = ch_w, hz = fx_chz((uint32_t)fx_set(X_RATE));
    int32_t g = ch_g, g1, dg, l[FX_N], r[FX_N], d0, d1, m;
    int32_t depth = fx_e[X_DEPTH] * 82 * 4;   /* Q16 frames: 64 = 1.85 ms, 127 = 3.6 ms, kept off the end below */
    if (depth > 140 << 16) depth = 140 << 16;
    if (hz > 90u) depth = depth / (int32_t)hz * 90;   /* a fast sweep goes less far, or it is a vibrato (MES: I+II) */
    if (ch_fill) { ch_fill -= FX_N; to = 0; }   /* switched on under a sound: the line fills first, or it clicks */
    g1 = fx_glide(g, to); dg = (g1 - g) / (int32_t)FX_N;
    ch_ph += hz * 31164u;                       /* (2^32 * 32 / 44100 / 100) */
    m = (int32_t)((ch_ph & 0x80000000u ? ~ch_ph : ch_ph) >> 10) - 1048576;   /* -2^20 .. 2^20: fine enough that the slowest
                                                 * sweep has no steps, which would be heard as steps of the pitch */
    m = (int32_t)(((int64_t)depth * m) >> 20);
    d0 = (155 << 16) + m; d1 = (155 << 16) - m;
    if (!ch_n) { ch_d[0] = d0; ch_d[1] = d1; for (j = 0; j < CH_LEN; j++) ch_buf[j] = 0; ch_n = 1; }
    for (j = 0; j < FX_N; j++) ch_buf[(w + j) % CH_LEN] = (int16_t)o[2u * j];
    fx_tap(l, ch_buf, CH_LEN - 1u, w, ch_d[0], d0);
    fx_tap(r, ch_buf, CH_LEN - 1u, w, ch_d[1], d1);
    for (j = 0; j < FX_N; j++) {                /* (dry + MIX * wet) / (1 + MIX / 2) */
        int32_t x = o[2u * j], a = 32768 - g / 3;
        g += dg;
        x = (x * a) >> 15;
        o[2u * j] = x + ((l[j] * ((g * 2) / 3)) >> 15);
        o[2u * j + 1u] = x + ((r[j] * ((g * 2) / 3)) >> 15);
    }
    ch_w = w + FX_N; ch_d[0] = d0; ch_d[1] = d1; ch_g = g1;
}

static void dl_read(int32_t *d, uint32_t t)     /* FX_N frames of the echo t frames ago (older than the line's start: 0) */
{
    uint32_t j, at = dl_w - t, ok = dl_n >= t;
    for (j = 0; j < FX_N; j++) d[j] = ok ? dl_buf[(at + j) % DL_LEN] : 0;
}

/* the delay, as MES has it: PING PONG goes left, right, left, each FEEDBACK times the one before, all the way to the
 * sides; MONO in the middle. What goes round loses its lows under ~55 Hz and its highs by TONE (12 dB; from 80 up: nothing) */
static void fx_delay(int32_t *o, int32_t to)
{
    static const uint16_t LP[9] = {3107, 5530, 9824, 17000, 25500, 32767, 32767, 32767, 32767};   /* 700 Hz .. 80 and up: open, as MES */
    uint32_t j, ping = vfx[X_PING], tone = (uint32_t)fx_set(X_TONE), t = clock_quarter() * FX_TICKS[vfx[X_TIME] & 7u] / 24u, t2, w = dl_w, xf;
    int32_t g = dl_g, g1 = fx_glide(g, to), dg = (g1 - g) / (int32_t)FX_N, in = dl_in, din, l1, l2, hp, peak = 0, wl[FX_N], wr[FX_N];
    int32_t fb = (fx_e[X_FB] * 238) >> 8, a = LP[tone >> 4] + ((int32_t)LP[(tone >> 4) + 1u] - LP[tone >> 4]) * (int32_t)(tone & 15u) / 15;
    while ((ping ? 2u * t : t) > DL_LEN - 2u * FX_N) t /= 2u;   /* longer than the line: an octave of it */
    if (t < FX_N) t = FX_N;
    t2 = ping ? 2u * t : t;
    if (!dl_n) { dl_t1 = dl_n1 = t; dl_t2 = dl_n2 = t2; dl_xf = 0; dl_l1 = dl_l2 = dl_hp = 0; in = 0; dl_quiet = 0; }
    if (!dl_xf && (t != dl_t1 || t2 != dl_t2)) { dl_n1 = t; dl_n2 = t2; dl_xf = 1; }   /* another time: over to it in 23 ms */
    xf = dl_xf;
    dl_read(wl, dl_t1);
    dl_read(wr, dl_t2);
    if (xf) {
        int32_t p[FX_N], q[FX_N];
        dl_read(p, dl_n1);
        dl_read(q, dl_n2);
        for (j = 0; j < FX_N; j++) {
            wl[j] += ((p[j] - wl[j]) * (int32_t)xf) >> 10;
            wr[j] += ((q[j] - wr[j]) * (int32_t)xf) >> 10;
            if (xf < 1024u) xf++;
        }
        if (xf >= 1024u) { dl_t1 = dl_n1; dl_t2 = dl_n2; xf = 0; }
        dl_xf = xf;
    }
    dl_in = fx_glide(in, 16384);                /* the line at half level: room for the echoes on top of each other */
    din = (dl_in - in) / (int32_t)FX_N;
    l1 = dl_l1; l2 = dl_l2; hp = dl_hp;
    for (j = 0; j < FX_N; j++, w++) {
        int32_t v, l = wl[j], r = wr[j];
        g += dg; in += din;
        if (ping) r = r * fb / 32768;           /* (/: towards 0, the echoes end) */
        v = ((((o[2u * j] + o[2u * j + 1u]) >> 1) * in) >> 15) + r * fb / 32768;
        hp += (v * 128 - hp) >> 7;              /* (the filters keep 6 and 7 bits more: without, they stop short of 0 */
        v -= hp / 128;                          /*  and a dark echo never ends) */
        l1 += (int32_t)(((int64_t)(v * 64 - l1) * a) >> 15);
        l2 += (int32_t)(((int64_t)(l1 - l2) * a) >> 15);
        v = fx_sat(l2 / 64);                         /* (only a pile of loud echoes gets near it) */
        dl_buf[w % DL_LEN] = (int16_t)v;
        peak |= v < 0 ? -v : v;
        o[2u * j] += (l * g) >> 14;
        o[2u * j + 1u] += (r * g) >> 14;
    }
    dl_w = w; dl_l1 = l1; dl_l2 = l2; dl_hp = hp; dl_g = g1;
    if (dl_n < DL_LEN) dl_n += FX_N;
    dl_quiet = peak > 7 ? 0u : dl_quiet + FX_N;   /* (-72 dB) */
}

/* the reverb, as MES has it: Freeverb (Jezar at Dreampoint, public domain), 8 combs and 4 allpasses a side, at the full
 * rate, in 32 bits with 4 below the sound's own: the tail fades without a grain. SIZE: the tail, DAMPING: its highs */
#define RV_LINES 24u
#define RV_TOTAL 25450u
static int32_t rv_buf[RV_TOTAL] __attribute__((section(".pool")));
static const uint16_t RV_LEN[12] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617, 556, 441, 341, 225};   /* the right side: + 23 */
static uint32_t rv_i[RV_LINES], rv_quiet, rv_n, rv_wipe = RV_TOTAL;   /* rv_wipe: how far the lines are cleared */
static int32_t rv_st[RV_LINES], rv_g, rv_hp;

static void fx_reverb(int32_t *o, int32_t to)
{
    int32_t in[FX_N], g0 = rv_g, g1 = fx_glide(g0, to), dg = (g1 - g0) / (int32_t)FX_N, peak = 0;
    int32_t fb = 22938 + (int32_t)(((int64_t)fx_e[X_SIZE] * 591824) >> 21), d2 = 32768 - fx_set(X_DAMP) * 13107 / 127;   /* 0.7 .. 0.98; 1 .. 0.6 */
    int32_t *b = rv_buf;
    uint32_t s, k, j, n = 0;
    while (rv_wipe < RV_TOTAL) rv_buf[rv_wipe++] = 0;   /* (what the idle time did not get to) */
    if (!rv_n) { for (k = 0; k < RV_LINES; k++) rv_st[k] = 0; rv_quiet = 0; rv_hp = 0; rv_n = 1; }
    for (j = 0; j < FX_N; j++) {
        int32_t x = o[2u * j] + o[2u * j + 1u];
        rv_hp += (x * 128 - rv_hp) >> 7;        /* ~55 Hz: the combs would raise DC, and a kick's deepest, 50 times */
        in[j] = (x - rv_hp / 128) * 31 / 128;   /* x 0.015, 4 bits up (/: a rest of 1 would ring on for ever) */
        peak |= in[j] < 0 ? -in[j] : in[j];
    }
    for (s = 0; s < 2u; s++) {
        int32_t acc[FX_N] = {0}, g = g0;
        for (k = 0; k < 12u; k++, n++) {
            uint32_t len = RV_LEN[k] + 23u * s, i = rv_i[n];
            if (k < 8u) {
                int32_t st = rv_st[n];
                for (j = 0; j < FX_N; j++) {
                    int32_t y = b[i];
                    int64_t f;
                    st = y + (int32_t)(((int64_t)(st - y) * (32768 - d2)) >> 15);
                    f = (int64_t)st * fb;
                    b[i] = in[j] + (int32_t)((f + (f < 0 ? 32767 : 0)) >> 15);   /* (towards 0: the tail ends) */
                    if (++i >= len) i = 0;
                    acc[j] += y;
                }
                rv_st[n] = st;
            } else for (j = 0; j < FX_N; j++) {
                int32_t y = b[i];
                b[i] = acc[j] + (y >> 1);
                if (++i >= len) i = 0;
                acc[j] = y - acc[j];
            }
            rv_i[n] = i;
            b += len;
        }
        for (j = 0; j < FX_N; j++) {
            int32_t y = acc[j];
            peak |= y < 0 ? -y : y;
            g += dg;
            o[2u * j + s] += (int32_t)(((int64_t)y * (g * 3)) >> 19);
        }
    }
    rv_g = g1;
    rv_quiet = peak >= 128 ? 0u : rv_quiet + FX_N;   /* (-72 dB) */
}

/* the sum of dry and wet may pass full scale: turned down for that moment (it knows these FX_N frames before they are
 * heard), up again in ~0.1 s. The sound's shape stays; a clip, however soft, would be heard as distortion */
static void fx_limit(int32_t *o)
{
    int32_t peak = 0, g = fx_lim, g1 = g + ((32768 - g + 127) >> 7), dg;
    uint32_t j;
    for (j = 0; j < 2u * FX_N; j++) { int32_t a = o[j] < 0 ? -o[j] : o[j]; if (a > peak) peak = a; }
    if (peak > 31800 && 31800 * 32768u / (uint32_t)peak < (uint32_t)g1) g1 = (int32_t)(31800 * 32768u / (uint32_t)peak);
    if (g == 32768 && g1 == 32768) return;
    dg = (g1 - g) / 8;                          /* down within 8 frames */
    for (j = 0; j < FX_N; j++) {
        if (j < 8u) g += dg; else g = g1;
        o[2u * j] = fx_knee(((o[2u * j] >> 1) * (g >> 1)) >> 13);   /* (a peak in those 8 frames) */
        o[2u * j + 1u] = fx_knee(((o[2u * j + 1u] >> 1) * (g >> 1)) >> 13);
    }
    fx_lim = g1;
}

static uint32_t fx_audio(int32_t *o, uint32_t n, uint32_t on)
{
    uint32_t hush = fx_hush && !on, ran = 0;
    for (; n >= FX_N; n -= FX_N, o += 2u * FX_N) {
        int32_t cm, dm, rm;
        uint32_t t = 0, c = 0, d = 0, r = 0, go = hush ? 0u : fx_on;
        fx_glide_set();
        cm = hush ? 0 : (fx_e[X_CMIX] * 258) >> 8; dm = hush ? 0 : (fx_e[X_DMIX] * 258) >> 8;
        rm = hush ? 0 : ((fx_e[X_RMIX] >> 4) * (fx_e[X_RMIX] >> 4) * 65) >> 13;   /* (squared: half way up the hall is about as loud as the dry sound) */
        if ((fx_e[X_DRIVE] || dr_g) && !hush && (on || dr_dc > 2048 || dr_dc < -2048)) { fx_drive(o, fx_e[X_DRIVE]); t = 1; }
        else { dr_g = fx_e[X_DRIVE] && !on ? 32768 : 0; dr_x[0] = o[62]; dr_x[1] = o[60]; dr_x[2] = o[58]; dr_lp = dr_dc = 0; dr_y = 3992; }
        if (on) ch_tail = 0; else if (ch_tail < CH_LEN) ch_tail += FX_N;
        if ((cm || ch_g || go >> X_CMIX & 1u) && ch_tail < CH_LEN) { fx_chorus(o, cm); c = 1; }
        else { ch_n = 0; ch_g = cm; ch_fill = on ? 20u * FX_N : 0u; }   /* (silence: no glide when it starts again) */
        if ((dm || dl_g || go >> X_DMIX & 1u) && (on || t || c || (dl_n && dl_quiet <= dl_t2))) { fx_delay(o, dm); d = 1; }
        else { dl_n = 0; dl_g = dm; }
        if ((rm || rv_g || go >> X_RMIX & 1u) && (on || t || c || d || (rv_n && rv_quiet <= 4096u))) { fx_reverb(o, rm); r = 1; }
        else {
            uint32_t j;
            if (rv_n) { rv_n = 0; rv_wipe = 0; }   /* cleared for the next time, a little at a time */
            for (j = 0; j < 512u && rv_wipe < RV_TOTAL; j++) rv_buf[rv_wipe++] = 0;
            rv_g = rm;
        }
        if (c | d | r) fx_limit(o); else fx_lim = 32768;
        ran = t | c | d | r;
    }
    return on || ran;
}
