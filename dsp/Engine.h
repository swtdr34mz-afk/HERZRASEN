/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* HERZRASEN's engine, without JUCE.
 *
 * The sound: eight voices for twelve tracks (a track on a shared voice cuts its partner off). Each voice runs its
 * track's MACHINE (the analog-style drum models: bass drums, snares, rims, clap, toms, hats, cymbals, cowbells, the
 * two-oscillator, chip and raw synths, noise and impulse), layers a sample under it, drives it, filters it (seven
 * types, an ADSR envelope), shapes it with the amp envelope (attack, hold, decay), pans it and sends it to the delay
 * and the reverb. Each unit has its own small tolerances and every hit is a little different, like real parts.
 * The FX track: a tempo-synced delay, a reverb, the distortion and the compressor on the main bus, its own LFO.
 *
 * The sequencer: every track up to 64 steps with its own length and speed; trigs and trigless
 * locks; per trig its velocity, note, length, micro timing, retrigs, accent, a trig condition (probability, FILL,
 * PRE, NEI, 1ST, A:B and their opposites) and up to NLOCK parameter locks of the track's five pages. */
#pragma once
#include "Params.h"
#include <array>
#include <cmath>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hz
{
constexpr int NSTEP = 64, NLOCK = 16, NSLOT = 128, NBUILTIN = 16;

enum Cond : uint8_t { C_NONE, C_PCT, C_FILL, C_NFILL, C_PRE, C_NPRE, C_NEI, C_NNEI, C_1ST, C_N1ST, C_AB,
                      /* beyond the original: a chance only while FILL is on; from the A-th loop on; only before it */
                      C_FILLPCT, C_GE, C_LT, NCOND };
extern const char *const COND_NAME[NCOND];
std::string condText(uint8_t cond, uint8_t a, uint8_t b);
extern const uint8_t PCT_VALUES[21];       /* the probability condition's steps: 1, 2, 4 ... 99 % */
extern const float SPEED_VALUES[7];        /* a track's speed: 1/8, 1/4, 1/2, 3/4, 1, 3/2, 2 */
extern const uint8_t RTR_RATES[17];        /* retrig rates, in hits per whole note: 1, 2, 3, 4, 5, 6, 8 ... 80 */

struct Lock {
    uint8_t p = 255;     /* a TrackParam < NLOCKABLE, 255: free */
    float v = 0.0f;      /* 0..1 */
};
enum TrigType : uint8_t { TRIG_NONE, TRIG_NOTE, TRIG_LOCK };   /* LOCK: a trigless lock (changes, plays nothing) */
struct Step {
    uint8_t type = TRIG_NONE;
    uint8_t accent = 0;
    uint8_t vel = 255;          /* 0..127, 255: the track's default */
    int8_t note = 127;          /* -24..24 semitones, 127: the track's default */
    uint8_t len = 255;          /* the LEN index (0..127), 255: the track's default */
    int8_t micro = 0;           /* -23..23: 1/24ths of a step */
    uint8_t retrig = 0;         /* on/off */
    uint8_t rtrRate = 3;        /* index into RTR_RATES (1/16 = 16 per whole note) */
    uint8_t rtrLen = 4;         /* in 1/4 steps: 1..255 */
    int8_t rtrVel = 0;          /* -127..127: the retrigs fade out (-) or in (+) */
    uint8_t cond = C_NONE, condA = 0, condB = 0;
    uint8_t synTrig = 1, smpTrig = 1, envTrig = 1, lfoTrig = 1;
    uint8_t mute = 0;           /* TRIG MUTE: the trig stays, it plays nothing */
    uint8_t slide = 0;          /* PARAMETER SLIDE: the values glide to the next trig's */
    uint8_t swing = 1;          /* a swing trig: on an off step it takes the pattern's swing */
    int16_t sound = -1;         /* a sound lock: a sound of the pool plays on this step (-1: the track's own) */
    Lock lock[NLOCK];
    bool hasLock(int p) const;
    float lockOr(int p, float def) const;
    bool setLock(int p, float v);        /* false: no free slot */
    void clearLock(int p);
    void clear() { *this = Step(); }
};
struct TrackSeq {
    Step s[NSTEP];
    uint8_t length = 16;        /* 1..64 */
    uint8_t speed = 4;          /* index into SPEED_VALUES (4: 1x) */
};
struct Pattern {
    TrackSeq t[NTR];
    bool empty() const;
    void clear() { *this = Pattern(); }
};
/* the euclidean way: pulses spread as evenly as can be over steps, turned by rotate; the track's length becomes steps */
void euclid(TrackSeq &ts, int pulses, int steps, int rotate);
constexpr int NPOOL = 128;
struct PoolSound {
    bool used = false;
    int mach = M_DISABLE;
    float v[NTP] = {};
    char name[16] = {};
};
struct Transport {
    bool playing = false;
    double ppq = 0.0;           /* in beats, at the block's first sample */
    double bpm = 120.0;
    double end = std::nan("");   /* where the block ends, in beats (NaN: from the tempo): the next one starts exactly there */
};
/* a sample: mono, at its own rate */
struct SampleData {
    std::vector<float> d;
    float rate = 48000.0f;
    std::string name;
    std::vector<float> onsets;
    std::vector<float> side;        /* a stereo sample: (L - R) / 2 beside d = (L + R) / 2; empty: mono */      /* the hits found in it (0..1, the first at 0): the TRANSIENT slices */
};
/* finds the hits in a sample (a jump in its loudness, at least 40 ms apart, at most 64) into its onsets */
void findOnsets(SampleData &s);
/* the slice that plays (start, end 0..1): slc 1-6 = 2-64 slices on a grid, or on the sample's hits (onAuto); slc 0 leaves a, b */
void sliceBounds(const SampleData *s, bool onHits, int slc, int sel, float &a, float &b);
/* the built-in samples (made by the engine, none of anybody else's): their names */
extern const char *const BUILTIN_NAME[NBUILTIN];
void makeBuiltin(int i, SampleData &out);

/* the machines' state, the voice that runs them */
struct Svf {
    float s1 = 0.0f, s2 = 0.0f;
    void reset() { s1 = s2 = 0.0f; }
    /* g = tan(pi f / sr), k = 1/Q; lp, bp, hp out */
    inline void tick(float x, float g, float k, float &lp, float &bp, float &hp)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        hp = (x - (g + k) * s1 - s2) * a1;
        const float v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        const float v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
    }
};

