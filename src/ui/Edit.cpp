/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Edit.h"
#include "Panel.h"

using namespace hz;

namespace hzui
{
namespace
{
/* the layout (panel units, 1600 x 910) */
constexpr float TR_X = 16.0f, TR_W = 160.0f, TR_Y = 16.0f, TR_H = 70.0f;
constexpr float X0 = 196.0f, COLW = 686.0f, GAP = 16.0f, X1 = X0 + COLW + GAP;
constexpr float STEP_Y = 16.0f, STEP_H = 46.0f, PAGE_W = 34.0f;
constexpr float G_Y = 80.0f, G_H = 136.0f, HEAD = 22.0f;
const juce::Colour BG(0xff121318), LINE(0xff23252d), PANEL(0xff191b22), TXT(0xffe9eef0), DIMT(0xff7d8590),
    CY(0xff00d4ff), PU(0xffc04dff), YEL(0xffffd84a);

/* a knob as a ring of lit segments (the LCD skin's knob of PROBLEM 6): filled up to the value (from the middle when
 * bipolar), a glow round the lit ones, the dark ones faintly there; a short bar and a hub in the middle */
void segKnob(juce::Graphics &g, juce::Rectangle<float> k, float pos, float a0, float a1, bool bipolar, juce::Colour col, bool dead = false)
{
    using namespace juce;
    const auto c = k.getCentre();
    const float R = k.getWidth() * 0.5f * 0.96f, th = jmax(3.0f, R * 0.24f);
    const int n = jlimit(11, 21, (int)(R * 0.62f));
    auto fill = [&](const Path &p, bool on) {
        if (!on) { g.setColour(col.withAlpha(dead ? 0.05f : 0.09f)); g.fillPath(p); return; }
        g.setColour(col.withAlpha(0.14f));
        g.strokePath(p, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.22f));
        g.strokePath(p, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.95f));
        g.fillPath(p);
    };
    for (int i = 0; i < n; i++) {
        const float t0 = a0 + (a1 - a0) * (float)i / (float)n + 0.045f, t1 = a0 + (a1 - a0) * (float)(i + 1) / (float)n - 0.045f;
        Path p;
        p.addCentredArc(c.x, c.y, R, R, 0.0f, t0, t1, true);
        p.lineTo(c.getPointOnCircumference(R - th, t1));
        p.addCentredArc(c.x, c.y, R - th, R - th, 0.0f, t1, t0, false);
        p.closeSubPath();
        const float k0 = ((float)i + 0.5f) / (float)n;
        bool on = bipolar ? ((k0 - 0.5f) * (pos - 0.5f) >= 0.0f && std::abs(k0 - 0.5f) <= std::abs(pos - 0.5f) + 0.5f / (float)n * 0.5f)
                          : k0 <= pos + 0.5f / (float)n * 0.5f;
        if (bipolar && std::abs(pos - 0.5f) < 0.02f) on = std::abs(k0 - 0.5f) < 0.5f / (float)n + 1e-3f;
        fill(p, on && !dead);
    }
    if (dead) return;
    const float ang = a0 + pos * (a1 - a0);
    Path bar, hub;
    bar.addLineSegment(Line<float>(c.getPointOnCircumference(R * 0.22f, ang), c.getPointOnCircumference(R - th - jmax(2.0f, R * 0.12f), ang)), jmax(1.8f, R * 0.13f));
    hub.addEllipse(Rectangle<float>(R * 0.26f, R * 0.26f).withCentre(c));
    fill(bar, true);
    fill(hub, true);
}

std::vector<int> range(int a, int b) { std::vector<int> v; for (int i = a; i < b; ++i) v.push_back(i); return v; }
} // namespace

