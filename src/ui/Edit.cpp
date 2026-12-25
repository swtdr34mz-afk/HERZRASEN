/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Edit.h"
#include "Panel.h"
#include "Studio.h"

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

const char *glyph(juce::juce_wchar ch)
{
    switch (juce::CharacterFunctions::toUpperCase(ch)) {
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110";
    case 'D': return "11110100011000110001100011000111110";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01110100011000010111100011000101111";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "01110001000010000100001000010001110";
    case 'J': return "00111000100001000010000101001001100";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110101100011000110001";
    case 'N': return "10001100011100110101100111000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'Q': return "01110100011000110001101011001001101";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001100010101000100";
    case 'W': return "10001100011000110101101011010101010";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    case 'Z': return "11111000010001000100010001000011111";
    case '0': return "01110100011001110101110011000101110";
    case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111";
    case '3': return "11111000100010000010000011000101110";
    case '4': return "00010001100101010010111110001000010";
    case '5': return "11111100001111000001000011000101110";
    case '6': return "00110010001000011110100011000101110";
    case '7': return "11111000010001000100010000100001000";
    case '8': return "01110100011000101110100011000101110";
    case '9': return "01110100011000101111000010001001100";
    case '-': return "00000000000000011111000000000000000";
    case '+': return "00000001000010011111001000010000000";
    case '/': return "00001000010001000100010001000010000";
    case '&': return "01100100101010001000101011001001101";
    case '.': return "00000000000000000000000000110001100";
    case ',': return "00000000000000000000001100010001000";
    case ':': return "00000011000110000000011000110000000";
    case '#': return "01010010101111101010111110101001010";
    case '<': return "00010001000100010000010000010000010";
    case '>': return "01000001000001000001000100010001000";
    case '(': return "00010001000100001000010000010000010";
    case ')': return "01000001000001000010000100010001000";
    case '\'': return "00100001000100000000000000000000000";
    case '!': return "00100001000010000100001000000000100";
    case '?': return "01110100010000100010001000000000100";
    case '_': return "00000000000000000000000000000011111";
    case '*': return "00000001001010101110101010010000000";
    case '=': return "00000000001111100000111110000000000";
    default: return "00000000000000000000000000000000000";
    }
}

