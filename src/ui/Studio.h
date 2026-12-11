/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The STUDIO view: everything at once for working with a mouse in a DAW - all twelve tracks as rows of steps (click: a
 * trig, drag up/down: its velocity, right click: accent, Shift: a trigless lock, Alt: trig mute), each row's mute and
 * name (a click plays it), and a strip of the sound's main knobs beside it. Below: KIT MORPH and MUTATE. */
#pragma once
#include "../PluginProcessor.h"

namespace hzui
{
class Studio : public juce::Component, private juce::Timer
{
public:
    explicit Studio(HzProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    /* the keys work here as on the panel (SPACE play/stop, the pads, undo ...) */
    std::function<bool(const juce::KeyPress &)> onKey;
    bool keyPressed(const juce::KeyPress &k) override
    {
        if (k == juce::KeyPress::escapeKey && lockS >= 0) { lockT = lockS = -1; repaint(); return true; }
        return onKey && onKey(k);
    }
    void visibilityChanged() override { if (isVisible()) startTimerHz(30); else stopTimer(); }

private:
    HzProcessor &proc;
    int page = 0;   /* the 16 steps shown */
    int lockT = -1, lockS = -1;   /* a step held for locks (right click): the strip writes its locks */
    enum Hit { H_NONE, H_STEP, H_NAME, H_MUTE, H_KNOB, H_PAGE, H_MORPH, H_MUTATE, H_STORE_B, H_KIT_SAVE, H_KIT_LOAD };
    std::unique_ptr<juce::FileChooser> chooser;
    struct Where { Hit what = H_NONE; int track = -1, idx = -1; };
    Where at(juce::Point<float> p) const;
    Where drag;
    float dragStart = 0.0f, dragVal = 0.0f;
    int knobParam(int track, int k) const;
    juce::String knobName(int track, int k) const;
    void timerCallback() override { repaint(); }
};
} // namespace hzui