const std::vector<Edit::Group> &Edit::groups()
{
    static const std::vector<Group> g = [] {
        auto row = [](int r) { return G_Y + (float)r * G_H; };
        return std::vector<Group>{
            {"SYNTH", range(TP_SRC0, TP_S_TUN), false, X0, row(0), COLW},
            {"SAMPLE", range(TP_S_TUN, TP_F_ATK), false, X1, row(0), COLW},
            {"FILTER", range(TP_F_ATK, TP_A_ATK), false, X0, row(1), COLW},
            {"AMP", range(TP_A_ATK, TP_X_SMP), false, X1, row(1), COLW},
            {"EXTRA", range(TP_X_SMP, TP_L_SPD), false, X0, row(2), COLW},
            {"LFO 1", range(TP_L_SPD, TP_M_SPD), false, X1, row(2), COLW},
            {"LFO 2", range(TP_M_SPD, TP_MACH), false, X0, row(3), COLW},
            {"DELAY", range(G_DLY_TIM, G_REV_PRE), true, X1, row(3), COLW},
            {"REVERB", range(G_REV_PRE, G_DIS_AMT), true, X0, row(4), COLW},
            {"DISTORTION", range(G_DIS_AMT, G_CMP_THR), true, X1, row(4), COLW},
            {"COMPRESSOR", range(G_CMP_THR, G_FL_SPD), true, X0, row(5), COLW},
            {"FX LFO", range(G_FL_SPD, G_ACCENT), true, X1, row(5), COLW},
        };
    }();
    return g;
}

Edit::Edit(HzProcessor &p) : proc(p)
{
    setWantsKeyboardFocus(true);
    setOpaque(true);
}

int Edit::paramOf(int g, int k) const
{
    const auto &gr = groups()[(size_t)g];
    const int tp = gr.tps[(size_t)k];
    return gr.global ? gidx(tp) : pidx(track(), tp);
}

juce::Rectangle<float> Edit::knobR(int g, int k) const
{
    const auto &gr = groups()[(size_t)g];
    const int n = (int)gr.tps.size();
    const float cw = juce::jmin(84.0f, (gr.w - 16.0f) / (float)n);
    const float x = gr.x + 8.0f + (gr.w - 16.0f - cw * (float)n) * 0.5f + cw * (float)k;
    return {x, gr.y + HEAD + 6.0f, cw, G_H - HEAD - 14.0f};
}

juce::String Edit::knobName(int g, int k) const
{
    if (g == 0) {
        const char *n = MACH_KNOB[proc.machineOf(track())][k];
        return n && *n ? juce::String(n) : juce::String();
    }
    return params()[(size_t)paramOf(g, k)].label;
}

float Edit::shown(int pi) const
{
    const float v = proc.value(pi);
    const auto &d = params()[(size_t)pi];
    if (lockS < 0 || d.track < 0 || d.tp >= NLOCKABLE) return v;
    return proc.current().t[track()].s[lockS].lockOr(d.tp, v);
}

void Edit::setKnob(int pi, float v, const juce::String &what)
{
    v = juce::jlimit(0.0f, 1.0f, v);
    const auto &d = params()[(size_t)pi];
    if (lockS >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {
        const int t = track(), s = lockS, tp = d.tp;
        proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; if (st.type == TRIG_NONE) st.type = TRIG_LOCK; st.setLock(tp, v); },
                         juce::String(TR_SHORT[t]) + " " + what + " LOCK");
    } else proc.setValue(pi, v);
}

Edit::Where Edit::at(juce::Point<float> q) const
{
    for (int t = 0; t < NTR; ++t)
        if (juce::Rectangle<float>(TR_X, TR_Y + (float)t * TR_H, TR_W, TR_H - 6.0f).contains(q)) return {H_TRACK, t};
    for (int i = 0; i < 4; ++i)
        if (juce::Rectangle<float>(X0 + (float)i * (PAGE_W + 4.0f), STEP_Y, PAGE_W, STEP_H).contains(q)) return {H_PAGE, i};
    const float sx = X0 + 4.0f * (PAGE_W + 4.0f) + 8.0f, sw = (1584.0f - sx) / 16.0f;
    for (int s = 0; s < 16; ++s)
        if (juce::Rectangle<float>(sx + (float)s * sw, STEP_Y, sw - 4.0f, STEP_H).contains(q)) return {H_STEP, s};
    const auto &gs = groups();
    if (juce::Rectangle<float>(gs[0].x + 8.0f, gs[0].y, 330.0f, HEAD).contains(q)) return {H_MACH};
    for (int g = 0; g < (int)gs.size(); ++g)
        for (int k = 0; k < (int)gs[(size_t)g].tps.size(); ++k)
            if (knobR(g, k).contains(q) && (g != 0 || knobName(g, k).isNotEmpty())) return {H_KNOB, g, k};
    return {};
}

