/* SPDX-License-Identifier: GPL-3.0-only */
/* Unterwerk: a polyrhythmic subharmonic synthesizer in the manner of the Moog Subharmonicon, for the
 * M-VAVE FM-1. Unofficial: not affiliated with, endorsed by or connected to Moog Music or M-VAVE.
 *
 * The instrument, as the original's signal flow has it:
 *   2 VCOs, each with 2 SUBHARMONIC oscillators at the VCO's frequency divided by 1..16 (the undertone series):
 *   six voices from two oscillators. Saw, square or both.
 *   MIXER          the six levels into a 4-pole ladder low pass (CUTOFF, RESONANCE, EG AMT), then the VCA
 *   2 ENVELOPES    attack / decay for the VCF and the VCA; EG OFF = a drone (the VCA open, the filter still)
 *   2 SEQUENCERS   4 steps each; sequencer 1 plays VCO 1 and / or its SUB 1 / SUB 2 (the step changes the
 *                  divisor), sequencer 2 the same for VCO 2. SEQ OCT +-1 / +-2 / +-5, QUANTIZE off, 12-ET, 8-ET,
 *                  12-JI, 8-JI, GLIDE
 *   4 RHYTHMS      each divides the clock by 1..16 and drives SEQ 1, SEQ 2, both or nothing; a sequencer steps when
 *                  one of its rhythms fires (LOGIC OR), or when an odd number of them does (XOR). Each step
 *                  triggers the envelopes.
 *   EFFECTS        drive, chorus, delay in the clock's tempo, reverb (kit_fx.h); their knobs are IN jacks too
 *
 * The panel:
 *   EDIT LFO FX ENV ARP HOME SEQ   pages VCO 1, VCO 2, MIX 1, VCF, EG, RHYTHM, SEQUENCER
 *   FX again                       MIX 2, then the effects: DELAY (SEL: PING PONG / MONO), CHORUS, REVERB, DRIVE
 *   KNOB 1..4                      the page's four controls; SEL its switch (wave, EG ON/OFF, a rhythm's route)
 *   SELECT                         the step being edited (RHYTHM page: the rhythm whose route SEL changes)
 *   PLAY RUN/STOP   REC ADVANCE    PRESETS the kit 1..64   SAVE the kit
 *   GLO                            MIDI channel, SYNC, tempo, SPEAKER (off: USB audio plays on); REC = tap tempo
 *   keys F3..F4 white              steps: 1..4 sequencer 1, 5..8 sequencer 2 (stopped: plays it too)
 *   keys F#3 G#3 A#3 C#4 D#4       TRIGGER, ADVANCE (both), RESET, random sequencer 1, random sequencer 2
 *   keys F#4..G5                   transpose both VCOs (C5 = none) and trigger; held, they transpose the sequence
 *   MIDI                           notes transpose and trigger around 60; pitch bend; CC 7; a MIDI clock runs it all;
 *                                  a CC for every control (unterwerk_edit.h)
 *   the editor                     web/editor.html, over USB: everything above on one page (unterwerk_edit.h, kit_edit.h)
 *
 * Built on Dinghy (zvenson), Felucca's platform (Leo Kuroshita, Hugelton Instruments) as SLOOP (isod89) carries it,
 * as Pochwerk is. The chip's rules: integers only, no double, no 64-bit division (docs/RULES.md). */
#define APP_NAME "UNTERWERK"
/* the name the computer shows, and a product id of its own (pid.codes' test range, 1209:0001..0010; Pochwerk has 000A):
 * Windows keeps the name it first saw for an id */
#if BOARD_SMK37
#define FELUCCA_USB_NAME u"Unterwerk SMK-37"
#else
#define FELUCCA_USB_NAME u"Unterwerk FM-1"
#endif
#define FELUCCA_USB_PID 0x000B                 /* (000E was "Subharmonicon FM-1", its name until Unterwerk) */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"
#include "unterwerk_tables.h"
#include "unterwerk_font.h"                          /* FONT_M (24 px), FONT_B (32 px), bold */

