/* SPDX-License-Identifier: GPL-3.0-only */
/* What the editor page (web/editor.html) sees of the Unterwerk, as kit_edit.h's cells, and the MIDI CCs.
 *
 *   cells 0..36   the parameters, in the order of the P_ enum
 *         37..44  the steps + 64: 4 of sequencer 1, 4 of sequencer 2
 *         45..68  the 8 cables: OUT jack, IN jack (1 + the jack, 0 = not plugged), amount + 64
 *         69..73  tempo (BPM), MIDI channel (0 OMNI), SYNC (1 INTERNAL), octave + 64, speaker and phones (1 on)
 *         74..82  to be read only: the kit's slot, edited, running, the step of sequencer 1 and of 2, a MIDI clock leads,
 *                 the tempo as it is now (BPM), SAVE (0 done, 1 waits for STOP and silence, 2 the last one failed), the
 *                 clock pulse playing (modulo 15120: every rhythm but /11 and /13 runs on over the end)
 *         83..94  the effects (kit_fx.h): delay TIME (0..7), FEEDBACK, TONE, MIX (0 off), chorus RATE, DEPTH, MIX (0
 *                 off), delay PING PONG (1), reverb SIZE, DAMPING, MIX (0 off), DRIVE (dB, 0 off)
 *         95, 96  the morph (kit_morph.h): the kit it goes to (0..63), how far (0..127; 0 again when the kit is changed otherwise)
 *   actions       1 transport (0 stop, 1 start), 2 play step (0..3 sequencer 1, 4..7 sequencer 2), 3 ADVANCE, 4 RESET,
 *                 5 load kit (0..63), 6 save as kit (0..63), and of the factory kit (0..63) into the working one: 7 all of
 *                 it, 8 its sound, 9 its pattern (the steps and what they play, the rhythms, CLOCK, LOGIC)
 *
 *   MIDI CC       14..31 parameters 0..17, 85..90 parameters 18..23, 110..119 parameters 24..33, 80..82 parameters 34..36,
 *                 71 RESONANCE, 74 CUTOFF (a divisor's and a switch's positions share 0..127 evenly); 102..109 the steps
 *                 (64 = 0); 75..78 the delay's TIME, FEEDBACK, TONE, PING PONG, 94 its MIX; 79 the chorus's RATE, 95 DEPTH,
 *                 93 MIX; 12 the reverb's SIZE, 13 DAMPING, 91 its MIX; 92 DRIVE; 9 the morph */
#pragma once

enum { EC_P = 0, EC_ST = NP, EC_CAB = EC_ST + 8, EC_TEMPO = EC_CAB + 3 * NCAB, EC_CH, EC_SYNC, EC_OCT, EC_SPK, EC_SLOT,
       EC_EDITED, EC_RUN, EC_STEP1, EC_STEP2, EC_EXT, EC_BPM, EC_SAVE, EC_PULSE, EC_FX, EC_MTO = EC_FX + NFX, EC_MPOS, EC_N };
static uint32_t save_fail;

static void kit_touched(void) { set.edited = 1; dirty = 1; t_change = fm1_ms; }

static uint32_t ed_get(uint32_t i)
{
    if (i < EC_ST) return set.kit.p[i];
    if (i < EC_CAB) return (uint32_t)(set.kit.step[i - EC_ST] + 64);
    if (i < EC_TEMPO) {
        const cable_t *c = &set.kit.cab[(i - EC_CAB) / 3u];
        uint32_t f = (i - EC_CAB) % 3u;
        return f == 0u ? c->src : f == 1u ? c->dst : (uint32_t)(c->amt + 64);
    }
    if (i >= EC_FX && i < EC_MTO) return fx_get(&set.kit, i - EC_FX);
    switch (i) {
    case EC_TEMPO: return set.tempo;
    case EC_CH: return set.ch;
    case EC_SYNC: return set.sync_int;
    case EC_OCT: return (uint32_t)((int8_t)set.oct + 64);
    case EC_SPK: return !(set.flags & F_SPK_OFF);
    case EC_SLOT: return set.slot;
    case EC_EDITED: return set.edited;
    case EC_RUN: return clk_run;
    case EC_STEP1: return seq_pos[0] % 4u;
    case EC_STEP2: return seq_pos[1] % 4u;
    case EC_EXT: return (uint32_t)clk_ext();
    case EC_MTO: return mo_to;
    case EC_MPOS: return mo_pos;
    case EC_BPM: return (clock_bpm10() + 5u) / 10u;
    case EC_PULSE: { uint32_t m = pulse_n; return m ? (m - 1u) % 15120u : 0u; }
    default: return save_req ? 1u : save_fail ? 2u : 0u;
    }
}

