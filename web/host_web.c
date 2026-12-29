/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1 in a browser: what tests/host.c is for the computer, this is for WebAssembly. platform.c includes it in
 * place of the hardware when FM1_WEB is set (web/build.sh). The page (web/index.html) drives it:
 *
 *   web_init()                 boot: the settings and kits (restore them into web_store() first), app_init()
 *   web_render(n)              n stereo frames into web_out(): runs the device's clock forward, a main-loop pass per
 *                              millisecond and the audio ISR per 256 frames, as the FM-1 does
 *   web_keys(mask)             the 27 keys held (bit 0 = F3)
 *   web_button(id, down)       a button pressed / let go (BTN_... ids, 0..13)
 *   web_enc(id, n)             an encoder turned n detents (0 SELECT, 1 ALGORITHM, 2..5 KNOB 1..4, 6 PRESETS)
 *   web_midi(st, d1, d2)       a MIDI message in (clock and transport as they arrive)
 *   web_fb()                   the screen, 240 x 240 RGB565
 *   web_leds_lo/hi()           the LEDs: bit 0..13 the buttons, 14..40 the keys
 *   web_sx_buf(), web_sx_in(n) a SysEx in, as the FM-1 gets it over USB (n bytes F0..F7 put into web_sx_buf(); 0: the
 *                              one before still waits, this one is dropped)
 *   web_sx_out()               the next SysEx the firmware sent -> web_sx_buf(), its length (0: none)
 *   web_store(), web_store_size(), web_store_writes()   the flash the page keeps (settings, the 8 kits)
 *
 * No libc: clang --target=wasm32 -nostdlib, the few helpers below. */
#include <stdint.h>

#ifndef APP_NAME
#define APP_NAME "UNTERWERK"
#endif
#ifndef APP_VER
#define APP_VER "web"
#endif
#define FS 44100u
#define HALF_FRAMES 256u
#define EXPORT __attribute__((used, visibility("default")))

void *memcpy(void *d, const void *s, unsigned long n)
{
    uint8_t *a = d;
    const uint8_t *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memset(void *d, int c, unsigned long n)
{
    uint8_t *a = d;
    while (n--) *a++ = (uint8_t)c;
    return d;
}
void *memmove(void *d, const void *s, unsigned long n)
{
    uint8_t *a = d;
    const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
int memcmp(const void *x, const void *y, unsigned long n)
{
    const uint8_t *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}

static volatile uint32_t fm1_ms;
#define HOST_NENC 7
static struct { uint32_t notes, buttons; } fm1_in;
static uint8_t host_press[14];                  /* presses not yet seen by the app: one a pass, none lost to a fast click */
static uint32_t host_rel;
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t b = 0, i;
    for (i = 0; i < 14u; i++) if (host_press[i]) { host_press[i]--; b |= 1u << i; }
    *released = host_rel;
    host_rel = 0;
    return b;
}
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t host_enc[HOST_NENC];
static int32_t fm1_enc_take(uint32_t e) { int32_t v = host_enc[e % HOST_NENC]; host_enc[e % HOST_NENC] = 0; return v; }
static uint64_t host_leds, host_glow;
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_led_key(uint32_t id, int on) { if (on) host_leds |= (uint64_t)1 << id; else host_leds &= ~((uint64_t)1 << id); }
static void fm1_led_key_glow(uint32_t id, int on) { if (on) host_glow |= (uint64_t)1 << id; else host_glow &= ~((uint64_t)1 << id); }

/* the screen: 240 x 240 RGB565 */
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);   /* (gfx.c sends the bytes swapped) */
            }
}
#ifndef CV_MAX
#define CV_MAX (240u * 64u)
#endif
#include "gfx.c"

/* the flash the app uses (settings, blobs; slots unused), in one block the page keeps in its storage */
#include "store.h"
#define WEB_SET_MAX 1024u                       /* (the app's settings are ~60 B, a kit ~40 B) */
static struct { uint8_t set[WEB_SET_MAX + 4]; uint8_t blob[NBLOB][WEB_SET_MAX + 4]; } web_flash;
static uint32_t web_writes;
static int host_load(uint8_t *a, uint32_t max, void *p, uint32_t n)
{
    if (!a[0] || n > max || (uint32_t)(a[1] | a[2] << 8 | a[3] << 16) != n) return -1;
    memcpy(p, a + 4, n);
    return 0;
}
static int host_save(uint8_t *a, uint32_t max, const void *p, uint32_t n)
{
    if (n > max) return -1;
    a[0] = 1; a[1] = (uint8_t)n; a[2] = (uint8_t)(n >> 8); a[3] = (uint8_t)(n >> 16);
    memcpy(a + 4, p, n);
    web_writes++;
    return 0;
}
static int settings_load(void *p, uint32_t n) { return host_load(web_flash.set, WEB_SET_MAX, p, n); }
static int settings_save(const void *p, uint32_t n) { return host_save(web_flash.set, WEB_SET_MAX, p, n); }
static int blob_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? host_load(web_flash.blob[i], WEB_SET_MAX, p, n) : -1; }
static int blob_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? host_save(web_flash.blob[i], WEB_SET_MAX, p, n) : -1; }
static int slot_load(uint32_t i, void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }
static int slot_save(uint32_t i, const void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }

/* MIDI in: a queue, as usb.c and midi_uart.c fill it; out: dropped */
static uint8_t mq[64][3];
static uint32_t mq_w, mq_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2];
    mq_r++;
    return 1;
}
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2) { (void)st; (void)d1; (void)d2; }

