/* SPDX-License-Identifier: GPL-3.0-only */
/* The editor's protocol (kit_edit.h, unterwerk_edit.h) and the MIDI CCs against the whole firmware, run as the browser
 * runs it (web/host_web.c): what the page asks, what it hears of the panel, what is refused, what is kept.
 *   cc -O1 -DDINGHY_HOST -DFM1_WEB -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/edit_test tests/edit_test.c */
#include "../firmware/src/unterwerk.c"
int printf(const char *, ...);

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static uint8_t rep[WEB_SX];                     /* the last reply */
static uint32_t cell[EC_N], pushes, push_gap, push_next;
static uint32_t rep_n;

static void ms(uint32_t n) { while (n--) web_render(45); }   /* (~1 ms) */
static void drain(void)
{
    uint32_t n, i;
    while ((n = web_sx_out()) != 0u) {
        CHECK(sx_buf[0] == 0xF0 && sx_buf[n - 1u] == 0xF7);
        for (i = 1; i + 1u < n; i++) CHECK(sx_buf[i] < 0x80u);
        if (sx_buf[4] != 5u) { memcpy(rep, sx_buf, n); rep_n = n; continue; }
        pushes++;
        if (sx_buf[5] != push_next) push_gap++;
        push_next = (sx_buf[5] + 1u) & 127u;
        for (i = 6; i + 3u < n; i += 3u) cell[sx_buf[i]] = sx_buf[i + 1u] | (uint32_t)sx_buf[i + 2u] << 7;
    }
}
static uint32_t ask(uint32_t cmd, uint32_t seq, const uint8_t *d, uint32_t n)   /* -> the reply's length, 0 = none */
{
    uint8_t *b = web_sx_buf();
    b[0] = 0xF0; b[1] = 0x7D; b[2] = 'E'; b[3] = 'D'; b[4] = (uint8_t)cmd; b[5] = (uint8_t)seq;
    memcpy(b + 6, d, n);
    b[6 + n] = 0xF7;
    rep_n = 0;
    CHECK(web_sx_in(7 + n));
    ms(100);                                    /* (a whole kit comes back in several CHANGED, 10 ms apart) */
    drain();
    if (rep_n) CHECK(rep[4] == cmd && rep[5] == seq);
    return rep_n;
}
static void dump(void)
{
    uint32_t i;
    CHECK(ask(1, 9, 0, 0) == 7u + 2u * EC_N);
    for (i = 0; i < EC_N; i++) cell[i] = rep[6 + 2 * i] | (uint32_t)rep[7 + 2 * i] << 7;
    push_next = 0;
}
static uint32_t set1(uint32_t i, uint32_t v)
{
    uint8_t d[3] = {(uint8_t)i, v & 127u, (uint8_t)(v >> 7)};
    return ask(2, 3, d, 3) && rep[6] == 0u;
}
static uint32_t act(uint32_t seq, uint32_t a, uint32_t arg)   /* -> rc */
{
    uint8_t d[2] = {(uint8_t)a, (uint8_t)arg};
    return ask(3, seq, d, 2) ? rep[6] : 99u;
}