/* ================================================================ the parameters */
enum {
    P_V1_FREQ, P_S11_DIV, P_S12_DIV, P_SEQ1_AS,         /* page VCO 1 */
    P_V2_FREQ, P_S21_DIV, P_S22_DIV, P_SEQ2_AS,         /* page VCO 2 */
    P_V1_LVL, P_S11_LVL, P_S12_LVL, P_QUANT,            /* page MIX 1 */
    P_V2_LVL, P_S21_LVL, P_S22_LVL, P_OCT,              /* page MIX 2 */
    P_CUTOFF, P_RESO, P_VCF_EG, P_GLIDE,                /* page VCF */
    P_VCF_ATK, P_VCF_DEC, P_VCA_ATK, P_VCA_DEC,         /* page EG */
    P_R1, P_R2, P_R3, P_R4,                             /* page RHYTHM: the divisors */
    P_R1_RT, P_R2_RT, P_R3_RT, P_R4_RT,                 /* where each rhythm goes */
    P_V1_WAVE, P_V2_WAVE, P_EG_ON, P_CLKDIV, P_LOGIC,
    NP
};
enum { K_NUM, K_BIP, K_NOTE, K_TIME, K_SW, K_DIV };
static const char *const L_AS[8] = {"OFF", "OSC", "SUB 1", "OSC+S1", "SUB 2", "OSC+S2", "S1+S2", "ALL"};
static const char *const L_QUANT[5] = {"OFF", "12-ET", "8-ET", "12-JI", "8-JI"};
static const char *const L_OCT[3] = {"+-1", "+-2", "+-5"};
static const char *const L_WAVE[3] = {"SAW", "SQUARE", "SAW+SQR"};
static const char *const L_EG[2] = {"OFF (DRONE)", "ON"};
static const char *const L_RT[4] = {"-", "SEQ 1", "SEQ 2", "SEQ 1+2"};
static const char *const L_DIV[6] = {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4"};
static const char *const L_LOGIC[2] = {"OR", "XOR"};
static const uint8_t DIV_TICKS[6] = {3, 4, 6, 8, 12, 24};   /* MIDI clocks (24 a quarter) a clock pulse */
static const struct { const char *name; uint8_t lo, hi, kind; const char *const *lab; } PM[NP] = {
    {"VCO 1 FREQ", 0, 127, K_NOTE, 0}, {"SUB 1 DIV", 1, 16, K_DIV, 0}, {"SUB 2 DIV", 1, 16, K_DIV, 0},
    {"SEQ 1 ASSIGN", 0, 7, K_SW, L_AS},
    {"VCO 2 FREQ", 0, 127, K_NOTE, 0}, {"SUB 1 DIV", 1, 16, K_DIV, 0}, {"SUB 2 DIV", 1, 16, K_DIV, 0},
    {"SEQ 2 ASSIGN", 0, 7, K_SW, L_AS},
    {"VCO 1 LEVEL", 0, 127, K_NUM, 0}, {"SUB 1 LEVEL", 0, 127, K_NUM, 0}, {"SUB 2 LEVEL", 0, 127, K_NUM, 0},
    {"QUANTIZE", 0, 4, K_SW, L_QUANT},
    {"VCO 2 LEVEL", 0, 127, K_NUM, 0}, {"SUB 1 LEVEL", 0, 127, K_NUM, 0}, {"SUB 2 LEVEL", 0, 127, K_NUM, 0},
    {"SEQ OCT", 0, 2, K_SW, L_OCT},
    {"CUTOFF", 0, 127, K_NUM, 0}, {"RESONANCE", 0, 127, K_NUM, 0}, {"VCF EG AMT", 0, 127, K_BIP, 0},
    {"GLIDE", 0, 127, K_NUM, 0},
    {"VCF ATTACK", 0, 127, K_TIME, 0}, {"VCF DECAY", 0, 127, K_TIME, 0}, {"VCA ATTACK", 0, 127, K_TIME, 0},
    {"VCA DECAY", 0, 127, K_TIME, 0},
    {"RHYTHM 1", 1, 16, K_DIV, 0}, {"RHYTHM 2", 1, 16, K_DIV, 0}, {"RHYTHM 3", 1, 16, K_DIV, 0},
    {"RHYTHM 4", 1, 16, K_DIV, 0},
    {"R1 ROUTE", 0, 3, K_SW, L_RT}, {"R2 ROUTE", 0, 3, K_SW, L_RT}, {"R3 ROUTE", 0, 3, K_SW, L_RT},
    {"R4 ROUTE", 0, 3, K_SW, L_RT},
    {"VCO 1 WAVE", 0, 2, K_SW, L_WAVE}, {"VCO 2 WAVE", 0, 2, K_SW, L_WAVE}, {"EG", 0, 1, K_SW, L_EG},
    {"CLOCK", 0, 5, K_SW, L_DIV}, {"LOGIC", 0, 1, K_SW, L_LOGIC},
};

/* a kit: the sound, the 8 steps (1..4 sequencer 1, 5..8 sequencer 2), -64..63 each */
/* the patchbay: up to 8 cables from an OUT jack to an IN jack through an attenuverter (-64..63); cables to the same
 * IN add up. The jacks are the original's, less the clock, gate and audio-in ones */
enum { S_VCO1, S_V1S1, S_V1S2, S_VCO2, S_V2S1, S_V2S2, S_VCFEG, S_VCAEG, S_SEQ1, S_SEQ2, NSRC };
enum { D_V1, D_V1S1, D_V1S2, D_V2, D_V2S1, D_V2S2, D_CUT, D_VCA, D_R1, D_R2, D_R3, D_R4,
       D_XFB, D_XTONE, D_XDMIX, D_XRATE, D_XDEPTH, D_XCMIX, D_XSIZE, D_XDAMP, D_XRMIX, D_XDRIVE, NDST };   /* D_XFB..: the effects' knobs */
#define D_VOICE ((uint32_t)D_XFB)               /* the IN jacks before it are the voice's */
static const char *const SRC_NAME[NSRC] = {"VCO 1", "1 SUB 1", "1 SUB 2", "VCO 2", "2 SUB 1", "2 SUB 2", "VCF EG",
                                           "VCA EG", "SEQ 1", "SEQ 2"};
static const char *const DST_NAME[NDST] = {"VCO1 PITCH", "1 SUB 1", "1 SUB 2", "VCO2 PITCH", "2 SUB 1", "2 SUB 2",
                                           "CUTOFF", "VCA", "RHYTHM 1", "RHYTHM 2", "RHYTHM 3", "RHYTHM 4",
                                           "DLY FB", "DLY TONE", "DLY MIX", "CHO RATE", "CHO DEPTH", "CHO MIX", "REV SIZE",
                                           "REV DAMP", "REV MIX", "DRIVE"};
#define NCAB 8u
typedef struct { uint8_t src, dst; int8_t amt; uint8_t fx; } cable_t;   /* src, dst: 1 + the jack, 0 = not plugged; fx: below */
#define CAB(a, b, n) {1 + (a), 1 + (b), (n), 0}

/* the effects' 12 settings (kit_fx.h) live in the spare bits of the cables and of the kit's pad (fx_get, fx_put), each XOR its
 * default: every kit saved before 0.5, and every factory kit, has 0 there = no effect, and 0.4 still reads a kit saved now
 * (it plays it dry) */
#define KIT_VER 2u
typedef struct { uint8_t ver, pad; uint8_t p[NP]; int8_t step[8]; cable_t cab[NCAB]; } kit_t;
#define B(x) (64 + (x))
#define ST(s) ((s) >= 12 ? 63 : (s) * 16 / 3)     /* a step of s semitones at SEQ OCT +-1 (5.33 a semitone) */
#define NKIT 64u
static const char *const KIT_NAME[NKIT] = {"UNDERTONES", "POLY 3:4", "SUB BASS", "CATHEDRAL",
                                           "RHYTHMICON", "JUST DRONE", "8-JI ARP", "XOR MACHINE",
                                           "DEEP BASS", "ACID UNDER", "OCTAVER", "DUB ROOT",
                                           "MOTORIK", "RUBBER SUB", "SQUARE WALK", "GROWLER",
                                           "THREE TWO", "FIVE FOUR", "SEVEN EIGHT", "FOUR AGAINST",
                                           "EUCLID", "GAMELAN", "CLOCKWORK", "SHIFTING",
                                           "MINOR STAB", "ORGAN", "BRASS CHOIR", "HOUSE STAB",
                                           "STRING BED", "SWELL", "CHORALE", "DUB CHORD",
                                           "DARK DRONE", "SUB CHOIR", "HARMONIUM", "BREATHING",
                                           "BEATING", "OVERCAST", "SPECTRAL", "ENGINE ROOM",
                                           "HARP", "MUSIC BOX", "PLUCKED", "KOTO",
                                           "GLASS BELL", "LEAD LINE", "FLUTE PIPE", "CANON",
                                           "LOG DRUM", "KICK PULSE", "TIN PERC", "ZAPPER",
                                           "BUBBLES", "RATCHET", "SIREN", "BROKEN RADIO",
                                           "SELF BUILDER", "DIVISOR DANCE", "ENVELOPE STAIRS", "UNDERTONE FM",
                                           "FILTER VOICE", "FEEDBACK LOOP", "SLOW ORBIT", "CHAOS THEORY"};
static const kit_t KIT0[NKIT] = {
    /* VCO1 f s1 s2 as | VCO2 f s1 s2 as | MIX1 l s1 s2 quant | MIX2 l s1 s2 oct | VCF cut res eg glide |
     * EG fa fd aa ad | R1..R4 | routes | wave1 wave2 eg clock logic */
    {KIT_VER, 0, {48, 2, 3, 1,   55, 4, 5, 1,   90, 70, 60, 1,   80, 60, 50, 0,   70, 30, B(30), 0,
                  10, 60, 4, 70,   1, 3, 4, 6,   1, 2, 0, 0,   0, 0, 1, 4, 0},
     {0, ST(3), ST(7), ST(5), 0, ST(-5), ST(2), ST(7)},
     {{0}}},
    {KIT_VER, 0, {45, 2, 4, 1,   52, 3, 6, 1,   100, 50, 50, 2,   90, 60, 40, 0,   62, 50, B(36), 0,
                  0, 46, 0, 50,   3, 4, 2, 5,   1, 2, 3, 0,   1, 0, 1, 2, 0},
     {0, ST(4), ST(7), ST(12), 0, ST(5), ST(9), ST(-3)},
     {CAB(S_VCFEG, D_V2S1, 20)}},
    {KIT_VER, 0, {36, 2, 4, 1,   36, 3, 2, 2,   110, 90, 40, 1,   70, 50, 0, 0,   40, 70, B(28), 20,
                  0, 40, 2, 56,   1, 2, 3, 4,   1, 2, 0, 0,   1, 1, 1, 2, 0},
     {0, 0, ST(-12), ST(3), 4, 6, 2, 3},
     {CAB(S_SEQ2, D_CUT, 24), CAB(S_VCAEG, D_V1, -6)}},
    {KIT_VER, 0, {48, 3, 5, 6,   43, 4, 7, 6,   70, 90, 80, 3,   60, 90, 80, 0,   80, 20, B(10), 40,
                  60, 100, 70, 105,   4, 6, 8, 12,   1, 2, 3, 3,   0, 0, 1, 5, 0},
     {0, 8, -6, 12, 3, -9, 6, 10},
     {CAB(S_V2S2, D_CUT, 14), CAB(S_SEQ1, D_R2, 30)}},
    {KIT_VER, 0, {60, 2, 3, 1,   67, 4, 5, 1,   80, 80, 70, 1,   70, 70, 60, 0,   75, 40, B(30), 0,
                  0, 30, 0, 34,   1, 2, 3, 5,   1, 2, 1, 2,   1, 1, 1, 0, 0},
     {0, ST(7), ST(12), ST(5), 0, ST(3), ST(10), ST(7)},
     {CAB(S_SEQ1, D_R3, 40), CAB(S_SEQ2, D_R4, -40)}},
    {KIT_VER, 0, {40, 2, 3, 6,   47, 3, 5, 6,   34, 40, 40, 3,   30, 36, 36, 0,   55, 60, B(20), 80,
                  90, 110, 90, 120,   8, 12, 6, 16,   1, 2, 0, 0,   0, 0, 0, 4, 0},
     {0, 5, -7, 9, 2, -4, 8, -10},
     {CAB(S_V1S2, D_V2, 3), CAB(S_V2S2, D_CUT, 20)}},
    {KIT_VER, 0, {57, 2, 4, 1,   64, 2, 3, 1,   90, 40, 30, 4,   80, 50, 30, 0,   70, 60, B(26), 10,
                  0, 36, 0, 44,   1, 2, 3, 4,   3, 1, 2, 0,   0, 1, 1, 1, 0},
     {0, ST(2), ST(4), ST(7), ST(9), ST(12), ST(7), ST(4)},
     {CAB(S_SEQ2, D_V1S2, 24)}},
    {KIT_VER, 0, {50, 3, 4, 3,   57, 2, 5, 5,   110, 80, 70, 1,   100, 70, 60, 1,   80, 64, B(32), 0,
                  0, 40, 0, 56,   2, 3, 5, 7,   3, 3, 3, 3,   1, 0, 1, 2, 1},
     {0, ST(3), ST(-2), ST(5), 0, ST(7), ST(-5), ST(10)},
     {CAB(S_VCAEG, D_CUT, 24), CAB(S_SEQ1, D_R1, 24)}},
    /* 9 DEEP BASS */
    {KIT_VER, 0, {48, 2, 4, 1,   48, 4, 2, 1,   60, 110, 60, 1,   0, 50, 40, 0,   44, 24, B(22), 0,
                  0, 60, 0, 72,   2, 3, 8, 16,   1, 1, 2, 0,   0, 1, 1, 2, 0},
     {0, 0, 16, -11, 0, -27, 0, 37}, {{0}}},
    /* 10 ACID UNDER */
    {KIT_VER, 0, {48, 2, 4, 1,   60, 2, 4, 1,   120, 70, 20, 1,   0, 40, 0, 0,   34, 96, B(40), 12,
                  0, 64, 0, 74,   1, 5, 3, 7,   1, 2, 2, 0,   0, 1, 1, 2, 0},
     {0, 63, 16, 0, 0, 37, 53, -11}, {CAB(S_SEQ2, D_CUT, 30)}},
    /* 11 OCTAVER */
    {KIT_VER, 0, {48, 2, 4, 3,   48, 2, 4, 0,   90, 90, 30, 1,   0, 40, 0, 0,   42, 40, B(30), 0,
                  0, 54, 0, 58,   1, 3, 4, 8,   1, 1, 2, 0,   1, 0, 1, 2, 0},
     {0, 0, 27, 16, 0, 0, 0, 0}, {CAB(S_SEQ1, D_CUT, 16)}},
    /* 12 DUB ROOT */
    {KIT_VER, 0, {43, 2, 1, 1,   55, 2, 5, 1,   70, 120, 0, 1,   24, 0, 40, 0,   36, 12, B(14), 30,
                  0, 70, 4, 88,   4, 3, 6, 16,   1, 1, 2, 0,   0, 0, 1, 2, 0},
     {0, 16, -11, 0, 0, 27, 16, 0}, {{0}}},
    /* 13 MOTORIK */
    {KIT_VER, 0, {45, 1, 2, 1,   45, 2, 3, 2,   90, 0, 90, 1,   0, 70, 0, 0,   46, 36, B(24), 0,
                  0, 48, 0, 54,   1, 4, 8, 3,   1, 1, 2, 2,   0, 1, 1, 2, 0},
     {0, 0, 0, 16, 0, 0, 0, 0}, {CAB(S_VCAEG, D_CUT, 12)}},
    /* 14 RUBBER SUB */
    {KIT_VER, 0, {50, 2, 4, 1,   50, 3, 6, 4,   80, 80, 40, 1,   0, 30, 40, 0,   30, 84, B(44), 40,
                  10, 58, 0, 66,   3, 2, 5, 16,   1, 1, 2, 0,   1, 1, 1, 2, 1},
     {0, -11, 16, 27, 11, 21, 0, 32}, {CAB(S_VCFEG, D_V1, 3)}},
    /* 15 SQUARE WALK */
    {KIT_VER, 0, {48, 2, 3, 1,   55, 4, 2, 1,   70, 100, 0, 1,   0, 60, 30, 0,   50, 20, B(20), 0,
                  0, 50, 0, 62,   2, 4, 7, 16,   1, 2, 2, 0,   1, 1, 1, 2, 0},
     {0, 11, 16, 37, 0, 16, -11, -21}, {{0}}},
    /* 16 GROWLER */
    {KIT_VER, 0, {43, 2, 3, 1,   43, 1, 2, 0,   127, 127, 40, 1,   60, 60, 0, 0,   46, 50, B(30), 20,
                  0, 66, 0, 80,   3, 4, 8, 16,   1, 1, 2, 0,   0, 2, 1, 2, 0},
     {0, 16, 0, -11, 0, 63, -64, 63}, {CAB(S_V1S2, D_CUT, 26), CAB(S_SEQ2, D_CUT, 20)}},
    /* 17 THREE TWO */
    {KIT_VER, 0, {60, 2, 4, 1,   55, 2, 3, 1,   80, 50, 40, 2,   70, 50, 0, 0,   66, 30, B(26), 0,
                  0, 54, 0, 70,   3, 2, 16, 16,   1, 2, 0, 0,   0, 1, 1, 2, 0},
     {0, 21, 37, 63, 0, 27, 11, 37}, {{0}}},
    /* 18 FIVE FOUR */
    {KIT_VER, 0, {57, 2, 3, 1,   64, 2, 4, 1,   80, 50, 40, 1,   60, 40, 40, 0,   60, 44, B(30), 0,
                  0, 56, 0, 74,   5, 4, 16, 16,   1, 2, 0, 0,   1, 0, 1, 2, 0},
     {0, 16, 37, 53, 0, -21, 16, -11}, {{0}}},
    /* 19 SEVEN EIGHT */
    {KIT_VER, 0, {52, 2, 4, 1,   59, 2, 4, 1,   90, 50, 40, 1,   60, 50, 30, 0,   58, 50, B(28), 0,
                  0, 54, 0, 66,   7, 8, 2, 16,   1, 1, 2, 0,   0, 0, 1, 1, 0},
     {0, 37, 16, 27, 0, -11, 27, -21}, {{0}}},
    /* 20 FOUR AGAINST */
    {KIT_VER, 0, {60, 3, 4, 1,   60, 5, 6, 2,   70, 60, 50, 1,   20, 70, 60, 0,   64, 34, B(24), 0,
                  0, 44, 0, 54,   3, 4, 5, 7,   1, 2, 1, 2,   1, 1, 1, 1, 0},
     {0, 27, 37, 63, 0, 5, -5, 11}, {{0}}},
    /* 21 EUCLID */
    {KIT_VER, 0, {57, 2, 3, 3,   45, 1, 2, 1,   80, 60, 0, 1,   80, 0, 60, 0,   54, 56, B(30), 0,
                  0, 50, 0, 64,   3, 8, 2, 5,   1, 1, 2, 2,   0, 1, 1, 2, 1},
     {0, 16, 53, 37, 0, 0, 16, -11}, {CAB(S_SEQ2, D_R1, 24)}},
    /* 22 GAMELAN */
    {KIT_VER, 0, {72, 3, 5, 1,   67, 4, 7, 1,   60, 80, 60, 4,   50, 80, 60, 0,   76, 40, B(20), 0,
                  0, 60, 0, 78,   3, 5, 4, 7,   1, 1, 2, 2,   1, 1, 1, 2, 0},
     {0, 11, 37, 48, 0, 21, 37, -16}, {{0}}},
    /* 23 CLOCKWORK */
    {KIT_VER, 0, {67, 2, 4, 1,   55, 2, 3, 2,   90, 40, 0, 1,   0, 70, 60, 1,   70, 36, B(18), 0,
                  0, 36, 0, 48,   1, 3, 4, 6,   1, 2, 2, 1,   1, 1, 1, 1, 1},
     {0, 19, 8, 32, 0, 5, 8, 3}, {{0}}},
    /* 24 SHIFTING */
    {KIT_VER, 0, {55, 2, 3, 1,   62, 2, 5, 1,   80, 50, 40, 1,   70, 40, 50, 0,   60, 40, B(28), 0,
                  0, 54, 0, 70,   2, 3, 4, 5,   1, 2, 2, 1,   0, 0, 1, 2, 0},
     {0, 27, -11, 16, 0, -11, 16, 27}, {CAB(S_SEQ1, D_R3, 40), CAB(S_SEQ2, D_R1, 24)}},
    /* 25 MINOR STAB */
    {KIT_VER, 0, {79, 4, 5, 0,   72, 4, 2, 0,   0, 90, 90, 1,   0, 90, 60, 0,   52, 40, B(34), 0,
                  0, 64, 0, 78,   3, 8, 16, 16,   1, 1, 0, 0,   0, 0, 1, 2, 0},
     {0, 0, 0, 0, 0, 0, 0, 0}, {{0}}},
    /* 26 ORGAN */
    {KIT_VER, 0, {72, 2, 3, 1,   72, 4, 6, 1,   60, 70, 60, 1,   0, 70, 50, 0,   74, 6, B(0), 0,
                  0, 60, 20, 100,   8, 8, 16, 16,   3, 0, 0, 0,   1, 1, 1, 2, 0},
     {0, -11, 16, 27, 0, -11, 16, 27}, {{0}}},
    /* 27 BRASS CHOIR */
    {KIT_VER, 0, {67, 2, 3, 1,   67, 4, 5, 1,   50, 70, 70, 1,   0, 70, 60, 0,   40, 16, B(38), 10,
                  56, 90, 50, 96,   8, 8, 16, 16,   3, 0, 0, 0,   0, 0, 1, 2, 0},
     {0, 16, -11, 27, 0, 16, -11, 27}, {{0}}},
    /* 28 HOUSE STAB */
    {KIT_VER, 0, {69, 3, 4, 1,   76, 4, 2, 1,   70, 95, 75, 1,   40, 70, 0, 0,   48, 46, B(40), 0,
                  0, 60, 0, 76,   3, 16, 4, 16,   3, 0, 0, 0,   0, 0, 1, 2, 0},
     {0, 0, 16, -11, 0, 0, 16, -11}, {{0}}},
    /* 29 STRING BED */
    {KIT_VER, 0, {60, 2, 3, 1,   67, 3, 4, 1,   60, 60, 50, 1,   60, 50, 50, 0,   56, 10, B(10), 60,
                  80, 116, 90, 123,   6, 16, 16, 16,   3, 0, 0, 0,   0, 0, 1, 4, 0},
     {0, 16, -21, -11, 0, 16, -21, -11}, {{0}}},
    /* 30 SWELL */
    {KIT_VER, 0, {64, 2, 3, 1,   71, 3, 5, 1,   60, 60, 50, 3,   50, 50, 40, 0,   34, 40, B(46), 70,
                  92, 104, 80, 108,   8, 12, 16, 16,   1, 2, 0, 0,   0, 0, 1, 4, 0},
     {0, 27, 37, -11, 0, -27, 16, 11}, {{0}}},
    /* 31 CHORALE */
    {KIT_VER, 0, {72, 3, 4, 1,   72, 5, 6, 1,   40, 70, 70, 3,   0, 60, 60, 0,   62, 14, B(14), 30,
                  40, 96, 40, 102,   8, 6, 16, 16,   1, 2, 0, 0,   1, 1, 1, 2, 0},
     {0, 11, -16, 27, 0, -16, 11, 27}, {{0}}},
    /* 32 DUB CHORD */
    {KIT_VER, 0, {74, 4, 5, 0,   67, 3, 4, 0,   0, 80, 80, 1,   0, 60, 80, 0,   44, 56, B(30), 0,
                  0, 74, 0, 92,   6, 16, 4, 16,   1, 0, 2, 0,   0, 0, 1, 2, 0},
     {0, 0, 0, 0, -20, 0, 30, 10}, {CAB(S_SEQ2, D_CUT, 50)}},
    /* 33 DARK DRONE */
    {KIT_VER, 0, {60, 3, 4, 0,   60, 5, 2, 0,   50, 60, 50, 0,   40, 40, 50, 0,   46, 40, B(0), 0,
                  0, 60, 0, 60,   8, 12, 6, 16,   1, 2, 0, 0,   0, 0, 0, 4, 0},
     {0, 20, -16, 30, 10, -20, 30, -10}, {CAB(S_SEQ1, D_CUT, 20), CAB(S_V2S1, D_CUT, 8)}},
    /* 34 SUB CHOIR */
    {KIT_VER, 0, {60, 2, 3, 6,   67, 3, 5, 6,   30, 46, 46, 3,   26, 46, 46, 0,   64, 24, B(0), 60,
                  0, 60, 0, 60,   6, 8, 16, 16,   1, 2, 0, 0,   0, 0, 0, 4, 0},
     {0, 16, 32, -16, 0, 16, -16, 32}, {{0}}},
    /* 35 HARMONIUM */
    {KIT_VER, 0, {67, 2, 3, 1,   60, 2, 4, 0,   20, 26, 24, 3,   12, 26, 20, 0,   66, 10, B(0), 70,
                  0, 60, 0, 60,   8, 16, 16, 16,   1, 0, 0, 0,   1, 1, 0, 4, 0},
     {0, -11, 16, 27, 0, 0, 0, 0}, {{0}}},
    /* 36 BREATHING */
    {KIT_VER, 0, {55, 2, 3, 0,   62, 3, 4, 0,   50, 56, 50, 0,   40, 46, 40, 0,   42, 46, B(0), 0,
                  0, 60, 0, 60,   4, 6, 16, 16,   1, 2, 0, 0,   0, 0, 0, 5, 0},
     {-30, 10, 30, 0, 0, 20, -20, 40}, {CAB(S_SEQ1, D_CUT, 30), CAB(S_SEQ2, D_CUT, 20)}},
    /* 37 BEATING */
    {KIT_VER, 0, {55, 2, 3, 1,   55, 2, 3, 1,   40, 44, 34, 0,   40, 44, 34, 0,   58, 30, B(0), 60,
                  0, 60, 0, 60,   8, 12, 16, 16,   1, 2, 0, 0,   0, 0, 0, 4, 0},
     {0, 1, 0, -1, 1, 2, -1, 3}, {{0}}},
    /* 38 OVERCAST */
    {KIT_VER, 0, {64, 3, 5, 4,   71, 4, 7, 2,   40, 50, 50, 3,   36, 50, 50, 0,   56, 34, B(0), 90,
                  0, 60, 0, 60,   10, 14, 16, 16,   1, 2, 0, 0,   2, 0, 0, 4, 0},
     {0, 16, -16, 32, 0, -16, 16, 32}, {{0}}},
    /* 39 SPECTRAL */
    {KIT_VER, 0, {72, 7, 8, 6,   72, 9, 10, 6,   20, 46, 46, 0,   0, 46, 46, 1,   74, 50, B(0), 40,
                  0, 60, 0, 60,   3, 4, 16, 16,   1, 2, 0, 0,   0, 0, 0, 4, 0},
     {0, 8, -8, 16, 0, -8, 8, 24}, {{0}}},
    /* 40 ENGINE ROOM */
    {KIT_VER, 0, {52, 2, 3, 0,   45, 2, 1, 0,   44, 44, 34, 0,   44, 30, 0, 0,   44, 60, B(0), 0,
                  0, 60, 0, 60,   3, 4, 16, 16,   1, 2, 0, 0,   0, 1, 0, 2, 0},
     {0, 30, -10, 20, 0, 30, -20, 10}, {CAB(S_V2S1, D_CUT, 30), CAB(S_SEQ1, D_CUT, 16)}},
    /* 41 HARP */
    {KIT_VER, 0, {67, 2, 3, 1,   74, 2, 4, 1,   90, 40, 0, 2,   60, 40, 0, 0,   56, 30, B(40), 0,
                  0, 58, 0, 84,   1, 3, 8, 16,   1, 2, 2, 0,   1, 0, 1, 2, 0},
     {0, 21, 37, 59, 0, 11, -16, 27}, {{0}}},
    /* 42 MUSIC BOX */
    {KIT_VER, 0, {84, 2, 3, 1,   79, 2, 4, 1,   100, 20, 0, 2,   70, 20, 0, 0,   84, 20, B(10), 0,
                  0, 54, 0, 84,   2, 3, 8, 16,   1, 2, 1, 0,   1, 1, 1, 2, 0},
     {0, 21, 37, 63, 0, -16, 21, 11}, {{0}}},
    /* 43 PLUCKED */
    {KIT_VER, 0, {60, 2, 4, 1,   72, 3, 4, 1,   90, 50, 0, 1,   50, 0, 0, 0,   40, 50, B(56), 0,
                  0, 48, 0, 76,   1, 3, 5, 16,   1, 2, 1, 0,   0, 0, 1, 2, 0},
     {0, 37, 53, 63, 0, 16, -11, 37}, {{0}}},
    /* 44 KOTO */
    {KIT_VER, 0, {69, 2, 3, 1,   69, 4, 3, 1,   110, 50, 0, 1,   0, 50, 30, 0,   62, 46, B(36), 0,
                  0, 46, 0, 80,   2, 3, 7, 16,   1, 1, 2, 0,   0, 0, 1, 2, 0},
     {0, 5, 27, 37, 0, -21, 5, -37}, {CAB(S_VCFEG, D_V1, 2)}},
    /* 45 GLASS BELL */
    {KIT_VER, 0, {84, 3, 5, 0,   91, 2, 3, 0,   60, 20, 20, 0,   60, 20, 0, 0,   98, 10, B(0), 0,
                  0, 70, 0, 86,   4, 6, 16, 16,   1, 2, 0, 0,   1, 1, 1, 2, 0},
     {0, 0, 0, 0, 0, 0, 0, 0}, {CAB(S_VCO2, D_V1, 6)}},
    /* 46 LEAD LINE */
    {KIT_VER, 0, {72, 1, 2, 1,   72, 2, 1, 1,   120, 0, 90, 2,   80, 0, 0, 0,   66, 40, B(28), 40,
                  0, 80, 6, 104,   2, 3, 16, 16,   1, 1, 0, 0,   0, 1, 1, 2, 0},
     {0, 37, 21, 48, 0, 21, -16, 11}, {{0}}},
    /* 47 FLUTE PIPE */
    {KIT_VER, 0, {72, 1, 2, 1,   72, 2, 3, 0,   127, 20, 24, 2,   70, 0, 0, 0,   72, 10, B(12), 24,
                  40, 84, 36, 102,   3, 4, 16, 16,   1, 1, 0, 0,   1, 1, 1, 2, 0},
     {0, 11, 37, 21, 0, 0, 0, 0}, {{0}}},
    /* 48 CANON */
    {KIT_VER, 0, {67, 2, 4, 1,   67, 2, 4, 1,   80, 40, 0, 2,   70, 0, 50, 0,   60, 30, B(26), 0,
                  0, 56, 0, 80,   2, 3, 16, 16,   1, 2, 0, 0,   1, 0, 1, 2, 0},
     {0, 21, 37, 11, 0, 21, 37, 11}, {{0}}},
    /* 49 LOG DRUM */
    {KIT_VER, 0, {55, 2, 3, 1,   43, 2, 1, 1,   60, 90, 0, 1,   60, 50, 0, 0,   48, 60, B(30), 0,
                  0, 36, 0, 46,   2, 3, 5, 16,   1, 2, 1, 0,   1, 1, 1, 2, 0},
     {0, 27, 0, -27, 0, 37, 16, 0}, {CAB(S_VCAEG, D_V1, 12)}},
    /* 50 KICK PULSE */
    {KIT_VER, 0, {26, 1, 2, 0,   26, 1, 2, 0,   127, 60, 0, 0,   127, 0, 0, 0,   64, 10, B(30), 0,
                  0, 50, 0, 68,   4, 16, 16, 16,   1, 0, 0, 0,   1, 1, 1, 2, 0},
     {0, 0, 0, 0, 0, 0, 0, 0}, {CAB(S_VCAEG, D_V1, 48)}},
    /* 51 TIN PERC */
    {KIT_VER, 0, {89, 7, 9, 6,   94, 5, 11, 6,   40, 70, 60, 0,   40, 70, 50, 1,   90, 30, B(10), 0,
                  0, 30, 0, 40,   1, 3, 4, 5,   1, 2, 2, 1,   1, 1, 1, 2, 1},
     {0, 20, -20, 40, 10, -30, 30, 0}, {CAB(S_VCO2, D_V1, 40)}},
    /* 52 ZAPPER */
    {KIT_VER, 0, {48, 2, 3, 0,   60, 2, 3, 0,   80, 60, 0, 0,   40, 40, 0, 0,   80, 40, B(20), 0,
                  0, 40, 0, 50,   3, 4, 6, 16,   1, 2, 1, 0,   1, 0, 1, 2, 0},
     {0, 0, 0, 0, 0, 0, 0, 0}, {CAB(S_VCFEG, D_V1, 63), CAB(S_VCFEG, D_V2, 50)}},
    /* 53 BUBBLES */
    {KIT_VER, 0, {76, 3, 5, 7,   71, 2, 7, 7,   60, 50, 40, 0,   50, 50, 30, 1,   60, 80, B(24), 0,
                  0, 30, 0, 38,   1, 2, 3, 5,   1, 2, 2, 1,   1, 1, 1, 1, 1},
     {0, 30, -20, 44, 10, -34, 24, -8}, {CAB(S_VCFEG, D_V1, -16)}},
    /* 54 RATCHET */
    {KIT_VER, 0, {74, 4, 8, 6,   81, 5, 7, 6,   50, 80, 60, 0,   40, 80, 60, 2,   70, 50, B(16), 0,
                  0, 26, 0, 34,   1, 2, 3, 4,   1, 2, 1, 2,   1, 1, 1, 0, 1},
     {0, 20, -6, 34, 8, -8, 30, 16}, {{0}}},
    /* 55 SIREN */
    {KIT_VER, 0, {72, 1, 2, 1,   60, 8, 16, 0,   120, 0, 60, 0,   0, 0, 0, 0,   70, 30, B(0), 110,
                  0, 60, 20, 110,   8, 16, 16, 16,   1, 0, 0, 0,   1, 0, 1, 2, 0},
     {0, 37, 0, -37, 0, 0, 0, 0}, {CAB(S_V2S2, D_V1, 3)}},
    /* 56 BROKEN RADIO */
    {KIT_VER, 0, {65, 3, 7, 7,   70, 5, 11, 7,   50, 50, 50, 0,   50, 50, 50, 2,   76, 64, B(0), 0,
                  0, 46, 0, 62,   3, 5, 7, 11,   3, 1, 2, 3,   1, 1, 1, 0, 1},
     {0, 40, -30, 20, -40, 10, 50, -10}, {CAB(S_V2S1, D_V1, 20), CAB(S_V1S1, D_V2, -20), CAB(S_SEQ1, D_CUT, 30)}},
    /* 57 SELF BUILDER */
    {KIT_VER, 0, {57, 2, 3, 1,   52, 2, 4, 1,   80, 50, 40, 1,   70, 50, 30, 0,   58, 46, B(30), 0,
                  0, 54, 0, 72,   2, 3, 5, 4,   1, 2, 1, 2,   0, 1, 1, 2, 0},
     {0, 16, 37, -11, 0, 37, 16, 53}, {CAB(S_SEQ1, D_R2, 40), CAB(S_SEQ2, D_R1, 36), CAB(S_SEQ1, D_R4, -30)}},
    /* 58 DIVISOR DANCE */
    {KIT_VER, 0, {72, 4, 6, 0,   72, 5, 3, 0,   20, 80, 70, 0,   0, 80, 60, 0,   62, 40, B(24), 0,
                  0, 50, 0, 62,   2, 3, 16, 16,   1, 2, 0, 0,   1, 0, 1, 2, 0},
     {0, 16, 32, -16, 0, -16, 16, 40}, {CAB(S_SEQ1, D_V1S1, 18), CAB(S_SEQ2, D_V1S2, 18), CAB(S_SEQ1, D_V2S1, -18), CAB(S_SEQ2, D_V2S2, 16)}},
    /* 59 ENVELOPE STAIRS */
    {KIT_VER, 0, {72, 2, 3, 0,   67, 2, 4, 1,   30, 90, 60, 0,   0, 50, 40, 0,   66, 36, B(20), 0,
                  0, 80, 0, 88,   4, 6, 16, 16,   1, 2, 0, 0,   1, 0, 1, 2, 0},
     {0, 0, 0, 0, 0, 16, -11, 27}, {CAB(S_VCFEG, D_V1S1, 34), CAB(S_VCFEG, D_V1S2, 22)}},
    /* 60 UNDERTONE FM */
    {KIT_VER, 0, {60, 2, 3, 1,   48, 2, 4, 0,   90, 30, 0, 1,   0, 0, 0, 0,   74, 20, B(20), 0,
                  0, 60, 0, 72,   2, 3, 8, 16,   1, 1, 2, 0,   1, 1, 1, 2, 0},
     {0, 16, 37, 53, 63, -64, 63, 0}, {CAB(S_V2S1, D_V1, 14), CAB(S_SEQ2, D_V2S1, 12)}},
    /* 61 FILTER VOICE */
    {KIT_VER, 0, {48, 2, 3, 1,   55, 3, 4, 0,   80, 60, 40, 1,   0, 40, 40, 0,   48, 100, B(20), 10,
                  0, 64, 0, 84,   2, 3, 5, 16,   1, 2, 2, 0,   0, 0, 1, 2, 0},
     {0, 16, -11, 27, -43, 11, 37, -27}, {CAB(S_SEQ2, D_CUT, 44), CAB(S_V1S2, D_CUT, 10)}},
    /* 62 FEEDBACK LOOP */
    {KIT_VER, 0, {55, 2, 3, 1,   50, 3, 5, 1,   80, 40, 40, 1,   50, 50, 40, 0,   60, 50, B(20), 0,
                  0, 54, 0, 68,   3, 4, 7, 16,   1, 2, 2, 0,   0, 1, 1, 2, 0},
     {0, 27, 16, -11, 0, -27, 11, 37}, {CAB(S_V2S2, D_V1, 6), CAB(S_V1S2, D_V2, -6), CAB(S_VCAEG, D_R1, -8)}},
    /* 63 SLOW ORBIT */
    {KIT_VER, 0, {60, 3, 4, 1,   67, 4, 5, 1,   50, 60, 50, 3,   40, 50, 50, 0,   44, 40, B(34), 80,
                  70, 106, 60, 112,   3, 5, 7, 4,   1, 2, 3, 0,   0, 0, 1, 5, 0},
     {0, 37, 16, -11, 0, -21, 16, -37}, {CAB(S_SEQ1, D_V2S1, 14), CAB(S_SEQ2, D_V1S1, -14)}},
    /* 64 CHAOS THEORY */
    {KIT_VER, 0, {62, 3, 7, 7,   57, 5, 2, 7,   70, 60, 50, 1,   60, 60, 50, 1,   56, 70, B(30), 16,
                  0, 46, 0, 56,   2, 3, 5, 7,   3, 1, 2, 3,   2, 1, 1, 1, 1},
     {0, 22, -30, 44, 12, -40, 30, -14}, {CAB(S_SEQ1, D_R3, 50), CAB(S_SEQ2, D_R1, -40), CAB(S_V2S1, D_CUT, 24), CAB(S_VCFEG, D_V2, -10), CAB(S_SEQ2, D_V1S1, 30)}},
};

#define SET_VER 2u
#define F_SPK_OFF 2u                            /* set.flags: the speaker and the phones silent (0 in 0.2, which had no flags) */
static struct { uint8_t ver, oct, ch, sync_int, tempo, slot, edited, flags; kit_t kit; } set;

/* ================================================================ the voice (the audio ISR) */
#define ONE (1 << 30)
static volatile uint8_t vp[NP];
static volatile int8_t vstep[8];
static volatile int32_t kbd_tr;
static volatile uint32_t pulse_n, seq_pos[2], snd_on, eg_hits;   /* ISR writes: clock pulses, the steps, ... */
enum { T_STEP, T_TRIG, T_ADV, T_RESET, T_NOTE };
static volatile uint8_t rq_kind[8], rq_a[8], rq_v[8];
static volatile int8_t rq_t[8];
static volatile uint32_t rq_w;
static uint32_t rq_r;
static uint32_t ph[6], first = 1, vca_stage = 2, vcf_stage = 2;   /* stage 0 attack 1 decay 2 off */
static int32_t ly1, ly2, ly3, ly4, env_vcf, env_vca, hit_tr, glide_p[2];
static uint32_t ev_ofs[4], ev_n;
static volatile uint8_t vcab_s[NCAB], vcab_d[NCAB];   /* the cables as the ISR reads them */
static volatile int8_t vcab_a[NCAB];
static int32_t fx_vcf;                          /* the VCF envelope as the effects' cables see it: it falls on in silence */
static int32_t last_o[6], rhy_mod[4];           /* the oscillators' last samples; the RHYTHM jacks (divisor steps) */
static uint8_t ev_top[4];

static void push(uint32_t kind, uint32_t a, uint32_t v, int32_t t)
{
    uint32_t i = rq_w % 8u;
    if (rq_w - rq_r >= 8u) return;
    rq_kind[i] = (uint8_t)kind; rq_a[i] = (uint8_t)a; rq_v[i] = (uint8_t)v; rq_t[i] = (int8_t)t;
    rq_w = rq_w + 1u;
}

static void eg_trigger(int32_t tr)              /* both envelopes from where they are */
{
    hit_tr = tr;
    vca_stage = 0;
    vcf_stage = 0;
    eg_hits++;
}

static void seq_step(uint32_t s, uint32_t top)   /* sequencer s one step on */
{
    seq_pos[s] = (top || first) ? 0u : (seq_pos[s] + 1u) & 3u;
}

static int32_t clampi(int32_t v, int32_t lo, int32_t hi);
static void pulse(uint32_t top)                 /* a clock pulse: the rhythms fire, the sequencers step */
{
    uint32_t m, r, s, fired[2] = {0, 0}, moved = 0;
    if (top || first) pulse_n = 0;
    m = pulse_n;
    for (r = 0; r < 4u; r++) {
        uint32_t d = (uint32_t)clampi((int32_t)vp[P_R1 + r] + rhy_mod[r], 1, 16), rt = vp[P_R1_RT + r];
        if (m % d) continue;
        if (rt & 1u) fired[0]++;
        if (rt & 2u) fired[1]++;
    }
    for (s = 0; s < 2u; s++)
        if (vp[P_LOGIC] ? (fired[s] & 1u) : fired[s] != 0u) { seq_step(s, top); moved = 1; }
    if (top || first) seq_pos[0] = seq_pos[1] = 0;
    first = 0;
    if (moved) eg_trigger(kbd_tr);
    pulse_n = m + 1u;
}

static void app_tick(uint32_t tick, uint32_t ofs)
{
    uint32_t d = DIV_TICKS[vp[P_CLKDIV] % 6u];
    if (tick % d || ev_n >= 4u) return;
    ev_ofs[ev_n] = ofs;
    ev_top[ev_n] = tick == 0u;
    ev_n++;
}
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"
#include "kit_fx.h"
/* where: cable i's spare byte has setting i (0..7). TIME needs 3 bits of its byte and PING 1: DAMPING is above PING, SIZE's
 * bits 0..4 above TIME, its 5 and 6 on top of FEEDBACK and TONE; the reverb's MIX is in the kit's pad byte; DRIVE's 5 bits on top of DMIX, RATE, DEPTH, CMIX and of the pad */
static uint32_t fx_get(const kit_t *k, uint32_t i)
{
    uint32_t v;
    if (i == X_RMIX) v = k->pad;
    else if (i == X_DRIVE) return (uint32_t)(k->cab[X_DMIX].fx >> 7) | (uint32_t)(k->cab[X_RATE].fx >> 7) << 1 | (uint32_t)(k->cab[X_DEPTH].fx >> 7) << 2 |
                                  (uint32_t)(k->cab[X_CMIX].fx >> 7) << 3 | (uint32_t)(k->pad >> 7) << 4;
    else if (i == X_DAMP) v = k->cab[X_PING].fx >> 1;
    else if (i == X_SIZE) v = (uint32_t)k->cab[X_TIME].fx >> 3 | (uint32_t)(k->cab[X_FB].fx >> 7) << 5 | (uint32_t)(k->cab[X_TONE].fx >> 7) << 6;
    else v = k->cab[i].fx;
    v = (v & FX_HI[i]) ^ FX_DEF[i];             /* (FX_HI: all ones) */
    return v;
}
static void fx_put(kit_t *k, uint32_t i, int32_t v)
{
    uint32_t x = (uint32_t)(v < 0 ? 0 : v > FX_HI[i] ? FX_HI[i] : v) ^ FX_DEF[i];
    if (i == X_RMIX) k->pad = (uint8_t)((k->pad & 128u) | x);
    else if (i == X_DRIVE) {
        k->pad = (uint8_t)((k->pad & 127u) | (x >> 4 & 1u) << 7);
        for (i = 0; i < 4u; i++) k->cab[X_DMIX + i].fx = (uint8_t)((k->cab[X_DMIX + i].fx & 127u) | (x >> i & 1u) << 7);
    }
    else if (i == X_DAMP) k->cab[X_PING].fx = (uint8_t)((k->cab[X_PING].fx & 1u) | x << 1);
    else if (i == X_SIZE) {
        k->cab[X_TIME].fx = (uint8_t)((k->cab[X_TIME].fx & 7u) | x << 3);
        k->cab[X_FB].fx = (uint8_t)((k->cab[X_FB].fx & 127u) | (x >> 5 & 1u) << 7);
        k->cab[X_TONE].fx = (uint8_t)((k->cab[X_TONE].fx & 127u) | (x >> 6 & 1u) << 7);
    } else k->cab[i].fx = (uint8_t)((k->cab[i].fx & ~(uint32_t)FX_HI[i]) | x);
}

static void note_in(uint32_t on, uint32_t note, uint32_t vel);
static void all_off(void) { kbd_tr = 0; }
#define MIDI_NOTE(on, note, vel) note_in(on, note, vel)
#define MIDI_PANIC() all_off()
static void cc_in(uint32_t n, uint32_t v);
#define MIDI_CC(n, v) cc_in(n, v)
#include "kit_midi.h"

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint32_t note_inc(int32_t p)
{
    uint32_t n, f, a, b;
    if (p < 0) p = 0;
    if (p > 135 * 256) p = 135 * 256;
    n = (uint32_t)p >> 8; f = (uint32_t)p & 255u;
    a = NOTE_INC[n]; b = NOTE_INC[n + 1u];
    return a + ((b - a) >> 8) * f;
}
static int32_t cut_g(int32_t p)
{
    uint32_t n, f;
    int32_t a, b;
    if (p < 0) p = 0;
    if (p > 142 * 256) p = 142 * 256;
    n = (uint32_t)p >> 8; f = (uint32_t)p & 255u;
    a = CUT_G[n]; b = CUT_G[n + 1u];
    a += ((b - a) * (int32_t)f) >> 8;
    return a > 51000 ? 51000 : a;               /* (the ladder's unit delay: keep it from singing at fs/2) */
}
static int32_t sat(int32_t x)
{
    int32_t x2, x3;
    if (x > 49152) x = 49152;
    else if (x < -49152) x = -49152;
    x2 = ((x >> 1) * (x >> 1)) >> 13;
    x3 = (x2 * (x >> 1)) >> 14;
    return x - ((x3 * 4855) >> 15);
}
static int32_t blep(uint32_t t, uint32_t dt)
{
    int32_t x;
    if (t < dt) { x = (int32_t)((t << 15) / dt); return 2 * x - ((x * x) >> 15) - 32768; }
    if (t > 65536u - dt) { x = -(int32_t)(((65536u - t) << 15) / dt); return ((x * x) >> 15) + 2 * x + 32768; }
    return 0;
}
static int32_t osc(uint32_t p, uint32_t inc, uint32_t wave)   /* 0 saw, 1 square, 2 both; band limited (PolyBLEP) */
{
    uint32_t u = p >> 16, dt = inc >> 16;
    int32_t saw = (int32_t)u - 32768, sq = u < 32768u ? 32767 : -32767;
    if (dt) {
        saw -= blep(u, dt);                     /* (the saw falls by 2 at the wrap, as the square rises) */
        sq += blep(u, dt) - blep((u + 32768u) & 65535u, dt);
    }
    return wave == 0u ? saw : wave == 1u ? sq : (saw + sq) >> 1;
}
/* m <= 8 frames of it, times lv, onto x; -> the last sample. A stretch without an edge (most of them, at a sub's pitch) needs
 * none of osc()'s tests: the same samples at a fraction of the time */
static int32_t osc_add(int32_t *x, uint32_t m, uint32_t *phase, uint32_t inc, uint32_t wave, int32_t lv)
{
    uint32_t p = *phase, a = p + inc, z = p + m * inc, dt = inc >> 16, j;
    int32_t o = 0;
    *phase = z;
    if (inc < 1u << 28 && a <= z && a >> 16 >= dt && z >> 16 <= 65536u - dt &&
        (wave == 0u || ((a ^ z) >> 31 == 0u && (a << 1 >> 1) >> 16 >= dt && (z << 1 >> 1) >> 16 <= 32768u - dt))) {
        int32_t sq = a >> 31 ? -32767 : 32767;
        if (wave == 1u) {
            for (j = 0; j < m; j++) x[j] += sq * lv;
            return sq;
        }
        for (j = 0; j < m; j++) {
            p += inc;
            o = (int32_t)(p >> 16) - 32768;
            if (wave) o = (o + sq) >> 1;
            x[j] += o * lv;
        }
        return o;
    }
    for (j = 0; j < m; j++) { p += inc; o = osc(p, inc, wave); x[j] += o * lv; }
    return o;
}

/* a step's value -> 1/256 semitone, through SEQ OCT and QUANTIZE (also for the screen) */
static int32_t step_q8(int32_t v)
{
    static const uint8_t OCT_SEMI[3] = {12, 24, 60};
    static const uint8_t DIA[12] = {0, 0, 2, 4, 4, 5, 5, 7, 7, 9, 11, 11};   /* a semitone -> the major scale's */
    int32_t raw = v * (int32_t)OCT_SEMI[vp[P_OCT] % 3u] * 4, n, o, d, q = vp[P_QUANT];
    if (!q) return raw;
    n = (raw + (raw < 0 ? -128 : 128)) / 256;   /* the nearest semitone */
    if (q == 2 || q == 4) { o = n >= 0 ? n / 12 : -((11 - n) / 12); d = n - 12 * o; n = 12 * o + DIA[d]; }
    o = n >= 0 ? n / 12 : -((11 - n) / 12);
    d = n - 12 * o;
    return n * 256 + (q >= 3 ? JI12[d] : 0);
}
static int32_t sub_off(int32_t v)               /* a step's value -> a change of the sub's divisor */
{
    static const uint8_t SPAN[3] = {4, 8, 15};
    return v * (int32_t)SPAN[vp[P_OCT] % 3u] / 64;
}

/* the cables to the effects: once a control step the OUT jacks add up here, the effects get the mean over a block. The
 * jacks go on in silence, or an effect would stay where the voice left it: the VCF EG falls, the sequencers hold */
static const uint8_t D_FX[NDST - D_XFB] = {X_FB, X_TONE, X_DMIX, X_RATE, X_DEPTH, X_CMIX, X_SIZE, X_DAMP, X_RMIX, X_DRIVE};
static int32_t fx_acc[NDST - D_XFB];
static uint32_t fx_acn;
static uint32_t cab_fx(uint32_t ci) { return vcab_s[ci] - 1u < NSRC && vcab_d[ci] - 1u - D_VOICE < NDST - D_VOICE && vcab_a[ci]; }
static void fx_cables(const int32_t *src)
{
    uint32_t ci;
    for (ci = 0; ci < NCAB; ci++) {
        uint32_t cs = vcab_s[ci] - 1u, cd = vcab_d[ci] - 1u - D_VOICE;
        if (cs < NSRC && cd < NDST - D_VOICE) fx_acc[cd] += (src[cs] * (int32_t)vcab_a[ci]) >> 10;   /* 4 bits less: 16 full cables and steps fit */
    }
    fx_acn++;
}
static void fx_mod(void)                        /* the block's mean -> fx_in, knob steps in Q8 (a full cable: all of the knob's way) */
{
    uint32_t i, on = 0;
    for (i = 0; i < NCAB; i++) if (cab_fx(i)) on |= 1u << D_FX[vcab_d[i] - 1u - D_VOICE];
    for (i = 0; i < NDST - D_VOICE; i++) {
        fx_in[D_FX[i]] = fx_acn ? clampi(fx_acc[i] / (int32_t)fx_acn, -2048, 2048) * FX_HI[D_FX[i]] / 8 : 0;
        fx_acc[i] = 0;
    }
    fx_acn = 0;
    fx_on = on;
}

#include "kit_scope.h"
#define SUB 8u
static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, j, e, fxc = 0;
    int32_t bend, mvol, k, inscale;
    ev_n = 0;
    clock_audio(n);
    while (rq_r != rq_w) {
        uint32_t q = rq_r % 8u, a = rq_a[q];
        switch (rq_kind[q]) {
        case T_STEP: seq_pos[a >= 4u] = a & 3u; first = 0; eg_trigger(kbd_tr); break;
        case T_TRIG: eg_trigger(kbd_tr); break;
        case T_ADV: seq_step(0, 0); seq_step(1, 0); first = 0; eg_trigger(kbd_tr); break;   /* both, one step */
        case T_RESET: first = 1; seq_pos[0] = seq_pos[1] = 0; break;
        case T_NOTE: eg_trigger(rq_t[q]); break;
        }
        rq_r++;
    }
    for (i = 0; i < NCAB; i++) fxc |= cab_fx(i);
    bend = bend_q12() >> 4;
    mvol = midi_vol_q15();
    k = (int32_t)vp[P_RESO] * 139;
    inscale = 4096 + (k >> 2);
    for (i = 0, e = 0; i < n; i += SUB) {
        int32_t p[2], c, g, lv[6], evcf, as, sv, target, alpha, eg_on, src[NSRC], acc[D_VOICE] = {0}, vca_cv, mix[SUB] = {0};
        uint32_t inc[6], w[2], d1, a1, s, ci, used = 0, vca_patched = 0;
        while (e < ev_n && ev_ofs[e] < i + SUB) { pulse(ev_top[e]); e++; }
        eg_on = vp[P_EG_ON];
        for (ci = 0; ci < NCAB; ci++)
            if (vcab_s[ci] && vcab_d[ci]) {     /* (a VCO patched to an effect runs too, at level 0) */
                used |= 1u << (vcab_s[ci] - 1u);
                if (vcab_d[ci] == 1u + D_VCA && vcab_a[ci]) vca_patched = 1;
            }
        if (eg_on && vca_stage == 2u && !env_vca && !vca_patched) {   /* silent */
            snd_on = 0;
            for (ci = 0; ci < 4u; ci++) rhy_mod[ci] = 0;
            if (fxc) {
                fx_vcf = (int32_t)(((uint64_t)(uint32_t)fx_vcf * DECAY8[vp[P_VCF_DEC] & 127u]) >> 32);
                memset(src, 0, sizeof src);
                src[S_VCFEG] = fx_vcf >> 15;
                src[S_SEQ1] = vstep[seq_pos[0] % 4u] * 512; src[S_SEQ2] = vstep[4u + seq_pos[1] % 4u] * 512;
                fx_cables(src);
            }
            continue;
        }
        snd_on = 1;
        /* the patchbay: the OUT jacks now, Q15, summed into the IN jacks through each cable */
        for (ci = 0; ci < 6u; ci++) src[ci] = last_o[ci];
        src[S_VCFEG] = env_vcf >> 15; src[S_VCAEG] = env_vca >> 15;
        src[S_SEQ1] = vstep[seq_pos[0] % 4u] * 512; src[S_SEQ2] = vstep[4u + seq_pos[1] % 4u] * 512;
        fx_vcf = env_vcf;
        if (fxc) fx_cables(src);
        for (ci = 0; ci < NCAB; ci++) {
            uint32_t cs = vcab_s[ci], cd = vcab_d[ci];
            if (cs - 1u < NSRC && cd - 1u < D_VOICE) acc[cd - 1u] += (src[cs - 1u] * (int32_t)vcab_a[ci]) >> 6;
        }
        for (ci = 0; ci < D_VOICE; ci++) acc[ci] = clampi(acc[ci], -65535, 65535);
        for (ci = 0; ci < 4u; ci++) rhy_mod[ci] = (acc[D_R1 + ci] * 15) >> 15;   /* a full cable: +-15 */
        vca_cv = acc[D_VCA];
        /* the pitches: the VCOs (glided), the subs as divisors of them */
        alpha = vp[P_GLIDE] ? 118875 / ((int32_t)vp[P_GLIDE] * vp[P_GLIDE]) : 65536;
        if (alpha > 65536) alpha = 65536;
        for (s = 0; s < 2u; s++) {
            int32_t d1v, d2v;
            as = vp[s ? P_SEQ2_AS : P_SEQ1_AS];
            sv = vstep[4u * s + seq_pos[s] % 4u];
            target = (as & 1) ? step_q8(sv) : 0;
            glide_p[s] += (int32_t)(((int64_t)(target - glide_p[s]) * alpha) >> 16);
            p[s] = (int32_t)vp[s ? P_V2_FREQ : P_V1_FREQ] * 256 + glide_p[s] + hit_tr * 256 + bend
                 + ((acc[s ? D_V2 : D_V1] * 3) >> 3);   /* a full cable: +-48 semitones */
            inc[3u * s] = note_inc(p[s]);
            d1v = clampi((int32_t)vp[s ? P_S21_DIV : P_S11_DIV] + ((as & 2) ? sub_off(sv) : 0)
                         + ((acc[s ? D_V2S1 : D_V1S1] * 15) >> 15), 1, 16);
            d2v = clampi((int32_t)vp[s ? P_S22_DIV : P_S12_DIV] + ((as & 4) ? sub_off(sv) : 0)
                         + ((acc[s ? D_V2S2 : D_V1S2] * 15) >> 15), 1, 16);
            inc[3u * s + 1u] = inc[3u * s] / (uint32_t)d1v;
            inc[3u * s + 2u] = inc[3u * s] / (uint32_t)d2v;
        }
        w[0] = vp[P_V1_WAVE]; w[1] = vp[P_V2_WAVE];
        lv[0] = vp[P_V1_LVL]; lv[1] = vp[P_S11_LVL]; lv[2] = vp[P_S12_LVL];
        lv[3] = vp[P_V2_LVL]; lv[4] = vp[P_S21_LVL]; lv[5] = vp[P_S22_LVL];
        /* the VCF envelope (attack, decay) every 8 frames */
        if (eg_on) {
            if (vcf_stage == 0u) {
                env_vcf += (int32_t)(ATTACK1[vp[P_VCF_ATK] & 127u] * SUB);
                if (env_vcf >= ONE || env_vcf < 0) { env_vcf = ONE; vcf_stage = 1; }
            } else if (vcf_stage == 1u) {
                env_vcf = (int32_t)(((uint64_t)(uint32_t)env_vcf * DECAY8[vp[P_VCF_DEC] & 127u]) >> 32);
                if (env_vcf < 4096) { env_vcf = 0; vcf_stage = 2; }
            }
        } else env_vcf = 0;
        evcf = env_vcf >> 15;
        c = ((int32_t)vp[P_CUTOFF] + 8) * 256 + ((evcf * ((int32_t)vp[P_VCF_EG] - 64) * 3) >> 8)
          + ((acc[D_CUT] * 9) >> 4);            /* (+-72 semitones) */
        g = cut_g(c);
        d1 = DECAY1[vp[P_VCA_DEC] & 127u];
        a1 = ATTACK1[vp[P_VCA_ATK] & 127u];
        for (s = 0; s < 6u; s++) {
            if (lv[s] || (used >> s & 1u)) last_o[s] = osc_add(mix, n - i < SUB ? n - i : SUB, &ph[s], inc[s], w[s / 3u], lv[s]);
            else ph[s] += inc[s] * (n - i < SUB ? n - i : SUB);
        }
        for (j = i; j < i + SUB && j < n; j++) {
            int32_t x = mix[j - i], u, y, smp, amp;
            x >>= 8;                            /* six voices at full: ~3x, the ladder rounds it */
            x = (x * inscale) >> 12;
            u = sat(x - (int32_t)(((int64_t)k * ly4) >> 12));
            ly1 += (int32_t)(((int64_t)g * (u - ly1)) >> 16);
            ly2 += (int32_t)(((int64_t)g * (ly1 - ly2)) >> 16);
            ly3 += (int32_t)(((int64_t)g * (ly2 - ly3)) >> 16);
            ly4 += (int32_t)(((int64_t)g * (ly3 - ly4)) >> 16);
            y = ly4;
            if (!eg_on) amp = 32767;            /* EG OFF: a drone (the VCA jack adds nothing more) */
            else {
                if (vca_stage == 0u) {
                    env_vca += (int32_t)a1;
                    if (env_vca >= ONE || env_vca < 0) { env_vca = ONE; vca_stage = 1; }
                } else if (vca_stage == 1u) {
                    env_vca = (int32_t)(((uint64_t)(uint32_t)env_vca * d1) >> 32);
                    if (env_vca < 16384) { env_vca = 0; vca_stage = 2; }
                }
                amp = clampi((env_vca >> 15) + vca_cv, 0, 32767);   /* the VCA jack adds to the EG */
            }
            smp = (clampi(y, -65535, 65535) * amp) >> 15;
            smp = (smp * mvol) >> 15;
            smp = (sat((smp * 3) >> 1) * 31785) >> 15;
            out[2u * j] += smp;
            out[2u * j + 1u] += smp;
        }
        ly1 = clampi(ly1, -98304, 98304); ly2 = clampi(ly2, -98304, 98304);
        ly3 = clampi(ly3, -98304, 98304); ly4 = clampi(ly4, -98304, 98304);
    }
    while (e < ev_n) { pulse(ev_top[e]); e++; }
    fx_mod();
    snd_on = fx_audio(out, n, snd_on);          /* (the echoes count as sound: no flash write under them) */
    if (sc_st == 1u || sc_st == 2u) scope(out, n);
}