void Edit::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    const int t = track();
    const Pattern p = proc.current();
    const auto &tr = p.t[t];
    const auto mouse = getMouseXYRelative().toFloat();
    const auto hov = isMouseOver(true) ? at(mouse) : Where{};

    /* the tracks */
    for (int i = 0; i < NTR; ++i) {
        const juce::Rectangle<float> r(TR_X, TR_Y + (float)i * TR_H, TR_W, TR_H - 6.0f);
        const bool on = i == t;
        g.setColour(on ? juce::Colour(0xff1d2a33) : PANEL);
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(on ? CY : (hov.what == H_TRACK && hov.a == i ? DIMT : LINE));
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, on ? 1.8f : 1.0f);
        g.setColour(on ? CY : TXT);
        g.setFont(font(19.0f, true));
        g.drawText(TR_SHORT[i], r.reduced(12.0f, 6.0f).removeFromTop(26.0f), juce::Justification::centredLeft);
        g.setColour(DIMT);
        g.setFont(font(12.5f, true));
        g.drawFittedText(MACH_NAME[proc.machineOf(i)], r.reduced(12.0f, 8.0f).removeFromBottom(18.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1, 0.8f);
    }

    /* the steps of the selected track */
    for (int i = 0; i < 4; ++i) {
        const juce::Rectangle<float> r(X0 + (float)i * (PAGE_W + 4.0f), STEP_Y, PAGE_W, STEP_H);
        const bool used = tr.length > i * 16;
        g.setColour(i == page ? PU.withAlpha(0.35f) : PANEL);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(i == page ? PU : LINE);
        g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
        g.setColour(used ? TXT : DIMT.withAlpha(0.5f));
        g.setFont(font(14.0f, true));
        g.drawText(juce::String(i + 1), r, juce::Justification::centred);
    }
    const float sx = X0 + 4.0f * (PAGE_W + 4.0f) + 8.0f, sw = (1584.0f - sx) / 16.0f;
    const int now = proc.playing() ? proc.stepNow[t].load() : -1;
    for (int k = 0; k < 16; ++k) {
        const int s = page * 16 + k;
        const juce::Rectangle<float> r(sx + (float)k * sw, STEP_Y, sw - 4.0f, STEP_H);
        const Step &st = tr.s[s];
        const bool inLen = s < tr.length;
        juce::Colour c = st.type == TRIG_NOTE ? PU : st.type == TRIG_LOCK ? PU.withAlpha(0.35f) : PANEL;
        if (!inLen) c = c.withMultipliedAlpha(0.35f);
        g.setColour(c);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(k % 4 == 0 ? DIMT.withAlpha(0.6f) : LINE);
        g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
        bool anyLock = false;
        for (const auto &l : st.lock) anyLock = anyLock || l.p != 255;
        if (anyLock) { g.setColour(YEL); g.fillEllipse(r.getRight() - 11.0f, r.getY() + 5.0f, 6.0f, 6.0f); }
        if (s == now) { g.setColour(CY.withAlpha(0.9f)); g.drawRoundedRectangle(r.reduced(1.0f), 4.0f, 2.0f); }
        if (s == lockS) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r.expanded(1.5f), 5.0f, 2.2f); }
        g.setColour(st.type == TRIG_NOTE ? TXT : DIMT);
        g.setFont(font(11.0f, true));
        g.drawText(juce::String(s + 1), r.reduced(5.0f, 3.0f), juce::Justification::bottomLeft);
    }

    /* the groups */
    const auto &gs = groups();
    for (int gi = 0; gi < (int)gs.size(); ++gi) {
        const auto &gr = gs[(size_t)gi];
        const juce::Rectangle<float> box(gr.x, gr.y, gr.w, G_H - 6.0f);
        g.setColour(PANEL);
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(LINE);
        g.drawRoundedRectangle(box.reduced(0.5f), 6.0f, 1.0f);
        g.setFont(font(13.5f, true));
        g.setColour(gr.global ? PU.brighter(0.3f) : CY);
        juce::String head = gr.name;
        if (gi == 0) head << "  \xc2\xb7  " << MACH_NAME[proc.machineOf(t)] << juce::String::fromUTF8("  \xe2\x96\xbe");
        g.drawText(juce::String::fromUTF8(head.toRawUTF8()), juce::Rectangle<float>(gr.x + 12.0f, gr.y + 4.0f, 420.0f, HEAD),
                   juce::Justification::centredLeft);
        if (gr.global) {
            g.setColour(DIMT);
            g.setFont(font(11.5f, false));
            g.drawText("all tracks", juce::Rectangle<float>(gr.x + gr.w - 112.0f, gr.y + 4.0f, 100.0f, HEAD), juce::Justification::centredRight);
        } else if (lockS >= 0) {
            g.setColour(YEL);
            g.setFont(font(11.5f, true));
            g.drawText("LOCKS ON STEP " + juce::String(lockS + 1), juce::Rectangle<float>(gr.x + gr.w - 180.0f, gr.y + 4.0f, 168.0f, HEAD),
                       juce::Justification::centredRight);
        }
        for (int k = 0; k < (int)gr.tps.size(); ++k) {
            const auto r = knobR(gi, k);
            const juce::String name = knobName(gi, k);
            const bool none = name.isEmpty();
            const int pi = paramOf(gi, k);
            const auto &d = params()[(size_t)pi];
            const float v = shown(pi);
            const bool locked = lockS >= 0 && !gr.global && d.tp < NLOCKABLE && tr.s[lockS].hasLock(d.tp);
            const bool over = hov.what == H_KNOB && hov.a == gi && hov.b == k;
            g.setColour(none ? DIMT.withAlpha(0.35f) : (over ? TXT : DIMT.brighter(0.25f)));
            g.setFont(font(12.0f, true));
            g.drawFittedText(none ? juce::String("-") : name, r.withHeight(16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            const float rad = juce::jmin(21.0f, r.getWidth() * 0.27f);
            const juce::Point<float> c(r.getCentreX(), r.getY() + 24.0f + rad);
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
            if (none) { segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), 0.0f, a0, a1, false, DIMT, true); continue; }
            const bool bip = d.kind == K_BI || d.kind == K_PAN || d.kind == K_TUNE || d.kind == K_FINE;
            segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), v, a0, a1, bip,
                    locked ? YEL : (gr.global ? PU.brighter(0.25f) : CY));
            g.setColour(locked ? YEL : TXT);
            g.setFont(font(12.0f, false));
            g.drawFittedText(juce::String(paramText(pi, v, gr.global ? -1 : proc.machineOf(t))),
                             juce::Rectangle<float>(r.getX(), c.y + rad + 10.0f, r.getWidth(), 16.0f).toNearestInt(),
                             juce::Justification::centred, 1, 0.7f);
        }
    }
}

