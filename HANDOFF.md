# HANDOFF - HERZRASEN (in the spirit of the Analog Rytm MKII)

## Stand (11.12.2026, Etappe 1 von 3)
- Branch `etappe-1-engine`: Engine ohne JUCE in `dsp/` (Params, Machines, Engine), Tests (1387 Checks, auch mit ASan/UBSan), Demo-Renderer.
- 12 Spuren / 8 Stimmen (RS/CP, MT/HT, CH/OH, CY/CB teilen sich je eine), 33 Machines + DISABLE, Sample-Ebene (16 eigene, generierte Samples, Slots 17-127 für User-WAVs), Overdrive, 7 Filtertypen mit ADSR, Amp ATK/HLD/DEC, LFO pro Spur (7 Wellen, 5 Modi, Fade), FX-Spur (Delay, Reverb, Distortion, Kompressor, FX-LFO), Gehörschutz (NaN-Reset, DC-Block, Limiter -3 dBFS), keine Rechenlast ohne Klang.
- Sequencer: 64 Steps, Länge/Tempo pro Spur, P-Locks (16 pro Step), trigless Locks, alle Trig-Bedingungen, Retrigs mit Velocity-Kurve, Micro-Timing, Accent, Swing, Fill.
- Kick, Snare, Clap nach Referenz-Aufnahmen abgeglichen (Pitch-Verlauf, Abklingzeit, Spektralschwerpunkt). Referenzen liegen NICHT im Repo.
- Pegel aller Machines per MACH_GAIN angeglichen (BD ~-4 dB, Hats ~-10 dB).

- Community-Extras schon drin: 2. LFO pro Spur (TRK = Zielspur, kann LFO 1 modulieren), Base-Width HP/LP (PRE/POST), Sample-Rate-Reduktion, 2. Sample pro Spur, G_VOICES = SPLIT (12 Stimmen statt 8).

## Offene Punkte (alle von Tom am 11.12.2026 gewählt)
- Etappe 2 Community: Slicing/Auto-Chop, internes Resampling, Sample-Chains, mehr Trig-Bedingungen (+ live einspielen), P-Lock-Step als Sound speichern, MIDI-Spuren (mit LFO/P-Locks), Multi-Map.
- Etappe 3 Community: Control All + Kit-Reload, Lock-Anzeige pro Step, Kompressor-GR-Anzeige, feine Regler/Werteingabe.
- Etappe 2: Sequencer-Rest (Euklid, Chains, Song, Sound-Locks/Sound-Pool, Parameter-Slide, Kits/Patterns speichern), Performance/Scenes.
- Etappe 3: JUCE-Plugin, GUI nach Baustandard (Farben: Pads Cyan, Steps Synthwave-Lila), MPC-Skin, Manual, Homepage-Karte, Release-Workflows (build/auto-release/automerge aus T000R übernehmen).

## Nächster Schritt
Etappe 2 (Sequencer-Rest + Community-Punkte für Etappe 2).
