/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace hz
{
const char *const TR_SHORT[NTR] = {"BD", "SD", "RS", "CP", "BT", "LT", "MT", "HT", "CH", "OH", "CY", "CB"};
const char *const TR_NAME[NTR] = {"BASS DRUM", "SNARE DRUM", "RIM SHOT", "HAND CLAP", "BASS TOM", "LOW TOM",
                                  "MID TOM", "HI TOM", "CLOSED HIHAT", "OPEN HIHAT", "CYMBAL", "COWBELL"};
/* BD, SD, BT and LT have a voice each; RS/CP, MT/HT, CH/OH and CY/CB share one */
const int TR_VOICE[NTR] = {0, 1, 2, 2, 3, 4, 5, 5, 6, 6, 7, 7};
const int TR_NOTE[NTR] = {36, 38, 37, 39, 41, 43, 45, 50, 42, 46, 49, 56};

const char *const MACH_NAME[NMACH] = {
    "BD HARD", "BD CLASSIC", "BD FM", "BD PLASTIC", "BD SILKY", "BD SHARP", "BD ACOUSTIC",
    "SD HARD", "SD CLASSIC", "SD FM", "SD NATURAL", "SD ACOUSTIC",
    "RS HARD", "RS CLASSIC", "CP CLASSIC",
    "BT CLASSIC", "XT CLASSIC",
    "CH CLASSIC", "CH METALLIC", "OH CLASSIC", "OH METALLIC", "HH BASIC", "HH LAB",
    "CY CLASSIC", "CY METALLIC", "CY RIDE", "CB CLASSIC", "CB METALLIC",
    "SY DUAL VCO", "SY CHIP", "SY RAW",
    "BD T-BRIDGE", "XT T-BRIDGE",
    "UT NOISE", "UT IMPULSE", "DISABLE"};

const char *const MACH_KNOB[NMACH][8] = {
    {"TUN", "SWT", "SNP", "DEC", "WAV", "HLD", "TIC", "LEV"},   /* BD HARD */
    {"TUN", "SWT", "SWD", "DEC", "WAV", "HLD", "TRA", "LEV"},   /* BD CLASSIC */
    {"TUN", "SWT", "FMD", "DEC", "FMT", "FMS", "FMA", "LEV"},   /* BD FM */
    {"TUN", "SWT", "SWD", "DEC", "TYP", "MOD", "TIC", "LEV"},   /* BD PLASTIC */
    {"TUN", "SWT", "SWD", "DEC", "HLD", "DUS", "CLK", "LEV"},   /* BD SILKY */
    {"TUN", "SWT", "SWD", "DEC", "HLD", "TIC", "WAV", "LEV"},   /* BD SHARP */
    {"TUN", "SWT", "SWD", "DEC", "HLD", "IMP", "WAV", "LEV"},   /* BD ACOUSTIC */
    {"TUN", "SWT", "SWD", "DEC", "TIC", "NOD", "NOL", "LEV"},   /* SD HARD */
    {"TUN", "DET", "BAL", "DEC", "SNP", "NOD", "NOL", "LEV"},   /* SD CLASSIC */
    {"TUN", "FMT", "FMD", "DEC", "FMA", "NOD", "NOL", "LEV"},   /* SD FM */
    {"TUN", "DEC", "BAL", "BDY", "HPF", "LPF", "RES", "LEV"},   /* SD NATURAL */
    {"TUN", "NOD", "NOL", "BDY", "HLD", "IMP", "SWD", "LEV"},   /* SD ACOUSTIC */
    {"TUN", "SWT", "SWD", "DEC", "SYM", "TIC", "NOL", "LEV"},   /* RS HARD */
    {"T1", "T2", "BAL", "DEC", "SYM", "TIC", "NOL", "LEV"},     /* RS CLASSIC */
    {"RAT", "NUM", "RND", "CPD", "TON", "NOD", "NOL", "LEV"},   /* CP CLASSIC */
    {"TUN", "SWD", "DEC", "SNP", "NOL", "", "", "LEV"},         /* BT CLASSIC */
    {"TUN", "SWT", "SWD", "DEC", "TON", "NOD", "NOL", "LEV"},   /* XT CLASSIC */
    {"TUN", "DEC", "COL", "", "", "", "", "LEV"},               /* CH CLASSIC */
    {"TUN", "DEC", "", "", "", "", "", "LEV"},                  /* CH METALLIC */
    {"TUN", "DEC", "COL", "", "", "", "", "LEV"},               /* OH CLASSIC */
    {"TUN", "DEC", "", "", "", "", "", "LEV"},                  /* OH METALLIC */
    {"TUN", "TON", "TRD", "DEC", "RST", "", "", "LEV"},         /* HH BASIC */
    {"OS1", "OS2", "OS3", "OS4", "OS5", "OS6", "DEC", "LEV"},   /* HH LAB */
    {"TUN", "TON", "DEC", "COL", "", "", "", "LEV"},            /* CY CLASSIC */
    {"TUN", "TON", "TRD", "DEC", "", "", "", "LEV"},            /* CY METALLIC */
    {"TUN", "TYP", "HIT", "DEC", "", "", "", "LEV"},            /* CY RIDE */
    {"TUN", "DEC", "DET", "PW1", "PW2", "", "", "LEV"},         /* CB CLASSIC */
    {"TUN", "DEC", "DET", "PW1", "PW2", "", "", "LEV"},         /* CB METALLIC */
    {"TUN", "DET", "DC1", "DC2", "CFG", "BND", "BAL", "LEV"},   /* SY DUAL VCO */
    {"TUN", "DEC", "OF2", "OF3", "OF4", "WAV", "SPD", "LEV"},   /* SY CHIP */
    {"TUN", "DEC", "DET", "NLV", "WV1", "WV2", "BAL", "LEV"},   /* SY RAW */
    {"TUN", "DEC", "SWP", "SWT", "TON", "CLK", "DRV", "LEV"},   /* BD T-BRIDGE */
    {"TUN", "DEC", "SWP", "SWT", "TON", "CLK", "DRV", "LEV"},   /* XT T-BRIDGE */
    {"LPF", "LPQ", "ATK", "DEC", "HPF", "SWD", "SWT", "LEV"},   /* UT NOISE */
    {"ATK", "DEC", "POL", "", "", "", "", "LEV"},               /* UT IMPULSE */
    {"", "", "", "", "", "", "", ""},                           /* DISABLE */
};

const float MACH_DEF[NMACH][8] = {
    {0.5f, 0.5f, 0.3f, 0.32f, 0.15f, 0.3f, 0.45f, 0.8f},
    {0.5f, 0.4f, 0.45f, 0.5f, 0.0f, 0.15f, 0.35f, 0.8f},
    {0.5f, 0.35f, 0.3f, 0.5f, 0.45f, 0.3f, 0.35f, 0.8f},
    {0.5f, 0.3f, 0.35f, 0.55f, 0.0f, 0.3f, 0.2f, 0.8f},
    {0.5f, 0.4f, 0.4f, 0.55f, 0.1f, 0.1f, 0.2f, 0.8f},
    {0.5f, 0.25f, 0.55f, 0.45f, 0.1f, 0.45f, 0.0f, 0.8f},
    {0.5f, 0.35f, 0.35f, 0.5f, 0.1f, 0.4f, 0.0f, 0.8f},
    {0.5f, 0.3f, 0.45f, 0.7f, 0.3f, 0.69f, 0.55f, 0.75f},
    {0.5f, 0.5f, 0.5f, 0.35f, 0.5f, 0.45f, 0.55f, 0.75f},
    {0.5f, 0.5f, 0.35f, 0.35f, 0.4f, 0.4f, 0.5f, 0.75f},
    {0.5f, 0.35f, 0.5f, 0.5f, 0.35f, 0.75f, 0.3f, 0.75f},
    {0.5f, 0.4f, 0.55f, 0.5f, 0.1f, 0.4f, 0.3f, 0.75f},
    {0.5f, 0.2f, 0.3f, 0.2f, 0.5f, 0.3f, 0.2f, 0.7f},
    {0.5f, 0.5f, 0.5f, 0.2f, 0.5f, 0.3f, 0.15f, 0.7f},
    {0.25f, 0.5f, 0.3f, 0.45f, 0.35f, 0.6f, 0.7f, 0.75f},
    {0.5f, 0.35f, 0.5f, 0.2f, 0.1f, 0.0f, 0.0f, 0.8f},
    {0.5f, 0.3f, 0.35f, 0.5f, 0.3f, 0.3f, 0.15f, 0.75f},
    {0.5f, 0.2f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f},
    {0.5f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f},
    {0.5f, 0.55f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f},
    {0.5f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f},
    {0.5f, 0.5f, 0.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.6f},
    {0.2f, 0.32f, 0.44f, 0.56f, 0.68f, 0.8f, 0.3f, 0.6f},
    {0.5f, 0.5f, 0.7f, 0.5f, 0.0f, 0.0f, 0.0f, 0.5f},
    {0.5f, 0.5f, 0.2f, 0.7f, 0.0f, 0.0f, 0.0f, 0.5f},
    {0.5f, 0.3f, 0.5f, 0.65f, 0.0f, 0.0f, 0.0f, 0.5f},
    {0.5f, 0.4f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 0.6f},
    {0.5f, 0.4f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 0.6f},
    {0.5f, 0.55f, 0.4f, 0.35f, 0.0f, 0.5f, 0.5f, 0.6f},
    {0.5f, 0.4f, 0.5f, 0.5f, 0.5f, 0.0f, 0.4f, 0.55f},
    {0.5f, 0.4f, 0.55f, 0.0f, 0.0f, 0.4f, 0.5f, 0.6f},
    {0.5f, 0.45f, 0.3f, 0.3f, 0.5f, 0.25f, 0.2f, 0.8f},
    {0.5f, 0.4f, 0.35f, 0.3f, 0.55f, 0.2f, 0.15f, 0.8f},
    {0.75f, 0.2f, 0.0f, 0.4f, 0.0f, 0.5f, 0.3f, 0.6f},
    {0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.7f},
    {0, 0, 0, 0, 0, 0, 0, 0},
};

const char *const FILT_NAME[NFILT] = {"LP2", "LP1", "BP", "HP1", "HP2", "BS", "PK"};
const char *const WAV_NAME[NWAV] = {"TRI", "SIN", "SQR", "SAW", "EXP", "RMP", "RND"};
const char *const LMODE_NAME[NLMODE] = {"FRE", "TRG", "HLD", "ONE", "HLF"};
static const char *const ONOFF[2] = {"OFF", "ON"};
static const char *const PREPOST[2] = {"PRE", "POST"};
static const char *const RATIO[4] = {"1:2", "1:4", "1:8", "MAX"};
static const char *const SCEQ[4] = {"OFF", "LPF", "HPF", "HIT"};
static const char *const LMUL[24] = {"1", "2", "4", "8", "16", "32", "64", "128", "256", "512", "1K", "2K",
                                     ".1", ".2", ".4", ".8", ".16", ".32", ".64", ".128", ".256", ".512", ".1K",
                                     ".2K"};
static const char *const PAGE_LBL[TP_MACH] = {
    "", "", "", "", "", "", "", "",
    "TUN", "FIN", "BR", "SMP", "STA", "END", "LOP", "LEV",
    "ATK", "DEC", "SUS", "REL", "FRQ", "RES", "TYP", "ENV",
    "ATK", "HLD", "DEC", "OVR", "DEL", "REV", "PAN", "VOL",
    "SM2", "TU2", "ST2", "LV2", "SRR", "BWH", "BWL", "BWP", "SLC", "SLI",
    "SPD", "MUL", "FAD", "DST", "WAV", "SPH", "MOD", "DEP",
    "SPD", "MUL", "FAD", "DST", "WAV", "SPH", "MOD", "DEP", "TRK"};
static const char *const BWPOS[2] = {"PRE", "POST"};
static const char *const SLICES[7] = {"OFF", "2", "4", "8", "16", "32", "64"};
static const char *const VOICES[2] = {"CLASSIC", "SPLIT"};

const std::vector<int> &machinesFor(int track)
{
    static std::vector<int> lists[NTR];
    if (lists[0].empty()) {
        auto range = [](std::vector<int> &v, int a, int b) { for (int m = a; m <= b; ++m) v.push_back(m); };
        auto tail = [](std::vector<int> &v) { v.push_back(M_UT_NOISE); v.push_back(M_UT_IMPULSE); v.push_back(M_DISABLE); };
        auto sy = [&](std::vector<int> &v) { range(v, M_SY_DUAL_VCO, M_SY_RAW); };
        range(lists[T_BD], M_BD_HARD, M_BD_ACOUSTIC); lists[T_BD].push_back(M_BD_TBRIDGE); range(lists[T_BD], M_SD_HARD, M_SD_ACOUSTIC); sy(lists[T_BD]);
        range(lists[T_SD], M_SD_HARD, M_SD_ACOUSTIC); range(lists[T_SD], M_BD_HARD, M_BD_ACOUSTIC); lists[T_SD].push_back(M_BD_TBRIDGE); sy(lists[T_SD]);
        range(lists[T_RS], M_RS_HARD, M_RS_CLASSIC); sy(lists[T_RS]); range(lists[T_RS], M_BD_HARD, M_SD_ACOUSTIC);
        lists[T_RS].push_back(M_CP_CLASSIC);
        lists[T_CP].push_back(M_CP_CLASSIC); sy(lists[T_CP]); range(lists[T_CP], M_BD_HARD, M_RS_CLASSIC);
        lists[T_BT].push_back(M_BT_CLASSIC); lists[T_BT].push_back(M_XT_TBRIDGE);
        for (int t : {T_LT, T_MT, T_HT}) { lists[t].push_back(M_XT_CLASSIC); lists[t].push_back(M_XT_TBRIDGE); }
        for (int m : {M_CH_CLASSIC, M_CH_METALLIC, M_HH_BASIC, M_HH_LAB, M_OH_CLASSIC, M_OH_METALLIC}) lists[T_CH].push_back(m);
        for (int m : {M_OH_CLASSIC, M_OH_METALLIC, M_HH_BASIC, M_HH_LAB, M_CH_CLASSIC, M_CH_METALLIC}) lists[T_OH].push_back(m);
        for (int m : {M_CY_CLASSIC, M_CY_METALLIC, M_CY_RIDE, M_CB_CLASSIC, M_CB_METALLIC}) lists[T_CY].push_back(m);
        for (int m : {M_CB_CLASSIC, M_CB_METALLIC, M_CY_CLASSIC, M_CY_METALLIC, M_CY_RIDE}) lists[T_CB].push_back(m);
        for (auto &l : lists) tail(l);
    }
    return lists[track];
}

/* the kit's start: the hardware's classic line-up */
static const int DEF_MACH[NTR] = {M_BD_HARD, M_SD_HARD, M_RS_HARD, M_CP_CLASSIC, M_BT_CLASSIC, M_XT_CLASSIC,
                                  M_XT_CLASSIC, M_XT_CLASSIC, M_CH_CLASSIC, M_OH_CLASSIC, M_CY_CLASSIC, M_CB_CLASSIC};
static const float DEF_TUNE[NTR] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.4f, 0.5f, 0.6f, 0.5f, 0.5f, 0.5f, 0.5f};

