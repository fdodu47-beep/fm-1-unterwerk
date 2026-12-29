/* SPDX-License-Identifier: GPL-3.0-only */
/* Where the three synths keep your data in flash, per board (store_flash.h: settings_*, blob_*). Macros and compile-time
 * checks only, so the host tests include it. The same file in Pochwerk, Unterwerk and Faltwerk but for STORE_SYNTH.
 *
 * Each synth has an area of its own, 9 sectors: the settings, then the NBLOB blobs. One may be installed over the other
 * and back, and every one finds its kits again:
 *
 *                    FM-1                  SMK-37 (Pro, Elite, MKE-P37)
 *   0 Pochwerk       0x97000..0x9FFFF      0xA6000..0xAEFFF
 *   1 Unterwerk      0xA0000..0xA8FFF      0xB0000..0xB8FFF
 *   2 Faltwerk       0xA9000..0xB1FFF      0xE1000..0xE9FFF
 *   shared until Pochwerk 0.6, Unterwerk 0.5, Faltwerk 0.4 (OLD_*):
 *     settings       0xFC000               0x9D000
 *     blobs          0xF4000..0xFBFFF      0x9E000..0xA5FFF
 *     owner tag      -                     0xAF000: "SMK37DATA" + the family (smk_owner_check)
 *
 * What a synth finds of its own in the shared place it copies once, at boot, to its area (store_migrate): a record says by
 * its length whose it is (OLD_SET_N, OLD_BLOB_N), on the SMK-37 the owner tag says it too. On the FM-1 the shared place is
 * only read, never written: the others still find theirs there, and an older version its own.
 *
 * On the FM-1 the areas lie in the stock firmware's VM, in what the slots of Dinghy (never used by the synths) could write
 * before; Felucca and the firmwares made from it keep their projects and samples there too, and may write over it. On the SMK-37 they avoid
 * every sector an older version of the synths clears at boot. Calibration (0xC1000), BT pairing, the stock resources and
 * key_mac are never in reach: FL_RANGE_OK below is the app's allow-list, with this synth's own area and no other's, and the
 * SMK-37's RAM flash driver refuses every protected range on its own as well (FL_GUARD, hal/fm1_flash_map.h). */
#pragma once
#include <stdint.h>

#define STORE_SYNTH 1u                          /* 0 Pochwerk, 1 Unterwerk, 2 Faltwerk */
#define STORE_SYNTHS 3u
#ifndef STORE_MAGIC
#define STORE_MAGIC 0x59474E44u                 /* "DNGY": settings and blobs */
#endif
#define NBLOB 8u                                /* blobs: one 4 KiB sector each */
#define STORE_LEN ((1u + NBLOB) * 0x1000u)      /* an area: the settings and the blobs */

#if BOARD_SMK37
#define STORE_AT(i) ((i) == 0u ? 0x000A6000u : (i) == 1u ? 0x000B0000u : 0x000E1000u)
#define OLD_SETTINGS_AT 0x0009D000u
#define OLD_BLOBS_AT 0x0009E000u
#define OWNER_AT 0x000AF000u                    /* (the kit's place for it) */
/* the owner tags' families, 1..7 of A-Z 0-9. The first names stay: another one and an SMK-37 no longer finds its old kits */
#define STORE_FAMILIES {"DFAM1", "SUBH1", "WEST1"}
#else
#define STORE_AT(i) (0x00097000u + (i) * STORE_LEN)
#define OLD_SETTINGS_AT 0x000FC000u
#define OLD_BLOBS_AT 0x000F4000u
#endif
#define SETTINGS_AT STORE_AT(STORE_SYNTH)
#define BLOBS_AT (SETTINGS_AT + 0x1000u)

/* the lengths of the records in the shared place, by synth: the settings, the blobs (the banks of 8, 3 and 1 kits). Frozen: what the
 * versions up to 0.6 / 0.5 / 0.4 wrote, whatever a kit becomes (tests/store_test.c: no two synths have one in common) */
#define OLD_SET_N {82u, 87u, 72u}
#define OLD_BLOB_N {{592u, 222u, 74u}, {632u, 79u, 79u}, {512u, 64u, 64u}}

#if BOARD_SMK37
#define FL_RANGE_OK(off, n) (FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_IN(off, n, SETTINGS_AT, SETTINGS_AT + STORE_LEN) || \
                             FL_IN(off, n, OLD_SETTINGS_AT, OLD_SETTINGS_AT + STORE_LEN) || FL_IN(off, n, OWNER_AT, OWNER_AT + 0x1000u))
#else
#define FL_RANGE_OK(off, n) (FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_IN(off, n, SETTINGS_AT, SETTINGS_AT + STORE_LEN))
#endif
#include "fm1_flash_map.h"
#define SECTOR_MAX (4096u - 12u)                /* settings, a blob: the sector minus the header */
#define TAIL_AT 2048u                           /* a second record in a settings or blob sector (store_flash.h: *_tail_*) */
#define TAIL_MAX (4096u - TAIL_AT - 12u)

#if BOARD_SMK37
_Static_assert(OLD_BLOBS_AT == OLD_SETTINGS_AT + 0x1000u && OLD_SETTINGS_AT == FL_DATA_LO, "SMK store: the shared place");
_Static_assert(OLD_SETTINGS_AT + STORE_LEN <= STORE_AT(0u) && STORE_AT(0u) + STORE_LEN <= OWNER_AT &&
               OWNER_AT + 0x1000u <= STORE_AT(1u) && STORE_AT(1u) + STORE_LEN <= FL_DATA_HI, "SMK store: overlap in FL_DATA");
_Static_assert(STORE_AT(2u) >= FL_SMP_LO && STORE_AT(2u) + STORE_LEN <= FL_SMP_HI, "SMK store: outside FL_SMP");
_Static_assert(FL_WIN_SAFE(SETTINGS_AT, SETTINGS_AT + STORE_LEN) && FL_WIN_SAFE(OLD_SETTINGS_AT, OWNER_AT + 0x1000u),
               "SMK store: overlaps a protected range");

/* the 16-byte owner tag of synth i: "SMK37DATA" + the family, zero padded (a 7-letter family fills it, no NUL) */
static void smk_owner_tag(uint8_t tag[16], uint32_t synth)
{
    static const char FAM[STORE_SYNTHS][8] = STORE_FAMILIES;
    uint32_t i;
    for (i = 0; i < 16u; i++)
        tag[i] = i < 9u ? (uint8_t)"SMK37DATA"[i] : (uint8_t)FAM[synth][i - 9u];
}
#else
_Static_assert(STORE_AT(0u) >= FL_DATA_LO && STORE_AT(STORE_SYNTHS) <= FL_DATA_HI, "FM-1 store: outside FL_DATA");
#endif
