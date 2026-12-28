/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include <array>
#include <type_traits>
#include <climits>
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <limits>
#include "../common/swtd_delay.h"

namespace hz
{
const uint8_t PCT_VALUES[21] = {1, 2, 4, 6, 9, 13, 19, 25, 33, 41, 50, 59, 67, 75, 81, 87, 91, 94, 96, 98, 99};
const float SPEED_VALUES[7] = {0.125f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
const uint8_t RTR_RATES[17] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64, 80};
const char *const COND_NAME[NCOND] = {"---", "%", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST", "A:B",
                                      "FIL%", ">=", "<"};

std::string condText(uint8_t cond, uint8_t a, uint8_t b)
{
    char t[16];
    switch (cond) {
    case C_PCT: std::snprintf(t, sizeof t, "%d%%", PCT_VALUES[std::min<int>(a, 20)]); return t;
    case C_FILLPCT: std::snprintf(t, sizeof t, "F%d%%", PCT_VALUES[std::min<int>(a, 20)]); return t;
    case C_AB: std::snprintf(t, sizeof t, "%d:%d", std::max(1, (int)a), std::max(2, (int)b)); return t;
    case C_GE: std::snprintf(t, sizeof t, ">=%d", std::max(1, (int)a)); return t;
    case C_LT: std::snprintf(t, sizeof t, "<%d", std::max(1, (int)a)); return t;
    default: return cond < NCOND ? COND_NAME[cond] : "---";
    }
}

bool Pattern::empty() const
{
    for (const auto &ts : t)
        for (const auto &s : ts.s) if (s.type != TRIG_NONE) return false;
    return true;
}

void euclid(TrackSeq &ts, int pulses, int steps, int rotate)
{
    steps = std::max(1, std::min(steps, NSTEP));
    pulses = std::max(0, std::min(pulses, steps));
    ts.length = (uint8_t)steps;
    for (int i = 0; i < steps; ++i) {
        const int j = ((i - rotate) % steps + steps) % steps;
        const bool on = pulses > 0 && (j * pulses) % steps < pulses;
        Step &s = ts.s[i];
        if (on && s.type == TRIG_NONE) s.type = TRIG_NOTE;
        if (!on && s.type == TRIG_NOTE) s.type = TRIG_NONE;
    }
}

namespace
{
constexpr float TWO_PI = 6.28318530718f;
constexpr int CHUNK = 32, MAXBLOCK = 512;
const float NaN = std::numeric_limits<float>::quiet_NaN();
/* tanh without the aliasing: the slope of its antiderivative (log cosh) between this sample and the last */
inline float logCosh(float x) { const float a = std::fabs(x); return a + std::log1p(std::exp(-2.0f * a)) - 0.69314718f; }
inline float satAA(float x, float &prev)
{
    const float d = x - prev;
    const float y = std::fabs(d) > 1.0e-4f ? (logCosh(x) - logCosh(prev)) / d : std::tanh(0.5f * (x + prev));
    prev = x;
    return y;
}
inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float co(float tau, float sr) { return std::exp(-1.0f / (std::max(tau, 1.0e-5f) * sr)); }
inline float envT(float x) { return x < 0.003f ? 0.0f : 0.001f * std::pow(4000.0f, x); }   /* 0 .. 4 s */
inline float decT(float x) { return x >= 0.995f ? 1.0e5f : 0.004f * std::pow(600.0f, x); }
inline float lpA(float hz, float sr) { return 1.0f - std::exp(-TWO_PI * std::min(hz, sr * 0.45f) / sr); }
inline float freqKnob(float x) { return 20.0f * std::pow(1000.0f, x); }
/* the LFO's multipliers (the first twelve: times the tempo; the dotted twelve: at 120 BPM) */
const float LMUL_V[12] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048};
float lfoWave(int w, float ph, float &rnd, uint32_t &seed, bool wrapped)
{
    switch (w) {
    case W_TRI: return 1.0f - 4.0f * std::fabs(ph - 0.5f);
    case W_SIN: return std::sin(TWO_PI * ph);
    case W_SQR: return ph < 0.5f ? 1.0f : -1.0f;
    case W_SAW: return 1.0f - 2.0f * ph;
    case W_EXP: return 2.0f * (std::exp(-4.0f * ph) - 0.0183f) / 0.9817f - 1.0f;
    case W_RMP: return ph;
    default:
        if (wrapped) { seed = seed * 1664525u + 1013904223u; rnd = (float)(int32_t)seed * (1.0f / 2147483648.0f); }
        return rnd;
    }
}
} // namespace

bool Step::hasLock(int p) const
{
    for (const auto &l : lock) if (l.p == p) return true;
    return false;
}
float Step::lockOr(int p, float def) const
{
    for (const auto &l : lock) if (l.p == p) return l.v;
    return def;
}
bool Step::setLock(int p, float v)
{
    for (auto &l : lock) if (l.p == p) { l.v = v; return true; }
    for (auto &l : lock) if (l.p == 255) { l.p = (uint8_t)p; l.v = v; return true; }
    return false;
}
void Step::clearLock(int p)
{
    for (auto &l : lock) if (l.p == p) l.p = 255;
}

Engine::Engine()
{
    const auto &ps = params();
    param.resize(ps.size());
    for (size_t i = 0; i < ps.size(); ++i) param[i] = ps[i].def;
    builtin.resize(NBUILTIN);
    slot[0].store(nullptr);
    for (int i = 0; i < NBUILTIN; ++i) {
        builtin[(size_t)i] = std::make_unique<SampleData>();
        makeBuiltin(i, *builtin[(size_t)i]);
        findOnsets(*builtin[(size_t)i]);
        slot[1 + i].store(builtin[(size_t)i].get());
    }
    for (int i = 1 + NBUILTIN; i < NSLOT; ++i) slot[i].store(nullptr);
    for (int t = 0; t < NTR; ++t) {
        stepNow[t].store(-1);
        lastK[t] = -1; startK[t] = 0; rtK[t] = -1;
        for (float &l : lockNow[t]) l = NaN;
    }
    for (auto &l : level) l.store(0.0f);
    for (auto &tr : sceneVal) for (float &x : tr) x = NaN;
    evs.reserve(8192);   /* (never grows while it plays) */
}

void Engine::prepare(float sampleRate)
{
    sr = sampleRate;
    uint32_t s = unitSeed;
    auto r = [&]() { s = s * 1664525u + 1013904223u; return (float)(int32_t)s * (1.0f / 2147483648.0f); };
    for (int i = 0; i < NTR; ++i) { fired[i].store(-1); firedCount[i].store(0); }
    for (int i = 0; i < NTR; ++i) {
        Voice &v = voice[i];
        v = Voice();
        v.sr = sr; v.dt = 1.0f / sr;
        v.rng = 0x2468ace1u + (uint32_t)i * 0x9e3779b9u + unitSeed;
        /* this unit's parts: a little off, each voice its own way */
        v.tolTune = 1.0f + 0.006f * r();
        v.tolDec = 1.0f + 0.05f * r();
        v.tolCut = 1.0f + 0.04f * r();
        v.tolLev = 1.0f + 0.05f * r();
        v.tolSat = 1.0f + 0.25f * r();
        for (float &l : v.lock) l = NaN;
    }
    dlyL.assign((size_t)(sr * 8.5f), 0.0f);
    dlyR.assign(dlyL.size(), 0.0f);
    dlyW = 0; dlyTime = -1.0f;
    static const float LEN_MS[8] = {29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.1f};
    for (int i = 0; i < 8; ++i) {
        rev.len[i] = (int)(LEN_MS[i] * 0.001f * sr * 1.6f) + 8;
        rev.line[i].assign((size_t)rev.len[i], 0.0f);
        rev.pos[i] = 0; rev.lp[i] = 0.0f; rev.hs[i] = 0.0f;
    }
    rev.pre.assign((size_t)(sr * 0.55f), 0.0f);
    rev.preW = 0;
    for (auto *b : {&bufDL, &bufDR, &bufRL, &bufRR, &bufML, &bufMR, &bufKey}) b->assign(MAXBLOCK, 0.0f);
    cmpEnv = 0.0f; cmpGain = 1.0f; limGain = 1.0f;
    wasPlaying = false;
}

int Engine::machineOf(int track) const
{
    const auto &ml = machinesFor(track);
    return ml[(size_t)choiceIndex(tp(track, TP_MACH), (int)ml.size())];
}

void Engine::setMachine(int track, int machine)
{
    const auto &ml = machinesFor(track);
    for (size_t i = 0; i < ml.size(); ++i)
        if (ml[i] == machine) {
            param[(size_t)pidx(track, TP_MACH)] = choiceValue((int)i, (int)ml.size());
            for (int k = 0; k < 8; ++k) param[(size_t)pidx(track, TP_SRC0 + k)] = MACH_DEF[machine][k];
            return;
        }
}

