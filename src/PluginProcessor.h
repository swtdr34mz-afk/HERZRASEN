/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* HERZRASEN as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host, the bank of 128 patterns (8 banks A..H of 16), the chain, the sound pool, the twelve
 * scenes and twelve performance macros, the user's samples, the presets, the project's state; the main out and eight
 * stereo outs (one per voice, as on the hardware's back). */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <map>
#include <atomic>
#include <limits>
#include "Engine.h"
#include "../dsp/Song.h"
#include "../common/SwtdStems.h"

/* KEYS mode: the pads' scales (pad 6 is the root, as before) */
struct PadScale { const char *name; uint16_t mask; };   /* mask: bit n = semitone n is in the scale */
constexpr int NPADSCALE = 11;
inline constexpr PadScale PAD_SCALES[NPADSCALE] = {
    { "Chromatic", 0xfff }, { "Major", 0xab5 }, { "Minor", 0x5ad }, { "Dorian", 0x6ad }, { "Phrygian", 0x5ab },
    { "Lydian", 0xad5 }, { "Mixolydian", 0x6b5 }, { "Harmonic minor", 0x9ad }, { "Minor pentatonic", 0x4a9 },
    { "Major pentatonic", 0x295 }, { "Blues", 0x4e9 } };
/* the note a pad plays in KEYS mode (semitones from the root), or -999: none (outside the scale, FOLD off) */
inline int padNoteFor(int pad, int scale, bool fold)
{
    const int rel = pad - 5;
    const uint16_t m = PAD_SCALES[scale < 0 || scale >= NPADSCALE ? 0 : scale].mask;
    if (!fold || m == 0xfff) {
        const int pc = ((rel % 12) + 12) % 12;
        return (m >> pc) & 1 ? rel : -999;
    }
    int deg[12], nd = 0;
    for (int k = 0; k < 12; ++k) if ((m >> k) & 1) deg[nd++] = k;
    const int oct = (rel >= 0 ? rel : rel - nd + 1) / nd, d = rel - oct * nd;
    return oct * 12 + deg[d];
}
/* live recording: the conditions a recorded trig may get (the PATTERN menu) */
struct RecCond { uint8_t c, a, b; const char *name; };
constexpr int NREC_COND = 9;
inline constexpr RecCond REC_CONDS[NREC_COND] = {
    { hz::C_NONE, 0, 0, "None" }, { hz::C_PCT, 10, 0, "50 %" }, { hz::C_PCT, 6, 0, "19 %" },
    { hz::C_AB, 1, 2, "1:2" }, { hz::C_AB, 2, 2, "2:2" }, { hz::C_AB, 4, 4, "4:4" },
    { hz::C_NFILL, 0, 0, "!FILL" }, { hz::C_1ST, 0, 0, "1ST" }, { hz::C_NEI, 0, 0, "NEI" } };

class HzProcessor : public juce::AudioProcessor, public swtd::stems::Host, private juce::Timer
{
public:
    /* STEMS: every track as its own WAV, and the mix (common/SwtdStems.h) */
    swtd::stems::Job stemJob() override;
    void stemSetup(juce::AudioProcessor &copy, bool split) override;
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    HzProcessor();
    ~HzProcessor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "HERZRASEN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }   /* (MIDI tracks) */
    bool isMidiEffect() const override { return false; }
    /* VST3: an endless tail (hosts that put quiet tracks to sleep keep the sequencer running); others the real 4 s */
    double getTailLengthSeconds() const override
    {
        return wrapperType == wrapperType_VST3 ? std::numeric_limits<double>::infinity() : 4.0;
    }

    /* the presets: the factory ones, then the user's (Documents/HERZRASEN/Presets). A preset is the whole project:
     * the kit, the patterns, the pool, the scenes and macros. */
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    static juce::File presetFolder();
    void loadUserPresets();
    int savePreset(const juce::String &name);
    int numFactory() const;
    int numUser() const { return (int)userPresets.size(); }
    juce::String userPresetName(int i) const { return i >= 0 && i < (int)userPresets.size() ? userPresets[(size_t)i].name : juce::String(); }
    juce::RangedAudioParameter *separateOuts() const { return apvts.getParameter("sep_outs"); }
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return p >= 0 && p < (int)params.size() ? params[(size_t)p] : nullptr; }
    float value(int p) const { return param(p) != nullptr ? param(p)->getValue() : 0.0f; }
    void setValue(int p, float v);   /* as a complete gesture (the host hears it) */
    int machineOf(int t) const;
    void setMachine(int t, int m);

    /* ---- the patterns (the panel edits a copy; the engine gets it at the next block) */
    static constexpr int NPAT = 128;
    hz::Pattern pattern(int i) const;
    hz::Pattern current() const { return pattern(curPat.load()); }
    void setPattern(int i, const hz::Pattern &p);
    void editCurrent(const std::function<void(hz::Pattern &)> &f, const juce::String &what = "EDIT");
    void editPattern(int i, const std::function<void(hz::Pattern &)> &f, const juce::String &what = "EDIT");
    /* copy / paste of whole patterns: the same clipboard in PANEL and SEQ (Ctrl+C / Ctrl+V, tile drag, tile menu) */
    hz::Pattern patClip;
    int patClipFrom = -1;   /* -1: empty */
    static juce::String patName(int i) { return juce::String::charToString((juce::juce_wchar)('A' + i / 16)) + juce::String(i % 16 + 1).paddedLeft('0', 2); }
    void copyPatternToClip(int i) { patClip = pattern(i); patClipFrom = i; }
    bool pastePatternFromClip(int to);
    bool copyPattern(int from, int to);
    /* undo / redo of the pattern edits (the message thread's; quick runs of edits are one step) */
    bool undo();
    bool redo();
    std::vector<std::pair<int, hz::Pattern>> undoStack, redoStack;
    std::vector<juce::String> undoLabels, redoLabels;   /* what each step of the history did */
    std::atomic<uint32_t> solos{0};   /* a bit per track: only these play while any is set */
    /* the pattern's variants A-D (kept with the project) */
    std::map<int, std::array<std::unique_ptr<hz::Pattern>, 4>> variants;
    juce::uint32 lastUndoPush = 0;
    /* the eight encoders' parameters right now (the panel's page): MIDI CC 16-23 turn them */
    std::array<std::atomic<int>, 8> encParam{};
    /* the current pattern as a MIDI file (General MIDI drums), for dragging into the DAW */
    juce::File writePatternMidi() const;
    bool patternEmpty(int i) const;
    std::atomic<int> curPat{0};        /* the pattern that plays and is edited */
    std::atomic<int> nextPat{-1};      /* queued: it takes over at the end of the current one (or now: DIRECT JUMP) */
    std::atomic<int> changeMode{0};    /* 0 SEQUENTIAL, 1 DIRECT START, 2 DIRECT JUMP, 3 TEMP JUMP (as 2, once: at its end back to the pattern before) */
    void selectPattern(int i);
    std::vector<int> chain;            /* the chain: patterns in turn (the message thread sets it under lock) */
    std::atomic<int> chainPos{0};
    void setChain(const std::vector<int> &c);
    void setSongMode(bool on);         /* switched on while something else plays: the song's row comes next */
    /* SONG MODE: rows of (pattern, repeats); on, it plays them in turn from the top when playback starts */
    Song song;                         /* (the message thread changes it under lock) */
    std::atomic<bool> songMode{false};
    std::atomic<int> songRowNow{0};    /* for the display */
    std::atomic<int> songRows{0};
    int rowPlaying = 0, rowPending = -1;  /* (audio thread: the song row that plays, the one picked for next) */      /* (how many rows: the display) */
    Song songCopy() const;             /* (a copy, under the lock: the menus) */
    void setSong(const Song &s, bool keepPlace = false);   /* keepPlace: an edit, the song plays on where it is */
    /* RESAMPLING: the main out, one pass of the pattern (from its next start), becomes a WAV in
       Documents/HERZRASEN/Resampled and the sample of a track (the slot's file is kept like a dropped one) */
    bool armResample(int track, int source = 0);   /* source 0: the main out; 1: the sampling input */
    std::atomic<int> sampleSteps{16};          /* SAMPLING: how many 1/16 steps to record (0: the pattern's length) */
    std::atomic<float> inPeak{0.0f};           /* SAMPLING: the input's level (the menu shows whether anything arrives) */
    bool inputOn() const { return getBusCount(true) > 0 && getBus(true, 0)->isEnabled(); }               /* false: not playing */
    std::atomic<int> resampleState{0};         /* 0 idle, 1 waits for the pattern's start, 2 records, 3 done */
    std::atomic<int> resampleTrack{0};
    juce::String lastResample;                 /* (the message thread: the file it made) */
    static juce::File resampleFolder();
    int resampledLength() const { return resPos; }
    float resampledPeak() const { float p = 0.0f; for (int i = 0; i < resPos; ++i) p = std::max(p, std::fabs(resBuf[(size_t)i])); return p; }
    /* MIDI TRACKS (per track: OFF / MIDI only / MIDI + sound, channel, root note); the panel writes, the engine
       copies them each block */
    std::array<std::atomic<int>, hz::NTR> midiMode{}, midiCh{}, midiNote{};
    std::array<std::atomic<int>, hz::NTR> sliceAuto{};
    std::array<std::atomic<int>, hz::NTR> lfoMicro{};      /* LFO 1 moves the track's micro timing */     /* the track's slices on the sample's hits (TRANSIENT) */
    void resetMidiTracks();

    /* ---- the kit: as it was loaded or saved (RELOAD brings it back), CONTROL ALL */
    void storeKit();
    /* KIT MORPH: the knobs as they are (A) and a second kit (B), the fader between them */
    std::vector<float> morphB;
    std::atomic<float> morph{0.0f};
    void storeMorphB();
    /* MUTATE: the track's pattern and sound varied a little (undoable) */
    void mutateTrack(int t, float amount);
    /* a kit as a file: every track's sound and the FX */
    bool exportKit(const juce::File &f) const;
    bool importKit(const juce::File &f);
    void reloadKit();
    void controlAll(int tp, float delta);   /* the same knob on every track, by delta */

    /* ---- the sound pool, the scenes, the performance macros */
    hz::PoolSound poolSound(int i) const;
    void setPoolSound(int i, const hz::PoolSound &s);
    int saveStepAsSound(int track, int step);    /* the step's sound (knobs, sound lock, locks) into the next free slot */
    static constexpr int NSCENE = 12;
    float scene[NSCENE][hz::NTR][hz::NLOCKABLE];  /* NaN: not in the scene */
    float perf[NSCENE][hz::NTR][hz::NLOCKABLE];   /* depth (-1..1), 0: not in the macro */
    std::atomic<int> sceneOn{-1};
    std::atomic<float> perfAmt[NSCENE];
    std::atomic<float> quickPerf{1.0f};

    /* ---- playing */
    /* a pad, now (the audio thread plays it at the next block); rec: the note live recording writes, 127 the track's own */
    void hit(int track, float vel, int note = 0, int rec = 127);
    void setInternalPlay(bool on);
    bool playing() const { return hostPlaying.load() || internalPlay.load(); }
    /* what the panel shows as playing: also the host playing the pattern in DAW mode (the running light) */
    bool showsPlay() const { return playing() || dawFollow.load(); }
    std::atomic<bool> dawFollow{false};
    std::atomic<bool> internalPlay{false}, hostPlaying{false};
    std::atomic<bool> ownTempo{false};              /* TAP or the TEMPO knob was used: its own tempo while the host is stopped (FUNC + TAP: the host's again) */
    std::atomic<bool> multiMap{false};
    std::atomic<int> loopPage{-1};                  /* PAGE LOOP: the page that loops (-1 off) */
    std::atomic<bool> accentGhost{false};           /* accent trigs as ghost notes */
    std::atomic<bool> rndSlew{false};
    std::atomic<int> cmpKey{-1};
    std::atomic<int> padScale{0};                   /* KEYS mode: the scale on the pads */
    std::atomic<bool> padFold{true};                /* KEYS mode: only the scale's notes, one per pad */                    /* the compressor's key: a track (sidechain duck) or -1 the mix */               /* LFO RND glides */
    std::atomic<uint32_t> sceneMute[NSCENE];        /* the tracks a scene mutes while it is on (bit 31: it has its own) */              /* MULTI MAP: MIDI channel 1-12 plays track 1-12, chromatic */
    std::atomic<bool> dawMode{false};               /* DAW: the sequencer quiet, MIDI notes play the tracks */
    std::atomic<bool> linked{false};                /* DAW, and the host is D4WN: its BEAT leads, a note is a step of a pattern with everything in it */
    void setDaw(bool on) { linked = false; dawMode = on; }
    uint32_t silentTracks() const;                  /* muted, or not in the solo, or silent in the scene that is on */
    std::atomic<int> uiView{0};                     /* the open view: 0 PANEL, 1 SEQ, 2 SOUND (kept with the song) */
    std::atomic<bool> liveRec{false};
    std::atomic<int> recCond{0};                    /* live recording: the condition the new trigs get (index into REC_CONDS) */               /* REC + PLAY: pads played go into the pattern */
    std::atomic<bool> fillHeld{false};
    std::atomic<uint32_t> mutes{0};

    /* ---- the user's samples: slots 17..127 (WAV / AIFF / FLAC / MP3 / OGG; the path saved with the project) */
    int loadSample(const juce::File &f, int slot = -1);
    int makeChain(const juce::StringArray &files, int track);
    int loadSampleToTrack(const juce::File &f, int track);   /* a sound file onto a track (drop, SWTD Link); -1: none */   /* SAMPLE CHAINS: the files chained, -1: none */   /* the slot it went into, -1: not a sound file */
    juce::String slotName(int slot) const;
    juce::String samplePath[hz::NSLOT];

    /* ---- the panel's state (kept while it is closed) and what it shows */
    std::atomic<float> uiScale{0.7f};
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> selTrack{0};
    std::atomic<int> stepNow[hz::NTR];
    std::atomic<juce::uint32> flashUntil[hz::NTR];
    std::atomic<float> level[hz::NVOICE];
    void panic() { engine->panicReq.store(true); }
    int patternVersion() const { return patVersion.load(); }   /* every sound and effect tail off, now */
    /* the step each track last really played (its condition true), and how many hits so far: the STUDIO lights it */
    int firedStep(int t) const { return engine->fired[t].load(); }
    uint32_t firedNum(int t) const { return engine->firedCount[t].load(); }
    std::atomic<float> mainLevel{0.0f}, gainReduction{0.0f};
    std::atomic<float> bpmNow{120.0f};
    std::atomic<int> patSteps{16};                   /* the playing pattern's length (steps of 1/16) */
    std::atomic<int> patPos{0};                      /* where it is in it */

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties buses();
    std::unique_ptr<hz::Engine> engine;
    std::vector<juce::RangedAudioParameter *> params;
    mutable juce::SpinLock lock;
    std::vector<hz::Pattern> pats;
    std::atomic<int> patVersion{1};
    int patVersionEngine = 0, patEngine = -1;
    hz::PoolSound poolUi[hz::NPOOL];
public:
    juce::String poolName[hz::NPOOL];          /* the pool sounds' names (empty: the machine's name shows) */
    static juce::String randomName();          /* two words, at most 12 letters: for naming */
private:
    std::atomic<int> poolVersion{1};
    int poolVersionEngine = 0;
    std::vector<float> kit;
    double internalPpq = 0.0, patStartPpq = 0.0;
    double clkNow = 0.0;        /* the clock while the DAW plays: where the last block ended */
    bool clkRun = false;
    double nextDecidedAt = -1.0;
    int tempBack = -1;          /* TEMP JUMP: the pattern to go back to at this one's end (-1: none) */
    bool autoNext = false;      /* the queued pattern comes from the chain, the song or TEMP JUMP: always on the beat */
    std::vector<float> resBuf;                 /* (sized in prepareToPlay: 60 s) */
    int resPos = 0, resLen = 0, prevN = 0;
    std::vector<float> prevBlock;
    std::vector<float> inMono;                 /* (sized in prepareToPlay) */
    bool inLive = false;
    int resSource = 0;              /* the block before (mono): a pass that began in it */
    double resLastInPat = -1.0;
    void timerCallback() override;             /* finishes a resampling (file, slot, track) */       /* the pattern start for which the chain/song already chose the next one */
    struct NoteOff { int left; juce::uint8 ch, note; };
    std::array<NoteOff, 512> offs{};   /* MIDI tracks: notes still to end (samples left) */
    int nOffs = 0;
    std::array<hz::Engine::MidiOut, hz::Engine::MAXMIDIOUT> notesNow{};   /* this block's notes (pos in the block) */
    int nNotesNow = 0;       /* the pattern start for which the chain/song already chose the next one */
    bool wasPlaying = false;
    struct PadHit { int track; float vel; int note; int rec; };
    juce::AbstractFifo hitFifo{64};
    PadHit hits[64];
    std::vector<float> outScratch;
    std::vector<std::shared_ptr<hz::SampleData>> sampleStore;
    float ccFilter = 0.0f;
    std::atomic<int> currentPreset{0};
    struct UserPreset { juce::String name; juce::File file; };
    std::vector<UserPreset> userPresets;
    int patternSteps(const hz::Pattern &p) const;
    void switchTo(int i);
    void handleMidi(const juce::MidiMessage &m, double hostBeats);
    bool hostMessage(const juce::MidiMessage &m);
    bool hostNote(int pattern, int track, double beats);
    void writeLink(juce::ValueTree &t) const;
    bool led = false;        /* (audio thread) this block: linked, and the host plays */
    juce::ValueTree projectTree() const;
    void loadProject(const juce::ValueTree &t);
    void factoryProject(int i);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HzProcessor)
};
