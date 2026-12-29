/* SPDX-License-Identifier: GPL-3.0-only */
/* The storage: records of [magic][length][crc32] then the bytes, at the places of store.h. Included by platform.c, and by
 * tests/store_test.c over a fake flash. Needs st_read, fl_erase4k, fl_write, fm1_wdt_feed, flash_ok. A save erases (~50 ms a
 * sector with the interrupts off: the sound drops out), so save when nothing plays, not on every knob step. Each sector wears
 * out after ~100,000 */
#pragma once
static uint32_t crc32_add(uint32_t c, const uint8_t *p, uint32_t n)
{
    uint32_t k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return c;
}
static uint32_t crc32(const uint8_t *p, uint32_t n) { return ~crc32_add(0xFFFFFFFFu, p, n); }
static int area_load(uint32_t at, uint32_t max, uint32_t magic, void *p, uint32_t n)   /* reads straight into p */
{
    uint32_t h[3];
    if (!flash_ok || n > max || st_read(at, h, sizeof h) || h[0] != magic || h[1] != n || st_read(at + sizeof h, p, n))
        return -1;
    return crc32(p, n) == h[2] ? 0 : -1;
}
static int area_save(uint32_t at, uint32_t sectors, uint32_t magic, const void *p, uint32_t n)   /* p in RAM */
{
    uint32_t h[3] = {magic, n, 0}, k, took;
    int rc;
    if (!flash_ok || n > sectors * 0x1000u - sizeof h)
        return -1;
    h[2] = crc32(p, n);
    for (k = 0; k < sectors; k++) {
        fm1_wdt_feed();                         /* (~50 ms an erase) */
        if ((rc = fl_erase4k(at + k * 0x1000u, &took)) != 0)
            return rc;
    }
    if ((rc = fl_write(at + sizeof h, p, n)) != 0)
        return rc;
    return fl_write(at, (const uint8_t *)h, sizeof h);   /* the header last: a cut save stays invalid */
}
/* one sector each, up to SECTOR_MAX bytes; 0: done. A load that fails leaves p as it was (a copy first) */
static int sector_load(uint32_t at, void *p, uint32_t n)
{
    static uint8_t buf[SECTOR_MAX];
    if (n > sizeof buf || area_load(at, SECTOR_MAX, STORE_MAGIC, buf, n))
        return -1;
    memcpy(p, buf, n);
    return 0;
}
static int settings_load(void *p, uint32_t n) { return sector_load(SETTINGS_AT, p, n); }
static int settings_save(const void *p, uint32_t n) { return area_save(SETTINGS_AT, 1u, STORE_MAGIC, p, n); }
static int blob_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? sector_load(BLOBS_AT + i * 0x1000u, p, n) : -1; }
static int blob_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? area_save(BLOBS_AT + i * 0x1000u, 1u, STORE_MAGIC, p, n) : -1; }
/* a second record in the same sector, from TAIL_AT on: save it right after the first one, whose save erases both. Who knows
 * nothing of it (an older firmware) reads the first as ever. On -1 p holds rubbish. The first: up to TAIL_AT - 12 bytes then */
#define TAIL_MAGIC 0x4C494154u                  /* "TAIL" */
static int sector_tail_load(uint32_t at, void *p, uint32_t n) { return area_load(at + TAIL_AT, TAIL_MAX, TAIL_MAGIC ^ STORE_MAGIC, p, n); }
static int sector_tail_save(uint32_t at, const void *p, uint32_t n)
{
    uint32_t h[3] = {TAIL_MAGIC ^ STORE_MAGIC, n, 0};
    int rc;
    if (!flash_ok || n > TAIL_MAX) return -1;
    h[2] = crc32(p, n);
    if ((rc = fl_write(at + TAIL_AT + sizeof h, p, n)) != 0) return rc;
    return fl_write(at + TAIL_AT, (const uint8_t *)h, sizeof h);
}
static int settings_tail_load(void *p, uint32_t n) { return sector_tail_load(SETTINGS_AT, p, n); }
static int settings_tail_save(const void *p, uint32_t n) { return sector_tail_save(SETTINGS_AT, p, n); }
static int blob_tail_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? sector_tail_load(BLOBS_AT + i * 0x1000u, p, n) : -1; }
static int blob_tail_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? sector_tail_save(BLOBS_AT + i * 0x1000u, p, n) : -1; }