/* ---------- the sequencer ---------- */

/* the step a tick plays: the track's steps in turn, or with PAGE LOOP only those of the looped page */
int Engine::stepIndex(int track, long k) const
{
    const int len = std::max<int>(1, pat.t[track].length);
    if (loopPage >= 0 && loopPage * 16 < len) {
        const int n = std::min(16, len - loopPage * 16);
        return loopPage * 16 + (int)(((k % n) + n) % n);
    }
    if (passBeats > 0.0) {          /* the pattern begins again: so do its shorter tracks, also inside a block */
        const long all = std::lround(passBeats * 4.0 * SPEED_VALUES[std::min<int>(pat.t[track].speed, 6)]);
        if (all > 0) k = ((k % all) + all) % all;
    }
    return (int)(((k % len) + len) % len);
}

long Engine::passOf(int track, long k) const
{
    const long *pk = passK[track];
    for (int j = 0; j < 8; ++j) if (pk[j] == k) return passV[track][j];
    /* a step not counted yet (a trig pulled early by micro timing): the pass it will be in */
    if (seenK[track] != LONG_MIN && k > seenK[track] && stepIndex(track, k) < seenI[track]) return passN[track] + 1;
    return passN[track];
}

bool Engine::condTrue(int track, const Step &s, long k)
{
    const int len = std::max<int>(1, pat.t[track].length);
    (void)len;
    const long loop = passOf(track, k);
    bool r = true, self = true;
    switch (s.cond) {
    case C_PCT: r = host || rand01() * 100.0f < (float)PCT_VALUES[std::min<int>(s.condA, 20)]; break;
    case C_FILL: r = fill.load(); break;
    case C_NFILL: r = !fill.load(); break;
    case C_PRE: r = lastCond[track]; self = false; break;
    case C_NPRE: r = !lastCond[track]; self = false; break;
    case C_NEI: r = track > 0 && lastCond[track - 1]; self = false; break;
    case C_NNEI: r = !(track > 0 && lastCond[track - 1]); self = false; break;
    case C_1ST: r = loop == 0; break;
    case C_N1ST: r = loop != 0; break;
    case C_AB: {
        const int b = std::max(2, (int)s.condB), a = std::max(1, std::min((int)s.condA, b));
        r = (int)(loop % b) == a - 1;
        break;
    }
    case C_FILLPCT: r = fill.load() && rand01() * 100.0f < (float)PCT_VALUES[std::min<int>(s.condA, 20)]; break;
    case C_GE: r = loop >= std::max(1, (int)s.condA) - 1; break;
    case C_LT: r = loop < std::max(1, (int)s.condA) - 1; break;
    default: self = s.cond != C_NONE; break;
    }
    if (self && s.cond != C_NONE) lastCond[track] = r;
    return r;
}

/* the same steps under their new numbers, so a pass is counted once and a retrig or a late trig goes on over the seam */
void Engine::rebase(double beats)
{
    for (int t = 0; t < NTR; ++t) {
        const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(pat.t[t].speed, 6)];
        const long d = std::lround(beats / stepLen);
        rtK[t] -= d; lastK[t] -= d; startK[t] -= d;
        long lk[4]; float lv[4];
        long pk[8]; auto pv = std::array<std::decay_t<decltype(passV[0][0])>, 8>{};
        for (int j = 0; j < 4; ++j) { lk[j] = lmK[t][j]; lv[j] = lmV[t][j]; }
        for (int j = 0; j < 4; ++j) { const long k = lk[j] - d; const int sl = (int)(((k % 4) + 4) % 4); lmK[t][sl] = k; lmV[t][sl] = lv[j]; }
        for (int j = 0; j < 8; ++j) { pk[j] = passK[t][j]; pv[j] = passV[t][j]; passK[t][j] = LONG_MIN; }
        for (int j = 0; j < 8; ++j)
            if (pk[j] != LONG_MIN) { const long k = pk[j] - d; const int sl = (int)(((k % 8) + 8) % 8); passK[t][sl] = k; passV[t][sl] = pv[j]; }
        if (seenK[t] != LONG_MIN) seenK[t] -= d;
    }
}

void Engine::countPass(int t, long k, int i)
{
    if (k == seenK[t]) return;
    if (seenK[t] != LONG_MIN && (i < seenI[t] || (k < seenK[t] && i <= seenI[t]))) ++passN[t];
    seenK[t] = k; seenI[t] = i;
    const int slot = (int)(((k % 8) + 8) % 8);
    passK[t][slot] = k; passV[t][slot] = passN[t];
}

void Engine::schedule(int n, const Transport &tr)
{
    evs.clear();
    if (!tr.playing) {
        wasPlaying = false;
        for (auto &s : stepNow) s.store(-1);
        return;
    }
    if (host) { scheduleHost(n, tr); return; }
    const double p0 = tr.ppq, p1 = tr.end;
    const double bps = std::max(1.0e-12, (p1 - p0) / n);   /* beats per sample */
    const float swing = 0.5f + gp(G_SWING) * 0.3f;
    for (int t = 0; t < NTR; ++t) {
        const TrackSeq &ts = pat.t[t];
        const int len = std::max<int>(1, ts.length);
        const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)];
        if (!wasPlaying) {
            startK[t] = (long)std::floor(p0 / stepLen + 1.0e-9);
            lastCond[t] = false;
            rtOk[t] = false;
            passN[t] = 0; seenK[t] = LONG_MIN; seenI[t] = 0;
            for (int j = 0; j < 8; ++j) passK[t][j] = LONG_MIN;
        }
        {   /* count the passes: every step that starts in this block, in order */
            const long k0 = (long)std::floor(p0 / stepLen + 1.0e-9), k1 = (long)std::floor(p1 / stepLen - 1.0e-9);
            for (long k = k0; k <= k1; ++k) {
                countPass(t, k, stepIndex(t, k));
            }
        }
        const long kNow = (long)std::floor(p0 / stepLen + 1.0e-9);
        stepNow[t].store(stepIndex(t, kNow));
        const long ka = (long)std::floor(p0 / stepLen) - 2, kb = (long)std::floor(p1 / stepLen) + 1;
        for (long k = ka; k <= kb; ++k) {
            const int i = stepIndex(t, k);
            const Step &s = ts.s[i];
            if (s.type == TRIG_NONE) continue;
            /* (the LFO's push is taken once per step and kept, so a trig is never lost or doubled between blocks) */
            float lm = 0.0f;
            if (lfoMicro[t]) {
                const int slot = (int)(((k % 4) + 4) % 4);
                if (lmK[t][slot] != k) { lmK[t][slot] = k; lmV[t][slot] = lfoMicroVal[t]; }
                lm = lmV[t][slot];
            }
            double tm = (double)k * stepLen + ((double)s.micro + 12.0 * (double)lm) / 24.0 * stepLen;
            if (lm < 0.0f && !wasPlaying && k == startK[t] && tm < p0) tm = p0;   /* (the very first trig pulled early: it plays at the start) */
            if ((k & 1) && s.swing) tm += (swing - 0.5) * 2.0 * stepLen;
            if (tm >= p0 && tm < p1) {
                evs.push_back({std::min(n - 1, (int)((tm - p0) / bps)), t, i, k, 1.0f, false});
            }
            if (s.type == TRIG_NOTE && s.retrig) {
                const double every = 4.0 / RTR_RATES[std::min<int>(s.rtrRate, 16)];
                const double span = std::max(1, (int)s.rtrLen) * 0.25 * stepLen;
                for (int j = 1; j < 512 && j * every < span; ++j) {
                    const double tj = tm + j * every;
                    if (tj >= p1) break;
                    if (tj < p0) continue;
                    const float curve = 1.0f + (float)s.rtrVel / 127.0f * (float)(j * every / span);
                    evs.push_back({std::min(n - 1, (int)((tj - p0) / bps)), t, i, k, std::max(0.05f, std::min(2.0f, curve)), true});
                }
            }
        }
    }
    wasPlaying = true;
    /* by position, equal ones in their order; in place (std::stable_sort asks for memory, and this is the audio thread) */
    for (size_t i = 1; i < evs.size(); ++i) {
        const Ev x = evs[i];
        size_t j = i;
        for (; j > 0 && evs[j - 1].pos > x.pos; --j) evs[j] = evs[j - 1];
        evs[j] = x;
    }
}

int Engine::hostPlace(const TrackSeq &ts, int pattern, int steps, double beats)
{
    const long k = (long)std::floor(beats * 4.0 + 0.06);
    const int len = std::max<int>(1, ts.length), all = std::max(1, steps);
    auto plays = [&](int p) { const Step &x = ts.s[p % len]; return x.type == TRIG_NOTE && !x.mute; };
    const int p = hostPos(pattern, steps, k);
    if (plays(p)) return p % len;
    for (int b = 16; b < all; b += 16)          /* not where the pattern has it: the clip was moved by some bars */
        if (const int q = (p + b) % all; plays(q)) { shift[pattern & 15] = (int)(((k - q) % all + all) % all); return q % len; }
    return -1;
}