/* the LCD look (PROBLEM 6's LCD skin): text in a 5x7 dot matrix, lit dots glowing, dark ones faintly there */
void dotText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float h, juce::Colour col,
             juce::Justification j = juce::Justification::centred, bool on = true)
{
    const float px = juce::jmax(0.9f, h / 8.2f);
    float w = (float)t.length() * 6.0f * px - px, sx = 1.0f;
    if (w > r.getWidth() && w > 0.0f) { sx = r.getWidth() / w; w = r.getWidth(); }
    const float hh = 7.0f * px;
    const float x = j.testFlags(juce::Justification::left) ? r.getX() : j.testFlags(juce::Justification::right) ? r.getRight() - w : r.getCentreX() - w * 0.5f;
    const float y = j.testFlags(juce::Justification::top) ? r.getY() : j.testFlags(juce::Justification::bottom) ? r.getBottom() - hh : r.getCentreY() - hh * 0.5f;
    juce::Path lit, off;
    const float dot = px * 0.86f;
    for (int i = 0; i < t.length(); i++) {
        const char *gl = glyph(t[i]);
        const float cx = x + (float)i * 6.0f * px * sx;
        for (int k = 0; k < 35; k++)
            (gl[k] == '1' ? lit : off).addRectangle(cx + (float)(k % 5) * px * sx, y + (float)(k / 5) * px, dot * sx, dot);
    }
    g.setColour(col.withAlpha(0.045f));
    g.fillPath(off);
    if (!on) { g.setColour(col.withAlpha(0.62f)); g.fillPath(lit); return; }
    g.setColour(col.withAlpha(0.16f));
    g.strokePath(lit, juce::PathStrokeType(2.2f));
    g.setColour(col.withAlpha(0.95f));
    g.fillPath(lit);
}
/* a lit outline (a frame, a box) with its glow */
void glowStroke(juce::Graphics &g, const juce::Path &p, juce::Colour col, float w)
{
    g.setColour(col.withAlpha(0.12f));
    g.strokePath(p, juce::PathStrokeType(w + 3.5f));
    g.setColour(col.withAlpha(0.9f));
    g.strokePath(p, juce::PathStrokeType(w));
}
/* a section's frame: its title in a gap of the top line */
void frame(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, juce::Colour col, float th = 11.0f)
{
    const float px = juce::jmax(0.9f, th / 8.2f), tw = (float)title.length() * 6.0f * px - px;
    const float gx0 = r.getX() + 14.0f, gx1 = gx0 + tw + 12.0f, cr = 5.0f;
    juce::Path p;
    p.startNewSubPath(gx1, r.getY());
    p.lineTo(r.getRight() - cr, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + cr);
    p.lineTo(r.getRight(), r.getBottom() - cr);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - cr, r.getBottom());
    p.lineTo(r.getX() + cr, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - cr);
    p.lineTo(r.getX(), r.getY() + cr);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + cr, r.getY());
    p.lineTo(gx0, r.getY());
    glowStroke(g, p, col, 1.4f);
    dotText(g, title, juce::Rectangle<float>(gx0 + 6.0f, r.getY() - th * 0.5f - 1.0f, tw + 2.0f, th + 2.0f), th, col, juce::Justification::centredLeft);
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
    /* the glass: dark, a little lighter in the middle, a faint diagonal sheen */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff17191c), (float)getWidth() * 0.5f, (float)getHeight() * 0.45f,
                                           juce::Colour(0xff0a0b0d), 0.0f, 0.0f, true));
    g.fillAll();
    {
        juce::Path sheen;
        sheen.startNewSubPath(1050.0f, 0.0f); sheen.lineTo(1130.0f, 0.0f); sheen.lineTo(900.0f, 910.0f); sheen.lineTo(820.0f, 910.0f); sheen.closeSubPath();
        g.setColour(juce::Colours::white.withAlpha(0.018f));
        g.fillPath(sheen);
    }
    const int t = track();
    const Pattern p = proc.current();
    const auto &tr = p.t[t];
    const auto mouse = getMouseXYRelative().toFloat();
    const auto hov = isMouseOver(true) ? at(mouse) : Where{};

    /* the tracks */
    for (int i = 0; i < NTR; ++i) {
        const juce::Rectangle<float> r(TR_X, TR_Y + (float)i * TR_H, TR_W, TR_H - 8.0f);
        const bool on = i == t, over = hov.what == H_TRACK && hov.a == i;
        if (on) { g.setColour(CY.withAlpha(0.10f)); g.fillRoundedRectangle(r, 4.0f); }
        juce::Path box;
        box.addRoundedRectangle(r, 4.0f);
        glowStroke(g, box, on ? CY : CY.withAlpha(over ? 0.55f : 0.3f), on ? 1.6f : 1.0f);
        dotText(g, TR_SHORT[i], r.reduced(12.0f, 8.0f).removeFromTop(22.0f), 17.0f, CY, juce::Justification::centredLeft, on || over);
        dotText(g, MACH_NAME[proc.machineOf(i)], r.reduced(12.0f, 9.0f).removeFromBottom(12.0f), 10.0f, CY,
                juce::Justification::centredLeft, on);
    }

    /* the pages and the steps of the selected track */
    for (int i = 0; i < 4; ++i) {
        const juce::Rectangle<float> r(X0 + (float)i * (PAGE_W + 4.0f), STEP_Y, PAGE_W, STEP_H);
        const bool used = tr.length > i * 16;
        juce::Path box;
        box.addRectangle(r);
        if (i == page) { g.setColour(PU.withAlpha(0.22f)); g.fillRect(r); }
        glowStroke(g, box, i == page ? PU : CY.withAlpha(used ? 0.45f : 0.18f), 1.2f);
        dotText(g, juce::String(i + 1), r, 12.0f, i == page ? PU.brighter(0.3f) : CY, juce::Justification::centred, used);
    }
    const float sx = X0 + 4.0f * (PAGE_W + 4.0f) + 8.0f, sw = (1584.0f - sx) / 16.0f;
    const int now = proc.showsPlay() ? proc.stepNow[t].load() : -1;
    for (int k = 0; k < 16; ++k) {
        const int s = page * 16 + k;
        const juce::Rectangle<float> r(sx + (float)k * sw, STEP_Y, sw - 5.0f, STEP_H);
        const Step &st = tr.s[s];
        const bool inLen = s < tr.length;
        const float a = inLen ? 1.0f : 0.35f;
        juce::Path box;
        box.addRectangle(r);
        glowStroke(g, box, (k % 4 == 0 ? CY.withAlpha(0.6f) : CY.withAlpha(0.35f)).withMultipliedAlpha(a), 1.1f);
        /* a trig fills the box's upper half like a lit key; a trigless lock: a thin bar */
        if (st.type == TRIG_NOTE) {
            g.setColour(PU.withAlpha(0.18f * a)); g.fillRect(r.reduced(2.0f));
            g.setColour(PU.withAlpha(0.95f * a)); g.fillRect(r.reduced(5.0f).removeFromTop(r.getHeight() * 0.42f));
        } else if (st.type == TRIG_LOCK) {
            g.setColour(PU.withAlpha(0.7f * a)); g.fillRect(r.reduced(5.0f).removeFromTop(4.0f));
        }
        bool anyLock = false;
        for (const auto &l : st.lock) anyLock = anyLock || l.p != 255;
        if (anyLock) { g.setColour(YEL); g.fillRect(r.getRight() - 10.0f, r.getY() + 5.0f, 5.0f, 5.0f); }
        if (s == now) { juce::Path n; n.addRectangle(r.expanded(2.0f)); glowStroke(g, n, CY, 1.6f); }
        if (s == lockS) { juce::Path n; n.addRectangle(r.expanded(3.0f)); glowStroke(g, n, YEL, 2.0f); }
        dotText(g, juce::String(s + 1), r.reduced(6.0f, 5.0f).removeFromBottom(10.0f), 9.0f, st.type == TRIG_NOTE ? PU.brighter(0.4f) : CY,
                juce::Justification::centredLeft, inLen);
    }

    /* the groups */
    const auto &gs = groups();
    for (int gi = 0; gi < (int)gs.size(); ++gi) {
        const auto &gr = gs[(size_t)gi];
        const auto col = gr.global ? PU.brighter(0.25f) : CY;
        juce::String head = gr.name;
        if (gi == 0) head << " - " << MACH_NAME[proc.machineOf(t)] << " >";
        frame(g, juce::Rectangle<float>(gr.x, gr.y + 6.0f, gr.w, G_H - 14.0f), head, col);
        if (gr.global)
            dotText(g, "ALL TRACKS", juce::Rectangle<float>(gr.x + gr.w - 112.0f, gr.y + 12.0f, 100.0f, 12.0f), 8.5f, col,
                    juce::Justification::centredRight, false);
        else if (lockS >= 0)
            dotText(g, "LOCKS ON STEP " + juce::String(lockS + 1), juce::Rectangle<float>(gr.x + gr.w - 200.0f, gr.y + 12.0f, 188.0f, 12.0f),
                    8.5f, YEL, juce::Justification::centredRight);
        for (int k = 0; k < (int)gr.tps.size(); ++k) {
            const auto r = knobR(gi, k);
            const juce::String name = knobName(gi, k);
            const bool none = name.isEmpty();
            const int pi = paramOf(gi, k);
            const auto &d = params()[(size_t)pi];
            const float v = shown(pi);
            const bool locked = lockS >= 0 && !gr.global && d.tp < NLOCKABLE && tr.s[lockS].hasLock(d.tp);
            const bool over = hov.what == H_KNOB && hov.a == gi && hov.b == k;
            const float rad = juce::jmin(21.0f, r.getWidth() * 0.27f);
            const juce::Point<float> c(r.getCentreX(), r.getY() + 24.0f + rad);
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
            const auto kc = locked ? YEL : col;
            dotText(g, none ? juce::String("-") : name, r.withHeight(14.0f).reduced(2.0f, 0.0f), 10.0f, kc, juce::Justification::centred, !none);
            if (none) { segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), 0.0f, a0, a1, false, col, true); continue; }
            const bool bip = d.kind == K_BI || d.kind == K_PAN || d.kind == K_TUNE || d.kind == K_FINE;
            segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), v, a0, a1, bip, over ? kc.brighter(0.35f) : kc);
            dotText(g, juce::String(paramText(pi, v, gr.global ? -1 : proc.machineOf(t))).toUpperCase(),
                    juce::Rectangle<float>(r.getX() + 2.0f, c.y + rad + 11.0f, r.getWidth() - 4.0f, 12.0f), 9.5f, kc);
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
        if (e.mods.isPopupMenu()) {   /* right click: the track's MIDI out */
            juce::PopupMenu m;
            m.addSectionHeader(TR_SHORT[drag.a]);
            addMidiMenu(m, proc, drag.a);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                [self = juce::Component::SafePointer<Edit>(this), tr = drag.a](int r) {
                    if (self != nullptr) { midiMenuResult(self->proc, tr, r); self->repaint(); }
                });
        }
        break;
    case H_PAGE: page = drag.a; break;
    case H_MACH: machineMenu(); break;
    case H_STEP: {
        const int s = page * 16 + drag.a;
        if (e.mods.isPopupMenu()) { lockS = lockS == s ? -1 : s; break; }   /* hold the step (again: let go) */
        proc.editCurrent([&](Pattern &p) {
            Step &st = p.t[t].s[s];
            if (st.type == TRIG_NOTE) st.type = TRIG_NONE;   /* off: its locks and condition wait for it, as on the panel and in SEQ */
            else st.type = TRIG_NOTE;
        }, juce::String(TR_SHORT[t]) + " STEP " + juce::String(s + 1));
        break;
    }
    case H_KNOB: {
        const int pi = paramOf(drag.a, drag.b);
        if (e.mods.isPopupMenu()) {   /* the host's menu (MIDI learn), as on the panel */
            drag = {};
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(proc.param(pi))) menu->showNativeMenu(ed->getMouseXYRelative());
            break;
        }
        dragY = e.position.y;
        dragVal = shown(pi);
        if (lockS < 0 || params()[(size_t)pi].track < 0) grip.take(proc.param(pi));
        break;
    }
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
    grip.letGo();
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
    if (lockS < 0 || d.track < 0) swtd::gestureTouch(this, proc.param(pi));   /* (one automation move per turn of the wheel) */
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
    if (proc.showsPlay()) s += proc.stepNow[t].load() * 1000.0;
    const int ver = proc.patternVersion();
    if (s != sum || ver != lastVer || ++tick % 15 == 0) repaint();
    sum = s;
    lastVer = ver;
}
} // namespace hzui
