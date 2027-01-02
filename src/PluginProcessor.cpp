/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdLink.h"
#include "PluginEditor.h"
#include <cmath>
#include <cstring>

using namespace hz;

namespace
{
const float NaNf = std::numeric_limits<float>::quiet_NaN();
double bpmOf(float v) { return 30.0 + v * 270.0; }
/* the output buses: the main out, then one pair per voice as on the hardware's back */
const char *const OUT_NAME[NVOICE] = {"BD", "SD", "RS-CP", "BT", "LT", "MT-HT", "CH-OH", "CY-CB"};
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout HzProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < numParams(); ++p) {
        const ParamDef &d = hz::params()[(size_t)p];
        juce::ParameterID id{d.id, 1};
        if (d.kind == K_ONOFF) {
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, d.def >= 0.5f));
            continue;
        }
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            id, d.name, juce::NormalisableRange<float>(0.0f, 1.0f, d.steps > 1 ? 1.0f / (float)(d.steps - 1) : 0.0f), d.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([p](float v, int) { return juce::String(paramText(p, v)); })));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sep_outs", 1}, "Separate Outs", false));
    return layout;
}

juce::AudioProcessor::BusesProperties HzProcessor::buses()
{
    BusesProperties b;
    b = b.withOutput("Main", juce::AudioChannelSet::stereo(), true);
    /* SAMPLING: an optional input (off unless the host's side-chain is switched on), so the plugin stays an instrument */
    b = b.withInput("Sidechain", juce::AudioChannelSet::stereo(), false);
    for (int v = 0; v < NVOICE; ++v)
        b = b.withOutput(juce::String(OUT_NAME[v]) + " Out", juce::AudioChannelSet::stereo(), false);
    return b;
}

HzProcessor::HzProcessor()
    : AudioProcessor(buses()), apvts(*this, nullptr, "HERZRASEN", createLayout()), engine(std::make_unique<Engine>())
{
    for (auto &e : encParam) e.store(-1);
    resetMidiTracks();
    params.resize((size_t)numParams());
    for (int p = 0; p < numParams(); ++p)
        params[(size_t)p] = apvts.getParameter(hz::params()[(size_t)p].id);
    for (int t = 0; t < NTR; ++t) { stepNow[t].store(-1); flashUntil[t].store(0); }
    for (auto &m : sceneMute) m.store(0);
    for (auto &l : level) l.store(0.0f);
    for (auto &a : perfAmt) a.store(0.0f);
    for (auto &s : scene) for (auto &t : s) for (float &x : t) x = NaNf;
    std::memset(perf, 0, sizeof perf);
    pats.resize(NPAT);
    engine->prepare(48000.0f);
    loadUserPresets();
    factoryProject(0);
    storeKit();
}

/* ------------------------------------------------------------------------------------------ the values */
void HzProcessor::setValue(int p, float v)
{
    if (auto *pr = param(p)) {
        swtd::gestureBegin(pr);
        pr->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v));
        swtd::gestureEnd(pr);
    }
}

int HzProcessor::machineOf(int t) const
{
    const auto &ml = machinesFor(t);
    return ml[(size_t)choiceIndex(value(pidx(t, TP_MACH)), (int)ml.size())];
}

void HzProcessor::setMachine(int t, int m)
{
    const auto &ml = machinesFor(t);
    for (size_t i = 0; i < ml.size(); ++i)
        if (ml[i] == m) {
            setValue(pidx(t, TP_MACH), choiceValue((int)i, (int)ml.size()));
            for (int k = 0; k < 8; ++k) setValue(pidx(t, TP_SRC0 + k), MACH_DEF[m][k]);
            return;
        }
}

/* ------------------------------------------------------------------------------------------ the patterns */
Pattern HzProcessor::pattern(int i) const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return pats[(size_t)juce::jlimit(0, NPAT - 1, i)];
}

void HzProcessor::setPattern(int i, const Pattern &p)
{
    {
        const juce::SpinLock::ScopedLockType l(lock);
        pats[(size_t)juce::jlimit(0, NPAT - 1, i)] = p;
    }
    ++patVersion;
}

void HzProcessor::editCurrent(const std::function<void(Pattern &)> &f, const juce::String &what)
{
    editPattern(curPat.load(), f, what);
}

void HzProcessor::editPattern(int i, const std::function<void(Pattern &)> &f, const juce::String &what)
{
    i = juce::jlimit(0, NPAT - 1, i);
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (undoStack.empty() || now - lastUndoPush > 500 || undoStack.back().first != i) {
            undoStack.emplace_back(i, pattern(i));
            undoLabels.push_back(what);
            if (undoStack.size() > 64) { undoStack.erase(undoStack.begin()); undoLabels.erase(undoLabels.begin()); }
            redoStack.clear();
            redoLabels.clear();
        }
        lastUndoPush = now;
    }
    {
        const juce::SpinLock::ScopedLockType l(lock);
        f(pats[(size_t)i]);
    }
    ++patVersion;
}

bool HzProcessor::copyPattern(int from, int to)
{
    if (from < 0 || from >= NPAT || to < 0 || to >= NPAT || from == to) return false;
    const Pattern src = pattern(from);
    lastUndoPush = 0;   /* a paste is always its own undo step */
    editPattern(to, [&](Pattern &p) { p = src; }, "PATTERN " + patName(from) + " > " + patName(to));
    return true;
}

bool HzProcessor::pastePatternFromClip(int to)
{
    if (patClipFrom < 0 || to < 0 || to >= NPAT) return false;
    const Pattern src = patClip;
    lastUndoPush = 0;
    editPattern(to, [&](Pattern &p) { p = src; }, "PATTERN " + patName(patClipFrom) + " > " + patName(to));
    return true;
}

bool HzProcessor::undo()
{
    if (undoStack.empty()) return false;
    const auto [i, p] = undoStack.back();
    undoStack.pop_back();
    redoStack.emplace_back(i, pattern(i));
    redoLabels.push_back(undoLabels.empty() ? juce::String("EDIT") : undoLabels.back());
    if (!undoLabels.empty()) undoLabels.pop_back();
    {
        const juce::SpinLock::ScopedLockType l(lock);
        pats[(size_t)i] = p;
    }
    ++patVersion;
    lastUndoPush = 0;
    return true;
}

bool HzProcessor::redo()
{
    if (redoStack.empty()) return false;
    const auto [i, p] = redoStack.back();
    redoStack.pop_back();
    undoStack.emplace_back(i, pattern(i));
    undoLabels.push_back(redoLabels.empty() ? juce::String("EDIT") : redoLabels.back());
    if (!redoLabels.empty()) redoLabels.pop_back();
    {
        const juce::SpinLock::ScopedLockType l(lock);
        pats[(size_t)i] = p;
    }
    ++patVersion;
    lastUndoPush = 0;
    return true;
}

uint32_t HzProcessor::silentTracks() const
{
    const uint32_t so = solos.load();
    const int sc = sceneOn.load();
    const uint32_t scm = sc >= 0 && sc < NSCENE ? sceneMute[sc].load() : 0u;
    return mutes.load() | (scm & 0xfffu) | (so != 0 ? ~so : 0u);   /* a scene's mutes come on with it */
}

juce::File HzProcessor::writePatternMidi() const
{
    const Pattern p = current();
    const uint32_t silent = silentTracks();   /* what you hear goes out: no muted tracks, with a solo only those */
    const double bpm = 30.0 + value(gidx(G_TEMPO)) * 270.0;
    juce::MidiMessageSequence seq;
    const int tpq = 96;
    int maxLen = 16;
    for (int t = 0; t < NTR; ++t) {
        if (silent & (1u << t)) continue;
        const auto &ts = p.t[t];
        const int len = juce::jmax(1, (int)ts.length);
        const double stepT = tpq * 0.25 / SPEED_VALUES[juce::jmin((int)ts.speed, 6)];
        maxLen = juce::jmax(maxLen, (int)std::lround(len * stepT / (tpq * 0.25)));
        for (int i = 0; i < len; ++i) {
            const Step &s = ts.s[i];
            if (s.type != TRIG_NOTE || s.mute) continue;
            const double at = (i + s.micro / 24.0) * stepT;
            const int vel = s.vel == 255 ? (int)std::lround(value(pidx(t, TP_T_VEL)) * 127.0f) : (int)s.vel;
            seq.addEvent(juce::MidiMessage::noteOn(10, TR_NOTE[t], (juce::uint8)juce::jlimit(1, 127, vel)), juce::jmax(0.0, at));
            seq.addEvent(juce::MidiMessage::noteOff(10, TR_NOTE[t]), juce::jmax(0.0, at) + stepT * 0.5);
        }
    }
    seq.addEvent(juce::MidiMessage::tempoMetaEvent((int)std::lround(60000000.0 / bpm)), 0.0);
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);
    const auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("HERZRASEN pattern " + juce::String(curPat.load() + 1) + ".mid");
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) mf.writeTo(os);
    return f;
}

bool HzProcessor::patternEmpty(int i) const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return pats[(size_t)juce::jlimit(0, NPAT - 1, i)].empty();
}

void HzProcessor::selectPattern(int i)
{
    i = juce::jlimit(0, NPAT - 1, i);
    if (!playing() || changeMode.load() >= 1) {
        nextPat.store(i);
        if (!playing()) { curPat.store(i); nextPat.store(-1); ++patVersion; }
        return;
    }
    nextPat.store(i);
}

void HzProcessor::setChain(const std::vector<int> &c)
{
    const juce::SpinLock::ScopedLockType l(lock);
    /* a pattern more at its end: it goes on where it is. A new chain starts with its first pattern: standing still that
       one is picked at once; while another one plays it comes next (it was left out the first time round) */
    const bool longer = chain.size() > 1 && c.size() > chain.size() && std::equal(chain.begin(), chain.end(), c.begin());
    chain = c;
    if (longer) return;
    if (chain.size() > 1 && !playing() && chain[0] != curPat.load()) { curPat.store(chain[0]); nextPat.store(-1); ++patVersion; }
    chainPos.store(chain.empty() || chain[0] == curPat.load() ? 0 : -1);
}