bool Engine::hostHit(int t, double beats)
{
    if (t < 0 || t >= NTR) return false;
    const int i = hostPlace(pat.t[t], hostPat, hostLen, beats);
    if (i < 0) return false;
    const long k = (long)std::floor(beats * 4.0 + 0.06);
    arms[t][1] = arms[t][0];
    arms[t][0] = { true, true, k, i, beats * 4.0 - (double)k > 0.06 ? beats : -1.0 };   /* (the host swings: then its place counts) */
    return true;
}

void Engine::scheduleHost(int n, const Transport &tr)
{
    const double p0 = tr.ppq, p1 = tr.end, stepLen = 0.25;
    const double bps = std::max(1.0e-12, (p1 - p0) / n);
    const float swing = 0.5f + gp(G_SWING) * 0.3f;
    auto put = [&](double tm, int t, int i, long k, float curve, bool retrig) { evs.push_back({std::min(n - 1, std::max(0, (int)((tm - p0) / bps))), t, i, k, curve, retrig}); };
    for (int t = 0; t < NTR; ++t) {
        const TrackSeq &ts = pat.t[t];
        const long kNow = (long)std::floor(p0 / stepLen + 1.0e-9);
        if (!wasPlaying) {
            startK[t] = kNow; lastCond[t] = false; rtOk[t] = false;
            passN[t] = 0; seenK[t] = LONG_MIN; seenI[t] = 0;
            for (int j = 0; j < 8; ++j) passK[t][j] = LONG_MIN;
        }
        for (long k = kNow; k <= (long)std::floor(p1 / stepLen - 1.0e-9); ++k) countPass(t, k, hostStep(ts, k));
        stepNow[t].store(hostStep(ts, kNow));
        auto place = [&](const Step &s, long k) {   /* early is not possible: the host's note is the earliest moment */
            const double micro = std::max(0.0, ((double)s.micro + (lfoMicro[t] ? 12.0 * (double)lfoMicroVal[t] : 0.0)) / 24.0 * stepLen);
            return (double)k * stepLen + micro + ((k & 1) && s.swing ? (swing - 0.5) * 2.0 * stepLen : 0.0);
        };
        for (long k = kNow - 1; k <= (long)std::floor(p1 / stepLen) + 1; ++k) {
            const int i = hostStep(ts, k);
            if (ts.s[i].type != TRIG_LOCK) continue;
            const double tm = place(ts.s[i], k);
            if (tm >= p0 && tm < p1) put(tm, t, i, k, 1.0f, false);
        }
        for (int a = 1; a >= 0; --a) {
            Arm &x = arms[t][a];
            if (!x.on) continue;
            const Step &s = ts.s[x.step];
            if (x.at < 0.0) x.at = place(s, x.k);     /* (once: a moving LFO never plays it twice) */
            if (x.due) {
                if (std::max(x.at, p0) >= p1) continue;
                put(std::max(x.at, p0), t, x.step, x.k, 1.0f, false);
                x.due = false;
            }
            if (!s.retrig) { x.on = false; continue; }
            const double every = 4.0 / RTR_RATES[std::min<int>(s.rtrRate, 16)], span = std::max(1, (int)s.rtrLen) * 0.25 * stepLen;
            for (int j = 1; j < 512 && j * every < span; ++j) {
                const double tj = x.at + j * every;
                if (tj >= p1) break;
                if (tj < p0) continue;
                put(tj, t, x.step, x.k, std::max(0.05f, std::min(2.0f, 1.0f + (float)s.rtrVel / 127.0f * (float)(j * every / span))), true);
            }
            if (x.at + span < p0) x.on = false;
        }
    }
    wasPlaying = true;
    for (size_t i = 1; i < evs.size(); ++i) {
        const Ev x = evs[i];
        size_t j = i;
        for (; j > 0 && evs[j - 1].pos > x.pos; --j) evs[j] = evs[j - 1];
        evs[j] = x;
    }
}

void Engine::fire(int track, int stepI, long k, float curve, bool retrig)
{
    const Step &s = pat.t[track].s[stepI];
    if (muteMask.load() & (1u << track)) return;
    if (retrig) {
        if (!(rtOk[track] && rtK[track] == k)) return;
    } else {
        lastK[track] = k;
        const bool ok = condTrue(track, s, k);
        rtOk[track] = ok; rtK[track] = k;
        if (!ok) return;
    }
    if (s.mute) return;   /* TRIG MUTE */
    if (!retrig) { fired[track].store(stepI); firedCount[track].fetch_add(1); }
    if (s.type == TRIG_LOCK) {
        /* a trigless lock: the sound that plays changes, nothing new starts */
        for (float &l : lockNow[track]) l = NaN;
        for (const auto &l : s.lock) if (l.p < NLOCKABLE) lockNow[track][l.p] = l.v;
        Voice &v = voice[voiceOf(track)];
        if (v.active && v.track == track) std::memcpy(v.lock, lockNow[track], sizeof v.lock);
        if (s.slide && !retrig) startSlide(track, stepI);
        return;
    }
    float vel = s.vel == 255 ? tp(track, TP_T_VEL) : (float)s.vel / 127.0f;
    if (retrig) vel *= curve;   /* the retrig run's velocity curve */
    if (s.accent) vel *= accentGhost ? 1.0f - gp(G_ACCENT) * 0.75f : 1.0f + gp(G_ACCENT) * 0.6f;
    const int note = s.note == 127 ? (int)std::lround((tp(track, TP_T_NOTE) - 0.5f) * 48.0f) : (int)s.note;
    const float lenIdx = s.len == 255 ? tp(track, TP_T_LEN) : (float)s.len / 127.0f;
    const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(pat.t[track].speed, 6)];
    const float lenSec = (float)(0.125 * std::pow(2.0, lenIdx * 10.0) * stepLen * 60.0 / lastBpm);
    trigger(track, vel, note, lenSec, &s);
    if (s.slide && !retrig) startSlide(track, stepI);
}

/* PARAMETER SLIDE: from this trig's values to the next trig's, done when the next trig comes */
void Engine::startSlide(int track, int stepI)
{
    Voice &v = voice[voiceOf(track)];
    if (v.track != track) return;
    const TrackSeq &ts = pat.t[track];
    const int len = std::max<int>(1, ts.length);
    int d = 1;
    for (; d < len; ++d) if (ts.s[(stepI + d) % len].type != TRIG_NONE) break;
    const Step &nx = ts.s[(stepI + d) % len];
    const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(ts.speed, 6)];
    v.slDur = (float)(d * stepLen * 60.0 / lastBpm);
    v.slT = 0.0f;
    bool any = false;
    for (int p = 0; p < NLOCKABLE; ++p) {
        const float base = v.sound >= 0 ? pool[v.sound].v[p] : tp(track, p);
        const float a = std::isnan(v.lock[p]) ? base : v.lock[p];
        const float b = nx.lockOr(p, base);
        v.slOn[p] = std::fabs(a - b) > 1.0e-6f && p != TP_S_SMP && p != TP_X_SMP;
        v.slA[p] = a; v.slB[p] = b;
        any = any || v.slOn[p];
    }
    if (!any) v.slDur = 0.0f;
}

void Engine::runSlide(Voice &v, float sec)
{
    if (v.slDur <= 0.0f) return;
    v.slT += sec;
    const float a = std::min(1.0f, v.slT / v.slDur);
    for (int p = 0; p < NLOCKABLE; ++p) if (v.slOn[p]) v.lock[p] = v.slA[p] + (v.slB[p] - v.slA[p]) * a;
    if (v.track >= 0) std::memcpy(lockNow[v.track], v.lock, sizeof v.lock);
    if (a >= 1.0f) v.slDur = 0.0f;
}

void Engine::hit(int track, float vel, int note, float lenSec)
{
    if (track < 0 || track >= NTR) return;
    curPos = 0;
    trigger(track, vel, note, lenSec, nullptr);
}