static ParamDef mk(const char *id, const char *name, const char *label, float def, Kind k, int steps,
                   const char *const *choices, int track, int tp)
{
    ParamDef d{};
    std::snprintf(d.id, sizeof d.id, "%s", id);
    std::snprintf(d.name, sizeof d.name, "%s", name);
    std::snprintf(d.label, sizeof d.label, "%s", label);
    d.def = def; d.kind = k; d.steps = steps; d.choices = choices; d.track = track; d.tp = tp;
    return d;
}

const std::vector<ParamDef> &params()
{
    static std::vector<ParamDef> v;
    if (!v.empty())
        return v;
    v.reserve(NTR * NTP + NGLOBAL);
    char id[24], name[40];
    for (int t = 0; t < NTR; ++t) {
        const char *s = TR_SHORT[t];
        const int m = DEF_MACH[t];
        const auto &ml = machinesFor(t);
        int mi = 0;
        for (size_t i = 0; i < ml.size(); ++i) if (ml[i] == m) mi = (int)i;
        for (int k = 0; k < 8; ++k) {
            std::snprintf(id, sizeof id, "%s_src%d", s, k + 1);
            std::snprintf(name, sizeof name, "%s SRC %c", s, 'A' + k);
            float d = MACH_DEF[m][k];
            if (k == 0 && std::strcmp(MACH_KNOB[m][0], "TUN") == 0) d = DEF_TUNE[t];
            v.push_back(mk(id, name, "SRC", d, K_U, 0, nullptr, t, TP_SRC0 + k));
        }
        auto add = [&](int tp, const char *sid, const char *pname, float d, Kind k, int steps = 0,
                       const char *const *ch = nullptr) {
            std::snprintf(id, sizeof id, "%s_%s", s, sid);
            std::snprintf(name, sizeof name, "%s %s", s, pname);
            v.push_back(mk(id, name, tp < TP_MACH ? PAGE_LBL[tp] : sid, d, k, steps, ch, t, tp));
        };
        add(TP_S_TUN, "stun", "Sample Tune", 0.5f, K_TUNE);
        add(TP_S_FIN, "sfin", "Sample Fine", 0.5f, K_FINE);
        add(TP_S_BR, "sbr", "Sample Bit Reduction", 0.0f, K_U);
        add(TP_S_SMP, "ssmp", "Sample Slot", 0.0f, K_SMP, 128);
        add(TP_S_STA, "ssta", "Sample Start", 0.0f, K_U);
        add(TP_S_END, "send", "Sample End", 1.0f, K_U);
        add(TP_S_LOP, "slop", "Sample Loop", 0.0f, K_ONOFF, 2, ONOFF);
        add(TP_S_LEV, "slev", "Sample Level", 0.75f, K_U);
        add(TP_F_ATK, "fatk", "Filter Attack", 0.0f, K_TIME);
        add(TP_F_DEC, "fdec", "Filter Decay", 0.5f, K_TIME);
        add(TP_F_SUS, "fsus", "Filter Sustain", 0.0f, K_U);
        add(TP_F_REL, "frel", "Filter Release", 0.3f, K_TIME);
        add(TP_F_FRQ, "ffrq", "Filter Frequency", 1.0f, K_FREQ);
        add(TP_F_RES, "fres", "Filter Resonance", 0.0f, K_U);
        add(TP_F_TYP, "ftyp", "Filter Type", 0.0f, K_CHOICE, NFILT, FILT_NAME);
        add(TP_F_ENV, "fenv", "Filter Env Depth", 0.5f, K_BI);
        add(TP_A_ATK, "aatk", "Amp Attack", 0.0f, K_TIME);
        add(TP_A_HLD, "ahld", "Amp Hold", 1.0f, K_TIME);
        add(TP_A_DEC, "adec", "Amp Decay", 1.0f, K_TIME);
        add(TP_A_OVR, "aovr", "Overdrive", 0.0f, K_U);
        add(TP_A_DEL, "adel", "Delay Send", 0.0f, K_U);
        add(TP_A_REV, "arev", "Reverb Send", 0.0f, K_U);
        add(TP_A_PAN, "apan", "Pan", 0.5f, K_PAN);
        add(TP_A_VOL, "avol", "Volume", 0.8f, K_U);
        add(TP_X_SMP, "x_smp", "Sample 2 Slot", 0.0f, K_SMP, 128);
        add(TP_X_TUN, "x_tun", "Sample 2 Tune", 0.5f, K_TUNE);
        add(TP_X_STA, "x_sta", "Sample 2 Start", 0.0f, K_U);
        add(TP_X_LEV, "x_lev", "Sample 2 Level", 0.75f, K_U);
        add(TP_X_SRR, "x_srr", "Sample Rate Reduction", 0.0f, K_U);
        add(TP_X_BWH, "x_bwh", "Base-Width HP", 0.0f, K_FREQ);
        add(TP_X_BWL, "x_bwl", "Base-Width LP", 1.0f, K_FREQ);
        add(TP_X_BWP, "x_bwp", "Base-Width Position", 1.0f, K_CHOICE, 2, BWPOS);
        add(TP_X_SLC, "x_slc", "Slices", 0.0f, K_CHOICE, 7, SLICES);
        add(TP_X_SLI, "x_sli", "Slice", 0.0f, K_CHOICE, 64, nullptr);
        add(TP_L_SPD, "lspd", "LFO Speed", 0.75f, K_LSPD);
        add(TP_L_MUL, "lmul", "LFO Multiplier", choiceValue(2, 24), K_LMUL, 24, LMUL);
        add(TP_L_FAD, "lfad", "LFO Fade", 0.5f, K_BI);
        add(TP_L_DST, "ldst", "LFO Destination", 0.0f, K_LDST, NLFODST + 1);
        add(TP_L_WAV, "lwav", "LFO Waveform", 0.0f, K_CHOICE, NWAV, WAV_NAME);
        add(TP_L_SPH, "lsph", "LFO Start Phase", 0.0f, K_U);
        add(TP_L_MOD, "lmod", "LFO Trig Mode", 0.0f, K_CHOICE, NLMODE, LMODE_NAME);
        add(TP_L_DEP, "ldep", "LFO Depth", 0.5f, K_BI);
        add(TP_M_SPD, "mspd", "LFO2 Speed", 0.6f, K_LSPD);
        add(TP_M_MUL, "mmul", "LFO2 Multiplier", choiceValue(2, 24), K_LMUL, 24, LMUL);
        add(TP_M_FAD, "mfad", "LFO2 Fade", 0.5f, K_BI);
        add(TP_M_DST, "mdst", "LFO2 Destination", 0.0f, K_LDST, NLFO2DST + 1);
        add(TP_M_WAV, "mwav", "LFO2 Waveform", 0.0f, K_CHOICE, NWAV, WAV_NAME);
        add(TP_M_SPH, "msph", "LFO2 Start Phase", 0.0f, K_U);
        add(TP_M_MOD, "mmod", "LFO2 Trig Mode", 0.0f, K_CHOICE, NLMODE, LMODE_NAME);
        add(TP_M_DEP, "mdep", "LFO2 Depth", 0.5f, K_BI);
        add(TP_M_TRK, "mtrk", "LFO2 Target Track", 0.0f, K_TRK, NTR + 1);
        add(TP_MACH, "mach", "Machine", choiceValue(mi, (int)ml.size()), K_MACH, (int)ml.size());
        add(TP_T_NOTE, "note", "Trig Note", 0.5f, K_NOTE);
        add(TP_T_VEL, "vel", "Trig Velocity", 100.0f / 127.0f, K_U);
        add(TP_T_LEN, "len", "Trig Length", 0.3f, K_LEN);
    }
    auto g = [&](int gp, const char *sid, const char *pname, const char *lbl, float d, Kind k, int steps = 0,
                 const char *const *ch = nullptr) { v.push_back(mk(sid, pname, lbl, d, k, steps, ch, -1, gp)); };
    g(G_DLY_TIM, "dly_tim", "Delay Time", "TIM", 23.0f / 127.0f, K_U);
    g(G_DLY_X, "dly_x", "Delay Pingpong", "X", 0.0f, K_ONOFF, 2, ONOFF);
    g(G_DLY_WID, "dly_wid", "Delay Width", "WID", 0.75f, K_BI);
    g(G_DLY_FDB, "dly_fdb", "Delay Feedback", "FDB", 0.4f, K_U);
    g(G_DLY_HPF, "dly_hpf", "Delay HP Filter", "HPF", 0.1f, K_FREQ);
    g(G_DLY_LPF, "dly_lpf", "Delay LP Filter", "LPF", 0.85f, K_FREQ);
    g(G_DLY_REV, "dly_rev", "Delay Reverb Send", "REV", 0.0f, K_U);
    g(G_DLY_VOL, "dly_vol", "Delay Volume", "VOL", 0.6f, K_U);
    g(G_REV_PRE, "rev_pre", "Reverb Pre-delay", "PRE", 0.1f, K_U);
    g(G_REV_DEC, "rev_dec", "Reverb Decay", "DEC", 0.45f, K_U);
    g(G_REV_FRQ, "rev_frq", "Reverb Shelf Freq", "FRQ", 0.6f, K_FREQ);
    g(G_REV_GAI, "rev_gai", "Reverb Shelf Gain", "GAI", 0.6f, K_U);
    g(G_REV_HPF, "rev_hpf", "Reverb HP Filter", "HPF", 0.15f, K_FREQ);
    g(G_REV_LPF, "rev_lpf", "Reverb LP Filter", "LPF", 0.8f, K_FREQ);
    g(G_REV_VOL, "rev_vol", "Reverb Volume", "VOL", 0.6f, K_U);
    g(G_DIS_AMT, "dis_amt", "Distortion Amount", "AMT", 0.0f, K_U);
    g(G_DIS_SYM, "dis_sym", "Distortion Symmetry", "SYM", 0.5f, K_BI);
    g(G_DIS_DOV, "dis_dov", "Delay Overdrive", "DOV", 0.0f, K_U);
    g(G_DIS_DEL, "dis_del", "Delay Dist/Comp", "DEL", 0.0f, K_CHOICE, 2, PREPOST);
    g(G_DIS_REV, "dis_rev", "Reverb Dist/Comp", "REV", 0.0f, K_CHOICE, 2, PREPOST);
    g(G_CMP_THR, "cmp_thr", "Comp Threshold", "THR", 1.0f, K_U);
    g(G_CMP_ATK, "cmp_atk", "Comp Attack", "ATK", 0.4f, K_U);
    g(G_CMP_REL, "cmp_rel", "Comp Release", "REL", 0.4f, K_U);
    g(G_CMP_MUP, "cmp_mup", "Comp Makeup", "MUP", 0.0f, K_U);
    g(G_CMP_RAT, "cmp_rat", "Comp Ratio", "RAT", 0.0f, K_CHOICE, 4, RATIO);
    g(G_CMP_SEQ, "cmp_seq", "Comp Sidechain EQ", "SEQ", 0.0f, K_CHOICE, 4, SCEQ);
    g(G_CMP_MIX, "cmp_mix", "Comp Mix", "MIX", 1.0f, K_U);
    g(G_CMP_VOL, "cmp_vol", "Comp Volume", "VOL", 0.8f, K_U);
    g(G_FL_SPD, "fxl_spd", "FX LFO Speed", "SPD", 0.75f, K_LSPD);
    g(G_FL_MUL, "fxl_mul", "FX LFO Multiplier", "MUL", choiceValue(2, 24), K_LMUL, 24, LMUL);
    g(G_FL_FAD, "fxl_fad", "FX LFO Fade", "FAD", 0.5f, K_BI);
    g(G_FL_DST, "fxl_dst", "FX LFO Destination", "DST", 0.0f, K_FLDST, NFXLFODST + 1);
    g(G_FL_WAV, "fxl_wav", "FX LFO Waveform", "WAV", 0.0f, K_CHOICE, NWAV, WAV_NAME);
    g(G_FL_SPH, "fxl_sph", "FX LFO Start Phase", "SPH", 0.0f, K_U);
    g(G_FL_MOD, "fxl_mod", "FX LFO Trig Mode", "MOD", 0.0f, K_CHOICE, NLMODE, LMODE_NAME);
    g(G_FL_DEP, "fxl_dep", "FX LFO Depth", "DEP", 0.5f, K_BI);
    g(G_ACCENT, "accent", "Accent Level", "ACC", 0.5f, K_U);
    g(G_SWING, "swing", "Swing", "SWG", 0.0f, K_SWING);
    g(G_TEMPO, "tempo", "Tempo", "BPM", (120.0f - 30.0f) / 270.0f, K_BPM);
    g(G_VOLUME, "volume", "Main Volume", "VOL", 0.8f, K_U);
    g(G_VOICES, "voices", "Voice Mode", "VCE", 0.0f, K_CHOICE, 2, VOICES);
    g(G_FIX, "fix_vel_on", "Fixed Velocity", "FIX", 0.0f, K_ONOFF, 2, ONOFF);
    g(G_FIXVEL, "fix_vel", "Fixed Velocity Amount", "FVL", 100.0f / 127.0f, K_U);
    g(G_CLICK, "click", "Click Track", "CLK", 0.0f, K_ONOFF, 2, ONOFF);
    g(G_CLKVOL, "click_vol", "Click Volume", "CVL", 0.6f, K_U);
    g(G_QUANT, "rec_quant", "Live Rec Quantize", "QNT", 0.0f, K_ONOFF, 2, ONOFF);
    g(G_AGE, "age", "Circuit Age", "AGE", 0.35f, K_U);
    return v;
}

