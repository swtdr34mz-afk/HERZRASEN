/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Studio.h"
#include "Panel.h"

using namespace hz;

namespace hzui
{
namespace
{
constexpr float TOP = 70.0f, ROW = 58.0f, NAME_X = 24.0f, MUTE_X = 112.0f, GRID_X = 160.0f, CELL = 50.0f;
constexpr float KNOB_X = GRID_X + 16 * CELL + 30.0f, KNOB_W = 82.0f;
constexpr float BOT = TOP + NTR * ROW + 18.0f;
const juce::Colour BG(0xff121318), LINE(0xff23252d), TXT(0xffe9eef0), DIMT(0xff7d8590), CY(0xff00d4ff), PU(0xffc04dff);
const char *const KN[5] = {"CUT", "RES", "DEC", "DRV", "LEV"};
const int KTP[5] = {TP_F_FRQ, TP_F_RES, TP_A_DEC, TP_A_OVR, TP_A_VOL};
juce::Rectangle<float> cellR(int t, int i) { return {GRID_X + (float)i * CELL + 2.0f, TOP + (float)t * ROW + 4.0f, CELL - 4.0f, ROW - 8.0f}; }
juce::Rectangle<float> knobR(int t, int k) { return {KNOB_X + (float)k * KNOB_W, TOP + (float)t * ROW + 10.0f, KNOB_W - 10.0f, ROW - 20.0f}; }
juce::Rectangle<float> pageR(int p) { return {GRID_X + (float)p * 70.0f, 22.0f, 62.0f, 30.0f}; }
const juce::Rectangle<float> MORPH(GRID_X, BOT + 20.0f, 560.0f, 34.0f), STOREB(GRID_X + 580.0f, BOT + 20.0f, 120.0f, 34.0f);
juce::Rectangle<float> mutateR(int t) { return {NAME_X + (float)t * 60.0f, BOT + 82.0f, 54.0f, 30.0f}; }
const juce::Rectangle<float> KITSAVE(1250.0f, BOT + 82.0f, 150.0f, 30.0f), KITLOAD(1410.0f, BOT + 82.0f, 150.0f, 30.0f);
} // namespace

Studio::Studio(HzProcessor &p) : proc(p)
{
    setSize(Panel::W, Panel::H);
    setWantsKeyboardFocus(true);
}

int Studio::knobParam(int t, int k) const { return k < 2 ? pidx(t, TP_SRC0 + k) : pidx(t, KTP[k - 2]); }

juce::String Studio::knobName(int t, int k) const
{
    if (k >= 2) return KN[k - 2];
    const char *n = MACH_KNOB[proc.machineOf(t)][k];
    return n && *n ? juce::String(n) : juce::String("-");
}

void Studio::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    const Pattern p = proc.current();
    g.setFont(font(15.0f, true));
    g.setColour(DIMT);
    g.drawText("STUDIO", juce::Rectangle<float>(NAME_X, 22.0f, 120.0f, 30.0f), juce::Justification::centredLeft);
    for (int pg = 0; pg < 4; ++pg) {
        auto r = pageR(pg);
        g.setColour(pg == page ? CY.withAlpha(0.25f) : LINE);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(pg == page ? CY : DIMT);
        g.drawText(juce::String(pg * 16 + 1) + "-" + juce::String(pg * 16 + 16), r, juce::Justification::centred);
    }
    g.setColour(DIMT);
    g.setFont(font(12.0f, false));
    g.drawText("click: trig  drag: velocity  right: hold for locks  ctrl: accent  shift: trigless  alt: mute", juce::Rectangle<float>(GRID_X + 300.0f, 22.0f, 520.0f, 30.0f),
               juce::Justification::centredRight);
    const uint32_t mutes = proc.mutes.load();
    const int sel = proc.selTrack.load();
    for (int t = 0; t < NTR; ++t) {
        const float y = TOP + (float)t * ROW;
        g.setColour(t == sel ? juce::Colour(0xff1b1e26) : (t & 1 ? juce::Colour(0xff15161c) : BG));
        g.fillRect(0.0f, y, (float)getWidth(), ROW);
        /* the name (its machine under it), the mute */
        g.setColour(t == sel ? CY : TXT);
        g.setFont(font(17.0f, true));
        g.drawText(TR_SHORT[t], juce::Rectangle<float>(NAME_X, y + 6.0f, 80.0f, 24.0f), juce::Justification::centredLeft);
        g.setColour(DIMT);
        g.setFont(font(10.5f, false));
        g.drawFittedText(juce::String(MACH_NAME[proc.machineOf(t)]).fromFirstOccurrenceOf(" ", false, false),
                         juce::Rectangle<int>((int)NAME_X, (int)y + 30, 84, 18), juce::Justification::centredLeft, 1, 0.8f);
        const bool muted = (mutes >> t) & 1;
        auto mr = juce::Rectangle<float>(MUTE_X, y + 15.0f, 34.0f, 28.0f);
        g.setColour(muted ? juce::Colour(0xff5a2020) : LINE);
        g.fillRoundedRectangle(mr, 4.0f);
        g.setColour(muted ? juce::Colour(0xffff8080) : DIMT);
        g.setFont(font(12.0f, true));
        g.drawText("M", mr, juce::Justification::centred);
        /* the steps */
        const auto &ts = p.t[t];
        const int now = proc.playing() ? proc.stepNow[t].load() : -1;
        for (int i = 0; i < 16; ++i) {
            const int s = page * 16 + i;
            auto r = cellR(t, i);
            const bool in = s < ts.length;
            const Step &st = ts.s[s];
            g.setColour(!in ? juce::Colour(0xff0e0f12) : (i / 4) & 1 ? juce::Colour(0xff1d1f27) : juce::Colour(0xff23262f));
            g.fillRoundedRectangle(r, 3.0f);
            if (in && st.type == TRIG_NOTE) {
                const float v = (st.vel == 255 ? proc.value(pidx(t, TP_T_VEL)) * 127.0f : (float)st.vel) / 127.0f;
                const auto c = st.mute ? DIMT : (st.accent ? juce::Colour(0xffffffff) : PU);
                g.setColour(c.withAlpha(0.35f));
                g.fillRoundedRectangle(r, 3.0f);
                g.setColour(c);
                g.fillRoundedRectangle(r.withTrimmedTop(r.getHeight() * (1.0f - v)), 3.0f);
            } else if (in && st.type == TRIG_LOCK) {
                g.setColour(PU.withAlpha(0.7f));
                g.drawRoundedRectangle(r.reduced(2.0f), 3.0f, 1.5f);
            }
            bool locks = false;
            for (const auto &l : st.lock) locks = locks || l.p != 255;
            if (in && locks) { g.setColour(juce::Colours::yellow.withAlpha(0.8f)); g.fillEllipse(r.getRight() - 9.0f, r.getY() + 3.0f, 5.0f, 5.0f); }
            if (s == now) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 2.0f); }
            if (t == lockT && s == lockS) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r.expanded(1.5f), 4.0f, 2.2f); }
        }
        /* the strip: the machine's first two knobs, cutoff, resonance, decay, drive, level */
        for (int k = 0; k < 7; ++k) {
            auto r = knobR(t, k);
            float v = proc.value(knobParam(t, k));
            const bool held = t == lockT && lockS >= 0;
            const int tp = hz::params()[(size_t)knobParam(t, k)].tp;
            const bool locked = held && p.t[t].s[lockS].hasLock(tp);
            if (locked) v = p.t[t].s[lockS].lockOr(tp, v);
            g.setColour(held ? juce::Colour(0xff2c2f3a) : LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(locked ? juce::Colours::yellow.withAlpha(0.6f) : CY.withAlpha(0.55f));
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * v), 3.0f);
            g.setColour(TXT);
            g.setFont(font(11.5f, true));
            g.drawFittedText(knobName(t, k), r.toNearestInt().reduced(4, 0), juce::Justification::centredLeft, 1, 0.75f);
            g.drawText(juce::String((int)std::lround(v * 127.0f)), r.reduced(4.0f, 0.0f), juce::Justification::centredRight);
        }
    }
    /* KIT MORPH and MUTATE */
    g.setColour(DIMT);
    g.setFont(font(13.0f, true));
    g.drawText("KIT MORPH", juce::Rectangle<float>(NAME_X, MORPH.getY(), 120.0f, MORPH.getHeight()), juce::Justification::centredLeft);
    const bool hasB = !proc.morphB.empty();
    const float m = proc.morph.load();
    g.setColour(LINE);
    g.fillRoundedRectangle(MORPH, 4.0f);
    g.setColour((hasB ? PU : DIMT).withAlpha(0.6f));
    g.fillRoundedRectangle(MORPH.withWidth(MORPH.getWidth() * m), 4.0f);
    g.setColour(TXT);
    g.drawText("A", MORPH.reduced(10.0f, 0.0f), juce::Justification::centredLeft);
    g.drawText(hasB ? "B" : "B (empty)", MORPH.reduced(10.0f, 0.0f), juce::Justification::centredRight);
    g.setColour(LINE);
    g.fillRoundedRectangle(STOREB, 4.0f);
    g.setColour(TXT);
    g.drawText("STORE B", STOREB, juce::Justification::centred);
    g.setColour(DIMT);
    g.setFont(font(11.0f, false));
    g.drawText("the knobs as they are: A - STORE B keeps them as B, then turn them on to a second kit and fade between",
               juce::Rectangle<float>(STOREB.getRight() + 16.0f, STOREB.getY(), 760.0f, STOREB.getHeight()), juce::Justification::centredLeft);
    g.setFont(font(13.0f, true));
    g.drawText("MUTATE", juce::Rectangle<float>(NAME_X, BOT + 58.0f, 200.0f, 20.0f), juce::Justification::centredLeft);
    for (int t = 0; t < NTR; ++t) {
        auto r = mutateR(t);
        g.setColour(LINE);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(TXT);
        g.drawText(TR_SHORT[t], r, juce::Justification::centred);
    }
    g.setColour(DIMT);
    g.setFont(font(11.0f, false));
    g.drawText("a click varies the track a little, Shift: more - undo: Ctrl/Cmd+Z", juce::Rectangle<float>(780.0f, BOT + 82.0f, 440.0f, 30.0f),
               juce::Justification::centredLeft);
    for (auto r : {KITSAVE, KITLOAD}) {
        g.setColour(LINE);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(TXT);
        g.setFont(font(13.0f, true));
        g.drawText(r == KITSAVE ? "EXPORT KIT" : "IMPORT KIT", r, juce::Justification::centred);
    }
}