void Edit::mouseDown(const juce::MouseEvent &e)
{
    grabKeyboardFocus();
    drag = at(e.position);
    const int t = track();
    switch (drag.what) {
    case H_TRACK:
        proc.selTrack.store(drag.a);
        lockS = -1;
        break;
    case H_PAGE: page = drag.a; break;
    case H_MACH: machineMenu(); break;
    case H_STEP: {
        const int s = page * 16 + drag.a;
        if (e.mods.isPopupMenu()) { lockS = lockS == s ? -1 : s; break; }   /* hold the step (again: let go) */
        proc.editCurrent([&](Pattern &p) {
            Step &st = p.t[t].s[s];
            if (st.type == TRIG_NOTE) st.clear();
            else st.type = TRIG_NOTE;
        }, juce::String(TR_SHORT[t]) + " STEP " + juce::String(s + 1));
        break;
    }
    case H_KNOB:
        dragY = e.position.y;
        dragVal = shown(paramOf(drag.a, drag.b));
        break;
    default: break;
    }
    repaint();
}

void Edit::mouseDrag(const juce::MouseEvent &e)
{
    if (drag.what != H_KNOB) return;
    const float nv = dragVal + (dragY - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f);
    setKnob(paramOf(drag.a, drag.b), nv, knobName(drag.a, drag.b));
    repaint();
}

