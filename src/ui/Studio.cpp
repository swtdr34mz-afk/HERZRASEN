/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Studio.h"
#include "../PadAudition.h"
#include "Panel.h"

using namespace hz;

namespace hzui
{
namespace
{
/* the layout (panel units) */
constexpr float TOP = 70.0f, ROW = 52.0f, NAME_X = 18.0f, METER_X = 90.0f, MUTE_X = 102.0f, SOLO_X = 132.0f;
constexpr float GRID_X = 166.0f, CELL = 50.0f, KNOB_X = 990.0f, KNOB_W = 86.0f;
constexpr float GRID_B = TOP + NTR * ROW;
constexpr float LANE_Y = GRID_B + 8.0f, LANE_H = 66.0f;
constexpr float BOT_Y = LANE_Y + LANE_H + 12.0f;
constexpr float RIGHT_Y = LANE_Y;
const juce::Colour BG(0xff121318), LINE(0xff23252d), TXT(0xffe9eef0), DIMT(0xff7d8590), CY(0xff00d4ff), PU(0xffc04dff);
const juce::Colour YEL(0xffffd84a);
const char *const KN[5] = {"CUT", "RES", "DEC", "DRV", "LEV"};
const int KTP[5] = {TP_F_FRQ, TP_F_RES, TP_A_DEC, TP_A_OVR, TP_A_VOL};
const char *const FIELD[10] = {"NOTE", "VEL", "LEN", "COND", "A", "B", "MICRO", "RETRIG", "R.LEN", "SOUND"};

juce::Rectangle<float> cellR(int t, int i) { return {GRID_X + (float)i * CELL + 2.0f, TOP + (float)t * ROW + 4.0f, CELL - 4.0f, ROW - 8.0f}; }
juce::Rectangle<float> knobR(int t, int k) { return {KNOB_X + (float)k * KNOB_W, TOP + (float)t * ROW + 10.0f, KNOB_W - 8.0f, ROW - 20.0f}; }
juce::Rectangle<float> pageR(int p) { return {150.0f + (float)p * 58.0f, 16.0f, 52.0f, 34.0f}; }
const juce::Rectangle<float> PADS_R(386.0f, 16.0f, 58.0f, 34.0f), SEL_R(450.0f, 16.0f, 50.0f, 34.0f);
juce::Rectangle<float> bankR(int b) { return {512.0f + (float)b * 24.0f, 16.0f, 22.0f, 34.0f}; }
juce::Rectangle<float> tileR(int i) { return {712.0f + (float)i * 34.0f, 10.0f, 31.0f, 46.0f}; }
juce::Rectangle<float> varR(int v) { return {1270.0f + (float)v * 34.0f, 16.0f, 31.0f, 34.0f}; }
const juce::Rectangle<float> TEMPO_R(1412.0f, 16.0f, 84.0f, 34.0f), GROOVE_R(1502.0f, 16.0f, 86.0f, 34.0f);
const juce::Rectangle<float> LANE_NAME_R(NAME_X, LANE_Y, GRID_X - NAME_X - 10.0f, LANE_H);
juce::Rectangle<float> laneCell(int i) { return {GRID_X + (float)i * CELL + 2.0f, LANE_Y, CELL - 4.0f, LANE_H}; }
const juce::Rectangle<float> MORPH(GRID_X, BOT_Y, 520.0f, 30.0f), STOREB(GRID_X + 530.0f, BOT_Y, 92.0f, 30.0f);
const juce::Rectangle<float> KITSAVE(GRID_X + 630.0f, BOT_Y, 82.0f, 30.0f), KITLOAD(GRID_X + 718.0f, BOT_Y, 82.0f, 30.0f);
juce::Rectangle<float> mutateR(int t) { return {GRID_X + (float)t * 66.75f, BOT_Y + 44.0f, 62.0f, 30.0f}; }
juce::Rectangle<float> fieldR(int f) { return {KNOB_X + (float)(f % 5) * 120.0f, RIGHT_Y + 26.0f + (float)(f / 5) * 44.0f, 112.0f, 38.0f}; }
juce::Rectangle<float> histR(int i) { return {KNOB_X, RIGHT_Y + 24.0f + (float)i * 22.0f, 600.0f, 20.0f}; }
juce::Rectangle<float> padR(int t)   /* the pads view: as they lie on the panel (1-4 at the bottom) */
{
    const int col = t % 4, row = 2 - t / 4;
    return {GRID_X + 10.0f + (float)col * 198.0f, TOP + 8.0f + (float)row * 204.0f, 186.0f, 192.0f};
}
/* the SEQ view's type, a size up from the first version: readable at the default window size */
juce::Font sfont(float size, bool bold) { return font(size * 1.18f, bold); }
float lenX(int len, int page) { return GRID_X + (float)(len - page * 16) * CELL; }
} // namespace

Studio::Studio(HzProcessor &p) : proc(p)
{
    setSize(Panel::W, Panel::H);
    setWantsKeyboardFocus(true);
}

bool Studio::anySel() const
{
    for (const auto &r : sel) for (bool b : r) if (b) return true;
    return false;
}

int Studio::knobParam(int t, int k) const { return k < 2 ? pidx(t, TP_SRC0 + k) : pidx(t, KTP[k - 2]); }

juce::String Studio::knobName(int t, int k) const
{
    if (k >= 2) return KN[k - 2];
    const char *n = MACH_KNOB[proc.machineOf(t)][k];
    return n && *n ? juce::String(n) : juce::String("-");
}

void Studio::timerCallback()
{
    /* the trigs that really played: they flash */
    const auto now = juce::Time::getMillisecondCounter();
    for (int t = 0; t < NTR; ++t) {
        const uint32_t n = proc.firedNum(t);
        if (n != seenFired[t]) { seenFired[t] = n; flashStep[t] = proc.firedStep(t); flashUntil[t] = now + 110; }
    }
    /* the bank's tiles, now and then */
    if (++tick % 10 == 1)
        for (int i = 0; i < 16; ++i) {
            const Pattern p = proc.pattern(bank * 16 + i);
            for (int t = 0; t < NTR; ++t) {
                uint16_t b = 0;
                for (int s = 0; s < 16; ++s) if (p.t[t].s[s].type == TRIG_NOTE) b = (uint16_t)(b | (1u << s));
                preview[(size_t)i][(size_t)t] = b;
            }
        }
    /* (only drawn when something moves: playing, an edit, a flash, the mouse on it - otherwise three times a second) */
    bool flashing = false;
    for (int t = 0; t < NTR; ++t) flashing = flashing || now < flashUntil[t] + 40;
    const int ver = proc.patternVersion();
    if (proc.showsPlay() || flashing || ver != lastVer || isMouseOverOrDragging(true) || tick % 10 == 0) repaint();
    lastVer = ver;
}

/* ------------------------------------------------------------------------------------------- the picture */
void Studio::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    const Pattern p = proc.current();
    const auto now = juce::Time::getMillisecondCounter();
    auto button = [&](juce::Rectangle<float> r, const juce::String &s, bool on, float fs = 13.0f) {
        g.setColour(on ? CY.withAlpha(0.25f) : LINE);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? CY : TXT);
        g.setFont(sfont(fs, true));
        g.drawFittedText(s, r.toNearestInt(), juce::Justification::centred, 1, 0.75f);
    };
    g.setColour(DIMT);
    g.setFont(sfont(15.0f, true));
    g.drawText("SEQ", juce::Rectangle<float>(NAME_X, 16.0f, 120.0f, 34.0f), juce::Justification::centredLeft);
    for (int pg = 0; pg < 4; ++pg) button(pageR(pg), juce::String(pg * 16 + 1) + "-" + juce::String(pg * 16 + 16), pg == page && !padsView, 12.0f);
    button(PADS_R, "PADS", padsView);
    button(SEL_R, "SEL", selMode);
    const int cur = proc.curPat.load();
    for (int b = 0; b < 8; ++b) button(bankR(b), juce::String::charToString((juce::juce_wchar)('A' + b)), b == bank, 12.0f);
    for (int i = 0; i < 16; ++i) {
        const int pi = bank * 16 + i;
        auto r = tileR(i);
        g.setColour(pi == cur ? juce::Colour(0xff26303a) : LINE);
        g.fillRoundedRectangle(r, 3.0f);
        if (pi == cur) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 1.5f); }
        if (proc.nextPat.load() == pi) { g.setColour(YEL); g.drawRoundedRectangle(r, 3.0f, 1.2f); }
        if (tileDrop == i) { g.setColour(YEL); g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 2.2f); }   /* a pattern dragged here lands here */
        const auto &pv = preview[(size_t)i];
        g.setColour((pi == cur ? PU : DIMT).withAlpha(0.9f));
        for (int t = 0; t < NTR; ++t)
            for (int s = 0; s < 16; ++s)
                if ((pv[(size_t)t] >> s) & 1) g.fillRect(r.getX() + 2.0f + (float)s * 1.68f, r.getY() + 9.0f + (float)t * 3.0f, 1.3f, 2.2f);
        g.setColour(DIMT);
        g.setFont(sfont(8.5f, true));
        g.drawText(juce::String(i + 1), r.withHeight(11.0f), juce::Justification::centred);
    }
    const auto vit = proc.variants.find(cur);
    for (int v = 0; v < 4; ++v) {
        const bool has = vit != proc.variants.end() && vit->second[(size_t)v] != nullptr;
        button(varR(v), juce::String::charToString((juce::juce_wchar)('A' + v)), false, 12.0f);
        if (has) { g.setColour(PU); g.fillEllipse(varR(v).getRight() - 9.0f, varR(v).getY() + 4.0f, 5.0f, 5.0f); }
    }
    const float sw = proc.value(gidx(G_SWING));
    button(GROOVE_R, "GROOVE " + juce::String((int)std::lround(50.0f + sw * 30.0f)) + "%", false, 12.0f);
    button(TEMPO_R, juce::String(proc.bpmNow.load(), 1) + " BPM", drag.what == H_TEMPO, 12.0f);   /* drag: the tempo */

    const uint32_t mutes = proc.mutes.load(), solos = proc.solos.load();
    const int selT = proc.selTrack.load();
    for (int t = 0; t < NTR; ++t) {
        const float y = TOP + (float)t * ROW;
        g.setColour(t == selT ? juce::Colour(0xff1b1e26) : (t & 1 ? juce::Colour(0xff15161c) : BG));
        g.fillRect(0.0f, y, (float)getWidth(), ROW);
        g.setColour(t == selT ? CY : TXT);
        g.setFont(sfont(17.0f, true));
        g.drawText(TR_SHORT[t], juce::Rectangle<float>(NAME_X, y + 5.0f, 70.0f, 24.0f), juce::Justification::centredLeft);
        g.setColour(DIMT);
        g.setFont(sfont(10.0f, false));
        g.drawFittedText(juce::String(MACH_NAME[proc.machineOf(t)]).fromFirstOccurrenceOf(" ", false, false),
                         juce::Rectangle<int>((int)NAME_X, (int)y + 28, 70, 16), juce::Justification::centredLeft, 1, 0.75f);
        {   /* the meter: its voice's level */
            const float lv = juce::jlimit(0.0f, 1.0f, proc.level[TR_VOICE[t]].load() * 1.4f);
            auto mr = juce::Rectangle<float>(METER_X, y + 8.0f, 6.0f, ROW - 16.0f);
            g.setColour(LINE);
            g.fillRect(mr);
            g.setColour(lv > 0.9f ? juce::Colour(0xffff6060) : CY);
            g.fillRect(mr.withTrimmedTop(mr.getHeight() * (1.0f - lv)));
        }
        const bool muted = (mutes >> t) & 1, solo = (solos >> t) & 1;
        auto mr = juce::Rectangle<float>(MUTE_X, y + 13.0f, 26.0f, 26.0f), sr = juce::Rectangle<float>(SOLO_X, y + 13.0f, 26.0f, 26.0f);
        g.setColour(muted ? juce::Colour(0xff5a2020) : LINE); g.fillRoundedRectangle(mr, 4.0f);
        g.setColour(solo ? juce::Colour(0xff5a5020) : LINE); g.fillRoundedRectangle(sr, 4.0f);
        g.setFont(sfont(12.0f, true));
        g.setColour(muted ? juce::Colour(0xffff8080) : DIMT); g.drawText("M", mr, juce::Justification::centred);
        g.setColour(solo ? YEL : DIMT); g.drawText("S", sr, juce::Justification::centred);
        if (!padsView) {
            const auto &ts = p.t[t];
            const int playing = proc.showsPlay() ? proc.stepNow[t].load() : -1;
            for (int i = 0; i < 16; ++i) {
                const int s = page * 16 + i;
                auto r = cellR(t, i);
                const bool in = s < ts.length;
                const Step &st = ts.s[s];
                g.setColour(!in ? juce::Colour(0xff0e0f12) : (i / 4) & 1 ? juce::Colour(0xff1d1f27) : juce::Colour(0xff23262f));
                g.fillRoundedRectangle(r, 3.0f);
                auto tr = r.translated(juce::jlimit(-CELL * 0.45f, CELL * 0.45f, (float)st.micro / 24.0f * CELL), 0.0f);   /* micro timing */
                if (in && st.type == TRIG_NOTE) {
                    const float v = (st.vel == 255 ? proc.value(pidx(t, TP_T_VEL)) * 127.0f : (float)st.vel) / 127.0f;
                    const auto c = st.mute ? DIMT : (st.accent ? juce::Colour(0xffffffff) : PU);
                    g.setColour(c.withAlpha(0.3f));
                    g.fillRoundedRectangle(tr, 3.0f);
                    g.setColour(c);
                    g.fillRoundedRectangle(tr.withTrimmedTop(tr.getHeight() * (1.0f - v)), 3.0f);
                } else if (in && st.type == TRIG_LOCK) {
                    g.setColour(PU.withAlpha(0.7f));
                    g.drawRoundedRectangle(tr.reduced(2.0f), 3.0f, 1.5f);
                }
                if (in && st.type != TRIG_NONE && st.cond != C_NONE) {   /* the condition, written on it */
                    g.setColour(juce::Colours::black.withAlpha(0.55f));
                    g.fillRect(tr.withTop(tr.getBottom() - 16.0f));
                    g.setColour(YEL);
                    g.setFont(sfont(11.0f, true));
                    g.drawFittedText(juce::String(condText(st.cond, st.condA, st.condB)), tr.withTop(tr.getBottom() - 16.0f).toNearestInt(),
                                     juce::Justification::centred, 1, 0.6f);
                }
                if (in && st.retrig) { g.setColour(TXT.withAlpha(0.8f)); for (int k = 0; k < 3; ++k) g.fillRect(tr.getX() + 4.0f + (float)k * 4.0f, tr.getY() + 3.0f, 2.0f, 5.0f); }
                bool locks = false;
                for (const auto &l : st.lock) locks = locks || l.p != 255;
                if (in && locks) { g.setColour(YEL); g.fillEllipse(tr.getRight() - 9.0f, tr.getY() + 3.0f, 5.0f, 5.0f); }
                if (in && st.type == TRIG_NONE && (locks || st.cond != C_NONE)) {   /* off, but its locks wait: a click brings them back */
                    g.setColour(YEL.withAlpha(0.45f));
                    g.drawEllipse(tr.getCentreX() - 3.0f, tr.getCentreY() - 3.0f, 6.0f, 6.0f, 1.2f);
                }
                if (t == insT && s == insS && lockS < 0) { g.setColour(TXT.withAlpha(0.55f)); g.drawRoundedRectangle(r.expanded(1.0f), 4.0f, 1.2f); }
                if (s == flashStep[t] && now < flashUntil[t]) { g.setColour(juce::Colours::white.withAlpha(0.35f)); g.fillRoundedRectangle(tr.expanded(1.0f), 4.0f); }
                if (s == playing) { g.setColour(CY); g.drawRoundedRectangle(r, 3.0f, 2.0f); }
                if (sel[t][s]) { g.setColour(YEL); g.drawRoundedRectangle(r.expanded(1.0f), 4.0f, 1.6f); }
                if (t == lockT && s == lockS) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r.expanded(1.5f), 4.0f, 2.2f); }
            }
            const float hx = lenX(ts.length, page);   /* the track's end: a handle */
            if (hx >= GRID_X && hx <= GRID_X + 16 * CELL) { g.setColour(CY.withAlpha(0.8f)); g.fillRoundedRectangle(hx - 2.0f, y + 6.0f, 4.0f, ROW - 12.0f, 2.0f); }
        }
        for (int k = 0; k < 7; ++k) {   /* the strip */
            auto r = knobR(t, k);
            float v = proc.value(knobParam(t, k));
            const bool held = t == lockT && lockS >= 0;
            const int tp = hz::params()[(size_t)knobParam(t, k)].tp;
            const bool locked = held && p.t[t].s[lockS].hasLock(tp);
            if (locked) v = p.t[t].s[lockS].lockOr(tp, v);
            g.setColour(held ? juce::Colour(0xff2c2f3a) : LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(locked ? YEL.withAlpha(0.6f) : CY.withAlpha(0.5f));
            g.fillRoundedRectangle(r.withWidth(r.getWidth() * v), 3.0f);
            g.setColour(t == selT && k == laneK ? YEL : TXT);
            g.setFont(sfont(11.5f, true));
            g.drawFittedText(knobName(t, k), r.toNearestInt().reduced(4, 0), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour(TXT);
            g.drawText(juce::String((int)std::lround(v * 127.0f)), r.reduced(4.0f, 0.0f), juce::Justification::centredRight);
        }
    }
    if (padsView)
        for (int t = 0; t < NTR; ++t) {
            auto r = padR(t);
            const bool hit = now < flashUntil[t];
            g.setColour(juce::Colour(0xff0a2a33).interpolatedWith(CY, hit ? 0.8f : 0.25f));
            g.fillRoundedRectangle(r, 8.0f);
            g.setColour(CY.withAlpha(0.6f));
            g.drawRoundedRectangle(r, 8.0f, 1.5f);
            g.setColour(TXT);
            g.setFont(sfont(22.0f, true));
            g.drawText(juce::String(t + 1) + "  " + TR_SHORT[t], r.reduced(12.0f), juce::Justification::topLeft);
            g.setColour(DIMT);
            g.setFont(sfont(11.0f, false));
            g.drawText("higher = louder", r.reduced(12.0f), juce::Justification::bottomLeft);
        }
    {   /* the lock lane */
        const int pi = knobParam(selT, laneK), tp = hz::params()[(size_t)pi].tp;
        g.setColour(LINE);
        g.fillRoundedRectangle(LANE_NAME_R, 4.0f);
        g.setColour(YEL);
        g.setFont(sfont(12.0f, true));
        g.drawFittedText("LANE\n" + juce::String(TR_SHORT[selT]) + " " + knobName(selT, laneK), LANE_NAME_R.toNearestInt().reduced(6, 4),
                         juce::Justification::centredLeft, 2, 0.8f);
        const float base = proc.value(pi);
        const auto &ts = p.t[selT];
        for (int i = 0; i < 16; ++i) {
            const int s = page * 16 + i;
            auto r = laneCell(i);
            g.setColour(s < ts.length ? juce::Colour(0xff1a1c23) : juce::Colour(0xff0e0f12));
            g.fillRect(r);
            if (ts.s[s].hasLock(tp)) {
                const float v = ts.s[s].lockOr(tp, base);
                g.setColour(YEL);
                g.fillRect(r.withTrimmedTop(r.getHeight() * (1.0f - v)));
            }
        }
        g.setColour(CY.withAlpha(0.6f));
        g.fillRect(GRID_X, LANE_Y + LANE_H * (1.0f - base) - 0.5f, 16 * CELL, 1.0f);
    }
    {   /* below */
        g.setColour(DIMT);
        g.setFont(sfont(12.5f, true));
        g.drawText("KIT MORPH", juce::Rectangle<float>(NAME_X, MORPH.getY(), 140.0f, MORPH.getHeight()), juce::Justification::centredLeft);
        g.drawText("MUTATE", juce::Rectangle<float>(NAME_X, mutateR(0).getY(), 140.0f, 30.0f), juce::Justification::centredLeft);
        const bool hasB = !proc.morphB.empty();
        g.setColour(LINE);
        g.fillRoundedRectangle(MORPH, 4.0f);
        g.setColour((hasB ? PU : DIMT).withAlpha(0.6f));
        g.fillRoundedRectangle(MORPH.withWidth(MORPH.getWidth() * proc.morph.load()), 4.0f);
        g.setColour(TXT);
        g.drawText("A", MORPH.reduced(10.0f, 0.0f), juce::Justification::centredLeft);
        g.drawText(hasB ? "B" : "B (empty: STORE B)", MORPH.reduced(10.0f, 0.0f), juce::Justification::centredRight);
        button(STOREB, "STORE B", false, 12.0f);
        button(KITSAVE, "EXPORT", false, 12.0f);
        button(KITLOAD, "IMPORT", false, 12.0f);
        for (int t = 0; t < NTR; ++t) button(mutateR(t), TR_SHORT[t], false, 12.0f);
    }
    g.setColour(DIMT);
    g.setFont(sfont(12.5f, true));
    if (lockS >= 0 || anySel() || insS >= 0) {   /* the STEP panel */
        int n = 0;
        for (const auto &r : sel) for (bool b : r) n += b ? 1 : 0;
        const Step *stp = lockS >= 0 ? &p.t[lockT].s[lockS] : nullptr;
        for (int t = 0; t < NTR && !stp; ++t) for (int s = 0; s < 64; ++s) if (sel[t][s]) { stp = &p.t[t].s[s]; break; }
        if (!stp) stp = &p.t[insT].s[insS];
        const Step &st = *stp;
        g.drawText(lockS >= 0 ? "STEP " + juce::String(lockS + 1) + "  " + TR_SHORT[lockT] + "   held: knobs lock it - drag a field, click COND, ESC"
                   : n > 0 ? juce::String(n) + " STEPS SELECTED   (a field sets them all - arrows move, Del clears)"
                           : "STEP " + juce::String(insS + 1) + "  " + TR_SHORT[insT] + "   drag a field up/down, click COND for the list, ESC: history",
                   juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f), juce::Justification::centredLeft);
        for (int f = 0; f < 10; ++f) {
            auto r = fieldR(f);
            g.setColour(LINE);
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(DIMT);
            g.setFont(sfont(10.0f, true));
            g.drawText(FIELD[f], r.reduced(6.0f, 3.0f), juce::Justification::topLeft);
            g.setColour(TXT);
            g.setFont(sfont(15.0f, true));
            g.drawFittedText(fieldText(st, f), r.reduced(6, 3).toNearestInt(), juce::Justification::bottomRight, 1, 0.7f);
        }
        if (lockS >= 0) {
            juce::String ls;
            for (const auto &l : st.lock)
                if (l.p != 255) ls << hz::params()[(size_t)pidx(lockT, l.p)].label << " " << (int)std::lround(l.v * 127.0f) << "   ";
            g.setColour(YEL);
            g.setFont(sfont(11.0f, true));
            g.drawFittedText(ls.isEmpty() ? juce::String("no locks: drag a knob of the strip") : "LOCKS  " + ls,
                             juce::Rectangle<int>((int)KNOB_X, (int)RIGHT_Y + 116, 600, 16), juce::Justification::centredLeft, 1, 0.7f);
        }
    } else {   /* the history */
        g.drawText("HISTORY   (click: back to there)", juce::Rectangle<float>(KNOB_X, RIGHT_Y, 600.0f, 20.0f), juce::Justification::centredLeft);
        const int n = (int)proc.undoLabels.size();
        for (int i = 0; i < juce::jmin(8, n); ++i) {
            auto r = histR(i);
            g.setColour(i == 0 ? LINE.brighter(0.15f) : LINE);
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(i == 0 ? TXT : DIMT);
            g.setFont(sfont(11.5f, i == 0));
            g.drawText(proc.undoLabels[(size_t)(n - 1 - i)], r.reduced(8.0f, 0.0f), juce::Justification::centredLeft);
        }
        if (n == 0) { g.setColour(DIMT.withAlpha(0.6f)); g.drawText("nothing yet", histR(0).reduced(8.0f, 0.0f), juce::Justification::centredLeft); }
    }
    if (drag.what == H_STEP && selMode && isMouseButtonDown()) {
        g.setColour(YEL.withAlpha(0.15f));
        g.fillRect(juce::Rectangle<float>(downPos, getMouseXYRelative().toFloat()));
    }
}

