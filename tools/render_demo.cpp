/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The demo: an eight-bar groove (parameter locks, trig conditions, retrigs, micro timing, the LFO, the FX track),
 * then every machine once, into a WAV file.   render_demo out.wav */
#include "Engine.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

using namespace hz;
static const float SR = 48000.0f;

static void writeWav(const char *path, const std::vector<float> &l, const std::vector<float> &r)
{
    FILE *f = std::fopen(path, "wb");
    if (!f) return;
    const uint32_t n = (uint32_t)l.size(), bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)SR); u32((uint32_t)SR * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (uint32_t i = 0; i < n; ++i) {
        const int16_t a = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, l[i])) * 32767.0f);
        const int16_t b = (int16_t)std::lround(std::max(-1.0f, std::min(1.0f, r[i])) * 32767.0f);
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
}

static void render(Engine &e, std::vector<float> &L, std::vector<float> &R, float sec, Transport *tr)
{
    const int n = (int)(sec * SR), B = 256;
    const size_t at = L.size();
    L.resize(at + (size_t)n); R.resize(at + (size_t)n);
    Transport idle;
    for (int i = 0; i < n; i += B) {
        const int m = std::min(B, n - i);
        e.process(&L[at + (size_t)i], &R[at + (size_t)i], m, tr ? *tr : idle);
        if (tr) tr->ppq += m * tr->bpm / 60.0 / SR;
    }
}

