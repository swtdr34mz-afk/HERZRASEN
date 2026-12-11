# HANDOFF - HERZRASEN (in the spirit of the Analog Rytm MKII)

## Stand (11.12.2026, Etappe 1 von 3)
- Branch `etappe-1-engine`: Engine ohne JUCE in `dsp/` (Params, Machines, Engine), Tests (1387 Checks, auch mit ASan/UBSan), Demo-Renderer.
- 12 Spuren / 8 Stimmen (RS/CP, MT/HT, CH/OH, CY/CB teilen sich je eine), 33 Machines + DISABLE, Sample-Ebene (16 eigene, generierte Samples, Slots 17-127 für User-WAVs), Overdrive, 7 Filtertypen mit ADSR, Amp ATK/HLD/DEC, LFO pro Spur (7 Wellen, 5 Modi, Fade), FX-Spur (Delay, Reverb, Distortion, Kompressor, FX-LFO), Gehörschutz (NaN-Reset, DC-Block, Limiter -3 dBFS), keine Rechenlast ohne Klang.
- Sequencer: 64 Steps, Länge/Tempo pro Spur, P-Locks (16 pro Step), trigless Locks, alle Trig-Bedingungen, Retrigs mit Velocity-Kurve, Micro-Timing, Accent, Swing, Fill.
- Kick, Snare, Clap nach Referenz-Aufnahmen abgeglichen (Pitch-Verlauf, Abklingzeit, Spektralschwerpunkt). Referenzen liegen NICHT im Repo.
- Pegel aller Machines per MACH_GAIN angeglichen (BD ~-4 dB, Hats ~-10 dB).

## Offene Punkte
- Community-Wünsche (Elektronauts, Liste im Chat 11.12.2026): Tom entscheidet, welche rein sollen.
- Etappe 2: Sequencer-Rest (Euklid, Chains, Song, Sound-Locks/Sound-Pool, Parameter-Slide, Kits/Patterns speichern), Performance/Scenes.
- Etappe 3: JUCE-Plugin, GUI nach Baustandard (Farben: Pads Cyan, Steps Synthwave-Lila), MPC-Skin, Manual, Homepage-Karte, Release-Workflows (build/auto-release/automerge aus T000R übernehmen).

## Nächster Schritt
Toms Auswahl aus der Community-Liste in die Engine, dann Etappe 2.
