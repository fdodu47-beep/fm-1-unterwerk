# Changelog

## Unreleased

- **The browser version on a phone or tablet**: dragging an encoder no longer scrolls the page. The finger turns the encoder
  all the way, not just for the first steps; everywhere else the page scrolls as before.

## 0.6 – 2026-12-29

- **Morph** (`kit_morph.h`, as in Pochwerk): one knob takes the kit to any other one (HOME, until MORPH shows; CC 9; the editor).
  Numbers slide, switches flip half way, the steps change one after the other; any other change makes the kit as it is the
  new start.
- **The editor has undo and redo, A/B, dice** for the sound, the cables and the effects, **and an oscilloscope** (`kit_scope.h`).
  It needs the firmware of the same release.
- **Pochwerk, Unterwerk and Faltwerk no longer overwrite each other's kits**: each has a place of its own in the flash
  (`store.h`). Until now they shared one. The first start takes over what this synth saved there, kits, settings and the working
  state; what the others saved stays for them. Going back to an older version, it finds the kits as they were before the
  update. A backup made with a backup page (`kit_backup.h`) before does not go into this version; kit files of the editor do.

## 0.5 – 2026-12-29

- **A logo**, on the screen at power-on with the version below it (`kit_splash.h`, 1.5 s or until something is touched; keys,
  MIDI and sound do not wait for it), in the editor, the browser version and their tab icon. `assets/logo/` has it as SVG.
- **A new name: Unterwerk**, until now FM-1 SUBHARMONICON. The screen, the USB name ("Unterwerk FM-1", was "Subharmonicon FM-1"), the editor, the browser version and the
  file names (`unterwerk-X.Y.fwsc`, was `subh-`) carry it. The kits stay: the flash format, the editor's protocol and the SMK-37's owner
  tag are the same, the editor reads kit files of either name, the browser version finds the kits it kept.
- **A USB id of its own again**, 1209:000B (was 000E), or Windows would go on showing the old name. A DAW sees a new MIDI and
  audio device once. The installer and the editor find the FM-1 under the old names and the new ones.
