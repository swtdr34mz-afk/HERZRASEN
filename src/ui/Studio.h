/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The STUDIO view: everything the hardware hides, in the open, for a mouse in a DAW.
 *  - all twelve tracks as rows of steps: velocity as height, micro timing as the trig's offset, conditions written on
 *    the trig, every trig that really plays flashing; a level meter, mute and solo per track; the track's length
 *    dragged at its end; the track's menu on its name (speed, clear, copy, paste, mutate)
 *  - a lock lane under the grid: one parameter of the selected track drawn over the steps like automation
 *  - the inspector: everything a held step (or a selection) can do; or, with none, the history to jump back in
 *  - on top: the pattern bank as tiles with their trigs in small, variants A-D of the pattern, grooves (and a MIDI
 *    file dropped in: its groove), a selection mode, the pads view for finger drumming
 *  - below: KIT MORPH, MUTATE, kits as files. */
#pragma once
#include "../Grip.h"
#include "../PluginProcessor.h"

namespace hzui
{
/* MIDI TRACKS: the track's MIDI-out menu (SEQ and SOUND share it; ids 1000+) */
void addMidiMenu(juce::PopupMenu &m, HzProcessor &proc, int t);
bool midiMenuResult(HzProcessor &proc, int t, int r);

class Studio : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Studio(HzProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool keyPressed(const juce::KeyPress &k) override;
    bool isInterestedInFileDrag(const juce::StringArray &f) override;
    void filesDropped(const juce::StringArray &f, int, int) override;
    void visibilityChanged() override { if (isVisible()) { startTimerHz(30); timerCallback(); } else stopTimer(); }
    static juce::Rectangle<float> historyRow(int i);     /* (the tests') a row of the HISTORY */
    std::function<bool(const juce::KeyPress &)> onKey;   /* the panel's keys (SPACE, the pads, undo ...) */

private:
    HzProcessor &proc;
    int page = 0, bank = 0;
    bool padsView = false, selMode = false;
    int lockT = -1, lockS = -1;      /* the held step: the strip and the inspector write it */
    int laneK = 0;                   /* the lane's parameter: one of the strip's seven */
    bool sel[hz::NTR][64] = {};      /* the selection */
    bool anySel() const;
    enum Hit { H_NONE, H_STEP, H_NAME, H_MUTE, H_SOLO, H_KNOB, H_PAGE, H_MORPH, H_MUTATE, H_STORE_B, H_KIT_SAVE, H_KIT_LOAD,
               H_LEN, H_LANE, H_LANE_NAME, H_FIELD, H_HIST, H_TILE, H_BANK, H_VAR, H_GROOVE, H_PADS, H_SEL, H_PAD, H_TEMPO };
    struct Where { Hit what = H_NONE; int track = -1, idx = -1; };
    Where at(juce::Point<float> p) const;
    Where drag;
    Grip grip;                       /* the knob the mouse holds */
    juce::Point<float> downPos;
    float dragStart = 0.0f, dragVal = 0.0f;
    /* a plain click on a step and then: sideways paints (on or off, as the first step became), up/down is velocity */
    int stepDragMode = 0;            /* 0 not decided yet, 1 paint, 2 velocity, -1 none */
    bool paintOn = false;
    int insT = -1, insS = -1;        /* the step last set with a click: shown in the STEP panel (ESC: the history) */
    void condMenu();
    int paintLast = -1;
    int knobParam(int track, int k) const;
    juce::String knobName(int track, int k) const;
    /* the inspector's fields: read and write one on the held step or on every selected one */
    juce::String fieldText(const hz::Step &s, int f) const;
    int fieldGet(const hz::Step &s, int f) const;
    void fieldSet(int f, int v);
    void forTargets(const std::function<void(hz::Step &, int track)> &fn, const juce::String &what);
    void trackMenu(int t);
    void tileMenu(int pattern);
    int tileDrop = -1;   /* the tile a dragged pattern would land on */
    void grooveMenu();
    void applyGroove(const float *offsets16, float swing);   /* micro offsets per 16th (in 24ths), swing 0..1 */
    void lanePaint(juce::Point<float> p, bool erase);
    uint32_t seenFired[hz::NTR] = {};
    juce::uint32 flashUntil[hz::NTR] = {};
    int flashStep[hz::NTR] = {};
    hz::Pattern clip;
    bool clipOk = false;
    int clipTrack = 0, tick = 0, lastVer = -1;
    std::array<std::array<uint16_t, hz::NTR>, 16> preview{};   /* the bank's patterns, their first 16 steps */
    std::unique_ptr<juce::FileChooser> chooser;
    void timerCallback() override;
};
} // namespace hzui
