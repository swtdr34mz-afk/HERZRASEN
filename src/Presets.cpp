/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The factory projects: INIT (the classic kit, an empty bank) and three grooves that show the workflow - parameter
 * locks, trig conditions, retrigs, micro timing, the euclidean generator, LFO 2 across tracks, the FX track. */
#include "PluginProcessor.h"
#include <cstring>

using namespace hz;

int HzProcessor::numFactory() const { return 4; }

void HzProcessor::factoryProject(int idx)
{
    for (int p = 0; p < numParams(); ++p) setValue(p, hz::params()[(size_t)p].def);
    for (int i = 0; i < NPAT; ++i) setPattern(i, Pattern());
    for (int i = 0; i < NPOOL; ++i) setPoolSound(i, PoolSound());
    for (auto &s : scene) for (auto &t : s) for (float &x : t) x = std::numeric_limits<float>::quiet_NaN();
    std::memset(perf, 0, sizeof perf);
    setChain({});
    curPat.store(0);
    auto P = [&](int t, int tp, float v) { setValue(pidx(t, tp), v); };
    auto G = [&](int g, float v) { setValue(gidx(g), v); };
    auto tempo = [&](double bpm) { G(G_TEMPO, (float)((bpm - 30.0) / 270.0)); };
    /* every project: scene 1 opens the filters wide with a little drive, scene 2 is a dark wash; macro 1 adds reverb
     * and delay to the snare and the clap, macro 2 bends the toms up */
    for (int t = 0; t < NTR; ++t) { scene[0][t][TP_F_FRQ] = 1.0f; scene[0][t][TP_A_OVR] = 0.35f; scene[1][t][TP_F_FRQ] = 0.45f; scene[1][t][TP_A_REV] = 0.5f; }
    for (int t : {T_SD, T_CP}) { perf[0][t][TP_A_REV] = 0.6f; perf[0][t][TP_A_DEL] = 0.5f; }
    for (int t : {T_LT, T_MT, T_HT}) perf[1][t][TP_SRC0] = 0.3f;
    if (idx == 0) { tempo(120.0); return; }
    Pattern p;
    auto trig = [&](int t, int s, int vel = -1) -> Step & {
        Step &st = p.t[t].s[s];
        st.type = TRIG_NOTE;
        if (vel >= 0) st.vel = (uint8_t)vel;
        return st;
    };
    if (idx == 1) {   /* HERZSCHLAG: a straight groove, the bass tom as a bassline */
        tempo(124.0);
        setMachine(T_SD, M_SD_CLASSIC);
        P(T_SD, TP_A_REV, 0.25f); P(T_CP, TP_A_REV, 0.45f); P(T_CP, TP_A_VOL, 0.6f);
        P(T_RS, TP_A_DEL, 0.5f); P(T_RS, TP_A_PAN, 0.3f);
        P(T_CH, TP_A_PAN, 0.6f); P(T_CH, TP_A_VOL, 0.55f); P(T_OH, TP_A_VOL, 0.45f); P(T_OH, TP_A_PAN, 0.6f);
        P(T_CH, TP_L_DST, choiceValue(1 + TP_F_FRQ, NLFODST + 1)); P(T_CH, TP_F_FRQ, 0.85f);
        P(T_CH, TP_L_SPD, 0.62f); P(T_CH, TP_L_MUL, choiceValue(1, 24)); P(T_CH, TP_L_DEP, 0.3f);
        P(T_BT, TP_SRC2, 0.45f); P(T_BT, TP_A_OVR, 0.35f); P(T_BT, TP_A_VOL, 0.7f);
        P(T_BT, TP_F_FRQ, 0.45f); P(T_BT, TP_F_RES, 0.45f); P(T_BT, TP_F_ENV, 0.8f); P(T_BT, TP_F_DEC, 0.35f);
        P(T_CY, TP_A_VOL, 0.35f); P(T_CY, TP_A_REV, 0.3f); P(T_CB, TP_A_VOL, 0.45f); P(T_CB, TP_A_DEL, 0.4f);
        for (int t : {T_LT, T_MT, T_HT}) P(t, TP_A_REV, 0.3f), P(t, TP_A_VOL, 0.65f);
        G(G_DLY_TIM, 24.0f / 127.0f); G(G_DLY_X, 1.0f); G(G_DLY_FDB, 0.45f); G(G_DLY_VOL, 0.5f);
        G(G_REV_DEC, 0.5f); G(G_REV_VOL, 0.55f);
        G(G_CMP_THR, 0.7f); G(G_CMP_RAT, choiceValue(1, 4)); G(G_CMP_MUP, 0.12f); G(G_CMP_SEQ, choiceValue(2, 4));
        G(G_DIS_AMT, 0.08f); G(G_SWING, 0.2f);
        for (int s : {0, 4, 8, 12}) trig(T_BD, s, 115);
        { Step &g = trig(T_BD, 14, 70); g.cond = C_AB; g.condA = 2; g.condB = 2; }
        { Step &a = trig(T_BD, 10, 80); a.cond = C_AB; a.condA = 4; a.condB = 4; a.setLock(TP_SRC0, 0.42f); }
        trig(T_SD, 4, 110); trig(T_SD, 12, 110);
        { Step &r = trig(T_SD, 15, 60); r.cond = C_AB; r.condA = 4; r.condB = 4; r.retrig = 1; r.rtrRate = 12; r.rtrLen = 4; r.rtrVel = 90; }
        { Step &gh = trig(T_SD, 7, 35); gh.cond = C_PCT; gh.condA = 10; gh.micro = 6; }
        trig(T_CP, 4, 100); trig(T_CP, 12, 100);
        for (int s = 0; s < 16; ++s) {
            if (s % 4 == 2) continue;
            Step &h = trig(T_CH, s, s % 2 ? 70 : 100);
            if (s % 2) h.micro = -3;
        }
        for (int s : {2, 6, 10, 14}) trig(T_OH, s, 90);
        trig(T_RS, 3, 90);
        { Step &x = trig(T_RS, 11, 90); x.cond = C_PCT; x.condA = 10; }
        { Step &x = trig(T_RS, 13, 80); x.cond = C_PRE; }
        const int notes[4] = {0, 3, -2, 5}, bs[4] = {2, 6, 10, 13};
        for (int i = 0; i < 4; ++i) { Step &b = trig(T_BT, bs[i], 105); b.note = (int8_t)notes[i]; }
        const int tt[6] = {T_HT, T_HT, T_MT, T_MT, T_LT, T_LT};
        for (int i = 0; i < 6; ++i) { Step &x = trig(tt[i], 10 + i, 100); x.cond = C_AB; x.condA = 4; x.condB = 4; }
        { Step &c = trig(T_CY, 0, 100); c.cond = C_AB; c.condA = 1; c.condB = 4; }
        { Step &c = trig(T_CB, 9, 90); c.cond = C_AB; c.condA = 2; c.condB = 4; }
        p.t[T_CB].length = 12;
    } else if (idx == 2) {   /* KAMMERFLIMMERN: fast and broken - euclidean hats, retrig rolls, the FM kick */
        tempo(172.0);
        setMachine(T_BD, M_BD_FM); setMachine(T_SD, M_SD_NATURAL); setMachine(T_CH, M_HH_BASIC);
        P(T_SD, TP_A_REV, 0.3f); P(T_CH, TP_A_VOL, 0.5f); P(T_CH, TP_A_PAN, 0.65f); P(T_OH, TP_A_VOL, 0.4f);
        P(T_BD, TP_A_OVR, 0.4f);
        G(G_REV_DEC, 0.55f); G(G_REV_VOL, 0.5f); G(G_CMP_THR, 0.6f); G(G_CMP_RAT, choiceValue(2, 4)); G(G_CMP_MUP, 0.15f);
        for (int s : {0, 10}) trig(T_BD, s, 120);
        { Step &b = trig(T_BD, 7, 90); b.cond = C_PCT; b.condA = 12; }
        trig(T_SD, 4, 110); trig(T_SD, 12, 110);
        { Step &r = trig(T_SD, 14, 50); r.retrig = 1; r.rtrRate = 12; r.rtrLen = 8; r.rtrVel = 100; r.cond = C_AB; r.condA = 2; r.condB = 2; }
        euclid(p.t[T_CH], 11, 16, 1);
        for (int s = 0; s < 16; ++s) if (p.t[T_CH].s[s].type) p.t[T_CH].s[s].vel = (uint8_t)(s % 2 ? 60 : 100);
        euclid(p.t[T_RS], 3, 7, 0);
        euclid(p.t[T_CB], 5, 9, 2);
        P(T_CB, TP_A_VOL, 0.35f); P(T_CB, TP_A_DEL, 0.4f); P(T_RS, TP_A_VOL, 0.55f);
        { Step &o = trig(T_OH, 6, 90); o.setLock(TP_SRC1, 0.75f); }
        G(G_DLY_TIM, 16.0f / 127.0f); G(G_DLY_FDB, 0.35f);
    } else {   /* STOLPERHERZ: SPLIT voices, LFO 2 of the snare pumping the cymbal, slices of a built-in sample */
        tempo(132.0);
        G(G_VOICES, 1.0f);
        setMachine(T_BD, M_BD_PLASTIC); setMachine(T_CP, M_DISABLE);
        P(T_CP, TP_S_SMP, choiceValue(15, NSLOT)); P(T_CP, TP_X_SLC, choiceValue(3, 7)); P(T_CP, TP_S_LEV, 0.7f);
        P(T_CP, TP_A_DEL, 0.3f);
        P(T_SD, TP_M_DST, choiceValue(1 + TP_A_VOL, NLFO2DST + 1)); P(T_SD, TP_M_TRK, choiceValue(1 + T_CY, NTR + 1));
        P(T_SD, TP_M_WAV, choiceValue(W_SAW, NWAV)); P(T_SD, TP_M_SPD, 0.72f); P(T_SD, TP_M_DEP, 0.2f);
        P(T_CY, TP_SRC2, 0.85f); P(T_CY, TP_A_VOL, 0.45f);
        G(G_DIS_AMT, 0.2f); G(G_CMP_THR, 0.65f); G(G_CMP_RAT, choiceValue(1, 4)); G(G_REV_VOL, 0.4f);
        for (int s : {0, 3, 8, 11}) trig(T_BD, s, 115);
        { Step &b = trig(T_BD, 14, 80); b.cond = C_GE; b.condA = 3; }
        trig(T_SD, 4, 105); trig(T_SD, 12, 105);
        for (int s = 0; s < 16; s += 2) trig(T_CH, s, 80);
        trig(T_CY, 0, 100);
        for (int s : {2, 6, 9, 13}) {
            Step &c = trig(T_CP, s, 100);
            c.setLock(TP_X_SLI, choiceValue(s % 8, 64));
            if (s == 13) { c.cond = C_LT; c.condA = 5; }
        }
        { Step &f = trig(T_HT, 15, 90); f.cond = C_FILL; }
    }
    setPattern(0, p);
}