void Engine::trigger(int track, float vel, int note, float lenSec, const Step *s)
{
    if (midiMode[track] != MIDI_OFF) {
        if (nMidiOut < MAXMIDIOUT && vel > 0.0f) {
            const int nn = std::max(0, std::min(127, (int)midiNote[track] + note));
            const int vv = std::max(1, std::min(127, (int)std::lround(std::min(1.0f, vel) * 127.0f)));
            midiOut[nMidiOut++] = { curPos, (uint8_t)std::max(1, std::min(16, (int)midiCh[track])), (uint8_t)nn, (uint8_t)vv, std::max(0.01f, lenSec) };
        }
        if (midiMode[track] == MIDI_ONLY) { flash.fetch_or(1u << track); return; }   /* (no sound; the panel still flashes) */
    }
    Voice &v = voice[voiceOf(track)];
    const bool syn = !s || s->synTrig, smpT = !s || s->smpTrig, envT_ = !s || s->envTrig, lfoT = !s || s->lfoTrig;
    /* the hit before fades out under the new one (a shared voice: the partner is cut off) */
    /* (from what it put out last: also when the hit before that is still fading, a retrig within 3 ms) */
    if (v.active || v.tailFade > 0.0f) {
        v.tailOut = v.lastY; v.tailSide = v.lastSide; v.tailFade = 1.0f;
        /* the old hit lives on in that fade alone: what the filters and the drive still hold of it would sound twice */
        v.filt.reset(); v.bwHp.reset(); v.bwLp.reset();
        v.lp1 = v.hp1 = v.satPrev = v.odPrev = 0.0f;
    }
    const int snd = s && s->sound >= 0 && s->sound < NPOOL && pool[s->sound].used ? s->sound : -1;
    const int mach = snd >= 0 ? pool[snd].mach : machineOf(track);
    const bool newTrack = v.track != track || v.sound != snd;
    v.sound = snd;
    v.track = track;
    v.mach = mach;
    for (float &l : v.lock) l = NaN;
    v.slDur = 0.0f;
    if (s)
        for (const auto &l : s->lock) if (l.p < NLOCKABLE) v.lock[l.p] = l.v;
    std::memcpy(lockNow[track], v.lock, sizeof v.lock);
    v.vel = clamp01(vel) * (vel > 1.0f ? vel : 1.0f);
    v.acc = s && s->accent ? (accentGhost ? -0.6f * gp(G_ACCENT) : gp(G_ACCENT)) : 0.0f;   /* (a ghost: shorter, cleaner) */
    v.pitch = std::exp2((float)note / 12.0f);
    v.gate = true;
    v.gateLeft = std::max(0.001f, lenSec);
    v.synOn = syn;
    if (syn || newTrack) {
        v.t = 0.0f;
        const bool metal = (mach >= M_CH_CLASSIC && mach <= M_CB_METALLIC);
        const bool reset = !metal || (mach == M_HH_BASIC && eff(v, TP_SRC4) > 0.5f);
        if (reset) for (double &p : v.ph) p = 0.0;
        for (float &e : v.e) e = 1.0f;
        if (mach == M_CP_CLASSIC) { v.e[0] = 0.0f; v.e[1] = 0.0f; }
        for (float &y : v.y) y = 0.0f;
        v.f1.reset(); v.f2.reset(); v.f3.reset();
        v.burst = 0; v.burstAt = 0.0f; v.hold = 0.0f; v.crush = 0.0f; v.chipT = 0.0f; v.chipI = 0;
        /* the hit's own tuning: a hair off each time, the voice's slow drift, sharper while it is cold */
        const float age = gp(G_AGE);
        v.hitTune = (1.0f + 0.0025f * v.noise()) * std::exp2((v.drift * (0.3f + 1.4f * age) + 9.0f * warm * age) / 1200.0f)
                    * (1.0f + 0.012f * v.acc);   /* an accent bends it up a little, like the 808's */
        v.hitDec = 1.0f + 0.03f * v.noise();
    }
    /* the sample */
    if (smpT) {
        const int si = choiceIndex(eff(v, TP_S_SMP), NSLOT);
        v.smp = si > 0 ? slot[si].load() : nullptr;
        v.sOn = v.smp && !v.smp->d.empty();
        if (v.sOn) {
            float a = eff(v, TP_S_STA), b = eff(v, TP_S_END);
            sliceRange(v, a, b);
            v.spos = (double)(b >= a ? a : b) * (double)(v.smp->d.size() - 1);
            if (b < a) v.spos = (double)a * (double)(v.smp->d.size() - 1);
        }
    }
    if (smpT) {
        const int si2 = choiceIndex(eff(v, TP_X_SMP), NSLOT);
        v.smp2 = si2 > 0 ? slot[si2].load() : nullptr;
        v.s2On = v.smp2 && !v.smp2->d.empty();
        if (v.s2On) v.spos2 = (double)eff(v, TP_X_STA) * (double)(v.smp2->d.size() - 1);
    }
    if (envT_ || newTrack) { v.fstage = 0; v.fenv = 0.0f; }
    v.astage = 0; v.aenv = 0.0f; v.ahold = 0.0f;
    v.quiet = 0.0f;
    v.active = true;
    if (lfoT) {
        const int mode = choiceIndex(tp(track, TP_L_MOD), NLMODE);
        if (mode == L_TRG || mode == L_ONE || mode == L_HLF) { lfoPh[track] = tp(track, TP_L_SPH); lfoRun[track] = true; }
        if (mode == L_HLD) lfoHeld[track] = lfoVal[track];
        lfoFade[track] = 0.0f;
        const int m2 = choiceIndex(tp(track, TP_M_MOD), NLMODE);
        if (m2 == L_TRG || m2 == L_ONE || m2 == L_HLF) { lfo2Ph[track] = tp(track, TP_M_SPH); lfo2Run[track] = true; }
        if (m2 == L_HLD) lfo2Held[track] = lfo2Val[track];
        lfo2Fade[track] = 0.0f;
    }
    float k[8];
    for (int i = 0; i < 8; ++i) k[i] = eff(v, TP_SRC0 + i);
    machineSetup(v, k);
    flash.fetch_or(1u << track);
}

PoolSound Engine::soundOf(int track, const Step *s) const
{
    PoolSound ps;
    ps.used = true;
    const bool pooled = s && s->sound >= 0 && s->sound < NPOOL && pool[s->sound].used;
    ps.mach = pooled ? pool[s->sound].mach : machineOf(track);
    for (int p = 0; p < NTP; ++p) ps.v[p] = pooled ? pool[s->sound].v[p] : tp(track, p);
    if (s) for (const auto &l : s->lock) if (l.p < NLOCKABLE) ps.v[l.p] = l.v;
    std::snprintf(ps.name, sizeof ps.name, "%s %s", TR_SHORT[track], MACH_NAME[ps.mach]);
    return ps;
}

/* SLC/SLI: the slice that plays, as start and end (0..1); a grid, or the sample's hits (TRANSIENT, per track) */
void sliceBounds(const SampleData *s, bool onHits, int slc, int sel, float &a, float &b)
{
    if (slc <= 0) return;
    int ns = 1 << slc;
    if (onHits && s != nullptr && s->onsets.size() > 1) {
        const auto &o = s->onsets;
        ns = std::min(ns, (int)o.size());
        const int i = sel % ns;
        a = o[(size_t)i];
        b = i + 1 < (int)o.size() ? o[(size_t)i + 1] : 1.0f;
        return;
    }
    const int i = sel % ns;
    a = (float)i / ns;
    b = (float)(i + 1) / ns;
}
void Engine::sliceRange(const Voice &v, float &a, float &b) const
{
    sliceBounds(v.smp, v.track >= 0 && v.track < NTR && sliceAuto[v.track] != 0,
                choiceIndex(eff(v, TP_X_SLC), 7), choiceIndex(eff(v, TP_X_SLI), 64), a, b);
}

float Engine::eff(const Voice &v, int p) const
{
    if (v.track < 0) return 0.0f;
    float base = !std::isnan(v.lock[p]) ? v.lock[p] : (v.sound >= 0 ? pool[v.sound].v[p] : tp(v.track, p));
    const float sc = sceneVal[v.track][p];
    if (!std::isnan(sc)) base = sc;
    return clamp01(base + perfAdd[v.track][p] + v.mod[p]);
}

/* ---------- the LFOs ---------- */

