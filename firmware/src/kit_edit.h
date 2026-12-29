/* SPDX-License-Identifier: GPL-3.0-only */
/* Editor: a page in the browser (web/editor.html) reads and changes the sound while it plays, and hears of every turn
 * of a knob on the FM-1.
 *
 * The app shows its state as numbered cells (0..126), each a value 0..16383; this file carries them over USB-MIDI
 * SysEx, F0 7D 45 44 cmd seq ... F7 (7D = non-commercial, 'E' 'D'; lo hi = a value, 7 bits each, lo first). Every
 * request gets one reply with the same cmd and seq; the page has one request out at a time and asks again when no reply
 * comes (the platform keeps one SysEx frame and drops what arrives meanwhile):
 *   0 HELLO                  -> 0 seq, protocol (1), EDIT_TAG0, EDIT_TAG1, board (0 FM-1, 1 SMK-37), cells, APP_NAME " " APP_VER, 0
 *   1 DUMP                   -> 1 seq, every cell: lo hi
 *   2 SET {cell lo hi}+      -> 2 seq, rc (0 ok, 1 malformed: nothing was set)
 *   3 ACT action arg         -> 3 seq, rc (the app's EDIT_ACT; the same seq twice in a row acts once, and is answered twice)
 *   4 ALIVE                  -> 4 seq load usb dac, lo hi each (about once a second: 3 s without any request end the CHANGED
 *                               messages). load: the longest render since the last ALIVE, % of the time there is; usb, dac: the
 *                               gaps in the sound since power-on, modulo 16384 (platform.c). Older versions: only 4 seq
 *   6 SCOPE div              -> 6 seq, then the points of a waveform (0..127, 64 = 0) as the app has them, div frames each, or
 *                               none yet: ask again (only with EDIT_SCOPE; else no reply)
 *   5 (from the FM-1 alone) CHANGED: 5 n {cell lo hi}+ : cells that changed other than by SET, and those SET to
 *                               something the app did not take as it was. n counts these messages (0..127): a gap = DUMP
 *
 * Define before the #include:
 *   EDIT_CELLS                 how many cells (<= 127)
 *   EDIT_GET(i)                a cell's value now
 *   EDIT_SET(i, v)             set it (clamp it; ignore it for a cell that only shows something)
 *   EDIT_ACT(a, arg)           do something, 0 = done, 1 = not now
 *   EDIT_SCOPE(d, div)         (may be left out) up to 160 points of the sound now -> d, how many
 *   EDIT_TAG0, EDIT_TAG1       your firmware's two letters (as BACKUP_TAG)
 * Call edit_poll() each main-loop pass, before mirror_poll() and platform_poll(). */
#pragma once

#define ED_PROTO 1u
#define ED_WATCH_MS 3000u
#define ED_PUSH_MS 10u                          /* at most one CHANGED in this time */
#define ED_PUSH_N 12u                           /* cells in one CHANGED */

#ifdef DINGHY_HOST
#ifndef KIT_HOST_SEND                           /* (tests/host.c has no USB; web/host_web.c brings its own) */
#define KIT_HOST_SEND
static int ota_wire_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; return -1; }
static int ed_room(uint32_t n) { (void)n; return 0; }
#endif
#ifndef KIT_HOST_FRAMES
#define KIT_HOST_FRAMES
static int ota_frame_get(const uint8_t **p, uint32_t *n) { (void)p; (void)n; return 0; }
static void ota_frame_done(void) {}
#endif
#else
static int ed_room(uint32_t n) { return usb.config && SXQ - (so_w - so_r) >= (n + 2u) / 3u + 1u; }
#endif

static uint16_t ed_shadow[EDIT_CELLS];          /* what the page knows */
static uint8_t ed_out[16u + 2u * EDIT_CELLS + 32u > 176u ? 16u + 2u * EDIT_CELLS + 32u : 176u];
static uint8_t ed_watch, ed_cnt, ed_act_seq = 255, ed_act_rc;   /* (a seq is 7 bits: 255 = none yet) */
static uint32_t ed_seen, ed_push_t, ed_next;

static uint32_t ed_val(uint8_t *o, uint32_t v) { o[0] = v & 0x7Fu; o[1] = v >> 7 & 0x7Fu; return 2; }