/* ================================================================ notes in (main loop) */
static uint32_t kbd_note = 255;
static void note_in(uint32_t on, uint32_t note, uint32_t vel)
{
    (void)vel;
    if (on) {
        kbd_note = note;
        kbd_tr = clampi((int32_t)note - 60, -48, 48);
        push(T_NOTE, 0, vel, kbd_tr);
    } else if (note == kbd_note) {
        kbd_note = 255;
        kbd_tr = 0;
    }
}

#include "kit_mirror.h"
#define BACKUP_STOP() (all_off(), clock_stop())
#define BACKUP_TAG0 'S'                        /* the backup page tells firmwares apart by this: SH */
#define BACKUP_TAG1 'H'
#include "kit_backup.h"

/* ================================================================ settings and kits */
static void kit_check(kit_t *k)
{
    uint32_t i;
    k->ver = KIT_VER;
    for (i = 0; i < NP; i++) k->p[i] = (uint8_t)clampi(k->p[i], PM[i].lo, PM[i].hi);
    for (i = 0; i < 8u; i++) k->step[i] = (int8_t)clampi(k->step[i], -64, 63);
    for (i = 0; i < NCAB; i++) {
        cable_t *c = &k->cab[i];
        if (c->src > NSRC || c->dst > NDST) c->src = c->dst = 0;
        c->amt = (int8_t)clampi(c->amt, -64, 63);
    }
    for (i = 0; i < NFX; i++) fx_put(k, i, (int32_t)fx_get(k, i));
}
/* the saved kits: 64 in the 8 blobs, blob i keeps i, i + 8, i + 16 .. (ver 0: not saved, the factory kit). 0.2 kept kit i
 * alone in blob i: still read, and rewritten in the new form by the next save */
