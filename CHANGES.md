# Changes

## Unreleased

## 3.1
- Closing the plugin window while a menu is open no longer risks a crash <!-- no-announce -->

## 3.0
- **STEMS**: one click and every drum is a WAV of its own, plus the whole mix, all the same length from the first beat on. They land in Documents/swtdr34mz/HERZRASEN/Stems <!-- no-announce -->

## 2.9
- Fix: closing the window while the save dialog is open no longer crashes the DAW <!-- no-announce -->

## 2.8
- Fixed: a click when a track is hit again while it still sounds, most with the filter in use and on fast retrigs. The old hit now fades out from exactly where it was, and the filter starts fresh with every hit. <!-- no-announce -->

## 2.7
- The window keeps its own size: it was stored in the same place as T000R!'s, so resizing one also changed the other the next time it opened. The first new instance after this update opens in the standard size, your projects keep theirs. <!-- no-announce -->

## 2.6
- Live recording in KEYS mode keeps the pitch of the pads: the line you play is the line you get back. A muted trig you record on plays again. <!-- no-announce -->
- CHAIN and SONG MODE start with their first pattern, also when you switch them on while another one plays (it was skipped the first time round). Standing still, a new chain picks its first pattern at once. <!-- no-announce -->
- SOUND view: a step you switch off keeps its locks and its condition, as on the panel and in SEQ. <!-- no-announce -->
- The tooltips of the page keys name the right FUNC pages. <!-- no-announce -->

## 2.5
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 2.4
- D4WN: BEAT and HERZRASEN show the same steps now. The song or the pattern lies in BEAT, a step set on one side is there on the other, and HERZRASEN adds its locks, retrigs, conditions, slides and swing itself.
- DAWLESS | DAW: a switch on top says who plays the pattern, this machine or the DAW.
- Fix: a track shorter than the pattern lost its first step each time the pattern began again.
- Dragging the pattern out as MIDI takes only what you hear: muted tracks stay out, and with a solo only those tracks go along.