/* the length of a whole settings or blob record (magic and CRC right), 0: none */
static uint32_t rec_len(uint32_t at)
{
    uint32_t h[3], c = 0xFFFFFFFFu, i, k;
    uint8_t b[64];
    if (st_read(at, h, sizeof h) || h[0] != STORE_MAGIC || !h[1] || h[1] > SECTOR_MAX)
        return 0;
    for (i = 0; i < h[1]; i += k) {
        k = h[1] - i < sizeof b ? h[1] - i : (uint32_t)sizeof b;
        if (st_read(at + sizeof h + i, b, k)) return 0;
        c = crc32_add(c, b, k);
    }
    return ~c == h[2] ? h[1] : 0u;
}
/* a sector with all its records, from the shared place: the header last, a cut copy stays invalid and is made again */
static int sector_copy(uint32_t to, uint32_t from)
{
    uint8_t h[12], b[256];
    uint32_t i, j, k, used, took;
    int rc;
    fm1_wdt_feed();
    if ((rc = fl_erase4k(to, &took)) != 0) return rc;
    for (i = sizeof h; i < 0x1000u; i += k) {
        k = 256u - (i & 255u);
        if (st_read(from + i, b, k)) return -1;
        for (j = 0, used = 0; j < k; j++) used |= b[j] != 0xFFu;
        if (used && (rc = fl_write(to + i, b, k)) != 0) return rc;
    }
    if (st_read(from, h, sizeof h)) return -1;
    return fl_write(to, h, sizeof h);
}
/* at boot, before the audio: what this synth saved in the shared place (up to Pochwerk 0.6, Unterwerk 0.5, Faltwerk 0.4) goes to
 * its own area, sector by sector, where nothing valid is yet. The others' records stay where they are, unread */
static uint8_t store_moved;                     /* how many sectors this boot */
static void store_migrate(void)
{
    static const uint16_t SET_N[STORE_SYNTHS] = OLD_SET_N, BLOB_N[STORE_SYNTHS][3] = OLD_BLOB_N;
    uint32_t i, n, ours;
    if (!flash_ok)
        return;
#if BOARD_SMK37
    {
        uint8_t tag[16], want[16];
        smk_owner_tag(want, STORE_SYNTH);
        if (st_read(OWNER_AT, tag, 16)) return;
        for (i = 0; i < 16u; i++)
            if (tag[i] != want[i]) return;
    }
#endif
    for (i = 0; i < 1u + NBLOB; i++) {
        uint32_t from = i ? OLD_BLOBS_AT + (i - 1u) * 0x1000u : OLD_SETTINGS_AT, to = SETTINGS_AT + i * 0x1000u;
        if (rec_len(to) || !(n = rec_len(from)))
            continue;
        ours = i ? n == BLOB_N[STORE_SYNTH][0] || n == BLOB_N[STORE_SYNTH][1] || n == BLOB_N[STORE_SYNTH][2]
                 : n == SET_N[STORE_SYNTH];
        if (ours && !sector_copy(to, from))
            store_moved++;
    }
}
#if BOARD_SMK37
/* the shared place's owner (the kit's convention): a tag of one of the three synths, leave everything as it is (its kits
 * may still wait there for it); anything else (the stock settings, another port's data) is cleared once and our tag
 * written, before the audio starts. The synths' own areas need no tag: a record in them is checked as it loads */
static uint8_t smk_store_cleared;               /* (the panel check shows it) */
static void smk_owner_check(void)
{
    uint8_t tag[16], want[16];
    uint32_t i, s, same, took;
    if (!flash_ok || st_read(OWNER_AT, tag, 16))
        return;
    for (s = 0; s < STORE_SYNTHS; s++) {
        smk_owner_tag(want, s);
        for (i = 0, same = 1; i < 16u; i++)
            same &= tag[i] == want[i];
        if (same)
            return;
    }
    for (i = 0; i < 1u + NBLOB; i++) {
        fm1_wdt_feed();                         /* (~50 ms an erase) */
        fl_erase4k(OLD_SETTINGS_AT + i * 0x1000u, &took);
    }
    smk_owner_tag(want, STORE_SYNTH);
    fl_erase4k(OWNER_AT, &took);
    fl_write(OWNER_AT, want, 16);
    smk_store_cleared = 1;
}
#endif