void HzProcessor::setSongMode(bool on)
{
    const juce::SpinLock::ScopedLockType l(lock);
    /* (from PLAY a song starts at its first row anyway) */
    if (on && playing() && !song.empty() && song.rows[(size_t)juce::jlimit(0, (int)song.rows.size() - 1, song.row)].pat != curPat.load()) {
        song.cue();
        rowPlaying = -1; rowPending = -1;
    }
    songMode.store(on);
}

void HzProcessor::resetMidiTracks()
{
    for (int i = 0; i < NTR; ++i) { sliceAuto[(size_t)i].store(0); lfoMicro[(size_t)i].store(0); }
    for (int i = 0; i < NTR; ++i) { midiMode[(size_t)i].store(0); midiCh[(size_t)i].store(i + 1); midiNote[(size_t)i].store(60); }
}

void HzProcessor::setSong(const Song &sg, bool keepPlace)
{
    const juce::SpinLock::ScopedLockType l(lock);
    const int row = song.row;
    song = sg;
    song.restart();
    if (keepPlace && !song.rows.empty()) song.row = juce::jlimit(0, (int)song.rows.size() - 1, row);
    songRowNow.store(song.row);
    rowPlaying = song.row; rowPending = -1;
    songRows.store((int)song.rows.size());
}

Song HzProcessor::songCopy() const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return song;
}

/* the pattern's length: its longest track, in 1/16 steps (at least one bar) */
static int stepsOf(const Pattern &p)
{
    float most = 16.0f;
    for (const auto &t : p.t) {
        bool any = false;
        for (int i = 0; i < t.length; ++i) any = any || t.s[i].type != TRIG_NONE;
        if (any) most = std::max(most, (float)t.length / SPEED_VALUES[std::min<int>(t.speed, 6)]);
    }
    return (int)std::ceil(most);
}

/* how long a pattern is for a host that shows it with one length: whole bars. 0: that is longer than 64 steps, or a track
   has a speed of its own - no grid of steps can show it */
static int linkRound(const Pattern &p)
{
    for (const auto &t : p.t)
        for (int i = 0; i < t.length; ++i)
            if (t.s[i].type != TRIG_NONE && SPEED_VALUES[std::min<int>(t.speed, 6)] != 1.0f) return 0;
    const int ps = stepsOf(p);
    int all = ps;
    while (all % 16 != 0 && all <= NSTEP) all += ps;
    return all <= NSTEP ? all : 0;
}
static int linkLength(const Pattern &p) { const int n = linkRound(p); return n > 0 ? n : 16; }

/* SWTD Link: every pattern in use (A01 - A16) and the song. Whether a host can lead: when it can show all that plays */
void HzProcessor::writeLink(juce::ValueTree &t) const   /* (under the lock) */
{
    std::vector<swtd::link::Pattern> ps;
    std::vector<swtd::link::Part> parts;
    const int cur = juce::jlimit(0, NPAT - 1, curPat.load());
    bool fits = linked.load() || (cur < 16 && linkRound(pats[(size_t)cur]) > 0);
    uint32_t used = cur < 16 ? 1u << cur : 0u;
    if (linked.load() && cur < 16) fits = linkRound(pats[(size_t)cur]) > 0;
    if (songMode.load())
        for (const auto &r : song.rows) {
            const auto &p = pats[(size_t)juce::jlimit(0, NPAT - 1, r.pat)];
            const int steps = (r.len > 0 ? std::min(r.len, patternSteps(p)) : patternSteps(p)) * juce::jmax(1, r.reps);
            if (r.pat >= 16 || linkRound(p) == 0 || steps % 16 != 0) { fits = false; break; }
            used |= 1u << r.pat;
            swtd::link::Part q;
            q.name = patName(r.pat); q.pattern = r.pat; q.bars = steps / 16;
            parts.push_back(q);
        }
    if (!fits) { swtd::link::extras(t, true); return; }
    auto add = [&](int i) {
        const auto &p = pats[(size_t)i];
        swtd::link::Pattern q;
        q.n = i; q.name = patName(i); q.length = linkLength(p);
        const int round = stepsOf(p);
        for (int tr = 0; tr < NTR; ++tr) {
            const auto &ts = p.t[tr];
            swtd::link::Row w;
            w.note = TR_NOTE[tr];
            for (int st = 0; st < q.length; ++st) {
                const Step &x = ts.s[(st % round) % juce::jmax(1, (int)ts.length)];
                const bool on = x.type == TRIG_NOTE && !x.mute;
                w.steps.push_back(on ? (x.vel <= 127 ? juce::jmax(1, (int)x.vel) : 100) : 0);
                w.chance.push_back(on && x.cond == C_PCT ? (int)PCT_VALUES[std::min<int>(x.condA, 20)] : 100);
            }
            q.rows.push_back(w);
        }
        ps.push_back(q);
    };
    if (cur < 16) add(cur);   /* first: without a song it is the one a host lays out */
    for (int i = 0; i < 16; ++i) if (i != cur && ((used & (1u << i)) || !pats[(size_t)i].empty())) add(i);
    t.getChildWithName(swtd::link::tag).setProperty("dawValue", "2", nullptr);
    swtd::link::extras(t, false);
    swtd::link::whole(t, ps, parts);
}

int HzProcessor::patternSteps(const Pattern &p) const { return stepsOf(p); }

/* ------------------------------------------------------------------------------------------ the kit */
void HzProcessor::storeKit()
{
    kit.resize((size_t)numParams());
    for (int p = 0; p < numParams(); ++p) kit[(size_t)p] = value(p);
}

void HzProcessor::reloadKit()
{
    if ((int)kit.size() != numParams()) return;
    for (int p = 0; p < numParams(); ++p)
        if (hz::params()[(size_t)p].track >= 0 || hz::params()[(size_t)p].tp < G_ACCENT) setValue(p, kit[(size_t)p]);
}

void HzProcessor::controlAll(int tp, float delta)
{
    for (int t = 0; t < NTR; ++t) setValue(pidx(t, tp), value(pidx(t, tp)) + delta);
}

/* ------------------------------------------------------------------------------------------ the pool */
PoolSound HzProcessor::poolSound(int i) const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return poolUi[juce::jlimit(0, NPOOL - 1, i)];
}

void HzProcessor::setPoolSound(int i, const PoolSound &s)
{
    {
        const juce::SpinLock::ScopedLockType l(lock);
        poolUi[juce::jlimit(0, NPOOL - 1, i)] = s;
    }
    ++poolVersion;
}

int HzProcessor::saveStepAsSound(int track, int step)
{
    Pattern p = current();
    const Step &st = p.t[track].s[juce::jlimit(0, NSTEP - 1, step)];
    PoolSound ps;
    ps.used = true;
    const bool pooled = st.sound >= 0 && st.sound < NPOOL && poolSound(st.sound).used;
    const PoolSound src = pooled ? poolSound(st.sound) : PoolSound();
    ps.mach = pooled ? src.mach : machineOf(track);
    for (int q = 0; q < NTP; ++q) ps.v[q] = pooled ? src.v[q] : value(pidx(track, q));
    for (const auto &l : st.lock) if (l.p < NLOCKABLE) ps.v[l.p] = l.v;
    int slotI = -1;
    {
        const juce::SpinLock::ScopedLockType l(lock);
        for (int i = 0; i < NPOOL && slotI < 0; ++i) if (!poolUi[i].used) slotI = i;
    }
    if (slotI < 0) return -1;
    std::snprintf(ps.name, sizeof ps.name, "%s %02d", TR_SHORT[track], slotI + 1);
    setPoolSound(slotI, ps);
    return slotI;
}

/* ------------------------------------------------------------------------------------------ playing */
void HzProcessor::hit(int track, float vel, int note, int rec)
{
    if (value(hz::gidx(hz::G_FIX)) > 0.5f) vel = std::max(1.0f / 127.0f, value(hz::gidx(hz::G_FIXVEL)));   /* FIXED VELOCITY */
    int a, c, b, m;
    hitFifo.prepareToWrite(1, a, c, b, m);
    if (c > 0) hits[a] = {track, vel, note, rec};
    else if (m > 0) hits[b] = {track, vel, note, rec};
    hitFifo.finishedWrite(c + m);
    flashUntil[track] = juce::Time::getMillisecondCounter() + 90;
}

void HzProcessor::setInternalPlay(bool on)
{
    internalPlay.store(on);
}

bool HzProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        auto s = layouts.outputBuses[b];
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo())
            return false;
    }
    if (layouts.inputBuses.size() > 1) return false;
    for (const auto &in : layouts.inputBuses)   /* the sampling input: off, mono or stereo */
        if (!in.isDisabled() && in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    return true;
}

void HzProcessor::prepareToPlay(double sampleRate, int block)
{
    engine->prepare((float)sampleRate);
    resBuf.assign((size_t)(sampleRate * 60.0), 0.0f);
    prevBlock.assign(16384, 0.0f);
    inMono.assign((size_t)std::max(block, 16384), 0.0f);
    outScratch.assign((size_t)(2 * NVOICE + 1) * (size_t)std::max(block, 4096), 0.0f);
    prevN = 0;
    resampleState.store(0);
    patVersionEngine = 0;
    poolVersionEngine = 0;
    internalPpq = 0.0;
}