static kit_t bank[NKIT / NBLOB];
_Static_assert(NKIT % NBLOB == 0u, "whole banks");
static void bank_load(uint32_t b)
{
    memset(bank, 0, sizeof bank);
    if (!blob_load(b, bank, sizeof bank)) return;
    memset(bank, 0, sizeof bank);
    if (blob_load(b, bank, sizeof bank[0])) memset(bank, 0, sizeof bank);
}
static int kit_save(uint32_t slot)
{
    bank_load(slot % NBLOB);
    bank[slot / NBLOB] = set.kit;
    return blob_save(slot % NBLOB, bank, sizeof bank);
}
static void kit_read(uint32_t slot, kit_t *k)   /* a saved kit, else the factory one */
{
    bank_load(slot % NBLOB);
    *k = bank[slot / NBLOB].ver == KIT_VER ? bank[slot / NBLOB] : KIT0[slot];
    kit_check(k);
}
static void kit_load(uint32_t slot)
{
    slot %= NKIT;
    kit_read(slot, &set.kit);
    set.slot = (uint8_t)slot;
    set.edited = 0;
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.oct = 0; set.ch = 0; set.sync_int = 0; set.tempo = 100; set.flags = 0;
        kit_load(0);
    }
    if ((int8_t)set.oct < -2 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 100;
    set.sync_int &= 1u; set.slot %= NKIT; set.edited &= 1u; set.flags &= F_SPK_OFF;
    kit_check(&set.kit);
}
static void publish(void)
{
    uint32_t i;
    for (i = 0; i < NP; i++) vp[i] = set.kit.p[i];
    for (i = 0; i < 8u; i++) vstep[i] = set.kit.step[i];
    for (i = 0; i < NFX; i++) vfx[i] = (uint8_t)fx_get(&set.kit, i);
    for (i = 0; i < NCAB; i++) {               /* a changed cable: unplugged first, plugged last */
        const cable_t *c = &set.kit.cab[i];
        uint8_t cs = c->dst ? c->src : 0u;
        if (vcab_s[i] == cs && vcab_d[i] == c->dst && vcab_a[i] == c->amt) continue;
        vcab_s[i] = 0;
        vcab_a[i] = c->amt;
        vcab_d[i] = c->dst;
        vcab_s[i] = cs;
    }
}