/* ------------------------------------------------------------------------------------------- the fields */
int Studio::fieldGet(const Step &s, int f) const
{
    switch (f) {
    case 0: return s.note == 127 ? -25 : s.note;
    case 1: return s.vel == 255 ? 0 : s.vel;
    case 2: return s.len == 255 ? -1 : s.len;
    case 3: return s.cond;
    case 4: return s.condA;
    case 5: return s.condB;
    case 6: return s.micro;
    case 7: return s.retrig ? s.rtrRate + 1 : 0;
    case 8: return s.rtrLen;
    default: return s.sound;
    }
}

juce::String Studio::fieldText(const Step &s, int f) const
{
    const int v = fieldGet(s, f);
    switch (f) {
    case 0: return v == -25 ? "TRK" : (v > 0 ? "+" : "") + juce::String(v);
    case 1: return v == 0 ? "TRK" : juce::String(v);
    case 2: return v < 0 ? "TRK" : juce::String(v);
    case 3: return s.cond == C_NONE ? "-" : juce::String(condText(s.cond, s.condA, s.condB));
    case 7: return v == 0 ? "OFF" : "1/" + juce::String(RTR_RATES[v - 1]);
    case 8: return juce::String(v / 4.0f, 2);
    case 9: return v < 0 ? "-" : juce::String(v + 1);
    default: return juce::String(v);
    }
}