/* SWTD Link: a voice of one of the patterns as the host has it now, or a pattern copied with everything in it */
bool HzProcessor::hostMessage(const juce::MidiMessage &m)
{
    int pn = 0, note = 0, len = 0;
    juce::uint8 vel[NSTEP], prob[NSTEP];
    const int kind = swtd::link::readHost(m, pn, note, len, vel, prob, NSTEP);
    if (kind == 0) return false;
    const juce::SpinLock::ScopedTryLockType l(lock);
    if (!l.isLocked()) return true;   /* the host sends again when it still differs */
    if (kind == 3) { pats[(size_t)note] = pats[(size_t)pn]; ++patVersion; return true; }
    int tr = -1;
    for (int i = 0; i < NTR; ++i) if (hz::TR_NOTE[i] == note) { tr = i; break; }
    if (tr < 0) return true;
    auto &p = pats[(size_t)pn];
    auto &ts = p.t[tr];
    /* a track shorter than the pattern stays short as long as the host's steps still go round in it */
    const int ps = stepsOf(p);
    bool any = false;
    for (int i = 0; i < ts.length; ++i) any = any || ts.s[i].type != TRIG_NONE;
    if (!any && ts.length > ps) ts.length = (uint8_t)ps;   /* (an empty track's length did not count so far) */
    const int own = juce::jmax(1, (int)ts.length);
    auto at = [ps](int i, int l) { return (i % ps) % juce::jmax(1, l); };
    bool round = len == linkLength(p);
    for (int i = own; i < len && round; ++i) { const int k = at(i, own); round = vel[i] == vel[k] && (vel[i] == 0 || prob[i] == prob[k]); }
    if (!round) {   /* the steps' details go along; a pattern that grows takes its other tracks with it */
        for (auto &o : p.t) {
            if (&o != &ts && len <= ps) continue;
            const int l = o.length;
            for (int i = l; i < len; ++i) o.s[i] = o.s[at(i, l)];
            o.length = (uint8_t)juce::jlimit(1, (int)NSTEP, len);
        }
    }
    for (int i = 0; i < ts.length && i < len; ++i) {
        auto &x = ts.s[i];
        const bool on = x.type == TRIG_NOTE && !x.mute;
        if (vel[i] == 0) { if (on) x.type = TRIG_NONE; continue; }
        x.type = TRIG_NOTE; x.mute = 0;
        x.vel = (uint8_t)(vel[i] == 100 && x.vel == 255 ? 255 : vel[i]);
        if (prob[i] < 100) {
            int best = 0;
            for (int k = 1; k < 21; ++k) if (std::abs((int)PCT_VALUES[k] - (int)prob[i]) < std::abs((int)PCT_VALUES[best] - (int)prob[i])) best = k;
            if (x.cond == C_NONE || x.cond == C_PCT) { x.cond = C_PCT; x.condA = (uint8_t)best; }
        } else if (x.cond == C_PCT) x.cond = C_NONE;
    }
    ++patVersion;
    return true;
}

/* a note of the host that leads: this step of that pattern, with its locks, retrig ... false: there is no such step */
bool HzProcessor::hostNote(int pn, int track, double beats)
{
    Engine &e = *engine;
    if (pn != e.hostPat || patEngine != pn) {
        const juce::SpinLock::ScopedTryLockType l(lock);
        if (!l.isLocked() || e.hostPlace(pats[(size_t)pn].t[track], pn, stepsOf(pats[(size_t)pn]), beats) < 0) return false;   /* (a key played by hand is on channel 1 as well: it changes no pattern) */
        curPat.store(pn);
        nextPat.store(-1);
        patVersionEngine = ++patVersion;
        patEngine = pn;
        e.pat = pats[(size_t)pn];
        e.hostPat = pn;
        e.hostLen = stepsOf(e.pat);
    }
    return e.hostHit(track, beats);
}

void HzProcessor::handleMidi(const juce::MidiMessage &m, double hostBeats)
{
    if (m.isSysEx() && hostMessage(m)) return;
    if (led && m.isNoteOn() && m.getChannel() >= 1 && m.getChannel() <= 16)
        for (int t = 0; t < NTR; ++t)
            if (TR_NOTE[t] == m.getNoteNumber()) {
                if (!hostNote(m.getChannel() - 1, t, hostBeats)) engine->hit(t, (float)m.getVelocity() / 127.0f);
                return;
            }
    /* SWTD Link, host -> machine: the host (D4WN in DAW mode) plays the pattern itself and sends what it plays, one
       track at a time - the own pattern follows, so the panel and the running light show what plays */
    {
        int note = 0, len = 0, v[NSTEP];
        if (swtd::link::readHostSteps(m, note, len, v, NSTEP)) {
            int tr = -1;
            for (int i = 0; i < NTR; ++i) if (hz::TR_NOTE[i] == note) { tr = i; break; }
            if (tr < 0) return;
            const juce::SpinLock::ScopedTryLockType l(lock);
            if (!l.isLocked()) return;   /* the host sends again when it still differs */
            auto &ts = pats[(size_t)juce::jlimit(0, NPAT - 1, curPat.load())].t[tr];
            ts.length = (uint8_t)juce::jlimit(1, (int)NSTEP, len);
            for (int st = 0; st < len; ++st) {
                auto &x = ts.s[st];
                const bool on = x.type == hz::TRIG_NOTE && !x.mute;
                if (v[st] > 0 && !on) { x.type = hz::TRIG_NOTE; x.mute = 0; }
                if (v[st] > 0) x.vel = (uint8_t)(v[st] == 100 && x.vel == 255 ? 255 : v[st]);
                if (v[st] == 0 && on) x.type = hz::TRIG_NONE;
            }
            ++patVersion;
            return;
        }
    }
    if (m.isController() && m.getControllerNumber() >= 16 && m.getControllerNumber() <= 23) {
        /* CC 16-23: the eight encoders, whatever page the panel shows */
        const int p = encParam[(size_t)(m.getControllerNumber() - 16)].load();
        if (p >= 0 && p < (int)params.size() && params[(size_t)p] != nullptr)
            params[(size_t)p]->setValueNotifyingHost((float)m.getControllerValue() / 127.0f);
        return;
    }
    if (m.isController() && m.getControllerNumber() == 74) {
        /* (CC 74 moves every filter around where its knob stands: it never takes the knob away) */
        ccFilter = ((float)m.getControllerValue() - 64.0f) / 64.0f;
        return;
    }
    if (!m.isNoteOn()) return;
    const int note = m.getNoteNumber();
    if (multiMap.load() && m.getChannel() >= 1 && m.getChannel() <= NTR) {
        /* MULTI MAP: channel N plays track N over the whole keyboard, C3 (60) at its own pitch */
        engine->hit(m.getChannel() - 1, (float)m.getVelocity() / 127.0f, juce::jlimit(-48, 48, note - 60));
        return;
    }
    /* the General MIDI drum map (and its neighbours), and from note 60 up the selected track played chromatically */
    for (int t = 0; t < NTR; ++t) {
        bool match = note == TR_NOTE[t] || (t == T_BD && note == 35) || (t == T_SD && note == 40) ||
                     (t == T_LT && note == 47) || (t == T_HT && note == 48) || (t == T_CH && note == 44) ||
                     (t == T_CY && (note == 57 || note == 51 || note == 59));
        if (match) engine->hit(t, (float)m.getVelocity() / 127.0f);
    }
    if (note >= 60 && note < 96) engine->hit(selTrack.load(), (float)m.getVelocity() / 127.0f, note - 72);
}

void HzProcessor::switchTo(int i)
{
    curPat.store(i);
    ++patVersion;
}

void HzProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    Engine &e = *engine;
    /* SAMPLING: the input as it comes in (before the output overwrites the same channels), mono */
    inLive = false;
    if (getBusCount(true) > 0 && getBus(true, 0)->isEnabled() && (int)inMono.size() >= n) {
        auto in = getBusBuffer(buffer, true, 0);
        const int ch = in.getNumChannels();
        if (ch > 0) {
            inLive = true;
            float pk = 0.0f;
            for (int i = 0; i < n; ++i) {
                float s = 0.0f;
                for (int c = 0; c < ch; ++c) s += in.getSample(c, i);
                inMono[(size_t)i] = s / (float)ch;
                pk = std::max(pk, std::fabs(inMono[(size_t)i]));
            }
            inPeak.store(std::max(pk, inPeak.load() * 0.9f));
        }
    }
    for (int p = 0; p < numParams(); ++p) e.setParam(p, params[(size_t)p]->getValue());

    /* the clock: the host's while it plays; else its own (the host's tempo if it has one) */
    Transport t;
    double bpm = bpmOf(value(gidx(G_TEMPO)));
    bool hostPlay = false;
    double hostPpq = 0.0;
    bool hostPos = false, jumped = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlay = pos->getIsPlaying();
            if (auto b = pos->getBpm())   /* playing with the host: always its tempo; stopped: ours once it was tapped or set */
                if (wrapperType != wrapperType_Standalone && (hostPlay || !ownTempo.load())) bpm = *b;
            if (auto q = pos->getPpqPosition()) { hostPpq = *q; hostPos = true; }
        }
    if (wrapperType == wrapperType_Standalone) hostPlay = false;
    /* DAW mode: the host plays the pattern; the own sequencer stays quiet, but the panel still follows the host */
    led = linked.load() && dawMode.load() && hostPlay && wrapperType != wrapperType_Standalone;
    e.host = led;
    dawFollow.store(dawMode.load() && !linked.load() && hostPlay && wrapperType != wrapperType_Standalone);
    const double followPpq = hostPpq;
    if (dawMode.load() && !linked.load()) { hostPlay = false; internalPlay.store(false); }   /* (linked and the host stands: PLAY plays the own pattern, to try things) */
    t.bpm = juce::jlimit(20.0, 400.0, bpm);
    const double spb = t.bpm / 60.0 / getSampleRate();
    const bool play = hostPlay || internalPlay.load();
    /* THE CLOCK. A DAW's position is only roughly the last one plus the block (rounded to ticks, a float, jitter): taken
       as it is, a step on the seam of two blocks plays twice or not at all. So every block starts exactly where the last
       one ended, small differences are made up over the next ones, and a real jump (a loop, a click in the timeline) is
       followed. */
    double clk0 = 0.0, clk1 = 0.0;   /* this block, from and to, in beats */
    if (hostPlay) {
        const double len = n * spb;
        if (!hostPos) hostPpq = clkRun ? clkNow : 0.0;   /* (a host that tells no position: counted here) */
        double err = hostPpq - clkNow;
        if (!clkRun || std::fabs(err) > 0.03 + 0.25 * len) {
            jumped = clkRun;
            /* a loop going round goes on exactly where the last block ended, one loop earlier: its first step was played
               already if that block reached past the loop's end, else it plays now. A start a hair past a step plays it. */
            const double lap = std::round((clkNow - hostPpq) * 96.0) / 96.0, grid = std::round(hostPpq * 96.0) / 96.0;
            if (jumped) clkNow = std::fabs(clkNow - lap - hostPpq) < 0.002 ? clkNow - lap : hostPpq;
            else clkNow = std::fabs(hostPpq - grid) < 0.002 ? grid : hostPpq;
            err = hostPpq - clkNow;
        }
        hostPpq = clk0 = clkNow;
        clkNow = clk1 = clk0 + len + juce::jlimit(-0.5 * len, 0.5 * len, err * juce::jmin(1.0, n / (0.05 * getSampleRate())));
    }
    clkRun = hostPlay;
    if (play && !wasPlaying) {
        internalPpq = 0.0;
        patStartPpq = hostPlay ? hostPpq : 0.0;
        if (led) {}
        else if (nextPat.load() >= 0) { switchTo(nextPat.exchange(-1)); }
        else if (songMode.load()) {            /* SONG MODE: from the first row */
            const juce::SpinLock::ScopedTryLockType lk(lock);
            if (lk.isLocked() && !song.empty()) { song.restart(); songRowNow.store(0); rowPlaying = 0; rowPending = -1; if (song.first() != curPat.load()) switchTo(song.first()); }
        }
        nextDecidedAt = -1.0;
        tempBack = -1; autoNext = false;
    }
    if (!play && wasPlaying && tempBack >= 0) {   /* TEMP JUMP, stopped in it: back at once */
        nextPat.store(-1);
        curPat.store(tempBack);
        ++patVersion;
        tempBack = -1; autoNext = false;
    }
    wasPlaying = play;
    if (hostPlay) { t.playing = true; t.ppq = hostPpq; internalPlay.store(false); }
    else if (internalPlay.load()) { t.playing = true; t.ppq = clk0 = internalPpq; clk1 = clk0 + n * spb; }
    int cutAt = -1;             /* the queued pattern takes over inside this block, at this sample */
    double cutPpq = 0.0;
    const double spbNow = n > 0 && t.playing ? (clk1 - clk0) / n : spb;
    hostPlaying.store(hostPlay);
    bpmNow.store((float)t.bpm);

    /* the patterns: the one that plays; at its end the queued one (or the chain's next) takes over */
    {
        const juce::SpinLock::ScopedTryLockType lk(lock);
        if (lk.isLocked()) {
            if (led) {
                const int len = linkLength(pats[(size_t)curPat.load()]);
                patSteps.store(len);
                patPos.store((int)((long)std::floor(clk0 * 4.0 + 1.0e-6) % len));
            }
            else if (play) {
                int steps = patternSteps(pats[(size_t)curPat.load()]);
                /* SONG: a row with a length plays only that many steps of its pattern */
                if (songMode.load() && rowPlaying >= 0 && rowPlaying < (int)song.rows.size() && song.rows[(size_t)rowPlaying].len > 0)
                    steps = std::min(steps, song.rows[(size_t)rowPlaying].len);
                const double len = steps * 0.25;
                e.passBeats = len;
                int want = nextPat.load();
                if (want < 0) autoNext = false;
                if (want < 0 && tempBack >= 0 && clk1 - patStartPpq >= len) {   /* TEMP JUMP: played once, back */
                    want = tempBack;
                    tempBack = -1;
                    autoNext = true;
                    if (want != curPat.load()) nextPat.store(want); else want = -1;
                    nextDecidedAt = patStartPpq;
                }
                /* near the end: the chain or the song picks the next pattern - once per pass (also when it is the same one) */
                if (want < 0 && clk1 - patStartPpq >= len && nextDecidedAt != patStartPpq) {
                    if (songMode.load() && !song.empty()) {
                        nextDecidedAt = patStartPpq;
                        want = song.advance();
                        songRowNow.store(song.row);
                        rowPending = song.row;
                        autoNext = true;
                        if (want != curPat.load()) nextPat.store(want); else want = -1;
                    } else if (chain.size() > 1) {
                        nextDecidedAt = patStartPpq;
                        const int cp = (chainPos.load() + 1) % (int)chain.size();
                        chainPos.store(cp);
                        want = chain[(size_t)cp];
                        autoNext = true;
                        if (want != curPat.load()) nextPat.store(want); else want = -1;
                    }
                }
                const int mode = autoNext ? 0 : changeMode.load();   /* (DIRECT and TEMP are for the hand's changes) */
                if (want >= 0 && (mode >= 1 || t.ppq - patStartPpq >= len)) {
                    if (mode == 3 && tempBack < 0 && want != curPat.load()) tempBack = curPat.load();
                    curPat.store(nextPat.exchange(-1));
                    ++patVersion;
                    if (mode < 2) {
                        const double due = patStartPpq + len;   /* (a block late at most: it still starts on its beat) */
                        if (mode == 0 && t.ppq - due < 0.25) t.ppq = clk0 = due;
                        patStartPpq = t.ppq;
                        e.restart();
                    }
                    if (rowPending >= 0) { rowPlaying = rowPending; rowPending = -1; }
                }
                else if (want >= 0 && clk1 - patStartPpq > len) {   /* SEQUENTIAL: exactly at the end, inside this block */
                    cutPpq = patStartPpq + len;
                    cutAt = juce::jmax(1, (int)std::ceil((cutPpq - clk0) / spbNow - 1.0e-6));
                    if (cutAt >= n) { cutAt = -1; clk1 = cutPpq; if (hostPlay) clkNow = cutPpq; }   /* (less than a sample left: the next block starts with it) */
                }
                if (t.ppq - patStartPpq >= len && rowPending >= 0) { rowPlaying = rowPending; rowPending = -1; }   /* (the same pattern again: its next row) */
                while (t.ppq - patStartPpq >= len) { patStartPpq += len; e.rebase(len); }
                patSteps.store(steps);
                patPos.store((int)((t.ppq - patStartPpq) / 0.25));
            }
            if (patVersionEngine != patVersion.load() || patEngine != curPat.load()) {
                patVersionEngine = patVersion.load();
                patEngine = curPat.load();
                e.pat = pats[(size_t)curPat.load()];
                e.hostLen = stepsOf(e.pat);
            }
            if (poolVersionEngine != poolVersion.load()) {
                poolVersionEngine = poolVersion.load();
                for (int i = 0; i < NPOOL; ++i) e.pool[i] = poolUi[i];
            }
        }
    }
    /* the scenes and the macros (an active scene sets its knobs; the macros push theirs, scaled by the macro amount) */
    const int sc = sceneOn.load();
    const float qp = quickPerf.load();
    const float mo = morphB.empty() ? 0.0f : morph.load();
    for (int tr_ = 0; tr_ < NTR; ++tr_)
        for (int q = 0; q < NLOCKABLE; ++q) {
            e.sceneVal[tr_][q] = sc >= 0 ? scene[sc][tr_][q] : NaNf;
            float add = 0.0f;
            for (int m = 0; m < NSCENE; ++m) {
                const float a = perfAmt[m].load();
                if (a > 0.0f && perf[m][tr_][q] != 0.0f) add += perf[m][tr_][q] * a * qp;
            }
            if (mo > 0.0f) add += mo * (morphB[(size_t)pidx(tr_, q)] - value(pidx(tr_, q)));   /* KIT MORPH */
            e.perfAdd[tr_][q] = add;
        }
    e.fill.store(fillHeld.load());
    e.loopPage = loopPage.load();
    e.accentGhost = accentGhost.load();
    e.rndSlew = rndSlew.load();
    e.cmpKey = cmpKey.load();
    e.muteMask.store(silentTracks());
    if (!play) e.passBeats = e.hostLen * 0.25;   /* (the running light and hits by hand: the whole pattern, not a song row's part) */
    e.ccFilter = ccFilter;
    if (!led) t.ppq -= patStartPpq;   /* (the engine counts from the pattern's start; a host that leads: from the song's) */

    /* the outputs: the main out, and the voices whose own output is on */
    float *L = buffer.getWritePointer(0);
    float *R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    std::vector<float> monoR;
    float *outs[2 * NVOICE] = {}, *hostOut[2 * NVOICE] = {};
    bool anyOut = false;
    /* (prepareToPlay made it large enough: only a host that breaks its own word on the block size gets here) */
    if ((int)outScratch.size() < 2 * NVOICE * n + n) outScratch.assign((size_t)(2 * NVOICE * n + n), 0.0f);
    for (int v = 0; v < NVOICE; ++v) {
        auto *bus = getBus(false, 1 + v);
        if (bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() == 2) {
            const int ch0 = getChannelIndexInProcessBlockBuffer(false, 1 + v, 0);
            if (ch0 >= 2 && ch0 + 1 < buffer.getNumChannels()) {
                for (int c = 0; c < 2; ++c) {
                    hostOut[2 * v + c] = buffer.getWritePointer(ch0 + c);
                    outs[2 * v + c] = outScratch.data() + (size_t)((2 * v + c) * n);
                }
                anyOut = true;
            }
        }
    }
    if (R == nullptr) R = outScratch.data() + (size_t)(2 * NVOICE * n);
    auto *sep = apvts.getRawParameterValue("sep_outs");
    e.outsAlsoMix = !(sep != nullptr && sep->load() >= 0.5f);
    {
        int a, cnt, b, m2;
        hitFifo.prepareToRead(hitFifo.getNumReady(), a, cnt, b, m2);
        for (int i = 0; i < cnt + m2; ++i) {
            const PadHit &h = i < cnt ? hits[(size_t)(a + i)] : hits[(size_t)(b + i - cnt)];
            e.hit(h.track, h.vel, h.note);
            /* live recording: a pad played while it records goes into the pattern, on the nearest step */
            if (t.playing && liveRec.load()) {
                const int len = e.pat.t[h.track].length;
                const double sl = 0.25 / SPEED_VALUES[std::min<int>(e.pat.t[h.track].speed, 6)];
                const double pos = t.ppq / sl;
                const long near = std::lround(pos);
                const int st = (int)(((near % std::max(1, len)) + len) % std::max(1, len));
                /* QUANTIZE off (the Rytm's default): the hit keeps its micro timing */
                const bool q = value(hz::gidx(hz::G_QUANT)) > 0.5f;
                const int micro = q ? 0 : juce::jlimit(-23, 23, (int)std::lround((pos - (double)near) * 24.0));
                const juce::SpinLock::ScopedTryLockType lk(lock);
                if (lk.isLocked()) {
                    Step &s = pats[(size_t)curPat.load()].t[h.track].s[st];
                    s.type = TRIG_NOTE;
                    s.mute = 0;                  /* (what is played in is heard again, on a muted trig too) */
                    s.vel = (uint8_t)juce::jlimit(1, 127, (int)(h.vel * 127.0f));
                    s.note = (int8_t)h.rec;      /* KEYS mode: the pad's pitch */
                    s.micro = (int8_t)micro;
                    /* the trig's condition: FILL while FILL is on (as the hardware does), else the one chosen */
                    const auto rc = e.fill.load() ? RecCond{ hz::C_FILL, 0, 0, "" } : REC_CONDS[(size_t)juce::jlimit(0, NREC_COND - 1, recCond.load())];
                    s.cond = rc.c; s.condA = rc.a; s.condB = rc.b;
                    ++patVersion;
                }
            }
        }
        hitFifo.finishedRead(cnt + m2);
    }
    int at = 0;
    const int cutIdx = cutAt;
    auto beatAt = [&, cutIdx](int i) { return i <= 0 ? clk0 : i >= n ? clk1 : i == cutIdx ? cutPpq : clk0 + i * spbNow; };
    auto segNow = [&](int from, int to) {
        if (to <= from) return;
        Transport s = t;
        s.ppq = beatAt(from) - patStartPpq; s.end = beatAt(to) - patStartPpq;
        float *o[2 * NVOICE];
        for (int i = 0; i < 2 * NVOICE; ++i) o[i] = outs[i] != nullptr ? outs[i] + from : nullptr;
        e.process(L + from, R + from, to - from, s, anyOut ? o : nullptr);
        for (int k = 0; k < e.nMidiOut && nNotesNow < (int)notesNow.size(); ++k) {
            notesNow[(size_t)nNotesNow] = e.midiOut[k];
            notesNow[(size_t)nNotesNow++].pos += from;
        }
        e.nMidiOut = 0;
    };
    auto seg = [&](int from, int to) {
        if (cutAt >= from && cutAt < to && t.playing) {
            segNow(from, cutAt);
            const juce::SpinLock::ScopedTryLockType lk(lock);
            if (lk.isLocked() && nextPat.load() >= 0) {   /* (not now: the next block does it) */
                curPat.store(nextPat.exchange(-1));
                patVersionEngine = ++patVersion;
                patEngine = curPat.load();
                e.pat = pats[(size_t)patEngine];
                patStartPpq = cutPpq;
                e.restart();
                if (rowPending >= 0) { rowPlaying = rowPending; rowPending = -1; }
            }
            from = cutAt;
            cutAt = -1;
        }
        segNow(from, to);
    };
    for (int i = 0; i < NTR; ++i) {
        e.midiMode[i] = (uint8_t)midiMode[(size_t)i].load();
        e.sliceAuto[i] = (uint8_t)sliceAuto[(size_t)i].load();
        e.lfoMicro[i] = (uint8_t)lfoMicro[(size_t)i].load();
        e.midiCh[i] = (uint8_t)juce::jlimit(1, 16, midiCh[(size_t)i].load());
        e.midiNote[i] = (uint8_t)juce::jlimit(0, 127, midiNote[(size_t)i].load());
    }
    nNotesNow = 0;
    for (const auto meta : midi) {
        const int pos = juce::jlimit(0, n, meta.samplePosition);
        if (pos > at) { seg(at, pos); at = pos; }
        handleMidi(meta.getMessage(), followPpq + pos * spb);
    }
    seg(at, n);
    midi.clear();
    /* RESAMPLING: armed, it waits for the pattern's next pass, then takes one pass of the main out (mono). The clock
       sees a new pass one block late, so the last block is kept and its tail (since the pass began) goes in first. */
    if (const int rs = resampleState.load(); rs == 1 || rs == 2) {
        const double inPat = led ? std::fmod(t.ppq, juce::jmax(4, patSteps.load()) * 0.25) : t.ppq;   /* (t.ppq counts from the pattern's start already: once more was wrong after the first pass) */
        int from = 0;
        if (rs == 1) {
            from = -1;
            if (play && resLastInPat >= 0.0 && inPat < resLastInPat) {
                const int k = juce::jlimit(0, prevN, (int)std::lround(inPat / spb));
                const int steps = resSource == 1 && sampleSteps.load() > 0 ? sampleSteps.load() : patSteps.load();   /* SAMPLING: its length in steps */
                resLen = juce::jmin((int)resBuf.size(), (int)std::lround(steps * 0.25 / spb));
                resPos = 0;
                for (int i = prevN - k; i < prevN && resPos < resLen; ++i) resBuf[(size_t)resPos++] = prevBlock[(size_t)i];
                resampleState.store(2);
                from = 0;
            }
            resLastInPat = play ? inPat : -1.0;
            prevN = juce::jmin(n, (int)prevBlock.size());
            for (int i = 0; i < prevN; ++i) prevBlock[(size_t)i] = resSource == 1 ? (inLive ? inMono[(size_t)(n - prevN + i)] : 0.0f) : 0.5f * (L[n - prevN + i] + R[n - prevN + i]);
        }
        if (from >= 0 && resampleState.load() == 2) {
            for (int i = from; i < n && resPos < resLen; ++i) resBuf[(size_t)resPos++] = resSource == 1 ? (inLive ? inMono[(size_t)i] : 0.0f) : 0.5f * (L[i] + R[i]);
            if (resPos >= resLen || !play) resampleState.store(3);
        }
    }
    /* MIDI TRACKS: the notes out, each ended after its trig's length (all at once when playback stops) */
    for (int k = 0; k < nNotesNow; ++k) {
        const auto &no = notesNow[(size_t)k];
        const int pos = juce::jlimit(0, n - 1, no.pos);
        midi.addEvent(juce::MidiMessage::noteOn(no.ch, no.note, (juce::uint8)no.vel), pos);
        const int len = juce::jmax(1, (int)(no.lenSec * getSampleRate()));
        if (nOffs < (int)offs.size()) offs[(size_t)nOffs++] = NoteOff{ pos + len, (juce::uint8)no.ch, (juce::uint8)no.note };
        else midi.addEvent(juce::MidiMessage::noteOff(no.ch, no.note), pos);
    }
    for (int k = 0; k < nOffs;) {
        auto &o = offs[(size_t)k];
        if (o.left < n || !play) {
            midi.addEvent(juce::MidiMessage::noteOff(o.ch, o.note), juce::jlimit(0, n - 1, play ? o.left : 0));
            offs[(size_t)k] = offs[(size_t)--nOffs];
        } else { o.left -= n; ++k; }
    }
    for (int i = 0; i < 2 * NVOICE; ++i)
        if (hostOut[i] != nullptr && hostOut[i] != L && hostOut[i] != R)
            std::memcpy(hostOut[i], outs[i], sizeof(float) * (size_t)n);
    if (t.playing && !hostPlay) internalPpq = clk1;

    /* what the panel shows */
    for (int i = 0; i < NTR; ++i) stepNow[i].store(dawFollow.load() ? e.stepAt(i, followPpq) : e.stepNow[i].load());
    const auto f = e.flash.exchange(0);
    const auto now = juce::Time::getMillisecondCounter();
    for (int i = 0; i < NTR; ++i) if (f & (1u << i)) flashUntil[i] = now + 90;
    for (int v = 0; v < NVOICE; ++v) level[v].store(e.level[v].load());
    mainLevel.store(e.mainLevel.load());
    gainReduction.store(e.gainReduction.load());
}