/* ================================================================ the screen */
#define C_ACC RGB(70, 190, 255)                 /* sky blue: VCO 1, sequencer 1 */
#define C_DARK RGB(10, 60, 95)
#define C_TXT RGB(255, 255, 255)
#define C_OFF RGB(170, 170, 170)
#define C_BG RGB(44, 44, 44)
#define C_SEQ2 RGB(255, 170, 40)                /* amber: VCO 2, sequencer 2 */
enum { PG_VCO1, PG_VCO2, PG_MIX1, PG_MIX2, PG_VCF, PG_EG, PG_RHY, PG_SEQ, PG_GLOBAL, PG_PATCH, PG_DELAY, PG_CHORUS, PG_REVERB, PG_DRIVE, PG_MORPH, NPAGE };
static const char *const PAGE_NAME[NPAGE] = {"VCO 1", "VCO 2", "MIX 1", "MIX 2", "VCF", "EG", "RHYTHM", "SEQUENCER", "GLOBAL", "PATCHBAY",
                                             "DELAY", "CHORUS", "REVERB", "DRIVE", "MORPH"};
static const uint8_t PAGE_SEL[7] = {P_V1_WAVE, P_V2_WAVE, 255, 255, 255, P_EG_ON, 255};
/* the effect pages' knobs: DELAY 1..4, CHORUS 1..3, REVERB 1..3, DRIVE 1 */
static const char *const FX_NAME[NFX] = {"TIME", "FEEDBACK", "TONE", "MIX", "RATE", "DEPTH", "MIX", 0, "SIZE", "DAMPING", "MIX", "DRIVE"};
static uint32_t fx_knob(uint32_t pg, uint32_t k)   /* the setting under knob k, NFX: none */
{
    if (pg == PG_DELAY) return k;
    if (pg == PG_DRIVE) return k ? (uint32_t)NFX : (uint32_t)X_DRIVE;
    return k > 2u ? (uint32_t)NFX : (pg == PG_CHORUS ? X_RATE : X_SIZE) + k;
}
static const char *const L_TIME[8] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/8.", "1/4"};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static char *put_i(char *p, int32_t v)
{
    if (v > 0) *p++ = '+';
    else if (v < 0) { *p++ = '-'; v = -v; }
    return put_u(p, (uint32_t)v);
}
static char *put_time(char *p, uint32_t k)
{
    static const uint16_t MS_PER_8[17] = {3, 5, 8, 13, 20, 32, 50, 80, 125, 200, 315, 500, 790, 1250, 1980, 3150, 6000};
    uint32_t ms = MS_PER_8[k >> 3], nx = MS_PER_8[(k >> 3) + 1u > 16u ? 16u : (k >> 3) + 1u];
    ms += (nx - ms) * (k & 7u) / 8u;
    if (ms < 1000u) return put(put_u(p, ms), " MS");
    p = put_u(p, ms / 1000u); *p++ = '.'; *p++ = (char)('0' + ms / 100u % 10u);
    return put(p, " S");
}
static char *put_semi(char *p, int32_t q8)      /* 1/256 semitone -> "+7" or "+3.4" */
{
    int32_t a = q8 < 0 ? -q8 : q8, w = a / 256, t = (a % 256 * 10 + 128) / 256;
    if (t == 10) { w++; t = 0; }
    *p++ = q8 < 0 ? '-' : '+';
    p = put_u(p, (uint32_t)w);
    if (t) { *p++ = '.'; *p++ = (char)('0' + t); *p = 0; }
    return p;
}
static void value_text(char *s, uint32_t pi, uint32_t v)
{
    switch (PM[pi].kind) {
    case K_BIP: put_i(s, (int32_t)v - 64); break;
    case K_NOTE: s = put(s, NOTE_NAME[v % 12u]); if (v < 12u) put(s, "-1"); else put_u(s, v / 12u - 1u); break;
    case K_TIME: put_time(s, v); break;
    case K_SW: put(s, PM[pi].lab[v]); break;
    case K_DIV: *s++ = '/'; put_u(s, v); break;
    default: put_u(s, v);
    }
}

