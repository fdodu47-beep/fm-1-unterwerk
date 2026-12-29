/* SPDX-License-Identifier: GPL-3.0-only */
/* store_flash.h over a fake flash (build with -DBOARD_SMK37=0 or 1): what this synth and the others saved in the place they
 * shared until Pochwerk 0.6, Unterwerk 0.5, Faltwerk 0.4. This synth's goes to its own area once, byte for byte; the others'
 * stays where it is; a copy cut off by a power loss is made again; nothing outside the allow-list is ever touched. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "store.h"

static uint8_t FL[0x100000], was[0x100000];
static uint8_t flash_ok = 1;
static int bad_access, erases, cut = -1;         /* cut: so many flash operations, then the power is gone */
static int dead(void) { return cut == 0 || (cut > 0 && --cut == 0); }
static int st_read(uint32_t off, void *d, uint32_t n) { memcpy(d, FL + off, n); return 0; }
static int fl_erase4k(uint32_t off, uint32_t *t)
{
    (void)t;
    if (!FL_GUARD(off, 0x1000u) || off % 0x1000u) { bad_access++; return -1; }
    if (dead()) return -1;
    memset(FL + off, 0xFF, 0x1000); erases++;
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    uint32_t i;
    if (!FL_GUARD(off, n)) { bad_access++; return -1; }
    if (dead()) return -1;
    for (i = 0; i < n; i++) FL[off + i] &= s[i];
    return 0;
}
static void fm1_wdt_feed(void) {}
#include "store_flash.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static const uint16_t SN[STORE_SYNTHS] = OLD_SET_N, BN[STORE_SYNTHS][3] = OLD_BLOB_N;
/* as an older version wrote it; tail: Pochwerk's second record */
static void old_put(uint32_t at, uint32_t n, uint8_t fill, uint32_t tail)
{
    uint32_t h[3] = {STORE_MAGIC, n, 0};
    memset(FL + at, 0xFF, 0x1000);
    memset(FL + at + 12, fill, n);
    h[2] = crc32(FL + at + 12, n);
    memcpy(FL + at, h, 12);
    if (tail) {
        uint32_t t[3] = {TAIL_MAGIC ^ STORE_MAGIC, tail, 0};
        memset(FL + at + TAIL_AT + 12, fill ^ 0x55, tail);
        t[2] = crc32(FL + at + TAIL_AT + 12, tail);
        memcpy(FL + at + TAIL_AT, t, 12);
    }
}
static void owner(int synth)                      /* -1: somebody else's */
{
#if BOARD_SMK37
    if (synth < 0) memcpy(FL + OWNER_AT, "SMK37DATASLOOP\0\0", 16); else smk_owner_tag(FL + OWNER_AT, (uint32_t)synth);
#else
    (void)synth;
#endif
}
static void boot(void)
{
    store_moved = 0;
#if BOARD_SMK37
    smk_owner_check();
#endif
    store_migrate();
}
static int same_but_mine(void)                    /* nothing outside this synth's area has changed */
{
    return !memcmp(FL, was, SETTINGS_AT) && !memcmp(FL + SETTINGS_AT + STORE_LEN, was + SETTINGS_AT + STORE_LEN, sizeof FL - SETTINGS_AT - STORE_LEN);
}
#define ME STORE_SYNTH
#define OTHER ((STORE_SYNTH + 1u) % STORE_SYNTHS)
#define THIRD ((STORE_SYNTH + 2u) % STORE_SYNTHS)

