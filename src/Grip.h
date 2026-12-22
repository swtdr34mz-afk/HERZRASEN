/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* A knob in the hand: its host gesture opens at the press and closes at the release, however long the hand rests or how
 * often the value moves (setValue's own begin / end inside it never reach the host: SwtdGesture.h counts). It also
 * closes when the control goes away in mid-drag. */
#pragma once
#include "SwtdGesture.h"

struct Grip {
    void take(juce::AudioProcessorParameter *p) { letGo(); held = p; swtd::gestureBegin(p); }
    void letGo() { if (held != nullptr) swtd::gestureEnd(held); held = nullptr; }
    ~Grip() { letGo(); }

private:
    juce::AudioProcessorParameter *held = nullptr;
};