/* the screen, 240 x 240 on 1.54 inches: big letters, one thing a line (as Pochwerk's). The page and the kit (24 px), the
 * four knobs top to bottom (32 px), a line for the switch, the messages and the kit's name (24 px), the two sequencers as
 * a strip; on RHYTHM the lanes of the four rhythms, on SEQUENCER the 8 steps, between the knobs and that line */
#define ROW_Y 28u
#define FOOT_Y 206u
static const char *const ROW_NAME[28] = {       /* PM's names as they fit in front of a value: the page says the rest */
    "FREQ", "SUB 1", "SUB 2", "SEQ 1",   "FREQ", "SUB 1", "SUB 2", "SEQ 2",
    "VCO 1", "SUB 1", "SUB 2", "QUANTIZE",   "VCO 2", "SUB 1", "SUB 2", "SEQ OCT",
    "CUTOFF", "RESO", "EG AMT", "GLIDE",   "VCF ATK", "VCF DEC", "VCA ATK", "VCA DEC",   "R1", "R2", "R3", "R4"};
typedef struct { const char *label; char value[20]; int32_t bar, lo, hi; uint32_t bip, mark; } row_t;
static void draw_row(uint32_t y, uint32_t h, const row_t *w)   /* one knob: its name, the value, a bar if there is room */
{
    int32_t x0 = 2, span = 236, mid, xv;
    cv_begin(240, h, w->mark ? RGB(10, 50, 80) : C_BLACK);
    cv_text(2, 0, &FONT_B, w->label, C_TXT);
    cv_text(238 - text_w(&FONT_B, w->value), 0, &FONT_B, w->value, C_ACC);
    if (h >= 40u && w->hi > w->lo) {
        cv_rect(x0, 33, span, 6, C_BG);
        xv = x0 + (w->bar - w->lo) * span / (w->hi - w->lo);
        if (w->bip) {
            mid = x0 + span / 2;
            if (xv >= mid) cv_rect(mid, 33, xv - mid + 1, 6, C_ACC);
            else cv_rect(xv, 33, mid - xv, 6, C_ACC);
            cv_rect(mid - 1, 32, 3, 8, C_TXT);
        } else cv_rect(x0, 33, xv - x0 + 1, 6, C_ACC);
    }
    cv_blit(0, y);
}

static void draw_foot(const char *t, uint16_t col)   /* the line under the knobs */
{
    draw_text_box(0, FOOT_Y, 240, &FONT_M, t, col, 1);
}

static void draw_steps(uint32_t p1, uint32_t p2, uint32_t edit)   /* the SEQUENCER page: 4 steps of each, up or down */
{
    uint32_t s;
    cv_begin(240, 48, C_BLACK);
    for (s = 0; s < 8u; s++) {
        int32_t x = 1 + (int32_t)s * 30 + (s < 4u ? -1 : 1), v = set.kit.step[s], h = v * 21 / 64;
        uint32_t now = (s & 3u) == (s < 4u ? p1 : p2);
        uint16_t col = s < 4u ? C_ACC : C_SEQ2;
        cv_rect(x, 0, 28, 48, now ? (s < 4u ? RGB(10, 60, 95) : RGB(95, 58, 0)) : C_BG);
        if (h > 0) cv_rect(x + 6, 23 - h, 16, h, col);
        else if (h < 0) cv_rect(x + 6, 25, 16, -h, col);
        cv_rect(x + 3, 23, 22, 2, C_TXT);
        if (s == edit) { cv_rect(x, 0, 28, 2, C_TXT); cv_rect(x, 46, 28, 2, C_TXT); cv_rect(x, 0, 2, 48, C_TXT); cv_rect(x + 26, 0, 2, 48, C_TXT); }
    }
    cv_blit(0, 157);
}
static void draw_rhythm(uint32_t m)             /* the RHYTHM page: four lanes of 16 clock pulses, a mark where one fires */
{
    uint32_t r, c, base = m / 16u * 16u;
    cv_begin(240, 48, C_BLACK);
    for (r = 0; r < 4u; r++) {
        uint32_t d = set.kit.p[P_R1 + r], rt = set.kit.p[P_R1_RT + r];
        uint16_t col = rt == 1u ? C_ACC : rt == 2u ? C_SEQ2 : rt == 3u ? C_WHITE : RGB(120, 120, 120);
        for (c = 0; c < 16u; c++) {
            int32_t x = (int32_t)c * 15, y = (int32_t)r * 12;
            cv_rect(x, y, 13, 10, base + c == m ? RGB(100, 100, 100) : C_BG);
            if ((base + c) % (d ? d : 1u) == 0u) cv_rect(x + 2, y + 2, 9, 6, col);
        }
    }
    cv_blit(0, 157);
}
static void draw_strip(uint32_t p1, uint32_t p2)   /* the other pages: where the two sequencers are */
{
    uint32_t s;
    cv_begin(240, 7, C_BLACK);
    for (s = 0; s < 8u; s++)
        cv_rect(1 + (int32_t)s * 30 + (s < 4u ? -1 : 1), 0, 28, 7, (s & 3u) == (s < 4u ? p1 : p2) ? (s < 4u ? C_ACC : C_SEQ2) : C_BG);
    cv_blit(0, 233);
}

