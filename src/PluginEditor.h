/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The window: the bar on top (the preset: back / next, its name - a click lists them all -, SAVE, the size A- / A+) and
 * the panel (ui/Panel.h) under it, scaled to the window's width; the window keeps its shape. Its size is kept with the
 * project, and a new instance opens at the size last used. The section zoom: a click on a section's name (a magnifier
 * shows under the mouse) brings it up as large as the window allows, sharp and playable; the X, ESC or a click beside
 * it goes back. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "ui/Panel.h"
#include "ui/Studio.h"
#include "ui/Edit.h"
#include "../common/SwtdPicture.h"

namespace hzui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(HzProcessor &p) : proc(p)
    {
        /* STEMS: every drum as its own WAV (common/SwtdStems.h) */
        stems.paintFn = swtd::stems::barLook([](float s) { return font(s, true); }, 17.0f, 0xffeae2d2, 0xffffcf5c, 0xff0c0b0a, {0xff3a3732, 0xff272521}, {0xff4a4640, 0xff34312c});
        stems.setBounds(1278, 7, 82, H - 14);
        addAndMakeVisible(stems);
        timerCallback();
        startTimerHz(8);
    }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    void mouseDrag(const juce::MouseEvent &) override;
    std::function<void(float)> onSize;           /* A- / A+ */
    std::function<void()> onStudio;              /* PANEL / STUDIO / EDIT */
    int view = 0;                                /* 0 the panel, 1 STUDIO, 2 EDIT */
    void poll() { timerCallback(); }

private:
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_SMALLER, B_BIGGER, B_STUDIO, B_MIDI, B_EDIT, B_AUDITION, B_DAW, NB };
    bool shownDaw = false;
    bool dragging = false;
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    HzProcessor &proc;
    swtd::stems::Key stems{proc, proc};
    juce::String shown;
    std::unique_ptr<juce::AlertWindow> dialog;
};
} // namespace hzui

class HzEditor : public juce::AudioProcessorEditor
{
public:
    explicit HzEditor(HzProcessor &);
    ~HzEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0a12)); }
    void resized() override;
    hzui::Panel &getPanel() { return panel; }
    hzui::Bar &getBar() { return bar; }
    hzui::Edit &getEdit() { return edit; }
    hzui::Studio &getStudio() { return studio; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    HzProcessor &proc;
    juce::SharedResourcePointer<hzui::Shared> shared;   /* (the fonts: alive as long as the window, let go with it) */
    hzui::Bar bar{proc};
    juce::Component holder;                       /* (the panel's place, under the bar: the zoom works in it) */
    hzui::Panel panel;
    hzui::Studio studio{proc};
    hzui::Edit edit{proc};
    std::unique_ptr<szoom::Driver> zoom;
    bool sized = false;
private:
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "herzrasen", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "herzrasen" };
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
