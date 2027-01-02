/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Panel.h"
#include "../Grip.h"
#include "../PadAudition.h"
#include "Render.h"
#include "Art.h"
#include "DotFont.h"
#include "BinaryData.h"
#include <cmath>
#include <cstring>
#include "../../common/SwtdPicture.h"

using namespace hz;
using dfui::renderKnob;
using dfui::renderRectButton;
using dfui::shadowMargin;

namespace hzui
{
/* The fonts: held while a window is open, let go with the last one - never in statics (FL Studio hung on closing). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize))
{
}
juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}

namespace
{
/* the colours: the print (white, the second functions in a pale mint), the pads' cyan, the steps' synthwave purple */
const juce::Colour PRINT_W(0xffe9eef0), MINT(0xffa9e6d6), CYAN(0xff00d4ff), PURPLE(0xffc04dff), PURPLE_HOT(0xffe2a2ff);
const juce::Colour KEY_LIT(0xffdbe8ff), REC_RED(0xffff3b3b), PLAY_GREEN(0xff47ff8a), OLED(0xffcfe4ff);
constexpr float PRINT = 1.3f;   /* every legend's size, in one factor */
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f)
{
    size *= PRINT;
    g.setColour(c);
    auto f = font(size, bold);
    const float tw0 = juce::GlyphArrangement::getStringWidth(f, s);
    if (tw0 > w - 2.0f) {
        const float sq = juce::jmax(0.8f, (w - 2.0f) / tw0);
        f = f.withHorizontalScale(sq);
        if (tw0 * sq > w - 2.0f) f = font(size * (w - 2.0f) / (tw0 * sq), bold).withHorizontalScale(sq);
    }
    g.setFont(f);
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f, cy - size, w, size * 2.0f), juce::Justification::centred, false);
}
/* a second function, printed under a key: mint, underlined */
void sub(juce::Graphics &g, const juce::String &s, float cx, float cy, float w = 90.0f)
{
    text(g, s, cx, cy, 9.0f, MINT, true, w);
    const float tw = juce::jmin(w - 4.0f, juce::GlyphArrangement::getStringWidth(font(9.0f * PRINT, true), s));
    g.setColour(MINT.withAlpha(0.75f));
    g.fillRect(cx - tw * 0.5f, cy + 7.5f, tw, 1.1f);
}

/* the layout (panel units) */
namespace L
{
constexpr float PAD = 100.0f;
const float PAD_X[4] = {261.0f, 389.0f, 518.0f, 647.0f};
const float PAD_Y[3] = {637.0f, 494.0f, 350.0f};   /* (the bottom row first: BD SD RS CP) */
const juce::Rectangle<float> SCREEN(767.0f, 105.0f, 321.0f, 231.0f), OLED(812.0f, 150.0f, 231.0f, 120.0f);
const float ENC_X[4] = {1155.0f, 1267.0f, 1379.0f, 1491.0f}, ENC_Y[2] = {150.0f, 270.0f};
const float PAGE_X[6] = {1156.0f, 1222.0f, 1290.0f, 1357.0f, 1425.0f, 1490.0f};
constexpr float PAGE_Y = 392.0f;
const float BANK_X[4] = {798.0f, 885.0f, 973.0f, 1059.0f};
constexpr float BANK_Y0 = 602.0f, BANK_Y1 = 669.0f, LED_Y = 547.0f;
inline float stepX(int i) { return 107.0f + 86.5f * (float)i; }
constexpr float STEP_Y = 788.0f;
const juce::Point<float> BADGE(1505.0f, 885.0f);
} // namespace L

/* the pads' order: the bottom row BD SD RS CP, then BT LT MT HT, the top CH OH CY CB */
juce::Point<float> padCentre(int t) { return {L::PAD_X[t % 4], L::PAD_Y[t / 4]}; }

/* swtdr34mz's plaque: a small black badge screwed on, its cyan oscilloscope */
[[maybe_unused]] void drawBadge(juce::Graphics &g, juce::Rectangle<float> b)
{
    g.setColour(juce::Colour(0x90000000));
    g.fillRoundedRectangle(b.translated(1.5f, 2.5f), 4.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff26262c), b.getX(), b.getY(), juce::Colour(0xff0c0c10), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawRoundedRectangle(b.reduced(0.6f), 4.0f, 0.8f);
    for (float sx : {b.getX() + 7.0f, b.getRight() - 7.0f}) {
        auto s = juce::Rectangle<float>(5.0f, 5.0f).withCentre({sx, b.getCentreY()});
        g.setColour(juce::Colour(0xff8a8e96));
        g.fillEllipse(s);
        g.setColour(juce::Colour(0xff3a3c42));
        g.drawLine(s.getX() + 1.0f, s.getCentreY() - 0.8f, s.getRight() - 1.0f, s.getCentreY() + 0.8f, 0.9f);
    }
    auto scope = b.reduced(14.0f, 6.0f).removeFromLeft(b.getHeight() * 1.3f);
    g.setColour(juce::Colour(0xff020608));
    g.fillRoundedRectangle(scope, 2.0f);
    juce::Path w;
    for (int i = 0; i <= 40; ++i) {
        const float x = scope.getX() + 2.0f + (scope.getWidth() - 4.0f) * (float)i / 40.0f;
        const float y = scope.getCentreY() + std::sin((float)i * 0.47f) * std::exp(-(float)i * 0.04f) * scope.getHeight() * 0.32f;
        if (i == 0) w.startNewSubPath(x, y); else w.lineTo(x, y);
    }
    g.setColour(CYAN.withAlpha(0.35f));
    g.strokePath(w, juce::PathStrokeType(2.4f));
    g.setColour(CYAN);
    g.strokePath(w, juce::PathStrokeType(0.9f));
    g.setColour(PRINT_W.withAlpha(0.9f));
    g.setFont(font(12.5f, true));
    g.drawText("SWTDR34MZ", juce::Rectangle<float>(scope.getRight() + 4.0f, b.getY(), b.getRight() - scope.getRight() - 12.0f, b.getHeight()),
               juce::Justification::centredLeft, false);
}

/* the name under the screen: HERZRASEN in a wide bold face, a heartbeat line through it */
void drawName(juce::Graphics &g, float x, float cy)
{
    g.setColour(PRINT_W);
    g.setFont(font(30.0f, true).withExtraKerningFactor(0.02f));
    g.drawText("HERZRASEN", juce::Rectangle<float>(x, cy - 18.0f, 230.0f, 36.0f), juce::Justification::centredLeft, false);
    juce::Path p;
    const float y = cy + 2.0f, x0 = x + 196.0f;
    p.startNewSubPath(x0, y);
    p.lineTo(x0 + 10.0f, y); p.lineTo(x0 + 14.0f, y - 12.0f); p.lineTo(x0 + 19.0f, y + 10.0f); p.lineTo(x0 + 23.0f, y - 4.0f);
    p.lineTo(x0 + 27.0f, y); p.lineTo(x0 + 48.0f, y);
    g.setColour(PURPLE.withAlpha(0.3f));
    g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(PURPLE_HOT);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/* a glow that stays inside its box: soft layers of a colour around a shape */
void glowPath(juce::Graphics &g, const juce::Path &p, juce::Colour c, float amount, float width)
{
    if (amount <= 0.01f) return;
    for (int i = 3; i >= 1; --i) {
        g.setColour(c.withAlpha(0.10f * amount));
        g.strokePath(p, juce::PathStrokeType(width + 2.2f * (float)i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(c.interpolatedWith(juce::Colours::white, 0.35f * amount).withAlpha(0.35f + 0.65f * amount));
    g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
float hashF(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777216.0f;
}
float vnoiseF(float x, float y, uint32_t s)
{
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    const float fx = x - (float)xi, fy = y - (float)yi, ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
    const float a = hashF(xi, yi, s), b = hashF(xi + 1, yi, s), c = hashF(xi, yi + 1, s), d = hashF(xi + 1, yi + 1, s);
    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy;
}
/* no part sits exactly like another in its hole: a hair turned, a hair off its place */
juce::AffineTransform seat(uint32_t seed, juce::Point<float> c, bool turn = true)
{
    const float a = turn ? (hashF((int)seed, 1, 91u) - 0.5f) * 0.016f : 0.0f;
    const float dx = (hashF((int)seed, 2, 91u) - 0.5f) * 1.0f, dy = (hashF((int)seed, 3, 91u) - 0.5f) * 1.0f;
    return juce::AffineTransform::rotation(a, c.x, c.y).translated(dx, dy);
}
} // namespace

/* ========================================================================================== Knob === */
/* a knob bound to a parameter (MAIN VOLUME, TRACK LEVEL) or to the macro amount (param -1) */
struct Panel::Knob : juce::Component
{
    Panel &panel;
    int pidx;
    juce::RangedAudioParameter *param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d, value = 0.0f, dragStart = 0.0f;
    uint32_t seed;
    int dragY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    Knob(Panel &pn, int p, float cx, float cy, float dia, uint32_t sd) : panel(pn), pidx(-2), d(dia), seed(sd)
    {
        const float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        rebind(p);
    }
    void rebind(int p)
    {
        if (p == pidx) return;
        grip.letGo();
        pidx = p;
        att.reset();
        param = panel.proc.param(p);
        if (param != nullptr) {
            att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) { value = param->convertTo0to1(v); repaint(); });
            att->sendInitialUpdate();
        } else value = panel.proc.quickPerf.load();
    }
    float angle() const { return (value * 2.0f - 1.0f) * 2.618f; }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float a = angle();
        if (dfui::stale(cache, cacheScale, density) || std::fabs(a - cacheAngle) > 0.004f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, dfui::KS_ENCODER, seed, sc, a);
            cacheAngle = a;
            cacheScale = sc;
        }
        const float m = shadowMargin(d);
        auto c = getLocalBounds().toFloat().getCentre();
        g.addTransform(seat(seed, c, false));
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(c));
        /* the white dot on its cap */
        const float r = d * 0.36f;
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.fillEllipse(juce::Rectangle<float>(4.2f, 4.2f).withCentre({c.x + r * std::sin(a), c.y - r * std::cos(a)}));
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void set(float v)
    {
        v = juce::jlimit(0.0f, 1.0f, v);
        if (att) att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        else { value = v; panel.proc.quickPerf.store(v); repaint(); }
        if (pidx >= 0) panel.lastTouched = pidx, panel.lastTouchAt = juce::Time::getMillisecondCounter();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param != nullptr)
                if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                    if (auto *ctx = ed->getHostContext())
                        if (auto menu = ctx->getContextMenuForParameter(param)) menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        grip.take(param);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) set(dragStart + (float)(dragY - e.getScreenY()) / (e.mods.isShiftDown() ? 900.0f : 220.0f));
    }
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    Grip grip;
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (att) swtd::gestureTouch(this, param), set(param->getDefaultValue());
        else set(1.0f);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (att) swtd::gestureTouch(this, param);   /* (one automation move per turn of the wheel) */
        set(value + w.deltaY * 0.2f);
    }
};

/* ======================================================================================= Encoder === */
/* a data encoder (A..H): endless, it turns what the page puts on it */
struct Panel::Encoder : juce::Component
{
    Panel &panel;
    int k;
    float d, angle = 0.0f;
    uint32_t seed;
    int lastY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    Encoder(Panel &pn, int kk, float cx, float cy, float dia, uint32_t sd) : panel(pn), k(kk), d(dia), seed(sd)
    {
        const float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        angle = (float)kk * 0.7f;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        if (dfui::stale(cache, cacheScale, density) || std::fabs(angle - cacheAngle) > 0.02f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, dfui::KS_ENCODER, seed, sc, angle);
            cacheAngle = angle;
            cacheScale = sc;
        }
        const float m = shadowMargin(d);
        g.addTransform(seat(seed, getLocalBounds().toFloat().getCentre(), false));
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(getLocalBounds().toFloat().getCentre()));
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            const auto s = panel.slot(k);
            if (s.param >= 0)
                if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                    if (auto *ctx = ed->getHostContext())
                        if (auto menu = ctx->getContextMenuForParameter(panel.proc.param(s.param))) menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        lastY = e.getScreenY();
        const auto s = panel.slot(k);
        if (s.param >= 0 && panel.heldStep < 0) grip.take(panel.proc.param(s.param));
    }
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    Grip grip;
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        const float dy = (float)(lastY - e.getScreenY());
        lastY = e.getScreenY();
        if (dy == 0.0f) return;
        panel.turn(k, dy, e.mods.isAltDown(), e.mods.isCommandDown() || e.mods.isCtrlDown());
        angle += dy * 0.03f;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override { panel.resetSlot(k); }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        const float dy = w.deltaY * 60.0f;
        const auto s = panel.slot(k);
        if (s.param >= 0 && panel.heldStep < 0) swtd::gestureTouch(this, panel.proc.param(s.param));   /* (one automation move per turn) */
        panel.turn(k, dy, e.mods.isAltDown(), e.mods.isCommandDown() || e.mods.isCtrlDown());
        angle += dy * 0.03f;
        repaint();
    }
};

/* =========================================================================================== Key === */
/* a black rubber key: its legend printed on it (or an icon), lit from inside when it is on */
struct Panel::Key : juce::Component
{
    float w, h;
    uint32_t seed;
    juce::String legend, tip;
    int icon = 0;   /* 0 text, 1 REC, 2 PLAY, 3 STOP, 4 chain, 5 song, 6 heart (tap), 7 gear */
    juce::Colour colour = KEY_LIT;
    std::function<float()> lit;
    std::function<void(const juce::ModifierKeys &)> onDown;
    std::function<void()> onUp;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    bool down = false;
    Key(float cx, float cy, float bw, float bh, const juce::String &t, uint32_t sd, int ic = 0) : w(bw), h(bh), seed(sd), legend(t), icon(ic)
    {
        const float m = shadowMargin(h) + h * 0.3f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
        tip = t;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float l = std::round(litNow * 10.0f) / 10.0f;
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, icon ? juce::Colour(0xff202028) : colour, icon ? 0.0f : l * 0.35f, true);
            cacheLit = l;
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre().translated(0.0f, down ? 0.7f : 0.0f);
        g.addTransform(seat(seed, ctr));
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
        const float on = litNow;
        if (icon == 0) {
            auto f = font(11.5f, true);
            const float tw = juce::GlyphArrangement::getStringWidth(f, legend);
            if (tw > w - 8.0f) f = f.withHorizontalScale(juce::jmax(0.72f, (w - 8.0f) / tw));
            g.setFont(f);
            const auto box = juce::Rectangle<float>(w, h).withCentre(ctr);
            if (on > 0.05f) {
                /* lit: the letters glow from inside, a soft halo around them, all inside the key */
                g.setColour(colour.withAlpha(0.25f * on));
                for (float o : {-1.2f, 1.2f}) g.drawText(legend, box.translated(o, 0.0f), juce::Justification::centred, false);
                g.setColour(colour.interpolatedWith(juce::Colours::white, 0.5f).withAlpha(0.6f + 0.4f * on));
            } else g.setColour(juce::Colour(0xff9aa3ad).withAlpha(0.9f));
            g.drawText(legend, box, juce::Justification::centred, false);
            return;
        }
        juce::Path p;
        const float s = h * 0.22f;
        juce::Colour c = PRINT_W;
        switch (icon) {
        case 1: p.addEllipse(ctr.x - s, ctr.y - s, 2 * s, 2 * s); c = REC_RED; break;
        case 2: p.addTriangle(ctr.x - s * 0.8f, ctr.y - s, ctr.x - s * 0.8f, ctr.y + s, ctr.x + s, ctr.y); c = PLAY_GREEN; break;
        case 3: p.addRoundedRectangle(ctr.x - s * 0.9f, ctr.y - s * 0.9f, 1.8f * s, 1.8f * s, 2.0f); c = PRINT_W; break;
        case 4: p.addRoundedRectangle(ctr.x - s * 1.2f, ctr.y - s * 0.6f, s * 1.4f, s * 0.9f, 2.0f);
                p.addRoundedRectangle(ctr.x - s * 0.2f, ctr.y - s * 0.3f, s * 1.4f, s * 0.9f, 2.0f); c = PRINT_W; break;
        case 5: for (int i = 0; i < 3; ++i) { p.startNewSubPath(ctr.x - s, ctr.y - s * 0.7f + (float)i * s * 0.7f); p.lineTo(ctr.x + s, ctr.y - s * 0.7f + (float)i * s * 0.7f); }
                c = PRINT_W; break;
        case 6: {   /* the heart: TAP */
            p.startNewSubPath(ctr.x, ctr.y + s);
            p.cubicTo(ctr.x - s * 1.6f, ctr.y - s * 0.1f, ctr.x - s * 0.8f, ctr.y - s * 1.4f, ctr.x, ctr.y - s * 0.45f);
            p.cubicTo(ctr.x + s * 0.8f, ctr.y - s * 1.4f, ctr.x + s * 1.6f, ctr.y - s * 0.1f, ctr.x, ctr.y + s);
            c = MINT;
            break;
        }
        default: p.addEllipse(ctr.x - s * 0.7f, ctr.y - s * 0.7f, 1.4f * s, 1.4f * s);
                 for (int i = 0; i < 8; ++i) {
                     const float a = (float)i * 0.785f;
                     p.startNewSubPath(ctr.x + std::cos(a) * s * 0.75f, ctr.y + std::sin(a) * s * 0.75f);
                     p.lineTo(ctr.x + std::cos(a) * s * 1.1f, ctr.y + std::sin(a) * s * 1.1f);
                 }
                 c = PRINT_W; break;
        }
        glowPath(g, p, c, 0.35f + 0.65f * on, 1.6f);
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.6f && std::fabs((float)y - c.y) < h * 0.65f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        down = true;
        repaint();
        if (onDown) onDown(e.mods);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
        if (onUp) onUp();
    }
    void update()
    {
        const float l = lit ? juce::jlimit(0.0f, 1.0f, lit()) : 0.0f;
        if (std::fabs(l - litNow) > 0.05f) { litNow = l; repaint(); }
    }
};

