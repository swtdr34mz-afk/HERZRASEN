# HANDOFF - HERZRASEN (in the spirit of the Analog Rytm MKII)

## Stand (24.12.2026)
- SWTD Link mit Details wie ENDEGELÄNDE (`daw` im Zustand: 0 DAWLESS, 1 DAW, 2 der Host führt). Unterschied: hier beginnen kürzere Spuren mit jedem Pattern-Durchlauf neu, deshalb `Engine::hostLen` (Schritte des Patterns) und `hostPos`/`hostStep`; Durchläufe zählt `countPass` für beide Wege.
- Behoben: kürzere Spur verlor ihren ersten Schritt am Pattern-Anfang (`passBeats`: `stepIndex` springt auch mitten im Block zurück).
- Prüfung: `linkTest()` in tools/snapshot.cpp (`HZ_SEQTEST=1`). In D4WN selbst noch nicht zusammen ausprobiert.
- Vorlage für die Drum-Machines mit festem Pattern: dieselbe Reihenfolge (writeLink, hostMessage, hostNote, scheduleHost, DAWLESS | DAW, Mutes im MIDI-Drag, linkTest).

## Stand (22.12.2026): unabhängige Prüfung (Branch `standard-check`)
- Neu: `HZ_STANDARDTEST=1 HerzrasenShot x.png` prüft das echte Plugin (Start = INIT, Projekt, Stille, Fenster, Gesten, Rechtsklick, FILL, SCENE, TEMP JUMP, HISTORY). CI-Job `standard`. `HZ_PICTURE=1`: nur das Bild, ohne den langen Sequencer-Lauf.
- Behoben: siehe CHANGES unter dieser Version. Gesten über `src/Grip.h`. TEMP JUMP: `tempBack`, `autoNext` in `processBlock`.
- Offen: MIDI Config (FUNC + FX rechts) zeigt nur einen Hinweis; CC 16-23 melden dem Host aus dem Audio-Thread; Step-Tasten ohne eigene Abnutzung; SEQ-Streifen: Rechtsklick = Lane, kein Host-Menü (Absicht).

## Stand (22.12.2026)
- Sequencer-Uhr neu (`processBlock`, "THE CLOCK"): Blöcke schließen nahtlos an, DAW-Sprünge/Loops werden erkannt, Pattern-Wechsel mitten im Block (`cutAt`). `Transport::end`, `Engine::rebase`.
- Prüfung: `HZ_SEQTEST=1 ...Shot x.png` (132 Läufe: fünf Uhren, Puffer, Tempi, Kette, DAW-Loop), läuft auch im normalen Snapshot mit.

## Stand (17.12.2026, abends)

