# HANDOFF - HERZRASEN (in the spirit of the Analog Rytm MKII)

## Stand (11.12.2026)
- PR #1 "HERZRASEN 1.0" (Branch `etappe-1-engine` -> `main`), Label `hold`: geht raus, sobald Tom "raus" sagt (Label entfernen -> automerge -> auto-release 1.0.0 dank `[major]`).
- Default-Branch des Repos steht noch auf `etappe-1-engine` (Proxy darf Einstellungen nicht ändern): Tom stellt in GitHub Settings > Default branch auf `main` um.
- Homepage: Branch `herzrasen` im Repo swtdr34mz-afk.github.io (Karte, Manual, Manual-Übersicht). Nach dem Release nach main mergen.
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
- 11.12. spät: Homepage-Branch herzrasen hat das neue Manual + neue Bilder (d4328c2). Tom stellt Default-Branch auf main, dann hold weg -> Release 1.0.0, danach Homepage-Branch mergen.
Tom testet den Windows-Build aus PR #1, sagt "raus" -> Label hold entfernen, Homepage-Branch mergen.