/* =========================================================================================== Pad === */
struct Panel::Pad : juce::Component
{
    Panel &panel;
    int index;
    uint32_t seed;
    juce::Image img[4];   /* off, on, hit, the selected track's */
    float imgScale[4] = {};
    int state = 1, shown = -1;
    float amt = 0.0f;
    int downY = 0;
    bool hitTest(int x, int y) override   /* the pad itself, not its margin */
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) <= L::PAD * 0.5f + 1.0f && std::fabs((float)y - c.y) <= L::PAD * 0.5f + 1.0f;
    }
    Pad(Panel &pn, int i, uint32_t sd) : panel(pn), index(i), seed(sd)
    {
        const auto c = padCentre(i);
        const float s = L::PAD + 12.0f;
        setBounds(juce::Rectangle<float>(s, s).withCentre(c).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        if (dfui::stale(img[state], imgScale[state], density)) {
            const float sc = dfui::madeAt(img[state], imgScale[state], density);
            static const float GL[4] = {0.0f, 0.7f, 1.0f, 0.88f};
            const float glow = GL[state];
            img[state] = dfui::renderLitPad(L::PAD - 12.0f, L::PAD - 12.0f, seed, sc, CYAN, glow);
            imgScale[state] = sc;
        }
        g.addTransform(seat(seed, getLocalBounds().toFloat().getCentre()));
        g.drawImage(img[state], getLocalBounds().toFloat().withSizeKeepingCentre((float)img[state].getWidth() / imgScale[state],
                                                                                  (float)img[state].getHeight() / imgScale[state]));
        /* years of fingers: drawn once per size, the same on every state */
        if (dfui::stale(wear, wearScale, density)) {
            const float sc = dfui::madeAt(wear, wearScale, density);
            wear = makeWear(sc);
            wearScale = sc;
        }
        g.drawImage(wear, getLocalBounds().toFloat());
    }
    juce::Image wear;
    float wearScale = 0.0f;
    /* the silicone where the fingers land: polished smooth (a soft sheen), a thumb's print or two, a grey film of skin
       grease, grime pressed into the rim and the corners, a few specks - each pad its own, the busy ones (the kick,
       the snare, the hats) worn the most */
    juce::Image makeWear(float sc)
    {
        const auto lb = getLocalBounds().toFloat();
        juce::Image im = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(lb.getWidth() * sc)), juce::jmax(1, (int)std::ceil(lb.getHeight() * sc)), true);
        juce::Graphics g(im);
        g.addTransform(juce::AffineTransform::scale(sc));
        const float cs = L::PAD - 18.0f;
        const auto cap = juce::Rectangle<float>(cs, cs).withCentre(lb.getCentre());
        juce::Path capP;
        capP.addRoundedRectangle(cap, 4.5f);
        g.reduceClipRegion(capP);
        juce::Random r((juce::int64)seed * 7919 + 13);
        const float use = index == 0 || index == 1 || index == 8 ? 1.0f : (index == 9 || index == 3 ? 0.75f : 0.45f + 0.3f * r.nextFloat());
        const juce::Colour wh = juce::Colours::white, bk = juce::Colours::black;
        /* where the fingers land: a little below and off the middle */
        const juce::Point<float> hit(cap.getCentreX() + (r.nextFloat() - 0.5f) * cs * 0.22f, cap.getCentreY() + cs * (0.05f + 0.12f * r.nextFloat()));
        /* the grease film: a soft milky patch, the polished sheen in it */
        {
            const float rr = cs * (0.34f + 0.1f * use);
            juce::ColourGradient gf(juce::Colour(0xffc9d2d6).withAlpha(0.17f * use), hit.x, hit.y, juce::Colour(0xffc9d2d6).withAlpha(0.0f), hit.x + rr, hit.y, true);
            g.setGradientFill(gf);
            g.fillEllipse(hit.x - rr, hit.y - rr * 0.85f, rr * 2.0f, rr * 1.7f);
            const juce::Point<float> sh(hit.x - cs * 0.08f, hit.y - cs * 0.1f);
            juce::ColourGradient sg(wh.withAlpha(0.07f * use), sh.x, sh.y, wh.withAlpha(0.0f), sh.x + rr * 0.6f, sh.y, true);
            g.setGradientFill(sg);
            g.fillEllipse(sh.x - rr * 0.6f, sh.y - rr * 0.45f, rr * 1.2f, rr * 0.9f);
        }
        /* a duller, greyer haze where skin has rubbed for years (dirt worked into the silicone) */
        for (int k = 0; k < 5; ++k) {
            const juce::Point<float> c(hit.x + (r.nextFloat() - 0.5f) * cs * 0.45f, hit.y + (r.nextFloat() - 0.5f) * cs * 0.4f);
            const float rr = cs * (0.08f + 0.12f * r.nextFloat());
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3c3c).withAlpha(0.07f * use), c.x, c.y, juce::Colour(0x003a3c3c), c.x + rr, c.y, true));
            g.fillEllipse(c.x - rr, c.y - rr * 0.8f, rr * 2.0f, rr * 1.6f);
        }
        /* thumb prints: whorls of fine ridges, broken, faint */
        const int prints = use > 0.7f ? 2 : 1;
        for (int pI = 0; pI < prints; ++pI) {
            const juce::Point<float> c(hit.x + (r.nextFloat() - 0.5f) * cs * 0.3f, hit.y + (r.nextFloat() - 0.5f) * cs * 0.25f);
            const float rx = cs * (0.15f + 0.05f * r.nextFloat()), ry = rx * 1.3f, ang = (r.nextFloat() - 0.5f) * 1.2f;
            g.saveState();
            g.addTransform(juce::AffineTransform::rotation(ang, c.x, c.y));
            for (int k = 1; k < 14; ++k) {
                const float t = (float)k / 14.0f;
                juce::Path ridge;
                const float a0 = r.nextFloat() * 6.283f, span = 2.0f + 3.5f * r.nextFloat();
                ridge.addCentredArc(c.x, c.y + t * ry * 0.15f, rx * t, ry * t, 0.0f, a0, a0 + span, true);
                g.setColour((k & 1 ? wh : bk).withAlpha((0.06f + 0.05f * r.nextFloat()) * use * (1.0f - t * 0.6f)));
                g.strokePath(ridge, juce::PathStrokeType(0.45f));
            }
            g.restoreState();
        }
        /* grime in the rim and the corners: grey-brown, blotchy, more at the bottom */
        for (int k = 0; k < 70; ++k) {
            const float side = r.nextFloat();
            juce::Point<float> q;
            const float u = r.nextFloat();
            if (side < 0.35f) q = {cap.getX() + u * cs, cap.getBottom() - 1.0f - r.nextFloat() * 2.5f};
            else if (side < 0.55f) q = {cap.getX() + u * cs, cap.getY() + 0.8f + r.nextFloat() * 1.5f};
            else if (side < 0.78f) q = {cap.getX() + 0.8f + r.nextFloat() * 2.0f, cap.getY() + u * cs};
            else q = {cap.getRight() - 0.8f - r.nextFloat() * 2.0f, cap.getY() + u * cs};
            const float sz = 1.0f + 2.5f * r.nextFloat();
            g.setColour(juce::Colour(0xff2a2420).withAlpha((0.08f + 0.12f * r.nextFloat()) * (0.5f + 0.5f * use)));
            g.fillEllipse(q.x - sz * 0.5f, q.y - sz * 0.5f, sz, sz * 0.7f);
        }
        /* specks and a fibre */
        for (int k = 0; k < 7; ++k) {
            const float x = cap.getX() + r.nextFloat() * cs, y = cap.getY() + r.nextFloat() * cs, sz = 0.4f + 0.7f * r.nextFloat();
            g.setColour((r.nextBool() ? juce::Colour(0xff1c1814) : juce::Colour(0xffd8d4cc)).withAlpha(0.25f + 0.25f * r.nextFloat()));
            g.fillEllipse(x, y, sz, sz);
        }
        return im;
    }
    void setState(int s) { if (s != state) { state = s; repaint(); } }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { if (panel.padMode == PM_SCENE) panel.sceneMuteMenu(index); else if (panel.padMode == PM_CHRO) panel.scaleMenu(); return; }
        const float rel = 1.0f - (float)e.y / (float)getHeight();
        downY = e.getScreenY();
        panel.mouseClick = true;   /* (AUDITION off: the click only selects) */
        panel.padDown(index, juce::jlimit(0.25f, 1.0f, 0.35f + 0.75f * rel), e.mods);
        panel.mouseClick = false;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        /* PERF: the press, deeper as the mouse goes up */
        if (panel.padMode == PM_PERF)
            panel.proc.perfAmt[index].store(juce::jlimit(0.0f, 1.0f, 0.6f + (float)(downY - e.getScreenY()) / 150.0f));
    }
    void mouseUp(const juce::MouseEvent &) override { panel.padUp(index); }
};

/* ======================================================================================= StepKey === */
struct Panel::StepKey : juce::Component
{
    Panel &panel;
    int i;
    uint32_t seed;
    float w = 70.0f, h = 64.0f;
    juce::Image cache;
    float cacheScale = 0.0f, cacheLit = -1.0f;
    /* what it shows: 0 off, 1 trig, 2 trigless lock; the playhead; locks; latched */
    int kind = 0;
    bool play = false, locks = false, held = false, dim = false;
    juce::String num;
    juce::uint32 downAt = 0;
    bool longDone = false;
    StepKey(Panel &pn, int ii, uint32_t sd) : panel(pn), i(ii), seed(sd)
    {
        const float m = shadowMargin(h) + 8.0f;
        setBounds(juce::Rectangle<float>(L::stepX(ii) - w * 0.5f - m, L::STEP_Y - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
        num = juce::String(ii + 1);
    }
    /* only the key itself: the bounds carry a shadow margin that overlaps the neighbours (a click on step 1's right
     * edge went to step 2, which lies above it) */
    bool hitTest(int x, int y) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) <= w * 0.5f + 1.0f && std::fabs((float)y - c.y) <= h * 0.5f + 1.0f;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float l = play ? 1.0f : (kind ? 0.6f : 0.15f);
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, PURPLE, l * 0.3f, true);
            cacheScale = sc;
            cacheLit = l;
        }
        const auto ctr = getLocalBounds().toFloat().getCentre();
        g.addTransform(seat(seed, ctr));
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
        const auto box = juce::Rectangle<float>(w, h).withCentre(ctr);
        /* the number with its bar under it, glowing through the rubber */
        const float on = dim ? 0.18f : (play ? 1.0f : (kind == 1 ? 0.85f : (kind == 2 ? 0.55f : 0.32f)));
        juce::GlyphArrangement ga;
        ga.addLineOfText(font(27.0f, false), num, 0.0f, 0.0f);
        juce::Path p;
        ga.createPath(p);
        const auto pb = p.getBounds();
        p.applyTransform(juce::AffineTransform::translation(ctr.x - pb.getCentreX(), ctr.y - pb.getCentreY() - 3.0f));
        p.addRoundedRectangle(ctr.x - 10.0f, ctr.y + 13.0f, 20.0f, 2.6f, 1.2f);
        const juce::Colour c = play ? PURPLE_HOT : PURPLE;
        g.setColour(c.withAlpha(0.18f * on));
        g.strokePath(p, juce::PathStrokeType(4.5f));
        g.setColour(c.interpolatedWith(juce::Colours::white, 0.3f * on).withAlpha(0.25f + 0.75f * on));
        g.fillPath(p);
        /* a trig: the frame around the key lit; a trigless lock: dashed */
        if (kind > 0 || held) {
            juce::Path fr;
            fr.addRoundedRectangle(box.reduced(5.0f), 5.0f);
            if (kind == 2 && !held) {
                juce::Path d;
                const float dl[2] = {5.0f, 4.0f};
                juce::PathStrokeType(1.6f).createDashedStroke(d, fr, dl, 2);
                g.setColour(PURPLE.withAlpha(0.8f));
                g.fillPath(d);
            } else glowPath(g, fr, held ? juce::Colours::white : PURPLE, held ? 1.0f : 0.9f, 1.8f);
        }
        /* the running light: the key the sequencer is on lights up from inside, like the hardware's step LEDs
           (a soft glow that stays inside the key's own component, a hot core, the number white) */
        if (play && !dim) {
            const auto face = box.reduced(4.0f);
            juce::ColourGradient lit(juce::Colours::white.withAlpha(0.85f), ctr.x, ctr.y - 2.0f, PURPLE.withAlpha(0.0f), face.getRight(), face.getBottom(), true);
            lit.addColour(0.35, PURPLE_HOT.withAlpha(0.75f));
            lit.addColour(0.75, PURPLE.withAlpha(0.35f));
            g.setGradientFill(lit);
            g.fillRoundedRectangle(face, 6.0f);
            juce::Path halo;
            halo.addRoundedRectangle(box.expanded(2.0f), 8.0f);
            glowPath(g, halo, PURPLE_HOT, 1.0f, 2.2f);
            g.setColour(juce::Colours::white);
            g.fillPath(p);
        }
        if (locks) {   /* the step has parameter locks: a dot in its corner */
            g.setColour(PURPLE_HOT);
            g.fillEllipse(box.getRight() - 15.0f, box.getY() + 9.0f, 5.0f, 5.0f);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        downAt = juce::Time::getMillisecondCounter();
        longDone = false;
        if (e.mods.isPopupMenu()) { panel.stepClick(i, e.mods, true); longDone = true; }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!longDone && juce::Time::getMillisecondCounter() - downAt > 350) { longDone = true; panel.stepClick(i, e.mods, true); }
        /* the held step dragged over the others: its locks painted onto each */
        if (longDone && panel.heldStep >= 0) {
            const auto pt = e.getEventRelativeTo(&panel).position.toInt();
            for (int j = 0; j < 16; ++j)
                if (panel.steps[j] != this && panel.steps[j]->getBounds().reduced(12).contains(pt)) panel.paintLocks(j);
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (longDone) return;
        if (juce::Time::getMillisecondCounter() - downAt > 350) panel.stepClick(i, e.mods, true);
        else panel.stepClick(i, e.mods, false);
    }
};

/* ======================================================================================= Display === */
/* the OLED: 128 x 64 pixels, pale blue, behind glass. Its header (the pattern, the tempo), the page's eight values
 * (a locked one inverted), its footer (the track, the machine, what was touched) */
/* the face: black plastic with a very fine matte grain (tiny bumps, each lit by the lamp at the top left), the lamp
   as a broad soft brightening; round it the case: the face's rounded edge catching the light at the top and left,
   falling off at the bottom and right, its side going down into the dark */
constexpr float CASE = 11.0f;   /* the case's edge round the face, in panel units */
juce::Image plasticFace(float sc)
{
    const int PW = juce::jmax(1, (int)std::lround(Panel::W * sc)), PH = juce::jmax(1, (int)std::lround(Panel::H * sc));
    juce::Image img(juce::Image::ARGB, PW, PH, false, juce::SoftwareImageType());   /* (its pixels are written again after drawing: on Windows a native image loses that) */
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float base = 22.0f;                 /* the plastic's black (0..255) */
    const float grain = 0.55f;                /* the bumps' size, in panel units */
    const float lx = -0.55f, ly = -0.62f;     /* the lamp's direction in the panel plane (upper left) */
    for (int y = 0; y < PH; ++y) {
        auto *row = bd.getLinePointer(y);
        const float uy = (float)y / sc;
        for (int x = 0; x < PW; ++x) {
            const float ux = (float)x / sc;
            /* the grain: the slope of a fine bump field, lit from the lamp's side */
            const float gx = ux / grain, gy = uy / grain;
            const float hC = vnoiseF(gx, gy, 7u), hX = vnoiseF(gx + 0.35f, gy, 7u), hY = vnoiseF(gx, gy + 0.35f, 7u);
            const float shade = ((hX - hC) * lx + (hY - hC) * ly) * 17.0f;
            const float speck = (hashF(x, y, 3u) - 0.5f) * 2.4f;                       /* the pigment */
            const float mottle = (vnoiseF(ux / 90.0f, uy / 90.0f, 11u) - 0.5f) * 2.0f;  /* the coat thicker, thinner */
            /* the lamp above the top left: a broad soft brightening */
            const float fx = (ux / (float)Panel::W - 0.14f) / 0.6f, fy = (uy / (float)Panel::H + 0.2f) / 0.95f;
            const float lamp = 15.0f * std::exp(-(fx * fx + fy * fy)) + 7.0f * std::exp(-(fx * fx * 4.0f + fy * fy * 2.5f));
            float v = base + shade + speck + mottle + lamp;
            /* the case: the face's rounded edge and its side going down */
            const float dl = ux, dr = (float)Panel::W - ux, dt = uy, db = (float)Panel::H - uy;
            const float de = juce::jmin(juce::jmin(dl, dr), juce::jmin(dt, db));
            if (de < CASE) {
                const float t = de / CASE;   /* 0 the outer edge .. 1 the face */
                if (t < 0.45f) v = 6.0f + 10.0f * (t / 0.45f);                        /* the side, going down */
                else {                                                                 /* the rounded edge */
                    const float k = (t - 0.45f) / 0.55f, bend = std::sin(k * 3.14159f);
                    const bool lit = (de == dl || de == dt);
                    v = v * (0.75f + 0.25f * k) + bend * (lit ? 34.0f : -10.0f) * (de == dt ? 1.0f : 0.8f);
                }
            }
            const auto c = (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v));
            const auto cb = (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v * 1.06f + 0.6f));
            reinterpret_cast<juce::PixelARGB *>(row + x * bd.pixelStride)->setARGB(255, c, c, cb);
        }
    }
    return img;
}