struct VoiceCoef {   /* a voice's coefficients for one chunk */
    float k[8] = {};
    int ftype = 0;
    float cut = 20000.0f, res = 0, fenvAmt = 0, fAtk = 0, fDec = 0, fSus = 0, fRel = 0;
    float satG = 1.0f, hiss = 0.0f, xtalk = 0.0f;
    float aAtk = 0, aHld = 1e9f, aDec = 1;
    float ovr = 0, vol = 1, panL = 1, panR = 1, sDel = 0, sRev = 0;
    double sRate = 1, sA = 0, sB = 0;
    float sLev = 0, sBits = 0;
    bool sLoop = false, sRev2 = false;
    double s2Rate = 1;              /* the second sample */
    float s2Lev = 0;
    float srr = 1.0f;               /* sample-rate reduction: the held samples' step (1: off) */
    float bwH = 0, bwL = 0;         /* the base-width filter's g (0: off) */
    bool bwPost = true;
};
struct Voice {
    int track = -1;
    int mach = M_DISABLE;
    int sound = -1;                 /* the pool sound that plays (a sound lock), -1: the track's knobs */
    float sr = 48000.0f, dt = 1.0f / 48000.0f;
    bool active = false;
    float t = 0.0f;                 /* seconds since the hit */
    float vel = 1.0f;
    float pitch = 1.0f;             /* the trig's note */
    bool gate = false;
    bool synOn = true;              /* the machine plays (the trig's SYN) */
    float gateLeft = 0.0f;          /* seconds of the note length left */
    /* the machine */
    double ph[8] = {};
    float e[8] = {};                /* envelopes */
    float c[24] = {};               /* coefficients (setup, once per block) */
    float y[8] = {};                /* small filters' states */
    Svf f1, f2, f3;
    uint32_t rng = 0x2468ace1u;
    int burst = 0;                  /* the clap's bursts so far */
    float burstAt = 0.0f, hold = 0.0f, crush = 0.0f;
    float chipT = 0.0f;
    int chipI = 0;
    /* the unit's own parts and the hit's spread */
    float tolTune = 1.0f, tolDec = 1.0f, hitTune = 1.0f, hitDec = 1.0f;
    float tolCut = 1.0f, tolLev = 1.0f, tolSat = 1.0f;   /* this voice's parts */
    float drift = 0.0f, driftTo = 0.0f, driftLeft = 0.0f;   /* its slow wander (cents) */
    float acc = 0.0f;
    float sideNow = 0.0f, sideOut = 0.0f;   /* a stereo sample's side, past the amp envelope (it skips the mono filter) */               /* the trig's accent: the whole voice driven harder */
    float satPrev = 0.0f, odPrev = 0.0f, xtalk = 0.0f, clean = 0.0f;
    /* the sample layer */
    const SampleData *smp = nullptr;
    double spos = 0.0;
    bool sOn = false;
    const SampleData *smp2 = nullptr;
    double spos2 = 0.0;
    bool s2On = false;
    float srrPh = 0.0f, srrHold = 0.0f;
    Svf bwHp, bwLp;
    /* the voice's processing */
    Svf filt;
    float lp1 = 0.0f, hp1 = 0.0f;
    float fenv = 0.0f, aenv = 0.0f;
    int fstage = 0, astage = 0;     /* 0 attack, 1 hold/decay, 2 sustain, 3 release, 4 done */
    float ahold = 0.0f;
    float cutSm = -1.0f;
    float tailOut = 0.0f, tailFade = 0.0f;   /* the hit before: faded out under this one */
    float tailSide = 0.0f;                   /* (and a stereo sample's side of it) */
    float lastY = 0.0f, lastSide = 0.0f;     /* what the voice put out last, that fade included */
    float quiet = 0.0f;             /* seconds below the threshold */
    float srcAbs = 0.0f;            /* the source's level (machine and sample) */
    /* the trig's locks (NaN: the knob) and what the LFO adds */
    float lock[NLOCKABLE];
    /* a parameter slide: these locks glide from A to B until the next trig */
    float slA[NLOCKABLE], slB[NLOCKABLE];
    bool slOn[NLOCKABLE] = {};
    float slT = 0.0f, slDur = 0.0f;
    float mod[NLOCKABLE] = {};
    VoiceCoef vc;
    float noise() { rng = rng * 1664525u + 1013904223u; return (float)(int32_t)rng * (1.0f / 2147483648.0f); }
    float uni() { return noise() * 0.5f + 0.5f; }
};

