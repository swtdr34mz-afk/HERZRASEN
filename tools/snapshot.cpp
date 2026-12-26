/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* A picture of the editor without a window, and the checks a human would make looking at it: no control overlaps
 * another, the window's first size is sane, the panel survives being opened and closed, the state comes back.
 *   HerzrasenShot out.png [scale] [preset] [crop x y w h] */
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SwtdLink.h"
#include "WindowSize.h"
#include <cstdio>
#include <functional>
#include <map>
#include <set>

/* PLAYBACK with a DAW's clock as DAWs really tell it (exact, rounded to ticks, a float, jittering) and with the own
 * PLAY: every step plays once, and in a chain every pattern starts exactly on its beat, never one block late. */
struct FakeHost : juce::AudioPlayHead {
    double ppq = 0.0, bpm = 125.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying(true), i.setBpm(bpm), i.setPpqPosition(ppq);
        return i;
    }
};
static int playbackTest()
{
    int bad = 0, runs = 0;
    static const char *const HOST[5] = { "DAW exact", "DAW ticks", "DAW float", "DAW jitter", "own PLAY" };
    for (int host = 0; host < 5; ++host)
        for (int blk : { 64, 441, 512, 1024 })
            for (double bpm : { 120.0, 125.0, 133.7 })
                for (int chained = 0; chained < 2; ++chained) {
                    auto p = std::make_unique<HzProcessor>();
                    p->setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, blk);
                    p->prepareToPlay(48000.0, blk);
                    hz::Pattern a = p->pattern(0), b;
                    for (auto &t : a.t) for (auto &s : t.s) s = hz::Step();
                    for (auto &t : a.t) t.length = 16, t.speed = 4;
                    b = a;
                    for (int s = 0; s < 16; s += chained ? 4 : 1) a.t[0].s[s].type = b.t[1].s[s].type = hz::TRIG_NOTE;
                    if (!chained) { auto &c = a.t[2].s[0]; c.type = hz::TRIG_NOTE, c.cond = hz::C_AB, c.condA = 1, c.condB = 2; }   /* every other pass */
                    p->setPattern(0, a), p->setPattern(1, b);
                    p->curPat.store(0);
                    if (chained) p->setChain({ 0, 1 });
                    FakeHost h;
                    h.bpm = bpm;
                    if (host < 4) p->setPlayHead(&h);
                    else { auto *q = p->apvts.getParameter("tempo"); juce::ignoreUnused(q); p->setInternalPlay(true); }
                    juce::AudioBuffer<float> buf(2 * (1 + hz::NVOICE), blk);
                    juce::MidiBuffer m;
                    juce::Random rnd(3);
                    uint32_t n0 = 0, n1 = 0;
                    int hits = 0, wrong = 0;
                    double pos = 0.0;
                    const double grid = chained ? 1.0 : 0.25;
                    while (pos < 63.6) {
                        h.ppq = host == 1 ? std::round(pos * 960.0) / 960.0 : host == 2 ? (double)(float)pos : host == 3 ? std::max(0.0, pos + (rnd.nextDouble() - 0.5) * 0.002) : pos;
                        p->processBlock(buf, m);
                        const double len = (host < 4 ? bpm : p->bpmNow.load()) / 60.0 * blk / 48000.0;
                        const int d0 = (int)(p->firedNum(0) - n0), d1 = (int)(p->firedNum(1) - n1);
                        n0 += (uint32_t)d0, n1 += (uint32_t)d1;
                        if (d0 + d1 > 0) {
                            hits += d0 + d1;
                            const double g = std::ceil((pos - 0.004) / grid) * grid;   /* the step due in this block */
                            if (g > pos + len + 0.004) ++wrong;
                            const int bar = (int)std::floor(g / 4.0 + 1.0e-6);
                            if (chained && (bar % 2 == 0 ? d1 : d0) > 0) ++wrong;
                        }
                        pos += len;
                    }
                    const int want = (int)std::ceil(pos / grid - 1.0e-9);
                    ++runs;
                    const int ab = (int)p->firedNum(2);
                    if (hits != want || wrong > 0 || (!chained && ab != 8)) {
                        ++bad;
                        if (std::getenv("HZ_SEQTEST")) std::printf("  %-10s block %4d bpm %.1f %s: %d hits for %d, %d in the wrong place, A:B %d of 8\n", HOST[host], blk, bpm, chained ? "chain  " : "pattern", hits, want, wrong, chained ? 8 : ab);
                    }
                    p->setPlayHead(nullptr);
                }
    /* a loop of one bar in the DAW, going round in the middle of a block: sixteen steps a lap, none twice, none lost */
    for (int blk : { 64, 441, 512, 1024 })
        for (double bpm : { 120.0, 125.0, 133.7 }) {
            auto p = std::make_unique<HzProcessor>();
            p->setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, blk);
            p->prepareToPlay(48000.0, blk);
            hz::Pattern a = p->pattern(0);
            for (auto &t : a.t) for (auto &s : t.s) s = hz::Step();
            for (auto &t : a.t) t.length = 16, t.speed = 4;
            for (int s = 0; s < 16; ++s) a.t[0].s[s].type = hz::TRIG_NOTE;
            a.t[1].s[0].type = hz::TRIG_NOTE;
            p->setPattern(0, a), p->curPat.store(0);
            FakeHost h;
            h.bpm = bpm;
            p->setPlayHead(&h);
            juce::AudioBuffer<float> buf(2 * (1 + hz::NVOICE), blk);
            juce::MidiBuffer m;
            double pos = 0.0, all = 0.0;
            while (all < 159.6) {
                h.ppq = pos;
                p->processBlock(buf, m);
                const double len = bpm / 60.0 * blk / 48000.0;
                pos += len, all += len;
                if (pos >= 4.0 - 1.0e-9) pos = std::max(0.0, pos - 4.0);
            }
            const int hits = (int)p->firedNum(0), ones = (int)p->firedNum(1), want = (int)std::ceil(all / 0.25 - 1.0e-9);
            ++runs;
            if (hits != want || ones != 40) {
                ++bad;
                if (std::getenv("HZ_SEQTEST")) std::printf("  DAW loop   block %4d bpm %.1f: %d hits for %d, step 1 %d for 40\n", blk, bpm, hits, want, ones);
            }
            p->setPlayHead(nullptr);
        }
    std::printf("playback clock: %s (%d of %d runs wrong)\n", bad == 0 ? "passed" : "FAILED", bad, runs);
    return bad == 0 ? 0 : 1;
}