void Studio::forTargets(const std::function<void(Step &, int)> &fn, const juce::String &what)
{
    const int lt = lockT, ls = lockS;
    bool selCopy[NTR][64];
    std::memcpy(selCopy, sel, sizeof sel);
    const bool anyS = anySel();
    const int it = insT, is = insS;
    proc.editCurrent([&](Pattern &p) {
        if (ls >= 0) fn(p.t[lt].s[ls], lt);
        else if (anyS)
            for (int t = 0; t < NTR; ++t) for (int s = 0; s < 64; ++s) { if (selCopy[t][s]) fn(p.t[t].s[s], t); }
        else if (is >= 0) fn(p.t[it].s[is], it);
    }, what);
}

void Studio::condMenu()
{
    juce::PopupMenu m, pct, fpct, every, from, before;
    auto set = [this](int c, int a, int b) {
        forTargets([=](Step &s, int) { s.cond = (uint8_t)c; s.condA = (uint8_t)a; s.condB = (uint8_t)b; if (s.type == TRIG_NONE) s.type = TRIG_NOTE; },
                   "CONDITION " + juce::String(condText((uint8_t)c, (uint8_t)a, (uint8_t)b)));
        repaint();
    };
    m.addItem("- (always)", [=] { set(C_NONE, 0, 0); });
    for (int i = 0; i < 21; ++i) pct.addItem(juce::String(PCT_VALUES[i]) + " %", [=] { set(C_PCT, i, 0); });
    m.addSubMenu("Chance", pct);
    for (int b = 2; b <= 8; ++b) for (int a = 1; a <= b; ++a) every.addItem(juce::String(a) + ":" + juce::String(b) + "   (loop " + juce::String(a) + " of every " + juce::String(b) + ")", [=] { set(C_AB, a, b); });
    m.addSubMenu("Every ... loops (A:B)", every);
    m.addSeparator();
    for (int c : {C_FILL, C_NFILL, C_PRE, C_NPRE, C_NEI, C_NNEI, C_1ST, C_N1ST}) m.addItem(COND_NAME[c], [=] { set(c, 0, 0); });
    m.addSeparator();
    for (int i = 0; i < 21; ++i) fpct.addItem(juce::String(PCT_VALUES[i]) + " % while FILL", [=] { set(C_FILLPCT, i, 0); });
    m.addSubMenu("Chance only in FILL", fpct);
    for (int a = 1; a <= 8; ++a) from.addItem("from loop " + juce::String(a), [=] { set(C_GE, a, 0); });
    for (int a = 1; a <= 8; ++a) before.addItem("before loop " + juce::String(a), [=] { set(C_LT, a, 0); });
    m.addSubMenu("From loop ...", from);
    m.addSubMenu("Before loop ...", before);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}