/* the screen's glass, one sheet over the whole window (the frame's print and the display behind it): the lamp's soft
   wide reflection from the top left, a little brighter at the top, the bezel's shadow at the bottom, a smear, dust on
   it. In panel units, so the display's part and the frame's part are one surface. */
void glassSheen(juce::Graphics &g, juce::Rectangle<float> w, juce::Rectangle<float> area)
{
    g.saveState();
    g.reduceClipRegion(area.getSmallestIntegerContainer());
    juce::Path wp;
    wp.addRoundedRectangle(w, 10.0f);
    g.reduceClipRegion(wp);
    const juce::Colour wh = juce::Colours::white;
    g.setGradientFill(juce::ColourGradient(wh.withAlpha(0.08f), 0.0f, w.getY(), wh.withAlpha(0.0f), 0.0f, w.getY() + w.getHeight() * 0.5f, false));
    g.fillRect(w);
    {   /* the lamp: a long soft oval lying across the top left */
        const juce::Point<float> c(w.getX() + w.getWidth() * 0.30f, w.getY() + w.getHeight() * 0.20f);
        g.saveState();
        g.addTransform(juce::AffineTransform::scale(1.0f, 0.42f, c.x, c.y).rotated(-0.42f, c.x, c.y));
        juce::ColourGradient lg(wh.withAlpha(0.2f), c.x, c.y, wh.withAlpha(0.0f), c.x + w.getWidth() * 0.62f, c.y, true);
        lg.addColour(0.35, wh.withAlpha(0.1f));
        g.setGradientFill(lg);
        g.fillEllipse(c.x - w.getWidth() * 0.62f, c.y - w.getWidth() * 0.62f, w.getWidth() * 1.24f, w.getWidth() * 1.24f);
        g.restoreState();
    }
    {   /* a faint second reflection (the room's window) at the right */
        const juce::Point<float> c(w.getRight() - w.getWidth() * 0.14f, w.getY() + w.getHeight() * 0.62f);
        juce::ColourGradient rg(wh.withAlpha(0.03f), c.x, c.y, wh.withAlpha(0.0f), c.x + w.getWidth() * 0.22f, c.y, true);
        g.setGradientFill(rg);
        g.fillEllipse(c.x - w.getWidth() * 0.22f, c.y - w.getWidth() * 0.22f, w.getWidth() * 0.44f, w.getWidth() * 0.44f);
    }
    /* the bezel's shadow on the glass: bottom and right a little */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), 0.0f, w.getBottom() - 16.0f, juce::Colour(0x70000000), 0.0f, w.getBottom(), false));
    g.fillRect(w.withTop(w.getBottom() - 16.0f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), w.getRight() - 10.0f, 0.0f, juce::Colour(0x48000000), w.getRight(), 0.0f, false));
    g.fillRect(w.withLeft(w.getRight() - 10.0f));
    /* a smear where a thumb wiped it */
    juce::Random sr(0x5A1E);
    for (int i = 0; i < 9; ++i) {
        const float x = w.getX() + w.getWidth() * (0.58f + 0.2f * sr.nextFloat()), y = w.getY() + w.getHeight() * (0.55f + 0.3f * sr.nextFloat());
        const float rr = 7.0f + 10.0f * sr.nextFloat();
        g.setGradientFill(juce::ColourGradient(wh.withAlpha(0.018f), x, y, wh.withAlpha(0.0f), x + rr, y, true));
        g.fillEllipse(x - rr, y - rr * 0.6f, rr * 2.0f, rr * 1.2f);
    }
    /* two hairline scratches */
    g.setColour(wh.withAlpha(0.06f));
    g.drawLine(w.getX() + 60.0f, w.getY() + 190.0f, w.getX() + 112.0f, w.getY() + 176.0f, 0.35f);
    g.drawLine(w.getX() + 236.0f, w.getY() + 58.0f, w.getX() + 262.0f, w.getY() + 71.0f, 0.3f);
    /* dust on the glass: more toward the edges and the bottom */
    juce::Random dr(0xD0D0);
    for (int i = 0; i < 140; ++i) {
        const float fx = dr.nextFloat(), fy = dr.nextFloat();
        const float edge = juce::jmin(juce::jmin(fx, 1.0f - fx), juce::jmin(fy, 1.0f - fy));
        if (dr.nextFloat() < edge * 3.0f + (1.0f - fy) * 0.4f) continue;
        const float sz = 0.35f + dr.nextFloat() * (dr.nextFloat() < 0.12f ? 1.3f : 0.55f);
        const float x = w.getX() + fx * w.getWidth(), y = w.getY() + fy * w.getHeight();
        g.setColour(juce::Colour::fromFloatRGBA(0.85f, 0.86f, 0.88f, 0.12f + 0.3f * dr.nextFloat()));
        g.fillEllipse(x, y, sz, sz * (0.7f + 0.3f * dr.nextFloat()));
    }
    g.restoreState();
}

struct Panel::Display : juce::Component
{
    Panel &panel;
    juce::Image glass, lit;
    float glassScale = 0.0f;
    uint64_t litHash = 0;
    uint8_t px[64][128] = {};
    explicit Display(Panel &pn) : panel(pn) { setBounds(L::OLED.getSmallestIntegerContainer()); }
    void clear() { std::memset(px, 0, sizeof px); }
    void dot(int x, int y, uint8_t v = 255) { if (x >= 0 && x < 128 && y >= 0 && y < 64) px[y][x] = v; }
    void fill(int x0, int y0, int w, int h, uint8_t v = 255) { for (int y = y0; y < y0 + h; ++y) for (int x = x0; x < x0 + w; ++x) dot(x, y, v); }
    int str(const juce::String &s0, int x, int y, bool inv = false, int maxChars = 21)
    {
        const juce::String s = s0.toUpperCase().substring(0, maxChars);
        for (int i = 0; i < s.length(); ++i) {
            int ch = (int)s[i];
            if (ch < 32 || ch > 95) ch = '?';
            const uint8_t *gl = trui::DOTFONT[ch - 32];
            for (int r = 0; r < 7; ++r)
                for (int c = 0; c < 5; ++c) {
                    const bool on = (gl[r] >> (4 - c)) & 1;
                    if (on != inv) dot(x + i * 6 + c, y + r);
                    else if (inv) dot(x + i * 6 + c, y + r, 0);
                }
            if (inv) for (int r = 0; r < 7; ++r) dot(x + i * 6 + 5, y + r);
        }
        return x + s.length() * 6;
    }
    void knobIcon(int cx, int cy, float v)
    {
        for (int a = 0; a < 28; ++a) {
            const float t = -2.4f + 4.8f * (float)a / 27.0f;
            dot(cx + (int)std::lround(std::sin(t) * 4.5f), cy - (int)std::lround(std::cos(t) * 4.5f));
        }
        const float t = -2.4f + 4.8f * juce::jlimit(0.0f, 1.0f, v);
        for (int r = 0; r <= 4; ++r) dot(cx + (int)std::lround(std::sin(t) * (float)r), cy - (int)std::lround(std::cos(t) * (float)r));
    }
    void compose()
    {
        clear();
        auto &p = panel.proc;
        /* the header, inverted: the pattern and the tempo */
        fill(0, 0, 128, 9);
        const int pat = p.curPat.load();
        juce::String head = juce::String::charToString((juce::juce_wchar)('A' + pat / 16)) + juce::String(pat % 16 + 1).paddedLeft('0', 2) + ":" + panel.pageName();
        if (p.songMode.load() && p.songRows.load() > 0)   /* SONG MODE: the row it is on, of how many */
            head = head.substring(0, 4) + "S" + juce::String(p.songRowNow.load() + 1).paddedLeft('0', 2) + "/" + juce::String(p.songRows.load()).paddedLeft('0', 2);
        str(head, 1, 1, true, 12);
        str("BPM " + juce::String(p.bpmNow.load(), 1), 128 - 6 * 9, 1, true, 9);
        if (juce::Time::getMillisecondCounter() < panel.msgUntil) {
            str(panel.msgA, 1, 20, false, 21);
            str(panel.msgB, 1, 32, false, 21);
        } else {
            for (int k = 0; k < 8; ++k) {
                const auto s = panel.slot(k);
                if (s.name.isEmpty()) continue;
                const int cx = 16 + (k % 4) * 32, y0 = k < 4 ? 11 : 34;
                const juce::String v = panel.slotValue(k).substring(0, 5);
                const bool lk = panel.slotLocked(k);
                float frac = 0.5f;
                if (s.param >= 0) frac = p.value(s.param);
                /* the name, the value (inverted when locked), a bar for where the knob stands */
                const juce::String nm = s.name.substring(0, 3);
                str(nm, cx - nm.length() * 3, y0, false, 3);
                const int vx = cx - v.length() * 3;
                if (lk) fill(vx - 1, y0 + 8, v.length() * 6 + 1, 9);
                str(v, vx, y0 + 9, lk, 5);
                fill(cx - 12, y0 + 19, 25, 1, 90);
                fill(cx - 12, y0 + 18, (int)std::lround(juce::jlimit(0.0f, 1.0f, frac) * 25.0f), 3);
            }
        }
        /* the footer: the track and its machine; or the compressor's gain reduction on its page */
        fill(0, 55, 128, 1);
        const int t = panel.sel();
        juce::String foot;
        if (panel.page == P_CMP) {
            const float gr = juce::jlimit(0.0f, 24.0f, p.gainReduction.load());
            str("GR", 1, 57, false, 2);
            fill(14, 58, (int)(gr / 24.0f * 110.0f), 5);
            return;
        }
        if (panel.heldStep >= 0) foot = "STEP " + juce::String(panel.heldStep + 1) + " LOCK";
        else if (panel.fxTrack) foot = "FX TRACK";
        else foot = "T" + juce::String(t + 1).paddedLeft('0', 2) + " " + MACH_NAME[p.machineOf(t)];
        if (panel.padMode == PM_SCENE) foot = p.sceneOn.load() >= 0 ? "SCENE " + juce::String(p.sceneOn.load() + 1) : juce::String("NO SCENE");
        str(foot, 1, 57, false, 21);
    }
    void paint(juce::Graphics &g) override
    {
        compose();
        auto b = getLocalBounds().toFloat();
        const float density = physScale(g);
        /* (the pixels drawn into a picture only when they change: the display costs nothing while it rests) */
        uint64_t h = 1469598103934665603ull ^ (uint64_t)(density * 100.0f);
        for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) h = (h ^ px[y][x]) * 1099511628211ull;
        if (h != litHash || lit.isNull()) {
            litHash = h;
            const int W = juce::jmax(1, (int)std::ceil(b.getWidth() * density)), Hh = juce::jmax(1, (int)std::ceil(b.getHeight() * density));
            lit = swtd::picture(juce::Image::RGB, W, Hh, true);
            juce::Graphics ig(lit);
            ig.fillAll(juce::Colour(0xff05070b));
            const float cw = (float)W / 128.0f, ch = (float)Hh / 64.0f;
            /* the glow: each lit pixel a soft halo, then the pixel itself with a hairline gap */
            ig.setColour(OLED.withAlpha(0.10f));
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 128; ++x)
                    if (px[y][x]) ig.fillRect(((float)x - 0.6f) * cw, ((float)y - 0.6f) * ch, cw * 2.2f, ch * 2.2f);
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 128; ++x)
                    if (px[y][x]) {
                        ig.setColour(OLED.withAlpha((float)px[y][x] / 255.0f));
                        ig.fillRect((float)x * cw + 0.12f * cw, (float)y * ch + 0.12f * ch, cw * 0.86f, ch * 0.86f);
                    }
        }
        g.drawImage(lit, b);
        /* the glass over it: the same sheet as over the frame (drawn once into a picture) */
        if (dfui::stale(glass, glassScale, density)) {
            const float sc = dfui::madeAt(glass, glassScale, density);
            glass = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(b.getWidth() * sc)), juce::jmax(1, (int)std::ceil(b.getHeight() * sc)), true);
            juce::Graphics gg(glass);
            gg.addTransform(juce::AffineTransform::translation(-(float)getX(), -(float)getY()).scaled(sc));
            glassSheen(gg, L::SCREEN, getBounds().toFloat());
            glassScale = sc;
        }
        g.drawImage(glass, b);
    }
};

/* ==================================================================================== the panel === */
Panel::Panel(HzProcessor &p) : proc(p)
{
    build();
    setWantsKeyboardFocus(true);
    startTimerHz(30);
}
Panel::~Panel() { stopTimer(); }