/* ------------------------------------------------------------------------------------------ the samples */
int HzProcessor::loadSample(const juce::File &f, int slot)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(f.existsAsFile() ? fm.createReaderFor(f) : nullptr);
    if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples < 2) return -1;
    if (slot < 0)
        for (int i = 1 + NBUILTIN; i < NSLOT && slot < 0; ++i)
            if (samplePath[i].isEmpty() || samplePath[i] == f.getFullPathName()) slot = i;
    if (slot < 1 + NBUILTIN || slot >= NSLOT) return -1;
    /* mono, at most 60 seconds, its peak at -2 dB */
    const int len = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 60.0));
    juce::AudioBuffer<float> b((int)r->numChannels, len);
    r->read(&b, 0, len, 0, true, true);
    auto sd = std::make_shared<SampleData>();
    sd->d.resize((size_t)len);
    float pk = 1.0e-6f;
    const bool stereo = b.getNumChannels() == 2;   /* STEREO SAMPLES: the middle plays through the voice, the side beside it */
    if (stereo) sd->side.resize((size_t)len);
    for (int i = 0; i < len; ++i) {
        float s = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c) s += b.getSample(c, i);
        s /= (float)juce::jmax(1, b.getNumChannels());
        sd->d[(size_t)i] = s;
        if (stereo) sd->side[(size_t)i] = 0.5f * (b.getSample(0, i) - b.getSample(1, i));
        pk = juce::jmax(pk, std::fabs(s) + (stereo ? std::fabs(sd->side[(size_t)i]) : 0.0f));
    }
    for (float &s : sd->d) s *= 0.79f / pk;
    for (float &s : sd->side) s *= 0.79f / pk;
    sd->rate = (float)r->sampleRate;
    findOnsets(*sd);
    sd->name = f.getFileNameWithoutExtension().toUpperCase().substring(0, 12).toStdString();
    sampleStore.push_back(sd);
    samplePath[slot] = f.getFullPathName();
    engine->slot[slot].store(sd.get(), std::memory_order_release);
    return slot;
}