Studio::Where Studio::at(juce::Point<float> q) const
{
    for (int pg = 0; pg < 4; ++pg) if (pageR(pg).contains(q)) return {H_PAGE, -1, pg};
    if (MORPH.contains(q)) return {H_MORPH, -1, -1};
    if (STOREB.contains(q)) return {H_STORE_B, -1, -1};
    if (KITSAVE.contains(q)) return {H_KIT_SAVE, -1, -1};
    if (KITLOAD.contains(q)) return {H_KIT_LOAD, -1, -1};
    for (int t = 0; t < NTR; ++t) {
        if (mutateR(t).contains(q)) return {H_MUTATE, t, -1};
        const float y = TOP + (float)t * ROW;
        if (q.y < y || q.y >= y + ROW) continue;
        if (q.x < MUTE_X) return {H_NAME, t, -1};
        if (q.x < GRID_X) return {H_MUTE, t, -1};
        for (int i = 0; i < 16; ++i) if (cellR(t, i).expanded(2.0f).contains(q)) return {H_STEP, t, i};
        for (int k = 0; k < 7; ++k) if (knobR(t, k).contains(q)) return {H_KNOB, t, k};
    }
    return {};
}

void Studio::mouseDown(const juce::MouseEvent &e)
{
    drag = at(e.position);
    dragStart = e.position.y;
    const int t = drag.track;
    switch (drag.what) {
    case H_PAGE: page = drag.idx; break;
    case H_NAME: proc.selTrack.store(t); proc.hit(t, 0.85f); break;
    case H_MUTE: proc.mutes.store(proc.mutes.load() ^ (1u << t)); break;
    case H_STORE_B: proc.storeMorphB(); break;
    case H_KIT_SAVE:
    case H_KIT_LOAD: {
        const bool save = drag.what == H_KIT_SAVE;
        const auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("HERZRASEN").getChildFile("Kits");
        dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser>(save ? "Export the kit" : "Import a kit", dir.getChildFile("kit.hzkit"), "*.hzkit");
        chooser->launchAsync(save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                  : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this, save](const juce::FileChooser &fc) {
                                 const auto f = fc.getResult();
                                 if (f == juce::File()) return;
                                 if (save) proc.exportKit(f.withFileExtension("hzkit"));
                                 else proc.importKit(f);
                                 repaint();
                             });
        break;
    }
    case H_MUTATE: proc.mutateTrack(t, e.mods.isShiftDown() ? 1.0f : 0.5f); break;
    case H_MORPH: proc.morph.store(juce::jlimit(0.0f, 1.0f, (e.position.x - MORPH.getX()) / MORPH.getWidth())); break;
    case H_KNOB: {
        dragStart = e.position.x;
        const int pi = knobParam(t, drag.idx), tp = hz::params()[(size_t)pi].tp;
        dragVal = proc.value(pi);
        if (t == lockT && lockS >= 0) {   /* a held step: its lock (double click: the lock goes) */
            const int s = lockS;
            dragVal = proc.current().t[t].s[s].lockOr(tp, dragVal);
            if (e.getNumberOfClicks() > 1) { proc.editCurrent([&](Pattern &p) { p.t[t].s[s].clearLock(tp); }); drag = {}; }
        } else if (e.getNumberOfClicks() > 1) proc.setValue(pi, hz::params()[(size_t)pi].def);
        break;
    }
    case H_STEP: {
        const int s = page * 16 + drag.idx;
        if (e.mods.isPopupMenu()) {   /* hold the step (again: let go): the strip's knobs now write its locks */
            const bool same = lockT == t && lockS == s;
            lockT = same ? -1 : t;
            lockS = same ? -1 : s;
            drag = {};
            repaint();
            return;
        }
        proc.editCurrent([&](Pattern &p) {
            Step &st = p.t[t].s[s];
            if (e.mods.isPopupMenu()) return;
            if (e.mods.isCommandDown()) { if (st.type == TRIG_NONE) st.type = TRIG_NOTE; st.accent = !st.accent; }
            else if (e.mods.isAltDown()) st.mute = !st.mute;
            else if (e.mods.isShiftDown()) st.type = st.type == TRIG_LOCK ? TRIG_NONE : TRIG_LOCK;
            else if (st.type == TRIG_NOTE) st.clear();
            else st.type = TRIG_NOTE;
        });
        const Step st = proc.current().t[t].s[s];
        dragVal = (st.vel == 255 ? proc.value(pidx(t, TP_T_VEL)) * 127.0f : (float)st.vel);
        break;
    }
    default: break;
    }
    repaint();
}