void Engine::runLfos(int n, const Transport &tr)
{
    const double bpm = tr.bpm > 0 ? tr.bpm : 120.0;
    auto rate = [&](float spd, float mul) {   /* cycles per second */
        const int mi = choiceIndex(mul, 24);
        const double tempo = mi < 12 ? bpm : 120.0;
        return (double)(std::lround(spd * 127.0f) - 64) * LMUL_V[mi % 12] / 256.0 * tempo / 60.0;
    };
    for (auto &v : voice) for (float &m : v.mod) m = 0.0f;
    /* one LFO: its phase, its wave, its fade; k0 = the track's first knob of it (TP_L_SPD or TP_M_SPD) */
    auto one = [&](int t, int k0, float &ph, bool &run, float &val, float &held, float &fadeP, int seed, const float *kmod) {
        auto K = [&](int i) { return clamp01(tp(t, k0 + i) + (kmod ? kmod[i] : 0.0f)); };
        const int mode = choiceIndex(K(6), NLMODE);
        const double r = rate(K(0), K(1));
        bool wrapped = false;
        if (mode == L_FRE || mode == L_TRG || mode == L_HLD || run) {
            ph += (float)(r * n / sr);
            if (ph >= 1.0f || ph < 0.0f) {
                wrapped = true;
                if (mode == L_ONE && run) { run = false; ph = 0.9999f; }
                else ph -= std::floor(ph);
            }
            if (mode == L_HLF && run && std::fabs(ph - K(5)) >= 0.5f) run = false;
        }
        const int wav = choiceIndex(K(4), NWAV);
        float w = lfoWave(wav, ph, lfoRnd[seed], lfoSeed[seed], wrapped);
        if (wav == W_RND && rndSlew) {   /* RND with slew: glides to each new value within about a quarter cycle */
            lfoSm[seed] += (w - lfoSm[seed]) * (1.0f - std::exp(-4.0f * (float)std::fabs(r * n / sr) * 4.0f));
            w = lfoSm[seed];
        }
        val = w;
        if (mode == L_HLD) w = held;
        /* FAD: + fades out, - fades in, over up to two bars after the trig */
        const float fad = bip(K(2));
        float g = 1.0f;
        if (std::fabs(fad) > 0.01f) {
            fadeP = std::min(1.0f, fadeP + (float)(n / sr / (std::fabs(fad) * 8.0 * 60.0 / bpm)));
            g = fad > 0 ? 1.0f - fadeP : fadeP;
        }
        return w * g * bip(K(7));
    };
    /* LFO 2 first: it may move LFO 1's knobs, and may reach another track */
    for (int t = 0; t < NTR; ++t) {
        for (float &m : lfo1Mod[t]) m = 0.0f;
        const int dst = choiceIndex(tp(t, TP_M_DST), NLFO2DST + 1);
        if (dst == 0) continue;
        const float m = one(t, TP_M_SPD, lfo2Ph[t], lfo2Run[t], lfo2Val[t], lfo2Held[t], lfo2Fade[t], NTR + t, nullptr);
        const int trk = choiceIndex(tp(t, TP_M_TRK), NTR + 1);
        const int tt = trk == 0 ? t : trk - 1;
        if (dst - 1 >= TP_L_SPD) { lfo1Mod[tt][dst - 1 - TP_L_SPD] += m; continue; }
        Voice &v = voice[voiceOf(tt)];
        if (v.track == tt) v.mod[dst - 1] += m;
    }
    for (int t = 0; t < NTR; ++t) {
        const int dst = choiceIndex(clamp01(tp(t, TP_L_DST) + lfo1Mod[t][3]), NLFODST + 1);
        if (dst == 0 && !lfoMicro[t]) continue;
        const float m = one(t, TP_L_SPD, lfoPh[t], lfoRun[t], lfoVal[t], lfoHeld[t], lfoFade[t], t, lfo1Mod[t]);
        lfoMicroVal[t] = lfoMicro[t] ? m : 0.0f;   /* LFO 1 on the micro timing: the trigs drift early and late with it */
        if (dst == 0) continue;
        Voice &v = voice[voiceOf(t)];
        if (v.track == t) v.mod[dst - 1] += m;
    }
    /* the FX LFO */
    for (float &m : fxMod) m = 0.0f;
    const int fdst = choiceIndex(gp(G_FL_DST), NFXLFODST + 1);
    if (fdst > 0) {
        fxLfoPh += (float)(rate(gp(G_FL_SPD), gp(G_FL_MUL)) * n / sr);
        const bool wr = fxLfoPh >= 1.0f || fxLfoPh < 0.0f;
        fxLfoPh -= std::floor(fxLfoPh);
        fxLfoVal = lfoWave(choiceIndex(gp(G_FL_WAV), NWAV), fxLfoPh, lfoRnd[2 * NTR], lfoSeed[2 * NTR], wr);
        fxMod[fdst - 1] = fxLfoVal * bip(gp(G_FL_DEP));
    }
}

float Engine::fxEff(int g) const { return clamp01(gp(g) + fxMod[g]); }

/* ---------- the voices ---------- */


void Engine::voiceBlock(Voice &v)
{
    VoiceCoef &b = v.vc;
    for (int i = 0; i < 8; ++i) b.k[i] = eff(v, TP_SRC0 + i);
    machineSetup(v, b.k);
    b.ftype = choiceIndex(eff(v, TP_F_TYP), NFILT);
    b.cut = freqKnob(clamp01(eff(v, TP_F_FRQ) + ccFilter * 0.5f));
    b.res = eff(v, TP_F_RES);
    b.fenvAmt = bip(eff(v, TP_F_ENV)) * 6.0f;
    b.fAtk = envT(eff(v, TP_F_ATK));
    b.fDec = co(decT(eff(v, TP_F_DEC)) * 0.5f, sr);
    b.fSus = eff(v, TP_F_SUS);
    b.fRel = co(decT(eff(v, TP_F_REL)) * 0.5f, sr);
    b.aAtk = envT(eff(v, TP_A_ATK));
    const float h = eff(v, TP_A_HLD);
    /* HOLD at its end holds until DECAY is turned down: then the decay starts right away */
    b.aHld = h >= 0.995f ? (eff(v, TP_A_DEC) >= 0.995f ? 1.0e9f : 0.0f) : envT(h);
    /* an accent drives the whole voice: a longer decay, more drive */
    b.aDec = co(decT(eff(v, TP_A_DEC)) * 0.6f * v.tolDec * (1.0f + 0.45f * v.acc), sr);
    b.ovr = clamp01(eff(v, TP_A_OVR) + 0.22f * v.acc);
    b.vol = eff(v, TP_A_VOL) * 1.25f * v.tolLev;
    b.cut *= v.tolCut;
    const float age = gp(G_AGE);
    b.satG = (1.15f + 1.7f * age) * v.tolSat + 0.8f * v.acc;   /* the transistor VCA */
    b.hiss = 0.00045f * age * age;
    b.xtalk = 0.006f * age;
    const float pan = eff(v, TP_A_PAN);
    b.panL = std::cos(pan * 1.5707963f) * 1.41421356f;
    b.panR = std::sin(pan * 1.5707963f) * 1.41421356f;
    b.sDel = eff(v, TP_A_DEL);
    b.sRev = eff(v, TP_A_REV);
    if (v.sOn && v.smp) {
        const double n = (double)v.smp->d.size() - 1;
        float a = eff(v, TP_S_STA), e = eff(v, TP_S_END);
        sliceRange(v, a, e);
        b.sRev2 = e < a;
        b.sA = (double)std::min(a, e) * n;
        b.sB = (double)std::max(a, e) * n;
        b.sRate = v.smp->rate / sr * std::exp2((eff(v, TP_S_TUN) - 0.5f) * 4.0f + bip(eff(v, TP_S_FIN)) * 0.5333f / 12.0f) * v.pitch;
        b.sLev = eff(v, TP_S_LEV);
        b.sLoop = eff(v, TP_S_LOP) > 0.5f;
        const float br = eff(v, TP_S_BR);
        b.sBits = br < 0.01f ? 0.0f : std::exp2(15.0f - br * 14.0f);
    }
    if (v.s2On && v.smp2) {
        b.s2Rate = v.smp2->rate / sr * std::exp2((eff(v, TP_X_TUN) - 0.5f) * 4.0f) * v.pitch;
        b.s2Lev = eff(v, TP_X_LEV);
    }
    const float srr = eff(v, TP_X_SRR);
    b.srr = srr < 0.005f ? 1.0f : std::exp2(-srr * 7.0f);   /* down to 1/128 of the rate */
    const float bh = eff(v, TP_X_BWH), bl = eff(v, TP_X_BWL);
    b.bwH = bh < 0.005f ? 0.0f : std::tan(3.14159265f * std::min(freqKnob(bh), sr * 0.45f) / sr);
    b.bwL = bl > 0.995f ? 0.0f : std::tan(3.14159265f * std::min(freqKnob(bl), sr * 0.45f) / sr);
    b.bwPost = eff(v, TP_X_BWP) > 0.5f;
}