void Studio::fieldSet(int f, int v)
{
    forTargets([&](Step &s, int) {
        switch (f) {
        case 0: s.note = (int8_t)(v <= -25 ? 127 : juce::jlimit(-24, 24, v)); break;
        case 1: s.vel = (uint8_t)(v <= 0 ? 255 : juce::jlimit(1, 127, v)); break;
        case 2: s.len = (uint8_t)(v < 0 ? 255 : juce::jlimit(0, 127, v)); break;
        case 3: s.cond = (uint8_t)juce::jlimit(0, (int)NCOND - 1, v); break;
        case 4: s.condA = (uint8_t)juce::jlimit(0, 99, v); break;
        case 5: s.condB = (uint8_t)juce::jlimit(0, 99, v); break;
        case 6: s.micro = (int8_t)juce::jlimit(-23, 23, v); break;
        case 7: s.retrig = v > 0; if (v > 0) s.rtrRate = (uint8_t)juce::jlimit(0, 16, v - 1); break;
        case 8: s.rtrLen = (uint8_t)juce::jlimit(1, 255, v); break;
        default: s.sound = (int16_t)juce::jlimit(-1, NPOOL - 1, v); break;
        }
        if (s.type == TRIG_NONE) s.type = TRIG_NOTE;
    }, juce::String(FIELD[f]));
}