/* the measurable part of the plugin standard, on the real plugin (run with a fresh HOME): HZ_STANDARDTEST=1 */
static int standardTest()
{
    using namespace hz;
    int bad = 0;
    auto ok = [&](bool good, const juce::String &what) { std::printf("%s  %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (!good) ++bad; };
    juce::AudioBuffer<float> b(2 * (1 + NVOICE), 512);
    juce::MidiBuffer m;
    auto fresh = [&] {
        auto p = std::make_unique<HzProcessor>();
        p->setPlayConfigDetails(0, 2 * (1 + NVOICE), 48000.0, 512);
        p->prepareToPlay(48000.0, 512);
        return p;
    };
    auto run = [&](HzProcessor &p, int n) { float pk = 0; for (int i = 0; i < n; ++i) { b.clear(); p.processBlock(b, m); m.clear(); pk = juce::jmax(pk, b.getMagnitude(0, 512)); } return pk; };
    const int N = numParams();
    auto differ = [&](const std::function<float(int)> &x, const std::function<float(int)> &y, float tol) {
        juce::StringArray d;
        for (int i = 0; i < N; ++i)
            if (std::abs(x(i) - y(i)) > tol) d.add(juce::String(params()[(size_t)i].id) + " " + juce::String(x(i), 3) + "/" + juce::String(y(i), 3));
        const int n = d.size();
        if (n > 6) d.removeRange(6, n - 6), d.add("... " + juce::String(n) + " in all");
        return d.joinIntoString(", ");
    };
    {   /* 1. just opened: every knob at its default, and that is INIT */
        auto p = fresh();
        run(*p, 4);
        auto d = differ([&](int i) { return p->value(i); }, [](int i) { return params()[(size_t)i].def; }, 1e-3f);
        ok(d.isEmpty(), "just opened: every knob at its default " + d);
        std::vector<float> was((size_t)N);
        for (int i = 0; i < N; ++i) was[(size_t)i] = p->value(i);
        p->setCurrentProgram(0);
        d = differ([&](int i) { return was[(size_t)i]; }, [&](int i) { return p->value(i); }, 1e-4f);
        ok(d.isEmpty(), "just opened = " + p->getProgramName(0) + " " + d);
        /* 2. silence and no load while nothing plays */
        const float pk = run(*p, 200);
        ok(pk < 1.0e-4f, "nothing played: silence (peak " + juce::String(pk, 6) + ")");
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        run(*p, 2000);
        const double pc = (juce::Time::getMillisecondCounterHiRes() - t0) / (2000.0 * 512.0 / 48.0) * 100.0;
        ok(pc < 3.0, "nothing played: " + juce::String(pc, 2) + " % of a core");
        /* a preset changed while stopped makes no sound by itself */
        float loud = 0.0f;
        for (int i = 0; i < p->numFactory(); ++i) { p->setCurrentProgram(i); loud = juce::jmax(loud, run(*p, 100)); }
        ok(loud < 1.0e-4f, "presets: none sounds by itself (peak " + juce::String(loud, 6) + ")");
    }
    {   /* 3. every knob comes back with the project */
        auto p = fresh(), q = fresh();
        juce::Random r(7);
        for (int i = 0; i < N; ++i) {
            const int st = params()[(size_t)i].steps;
            p->param(i)->setValueNotifyingHost(st > 1 ? choiceValue(r.nextInt(st), st) : r.nextFloat());
        }
        juce::MemoryBlock mb;
        p->getStateInformation(mb);
        q->setStateInformation(mb.getData(), (int)mb.getSize());
        const auto d = differ([&](int i) { return p->value(i); }, [&](int i) { return q->value(i); }, 1e-3f);
        ok(d.isEmpty(), "every knob comes back with the project " + d);
    }
    {   /* 4. the window */
        const double W = hzui::Panel::W, H = hzui::Panel::H + hzui::Bar::H;
        auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
        if (auto *s = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = s->userArea;
        winsize::file().deleteFile();
        auto p = fresh();
        std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditor());
        ok(ed->getWidth() <= W + 1 && ed->getHeight() <= area.getHeight() * 0.72 && ed->getWidth() <= area.getWidth() * 0.72,
           "first window " + juce::String(ed->getWidth()) + " x " + juce::String(ed->getHeight()) + " on " + juce::String(area.getWidth()) + " x " + juce::String(area.getHeight()));
        const int w2 = (int)(W * 0.5);
        ed->setSize(w2, (int)std::lround(H * 0.5));
        ed.reset(); ed.reset(p->createEditor());
        ok(std::abs(ed->getWidth() - w2) <= 2, "size kept after closing: " + juce::String(ed->getWidth()));
        ed.reset();
        auto q = fresh();
        ed.reset(q->createEditor());
        ok(std::abs(ed->getWidth() - w2) <= 2, "size kept for a new instance: " + juce::String(ed->getWidth()));
        ed.reset();
        {   /* the size is this plugin's own: it once lay in T000R!'s file, and the two changed each other's window */
            const auto data = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
            const auto other = data.getChildFile("T000R").getChildFile("window.txt");
            const juce::String before = other.existsAsFile() ? other.loadFileAsString() : juce::String();
            other.getParentDirectory().createDirectory();
            other.replaceWithText("0.9000");
            auto r = fresh();
            ed.reset(r->createEditor());
            const int w3 = ed->getWidth();
            ed->setSize((int)(W * 0.45), (int)std::lround(H * 0.45));
            ed.reset();
            ok(std::abs(w3 - w2) <= 2 && other.loadFileAsString() == "0.9000" && data.getChildFile("HERZRASEN").getChildFile("window.txt").existsAsFile(),
               "the window's size is not shared with T000R!: " + juce::String(w3) + ", its file " + other.loadFileAsString());
            if (before.isEmpty()) other.deleteFile(); else other.replaceWithText(before);
        }
        q->uiScale.store(3.9f), q->uiScaleSet.store(true);
        ed.reset(q->createEditor());
        ok(ed->getWidth() <= area.getWidth() && ed->getHeight() <= area.getHeight(), "a huge kept size fits the screen: " + juce::String(ed->getWidth()) + " x " + juce::String(ed->getHeight()));
    }
    {   /* 5. the hands. Every knob of the SOUND view and every knob and encoder of the panel, found by trying: a drag
              is one gesture from the press to the release, a right click never moves anything */
        struct Count : juce::AudioProcessorParameter::Listener {
            std::map<int, std::array<int, 3>> n;   /* index: moved, begun, ended */
            void parameterValueChanged(int i, float) override { ++n[i][0]; }
            void parameterGestureChanged(int i, bool g) override { ++n[i][g ? 1 : 2]; }
        } c;
        auto p = fresh();
        std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditor());
        for (auto *x : p->getParameters()) x->addListener(&c);
        const auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto ev = [&](juce::Component &on, juce::Point<float> at, juce::Point<float> from, int button) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(src, at, juce::ModifierKeys(button), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &on, &on, now, from, now, 1, at != from);
        };
        const int L = juce::ModifierKeys::leftButtonModifier, R = juce::ModifierKeys::rightButtonModifier;
        auto drag = [&](juce::Component &on, juce::Point<float> at, int button, int dir) {
            c.n.clear();
            on.mouseDown(ev(on, at, at, button));
            for (int k = 1; k <= 5; ++k) on.mouseDrag(ev(on, at.translated(0.0f, 12.0f * (float)(k * dir)), at, button));
            on.mouseUp(ev(on, at.translated(0.0f, 60.0f * (float)dir), at, button));
            juce::PopupMenu::dismissAllActiveMenus();
        };
        auto wait = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
        auto judge = [&](const juce::String &name, juce::Component &on, juce::Point<float> at, juce::StringArray &right, juce::StringArray &gest) {
            int moved = -1, dir = 1;
            for (int d : { 1, -1 }) {
                drag(on, at, L, d);
                wait(5);
                for (auto &x : c.n) if (x.second[0] > 0) moved = x.first;
                dir = d;
                if (moved >= 0) break;
            }
            if (moved < 0) return false;
            wait(400);
            const auto got = c.n[moved];
            const auto id = name + " " + p->getParameters()[moved]->getName(40);
            if (got[1] != 1 || got[2] != 1) gest.addIfNotAlreadyThere(id + " " + juce::String(got[1]) + "/" + juce::String(got[2]));
            p->getParameters()[moved]->setValueNotifyingHost(0.5f);
            drag(on, at, R, dir);
            wait(5);
            for (auto &x : c.n) if (x.second[0] > 0) right.addIfNotAlreadyThere(id);
            return true;
        };
        auto say = [](const juce::StringArray &a) { return a.isEmpty() ? juce::String() : ": " + juce::String(a.size()) + " do not, e.g. " + a[0]; };
            {
                auto *so = &dynamic_cast<HzEditor *>(ed.get())->getEdit();
                juce::StringArray right, gest;
                std::set<int> seen;
                int knobs = 0;
                for (int y = 60; y < so->getHeight() - 20; y += 24)
                    for (int x = 200; x < so->getWidth() - 20; x += 24) {
                        const juce::Point<float> at((float)x, (float)y);
                        const int k = so->knobAt(at);
                        if (k < 0 || !seen.insert(k).second) continue;
                        if (judge("SOUND", *so, at, right, gest)) ++knobs;
                    }
                ok(knobs > 60, "SOUND: " + juce::String(knobs) + " knobs answer to the mouse");
                ok(right.isEmpty(), "SOUND: a right click leaves the knobs alone" + say(right));
                ok(gest.isEmpty(), "SOUND: a drag is one gesture" + say(gest));
            }
        dynamic_cast<HzEditor *>(ed.get())->getPanel().poll();
        juce::StringArray right, gest;
        int knobs = 0;
        for (auto *ch : dynamic_cast<HzEditor *>(ed.get())->getPanel().getChildren())
            if (hzui::Panel::isKnob(*ch) && judge("PANEL", *ch, ch->getLocalBounds().getCentre().toFloat(), right, gest)) ++knobs;
        ok(knobs >= 8, "PANEL: " + juce::String(knobs) + " knobs answer to the mouse");
        ok(right.isEmpty(), "PANEL: a right click leaves the knobs alone" + say(right));
        ok(gest.isEmpty(), "PANEL: a drag is one gesture" + say(gest));
        for (auto *x : p->getParameters()) x->removeListener(&c);

        /* 6. the keys do what is printed on them */
        auto &pn = dynamic_cast<HzEditor *>(ed.get())->getPanel();
        const int SH = L | juce::ModifierKeys::shiftModifier;
        auto press = [&](int x, int y, int b) { auto *k = pn.getComponentAt(x, y); const auto m = k->getLocalBounds().getCentre().toFloat(); k->mouseDown(ev(*k, m, m, b)); return k; };
        auto let = [&](juce::Component *k, int b) { const auto m = k->getLocalBounds().getCentre().toFloat(); k->mouseUp(ev(*k, m, m, b)); };
        {
            auto *k = press(1491, 669, L); const bool held = p->fillHeld.load(); let(k, L);
            const bool off = !p->fillHeld.load();
            let(press(1491, 669, SH), SH); const bool stays = p->fillHeld.load();
            let(press(1491, 669, SH), SH); const bool again = !p->fillHeld.load();
            ok(held && off && stays && again, "FILL: held " + juce::String((int)held) + ", off " + juce::String((int)off) + "; FUNC + FILL stays " + juce::String((int)stays) + ", again off " + juce::String((int)again));
        }
        {
            let(press(451, 219, L), L);   /* SCENE */
            const auto a = pn.padBounds(2).getCentre(), z = pn.padBounds(4).getCentre();
            auto *k = press(a.x, a.y, L); const bool on = p->sceneOn.load() == 2; let(k, L);
            const bool off = p->sceneOn.load() == -1;
            let(press(z.x, z.y, SH), SH); const bool stays = p->sceneOn.load() == 4;
            k = press(a.x, a.y, L); const bool over = p->sceneOn.load() == 2; let(k, L);
            const bool back = p->sceneOn.load() == 4;
            let(press(z.x, z.y, SH), SH); const bool gone = p->sceneOn.load() == -1;
            ok(on && off && stays && over && back && gone, "SCENE: held, let go, FUNC + pad stays, back to it, off: " + juce::String((int)on) + juce::String((int)off) + juce::String((int)stays) + juce::String((int)over) + juce::String((int)back) + juce::String((int)gone));
        }
        {   /* live recording: KEYS keeps the pad's pitch, PLAY takes the track's own; a muted trig is heard again */
            const auto was = p->pattern(p->curPat.load());
            p->editCurrent([](Pattern &q) { q.clear(); for (auto &s : q.t[6].s) s.mute = 1; }, "T");
            p->liveRec.store(false);
            p->setInternalPlay(true); run(*p, 2);
            let(press(1190, 655, L), L);   /* REC */
            const bool rec = p->liveRec.load();
            let(press(227, 219, L), L);    /* PLAY: pad 7 */
            const auto a = pn.padBounds(6).getCentre(), z = pn.padBounds(9).getCentre();
            let(press(a.x, a.y, L), L); p->hit(6, 0.8f); run(*p, 1);
            auto notes = [&](int t) { juce::StringArray n; for (auto &s : p->current().t[t].s) if (s.type == TRIG_NOTE && !s.mute) n.add(juce::String(s.note)); return n.joinIntoString(" "); };
            const auto play = notes(6);
            let(press(377, 219, L), L);    /* KEYS: pad 10, on the same track */
            const int want = padNoteFor(9, p->padScale.load(), p->padFold.load());
            for (int k = 0; k < 24; ++k) run(*p, 1);   /* (another step) */
            let(press(z.x, z.y, L), L); run(*p, 1);
            const auto keys = notes(6);
            p->setInternalPlay(false); p->liveRec.store(false); run(*p, 2);
            let(press(227, 219, L), L);
            ok(rec && play == "127" && (keys == "127 " + juce::String(want) || keys == juce::String(want) + " 127"),
               "REC: PLAY records '" + play + "', then KEYS '" + keys + "' (the pad's pitch: " + juce::String(want) + ")");
            p->editCurrent([&](Pattern &q) { q = was; }, "T");
        }
        {   /* a step switched off in SOUND keeps what waits on it, as on the panel and in SEQ */
            auto &so = dynamic_cast<HzEditor *>(ed.get())->getEdit();
            const int t = p->selTrack.load();
            p->editCurrent([&](Pattern &q) { auto &s = q.t[t].s[2]; s = Step(); s.type = TRIG_NOTE; s.setLock(TP_A_VOL, 0.25f); s.cond = C_PCT; s.condA = 6; }, "T");
            juce::Point<float> at(-1.0f, -1.0f);
            for (int y = 0; y < so.getHeight() && at.x < 0.0f; y += 6)
                for (int x = 0; x < so.getWidth() && at.x < 0.0f; x += 6)
                    if (so.stepAt({ (float)x, (float)y }) == 2) at = { (float)x + 4.0f, (float)y + 4.0f };
            auto click = [&] { so.mouseDown(ev(so, at, at, L)); so.mouseUp(ev(so, at, at, L)); return p->current().t[t].s[2]; };
            auto keeps = [](const Step &s) { return s.hasLock(TP_A_VOL) && s.cond == C_PCT && s.condA == 6; };
            const bool found = at.x >= 0.0f;
            const Step off = found ? click() : Step(), on = found ? click() : Step();
            ok(found && off.type == TRIG_NONE && keeps(off) && on.type == TRIG_NOTE && keeps(on), "SOUND: a step switched off and on again keeps its locks and its condition");
            p->editCurrent([&](Pattern &q) { q.t[t].s[2] = Step(); }, "T");
        }
        {
            p->undoLabels.clear(), p->undoStack.clear();
            for (int i = 0; i < 3; ++i) { p->editCurrent([&](Pattern &q) { q.t[i].s[0].type = TRIG_NOTE; }, "E" + juce::String(i)); juce::Thread::sleep(700); }
            auto &so = dynamic_cast<HzEditor *>(ed.get())->getStudio();
            auto click = [&](int i) { const auto at = hzui::Studio::historyRow(i).getCentre(); so.mouseDown(ev(so, at, at, L)); so.mouseUp(ev(so, at, at, L)); };
            const int n0 = (int)p->undoLabels.size();
            click(0); const int n1 = (int)p->undoLabels.size();
            click(1); const int n2 = (int)p->undoLabels.size();
            ok(n0 == 3 && n1 == 3 && n2 == 2, "HISTORY: a click on the top changes nothing, on the second takes one back: " + juce::String(n0) + " " + juce::String(n1) + " " + juce::String(n2));
        }
    }
    {   /* 7. TEMP JUMP: at once, at the same step, once - then the pattern before comes back, on the beat; with the
              other modes a chain still changes on the beat */
        for (int blk : { 64, 512, 1024 }) {
            auto p = fresh();
            p->setPlayConfigDetails(0, 2 * (1 + NVOICE), 48000.0, blk);
            p->prepareToPlay(48000.0, blk);
            juce::AudioBuffer<float> bb(2 * (1 + NVOICE), blk);
            for (int i = 0; i < 2; ++i) p->editPattern(i, [&](Pattern &q) { q.t[i].s[0].type = TRIG_NOTE; }, "T");
            p->changeMode.store(3);
            p->setInternalPlay(true);
            const double beats = 120.0 / 60.0 * blk / 48000.0;
            double pos = 0.0;
            auto go = [&](double to) { while (pos + beats <= to) { bb.clear(); p->processBlock(bb, m); m.clear(); pos += beats; } };
            go(2.0);
            p->selectPattern(1);
            go(2.2);
            const bool at = p->curPat.load() == 1; const int step = p->patPos.load();
            go(3.9); const bool still = p->curPat.load() == 1;
            const auto before = p->firedNum(0);
            go(4.1); const bool back = p->curPat.load() == 0 && p->firedNum(0) == before + 1;
            go(9.0); const bool stays = p->curPat.load() == 0;
            ok(at && step == 8 && still && back && stays, "TEMP JUMP, block " + juce::String(blk) + ": now " + juce::String((int)at) + " at step " + juce::String(step + 1) + ", to the end " + juce::String((int)still) + ", back on the beat " + juce::String((int)back) + ", stays " + juce::String((int)stays));
        }
        int wrong = 0;
        for (int mode = 0; mode < 4; ++mode) {
            auto p = fresh();
            for (int i = 0; i < 2; ++i) p->editPattern(i, [&](Pattern &q) { q.t[i].s[0].type = TRIG_NOTE; }, "T");
            p->changeMode.store(mode);
            p->setChain({ 0, 1 });
            p->setInternalPlay(true);
            const double beats = 120.0 / 60.0 * 512 / 48000.0;
            uint32_t n0 = p->firedNum(0), n1 = p->firedNum(1);
            for (double pos = 0.0; pos < 31.9; pos += beats) {
                run(*p, 1);
                const uint32_t a = p->firedNum(0), z = p->firedNum(1);
                if (a + z != n0 + n1) {   /* a step 1 played: a bar's start must lie in this block, and it must be this pattern's bar */
                    const double bar = std::ceil((pos - 1.0e-6) / 4.0) * 4.0;
                    if (bar > pos + beats + 1.0e-6 || (z != n1) != (((int)std::lround(bar / 4.0) & 1) == 1)) ++wrong;
                }
                n0 = a, n1 = z;
            }
            if (n0 + n1 < 8) ++wrong;
        }
        ok(wrong == 0, "a chain changes on the beat in every MODE" + (wrong ? " (" + juce::String(wrong) + " wrong)" : juce::String()));

        /* a chain or a song switched on while another pattern plays: its first pattern is not left out */
        auto bars = [&](HzProcessor &p, double &pos, int n) {
            juce::String s;
            const double beats = 120.0 / 60.0 * 512 / 48000.0;
            for (int k = 0; k < n; ++k) {   /* to the middle of the next bar: what plays there */
                const double mid = std::floor((pos + 2.0) / 4.0 + 1.0e-6) * 4.0 + 2.0;
                while (pos < mid) { run(p, 1); pos += beats; }
                s += juce::String(p.curPat.load());
            }
            return s;
        };
        {
            auto p = fresh();
            p->setInternalPlay(true);
            double pos = 0.0;
            juce::String s = bars(*p, pos, 1);
            p->setChain({ 1, 2 });
            s += bars(*p, pos, 4);
            p->setChain({ 1, 2, 3 });        /* one more at its end while 2 plays: 3 is next */
            s += bars(*p, pos, 4);
            ok(s == "012123123", "CHAIN: from its first pattern on, a longer one goes on: " + s);
            p->setInternalPlay(false); run(*p, 2);
            p->setChain({ 5, 6 });
            ok(p->curPat.load() == 5, "CHAIN: standing still its first pattern is picked at once");
            juce::MemoryBlock st;
            p->curPat.store(6);
            p->getStateInformation(st);
            auto q = fresh();
            q->setStateInformation(st.getData(), (int)st.getSize());
            q->setInternalPlay(true);
            pos = 0.0;
            const auto r = bars(*q, pos, 3);
            ok(r == "656", "CHAIN: a project saved in the middle of it goes on from there: " + r);
        }
        {
            auto p = fresh();
            p->setSong(Song::fromPicks({ 1, 1, 2 }));
            p->setInternalPlay(true);
            double pos = 0.0;
            juce::String s = bars(*p, pos, 1);
            p->setSongMode(true);
            s += bars(*p, pos, 6);
            ok(s == "0112112", "SONG MODE: switched on while it plays, from its first row on: " + s);
        }
    }
    std::printf("standard: %s\n", bad ? "FAILED" : "passed");
    return bad ? 1 : 0;
}