void Panel::build()
{
    uint32_t sd = 101;
    /* the knobs on top */
    knobs.push_back(add<Knob>(*this, gidx(G_VOLUME), 108.0f, 126.0f, 46.0f, sd++));
    knobs.push_back(add<Knob>(*this, -1, 490.0f, 126.0f, 40.0f, sd++));
    knobs.push_back(add<Knob>(*this, pidx(sel(), TP_A_VOL), 679.0f, 126.0f, 44.0f, sd++));
    /* the keys */
    auto key = [&](float x, float y, float w, float h, const juce::String &t, int icon = 0) {
        auto *k = add<Key>(x, y, w, h, t, sd++, icon);
        keys.push_back(k);
        return k;
    };
    auto *daw = key(227.0f, 130.0f, 48.0f, 36.0f, "DAW");
    daw->lit = [this] { return proc.dawMode.load() ? 1.0f : 0.0f; };
    daw->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) {   /* FUNC + DAW: DIRECT - patterns change at once (DIRECT JUMP) or at the end (SEQUENTIAL) */
            funcLatch = false;
            proc.changeMode.store(proc.changeMode.load() == 2 ? 0 : 2);
            message(proc.changeMode.load() == 2 ? "DIRECT JUMP" : "SEQUENTIAL", "PATTERN CHANGE");
            return;
        }
        proc.setDaw(!proc.dawMode.load());
        message(proc.dawMode.load() ? "DAW MODE" : "DAWLESS MODE", proc.dawMode.load() ? "MIDI NOTES PLAY THE PADS" : "THE SEQUENCER PLAYS");
    };
    auto *qper = key(378.0f, 130.0f, 56.0f, 36.0f, "QUICK");
    qper->colour = PLAY_GREEN;
    qper->lit = [this] { return padMode == PM_PERF ? 1.0f : 0.0f; };
    qper->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; padMode = padMode == PM_MUTE ? PM_PLAY : PM_MUTE; message(padMode == PM_MUTE ? "MUTE MODE" : "PLAY MODE"); return; }   /* FUNC: MUTE */
        padMode = padMode == PM_PERF ? PM_PLAY : PM_PERF;
    };
    auto *gear = key(108.0f, 219.0f, 44.0f, 36.0f, "", 7);
    gear->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; proc.storeKit(); message("PROJECT SAVED", "WITH YOUR DAW SESSION / PRESET"); return; }   /* FUNC: SAVE PROJECT */
        setPage(page == P_SETUP ? P_SETUP2 : page == P_SETUP2 ? P_SRC : P_SETUP); };
    const char *const MODE[5] = {"PLAY", "MUTE", "KEYS", "SCENE", "MACRO"};
    const float MODE_X[5] = {227.0f, 303.0f, 377.0f, 451.0f, 526.0f};
    for (int i = 0; i < 5; ++i) {
        auto *k = key(MODE_X[i], 219.0f, 52.0f, 36.0f, MODE[i]);
        k->lit = [this, i] { return padMode == (PadMode)i ? 1.0f : 0.0f; };
        k->onDown = [this, i](const juce::ModifierKeys &m) {
            if (func(m) && i == 0) { proc.storeKit(); message("KIT SAVED", "RELOAD: FUNC + NO"); funcLatch = false; return; }
            if (func(m)) { funcLatch = false; modeMenu(i); return; }   /* FUNC + MUTE / CHRO / SCNE / PERF: SOUND, TRACK, PATTERN, SONG */
            padMode = (PadMode)i;
            if (padMode != PM_SCENE) proc.sceneOn.store(-1);
        };
    }
    auto *fxk = key(602.0f, 219.0f, 52.0f, 36.0f, "FX");
    fxk->lit = [this] { return fxTrack ? 1.0f : 0.0f; };
    fxk->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; setPage(P_SETUP); return; }   /* FUNC + FX: SETUP */
        fxTrack = !fxTrack;
        setPage(fxTrack ? P_DLY : P_SRC);
    };
    auto *tap = key(677.0f, 219.0f, 52.0f, 36.0f, "", 6);
    tap->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) {   /* FUNC + TAP: follow the host's tempo again */
            proc.ownTempo.store(false);
            message("TEMPO", "FOLLOWS THE DAW");
            return;
        }
        proc.ownTempo.store(true);
        const auto now = juce::Time::getMillisecondCounter();
        const double dt = (double)(now - tapLast);
        tapLast = now;
        if (dt > 2000.0 || dt < 150.0) { tapCount = 0; tapAvg = 0.0; message("TEMPO", "TAP AGAIN"); return; }
        tapAvg = tapCount == 0 ? dt : tapAvg * 0.6 + dt * 0.4;
        ++tapCount;
        const double bpm = juce::jlimit(30.0, 300.0, 60000.0 / tapAvg);
        proc.setValue(gidx(G_TEMPO), (float)((bpm - 30.0) / 270.0));
        message("TEMPO", juce::String(bpm, 1) + " BPM");
    };
    /* the left column */
    auto *fn = key(108.0f, 368.0f, 70.0f, 58.0f, "FUNC");
    fn->colour = juce::Colour(0xffe8e8e8);
    fn->lit = [this] {   /* (Shift held: FUNC); held on: it blinks softly */
        if (funcHold) return 0.65f + 0.35f * (float)std::sin(juce::Time::getMillisecondCounterHiRes() * 0.006);
        return funcLatch || juce::ModifierKeys::currentModifiers.isShiftDown() ? 1.0f : 0.0f;
    };
    fn->onDown = [this](const juce::ModifierKeys &) {
        fnDownAt = juce::Time::getMillisecondCounterHiRes();
        if (funcHold) { funcHold = false; funcLatch = false; message("FUNC", "RELEASED"); fnDownAt = 0.0; return; }
        funcLatch = !funcLatch;
    };
    fnKey = fn;
    /* MUTE and SOLO right by the pads (a user wish): the pads mute or solo the tracks; again: back to play */
    auto *mk = key(108.0f, 447.0f, 56.0f, 30.0f, "MUTE");
    mk->lit = [this] { return padMode == PM_MUTE && !soloPads ? 1.0f : 0.0f; };
    mk->onDown = [this](const juce::ModifierKeys &) {
        if (padMode == PM_MUTE && !soloPads) { padMode = PM_PLAY; message("PLAY MODE"); return; }
        padMode = PM_MUTE; soloPads = false; message("MUTE", "A PAD: MUTE / UNMUTE");
    };
    auto *sk = key(108.0f, 597.0f, 56.0f, 30.0f, "SOLO");
    sk->lit = [this] { return padMode == PM_MUTE && soloPads ? 1.0f : (proc.solos.load() != 0 ? 0.35f : 0.0f); };
    sk->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; proc.solos.store(0); message("SOLO OFF", "ALL TRACKS PLAY"); return; }   /* FUNC + SOLO: all solos off */
        if (padMode == PM_MUTE && soloPads) { padMode = PM_PLAY; soloPads = false; message("PLAY MODE"); return; }
        padMode = PM_MUTE; soloPads = true; message("SOLO", "A PAD: ONLY IT PLAYS");
    };
    auto *trk = key(108.0f, 525.0f, 56.0f, 38.0f, "TRK");
    trk->lit = [this] { return trkLatch ? 1.0f : 0.0f; };
    trk->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; proc.storeKit(); message("KIT SAVED", "RELOAD: FUNC + NO"); return; }   /* FUNC + TRK: SAVE KIT */
        trkLatch = !trkLatch;
    };
    auto *rt = key(108.0f, 668.0f, 56.0f, 38.0f, "REPEAT");
    rt->lit = [this] { return (padMode == PM_MUTE ? soloPads : rtrg) ? 1.0f : 0.0f; };
    rt->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) {   /* FUNC + RTRG: the click track on/off */
            funcLatch = false;
            const bool on = proc.value(gidx(G_CLICK)) < 0.5f;
            proc.setValue(gidx(G_CLICK), on ? 1.0f : 0.0f);
            message(on ? "CLICK ON" : "CLICK OFF", "VOLUME: SETUP 2");
            return;
        }
        if (padMode == PM_MUTE) {   /* in MUTE: REPEAT switches the pads to solo (held, or pressed once with a mouse) */
            soloPads = !soloPads;
            message(soloPads ? "SOLO" : "MUTE", soloPads ? "A PAD: ONLY IT PLAYS" : "A PAD: MUTE / UNMUTE");
            return;
        }
        rtrg = !rtrg; message(rtrg ? "RETRIG PADS ON" : "RETRIG PADS OFF", "A HELD PAD REPEATS IN 1/16"); };
    rtKey = rt;
    /* YES / NO, the arrows */
    auto *yes = key(828.0f, 392.0f, 46.0f, 36.0f, "YES");
    yesK = yes;
    yes->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; proc.storeKit(); message("KIT SAVED", "RELOAD: FUNC + NO"); return; }   /* FUNC + YES: SAVE */
        if (heldStep >= 0) {
            const int s = proc.saveStepAsSound(sel(), heldStep);
            if (s >= 0) message("STEP SAVED AS SOUND", "POOL SLOT " + juce::String(s + 1));
            else message("THE POOL IS FULL");
            return;
        }
        if (page == P_SMPL || page == P_SMPL2) { loadSampleFor(sel()); return; }
        proc.storeKit();
        message("KIT SAVED");
    };
    auto *no = key(828.0f, 466.0f, 46.0f, 36.0f, "NO");
    noK = no;
    no->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { proc.reloadKit(); message("KIT RELOADED"); funcLatch = false; return; }
        if (stepRec) {   /* STEP RECORDING: a rest (the trig there goes) */
            const int t = sel(), s = recCur;
            proc.editCurrent([&](Pattern &p) { p.t[t].s[s].clear(); });
            stepRecNext();
            return;
        }
        heldStep = -1;
        patMode = false;
    };
    const char *const AR[4] = {"^", "<", "v", ">"};
    const juce::Point<float> AP[4] = {{963.0f, 392.0f}, {896.0f, 466.0f}, {963.0f, 466.0f}, {1029.0f, 466.0f}};
    const int DIR[4] = {0, 3, 1, 2};   /* up, left, down, right -> arrow(): 0 up 1 down 2 right 3 left */
    for (int i = 0; i < 4; ++i) {
        auto *k = key(AP[i].x, AP[i].y, 46.0f, 36.0f, AR[i]);
        const int d = DIR[i];
        k->onDown = [this, d](const juce::ModifierKeys &) { arrow(d); };
    }
    /* the page keys, FX */
    const char *const PG[6] = {"STEP", "SYNTH", "SAMPLE", "FILTER", "AMP", "LFO"};
    for (int i = 0; i < 6; ++i) {
        auto *k = key(L::PAGE_X[i], L::PAGE_Y, 52.0f, 36.0f, PG[i]);
        k->lit = [this, i] {
            static const Page own[6][3] = {{P_TRIG, P_TRIG2, P_EUCLID}, {P_SRC, P_DLY, P_SRC}, {P_SMPL, P_SMPL2, P_REV},
                                           {P_FLTR, P_FLTR2, P_DIS}, {P_AMP, P_CMP, P_AMP}, {P_LFO, P_LFO2, P_FXLFO}};
            for (auto pg : own[i]) if (page == pg) return 1.0f;
            return (lockPages >> i) & 1u ? 0.22f : 0.0f;   /* a dim light: the track has locks on this page */
        };
        k->onDown = [this, i](const juce::ModifierKeys &m) { pageKey(i, m); };
    }
    /* the pattern keys and their LEDs (the change mode) */
    for (int i = 0; i < 8; ++i) {
        auto *k = key(L::BANK_X[i % 4], i < 4 ? L::BANK_Y0 : L::BANK_Y1, 66.0f, 40.0f, juce::String::charToString((juce::juce_wchar)('A' + i)));
        k->colour = REC_RED;
        k->lit = [this, i] { return bank == i && (patMode || proc.curPat.load() / 16 == i) ? (patMode ? 1.0f : 0.5f) : 0.0f; };
        k->onDown = [this, i](const juce::ModifierKeys &m) {
            if (func(m) && i >= 4 && heldStep >= 0) {   /* FUNC + E..H on a held step: TRIG MUTE / ACCENT / ... */
                const int s = heldStep, t = sel();
                proc.editCurrent([&](Pattern &p) {
                    Step &st = p.t[t].s[s];
                    if (i == 4) st.mute = !st.mute;
                    if (i == 5) st.accent = !st.accent;
                    if (i == 6) st.swing = !st.swing;
                    if (i == 7) st.slide = !st.slide;
                });
                const Step &st = proc.current().t[t].s[s];
                static const char *const NM[4] = {"TRIG MUTE", "ACCENT", "SWING TRIG", "PARAMETER SLIDE"};
                const bool on = i == 4 ? st.mute : i == 5 ? st.accent : i == 6 ? st.swing : st.slide;
                message(juce::String(NM[i - 4]) + (on ? " ON" : " OFF"), "STEP " + juce::String(s + 1));
                funcLatch = false;
                return;
            }
            bank = i;
            patMode = true;
            message("PATTERN BANK " + juce::String::charToString((juce::juce_wchar)('A' + i)), "PICK A PATTERN: STEP 1-16");
        };
    }
    auto *modeLed = key(1059.0f, L::LED_Y, 56.0f, 26.0f, "MODE");
    modeLed->onDown = [this](const juce::ModifierKeys &) {
        static const char *const N[4] = {"SEQUENTIAL", "DIRECT START", "DIRECT JUMP", "TEMP JUMP"};
        proc.changeMode.store((proc.changeMode.load() + 1) % 4);
        message("PATTERN CHANGE", N[proc.changeMode.load()]);
    };
    auto *chainK = key(1232.0f, 543.0f, 50.0f, 38.0f, "", 4);
    chainK->lit = [this] { return chainMode ? 1.0f : 0.0f; };
    chainK->onDown = [this](const juce::ModifierKeys &) {
        chainMode = !chainMode;
        if (chainMode) { songRec = false; chainBuild.clear(); patMode = true; message("NEW CHAIN", "PICK PATTERNS IN TURN"); }
        else { proc.setChain(chainBuild); patMode = false; message("CHAIN SET", juce::String((int)chainBuild.size()) + " PATTERNS"); }
    };
    auto *song = key(1320.0f, 543.0f, 50.0f, 38.0f, "", 5);
    /* SONG: a click switches SONG MODE on/off; FUNC+SONG (or with no song yet) records a new one: pick patterns in
       turn, the same one again counts as one more repeat, SONG again saves it and plays it */
    song->lit = [this] { return songRec ? (std::fmod(juce::Time::getMillisecondCounter() * 0.004, 1.0) < 0.5 ? 1.0f : 0.3f) : proc.songMode.load() ? 1.0f : 0.0f; };
    song->onDown = [this](const juce::ModifierKeys &m) {
        if (songRec) {
            songRec = false; patMode = false;
            const Song sg = Song::fromPicks(songPicks);
            proc.setSong(sg);
            proc.setSongMode(!sg.empty());
            message(sg.empty() ? juce::String("SONG EMPTY") : juce::String("SONG SET"), juce::String((int)sg.rows.size()) + " ROWS");
            return;
        }
        const bool func = funcLatch || m.isShiftDown();
        if (func || proc.song.empty()) {
            chainMode = false; songRec = true; songPicks.clear(); patMode = true;
            message("NEW SONG", "PICK PATTERNS, SONG = DONE");
            return;
        }
        proc.setSongMode(!proc.songMode.load());
        message(proc.songMode.load() ? "SONG MODE ON" : "SONG MODE OFF", juce::String((int)proc.song.rows.size()) + " ROWS");
    };
    /* REC / PLAY / STOP, FILL, PAGE */
    auto *rec = key(1190.0f, 655.0f, 62.0f, 50.0f, "", 1);
    rec->lit = [this] {
        if (stepRec) return (juce::Time::getMillisecondCounter() / 160) % 3 == 0 ? 0.25f : 1.0f;   /* blinks */
        return gridRec || proc.liveRec.load() ? 1.0f : 0.0f;
    };
    rec->onDown = [this](const juce::ModifierKeys &m) { transport(0, m); };
    auto *pl = key(1275.0f, 655.0f, 62.0f, 50.0f, "", 2);
    pl->lit = [this] { return proc.playing() ? 1.0f : 0.0f; };
    pl->onDown = [this](const juce::ModifierKeys &m) { transport(1, m); };
    auto *st = key(1362.0f, 655.0f, 62.0f, 50.0f, "", 3);
    st->onDown = [this](const juce::ModifierKeys &m) { transport(2, m); };
    auto *fill = key(1491.0f, 669.0f, 54.0f, 38.0f, "FILL");
    fill->lit = [this] { return proc.fillHeld.load() ? 1.0f : 0.0f; };
    fill->onDown = [this](const juce::ModifierKeys &m) {
        fillLatched = func(m);
        if (fillLatched) { proc.fillHeld.store(!proc.fillHeld.load()); funcLatch = false; message("FILL", proc.fillHeld.load() ? "STAYS ON" : "OFF"); }
        else proc.fillHeld.store(true);
    };
    fill->onUp = [this] { if (!fillLatched) proc.fillHeld.store(false); fillLatched = false; };
    auto *fxR = key(1491.0f, 492.0f, 52.0f, 36.0f, "FX");
    fxR->lit = [this] { return fxTrack ? 1.0f : 0.0f; };
    fxR->onDown = [this](const juce::ModifierKeys &m) {
        if (func(m)) { funcLatch = false; message("MIDI: GM DRUM NOTES", "CHROMATIC FROM 60, CC 16-23 = A-H"); return; }   /* FUNC: MIDI CONFIG */
        fxTrack = !fxTrack;
        setPage(fxTrack ? P_DLY : P_SRC);
    };
    auto *pg = key(1491.0f, 803.0f, 58.0f, 40.0f, "PAGE");
    pg->onDown = [this](const juce::ModifierKeys &m) {
        const int pages = juce::jmax(1, (trackLength() + 15) / 16);
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        if (func(m) || nowMs < lengthRunUntil) {   /* FUNC + PAGE, as on the hardware: the pattern's length in whole
                            pages, each press one more - 16, 32, 48, 64, then 16 again, all tracks together. With the
                            mouse FUNC can't be held while PAGE is clicked: PAGE pressed again within 2 s goes on */
            lengthRunUntil = nowMs + 2000.0;
            funcLatch = false;
            const int t = sel();
            proc.editCurrent([&](Pattern &p) {
                const int now = p.t[t].length;
                const int next = now >= 64 ? 16 : ((now + 15) / 16 + (now % 16 == 0 ? 1 : 0)) * 16;
                for (auto &tr : p.t) tr.length = (uint8_t)juce::jlimit(16, 64, next);
            }, "LENGTH");
            stepPage = 0;
            message("LENGTH", juce::String(trackLength()) + " STEPS  (" + juce::String(trackLength() / 16) + " PAGES)");
            return;
        }
        pageDownAt = juce::Time::getMillisecondCounterHiRes();
    };
    pg->onUp = [this] {
        if (pageDownAt <= 0.0) return;   /* (held: the loop was switched already) */
        pageDownAt = 0.0;
        stepPage = (stepPage + 1) % juce::jmax(1, (trackLength() + 15) / 16);
    };
    pgKey = pg;
    /* the encoders, the pads, the steps, the display */
    for (int k = 0; k < 8; ++k) encoders.push_back(add<Encoder>(*this, k, L::ENC_X[k % 4], L::ENC_Y[k / 4], 54.0f, 900u + (uint32_t)k));
    for (int i = 0; i < 12; ++i) pads.push_back(add<Pad>(*this, i, 300u + (uint32_t)i * 17u));
    for (int i = 0; i < 16; ++i) steps.push_back(add<StepKey>(*this, i, 500u + (uint32_t)i * 13u));
    display = add<Display>(*this);
}

/* ---------------------------------------------------------------------------------------- the pages */
namespace
{
enum Special { S_NOTE, S_VEL, S_LEN, S_COND, S_ARG, S_MICRO, S_RTRG, S_SND, S_RLN, S_RVL, S_ACC, S_SYN, S_SMP, S_ENV,
               S_LFO, S_TYPE, S_LNG, S_SPD, S_MCH, S_EPLS, S_ESTP, S_EROT, S_CHG, S_DAW, S_SEP };
}

juce::String Panel::pageName() const
{
    static const char *const N[NPAGE] = {"STEP", "SYNTH", "SAMPLE", "FILTER", "AMP", "LFO", "STEP 2", "SAMPLE 2", "FILTER 2", "LFO 2",
                                         "EUCLID", "DELAY", "REVERB", "DIST", "COMP", "FX LFO", "SETUP", "SETUP 2"};
    return N[page];
}

void Panel::setPage(Page p)
{
    page = p;
    repaint();
}

void Panel::pageKey(int i, const juce::ModifierKeys &m)
{
    const bool f = func(m);
    funcLatch = false;
    if (fxTrack) {
        static const Page fx[6] = {P_SETUP, P_DLY, P_REV, P_DIS, P_CMP, P_FXLFO};
        setPage(fx[i]);
        return;
    }
    /* FUNC: what is printed under the key - EUCLID (on a held step TRIG 2), DELAY, REVERB, DIST, COMP, LFO 2;
       the same key again: its second page (TRIG 2, SMPL 2, FLTR 2, LFO 2) */
    if (f) {
        static const Page fn[6] = {P_EUCLID, P_DLY, P_REV, P_DIS, P_CMP, P_LFO2};
        setPage(i == 0 && heldStep >= 0 ? P_TRIG2 : fn[i]);
        return;
    }
    switch (i) {
    case 0: setPage(page == P_TRIG && heldStep >= 0 ? P_TRIG2 : P_TRIG); break;
    case 1: setPage(P_SRC); break;
    case 2: setPage(page == P_SMPL ? P_SMPL2 : P_SMPL); break;
    case 3: setPage(page == P_FLTR ? P_FLTR2 : P_FLTR); break;
    case 4: setPage(P_AMP); break;
    default: setPage(page == P_LFO ? P_LFO2 : P_LFO); break;
    }
}