/* ------------------------------------------------------------------------------------------- where */
Studio::Where Studio::at(juce::Point<float> q) const
{
    for (int pg = 0; pg < 4; ++pg) if (pageR(pg).contains(q)) return {H_PAGE, -1, pg};
    if (PADS_R.contains(q)) return {H_PADS, -1, -1};
    if (SEL_R.contains(q)) return {H_SEL, -1, -1};
    for (int b = 0; b < 8; ++b) if (bankR(b).contains(q)) return {H_BANK, -1, b};
    for (int i = 0; i < 16; ++i) if (tileR(i).contains(q)) return {H_TILE, -1, i};
    for (int v = 0; v < 4; ++v) if (varR(v).contains(q)) return {H_VAR, -1, v};
    if (GROOVE_R.contains(q)) return {H_GROOVE, -1, -1};
    if (TEMPO_R.contains(q)) return {H_TEMPO, -1, -1};
    if (MORPH.contains(q)) return {H_MORPH, -1, -1};
    if (STOREB.contains(q)) return {H_STORE_B, -1, -1};
    if (KITSAVE.contains(q)) return {H_KIT_SAVE, -1, -1};
    if (KITLOAD.contains(q)) return {H_KIT_LOAD, -1, -1};
    for (int t = 0; t < NTR; ++t) if (mutateR(t).contains(q)) return {H_MUTATE, t, -1};
    if (LANE_NAME_R.contains(q)) return {H_LANE_NAME, -1, -1};
    if (q.y >= LANE_Y && q.y < LANE_Y + LANE_H && q.x >= GRID_X && q.x < GRID_X + 16 * CELL) return {H_LANE, -1, (int)((q.x - GRID_X) / CELL)};
    if (lockS >= 0 || anySel() || insS >= 0) { for (int f = 0; f < 10; ++f) if (fieldR(f).contains(q)) return {H_FIELD, -1, f}; }
    else for (int i = 0; i < 8; ++i) if (histR(i).contains(q)) return {H_HIST, -1, i};
    if (padsView) for (int t = 0; t < NTR; ++t) if (padR(t).contains(q)) return {H_PAD, t, -1};
    for (int t = 0; t < NTR; ++t) {
        const float y = TOP + (float)t * ROW;
        if (q.y < y || q.y >= y + ROW) continue;
        if (q.x < METER_X) return {H_NAME, t, -1};
        if (q.x >= MUTE_X && q.x < MUTE_X + 26.0f) return {H_MUTE, t, -1};
        if (q.x >= SOLO_X && q.x < SOLO_X + 26.0f) return {H_SOLO, t, -1};
        for (int k = 0; k < 7; ++k) if (knobR(t, k).contains(q)) return {H_KNOB, t, k};
        if (padsView) break;
        if (std::fabs(q.x - lenX(proc.current().t[t].length, page)) < 5.0f) return {H_LEN, t, -1};
        if (q.x >= GRID_X && q.x < GRID_X + 16 * CELL) return {H_STEP, t, juce::jlimit(0, 15, (int)((q.x - GRID_X) / CELL))};
    }
    return {};
}

/* ------------------------------------------------------------------------------------------- the mouse */
juce::Rectangle<float> Studio::historyRow(int i) { return histR(i); }

void Studio::mouseDown(const juce::MouseEvent &e)
{
    drag = at(e.position);
    downPos = e.position;
    dragStart = e.position.y;
    const int t = drag.track;
    const int cur = proc.curPat.load();
    switch (drag.what) {
    case H_PAGE: page = drag.idx; padsView = false; break;
    case H_PADS: padsView = !padsView; break;
    case H_SEL: selMode = !selMode; if (!selMode) std::memset(sel, 0, sizeof sel); break;
    case H_BANK: bank = drag.idx; break;
    case H_TILE: {   /* a click: that pattern; Shift: it joins the chain; right-click: copy / paste / clear; drag: copy */
        const int pi = bank * 16 + drag.idx;
        if (e.mods.isPopupMenu()) { tileMenu(pi); drag = {}; break; }
        if (e.mods.isShiftDown()) {
            std::vector<int> ch = proc.chain;
            if (ch.empty()) ch.push_back(cur);
            ch.push_back(pi);
            proc.setChain(ch);
        } else proc.selectPattern(pi);
        break;
    }
    case H_VAR: {   /* empty: the pattern kept in it; full: loaded (Shift: kept over it) */
        auto &slot = proc.variants[cur][(size_t)drag.idx];
        if (!slot || e.mods.isShiftDown()) slot = std::make_unique<Pattern>(proc.current());
        else { const Pattern v = *slot; proc.editCurrent([&](Pattern &p) { p = v; }, "VARIANT " + juce::String::charToString((juce::juce_wchar)('A' + drag.idx))); }
        break;
    }
    case H_GROOVE: grooveMenu(); break;
    case H_TEMPO:
        if (e.mods.isPopupMenu()) {   /* the host's menu (MIDI learn) */
            drag = {};
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(proc.param(gidx(G_TEMPO)))) menu->showNativeMenu(ed->getMouseXYRelative());
            break;
        }
        dragStart = e.position.y;
        dragVal = proc.value(gidx(G_TEMPO));
        grip.take(proc.param(gidx(G_TEMPO)));
        if (e.getNumberOfClicks() > 1) { proc.setValue(gidx(G_TEMPO), (120.0f - 30.0f) / 270.0f); proc.ownTempo.store(true); }
        break;
    case H_NAME:
        if (e.mods.isPopupMenu()) trackMenu(t);
        else { proc.selTrack.store(t); if (padaudition::on()) proc.hit(t, 0.85f); }
        break;
    case H_MUTE: proc.mutes.store(proc.mutes.load() ^ (1u << t)); break;
    case H_SOLO: proc.solos.store(proc.solos.load() ^ (1u << t)); break;
    case H_STORE_B: proc.storeMorphB(); break;
    case H_MUTATE: proc.mutateTrack(t, e.mods.isShiftDown() ? 1.0f : 0.5f); break;
    case H_MORPH: proc.morph.store(juce::jlimit(0.0f, 1.0f, (e.position.x - MORPH.getX()) / MORPH.getWidth())); break;
    case H_LANE_NAME: laneK = (laneK + 1) % 7; break;
    case H_LANE: lanePaint(e.position, e.mods.isPopupMenu() || e.mods.isAltDown()); break;
    case H_HIST: for (int i = 0; i < drag.idx && drag.idx < (int)proc.undoLabels.size() + i; ++i) proc.undo(); break;   /* (the one on top is now: nothing to do) */
    case H_PAD: {
        const auto r = padR(t);
        if (padaudition::on()) proc.hit(t, juce::jlimit(0.2f, 1.0f, 1.2f - (e.position.y - r.getY()) / r.getHeight()));
        proc.selTrack.store(t);
        break;
    }
    case H_FIELD: {
        const Pattern p = proc.current();
        const Step *st = lockS >= 0 ? &p.t[lockT].s[lockS] : nullptr;
        for (int tt = 0; tt < NTR && !st; ++tt) for (int s = 0; s < 64; ++s) if (sel[tt][s]) { st = &p.t[tt].s[s]; break; }
        if (!st && insS >= 0) st = &p.t[insT].s[insS];
        dragVal = st ? (float)fieldGet(*st, drag.idx) : 0.0f;
        break;
    }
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
    case H_KNOB: {
        dragStart = e.position.x;
        const int pi = knobParam(t, drag.idx), tp = hz::params()[(size_t)pi].tp;
        if (e.mods.isPopupMenu()) { laneK = drag.idx; proc.selTrack.store(t); drag = {}; break; }   /* right click: into the lane */
        dragVal = proc.value(pi);
        if (t == lockT && lockS >= 0) {
            const int s = lockS;
            dragVal = proc.current().t[t].s[s].lockOr(tp, dragVal);
            if (e.getNumberOfClicks() > 1) { proc.editCurrent([&](Pattern &p) { p.t[t].s[s].clearLock(tp); }, "LOCK CLEARED"); drag = {}; }
        } else {
            grip.take(proc.param(pi));
            if (e.getNumberOfClicks() > 1) proc.setValue(pi, hz::params()[(size_t)pi].def);
        }
        break;
    }
    case H_STEP: {
        const int s = page * 16 + drag.idx;
        if (selMode) { if (!e.mods.isShiftDown()) std::memset(sel, 0, sizeof sel); break; }
        if (e.mods.isPopupMenu()) {   /* hold the step (again: let go) */
            const bool same = lockT == t && lockS == s;
            lockT = same ? -1 : t;
            lockS = same ? -1 : s;
            drag = {};
            break;
        }
        stepDragMode = -1;
        if (e.mods.isAltDown()) { dragStart = e.position.x; dragVal = proc.current().t[t].s[s].micro; break; }
        proc.editCurrent([&](Pattern &p) {
            Step &st = p.t[t].s[s];
            if (e.mods.isCommandDown()) { if (st.type == TRIG_NONE) st.type = TRIG_NOTE; st.accent = !st.accent; }
            else if (e.mods.isShiftDown()) st.type = st.type == TRIG_LOCK ? TRIG_NONE : TRIG_LOCK;
            else if (st.type == TRIG_NOTE) st.type = TRIG_NONE;   /* off: its locks and condition wait for it */
            else st.type = TRIG_NOTE;
        }, juce::String(TR_SHORT[t]) + " STEP " + juce::String(s + 1));
        const Step st = proc.current().t[t].s[s];
        if (st.type == TRIG_NOTE) { insT = t; insS = s; }
        else if (insT == t && insS == s) insT = insS = -1;
        dragVal = (st.vel == 255 ? proc.value(pidx(t, TP_T_VEL)) * 127.0f : (float)st.vel);
        if (!e.mods.isCommandDown() && !e.mods.isShiftDown()) { stepDragMode = 0; paintOn = st.type == TRIG_NOTE; paintLast = s; }
        break;
    }
    default: break;
    }
    repaint();
}