class Engine
{
public:
    Engine();
    void prepare(float sampleRate);
    void setParam(int p, float v) { param[(size_t)p] = v; }
    float getParam(int p) const { return param[(size_t)p]; }
    /* set a track's machine (by its number in MACH_NAME) and its SRC knobs to the machine's defaults */
    void setMachine(int track, int machine);
    int machineOf(int track) const;
    /* L, R: the main out. vout (optional): per voice its own stereo pair (vout[2v], vout[2v+1]), dry */
    void process(float *L, float *R, int n, const Transport &t, float *const *vout = nullptr);
    /* a hit from a pad or MIDI, now: vel 0..1, note in semitones */
    void hit(int track, float vel, int note = 0, float lenSec = 0.2f);

    /* A HOST LEADS (D4WN's BEAT, SWTD Link): it says with a note when a step of a pattern plays; the step's locks, retrig,
       condition, micro timing, note and swing are added here. Trigless locks go along by themselves. beats: the note's place
       in the song. false: no step there (the caller plays a plain hit) */
    bool host = false;
    int hostPat = 0;
    bool hostHit(int track, double beats);
    int hostLen = 16;               /* that pattern's steps: a shorter track begins again with every pass, as it does alone */
    int hostPlace(const TrackSeq &ts, int pattern, int steps, double beats);   /* the step that place is (-1: none); finds a clip that begins off the pattern's own grid */
    int hostPos(int pattern, int steps, long k) const { const long all = std::max(1, steps); long s = (k - shift[pattern & 15]) % all; return (int)(s < 0 ? s + all : s); }
    int hostStep(const TrackSeq &ts, long k) const { return hostPos(hostPat, hostLen, k) % std::max<int>(1, ts.length); }