/* SWTD LINK, D4WN's BEAT leads: what it plays by notes is hit for hit what the machine plays by itself, and steps, copies
   and lengths go over both ways */
static int linkTest()
{
    int fails = 0;
    auto say = [&](const char *what, bool ok, juce::String more = {}) { std::printf("link, %s: %s %s\n", what, ok ? "passed" : "FAILED", more.toRawUTF8()); fails += ok ? 0 : 1; };
    auto stateOf = [](HzProcessor &p) { juce::MemoryBlock mb; p.getStateInformation(mb); auto x = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize()); return x != nullptr ? juce::ValueTree::fromXml(*x) : juce::ValueTree(); };
    auto put = [](HzProcessor &p, const juce::ValueTree &t) { juce::MemoryBlock mb; if (auto x = t.createXml()) juce::AudioProcessor::copyXmlToBinary(*x, mb); p.setStateInformation(mb.getData(), (int)mb.getSize()); };
    hz::Pattern a;
    for (auto &t : a.t) t.length = 16, t.speed = 4;
    for (int s = 0; s < 16; s += 4) a.t[0].s[s].type = hz::TRIG_NOTE;
    a.t[0].s[14].type = hz::TRIG_NOTE; a.t[0].s[14].retrig = 1; a.t[0].s[14].rtrRate = 8; a.t[0].s[14].rtrLen = 4;
    for (int s = 0; s < 16; ++s) { a.t[1].s[s].type = hz::TRIG_NOTE; a.t[1].s[s].swing = 1; }
    a.t[2].s[4].type = hz::TRIG_NOTE; a.t[2].s[4].micro = 9; a.t[2].s[4].cond = hz::C_AB; a.t[2].s[4].condA = 1; a.t[2].s[4].condB = 2;
    a.t[3].length = 12; a.t[3].s[0].type = a.t[3].s[7].type = hz::TRIG_NOTE; a.t[3].s[5].type = hz::TRIG_LOCK;
    for (int blk : { 64, 512, 1024, 512 + 1 }) {   /* (the last: a pattern of 24 steps, two passes in three bars) */
        const bool odd24 = blk == 513;
        a.t[4].length = odd24 ? 24 : 16; a.t[4].s[20].type = odd24 ? hz::TRIG_NOTE : hz::TRIG_NONE;
        std::unique_ptr<HzProcessor> m[2];
        FakeHost h;
        h.bpm = 125.0;
        for (auto &p : m) {
            p = std::make_unique<HzProcessor>();
            p->setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, blk);
            p->prepareToPlay(48000.0, blk);
            p->setPattern(0, a); p->curPat.store(0);
            p->setPlayHead(&h);
        }
        auto st = stateOf(*m[0]);
        const auto pats = swtd::link::readPatterns(st);
        say("the pattern goes out whole", swtd::link::hasDetails(st) && !pats.empty() && pats[0].n == 0 && pats[0].length == (odd24 ? 48 : 16) && swtd::link::dawValue(st) == "2");
        if (pats.empty()) return fails;
        st.setProperty("daw", "2", nullptr);
        put(*m[0], st);
        say("the host leads", m[0]->linked.load() && m[0]->dawMode.load() && (int)stateOf(*m[0])["daw"] == 2);
        juce::AudioBuffer<float> buf(2 * (1 + hz::NVOICE), blk);
        const double len = h.bpm / 60.0 * blk / 48000.0;
        double pos = 0.0;
        long nextStep = 0;
        uint32_t f0[2][hz::NTR] = {};
        for (int k = 0; k < 2; ++k) for (int t = 0; t < hz::NTR; ++t) f0[k][t] = m[k]->firedNum(t);
        double loud[2] = {};
        int off = 0, light = 0;
        while (pos < 47.9) {
            h.ppq = pos;
            juce::MidiBuffer notes, none;
            for (; nextStep * 0.25 < pos + len; ++nextStep)
                for (auto &r : pats[0].rows)
                    if (const int v = r.steps[(size_t)(nextStep % pats[0].length)]; v > 0)
                        notes.addEvent(juce::MidiMessage::noteOn(1, r.note, (juce::uint8)v), juce::jlimit(0, blk - 1, (int)((nextStep * 0.25 - pos) / len * blk)));
            for (int k = 0; k < 2; ++k) { m[k]->processBlock(buf, k == 0 ? notes : none); loud[k] += std::pow((double)buf.getRMSLevel(0, 0, blk), 2.0); }
            pos += len;
            for (int t = 0; t < hz::NTR; ++t) {
                const int d = (int)(m[0]->firedNum(t) - f0[0][t]) - (int)(m[1]->firedNum(t) - f0[1][t]);
                off = juce::jmax(off, std::abs(d));
                if (m[0]->stepNow[t].load() != m[1]->stepNow[t].load()) ++light;
            }
        }
        juce::String c;
        bool same = true;
        for (int t = 0; t < (odd24 ? 5 : 4); ++t) { const int x = (int)(m[0]->firedNum(t) - f0[0][t]), y = (int)(m[1]->firedNum(t) - f0[1][t]); same = same && x == y && y > 0; c << x << "/" << y << " "; }
        say("led = alone, hit for hit", same && off <= 1 && (blk != 64 || light < 9) && std::fabs(loud[0] / loud[1] - 1.0) < 0.05, "block " + juce::String(blk) + ": " + c + "apart " + juce::String(off) + " light " + juce::String(light) + " loud " + juce::String(loud[0] / loud[1], 3));
        if (blk != 512) continue;
        /* steps from BEAT */
        swtd::link::Row r;
        r.note = hz::TR_NOTE[2]; r.steps.assign(16, 0); r.chance.assign(16, 100);
        r.steps[4] = 100;
        r.steps[10] = 70; r.chance[10] = 50;
        juce::MidiBuffer mb;
        mb.addEvent(swtd::link::hostRow(0, r), 0);
        mb.addEvent(swtd::link::hostCopy(0, 5), 1);
        m[0]->processBlock(buf, mb);
        const auto p0 = m[0]->pattern(0), p5 = m[0]->pattern(5);
        const auto &x = p0.t[2];
        say("a step from the host", x.length == 16 && x.s[10].type == hz::TRIG_NOTE && x.s[10].vel == 70 && x.s[10].cond == hz::C_PCT && x.s[4].micro == 9);
        say("a pattern copied", p5.t[2].s[10].type == hz::TRIG_NOTE && p5.t[0].s[14].retrig == 1);
        const auto back = swtd::link::readPatterns(stateOf(*m[0]));
        bool eq = false;
        for (auto &q : back[0].rows) if (q.note == r.note) eq = q.steps == r.steps && q.chance[10] == 50;
        say("what came back is what was sent", eq);
        swtd::link::Row s12;   /* a 12-step track stays one as long as it goes round */
        s12.note = hz::TR_NOTE[3]; s12.steps.assign(16, 0); s12.chance.assign(16, 100);
        s12.steps[3] = s12.steps[15] = 100;
        juce::MidiBuffer mc; mc.addEvent(swtd::link::hostRow(0, s12), 0);
        m[0]->processBlock(buf, mc);
        const auto p1 = m[0]->pattern(0);
        say("a 12-step track stays 12", p1.t[3].length == 12 && p1.t[3].s[3].type == hz::TRIG_NOTE && p1.t[3].s[0].type == hz::TRIG_NONE && p1.t[3].s[5].type == hz::TRIG_LOCK);
        m[0]->setDaw(false);
        say("DAWLESS gives it back", !m[0]->linked.load() && !m[0]->dawMode.load());
        h.ppq = 0.0;
        for (auto &p : m) p->setPlayHead(nullptr);
        a.t[1].speed = 2;
        m[1]->setPattern(0, a);
        const auto odd = stateOf(*m[1]);
        say("half speed: the machine plays itself", !swtd::link::hasDetails(odd) && swtd::link::hasExtras(odd) && swtd::link::dawValue(odd) == "1");
        a.t[1].speed = 4;
        /* the drag as MIDI: what you hear */
        auto lanes = [&](HzProcessor &p) { std::set<int> n; juce::MidiFile mf; auto f = p.writePatternMidi(); juce::FileInputStream in(f); mf.readFrom(in);
            for (int i = 0; i < mf.getNumTracks(); ++i) for (auto *e : *mf.getTrack(i)) if (e->message.isNoteOn()) n.insert(e->message.getNoteNumber()); return n; };
        m[1]->setPattern(0, a);
        m[1]->mutes.store(1u << 1);
        const auto mu = lanes(*m[1]);
        m[1]->mutes.store(0); m[1]->solos.store(1u << 0);
        const auto so = lanes(*m[1]);
        m[1]->solos.store(0);
        const auto al = lanes(*m[1]);
        say("MIDI drag: mute and solo", al.size() == 4 && mu.size() == 3 && mu.count(hz::TR_NOTE[1]) == 0 && so.size() == 1 && so.count(hz::TR_NOTE[0]) == 1, juce::String((int)al.size()) + " " + juce::String((int)mu.size()) + " " + juce::String((int)so.size()));
    }
    return fails;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    const int preset = argc > 3 ? std::atoi(argv[3]) : 1;
    if (std::getenv("HZ_STANDARDTEST")) return standardTest();
    if (std::getenv("HZ_PICTURE")) {   /* the picture alone: the preset as it opens, playing, no test traces (manual, homepage) */
        HzProcessor p;
        p.setCurrentProgram(preset);
        p.setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, 512);
        p.prepareToPlay(48000.0, 512);
        p.setInternalPlay(true);
        juce::AudioBuffer<float> b(2 * (1 + hz::NVOICE), 512);
        juce::MidiBuffer m;
        for (int i = 0; i < 37; ++i) p.processBlock(b, m);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setSize((int)std::lround(hzui::Panel::W * scale), (int)std::lround((hzui::Panel::H + hzui::Bar::H) * scale));
        dynamic_cast<HzEditor *>(ed.get())->getPanel().poll();
        juce::Image img(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
        { juce::Graphics g(img); ed->paintEntireComponent(g, true); }
        auto f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        return juce::PNGImageFormat().writeImageToStream(img, os) ? 0 : 1;
    }
    int fails = playbackTest();
    fails += linkTest();
    if (std::getenv("HZ_SEQTEST")) return fails;
    HzProcessor proc;
    proc.setCurrentProgram(preset);
    proc.setPlayConfigDetails(0, 2 * (1 + hz::NVOICE), 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.setInternalPlay(true);
    juce::AudioBuffer<float> buf(2 * (1 + hz::NVOICE), 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 120; ++i) proc.processBlock(buf, midi);
    /* RESAMPLING: armed while it plays, it takes exactly one pass of the pattern, with sound in it */
    {
        const bool armed = proc.armResample(0);
        int blocks = 0;
        while (proc.resampleState.load() != 3 && blocks < 4000) { proc.processBlock(buf, midi); ++blocks; }
        const double bpm = proc.bpmNow.load();
        const int want = (int)std::lround(proc.patSteps.load() * 0.25 * 60.0 / bpm * 48000.0);
        const bool ok = armed && proc.resampleState.load() == 3 && std::abs(proc.resampledLength() - want) <= 2 && proc.resampledPeak() > 0.01f;
        std::printf("resampling: %s (%d of %d samples, peak %.3f)\n", ok ? "passed" : "FAILED", proc.resampledLength(), want, proc.resampledPeak());
        fails += ok ? 0 : 1;
        proc.resampleState.store(0);
    }
    {   /* SAMPLING: with the side-chain input on, 4 steps of what comes in land in a track, from the pattern's start */
        const bool busOk = proc.getBus(true, 0) != nullptr && proc.getBus(true, 0)->enable(true);
        proc.sampleSteps.store(4);
        const bool armed = proc.armResample(9, 1);
        int blocks = 0, ph = 0;
        while (proc.resampleState.load() != 3 && blocks < 4000) {
            for (int i = 0; i < 512; ++i, ++ph) { const float s = 0.5f * std::sin((float)ph * 0.03f); buf.setSample(0, i, s); buf.setSample(1, i, s); }
            proc.processBlock(buf, midi); ++blocks;
        }
        const int want = (int)std::lround(4 * 0.25 * 60.0 / proc.bpmNow.load() * 48000.0);
        const bool ok = busOk && armed && proc.resampleState.load() == 3 && std::abs(proc.resampledLength() - want) <= 2 && proc.resampledPeak() > 0.3f;
        std::printf("input sampling: %s (%d of %d samples, peak %.3f; bus %d armed %d state %d blocks %d)\n", ok ? "passed" : "FAILED", proc.resampledLength(), want, proc.resampledPeak(), (int)busOk, (int)armed, proc.resampleState.load(), blocks);
        fails += ok ? 0 : 1;
        proc.resampleState.store(0);
        proc.getBus(true, 0)->enable(false);
        buf.clear();
    }
    {   /* SAMPLE CHAINS: three files (one 0.2 s, two 0.1 s, one at 44.1 kHz) -> one sample, 4 slices of 0.2 s, SLC 4 */
        juce::WavAudioFormat wav;
        juce::StringArray paths;
        const double rates[3] = { 48000.0, 48000.0, 44100.0 };
        const double secs[3] = { 0.2, 0.1, 0.1 };
        for (int k = 0; k < 3; ++k) {
            auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("hzchain" + juce::String(k) + ".wav");
            f.deleteFile();
            const int n = (int)(rates[k] * secs[k]);
            juce::AudioBuffer<float> b(1, n);
            for (int i = 0; i < n; ++i) b.setSample(0, i, 0.5f * std::sin((float)i * 0.05f * (float)(k + 1)));
            std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
            std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), rates[k], 1, 24, {}, 0));
            os.release();
            w->writeFromAudioSampleBuffer(b, 0, n);
            paths.add(f.getFullPathName());
        }
        const int got = proc.makeChain(paths, 5);
        const int slot = hz::choiceIndex(proc.value(hz::pidx(5, hz::TP_S_SMP)), hz::NSLOT);
        const int slc = hz::choiceIndex(proc.value(hz::pidx(5, hz::TP_X_SLC)), 7);
        auto made = juce::File(proc.samplePath[slot]);
        std::unique_ptr<juce::AudioFormatReader> r(made.existsAsFile() ? wav.createReaderFor(made.createInputStream().release(), true) : nullptr);
        const long len = r ? (long)r->lengthInSamples : -1;
        const bool ok = got == 3 && slc == 2 && len == 4 * 9600 && proc.slotName(slot).startsWith("CHAIN");
        std::printf("sample chain: %s (%d files, SLC %d, %ld samples)\n", ok ? "passed" : "FAILED", got, slc, len);
        fails += ok ? 0 : 1;
        made.deleteFile();
    }
    {   /* LIVE RECORDING: a pad hit while it records lands with the chosen condition; with FILL on, with FILL */
        auto countCond = [&](int t, uint8_t c) { int k = 0; for (const auto &st : proc.current().t[t].s) if (st.type == hz::TRIG_NOTE && st.cond == c) ++k; return k; };
        proc.editCurrent([](hz::Pattern &p) { p.t[7] = hz::TrackSeq(); p.t[8] = hz::TrackSeq(); }, "TEST");
        proc.liveRec.store(true);
        proc.recCond.store(3);                       /* 1:2 */
        proc.hit(7, 0.9f, 0);
        for (int k = 0; k < 4; ++k) proc.processBlock(buf, midi);
        proc.fillHeld.store(true);
        proc.hit(8, 0.9f, 0);
        for (int k = 0; k < 4; ++k) proc.processBlock(buf, midi);
        proc.fillHeld.store(false);
        for (int k = 0; k < 2; ++k) proc.processBlock(buf, midi);
        proc.liveRec.store(false);
        proc.recCond.store(0);
        const int ab = countCond(7, hz::C_AB), fl = countCond(8, hz::C_FILL);
        const bool ok = ab == 1 && fl == 1;
        std::printf("live recording condition: %s (1:2 %d, FILL %d)\n", ok ? "passed" : "FAILED", ab, fl);
        fails += ok ? 0 : 1;
    }
    {   /* SONG: a row with a length of 4 steps hands over to the next row after 4 steps */
        proc.setInternalPlay(false);
        for (int k = 0; k < 4; ++k) proc.processBlock(buf, midi);
        Song sg; sg.rows.push_back({ 0, 1, 4 }); sg.rows.push_back({ 1, 1, 0 });
        proc.setSong(sg);
        proc.songMode.store(true);
        proc.setInternalPlay(true);
        int blocks = 0, stepsSeen = 0;
        const int limit = (int)(48000.0 * 1.2 / 512.0);   /* 4 steps at 120 BPM: 0.5 s */
        while (proc.curPat.load() != 1 && blocks < limit) { proc.processBlock(buf, midi); if (blocks == 2) stepsSeen = proc.patSteps.load(); ++blocks; }
        const double sec = blocks * 512.0 / 48000.0;
        const bool ok = proc.curPat.load() == 1 && stepsSeen == 4 && sec < 0.75;
        std::printf("song row length: %s (row 1 for %.2f s, %d steps)\n", ok ? "passed" : "FAILED", sec, stepsSeen);
        fails += ok ? 0 : 1;
        proc.songMode.store(false);
        proc.setSong(Song());
    }
    {   /* MULTI MAP: channel 5 plays track 5 (and only it); off: the same note plays the selected track */
        proc.setInternalPlay(false);
        for (int k = 0; k < 40; ++k) proc.processBlock(buf, midi);
        auto flashed = [&] { juce::uint32 m = 0; for (int t = 0; t < hz::NTR; ++t) if (proc.flashUntil[t].load() != 0) m |= 1u << t; return m; };
        auto play = [&](bool on) {
            for (int t = 0; t < hz::NTR; ++t) proc.flashUntil[t].store(0);
            proc.multiMap.store(on);
            juce::MidiBuffer mb;
            mb.addEvent(juce::MidiMessage::noteOn(5, 64, (juce::uint8)100), 0);
            proc.processBlock(buf, mb);
            return flashed();
        };
        proc.selTrack.store(0);
        const juce::uint32 on = play(true), off = play(false);
        proc.multiMap.store(false);
        const bool ok = on == (1u << 4) && off == 1u;
        std::printf("multi map: %s (on %x, off %x)\n", ok ? "passed" : "FAILED", (unsigned)on, (unsigned)off);
        fails += ok ? 0 : 1;
    }
    {   /* the page keys' lock lights: a filter lock and an LFO lock light FILTER and LFO only */
        hz::TrackSeq ts;
        ts.s[3].setLock(hz::TP_F_FRQ, 0.3f);
        ts.s[9].setLock(hz::TP_M_DEP, 0.7f);
        const auto m = hzui::Panel::lockPagesOf(ts);
        const bool ok = m == ((1u << 3) | (1u << 5));
        std::printf("lock pages: %s (%x)\n", ok ? "passed" : "FAILED", (unsigned)m);
        fails += ok ? 0 : 1;
    }
    {   /* KEYS scales: major folded = the scale's notes in a row (below the root too); unfolded = gaps */
        bool ok = true;
        const int want[12] = { -8, -7, -5, -3, -1, 0, 2, 4, 5, 7, 9, 11 };
        for (int i = 0; i < 12; ++i) ok = ok && padNoteFor(i, 1, true) == want[i];
        ok = ok && padNoteFor(6, 1, false) == -999 && padNoteFor(7, 1, false) == 2 && padNoteFor(3, 0, true) == -2;
        std::printf("pad scales: %s\n", ok ? "passed" : "FAILED");
        fails += ok ? 0 : 1;
    }
    {   /* random names: two words, at most 12 letters, not always the same */
        bool ok = true; juce::StringArray seen;
        for (int k = 0; k < 200; ++k) { auto n = HzProcessor::randomName(); ok = ok && n.length() <= 12 && n.containsChar(' '); seen.addIfNotAlreadyThere(n); }
        ok = ok && seen.size() > 20;
        std::printf("random names: %s (%d different)\n", ok ? "passed" : "FAILED", seen.size());
        fails += ok ? 0 : 1;
    }
    {   /* SWTD Link: extras=1 once a step has a lock (D4WN then hands the playing back); a host's sample (hostSample)
           lands on the voice its note names, or on the selected one */
        proc.editCurrent([](hz::Pattern &p) { p.t[4] = hz::TrackSeq(); p.t[4].s[0].type = hz::TRIG_NOTE; }, "TEST");
        auto linkOf = [&] { juce::MemoryBlock mb; proc.getStateInformation(mb); auto x = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize()); return juce::ValueTree::fromXml(*x); };
        bool plain = true;
        for (int tr = 0; tr < hz::NTR; ++tr) for (auto &st : proc.current().t[tr].s) if (st.type != hz::TRIG_NONE && (st.cond != hz::C_NONE || st.micro || st.retrig || st.note != 127 || st.slide)) plain = false;
        const bool before = swtd::link::hasExtras(linkOf());
        proc.editCurrent([](hz::Pattern &p) { p.t[4].s[0].setLock(hz::TP_F_FRQ, 0.2f); }, "TEST");
        auto st = linkOf();
        const bool after = swtd::link::hasExtras(st) || swtd::link::hasDetails(st);   /* (a host that leads by the details plays the lock too) */
        auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("hzhost.wav");
        {
            juce::WavAudioFormat wav; juce::AudioBuffer<float> b(1, 2400);
            for (int i = 0; i < 2400; ++i) b.setSample(0, i, 0.5f * std::sin(i * 0.1f));
            std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
            std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), 48000.0, 1, 24, {}, 0)); os.release();
            w->writeFromAudioSampleBuffer(b, 0, 2400);
        }
        st.setProperty(swtd::link::sampleInProperty(st), swtd::link::sampleInValue(hz::TR_NOTE[6], f), nullptr);
        if (auto x = st.createXml()) { juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary(*x, mb); proc.setStateInformation(mb.getData(), (int)mb.getSize()); }
        const int slot = hz::choiceIndex(proc.value(hz::pidx(6, hz::TP_S_SMP)), hz::NSLOT);
        const bool landed = slot > 0 && proc.samplePath[slot] == f.getFullPathName();
        const bool ok = (plain ? !before : true) && after && landed && swtd::link::sampleInProperty(st) == "hostSample";
        std::printf("swtd link: %s (extras %d -> %d, host sample on LT: %d)\n", ok ? "passed" : "FAILED", (int)before, (int)after, (int)landed);
        fails += ok ? 0 : 1;
        f.deleteFile();
    }
    {   /* pattern copy: Ctrl+C / Ctrl+V and the tile drag share one clipboard; Ctrl+Z takes a paste back */
        const int a = 3, b = 9;
        proc.editPattern(a, [](hz::Pattern &p) { p = hz::Pattern(); p.t[2].s[5].type = hz::TRIG_NOTE; p.t[2].length = 12; }, "TEST");
        proc.editPattern(b, [](hz::Pattern &p) { p = hz::Pattern(); }, "TEST");
        proc.copyPatternToClip(a);
        const bool pasted = proc.pastePatternFromClip(b);
        const auto pb = proc.pattern(b);
        const bool same = pb.t[2].s[5].type == hz::TRIG_NOTE && pb.t[2].length == 12;
        const bool undone = proc.undo() && proc.pattern(b).t[2].s[5].type == hz::TRIG_NONE;
        const bool dragged = proc.copyPattern(a, b + 1) && proc.pattern(b + 1).t[2].s[5].type == hz::TRIG_NOTE;
        const bool ok = pasted && same && undone && dragged && HzProcessor::patName(17) == "B02";
        std::printf("pattern copy: %s (paste %d, undo %d, drag %d)\n", ok ? "passed" : "FAILED", (int)same, (int)undone, (int)dragged);
        fails += ok ? 0 : 1;
    }
    /* the state: out and back in, the same */
    {
        juce::MemoryBlock mb;
        proc.mutes.store(0b101u);   /* the mutes and solos travel with the project */
        proc.solos.store(0b1000u);
        proc.sliceAuto[3].store(1);  /* and a track's transient slicing, the multi map */
        proc.multiMap.store(true);
        proc.accentGhost.store(true); proc.rndSlew.store(true); proc.sceneMute[2].store(0b10010u);
        proc.cmpKey.store(0); proc.padScale.store(2); proc.padFold.store(false);
        { hz::PoolSound ps; ps.used = true; proc.setPoolSound(5, ps); proc.poolName[5] = "DUSTY KICK"; }
        proc.getStateInformation(mb);
        HzProcessor b;
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        const bool same = !b.patternEmpty(0) && std::fabs(b.value(hz::gidx(hz::G_TEMPO)) - proc.value(hz::gidx(hz::G_TEMPO))) < 1e-4f
                          && b.mutes.load() == 0b101u && b.solos.load() == 0b1000u
                          && b.sliceAuto[3].load() == 1 && b.sliceAuto[2].load() == 0 && b.multiMap.load()
                          && b.accentGhost.load() && b.rndSlew.load() && b.sceneMute[2].load() == 0b10010u && b.sceneMute[1].load() == 0u
                          && b.cmpKey.load() == 0 && b.padScale.load() == 2 && !b.padFold.load() && b.poolName[5] == "DUSTY KICK";
        proc.mutes.store(0);
        proc.solos.store(0);
        proc.sliceAuto[3].store(0);
        proc.multiMap.store(false);
        proc.accentGhost.store(false); proc.rndSlew.store(false); proc.sceneMute[2].store(0);
        proc.cmpKey.store(-1); proc.padScale.store(0); proc.padFold.store(true);
        std::printf("state round trip: %s\n", same ? "passed" : "FAILED");
        fails += same ? 0 : 1;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *pe = dynamic_cast<HzEditor *>(ed.get());
    std::printf("first size: %d x %d\n", ed->getWidth(), ed->getHeight());
    if (pe != nullptr) {
        auto ov = pe->getPanel().overlaps();
        for (auto &o : ov) std::printf("overlap: %s\n", o.toRawUTF8());
        std::printf("overlap check: %s (%d)\n", ov.empty() ? "passed" : "FAILED", (int)ov.size());
        fails += ov.empty() ? 0 : 1;
        pe->getPanel().poll();
        {   /* DRAG AND DROP (a file from the explorer, the finder or D4WN's sample browser): a WAV dropped on the
               HT pad becomes HT's sample; a text file is turned away */
            auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("hzdrop.wav");
            f.deleteFile();
            {
                juce::WavAudioFormat wav;
                juce::AudioBuffer<float> b(2, 4800);
                for (int i = 0; i < 4800; ++i) { b.setSample(0, i, 0.5f * std::sin(i * 0.07f)); b.setSample(1, i, 0.4f * std::sin(i * 0.05f)); }
                std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
                std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), 48000.0, 2, 24, {}, 0));
                os.release();
                w->writeFromAudioSampleBuffer(b, 0, 4800);
            }
            auto txt = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("hzdrop.txt");
            txt.replaceWithText("no sound");
            auto &pn = pe->getPanel();
            const auto c = pn.padBounds(7).getCentre();
            const bool wants = pn.isInterestedInFileDrag({ f.getFullPathName() });
            pn.filesDropped({ f.getFullPathName() }, c.x, c.y);
            const int slot = hz::choiceIndex(proc.value(hz::pidx(7, hz::TP_S_SMP)), hz::NSLOT);
            const bool landed = slot > 0 && proc.samplePath[slot] == f.getFullPathName();
            const float before = proc.value(hz::pidx(2, hz::TP_S_SMP));
            pn.filesDropped({ txt.getFullPathName() }, pn.padBounds(2).getCentre().x, pn.padBounds(2).getCentre().y);
            const bool refused = proc.value(hz::pidx(2, hz::TP_S_SMP)) == before;
            const bool ok = wants && landed && refused;
            std::printf("drag and drop: %s (on HT: slot %d)\n", ok ? "passed" : "FAILED", slot);
            fails += ok ? 0 : 1;
            f.deleteFile(); txt.deleteFile();
        }
    }
    ed->setSize((int)std::lround(hzui::Panel::W * scale), (int)std::lround((hzui::Panel::H + hzui::Bar::H) * scale));
    {   /* DAW MODE (D4WN plays the pattern): the own sequencer is quiet, the running light follows the host */
        struct Head : juce::AudioPlayHead
        {
            double ppq = 0.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p; p.setIsPlaying(true); p.setBpm(120.0); p.setPpqPosition(ppq); return p;
            }
        } head;
        head.ppq = 1.30;   /* beat 1.3 = the 6th 16th: step 6 */
        proc.dawMode.store(true);
        proc.setPlayHead(&head);
        proc.processBlock(buf, midi);
        const int st = proc.stepNow[0].load();
        const bool ok = proc.showsPlay() && st == 5 && !proc.playing();
        std::printf("DAW mode running light: %s (step %d)\n", ok ? "passed" : "FAILED", st + 1);
        fails += ok ? 0 : 1;
        /* the host sends what it plays (SWTD Link host steps): CP on 5 and 13, the own pattern follows */
        {
            std::vector<int> st(16, 0);
            st[4] = 100; st[12] = 90;
            juce::MidiBuffer hm;
            hm.addEvent(swtd::link::hostSteps(hz::TR_NOTE[3], st), 0);
            proc.processBlock(buf, hm);
            const auto pt = proc.pattern(proc.curPat.load());
            const auto &cp = pt.t[3];
            const bool ok2 = cp.length == 16 && cp.s[4].type == hz::TRIG_NOTE && cp.s[12].type == hz::TRIG_NOTE && cp.s[12].vel == 90
                          && cp.s[0].type != hz::TRIG_NOTE;
            std::printf("host steps: %s\n", ok2 ? "passed" : "FAILED");
            fails += ok2 ? 0 : 1;
        }
        proc.setPlayHead(nullptr);
        proc.dawMode.store(false);
        proc.processBlock(buf, midi);
    }
    /* the picture shows it playing: the running light on the step keys (PANEL view) */
    proc.setInternalPlay(true);
    for (int i = 0; i < 37; ++i) proc.processBlock(buf, midi);
    if (pe != nullptr) {
        pe->getPanel().poll();
        const int now = proc.stepNow[0].load();
        std::printf("running light: %s (step %d)\n", proc.playing() && now >= 0 ? "passed" : "FAILED", now + 1);
        fails += proc.playing() && now >= 0 ? 0 : 1;
    }
    juce::Image img(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
    {
        juce::Graphics g(img);
        ed->paintEntireComponent(g, true);
    }
    if (argc > 7) {
        const auto r = juce::Rectangle<int>(std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7]));
        img = img.getClippedImage(r.getIntersection(img.getBounds()));
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    std::printf("closed: passed\n");
    return fails == 0 ? 0 : 1;
}
