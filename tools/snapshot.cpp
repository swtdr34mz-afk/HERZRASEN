/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* A picture of the editor without a window, and the checks a human would make looking at it: no control overlaps
 * another, the window's first size is sane, the panel survives being opened and closed, the state comes back.
 *   HerzrasenShot out.png [scale] [preset] [crop x y w h] */
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SwtdLink.h"
#include <cstdio>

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

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    const int preset = argc > 3 ? std::atoi(argv[3]) : 1;
    int fails = playbackTest();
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
        const bool after = swtd::link::hasExtras(st);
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