static void ed_set(uint32_t i, uint32_t v)
{
    if (ed_get(i) == v) return;
    if (i < EC_ST) set.kit.p[i] = (uint8_t)clampi((int32_t)v, PM[i].lo, PM[i].hi);
    else if (i < EC_CAB) set.kit.step[i - EC_ST] = (int8_t)clampi((int32_t)v - 64, -64, 63);
    else if (i < EC_TEMPO) {
        cable_t *c = &set.kit.cab[(i - EC_CAB) / 3u];
        uint32_t f = (i - EC_CAB) % 3u;
        if (f == 0u) c->src = (uint8_t)clampi((int32_t)v, 0, NSRC);
        else if (f == 1u) c->dst = (uint8_t)clampi((int32_t)v, 0, NDST);
        else c->amt = (int8_t)clampi((int32_t)v - 64, -64, 63);
    } else if (i >= EC_FX && i < EC_MTO) fx_put(&set.kit, i - EC_FX, (int32_t)v);
    else {
        switch (i) {
        case EC_MTO: morph(v < NKIT ? v : NKIT - 1u, mo_pos); return;
        case EC_MPOS: morph(mo_to, v < 127u ? v : 127u); return;
        case EC_TEMPO: clk_tempo = set.tempo = (uint8_t)clampi((int32_t)v, 40, 240); break;
        case EC_CH: set.ch = (uint8_t)clampi((int32_t)v, 0, 16); break;
        case EC_SYNC: set.sync_int = v != 0u; clock_set_sync(set.sync_int); break;
        case EC_OCT: set.oct = (uint8_t)clampi((int32_t)v - 64, -2, 2); break;
        case EC_SPK: set.flags = (uint8_t)(v ? set.flags & ~F_SPK_OFF : set.flags | F_SPK_OFF); break;
        default: return;
        }
        dirty = 1; t_change = fm1_ms;
        return;
    }
    kit_touched();
    morph_check();
}

static uint32_t ed_act(uint32_t a, uint32_t arg)
{
    switch (a) {
    case 1: if (arg) clock_start(); else clock_stop(); return 0;
    case 2: publish(); push(T_STEP, arg & 7u, 127, 0); return 0;   /* (as the step's key) */
    case 3: push(T_ADV, 0, 0, 0); return 0;
    case 4: push(T_RESET, 0, 0, 0); return 0;
    case 5:
        if (arg >= NKIT || save_req) return 1;     /* (a kit still waiting to be saved would be lost) */
        kit_load(arg); publish(); dirty = 1; t_change = fm1_ms; msg = KIT_NAME[arg]; msg_t = fm1_ms;
        return 0;
    case 6:
        if (arg >= NKIT || save_req) return 1;
        set.slot = (uint8_t)arg;
        save_req = 1; save_fail = 0;
        msg = clk_run ? "SAVES WHEN STOPPED" : 0; msg_t = fm1_ms;
        return 0;
    case 7: case 8: case 9: {
        const kit_t was = set.kit;
        if (arg >= NKIT) return 1;
        set.kit = KIT0[arg];
        if (a != 7u) {                          /* one's sound with the other's pattern */
            static const uint8_t PAT[] = {P_SEQ1_AS, P_SEQ2_AS, P_QUANT, P_OCT, P_R1, P_R2, P_R3, P_R4,
                                          P_R1_RT, P_R2_RT, P_R3_RT, P_R4_RT, P_CLKDIV, P_LOGIC};
            const kit_t *pat = a == 9u ? &KIT0[arg] : &was;
            uint32_t i;
            if (a == 9u) set.kit = was;
            memcpy(set.kit.step, pat->step, sizeof set.kit.step);
            for (i = 0; i < sizeof PAT; i++) set.kit.p[PAT[i]] = pat->p[PAT[i]];
        }
        kit_touched(); publish();
        return 0;
    }
    default: return 1;
    }
}

static void cc_in(uint32_t n, uint32_t v)        /* a MIDI CC kit_midi.h does not take itself (main loop, or LCD_IDLE) */
{
    uint32_t i;
    if (n >= 14u && n <= 31u) i = n - 14u;
    else if (n >= 85u && n <= 90u) i = n - 85u + 18u;
    else if (n >= 110u && n <= 119u) i = n - 110u + 24u;
    else if (n >= 80u && n <= 82u) i = n - 80u + 34u;
    else if (n == 71u) i = P_RESO;
    else if (n == 74u) i = P_CUTOFF;
    else if (n >= 102u && n <= 109u) { ed_set(EC_ST + n - 102u, v); return; }
    else if (n == 12u || n == 13u) { ed_set(EC_FX + X_SIZE + n - 12u, v); return; }
    else if (n == 91u) { ed_set(EC_FX + X_RMIX, v); return; }
    else if (n == 9u) { ed_set(EC_MPOS, v); return; }
    else if (n == 92u) { ed_set(EC_FX + X_DRIVE, v / 4u); return; }
    else if ((n >= 75u && n <= 79u) || (n >= 93u && n <= 95u)) {
        static const uint8_t X75[5] = {X_TIME, X_FB, X_TONE, X_PING, X_RATE}, X93[3] = {X_CMIX, X_DMIX, X_DEPTH};
        i = n < 93u ? X75[n - 75u] : X93[n - 93u];
        ed_set(EC_FX + i, FX_HI[i] < 127u ? v * (FX_HI[i] + 1u) / 128u : v);
        return;
    }
    else return;
    if (PM[i].hi < 127u) v = PM[i].lo + v * (PM[i].hi - PM[i].lo + 1u) / 128u;
    ed_set(EC_P + i, v);
}

#define EDIT_CELLS ((uint32_t)EC_N)
#define EDIT_GET(i) ed_get(i)
#define EDIT_SET(i, v) ed_set(i, v)
#define EDIT_ACT(a, arg) ed_act(a, arg)
#define EDIT_SCOPE(d, div) scope_take(d, div)
#define EDIT_TAG0 'S'
#define EDIT_TAG1 'H'
#include "kit_edit.h"