juce::File HzProcessor::resampleFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("HERZRASEN").getChildFile("Resampled");
}

bool HzProcessor::armResample(int track, int source)
{
    if (!playing() || resBuf.empty()) return false;
    resSource = source;
    resampleTrack.store(juce::jlimit(0, NTR - 1, track));
    resLastInPat = -1.0;
    prevN = 0;
    resampleState.store(1);
    startTimer(100);
    return true;
}

void HzProcessor::timerCallback()
{
    if (resampleState.load() != 3) { if (resampleState.load() == 0) stopTimer(); return; }
    stopTimer();
    const int len = resPos;
    resampleState.store(0);
    if (len < 64) return;
    auto dir = resampleFolder();
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile(juce::String(resSource == 1 ? "SAMPLE-" : "RESAMPLE-") + juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"), ".wav", false);
    juce::AudioBuffer<float> b(1, len);
    b.copyFrom(0, 0, resBuf.data(), len);
    {
        std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
        juce::WavAudioFormat wav;
        if (os == nullptr) return;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), getSampleRate(), 1, 24, {}, 0));
        if (w == nullptr) return;
        os.release();
        w->writeFromAudioSampleBuffer(b, 0, len);
    }
    const int t = resampleTrack.load();
    const int slotI = loadSample(f);
    if (slotI < 0) return;
    setValue(hz::pidx(t, hz::TP_S_SMP), hz::choiceValue(slotI, hz::NSLOT));
    setValue(hz::pidx(t, hz::TP_S_LEV), juce::jmax(value(hz::pidx(t, hz::TP_S_LEV)), 0.8f));
    lastResample = f.getFileNameWithoutExtension();
}

/* SAMPLE CHAINS: several sound files in one sample, each in a slice of equal length (the longest one's, padded
   with silence), as many slices as the next power of two; a WAV in Documents/HERZRASEN/Chains, then on the track
   with SLC set to fit, grid slicing. The number of files chained, -1: none was a sound file. */
int HzProcessor::makeChain(const juce::StringArray &files, int track)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::vector<std::vector<float>> parts;
    double rate = 0.0;
    for (const auto &path : files) {
        if ((int)parts.size() >= 64) break;
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(juce::File(path)));
        if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples < 2) continue;
        if (rate <= 0.0) rate = r->sampleRate;
        const int len = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 10.0));
        juce::AudioBuffer<float> b((int)r->numChannels, len);
        r->read(&b, 0, len, 0, true, true);
        std::vector<float> mono((size_t)len);
        for (int i = 0; i < len; ++i) {
            float x = 0.0f;
            for (int c = 0; c < b.getNumChannels(); ++c) x += b.getSample(c, i);
            mono[(size_t)i] = x / (float)juce::jmax(1, b.getNumChannels());
        }
        if (std::abs(r->sampleRate - rate) > 0.5) {     /* another rate: to the first file's */
            const double ratio = r->sampleRate / rate;
            std::vector<float> out((size_t)((double)len / ratio));
            juce::LagrangeInterpolator li;
            li.process(ratio, mono.data(), out.data(), (int)out.size(), len, 0);
            mono.swap(out);
        }
        parts.push_back(std::move(mono));
    }
    if (parts.empty()) return -1;
    size_t slice = 0;
    for (auto &p : parts) slice = std::max(slice, p.size());
    int slc = 1;
    while ((1 << slc) < (int)parts.size() && slc < 6) ++slc;
    const int ns = 1 << slc;
    juce::AudioBuffer<float> b(1, (int)(slice * (size_t)ns));
    b.clear();
    for (size_t i = 0; i < parts.size(); ++i)
        b.copyFrom(0, (int)(i * slice), parts[i].data(), (int)parts[i].size());
    auto dir = resampleFolder().getParentDirectory().getChildFile("Chains");
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile("CHAIN-" + juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"), ".wav", false);
    {
        std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
        if (os == nullptr) return -1;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), rate, 1, 24, {}, 0));
        if (w == nullptr) return -1;
        os.release();
        w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    const int slotI = loadSample(f);
    if (slotI < 0) return -1;
    track = juce::jlimit(0, NTR - 1, track);
    setValue(hz::pidx(track, hz::TP_S_SMP), hz::choiceValue(slotI, hz::NSLOT));
    setValue(hz::pidx(track, hz::TP_S_LEV), juce::jmax(value(hz::pidx(track, hz::TP_S_LEV)), 0.8f));
    setValue(hz::pidx(track, hz::TP_X_SLC), hz::choiceValue(slc, 7));
    setValue(hz::pidx(track, hz::TP_X_SLI), hz::choiceValue(0, 64));
    sliceAuto[(size_t)track].store(0);
    return (int)parts.size();
}

/* a sound file onto a track: into a free slot, the track plays it (level up if it was quiet). -1: not a sound file */
int HzProcessor::loadSampleToTrack(const juce::File &f, int tr)
{
    const int slotI = loadSample(f);
    if (slotI < 0) return -1;
    tr = juce::jlimit(0, NTR - 1, tr);
    setValue(hz::pidx(tr, hz::TP_S_SMP), hz::choiceValue(slotI, hz::NSLOT));
    setValue(hz::pidx(tr, hz::TP_S_LEV), juce::jmax(value(hz::pidx(tr, hz::TP_S_LEV)), 0.8f));
    selTrack.store(tr);
    return slotI;
}

juce::String HzProcessor::slotName(int slot) const
{
    if (slot <= 0) return "OFF";
    if (slot <= NBUILTIN) return BUILTIN_NAME[slot - 1];
    if (samplePath[slot].isEmpty()) return "EMPTY";
    return juce::File(samplePath[slot]).getFileNameWithoutExtension().toUpperCase().substring(0, 12);
}

/* ------------------------------------------------------------------------------------------ the state */
namespace
{
juce::String blob(const void *p, size_t n)
{
    juce::MemoryBlock mb(p, n);
    return mb.toBase64Encoding();
}
bool unblob(const juce::String &s, void *p, size_t n)
{
    juce::MemoryBlock mb;
    if (!mb.fromBase64Encoding(s) || mb.getSize() != n) return false;
    std::memcpy(p, mb.getData(), n);
    return true;
}
} // namespace

juce::ValueTree HzProcessor::projectTree() const
{
    juce::ValueTree t("HERZRASEN");
    t.setProperty("format", 1, nullptr);
    juce::ValueTree ps("PARAMS");
    for (int p = 0; p < numParams(); ++p) ps.setProperty(hz::params()[(size_t)p].id, (double)value(p), nullptr);
    t.addChild(ps, -1, nullptr);
    {
        const juce::SpinLock::ScopedLockType l(lock);
        juce::ValueTree pt("PATTERNS");
        for (int i = 0; i < NPAT; ++i)
            if (!pats[(size_t)i].empty()) {
                juce::ValueTree c("P");
                c.setProperty("i", i, nullptr);
                c.setProperty("d", blob(&pats[(size_t)i], sizeof(Pattern)), nullptr);
                pt.addChild(c, -1, nullptr);
            }
        t.addChild(pt, -1, nullptr);
        juce::ValueTree vt("VARIANTS");
        for (auto &[pi, arr] : variants)
            for (int k = 0; k < 4; ++k)
                if (arr[(size_t)k]) {
                    juce::ValueTree c("V");
                    c.setProperty("i", pi, nullptr);
                    c.setProperty("k", k, nullptr);
                    c.setProperty("d", blob(arr[(size_t)k].get(), sizeof(Pattern)), nullptr);
                    vt.addChild(c, -1, nullptr);
                }
        t.addChild(vt, -1, nullptr);
        juce::ValueTree pl("POOL");
        for (int i = 0; i < NPOOL; ++i)
            if (poolUi[i].used) {
                juce::ValueTree c("S");
                c.setProperty("i", i, nullptr);
                c.setProperty("d", blob(&poolUi[i], sizeof(PoolSound)), nullptr);
                if (poolName[i].isNotEmpty()) c.setProperty("n", poolName[i], nullptr);
                pl.addChild(c, -1, nullptr);
            }
        t.addChild(pl, -1, nullptr);
        juce::StringArray ch;
        for (int c : chain) ch.add(juce::String(c));
        t.setProperty("chain", ch.joinIntoString(","), nullptr);
        t.setProperty("song", juce::String(song.toString()), nullptr);
        t.setProperty("songMode", songMode.load(), nullptr);
        juce::StringArray mt;
        for (int i = 0; i < NTR; ++i) mt.add(juce::String(midiMode[(size_t)i].load()) + ":" + juce::String(midiCh[(size_t)i].load()) + ":" + juce::String(midiNote[(size_t)i].load()));
        t.setProperty("midiTracks", mt.joinIntoString(","), nullptr);
        juce::String sa;
        for (int i = 0; i < NTR; ++i) sa << (sliceAuto[(size_t)i].load() ? "1" : "0");
        t.setProperty("sliceAuto", sa, nullptr);
        juce::String lm;
        for (int i = 0; i < NTR; ++i) lm << (lfoMicro[(size_t)i].load() ? "1" : "0");
        t.setProperty("lfoMicro", lm, nullptr);
    }
    t.setProperty("scenes", blob(scene, sizeof scene), nullptr);
    t.setProperty("perf", blob(perf, sizeof perf), nullptr);
    juce::ValueTree sm("SAMPLES");
    for (int i = 0; i < NSLOT; ++i)
        if (samplePath[i].isNotEmpty()) {
            juce::ValueTree c("F");
            c.setProperty("i", i, nullptr);
            c.setProperty("path", samplePath[i], nullptr);
            sm.addChild(c, -1, nullptr);
        }
    t.addChild(sm, -1, nullptr);
    t.setProperty("pat", curPat.load(), nullptr);
    t.setProperty("mode", changeMode.load(), nullptr);
    t.setProperty("daw", dawMode.load() ? (linked.load() ? 2 : 1) : 0, nullptr);
    t.setProperty("multiMap", multiMap.load(), nullptr);
    t.setProperty("accentGhost", accentGhost.load(), nullptr);
    t.setProperty("rndSlew", rndSlew.load(), nullptr);
    t.setProperty("cmpKey", cmpKey.load(), nullptr);
    t.setProperty("sampleSteps", sampleSteps.load(), nullptr);
    t.setProperty("padScale", padScale.load(), nullptr);
    t.setProperty("padFold", padFold.load(), nullptr);
    {
        juce::StringArray sm;
        for (int i = 0; i < NSCENE; ++i) sm.add(juce::String((int)sceneMute[i].load()));
        t.setProperty("sceneMutes", sm.joinIntoString(","), nullptr);
    }
    t.setProperty("recCond", recCond.load(), nullptr);
    t.setProperty("ownTempo", ownTempo.load(), nullptr);
    if (auto *sep = apvts.getParameter("sep_outs")) t.setProperty("sep", sep->getValue(), nullptr);
    return t;
}

