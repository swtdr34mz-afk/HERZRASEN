# HANDOFF - HERZRASEN (in the spirit of the Analog Rytm MKII)

## Stand (28.12.2026)
- Behoben: Knackser, wenn ein Schlag in den noch klingenden fällt (`fire`: `tailOut` = letzter Ausgabewert `lastY`, auch mitten im 3-ms-Fade; Filter und Drive starten neu, sonst klingt der alte Schlag doppelt). Test in tests/engine_tests.cpp ("hit again").

## Stand (27.12.2026)
- Behoben: die Fenstergröße lag in der Datei von T000R! (`src/WindowSize.h`, kopiert), jetzt in `HERZRASEN/window.txt`. Test in tools/snapshot.cpp (`HZ_STANDARDTEST=1`).

## Stand (25.12.2026)
- Behoben: Live-Aufnahme im KEYS-Modus speichert die Tonhöhe (`PadHit::rec`), eine CHAIN beginnt mit ihrem ersten Pattern (`setChain`, `chainPos` -1 = "kommt als Nächstes"), SONG MODE ebenso (`setSongMode`, `Song::cue`), SOUND: Step aus behält Locks und Condition, Tooltips der Seitentasten.
- Prüfung: vier neue Punkte im Standard-Test (`HZ_STANDARDTEST=1`): REC, SOUND, CHAIN, SONG MODE.
- Offen: Noten von einem MIDI-Keyboard nimmt REC nicht auf, nur die Pads im Fenster (Absicht unklar, kein Fehler gemeldet).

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

Älteres: HANDOFF-history.md