int main(void)
{
    uint32_t i, h;
    web_init();
    ms(50);

    /* HELLO, DUMP: the factory kit 1 as it is */
    CHECK(ask(0, 1, 0, 0) && rep[6] == 1 && rep[7] == 'S' && rep[8] == 'H' && rep[9] == 0 && rep[10] == EC_N);
    CHECK(!memcmp(rep + 11, "UNTERWERK web", 11));
    dump();
    for (i = 0; i < NP; i++) CHECK(cell[EC_P + i] == KIT0[0].p[i]);
    for (i = 0; i < 8u; i++) CHECK(cell[EC_ST + i] == (uint32_t)(KIT0[0].step[i] + 64));
    CHECK(cell[EC_TEMPO] == 100 && cell[EC_BPM] == 100 && cell[EC_SLOT] == 0 && cell[EC_EDITED] == 0 && cell[EC_OCT] == 64 && cell[EC_SPK] == 1);

    /* SET: the voice hears it; it is not told back, the edited flag is; out of range is clamped and told */
    CHECK(set1(EC_P + P_CUTOFF, 99) && vp[P_CUTOFF] == 99);
    CHECK(cell[EC_P + P_CUTOFF] == KIT0[0].p[P_CUTOFF] && cell[EC_EDITED] == 1);
    CHECK(set1(EC_P + P_S11_DIV, 77) && vp[P_S11_DIV] == 16 && cell[EC_P + P_S11_DIV] == 16 && set1(EC_P + P_R1, 0) && vp[P_R1] == 1);
    CHECK(set1(EC_ST + 2, 64 - 7) && vstep[2] == -7 && set1(EC_ST + 2, 0) && vstep[2] == -64 && set1(EC_ST + 2, 200) && vstep[2] == 63 && cell[EC_ST + 2] == 127);
    CHECK(set1(EC_TEMPO, 200) && clk_tempo == 200 && cell[EC_BPM] == 200);
    CHECK(set1(EC_SLOT, 5) && set.slot == 0 && cell[EC_SLOT] == 0);
    {
        uint8_t d[9] = {EC_CAB + 21, 1 + S_SEQ2, 0, EC_CAB + 22, 1 + D_R4, 0, EC_CAB + 23, 64 - 20, 0};
        CHECK(ask(2, 4, d, 9) && !rep[6] && vcab_s[7] == 1 + S_SEQ2 && vcab_d[7] == 1 + D_R4 && vcab_a[7] == -20);
        d[3] = EC_N;                            /* a cell that is not there: nothing of it is set */
        d[1] = 1;
        CHECK(ask(2, 5, d, 9) && rep[6] == 1 && vcab_s[7] == 1 + S_SEQ2);
        CHECK(ask(2, 6, d, 8) && rep[6] == 1);
        CHECK(ask(2, 6, d, 0) && rep[6] == 1);
    }

    /* the panel: a knob turned on the FM-1 arrives */
    web_button(BTN_ENV, 1); web_button(BTN_ENV, 0); ms(5);
    web_enc(ENC_KNOB1 + 1, -1); ms(30); drain();
    CHECK(cell[EC_P + P_RESO] == KIT0[0].p[P_RESO] - 1u);

    /* the transport, the pulse playing; actions act once for a repeated seq */
    CHECK(act(10, 1, 1) == 0); ms(300); drain();
    CHECK(cell[EC_RUN] == 1);
    h = pushes; ms(1000); drain(); CHECK(pushes > h + 3u && cell[EC_PULSE] >= 6u && cell[EC_PULSE] <= 9u);   /* (200 BPM, 1/8) */
    web_audio[0] = 38; web_audio[1] = 300; web_audio[2] = 16385;   /* ALIVE brings how the audio does: load, gaps USB, DAC */
    CHECK(ask(4, 1, 0, 0) == 13u && rep[6] == 38 && !rep[7] && rep[8] == (300 & 127) && rep[9] == 300 >> 7 && rep[10] == 1 && !rep[11]);
    web_audio[0] = web_audio[1] = web_audio[2] = 0;
    CHECK(act(11, 6, 2) == 0 && cell[EC_SAVE] == 1 && cell[EC_SLOT] == 2);   /* save as kit 3: waits for STOP */
    CHECK(act(12, 5, 4) == 1);                  /* another kit meanwhile: refused */
    CHECK(act(13, 1, 0) == 0);
    for (i = 0; i < 12; i++) { ask(4, i, 0, 0); ms(1000); drain(); }
    CHECK(cell[EC_RUN] == 0 && cell[EC_SAVE] == 0 && cell[EC_EDITED] == 0);
    h = eg_hits;
    act(14, 2, 6); act(14, 2, 6);
    CHECK(eg_hits == h + 1u && seq_pos[1] == 2u);
    act(15, 3, 0); CHECK(eg_hits == h + 2u && seq_pos[1] == 3u);

    /* kits: another, back to the saved one, a factory kit */
    CHECK(act(16, 5, 3) == 0 && cell[EC_SLOT] == 3 && cell[EC_P] == KIT0[3].p[0] && !cell[EC_EDITED]);
    CHECK(act(17, 5, 2) == 0 && set.kit.p[P_CUTOFF] == 99 && set.kit.cab[7].amt == -20);
    CHECK(act(18, 7, 6) == 0 && !memcmp(&set.kit, &KIT0[6], sizeof set.kit) && cell[EC_SLOT] == 2 && cell[EC_EDITED] == 1);
    CHECK(act(19, 42, 0) == 1 && act(20, 7, NKIT) == 1 && act(21, 5, NKIT) == 1);
    CHECK(act(22, 9, 19) == 0 && !memcmp(set.kit.step, KIT0[19].step, 8) && set.kit.p[P_R2] == KIT0[19].p[P_R2] && set.kit.p[P_CUTOFF] == KIT0[6].p[P_CUTOFF]);
    CHECK(act(23, 8, 8) == 0 && !memcmp(set.kit.step, KIT0[19].step, 8) && set.kit.p[P_CUTOFF] == KIT0[8].p[P_CUTOFF] &&
          set.kit.p[P_R2] == KIT0[19].p[P_R2] && !memcmp(set.kit.cab, KIT0[8].cab, sizeof set.kit.cab));

    /* every factory kit is in range, and makes a sound */
    for (i = 0; i < NKIT; i++) {
        kit_t was = KIT0[i];
        uint32_t t, loud = 0;
        kit_check(&was);
        CHECK(!memcmp(&was, &KIT0[i], sizeof was) && text_w(&FONT_M, KIT_NAME[i]) <= 240);
        act(1, 5, i); act(2, 1, 1);
        for (t = 0; t < 1500; t++) { web_render(45); if (web_out_buf[0] > 0.03f || web_out_buf[0] < -0.03f) loud++; }
        CHECK(loud > 20u);
        act(3, 1, 0); ms(300);
    }

    /* a drone never goes silent: SAVE saves it all the same once stopped */
    act(1, 5, 32); CHECK(!set.kit.p[P_EG_ON]);
    CHECK(set1(EC_P + P_RESO, 33) && act(2, 6, 32) == 0); ms(300);
    CHECK(snd_on && !save_req && !save_fail && act(3, 5, 1) == 0 && act(4, 5, 32) == 0 && set.kit.p[P_RESO] == 33);
    act(5, 5, 0); set1(EC_P + P_EG_ON, 1); ms(9000); ask(4, 1, 0, 0);

    /* the banks: a kit saved by 0.2 (alone in its blob) is still there after its neighbour 8 further on is saved */
    {
        kit_t old = KIT0[1];
        old.p[P_CUTOFF] = 42;
        blob_save(5, &old, sizeof old);
        CHECK(act(6, 5, 5) == 0 && set.kit.p[P_CUTOFF] == 42);
        CHECK(act(7, 5, 13) == 0 && set.kit.p[P_CUTOFF] == KIT0[13].p[P_CUTOFF]);
        set1(EC_P + P_CUTOFF, 43);
        CHECK(act(8, 6, 13) == 0); ms(9000); ask(4, 1, 0, 0); CHECK(!save_req);
        CHECK(act(9, 5, 5) == 0 && set.kit.p[P_CUTOFF] == 42);
        CHECK(act(10, 5, 21) == 0 && !memcmp(&set.kit, &KIT0[21], sizeof set.kit));
        CHECK(act(11, 5, 13) == 0 && set.kit.p[P_CUTOFF] == 43);
        /* 0.2's settings (the working kit, flags 0) are taken as they are */
        set.ver = 2; set.flags = 0; set.kit.p[P_CUTOFF] = 41; set.tempo = 77;
        settings_save(&set, sizeof set); memset(&set, 0, sizeof set); set_load();
        CHECK(sizeof set == 8u + sizeof(kit_t) && set.tempo == 77 && set.kit.p[P_CUTOFF] == 41 && !set.flags);
    }

    /* the speaker off: only the DAC's gain (platform.c), the rendered sound goes on; kept with the settings */
    CHECK(set1(EC_SPK, 0) && out_off && (set.flags & F_SPK_OFF) && set1(EC_SPK, 1) && !out_off);

    /* MIDI CCs: one of each range, both ends */
    dump();
    web_midi(0xB0, 74, 11); web_midi(0xB0, 14, 127); web_midi(0xB0, 15, 127); web_midi(0xB0, 16, 0); web_midi(0xB0, 85, 5);
    web_midi(0xB0, 90, 64); web_midi(0xB0, 110, 0); web_midi(0xB0, 113, 127); web_midi(0xB0, 114, 127); web_midi(0xB0, 119, 127);
    web_midi(0xB0, 80, 0); web_midi(0xB0, 81, 127); web_midi(0xB0, 82, 64); web_midi(0xB0, 102, 70); web_midi(0xB0, 109, 0);
    ms(60); drain();
    CHECK(cell[P_CUTOFF] == 11 && cell[P_V1_FREQ] == 127 && cell[P_S11_DIV] == 16 && cell[P_S12_DIV] == 1 && cell[P_GLIDE - 1] == 5 &&
          cell[P_VCA_DEC] == 64);
    CHECK(cell[P_R1] == 1 && cell[P_R4] == 16 && cell[P_R1_RT] == 3 && cell[P_V2_WAVE] == 2 && cell[P_EG_ON] == 0 && cell[P_CLKDIV] == 5 &&
          cell[P_LOGIC] == 1 && cell[EC_ST] == 70 && cell[EC_ST + 7] == 0);

    /* the effects: off in a factory kit, kept in the cables' spare bytes, told, saved; a kit of 0.4 has none */
    CHECK(act(39, 5, 2) == 0);
    web_midi(0xB0, 94, 100); web_midi(0xB0, 75, 127); web_midi(0xB0, 78, 0); web_midi(0xB0, 93, 90); ms(30); drain();
    CHECK(cell[EC_FX + X_DMIX] == 100 && cell[EC_FX + X_TIME] == 7 && cell[EC_FX + X_PING] == 0 && cell[EC_FX + X_CMIX] == 90 && vfx[X_DMIX] == 100);
    CHECK(set1(EC_FX + X_TIME, 99) && cell[EC_FX + X_TIME] == 7 && set1(EC_FX + X_FB, 127) && set1(EC_TEMPO, 120));
    for (i = 0; i < NFX; i++) {                 /* the settings share bytes: each keeps to its own bits, over its whole range */
        kit_t k = KIT0[4];
        uint32_t v, q;
        for (q = 0; q < NFX; q++) CHECK(fx_get(&k, q) == FX_DEF[q]);
        for (q = 0; q < NFX; q++) fx_put(&k, q, (int32_t)(FX_HI[q] - q % 2u));
        for (v = 0; v <= FX_HI[i]; v++) {
            fx_put(&k, i, (int32_t)v);
            for (q = 0; q < NFX; q++) CHECK(fx_get(&k, q) == (q == i ? v : FX_HI[q] - q % 2u));
        }
        for (q = 0; q < NCAB; q++) CHECK(k.cab[q].src == KIT0[4].cab[q].src && k.cab[q].dst == KIT0[4].cab[q].dst && k.cab[q].amt == KIT0[4].cab[q].amt);
        CHECK(!memcmp(k.p, KIT0[4].p, NP) && !memcmp(k.step, KIT0[4].step, 8) && k.ver == KIT_VER);
    }
    web_midi(0xB0, 91, 50); web_midi(0xB0, 12, 9); web_midi(0xB0, 13, 8); web_midi(0xB0, 92, 127); ms(30); drain();
    CHECK(vfx[X_RMIX] == 50 && cell[EC_FX + X_SIZE] == 9 && cell[EC_FX + X_DAMP] == 8 && cell[EC_FX + X_TIME] == 7 && vfx[X_DRIVE] == 31);
    CHECK(sizeof(kit_t) == 79u);                /* (0.3 and 0.4 read it, and we theirs) */
    CHECK(act(40, 5, 0) == 0 && vfx[X_DMIX] == 0 && vfx[X_CMIX] == 0 && vfx[X_DRIVE] == 0 && vfx[X_TIME] == FX_DEF[X_TIME]);
    set1(EC_P + P_VCA_ATK, 4); set1(EC_P + P_VCA_DEC, 50); set1(EC_CAB + 1, 0);
    set1(EC_FX + X_DMIX, 100); set1(EC_FX + X_FB, 127); set1(EC_FX + X_RMIX, 60); set1(EC_FX + X_SIZE, 127);
    act(42, 2, 0); ms(1500);                    /* one step: the voice is over, its echoes are not */
    CHECK(!env_vca && snd_on);
    for (i = h = 0; i < 1000; i++) { web_render(45); if (web_out_buf[0] > 0.05f || web_out_buf[1] > 0.05f) h++; }
    CHECK(h > 5u);
    CHECK(act(43, 6, 8) == 0); ms(100); ask(4, 2, 0, 0); drain();   /* SAVE hushes them, then writes */
    CHECK(cell[EC_SAVE] == 0 && !snd_on && !dl_n && !rv_n);
    CHECK(act(44, 5, 9) == 0 && vfx[X_DMIX] == 0 && act(45, 5, 8) == 0 && vfx[X_DMIX] == 100 && vfx[X_FB] == 127 && vfx[X_RMIX] == 60 && vfx[X_SIZE] == 127);
    set1(EC_FX + X_FB, 40); set1(EC_FX + X_SIZE, 60); act(46, 2, 0);
    for (i = 0; i < 12 && snd_on; i++) { ms(1000); ask(4, 3, 0, 0); drain(); }
    CHECK(i > 1u && !snd_on);                   /* and they end by themselves */
    {   /* cables to the effects: a step of SEQ 1 opens the reverb though its MIX is 0, another closes it, in silence too */
        static const uint8_t CB[3] = {1 + S_SEQ1, 1 + D_XRMIX, 64 + 63};
        set1(EC_FX + X_RMIX, 0); set1(EC_FX + X_DMIX, 0); set1(EC_ST, 127); set1(EC_ST + 1, 0);
        act(48, 2, 0); ms(300); CHECK(!rv_n && !fx_on);
        for (i = 0; i < 3u; i++) set1(EC_CAB + 21 + i, CB[i]);
        act(49, 2, 0); ms(300); CHECK(rv_n && fx_on == 1u << X_RMIX && fx_set(X_RMIX) > 115 && vfx[X_RMIX] == 0);
        set1(EC_CAB + 21, 1 + S_VCAEG); ms(2500); CHECK(!env_vca && fx_set(X_RMIX) == 0);
        set1(EC_CAB + 22, 1 + D_XDEPTH); set1(EC_CAB + 23, 0); set1(EC_CAB + 21, 1 + S_VCFEG);   /* minus: it dips, and comes back */
        act(50, 2, 0); ms(60); CHECK(fx_set(X_DEPTH) < 64); ms(9000); CHECK(fx_set(X_DEPTH) == 64 && !snd_on);
        CHECK(act(51, 6, 10) == 0); ms(100); CHECK(act(52, 5, 11) == 0 && act(53, 5, 10) == 0 && set.kit.cab[7].dst == 1 + D_XDEPTH);
    }
    {   /* a drone plays on through the effects, and SAVE still saves it */
        CHECK(act(54, 5, 32) == 0 && !set.kit.p[P_EG_ON]);
        set1(EC_FX + X_RMIX, 90); set1(EC_FX + X_CMIX, 90);
        CHECK(act(55, 6, 32) == 0); ms(300); CHECK(snd_on && !save_req && !save_fail && rv_n && ch_n);
        CHECK(act(56, 5, 0) == 0); ms(9000); ask(4, 4, 0, 0);
    }
    set1(EC_FX + X_SIZE, 60);
#define TAP(b) (web_button(b, 1), web_button(b, 0), ms(12))
    TAP(BTN_FX); CHECK(page == PG_MIX1); TAP(BTN_FX); CHECK(page == PG_MIX2); TAP(BTN_FX); CHECK(page == PG_DELAY);
    web_enc(ENC_KNOB1, -1); TAP(BTN_SEL); CHECK(vfx[X_TIME] == 5 && vfx[X_PING] == 0);
    TAP(BTN_FX); CHECK(page == PG_CHORUS);
    web_enc(ENC_KNOB1 + 3, 5); web_enc(ENC_KNOB1 + 2, 1); ms(12); CHECK(vfx[X_CMIX] == 1 && vfx[X_PING] == 0);
    TAP(BTN_FX); CHECK(page == PG_REVERB); web_enc(ENC_KNOB1, -1); ms(12); CHECK(vfx[X_SIZE] == 59);
    TAP(BTN_FX); CHECK(page == PG_DRIVE); web_enc(ENC_KNOB1, 1); web_enc(ENC_KNOB1 + 1, 1); ms(12); CHECK(vfx[X_DRIVE] == 1);
    TAP(BTN_FX); CHECK(page == PG_MIX1);
    dump();

    {   /* the morph: from kit 10 to kit 34 and back, exactly; a change on the way is the new start; a saved kit is a target too */
        kit_t a, z;
        CHECK(act(60, 5, 9) == 0); kit_read(9, &a); kit_read(33, &z); CHECK(!memcmp(&a, &set.kit, sizeof a));
        CHECK(set1(EC_MTO, 33) && mo_to == 33 && !memcmp(&a, &set.kit, sizeof a) && !set.edited);
        set1(EC_MPOS, 63); CHECK(mo_pos == 63 && set.edited && memcmp(&a, &set.kit, sizeof a));
        CHECK(set.kit.p[P_CUTOFF] == mo_mix(a.p[P_CUTOFF], z.p[P_CUTOFF], 63) && vp[P_CUTOFF] == set.kit.p[P_CUTOFF]);
        for (i = 0; i < NP; i++) if (MORPH_FLIP(i)) CHECK(set.kit.p[i] == a.p[i]);
        set1(EC_MPOS, 64); for (i = 0; i < NP; i++) if (MORPH_FLIP(i)) CHECK(set.kit.p[i] == z.p[i]);
        for (i = 0; i < 128; i++) { kit_t c; morph(33, i); c = set.kit; kit_check(&c); CHECK(!memcmp(&c, &set.kit, sizeof c)); }
        CHECK(!memcmp(&z, &set.kit, sizeof z));
        web_midi(0xB0, 9, 0); ms(30); CHECK(mo_pos == 0 && !memcmp(&a, &set.kit, sizeof a));
        set1(EC_MPOS, 90); set1(EC_P + P_CUTOFF, 45); CHECK(mo_pos == 0 && set.kit.p[P_CUTOFF] == 45); a = set.kit;
        web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_RHY); web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_PATCH);
        web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_MORPH);
        web_enc(ENC_KNOB1 + 1, 1); ms(12); CHECK(mo_pos == 1);
        web_enc(ENC_KNOB1 + 1, -1); ms(12); CHECK(mo_pos == 0 && !memcmp(&a, &set.kit, sizeof a));
        web_enc(ENC_KNOB1, 1); ms(12); CHECK(mo_to == 33+1);
        web_button(BTN_HOME, 1); web_button(BTN_HOME, 0); ms(12); CHECK(page == PG_RHY);
        set1(EC_MPOS, 127); CHECK(act(61, 5, 9) == 0 && !mo_pos && !set.edited);   /* another kit: a new start */
    }
    {   /* the oscilloscope: nothing yet, then 160 points; loud after a hit */
        uint8_t dv = 4; uint32_t lo = 127, hi = 0, m;
        set1(EC_P + P_VCA_DEC, 115); act(62, 2, 0);
        CHECK(ask(6, 20, &dv, 1) == 7); act(63, 2, 0);
        m = ask(6, 21, &dv, 1); CHECK(m == 7u + SC_N);
        for (i = 0; i < SC_N; i++) { if (rep[6 + i] < lo) lo = rep[6 + i]; if (rep[6 + i] > hi) hi = rep[6 + i]; }
        CHECK(hi > 64u && lo < 64u);
        CHECK(act(64, 5, 0) == 0); ms(4000); dump();
    }

    /* what the page holds is what the FM-1 has; no message was lost */
    for (i = 0; i < EC_N; i++) CHECK(cell[i] == ed_get(i));
    CHECK(!push_gap);

    /* not asked any more: silence, also when the panel is used; a strange frame gets no answer */
    ms(3500); drain();
    h = pushes; web_enc(ENC_KNOB1, 3); ms(100); drain();
    CHECK(pushes == h);
    { uint8_t *b = web_sx_buf(); b[0] = 0xF0; b[1] = 0x7D; b[2] = 'X'; b[3] = 'D'; b[4] = 0; b[5] = 1; b[6] = 0xF7; web_sx_in(7); }
    rep_n = 0; ms(20); drain(); CHECK(!rep_n && !sx_frame_len);

    printf(fails ? "%d FAILED\n" : "editor protocol and MIDI CCs: ok\n", fails);
    return fails != 0;
}
