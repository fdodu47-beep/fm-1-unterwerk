# Unterwerk für den FM-1

**▶ [Unterwerk im Browser spielen](https://doeklong.de/assets/projekte/fm-1/unterwerk.html)** (ohne FM-1, ohne Installation) ·
**[Video ansehen](https://www.youtube.com/watch?v=E0xhIRNR4S4)** (1:27, Pochwerk, Unterwerk und Faltwerk) ·
[Alle drei Synths auf doeklong.de](https://doeklong.de/fm-1/)

*English:* [play Unterwerk in your browser](https://doeklong.de/assets/projekte/fm-1/unterwerk.html) ·
[watch the video](https://www.youtube.com/watch?v=E0xhIRNR4S4) · [about all three synths](https://doeklong.de/en/fm-1/)

**Eine alternative Firmware für den M-VAVE FM-1 nach dem Vorbild des Moog Subharmonicon:** zwei Oszillatoren mit je zwei
subharmonischen Oszillatoren (Untertonreihe), zwei 4-Step-Sequencer und vier Rhythmusgeneratoren, die als
Polyrhythmus gegeneinander laufen – auf dem Panel des FM-1, synchron zu MIDI-Clock und im Browser spielbar.

> Bis Version 0.4 hieß dieses Projekt „FM-1 SUBHARMONICON“. Gespeicherte Kits und Kit-Dateien bleiben gültig.
>
> Inoffiziell. Nicht verbunden mit, unterstützt oder freigegeben von Moog Music oder M-VAVE. „Subharmonicon“ und „Moog“
> sind Marken von Moog Music, „M-VAVE“ und „FM-1“ die ihrer Inhaber. Firmware-Installation auf eigenes Risiko.

<p align="center">
  <img src="docs/unterwerk-screen-vco1.png" width="240" alt="Seite VCO 1">
  <img src="docs/unterwerk-screen-seq.png" width="240" alt="Seite SEQUENCER">
  <img src="docs/unterwerk-screen-rhythm.png" width="240" alt="Seite RHYTHM">
  <img src="docs/unterwerk-screen-patchbay.png" width="240" alt="Seite PATCHBAY">
</p>

**Neu in 0.6:** Pochwerk, Unterwerk und Faltwerk überschreiben sich die Kits nicht mehr, sobald alle drei aktualisiert sind
(vorhandene Kits übernimmt der erste Start) · Morph von einem Kit zum anderen · Editor mit Rückgängig, A/B-Vergleich, Würfel und
Oszilloskop. Editor und Firmware aus demselben Release benutzen.

**Neu in 0.5:** neuer Name „Unterwerk“ (in der DAW einmal neu auswählen, Kits bleiben gültig) · Logo beim Einschalten ·
Drive, Chorus, Delay und Reverb, auch über die Patchbay · Editor deutsch und englisch, mit Lastanzeige.

**Neu in 0.4:** keine Knackser mehr über USB-Audio · GLO, dann SEL zeigt die Rechenlast und Audio-Aussetzer.

**Neu in 0.3:** [Editor am PC](#am-pc-bearbeiten) über USB · [MIDI-CCs](#midi-ccs) für jeden Regler · 64 Presets · große Schrift auf dem
Display · Lautsprecher getrennt von der USB-Lautstärke · [Demo-Sounds](#demo-sounds) zum Anhören. Einzelheiten im
[CHANGELOG](CHANGELOG.md).

Schwesterprojekt von [Pochwerk](https://github.com/fdodu47-beep/fm-1-pochwerk), gebaut auf derselben Grundlage:
[Dinghy](https://github.com/zvenson/dinghy) (zvenson) mit der Plattform von
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) in der Form von
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89).

## Demo-Sounds

Aufgenommen aus der Firmware selbst (im Simulator, `python3 tools/demos.py`), je ein Werks-Preset, in Stereo und
mit den eigenen Effekten; unterwegs werden nur ein paar Regler gedreht oder Noten gehalten.

| Datei | Kit | Was man hört |
| --- | --- | --- |
| [01-undertones.mp3](docs/demos/01-undertones.mp3) | 1 | Das Start-Preset: zwei Sequencer im 3:1-Rhythmus, sechs Stimmen aus der Untertonreihe; erst trocken, dann kommen Delay und Hall dazu |
| [02-acid-under.mp3](docs/demos/02-acid-under.mp3) | 10 | Basslinie mit Subharmonischen, das Filter öffnet und schließt sich; Drive und Delay |
| [03-five-four.mp3](docs/demos/03-five-four.mp3) | 18 | Fünf gegen vier in a-Moll, mit Chorus, Delay und Hall |
| [04-gamelan.mp3](docs/demos/04-gamelan.mp3) | 22 | Vier Rhythmen in reiner Stimmung, mit Delay und Hall |
| [05-dub-chord.mp3](docs/demos/05-dub-chord.mp3) | 32 | Ein Mollakkord nur aus Subharmonischen, Sequencer 2 bewegt den Cutoff; langes Delay und Hall |
| [06-string-bed.mp3](docs/demos/06-string-bed.mp3) | 29 | Langsame Flächen mit weichem Einsatz, Chorus und Hall |
| [07-sub-choir.mp3](docs/demos/07-sub-choir.mp3) | 34 | Drone (EG aus): die Sequencer verschieben die Teiler, die Akkorde wandern; Chorus und Hall |
| [08-harp.mp3](docs/demos/08-harp.mp3) | 41 | Gezupfte Melodie, mit gehaltenen Noten transponiert; Delay und Hall |
| [09-self-builder.mp3](docs/demos/09-self-builder.mp3) | 57 | Die Sequencer bauen über die Patchbay ihre eigenen Rhythmen um; Delay und Hall |
| [10-chaos-theory.mp3](docs/demos/10-chaos-theory.mp3) | 64 | XOR-Logik und fünf Kabel, wiederholt sich kaum; Drive, Delay und Hall |
| [11-effects-tour.mp3](docs/demos/11-effects-tour.mp3) | 28 | Derselbe Klang trocken, mit Drive, Chorus, Delay, Hall, am Ende mit allen vier |

## Die Klangerzeugung

| Block | Was es tut |
| --- | --- |
| **VCO 1 / VCO 2** | Sägezahn, Rechteck oder beides (bandbegrenzt). Je zwei **Subharmonische**: die Frequenz des VCO geteilt durch 1–16. Aus zwei Oszillatoren werden sechs Stimmen. |
| **Mixer** | Sechs Pegel (MIX 1: VCO 1 mit Subs, MIX 2: VCO 2 mit Subs), weit aufgedreht sättigen sie das Filter. |
| **VCF** | 4-Pol-Ladder-Tiefpass mit Resonanz und bipolarer Hüllkurvenmenge, dazu GLIDE für die Sequencer-Tonhöhe. |
| **EG** | Attack/Decay für VCF und VCA (3 ms bis 6 s). EG aus = Drone: der VCA bleibt offen. |
| **2 Sequencer** | Je 4 Schritte. SEQ ASSIGN legt fest, was ein Sequencer spielt: die Tonhöhe seines VCO (die Subs folgen), den Teiler von SUB 1 und/oder SUB 2 – oder alles. SEQ OCT ±1/±2/±5 Oktaven. |
| **QUANTIZE** | Aus, 12-ET (chromatisch), 8-ET (diatonisch), 12-JI (chromatisch, reine Stimmung), 8-JI (diatonisch, rein). |
| **Patchbay** | Bis zu 8 Kabel von einem der 10 Ausgänge (VCO 1, 1 SUB 1, 1 SUB 2, VCO 2, 2 SUB 1, 2 SUB 2, VCF EG, VCA EG, SEQ 1, SEQ 2) auf einen der 12 Eingänge der Stimme (VCO1 PITCH, 1 SUB 1, 1 SUB 2, VCO2 PITCH, 2 SUB 1, 2 SUB 2, CUTOFF, VCA, RHYTHM 1–4) oder der 10 der Effekte (DLY FB, TONE, MIX; CHO RATE, DEPTH, MIX; REV SIZE, DAMP, MIX; DRIVE), je mit Abschwächer/Invertierer (−64…+63). Kabel auf denselben Eingang addieren sich; die Kabel gehören zum Kit. |
| **Effekte** | DRIVE (Bandsättigung), Stereo-CHORUS, DELAY im Tempo und REVERB hinter der Stimme, in dieser Reihenfolge. |
| **4 Rhythmen** | Jeder teilt den Takt durch 1–16 und treibt SEQ 1, SEQ 2, beide oder nichts. Ein Sequencer macht einen Schritt, wenn einer seiner Rhythmen feuert (LOGIC OR) oder eine ungerade Anzahl (XOR). Jeder Schritt löst die Hüllkurven aus. |

## Bedienung

| Bedienelement | Funktion |
| --- | --- |
| **EDIT · LFO** | Seiten VCO 1 · VCO 2 |
| **FX** (mehrmals) | Seiten MIX 1 · MIX 2 · DELAY · CHORUS · REVERB · DRIVE |
| **ENV · ARP** | Seiten VCF · EG |
| **HOME** | Seite RHYTHM, noch einmal: PATCHBAY, MORPH |
| **SEQ** | Seite SEQUENCER |
| **GLO** | MIDI-Kanal, SYNC AUTO/INTERNAL, Tempo (REC = Tap-Tempo), SPEAKER ON/OFF; SEL zeigt die Rechenlast und Audio-Aussetzer (USB, DAC) |
| **ALGORITHM** | Blättert durch die Seiten |
| **KNOB 1–4** | Die vier Regler der Seite |
| **SEL** | Schalter der Seite: Welle (VCO-Seiten), EG an/aus (EG), Ziel des gewählten Rhythmus (RHYTHM), PING PONG/MONO (DELAY) |
| **SELECT** | Schritt zum Bearbeiten (RHYTHM: der Rhythmus, dessen Ziel SEL ändert) |
| **PLAY · REC** | RUN/STOP · ADVANCE (beide Sequencer einen Schritt) |
| **PRESETS · SAVE** | Kit 1–64 (schnell gedreht springt es) · Kit speichern (im Stopp sofort, sonst beim nächsten Stopp) |
| **OCT− / OCT+** | Oktave der Spieltasten |
| **MASTER** | Lautstärke von Lautsprecher und Kopfhörer; USB-Audio läuft immer mit vollem Pegel |

| Seite | K1 | K2 | K3 | K4 | SEL |
| --- | --- | --- | --- | --- | --- |
| VCO 1 | VCO 1 FREQ | SUB 1 DIV | SUB 2 DIV | SEQ 1 ASSIGN | Welle |
| VCO 2 | VCO 2 FREQ | SUB 1 DIV | SUB 2 DIV | SEQ 2 ASSIGN | Welle |
| MIX 1 | VCO 1 LEVEL | SUB 1 LEVEL | SUB 2 LEVEL | QUANTIZE | – |
| MIX 2 | VCO 2 LEVEL | SUB 1 LEVEL | SUB 2 LEVEL | SEQ OCT | – |
| VCF | CUTOFF | RESONANCE | VCF EG AMT | GLIDE | – |
| EG | VCF ATTACK | VCF DECAY | VCA ATTACK | VCA DECAY | EG an / Drone |
| RHYTHM | RHYTHM 1 | RHYTHM 2 | RHYTHM 3 | RHYTHM 4 | Ziel des gewählten Rhythmus |
| SEQUENCER | TEMPO | STEP (Wert) | CLOCK (1/32 … 1/4) | LOGIC OR/XOR | – |
| GLOBAL | MIDI-Kanal | SYNC | TEMPO | SPEAKER | – |
| DELAY | TIME (1/32 … 1/4) | FEEDBACK | TONE | MIX (0 = aus) | PING PONG / MONO |
| CHORUS | RATE | DEPTH | MIX (0 = aus) | – | – |
| REVERB | SIZE | DAMPING | MIX (0 = aus) | – | – |
| DRIVE | DRIVE (0 = aus, bis +31 dB) | – | – | – | – |
| MORPH | Ziel-Kit | MORPH | – | – | – |
| PATCHBAY | Ausgang | Eingang | Menge ± | Kabel 1–8 | Kabel ziehen |

**Morph** (HOME, bis MORPH erscheint): K1 wählt ein Ziel-Kit, K2 führt das aktuelle Kit stufenlos dorthin. Zahlen gleiten,
Schalter springen in der Mitte, die Schritte wechseln einer nach dem anderen. Wer unterwegs einen anderen Regler dreht, macht
den Stand zum neuen Ausgangspunkt. SAVE speichert, was gerade zu hören ist.

**Effekte:** Das Delay läuft im Tempo des Sequencers oder der MIDI-Clock (T = Triole, Punkt = punktiert), der Hall ist
Freeverb. Chorus, Delay und Hall sind nach dem Vorbild von [MES](https://github.com/fdodu47-beep/MES-ESP32). Die
Einstellungen gehören zum Kit und sind in allen Werks-Kits aus: MIX aufdrehen. Zeiten, die länger als der Speicher wären
(1,49 s, bei PING PONG 0,74 s), werden halbiert. SAVE blendet Echo und Hall aus, sobald der Sequencer steht. Eine
Firmware vor 0.5 liest die Kits weiter, spielt sie aber ohne Effekte.

**Die Patchbay** zeigt oben die Ausgänge (blau = VCO 1 und SEQ 1, orange = VCO 2 und SEQ 2, weiß = Hüllkurven),
unten die Eingänge, dazwischen die Kabel; das bearbeitete Kabel ist blau, seine Buchsen sind weiß umrandet, und es steht groß darunter. Die
Ausgänge laufen mit ~5,5 kHz, die Oszillatoren modulieren also bis in den Audiobereich. Ein volles Kabel bewegt eine
Tonhöhe um ±48 Halbtöne, einen Teiler (Sub oder Rhythmus) um ±15, den Cutoff um ±72 Halbtöne; ein Kabel auf VCA hält
den VCA offen. Ideen, wie auf dem Original:

- **SEQ 1 → RHYTHM 3:** die Schritte von Sequencer 1 verändern einen Rhythmus – Rhythmen, die sich selbst umbauen
- **2 SUB 2 → CUTOFF:** ein tiefer Unterton öffnet das Filter im eigenen Takt
- **VCF EG → 2 SUB 1:** der Teiler springt mit jeder Hüllkurve
- **1 SUB 2 → VCO2 PITCH** (wenig): eine Untertonschwingung als Vibrato bzw. FM
- **SEQ 1 → REV MIX** (REVERB MIX auf 0): nur die hohen Schritte bekommen Hall
- **VCF EG → CHO DEPTH:** der Chorus schlägt mit jedem Trigger aus

Die Rhythmusbahnen auf der Seite RHYTHM zeigen die eingestellten Teiler, nicht die per Kabel verschobenen.

| Tasten | Funktion |
| --- | --- |
| weiße Tasten **F3 … F4** | Schritte 1·1–1·4 (Sequencer 1) und 2·1–2·4 (Sequencer 2): zum Bearbeiten wählen, im Stopp anspielen |
| **F#3 · G#3 · A#3** | TRIGGER · ADVANCE · RESET |
| **C#4 · D#4** | Zufällige Schritte für Sequencer 1 · Sequencer 2 |
| **F#4 … G5** | Transponieren und anspielen (C5 = unverändert); gehalten transponieren sie die laufende Sequenz |

**Der Bildschirm** zeigt pro Seite vier Regler in großer Schrift, darunter den Schalter der Seite oder den Namen des
Kits. Der Streifen am unteren Rand zeigt auf fast jeder Seite, wo die zwei Sequencer stehen (blau = SEQ 1, orange =
SEQ 2). Auf RHYTHM liegen darüber vier Bahnen mit 16 Clock-Pulsen: eine Marke, wo ein Rhythmus feuert (weiß = beide
Sequencer, grau = nirgends), der aktuelle Puls ist heller. Auf SEQUENCER stehen dort die 2 × 4 Schritte.

**MIDI (USB und TRS):** Noten transponieren um 60 herum und lösen die Hüllkurven aus; Pitch Bend, CC 7; eine
MIDI-Clock (START/STOP) fährt Rhythmen und Sequencer.

### MIDI-CCs

Teiler und Schalter teilen 0–127 gleichmäßig unter ihren Stellungen auf.

| CC | | CC | | CC | |
| --- | --- | --- | --- | --- | --- |
| 14 | VCO 1 FREQ | 27 | 2 SUB 1 LEVEL | 111 | RHYTHM 2 |
| 15 | 1 SUB 1 DIV | 28 | 2 SUB 2 LEVEL | 112 | RHYTHM 3 |
| 16 | 1 SUB 2 DIV | 29 | SEQ OCT | 113 | RHYTHM 4 |
| 17 | SEQ 1 ASSIGN | 30, 74 | CUTOFF | 114 | R1 ROUTE |
| 18 | VCO 2 FREQ | 31, 71 | RESONANCE | 115 | R2 ROUTE |
| 19 | 2 SUB 1 DIV | 85 | VCF EG AMT | 116 | R3 ROUTE |
| 20 | 2 SUB 2 DIV | 86 | GLIDE | 117 | R4 ROUTE |
| 21 | SEQ 2 ASSIGN | 87 | VCF ATTACK | 118 | VCO 1 WAVE |
| 22 | VCO 1 LEVEL | 88 | VCF DECAY | 119 | VCO 2 WAVE |
| 23 | 1 SUB 1 LEVEL | 89 | VCA ATTACK | 80 | EG |
| 24 | 1 SUB 2 LEVEL | 90 | VCA DECAY | 81 | CLOCK |
| 25 | QUANTIZE | 110 | RHYTHM 1 | 82 | LOGIC |
| 26 | VCO 2 LEVEL | | | | |

102–105 sind die Schritte von Sequencer 1, 106–109 die von Sequencer 2 (64 = 0).

Effekte: 75 DELAY TIME, 76 FEEDBACK, 77 TONE, 78 PING PONG, 94 DELAY MIX; 79 CHORUS RATE, 95 DEPTH, 93 CHORUS MIX;
12 REVERB SIZE, 13 DAMPING, 91 REVERB MIX; 92 DRIVE. 9 MORPH.

### Kits

**Kits:** 1 UNDERTONES · 2 POLY 3:4 · 3 SUB BASS · 4 CATHEDRAL · 5 RHYTHMICON · 6 JUST DRONE · 7 8-JI ARP ·
8 XOR MACHINE · 9 DEEP BASS · 10 ACID UNDER · 11 OCTAVER · 12 DUB ROOT · 13 MOTORIK · 14 RUBBER SUB · 15 SQUARE WALK ·
16 GROWLER · 17 THREE TWO · 18 FIVE FOUR · 19 SEVEN EIGHT · 20 FOUR AGAINST · 21 EUCLID · 22 GAMELAN · 23 CLOCKWORK ·
24 SHIFTING · 25 MINOR STAB · 26 ORGAN · 27 BRASS CHOIR · 28 HOUSE STAB · 29 STRING BED · 30 SWELL · 31 CHORALE ·
32 DUB CHORD · 33 DARK DRONE · 34 SUB CHOIR · 35 HARMONIUM · 36 BREATHING · 37 BEATING · 38 OVERCAST · 39 SPECTRAL ·
40 ENGINE ROOM · 41 HARP · 42 MUSIC BOX · 43 PLUCKED · 44 KOTO · 45 GLASS BELL · 46 LEAD LINE · 47 FLUTE PIPE ·
48 CANON · 49 LOG DRUM · 50 KICK PULSE · 51 TIN PERC · 52 ZAPPER · 53 BUBBLES · 54 RATCHET · 55 SIREN ·
56 BROKEN RADIO · 57 SELF BUILDER · 58 DIVISOR DANCE · 59 ENVELOPE STAIRS · 60 UNDERTONE FM · 61 FILTER VOICE ·
62 FEEDBACK LOOP · 63 SLOW ORBIT · 64 CHAOS THEORY.

Ein gespeichertes Kit ersetzt das Werks-Kit auf seinem Platz; mit Version 0.2 gespeicherte Kits 1–8 bleiben erhalten.
Nach einem erneuten Speichern auf einem Platz liest 0.2 diesen Platz (und die Plätze 8, 16 … weiter) nicht mehr. Der
Arbeitsstand wird 2 s nach der letzten Änderung gesichert, sobald der Sequencer steht und nichts klingt. Ein Drone
verklingt nie: dort sichert SAVE im Stopp sofort, mit einer kurzen Tonlücke.

**Beim Wechsel der Firmware** behalten Pochwerk, Unterwerk und Faltwerk ihre Kits: Jeder Synth hat seinen eigenen Platz im
Flash. Bis Pochwerk 0.6, Unterwerk 0.5 und Faltwerk 0.4 teilten sie sich einen. Was dort von Unterwerk liegt, übernimmt die
neue Version beim ersten Start; die Kits der anderen bleiben für diese liegen. Damit nichts mehr überschrieben wird, alle drei
aktualisieren. Eine ältere Version sieht Kits nicht, die danach gespeichert wurden. Andere FM-1-Firmwares und die
Original-Firmware können den Platz überschreiben: eigene Kits vorher im Editor als Datei sichern.

## Am PC bearbeiten

![Der Editor: Regler, Rhythmen, Sequencer, Patchbay und Kits auf einer Seite](docs/web-editor.png)

`unterwerk-editor.html` (an jedem Release, oder `sh web/build.sh`) in Chrome oder Edge am Computer öffnen, den FM-1 per USB
anschließen, **FM-1 verbinden** drücken und dem Browser MIDI erlauben. Alle Regler, die Rhythmen, die 2 × 4 Schritte, die
Patchbay und die Kits liegen auf einer Seite; was am FM-1 gedreht wird, erscheint dort, und umgekehrt. Kits lassen sich
als Datei sichern und wieder laden. Oben stehen Rechenlast, Spitze und
Audio-Aussetzer des FM-1, daneben die Version der Firmware; rechts lässt sich die Seite auf Englisch umstellen. **Ohne FM-1 ausprobieren** startet dieselbe Firmware simuliert in der Seite.

**Werkzeuge im Editor:** Rückgängig und Wiederholen (Strg+Z, Strg+Umschalt+Z), A/B-Vergleich zweier Fassungen, Würfel für
Klang, Kabel und Effekte in drei Stärken (VCO-Tonhöhen im passenden Intervall), Morph und ein Oszilloskop. Editor und Firmware aus demselben
Release benutzen.

Braucht Firmware 0.3 oder neuer. Unter Windows kann oft nur ein Programm den FM-1 per MIDI benutzen: DAW und
FM-1 Mirror schließen, wenn die Seite ihn nicht erreicht. Der Computer zeigt das Gerät als „Unterwerk FM-1“.

## Im Browser ausprobieren

![Der Browser-Emulator: Panel mit Bildschirm, Encodern, Knöpfen und Tasten](docs/web-emulator.png)

```sh
sh web/build.sh            # -> build/web/index.html, eine einzige Datei: im Browser öffnen
```

Braucht nur `clang` mit WebAssembly-Ziel und `wasm-ld`. Der GitHub-Workflow baut die Seite mit (`unterwerk-web.html`).

## Installieren

Das Paket `unterwerk.fwsc` (aus einem Release, dem Entwurf „dev-build“ eines manuellen Workflow-Laufs oder selbst gebaut):

```sh
pip3 install mido python-rtmidi
python3 tools/fm1_install.py unterwerk.fwsc
```

Zurück mit dem [FM-1 Firmware Hub](https://thefirmwarehub.com). **Notausgang:** OCT− beim Einschalten gedrückt
halten startet den USB-Rescue.

## Bauen

Wie Pochwerk: `./build.sh` mit JieLis Toolchain und drei Dateien des AC79-SDK (siehe `tools/get_toolchain.sh`), oder
der GitHub-Workflow (`.github/workflows/release.yml`). Ohne FM-1: `tests/run_host.sh tests/scripts/unterwerk.txt` (Klang als
WAV, Bildschirm als PNG). Tabellen neu: `python3 tools/unterwerk_tables.py`.

| Datei | Inhalt |
| --- | --- |
| `firmware/src/unterwerk.c` | Die ganze Firmware: Klang, Rhythmen, Sequencer, Panel, Bildschirm |
| `firmware/src/unterwerk_tables.h` | Frequenz-, Filter-, Hüllkurven- und JI-Tabellen (aus `tools/unterwerk_tables.py`) |
| `web/` | Der Browser-Emulator (`index.html`) und der Editor (`editor.html`) |
| `firmware/src/kit_fx.h` | Die Effekte: Drive, Chorus, Delay, Reverb |
| `firmware/src/kit_morph.h`, `kit_scope.h` | Der Morph, das Oszilloskop des Editors |
| `firmware/src/unterwerk_edit.h`, `kit_edit.h` | Was der Editor sieht und setzt, die MIDI-CCs; sein SysEx-Protokoll |
| `tools/demos.py`, `docs/demos/` | Die Demo-Sounds und wie sie entstehen |
| `tools/unterwerk_font.py` | Die große Schrift (Terminus Bold) |
| `firmware/src/platform.c`, `kit_*.h`, `hal/` | Die Plattform aus Dinghy/Felucca/SLOOP |

Paket-Identität `FM-1_95N`. Vor einer Aufnahme in den Firmware Hub prüfen, dass `95N` dort frei ist.
M-UPGRADE nimmt keine Datei an, deren Nummer schon auf dem Gerät läuft. Testbuilds aus dem Workflow bekommen deshalb
reihum 957 bis 959 (`--test-build`), lokale Builds ohne Angabe bleiben bei 950.

## Lizenz

GPL-3.0-only. Herkunft und Rechte der Teile: [LICENSING.md](LICENSING.md).