void Studio::lanePaint(juce::Point<float> q, bool erase)
{
    const int t = proc.selTrack.load(), i = juce::jlimit(0, 15, (int)((q.x - GRID_X) / CELL)), s = page * 16 + i;
    const int tp = hz::params()[(size_t)knobParam(t, laneK)].tp;
    const float v = juce::jlimit(0.0f, 1.0f, 1.0f - (q.y - LANE_Y) / LANE_H);
    proc.editCurrent([&](Pattern &p) {
        Step &st = p.t[t].s[s];
        if (erase) st.clearLock(tp);
        else { if (st.type == TRIG_NONE) st.type = TRIG_LOCK; st.setLock(tp, v); }
    }, juce::String(TR_SHORT[t]) + " " + knobName(t, laneK) + " LANE");
}

void Studio::mouseDrag(const juce::MouseEvent &e)
{
    const int t = drag.track;
    switch (drag.what) {
    case H_TILE: {
        const auto w = at(e.position);
        const int d = w.what == H_TILE && w.idx != drag.idx && e.position.getDistanceFrom(downPos) > 6.0f ? w.idx : -1;
        if (d != tileDrop) { tileDrop = d; repaint(); }
        return;
    }
    case H_MORPH: proc.morph.store(juce::jlimit(0.0f, 1.0f, (e.position.x - MORPH.getX()) / MORPH.getWidth())); break;
    case H_LANE: lanePaint(e.position, e.mods.isPopupMenu() || e.mods.isAltDown()); break;
    case H_FIELD: fieldSet(drag.idx, (int)std::lround(dragVal + (dragStart - e.position.y) / 6.0f)); break;
    case H_TEMPO:   /* up/down: 1 BPM every 3 pixels (Alt: a tenth) */
        proc.setValue(gidx(G_TEMPO), juce::jlimit(0.0f, 1.0f, dragVal + (dragStart - e.position.y) / 3.0f / 270.0f * (e.mods.isAltDown() ? 0.1f : 1.0f)));
        proc.ownTempo.store(true);
        break;
    case H_LEN: {
        const int len = juce::jlimit(1, 64, page * 16 + (int)std::lround((e.position.x - GRID_X) / CELL));
        proc.editCurrent([&](Pattern &p) { p.t[t].length = (uint8_t)len; }, juce::String(TR_SHORT[t]) + " LENGTH");
        break;
    }
    case H_KNOB: {
        const float nv = juce::jlimit(0.0f, 1.0f, dragVal + (e.position.x - dragStart) / KNOB_W * (e.mods.isAltDown() ? 0.2f : 1.0f));
        if (t == lockT && lockS >= 0) {
            const int s = lockS, tp = hz::params()[(size_t)knobParam(t, drag.idx)].tp;
            proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; if (st.type == TRIG_NONE) st.type = TRIG_LOCK; st.setLock(tp, nv); },
                             juce::String(TR_SHORT[t]) + " " + knobName(t, drag.idx) + " LOCK");
        } else proc.setValue(knobParam(t, drag.idx), nv);
        break;
    }
    case H_STEP: {
        if (selMode) break;
        const int s = page * 16 + drag.idx;
        if (e.mods.isAltDown()) {
            const int m = juce::jlimit(-23, 23, (int)std::lround(dragVal + (e.position.x - dragStart) / CELL * 24.0f));
            proc.editCurrent([&](Pattern &p) { p.t[t].s[s].micro = (int8_t)m; }, juce::String(TR_SHORT[t]) + " MICRO");
        } else {
            const auto d = e.position - downPos;
            if (stepDragMode == 0 && std::max(std::fabs(d.x), std::fabs(d.y)) > 4.0f) stepDragMode = std::fabs(d.x) > std::fabs(d.y) ? 1 : 2;
            if (stepDragMode == 1) {
                const int lo = page * 16, hi = juce::jmin(64, lo + 16) - 1;
                const int to = juce::jlimit(lo, hi, lo + (int)std::floor((e.position.x - GRID_X) / CELL));
                if (to != paintLast) {
                    const int a = juce::jmin(to, paintLast), b = juce::jmax(to, paintLast);   /* a fast swipe skips no step */
                    proc.editCurrent([&](Pattern &p) {
                        for (int i = a; i <= b; ++i) {
                            Step &st = p.t[t].s[i];
                            if (paintOn) { if (st.type != TRIG_NOTE) st.type = TRIG_NOTE; }
                            else if (st.type == TRIG_NOTE) st.type = TRIG_NONE;
                        }
                    }, juce::String(TR_SHORT[t]) + (paintOn ? " STEPS ON" : " STEPS OFF"));
                    paintLast = to;
                }
            }
            if (stepDragMode == 2 || (stepDragMode == -1 && std::fabs(e.position.y - dragStart) > 3.0f)) {
            const int v = juce::jlimit(1, 127, (int)std::lround(dragVal + (dragStart - e.position.y) * 1.5f));
            proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; if (st.type == TRIG_NONE) st.type = TRIG_NOTE; st.vel = (uint8_t)v; },
                             juce::String(TR_SHORT[t]) + " VELOCITY");
            }
        }
        break;
    }
    default: return;
    }
    repaint();
}