int main(void)
{
    uint8_t buf[SECTOR_MAX], t[128];
    uint32_t i, j, k, l;

    /* no two synths have a length in common: a record says whose it is */
    for (i = 0; i < STORE_SYNTHS; i++)
        for (j = 0; j < STORE_SYNTHS; j++) {
            if (i == j) continue;
            CHECK(SN[i] != SN[j]);
            for (k = 0; k < 3u; k++) for (l = 0; l < 3u; l++) CHECK(BN[i][k] != BN[j][l]);
        }
    for (i = 0; i < STORE_SYNTHS; i++)
        for (j = i + 1u; j < STORE_SYNTHS; j++)
            CHECK(STORE_AT(i) + STORE_LEN <= STORE_AT(j));

    /* a new unit: nothing to take over, nothing erased */
    memset(FL, 0xFF, sizeof FL); owner((int)ME); boot();
    CHECK(store_moved == 0 && erases == 0 && blob_load(0, buf, BN[ME][0]) == -1);

    /* a mixed shared place: mine in the settings and blobs 0, 1, 2 (each length), the others' in 3 and 4, rubbish in 5, a
     * broken one of mine in 6 */
    memset(FL, 0xFF, sizeof FL); owner((int)ME);
    old_put(OLD_SETTINGS_AT, SN[ME], 0x11, 40);
    for (i = 0; i < 3u; i++) old_put(OLD_BLOBS_AT + i * 0x1000u, BN[ME][i], (uint8_t)(0x20u + i), i ? 0 : 128);
    old_put(OLD_BLOBS_AT + 0x3000u, BN[OTHER][0], 0x33, 0);
    old_put(OLD_BLOBS_AT + 0x4000u, BN[THIRD][0], 0x44, 0);
    memset(FL + OLD_BLOBS_AT + 0x5000u, 0x5A, 0x1000);
    old_put(OLD_BLOBS_AT + 0x6000u, BN[ME][0], 0x66, 0); FL[OLD_BLOBS_AT + 0x6000u + 20u] ^= 1u;
    memcpy(was, FL, sizeof FL);
    boot();
    CHECK(store_moved == 4 && erases == 4 && same_but_mine());
    CHECK(!memcmp(FL + SETTINGS_AT, FL + OLD_SETTINGS_AT, 0x1000) && !memcmp(FL + BLOBS_AT, FL + OLD_BLOBS_AT, 0x3000));      /* the tails too */
    CHECK(!settings_load(buf, SN[ME]) && buf[0] == 0x11 && !settings_tail_load(t, 40) && t[0] == (0x11 ^ 0x55));
    CHECK(!blob_load(0, buf, BN[ME][0]) && buf[0] == 0x20 && !blob_tail_load(0, t, 128) && t[127] == (0x20 ^ 0x55));
    CHECK(!blob_load(2, buf, BN[ME][2]) && buf[0] == 0x22);
    for (i = 3; i < NBLOB; i++) CHECK(!rec_len(BLOBS_AT + i * 0x1000u));

    /* the next boots leave it alone, also after a save here and another synth's save there */
    boot(); CHECK(store_moved == 0 && erases == 4);
    memset(buf, 0x77, sizeof buf); CHECK(!blob_save(0, buf, BN[ME][0]) && !settings_save(buf, SN[ME]));
    old_put(OLD_BLOBS_AT, BN[OTHER][0], 0x99, 0);
    boot(); CHECK(store_moved == 0 && !blob_load(0, buf, BN[ME][0]) && buf[0] == 0x77);

    /* the other two synths' areas: neither read nor written */
    memcpy(was, FL, sizeof FL);
    for (i = 0; i < NBLOB; i++) CHECK(!blob_save(i, buf, BN[ME][0]));
    CHECK(same_but_mine());

    /* the power goes at any moment of the copy: the next boot has it whole */
    for (k = 1; k < 24u; k++) {
        memset(FL, 0xFF, sizeof FL); owner((int)ME);
        old_put(OLD_SETTINGS_AT, SN[ME], 0x11, 40);
        old_put(OLD_BLOBS_AT, BN[ME][0], 0x20, 128);
        cut = (int)k; boot(); cut = -1;
        CHECK(!rec_len(SETTINGS_AT) || !memcmp(FL + SETTINGS_AT, FL + OLD_SETTINGS_AT, 0x1000));
        CHECK(!rec_len(BLOBS_AT) || !memcmp(FL + BLOBS_AT, FL + OLD_BLOBS_AT, 0x1000));
        boot();
        CHECK(!memcmp(FL + SETTINGS_AT, FL + OLD_SETTINGS_AT, 0x1000) && !memcmp(FL + BLOBS_AT, FL + OLD_BLOBS_AT, 0x1000));
    }

#if BOARD_SMK37
    /* the owner tag: another synth's place is left whole (it takes its kits over when it comes back) .. */
    memset(FL, 0xFF, sizeof FL); owner((int)OTHER);
    old_put(OLD_SETTINGS_AT, SN[OTHER], 0x11, 0); old_put(OLD_BLOBS_AT, BN[OTHER][0], 0x20, 0);
    memcpy(was, FL, sizeof FL); erases = 0; boot();
    CHECK(!erases && !store_moved && !memcmp(FL, was, sizeof FL));
    /* .. a stranger's is cleared once and tagged, the kits in this synth's own area stay */
    owner(-1); memset(buf, 0x42, sizeof buf); CHECK(!blob_save(1, buf, BN[ME][0]));
    erases = 0; boot();
    CHECK(erases == 10 && smk_store_cleared && !rec_len(OLD_BLOBS_AT) && !memcmp(FL + OWNER_AT, "SMK37DATA", 9));
    CHECK(!blob_load(1, buf, BN[ME][0]) && buf[0] == 0x42);
    boot(); CHECK(erases == 10);
#else
    CHECK(!FL_GUARD(OLD_SETTINGS_AT, 0x1000u) && !FL_GUARD(OLD_BLOBS_AT, 0x1000u));   /* read only */
#endif
    CHECK(bad_access == 0);
    printf(fails ? "store_test: %d failed\n" : "store_test: all passed\n", fails);
    return fails != 0;
}