Panel::Slot Panel::slot(int k) const
{
    const int t = sel();
    auto tpS = [&](int tp, const char *n) { return Slot{n, pidx(t, tp), -1}; };
    auto gS = [&](int g, const char *n) { return Slot{n, gidx(g), -1}; };
    auto sp = [](const char *n, int s) { return Slot{n, -1, s}; };
    switch (page) {
    case P_SRC: {
        const int m = proc.machineOf(t);
        const char *n = MACH_KNOB[m][k];
        if (n[0] == 0) return {};
        return Slot{n, pidx(t, TP_SRC0 + k), -1};
    }
    case P_SMPL: { static const char *const N[8] = {"TUN", "FIN", "BR", "SMP", "STA", "END", "LOP", "LEV"}; return tpS(TP_S_TUN + k, N[k]); }
    case P_FLTR: { static const char *const N[8] = {"ATK", "DEC", "SUS", "REL", "FRQ", "RES", "TYP", "ENV"}; return tpS(TP_F_ATK + k, N[k]); }
    case P_AMP: { static const char *const N[8] = {"ATK", "HLD", "DEC", "OVR", "DEL", "REV", "PAN", "VOL"}; return tpS(TP_A_ATK + k, N[k]); }
    case P_LFO: { static const char *const N[8] = {"SPD", "MUL", "FAD", "DST", "WAV", "SPH", "MOD", "DEP"}; return tpS(TP_L_SPD + k, N[k]); }
    case P_LFO2: { static const int T[8] = {TP_M_SPD, TP_M_MUL, TP_M_FAD, TP_M_DST, TP_M_WAV, TP_M_MOD, TP_M_DEP, TP_M_TRK};
                   static const char *const N[8] = {"SPD", "MUL", "FAD", "DST", "WAV", "MOD", "DEP", "TRK"}; return tpS(T[k], N[k]); }
    case P_SMPL2: { static const int T[8] = {TP_X_SMP, TP_X_TUN, TP_X_STA, TP_X_LEV, TP_X_SRR, TP_X_SLC, TP_X_SLI, -1};
                    static const char *const N[8] = {"SM2", "TU2", "ST2", "LV2", "SRR", "SLC", "SLI", ""};
                    return T[k] < 0 ? Slot{} : tpS(T[k], N[k]); }
    case P_FLTR2: { static const int T[8] = {TP_X_BWH, TP_X_BWL, TP_X_BWP, -1, -1, -1, -1, TP_M_SPH};
                    static const char *const N[8] = {"BWH", "BWL", "BWP", "", "", "", "", "SP2"};
                    return T[k] < 0 ? Slot{} : tpS(T[k], N[k]); }
    case P_TRIG:
        if (heldStep >= 0) { static const char *const N[8] = {"NOT", "VEL", "LEN", "CND", "ARG", "UTM", "RTR", "SND"}; return sp(N[k], S_NOTE + k); }
        switch (k) {
        case 0: return tpS(TP_T_NOTE, "NOT");
        case 1: return tpS(TP_T_VEL, "VEL");
        case 2: return tpS(TP_T_LEN, "LEN");
        case 3: return sp("LNG", S_LNG);
        case 4: return sp("SPD", S_SPD);
        case 5: return sp("MCH", S_MCH);
        default: return {};
        }
    case P_TRIG2: { static const char *const N[8] = {"RLN", "RVL", "ACC", "SYN", "SMP", "ENV", "LFO", "TYP"}; return heldStep >= 0 ? sp(N[k], S_RLN + k) : Slot{}; }
    case P_EUCLID: { static const char *const N[3] = {"PLS", "STP", "ROT"}; return k < 3 ? sp(N[k], S_EPLS + k) : Slot{}; }
    case P_DLY: { static const char *const N[8] = {"TIM", "X", "WID", "FDB", "HPF", "LPF", "REV", "VOL"}; return gS(G_DLY_TIM + k, N[k]); }
    case P_REV: { static const char *const N[7] = {"PRE", "DEC", "FRQ", "GAI", "HPF", "LPF", "VOL"}; return k < 7 ? gS(G_REV_PRE + k, N[k]) : Slot{}; }
    case P_DIS: { static const char *const N[5] = {"AMT", "SYM", "DOV", "DEL", "REV"}; return k < 5 ? gS(G_DIS_AMT + k, N[k]) : Slot{}; }
    case P_CMP: { static const char *const N[8] = {"THR", "ATK", "REL", "MUP", "RAT", "SEQ", "MIX", "VOL"}; return gS(G_CMP_THR + k, N[k]); }
    case P_FXLFO: { static const char *const N[8] = {"SPD", "MUL", "FAD", "DST", "WAV", "SPH", "MOD", "DEP"}; return gS(G_FL_SPD + k, N[k]); }
    case P_SETUP:
        switch (k) {
        case 0: return gS(G_VOICES, "VCE");
        case 1: return gS(G_SWING, "SWG");
        case 2: return gS(G_ACCENT, "ACC");
        case 3: return gS(G_TEMPO, "BPM");
        case 4: return sp("CHG", S_CHG);
        case 5: return sp("DAW", S_DAW);
        case 6: return sp("SEP", S_SEP);
        default: return gS(G_VOLUME, "VOL");
        }
    case P_SETUP2:
        switch (k) {
        case 0: return gS(G_FIX, "FIX");
        case 1: return gS(G_FIXVEL, "FVL");
        case 2: return gS(G_CLICK, "CLK");
        case 3: return gS(G_CLKVOL, "CVL");
        case 4: return gS(G_QUANT, "QNT");
        case 5: return gS(G_AGE, "AGE");
        default: return {};
        }
    default: return {};
    }
}

int Panel::trackLength() const { return cur.t[sel()].length; }

juce::String Panel::slotValue(int k) const
{
    const auto s = slot(k);
    const int t = sel();
    if (s.param >= 0) {
        float v = proc.value(s.param);
        const auto &d = params()[(size_t)s.param];
        if (heldStep >= 0 && d.track >= 0 && d.tp < NLOCKABLE) v = cur.t[t].s[heldStep].lockOr(d.tp, v);
        if (d.kind == K_SMP || (d.track >= 0 && d.tp == TP_X_SMP)) return proc.slotName(choiceIndex(v, NSLOT)).substring(0, 5);
        if (d.track >= 0 && d.tp < TP_SRC0 + 8 && (s.name == "TUN" || s.name == "T1" || s.name == "T2" || s.name == "BND" || s.name == "SYM" || s.name.startsWith("OF")))
            return juce::String((int)std::lround(v * 127.0f) - 64);
        juce::String txt = paramText(s.param, v, proc.machineOf(t));
        if (d.kind == K_MACH) txt = txt.fromFirstOccurrenceOf(" ", false, false);
        return txt.removeCharacters(" ");
    }
    const TrackSeq &ts = cur.t[t];
    const Step *st = heldStep >= 0 ? &ts.s[heldStep] : nullptr;
    switch (s.special) {
    case S_NOTE: return st && st->note != 127 ? juce::String(st->note) : "TRK";
    case S_VEL: return st && st->vel != 255 ? juce::String(st->vel) : "TRK";
    case S_LEN: return st && st->len != 255 ? juce::String(0.125 * std::pow(2.0, st->len / 127.0 * 10.0), 2) : "TRK";
    case S_COND: return st ? juce::String(COND_NAME[st->cond]) : "";
    case S_ARG: return st ? juce::String(condText(st->cond, st->condA, st->condB)) : "";
    case S_MICRO: return st ? juce::String(st->micro) : "";
    case S_RTRG: return st && st->retrig ? "1/" + juce::String(RTR_RATES[st->rtrRate]) : "OFF";
    case S_SND: return st && st->sound >= 0 ? juce::String(st->sound + 1) : "OFF";
    case S_RLN: return st ? juce::String(st->rtrLen / 4.0, 2) : "";
    case S_RVL: return st ? juce::String(st->rtrVel) : "";
    case S_ACC: return st && st->accent ? "ON" : "OFF";
    case S_SYN: return st && st->synTrig ? "ON" : "OFF";
    case S_SMP: return st && st->smpTrig ? "ON" : "OFF";
    case S_ENV: return st && st->envTrig ? "ON" : "OFF";
    case S_LFO: return st && st->lfoTrig ? "ON" : "OFF";
    case S_TYPE: return st ? (st->type == TRIG_LOCK ? "LOCK" : (st->type == TRIG_NOTE ? "TRIG" : "-")) : "";
    case S_LNG: return juce::String(ts.length);
    case S_SPD: { static const char *const N[7] = {"1/8", "1/4", "1/2", "3/4", "1X", "3/2", "2X"}; return N[ts.speed]; }
    case S_MCH: return juce::String(MACH_NAME[proc.machineOf(t)]).fromFirstOccurrenceOf(" ", false, false).substring(0, 5);
    case S_EPLS: return juce::String(euclidPls);
    case S_ESTP: return juce::String(euclidStp);
    case S_EROT: return juce::String(euclidRot);
    case S_CHG: { static const char *const N[4] = {"SEQ", "START", "JUMP", "TEMP"}; return N[proc.changeMode.load()]; }
    case S_DAW: return proc.dawMode.load() ? "DAW" : "LESS";
    case S_SEP: return proc.apvts.getParameter("sep_outs")->getValue() > 0.5f ? "ON" : "OFF";
    default: return "";
    }
}

bool Panel::slotLocked(int k) const
{
    if (heldStep < 0) return false;
    const auto s = slot(k);
    if (s.param < 0) return false;
    const auto &d = params()[(size_t)s.param];
    return d.track >= 0 && d.tp < NLOCKABLE && cur.t[sel()].s[heldStep].hasLock(d.tp);
}