- **Drive, chorus, delay and reverb** after the voice (`kit_fx.h`, the same as Pochwerk's, the former FM-1 DFAM): the delay runs in the tempo of the
  sequencers or the MIDI clock, 1/32 to 1/4, PING PONG or MONO; the chorus is stereo; the reverb is Freeverb. FX again after
  MIX 2: the pages DELAY, CHORUS, REVERB and DRIVE; in the editor; CC 12, 13, 75..79, 91..95. They belong to the kit and are
  off in every factory kit and every kit saved before. 0.4 still reads a kit saved now, and plays it dry.
- **Ten more IN jacks in the patchbay**, for the effects' knobs. An older version leaves such a cable out.
- **The six oscillators take about 40 % less of the CPU's time**: a stretch without an edge is rendered without the tests for one.
  The sound is the same, bit for bit.
- **The editor speaks German and English** and shows the version of the firmware it is connected to. What the FM-1 makes of a
  setting it does not take as it was is no longer lost.
- **The editor shows how the audio does**: the CPU load of the last second, its peak, and the gaps over USB and on the
  speaker since connecting or since a reset. It comes with the reply the page asks for once a second anyway.

## 0.4 – 2026-12-28

- **No more crackles over USB audio when a sound takes much of the CPU**: the audio was rendered in one piece of 5.8 ms
  and handed to USB at the end; a render over a third of that time ran the USB buffer dry (the speaker was fine). Each
  32 frames now go out as soon as they are rendered. The sound itself is the same, bit for bit.
- **GLO, then SEL: how the audio does**, instead of the transport: the longest render in % of the time there is, and the
  gaps since SEL over USB and on the speaker (DAC). SEL again: back.

## 0.3 – 2026-12-28

- **The editor** (`web/editor.html`, `subh-editor.html` on every release): every control, the rhythms, the 2 x 4 steps, the
  patchbay and the kits on one page in Chrome or Edge, over USB. Turns on the FM-1 show on the page and the other way
  round; kits to a file and back. Without an FM-1 it runs the firmware simulated in the page (`kit_edit.h`, `subh_edit.h`).
- **MIDI CCs** for every parameter and step (14..31, 71, 74, 80..82, 85..90, 102..119; README).
- **56 more kits** (9..64): basses, polyrhythms, chords, drones, melodies, percussion, patchbay studies. All 64 can be
  saved; kits and settings saved by 0.2 stay, but 0.2 does not read a slot that this version has saved again.
- **The screen in big letters**: 32 px bold for the knobs, 24 px for the rest (Terminus Bold, `tools/subh_font.py`). The
  rhythms' lanes are on the RHYTHM page, the steps on SEQUENCER, a strip shows both sequencers on the others.
- **USB audio no longer follows the MASTER knob**: the computer always gets the full level. GLO, KNOB 4: **SPEAKER**
  OFF silences the speaker and the phones, USB plays on.
- **The computer shows "Subharmonicon FM-1"** (before: "Felucca"), with a USB id of its own, 1209:000E. A DAW sees a new
  MIDI and audio device.
- A drone (EG OFF, or a cable to the VCA) can be saved: SAVE used to wait for a silence that never came.
- **Demo sounds** in `docs/demos` (`tools/demos.py`).

## 0.2 – 2026-11-25

- **PATCHBAY** (HOME, then HOME again): up to 8 cables from 10 OUT jacks (VCO 1, 1 SUB 1, 1 SUB 2, VCO 2, 2 SUB 1,
  2 SUB 2, VCF EG, VCA EG, SEQ 1, SEQ 2) to 12 IN jacks (VCO1 PITCH, the four sub divisors, VCO2 PITCH, CUTOFF, VCA,
  RHYTHM 1..4), each with an attenuverter; cables to one IN add up. The cables belong to the kit; kits 2..8 come
  patched. Kits and settings of 0.1 are not read (the kit grew).

## 0.1 – 2026-11-25

The first FM-1 SUBHARMONICON, on the platform of FM-1 DFAM (Dinghy 0.6).

- Two VCOs (saw, square or both, PolyBLEP), each with two subharmonic oscillators at 1/1 .. 1/16; six levels into a
  4-pole ladder low pass with resonance and an envelope; attack/decay envelopes for the VCF and the VCA, EG OFF for a
  drone; glide.
- Two 4-step sequencers, each assigned to its VCO, its SUB 1 / SUB 2 divisors or any mix; SEQ OCT +-1/+-2/+-5;
  QUANTIZE off, 12-ET, 8-ET, 12-JI, 8-JI.
- Four rhythm generators (clock / 1..16) routed to SEQ 1, SEQ 2 or both, LOGIC OR / XOR; MIDI clock sync.
- The polyrhythm on the screen: four lanes of 16 pulses beside the two sequencers.
- Eight factory kits, eight save slots; identity FM-1_95Y. The browser emulator (`web/`).

---

The platform's history, from Dinghy:

Every Dinghy release. The packages and their build attestations are on the
[releases page](https://github.com/zvenson/dinghy/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_99Y (SMK-37 Pro_99Y) for release 0.Y.

## 0.6 – 2026-11-24

The basics OberVave has grown, brought over as the kit: headers you include after `platform.c` when you want them.
`dinghy.c` uses all of them, so a fork starts with an instrument that behaves like one.

- **MIDI clock sync** (`kit_clock.h`): the clock and transport are taken where they arrive (`MIDI_RT_HOOK` in
  `usb.c` and `midi_uart.c`), never when the main loop gets round to them, so a redraw cannot move a beat. The master's
  tempo is measured in rendered frames and our beat held on its quarters by OberVave 3.5.4's PI loop: 5 minutes at odd
  tempos with jitter, no drift (`tests/clock_sync_test.py`). A tick 24 times a quarter in the audio ISR, to the
  frame (`CLOCK_TICK`). SYNC AUTO (a clock that comes in leads) or INTERNAL. START / CONTINUE from the top, STOP.
- **Our own tempo and transport**: PLAY starts and stops it, tap tempo, 40..240 BPM, kept in flash.
- **MIDI basics** (`kit_midi.h`): the channel (OMNI or 1..16, in and out), pitch bend (slewed, +-2 semitones),
  the mod wheel (a vibrato in Dinghy), the sustain pedal (CC 64), volume (CC 7), all notes off (CC 120 / 123),
  program change and every other CC handed to the app.
- **FM-1 Mirror** (`kit_mirror.h`, Patrick F. Kellogg's `screen_mirror`, MIT): the screen live and big on a computer.
- **Backup** (`kit_backup.h`): settings, blobs and slots to a file and back over SysEx, OberVave's protocol with a tag
  of the firmware's own (Dinghy: `DY`).
- **VIBE LINK** (`kit_link.h`, FM-1): the FM-1 as the VIBE FM's controller, beside the sound (ON) or instead of it
  (CONTROL).
- **The GLOBAL page** in `dinghy.c` (GLO): MIDI channel, SYNC, tempo, a click on the beat, REC = tap tempo, SELECT =
  VIBE LINK. 0.5's settings (octave, channel) come over.
- Tests: `tests/scripts/basics.txt`, `tests/clock_sync_test.py`, `tests/backup_test.c` in `tests/run_tests.sh`.
- USB audio is unchanged: the FM-1 is a 16-bit stereo audio input at 44.1 or 48 kHz for any DAW or phone.

## 0.5 – 2026-11-07

- Newer FM-1s' flash chip, the UC25HQ80 (JEDEC 0xB36014), beside the Puya (0x856014): before, a firmware built on
  Dinghy saved to RAM only on them.
- CI: only the release builds are attached and attested; the `.fwsc` files reach the release again.

## 0.4 – 2026-10-23

OberVave's platform: the TRS MIDI IN, clock and transport to the app, the MIDI channel, blobs and slots, `LCD_IDLE`,
the update loader's screen, the SMK-37 (Pro, Elite, MKE-P37), the test suite, and a CI release with attestation.
The README's "Build your own", step by step.

## 0.3 – 2026-10-09

A key stops the note it started (an octave change while it was held left it hanging); host mode runs a script file
and films at a frame rate. Tested on the FM-1: install, MIDI in, USB audio at 44.1 / 48 kHz, keys, screen, the octave
in flash, and back to another firmware through the hub.

## 0.2 – 2026-10-09

The logo (the designburg signet in dark purple) and lilac as the screen's accent; the credits (based on Felucca, its
platform as SLOOP carries it).

## 0.1 – 2026-10-09

The first: a 4-voice sine on Felucca's platform, as SLOOP carries it.