void HzProcessor::loadProject(const juce::ValueTree &t)
{
    if (!t.hasType("HERZRASEN")) return;
    auto ps = t.getChildWithName("PARAMS");
    for (int p = 0; p < numParams(); ++p) {
        const auto &d = hz::params()[(size_t)p];
        setValue(p, ps.hasProperty(d.id) ? (float)(double)ps.getProperty(d.id) : d.def);
    }
    {
        const juce::SpinLock::ScopedLockType l(lock);
        for (auto &p : pats) p.clear();
        for (auto c : t.getChildWithName("PATTERNS"))
            unblob(c.getProperty("d").toString(), &pats[(size_t)juce::jlimit(0, NPAT - 1, (int)c.getProperty("i"))], sizeof(Pattern));
        variants.clear();
        for (auto c : t.getChildWithName("VARIANTS")) {
            auto p = std::make_unique<Pattern>();
            if (unblob(c.getProperty("d").toString(), p.get(), sizeof(Pattern)))
                variants[juce::jlimit(0, NPAT - 1, (int)c.getProperty("i"))][(size_t)juce::jlimit(0, 3, (int)c.getProperty("k"))] = std::move(p);
        }
        for (auto &s : poolUi) s = PoolSound();
        for (auto &n : poolName) n.clear();
        for (auto c : t.getChildWithName("POOL")) {
            const int pi = juce::jlimit(0, NPOOL - 1, (int)c.getProperty("i"));
            unblob(c.getProperty("d").toString(), &poolUi[pi], sizeof(PoolSound));
            poolName[pi] = c.getProperty("n").toString();
        }
        chain.clear();
        for (auto &s : juce::StringArray::fromTokens(t.getProperty("chain").toString(), ",", ""))
            if (s.isNotEmpty()) chain.push_back(juce::jlimit(0, NPAT - 1, s.getIntValue()));
        song = Song::parse(t.getProperty("song").toString().toStdString(), NPAT);
        songRows.store((int)song.rows.size());
        songMode.store((bool)t.getProperty("songMode", false));
        resetMidiTracks();
        auto mt = juce::StringArray::fromTokens(t.getProperty("midiTracks").toString(), ",", "");
        for (int i = 0; i < NTR && i < mt.size(); ++i) {
            auto f = juce::StringArray::fromTokens(mt[i], ":", "");
            if (f.size() < 3) continue;
            midiMode[(size_t)i].store(juce::jlimit(0, 2, f[0].getIntValue()));
            midiCh[(size_t)i].store(juce::jlimit(1, 16, f[1].getIntValue()));
            midiNote[(size_t)i].store(juce::jlimit(0, 127, f[2].getIntValue()));
        }
        const juce::String sa = t.getProperty("sliceAuto").toString();
        for (int i = 0; i < NTR; ++i) sliceAuto[(size_t)i].store(i < sa.length() && sa[i] == '1' ? 1 : 0);
        const juce::String lmt = t.getProperty("lfoMicro").toString();
        for (int i = 0; i < NTR; ++i) lfoMicro[(size_t)i].store(i < lmt.length() && lmt[i] == '1' ? 1 : 0);
    }
    if (!unblob(t.getProperty("scenes").toString(), scene, sizeof scene))
        for (auto &s : scene) for (auto &tr_ : s) for (float &x : tr_) x = NaNf;
    if (!unblob(t.getProperty("perf").toString(), perf, sizeof perf)) std::memset(perf, 0, sizeof perf);
    for (int i = 1 + NBUILTIN; i < NSLOT; ++i) { samplePath[i] = {}; engine->slot[i].store(nullptr); }
    for (auto c : t.getChildWithName("SAMPLES")) {
        const int i = (int)c.getProperty("i");
        const juce::File f(c.getProperty("path").toString());
        if (loadSample(f, i) < 0) samplePath[juce::jlimit(0, NSLOT - 1, i)] = f.getFullPathName();   /* (gone: the path kept) */
    }
    curPat.store(juce::jlimit(0, NPAT - 1, (int)t.getProperty("pat", 0)));
    {   /* a chain saved in the middle of it goes on from there */
        const juce::SpinLock::ScopedLockType l(lock);
        const auto at = std::find(chain.begin(), chain.end(), curPat.load());
        chainPos.store(at == chain.end() ? -1 : (int)(at - chain.begin()));
    }
    changeMode.store((int)t.getProperty("mode", 0));
    { const auto d = t.getProperty("daw", 0).toString(); dawMode.store(d == "1" || d == "2" || d == "true"); linked.store(d == "2"); }
    multiMap.store((bool)t.getProperty("multiMap", false));
    accentGhost.store((bool)t.getProperty("accentGhost", false));
    rndSlew.store((bool)t.getProperty("rndSlew", false));
    cmpKey.store(juce::jlimit(-1, NTR - 1, (int)t.getProperty("cmpKey", -1)));
    sampleSteps.store(juce::jlimit(0, 64, (int)t.getProperty("sampleSteps", 16)));
    padScale.store(juce::jlimit(0, NPADSCALE - 1, (int)t.getProperty("padScale", 0)));
    padFold.store((bool)t.getProperty("padFold", true));
    {
        auto sm = juce::StringArray::fromTokens(t.getProperty("sceneMutes").toString(), ",", "");
        for (int i = 0; i < NSCENE; ++i) sceneMute[i].store(i < sm.size() ? (uint32_t)sm[i].getIntValue() : 0u);
    }
    recCond.store(juce::jlimit(0, NREC_COND - 1, (int)t.getProperty("recCond", 0)));
    ownTempo.store((bool)t.getProperty("ownTempo", false));
    if (auto *sep = apvts.getParameter("sep_outs")) sep->setValueNotifyingHost((float)(double)t.getProperty("sep", 0.0));
    ++patVersion;
    ++poolVersion;
    storeKit();
}

void HzProcessor::storeMorphB()
{
    std::vector<float> b((size_t)(NTR * NTP));
    for (int i = 0; i < NTR * NTP; ++i) b[(size_t)i] = value(i);
    morphB = b;
}

void HzProcessor::mutateTrack(int t, float amt)
{
    juce::Random r;
    /* the pattern: a few trigs move, some appear, some go; the velocities shift */
    editCurrent([&](Pattern &p) {
        auto &ts = p.t[t];
        const int len = juce::jmax(1, (int)ts.length);
        for (int i = 0; i < len; ++i) {
            Step &s = ts.s[i];
            const float x = r.nextFloat();
            if (s.type == TRIG_NOTE) {
                if (x < 0.12f * amt) s.clear();
                else if (x < 0.3f * amt) { const int j = (i + (r.nextBool() ? 1 : len - 1)) % len; if (ts.s[j].type == TRIG_NONE) { ts.s[j] = s; s.clear(); } }
                else if (x < 0.6f * amt) s.vel = (uint8_t)juce::jlimit(20, 127, (s.vel == 255 ? 100 : (int)s.vel) + r.nextInt(41) - 20);
            } else if (s.type == TRIG_NONE && x < 0.08f * amt) {
                s.type = TRIG_NOTE;
                s.vel = (uint8_t)(50 + r.nextInt(60));
            }
        }
    });
    /* the sound: the machine's knobs, the filter and the decay nudged */
    const int TPS[11] = {TP_SRC0, TP_SRC0 + 1, TP_SRC0 + 2, TP_SRC0 + 3, TP_SRC0 + 4, TP_SRC0 + 5, TP_SRC0 + 6, TP_SRC0 + 7, TP_F_FRQ, TP_F_RES, TP_A_DEC};
    for (int q : TPS) {
        const int pi = pidx(t, q);
        setValue(pi, juce::jlimit(0.0f, 1.0f, value(pi) + (r.nextFloat() - 0.5f) * 0.16f * amt));
    }
}