float Engine::voiceTick(Voice &v, const float *)
{
    VoiceCoef &b = v.vc;
    float x = v.synOn ? machineTick(v, b.k) : 0.0f;
    /* the sample layer */
    v.sideNow = 0.0f;
    if (v.sOn && v.smp) {
        const auto &d = v.smp->d;
        const size_t n = d.size();
        const size_t i0 = (size_t)v.spos;
        const float fr = (float)(v.spos - (double)i0);
        float s = d[std::min(i0, n - 1)] * (1.0f - fr) + d[std::min(i0 + 1, n - 1)] * fr;
        if (b.sBits > 0.0f) s = std::round(s * b.sBits) / b.sBits;
        x += s * b.sLev;
        const auto &sd = v.smp->side;
        v.sideNow = sd.size() == n ? (sd[std::min(i0, n - 1)] * (1.0f - fr) + sd[std::min(i0 + 1, n - 1)] * fr) * b.sLev : 0.0f;
        v.spos += b.sRev2 ? -b.sRate : b.sRate;
        if (!b.sRev2 && v.spos >= b.sB) { if (b.sLoop) v.spos = b.sA; else v.sOn = false; }
        if (b.sRev2 && v.spos <= b.sA) { if (b.sLoop) v.spos = b.sB; else v.sOn = false; }
    }
    if (v.s2On && v.smp2) {
        const auto &d = v.smp2->d;
        const size_t n = d.size(), i0 = (size_t)v.spos2;
        if (i0 + 1 >= n) v.s2On = false;
        else {
            const float fr = (float)(v.spos2 - (double)i0);
            x += (d[i0] * (1.0f - fr) + d[i0 + 1] * fr) * b.s2Lev;
            v.spos2 += b.s2Rate;
        }
    }
    /* sample-rate reduction: the samples held for a while (the machines stay analog) */
    if (b.srr < 1.0f) {
        v.srrPh += b.srr;
        if (v.srrPh >= 1.0f) { v.srrPh -= 1.0f; v.srrHold = x; }
        x = v.srrHold;
    }
    v.srcAbs = std::fabs(x);
    x *= 0.35f + 0.65f * v.vel;
    /* the overdrive */
    if (b.ovr > 0.003f) {
        const float g = 1.0f + b.ovr * 14.0f;
        x = satAA(g * x + 0.08f * b.ovr, v.odPrev) - std::tanh(0.08f * b.ovr);
        x *= 1.0f / (0.75f + 0.25f * std::sqrt(g));
    }
    /* the filter envelope: attack, decay to sustain while the note lasts, then release */
    if (v.gate) {
        v.gateLeft -= v.dt;
        if (v.gateLeft <= 0.0f) { v.gate = false; if (v.fstage < 3) v.fstage = 3; }
    }
    switch (v.fstage) {
    case 0: v.fenv += b.fAtk > 0.0f ? v.dt / b.fAtk : 1.0f; if (v.fenv >= 1.0f) { v.fenv = 1.0f; v.fstage = 1; } break;
    case 1: v.fenv = b.fSus + (v.fenv - b.fSus) * b.fDec; break;
    case 3: v.fenv *= b.fRel; break;
    default: break;
    }
    /* the base-width filter: a clean HP/LP pair before (PRE) or after (POST) the analog filter */
    auto bw = [&](float in) {
        float lp, bp, hp;
        if (b.bwH > 0.0f) { v.bwHp.tick(in, b.bwH, 1.414f, lp, bp, hp); in = hp; }
        if (b.bwL > 0.0f) { v.bwLp.tick(in, b.bwL, 1.414f, lp, bp, hp); in = lp; }
        return in;
    };
    if (!b.bwPost) x = bw(x);
    /* the multimode filter (a hair of drive in front, like the analog part) */
    float y = x;
    if (!(b.ftype == F_LP2 && b.cut >= 19000.0f && std::fabs(b.fenvAmt) < 0.01f)) {
        const float target = std::min(b.cut * std::exp2(b.fenvAmt * v.fenv), sr * 0.45f);
        v.cutSm = v.cutSm < 0.0f ? target : v.cutSm + 0.12f * (target - v.cutSm);
        const float g = std::tan(3.14159265f * std::max(v.cutSm, 16.0f) / sr);
        const float kq = 2.0f - 1.96f * b.res;
        float lp, bp, hp;
        const float xi = std::tanh(x * 0.7f) * 1.4286f;
        v.filt.tick(xi, g, kq, lp, bp, hp);
        const float a1 = g / (1.0f + g);
        switch (b.ftype) {
        case F_LP2: y = lp; break;
        case F_LP1: v.lp1 += 2.0f * a1 * (xi - v.lp1); y = v.lp1; break;
        case F_BP: y = bp * kq; break;
        case F_HP1: v.hp1 += 2.0f * a1 * (xi - v.hp1); y = xi - v.hp1; break;
        case F_HP2: y = hp; break;
        case F_BS: y = lp + hp; break;
        default: y = xi + bp * kq * 2.0f; break;
        }
    } else v.cutSm = -1.0f;
    if (b.bwPost) y = bw(y);
    /* the amp envelope: attack, hold, decay */
    switch (v.astage) {
    case 0:
        v.aenv += b.aAtk > 0.0f ? v.dt / b.aAtk : 1.0f;
        if (v.aenv >= 1.0f) { v.aenv = 1.0f; v.astage = 1; v.ahold = 0.0f; }
        break;
    case 1:
        v.ahold += v.dt;
        if (v.ahold >= b.aHld) v.astage = 2;
        break;
    case 2: v.aenv *= b.aDec; break;
    default: break;
    }
    y *= v.aenv;
    /* the transistor VCA: soft, a little lopsided, harder with the circuit's age, the supply sagging under load;
       antiderivative anti-aliased, so the drive stays smooth up high */
    {
        const float g = b.satG * (1.0f - 0.08f * load * gp(G_AGE));
        y = satAA(g * y + 0.04f * y * y * g, v.satPrev) / g;
    }
    /* the circuit's own hiss, through the VCA, and a hair of its neighbour leaking in */
    v.clean = y * b.vol;   /* (without the hiss: what tells the voice it has gone quiet) */
    y += (v.noise() * b.hiss + v.xtalk * b.xtalk) * v.aenv;
    y *= b.vol;
    v.sideOut = v.sideNow * v.aenv * b.vol;   /* the stereo sample's width, with the voice's envelope and level */
    v.t += v.dt;
    return y;
}

/* ---------- the block ---------- */

void Engine::panic()
{
    for (auto &v : voice) { v.active = false; v.tailFade = 0.0f; v.tailOut = v.tailSide = v.lastY = v.lastSide = 0.0f; v.slDur = 0.0f; }
    std::fill(dlyL.begin(), dlyL.end(), 0.0f);
    std::fill(dlyR.begin(), dlyR.end(), 0.0f);
    for (auto &l : rev.line) std::fill(l.begin(), l.end(), 0.0f);
    std::fill(rev.pre.begin(), rev.pre.end(), 0.0f);
    for (float &x : rev.lp) x = 0.0f;
    for (float &x : rev.hs) x = 0.0f;
    rev.hpL = rev.hpR = rev.lpL = rev.lpR = 0.0f;
    dlyHL = dlyHR = dlyLL = dlyLR = 0.0f;
    clkEnv = 0.0f;
    dcL = dcR = dcXL = dcXR = 0.0f;
    cmpEnv = 0.0f; cmpGain = 1.0f; scState = scState2 = 0.0f;
}

