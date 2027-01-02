/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "WindowSize.h"
#include "PadAudition.h"

namespace hzui
{
namespace
{
const juce::Colour YELLOW(0xffd4e2ee), AMBER(0xff84ff40);
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 40}, {60, 40}, {110, 340}, {462, 90}, {1486, 46}, {1540, 46}, {1074, 104}, {1186, 84}, {962, 104}, {836, 118}, {644, 180}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::timerCallback()
{
    int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(n);
    if (t != shown || shownDaw != proc.dawMode.load()) {
        shownDaw = proc.dawMode.load();
        shown = t;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff24223a), 0, 0, juce::Colour(0xff121020), 0, (float)H, false));
    g.fillAll();
    g.setColour(juce::Colour(0xff080706));
    g.fillRect(0.0f, (float)H - 2.0f, (float)getWidth(), 2.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_PRESET) {
            /* the preset: an LED window; a click lists them all */
            g.setColour(juce::Colour(0xff0b0806));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colour(over ? 0xff6a5a40 : 0xff3c3428));
            g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.2f);
            g.setColour(AMBER);
            g.setFont(font(19.0f, true));
            g.drawFittedText(shown, r.reduced(14, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(AMBER.darker(0.5f));
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), r.removeFromRight(28.0f), juce::Justification::centred);
            continue;
        }
        if (b == B_DAW) {   /* who plays the pattern: this machine (DAWLESS) or the DAW */
            g.setColour(juce::Colour(0xff0b0806));
            g.fillRoundedRectangle(r, 5.0f);
            for (int k = 0; k < 2; ++k) {
                auto h = r.withWidth(k == 0 ? 104.0f : r.getWidth() - 104.0f).withX(k == 0 ? r.getX() : r.getX() + 104.0f).reduced(3.0f);
                const bool on = proc.dawMode.load() == (k == 1);
                if (on) {
                    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3e3a34), h.getX(), h.getY(), juce::Colour(0xff2a2824), h.getX(), h.getBottom(), false));
                    g.fillRoundedRectangle(h, 4.0f);
                }
                const auto c = juce::Point<float>(h.getX() + 11.0f, h.getCentreY());
                if (on) { g.setColour(juce::Colour(0xffffcf5c).withAlpha(0.28f)); g.fillEllipse(c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f); }
                g.setColour(on ? juce::Colour(0xffffcf5c) : juce::Colour(0xff1c2a2c));
                g.fillEllipse(c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
                g.setColour(on ? juce::Colour(0xffeae2d2) : juce::Colour(0xff8f8676));
                g.setFont(font(15.0f, true));
                g.drawFittedText(k == 0 ? "DAWLESS" : "DAW", h.withTrimmedLeft(20.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
            g.setColour(juce::Colour(over ? 0xff6a5a40 : 0xff3c3428));
            g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
            continue;
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff4a4640 : 0xff3a3732), r.getX(), r.getY(),
                                               juce::Colour(over ? 0xff34312c : 0xff272521), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0x30ffffff));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffeae2d2));
        g.setFont(font(17.0f, true));
        juce::String t = b == B_PREV ? juce::String::fromUTF8("\xe2\x97\x80") : b == B_NEXT ? juce::String::fromUTF8("\xe2\x96\xb6")
                         : b == B_SAVE ? "SAVE" : b == B_SMALLER ? "A-" : b == B_BIGGER ? "A+"
                         : b == B_AUDITION ? "AUDITION"
                         : b == B_STUDIO ? (view == 1 ? "PANEL" : "SEQ") : b == B_EDIT ? (view == 2 ? "PANEL" : "SOUND")
                         : juce::String::fromUTF8("MIDI \xe2\x86\x97");
        if (b == B_AUDITION) {   /* an LED: lit while a pad click also plays the pad */
            const bool on = padaudition::on();
            const auto c = juce::Point<float>(r.getX() + 13.0f, r.getCentreY());
            if (on) { g.setColour(juce::Colour(0xff3ee8f0).withAlpha(0.28f)); g.fillEllipse(c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f); }
            g.setColour(on ? juce::Colour(0xff3ee8f0) : juce::Colour(0xff1c2a2c));
            g.fillEllipse(c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xffeae2d2));
            r = r.withTrimmedLeft(16.0f);
        }
        g.drawFittedText(t, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setColour(YELLOW);
    g.setFont(font(15.0f, true));
    g.drawText("PRESET", juce::Rectangle<float>(570, 0, 80, (float)H), juce::Justification::centredLeft);
    g.drawText("SIZE", juce::Rectangle<float>(1410, 0, 70, (float)H), juce::Justification::centredRight);
}

