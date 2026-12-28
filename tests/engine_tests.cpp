/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* HERZRASEN's engine tests, without JUCE: every machine on every track that may run it, at three rates; the shared
 * voices; the envelopes; the sequencer (steps, length, speed, micro timing, retrigs, every trig condition, parameter
 * locks, trigless locks); the LFO; the hearing safety; no work when nothing plays. */
#include "Engine.h"
#include "Song.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace hz;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++fails; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Out { std::vector<float> l, r; float peak = 0; bool finite = true; };
static Out run(Engine &e, float sr, float sec, Transport tr = {})
{
    Out o;
    const int n = (int)(sr * sec), B = 256;
    o.l.resize((size_t)n); o.r.resize((size_t)n);
    for (int i = 0; i < n; i += B) {
        const int m = std::min(B, n - i);
        e.process(o.l.data() + i, o.r.data() + i, m, tr);
        if (tr.playing) tr.ppq += m * tr.bpm / 60.0 / sr;
    }
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(o.l[(size_t)i]) || !std::isfinite(o.r[(size_t)i])) o.finite = false;
        o.peak = std::max(o.peak, std::max(std::fabs(o.l[(size_t)i]), std::fabs(o.r[(size_t)i])));
    }
    return o;
}
static float rms(const Out &o, float sr, float a, float b)
{
    double s = 0; int n = 0;
    for (int i = (int)(a * sr); i < (int)(b * sr) && i < (int)o.l.size(); ++i, ++n) s += o.l[(size_t)i] * o.l[(size_t)i];
    return n ? (float)std::sqrt(s / n) : 0.0f;
}
/* the hits in a stretch: onsets above a threshold after silence */
static int onsets(const Out &o, float sr, float thr = 0.02f)
{
    /* 1 ms peaks; a hit: above thr, after 8 ms below a third of it */
    const int w = (int)(sr * 0.001f);
    int c = 0, below = 99;
    bool in = false;
    for (size_t i = 0; i + (size_t)w <= o.l.size(); i += (size_t)w) {
        float pk = 0;
        for (int j = 0; j < w; ++j) pk = std::max(pk, std::fabs(o.l[i + (size_t)j]));
        if (pk > thr && !in) { ++c; in = true; }
        below = pk < thr * 0.33f ? below + 1 : 0;
        if (below >= 8) in = false;
    }
    return c;
}
static std::unique_ptr<Engine> fresh(float sr)
{
    auto e = std::make_unique<Engine>();
    e->prepare(sr);
    return e;
}
/* a short sound on a track for the sequencer tests */
static void shortKit(Engine &e)
{
    for (int t = 0; t < NTR; ++t) e.setParam(pidx(t, TP_A_HLD), 0.0f), e.setParam(pidx(t, TP_A_DEC), 0.2f);
}