void Edit::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    if (w.what == H_TRACK) { proc.hit(w.a, 1.0f); return; }   /* hear the track */
    if (w.what != H_KNOB) return;
    const int pi = paramOf(w.a, w.b);
    const auto &d = params()[(size_t)pi];
    if (lockS >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {   /* a lock: double click takes it away */
        const int t = track(), s = lockS, tp = d.tp;
        proc.editCurrent([&](Pattern &p) { p.t[t].s[s].clearLock(tp); }, "LOCK CLEARED");
    } else proc.setValue(pi, d.def);
    drag = {};
    repaint();
}

void Edit::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w)
{
    const auto h = at(e.position);
    if (h.what != H_KNOB) return;
    const int pi = paramOf(h.a, h.b);
    const auto &d = params()[(size_t)pi];
    const float step = d.steps > 1 ? 1.0f / (float)(d.steps - 1) : (e.mods.isShiftDown() ? 0.002f : 0.01f);
    const float dir = (w.deltaY + w.deltaX) > 0.0f ? 1.0f : -1.0f;
    setKnob(pi, shown(pi) + dir * step, knobName(h.a, h.b));
    repaint();
}

void Edit::machineMenu()
{
    const int t = track();
    const auto &ml = machinesFor(t);
    juce::PopupMenu m;
    m.addSectionHeader(juce::String(TR_SHORT[t]) + " MACHINE");
    const int cur = proc.machineOf(t);
    for (int i = 0; i < (int)ml.size(); ++i) m.addItem(i + 1, MACH_NAME[ml[(size_t)i]], true, ml[(size_t)i] == cur);
    juce::Component::SafePointer<Edit> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, t, n = (int)ml.size()](int r) {
        if (self == nullptr || r <= 0) return;
        self->proc.setValue(pidx(t, TP_MACH), choiceValue(r - 1, n));
        self->repaint();
    });
}

bool Edit::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::escapeKey && lockS >= 0) { lockS = -1; repaint(); return true; }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey) {
        proc.selTrack.store(juce::jlimit(0, NTR - 1, track() + (k == juce::KeyPress::upKey ? -1 : 1)));
        lockS = -1;
        repaint();
        return true;
    }
    return onKey ? onKey(k) : false;
}

void Edit::timerCallback()
{
    /* drawn only when something changed: a value, an edit, the running step, the mouse on it */
    double s = (double)track() * 7.0 + (double)page * 13.0 + (double)lockS;
    const int t = track();
    for (int tp = 0; tp < TP_T_NOTE; ++tp) s += proc.value(pidx(t, tp)) * (double)(tp + 1);
    for (int gp = 0; gp < G_ACCENT; ++gp) s += proc.value(gidx(gp)) * (double)(gp + 101);
    if (proc.playing()) s += proc.stepNow[t].load() * 1000.0;
    const int ver = proc.patternVersion();
    if (s != sum || ver != lastVer || ++tick % 15 == 0) repaint();
    sum = s;
    lastVer = ver;
}
} // namespace hzui