void Bar::presetMenu()
{
    juce::PopupMenu m;
    int cur = proc.getCurrentProgram();
    const int nf = proc.numFactory();
    m.addSectionHeader("FACTORY PRESETS");
    for (int i = 0; i < nf; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOUR PRESETS");
    if (proc.numUser() == 0)
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = 0; i < proc.numUser(); ++i) {
        int n = nf + i;
        m.addItem(1 + n, juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.userPresetName(i), true, cur == n);
    }
    m.addSeparator();
    m.addItem(10000, "Open the presets folder");
    m.addItem(10001, "Read the presets folder again");
    m.addSeparator();
    auto *so = proc.separateOuts();
    m.addItem(10002, "Separate outs (routed channels leave the stereo mix)", true, so != nullptr && so->getValue() >= 0.5f);
    m.addItem(10003, "DAW mode (the sequencer stays quiet, the DAW plays the notes)", true, proc.dawMode.load());
    m.addItem(10005, "Accent as ghost notes (accent trigs softer and shorter)", true, proc.accentGhost.load());
    m.addItem(10006, "LFO random glides (slew on the RND wave)", true, proc.rndSlew.load());
    {
        juce::PopupMenu ck;
        ck.addItem(10100, "The whole mix (as the hardware)", true, proc.cmpKey.load() < 0);
        for (int t = 0; t < hz::NTR; ++t) ck.addItem(10101 + t, juce::String(hz::TR_SHORT[t]) + " (it ducks the rest)", true, proc.cmpKey.load() == t);
        m.addSubMenu("Compressor listens to", ck);
    }
    m.addItem(10004, "Multi map (MIDI channel 1-12 plays track 1-12 over the keyboard, C3 = its pitch)", true, proc.multiMap.load());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_PRESET).toNearestInt())),
                    [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
                        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
                        if (r == 10000) {
                            auto f = HzProcessor::presetFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10001)
                            proc.loadUserPresets();
                        else if (r == 10002) {
                            if (auto *p = proc.separateOuts())
                            {
                                swtd::gestureBegin(p);
                                p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f);
                                swtd::gestureEnd(p);
                            }
                        }
                        else if (r == 10003)
                            proc.setDaw(!proc.dawMode.load());
                        else if (r == 10004)
                            proc.multiMap = !proc.multiMap.load();
                        else if (r == 10005)
                            proc.accentGhost = !proc.accentGhost.load();
                        else if (r == 10006)
                            proc.rndSlew = !proc.rndSlew.load();
                        else if (r >= 10100 && r <= 10100 + hz::NTR)
                            proc.cmpKey = r - 10101;
                        else if (r >= 1)
                            proc.setCurrentProgram(r - 1);
                        timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "The kit and its pattern, as your own preset:", juce::MessageBoxIconType::NoIcon);
    juce::String suggest = proc.getProgramName(proc.getCurrentProgram());
    dialog->addTextEditor("name", suggest.startsWith("MY ") ? suggest : "MY " + suggest, "Name");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Component> open(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this, open](int r) {
        if (open == nullptr) return;   /* (the window was closed while the dialog was open) */
        juce::String name = dialog ? dialog->getTextEditorContents("name") : juce::String();
        // the window does not close by itself (it is ours, not deleted when dismissed): hide it, free it after the callback
        if (dialog)
            dialog->setVisible(false);
        juce::Component::SafePointer<Bar> sp(this);   /* (made here: MSVC cannot take "this" in a nested lambda's init) */
        juce::MessageManager::callAsync([sp] { if (sp) sp->dialog.reset(); });
        if (r == 1) {
            if (proc.savePreset(name) < 0)
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "SAVE PRESET",
                                                       "Could not write into " + HzProcessor::presetFolder().getFullPathName());
        }
        timerCallback();
    }), false);
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    int n = proc.getNumPrograms();
    switch (b) {
    case B_PREV: proc.setCurrentProgram((proc.getCurrentProgram() + n - 1) % n); break;
    case B_NEXT: proc.setCurrentProgram((proc.getCurrentProgram() + 1) % n); break;
    case B_PRESET: presetMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_SMALLER: if (onSize) onSize(-0.1f); break;
    case B_BIGGER: if (onSize) onSize(0.1f); break;
    case B_STUDIO: view = view == 1 ? 0 : 1; if (onStudio) onStudio(); break;
    case B_EDIT: view = view == 2 ? 0 : 2; if (onStudio) onStudio(); break;
    case B_DAW: proc.setDaw(e.position.x >= box(B_DAW).getX() + 104.0f); break;
    case B_AUDITION: padaudition::set(!padaudition::on()); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace hzui

/* MIDI: drag the pattern out of here into the DAW */
void hzui::Bar::mouseDrag(const juce::MouseEvent &e)
{
    if (dragging || !box(B_MIDI).contains(e.mouseDownPosition)) return;
    dragging = true;
    const auto f = proc.writePatternMidi();
    juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this, [this] { dragging = false; });
}