bool HzProcessor::exportKit(const juce::File &f) const
{
    juce::XmlElement x("HERZRASENKIT");
    for (int p = 0; p < numParams(); ++p) {
        const auto &d = hz::params()[(size_t)p];
        if (d.track < 0 && d.tp >= G_ACCENT) continue;   /* (the kit: the tracks' sounds and the FX) */
        x.setAttribute(juce::String(d.id), value(p));
    }
    return x.writeTo(f);
}

bool HzProcessor::importKit(const juce::File &f)
{
    auto x = juce::XmlDocument::parse(f);
    if (x == nullptr || !x->hasTagName("HERZRASENKIT")) return false;
    for (int p = 0; p < numParams(); ++p) {
        const auto &d = hz::params()[(size_t)p];
        if (x->hasAttribute(juce::String(d.id))) setValue(p, (float)x->getDoubleAttribute(juce::String(d.id)));
    }
    return true;
}

void HzProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto t = projectTree();
    t.setProperty("ui", (double)uiScale.load(), nullptr);
    t.setProperty("uiSet", uiScaleSet.load(), nullptr);
    t.setProperty("sel", selTrack.load(), nullptr);
    t.setProperty("view", uiView.load(), nullptr);
    if (!morphB.empty()) t.setProperty("morphB", blob(morphB.data(), morphB.size() * sizeof(float)), nullptr);
    t.setProperty("morph", (double)morph.load(), nullptr);
    t.setProperty("preset", currentPreset.load(), nullptr);
    t.setProperty("mutes", (int)mutes.load(), nullptr);   /* the track mutes and solos are part of the project (a user saw them all off after loading) */
    t.setProperty("solos", (int)solos.load(), nullptr);
    {
        /* SWTD Link: a host (D4WN) reads the voices, their knobs and the playing pattern from here */
        std::vector<swtd::link::Voice> vs((size_t)NTR);
        for (int tr = 0; tr < NTR; ++tr) {
            vs[(size_t)tr].name = hz::TR_NAME[tr];
            vs[(size_t)tr].note = hz::TR_NOTE[tr];
        }
        for (auto &d : hz::params())
            if (d.track >= 0 && d.track < NTR) vs[(size_t)d.track].params.add(d.name);
        const juce::SpinLock::ScopedLockType l(lock);
        const auto &pat = pats[(size_t)juce::jlimit(0, NPAT - 1, curPat.load())];
        bool extras = false;   /* locks, conditions, retrigs, notes, micro timing: what a host playing notes cannot play */
        for (int tr = 0; tr < NTR; ++tr) {
            auto &ts = pat.t[tr];
            auto &v = vs[(size_t)tr];
            v.length = juce::jlimit(1, (int)hz::NSTEP, (int)ts.length);
            for (int st = 0; st < v.length; ++st) {
                auto &x = ts.s[st];
                v.steps.push_back(x.type == hz::TRIG_NOTE && !x.mute ? (x.vel <= 127 ? juce::jmax(1, (int)x.vel) : 100) : 0);
                if (x.type == hz::TRIG_NONE) continue;
                if (x.cond != hz::C_NONE || x.retrig || x.micro != 0 || x.note != 127 || x.slide) extras = true;
                for (const auto &lk : x.lock) if (lk.p != 255) extras = true;
            }
        }
        swtd::link::write(t, vs, "daw");
        swtd::link::seqView(t, "view", "1");
        swtd::link::extras(t, extras);
        swtd::link::sampleIn(t, "hostSample");
        writeLink(t);
    }
    if (auto xml = t.createXml()) copyXmlToBinary(*xml, destData);
}

void HzProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        auto t = juce::ValueTree::fromXml(*xml);
        loadProject(t);
        uiScale.store((float)(double)t.getProperty("ui", 0.7));
        uiScaleSet.store((bool)t.getProperty("uiSet", false));
        selTrack.store(juce::jlimit(0, NTR - 1, (int)t.getProperty("sel", 0)));
        uiView.store(juce::jlimit(0, 2, (int)t.getProperty("view", 0)));
        morph.store((float)(double)t.getProperty("morph", 0.0));
        if (t.hasProperty("morphB")) {
            std::vector<float> b((size_t)(NTR * NTP));
            if (unblob(t.getProperty("morphB").toString(), b.data(), b.size() * sizeof(float))) morphB = b;
        }
        currentPreset.store((int)t.getProperty("preset", 0));
        mutes.store((uint32_t)(int)t.getProperty("mutes", 0));
        solos.store((uint32_t)(int)t.getProperty("solos", 0));
        /* SWTD Link: a host handed a sound file (dragged from its sample browser onto this window): into that voice */
        if (const juce::String hs = t.getProperty("hostSample").toString(); hs.isNotEmpty()) {
            const int note = hs.upToFirstOccurrenceOf("|", false, false).getIntValue();
            const juce::File f(hs.fromFirstOccurrenceOf("|", false, false));
            int tr = selTrack.load();
            for (int k = 0; k < NTR; ++k) if (hz::TR_NOTE[k] == note) tr = k;
            loadSampleToTrack(f, tr);
        }
    }
}

/* ------------------------------------------------------------------------------------------ the presets */
juce::File HzProcessor::presetFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("HERZRASEN").getChildFile("Presets");
}

void HzProcessor::loadUserPresets()
{
    userPresets.clear();
    auto dir = presetFolder();
    if (!dir.isDirectory()) return;
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.hzproj");
    files.sort();
    for (auto &f : files) userPresets.push_back({f.getFileNameWithoutExtension(), f});
}

int HzProcessor::savePreset(const juce::String &name)
{
    auto dir = presetFolder();
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName(name) + ".hzproj");
    auto xml = projectTree().createXml();
    if (xml == nullptr || !xml->writeTo(f)) return -1;
    storeKit();
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); ++i)
        if (userPresets[i].file == f) { currentPreset.store(numFactory() + (int)i); return currentPreset.load(); }
    return -1;
}

int HzProcessor::getNumPrograms() { return numFactory() + (int)userPresets.size(); }

const juce::String HzProcessor::getProgramName(int index)
{
    static const char *const F[] = {"INIT", "HERZSCHLAG", "KAMMERFLIMMERN", "STOLPERHERZ"};
    if (index < numFactory()) return F[index];
    const int u = index - numFactory();
    return u < (int)userPresets.size() ? userPresets[(size_t)u].name : juce::String();
}

void HzProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentPreset.store(index);
    if (index < numFactory()) { factoryProject(index); storeKit(); return; }
    if (auto xml = juce::XmlDocument::parse(userPresets[(size_t)(index - numFactory())].file))
        loadProject(juce::ValueTree::fromXml(*xml));
}


/* ---------------------------------------------------------------------------------------- the stems --- */
swtd::stems::Job HzProcessor::stemJob()
{
    swtd::stems::Job j;
    j.product = "HERZRASEN";
    j.bpm = bpmNow.load();
    const juce::SpinLock::ScopedLockType l(lock);
    auto beats = [this](int p) { return patternSteps(pats[(size_t)juce::jlimit(0, NPAT - 1, p)]) * 0.25; };
    if (songMode.load() && !song.empty()) {
        j.song = true;
        j.beats = 0.0;
        for (auto &r : song.rows) j.beats += juce::jmax(1, r.reps) * (r.len > 0 ? juce::jmin(beats(r.pat), r.len * 0.25) : beats(r.pat));
    } else if (chain.size() > 1) {
        j.song = true;
        j.beats = 0.0;
        for (int p : chain) j.beats += beats(p);
        j.name = "Chain";
    } else {
        j.beats = beats(curPat.load());
        j.name = "Pattern " + patName(curPat.load());
    }
    return j;
}

void HzProcessor::stemSetup(juce::AudioProcessor &copy, bool split)
{
    auto &c = static_cast<HzProcessor &>(copy);
    c.setDaw(false);
    c.mutes = mutes.load();
    c.solos = solos.load();
    c.sceneOn = sceneOn.load();
    c.liveRec = false;
    {
        const juce::SpinLock::ScopedLockType l(c.lock);
        c.song.restart();
        if (c.songMode.load() && !c.song.empty()) c.curPat = c.song.first();
        else if (c.chain.size() > 1) { c.curPat = c.chain[0]; c.chainPos = 0; }
        ++c.patVersion;
    }
    if (auto *sep = c.apvts.getParameter("sep_outs")) sep->setValueNotifyingHost(split ? 1.0f : 0.0f);
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new HzProcessor(); }

/* a random name: a word for the character, a word for the thing, as the hardware offers when naming */
juce::String HzProcessor::randomName()
{
    static const char *const A[] = {"DUSTY", "WARM", "DARK", "RAW", "TIGHT", "FAT", "THIN", "WET", "DRY", "HOT", "COLD", "LOW",
                                    "HARD", "SOFT", "OLD", "NEW", "DEEP", "BENT", "LOUD", "SLY", "ODD", "RED", "GREY", "BIG"};
    static const char *const B[] = {"KICK", "SNAP", "THUD", "TICK", "CLAP", "HIT", "BOOM", "ZAP", "TOM", "HAT", "PING", "KNOCK",
                                    "BLIP", "CRACK", "PUNCH", "BUZZ", "THUMP", "CLICK", "DRUM", "BELL", "TAP", "SLAP", "BEAT", "WOOD"};
    auto &r = juce::Random::getSystemRandom();
    for (;;) {
        juce::String n = juce::String(A[r.nextInt((int)(sizeof A / sizeof *A))]) + " " + B[r.nextInt((int)(sizeof B / sizeof *B))];
        if (n.length() <= 12) return n;
    }
}