/* one request (the bytes between F0 and F7) -> the reply in ed_out, its length (0: not ours) */
static uint32_t ed_handle(const uint8_t *p, uint32_t n)
{
    static const char NAME[] = APP_NAME " " APP_VER;
    uint32_t w = 0, i;
    if (n < 5u || p[0] != 0x7Du || p[1] != 'E' || p[2] != 'D' || p[3] > 6u || p[3] == 5u) return 0;
#ifndef EDIT_SCOPE
    if (p[3] == 6u) return 0;
#endif
    ed_out[w++] = 0xF0; ed_out[w++] = 0x7D; ed_out[w++] = 'E'; ed_out[w++] = 'D'; ed_out[w++] = p[3]; ed_out[w++] = p[4];
    switch (p[3]) {
    case 0:
        ed_out[w++] = ED_PROTO; ed_out[w++] = EDIT_TAG0; ed_out[w++] = EDIT_TAG1;
        ed_out[w++] = BOARD_SMK37 ? 1u : 0u;
        ed_out[w++] = EDIT_CELLS;
        for (i = 0; NAME[i] && i < 31u; i++) ed_out[w++] = (uint8_t)NAME[i] & 0x7Fu;
        ed_out[w++] = 0;
        ed_act_seq = 255;
        break;
    case 1:
        for (i = 0; i < EDIT_CELLS; i++) { ed_shadow[i] = (uint16_t)EDIT_GET(i); w += ed_val(ed_out + w, ed_shadow[i]); }
        ed_watch = 1;
        ed_cnt = 0;
        break;
    case 2: {
        uint32_t bad = n < 8u || (n - 5u) % 3u;
        for (i = 5; !bad && i < n; i += 3u) bad = p[i] >= EDIT_CELLS;
        for (i = 5; !bad && i < n; i += 3u) {
            uint32_t v = (uint32_t)p[i + 1u] | (uint32_t)p[i + 2u] << 7;
            EDIT_SET(p[i], v);
            ed_shadow[p[i]] = (uint16_t)v;      /* (taken otherwise: it differs from the cell, so CHANGED tells) */
        }
        ed_out[w++] = (uint8_t)bad;
        break;
    }
    case 3:
        if (n != 7u) return 0;
        if (p[4] != ed_act_seq) { ed_act_rc = (uint8_t)EDIT_ACT(p[5], p[6]); ed_act_seq = p[4]; }
        ed_out[w++] = ed_act_rc;
        break;
#ifdef EDIT_SCOPE
    case 6:
        w += EDIT_SCOPE(ed_out + w, n > 5u ? p[5] : 1u);
        break;
#endif
    default:
        i = audio_load(1);
        w += ed_val(ed_out + w, i > 999u ? 999u : i);
        w += ed_val(ed_out + w, audio_usb_gaps());
        w += ed_val(ed_out + w, audio_dac_gaps());
        break;
    }
    ed_seen = fm1_ms;
    ed_out[w++] = 0xF7;
    return w;
}

static void ed_push(void)                       /* what changed since, a few cells at a time, round and round */
{
    uint8_t m[8u + 3u * ED_PUSH_N];
    uint32_t w = 0, k, i = ed_next, c = 0;
    if (!ed_watch) return;
    if (fm1_ms - ed_seen > ED_WATCH_MS) { ed_watch = 0; return; }
    if (fm1_ms - ed_push_t < ED_PUSH_MS || !ed_room(sizeof m)) return;
    m[w++] = 0xF0; m[w++] = 0x7D; m[w++] = 'E'; m[w++] = 'D'; m[w++] = 5; m[w++] = ed_cnt;
    for (k = 0; k < EDIT_CELLS && c < ED_PUSH_N; k++) {
        uint32_t v = EDIT_GET(i);
        if (v != ed_shadow[i]) {
            ed_shadow[i] = (uint16_t)v;
            m[w++] = (uint8_t)i;
            w += ed_val(m + w, v);
            c++;
        }
        if (++i >= EDIT_CELLS) i = 0;
    }
    ed_next = i;
    if (!c) return;
    m[w++] = 0xF7;
    ed_push_t = fm1_ms;
    ed_cnt = (ed_cnt + 1u) & 0x7Fu;
    ota_wire_send(m, w);
}

static void edit_poll(void)
{
    const uint8_t *p;
    uint32_t n, w;
    if (ota_frame_get(&p, &n) && (w = ed_handle(p, n)) != 0) {
        ota_frame_done();
        ota_wire_send(ed_out, w);
    }
    ed_push();
}