HzEditor::HzEditor(HzProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    holder.addChildComponent(studio);
    holder.addChildComponent(edit);
    studio.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    edit.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    bar.onStudio = [this] {
        studio.setVisible(bar.view == 1);
        edit.setVisible(bar.view == 2);
        panel.setVisible(bar.view == 0);
        if (bar.view == 1) studio.grabKeyboardFocus(); else if (bar.view == 2) edit.grabKeyboardFocus(); else panel.grabKeyboardFocus();
        proc.uiView.store(bar.view);                 /* it opens again where it was left */
    };
    if (proc.uiView.load() != 0) { bar.view = juce::jlimit(0, 2, proc.uiView.load()); bar.onStudio(); }
    if (std::getenv("HZ_STUDIO") != nullptr) { bar.view = 1; bar.onStudio(); }   /* (the snapshot tool's) */
    if (std::getenv("HZ_EDIT") != nullptr) { bar.view = 2; bar.onStudio(); }
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)hzui::Panel::W, (float)hzui::Panel::H, juce::Colour(0xffa8161a),
                                           juce::Colour(0xff0b0a12), &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = hzui::Panel::W, H = hzui::Panel::H + hzui::Bar::H;
    /* as large as fits the screen at most */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the size it was left at - read before the limits below resize the empty window; a new instance: the size last
     * used anywhere */
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    /* the first time: at most 100 %, at most ~70 % of the screen (hosts add their own frame) */
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72));
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        double sc = juce::jlimit(0.4, fit, (double)getWidth() / hzui::Panel::W + d);
        setSize((int)std::lround(hzui::Panel::W * sc), (int)std::lround((hzui::Panel::H + hzui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("HERZRASEN"));
    addAndMakeVisible(help);
    help.place(0.8709f, 0.023f, 0.014f);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        juce::String l; f.param = hzui::Panel::tipParam(c, l); f.label = l;
        return f;
    });
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on, HiDPI included */
}

HzEditor::~HzEditor()
{
    /* (the size, once more on closing: the next instance opens as large as this one was left) */
    winsize::remember((double)proc.uiScale.load());
}

void HzEditor::resized()
{
    help.place(0.8709f, 0.023f, 0.014f);
    float s = (float)getWidth() / (float)hzui::Panel::W;
    int barH = (int)std::lround(hzui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, hzui::Panel::W, hzui::Bar::H);
    holder.setBounds(0, barH, getWidth(), juce::jmax(1, getHeight() - barH));
    panel.setBounds(0, 0, hzui::Panel::W, hzui::Panel::H);
    studio.setBounds(0, 0, hzui::Panel::W, hzui::Panel::H);
    edit.setBounds(0, 0, hzui::Panel::W, hzui::Panel::H);
    if (zoom)
        zoom->resized();
    studio.setTransform(panel.getTransform());
    edit.setTransform(panel.getTransform());
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember((double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<hzui::Shared> r0;
};

} // namespace

juce::AudioProcessorEditor *HzProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new HzEditor(*this); }