void Engine::process(float *L, float *R, int n, const Transport &tr, float *const *vout)
{
    if (panicReq.exchange(false)) panic();
    if (n <= 0) return;
    const double endPpq = std::isnan(tr.end) ? tr.ppq + n * tr.bpm / 60.0 / sr : tr.end, bps = (endPpq - tr.ppq) / n;
    auto beatAt = [&](int i) { return i >= n ? endPpq : tr.ppq + (double)i * bps; };   /* (every seam has one value) */
    for (int off = 0; off < n;) {
        const int m = std::min(MAXBLOCK, n - off);
        Transport t2 = tr;
        t2.ppq = beatAt(off); t2.end = beatAt(off + m);
        lastBpm = tr.bpm > 0 ? tr.bpm : 120.0;
        schedule(m, t2);
        /* nothing plays and the effects have rung out: no work at all (only the LFOs' clocks keep going) */
        bool any = !evs.empty();
        const bool clk = tr.playing && gp(G_CLICK) > 0.5f;
        any = any || clk || clkEnv > 1.0e-4f;
        for (const auto &v : voice) any = any || v.active || v.tailFade > 0.0f;
        if (!any && idleSamples > (long)(sr * 12.0f)) {
            std::fill(L + off, L + off + m, 0.0f);
            std::fill(R + off, R + off + m, 0.0f);
            if (vout) for (int i = 0; i < NVOICE * 2; ++i) if (vout[i]) std::fill(vout[i] + off, vout[i] + off + m, 0.0f);
            for (auto &l : level) l.store(l.load() * 0.85f);
            mainLevel.store(0.0f);
            off += m;
            continue;
        }
        if (any) idleSamples = 0;
        size_t ei = 0;
        std::fill(bufML.begin(), bufML.begin() + m, 0.0f);
        std::fill(bufKey.begin(), bufKey.begin() + m, 0.0f);
        std::fill(bufMR.begin(), bufMR.begin() + m, 0.0f);
        std::fill(bufDL.begin(), bufDL.begin() + m, 0.0f);
        std::fill(bufRL.begin(), bufRL.begin() + m, 0.0f);
        float *vo[NVOICE * 2] = {};
        if (vout)
            for (int i = 0; i < NVOICE * 2; ++i) {
                vo[i] = vout[i] ? vout[i] + off : nullptr;
                if (vo[i]) std::fill(vo[i], vo[i] + m, 0.0f);
            }
        float peak[NVOICE] = {};
        for (int c0 = 0; c0 < m; c0 += CHUNK) {
            const int c1 = std::min(m, c0 + CHUNK);
            runLfos(c1 - c0, t2);
            /* the analog part: warming up, each voice wandering slowly, the supply's load, the crosstalk */
            {
                const float sec = (float)(c1 - c0) / sr;
                warm *= std::exp(-sec / 40.0f);
                float ld = 0.0f;
                for (auto &v : voice) {
                    v.driftLeft -= sec;
                    if (v.driftLeft <= 0.0f) { v.driftTo = 4.0f * v.noise(); v.driftLeft = 1.5f + 3.0f * v.uni(); }
                    v.drift += (v.driftTo - v.drift) * std::min(1.0f, sec * 0.6f);
                    if (v.active) ld += v.aenv * v.vel;
                }
                load = std::min(1.0f, ld / 4.0f);
            }
            for (auto &v : voice) if (v.active) { runSlide(v, (float)(c1 - c0) / sr); voiceBlock(v); }
            for (int i = c0; i < c1; ++i) {
                while (ei < evs.size() && evs[ei].pos <= i) {
                    const Ev &e = evs[ei++];
                    curPos = off + i;
                    fire(e.track, e.step, e.k, e.curve, e.retrig);
                    Voice &v = voice[voiceOf(e.track)];
                    if (v.active) voiceBlock(v);
                }
                for (int vi = 0; vi < NTR; ++vi) {
                    Voice &v = voice[vi];
                    if (!v.active && v.tailFade <= 0.0f) continue;
                    const int oi = v.track >= 0 ? TR_VOICE[v.track] : 0;   /* its output pair */
                    v.xtalk = voice[(vi + 1) % NTR].lastY;   /* the neighbour's last sample */
                    float y = v.active ? voiceTick(v, nullptr) : 0.0f;
                    float sw = v.active ? v.sideOut : 0.0f;
                    if (v.tailFade > 0.0f) {
                        y += v.tailOut * v.tailFade;
                        sw += v.tailSide * v.tailFade;
                        v.tailFade -= 1.0f / (0.003f * sr);
                    }
                    v.lastY = y;
                    v.lastSide = sw;
                    const VoiceCoef &b = v.vc;
                    const float l = y * b.panL + sw, r = y * b.panR - sw;   /* (+ a stereo sample's side) */
                    if (vo[2 * oi]) { vo[2 * oi][i] += l; if (vo[2 * oi + 1]) vo[2 * oi + 1][i] += r; }
                    if (!vo[2 * oi] || outsAlsoMix) { bufML[(size_t)i] += l; bufMR[(size_t)i] += r; }
                    if (v.track == cmpKey) bufKey[(size_t)i] += y;
                    bufDL[(size_t)i] += y * b.sDel;
                    bufRL[(size_t)i] += y * b.sRev;
                    peak[oi] = std::max(peak[oi], std::fabs(y));
                    /* a voice that has gone quiet stops (no work when nothing plays) */
                    if (v.active) {
                        if (v.srcAbs < 5.0e-5f && std::fabs(v.clean) < 5.0e-5f && v.t > 0.05f + b.aAtk && !(v.sOn && b.sLoop) && !v.s2On) v.quiet += v.dt;
                        else v.quiet = 0.0f;
                        if (v.quiet > 0.08f || (v.astage == 2 && v.aenv < 1.0e-5f)) v.active = false;
                    }
                }
            }
        }
        /* the click track: a short blip on every beat, a higher one on the bar */
        if (clk || clkEnv > 1.0e-4f) {
            const float vol = 0.35f * gp(G_CLKVOL), dec = std::exp(-1.0f / (0.014f * sr));
            for (int i = 0; i < m; ++i) {
                if (clk) {
                    const double q0 = beatAt(off + i), q1 = beatAt(off + i + 1);
                    const double bt = std::ceil(q0);
                    if (bt < q1) {
                        const long beat = (long)bt;
                        clkEnv = 1.0f; clkPh = 0.0; clkF = beat % 4 == 0 ? 2000.0f : 1200.0f;
                    }
                }
                if (clkEnv > 1.0e-4f) {
                    const float y = (float)std::sin(clkPh) * clkEnv * vol;
                    clkPh += 6.283185307 * clkF / sr;
                    clkEnv *= dec;
                    bufML[(size_t)i] += y; bufMR[(size_t)i] += y;
                }
            }
        }
        for (int vi = 0; vi < NVOICE; ++vi) level[vi].store(std::max(peak[vi], level[vi].load() * 0.85f));
        fxBlock(L + off, R + off, m, lastBpm);
        float pk = 0.0f;
        for (int i = 0; i < m; ++i) pk = std::max(pk, std::fabs(L[off + i]) + std::fabs(R[off + i]));
        idleSamples = pk < 1.0e-5f ? idleSamples + m : 0;
        off += m;
    }
}

/* ---------- the FX track ---------- */