void Panel::turn(int k, float dy, bool fine, bool all)
{
    const auto s = slot(k);
    const int t = sel();
    lastTouchAt = juce::Time::getMillisecondCounter();
    if (s.param >= 0) {
        if (s.param == gidx(G_TEMPO)) proc.ownTempo.store(true);   /* the tempo set by hand: it counts while the host is stopped */
        const auto &d = params()[(size_t)s.param];
        const float delta = d.steps > 1 ? dy / (12.0f * juce::jmax(1.0f, 64.0f / (float)d.steps)) / (float)(d.steps - 1) * 4.0f
                                        : dy / (fine ? 900.0f : 220.0f);
        static float acc[8] = {};
        float step = delta;
        if (d.steps > 1) {   /* choices: a step every 10 pixels or so */
            acc[k] += dy;
            const int n = (int)(acc[k] / 10.0f);
            if (n == 0) return;
            acc[k] -= (float)n * 10.0f;
            step = (float)n / (float)(d.steps - 1);
        }
        if (heldStep >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {   /* a parameter lock on the held step */
            const float base = proc.value(s.param);
            proc.editCurrent([&](Pattern &p) {
                Step &st = p.t[t].s[heldStep];
                const float v = juce::jlimit(0.0f, 1.0f, st.lockOr(d.tp, base) + step);
                if (!st.setLock(d.tp, v)) return;
                if (st.type == TRIG_NONE) st.type = TRIG_LOCK;
            });
            return;
        }
        if (all && d.track >= 0) { proc.controlAll(d.tp, step); message("CONTROL ALL", juce::String(TR_SHORT[t]) + " " + s.name); return; }
        /* in a scene or a macro being edited: its value or its depth */
        if ((padMode == PM_SCENE || padMode == PM_PERF) && padHeld >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {
            if (padMode == PM_SCENE) {
                float &v = proc.scene[padHeld][t][d.tp];
                v = juce::jlimit(0.0f, 1.0f, (std::isnan(v) ? proc.value(s.param) : v) + step);
            } else {
                float &v = proc.perf[padHeld][t][d.tp];
                v = juce::jlimit(-1.0f, 1.0f, v + step);
            }
            return;
        }
        proc.setValue(s.param, proc.value(s.param) + step);
        if (d.track >= 0 && d.tp == TP_MACH) proc.setMachine(t, proc.machineOf(t));
        return;
    }
    if (s.special < 0) return;
    static float acc2[8] = {};
    acc2[k] += dy;
    const int n = (int)(acc2[k] / 10.0f);
    if (n == 0) return;
    acc2[k] -= (float)n * 10.0f;
    const int hs = heldStep;
    switch (s.special) {
    case S_LNG: proc.editCurrent([&](Pattern &p) { p.t[t].length = (uint8_t)juce::jlimit(1, NSTEP, (int)p.t[t].length + n); }); return;
    case S_SPD: proc.editCurrent([&](Pattern &p) { p.t[t].speed = (uint8_t)juce::jlimit(0, 6, (int)p.t[t].speed + n); }); return;
    case S_MCH: {
        const auto &ml = machinesFor(t);
        int i = 0;
        for (size_t q = 0; q < ml.size(); ++q) if (ml[q] == proc.machineOf(t)) i = (int)q;
        proc.setMachine(t, ml[(size_t)juce::jlimit(0, (int)ml.size() - 1, i + n)]);
        return;
    }
    case S_EPLS: case S_ESTP: case S_EROT:
        if (s.special == S_EPLS) euclidPls = juce::jlimit(0, euclidStp, euclidPls + n);
        if (s.special == S_ESTP) { euclidStp = juce::jlimit(1, NSTEP, euclidStp + n); euclidPls = juce::jmin(euclidPls, euclidStp); }
        if (s.special == S_EROT) euclidRot = (euclidRot + n + euclidStp * 8) % juce::jmax(1, euclidStp);
        proc.editCurrent([&](Pattern &p) { euclid(p.t[t], euclidPls, euclidStp, euclidRot); });
        return;
    case S_CHG: proc.changeMode.store(juce::jlimit(0, 3, proc.changeMode.load() + n)); return;
    case S_DAW: proc.setDaw(n > 0); return;
    case S_SEP: proc.apvts.getParameter("sep_outs")->setValueNotifyingHost(n > 0 ? 1.0f : 0.0f); return;
    default: break;
    }
    if (hs < 0) return;
    proc.editCurrent([&](Pattern &p) {
        Step &st = p.t[t].s[hs];
        if (st.type == TRIG_NONE) st.type = TRIG_NOTE;
        switch (s.special) {
        case S_NOTE: st.note = (int8_t)(st.note == 127 ? juce::jlimit(-24, 24, n) : (st.note + n > 24 || st.note + n < -24 ? 127 : st.note + n)); break;
        case S_VEL: st.vel = (uint8_t)(st.vel == 255 ? juce::jlimit(1, 127, 100 + n) : juce::jlimit(1, 127, st.vel + n)); break;
        case S_LEN: st.len = (uint8_t)(st.len == 255 ? juce::jlimit(0, 127, 38 + n) : juce::jlimit(0, 127, st.len + n)); break;
        case S_COND: st.cond = (uint8_t)juce::jlimit(0, NCOND - 1, st.cond + n);
                     if (st.cond == C_AB && st.condB < 2) { st.condA = 1; st.condB = 2; }
                     if ((st.cond == C_GE || st.cond == C_LT) && st.condA < 1) st.condA = 2;
                     if ((st.cond == C_PCT || st.cond == C_FILLPCT) && st.condA == 0) st.condA = 10;
                     break;
        case S_ARG:
            if (st.cond == C_PCT || st.cond == C_FILLPCT) st.condA = (uint8_t)juce::jlimit(0, 20, st.condA + n);
            else if (st.cond == C_AB) {   /* 1:2, 2:2, 1:3 ... 8:8 in a row */
                int a = st.condA, b = st.condB;
                for (int q = 0; q < std::abs(n); ++q) {
                    if (n > 0) { if (++a > b) { a = 1; b = juce::jmin(8, b + 1); } }
                    else { if (--a < 1) { b = juce::jmax(2, b - 1); a = b; } }
                }
                st.condA = (uint8_t)a; st.condB = (uint8_t)b;
            } else if (st.cond == C_GE || st.cond == C_LT) st.condA = (uint8_t)juce::jlimit(1, 16, st.condA + n);
            break;
        case S_MICRO: st.micro = (int8_t)juce::jlimit(-23, 23, st.micro + n); break;
        case S_RTRG:
            if (!st.retrig && n > 0) { st.retrig = 1; st.rtrRate = 9; }
            else if (st.retrig) { const int r = st.rtrRate + n; if (r < 0) st.retrig = 0; else st.rtrRate = (uint8_t)juce::jmin(16, r); }
            break;
        case S_SND: st.sound = (int16_t)juce::jlimit(-1, NPOOL - 1, st.sound + n); break;
        case S_RLN: st.rtrLen = (uint8_t)juce::jlimit(1, 255, st.rtrLen + n); break;
        case S_RVL: st.rtrVel = (int8_t)juce::jlimit(-127, 127, st.rtrVel + n * 4); break;
        case S_ACC: st.accent = n > 0; break;
        case S_SYN: st.synTrig = n > 0; break;
        case S_SMP: st.smpTrig = n > 0; break;
        case S_ENV: st.envTrig = n > 0; break;
        case S_LFO: st.lfoTrig = n > 0; break;
        case S_TYPE: st.type = n > 0 ? TRIG_NOTE : TRIG_LOCK; break;
        default: break;
        }
    });
}

void Panel::resetSlot(int k)
{
    const auto s = slot(k);
    if (s.param < 0) return;
    const auto &d = params()[(size_t)s.param];
    if (heldStep >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {   /* a double click on a locked value: the lock goes */
        const int t = sel(), hs = heldStep;
        proc.editCurrent([&](Pattern &p) { p.t[t].s[hs].clearLock(d.tp); });
        return;
    }
    proc.setValue(s.param, d.def);
}

/* ---------------------------------------------------------------------------------------- pads, steps, keys */
void Panel::padDown(int i, float vel, const juce::ModifierKeys &m)
{
    padHeld = i;
    switch (padMode) {
    case PM_MUTE:
        if (soloPads || (rtKey != nullptr && rtKey->isMouseButtonDown())) {   /* REPEAT + pad: solo, as on the original */
            proc.solos.store(proc.solos.load() ^ (1u << i));
            message(proc.solos.load() ? "SOLO" : "SOLO OFF", proc.solos.load() ? juce::String(TR_SHORT[i]) : juce::String("ALL TRACKS PLAY"));
        } else proc.mutes.store(proc.mutes.load() ^ (1u << i));
        return;
    case PM_CHRO:
    {
        const int nt = padNoteFor(i, proc.padScale.load(), proc.padFold.load());
        if (nt == -999) return;   /* outside the scale: silent */
        proc.hit(sel(), vel, nt, nt);
        if (stepRec) stepRecWrite(sel(), vel, nt);
    }
        return;
    case PM_SCENE:
        if (func(m)) { proc.sceneOn.store(proc.sceneOn.load() == i ? -1 : i); funcLatch = false; }
        else { sceneBack = proc.sceneOn.load(); proc.sceneOn.store(i); }   /* held: until the pad is let go */
        message("SCENE " + juce::String(i + 1), "TURN AN ENCODER WHILE HELD: EDIT");
        return;
    case PM_PERF:
        proc.perfAmt[i].store(0.6f);
        return;
    default: break;
    }
    if (!trkLatch && (!mouseClick || padaudition::on())) proc.hit(i, vel);
    if (!trkLatch && stepRec) stepRecWrite(i, vel, 127);
    proc.selTrack.store(i);
    knobs[2]->rebind(pidx(i, TP_A_VOL));
    if (rtrg) rtrgNext = juce::Time::getMillisecondCounter() + 125;
}

void Panel::padUp(int i)
{
    if (sceneBack != -2) { if (padMode == PM_SCENE) proc.sceneOn.store(sceneBack); sceneBack = -2; }
    if (padMode == PM_PERF) proc.perfAmt[i].store(0.0f);
    if (padHeld == i) padHeld = -1;
}

void Panel::stepClick(int i, const juce::ModifierKeys &m, bool longPress)
{
    const int s = stepPage * 16 + i;
    const int t = sel();
    if (patMode) {
        const int p = bank * 16 + i;
        if (chainMode) { chainBuild.push_back(p); message("CHAIN", juce::String((int)chainBuild.size()) + " PATTERNS"); return; }
        if (songRec) {
            songPicks.push_back(p);
            const Song sg = Song::fromPicks(songPicks);
            message("SONG ROW " + juce::String((int)sg.rows.size()), "PATTERN " + juce::String::charToString((juce::juce_wchar)('A' + bank))
                    + juce::String(i + 1).paddedLeft('0', 2) + " x" + juce::String(sg.rows.back().reps));
            return;
        }
        proc.selectPattern(p);
        patMode = false;
        message("PATTERN " + juce::String::charToString((juce::juce_wchar)('A' + bank)) + juce::String(i + 1).paddedLeft('0', 2),
                proc.patternEmpty(p) ? "(EMPTY)" : "");
        return;
    }
    if (stepRec && !longPress && !func(m)) { recCur = s; return; }   /* STEP RECORDING: the active step */
    if (longPress) {   /* latch the step: the encoders lock it */
        heldStep = heldStep == s ? -1 : s;
        if (heldStep >= 0 && page != P_TRIG && page != P_TRIG2 && (page >= P_DLY)) setPage(P_SRC);
        return;
    }
    if (heldStep == s) { heldStep = -1; return; }
    if (func(m)) {   /* FUNC + step: a trigless lock */
        proc.editCurrent([&](Pattern &p) { Step &st = p.t[t].s[s]; st.type = st.type == TRIG_LOCK ? TRIG_NONE : TRIG_LOCK; });
        funcLatch = false;
        return;
    }
    proc.editCurrent([&](Pattern &p) {
        Step &st = p.t[t].s[s];
        if (st.type == TRIG_NOTE) st.type = TRIG_NONE;   /* off: its locks and condition wait for it (CLEAR wipes them) */
        else st.type = TRIG_NOTE;
    });
}

/* the mode keys' second functions: SOUND (the pool), TRACK, PATTERN, SONG */
void Panel::modeMenu(int i)
{
    const int t = sel();
    juce::PopupMenu m;
    if (i == 1) {
        m.addSectionHeader(juce::String("SOUND - ") + TR_SHORT[t]);
        m.addItem(1, "Save this track's sound to the pool");
        juce::PopupMenu ld, rn;
        for (int k = 0; k < NPOOL; ++k)
            if (proc.poolSound(k).used) {
                const juce::String nm = proc.poolName[k].isNotEmpty() ? proc.poolName[k] : juce::String(MACH_NAME[proc.poolSound(k).mach]);
                ld.addItem(100 + k, juce::String(k + 1).paddedLeft('0', 3) + "  " + nm);
                rn.addItem(700 + k, juce::String(k + 1).paddedLeft('0', 3) + "  " + nm);
            }
        m.addSubMenu("Load a sound from the pool", ld, ld.getNumItems() > 0);
        m.addSubMenu("Name a pool sound", rn, rn.getNumItems() > 0);
        m.addItem(2, "Clear the track's sound (its defaults)");
    } else if (i == 2) {
        m.addSectionHeader(juce::String("TRACK - ") + TR_SHORT[t]);
        juce::PopupMenu sp, ln;
        static const char *const SPD[7] = {"1/8x", "1/4x", "1/2x", "3/4x", "1x", "3/2x", "2x"};
        const auto &ts = proc.current().t[t];
        for (int k = 0; k < 7; ++k) sp.addItem(200 + k, SPD[k], true, ts.speed == k);
        for (int l : {8, 12, 16, 24, 32, 48, 64}) ln.addItem(300 + l, juce::String(l), true, ts.length == l);
        m.addSubMenu("Speed", sp);
        m.addSubMenu("Length", ln);
        m.addItem(3, "Clear the track's trigs");
    } else if (i == 3) {
        m.addSectionHeader("PATTERN");
        juce::PopupMenu ln, cm;
        for (int l : {16, 32, 48, 64}) ln.addItem(400 + l, juce::String(l) + " steps, every track");
        static const char *const CM[4] = {"Sequential", "Direct start", "Direct jump", "Temp jump"};
        for (int k = 0; k < 4; ++k) cm.addItem(500 + k, CM[k], true, proc.changeMode.load() == k);
        m.addSubMenu("Length", ln);
        m.addSubMenu("Pattern change", cm);
        juce::PopupMenu rc;
        for (int k = 0; k < NREC_COND; ++k) rc.addItem(600 + k, REC_CONDS[k].name, true, proc.recCond.load() == k);
        rc.addSeparator();
        rc.addItem(-1, "(with FILL on: FILL)", false);
        m.addSubMenu(juce::String("Live recording: condition ") + REC_CONDS[juce::jlimit(0, NREC_COND - 1, proc.recCond.load())].name, rc);
        m.addItem(4, "Clear the pattern");
    } else {
        songMenu();
        return;
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, t](int r) {
        if (r == 1) {
            PoolSound ps;
            ps.used = true;
            ps.mach = proc.machineOf(t);
            for (int q = 0; q < NTP; ++q) ps.v[q] = proc.value(pidx(t, q));
            for (int k = 0; k < NPOOL; ++k)
                if (!proc.poolSound(k).used) {
                    proc.setPoolSound(k, ps);
                    proc.poolName[k].clear();
                    message("SOUND SAVED", "POOL " + juce::String(k + 1));
                    askName(k);
                    return;
                }
            message("THE POOL IS FULL");
        } else if (r >= 100 && r < 100 + NPOOL) {
            const PoolSound ps = proc.poolSound(r - 100);
            proc.setMachine(t, ps.mach);
            for (int q = 0; q < NTP; ++q) if (q != TP_MACH) proc.setValue(pidx(t, q), ps.v[q]);
            message("SOUND LOADED", juce::String(TR_SHORT[t]));
        } else if (r >= 700 && r < 700 + NPOOL) {
            askName(r - 700);
        } else if (r == 2) {
            for (int q = 0; q < NTP; ++q) if (q != TP_MACH) proc.setValue(pidx(t, q), params()[(size_t)pidx(t, q)].def);
            message("SOUND CLEARED", juce::String(TR_SHORT[t]));
        } else if (r >= 200 && r < 207) { const int v = r - 200; proc.editCurrent([&](Pattern &p) { p.t[t].speed = (uint8_t)v; }, "SPEED"); }
        else if (r >= 300 && r <= 364) { const int v = r - 300; proc.editCurrent([&](Pattern &p) { p.t[t].length = (uint8_t)v; }, "LENGTH"); }
        else if (r == 3) proc.editCurrent([&](Pattern &p) { p.t[t] = TrackSeq(); }, "TRACK CLEARED");
        else if (r >= 400 && r <= 464) { const int v = r - 400; proc.editCurrent([&](Pattern &p) { for (auto &ts : p.t) ts.length = (uint8_t)v; }, "PATTERN LENGTH"); }
        else if (r >= 500 && r < 504) proc.changeMode.store(r - 500);
        else if (r >= 600 && r < 600 + NREC_COND) { proc.recCond.store(r - 600); message("REC CONDITION", REC_CONDS[r - 600].name); }
        else if (r == 4) proc.editCurrent([&](Pattern &p) { p.clear(); }, "PATTERN CLEARED");
    });
}

/* FUNC + MACRO: the song, row by row - repeats, move, delete, insert the pattern that plays; ids 1000 + row * 10 */
static juce::String patLabel(int pat) { return juce::String::charToString((juce::juce_wchar)('A' + pat / 16)) + juce::String(pat % 16 + 1).paddedLeft('0', 2); }
void Panel::songMenu()
{
    const Song sg = proc.songCopy();
    const int cur = proc.curPat.load();
    juce::PopupMenu m;
    m.addSectionHeader("SONG - " + juce::String((int)sg.rows.size()) + " ROWS");
    for (int r = 0; r < (int)sg.rows.size(); ++r) {
        const auto &row = sg.rows[(size_t)r];
        juce::PopupMenu rm;
        const int b = 1000 + r * 10;
        rm.addItem(b + 0, "One more repeat", row.reps < 64);
        rm.addItem(b + 1, "One repeat less", row.reps > 1);
        rm.addItem(b + 2, "Move up", r > 0);
        rm.addItem(b + 3, "Move down", r + 1 < (int)sg.rows.size());
        rm.addItem(b + 4, "Insert " + patLabel(cur) + " before it", sg.rows.size() < 99);
        rm.addItem(b + 5, "Play " + patLabel(cur) + " here instead");
        rm.addItem(b + 6, "Delete the row");
        juce::PopupMenu lm;
        lm.addItem(30000 + r * 300, "The whole pattern", true, row.len == 0);
        for (int l : {4, 8, 12, 16, 20, 24, 28, 32, 48, 64}) lm.addItem(30000 + r * 300 + l, juce::String(l) + " steps", true, row.len == l);
        rm.addSubMenu(row.len > 0 ? "Plays " + juce::String(row.len) + " steps" : juce::String("Plays the whole pattern"), lm);
        m.addSubMenu(juce::String(r + 1).paddedLeft('0', 2) + "  " + patLabel(row.pat) + "  x" + juce::String(row.reps) + (row.len > 0 ? "  " + juce::String(row.len) + " st" : juce::String()), rm);
    }
    m.addSeparator();
    m.addItem(1, "Add " + patLabel(cur) + " at the end", sg.rows.size() < 99);
    m.addItem(2, proc.songMode.load() ? "Song mode off" : "Song mode on", !sg.empty());
    m.addItem(3, "Clear the song", !sg.empty());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, cur](int res) {
        if (res <= 0) return;
        Song s = proc.songCopy();
        auto &rows = s.rows;
        if (res == 1) rows.push_back({ cur, 1 });
        else if (res == 2) { proc.setSongMode(!proc.songMode.load()); return; }
        else if (res == 3) rows.clear();
        else if (res >= 30000) {
            const int r = (res - 30000) / 300, l = (res - 30000) % 300;
            if (r < 0 || r >= (int)rows.size()) return;
            rows[(size_t)r].len = l;
        }
        else if (res >= 1000) {
            if (!s.edit((res - 1000) / 10, (res - 1000) % 10, cur)) return;
        }
        proc.setSong(s, true);
        if (s.empty()) proc.songMode.store(false);
        message("SONG EDITED", juce::String((int)s.rows.size()) + " ROWS");
    });
}

/* the page keys a track's locks sit on: bit 1 SYNTH, 2 SAMPLE, 3 FILTER, 4 AMP, 5 LFO */
uint8_t Panel::lockPagesOf(const hz::TrackSeq &ts)
{
    uint8_t m = 0;
    for (const auto &st : ts.s)
        for (const auto &l : st.lock) {
            if (l.p == 255) continue;
            const int p = l.p;
            if (p < TP_S_TUN) m |= 1u << 1;
            else if (p < TP_F_ATK || (p >= TP_X_SMP && p <= TP_X_SRR) || p == TP_X_SLC || p == TP_X_SLI) m |= 1u << 2;
            else if (p < TP_A_ATK || (p >= TP_X_BWH && p <= TP_X_BWP)) m |= 1u << 3;
            else if (p < TP_X_SMP) m |= 1u << 4;
            else if (p >= TP_L_SPD && p < TP_MACH) m |= 1u << 5;
        }
    return m;
}

/* SCENE: right click a scene pad - the tracks it mutes while it is on */
void Panel::sceneMuteMenu(int sc)
{
    const uint32_t cur = proc.sceneMute[sc].load() & 0xfffu;
    juce::PopupMenu m;
    m.addSectionHeader("SCENE " + juce::String(sc + 1) + " - MUTES");
    m.addItem(1, "Take the mutes as they are now", proc.mutes.load() != 0);
    for (int t = 0; t < NTR; ++t) m.addItem(100 + t, juce::String(TR_SHORT[t]), true, (cur >> t) & 1u);
    m.addItem(2, "No mutes in this scene", cur != 0);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, sc, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
        uint32_t v = proc.sceneMute[sc].load() & 0xfffu;
        if (r == 1) v = proc.mutes.load() & 0xfffu;
        else if (r == 2) v = 0;
        else if (r >= 100 && r < 100 + NTR) v ^= 1u << (r - 100);
        else return;
        proc.sceneMute[sc].store(v);
        message("SCENE " + juce::String(sc + 1) + " MUTES", v == 0 ? juce::String("NONE") : juce::String(juce::countNumberOfBits(v)) + " TRACKS");
    });
}

/* KEYS: right click a pad - the scale on the pads, FOLD */
void Panel::scaleMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader("KEYS - SCALE");
    for (int k = 0; k < NPADSCALE; ++k) m.addItem(1 + k, PAD_SCALES[k].name, true, proc.padScale.load() == k);
    m.addSeparator();
    m.addItem(100, "Fold: only the scale's notes, one per pad", proc.padScale.load() != 0, proc.padFold.load());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
        if (r >= 1 && r <= NPADSCALE) proc.padScale.store(r - 1);
        else if (r == 100) proc.padFold.store(!proc.padFold.load());
        else return;
        message("SCALE " + juce::String(PAD_SCALES[proc.padScale.load()].name).toUpperCase(), proc.padFold.load() ? "FOLD ON" : "FOLD OFF");
    });
}

/* a pool sound's name: a small window with the name (a random one suggested), RANDOM for another, OK, Cancel.
   The window deletes itself when it closes (the SAVE PRESET window once stayed open: never keep it). */
void Panel::askName(int k, juce::String suggest)
{
    auto *w = new juce::AlertWindow("NAME THE SOUND", "Pool sound " + juce::String(k + 1) + ", up to 12 letters:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", suggest.isNotEmpty() ? suggest : proc.poolName[k].isNotEmpty() ? proc.poolName[k] : HzProcessor::randomName(), "Name");
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("RANDOM", 2);
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Panel> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, k](int r) {
        if (self == nullptr) return;
        if (r == 2) { self->askName(k, HzProcessor::randomName()); return; }
        if (r != 1) return;
        self->proc.poolName[k] = w->getTextEditorContents("name").trim().toUpperCase().substring(0, 12);
        self->message("SOUND NAMED", self->proc.poolName[k]);
    }), true);
}

void Panel::paintLocks(int j)
{
    const int t = sel(), from = heldStep, to = stepPage * 16 + j;
    if (from < 0 || to == from) return;
    proc.editCurrent([&](Pattern &p) {
        const Step &a = p.t[t].s[from];
        Step &b = p.t[t].s[to];
        if (b.type == TRIG_NONE) b.type = TRIG_LOCK;
        for (const auto &l : a.lock) if (l.p != 255) b.setLock(l.p, l.v);
    });
}

