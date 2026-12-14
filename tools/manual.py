#!/usr/bin/env python3
"""HERZRASEN's manual: the offline manual (src/ManualText.h) and the tooltips (src/TipsText.h) made from MAN and TIPS.
   python3 tools/manual.py"""
import os
MAN = [
 ('P', "A twelve-track drum computer and sampler in the spirit of the Elektron Analog Rytm MKII: eight voices, 33 analog-style machines, a sample layer on every track, multimode filters, overdrive, a delay, reverb, distortion and compressor, and the Elektron-style sequencer with parameter locks, trig conditions, retrigs and micro timing. Plus what owners of the hardware keep asking for: a second LFO per track, a clean HP/LP filter, sample-rate reduction, two samples per track, slicing, split voices, more trig conditions.", ""),
 ('H', "A beat in 10 seconds", ""),
 ('R', "STEP 1", "Load HERZRASEN on an instrument track and press play in your DAW (or the green PLAY key)."),
 ('R', "STEP 2", "Pick the preset HERZSCHLAG in the bar on top. It plays."),
 ('R', "STEP 3", "Click a pad: it plays and selects its track. The step keys show that track's pattern - click one to set or clear a trig."),
 ('H', "The panel", ""),
 ('R', "PADS", "Twelve tracks: BD SD RS CP / BT LT MT HT / CH OH CY CB. Higher on a pad = louder. Paired tracks (RS/CP, MT/HT, CH/OH, CY/CB) share a voice and cut each other, like on the hardware - unless VCE in SETUP is SPLIT."),
 ('R', "PAGE KEYS", "STEP SYNTH SAMPLE FILTER AMP LFO choose what the eight encoders A-H do for the selected track; the same key again: its second page (STEP 2 on a held step, SAMPLE 2, FILTER 2, LFO 2). With FUNC: what is printed under them - EUCLID, DELAY, REVERB, DIST, COMP, LFO 2. Other FUNC keys as printed: FUNC + gear: save, FUNC + DAW: direct pattern change, FUNC + QUICK: MUTE mode, FUNC + FX: SETUP, FUNC + TRK or YES: save the kit, FUNC + NO: reload it, FUNC + REPEAT: the metronome."),
 ('R', "ENCODERS", "Drag up and down. Alt: fine. Ctrl/Cmd: CONTROL ALL - the same knob on all twelve tracks. Double click: back to default. Right click: your DAW's menu (MIDI learn, automation)."),
 ('R', "FUNC", "Latches (one click on, the next action uses it), or hold Shift (FUNC lights up). FUNC + MUTE: SOUND (save the track's sound to the pool, load one, clear it), FUNC + KEYS: TRACK (speed, length, clear), FUNC + SCENE: PATTERN (length of all tracks, pattern change, clear), FUNC + PLAY: save the kit."),
 ('R', "FUNC HOLD", "Hold FUNC for half a second: it stays on (it pulses) for as many keys as you like - handy with a mouse. Press FUNC again: off. A short press is on for the next key only."),
 ('R', "DISPLAY", "The pattern and tempo on top, the page's eight values, the track and its machine at the bottom. A locked value shows inverted."),
 ('R', "TAP TEMPO", "Tap the heart a few times: the tempo follows. While the DAW plays, its tempo leads; when it stands still, HERZRASEN plays at the tapped tempo. FUNC + heart: the DAW's tempo again."),
 ('H', "Sequencer", ""),
 ('R', "TRIGS", "Click a step key: trig on or off. FUNC + step: a trigless lock (changes the sound that plays, starts nothing)."),
 ('R', "PARAMETER LOCKS", "Right click a step (or press it long): it stays held, framed white. Every encoder you turn now writes a lock for that step only. Double click an encoder: that lock goes. Steps with locks show a dot."),
 ('R', "STEP PAGE", "On a held step: NOTE, VELOCITY, LENGTH, CONDITION, its value, MICRO TIMING, RETRIG rate, SOUND lock. Without a held step: the track's defaults, its LENGTH, SPEED and MACHINE."),
 ('R', "CONDITIONS", "% chance, FILL / !FILL, PRE / !PRE (follows the last condition on this track), NEI / !NEI (the track before), 1ST / !1ST, A:B (the A-th of every B loops). New: FIL% (a chance only while FILL is on), >=N (from the N-th loop on), <N (only before it) - build a track up or let it fade out."),
 ('R', "TRIG FLAGS", "Hold a step, then FUNC + E / F / G / H: TRIG MUTE (the trig stays, plays nothing, its key goes dark), ACCENT, SWING (only swing trigs on the off steps take the swing - all are, at first), PARAMETER SLIDE (the values glide to the next trig's, done when it comes; lock a knob on one of the two)."),
 ('R', "ARROWS", "On a held step: LEFT/RIGHT micro timing, UP/DOWN retrig rate. Otherwise LEFT/RIGHT choose the track, UP/DOWN the pattern."),
 ('R', "EUCLID", "FUNC + STEP: PULSES spread over STEPS, turned by ROTATE. Writes the selected track."),
 ('R', "PAGE", "The step keys show 16 steps; PAGE moves to the next 16. FUNC + PAGE: the track's length 16 / 32 / 48 / 64. Exact length and speed per track on the STEP page."),
 ('R', "PATTERNS", "A-H choose a bank, then a step key one of its 16 patterns. It takes over at the end of the playing one (SEQUENTIAL), or now - MODE switches."),
 ('R', "CHAIN", "The chain key, then patterns in turn, then the chain key again. The broom key clears it."),
 ('R', "REC / PLAY / STOP", "REC while it plays: pads you hit are recorded (QNT in SETUP 2 puts them on the step, otherwise they keep their micro timing). REC when stopped: GRID recording, step keys set trigs. REC, then STOP: STEP recording - a pad puts a trig on the blinking active step and it moves on, NO leaves a rest, LEFT/RIGHT or a step key move it, REC ends it. FUNC + REC / PLAY / STOP: COPY / CLEAR / PASTE the held step, the track, or (in a bank) the pattern."),
 ('R', "STOP TWICE", "STOP twice (or STOP while it already stands): every sound off at once, the delay's and the reverb's tails too - for a hanging sound with its decay at 127."),
 ('R', "FILL", "Held: FILL is on. FUNC + FILL keeps it on."),
 ('R', "SETUP 2", "The gear key twice: FIX (fixed velocity for the pads) and FVL its amount, CLK the click track (FUNC + REPEAT switches it too) and CVL its volume, QNT live recording on the step, AGE the circuit's age."),
 ('R', "T-BRIDGE", "BD T-BRIDGE (BD, SD) and XT T-BRIDGE (BT and the toms): the drum is a resonator struck by a short pulse, the circuit of the classic analog kicks and toms. TUN its pitch, DEC how long it rings, SWP/SWT the pitch dropping into it, TON the strike (short: bright), CLK a breath of noise on top, DRV it driven into the rails."),
 ('R', "THE ANALOG PART", "Every voice has its own parts, a little off - tuning, decay, filter, level - and wanders slowly; just switched on it runs a hair sharp until it warms up. The VCA saturates softly (anti-aliased), the supply sags when many voices hit at once, neighbours leak in a little, and there is hiss under the sound. AGE in SETUP 2 sets how much; 0 is clean. An ACCENT drives the whole voice: a longer decay, more drive, the pitch a little up."),
 ('H', "Studio and the keyboard", ""),
 ('R', "STUDIO", "STUDIO in the top bar: all twelve tracks at once. Click a step: a trig, drag it up/down: its velocity, Ctrl/Cmd: accent, Shift: a trigless lock, Alt-click: trig mute, Alt-drag sideways: micro timing (the trig moves off the grid). Conditions are written on the trig, every trig that really plays flashes. Per track: a level meter, M mute, S solo, a click on the name plays it, a right click opens its menu (speed, clear, copy, paste, mutate); drag the cyan bar at a track's end: its length. The strip: the machine's first two knobs, cutoff, resonance, decay, drive, level (drag sideways, Alt: fine, double click: default, right click: into the lane). PANEL goes back."),
 ('R', "STUDIO: LOCKS", "Right click a step: it is held (framed white). The strip's knobs now write its locks (yellow; double click: the lock goes), and the inspector on the right shows all it can do - note, velocity, length, condition and its A/B, micro timing, retrig and its length, sound lock: drag a field up or down. Right click again or ESC lets it go. The LANE under the grid: one parameter of the selected track drawn over the steps like automation (click its name for the next one; right/Alt-drag erases)."),
 ('R', "STUDIO: SELECT", "SEL on, then drag a rectangle over steps (Shift adds). The inspector then sets every selected step at once; the arrows move them (left/right) or change their velocity (up/down), Del clears them, Ctrl/Cmd+C then +V pastes them right after."),
 ('R', "EDIT", "EDIT in the top bar: one track's whole sound on one screen, no pages. Left: the tracks (click: select, double click: hear it, arrows up/down). Groups: SYNTH (click its name: the machine), SAMPLE, FILTER, AMP, EXTRA, LFO 1, LFO 2 and the effects all tracks share. Drag a knob up/down (Shift: fine), double click: its default, the wheel works too."),
 ('R', "EDIT: LOCKS", "The row on top: the track's steps (1-4: the 16s). Click: a trig. Right click: the step is held, every track knob now writes its lock (yellow), double click takes a lock away. ESC or right click again lets go."),
 ('R', "STUDIO: PATTERNS", "On top: the bank (A-H) and its 16 patterns with their trigs in small - a click plays that one, Shift-click adds it to the chain. A-D: the pattern's variants - an empty one keeps the pattern, a full one loads it (Shift: keep over it). GROOVE: swing and micro timing at once (MPC 54-66 %, shuffle, lazy, pushed) or the groove of a MIDI file (drop one on the STUDIO). PADS: twelve big pads for finger drumming (higher = louder). HISTORY on the right: every change, a click goes back to there."),
 ('R', "KIT MORPH", "In STUDIO: STORE B keeps every knob as kit B; turn the knobs on to another kit (A); the fader blends between the two, every knob at once."),
 ('R', "MUTATE", "In STUDIO: a click on a track varies its pattern and sound a little (Shift: more). Ctrl/Cmd+Z takes it back."),
 ('R', "KITS AS FILES", "In STUDIO: EXPORT KIT / IMPORT KIT - every track's sound and the FX as one .hzkit file, to share."),
 ('R', "KEYBOARD", "Z X C V / A S D F / Q W E R: the pads as they lie. SPACE play/stop, 1-6 the page keys, the arrows, ENTER = YES, BACKSPACE = NO, Shift = FUNC, Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z redo."),
 ('R', "MIDI CONTROLLER", "CC 16-23 turn encoders A-H, whatever page is showing: eight knobs on a controller reach everything."),
 ('R', "DRAG AND DROP", "Drop a WAV on a pad: it loads into that track's sample layer. Drag MIDI from the top bar into your DAW: the pattern as a MIDI clip. Hold a step (right click) and drag over others: its locks are painted onto them."),
 ('H', "Sound", ""),
 ('R', "SYNTH", "The machine's own knobs. The machine itself: STEP page, MCH."),
 ('R', "SAMPLE", "A sample under the machine: 16 built-in ones, or YES on this page loads a WAV/AIFF/FLAC into the next free slot. BR bit reduction, STA/END (END before STA plays it backwards), LOP loop."),
 ('R', "SAMPLE 2", "A second sample (SM2, TU2, ST2, LV2), sample-rate reduction (SRR), slicing: SLC cuts the sample into 2-64 slices, SLI picks one - lock SLI per step to play a loop chopped up."),
 ('R', "FILTER / FILTER 2", "The multimode filter and its envelope (the envelope follows the trig's LENGTH). FILTER 2: a clean high-pass and low-pass (BWH, BWL) before or after it (BWP)."),
 ('R', "AMP", "Attack, hold, decay, overdrive, the delay send (E) and the reverb send (F), pan, volume. The sends decide how much of this track goes into the effects; the FX key's pages only shape the effects themselves (REVERB: G is its output volume)."),
 ('R', "LFO / LFO 2", "Two LFOs per track. LFO 2's TRK sends it to another track; its DST can also be one of LFO 1's knobs."),
 ('R', "FX", "The FX key: the page keys become SETUP, DELAY, REVERB, DIST, COMP and FX LFO. COMP shows its gain reduction at the bottom of the display."),
 ('H', "Performance", ""),
 ('R', "MUTE", "The pads mute and unmute tracks."),
 ('R', "MUTE / SOLO KEYS", "Left of the pads: MUTE - the pads mute and unmute tracks; SOLO - a pad plays only that track (more pads: more solos, soloed pads light up). Press the key again: back to playing. FUNC + SOLO: all solos off. In MUTE mode REPEAT + pad solos too. Mutes and solos are saved with the project."),
 ('R', "KEYS", "The pads play the selected track chromatically."),
 ('R', "SCENE", "A pad held: its scene sets the knobs it holds. Hold a pad and turn an encoder: that knob goes into the scene. FUNC + pad: the scene stays on."),
 ('R', "MACRO / QUICK", "A pad held: its macro pushes its knobs; drag up for more. MACRO AMOUNT scales them all. Hold a pad and turn an encoder: that knob goes into the macro."),
 ('R', "SAVE / RELOAD", "PLAY with FUNC or YES saves the kit as it is; FUNC + NO brings it back - tweak wildly, then reload."),
 ('R', "SOUNDS", "Hold a step and press YES: the step's sound (with its locks) goes into the pool. SND on the STEP page plays a pool sound on any step."),
 ('H', "DAW", ""),
 ('R', "DAW KEY", "DAWLESS (off): the sequencer plays with your DAW's transport. DAW (lit): the sequencer is quiet and MIDI notes play the pads."),
 ('R', "MIDI NOTES", "General MIDI drum map (36 BD, 38 SD, 37 RS, 39 CP, 42 CH, 46 OH, 49 CY, 56 CB ...). From 60 up the selected track plays chromatically."),
 ('R', "OUTPUTS", "Main plus eight stereo outs, one per voice as on the hardware. SEP on the SETUP page takes a voice with its own out out of the main mix."),
 ('R', "CC 74", "Moves every filter around its knob."),
 ('P', "HERZRASEN by swtdr34mz. Unofficial and independent: not made, endorsed or supported by Elektron. No samples or code of theirs inside.", ""),
]
TIPS = [
 ("MAIN VOLUME", "The whole machine's level."), ("MACRO AMOUNT", "How far the performance macros push."),
 ("TRACK LEVEL", "The selected track's volume."), ("DAW", "Off: the sequencer plays. Lit: MIDI notes play the pads."),
 ("QUICK", "The pads become performance macros."), ("PLAY", "Pads play and select tracks. FUNC: save the kit."),
 ("MUTE", "Pads mute tracks."), ("SOLO", "Pads solo tracks. FUNC: all solos off."), ("KEYS", "Pads play the selected track chromatically."),
 ("SCENE", "Pads hold scenes."), ("MACRO", "Pads push performance macros."), ("FX", "The FX track's pages."),
 ("FUNC", "Second functions. Click to latch, or hold Shift."), ("TRK", "Pads select tracks without playing."),
 ("REPEAT", "A held pad repeats in 1/16."), ("YES", "Save the kit; on a held step: save it as a sound; on SAMPLE: load a sample."),
 ("NO", "Let go of the held step. FUNC: reload the kit."), ("STEP", "Trig settings. FUNC: EUCLID or STEP 2."),
 ("SYNTH", "The machine's knobs."), ("SAMPLE", "The sample layer. FUNC: SAMPLE 2."), ("FILTER", "The filter. FUNC: FILTER 2."),
 ("AMP", "Envelope, drive, sends. FUNC: COMP."), ("LFO", "LFO 1. FUNC: LFO 2."), ("FILL", "Held: fill. FUNC: keep it on."),
 ("PAGE", "Next 16 steps. FUNC: the track's length."), ("MODE", "How a new pattern takes over."),
]
def esc(s): return s.replace('\\', '\\\\').replace('"', '\\"')
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(os.path.join(root, 'src/ManualText.h'), 'w') as f:
    f.write('/* The offline manual of HERZRASEN: made by tools/manual.py - do not edit. */\n#pragma once\n#include "SwtdHelp.h"\n\nstatic const swtd::ManLine kManual[] = {\n')
    for k, a, b in MAN: f.write(f'    {{ \'{k}\', "{esc(a)}", "{esc(b)}" }},\n')
    f.write('    { 0, nullptr, nullptr }\n};\n')
with open(os.path.join(root, 'src/TipsText.h'), 'w') as f:
    f.write('/* the tooltips\' words: made by tools/manual.py - do not edit. */\n#pragma once\n#include "SwtdHelp.h"\n\nstatic const swtd::TipText kTips[] = {\n')
    for k, t in TIPS: f.write(f'    {{ "{esc(k)}", u8"{esc(t)}" }},\n')
    f.write('};\n')
