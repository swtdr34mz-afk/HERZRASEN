/* the tooltips' words: made by tools/manual.py - do not edit. */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "MAIN VOLUME", u8"The whole machine's level." },
    { "MACRO AMOUNT", u8"How far the performance macros push." },
    { "TRACK LEVEL", u8"The selected track's volume." },
    { "DAW", u8"Off: the sequencer plays. Lit: MIDI notes play the pads." },
    { "QUICK", u8"The pads become performance macros." },
    { "PLAY", u8"Pads play and select tracks. FUNC: save the kit." },
    { "MUTE", u8"Pads mute tracks." },
    { "SOLO", u8"Pads solo tracks. FUNC: all solos off." },
    { "KEYS", u8"Pads play the selected track chromatically." },
    { "SCENE", u8"Pads hold scenes." },
    { "MACRO", u8"Pads push performance macros." },
    { "FX", u8"The FX track's pages." },
    { "FUNC", u8"Second functions. Click to latch, or hold Shift." },
    { "TRK", u8"Pads select tracks without playing." },
    { "REPEAT", u8"A held pad repeats in 1/16." },
    { "YES", u8"Save the kit; on a held step: save it as a sound; on SAMPLE: load a sample." },
    { "NO", u8"Let go of the held step. FUNC: reload the kit." },
    { "STEP", u8"Trig settings. FUNC: EUCLID or STEP 2." },
    { "SYNTH", u8"The machine's knobs. FUNC: DELAY." },
    { "SAMPLE", u8"The sample layer, again: SAMPLE 2. FUNC: REVERB." },
    { "FILTER", u8"The filter, again: FILTER 2. FUNC: DIST." },
    { "AMP", u8"Envelope, drive, sends. FUNC: COMP." },
    { "LFO", u8"LFO 1, again (or FUNC): LFO 2." },
    { "FILL", u8"Held: fill. FUNC: keep it on." },
    { "PAGE", u8"Next 16 steps. FUNC: the pattern's length." },
    { "MODE", u8"How a new pattern takes over." },
};
