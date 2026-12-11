/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HERZRASEN) */
/* The machines: each one a small analog-style drum model. machineSetup() turns the SRC knobs into coefficients
 * (once per 32 samples), machineTick() makes one sample. Envelopes are e[], oscillator phases ph[], the small
 * filters y[] and f1..f3; everything starts from Engine::trigger(). */
#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace hz
{
namespace
{
constexpr float TWO_PI = 6.28318530718f;
inline float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
/* a decay knob: 4 ms .. ~2.4 s, the top end endless */
inline float decT(float x) { return x >= 0.995f ? 1.0e5f : 0.004f * std::pow(600.0f, x); }
inline float co(float tau, float sr) { return std::exp(-1.0f / (std::max(tau, 1.0e-5f) * sr)); }
inline float tuneF(float x, float base, float range = 24.0f) { return base * std::exp2((x - 0.5f) * range / 12.0f); }
inline float sinp(double ph) { return std::sin(TWO_PI * (float)(ph - std::floor(ph))); }
inline float tri(double ph) { const float f = (float)(ph - std::floor(ph)); return 1.0f - 4.0f * std::fabs(f - 0.5f); }
inline float saw(double ph) { return 2.0f * (float)(ph - std::floor(ph)) - 1.0f; }
inline float sqr(double ph, float pw = 0.5f) { return (ph - std::floor(ph)) < pw ? 1.0f : -1.0f; }
/* band-limited edges (polyBLEP): the square and the saw without the digital fizz */
inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
inline float sqrB(double ph, float inc, float pw = 0.5f)
{
    const float f = (float)(ph - std::floor(ph));
    float s = f < pw ? 1.0f : -1.0f;
    s += blep(f, inc);
    float g = f - pw;
    if (g < 0.0f) g += 1.0f;
    s -= blep(g, inc);
    return s;
}
inline float sawB(double ph, float inc)
{
    const float f = (float)(ph - std::floor(ph));
    return 2.0f * f - 1.0f - blep(f, inc);
}
inline float shape(float s, float amt)   /* soft clip, the level kept */
{
    if (amt <= 0.001f) return s;
    const float g = 1.0f + amt * 6.0f;
    return std::tanh(s * g) / std::tanh(g);
}
inline float onePole(float &y, float x, float a) { y += a * (x - y); return y; }
inline float lpA(float hz, float sr) { return 1.0f - std::exp(-TWO_PI * std::min(hz, sr * 0.45f) / sr); }
inline float svfG(float hz, float sr) { return std::tan(3.14159265f * std::min(hz, sr * 0.45f) / sr); }
/* the six square oscillators of the classic metal circuit (Hz at TUN 0) */
const float METAL[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
inline float metalSum(Voice &v, float fmul, float dt)
{
    float s = 0.0f;
    for (int i = 0; i < 6; ++i) {
        const float inc = METAL[i] * fmul * dt * (1.0f + 0.0021f * (float)(i - 3));
        v.ph[i] += inc;
        s += sqrB(v.ph[i], inc, 0.5f + 0.01f * (float)i);
    }
    return s * (1.0f / 6.0f);
}
inline float metalRing(Voice &v, float fmul, float dt)
{
    float q[6];
    for (int i = 0; i < 6; ++i) {
        const float inc = METAL[i] * fmul * dt * (1.0f + 0.0017f * (float)(i - 2));
        v.ph[i] += inc;
        q[i] = sqrB(v.ph[i], inc);
    }
    return (q[0] * q[3] + q[1] * q[4] + q[2] * q[5]) * (1.0f / 3.0f);
}
/* the click of a beater or a stick: a few ms of bright noise and a short ping */
inline float click(Voice &v, int ei, float amt, float hz)
{
    if (amt <= 0.0f || v.e[ei] < 1.0e-4f) return 0.0f;
    const float s = v.e[ei] * amt * (0.55f * v.noise() + 0.6f * std::sin(TWO_PI * hz * v.t));
    v.e[ei] *= v.c[23];
    return s;
}
/* each machine's level at its defaults, evened out (measured: tools/levels) */
const float MACH_GAIN[NMACH] = {0.87f, 0.681f, 0.968f, 0.96f, 0.93f, 0.91f, 0.588f, 0.926f, 0.733f, 0.921f, 0.87f, 0.53f, 0.696f, 0.846f, 0.649f, 0.923f, 0.912f, 1.455f, 1.06f, 1.584f, 1.056f, 0.739f, 0.619f, 0.281f, 0.265f, 0.851f, 0.468f, 0.508f, 1.271f, 1.931f, 2.0f, 1.85f, 1.17f, 1.18f, 0.81f, 0.0f};
} // namespace

void Engine::machineSetup(Voice &v, const float *k)
{
    float *c = v.c;
    const float sr = v.sr;
    const float P = v.pitch * v.tolTune * v.hitTune;
    const float D = v.tolDec * v.hitDec;
    c[23] = co(0.0012f, sr);   /* the clicks */
    switch (v.mach) {
    case M_BD_HARD:
        c[0] = tuneF(k[0], 55.0f) * P;
        c[1] = co(0.002f + 0.12f * k[1] * k[1], sr);
        c[2] = k[2];
        c[3] = co((0.02f + decT(k[3]) * 0.6f) * D, sr);
        c[4] = k[4]; c[5] = k[5] * 0.3f; c[6] = k[6]; c[7] = k[7];
        c[8] = co(0.0015f, sr);
        break;
    case M_BD_CLASSIC:
        c[0] = tuneF(k[0], 50.0f) * P;
        c[1] = co(0.004f + 0.1f * k[1] * k[1], sr);
        c[2] = k[2] * 4.0f;
        c[3] = co((0.02f + decT(k[3]) * 0.6f) * D, sr);
        c[4] = k[4]; c[5] = k[5] * 0.3f; c[6] = k[6]; c[7] = k[7];
        c[8] = co(0.004f, sr); c[9] = lpA(4500.0f, sr);
        break;
    case M_BD_FM: {
        static const float R[12] = {0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
        c[0] = tuneF(k[0], 52.0f) * P;
        c[1] = co(0.004f + 0.1f * k[1] * k[1], sr);
        c[2] = co(0.004f + 0.5f * k[2] * k[2], sr);
        c[3] = co((0.02f + decT(k[3]) * 0.6f) * D, sr);
        c[4] = R[std::min(11, (int)(k[4] * 12.0f))];
        c[5] = k[5] * 4.0f; c[6] = k[6] * 8.0f; c[7] = k[7];
        break;
    }
    case M_BD_PLASTIC:
        c[0] = tuneF(k[0], 50.0f) * P;
        c[1] = co(0.003f + 0.08f * k[1] * k[1], sr);
        c[2] = k[2] * 2.0f;
        c[3] = co((0.03f + decT(k[3]) * 0.8f) * D, sr);
        c[4] = k[4]; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        break;
    case M_BD_SILKY:
        c[0] = tuneF(k[0], 48.0f) * P;
        c[1] = co(0.006f + 0.15f * k[1] * k[1], sr);
        c[2] = k[2] * 3.0f;
        c[3] = co((0.03f + decT(k[3]) * 0.7f) * D, sr);
        c[4] = k[4] * 0.3f; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        c[8] = lpA(900.0f, sr);
        break;
    case M_BD_SHARP:
        c[0] = tuneF(k[0], 56.0f) * P;
        c[1] = co(0.001f + 0.05f * k[1] * k[1], sr);
        c[2] = k[2] * 8.0f;
        c[3] = co((0.02f + decT(k[3]) * 0.55f) * D, sr);
        c[4] = k[4] * 0.3f; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        break;
    case M_BD_ACOUSTIC: {
        c[0] = tuneF(k[0], 58.0f) * P;
        c[1] = co(0.004f + 0.08f * k[1] * k[1], sr);
        c[2] = k[2] * 1.5f;
        const float tau = (0.04f + decT(k[3]) * 0.5f) * D;
        c[3] = co(tau, sr); c[9] = co(tau * 0.5f, sr); c[10] = co(tau * 0.33f, sr); c[11] = co(tau * 0.22f, sr);
        c[4] = k[4] * 0.3f; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        c[8] = co(0.006f, sr); c[12] = lpA(2800.0f, sr);
        break;
    }
    case M_SD_HARD:
        c[0] = tuneF(k[0], 160.0f, 64.0f) * P;
        c[1] = co(0.002f + 0.06f * k[1] * k[1], sr);
        c[2] = k[2] * 1.5f;
        c[3] = co((0.01f + decT(k[3]) * 0.3f) * D, sr);
        c[4] = k[4];
        c[5] = co((0.01f + decT(k[5]) * 0.4f) * D, sr);
        c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(2000.0f, sr); c[9] = lpA(600.0f, sr);
        break;
    case M_SD_CLASSIC:
        c[0] = tuneF(k[0], 180.0f, 64.0f) * P;
        c[1] = 1.0f + k[1] * 1.0f;
        c[2] = k[2];
        c[3] = co((0.01f + decT(k[3]) * 0.3f) * D, sr);
        c[4] = k[4];
        c[5] = co((0.01f + decT(k[5]) * 0.4f) * D, sr);
        c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(6000.0f, sr); c[9] = lpA(600.0f + 3000.0f * k[4], sr); c[10] = co(0.008f, sr);
        break;
    case M_SD_FM:
        c[0] = tuneF(k[0], 200.0f, 64.0f) * P;
        c[1] = 0.5f + k[1] * 5.5f;
        c[2] = co(0.003f + 0.3f * k[2] * k[2], sr);
        c[3] = co((0.01f + decT(k[3]) * 0.3f) * D, sr);
        c[4] = k[4] * 6.0f;
        c[5] = co((0.01f + decT(k[5]) * 0.4f) * D, sr);
        c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(5500.0f, sr); c[9] = lpA(900.0f, sr);
        break;
    case M_SD_NATURAL:
        c[0] = tuneF(k[0], 185.0f, 64.0f) * P;
        c[1] = co((0.02f + decT(k[1]) * 0.35f) * D, sr);
        c[2] = k[2];
        c[3] = co((0.01f + 0.25f * k[3]) * D, sr);
        c[4] = lpA(150.0f * std::pow(50.0f, k[4]), sr);
        c[5] = svfG(800.0f * std::pow(22.0f, k[5]), sr);
        c[6] = 2.0f - 1.85f * k[6]; c[7] = k[7];
        c[8] = svfG(c[0] * 1.5f, sr);
        break;
    case M_SD_ACOUSTIC: {
        c[0] = tuneF(k[0], 175.0f, 64.0f) * P;
        c[1] = co((0.02f + decT(k[1]) * 0.4f) * D, sr);
        c[2] = k[2];
        const float tau = (0.02f + 0.3f * k[3]) * D;
        c[3] = co(tau, sr); c[9] = co(tau * 0.6f, sr); c[10] = co(tau * 0.4f, sr);
        c[4] = k[4] * 0.15f; c[5] = k[5]; c[6] = k[6] * 0.8f; c[7] = k[7];
        c[8] = svfG(4200.0f, sr); c[11] = co(0.004f, sr); c[12] = co(0.02f, sr);
        break;
    }
    case M_RS_HARD:
        c[0] = tuneF(k[0], 420.0f) * P;
        c[1] = co(0.001f + 0.03f * k[1] * k[1], sr);
        c[2] = k[2] * 2.0f;
        c[3] = co((0.004f + 0.25f * k[3] * k[3]) * D, sr);
        c[4] = (k[4] - 0.5f) * 2.0f; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(3500.0f, sr);
        break;
    case M_RS_CLASSIC:
        c[0] = tuneF(k[0], 455.0f) * P; c[1] = tuneF(k[1], 1667.0f) * P;
        c[2] = k[2];
        c[3] = co((0.004f + 0.25f * k[3] * k[3]) * D, sr);
        c[4] = (k[4] - 0.5f) * 2.0f; c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(3500.0f, sr);
        break;
    case M_CP_CLASSIC:
        c[0] = 0.004f + 0.026f * k[0];                /* the burst spacing (s) */
        c[1] = (float)(1 + (int)(k[1] * 5.0f + 0.5f)); /* the bursts */
        c[2] = k[2];
        c[3] = co(0.002f + 0.03f * k[3] * k[3], sr);
        c[4] = svfG(600.0f * std::pow(6.0f, k[4]) * std::sqrt(P), sr);
        c[5] = co((0.02f + decT(k[5]) * 0.5f) * D, sr);
        c[6] = k[6]; c[7] = k[7];
        break;
    case M_BT_CLASSIC:
        c[0] = tuneF(k[0], 62.0f) * P;
        c[1] = k[1] * 2.0f;
        c[2] = co((0.03f + decT(k[2]) * 0.6f) * D, sr);
        c[3] = k[3]; c[4] = k[4]; c[7] = k[7];
        c[8] = co(0.03f, sr); c[9] = svfG(c[0] * 4.0f, sr);
        break;
    case M_BD_TBRIDGE: case M_XT_TBRIDGE: {
        /* the bridged-T: a resonator struck by a short pulse; its ring is the drum, a sweep bends it down */
        const bool bd = v.mach == M_BD_TBRIDGE;
        const float base = bd ? 50.0f : (v.track == T_LT ? 90.0f : (v.track == T_MT ? 128.0f : (v.track == T_HT ? 180.0f : 115.0f)));
        c[0] = tuneF(k[0], base) * P;
        c[1] = (0.04f + decT(k[1]) * (bd ? 1.1f : 0.8f)) * D;    /* the ring's decay (s) */
        c[2] = k[2] * (bd ? 2.5f : 1.2f);                            /* the sweep's depth */
        c[3] = co(0.003f + 0.09f * k[3] * k[3], sr);                /* and its time */
        c[4] = 0.00025f + 0.004f * (1.0f - k[4]);                   /* the pulse: short is bright */
        c[5] = k[5]; c[6] = k[6]; c[7] = k[7];
        break;
    }
    case M_XT_CLASSIC: {
        const float base = v.track == T_LT ? 95.0f : (v.track == T_MT ? 135.0f : (v.track == T_HT ? 190.0f : 120.0f));
        c[0] = tuneF(k[0], base) * P;
        c[1] = co(0.004f + 0.12f * k[1] * k[1], sr);
        c[2] = k[2] * 1.5f;
        c[3] = co((0.03f + decT(k[3]) * 0.6f) * D, sr);
        c[4] = k[4];
        c[5] = co((0.005f + decT(k[5]) * 0.2f) * D, sr);
        c[6] = k[6]; c[7] = k[7];
        c[8] = svfG(c[0] * 3.0f, sr);
        break;
    }
    case M_CH_CLASSIC: case M_OH_CLASSIC: case M_CH_METALLIC: case M_OH_METALLIC: {
        const bool open = v.mach == M_OH_CLASSIC || v.mach == M_OH_METALLIC;
        c[0] = std::exp2((k[0] - 0.5f) * 2.0f) * P;
        c[1] = co(((open ? 0.05f : 0.008f) + (open ? 2.0f : 0.35f) * k[1] * k[1]) * D, sr);
        c[2] = k[2];
        c[3] = svfG(3400.0f + 1500.0f * k[2], sr); c[4] = svfG(7100.0f + 2500.0f * k[2], sr);
        c[5] = lpA(5500.0f + 3000.0f * k[2], sr);
        c[7] = k[7];
        break;
    }
    case M_HH_BASIC:
        c[0] = std::exp2((k[0] - 0.5f) * 2.0f) * P;
        c[1] = lpA(3000.0f * std::pow(4.0f, k[1]), sr);
        c[2] = k[2];
        c[3] = co((0.008f + 1.8f * k[3] * k[3]) * D, sr);
        c[4] = k[4]; c[7] = k[7];
        c[5] = svfG(8000.0f, sr);
        break;
    case M_HH_LAB:
        for (int i = 0; i < 6; ++i) c[10 + i] = 150.0f * std::pow(64.0f, k[i]) * P;
        c[6] = co((0.008f + 1.8f * k[6] * k[6]) * D, sr);
        c[7] = k[7];
        c[5] = lpA(4500.0f, sr); c[4] = svfG(8500.0f, sr);
        break;
    case M_CY_CLASSIC: case M_CY_METALLIC:
        c[0] = std::exp2((k[0] - 0.5f) * 2.0f) * 0.92f * P;
        c[1] = svfG(3000.0f * std::pow(3.0f, k[1]), sr);
        c[2] = v.mach == M_CY_CLASSIC ? 0.0f : k[2];
        c[3] = co((0.2f + 5.0f * std::pow(v.mach == M_CY_CLASSIC ? k[2] : k[3], 2.0f)) * D, sr);
        c[4] = v.mach == M_CY_CLASSIC ? k[3] : 0.5f;
        c[5] = lpA(3200.0f, sr); c[6] = co(0.02f, sr); c[7] = k[7];
        break;
    case M_CY_RIDE:
        c[0] = std::exp2((k[0] - 0.5f) * 2.0f) * P;
        c[1] = k[1]; c[2] = k[2];
        c[3] = co((0.4f + 5.0f * k[3] * k[3]) * D, sr);
        c[4] = co((0.15f + 1.5f * k[3]) * D, sr);
        c[5] = lpA(5000.0f, sr); c[6] = co(0.006f, sr); c[7] = k[7];
        c[8] = svfG(6500.0f, sr);
        break;
    case M_CB_CLASSIC: case M_CB_METALLIC:
        c[0] = 540.0f * std::exp2((k[0] - 0.5f) * 2.0f) * P;
        c[1] = co((0.03f + 1.2f * k[1] * k[1]) * D, sr);
        c[2] = 1.2f + 0.6f * k[2];
        c[3] = 0.1f + 0.8f * k[3]; c[4] = 0.1f + 0.8f * k[4];
        c[5] = svfG(2640.0f, sr); c[6] = co(0.012f, sr); c[7] = k[7];
        break;
    case M_SY_DUAL_VCO:
        c[0] = tuneF(k[0], 110.0f, 48.0f) * P;
        c[1] = std::exp2((k[1] - 0.5f) * 2.0f);
        c[2] = co((0.01f + decT(k[2])) * D, sr); c[3] = co((0.01f + decT(k[3])) * D, sr);
        c[4] = (float)std::min(7, (int)(k[4] * 8.0f));
        c[5] = (k[5] - 0.5f) * 4.0f; c[6] = k[6]; c[7] = k[7];
        break;
    case M_SY_CHIP:
        c[0] = tuneF(k[0], 220.0f, 48.0f) * P;
        c[1] = co((0.01f + decT(k[1])) * D, sr);
        c[2] = std::round((k[2] - 0.5f) * 48.0f); c[3] = std::round((k[3] - 0.5f) * 48.0f);
        c[4] = std::round((k[4] - 0.5f) * 48.0f);
        c[5] = (float)std::min(5, (int)(k[5] * 6.0f));
        c[6] = 5.0f * std::pow(16.0f, k[6]); c[7] = k[7];
        break;
    case M_SY_RAW:
        c[0] = tuneF(k[0], 110.0f, 48.0f) * P;
        c[1] = co((0.01f + decT(k[1])) * D, sr);
        c[2] = std::exp2((k[2] - 0.5f) * 2.0f);
        c[3] = k[3];
        c[4] = (float)std::min(5, (int)(k[4] * 6.0f)); c[5] = (float)std::min(5, (int)(k[5] * 6.0f));
        c[6] = k[6]; c[7] = k[7];
        break;
    case M_UT_NOISE:
        c[0] = 20.0f * std::pow(1000.0f, k[0]);
        c[1] = 2.0f - 1.9f * k[1];
        c[2] = k[2] < 0.003f ? 0.0f : 0.001f * std::pow(1000.0f, k[2]);
        c[3] = co((0.005f + decT(k[3])) * D, sr);
        c[4] = lpA(20.0f * std::pow(1000.0f, k[4]), sr);
        c[5] = (k[5] - 0.5f) * 10.0f;
        c[6] = co(0.002f + 0.5f * k[6] * k[6], sr); c[7] = k[7];
        break;
    case M_UT_IMPULSE:
        c[0] = k[0] < 0.003f ? 0.0f : 0.0005f * std::pow(200.0f, k[0]);
        c[1] = co(0.0005f + 0.2f * k[1] * k[1], sr);
        c[2] = k[2] < 0.5f ? 1.0f : -1.0f; c[7] = k[7];
        break;
    default: break;
    }
}

float Engine::machineTick(Voice &v, const float *k)
{
    (void)k;
    float *c = v.c, *e = v.e;
    const float dt = v.dt, sr = v.sr;
    float out = 0.0f;
    float lp, bp, hp;
    switch (v.mach) {
    case M_BD_HARD: {
        const float f = c[0] * (1.0f + 3.0f * e[0] + 6.0f * c[2] * e[1]);
        e[0] *= c[1]; e[1] *= c[8];
        v.ph[0] += f * dt;
        float a = 1.0f;
        if (v.t > c[5]) { e[2] *= c[3]; a = e[2]; }
        const float s = shape(sinp(v.ph[0]), c[4]);
        out = (s * a + click(v, 3, c[6] * 0.6f + c[2] * 0.3f, 2600.0f)) * c[7] * 1.1f;
        break;
    }
    case M_BD_CLASSIC: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt;
        float a = 1.0f;
        if (v.t > c[5]) { e[2] *= c[3]; a = e[2]; }
        const float s = (1.0f - c[4]) * sinp(v.ph[0]) + c[4] * tri(v.ph[0] + 0.25);
        const float tr = c[6] * e[1] * (onePole(v.y[0], v.noise(), c[9]) * 2.0f + 0.5f * std::sin(TWO_PI * 1200.0f * v.t));
        e[1] *= c[8];
        out = (s * a + tr) * c[7] * 1.1f;
        break;
    }
    case M_BD_FM: {
        const float f = c[0] * (1.0f + 2.0f * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt;
        v.ph[1] += f * c[4] * (1.0f + c[5] * e[0]) * dt;
        const float idx = c[6] * e[1];
        e[1] *= c[2];
        e[2] *= c[3];
        out = std::sin(TWO_PI * (float)(v.ph[0] - std::floor(v.ph[0])) + idx * sinp(v.ph[1])) * e[2] * c[7] * 1.1f;
        break;
    }
    case M_BD_PLASTIC: {
        /* a ringing circuit: its pitch sinks with its level (MOD), TYP drives it harder */
        const float f = c[0] * (1.0f + c[2] * e[0]) * (1.0f + 0.25f * c[5] * e[2]);
        e[0] *= c[1];
        v.ph[0] += f * dt;
        e[2] *= c[3];
        float s = sinp(v.ph[0]) * e[2];
        s = shape(s + 0.15f * c[4] * s * s, c[4] * 0.8f);
        out = (s + click(v, 3, c[6] * 0.5f, 3800.0f)) * c[7] * 1.15f;
        break;
    }
    case M_BD_SILKY: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt;
        float a = 1.0f;
        if (v.t > c[4]) { e[2] *= c[3]; a = e[2]; }
        float dust = 0.0f;
        if (c[5] > 0.0f) {
            const float r = v.uni();
            dust = (r > 1.0f - 0.0015f * c[5] ? v.noise() * 3.0f : 0.0f) + onePole(v.y[0], v.noise(), c[8]) * 0.6f;
            dust *= c[5] * a;
        }
        out = (sinp(v.ph[0]) * a + dust + click(v, 3, c[6] * 0.35f, 1800.0f)) * c[7] * 1.1f;
        break;
    }
    case M_BD_SHARP: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt;
        float a = 1.0f;
        if (v.t > c[4]) { e[2] *= c[3]; a = e[2]; }
        out = (shape(sinp(v.ph[0]), c[6] * 1.5f) * a + click(v, 3, c[5] * 0.7f, 4200.0f)) * c[7] * 1.05f;
        break;
    }
    case M_BD_ACOUSTIC: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        const float r[4] = {1.0f, 1.59f, 2.14f, 2.65f}, g[4] = {1.0f, 0.45f, 0.3f, 0.18f};
        float s = 0.0f;
        const bool held = v.t <= c[4];
        for (int i = 0; i < 4; ++i) {
            v.ph[i] += f * r[i] * dt;
            if (!held) e[2 + i] *= (i == 0 ? c[3] : c[8 + i]);
            s += sinp(v.ph[i]) * g[i] * e[2 + i];
        }
        const float imp = c[5] * e[1] * onePole(v.y[0], v.noise(), c[12]) * 2.5f;
        e[1] *= c[8];
        out = (shape(s, c[6]) + imp) * c[7] * 0.95f;
        break;
    }
    case M_SD_HARD: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt; v.ph[1] += f * 1.73f * dt;
        e[2] *= c[3];
        const float tone = (sinp(v.ph[0]) * 0.65f + sinp(v.ph[1]) * 0.35f) * e[2];
        v.f1.tick(v.noise(), c[8], 1.2f, lp, bp, hp);
        const float nz = lp - onePole(v.y[0], lp, c[9]);
        e[3] *= c[5];
        out = (tone * 0.8f + nz * e[3] * c[6] * 1.3f + click(v, 4, c[4] * 0.6f, 3200.0f)) * c[7] * 1.1f;
        break;
    }
    case M_SD_CLASSIC: {
        v.ph[0] += c[0] * dt; v.ph[1] += c[0] * c[1] * dt;
        e[2] *= c[3];
        const float tone = (sinp(v.ph[0]) * (1.0f - c[2]) + sinp(v.ph[1]) * c[2]) * e[2];
        v.f1.tick(v.noise(), c[8], 1.0f, lp, bp, hp);
        const float nz = lp - onePole(v.y[0], lp, c[9]);
        e[3] *= c[5]; e[4] *= c[10];
        out = (tone * 0.8f + nz * (e[3] * c[6] + e[4] * c[4] * 0.8f) * 1.3f) * c[7] * 1.1f;
        break;
    }
    case M_SD_FM: {
        v.ph[0] += c[0] * dt; v.ph[1] += c[0] * c[1] * dt;
        e[1] *= c[2]; e[2] *= c[3];
        const float tone = std::sin(TWO_PI * (float)(v.ph[0] - std::floor(v.ph[0])) + c[4] * e[1] * sinp(v.ph[1])) * e[2];
        v.f1.tick(v.noise(), c[8], 1.0f, lp, bp, hp);
        const float nz = lp - onePole(v.y[0], lp, c[9]);
        e[3] *= c[5];
        out = (tone * 0.8f + nz * e[3] * c[6] * 1.3f) * c[7] * 1.1f;
        break;
    }
    case M_SD_NATURAL: {
        v.ph[0] += c[0] * dt;
        e[2] *= c[3];
        const float n0 = v.noise();
        v.f2.tick(n0, c[8], 0.08f, lp, bp, hp);
        const float tone = (sinp(v.ph[0]) * 0.8f * e[2] + bp * 0.5f * e[2]);
        const float h = n0 - onePole(v.y[0], n0, c[4]);
        v.f1.tick(h, c[5], c[6], lp, bp, hp);
        e[1] *= c[1];
        out = (tone * (1.0f - c[2]) * 1.2f + lp * e[1] * c[2] * 1.4f) * c[7] * 1.1f;
        break;
    }
    case M_SD_ACOUSTIC: {
        const float f = c[0] * (1.0f + c[6] * 0.3f * e[0]);
        e[0] *= c[12];
        const float r[3] = {1.0f, 1.6f, 2.3f}, g[3] = {1.0f, 0.5f, 0.3f};
        float s = 0.0f;
        const bool held = v.t <= c[4];
        for (int i = 0; i < 3; ++i) {
            v.ph[i] += f * r[i] * dt;
            if (!held) e[2 + i] *= (i == 0 ? c[3] : c[8 + i]);
            s += sinp(v.ph[i]) * g[i] * e[2 + i];
        }
        v.f1.tick(v.noise(), c[8], 1.4f, lp, bp, hp);
        e[1] *= c[1];
        const float stick = c[5] * e[6] * v.noise() * 0.8f;
        e[6] *= c[11];
        out = (s * 0.7f + bp * e[1] * c[2] * 1.6f + stick) * c[7] * 1.1f;
        break;
    }
    case M_RS_HARD: case M_RS_CLASSIC: {
        float s;
        if (v.mach == M_RS_HARD) {
            const float f = c[0] * (1.0f + c[2] * e[0]);
            e[0] *= c[1];
            v.ph[0] += f * dt; v.ph[1] += f * 1.48f * dt;
            s = sinp(v.ph[0]) * 0.6f + sinp(v.ph[1]) * 0.4f;
        } else {
            v.ph[0] += c[0] * dt; v.ph[1] += c[1] * dt;
            s = sinp(v.ph[0]) * (1.0f - c[2]) + sinp(v.ph[1]) * c[2];
        }
        e[2] *= c[3];
        s = shape(s + c[4] * s * std::fabs(s), std::fabs(c[4]) * 0.5f) * e[2];
        v.f1.tick(v.noise(), c[8], 1.0f, lp, bp, hp);
        out = (s + bp * c[6] * e[2] * 1.5f + click(v, 4, c[5] * 0.7f, 5200.0f)) * c[7] * 1.2f;
        break;
    }
    case M_CP_CLASSIC: {
        /* the bursts, a little apart, then the tail */
        if (v.burst < (int)c[1] && v.t >= v.burstAt) {
            e[0] = 0.8f + 0.2f * v.uni();
            ++v.burst;
            v.burstAt = v.t + c[0] * (1.0f + c[2] * 0.8f * v.noise());
            if (v.burst == (int)c[1]) e[1] = 1.0f;
        }
        e[0] *= c[3];
        if (v.burst >= (int)c[1]) e[1] *= c[5];
        v.f1.tick(v.noise(), c[4], 0.7f, lp, bp, hp);
        out = bp * (e[0] + e[1] * c[6] * 1.6f) * c[7] * 2.4f;
        break;
    }
    case M_BT_CLASSIC: {
        const float f = c[0] * (1.0f + c[1] * e[0]);
        e[0] *= c[8];
        v.ph[0] += f * dt;
        e[2] *= c[2];
        v.f1.tick(v.noise(), c[9], 1.0f, lp, bp, hp);
        out = (sinp(v.ph[0]) * e[2] + bp * c[4] * e[2] * 0.8f + click(v, 3, c[3] * 0.6f, 2200.0f)) * c[7] * 1.1f;
        break;
    }
    case M_BD_TBRIDGE: case M_XT_TBRIDGE: {
        const float f = std::min(c[0] * (1.0f + c[2] * e[0]), sr * 0.4f);
        e[0] *= c[3];
        const float w = TWO_PI * f;
        const float g = std::tan(3.14159265f * f / sr);
        const float kq = std::min(std::max(2.0f / (w * c[1]), 0.0004f), 1.8f);
        /* the strike: a short falling pulse, a breath of noise for the click */
        float in = v.t < c[4] ? (1.0f - v.t / c[4]) : 0.0f;
        if (v.t < 0.0025f) in += c[5] * 0.5f * v.noise();
        v.f1.tick(in * w * 0.9f / sr * 40.0f, g, kq, lp, bp, hp);
        const float dr = 1.0f + 5.0f * c[6];
        out = std::tanh(bp * dr) / std::tanh(dr) * c[7] * 1.05f;
        break;
    }
    case M_XT_CLASSIC: {
        const float f = c[0] * (1.0f + c[2] * e[0]);
        e[0] *= c[1];
        v.ph[0] += f * dt; v.ph[1] += f * 1.5f * dt;
        e[2] *= c[3];
        const float s = shape(sinp(v.ph[0]) + c[4] * 0.35f * sinp(v.ph[1]), c[4] * 0.6f);
        v.f1.tick(v.noise(), c[8], 1.0f, lp, bp, hp);
        e[3] *= c[5];
        out = (s * e[2] + bp * e[3] * c[6] * 1.4f) * c[7] * 1.05f;
        break;
    }
    case M_CH_CLASSIC: case M_OH_CLASSIC: case M_CH_METALLIC: case M_OH_METALLIC: {
        const bool ring = v.mach == M_CH_METALLIC || v.mach == M_OH_METALLIC;
        const float m = ring ? metalRing(v, c[0], dt) : metalSum(v, c[0], dt);
        float lp2, bp2, hp2;
        v.f1.tick(m, c[3], 0.9f, lp, bp, hp);
        v.f2.tick(m, c[4], 0.9f, lp2, bp2, hp2);
        const float b = bp * (0.6f - 0.3f * c[2]) + bp2 * (0.6f + 0.3f * c[2]);
        const float h = b - onePole(v.y[0], b, c[5]);
        e[1] *= c[1];
        const float a = e[1] * (0.85f + 0.15f * e[0]);
        e[0] *= 0.999f;
        out = h * a * c[7] * 3.2f;
        break;
    }
    case M_HH_BASIC: {
        float m = metalSum(v, c[0], dt);
        if (c[2] > 0.01f) {   /* TRD: the trash - a slower clock holds the samples, a little ring */
            v.crush += 1.0f - c[2] * 0.85f;
            if (v.crush >= 1.0f) { v.crush -= 1.0f; v.hold = m; }
            m = v.hold * (1.0f - 0.3f * c[2]) + m * 0.3f * c[2] * sqr(v.ph[5] * 1.7);
        }
        const float h = m - onePole(v.y[0], m, c[1]);
        v.f1.tick(h, c[5], 1.4f, lp, bp, hp);
        e[1] *= c[3];
        out = (h * 0.7f + bp * 0.6f) * e[1] * c[7] * 2.6f;
        break;
    }
    case M_HH_LAB: {
        float s = 0.0f;
        for (int i = 0; i < 6; ++i) { v.ph[i] += c[10 + i] * dt; s += sqrB(v.ph[i], c[10 + i] * dt); }
        s *= 1.0f / 6.0f;
        const float h = s - onePole(v.y[0], s, c[5]);
        v.f1.tick(h, c[4], 1.2f, lp, bp, hp);
        e[1] *= c[6];
        out = (h * 0.7f + bp * 0.5f) * e[1] * c[7] * 2.6f;
        break;
    }
    case M_CY_CLASSIC: case M_CY_METALLIC: {
        float m;
        if (v.mach == M_CY_CLASSIC) {
            m = metalSum(v, c[0], dt) * (1.0f - 0.4f * c[4]);
            if (c[4] > 0.0f) {  /* COL: a second bank a fourth up, for a denser wash */
                float s2 = 0.0f;
                for (int i = 0; i < 2; ++i) { const float inc = METAL[3 + i] * c[0] * 1.334f * dt; v.ph[6 + i] += inc; s2 += sqrB(v.ph[6 + i], inc); }
                m += s2 * 0.25f * c[4];
            }
        } else {
            m = metalRing(v, c[0], dt);
            if (c[2] > 0.01f) {
                v.crush += 1.0f - c[2] * 0.85f;
                if (v.crush >= 1.0f) { v.crush -= 1.0f; v.hold = m; }
                m = v.hold;
            }
        }
        v.f1.tick(m, c[1], 1.3f, lp, bp, hp);
        const float h = bp + 0.5f * (m - onePole(v.y[0], m, c[5]));
        e[1] *= c[3];
        const float atk = 1.0f + 1.5f * e[2];
        e[2] *= c[6];
        out = h * e[1] * atk * c[7] * 2.0f;
        break;
    }
    case M_CY_RIDE: {
        const float m = metalSum(v, c[0] * 1.1f, dt);
        const float wash = m - onePole(v.y[0], m, c[5]);
        v.ph[6] += 523.0f * c[0] * dt; v.ph[7] += 523.0f * c[0] * 2.76f * dt;
        const float bell = (sinp(v.ph[6]) * 0.6f + sinp(v.ph[7]) * 0.4f) * e[2];
        e[1] *= c[3]; e[2] *= c[4];
        v.f1.tick(v.noise(), c[8], 1.0f, lp, bp, hp);
        const float tick = bp * e[3] * c[2] * 1.5f;
        e[3] *= c[6];
        out = (wash * e[1] * (1.0f - 0.6f * c[1]) * 1.6f + bell * c[1] * 0.9f + tick) * c[7] * 1.4f;
        break;
    }
    case M_CB_CLASSIC: case M_CB_METALLIC: {
        v.ph[0] += c[0] * dt; v.ph[1] += c[0] * c[2] * dt;
        const float a = sqrB(v.ph[0], c[0] * dt, c[3]), b = sqrB(v.ph[1], c[0] * c[2] * dt, c[4]);
        const float s = v.mach == M_CB_CLASSIC ? (a + b) * 0.5f : a * b * 0.7f + (a + b) * 0.15f;
        v.f1.tick(s, c[5], 0.6f, lp, bp, hp);
        e[1] *= c[1];
        const float env = e[1] * 0.6f + e[2] * 0.4f;
        e[2] *= c[6];
        out = (bp * 1.1f + s * 0.15f) * env * c[7] * 1.4f;
        break;
    }
    case M_SY_DUAL_VCO: {
        static const uint8_t CFG[8][2] = {{0, 0}, {0, 1}, {1, 2}, {2, 2}, {3, 3}, {2, 3}, {0, 3}, {1, 1}};
        const int cf = (int)c[4];
        const float bend = std::exp2(c[5] * (1.0f - e[0]));
        v.ph[0] += c[0] * bend * dt; v.ph[1] += c[0] * c[1] * bend * dt;
        const float i0 = c[0] * bend * dt, i1 = c[0] * c[1] * bend * dt;
        auto w = [&](int ty, double ph, float inc) {
            switch (ty) { case 0: return sinp(ph); case 1: return tri(ph); case 2: return sawB(ph, inc); default: return sqrB(ph, inc); }
        };
        const float s1 = w(CFG[cf][0], v.ph[0], i0) * e[0], s2 = w(CFG[cf][1], v.ph[1], i1) * e[1];
        e[0] *= c[2]; e[1] *= c[3];
        out = (s1 * (1.0f - c[6]) + s2 * c[6]) * c[7] * 0.9f;
        break;
    }
    case M_SY_CHIP: {
        /* the chip arpeggio: the note, then +OF2, +OF3, +OF4, round and round */
        v.chipT += dt * c[6];
        if (v.chipT >= 1.0f) { v.chipT -= 1.0f; v.chipI = (v.chipI + 1) & 3; }
        const float ofs = v.chipI == 0 ? 0.0f : c[1 + v.chipI];
        v.ph[0] += c[0] * std::exp2(ofs / 12.0f) * dt;
        float s;
        switch ((int)c[5]) {
        case 0: s = sqr(v.ph[0], 0.5f); break;
        case 1: s = sqr(v.ph[0], 0.25f); break;
        case 2: s = sqr(v.ph[0], 0.125f); break;
        case 3: s = std::round(tri(v.ph[0]) * 7.0f) / 7.0f; break;
        case 4: s = std::round(saw(v.ph[0]) * 7.0f) / 7.0f; break;
        default: {
            const double fr = v.ph[0] * 8.0;
            if ((int)fr != (int)v.y[1]) { v.y[1] = (float)(int)fr; v.hold = v.noise() > 0.0f ? 1.0f : -1.0f; }
            s = v.hold;
        }
        }
        e[0] *= c[1];
        out = s * std::round(e[0] * 15.0f) / 15.0f * c[7] * 0.6f;
        break;
    }
    case M_SY_RAW: {
        auto w = [&](int ty, double ph, float inc) {
            switch (ty) {
            case 0: return sinp(ph);
            case 1: { const float s = sinp(ph); return s > 0.0f ? s : s * 0.3f; }
            case 2: return tri(ph);
            case 3: return sawB(ph, inc);
            case 4: return sqrB(ph, inc);
            default: return sqrB(ph, inc, 0.2f);
            }
        };
        v.ph[0] += c[0] * dt; v.ph[1] += c[0] * c[2] * dt;
        e[0] *= c[1];
        const float s = w((int)c[4], v.ph[0], c[0] * dt) * (1.0f - c[6]) + w((int)c[5], v.ph[1], c[0] * c[2] * dt) * c[6] + v.noise() * c[3] * 0.6f;
        out = s * e[0] * c[7] * 0.8f;
        break;
    }
    case M_UT_NOISE: {
        float a;
        if (v.t < c[2]) a = v.t / c[2];
        else { e[1] *= c[3]; a = e[1]; }
        const float f = std::min(c[0] * std::exp2(c[5] * e[0]), sr * 0.45f);
        e[0] *= c[6];
        v.f1.tick(v.noise(), svfG(f, sr), c[1], lp, bp, hp);
        const float h = lp - onePole(v.y[0], lp, c[4]);
        out = h * a * c[7] * 1.2f;
        break;
    }
    case M_UT_IMPULSE: {
        float a;
        if (v.t < c[0]) a = v.t / c[0];
        else { e[1] *= c[1]; a = e[1]; }
        out = c[2] * a * c[7];
        break;
    }
    default: break;
    }
    return out * MACH_GAIN[v.mach];
}