bool Panel::isInterestedInFileDrag(const juce::StringArray &files)
{
    for (const auto &f : files) if (juce::File(f).hasFileExtension("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

juce::Rectangle<int> Panel::padBounds(int i) const { return pads[juce::jlimit(0, NTR - 1, i)]->getBounds(); }

void Panel::filesDropped(const juce::StringArray &files, int x, int y)
{
    int t = sel();
    for (int i = 0; i < NTR; ++i)
        if (pads[i]->getBounds().contains(x, y)) t = i;
    if (files.size() > 1) {     /* SAMPLE CHAINS: several files, one sample, one slice each */
        const int n = proc.makeChain(files, t);
        if (n < 0) { message("NOT A SOUND FILE"); return; }
        proc.selTrack.store(t);
        message("CHAIN ON " + juce::String(TR_SHORT[t]), juce::String(n) + " SOUNDS, SLI PICKS");
        return;
    }
    const int slotI = proc.loadSampleToTrack(juce::File(files[0]), t);
    if (slotI < 0) { message("NOT A SOUND FILE"); return; }
    message("SAMPLE ON " + juce::String(TR_SHORT[t]), proc.slotName(slotI));
}

/* the keyboard: Z X C V / A S D F / Q W E R the pads as they lie, SPACE play / stop, 1-6 the pages, arrows, ENTER
   YES, BACKSPACE NO, Ctrl/Cmd+Z undo, +Shift (or +Y) redo; Shift stays FUNC */
bool Panel::keyPressed(const juce::KeyPress &k)
{
    const auto m = k.getModifiers();
    const int c = k.getKeyCode();
    if (m.isCommandDown() && (c == 'Z' || c == 'z' || c == 'Y' || c == 'y')) {
        const bool r = c == 'Y' || c == 'y' || m.isShiftDown();
        message((r ? proc.redo() : proc.undo()) ? (r ? "REDO" : "UNDO") : "NOTHING TO " + juce::String(r ? "REDO" : "UNDO"));
        return true;
    }
    if (m.isCommandDown() && (c == 'C' || c == 'c')) {   /* the whole pattern, on every view */
        proc.copyPatternToClip(proc.curPat.load());
        message("PATTERN " + HzProcessor::patName(proc.curPat.load()) + " COPIED", "PICK A PATTERN, THEN CTRL+V");
        return true;
    }
    if (m.isCommandDown() && (c == 'V' || c == 'v')) {
        const int to = proc.curPat.load();
        if (proc.pastePatternFromClip(to)) message("PATTERN " + HzProcessor::patName(proc.patClipFrom) + " > " + HzProcessor::patName(to), "CTRL+Z: UNDO");
        else message("NOTHING COPIED", "CTRL+C FIRST");
        return true;
    }
    if (m.isCommandDown() || m.isAltDown()) return false;
    if (k == juce::KeyPress::spaceKey) { transport(proc.playing() ? 2 : 1, {}); return true; }
    if (k == juce::KeyPress::returnKey) { yesK->onDown(m); return true; }
    if (k == juce::KeyPress::backspaceKey) { noK->onDown(m); return true; }
    if (k == juce::KeyPress::leftKey) { arrow(3); return true; }
    if (k == juce::KeyPress::rightKey) { arrow(2); return true; }
    if (k == juce::KeyPress::upKey) { arrow(0); return true; }
    if (k == juce::KeyPress::downKey) { arrow(1); return true; }
    const juce::juce_wchar ch = juce::CharacterFunctions::toUpperCase(k.getTextCharacter());
    static const char *const PADKEYS = "ZXCVASDFQWER";   /* bottom row 1-4, middle 5-8, top 9-12 */
    for (int i = 0; i < 12; ++i)
        if (ch == (juce::juce_wchar)PADKEYS[i]) {
            if (padMode == PM_SCENE) {   /* (a key tells no release: on, or off again) */
                proc.sceneOn.store(proc.sceneOn.load() == i ? -1 : i);
                message("SCENE " + juce::String(i + 1), proc.sceneOn.load() == i ? "ON" : "OFF");
                return true;
            }
            padDown(i, 0.85f, m); padUp(i); return true;
        }
    if (ch >= '1' && ch <= '6') { pageKey((int)(ch - '1'), m); return true; }
    return false;
}

void Panel::stepRecWrite(int track, float vel, int note)
{
    if (proc.value(gidx(G_FIX)) > 0.5f) vel = proc.value(gidx(G_FIXVEL));
    const int s = recCur;
    proc.editCurrent([&](Pattern &p) {
        Step &st = p.t[track].s[s];
        st.type = TRIG_NOTE;
        st.mute = 0;
        st.vel = (uint8_t)juce::jlimit(1, 127, (int)std::lround(vel * 127.0f));
        st.note = (int8_t)note;
    });
    stepRecNext();
}

void Panel::stepRecNext()
{
    const int len = juce::jmax(1, (int)proc.current().t[sel()].length);
    recCur = (recCur + 1) % len;
    stepPage = recCur / 16;
}

void Panel::arrow(int dir)
{
    const int t = sel();
    if (heldStep >= 0) {
        const int s = heldStep;
        proc.editCurrent([&](Pattern &p) {
            Step &st = p.t[t].s[s];
            if (dir == 2) st.micro = (int8_t)juce::jmin(23, st.micro + 1);
            if (dir == 3) st.micro = (int8_t)juce::jmax(-23, st.micro - 1);
            if (dir == 0) { if (!st.retrig) { st.retrig = 1; st.rtrRate = 9; } else st.rtrRate = (uint8_t)juce::jmin(16, st.rtrRate + 1); }
            if (dir == 1) { if (st.retrig && st.rtrRate > 0) --st.rtrRate; else st.retrig = 0; }
        });
        const Step st = proc.current().t[t].s[s];
        message("STEP " + juce::String(s + 1), "UTIME " + juce::String(st.micro) + "  REPEAT " + (st.retrig ? "1/" + juce::String(RTR_RATES[st.rtrRate]) : juce::String("OFF")));
        return;
    }
    if (stepRec && (dir == 2 || dir == 3)) {   /* STEP RECORDING: move the active step */
        const int len = juce::jmax(1, (int)proc.current().t[t].length);
        recCur = (recCur + (dir == 2 ? 1 : len - 1)) % len;
        stepPage = recCur / 16;
        return;
    }
    if (dir == 2 || dir == 3) {
        const int nt = (t + (dir == 2 ? 1 : NTR - 1)) % NTR;
        proc.selTrack.store(nt);
        knobs[2]->rebind(pidx(nt, TP_A_VOL));
    } else proc.selectPattern(juce::jlimit(0, HzProcessor::NPAT - 1, proc.curPat.load() + (dir == 0 ? 1 : -1)));
}

void Panel::transport(int k, const juce::ModifierKeys &m)
{
    const int t = sel();
    if (func(m)) {   /* FUNC + REC / PLAY / STOP: COPY / CLEAR / PASTE (the step held, the track, or in PATTERN the pattern) */
        funcLatch = false;
        if (k == 0) {
            if (heldStep >= 0) { clipStep = proc.current().t[t].s[heldStep]; clipS = true; lastCopyPattern = false; message("STEP COPIED"); }
            else if (patMode) { proc.copyPatternToClip(proc.curPat.load()); lastCopyPattern = true; message("PATTERN COPIED", "PICK A PATTERN, THEN FUNC + STOP"); }
            else { clipTrack = proc.current().t[t]; clipT = true; lastCopyPattern = false; message("TRACK COPIED"); }
        } else if (k == 1) {
            if (heldStep >= 0) { const int s = heldStep; proc.editCurrent([&](Pattern &p) { p.t[t].s[s].clear(); }); message("STEP CLEARED"); }
            else if (patMode) { proc.editCurrent([&](Pattern &p) { p.clear(); }); message("PATTERN CLEARED"); }
            else { proc.editCurrent([&](Pattern &p) { p.t[t] = TrackSeq(); }); message("TRACK CLEARED"); }
        } else {
            if (heldStep >= 0 && clipS) { const int s = heldStep; proc.editCurrent([&](Pattern &p) { p.t[t].s[s] = clipStep; }); message("STEP PASTED"); }
            else if ((patMode || lastCopyPattern) && proc.pastePatternFromClip(proc.curPat.load())) message("PATTERN PASTED", "CTRL+Z: UNDO");
            else if (clipT) { proc.editCurrent([&](Pattern &p) { p.t[t] = clipTrack; }); message("TRACK PASTED"); }
        }
        return;
    }
    if (k == 0 && stepRec) { stepRec = false; message("STEP RECORDING OFF"); return; }
    if (k == 2 && gridRec && !proc.playing()) {   /* REC, then STOP: STEP RECORDING */
        gridRec = false;
        stepRec = true;
        recCur = stepPage * 16;
        message("STEP RECORDING", "PADS: A TRIG, NO: A REST");
        return;
    }
    if (k == 0) {
        if (proc.playing()) proc.liveRec.store(!proc.liveRec.load());
        else gridRec = !gridRec;
    } else if (k == 1) {
        if (gridRec) { proc.liveRec.store(true); gridRec = false; }
        proc.setInternalPlay(!proc.internalPlay.load());
    } else {
        /* STOP twice (or STOP while it stands): everything silent at once - hanging sounds, delay and reverb tails */
        const auto now = juce::Time::getMillisecondCounter();
        if (!proc.playing() || now - lastStop < 700) { proc.panic(); message("ALL SOUND OFF"); }
        lastStop = now;
        proc.setInternalPlay(false);
        proc.liveRec.store(false);
    }
}

void Panel::message(const juce::String &a, const juce::String &b)
{
    msgA = a;
    msgB = b;
    msgUntil = juce::Time::getMillisecondCounter() + 1500;
}

void Panel::loadSampleFor(int t)
{
    chooser = std::make_unique<juce::FileChooser>("Load a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, t](const juce::FileChooser &fc) {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        const int slotI = proc.loadSample(f);
        if (slotI < 0) { message("NOT A SOUND FILE"); return; }
        proc.setValue(pidx(t, page == P_SMPL2 ? TP_X_SMP : TP_S_SMP), choiceValue(slotI, NSLOT));
        message("SAMPLE LOADED", "SLOT " + juce::String(slotI) + " " + proc.slotName(slotI));
    });
}

/* ---------------------------------------------------------------------------------------- the clock */
void Panel::poll()
{
    /* PAGE held: PAGE LOOP on the page shown, or off */
    if (pgKey != nullptr && pageDownAt > 0.0 && pgKey->isMouseButtonDown() && juce::Time::getMillisecondCounterHiRes() - pageDownAt > 600.0) {
        pageDownAt = 0.0;
        const bool off = proc.loopPage.load() == stepPage;
        proc.loopPage.store(off ? -1 : stepPage);
        message(off ? juce::String("PAGE LOOP OFF") : "PAGE LOOP " + juce::String(stepPage + 1), off ? juce::String() : juce::String("HOLD PAGE: OFF"));
    }
    /* which page keys have locks on the track (a dim light), at most five times a second */
    if (juce::Time::getMillisecondCounterHiRes() - lockPagesAt > 200.0) {
        lockPagesAt = juce::Time::getMillisecondCounterHiRes();
        lockPages = lockPagesOf(proc.current().t[sel()]);
    }
    /* FUNC held for half a second: it stays on (a mouse can't hold it and click elsewhere) */
    if (fnKey != nullptr && fnDownAt > 0.0 && !funcHold && fnKey->isMouseButtonDown()
        && juce::Time::getMillisecondCounterHiRes() - fnDownAt > 500.0) {
        funcHold = true;
        funcLatch = false;
        fnDownAt = 0.0;
        message("FUNC HOLD", "PRESS FUNC AGAIN: OFF");
    }
    for (int k = 0; k < 8; ++k) proc.encParam[(size_t)k].store(slot(k).param);
    for (auto *k : keys) k->update();
    const auto now = juce::Time::getMillisecondCounter();
    cur = proc.current();
    const int t = sel();
    const auto &ts = cur.t[t];
    /* the pads: lit (cyan), flashing on a hit; muted ones dark; in SCENE/PERF the active ones */
    for (int i = 0; i < 12; ++i) {
        int st = 1;
        if (padMode == PM_MUTE) {   /* soloed: the selected-track look; silenced by a solo or a mute: dark */
            const uint32_t so = proc.solos.load();
            st = (so >> i) & 1 ? 3 : (((proc.mutes.load() >> i) & 1) || so != 0 ? 0 : 1);
        }
        else if (padMode == PM_SCENE) st = proc.sceneOn.load() == i ? 2 : 1;
        else if (padMode == PM_PERF) st = proc.perfAmt[i].load() > 0.0f ? 2 : 1;
        else if (padMode == PM_CHRO) {   /* the root's pads lit, notes outside the scale dark */
            const int nt = padNoteFor(i, proc.padScale.load(), proc.padFold.load());
            st = nt == -999 ? 0 : (((nt % 12) + 12) % 12 == 0 ? 3 : 1);
        }
        else if ((proc.mutes.load() >> i) & 1) st = 0;
        if (padMode != PM_SCENE && padMode != PM_PERF && proc.flashUntil[i].load() > now) st = 2;
        if (padMode == PM_PLAY && i == t && st == 1) st = 3;
        pads[(size_t)i]->setState(st);
    }
    /* RTRG: a held pad repeats in 1/16 */
    if (rtrg && padHeld >= 0 && padMode == PM_PLAY && now >= rtrgNext) {
        proc.hit(padHeld, 0.8f);
        rtrgNext = now + (juce::uint32)(15000.0 / juce::jmax(30.0f, proc.bpmNow.load()));
    }
    /* the step keys */
    const int pageNow = stepPage;
    for (int i = 0; i < 16; ++i) {
        auto *k = steps[(size_t)i];
        const int s = pageNow * 16 + i;
        int kind = 0;
        bool play = false, locks = false, held = false, dim = false;
        if (patMode) {
            const int pi = bank * 16 + i;
            kind = proc.patternEmpty(pi) ? 0 : 1;
            play = proc.curPat.load() == pi;
            held = proc.nextPat.load() == pi;
        } else {
            dim = s >= ts.length;
            kind = s < NSTEP ? ts.s[s].type : 0;
            play = proc.showsPlay() && proc.stepNow[t].load() == s;
            for (const auto &l : ts.s[s].lock) locks = locks || l.p != 255;
            held = heldStep == s || (stepRec && recCur == s);
            dim = dim || (kind != 0 && ts.s[s].mute);   /* a muted trig: dark */
        }
        if (k->kind != kind || k->play != play || k->locks != locks || k->held != held || k->dim != dim) {
            k->kind = kind; k->play = play; k->locks = locks; k->held = held; k->dim = dim;
            k->repaint();
        }
    }
    if (knobs[2]->pidx != pidx(t, TP_A_VOL)) knobs[2]->rebind(pidx(t, TP_A_VOL));
    display->repaint();
    repaint(juce::Rectangle<int>(1440, 745, 100, 25));   /* the page LEDs */
    repaint(juce::Rectangle<int>(760, 530, 340, 30));    /* the change-mode LEDs */
}

/* ---------------------------------------------------------------------------------------- the picture */
juce::Image Panel::makeBackground(float sc)
{
    /* the face: a black powder coat (BA-55's and F1VE's finish), the desk lamp above the top left as a broad soft
       brightening in the matte coat */
    juce::Image img = plasticFace(sc);
    {   /* every part sits in the plastic: a soft shadow round its foot, thrown toward the bottom right */
        juce::Graphics sg(img);
        sg.addTransform(juce::AffineTransform::scale(sc));
        auto foot = [&](juce::Rectangle<float> r, float rad) {
            for (int k = 0; k < 6; ++k) {
                sg.setColour(juce::Colour(0x0e000000));
                sg.fillRoundedRectangle(r.translated(2.5f + 0.5f * (float)k, 3.5f + 0.6f * (float)k).expanded(1.0f + 1.4f * (float)k), rad + (float)k);
            }
        };
        for (auto *c : getChildren()) {
            const auto ctr = c->getBounds().toFloat().getCentre();
            if (auto *k = dynamic_cast<Key *>(c)) foot(juce::Rectangle<float>(k->w, k->h).withCentre(ctr), 5.0f);
            else if (auto *sk = dynamic_cast<StepKey *>(c)) foot(juce::Rectangle<float>(sk->w, sk->h).withCentre(ctr), 6.0f);
            else if (dynamic_cast<Pad *>(c)) foot(juce::Rectangle<float>(L::PAD - 12.0f, L::PAD - 12.0f).withCentre(ctr), 6.0f);
            else if (auto *e = dynamic_cast<Encoder *>(c)) foot(juce::Rectangle<float>(e->d, e->d).withCentre(ctr), e->d * 0.5f);
            else if (auto *kn = dynamic_cast<Knob *>(c)) foot(juce::Rectangle<float>(kn->d, kn->d).withCentre(ctr), kn->d * 0.5f);
        }
    }
    dfui::addFingerprints(img, sc, {{1250, 560}, {300, 720}, {980, 700}, {1440, 300}, {600, 420}, {160, 820}}, 2021u);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(sc));
    /* the screen's frame: a black glass bezel set into the panel */
    {
        auto f = L::SCREEN;
        const auto outer = f.expanded(4.0f);
        /* the cut in the panel: its chamfer catches the lamp at the top left, falls dark at the bottom right */
        juce::Path ring;
        ring.addRoundedRectangle(outer, 13.0f);
        ring.addRoundedRectangle(f, 10.0f);
        ring.setUsingNonZeroWinding(false);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4c4f54), outer.getX(), outer.getY(), juce::Colour(0xff08090a), outer.getRight(), outer.getBottom(), false));
        g.fillPath(ring);
        /* the chamfer's highlight: only here and there along the top and left, as a real edge does it */
        {
            juce::Random hr(0xC4A7);
            for (float x = outer.getX() + 12.0f; x < outer.getRight() - 12.0f; x += 3.0f) {
                const float k = 1.0f - (x - outer.getX()) / outer.getWidth();
                const float a = juce::jmax(0.0f, 0.10f + 0.34f * k * k + 0.10f * (hr.nextFloat() - 0.5f));
                g.setColour(juce::Colours::white.withAlpha(a));
                g.fillRect(x, outer.getY() + 0.8f, 3.2f, 0.9f);
            }
            for (float y = outer.getY() + 12.0f; y < outer.getBottom() - 12.0f; y += 3.0f) {
                const float k = 1.0f - (y - outer.getY()) / outer.getHeight();
                g.setColour(juce::Colours::white.withAlpha(juce::jmax(0.0f, 0.05f + 0.22f * k * k + 0.08f * (hr.nextFloat() - 0.5f))));
                g.fillRect(outer.getX() + 0.8f, y, 0.9f, 3.2f);
            }
        }
        /* the glass sheet in it: black, its polished edge a fine line, the bezel's shadow inside the top edge */
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0e0f12), f.getX(), f.getY(), juce::Colour(0xff060607), f.getX(), f.getBottom(), false));
        g.fillRoundedRectangle(f, 10.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x80000000), 0.0f, f.getY(), juce::Colour(0x00000000), 0.0f, f.getY() + 7.0f, false));
        g.fillRoundedRectangle(f.withHeight(9.0f), 10.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.16f), f.getX(), f.getY(), juce::Colours::white.withAlpha(0.03f), f.getRight(), f.getBottom(), false));
        g.drawRoundedRectangle(f.reduced(1.2f), 9.0f, 0.7f);
        /* the light sensor's little slots under the glass, top middle */
        for (int i = 0; i < 2; ++i) {
            const float x = f.getCentreX() - 15.0f + (float)i * 18.0f;
            g.setColour(juce::Colour(0xff1d1f23));
            g.fillRoundedRectangle(x, f.getY() + 9.0f, 12.0f, 2.2f, 1.0f);
        }
        /* the display's own black frame under the glass */
        g.setColour(juce::Colour(0xff030304));
        g.fillRoundedRectangle(L::OLED.expanded(5.0f, 4.0f), 2.5f);
        text(g, "12 Track Drum Computer & Sampler", f.getCentreX(), f.getY() + 24.0f, 9.5f, PRINT_W, false, 300.0f);
        drawName(g, f.getX() + 34.0f, f.getBottom() - 32.0f);
        glassSheen(g, f, f);
    }
    /* the back panel's sockets, printed along the top edge */
    const char *const JACK[13] = {"Headphones", "Main Out", "Ext In", "BD SD", "RS/CP BT", "LT MT/HT", "CH/OH CY/CB", "Audio In",
                                  "MIDI In", "MIDI Out", "MIDI Thru", "USB", "Power"};
    const float JX[13] = {170.0f, 240.0f, 310.0f, 380.0f, 450.0f, 520.0f, 600.0f, 680.0f, 860.0f, 940.0f, 1020.0f, 1210.0f, 1390.0f};
    for (int i = 0; i < 13; ++i) text(g, JACK[i], JX[i], 20.0f, 8.0f, MINT, true, 76.0f);
    /* the knobs' and keys' print */
    text(g, "Main Volume", 108.0f, 168.0f, 9.5f, PRINT_W);
    text(g, "Macro Amount", 490.0f, 168.0f, 9.5f, PRINT_W);
    text(g, "Track Level", 679.0f, 168.0f, 9.5f, PRINT_W);
    sub(g, "Direct", 227.0f, 168.0f);
    sub(g, "Mute", 378.0f, 168.0f);
    sub(g, "Save Project", 108.0f, 257.0f);
    sub(g, "Solo Off", 108.0f, 628.0f);
    const char *const MS[5] = {"Kit", "Sound", "Track", "Pattern", "Song"};
    const float MODE_X[5] = {227.0f, 303.0f, 377.0f, 451.0f, 526.0f};
    for (int i = 0; i < 5; ++i) sub(g, MS[i], MODE_X[i], 257.0f, 70.0f);
    g.setColour(PRINT_W.withAlpha(0.6f));
    for (int i = 0; i < 4; ++i) g.fillRect(MODE_X[i] + 28.0f, 219.0f, MODE_X[i + 1] - MODE_X[i] - 56.0f, 1.2f);
    sub(g, "Setup", 602.0f, 257.0f);
    sub(g, "Tap Tempo", 677.0f, 257.0f);
    sub(g, "Save Kit", 108.0f, 563.0f);
    sub(g, "Metronome", 108.0f, 706.0f);
    sub(g, "Save", 828.0f, 428.0f);
    sub(g, "Reload", 828.0f, 502.0f);
    sub(g, "Retrig +", 963.0f, 428.0f);
    sub(g, "uTime -", 896.0f, 502.0f);
    sub(g, "Retrig -", 963.0f, 502.0f);
    sub(g, "uTime +", 1029.0f, 502.0f);
    const char *const PS[6] = {"Euclid", "Delay", "Reverb", "Dist", "Comp", "LFO 2"};
    for (int i = 0; i < 6; ++i) sub(g, PS[i], L::PAGE_X[i], L::PAGE_Y + 36.0f, 66.0f);
    sub(g, "MIDI Config", 1491.0f, 530.0f);
    const char *const LEDN[4] = {"Sequential", "Direct Start", "Direct Jump", "Temp Jump"};
    for (int i = 0; i < 3; ++i) sub(g, LEDN[i], L::BANK_X[i], L::LED_Y + 12.0f, 86.0f);
    sub(g, LEDN[3], 1059.0f, L::LED_Y + 21.0f, 86.0f);
    const char *const BS[4] = {"Trig Mute", "Accent", "Swing", "Slide"};
    for (int i = 0; i < 4; ++i) sub(g, BS[i], L::BANK_X[i], L::BANK_Y1 + 35.0f, 86.0f);
    sub(g, "New Chain", 1232.0f, 580.0f);
    sub(g, "Song", 1320.0f, 580.0f);
    sub(g, "Copy", 1190.0f, 697.0f);
    sub(g, "Clear", 1275.0f, 697.0f);
    sub(g, "Paste", 1362.0f, 697.0f);
    sub(g, "Cue Fill", 1491.0f, 705.0f);
    sub(g, "Length", 1491.0f, 841.0f);
    /* the encoders' letters, the pads' numbers and tracks */
    for (int k = 0; k < 8; ++k) text(g, juce::String::charToString((juce::juce_wchar)('A' + k)), L::ENC_X[k % 4], L::ENC_Y[k / 4] + 44.0f, 9.5f, PRINT_W);
    for (int t = 0; t < NTR; ++t) {
        const auto c = padCentre(t);
        text(g, juce::String(t + 1) + "   " + TR_SHORT[t], c.x, c.y + L::PAD * 0.5f + 12.0f, 9.5f, PRINT_W, true, 90.0f);
    }
    /* the pairs that share a voice (RS/CP, MT/HT, CH/OH, CY/CB): a mark between their pads */
    const int PAIR[4][2] = {{2, 0}, {2, 1}, {0, 2}, {2, 2}};   /* {left pad's column, row} */
    g.setColour(PRINT_W.withAlpha(0.55f));
    for (const auto &pr : PAIR)
        for (float dx : {-2.0f, 2.0f})
            g.fillRect((L::PAD_X[pr[0]] + L::PAD_X[pr[0] + 1]) * 0.5f + dx - 0.6f, L::PAD_Y[pr[1]] - 9.0f, 1.2f, 18.0f);
    /* the step keys' groups: the tracks, bracketed (dashed where two share a voice) */
    const int GRP[8][2] = {{0, 0}, {1, 1}, {2, 3}, {4, 4}, {5, 5}, {6, 7}, {8, 9}, {10, 11}};
    for (const auto &gr : GRP) {
        const float x0 = L::stepX(gr[0]) - 36.0f, x1 = L::stepX(gr[1]) + 36.0f, y = L::STEP_Y + 48.0f;
        g.setColour(MINT.withAlpha(0.7f));
        g.fillRect(x0, y - 8.0f, 1.0f, 8.0f);
        g.fillRect(x1 - 1.0f, y - 8.0f, 1.0f, 8.0f);
        if (gr[0] == gr[1]) g.fillRect(x0, y, x1 - x0, 1.0f);
        else {
            g.fillRect(x0, y, (x1 - x0) * 0.33f, 1.0f);
            g.fillRect(x1 - (x1 - x0) * 0.33f, y, (x1 - x0) * 0.33f, 1.0f);
            for (int d = 0; d < 3; ++d) g.fillRect((x0 + x1) * 0.5f - 12.0f + 9.0f * (float)d, y, 4.5f, 1.0f);
        }
        for (int s = gr[0]; s <= gr[1]; ++s) text(g, TR_SHORT[s], L::stepX(s), y + 14.0f, 9.0f, MINT, true, 60.0f);
    }
    for (int i = 0; i < 4; ++i) text(g, juce::String(i + 1) + ":4", 1458.0f + 21.0f * (float)i, 748.0f, 7.5f, PRINT_W, true, 30.0f);
    /* the maker's logo (the real one), printed above the screen */
    {
        const auto tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
        if (tag.isValid()) {
            const auto r = juce::Rectangle<float>(215.0f, 215.0f * (float)tag.getHeight() / (float)tag.getWidth()).withCentre({L::SCREEN.getCentreX(), 72.0f});
            g.setOpacity(0.92f);
            g.drawImage(tag, r, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
    }
    /* dust: fine specks and a few fibres on the coat, only between the parts (none on a knob, key, pad or the glass),
       gathering toward the bottom and in the gaps */
    {
        std::vector<juce::Rectangle<float>> parts;
        for (auto *c : getChildren()) if (c->getWidth() < 400 && c->getHeight() < 300) parts.push_back(c->getBounds().toFloat().expanded(2.0f));
        parts.push_back(L::SCREEN.expanded(6.0f));
        auto clear = [&](juce::Point<float> q) { for (auto &pr : parts) if (pr.contains(q)) return false; return true; };
        juce::Random dr(0xD057);
        for (int i = 0; i < 3200; ++i) {
            const juce::Point<float> q(14.0f + dr.nextFloat() * ((float)W - 28.0f), 14.0f + dr.nextFloat() * ((float)H - 28.0f));
            if (dr.nextFloat() > 0.45f + 0.55f * q.y / (float)H || !clear(q)) continue;
            const float sz = 0.7f + dr.nextFloat() * (dr.nextFloat() < 0.1f ? 1.8f : 0.8f);
            g.setColour(juce::Colour::fromFloatRGBA(0.70f, 0.69f, 0.66f, 0.10f + 0.26f * dr.nextFloat()));
            g.fillEllipse(q.x, q.y, sz, sz * (0.65f + 0.35f * dr.nextFloat()));
        }
        for (int i = 0; i < 26; ++i) {   /* fibres */
            const juce::Point<float> q(30.0f + dr.nextFloat() * ((float)W - 60.0f), 40.0f + dr.nextFloat() * ((float)H - 80.0f));
            if (!clear(q)) continue;
            const float a = dr.nextFloat() * 6.283f, len = 4.0f + dr.nextFloat() * 10.0f;
            juce::Path fp;
            fp.startNewSubPath(q);
            fp.quadraticTo(q.x + std::cos(a) * len * 0.5f + dr.nextFloat() * 3.0f - 1.5f, q.y + std::sin(a) * len * 0.5f + dr.nextFloat() * 3.0f - 1.5f,
                           q.x + std::cos(a + 0.4f) * len, q.y + std::sin(a + 0.4f) * len);
            g.setColour(juce::Colour::fromFloatRGBA(0.78f, 0.77f, 0.75f, 0.12f + 0.12f * dr.nextFloat()));
            g.strokePath(fp, juce::PathStrokeType(0.25f + 0.2f * dr.nextFloat()));
        }
    }
    dfui::drawScratches(g, juce::Rectangle<float>(40, 300, 1500, 560), 5, 31u, false);
    /* the case's screws in the corners, each turned its own way */
    for (int i = 0; i < 4; ++i) {
        const float x = i & 1 ? (float)W - 26.0f : 26.0f, y = i & 2 ? (float)H - 26.0f : 26.0f;
        g.setColour(juce::Colour(0x50000000));
        g.fillEllipse(x - 7.0f, y - 5.5f, 17.0f, 17.0f);
        fb_art::screw(g, {x, y}, 8.0f, 300u + (juce::uint32)i * 17u, true);
    }
    return juce::NativeImageType().convert(img);   /* (done: from here on it is only drawn) */
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f)) dfui::markMotion();
    lastDensity = density;
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground(full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    /* the LEDs that change: the step page (1:4 .. 4:4), the pattern change mode */
    auto led = [&](float x, float y, bool on, juce::Colour c) {
        const auto r = juce::Rectangle<float>(7.0f, 7.0f).withCentre({x, y});
        g.setColour(juce::Colour(0xff1a0c10));
        g.fillEllipse(r.expanded(1.0f));
        if (on) { g.setColour(c.withAlpha(0.25f)); g.fillEllipse(r.expanded(3.5f)); }
        g.setColour(on ? c : c.withMultipliedBrightness(0.25f));
        g.fillEllipse(r);
    };
    const int pages = juce::jmax(1, (trackLength() + 15) / 16);
    const int playPage = proc.showsPlay() ? juce::jmax(0, proc.stepNow[sel()].load()) / 16 : -1;
    const int lp = proc.loopPage.load();
    const bool blink = std::fmod(juce::Time::getMillisecondCounter() * 0.003, 1.0) < 0.5;   /* PAGE LOOP: its page blinks */
    for (int i = 0; i < 4; ++i) led(1458.0f + 21.0f * (float)i, 760.0f, i == lp ? blink : (i == stepPage || i == playPage), i < pages ? REC_RED : juce::Colour(0xff402030));
    for (int i = 0; i < 4; ++i) led(i < 3 ? L::BANK_X[i] - 26.0f : 1059.0f - 38.0f, i < 3 ? L::LED_Y - 2.0f : L::LED_Y - 2.0f, proc.changeMode.load() == i, REC_RED);
}

