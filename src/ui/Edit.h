/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The EDIT view: one track's whole sound on one screen, no pages, no menu diving.
 *  - left: the twelve tracks (click: select; double click: hear it)
 *  - on top: the track's steps of the shown 16 (click: trig on/off, right click: hold the step, then every knob of the
 *    track writes a parameter lock on it; ESC or right click again lets go)
 *  - the knobs, in groups: SYNTH (the machine's own eight), SAMPLE, FILTER, AMP, EXTRA, LFO 1, LFO 2, and the effects
 *    every track shares: DELAY, REVERB, DISTORTION, COMPRESSOR, FX LFO
 *  - a knob: drag up/down (Shift: fine), double click: back to its default, the wheel works too. */
#pragma once
#include "../Grip.h"
#include "../PluginProcessor.h"

namespace hzui
{
class Edit : public juce::Component, private juce::Timer
{
public:
    explicit Edit(HzProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); drag = {}; }
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    bool keyPressed(const juce::KeyPress &k) override;
    void visibilityChanged() override { if (isVisible()) { startTimerHz(15); timerCallback(); } else stopTimer(); }
    std::function<bool(const juce::KeyPress &)> onKey;   /* the panel's keys (SPACE, the pads, undo ...) */

    /* the groups (also for the tests: every knob of a track and the FX on the screen) */
    struct Group { const char *name; std::vector<int> tps; bool global; float x, y, w; };
    static const std::vector<Group> &groups();
    /* (the tests') the parameter of the knob at this place, -1: none */
    int knobAt(juce::Point<float> p) const { const auto w = at(p); return w.what == H_KNOB ? paramOf(w.a, w.b) : -1; }
    int stepAt(juce::Point<float> p) const { const auto w = at(p); return w.what == H_STEP ? w.a : -1; }

private:
    HzProcessor &proc;
    int page = 0;
    int lockS = -1;                  /* the held step of the selected track */
    enum Hit { H_NONE, H_TRACK, H_STEP, H_PAGE, H_KNOB, H_MACH };
    struct Where { Hit what = H_NONE; int a = -1, b = -1; };
    Where at(juce::Point<float> p) const;
    Where drag;
    Grip grip;                       /* the knob the mouse holds */
    float dragY = 0.0f, dragVal = 0.0f;
    int track() const { return juce::jlimit(0, hz::NTR - 1, proc.selTrack.load()); }
    int paramOf(int g, int k) const;
    juce::Rectangle<float> knobR(int g, int k) const;
    juce::String knobName(int g, int k) const;
    float shown(int pi) const;       /* the value on the screen: the lock, if the held step has one */
    void setKnob(int pi, float v, const juce::String &what);
    void machineMenu();
    double sum = 0.0;
    int lastVer = -1, tick = 0;
    void timerCallback() override;
};
} // namespace hzui