static std::string fmt(const char *f, double x)
{
    char b[32];
    std::snprintf(b, sizeof b, f, x);
    return b;
}

std::string paramText(int p, float v, int machine)
{
    const auto &ps = params();
    if (p < 0 || p >= (int)ps.size())
        return "";
    const ParamDef &d = ps[(size_t)p];
    const int v127 = (int)std::lround(v * 127.0f);
    switch (d.kind) {
    case K_CHOICE: case K_ONOFF: return d.choices ? std::string(d.choices[choiceIndex(v, d.steps)]) : fmt("%.0f", choiceIndex(v, d.steps) + 1);
    case K_LMUL: return d.choices[choiceIndex(v, d.steps)];
    case K_BI: return fmt("%+.0f", std::lround(v * 127.0f) - 64.0);
    case K_PAN: {
        const long x = std::lround(v * 127.0f) - 64;
        return x == 0 ? "C" : fmt(x < 0 ? "L%.0f" : "R%.0f", (double)std::labs(x));
    }
    case K_TUNE: return fmt("%+.1f", (v - 0.5f) * 48.0f);
    case K_FINE: return fmt("%+.0f", std::lround(v * 127.0f) - 64.0);
    case K_SMP: { const int i = choiceIndex(v, d.steps); return i == 0 ? "OFF" : fmt("%.0f", i); }
    case K_BPM: return fmt("%.1f", 30.0 + v * 270.0);
    case K_SWING: return fmt("%.0f%%", 50.0 + v * 30.0);
    case K_LSPD: return fmt("%+.0f", std::lround(v * 127.0f) - 64.0);
    case K_NOTE: return fmt("%+.0f", (double)std::lround((v - 0.5f) * 48.0f));
    case K_LEN: return fmt("%.2f", 0.125 * std::pow(2.0, v * 10.0));
    case K_MACH: {
        const auto &ml = machinesFor(d.track);
        return MACH_NAME[ml[(size_t)choiceIndex(v, (int)ml.size())]];
    }
    case K_LDST: {
        const int i = choiceIndex(v, d.steps);
        if (i == 0) return "OFF";
        const int tp = i - 1;
        if (tp < 8) return machine >= 0 && MACH_KNOB[machine][tp][0] ? MACH_KNOB[machine][tp] : fmt("SRC%.0f", tp + 1);
        /* SRC, SMP, FLT, AMP (8 each), EXT, then LFO 1's knobs (only in LFO 2's list) */
        static const char *const pg4[4] = {"SRC", "SMP", "FLT", "AMP"};
        const char *pg = tp < TP_X_SMP ? pg4[tp / 8] : tp < TP_L_SPD ? "EXT" : "LFO";
        return std::string(pg) + ":" + (tp < TP_MACH ? PAGE_LBL[tp] : "");
    }
    case K_TRK: { const int i = choiceIndex(v, d.steps); return i == 0 ? std::string("OWN") : std::string(TR_SHORT[i - 1]); }
    case K_FLDST: {
        const int i = choiceIndex(v, d.steps);
        return i == 0 ? std::string("OFF") : std::string(ps[(size_t)gidx(i - 1)].label);
    }
    default: break;
    }
    (void)machine;
    return fmt("%.0f", v127);
}
} // namespace hz