/* the built-in samples: made here, from nothing but maths */
const char *const BUILTIN_NAME[NBUILTIN] = {"TAPE KICK", "SUB DROP", "FINGER SNAP", "WOOD BLOCK", "SHAKER", "TAMBO",
                                            "GLASS TINK", "METAL HIT", "NOISE BURST", "VINYL HISS", "CLAP STACK",
                                            "TOM BOOM", "FM BELL", "ZAP", "CRASH WASH", "HAT TICK"};

void makeBuiltin(int i, SampleData &out)
{
    const float sr = 48000.0f;
    static const float len[NBUILTIN] = {0.6f, 1.5f, 0.18f, 0.15f, 0.2f, 0.45f, 0.9f, 1.3f, 0.35f, 2.0f, 0.5f,
                                        0.9f, 2.0f, 0.3f, 3.0f, 0.06f};
    const int n = (int)(len[i] * sr);
    out.d.assign((size_t)n, 0.0f);
    out.rate = sr;
    out.name = BUILTIN_NAME[i];
    uint32_t r = 0x1234567u + (uint32_t)i * 7919u;
    auto nz = [&]() { r = r * 1664525u + 1013904223u; return (float)(int32_t)r * (1.0f / 2147483648.0f); };
    double ph[8] = {};
    float y[4] = {};
    Svf f;
    float lp, bp, hp;
    for (int j = 0; j < n; ++j) {
        const float t = (float)j / sr;
        float s = 0.0f;
        switch (i) {
        case 0: ph[0] += 58.0 * (1.0 + 2.5 * std::exp(-t / 0.03f)) / sr;
                s = std::tanh(2.2f * sinp(ph[0])) * std::exp(-t / 0.22f) * 0.8f + nz() * 0.01f * std::exp(-t / 0.4f); break;
        case 1: ph[0] += 46.0 * (1.0 + 0.6 * std::exp(-t / 0.25f)) / sr; s = sinp(ph[0]) * std::exp(-t / 0.6f); break;
        case 2: f.tick(nz(), svfG(2500.0f, sr), 0.8f, lp, bp, hp);
                s = bp * (std::exp(-t / 0.012f) + 0.7f * (t > 0.008f ? std::exp(-(t - 0.008f) / 0.03f) : 0.0f)) * 2.0f; break;
        case 3: ph[0] += 1150.0 / sr; ph[1] += 2870.0 / sr;
                s = (sinp(ph[0]) * 0.7f + sinp(ph[1]) * 0.3f) * std::exp(-t / 0.025f); break;
        case 4: { const float h = nz() - onePole(y[0], nz(), lpA(6000.0f, sr));
                  s = h * (t < 0.06f ? t / 0.06f : std::exp(-(t - 0.06f) / 0.04f)) * 0.9f; break; }
        case 5: { f.tick(nz(), svfG(8200.0f, sr), 0.5f, lp, bp, hp);
                  ph[0] += 5300.0 / sr; ph[1] += 6900.0 / sr;
                  s = (bp * 0.8f + (sinp(ph[0]) + sinp(ph[1])) * 0.1f) * std::exp(-t / 0.12f) * (1.0f + 0.5f * sinp(t * 22.0)); break; }
        case 6: { const float fr[3] = {2310.0f, 5120.0f, 7930.0f};
                  for (int k = 0; k < 3; ++k) { ph[k] += fr[k] / sr; s += sinp(ph[k]) * std::exp(-t / (0.35f / (float)(k + 1))) * 0.33f; } break; }
        case 7: { const float fr[6] = {312.0f, 727.0f, 1163.0f, 1871.0f, 2690.0f, 3999.0f};
                  for (int k = 0; k < 6; ++k) { ph[k] += fr[k] / sr; s += sinp(ph[k]) * std::exp(-t / (0.6f / (1.0f + 0.4f * (float)k))) * 0.2f; } break; }
        case 8: s = nz() * std::exp(-t / 0.08f) * 0.7f; break;
        case 9: s = onePole(y[0], nz(), lpA(3000.0f, sr)) * 0.15f + (nz() > 0.9993f ? nz() * 0.8f : 0.0f); break;
        case 10: { f.tick(nz(), svfG(1300.0f, sr), 0.7f, lp, bp, hp);
                   float a = 0.0f;
                   for (int k = 0; k < 4; ++k) { const float t0 = 0.009f * (float)k + 0.002f * (float)(k & 1); if (t >= t0) a += std::exp(-(t - t0) / 0.004f); }
                   s = bp * (a + 0.5f * (t > 0.03f ? std::exp(-(t - 0.03f) / 0.12f) : 0.0f)) * 2.2f; break; }
        case 11: ph[0] += 82.0 * (1.0 + 0.5 * std::exp(-t / 0.06f)) / sr; s = sinp(ph[0]) * std::exp(-t / 0.3f); break;
        case 12: ph[0] += 440.0 / sr; ph[1] += 1540.0 / sr;
                 s = std::sin(TWO_PI * (float)(ph[0] - std::floor(ph[0])) + 2.5f * std::exp(-t / 0.4f) * sinp(ph[1])) * std::exp(-t / 0.7f) * 0.7f; break;
        case 13: ph[0] += (40.0 + 3000.0 * std::exp(-t / 0.03f)) / sr; s = sinp(ph[0]) * std::exp(-t / 0.08f) * 0.8f; break;
        case 14: { f.tick(nz(), svfG(6000.0f, sr), 0.4f, lp, bp, hp);
                   for (int k = 0; k < 6; ++k) ph[k] += METAL[k] * 1.6 / sr;
                   float m = 0.0f;
                   for (int k = 0; k < 6; ++k) m += sqr(ph[k]);
                   s = (bp * 0.6f + m * 0.05f) * std::exp(-t / 0.9f); break; }
        default: s = (nz() - onePole(y[0], nz(), lpA(7000.0f, sr))) * std::exp(-t / 0.012f); break;
        }
        out.d[(size_t)j] = s;
    }
    /* each one peaks at -3 dB, fades out cleanly */
    float pk = 1.0e-6f;
    for (float x : out.d) pk = std::max(pk, std::fabs(x));
    const int fade = std::min(n, 480);
    for (int j = 0; j < n; ++j) {
        out.d[(size_t)j] *= 0.7f / pk;
        if (j >= n - fade && i != 9) out.d[(size_t)j] *= (float)(n - j) / (float)fade;
    }
}
} // namespace hz