## 2.3
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 2.2
- Fix: SEQ, Sample the input, Length: sets the length (it changed the track's speed). <!-- no-announce -->

## 2.1
- Fixed: in the SOUND view a right click on a knob moved it instead of opening the DAW's menu (MIDI learn).
- Fixed: writing automation: every drag of a knob (PANEL, SOUND, SEQ) is one clean move now, from the press to the release.
- Fixed: FUNC + FILL keeps FILL on, as printed.
- Fixed: TEMP JUMP works: the new pattern plays once from the same step, then the one before comes back on the beat.
- Fixed: a scene pad works as the manual says: on while you hold it, FUNC + pad keeps it on.
- Fixed: with DIRECT START, DIRECT JUMP or TEMP JUMP, a chain or a song still changes on the beat.
- Fixed: SEQ history: a click on the top entry no longer undoes it.
- FUNC only lights up while it is on.
- SOUND: the tracks' names are readable. The display's M and N are no longer mixed up.
- The sequencer no longer asks for memory while it plays.

## 2.0
- Fixed: in many DAWs the sequencer played steps twice or skipped them, depending on tempo and buffer size; with a DAW loop, step 1 could play twice. Every step now plays exactly once. <!-- no-announce -->
- Fixed: in a chain, a song or a queued change, the next pattern started up to one buffer late and the old one played its first step once more. Patterns now change exactly on the beat. <!-- no-announce -->
- Fixed: a rare random click (or a crash) from the delay. <!-- no-announce -->

## 1.9
- trig conditions A:B, 1ST and the pass counts work again when the DAW loops or jumps back: they count the passes really played, not the song position

## 1.8
- SEQ: a STEP panel - the step you set shows at the bottom right with its condition, velocity, length; click COND for a list of all conditions. With SEL it sets many steps at once.
- A step switched off keeps its locks and condition (a faint ring shows them); switch it on again and they are back. CLEAR still wipes.
- SEQ: the tempo next to GROOVE (drag it, double click for 120); bigger type, conditions on the steps readable. <!-- no-announce -->

## 1.7
- SEQ: click a step and swipe sideways to paint the row - on, or off when the first step was set. A whole row is cleared in one move. <!-- no-announce -->

## 1.6
- Fixed: amp DECAY did nothing while HOLD sat at its default - turned down, it now shortens the sound.

## 1.5
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.4
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.3
- copying patterns made simple: CTRL+C, pick another pattern, CTRL+V - on every page, CTRL+Z takes it back
- SEQ: drag a pattern tile onto another to copy it; right-click a tile: copy, paste, clear
- FUNC + STOP still pastes a copied pattern after a new pattern was picked

## 1.2
- Windows: the plugin no longer needs the Visual C++ runtime installed – fixes HERZRASEN not showing up in some DAWs (e.g. Ableton Live on Windows 10).

## 1.1
- D4WN: samples dragged from its sample browser onto HERZRASEN land on the selected track; with locks or conditions in the pattern, D4WN lets HERZRASEN play it itself so they are heard.

## 1.0.26
- FUNC + PAGE works like on the hardware: each press adds a page (16, 32, 48, 64 steps), the next one goes back to 16 - for the whole pattern, and more PAGE clicks within 2 seconds go on

## 1.0.25
- SEQ view in DAW mode (D4WN plays the pattern): the running light moves smoothly on every step, not only a few times a second

## 1.0.24
- In D4WN (DAW mode) the pattern stays the same on both sides: what D4WN's BEAT plays shows up on the panel and in SEQ

## 1.0.23
- In a DAW (D4WN) that plays the pattern itself (DAW mode), the running light and the playing step follow the host again in the PANEL, SEQ and SOUND views

## 1.0.22
- PANEL view: the running light is clearly visible again - the step key the sequencer is on lights up from inside

## 1.0.21
- New: sampling from the input. Switch on the side-chain input in the DAW (or pick the input in the standalone app), right click a track in SEQ, Sample the input: 4-64 steps from the pattern's next start become the track's sample.
- Fix: resampling only worked in the first pass after pressing PLAY; it now catches any pass.
- New: stereo samples play in stereo (the width beside the voice, with its envelope).
- New: a song row can play only part of its pattern (FUNC + MACRO, a row, Plays ... steps).
- New: LFO 1 can move a track's micro timing (right click the track).
- New: scales on the pads in KEYS mode (right click a pad), with FOLD.
- New: the compressor can listen to one track (PRESET menu) - a sidechain duck, e.g. the kick pumping the rest.
- New: pool sounds have names; saving one suggests a random name.

## 1.0.20
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.0.19
- New: PAGE LOOP. Hold PAGE: the page shown loops on its own (its LED blinks); hold again: off.
- New: the page keys glow dimly where the selected track has locks.
- New: scene mutes. In SCENE mode right click a scene pad: the tracks it mutes while it is on.
- New: accent as ghost notes (PRESET menu): accent trigs softer and shorter instead of harder.
- New: LFO random glide (PRESET menu): the RND wave glides instead of jumping.

## 1.0.18
- New: live recording with trig conditions (FUNC + SCENE, Live recording: condition). With FILL held, recorded trigs get FILL.

## 1.0.17
- New: edit the song (FUNC + MACRO): repeats, move, insert, replace or delete a row, add the pattern at the end. In SONG MODE the display shows the row (S03/07).

## 1.0.16
- New: multi map (PRESET menu). MIDI channel 1-12 plays track 1-12 chromatically over the whole keyboard, C3 at its own pitch.

## 1.0.15
- New: sample chains. Drop several sound files on a pad at once: one sample, one slice per sound, SLI picks which one plays.
- New: transient slicing. Right click a track, Slices: Transient - the slices sit on the hits in the sample instead of an equal grid.

## 1.0.14
- New: MIDI TRACKS. Right click a track (SEQ or SOUND): MIDI out on its own channel and root note, instead of or together with its sound - drive an external synth or another plugin from the sequencer.
- New: RESAMPLING. While it plays, right click a track in SEQ and pick Resample: the next pass of the pattern becomes a WAV (Documents/HERZRASEN/Resampled) and that track's sample.

## 1.0.13
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.0.12
- New: SONG MODE. The list key records a song (patterns in turn, the same one again plays it once more) and plays it from the top on PLAY. FUNC + list key: a new song. Saved with the project.
- Fix: a chain with the same pattern twice in a row no longer skips or stops.

## 1.0.11
- Fix: the SAVE PRESET window closes after SAVE or Cancel

## 1.0.10
- The top bar's views are now PANEL, SOUND (was EDIT) and SEQ (was STUDIO, the step sequencer); the plugin opens again in the view it was left in
- SWTD Link: in the D4WN DAW the step rack names its lanes after the twelve voices, each lane locks its own voice's knobs, and the playing pattern comes over with it <!-- no-announce -->

## 1.0.9
- New AUDITION switch in the top bar: turn it off and a click on a pad only selects it (to edit its sound in peace), MIDI, keys and the sequencer still play. One setting for all my drum machines, remembered

## 1.0.8
- MUTE and SOLO keys next to the pads; REPEAT + pad solos in MUTE mode
- Fix: track mutes and solos are saved with the project

## 1.0.7
- Fix: a click on the edge of a step key or pad no longer goes to its neighbour

## 1.0.6
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.0.5
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.0.4
- FUNC hold: a long press keeps FUNC on until it is pressed again (easier with a mouse)

## 1.0.3
- New EDIT view in an LCD look: one track's whole sound on one screen (SYNTH, SAMPLE, FILTER, AMP, EXTRA, both LFOs and all effects), parameter locks on a held step

## 1.0.2
- Tap tempo and the TEMPO knob work in a DAW too: they set the tempo while the DAW is stopped (while it plays, its tempo leads); FUNC + tap: follow the DAW again

## 1.0.1
- Own names for all 33 machines (e.g. BD PUNCH, SD CRACK, HH SIX); projects and kits load as before
- Own key names: STEP, SYNTH, SAMPLE, FILTER (page keys), KEYS, SCENE, MACRO, QUICK, REPEAT, Macro Amount

## 1.0.0
- HERZRASEN 1.0: a twelve-track drum computer and sampler in the spirit of the Elektron Analog Rytm MKII
- The engine: twelve tracks on eight voices, 33 machines, the sample layer, filter, overdrive, amp envelope, LFO
- The FX track: delay, reverb, distortion, compressor, FX LFO
- Beyond the original: a second LFO per track (it can reach another track), a clean HP/LP pair before or after the filter, sample-rate reduction, a second sample per track, SPLIT voices (paired tracks no longer cut each other)
- The panel: frosted pads lit cyan, purple step keys, the pixel display, eight encoders; the pages, held steps for parameter locks, patterns A-H, chains, copy/clear/paste
- Performance: MUTE, CHRO, twelve scenes, twelve performance macros with QUICK PERF, RETRIG pads, kit save and reload, CONTROL ALL
- Sounds: a pool of 128, sound locks per step, a held step saved as a sound; samples of your own (WAV, AIFF, FLAC, MP3, OGG), slicing
- New trig conditions: FIL% (a chance only in fills), >=N (from the N-th loop on), <N (only before it); the euclidean generator
- DAW: DAWLESS / DAW mode, the General MIDI drum map, the selected track chromatic from note 60, eight stereo outs (one per voice)
- The sequencer: up to 64 steps per track, length and speed per track, parameter locks, trigless locks, trig conditions, retrigs, micro timing, accent, swing
- Parameter slide, trig mute and swing trigs (FUNC + E / G / H on a held step)
- Step recording (REC, then STOP), fixed velocity, a click track, live recording with micro timing or quantized
- The analog part: every voice with its own parts and slow drift, a warm-up, anti-aliased VCA saturation, supply sag, crosstalk and hiss (AGE in SETUP 2); an accent drives the whole voice
- BD T-BRIDGE and XT T-BRIDGE: kick and toms from a struck bridged-T resonator, the classic analog circuit
- STUDIO view: all twelve tracks as rows of steps with velocity, accent, locks and mutes, a strip of the main knobs per track
- STUDIO: lock lanes like automation, a step inspector, micro timing and conditions shown on the trigs, trigs flashing when they really play, selections, solo and meters, track length dragged, pattern tiles and chains, variants A-D, grooves (also from a MIDI file), a pads view, the history
- FUNC + MUTE / CHRO / SCNE: the SOUND, TRACK and PATTERN menus
- STOP twice: every sound and effect tail off at once
- KIT MORPH (fade between two kits), MUTATE per track, kits as files to share
- Undo / redo, the computer keyboard as pads and keys, CC 16-23 for the encoders on any page, a pattern dragged out as MIDI, a WAV dropped on a pad, locks painted across steps
- A new face: fine matte plastic, the case's edge and screws, one light for every part, glass over the screen, worn pads

