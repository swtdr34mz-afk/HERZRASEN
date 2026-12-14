/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* AUDITION: whether a mouse click on a pad also plays it. Off: the click only selects the track (to edit its sound in
 * peace); MIDI notes, the keyboard keys and the sequencer still play. One setting for all the drum machines, kept
 * between sessions in a small file next to the other settings. */
#pragma once
#include <atomic>
#include <juce_core/juce_core.h>

namespace padaudition
{
inline juce::File file()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("SWTDR34MZ").getChildFile("pad-audition.txt");
}
inline std::atomic<int> &cache()
{
    static std::atomic<int> c{-1};   /* -1: not read yet */
    return c;
}
inline bool on()
{
    int c = cache().load();
    if (c < 0) {
        auto f = file();
        c = f.existsAsFile() && f.loadFileAsString().trim() == "0" ? 0 : 1;
        cache().store(c);
    }
    return c == 1;
}
inline void set(bool v)
{
    cache().store(v ? 1 : 0);
    auto f = file();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(v ? "1" : "0");
}
} // namespace padaudition