void Engine::fxBlock(float *L, float *R, int n, double bpm)
{
    /* the delay: TIM in 128ths (32 = a beat), ping-pong or panned by WID, filters and overdrive in the loop */
    const float tim = std::max(1.0f, fxEff(G_DLY_TIM) * 127.0f);
    const float target = std::min((float)(tim / 32.0 * 60.0 / bpm * sr), (float)dlyL.size() - 4.0f);
    if (dlyTime < 0.0f) dlyTime = target;
    const bool pp = gp(G_DLY_X) > 0.5f;
    const float wid = bip(fxEff(G_DLY_WID));
    const float fdb = fxEff(G_DLY_FDB) * 1.05f;
    const float hpA = lpA(freqKnob(fxEff(G_DLY_HPF)), sr), lpAa = lpA(freqKnob(fxEff(G_DLY_LPF)), sr);
    const float dRev = fxEff(G_DLY_REV), dVol = fxEff(G_DLY_VOL);
    const float dov = gp(G_DIS_DOV);
    const int N = (int)dlyL.size();
    /* the reverb */
    const float decv = fxEff(G_REV_DEC);
    const float rt60 = decv >= 0.995f ? 1.0e4f : 0.25f * std::pow(80.0f, decv);
    float rg[8];
    for (int i = 0; i < 8; ++i) rg[i] = std::pow(10.0f, -3.0f * (float)rev.len[i] / (rt60 * sr));
    const float shA = lpA(freqKnob(fxEff(G_REV_FRQ)), sr), shG = fxEff(G_REV_GAI);
    const float rhA = lpA(freqKnob(fxEff(G_REV_HPF)), sr), rlA = lpA(freqKnob(fxEff(G_REV_LPF)), sr);
    const int pre = std::max(1, (int)(fxEff(G_REV_PRE) * 0.5f * sr));
    const float rVol = fxEff(G_REV_VOL);
    const int PN = (int)rev.pre.size();
    /* the distortion and the compressor */
    const float amt = fxEff(G_DIS_AMT), sym = bip(fxEff(G_DIS_SYM)) * 0.5f;
    const float dg = 1.0f + amt * 20.0f;
    const bool delPost = gp(G_DIS_DEL) > 0.5f, revPost = gp(G_DIS_REV) > 0.5f;
    const float thr = -48.0f * (1.0f - fxEff(G_CMP_THR));
    static const float RAT[4] = {2.0f, 4.0f, 8.0f, 1000.0f};
    const float ratio = RAT[choiceIndex(gp(G_CMP_RAT), 4)];
    const float cAtk = co(0.00003f * std::pow(1000.0f, fxEff(G_CMP_ATK)), sr);
    const float relv = fxEff(G_CMP_REL);
    const float cRel = co(relv > 0.95f ? 0.25f : 0.1f + 1.9f * relv, sr);
    const float mup = std::pow(10.0f, fxEff(G_CMP_MUP) * 24.0f / 20.0f);
    const int seq = choiceIndex(gp(G_CMP_SEQ), 4);
    const float cMix = fxEff(G_CMP_MIX), cVol = fxEff(G_CMP_VOL) * 1.25f;
    const float vol = gp(G_VOLUME) * 1.25f;
    const float scA = lpA(seq == 3 ? 1200.0f : 200.0f, sr);
    const float relLim = co(0.08f, sr);
    float grMax = 0.0f;
    for (int i = 0; i < n; ++i) {
        /* delay */
        const float dGain = swtd_dl_move(&dlyTime, &dlyDip, target, 0.0005f, 1.0f, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
        float rp = (float)dlyW - dlyTime;
        while (rp < 0.0f) rp += (float)N;
        if (rp >= (float)N) rp = 0.0f;   /* (a hair below 0 rounds up to N) */
        const int r0 = (int)rp;
        const float fr = rp - (float)r0;
        const int r1 = (r0 + 1) % N;
        const float yl = (dlyL[(size_t)r0] * (1.0f - fr) + dlyL[(size_t)r1] * fr) * dGain;
        const float yr = (dlyR[(size_t)r0] * (1.0f - fr) + dlyR[(size_t)r1] * fr) * dGain;
        auto loopF = [&](float x, float &h, float &l) {
            l += lpAa * (x - l);
            h += hpA * (l - h);
            float o = l - h;
            if (dov > 0.003f) o = std::tanh(o * (1.0f + dov * 8.0f)) / (1.0f + dov * 2.0f);
            else o = std::tanh(o);
            return o;
        };
        const float fl = loopF(yl, dlyHL, dlyLL), frr = loopF(yr, dlyHR, dlyLR);
        const float in = bufDL[(size_t)i];
        if (pp) {
            dlyL[(size_t)dlyW] = in + frr * fdb;
            dlyR[(size_t)dlyW] = fl * fdb;
        } else {
            dlyL[(size_t)dlyW] = in + fl * fdb;
            dlyR[(size_t)dlyW] = in + frr * fdb;
        }
        dlyW = (dlyW + 1) % N;
        float dL, dR;
        if (pp) { const float w = std::fabs(wid); dL = fl * (0.5f + 0.5f * w) + frr * (0.5f - 0.5f * w); dR = frr * (0.5f + 0.5f * w) + fl * (0.5f - 0.5f * w); }
        else { const float pan = wid * 0.5f + 0.5f; dL = fl * std::cos(pan * 1.5707963f) * 1.4142f; dR = frr * std::sin(pan * 1.5707963f) * 1.4142f; }
        dL *= dVol; dR *= dVol;
        /* reverb: pre-delay, an eight-line feedback network, the shelf in the loop */
        const float rin = bufRL[(size_t)i] + (dL + dR) * 0.5f * dRev;
        rev.pre[(size_t)rev.preW] = rin;
        int pr = rev.preW - pre;
        if (pr < 0) pr += PN;
        const float xin = rev.pre[(size_t)pr];
        rev.preW = (rev.preW + 1) % PN;
        float o[8];
        for (int j = 0; j < 8; ++j) o[j] = rev.line[j][(size_t)rev.pos[j]];
        /* Hadamard mixing */
        float h[8];
        for (int j = 0; j < 8; ++j) h[j] = o[j];
        for (int s = 1; s < 8; s <<= 1)
            for (int j = 0; j < 8; j += 2 * s)
                for (int q = j; q < j + s; ++q) { const float a = h[q], b = h[q + s]; h[q] = a + b; h[q + s] = a - b; }
        for (int j = 0; j < 8; ++j) {
            float x = h[j] * 0.35355339f * rg[j];
            rev.hs[j] += shA * (x - rev.hs[j]);
            x = rev.hs[j] + (x - rev.hs[j]) * shG;
            rev.line[j][(size_t)rev.pos[j]] = x + xin * (j & 1 ? -0.5f : 0.5f);
            if (++rev.pos[j] >= rev.len[j]) rev.pos[j] = 0;
        }
        float rL = (o[0] + o[2] + o[4] + o[6]) * 0.5f, rR = (o[1] + o[3] + o[5] + o[7]) * 0.5f;
        rev.lpL += rlA * (rL - rev.lpL); rev.lpR += rlA * (rR - rev.lpR);
        rev.hpL += rhA * (rev.lpL - rev.hpL); rev.hpR += rhA * (rev.lpR - rev.hpR);
        rL = (rev.lpL - rev.hpL) * rVol; rR = (rev.lpR - rev.hpR) * rVol;
        /* the main bus */
        float mL = bufML[(size_t)i], mR = bufMR[(size_t)i];
        if (!delPost) { mL += dL; mR += dR; }
        if (!revPost) { mL += rL; mR += rR; }
        if (amt > 0.002f) {
            const float o0 = std::tanh(dg * sym);
            const float gc = 1.0f / (1.0f + amt * 2.5f);
            mL = (std::tanh(dg * (mL + sym)) - o0) * gc;
            mR = (std::tanh(dg * (mR + sym)) - o0) * gc;
        }
        /* compressor (with its side-chain EQ) */
        float sc = cmpKey >= 0 && cmpKey < NTR ? bufKey[(size_t)i] : 0.5f * (mL + mR);
        if (seq == 1) sc = (scState += scA * (sc - scState));
        else if (seq == 2 || seq == 3) { scState += scA * (sc - scState); sc -= scState; }
        const float lv = 20.0f * std::log10(std::fabs(sc) + 1.0e-9f);
        cmpEnv = lv > cmpEnv ? cAtk * cmpEnv + (1.0f - cAtk) * lv : cRel * cmpEnv + (1.0f - cRel) * lv;
        const float gr = cmpEnv > thr ? (cmpEnv - thr) * (1.0f - 1.0f / ratio) : 0.0f;
        const float cg = std::pow(10.0f, -gr / 20.0f) * mup;
        grMax = std::max(grMax, gr * cMix);
        mL = (mL * (1.0f - cMix) + mL * cg * cMix) * cVol;
        mR = (mR * (1.0f - cMix) + mR * cg * cMix) * cVol;
        if (delPost) { mL += dL; mR += dR; }
        if (revPost) { mL += rL; mR += rR; }
        mL *= vol; mR *= vol;
        /* hearing safety: no DC, no broken numbers, nothing above -3 dBFS */
        dcXL += 0.0005f * (mL - dcXL); dcXR += 0.0005f * (mR - dcXR);
        mL -= dcXL; mR -= dcXR;
        if (!std::isfinite(mL) || !std::isfinite(mR)) {
            mL = mR = 0.0f;
            prepare(sr);
            return;
        }
        const float pk = std::max(std::fabs(mL), std::fabs(mR));
        const float need = pk > 0.7079f ? 0.7079f / pk : 1.0f;
        limGain = need < limGain ? need : limGain * relLim + (1.0f - relLim) * 1.0f;
        if (limGain > need) limGain = need;
        L[i] = mL * limGain;
        R[i] = mR * limGain;
    }
    float pk = 0.0f;
    for (int i = 0; i < n; ++i) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
    mainLevel.store(std::max(pk, mainLevel.load() * 0.85f));
    gainReduction.store(std::max(grMax, gainReduction.load() * 0.9f));
}
/* the hits in a sample: its loudness in 5 ms steps (log), a hit where it jumps by 9 dB or more above the last
   30 ms and is not just quiet noise; at least 40 ms apart, at most 64, the first always at the start */
void findOnsets(SampleData &s)
{
    s.onsets.clear();
    s.onsets.push_back(0.0f);
    const size_t n = s.d.size();
    const int hop = std::max(1, (int)(s.rate * 0.005f));
    const size_t nh = n / (size_t)hop;
    if (nh < 4) return;
    std::vector<float> db(nh);
    float peak = 1.0e-9f;
    for (size_t h = 0; h < nh; ++h) {
        double e = 0.0;
        for (int k = 0; k < hop; ++k) { const float x = s.d[h * (size_t)hop + (size_t)k]; e += (double)x * x; }
        const float rms = (float)std::sqrt(e / hop) + 1.0e-9f;
        peak = std::max(peak, rms);
        db[h] = 20.0f * std::log10(rms);
    }
    const float floorDb = 20.0f * std::log10(peak) - 40.0f;     /* quieter than this: no hit */
    const size_t gap = (size_t)std::max(1.0f, 0.040f / 0.005f), look = 6;
    size_t last = 0;
    for (size_t h = 1; h < nh && s.onsets.size() < 64; ++h) {
        if (db[h] < floorDb || h - last < gap) continue;
        float before = db[h - 1];
        for (size_t k = 2; k <= look && k <= h; ++k) before = std::min(before, db[h - k]);
        if (db[h] - before < 9.0f) continue;
        /* the hit's start: the first sample clearly above the quiet before it */
        const float thr = 1.4f * std::pow(10.0f, (before + 6.0f) / 20.0f);
        size_t pos = h * (size_t)hop;
        for (size_t i = (h - 1) * (size_t)hop; i < std::min(n, (h + 1) * (size_t)hop); ++i)
            if (std::fabs(s.d[i]) > thr) { pos = i; break; }
        pos = pos > 64 ? pos - 64 : 0;                          /* a little before it: the attack stays whole */
        if (pos <= (size_t)(s.onsets.back() * (float)(n - 1)) + gap * (size_t)hop / 2) { last = h; continue; }
        s.onsets.push_back((float)pos / (float)(n - 1));
        last = h;
    }
}

} // namespace hz