/* SysEx: one frame in at a time, as usb.c keeps it; out: a queue of messages for the page */
#define KIT_HOST_FRAMES
#define KIT_HOST_SEND
#define WEB_SX 640u
static uint8_t sx_buf[WEB_SX], sx_frame[WEB_SX], sx_q[8192];
static uint32_t sx_frame_len, sx_qw, sx_qr;
static int ota_frame_get(const uint8_t **p, uint32_t *n)
{
    if (!sx_frame_len) return 0;
    *p = sx_frame; *n = sx_frame_len;
    return 1;
}
static void ota_frame_done(void) { sx_frame_len = 0; }
static int ed_room(uint32_t n) { return sizeof sx_q - (sx_qw - sx_qr) >= n; }
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    if (!ed_room(n)) return -1;
    while (n--) sx_q[sx_qw++ % sizeof sx_q] = *p++;
    return 0;
}

static uint32_t web_audio[3];                   /* platform.c's measurements: nothing to measure here (tests/edit_test.c sets them) */
static uint32_t audio_load(uint32_t who) { (void)who; return web_audio[0]; }
static uint32_t audio_usb_gaps(void) { return web_audio[1]; }
static uint32_t audio_dac_gaps(void) { return web_audio[2]; }
static void app_audio(int32_t *out, uint32_t n);
static void app_init(void);
static void app_pass(void);
static void platform_poll(void) { sx_frame_len = 0; }   /* (the page runs the clock: web_render; a frame nobody took: dropped) */

/* ---- the exports */
static float web_out_buf[2u * 4096u];
static int32_t web_ring[2u * 1024u];            /* rendered frames not yet handed out */
static uint32_t web_ring_n, web_ring_r, web_owed;

EXPORT float *web_out(void) { return web_out_buf; }
EXPORT uint16_t *web_fb(void) { return fb; }
EXPORT uint8_t *web_store(void) { return (uint8_t *)&web_flash; }
EXPORT uint32_t web_store_size(void) { return sizeof web_flash; }
EXPORT uint32_t web_store_writes(void) { return web_writes; }
EXPORT uint32_t web_leds_lo(void) { return (uint32_t)host_leds; }
EXPORT uint32_t web_leds_hi(void) { return (uint32_t)(host_leds >> 32); }
EXPORT uint32_t web_now(void) { return fm1_ms; }
EXPORT void web_init(void) { app_init(); }
EXPORT void web_keys(uint32_t mask) { fm1_in.notes = mask & 0x7FFFFFFu; }
EXPORT void web_button(uint32_t id, uint32_t down)
{
    if (id > 13u) return;
    if (down) { if (host_press[id] < 8u) host_press[id]++; fm1_in.buttons |= 1u << id; }
    else { host_rel |= 1u << id; fm1_in.buttons &= ~(1u << id); }
}
EXPORT void web_enc(uint32_t id, int32_t n) { host_enc[id % HOST_NENC] += n; }
EXPORT void web_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
#ifdef MIDI_RT_HOOK
    if (st >= 0xF8u) { MIDI_RT_HOOK(st); return; }
#endif
    if (st >= 0xF0u || mq_w - mq_r >= 64u) return;
    mq[mq_w % 64u][0] = (uint8_t)st; mq[mq_w % 64u][1] = (uint8_t)(d1 & 127u); mq[mq_w % 64u][2] = (uint8_t)(d2 & 127u);
    mq_w++;
}
EXPORT uint8_t *web_sx_buf(void) { return sx_buf; }
EXPORT uint32_t web_sx_in(uint32_t n)
{
    if (sx_frame_len || n < 3u || n > WEB_SX || sx_buf[0] != 0xF0u || sx_buf[n - 1u] != 0xF7u) return 0;
    memcpy(sx_frame, sx_buf + 1, n - 2u);
    sx_frame_len = n - 2u;
    return 1;
}
EXPORT uint32_t web_sx_out(void)
{
    uint32_t n = 0;
    while (sx_qr != sx_qw && n < WEB_SX) {
        sx_buf[n] = sx_q[sx_qr++ % sizeof sx_q];
        if (sx_buf[n++] == 0xF7u) break;
    }
    return n;
}
EXPORT void web_render(uint32_t n)              /* n <= 4096 frames, L R L R as float into web_out() */
{
    uint32_t i;
    if (n > 4096u) n = 4096u;
    for (i = 0; i < n; i++) {
        if (web_ring_r == web_ring_n) {          /* a millisecond at a time: the main loop, then the ISR's blocks */
            web_ring_r = web_ring_n = 0;
            while (!web_ring_n) {
                fm1_ms++;
                app_pass();
                web_owed += FS;
                while (web_owed >= 1000u * HALF_FRAMES) {
                    web_owed -= 1000u * HALF_FRAMES;
                    memset(web_ring + 2u * web_ring_n, 0, 2u * HALF_FRAMES * sizeof web_ring[0]);
                    uint32_t end = web_ring_n + HALF_FRAMES;
                    for (; web_ring_n < end; web_ring_n += RENDER_FRAMES) app_audio(web_ring + 2u * web_ring_n, RENDER_FRAMES);   /* (as platform.c) */
                }
            }
        }
        {
            int32_t l = web_ring[2u * web_ring_r], r = web_ring[2u * web_ring_r + 1u];
            web_out_buf[2u * i] = (float)(l > 32767 ? 32767 : l < -32767 ? -32767 : l) * (1.0f / 32768.0f);
            web_out_buf[2u * i + 1u] = (float)(r > 32767 ? 32767 : r < -32767 ? -32767 : r) * (1.0f / 32768.0f);
            web_ring_r++;
        }
    }
}
