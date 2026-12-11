/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* HERZRASEN's parameters, laid out the way the hardware it is in the spirit of lays them out: twelve drum tracks on
 * eight voices (RS/CP, MT/HT, CH/OH and CY/CB share one each), every track with its MACHINE and five pages of eight
 * knobs - SRC (the machine's own knobs), SMPL (the sample layer), FLTR (the multimode filter and its envelope), AMP
 * (the amp envelope, overdrive, sends, pan, volume) and LFO - plus the TRIG page's defaults; then the FX track
 * (delay, reverb, distortion, compressor, its LFO) and the globals.
 * Values are 0..1 as the host sees them; paramText() shows them the way the display would. */
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hz
{
enum Track { T_BD, T_SD, T_RS, T_CP, T_BT, T_LT, T_MT, T_HT, T_CH, T_OH, T_CY, T_CB, NTR };
constexpr int NVOICE = 8;
extern const char *const TR_SHORT[NTR];   /* "BD" ... */
extern const char *const TR_NAME[NTR];    /* "BASS DRUM" ... */
extern const int TR_VOICE[NTR];           /* the voice a track plays on (0..7) */
extern const int TR_NOTE[NTR];            /* the MIDI notes (General MIDI's drum map) */

/* the machines */
enum Machine {
    M_BD_HARD, M_BD_CLASSIC, M_BD_FM, M_BD_PLASTIC, M_BD_SILKY, M_BD_SHARP, M_BD_ACOUSTIC,
    M_SD_HARD, M_SD_CLASSIC, M_SD_FM, M_SD_NATURAL, M_SD_ACOUSTIC,
    M_RS_HARD, M_RS_CLASSIC, M_CP_CLASSIC,
    M_BT_CLASSIC, M_XT_CLASSIC,
    M_CH_CLASSIC, M_CH_METALLIC, M_OH_CLASSIC, M_OH_METALLIC, M_HH_BASIC, M_HH_LAB,
    M_CY_CLASSIC, M_CY_METALLIC, M_CY_RIDE, M_CB_CLASSIC, M_CB_METALLIC,
    M_SY_DUAL_VCO, M_SY_CHIP, M_SY_RAW,
    M_BD_TBRIDGE, M_XT_TBRIDGE,          /* a struck bridged-T resonator, like the 808's and 909's kick and toms */
    M_UT_NOISE, M_UT_IMPULSE, M_DISABLE,
    NMACH
};
extern const char *const MACH_NAME[NMACH];          /* "BD PUNCH" ... (our own names; the enum below keeps the order) */
extern const char *const MACH_KNOB[NMACH][8];       /* the SRC page's eight knobs ("" = none) */
extern const float MACH_DEF[NMACH][8];              /* their defaults (0..1) */
/* the machines a track may run (the hardware's list), in the order the MACHINE knob steps through them */
const std::vector<int> &machinesFor(int track);

/* a track's parameters: five pages of eight, then the machine and the TRIG page's defaults */
enum TrackParam {
    TP_SRC0, TP_SRC1, TP_SRC2, TP_SRC3, TP_SRC4, TP_SRC5, TP_SRC6, TP_SRC7,
    TP_S_TUN, TP_S_FIN, TP_S_BR, TP_S_SMP, TP_S_STA, TP_S_END, TP_S_LOP, TP_S_LEV,
    TP_F_ATK, TP_F_DEC, TP_F_SUS, TP_F_REL, TP_F_FRQ, TP_F_RES, TP_F_TYP, TP_F_ENV,
    TP_A_ATK, TP_A_HLD, TP_A_DEC, TP_A_OVR, TP_A_DEL, TP_A_REV, TP_A_PAN, TP_A_VOL,
    /* beyond the original: a second sample, sample-rate reduction, a clean HP/LP pair (before or after the filter) */
    TP_X_SMP, TP_X_TUN, TP_X_STA, TP_X_LEV, TP_X_SRR, TP_X_BWH, TP_X_BWL, TP_X_BWP,
    TP_X_SLC, TP_X_SLI,                 /* slicing: the sample cut into a grid of slices, the slice that plays */
    TP_L_SPD, TP_L_MUL, TP_L_FAD, TP_L_DST, TP_L_WAV, TP_L_SPH, TP_L_MOD, TP_L_DEP,
    /* the second LFO, which may also reach another track (TRK) */
    TP_M_SPD, TP_M_MUL, TP_M_FAD, TP_M_DST, TP_M_WAV, TP_M_SPH, TP_M_MOD, TP_M_DEP, TP_M_TRK,
    TP_MACH, TP_T_NOTE, TP_T_VEL, TP_T_LEN,
    NTP
};
constexpr int NLOCKABLE = TP_MACH;      /* what a step may lock: every page */
constexpr int NLFODST = TP_L_SPD;       /* LFO 1's destinations: SRC, SMPL, FLTR, AMP and EXTRA */
constexpr int NLFO2DST = TP_M_SPD;      /* LFO 2's: those and LFO 1's knobs */

enum FilterType { F_LP2, F_LP1, F_BP, F_HP1, F_HP2, F_BS, F_PK, NFILT };
enum LfoWave { W_TRI, W_SIN, W_SQR, W_SAW, W_EXP, W_RMP, W_RND, NWAV };
enum LfoMode { L_FRE, L_TRG, L_HLD, L_ONE, L_HLF, NLMODE };
extern const char *const FILT_NAME[NFILT];
extern const char *const WAV_NAME[NWAV];
extern const char *const LMODE_NAME[NLMODE];

/* the FX track and the globals */
enum Global {
    G_DLY_TIM, G_DLY_X, G_DLY_WID, G_DLY_FDB, G_DLY_HPF, G_DLY_LPF, G_DLY_REV, G_DLY_VOL,
    G_REV_PRE, G_REV_DEC, G_REV_FRQ, G_REV_GAI, G_REV_HPF, G_REV_LPF, G_REV_VOL,
    G_DIS_AMT, G_DIS_SYM, G_DIS_DOV, G_DIS_DEL, G_DIS_REV,
    G_CMP_THR, G_CMP_ATK, G_CMP_REL, G_CMP_MUP, G_CMP_RAT, G_CMP_SEQ, G_CMP_MIX, G_CMP_VOL,
    G_FL_SPD, G_FL_MUL, G_FL_FAD, G_FL_DST, G_FL_WAV, G_FL_SPH, G_FL_MOD, G_FL_DEP,
    G_ACCENT, G_SWING, G_TEMPO, G_VOLUME,
    G_VOICES,                           /* CLASSIC: paired tracks cut each other; SPLIT: every track its own voice */
    G_FIX, G_FIXVEL,                    /* FIXED VELOCITY for the pads */
    G_CLICK, G_CLKVOL,                  /* the click track */
    G_QUANT,                            /* live recording: on the step (ON) or with its micro timing (OFF) */
    G_AGE,                              /* the circuit's age: drift, saturation, supply sag, crosstalk, hiss */
    NGLOBAL
};
constexpr int NFXLFODST = G_FL_SPD;   /* the FX LFO's destinations: delay, reverb, distortion, compressor */

enum Kind : uint8_t { K_U, K_BI, K_CHOICE, K_ONOFF, K_TUNE, K_FINE, K_SMP, K_FREQ, K_TIME, K_PAN, K_BPM, K_SWING,
                      K_MACH, K_NOTE, K_LEN, K_LSPD, K_LMUL, K_LDST, K_FLDST, K_TRK };
struct ParamDef {
    char id[24];          /* the host's id (stable: saved projects) */
    char name[40];        /* the host's name */
    char label[8];        /* the display's three letters */
    float def;            /* 0..1 */
    Kind kind;
    int steps;            /* choices / switches: the number of values; 0 continuous */
    const char *const *choices;
    int track;            /* its track, -1 for the FX track and the globals */
    int tp;               /* its TrackParam, or its Global */
};
const std::vector<ParamDef> &params();
inline int numParams() { return (int)params().size(); }
inline int pidx(int track, int tp) { return track * NTP + tp; }
inline int gidx(int g) { return NTR * NTP + g; }
/* the display's text: "BD PUNCH", "-12", "LP2", "120.0" ... (src: for the SRC knobs, the track's machine) */
std::string paramText(int p, float v, int machine = -1);
/* a choice parameter's value from its index, and back */
inline float choiceValue(int i, int steps) { return steps > 1 ? (float)i / (float)(steps - 1) : 0.0f; }
inline int choiceIndex(float v, int steps)
{
    int i = (int)(v * (float)(steps - 1) + 0.5f);
    return i < 0 ? 0 : (i >= steps ? steps - 1 : i);
}
/* bipolar knobs: 0.5 is the middle, -64..63 on the display */
inline float bip(float v) { return v * 2.0f - 1.0f; }
} // namespace hz