int main()
{
    {   /* PAGE LOOP: only the looped page plays; past the track's length it is ignored */
        auto e = std::make_unique<Engine>();
        e->pat.t[T_BD].length = 32;
        bool inPage = true;
        e->loopPage = 1;
        for (long k = 0; k < 40; ++k) { const int i = e->stepIndex(T_BD, k); inPage = inPage && i >= 16 && i < 32; }
        CHECK(inPage && e->stepIndex(T_BD, 3) == 19, "page loop: steps 17-32 only");
        e->loopPage = 3;
        CHECK(e->stepIndex(T_BD, 35) == 3, "page loop: a page past the length plays the track as usual");
        e->loopPage = -1;
        CHECK(e->stepIndex(T_BD, 35) == 3 && e->stepIndex(T_BD, 20) == 20, "page loop off: all steps");
    }
    {   /* TRANSIENT slicing: four hits in a quiet second are found where they are; the slices sit on them */
        SampleData sd;
        sd.rate = 48000.0f;
        sd.d.assign(48000, 0.0f);
        uint32_t r = 1;
        for (auto &x : sd.d) { r = r * 1664525u + 1013904223u; x = 0.001f * ((float)(r >> 9) / 4194304.0f - 1.0f); }
        const int at[4] = { 4800, 16800, 28800, 40800 };
        for (int h : at)
            for (int k = 0; k < 6000; ++k) sd.d[(size_t)(h + k)] += 0.8f * std::exp(-k / 900.0f) * std::sin(k * 0.3f);
        findOnsets(sd);
        CHECK(sd.onsets.size() == 5, "transient: start + 4 hits (%d)", (int)sd.onsets.size());
        for (int i = 0; i < 4 && i + 1 < (int)sd.onsets.size(); ++i) {
            const float pos = sd.onsets[(size_t)i + 1] * 47999.0f;
            CHECK(pos <= at[i] + 2 && pos >= at[i] - 200, "transient: hit %d at %d (found %.0f)", i, at[i], pos);
        }
        float a = 0.0f, b = 1.0f;
        sliceBounds(&sd, true, 3, 2, a, b);
        CHECK(std::fabs(a - sd.onsets[2]) < 1e-6f && std::fabs(b - sd.onsets[3]) < 1e-6f, "transient: SLI 3 plays from hit 2 to hit 3");
        sliceBounds(&sd, true, 3, 6, a, b);   /* 8 asked, 5 there: wraps */
        CHECK(std::fabs(a - sd.onsets[1]) < 1e-6f, "transient: SLI past the last hit wraps");
        sliceBounds(&sd, true, 3, 4, a, b);
        CHECK(std::fabs(b - 1.0f) < 1e-6f, "transient: the last slice runs to the end");
        sliceBounds(&sd, false, 2, 1, a, b);
        CHECK(std::fabs(a - 0.25f) < 1e-6f && std::fabs(b - 0.5f) < 1e-6f, "grid: SLC 4, SLI 2 = 1/4..1/2");
        SampleData quiet; quiet.rate = 48000.0f; quiet.d.assign(24000, 0.0f);
        for (auto &x : quiet.d) { r = r * 1664525u + 1013904223u; x = 0.3f * ((float)(r >> 9) / 4194304.0f - 1.0f); }
        findOnsets(quiet);
        CHECK(quiet.onsets.size() == 1, "transient: steady noise has no hits (%d)", (int)quiet.onsets.size());
        float qa = 0.0f, qb = 1.0f;
        sliceBounds(&quiet, true, 2, 1, qa, qb);
        CHECK(std::fabs(qa - 0.25f) < 1e-6f, "transient: no hits found -> back to the grid");
    }
    {   /* SONG MODE: rows in turn with their repeats, from the top again; picks become rows; saved and read back */
        Song sg = Song::fromPicks({ 3, 3, 5, 7, 7, 7 });
        CHECK(sg.rows.size() == 3 && sg.rows[0].reps == 2 && sg.rows[2].reps == 3, "song: picks -> rows");
        std::vector<int> played { sg.first() };
        for (int k = 0; k < 7; ++k) played.push_back(sg.advance());
        CHECK((played == std::vector<int>{ 3, 3, 5, 7, 7, 7, 3, 3 }), "song: order with repeats, then from the top");
        Song back = Song::parse(sg.toString(), 128);
        CHECK(back.toString() == "3:2,5:1,7:3", "song: saved and read back (%s)", back.toString().c_str());
        CHECK(Song::parse("999:0,x", 128).rows.size() == 2 && Song::parse("999:0", 128).rows[0].pat == 127, "song: bad text stays in range");
        Song wl = Song::parse("3:2:8,5:1", 128);
        CHECK(wl.rows.size() == 2 && wl.rows[0].len == 8 && wl.rows[1].len == 0 && wl.toString() == "3:2:8,5:1", "song: a row's length saved and read (%s)", wl.toString().c_str());
        Song none; CHECK(none.advance() == -1 && none.first() == -1, "song: empty song plays nothing");
        Song ed = Song::fromPicks({ 3, 3, 5, 7 });          /* 3:2, 5:1, 7:1 */
        ed.edit(0, Song::E_MORE, 0); ed.edit(1, Song::E_LESS, 0); ed.edit(2, Song::E_UP, 0); ed.edit(0, Song::E_INSERT, 9);
        CHECK(ed.toString() == "9:1,3:3,7:1,5:1", "song edit: more, less (stays 1), up, insert (%s)", ed.toString().c_str());
        ed.edit(3, Song::E_DOWN, 0); ed.edit(1, Song::E_REPLACE, 11); ed.edit(0, Song::E_DELETE, 0);
        CHECK(ed.toString() == "11:3,7:1,5:1" && !ed.edit(5, Song::E_DELETE, 0), "song edit: down at the end, replace, delete, out of range (%s)", ed.toString().c_str());
    }

    /* every machine, every track that may run it, three rates: it sounds, stays finite, under -3 dBFS, dies away */
    for (float sr : {44100.0f, 48000.0f, 96000.0f}) {
        for (int t = 0; t < NTR; ++t)
            for (int m : machinesFor(t)) {
                if (m == M_DISABLE) continue;
                auto e = fresh(sr);
                e->setMachine(t, m);
                e->hit(t, 1.0f);
                const Out o = run(*e, sr, 3.0f);
                CHECK(o.finite, "%s on %s at %.0f: not finite", MACH_NAME[m], TR_SHORT[t], sr);
                CHECK(o.peak > 0.02f, "%s on %s at %.0f: silent (%.4f)", MACH_NAME[m], TR_SHORT[t], sr, o.peak);
                CHECK(o.peak <= 0.709f, "%s on %s at %.0f: too loud (%.3f)", MACH_NAME[m], TR_SHORT[t], sr, o.peak);
                if (m != M_UT_IMPULSE)
                    CHECK(rms(o, sr, 2.8f, 3.0f) < rms(o, sr, 0.0f, 0.2f) * 0.5f, "%s on %s: doesn't fade", MACH_NAME[m], TR_SHORT[t]);
            }
    }
    const float SR = 48000.0f;
    /* nothing plays: no voice runs after the sound is gone */
    {
        auto e = fresh(SR);
        for (int t = 0; t < NTR; ++t) e->hit(t, 1.0f);
        run(*e, SR, 6.0f);
        int act = 0;
        for (int v = 0; v < NTR; ++v) act += e->voiceAt(v).active ? 1 : 0;
        CHECK(act == 0, "%d voices still running after the sounds died", act);
    }
    /* a shared voice: OH cuts CH (and plays) */
    {
        auto e = fresh(SR);
        e->hit(T_CH, 1.0f);
        run(*e, SR, 0.005f);
        e->hit(T_OH, 1.0f);
        CHECK(e->voiceAt(TR_VOICE[T_OH]).track == T_OH, "OH didn't take the shared voice");
        CHECK(TR_VOICE[T_CH] == TR_VOICE[T_OH] && TR_VOICE[T_RS] == TR_VOICE[T_CP] && TR_VOICE[T_BD] != TR_VOICE[T_SD], "voice map");
    }
    /* long envelopes really last: machine decay and amp decay at the top, the kick still sounds after a second */
    {
        auto e = fresh(SR);
        e->setParam(pidx(T_BD, TP_SRC3), 1.0f);
        e->hit(T_BD, 1.0f);
        const Out o = run(*e, SR, 1.5f);
        CHECK(rms(o, SR, 1.0f, 1.2f) > 0.01f, "an endless BD decay stopped (%.4f)", rms(o, SR, 1.0f, 1.2f));
    }
    /* the amp envelope: a short hold and decay shortens the sound */
    {
        auto a = fresh(SR), b = fresh(SR);
        b->setParam(pidx(T_SD, TP_A_HLD), 0.0f); b->setParam(pidx(T_SD, TP_A_DEC), 0.15f);
        a->hit(T_SD, 1.0f); b->hit(T_SD, 1.0f);
        const Out oa = run(*a, SR, 0.4f), ob = run(*b, SR, 0.4f);
        CHECK(rms(ob, SR, 0.1f, 0.3f) < rms(oa, SR, 0.1f, 0.3f) * 0.5f, "the amp decay doesn't shorten the snare");
    }
    /* the sample layer: a built-in sample plays on a disabled machine */
    {
        auto e = fresh(SR);
        e->setMachine(T_CP, M_DISABLE);
        e->setParam(pidx(T_CP, TP_S_SMP), choiceValue(3, NSLOT));
        e->hit(T_CP, 1.0f);
        const Out o = run(*e, SR, 0.3f);
        CHECK(o.peak > 0.05f && o.finite, "the sample layer is silent (%.4f)", o.peak);
    }
    /* every filter type sounds and stays finite with the resonance up */
    for (int f = 0; f < NFILT; ++f) {
        auto e = fresh(SR);
        e->setParam(pidx(T_SD, TP_F_TYP), choiceValue(f, NFILT));
        e->setParam(pidx(T_SD, TP_F_FRQ), 0.6f);
        e->setParam(pidx(T_SD, TP_F_RES), 1.0f);
        e->setParam(pidx(T_SD, TP_F_ENV), 1.0f);
        e->hit(T_SD, 1.0f);
        const Out o = run(*e, SR, 0.5f);
        CHECK(o.finite && o.peak > 0.005f && o.peak <= 0.709f, "filter %s: %.4f", FILT_NAME[f], o.peak);
    }
    /* the sequencer: four trigs in a bar, four hits */
    Transport tr{true, 0.0, 120.0};
    {
        auto e = fresh(SR);
        shortKit(*e);
        for (int s : {0, 4, 8, 12}) e->pat.t[T_BD].s[s].type = TRIG_NOTE;
        const Out o = run(*e, SR, 1.99f, tr);
        CHECK(onsets(o, SR) == 4, "four trigs, %d hits", onsets(o, SR));
    }
    /* ACCENT GHOST: an accent trig plays louder normally, softer as a ghost note */
    {
        auto level = [&](bool ghost) {
            auto e = fresh(SR);
            shortKit(*e);
            e->pat.t[T_BD].s[0].type = TRIG_NOTE;
            e->pat.t[T_BD].s[0].accent = 1;
            e->accentGhost = ghost;
            const Out o = run(*e, SR, 0.4f, tr);
            return rms(o, SR, 0.0f, 0.15f);
        };
        auto plain = [&] {
            auto e = fresh(SR);
            shortKit(*e);
            e->pat.t[T_BD].s[0].type = TRIG_NOTE;
            const Out o = run(*e, SR, 0.4f, tr);
            return rms(o, SR, 0.0f, 0.15f);
        };
        const float a = level(false), g = level(true), p0 = plain();
        CHECK(a > p0 && g < p0 && g > 0.01f, "accent %.3f > plain %.3f > ghost %.3f", a, p0, g);
    }
    /* COMPRESSOR KEY: keyed by a silent track it does not squash; keyed by the playing kick it does */
    {
        auto level = [&](int key) {
            auto e = fresh(SR);
            shortKit(*e);
            for (int s : {0, 4, 8, 12}) e->pat.t[T_BD].s[s].type = TRIG_NOTE;
            e->setParam(gidx(G_CMP_THR), 0.0f); e->setParam(gidx(G_CMP_MIX), 1.0f); e->setParam(gidx(G_CMP_RAT), 1.0f);
            e->setParam(gidx(G_CMP_MUP), 0.0f);
            e->cmpKey = key;
            const Out o = run(*e, SR, 1.0f, tr);
            return rms(o, SR, 0.0f, 1.0f);
        };
        const float mix = level(-1), kick = level(T_BD), silent = level(T_SD);
        CHECK(silent > mix * 1.5f && std::fabs(kick - mix) < 0.25f * mix, "comp key: mix %.4f, kick %.4f, silent key %.4f", mix, kick, silent);
    }
    /* LFO -> MICRO TIMING: trigs move, none lost or doubled (a fast random LFO, full depth) */
    {
        auto e = fresh(SR);
        shortKit(*e);
        for (int s : {0, 4, 8, 12}) e->pat.t[T_BD].s[s].type = TRIG_NOTE;
        e->setParam(pidx(T_BD, TP_L_WAV), choiceValue(W_RND, NWAV));
        e->setParam(pidx(T_BD, TP_L_SPD), 1.0f); e->setParam(pidx(T_BD, TP_L_DEP), 1.0f);
        e->lfoMicro[T_BD] = 1;
        const Out o = run(*e, SR, 1.9f, tr);
        CHECK(onsets(o, SR) == 4, "lfo micro: four trigs, %d hits", onsets(o, SR));
    }
    /* STEREO SAMPLES: a sample with a side plays wide (left and right differ); a mono one plays centred */
    {
        auto play = [&](bool stereo) {
            auto e = fresh(SR);
            shortKit(*e);
            static SampleData sd;
            sd = SampleData(); sd.rate = SR; sd.d.assign(9600, 0.0f);
            for (int i = 0; i < 9600; ++i) sd.d[(size_t)i] = 0.4f * std::sin(i * 0.05f) * std::exp(-i / 3000.0f);
            if (stereo) { sd.side.assign(9600, 0.0f); for (int i = 0; i < 9600; ++i) sd.side[(size_t)i] = 0.3f * std::sin(i * 0.031f) * std::exp(-i / 3000.0f); }
            e->slot[NSLOT - 1].store(&sd);
            e->setParam(pidx(T_SD, TP_S_SMP), choiceValue(NSLOT - 1, NSLOT));
            e->setParam(pidx(T_SD, TP_S_LEV), 1.0f);
            e->setParam(pidx(T_SD, TP_A_PAN), 0.5f);
            e->pat.t[T_SD].s[0].type = TRIG_NOTE;
            const Out o = run(*e, SR, 0.3f, tr);
            double diff = 0; for (size_t i = 0; i < o.l.size(); ++i) diff += std::fabs(o.l[i] - o.r[i]);
            return (float)(diff / (double)o.l.size());
        };
        const float st = play(true), mo = play(false);
        CHECK(st > 0.002f && mo < 0.0005f, "stereo sample: L-R %.5f, mono %.5f", st, mo);
    }
    /* MIDI TRACKS: MIDI only - four notes out on its channel and note, no sound; BOTH - notes and sound */
    {
        auto e = fresh(SR);
        shortKit(*e);
        for (int s : {0, 4, 8, 12}) e->pat.t[T_BD].s[s].type = TRIG_NOTE;
        e->midiMode[T_BD] = Engine::MIDI_ONLY; e->midiCh[T_BD] = 3; e->midiNote[T_BD] = 48;
        Out o; o.l.assign((size_t)(SR * 1.99f), 0.0f); o.r = o.l;
        int notes = 0, okNote = 0, okPos = 0; float peak = 0.0f;
        Transport t2 = tr;
        for (int i = 0; i < (int)o.l.size(); i += 256) {
            const int m = std::min(256, (int)o.l.size() - i);
            e->process(o.l.data() + i, o.r.data() + i, m, t2);
            t2.ppq += m * t2.bpm / 60.0 / SR;
            for (int k = 0; k < e->nMidiOut; ++k) {
                ++notes;
                okNote += e->midiOut[k].ch == 3 && e->midiOut[k].note == 48 && e->midiOut[k].vel > 0;
                okPos += e->midiOut[k].pos >= 0 && e->midiOut[k].pos < m;
            }
            e->nMidiOut = 0;
            for (int j = i; j < i + m; ++j) peak = std::max(peak, std::fabs(o.l[(size_t)j]));
        }
        CHECK(notes == 4 && okNote == 4 && okPos == 4, "MIDI track: %d notes (%d right, %d in the block)", notes, okNote, okPos);
        CHECK(peak < 1.0e-4f, "MIDI only: no sound (%.5f)", peak);
        auto b = fresh(SR);
        shortKit(*b);
        for (int s : {0, 4, 8, 12}) b->pat.t[T_BD].s[s].type = TRIG_NOTE;
        b->midiMode[T_BD] = Engine::MIDI_BOTH;
        const Out ob = run(*b, SR, 1.99f, tr);
        CHECK(b->nMidiOut == 4 && onsets(ob, SR) == 4, "MIDI + sound: %d notes, %d hits", b->nMidiOut, onsets(ob, SR));
    }
    /* the track's length: 3 steps, one trig - in 16 steps it plays 6 times (0, 3, 6, 9, 12, 15) */
    {
        auto e = fresh(SR);
        shortKit(*e);
        e->pat.t[T_CB].length = 3;
        e->pat.t[T_CB].s[0].type = TRIG_NOTE;
        const Out o = run(*e, SR, 1.999f, tr);
        CHECK(onsets(o, SR) == 6, "length 3: %d hits", onsets(o, SR));
    }
    /* the track's speed: 2x plays a 16-step bar twice */
    {
        auto e = fresh(SR);
        shortKit(*e);
        e->pat.t[T_BD].speed = 6;
        e->pat.t[T_BD].s[0].type = TRIG_NOTE;
        const Out o = run(*e, SR, 1.999f, tr);
        CHECK(onsets(o, SR) == 2, "speed 2x: %d hits", onsets(o, SR));
    }
    /* micro timing: +12/24 moves the hit half a step later */
    {
        auto e = fresh(SR);
        shortKit(*e);
        e->pat.t[T_BD].s[4].type = TRIG_NOTE;
        e->pat.t[T_BD].s[4].micro = 12;
        const Out o = run(*e, SR, 0.8f, tr);
        int first = -1;
        for (size_t i = 0; i < o.l.size(); ++i) if (std::fabs(o.l[i]) > 0.01f) { first = (int)i; break; }
        const int want = (int)((4.5 * 0.125) * SR);
        CHECK(std::abs(first - want) < 100, "micro timing: hit at %d, want %d", first, want);
    }
    /* retrigs: 1/32 over one step = 2 hits per step */
    {
        auto e = fresh(SR);
        shortKit(*e);
        e->setParam(pidx(T_RS, TP_A_DEC), 0.05f);
        Step &s = e->pat.t[T_RS].s[0];
        s.type = TRIG_NOTE; s.retrig = 1; s.rtrRate = 12; s.rtrLen = 8;   /* 32 per whole note, two steps */
        const Out o = run(*e, SR, 1.999f, tr);
        CHECK(onsets(o, SR, 0.01f) == 4, "retrig 1/32 over two steps: %d hits", onsets(o, SR, 0.01f));
    }
    /* trig conditions over eight loops of a one-step track */
    auto condCount = [&](uint8_t c, uint8_t a, uint8_t b, bool fill) {
        auto e = fresh(SR);
        shortKit(*e);
        e->fill.store(fill);
        for (int t : {T_BD, T_SD}) e->pat.t[t].length = 4;
        Step &s = e->pat.t[T_SD].s[0];
        s.type = TRIG_NOTE; s.cond = c; s.condA = a; s.condB = b;
        e->muteMask.store(1u << T_BD);
        const Out o = run(*e, SR, 3.999f, tr);   /* 4 s at 120 BPM = 32 steps = 8 loops of 4 */
        return onsets(o, SR);
    };
    /* A:B while the DAW loops (the song position jumps back every pass): the passes still count */
    {
        auto e = fresh(SR);
        shortKit(*e);
        for (int t : {T_BD, T_SD}) e->pat.t[t].length = 4;
        Step &s = e->pat.t[T_SD].s[0];
        s.type = TRIG_NOTE; s.cond = C_AB; s.condA = 2; s.condB = 2;
        e->muteMask.store(1u << T_BD);
        Out o; const int n = (int)(SR * 3.999f), B = 256;
        o.l.resize((size_t)n); o.r.resize((size_t)n);
        Transport lt = tr; lt.playing = true; lt.ppq = 0.0;
        for (int i = 0; i < n; i += B) {
            const int m = std::min(B, n - i);
            e->process(o.l.data() + i, o.r.data() + i, m, lt);
            lt.ppq += m * lt.bpm / 60.0 / SR;
            if (lt.ppq >= 1.0) lt.ppq -= 1.0;   /* a one-beat DAW loop = one pass of the 4-step track */
        }
        CHECK(onsets(o, SR) == 4, "2:2 in a DAW loop: %d", onsets(o, SR));
    }
    CHECK(condCount(C_NONE, 0, 0, false) == 8, "no condition: %d", condCount(C_NONE, 0, 0, false));
    CHECK(condCount(C_AB, 1, 2, false) == 4, "1:2: %d", condCount(C_AB, 1, 2, false));
    CHECK(condCount(C_AB, 3, 4, false) == 2, "3:4: %d", condCount(C_AB, 3, 4, false));
    CHECK(condCount(C_1ST, 0, 0, false) == 1, "1ST: %d", condCount(C_1ST, 0, 0, false));
    CHECK(condCount(C_N1ST, 0, 0, false) == 7, "not 1ST: %d", condCount(C_N1ST, 0, 0, false));
    CHECK(condCount(C_FILL, 0, 0, true) == 8 && condCount(C_FILL, 0, 0, false) == 0, "FILL");
    CHECK(condCount(C_NFILL, 0, 0, true) == 0 && condCount(C_NFILL, 0, 0, false) == 8, "not FILL");
    {
        int tot = 0;
        for (int i = 0; i < 10; ++i) tot += condCount(C_PCT, 10, 0, false);   /* 50 % */
        CHECK(tot > 20 && tot < 60, "50 %%: %d of 80", tot);
    }
    /* PRE: step 2 (1:2) then step 0 of the next loop with PRE follows it */
    {
        auto e = fresh(SR);
        shortKit(*e);
        TrackSeq &ts = e->pat.t[T_SD];
        ts.length = 4;
        ts.s[0].type = TRIG_NOTE; ts.s[0].cond = C_PRE;
        ts.s[2].type = TRIG_NOTE; ts.s[2].cond = C_AB; ts.s[2].condA = 1; ts.s[2].condB = 2;
        const Out o = run(*e, SR, 3.999f, tr);
        /* step 2 plays in loops 0, 2, 4, 6 (4 hits); PRE on step 0 follows the loop before: loops 1, 3, 5, 7 (4 hits) */
        CHECK(onsets(o, SR) == 8, "PRE: %d hits", onsets(o, SR));
    }
    /* a parameter lock: the step with TUN locked up sounds higher than the plain one */
    {
        auto e = fresh(SR);
        e->setMachine(T_SD, M_SY_DUAL_VCO);
        e->setParam(pidx(T_SD, TP_A_HLD), 0.0f); e->setParam(pidx(T_SD, TP_A_DEC), 0.3f);
        TrackSeq &ts = e->pat.t[T_SD];
        ts.s[0].type = TRIG_NOTE;
        ts.s[4].type = TRIG_NOTE; ts.s[4].setLock(TP_SRC0, 0.75f);
        const Out o = run(*e, SR, 1.0f, tr);
        auto zc = [&](float a0) { int c = 0; for (int i = (int)(a0 * SR); i < (int)((a0 + 0.04f) * SR); ++i) c += (o.l[(size_t)i] > 0) != (o.l[(size_t)i - 1] > 0); return c; };
        CHECK(zc(0.505f) > zc(0.005f) * 1.6f, "the TUN lock: %d vs %d crossings", zc(0.505f), zc(0.005f));
    }
    /* a trigless lock: the playing sound changes (VOL to zero), nothing new starts */
    {
        auto e = fresh(SR);
        e->setMachine(T_SD, M_SY_DUAL_VCO);
        e->setParam(pidx(T_SD, TP_SRC2), 1.0f); e->setParam(pidx(T_SD, TP_SRC3), 1.0f);
        TrackSeq &ts = e->pat.t[T_SD];
        ts.s[0].type = TRIG_NOTE;
        ts.s[4].type = TRIG_LOCK; ts.s[4].setLock(TP_A_VOL, 0.0f);
        const Out o = run(*e, SR, 0.9f, tr);
        CHECK(rms(o, SR, 0.3f, 0.45f) > 0.01f && rms(o, SR, 0.55f, 0.85f) < 0.002f, "trigless lock: %.4f / %.4f",
              rms(o, SR, 0.3f, 0.45f), rms(o, SR, 0.55f, 0.85f));
    }
    /* the LFO: a square on VOL makes the endless tone pump */
    {
        auto e = fresh(SR);
        e->setMachine(T_SD, M_SY_DUAL_VCO);
        e->setParam(pidx(T_SD, TP_SRC2), 1.0f); e->setParam(pidx(T_SD, TP_SRC3), 1.0f);
        e->setParam(pidx(T_SD, TP_L_DST), choiceValue(1 + TP_A_VOL, NLFODST + 1));
        e->setParam(pidx(T_SD, TP_L_WAV), choiceValue(W_SQR, NWAV));
        e->setParam(pidx(T_SD, TP_L_DEP), 0.0f);
        e->hit(T_SD, 1.0f);
        const Out o = run(*e, SR, 2.0f);
        float lo = 1, hi = 0;
        for (float a0 = 0.2f; a0 < 1.9f; a0 += 0.05f) { const float r = rms(o, SR, a0, a0 + 0.03f); lo = std::min(lo, r); hi = std::max(hi, r); }
        CHECK(hi > 0.02f && lo < hi * 0.2f, "the LFO doesn't move VOL: %.4f..%.4f", lo, hi);
    }
    /* beyond the original: SPLIT voices - CH keeps ringing under OH */
    {
        auto e = fresh(SR);
        e->setParam(gidx(G_VOICES), 1.0f);
        e->setParam(pidx(T_CH, TP_SRC1), 0.9f);
        e->hit(T_CH, 1.0f);
        run(*e, SR, 0.01f);
        e->hit(T_OH, 1.0f);
        CHECK(e->voiceAt(T_CH).active && e->voiceAt(T_OH).active && e->voiceAt(T_CH).track == T_CH, "SPLIT: CH was cut by OH");
    }
    /* LFO 2 on another track: SD's LFO 2 pumps the CB's volume */
    {
        auto e = fresh(SR);
        e->setMachine(T_CB, M_CB_CLASSIC);
        e->setParam(pidx(T_CB, TP_SRC1), 1.0f);
        e->setParam(pidx(T_SD, TP_M_DST), choiceValue(1 + TP_A_VOL, NLFO2DST + 1));
        e->setParam(pidx(T_SD, TP_M_TRK), choiceValue(1 + T_CB, NTR + 1));
        e->setParam(pidx(T_SD, TP_M_WAV), choiceValue(W_SQR, NWAV));
        e->setParam(pidx(T_SD, TP_M_SPD), 0.9f);
        e->setParam(pidx(T_SD, TP_M_DEP), 0.0f);
        e->hit(T_CB, 1.0f);
        const Out o = run(*e, SR, 1.5f);
        float lo = 1, hi = 0;
        for (float a0 = 0.1f; a0 < 1.4f; a0 += 0.02f) { const float r = rms(o, SR, a0, a0 + 0.015f); lo = std::min(lo, r); hi = std::max(hi, r); }
        CHECK(hi > 0.005f && lo < hi * 0.2f, "LFO 2 across tracks: %.4f..%.4f", lo, hi);
    }
    /* the base-width HP takes the kick's low end away */
    {
        auto a = fresh(SR), b = fresh(SR);
        b->setParam(pidx(T_BD, TP_X_BWH), 0.55f);   /* ~900 Hz */
        a->hit(T_BD, 1.0f); b->hit(T_BD, 1.0f);
        const Out oa = run(*a, SR, 0.3f), ob = run(*b, SR, 0.3f);
        CHECK(rms(ob, SR, 0.0f, 0.3f) < rms(oa, SR, 0.0f, 0.3f) * 0.3f, "base-width HP: %.4f vs %.4f", rms(ob, SR, 0, 0.3f), rms(oa, SR, 0, 0.3f));
    }
    /* two samples on one track, with the sample-rate reduction: both sound, all finite */
    {
        auto e = fresh(SR);
        e->setMachine(T_CY, M_DISABLE);
        e->setParam(pidx(T_CY, TP_S_SMP), choiceValue(7, NSLOT));
        e->setParam(pidx(T_CY, TP_X_SMP), choiceValue(15, NSLOT));
        e->setParam(pidx(T_CY, TP_X_SRR), 0.6f);
        e->hit(T_CY, 1.0f);
        const Out o = run(*e, SR, 1.0f);
        CHECK(o.finite && rms(o, SR, 0.6f, 0.9f) > 0.003f, "two samples: %.4f", rms(o, SR, 0.6f, 0.9f));
    }
    /* the euclidean generator: 5 in 16, rotated, length 16 */
    {
        TrackSeq ts;
        euclid(ts, 5, 13, 2);
        int c = 0;
        for (int i = 0; i < 13; ++i) c += ts.s[i].type == TRIG_NOTE;
        CHECK(c == 5 && ts.length == 13, "euclid 5/13: %d trigs, length %d", c, ts.length);
    }
    /* >= 3: the trig comes in from the third loop on (6 of 8 loops) */
    CHECK(condCount(C_GE, 3, 0, false) == 6, ">=3: %d", condCount(C_GE, 3, 0, false));
    CHECK(condCount(C_LT, 3, 0, false) == 2, "<3: %d", condCount(C_LT, 3, 0, false));
    /* a sound lock: the step plays a pool sound (a cowbell machine on the BD track's step) */
    {
        auto e = fresh(SR);
        shortKit(*e);
        PoolSound ps = e->soundOf(T_SD, nullptr);
        ps.mach = M_SY_DUAL_VCO;
        for (int k = 0; k < 8; ++k) ps.v[TP_SRC0 + k] = MACH_DEF[M_SY_DUAL_VCO][k];
        e->pool[3] = ps;
        Step &st = e->pat.t[T_SD].s[0];
        st.type = TRIG_NOTE; st.sound = 3;
        run(*e, SR, 0.02f, tr);
        CHECK(e->voiceAt(TR_VOICE[T_SD]).mach == M_SY_DUAL_VCO, "sound lock: machine %d", e->voiceAt(TR_VOICE[T_SD]).mach);
    }
    /* slicing: 4 slices, slice 3 - the sample starts three quarters in */
    {
        auto e = fresh(SR);
        e->setMachine(T_CY, M_DISABLE);
        e->setParam(pidx(T_CY, TP_S_SMP), choiceValue(15, NSLOT));
        e->setParam(pidx(T_CY, TP_X_SLC), choiceValue(2, 7));
        e->setParam(pidx(T_CY, TP_X_SLI), choiceValue(3, 64));
        e->hit(T_CY, 1.0f);
        const auto &v = e->voiceAt(TR_VOICE[T_CY]);
        const double n = (double)v.smp->d.size();
        CHECK(std::fabs(v.spos / n - 0.75) < 0.01, "slice 4 of 4 starts at %.3f", v.spos / n);
    }
    /* hearing safety: every knob at the top, every track at once, FX feedback up - finite, under -3 dBFS */
    {
        auto e = fresh(SR);
        for (int p = 0; p < numParams(); ++p)
            if (params()[(size_t)p].kind != K_MACH && params()[(size_t)p].kind != K_BPM) e->setParam(p, 1.0f);
        for (int t = 0; t < NTR; ++t) e->pat.t[t].s[0].type = TRIG_NOTE, e->pat.t[t].s[0].accent = 1;
        const Out o = run(*e, SR, 4.0f, tr);
        CHECK(o.finite && o.peak <= 0.709f, "all knobs up: finite %d, peak %.3f", o.finite, o.peak);
    }
    /* TRIG MUTE: four trigs, one muted, three hits */
    {
        auto e = fresh(SR);
        shortKit(*e);
        for (int s : {0, 4, 8, 12}) e->pat.t[T_BD].s[s].type = TRIG_NOTE;
        e->pat.t[T_BD].s[8].mute = 1;
        const Out o = run(*e, SR, 1.99f, tr);
        CHECK(onsets(o, SR) == 3, "trig mute: %d hits", onsets(o, SR));
    }
    /* swing trigs: the swing moves an off-step trig only while it is a swing trig */
    for (int sw = 0; sw < 2; ++sw) {
        auto e = fresh(SR);
        shortKit(*e);
        e->setParam(gidx(G_SWING), 1.0f);
        e->pat.t[T_BD].s[1].type = TRIG_NOTE;
        e->pat.t[T_BD].s[1].swing = (uint8_t)sw;
        const Out o = run(*e, SR, 0.5f, tr);
        int first = -1;
        for (size_t i = 0; i < o.l.size(); ++i) if (std::fabs(o.l[i]) > 0.01f) { first = (int)i; break; }
        const int want = (int)((sw ? 0.125 + 0.6 * 0.125 : 0.125) * SR);
        CHECK(std::abs(first - want) < 100, "swing trig %d: hit at %d, want %d", sw, first, want);
    }
    /* PARAMETER SLIDE: a lock glides to the next trig's value, half way after half the way */
    {
        auto e = fresh(SR);
        e->setParam(pidx(T_BD, TP_SRC3), 1.0f);
        Step &a = e->pat.t[T_BD].s[0];
        a.type = TRIG_NOTE; a.slide = 1; a.setLock(TP_A_VOL, 1.0f);
        Step &b = e->pat.t[T_BD].s[8];
        b.type = TRIG_LOCK; b.setLock(TP_A_VOL, 0.1f);
        run(*e, SR, 0.5f, tr);
        const float mid = e->voiceAt(TR_VOICE[T_BD]).lock[TP_A_VOL];
        CHECK(std::fabs(mid - 0.55f) < 0.06f, "slide: half way %.3f, want 0.55", mid);
        Transport t2 = tr; t2.ppq = 1.0;
        run(*e, SR, 0.6f, t2);
        const float end = e->voiceAt(TR_VOICE[T_BD]).lock[TP_A_VOL];
        CHECK(std::fabs(end - 0.1f) < 0.02f, "slide: at the next trig %.3f, want 0.1", end);
    }
    /* the click track: four beats in two seconds at 120 BPM, nothing when it's off */
    for (int on = 0; on < 2; ++on) {
        auto e = fresh(SR);
        e->setParam(gidx(G_CLICK), (float)on);
        const Out o = run(*e, SR, 1.99f, tr);
        CHECK(onsets(o, SR) == (on ? 4 : 0) && o.finite, "click %d: %d hits", on, onsets(o, SR));
    }
    /* the circuit's age at full: still finite, safe, and every voice stops when its sound is gone */
    {
        auto e = fresh(SR);
        e->setParam(gidx(G_AGE), 1.0f);
        for (int t = 0; t < NTR; ++t) e->hit(t, 1.0f);
        const Out o = run(*e, SR, 8.0f);
        int act = 0;
        for (int v = 0; v < NTR; ++v) act += e->voiceAt(v).active ? 1 : 0;
        CHECK(o.finite && o.peak <= 0.709f && act == 0, "age 1: finite %d peak %.3f, %d voices left", o.finite, o.peak, act);
    }
    /* an accent drives the voice: a longer tail than the same hit without */
    {
        float tail[2];
        for (int a = 0; a < 2; ++a) {
            auto e = fresh(SR);
            shortKit(*e);
            e->setParam(gidx(G_ACCENT), 1.0f);
            e->pat.t[T_SD].s[0].type = TRIG_NOTE;
            e->pat.t[T_SD].s[0].accent = (uint8_t)a;
            const Out o = run(*e, SR, 0.6f, tr);
            tail[a] = rms(o, SR, 0.06f, 0.14f);
        }
        CHECK(tail[1] > tail[0] * 1.3f, "accent tail %.4f vs %.4f", tail[1], tail[0]);
    }
    /* STOP twice: an endless sound and the reverb's tail silent at once */
    {
        auto e = fresh(SR);
        e->setParam(pidx(T_BD, TP_SRC3), 1.0f);
        e->setParam(pidx(T_BD, TP_A_HLD), 1.0f);
        e->setParam(pidx(T_BD, TP_A_REV), 1.0f);
        e->hit(T_BD, 1.0f);
        run(*e, SR, 0.5f);
        e->panicReq.store(true);
        const Out o = run(*e, SR, 0.2f);
        CHECK(o.peak < 1.0e-4f, "panic: still %.5f", o.peak);
    }
    {   /* every value of every parameter has a text (the host asks for any of them; LFO 2's list once read past a table) */
        const auto &ps = params();
        bool ok = true;
        for (int p = 0; p < (int)ps.size() && ok; ++p)
            for (int m = -1; m < NMACH && ok; ++m)
                for (int k = 0; k <= 400 && ok; ++k)
                    ok = !paramText(p, k / 400.0f, m).empty() || ps[(size_t)p].kind == K_LDST;
        CHECK(ok, "a parameter value without text");
        int mdst = -1;
        for (int p = 0; p < (int)ps.size(); ++p) if (ps[(size_t)p].steps == NLFO2DST + 1 && ps[(size_t)p].kind == K_LDST) mdst = p;
        CHECK(mdst >= 0 && paramText(mdst, 1.0f).rfind("LFO:", 0) == 0, "LFO 2's last destination: %s", mdst >= 0 ? paramText(mdst, 1.0f).c_str() : "-");
    }
    {   /* AMP DECAY works with HOLD at its default (its end): turned down, the sound gets shorter */
        auto tail = [&](float dec) {
            auto e = std::make_unique<Engine>(); e->prepare(48000.0f);
            e->setMachine(T_CH, M_OH_CLASSIC);
            e->setParam(pidx(T_CH, TP_A_DEC), dec);
            e->hit(T_CH, 1.0f, 0, 0.1f);
            Out o = run(*e, 48000.0f, 1.2f);
            return rms(o, 48000.0f, 0.4f, 1.2f);
        };
        const float open = tail(1.0f), shortT = tail(0.3f);
        CHECK(open > 1.0e-4f && shortT < open * 0.05f, "amp decay does nothing with hold at its end: tail %.5f vs %.5f", shortT, open);
    }
    {   /* a new hit while the old one still sounds: it goes on from there, without a jump - a sixteenth later and twice
         * within the 3 ms fade, the filter open or in use (the attack's own first sample is not counted) */
        const float SRT = 48000.0f;
        for (int filt = 0; filt < 3; ++filt)
            for (int gap : {24, 48, 96, 6000}) {
                float worst = 0.0f, level = 0.0f;
                for (int off = 0; off < 40; ++off) {
                    auto e = fresh(SRT), c = fresh(SRT);
                    for (Engine *x : {e.get(), c.get()}) {
                        x->setParam(pidx(T_LT, TP_A_DEC), 0.9f);
                        if (filt) x->setParam(pidx(T_LT, TP_F_FRQ), 0.45f), x->setParam(pidx(T_LT, TP_F_RES), filt == 2 ? 0.7f : 0.0f);
                    }
                    float l = 0.0f, r = 0.0f;
                    auto go = [&](Engine &x, int n) { for (int i = 0; i < n; ++i) { l = r = 0.0f; x.process(&l, &r, 1, Transport()); } return l; };
                    go(*c, 480); c->hit(T_LT, 1.0f);
                    const float cold = go(*c, 1);
                    go(*e, 480); e->hit(T_LT, 1.0f);
                    if (gap < 200) { go(*e, 4800 + off * 25); e->hit(T_LT, 1.0f); }
                    const float before = go(*e, gap < 200 ? gap : gap + off * 25);
                    e->hit(T_LT, 1.0f);
                    worst = std::max(worst, std::fabs(go(*e, 1) - before - cold));
                    level = std::max(level, std::fabs(before));
                }
                CHECK(level > 0.05f && worst < 0.01f, "hit again after %.1f ms, filter %d: a jump of %.3f (the old hit at %.3f)", gap / 48.0, filt, worst, level);
            }
    }
    std::printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