void Studio::mouseUp(const juce::MouseEvent &e)
{
    grip.letGo();
    if (drag.what == H_TILE && tileDrop >= 0) {   /* a pattern dragged onto another: copied there */
        proc.copyPattern(bank * 16 + drag.idx, bank * 16 + tileDrop);
        tileDrop = -1;
    }
    if (drag.what == H_FIELD && drag.idx == 3 && e.position.getDistanceFrom(downPos) < 3.0f) condMenu();   /* COND: the list */
    if (drag.what == H_STEP && selMode) {
        const auto r = juce::Rectangle<float>(downPos, e.position);
        for (int t = 0; t < NTR; ++t)
            for (int i = 0; i < 16; ++i)
                if (cellR(t, i).intersects(r.expanded(1.0f))) sel[t][page * 16 + i] = true;
    } else if (drag.what == H_STEP && e.mods.isAltDown() && e.position.getDistanceFrom(downPos) < 3.0f) {   /* Alt-click: trig mute */
        const int t = drag.track, s = page * 16 + drag.idx;
        proc.editCurrent([&](Pattern &p) { p.t[t].s[s].mute = !p.t[t].s[s].mute; }, juce::String(TR_SHORT[t]) + " TRIG MUTE");
    }
    drag = {};
    repaint();
}

void Studio::tileMenu(int pi)
{
    juce::PopupMenu m;
    const auto nm = HzProcessor::patName(pi);
    m.addSectionHeader("PATTERN " + nm);
    m.addItem(1, "Copy");
    m.addItem(2, proc.patClipFrom >= 0 ? "Paste " + HzProcessor::patName(proc.patClipFrom) + " here" : juce::String("Paste"), proc.patClipFrom >= 0);
    m.addItem(3, "Clear");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, pi, nm, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
        if (r == 1) proc.copyPatternToClip(pi);
        else if (r == 2) proc.pastePatternFromClip(pi);
        else if (r == 3) proc.editPattern(pi, [](Pattern &p) { p.clear(); }, "PATTERN " + nm + " CLEARED");
        repaint();
    });
}

/* ------------------------------------------------------------------------------------------- the keys */
bool Studio::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::escapeKey) {
        if (lockS >= 0) { lockT = lockS = -1; repaint(); return true; }
        if (anySel()) { std::memset(sel, 0, sizeof sel); repaint(); return true; }
        if (insS >= 0) { insT = insS = -1; repaint(); return true; }
    }
    if (anySel()) {
        const auto m = k.getModifiers();
        const int c = k.getKeyCode();
        bool s2[NTR][64];
        std::memcpy(s2, sel, sizeof sel);
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) {
            proc.editCurrent([&](Pattern &p) { for (int t = 0; t < NTR; ++t) for (int s = 0; s < 64; ++s) if (s2[t][s]) p.t[t].s[s].clear(); }, "SELECTION CLEARED");
            return true;
        }
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey) {
            const int d = k == juce::KeyPress::upKey ? 8 : -8;
            forTargets([&](Step &s, int t) {
                const int v = s.vel == 255 ? (int)std::lround(proc.value(pidx(t, TP_T_VEL)) * 127.0f) : s.vel;
                s.vel = (uint8_t)juce::jlimit(1, 127, v + d);
            }, d > 0 ? "VELOCITY UP" : "VELOCITY DOWN");
            return true;
        }
        if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) {
            const int d = k == juce::KeyPress::rightKey ? 1 : -1;
            proc.editCurrent([&](Pattern &p) {
                for (int t = 0; t < NTR; ++t) {
                    auto &ts = p.t[t];
                    const int len = juce::jmax(1, (int)ts.length);
                    Step moved[64];
                    bool has[64] = {};
                    for (int s = 0; s < 64; ++s) if (s2[t][s]) { moved[s] = ts.s[s]; ts.s[s].clear(); has[s] = true; }
                    std::memset(sel[t], 0, sizeof sel[t]);
                    for (int s = 0; s < 64; ++s)
                        if (has[s]) { const int n = ((s + d) % len + len) % len; ts.s[n] = moved[s]; sel[t][n] = true; }
                }
            }, "SELECTION MOVED");
            return true;
        }
        if (m.isCommandDown() && (c == 'C' || c == 'c')) { clip = proc.current(); clipOk = true; return true; }
        if (m.isCommandDown() && (c == 'V' || c == 'v') && clipOk) {   /* paste: right after the selection */
            proc.editCurrent([&](Pattern &p) {
                for (int t = 0; t < NTR; ++t) {
                    int lo = 64, hi = -1;
                    for (int s = 0; s < 64; ++s) if (s2[t][s]) { lo = juce::jmin(lo, s); hi = juce::jmax(hi, s); }
                    if (hi < 0) continue;
                    const int span = hi - lo + 1, len = juce::jmax(1, (int)p.t[t].length);
                    for (int s = lo; s <= hi; ++s) if (s2[t][s]) p.t[t].s[(s + span) % len] = clip.t[t].s[s];
                }
            }, "SELECTION PASTED");
            return true;
        }
    }
    return onKey && onKey(k);
}

/* ------------------------------------------------------------------------------------------- menus */
/* MIDI TRACKS: the track's MIDI out (the same menu in SEQ and SOUND); ids 1000+ */
void addMidiMenu(juce::PopupMenu &m, HzProcessor &proc, int t)
{
    const int mode = proc.midiMode[(size_t)t].load(), ch = proc.midiCh[(size_t)t].load(), nt = proc.midiNote[(size_t)t].load();
    juce::PopupMenu mm, chm, nm;
    mm.addItem(1000, "Off: its own sound", true, mode == 0);
    mm.addItem(1001, "MIDI only: plays an external synth", true, mode == 1);
    mm.addItem(1002, "MIDI + its own sound", true, mode == 2);
    mm.addSeparator();
    for (int c = 1; c <= 16; ++c) chm.addItem(1100 + c, "Channel " + juce::String(c), true, c == ch);
    mm.addSubMenu("Channel " + juce::String(ch), chm, mode != 0);
    for (int n = 24; n <= 96; ++n) nm.addItem(1200 + n, juce::MidiMessage::getMidiNoteName(n, true, true, 3), true, n == nt);
    mm.addSubMenu("Root note " + juce::MidiMessage::getMidiNoteName(nt, true, true, 3), nm, mode != 0);
    m.addSeparator();
    m.addSubMenu(mode == 0 ? juce::String("MIDI out: off") : "MIDI out: ch " + juce::String(ch), mm);
    /* SLICES: on a grid or on the sample's hits (ids 1400+) */
    const bool sa = proc.sliceAuto[(size_t)t].load() != 0;
    juce::PopupMenu sl;
    sl.addItem(1400, "Grid: equal slices", true, !sa);
    sl.addItem(1401, "Transient: one slice per hit in the sample", true, sa);
    m.addSubMenu(sa ? juce::String("Slices: transient") : juce::String("Slices: grid"), sl);
    m.addItem(1410, "LFO 1 moves the micro timing (its depth: up to half a step)", true, proc.lfoMicro[(size_t)t].load() != 0);
}
bool midiMenuResult(HzProcessor &proc, int t, int r)
{
    if (r >= 1000 && r <= 1002) proc.midiMode[(size_t)t].store(r - 1000);
    else if (r == 1400 || r == 1401) proc.sliceAuto[(size_t)t].store(r - 1400);
    else if (r == 1410) proc.lfoMicro[(size_t)t].store(proc.lfoMicro[(size_t)t].load() ? 0 : 1);
    else if (r > 1100 && r <= 1116) proc.midiCh[(size_t)t].store(r - 1100);
    else if (r >= 1200 && r <= 1327) proc.midiNote[(size_t)t].store(r - 1200);
    else return false;
    return true;
}

