/* the tooltips' words: made by tools/manual.py - do not edit. */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "MAIN VOLUME", u8"The whole machine's level." },
    { "QUICK PERF AMOUNT", u8"How far the performance macros push." },
    { "TRACK LEVEL", u8"The selected track's volume." },
    { "DAW", u8"Off: the sequencer plays. Lit: MIDI notes play the pads." },
    { "QPER", u8"The pads become performance macros." },
    { "PLAY", u8"Pads play and select tracks. FUNC: save the kit." },
    { "MUTE", u8"Pads mute tracks." },
    { "CHRO", u8"Pads play the selected track chromatically." },
    { "SCNE", u8"Pads hold scenes." },
    { "PERF", u8"Pads push performance macros." },
    { "FX", u8"The FX track's pages." },
    { "FUNC", u8"Second functions. Click to latch, or hold Shift." },
    { "TRK", u8"Pads select tracks without playing." },
    { "RTRG", u8"A held pad repeats in 1/16." },
    { "YES", u8"Save the kit; on a held step: save it as a sound; on SMPL: load a sample." },
    { "NO", u8"Let go of the held step. FUNC: reload the kit." },
    { "TRIG", u8"Trig settings. FUNC: EUCLID or TRIG 2." },
    { "SRC", u8"The machine's knobs." },
    { "SMPL", u8"The sample layer. FUNC: SMPL 2." },
    { "FLTR", u8"The filter. FUNC: FLTR 2." },
    { "AMP", u8"Envelope, drive, sends. FUNC: COMP." },
    { "LFO", u8"LFO 1. FUNC: LFO 2." },
    { "FILL", u8"Held: fill. FUNC: keep it on." },
    { "PAGE", u8"Next 16 steps. FUNC: the track's length." },
    { "MODE", u8"How a new pattern takes over." },
};