static Step &trig(Engine &e, int t, int s, int vel = -1)
{
    Step &st = e.pat.t[t].s[s];
    st.type = TRIG_NOTE;
    if (vel >= 0) st.vel = (uint8_t)vel;
    return st;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "HERZRASEN-demo.wav";
    std::vector<float> L, R;
    {
        auto ep = std::make_unique<Engine>();
        Engine &e = *ep;
        e.prepare(SR);
        auto P = [&](int t, int tp, float v) { e.setParam(pidx(t, tp), v); };
        auto G = [&](int g, float v) { e.setParam(gidx(g), v); };
        /* the kit */
        e.setMachine(T_SD, M_SD_CLASSIC);
        P(T_SD, TP_A_REV, 0.25f);
        P(T_CP, TP_A_REV, 0.45f); P(T_CP, TP_A_VOL, 0.6f);
        P(T_RS, TP_A_DEL, 0.5f); P(T_RS, TP_A_PAN, 0.3f);
        P(T_CH, TP_A_PAN, 0.6f); P(T_CH, TP_A_VOL, 0.55f);
        P(T_OH, TP_A_VOL, 0.45f); P(T_OH, TP_A_PAN, 0.6f);
        P(T_CH, TP_L_DST, choiceValue(1 + TP_F_FRQ, NLFODST + 1));
        P(T_CH, TP_F_TYP, choiceValue(F_LP2, NFILT)); P(T_CH, TP_F_FRQ, 0.85f);
        P(T_CH, TP_L_SPD, 0.62f); P(T_CH, TP_L_MUL, choiceValue(1, 24)); P(T_CH, TP_L_DEP, 0.3f);
        P(T_BT, TP_SRC2, 0.45f); P(T_BT, TP_A_OVR, 0.35f); P(T_BT, TP_A_VOL, 0.7f);
        P(T_BT, TP_F_TYP, choiceValue(F_LP2, NFILT)); P(T_BT, TP_F_FRQ, 0.45f); P(T_BT, TP_F_RES, 0.45f);
        P(T_BT, TP_F_ENV, 0.8f); P(T_BT, TP_F_DEC, 0.35f);
        P(T_CY, TP_A_VOL, 0.35f); P(T_CY, TP_A_REV, 0.3f);
        P(T_CB, TP_A_VOL, 0.45f); P(T_CB, TP_A_DEL, 0.4f);
        for (int t : {T_LT, T_MT, T_HT}) P(t, TP_A_REV, 0.3f), P(t, TP_A_VOL, 0.65f);
        G(G_DLY_TIM, 24.0f / 127.0f); G(G_DLY_X, 1.0f); G(G_DLY_FDB, 0.45f); G(G_DLY_VOL, 0.5f);
        G(G_REV_DEC, 0.5f); G(G_REV_VOL, 0.55f);
        G(G_CMP_THR, 0.7f); G(G_CMP_RAT, choiceValue(1, 4)); G(G_CMP_MUP, 0.12f); G(G_CMP_SEQ, choiceValue(2, 4));
        G(G_DIS_AMT, 0.08f);
        G(G_SWING, 0.2f);
        /* the pattern */
        for (int s : {0, 4, 8, 12}) trig(e, T_BD, s, 115);
        { Step &g = trig(e, T_BD, 14, 70); g.cond = C_AB; g.condA = 2; g.condB = 2; }
        { Step &a = trig(e, T_BD, 10, 80); a.cond = C_AB; a.condA = 4; a.condB = 4; a.setLock(TP_SRC0, 0.42f); }
        trig(e, T_SD, 4, 110); trig(e, T_SD, 12, 110);
        { Step &r = trig(e, T_SD, 15, 60); r.cond = C_AB; r.condA = 4; r.condB = 4; r.retrig = 1; r.rtrRate = 12; r.rtrLen = 4; r.rtrVel = 90; }
        { Step &gh = trig(e, T_SD, 7, 35); gh.cond = C_PCT; gh.condA = 10; gh.micro = 6; }
        trig(e, T_CP, 4, 100); trig(e, T_CP, 12, 100);
        for (int s = 0; s < 16; ++s) {
            if (s % 4 == 2) continue;
            Step &h = trig(e, T_CH, s, s % 2 ? 70 : 100);
            if (s % 2) h.micro = -3;
            if (s == 15) { h.retrig = 1; h.rtrRate = 12; h.rtrLen = 4; h.rtrVel = -60; }
        }
        for (int s : {2, 6, 10, 14}) trig(e, T_OH, s, 90);
        trig(e, T_RS, 3, 90);
        { Step &x = trig(e, T_RS, 11, 90); x.cond = C_PCT; x.condA = 10; }
        { Step &x = trig(e, T_RS, 13, 80); x.cond = C_PRE; }
        /* the bass tom as a bassline: notes locked per step */
        const int notes[4] = {0, 3, -2, 5}, bs[4] = {2, 6, 10, 13};
        for (int i = 0; i < 4; ++i) {
            Step &b = trig(e, T_BT, bs[i], 105);
            b.note = (int8_t)notes[i];
            if (i == 3) b.setLock(TP_F_FRQ, 0.6f);
        }
        /* the tom fill in every fourth bar */
        const int tt[6] = {T_HT, T_HT, T_MT, T_MT, T_LT, T_LT};
        for (int i = 0; i < 6; ++i) { Step &x = trig(e, tt[i], 10 + i, 100); x.cond = C_AB; x.condA = 4; x.condB = 4; }
        { Step &c = trig(e, T_CY, 0, 100); c.cond = C_AB; c.condA = 1; c.condB = 4; }
        { Step &c = trig(e, T_CB, 9, 90); c.cond = C_AB; c.condA = 2; c.condB = 4; }
        e.pat.t[T_CB].length = 12;
        Transport tr{true, 0.0, 124.0};
        render(e, L, R, 8.0f * 4.0f * 60.0f / 124.0f, &tr);
        tr.playing = false;
        render(e, L, R, 1.5f, &tr);
    }
    /* every machine, one hit each */
    {
        auto ep = std::make_unique<Engine>();
        Engine &e = *ep;
        e.prepare(SR);
        for (int m = 0; m < M_DISABLE; ++m) {
            int track = -1;
            for (int t = 0; t < NTR && track < 0; ++t)
                for (int x : machinesFor(t)) if (x == m) { track = t; break; }
            e.setMachine(track, m);
            e.hit(track, 1.0f);
            render(e, L, R, m >= M_CY_CLASSIC && m <= M_CY_RIDE ? 1.2f : 0.6f, nullptr);
            e.setMachine(track, machinesFor(track)[0]);
        }
        render(e, L, R, 1.0f, nullptr);
    }
    writeWav(out, L, R);
    std::printf("%s: %.1f s\n", out, (double)L.size() / SR);
    return 0;
}