/* the patchbay: the OUT jacks above, the IN jacks below, the cables between; the 8 cables listed under it */
static int32_t jack_x(uint32_t in, uint32_t j) { return in ? 5 + (int32_t)j * 11 : 12 + (int32_t)j * 24; }
static void draw_jack(int32_t x, int32_t y, uint16_t ring, uint16_t hole)
{
    int32_t dx, dy;
    for (dy = -5; dy <= 5; dy++)
        for (dx = -5; dx <= 5; dx++) {
            int32_t d = dx * dx + dy * dy;
            if (d <= 26) cv_pset(x + dx, y + dy, d >= 10 ? ring : hole);
        }
}
static void draw_cable(int32_t x0, int32_t x1, uint16_t col)
{
    int32_t t, px = x0, py = 10, xm = (x0 + x1) / 2;
    for (t = 1; t <= 16; t++) {
        int32_t a = 16 - t, b = t;
        int32_t x = (a * a * x0 + 2 * a * b * xm + b * b * x1) / 256;
        int32_t y = (a * a * 10 + 2 * a * b * 66 + b * b * 54) / 256;
        cv_line(px, py, x, y, col);
        cv_line(px + 1, py, x + 1, y, col);
        px = x; py = y;
    }
}
static void draw_patch(uint32_t sel)
{
    uint32_t i, j, used_in = 0, used_out = 0;
    cv_begin(240, 64, C_BLACK);
    for (i = 0; i < NCAB; i++) {
        const cable_t *c = &set.kit.cab[i];
        if (c->src && c->dst) { used_out |= 1u << (c->src - 1u); used_in |= 1u << (c->dst - 1u); }
    }
    for (j = 0; j < NSRC; j++)                  /* the OUT jacks in their voice's colour; the edited cable's ringed white */
        draw_jack(jack_x(0, j), 10, set.kit.cab[sel].src == j + 1u ? C_WHITE : j < 3u || j == S_SEQ1 ? C_ACC : j < 6u || j == S_SEQ2 ? C_SEQ2 : C_TXT,
                  used_out >> j & 1u ? C_DARK : RGB(10, 10, 10));
    for (j = 0; j < NDST; j++)
        draw_jack(jack_x(1, j), 54, set.kit.cab[sel].dst == j + 1u ? C_WHITE : C_OFF, used_in >> j & 1u ? C_DARK : RGB(10, 10, 10));
    for (i = 0; i <= NCAB; i++) {
        uint32_t ci = i < NCAB ? i : sel;
        const cable_t *c = &set.kit.cab[ci];
        if ((i < NCAB && ci == sel) || !c->src || !c->dst) continue;
        draw_cable(jack_x(0, c->src - 1u), jack_x(1, c->dst - 1u), i == NCAB ? C_ACC : RGB(130, 130, 130));
    }
    cv_blit(0, ROW_Y);
    {                                           /* the cable being edited, big; the others are in the drawing */
        const cable_t *c = &set.kit.cab[sel];
        char t[20], *p;
        cv_begin(240, 32, C_BLACK);
        p = put_u(t, sel + 1u); *p = 0;
        cv_text(2, 0, &FONT_B, t, C_OFF);
        cv_text(238 - 12 * 16, 0, &FONT_B, c->src ? SRC_NAME[c->src - 1u] : "K1 = OUT", c->src ? C_ACC : C_OFF);
        cv_blit(0, 98);
        cv_begin(240, 32, C_BLACK);
        cv_text(2, 0, &FONT_B, ">", C_OFF);
        cv_text(238 - 12 * 16, 0, &FONT_B, c->dst ? DST_NAME[c->dst - 1u] : "K2 = IN", c->dst ? C_TXT : C_OFF);
        cv_blit(0, 132);
        {
            row_t w = {"AMOUNT", "", c->amt, -64, 63, 1, 0};
            put_i(w.value, c->amt);
            draw_row(164, 40, &w);
        }
    }
}

/* ================================================================ the main loop */
static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }
static int32_t accel(int32_t e) { int32_t a = e < 0 ? -e : e; return a >= 4 ? e * 4 : a >= 2 ? e * 2 : e; }

static uint32_t prev, page = PG_VCO1, edit, rsel, dirty, t_change, save_req, msg_t, cab_sel, page_drawn = ~0u, sig_patch = ~0u;
static uint32_t sig_row[4] = {~0u, ~0u, ~0u, ~0u}, sig_steps = ~0u, sig_stat = ~0u, sig_head = ~0u;
static const char *msg;
static const char *const OCT_MSG[5] = {"OCTAVE -2", "OCTAVE -1", "OCTAVE 0", "OCTAVE +1", "OCTAVE +2"};
static uint8_t held[27];
/* GLOBAL, SEL: the line below shows how the audio does instead of the transport, twice a second: the longest render in % of
 * the time there is, then the gaps since SEL: USB (the computer got too little), DAC (the speaker) */
static uint32_t meter, meter_t, meter_pc, meter_usb0, meter_dac0;
static void meter_toggle(void)
{
    meter ^= 1u;
    meter_usb0 = audio_usb_gaps(); meter_dac0 = audio_dac_gaps();
    audio_load(0);
    meter_pc = 0; meter_t = fm1_ms;
}
static uint32_t meter_n(uint32_t v) { return v > 99u ? 99u : v; }
static char *put_meter(char *p)
{
    p = put_u(p, meter_pc); p = put(p, "% USB "); p = put_u(p, meter_n(audio_usb_gaps() - meter_usb0));
    p = put(p, " DAC "); return put_u(p, meter_n(audio_dac_gaps() - meter_dac0));
}
#define MORPH_FLIP(i) (PM[i].kind == K_SW)
#define MORPH_TOUCHED() (set.edited = 1, dirty = 1, t_change = fm1_ms)
#include "kit_morph.h"
#include "unterwerk_splash.h"
#include "kit_splash.h"                            /* the logo at power-on */
#include "unterwerk_edit.h"                          /* the editor page over USB, the MIDI CCs */

static uint32_t endless(void)                   /* the voice never goes silent by itself */
{
    uint32_t i;
    if (!set.kit.p[P_EG_ON]) return 1;
    for (i = 0; i < NCAB; i++)
        if (set.kit.cab[i].src && set.kit.cab[i].dst == 1u + D_VCA && set.kit.cab[i].amt) return 1;
    return 0;
}

static void app_init(void)
{
    set_load();
    publish();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    out_off = set.flags & F_SPK_OFF;
    splash_start();
}