    /* MIDI TRACKS: a track can play a MIDI note out instead of (MIDI) or as well as (BOTH) its own sound. The notes of
       one process() call land in midiOut (pos: the sample in that call); the caller reads them and sets nMidiOut = 0. */
    enum { MIDI_OFF, MIDI_ONLY, MIDI_BOTH };
    uint8_t midiMode[NTR] = {};
    uint8_t sliceAuto[NTR] = {};
    int loopPage = -1;              /* PAGE LOOP: only this page of 16 steps plays (-1: off) */
    bool accentGhost = false;       /* ACCENT GHOST: accent trigs play softer and shorter instead (ghost notes) */
    bool rndSlew = false;
    int cmpKey = -1;
    uint8_t lfoMicro[NTR] = {};     /* 1: LFO 1 also moves the track's micro timing (its depth: up to half a step) */
    float lfoMicroVal[NTR] = {};
    long lmK[NTR][4] = {}; float lmV[NTR][4] = {};                /* the compressor listens to this track (-1: the whole mix) - a sidechain duck */           /* the LFOs' RND wave glides from value to value instead of stepping */
    double passBeats = 0.0;                    /* how long the pattern is, in beats (0: not known) */
    int stepIndex(int track, long k) const;    /* 1: the slices sit on the sample's hits, not on a grid */
    /* the step a track is on at a host position (in beats) - for the running light while a host (D4WN) plays the
       pattern itself and the own sequencer is quiet (DAW mode) */
    int stepAt(int track, double ppq) const
    {
        const double stepLen = 0.25 / SPEED_VALUES[std::min<int>(pat.t[track].speed, 6)];
        return stepIndex(track, (long)std::floor(ppq / stepLen + 1.0e-9));
    }
    uint8_t midiCh[NTR] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    uint8_t midiNote[NTR] = { 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60 };
    struct MidiOut { int pos; uint8_t ch, note, vel; float lenSec; };
    static constexpr int MAXMIDIOUT = 256;
    MidiOut midiOut[MAXMIDIOUT];
    int nMidiOut = 0;
    Pattern pat;
    std::atomic<bool> fill{false};          /* FILL mode */
    std::atomic<uint32_t> muteMask{0};      /* a bit per track */
    std::atomic<int> fired[NTR];             /* the step each track last really played (its condition true), -1 none */
    std::atomic<uint32_t> firedCount[NTR];
    bool outsAlsoMix = true;                /* a voice with its own output stays in the mix */
    uint32_t unitSeed = 0x51f3a9c7u;        /* this unit's parts (set before prepare) */
    /* the samples: slot 0 none, 1..16 the built-in ones, the rest the user's (set from the message thread; the old
     * one is kept alive by its owner) */
    std::atomic<const SampleData *> slot[NSLOT];
    /* what the panel shows */
    std::atomic<int> stepNow[NTR];
    std::atomic<uint32_t> flash{0};          /* a bit per track: a hit since the panel last looked */
    std::atomic<float> level[NVOICE];       /* per output pair (the eight voices' outs) */
    std::atomic<float> mainLevel{0.0f};
    std::atomic<float> gainReduction{0.0f};  /* the compressor's, in dB (the display's meter) */
    void rebase(double beats);               /* the pattern's next pass: the positions count from its start again */
    void restart() { wasPlaying = false; for (auto &a : arms) for (auto &x : a) x = {}; }   /* a new pattern: its loops counted from here */
    std::atomic<bool> panicReq{false};        /* STOP twice: every sound and every effect tail silenced at once */
    void panic();
    float ccFilter = 0.0f;                   /* MIDI CC 74: pushes every filter around its knob (-1..1) */
    /* the sound pool (sound locks), the scenes' values (NaN: none) and the performance macros' pushes, set per block */
    PoolSound pool[NPOOL];
    float sceneVal[NTR][NLOCKABLE];
    float perfAdd[NTR][NLOCKABLE] = {};
    /* a track's sound as it would play on a step: its knobs, the step's sound lock and locks (P-lock -> sound) */
    PoolSound soundOf(int track, const Step *s) const;
    /* the playing state, for the tests */
    const Voice &voiceAt(int v) const { return voice[v]; }
    static constexpr int NVOICES_MAX = NTR;
    int loopsPlayed(int track) const { return (int)(lastK[track] < 0 ? 0 : lastK[track] / pat.t[track].length); }

private:
    float sr = 48000.0f;
    std::vector<float> param;
    std::vector<std::unique_ptr<SampleData>> builtin;
    Voice voice[NTR];                       /* CLASSIC uses 0..7 (the shared voices), SPLIT one per track */
    int voiceOf(int track) const { return gp(G_VOICES) > 0.5f ? track : TR_VOICE[track]; }
    float lfo2Ph[NTR] = {}, lfo2Fade[NTR] = {}, lfo2Val[NTR] = {}, lfo2Held[NTR] = {};
    bool lfo2Run[NTR] = {};
    float lfo1Mod[NTR][8] = {};             /* what LFO 2 adds to LFO 1's knobs */
    float lfoPh[NTR] = {}, lfoFade[NTR] = {}, lfoVal[NTR] = {}, lfoHeld[NTR] = {};
    bool lfoRun[NTR] = {};
    float fxLfoPh = 0.0f, fxLfoVal = 0.0f;
    uint32_t lfoSeed[2 * NTR + 1] = {};
    float lfoRnd[2 * NTR + 1] = {};
    float lfoSm[2 * NTR + 1] = {};
    float lockNow[NTR][NLOCKABLE];          /* the last trig's locks per track (trigless locks change them) */
    /* the sequencer */
    uint32_t rnd = 0x9e3779b9u;
    float rand01() { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) * (1.0f / 16777216.0f); }
    long lastK[NTR];
    bool rtOk[NTR] = {};            /* the retrigs' main hit passed its condition */
    long rtK[NTR];
    long startK[NTR];
    /* the passes of each track's pattern as they were really played (A:B, 1ST, >= count them): a DAW that loops a
       bar or jumps back must not reset them, so they count wraps of the played step, not the song position */
    long passN[NTR] = {}, seenK[NTR] = {}, seenI[NTR] = {};
    long passK[NTR][8] = {}, passV[NTR][8] = {};
    long passOf(int track, long k) const;
    bool wasPlaying = false;
    bool lastCond[NTR] = {};
    struct Ev { int pos; int track; int step; long k; float curve; bool retrig; };
    std::vector<Ev> evs;
    struct Arm { bool on = false, due = false; long k = 0; int step = 0; double at = -1.0; };
    Arm arms[NTR][2];               /* host: the step that plays and the one before (a late trig, a retrig still running) */
    int shift[16] = {};             /* host: how far a pattern's step 1 lies from the song's grid (whole bars) */
    void scheduleHost(int n, const Transport &tr);
    void countPass(int track, long k, int stepI);
    void schedule(int n, const Transport &tr);
    bool condTrue(int track, const Step &s, long k);
    void fire(int track, int step, long k, float curve, bool retrig);
    /* the voices */
    void trigger(int track, float vel, int note, float lenSec, const Step *s);
    int curPos = 0;                 /* the sample in this process() call where events fire now (MIDI out) */
    float tp(int track, int p) const { return param[(size_t)pidx(track, p)]; }
    float gp(int g) const { return param[(size_t)gidx(g)]; }
    float eff(const Voice &v, int p) const;  /* lock or knob, plus the LFO */
    void sliceRange(const Voice &v, float &a, float &b) const;
    void runLfos(int n, const Transport &tr);
    void voiceBlock(Voice &v);
    float voiceTick(Voice &v, const float *k);
    void machineSetup(Voice &v, const float *k);
    float machineTick(Voice &v, const float *k);
    /* the FX */
    std::vector<float> dlyL, dlyR;
    int dlyW = 0;
    float dlyHL = 0, dlyHR = 0, dlyLL = 0, dlyLR = 0, dlyTime = -1.0f, dlyDip = 1.0f;
    struct Rev {
        std::vector<float> line[8];
        int len[8] = {}, pos[8] = {};
        float lp[8] = {}, hs[8] = {};
        std::vector<float> pre;
        int preW = 0;
        float hpL = 0, hpR = 0, lpL = 0, lpR = 0;
    } rev;
    float cmpEnv = 0.0f, cmpGain = 1.0f, scState = 0.0f, scState2 = 0.0f;
    float dcL = 0, dcR = 0, dcXL = 0, dcXR = 0, limGain = 1.0f;
    std::vector<float> bufDL, bufDR, bufRL, bufRR, bufML, bufMR, bufKey;   /* (bufKey: the compressor's key track) */   /* the sends and the dry mix, per block */
    void fxBlock(float *L, float *R, int n, double bpm);
    float fxEff(int g) const;
    float fxMod[NGLOBAL] = {};
    double lastBpm = 120.0;
    float warm = 1.0f;                  /* 1 just switched on .. 0 warmed up (about two minutes) */
    float load = 0.0f;                  /* how hard the supply works right now (0..1) */
    double clkPh = 0.0;                 /* the click track */
    float clkEnv = 0.0f, clkF = 1000.0f;
    void startSlide(int track, int stepI);
    void runSlide(Voice &v, float sec);
    long idleSamples = 0;               /* nothing sounding for this long: the FX rest too */
};
} // namespace hz