void Studio::trackMenu(int t)
{
    juce::PopupMenu m, sp;
    static const char *const SPD[7] = {"1/8x", "1/4x", "1/2x", "3/4x", "1x", "3/2x", "2x"};
    const int curSpd = proc.current().t[t].speed;
    for (int i = 0; i < 7; ++i) sp.addItem(100 + i, SPD[i], true, i == curSpd);
    m.addSectionHeader(TR_SHORT[t]);
    m.addSubMenu("Speed", sp);
    m.addItem(1, "Clear the track");
    m.addItem(2, "Copy the track");
    m.addItem(3, "Paste the track", clipOk);
    m.addItem(4, "Mutate a little");
    m.addItem(5, "Mutate a lot");
    m.addItem(6, proc.resampleState.load() != 0 ? juce::String("Resampling...") : juce::String("Resample: the next pass of the pattern into this track"),
              proc.playing() && proc.resampleState.load() == 0);
    {   /* SAMPLING: the input (the host's side-chain into HERZRASEN) for so many steps, from the pattern's next start */
        const int ss = proc.sampleSteps.load();
        juce::PopupMenu sm, ln;
        const bool on = proc.inputOn();
        sm.addItem(7, juce::String("Sample the input: the next ") + (ss > 0 ? juce::String(ss) + " steps" : juce::String("pass")) + " into this track",
                   on && proc.playing() && proc.resampleState.load() == 0);
        ln.addItem(800, "The pattern's length", true, ss == 0);
        for (int l : {4, 8, 16, 32, 64}) ln.addItem(800 + l, juce::String(l) + " steps", true, ss == l);
        sm.addSubMenu("Length", ln);
        sm.addSeparator();
        sm.addItem(-1, !on ? juce::String("No input: switch on HERZRASEN's side-chain in your DAW")
                           : proc.inPeak.load() > 0.001f ? juce::String("The input is live") : juce::String("The input is on, but silent"), false);
        m.addSubMenu("Sample the input", sm);
    }
    addMidiMenu(m, proc, t);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, t, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
        if (midiMenuResult(proc, t, r)) { repaint(); return; }
        if (r >= 800 && r <= 864) proc.sampleSteps.store(r - 800);
        else if (r >= 100 && r < 107) { const int sp2 = r - 100; proc.editCurrent([&](Pattern &p) { p.t[t].speed = (uint8_t)sp2; }, juce::String(TR_SHORT[t]) + " SPEED"); }
        else if (r == 1) proc.editCurrent([&](Pattern &p) { p.t[t] = TrackSeq(); }, juce::String(TR_SHORT[t]) + " CLEARED");
        else if (r == 2) { clip = proc.current(); clipOk = true; clipTrack = t; }
        else if (r == 3 && clipOk) { const TrackSeq ts = clip.t[clipTrack]; proc.editCurrent([&](Pattern &p) { p.t[t] = ts; }, juce::String(TR_SHORT[t]) + " PASTED"); }
        else if (r == 4 || r == 5) proc.mutateTrack(t, r == 5 ? 1.0f : 0.5f);
        else if (r == 6) proc.armResample(t);
        else if (r == 7) proc.armResample(t, 1);
        repaint();
    });
}

void Studio::grooveMenu()
{
    juce::PopupMenu m;
    m.addItem(1, "Straight");
    m.addItem(2, "MPC 54%");
    m.addItem(3, "MPC 58%");
    m.addItem(4, "MPC 62%");
    m.addItem(5, "MPC 66%");
    m.addItem(6, "Shuffle (triplet feel)");
    m.addItem(7, "Lazy (late, laid back)");
    m.addItem(8, "Pushed (a hair early)");
    m.addSeparator();
    m.addItem(9, "From a MIDI file... (or drop one here)");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
        static const float ZERO[16] = {};
        static const float SHUF[16] = {0, 0, 0, 8, 0, 0, 0, 8, 0, 0, 0, 8, 0, 0, 0, 8};
        static const float LAZY[16] = {0, 3, 1, 4, 2, 3, 1, 5, 0, 4, 1, 4, 2, 3, 1, 5};
        static const float PUSH[16] = {-2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2, -2};
        switch (r) {
        case 1: applyGroove(ZERO, 0.0f); break;
        case 2: applyGroove(ZERO, 4.0f / 30.0f); break;
        case 3: applyGroove(ZERO, 8.0f / 30.0f); break;
        case 4: applyGroove(ZERO, 12.0f / 30.0f); break;
        case 5: applyGroove(ZERO, 16.0f / 30.0f); break;
        case 6: applyGroove(SHUF, 0.0f); break;
        case 7: applyGroove(LAZY, 3.0f / 30.0f); break;
        case 8: applyGroove(PUSH, 0.0f); break;
        case 9:
            chooser = std::make_unique<juce::FileChooser>("A MIDI file's groove", juce::File(), "*.mid;*.midi");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser &fc) { if (fc.getResult() != juce::File()) filesDropped({fc.getResult().getFullPathName()}, 0, 0); });
            break;
        default: break;
        }
    });
}

void Studio::applyGroove(const float *off, float swing)
{
    proc.setValue(gidx(G_SWING), juce::jlimit(0.0f, 1.0f, swing));
    proc.editCurrent([&](Pattern &p) {
        for (auto &ts : p.t)
            for (int s = 0; s < 64; ++s)
                if (ts.s[s].type == TRIG_NOTE) ts.s[s].micro = (int8_t)juce::jlimit(-23, 23, (int)std::lround(off[s % 16]));
    }, "GROOVE");
    repaint();
}

bool Studio::isInterestedInFileDrag(const juce::StringArray &f)
{
    for (const auto &s : f) if (juce::File(s).hasFileExtension("mid;midi")) return true;
    return false;
}

/* a MIDI file's groove: how far its notes sit off the 16th grid, averaged per 16th of the bar */
void Studio::filesDropped(const juce::StringArray &f, int, int)
{
    juce::FileInputStream in{juce::File(f[0])};
    juce::MidiFile mf;
    if (!in.openedOk() || !mf.readFrom(in)) return;
    const int tpq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 96;
    float sum[16] = {}, cnt[16] = {};
    for (int tr = 0; tr < mf.getNumTracks(); ++tr) {
        const auto *seq = mf.getTrack(tr);
        for (int i = 0; i < seq->getNumEvents(); ++i) {
            const auto &m = seq->getEventPointer(i)->message;
            if (!m.isNoteOn()) continue;
            const double pos = m.getTimeStamp() / (tpq / 4.0);
            const long idx = std::lround(pos);
            const int k = (int)(((idx % 16) + 16) % 16);
            sum[k] += (float)((pos - (double)idx) * 24.0);
            cnt[k] += 1.0f;
        }
    }
    float off[16];
    for (int k = 0; k < 16; ++k) off[k] = cnt[k] > 0 ? sum[k] / cnt[k] : 0.0f;
    applyGroove(off, 0.0f);
}
} // namespace hzui
