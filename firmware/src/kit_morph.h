/* SPDX-License-Identifier: GPL-3.0-only */
/* The morph: the kit on its way to another one, mo_pos 0 .. 127, as Pochwerk has it. Numbers slide, switches flip half way,
 * the steps one after the other; a cable that both have slides, another one fades out by the middle and the new one in. Any
 * other change of the kit is where the next move starts from: mo_pos is 0 again.
 *
 * Include it after kit_read; needs kit_t (p, step, cab), set, PM, fx_get / fx_put (kit_fx.h), clampi, and
 *   MORPH_FLIP(i)   1: parameter i flips half way, 0: it slides
 *   MORPH_TOUCHED() the kit was changed (main loop)
 * After every change of the kit by anything else: morph_check() (once a pass is enough) */
#pragma once

#define MORPH_STEPS ((uint32_t)sizeof set.kit.step)
static kit_t mo_a, mo_b, mo_last;
static uint32_t mo_to = 1, mo_pos;
static int32_t mo_mix(int32_t a, int32_t b, int32_t t) { int32_t d = (b - a) * t; return a + (d + (d < 0 ? -63 : 63)) / 127; }
static void morph_check(void)
{
    const uint8_t *a = (const uint8_t *)&set.kit, *b = (const uint8_t *)&mo_last;
    uint32_t i;
    if (mo_pos) for (i = 0; i < sizeof mo_last; i++) if (a[i] != b[i]) { mo_pos = 0; break; }
}
static void morph(uint32_t to, uint32_t pos)
{
    int32_t t = (int32_t)pos;
    uint32_t i, late = pos >= 64u;
    kit_t k;
    morph_check();
    if (!mo_pos) mo_a = set.kit;
    if (!mo_pos || to != mo_to) kit_read(to, &mo_b);
    mo_to = to;
    if (!pos && !mo_pos) return;
    k = pos == 127u ? mo_b : mo_a;
    for (i = 0; i < NP; i++) k.p[i] = MORPH_FLIP(i) ? (late ? mo_b : mo_a).p[i] : (uint8_t)mo_mix(mo_a.p[i], mo_b.p[i], t);
    for (i = 0; i < MORPH_STEPS; i++) k.step[i] = pos * (MORPH_STEPS + 1u) >= (i + 1u) * 127u ? mo_b.step[i] : mo_a.step[i];
    for (i = 0; i < NCAB; i++) {
        const cable_t *a = &mo_a.cab[i], *b = &mo_b.cab[i], *c = late ? b : a;
        k.cab[i].src = c->src; k.cab[i].dst = c->dst;
        k.cab[i].amt = (int8_t)(a->src == b->src && a->dst == b->dst ? mo_mix(a->amt, b->amt, t) : late ? c->amt * (t - 63) / 64 : c->amt * (64 - t) / 64);
    }
    for (i = 0; i < NFX; i++) fx_put(&k, i, i == X_TIME || i == X_PING ? (int32_t)fx_get(late ? &mo_b : &mo_a, i) : mo_mix((int32_t)fx_get(&mo_a, i), (int32_t)fx_get(&mo_b, i), t));
    set.kit = mo_last = k;
    mo_pos = pos;
    MORPH_TOUCHED();
}