void Studio::mouseDrag(const juce::MouseEvent &e)
{
    const int t = drag.track;
    if (drag.what == H_MORPH) proc.morph.store(juce::jlimit(0.0f, 1.0f, (e.position.x - MORPH.getX()) / MORPH.getWidth()));
    else if (drag.what == H_KNOB) {
        const float fine = e.mods.isAltDown() ? 0.2f : 1.0f;
        const float nv = juce::jlimit(0.0f, 1.0f, dragVal + (e.position.x - dragStart) / KNOB_W * fine);
        if (t == lockT && lockS >= 0) {
            const int s = lockS, tp = hz::params()[(size_t)knobParam(t, drag.idx)].tp;
            proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; if (st.type == TRIG_NONE) st.type = TRIG_LOCK; st.setLock(tp, nv); });
        } else proc.setValue(knobParam(t, drag.idx), nv);
    } else if (drag.what == H_STEP && std::fabs(e.position.y - dragStart) > 3.0f) {
        const int s = page * 16 + drag.idx;
        const int v = juce::jlimit(1, 127, (int)std::lround(dragVal + (dragStart - e.position.y) * 1.5f));
        proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; if (st.type == TRIG_NONE) st.type = TRIG_NOTE; st.vel = (uint8_t)v; });
    } else return;
    repaint();
}

void Studio::mouseUp(const juce::MouseEvent &) { drag = {}; }
} // namespace hzui