- SWTD Link um zwei Felder erweitert (swtd-common #76, gemergt): `extras` (Pattern hat Locks/Conditions/Retrigs/Noten/Micro/Slides) und `sampleIn` (Property, über die ein Host `"<note>|<datei>"` setzt; Note -1 = ausgewählter Track). HERZRASEN PR #36 schreibt/liest beides, Test im Snapshot ("swtd link").
- D4WN PR #2: bei `extras` schaltet BEAT einmal pro neuem Lock auf "PLAYS: HERZRASEN" (Locks werden hörbar); Samples aus SAMPLES: über den DRUMS-Tab ziehen (öffnet DRUMS), dann aufs angedockte Plugin – oder Rechtsklick "To <machine>".
- Andere SWTD-Drum-Machines können `extras`/`sampleIn` später übernehmen.
- Offen: Song-Reihe Startschritt; DAW-Check Side-Chain-Eingang; Doppelklick auf BEAT-Spur verlängert Pattern 1 (angeboten, nicht bestätigt).

## Stand (17.12.2026)
- 1.0.21 draußen (alles aus #26–#28), Homepage-Manual nachgezogen.
- Drag & Drop geprüft: snapshot legt eine WAV aufs HT-Pad (landet als Sample) und eine Textdatei (abgelehnt). Der D4WN-Sample-Browser zieht eine Datei als normalen Datei-Drag (performExternalDragDropOfFiles) – der echte Drag zwischen D4WN und dem eingebetteten HERZRASEN-Fenster ist hier nicht testbar (kein Bildschirm), bitte testen: kurz.
- Offen: Song-Zeile mit Start-Step; Sidechain-Eingang in echten DAWs prüfen (Discord).

## Stand (16.12.2026, später)
- Abgleich mit OS 1.74 + Elektronauts-Wunschliste gemacht. Gebaut:
  - PR #25: Page-Loop (PAGE halten), Lock-Lichter auf den Seitentasten, Szenen-Mutes (Rechtsklick Szenen-Pad), Accent als Ghost, LFO-RND-Glide.
  - PR #26 (auf #25 aufgebaut): Skalen + Fold im KEYS-Modus (Rechtsklick Pad, `padNoteFor`), Kompressor-Key = Spur (`cmpKey`, Sidechain-Duck), Pool-Sounds benennen mit Zufallsnamen (`poolName`, `randomName`, Fenster löscht sich selbst).
- PR #27 (auf #26): Stereo-Samples (`SampleData::side`, an der Stimme vorbei mit Hüllkurve), Song-Zeile mit Länge in Steps (`Song::Row::len`, "p:r:len"), LFO 1 → Micro-Timing pro Spur (`lfoMicro`, Versatz pro Step gemerkt).
- PR #28 (auf #27): Sampling vom Eingang – optionaler Sidechain-Eingang (Bus "Sidechain", aus ab Werk, Plugin bleibt Instrument), Rechtsklick Spur in SEQ → Sample the input, Länge 4–64 Steps (`sampleSteps`, `armResample(t, 1)`). Dabei Bug gefunden: Resampling klappte nur im ersten Durchlauf (inPat doppelt relativ) – behoben, Test im snapshot.
- Noch offen: Song-Zeile mit Start-Step (nur Länge ist drin). In echten DAWs prüfen, ob der Sidechain-Eingang erkannt wird (Discord fragen).
- Nächster Schritt: Homepage-Manual um alles aus #24/#25/#26 ergänzen, wenn released.

## Stand (16.12.2026) – Etappe 2, Teil 4
- Resampling (PR #19) gemergt. MIDI-Spuren sind seit 1.0.13 drin, ihre Notiz geht mit dem nächsten Release raus.
- PR #21: TRANSIENT-Slicing (Rechtsklick Spur → Slices: Grid / Transient; `findOnsets` beim Laden jedes Samples, `sliceBounds` in dsp/Engine.cpp, gespeichert als `sliceAuto`) + SAMPLE CHAINS (mehrere Dateien auf ein Pad ziehen → `makeChain`, WAV in Documents/HERZRASEN/Chains, SLC passend). Tests: engine_tests (Treffer, Slice-Grenzen), snapshot (Chain, State).
- PR #21 gemergt, Homepage-Manual (PR #160) nachgezogen.
- PR #22: MULTI MAP (PRESET-Menü; MIDI-Kanal 1-12 spielt Spur 1-12 chromatisch, `multiMap`).
- PR #23: SONG bearbeiten (FUNC + MACRO; `Song::edit` in dsp/Song.h, getestet) + Song-Zeile im OLED (S03/07).
- 16.12.: #22 als 1.0.16 draußen; Homepage-Manual um MULTI MAP + Song bearbeiten ergänzt. Trig-Bedingungen mit dem Original-Handbuch (OS 1.71) abgeglichen: alle da (%, FILL, PRE, NEI, 1ST, A:B je mit Gegenteil) plus Extras F%, >=N, <N; Panel-A:B 1:2 bis 8:8 wie die Hardware.
- Etappe 2 fertig. PR #24: Live-Recording mit Trig-Bedingungen (`recCond`, REC_CONDS in PluginProcessor.h; FILL gehalten → FILL), Test im snapshot.
- Nächster Schritt: nach dem Release Homepage-Manual um LIVE REC: CONDITIONS ergänzen; dann nachfragen.

## Stand (15.12.2026) – Etappe 2
- SONG MODE: PR #17 gemergt (Listen-Taste nimmt Song auf, Klick an/aus, FUNC = neu; Logik dsp/Song.h, Tests in engine_tests). Chain-Fix: gleiche Patterns hintereinander.
- MIDI-SPUREN + RESAMPLING: PR #19 (Resampling: SEQ → Rechtsklick Spur → Resample, nächster Durchlauf der Summe wird WAV in Documents/HERZRASEN/Resampled + Sample der Spur, Test in tools/snapshot.cpp; MIDI: Rechtsklick auf Spur in SEQ/SOUND → MIDI out Off / MIDI only / MIDI + Sound, Kanal, Grundton; Engine `midiOut`, Processor Note-on/off, Plugin hat MIDI-Ausgang).
- tools/manual.py auf SEQ/SOUND-Namen gebracht (vorher hätte ein Neu-Erzeugen die alten Namen zurückgeholt).
- Noch offen Etappe 2: Sample-Chains, Multi-Map, Slicing nach Transienten, fehlende Trig-Bedingungen prüfen, P-Lock als Sound prüfen (Sound-Locks gibt es schon), Song-Zeile im OLED + Song bearbeiten. Homepage-Manual (content.py) um SONG und MIDI TRACKS ergänzen.
- Nächster Schritt: Sample-Chains auf neuem Branch von main (nach Merge von #19).

## Stand (14.12.2026)
- **1.0.8 draußen** (5 Dateien, Discord-Post gesendet). Seit 1.0.1:
  - 1.0.2 Tap Tempo geht in der DAW (eigenes Tempo `ownTempo`, FUNC+TAP folgt wieder der DAW).
  - 1.0.3 EDIT-Ansicht im LCD-Look mit den Segment-Reglern von PROBLEM 6 (src/ui/Edit.cpp).
  - 1.0.4 FUNC lange halten = halten statt einrasten.
  - 1.0.7 Rand-Klick auf Step 1 löste Step 2 aus: hitTest für Steps und Pads, snapshot prüft Randpunkte.
  - 1.0.8 Mutes/Solos im Projekt gespeichert, MUTE- und SOLO-Tasten links neben den Pads, REPEAT+Pad = Solo im MUTE-Modus.
- **PR #14** (offen): SAVE-PRESET-Fenster schloss nach SAVE/Cancel nicht (AlertWindow nie versteckt). Geht als 1.0.9.
- Ansichtsknöpfe noch PANEL | STUDIO | EDIT: laut neuer Regel PANEL | SOUND | SEQ, noch nicht umgestellt.
- Mac-Runner sind oft stundenlang belegt (Sammel-Updates in vielen Repos); Fallback: build.yml per workflow_dispatch mit mac_runner=macos-15-intel, only_mac=true, release_tag=vX.

## Stand (12.12.2026)
- **1.0.0 ist draußen** (alle Plattformen), Homepage-Karte + Manual live (Homepage-PR #107), Discord-Post im vst-Kanal gesendet. Default-Branch = `main`.
- Panne: zuerst ging v0.0.0 raus (Platzhalter-VERSION). Fix: PR #2 (auto-release überspringt 0.0.0). **Release v0.0.0 muss von Hand im GitHub-UI löschen** (Proxy darf das nicht). Denselben Workflow-Fix in andere neue Repos (HOLYMOLY, SAUNA, DOPPELKOPF, BA-55-VST, DROHNE …) per Freitags-Sammelupdate.
- **1.0.1 draußen** (12.12.): eigene Machine- und Tastennamen (STEP/SYNTH/SAMPLE/FILTER, KEYS/SCENE/MACRO/QUICK/REPEAT), kein „MKII“ mehr, neutrale Texte; Homepage-Manual angepasst (Homepage-PR #111). Neue Namen künftig nie 1:1 vom Original übernehmen.
- Letzter Fix vor 1.0: LFO-2-Ziel-Text las über eine Tabelle hinaus (pluginval-Absturz), Test in engine_tests.
- Engine: 12 Spuren / 8 Stimmen (SPLIT 12), 33 Machines, Sample-Ebene + 2. Sample, Slicing, SRR, Base-Width-Filter, 2 LFOs (LFO 2 auch auf andere Spuren), FX-Spur, Gehörschutz, keine Rechenlast im Leerlauf (12 s nach dem letzten Ton ruhen auch die FX).
- Sequencer: 64 Steps, Länge/Tempo pro Spur, P-Locks, trigless Locks, Bedingungen inkl. FIL% / >=N / <N, Retrigs, Micro-Timing, Euklid, 128 Patterns, Chains, Sound-Pool + Sound-Locks.
- Panel (src/ui/Panel.cpp): Rytm-Layout, Cyan-Pads (renderLitPad), lila Steps, Pixel-OLED (128x64, gecacht), Encoder A-H mit Seiten, gehaltener Step per Rechtsklick/Langdruck, FUNC rastet ein (oder Shift), Scenes/Perf, Control All (Ctrl/Cmd beim Drehen), Kit speichern/neu laden.
- Tests: tests/engine_tests.cpp (1396 Checks); tools/snapshot.cpp prüft Überlappungen, State-Roundtrip, Öffnen/Schließen.
- Manual/Tooltips: tools/manual.py -> src/ManualText.h, src/TipsText.h; Homepage-Manual in tools/manuals/content.py (M['herzrasen']).

## Offene Punkte (Update 1.1, nächste Woche)
- 11.12. abends eingebaut: Analog-Teil (AGE), STUDIO-Ansicht, KIT MORPH, MUTATE, Kit-Dateien, Undo, Tastatur, CC 16-23, MIDI-Drag, WAV-Drop, Lock-Malen, neues Panel. Bridged-T drin (BD/XT T-BRIDGE). Noch offen: Resampling, Sample-Chains, MIDI-Spuren.
- Manual-Abgleich 11.12.: Slide, Trig Mute, Swing-Trigs, Step-Rec, Fixed Velocity, Click, Quantize sind drin. Fehlt noch: Song-Modus, Sampling vom Eingang, Sound-Browser/Manager mit Umbenennen, Step-Rec per MIDI, Homepage-Manual (content.py) um diese Punkte ergänzen.
- MIDI-Spuren, Multi-Map, internes Resampling, Sample-Chains, Song-Modus (Edit Song zeigt "next update"), Live-Recording von Trig-Bedingungen.
- Transient-Auto-Chop (Slicing ist jetzt nur Raster).
- Section Zoom: keine Sektionen (Panel ist ein Instrument); ggf. später.

## Nächster Schritt
- Update 1.1 (offene Punkte oben), wie immer per PR mit Notizen unter ## Unreleased.
