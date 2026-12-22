/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The panel, 1600 x 910 units, drawn as the real thing (Render.h): matte black powder-coated steel, twelve frosted
 * silicone pads lit cyan from inside, sixteen rubber step keys whose numbers glow synthwave purple, black rubber
 * function keys, eight data encoders and the pixel display behind its glass. The static parts (the coat, the print,
 * the logo, the badge, dust) are one picture, made again only when the size changes; the controls are components.
 *
 * The workflow: the PAGE keys (STEP SYNTH SAMPLE FILTER AMP LFO; with FUNC the extra pages) choose what
 * the eight encoders do for the selected track; REC switches the step keys to the grid; a step held (a right click or
 * a long press latches it) makes the encoders write parameter locks for it, and the arrows nudge its micro timing and
 * retrigs. The mouse has one finger, so FUNC latches too (or hold Shift). */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "Render.h"

namespace hzui
{
class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    /* the computer keyboard as a second hand; a WAV dropped on a pad loads into its track */
    bool keyPressed(const juce::KeyPress &k) override;
    bool isInterestedInFileDrag(const juce::StringArray &files) override;
    void filesDropped(const juce::StringArray &files, int x, int y) override;
    juce::Rectangle<int> padBounds(int i) const;   /* (the snapshot's drop check) */
    void paintLocks(int stepKey);
    void modeMenu(int i);           /* FUNC + a mode key: SOUND, TRACK, PATTERN, SONG */
    void songMenu();
    void sceneMuteMenu(int scene);
    void scaleMenu();
    void askName(int poolSound, juce::String suggest = {});   /* RANDOM opens it again with a new suggestion */
    static uint8_t lockPagesOf(const hz::TrackSeq &ts);
    static bool isKnob(const juce::Component &c);   /* (the tests') a knob or an encoder */
    uint8_t lockPages = 0;
    double lockPagesAt = 0.0, pageDownAt = 0.0;
    Component *pgKey = nullptr;   /* a held step dragged over others: its locks painted onto them */
    static constexpr int W = 1600, H = 910;
    explicit Panel(HzProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void poll();
    std::vector<szoom::Section> zoomSections() const;
    szoom::Sharp sharp;
    static juce::AudioProcessorParameter *tipParam(juce::Component &c, juce::String &label);

    struct Knob;
    struct Encoder;
    struct Key;
    struct Pad;
    struct StepKey;
    struct Display;

    /* the pages */
    enum Page { P_TRIG, P_SRC, P_SMPL, P_FLTR, P_AMP, P_LFO, P_TRIG2, P_SMPL2, P_FLTR2, P_LFO2, P_EUCLID,
                P_DLY, P_REV, P_DIS, P_CMP, P_FXLFO, P_SETUP, P_SETUP2, NPAGE };
    enum PadMode { PM_PLAY, PM_MUTE, PM_CHRO, PM_SCENE, PM_PERF };
    Page page = P_SRC;
    PadMode padMode = PM_PLAY;
    bool fxTrack = false, gridRec = false, funcLatch = false, trkLatch = false, rtrg = false, patMode = false, chainMode = false, songRec = false;
    int bank = 0, stepPage = 0, heldStep = -1;
    juce::uint32 lastStop = 0;
    bool stepRec = false;   /* STEP RECORDING: a pad puts a trig on the active step, which moves on */
    int recCur = 0;
    void stepRecWrite(int track, float vel, int note);
    void stepRecNext();
    int euclidPls = 4, euclidStp = 16, euclidRot = 0;
    std::vector<int> chainBuild;
    std::vector<int> songPicks;           /* SONG: the patterns as they are picked (the same again: one more repeat) */
    int tapCount = 0;
    juce::uint32 tapLast = 0;
    double tapAvg = 0.0;

    /* what an encoder does on this page: a parameter (its index), or one of the special fields */
    struct Slot {
        juce::String name;
        int param = -1;      /* a host parameter (with the selected track) */
        int special = -1;    /* a field that isn't a parameter: the step's trig data, the euclid, ... */
    };
    Slot slot(int k) const;
    juce::String slotValue(int k) const;
    bool slotLocked(int k) const;
    void turn(int k, float delta, bool fine, bool all);
    void resetSlot(int k);
    bool func(const juce::ModifierKeys &m) const { return funcLatch || funcHold || m.isShiftDown(); }
    double lengthRunUntil = 0.0;               /* FUNC + PAGE: more PAGE clicks within 2 s go on lengthening */
    bool funcHold = false;                     /* FUNC held long: it stays on for every key until FUNC is pressed again */
    juce::Component *fnKey = nullptr, *rtKey = nullptr;
    bool soloPads = false;                     /* MUTE mode: the pads solo (REPEAT) */
    double fnDownAt = 0.0;
    juce::String pageName() const;
    void setPage(Page p);
    void pageKey(int i, const juce::ModifierKeys &m);
    void padDown(int pad, float vel, const juce::ModifierKeys &m);
    int sceneBack = -2;        /* SCENE: a pad held by the mouse - the scene to go back to (-2: none held) */
    bool fillLatched = false;  /* FUNC + FILL just now: letting go changes nothing */
    bool mouseClick = false;   /* padDown came from a mouse click (not a key) */
    void padUp(int pad);
    void stepClick(int i, const juce::ModifierKeys &m, bool longPress);
    void arrow(int dir);
    void transport(int k, const juce::ModifierKeys &m);
    void message(const juce::String &a, const juce::String &b = {});
    int sel() const { return proc.selTrack.load(); }
    int trackLength() const;
    HzProcessor &proc;
    hz::Pattern cur;                         /* the pattern as the panel last read it (once per tick) */
    juce::String msgA, msgB;
    juce::uint32 msgUntil = 0;
    int lastTouched = -1;
    juce::uint32 lastTouchAt = 0;
    hz::TrackSeq clipTrack;
    hz::Step clipStep;
    bool clipT = false, clipS = false;
    bool lastCopyPattern = false;   /* FUNC + STOP pastes the pattern (copied last) even after a pattern was picked */
    std::unique_ptr<juce::FileChooser> chooser;
    void loadSampleFor(int t);
    std::vector<juce::Rectangle<float>> controlBounds() const;
    std::vector<juce::String> overlaps() const;

private:
    juce::SharedResourcePointer<dfui::Workers> workers;
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Encoder *> encoders;
    std::vector<Key *> keys;
    Key *yesK = nullptr, *noK = nullptr;
    std::vector<Pad *> pads;
    std::vector<StepKey *> steps;
    std::vector<Knob *> knobs;
    Display *display = nullptr;
    int padHeld = -1;
    juce::uint32 rtrgNext = 0;
    void build();
    juce::Image makeBackground(float sc);
    void timerCallback() override { poll(); }
    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold;
};
juce::Font font(float size, bool bold = false);
} // namespace hzui