static void app_pass(void)
{
    uint32_t keys, down, up, b, rel, chg = 0, s, sig, k;
    int32_t e, oct = (int8_t)set.oct;
    edit_poll();
    if (mirror_poll()) { lcd_fill(0, 0, 240, 240, C_BLACK); sig_row[0] = sig_row[1] = sig_row[2] = sig_row[3] = sig_steps = sig_stat = sig_head = sig_patch = ~0u; }
    if (backup_poll()) { platform_poll(); return; }
    platform_poll();
    clock_poll();

    /* ---- the keys */
    keys = fm1_in.notes;
    down = keys & ~prev; up = prev & ~keys; prev = keys;
    for (k = 0; k < 27u; k++) {
        static const int8_t STEP_OF[13] = {0, -1, 1, -2, 2, -3, 3, 4, -4, 5, -5, 6, 7};
        if (k < 13u) {
            int32_t f = STEP_OF[k];
            if (!(down >> k & 1u)) continue;
            if (f >= 0) { edit = (uint32_t)f; if (!clk_run) push(T_STEP, edit, 127, 0); }
            else if (f == -1) push(T_TRIG, 0, 0, 0);
            else if (f == -2) push(T_ADV, 0, 0, 0);
            else if (f == -3) push(T_RESET, 0, 0, 0);
            else {
                static uint32_t ui_rnd = 0x9E3779B9u;
                uint32_t r, from = f == -4 ? 0u : 4u;
                for (s = from; s < from + 4u; s++) {
                    ui_rnd = ui_rnd * 1664525u + 1013904223u; r = ui_rnd >> 8;
                    set.kit.step[s] = (int8_t)((int32_t)(r % 97u) - 48);
                }
                chg = 1;
            }
        } else {
            if (down >> k & 1u) { held[k] = (uint8_t)clampi(41 + (int32_t)k + 12 * oct, 0, 127); key_note(1, held[k], 110); }
            if (up >> k & 1u) key_note(0, held[k], 0);
        }
    }

    /* ---- the buttons */
    b = fm1_input_edges(&rel);
    if (b & (1u << BTN_EDIT)) page = PG_VCO1;
    if (b & (1u << BTN_LFO)) page = PG_VCO2;
    if (b & (1u << BTN_FX))    /* FX again: MIX 2, then the effects, and round */
        page = page == PG_MIX1 ? PG_MIX2 : page == PG_MIX2 ? PG_DELAY : page >= PG_DELAY && page < PG_DRIVE ? page + 1u : PG_MIX1;
    if (b & (1u << BTN_ENV)) page = PG_VCF;
    if (b & (1u << BTN_ARP)) page = PG_EG;
    if (b & (1u << BTN_HOME)) page = page == PG_RHY ? PG_PATCH : page == PG_PATCH ? PG_MORPH : PG_RHY;   /* HOME again: the PATCHBAY, MORPH */
    if (b & (1u << BTN_SEQ)) page = PG_SEQ;
    if (b & (1u << BTN_GLO)) page = page == PG_GLOBAL ? PG_VCO1 : PG_GLOBAL;
    if (b & (1u << BTN_PLAY)) clock_toggle();
    if (b & (1u << BTN_REC)) {
        if (page == PG_GLOBAL) { clock_tap(); set.tempo = (uint8_t)clk_tempo; dirty = 1; t_change = fm1_ms; }
        else push(T_ADV, 0, 0, 0);
    }
    if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); msg = OCT_MSG[oct + 1]; msg_t = fm1_ms; dirty = 1; t_change = fm1_ms; }
    if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); msg = OCT_MSG[oct + 3]; msg_t = fm1_ms; dirty = 1; t_change = fm1_ms; }
    if (b & (1u << BTN_SEL)) {
        if (page < 7u && PAGE_SEL[page] != 255u) {
            uint32_t pi = PAGE_SEL[page];
            set.kit.p[pi] = (uint8_t)(set.kit.p[pi] >= PM[pi].hi ? PM[pi].lo : set.kit.p[pi] + 1u);
            chg = 1;
        } else if (page == PG_RHY) { set.kit.p[P_R1_RT + rsel] = (uint8_t)((set.kit.p[P_R1_RT + rsel] + 1u) & 3u); chg = 1; }
        else if (page == PG_PATCH) { set.kit.cab[cab_sel].src = set.kit.cab[cab_sel].dst = 0; chg = 1; }   /* pulled */
        else if (page == PG_DELAY) { fx_put(&set.kit, X_PING, !fx_get(&set.kit, X_PING)); chg = 1; }
        else if (page == PG_GLOBAL) meter_toggle();
    }
    if (b & (1u << BTN_SAVE)) { save_req = 1; save_fail = 0; msg = clk_run ? "SAVES WHEN STOPPED" : 0; msg_t = fm1_ms; }

    /* ---- the encoders */
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) page = (uint32_t)clampi((int32_t)page + e, 0, NPAGE - 1);
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        if (page == PG_RHY) rsel = (uint32_t)clampi((int32_t)rsel + e, 0, 3);
        else if (page == PG_PATCH) cab_sel = (uint32_t)clampi((int32_t)cab_sel + e, 0, NCAB - 1);
        else edit = (uint32_t)clampi((int32_t)edit + e, 0, 7);
    }
    if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
        int32_t sl = clampi((int32_t)set.slot + accel(e), 0, NKIT - 1);
        if ((uint32_t)sl != set.slot) { kit_load((uint32_t)sl); publish(); dirty = 1; t_change = fm1_ms; msg = KIT_NAME[sl]; msg_t = fm1_ms; }
    }
    for (k = 0; k < 4u; k++) {
        if ((e = fm1_enc_take(ENC_KNOB1 + k)) == 0) continue;
        if (page < 7u) {
            uint32_t pi = page * 4u + k;
            int32_t st = PM[pi].kind == K_SW || PM[pi].kind == K_DIV ? (e > 0 ? 1 : -1) : accel(e);
            set.kit.p[pi] = (uint8_t)clampi((int32_t)set.kit.p[pi] + st, PM[pi].lo, PM[pi].hi);
            if (page == PG_RHY) rsel = k;
            chg = 1;
        } else if (page == PG_SEQ) {
            if (k == 0u) { clk_tempo = set.tempo = (uint8_t)clampi((int32_t)set.tempo + accel(e), 40, 240); dirty = 1; t_change = fm1_ms; }
            if (k == 1u) set.kit.step[edit] = (int8_t)clampi(set.kit.step[edit] + accel(e), -64, 63);
            if (k == 2u) set.kit.p[P_CLKDIV] = (uint8_t)clampi(set.kit.p[P_CLKDIV] + (e > 0 ? 1 : -1), 0, 5);
            if (k == 3u) set.kit.p[P_LOGIC] = e > 0;
            if (k) chg = 1;
        } else if (page == PG_PATCH) {
            cable_t *c = &set.kit.cab[cab_sel];
            uint32_t was = c->src && c->dst;
            if (k == 0u) c->src = (uint8_t)clampi((int32_t)c->src + e, 0, NSRC);
            if (k == 1u) c->dst = (uint8_t)clampi((int32_t)c->dst + e, 0, NDST);
            if (k == 2u) c->amt = (int8_t)clampi(c->amt + accel(e), -64, 63);
            if (k == 3u) { cab_sel = (uint32_t)clampi((int32_t)cab_sel + e, 0, NCAB - 1); continue; }
            if (!was && c->src && c->dst && !c->amt) c->amt = 32;   /* a new cable: half open */
            chg = 1;
        } else if (page == PG_MORPH) {
            if (k == 0u) morph((uint32_t)clampi((int32_t)mo_to + accel(e), 0, NKIT - 1), mo_pos);
            if (k == 1u) morph(mo_to, (uint32_t)clampi((int32_t)mo_pos + accel(e), 0, 127));
        } else if (page >= PG_DELAY) {
            uint32_t fi = fx_knob(page, k);
            if (fi >= NFX) continue;
            fx_put(&set.kit, fi, (int32_t)fx_get(&set.kit, fi) + (fi == X_TIME || fi == X_DRIVE ? (e > 0 ? 1 : -1) : accel(e)));
            chg = 1;
        } else {
            if (k == 0u) set.ch = (uint8_t)clampi((int32_t)set.ch + e, 0, 16);
            if (k == 1u) { set.sync_int = e > 0; clock_set_sync(set.sync_int); }
            if (k == 2u) clk_tempo = set.tempo = (uint8_t)clampi((int32_t)set.tempo + accel(e), 40, 240);
            if (k == 3u) set.flags = (uint8_t)(e > 0 ? set.flags & ~F_SPK_OFF : set.flags | F_SPK_OFF);
            dirty = 1; t_change = fm1_ms;
        }
    }
    if (chg) { set.edited = 1; dirty = 1; t_change = fm1_ms; }
    morph_check();
    publish();
    midi_ch = set.ch;
    out_off = set.flags & F_SPK_OFF;
    midi_poll(0);

    /* ---- save, when stopped and silent (an erase stalls the sound). A drone (EG OFF, a cable to the VCA) never is: SAVE
     *      then saves all the same, with a short gap in the sound; what is not SAVEd waits */
    fx_hush = save_req && !clk_run;             /* (SAVE does not wait for a minute of echoes) */
    if (!clk_run && (!snd_on || (save_req && endless()))) {
        if (save_req) {
            kit_check(&set.kit);
            save_fail = kit_save(set.slot) != 0;
            msg = save_fail ? "NOT SAVED" : "SAVED";
            msg_t = fm1_ms;
            set.edited = 0; save_req = 0; dirty = 1; t_change = fm1_ms - 2001u;
        }
        if (dirty && fm1_ms - t_change > 2000u) { settings_save(&set, sizeof set); dirty = 0; }
    }

    /* ---- the LEDs: the steps (sequencer 1 and 2 as they play), the page, PLAY on the beat */
    {
        static const uint8_t STEP_KEY[8] = {0, 2, 4, 6, 7, 9, 11, 12};
        static uint32_t beat_seen, beat_t;
        for (k = 0; k < 8u; k++) {
            uint32_t on = clk_run ? (k < 4u ? seq_pos[0] % 4u == k : seq_pos[1] % 4u == k - 4u) : k == edit;
            fm1_led_key(KEY_LED(STEP_KEY[k]), on);
        }
        fm1_led_key(BTN_EDIT, page == PG_VCO1); fm1_led_key(BTN_LFO, page == PG_VCO2);
        fm1_led_key(BTN_FX, page == PG_MIX1 || page == PG_MIX2 || (page >= PG_DELAY && page <= PG_DRIVE)); fm1_led_key(BTN_ENV, page == PG_VCF);
        fm1_led_key(BTN_ARP, page == PG_EG); fm1_led_key(BTN_HOME, page == PG_RHY || page == PG_PATCH || page == PG_MORPH);
        fm1_led_key(BTN_SEQ, page == PG_SEQ); fm1_led_key(BTN_GLO, page == PG_GLOBAL);
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
        fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
    }

    /* ---- the screen: what changed */
    if (splash_poll(keys || b || chg || msg)) return;
    idle_ok = 1;
    if (page != page_drawn) {                   /* another page: every line anew (a knob's line may be another height) */
        lcd_fill(0, ROW_Y, 240, 240u - ROW_Y, C_BLACK);
        sig_row[0] = sig_row[1] = sig_row[2] = sig_row[3] = sig_steps = sig_stat = sig_patch = ~0u;
    }
    page_drawn = page;
    if (page == PG_PATCH) {
        uint32_t h = cab_sel;
        for (k = 0; k < NCAB; k++)
            h = h * 131u + set.kit.cab[k].src * 7u + set.kit.cab[k].dst * 37u + (uint8_t)set.kit.cab[k].amt * 1031u;
        if (h != sig_patch) { sig_patch = h; draw_patch(cab_sel); }
    }
    sig = page | (uint32_t)set.slot << 4 | (uint32_t)set.edited << 10;
    if (sig != sig_head) {
        char h[24], *p;
        sig_head = sig;
        draw_text_box(0, 1, 140, &FONT_M, PAGE_NAME[page], C_ACC, 0);
        p = put(h, "KIT "); p = put_u(p, set.slot + 1u);
        if (set.edited) put(p, "*");
        draw_text_box(140, 1, 100, &FONT_M, h, C_TXT, 2);
    }
    for (k = 0; k < 4u && page != PG_PATCH; k++) {
        row_t w = {"", "", 0, 0, 0, 0, 0};
        if (page < 7u) {
            uint32_t pi = page * 4u + k, v = set.kit.p[pi];
            w.label = ROW_NAME[pi]; value_text(w.value, pi, v);
            if (page == PG_RHY) {               /* "/3>SEQ 1" */
                char *q = w.value;
                while (*q) q++;
                q = put(q, ">");
                put(q, L_RT[set.kit.p[P_R1_RT + k]]);
                w.mark = k == rsel;
            }
            w.bar = (int32_t)v; w.lo = PM[pi].lo; w.hi = PM[pi].hi; w.bip = PM[pi].kind == K_BIP;
            sig = page << 16 | pi << 8 | v | (page == PG_RHY ? (uint32_t)set.kit.p[P_R1_RT + k] << 24 | (uint32_t)(k == rsel) << 28 : 0u);
        } else if (page == PG_SEQ) {
            static const char *const SL[4] = {"TEMPO", "STEP", "CLOCK", "LOGIC"};
            char *p;
            w.label = SL[k];
            if (k == 0u) { put_u(w.value, set.tempo); sig = set.tempo; }
            if (k == 1u) {                      /* "2:3 +7": sequencer 2, step 3, what it plays */
                int32_t v = set.kit.step[edit];
                uint32_t as = set.kit.p[edit < 4u ? P_SEQ1_AS : P_SEQ2_AS];
                p = put(w.value, edit < 4u ? "1:" : "2:"); p = put_u(p, edit % 4u + 1u); p = put(p, " ");
                if (as & 1u || !as) put_semi(p, step_q8(v)); else { p = put(p, "DIV"); put_i(p, sub_off(v)); }
                sig = edit << 8 | (uint8_t)v | (uint32_t)set.kit.p[P_QUANT] << 12 | (uint32_t)set.kit.p[P_OCT] << 15 | as << 17;
            }
            if (k == 2u) { put(w.value, L_DIV[set.kit.p[P_CLKDIV] % 6u]); sig = set.kit.p[P_CLKDIV]; }
            if (k == 3u) { put(w.value, L_LOGIC[set.kit.p[P_LOGIC] & 1u]); sig = set.kit.p[P_LOGIC]; }
            sig |= (page << 20) | (k << 26);
        } else if (page == PG_MORPH) {
            if (k == 0u) { w.label = "TO"; put_u(put(w.value, "KIT "), mo_to + 1u); sig = mo_to; }
            else if (k == 1u) { w.label = "MORPH"; put_u(w.value, mo_pos); w.bar = (int32_t)mo_pos; w.hi = 127; sig = mo_pos; }
            else sig = 0;
            sig |= (page << 20) | (k << 26);
        } else if (page >= PG_DELAY) {
            uint32_t fi = fx_knob(page, k), v = fi < NFX ? fx_get(&set.kit, fi) : 0u;
            if (fi < NFX) {
                w.label = FX_NAME[fi]; w.bar = (int32_t)v; w.hi = FX_HI[fi];
                if (fi == X_TIME) put(w.value, L_TIME[v]);
                else if (fi == X_RATE) {
                    char *p = put_u(w.value, fx_chz(v) / 100u);
                    *p++ = '.'; *p++ = (char)('0' + fx_chz(v) / 10u % 10u); *p++ = (char)('0' + fx_chz(v) % 10u);
                    put(p, " HZ");
                } else if ((fi == X_DMIX || fi == X_CMIX || fi == X_RMIX || fi == X_DRIVE) && !v) put(w.value, "OFF");
                else if (fi == X_DRIVE) put(put_u(put(w.value, "+"), v), " DB");
                else put_u(w.value, v);
            }
            sig = page << 20 | k << 26 | v;
        } else {
            static const char *const GL[4] = {"MIDI CH", "SYNC", "TEMPO", "SPEAKER"};
            w.label = GL[k];
            if (k == 0u) { if (set.ch) put_u(w.value, set.ch); else put(w.value, "OMNI"); sig = set.ch; }
            if (k == 1u) { put(w.value, set.sync_int ? "INTERNAL" : "AUTO"); sig = set.sync_int; }
            if (k == 2u) { put_u(w.value, set.tempo); w.bar = set.tempo; w.lo = 40; w.hi = 240; sig = set.tempo; }
            if (k == 3u) { put(w.value, set.flags & F_SPK_OFF ? "OFF" : "ON"); sig = set.flags & F_SPK_OFF; }
            sig |= (page << 20) | (k << 26);
        }
        if (sig != sig_row[k]) {
            sig_row[k] = sig;
            if (page == PG_SEQ || page == PG_RHY) draw_row(ROW_Y + k * 32u, 32, &w);
            else draw_row(ROW_Y + k * 44u, 40, &w);
        }
    }
    {
        uint32_t m = clk_run ? (pulse_n ? pulse_n - 1u : 0u) : 0xFFFFFFu, p1 = clk_run ? seq_pos[0] % 4u : 9u, p2 = clk_run ? seq_pos[1] % 4u : 9u, h = 0;
        if (page == PG_SEQ) for (s = 0; s < 8u; s++) h = h * 131u + (uint8_t)set.kit.step[s];
        if (page == PG_RHY) for (h = m, s = 0; s < 4u; s++) h = h * 67u + set.kit.p[P_R1 + s] * 4u + set.kit.p[P_R1_RT + s];
        sig = (h * 2654435761u >> 11) ^ p1 << 21 ^ p2 << 25 ^ edit << 29;
        if (sig != sig_steps) {
            sig_steps = sig;
            if (page == PG_SEQ) draw_steps(p1, p2, edit);
            else {
                if (page == PG_RHY) draw_rhythm(m);
                draw_strip(p1, p2);
            }
        }
    }
    /* the line below: a message; the page's switch (SEL); on SEQUENCER and GLOBAL the transport; else the kit's name */
    if (msg && fm1_ms - msg_t > 1500u) msg = 0;
    {
        uint32_t sw = page < 7u ? PAGE_SEL[page] : 255u, stat = page == PG_SEQ || page == PG_GLOBAL, bpm = (clock_bpm10() + 5u) / 10u;
        if (page == PG_RHY) sw = P_R1_RT + rsel;
        if (meter && fm1_ms - meter_t >= 500u) { meter_t = fm1_ms; meter_pc = audio_load(0); if (meter_pc > 999u) meter_pc = 999; }
        if (msg) sig = (uint32_t)(uintptr_t)msg | 1u << 31;
        else if (meter && page == PG_GLOBAL) sig = 3u << 28 | meter_pc << 14 | meter_n(audio_usb_gaps() - meter_usb0) << 7 | meter_n(audio_dac_gaps() - meter_dac0);
        else if (stat) sig = clk_run | (uint32_t)clk_ext() << 1 | (uint32_t)(oct + 2) << 2 | bpm << 5 | 1u << 30;
        else if (page == PG_DELAY) sig = 1u << 27 | fx_get(&set.kit, X_PING);
        else if (page == PG_MORPH) sig = 1u << 26 | mo_to;
        else sig = sw != 255u ? 1u << 29 | sw << 8 | set.kit.p[sw] : 1u << 28 | set.slot;
        if (sig != sig_stat) {
            char t[32], *p = t;
            sig_stat = sig;
            if (msg) draw_foot(msg, C_ACC);
            else if (meter && page == PG_GLOBAL) { put_meter(p); draw_foot(t, C_TXT); }
            else if (stat) {
                p = put(p, clk_ext() ? "SYNC " : clk_run ? "RUN " : "STOP ");
                p = put_u(p, bpm); p = put(p, "  OCT "); put_i(p, oct);
                draw_foot(t, C_TXT);
            } else if (page == PG_DELAY) draw_foot(fx_get(&set.kit, X_PING) ? "SEL: PING PONG" : "SEL: MONO", C_TXT);
            else if (sw != 255u) {
                p = put(p, "SEL: ");
                if (page == PG_RHY) { p = put(p, "R"); p = put_u(p, rsel + 1u); p = put(p, " > "); }
                if (sw == P_EG_ON) p = put(p, "EG ");
                put(p, PM[sw].lab[set.kit.p[sw]]);
                draw_foot(t, C_TXT);
            } else draw_foot(KIT_NAME[page == PG_MORPH ? mo_to : set.slot], C_TXT);
        }
    }
    idle_ok = 0;
}

#ifndef FM1_WEB
static void app_main(void)
{
    app_init();
    for (;;) app_pass();
}
#endif