std::vector<szoom::Section> Panel::zoomSections() const { return {}; }

bool Panel::isKnob(const juce::Component &c) { return dynamic_cast<const Knob *>(&c) != nullptr || dynamic_cast<const Encoder *>(&c) != nullptr; }

juce::AudioProcessorParameter *Panel::tipParam(juce::Component &c, juce::String &lbl)
{
    if (auto *k = dynamic_cast<Knob *>(&c)) return k->param;
    if (auto *e = dynamic_cast<Encoder *>(&c)) {
        const auto s = e->panel.slot(e->k);
        lbl = s.name;
        return s.param >= 0 ? e->panel.proc.param(s.param) : nullptr;
    }
    if (auto *b = dynamic_cast<Key *>(&c)) lbl = b->tip;
    return nullptr;
}

std::vector<juce::Rectangle<float>> Panel::controlBounds() const
{
    std::vector<juce::Rectangle<float>> v;
    for (auto &p : parts) v.push_back(p->getBounds().toFloat());
    return v;
}

std::vector<juce::String> Panel::overlaps() const
{
    /* (the real outlines: keys and pads by their size, not their boxes with the shadow) */
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> r;
    for (auto *k : keys) r.push_back({k->tip, juce::Rectangle<float>(k->w, k->h).withCentre(k->getBounds().toFloat().getCentre())});
    for (auto *p : pads) r.push_back({"pad", juce::Rectangle<float>(L::PAD, L::PAD).withCentre(p->getBounds().toFloat().getCentre())});
    for (auto *s : steps) r.push_back({"step", juce::Rectangle<float>(s->w, s->h).withCentre(s->getBounds().toFloat().getCentre())});
    for (auto *e : encoders) r.push_back({"enc", juce::Rectangle<float>(e->d, e->d).withCentre(e->getBounds().toFloat().getCentre())});
    r.push_back({"oled", L::OLED});
    std::vector<juce::String> out;
    for (size_t i = 0; i < r.size(); ++i)
        for (size_t j = i + 1; j < r.size(); ++j)
            if (r[i].second.intersects(r[j].second)) out.push_back(r[i].first + " x " + r[j].first);
    /* the click targets: a point on each step key's and pad's edge (2 px inside) must reach that part and no neighbour
     * (a click on step 1's right edge once went to step 2, whose shadow margin lay above it) */
    auto check = [&](juce::Component *c, const juce::String &name, float w, float h) {
        const auto ctr = c->getBounds().toFloat().getCentre();
        for (auto d : {juce::Point<float>(w * 0.5f - 2.0f, 0.0f), juce::Point<float>(-w * 0.5f + 2.0f, 0.0f),
                       juce::Point<float>(0.0f, h * 0.5f - 2.0f), juce::Point<float>(0.0f, -h * 0.5f + 2.0f)}) {
            const auto q = (ctr + d).roundToInt();
            if (const_cast<Panel *>(this)->getComponentAt(q) != c) out.push_back(name + " edge goes elsewhere");
        }
    };
    for (size_t i = 0; i < steps.size(); ++i) check(steps[i], "step " + juce::String((int)i + 1), steps[i]->w, steps[i]->h);
    for (size_t i = 0; i < pads.size(); ++i) check(pads[i], "pad " + juce::String((int)i + 1), L::PAD, L::PAD);
    return out;
}
} // namespace hzui
