/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* OBERBÜRGERMEISTER's factory: the INIT PATCH to start from and three SIGNATURE sounds to learn from (a poly, a pad, a
 * bass), each in the OB-6's own manner - the SEM filter's envelope doing the talking, DETUNE and VINTAGE for the
 * looseness, the distortion a touch, the effects placed rather than poured. The rest is the player's to make.
 * Units: CUTOFF 0..1023 over ten octaves from 20 Hz (400 about 300 Hz, 600 1.3 kHz); FILTER ENV AMOUNT 127 is eight
 * octaves; an envelope's 60 about 90 ms, 80 half a second, 100 three seconds. */
#include "Presets.h"
#include <cstdio>
#include <utility>
#include <vector>

namespace f5
{
namespace
{
using KV = std::pair<int, int>;
struct Def {
    const char *name;
    std::vector<KV> kv;
};

Program make(const Def &d)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", d.name);
    for (auto &kv : d.kv)
        p.p[kv.first] = (int16_t)kv.second;
    return p;
}

std::vector<Def> signatureDefs()
{
    return {
        /* POLY: the OB brass. Two saws a few cents apart and loose (DETUNE, VINTAGE), the sub for the chest, TRACK
         * half; the filter envelope opens on a soft attack and settles high (the swell of a section), velocity on
         * both envelopes (play harder: brighter and louder); a touch of distortion, the chorus thin, a hall behind */
        {"SIG Rathaus Brass",
         {{P_O1_SHAPE, 0}, {P_O2_SHAPE, 64}, {P_O2_DETUNE, 8}, {P_O1_LEVEL, 112}, {P_O2_LEVEL, 104}, {P_SUB, 34},
          {P_CUTOFF, 420}, {P_RESO, 20}, {P_TRACK, TR_HALF}, {P_FE_ATT, 40}, {P_FE_DEC, 74}, {P_FE_SUS, 66},
          {P_FE_REL, 64}, {P_FE_AMT, 62}, {P_FE_VEL, 1}, {P_AE_ATT, 22}, {P_AE_DEC, 72}, {P_AE_SUS, 114},
          {P_AE_REL, 66}, {P_AE_VEL, 1}, {P_LFO_FREQ, 54}, {P_VINTAGE, 30}, {P_VINTAGE_MODE, 1}, {P_DIST, 14},
          {P_FX_ON, 1}, {P_FXA_TYPE, FX_CHO}, {P_FXA_MIX, 34}, {P_FXA_P1, 26}, {P_FXA_P2, 46}, {P_FXB_TYPE, FX_HAL},
          {P_FXB_MIX, 24}, {P_FXB_P1, 58}, {P_FXB_P2, 44}, {P_SPREAD, 64}, {P_AT_AMT, 30}}},
        /* PAD: two pulses breathing - the LFO slow on both pulse widths (the string ensemble's motion), VCO 2 an
         * octave up and a few cents flat, the filter a little into the notch (air in the middle); slow attacks on
         * both envelopes (it blooms) and a long release; the third phaser (the original's) and the one generous
         * reverb */
        {"SIG Amtsblatt Pad",
         {{P_O1_SHAPE, 127}, {P_O1_PW, 40}, {P_O2_SHAPE, 112}, {P_O2_PW, 84}, {P_O2_FREQ, 12}, {P_O2_DETUNE, -9},
          {P_O1_LEVEL, 110}, {P_O2_LEVEL, 74}, {P_NOISE, 6}, {P_CUTOFF, 600}, {P_RESO, 26}, {P_FMODE, 18},
          {P_TRACK, TR_HALF}, {P_FE_ATT, 86}, {P_FE_DEC, 92}, {P_FE_SUS, 60}, {P_FE_REL, 86}, {P_FE_AMT, 26},
          {P_AE_ATT, 78}, {P_AE_DEC, 82}, {P_AE_SUS, 120}, {P_AE_REL, 88}, {P_LFO_FREQ, 30}, {P_LFO_AMT, 22},
          {P_LFO_VCO1, 0}, {P_LFO_VCO2, 0}, {P_LFO_PW1, 1}, {P_LFO_PW2, 1}, {P_VINTAGE, 40}, {P_VINTAGE_MODE, 1},
          {P_DIST, 6}, {P_FX_ON, 1}, {P_FXA_TYPE, FX_PH3}, {P_FXA_MIX, 44}, {P_FXA_P1, 16}, {P_FXA_P2, 70},
          {P_FXB_TYPE, FX_HAL}, {P_FXB_MIX, 44}, {P_FXB_P1, 84}, {P_FXB_P2, 62}, {P_SPREAD, 100}, {P_AT_AMT, 24}}},
        /* BASS: a saw and a square an octave down with the sub under them, TRACK full; the filter's envelope short and
         * hard with velocity (the pluck), resonance halfway, VCO 2 growling into the cutoff through X-MOD; the
         * distortion for the grit, portamento only when played legato; a small room, nothing more */
        {"SIG Stadtrat Bass",
         {{P_O1_SHAPE, 18}, {P_O1_FREQ, -12}, {P_O2_SHAPE, 127}, {P_O2_FREQ, -12}, {P_O2_DETUNE, -6}, {P_O1_LEVEL, 118},
          {P_O2_LEVEL, 92}, {P_SUB, 100}, {P_CUTOFF, 280}, {P_RESO, 58}, {P_TRACK, TR_FULL}, {P_FE_ATT, 0},
          {P_FE_DEC, 58}, {P_FE_SUS, 22}, {P_FE_REL, 44}, {P_FE_AMT, 60}, {P_FE_VEL, 1}, {P_AE_DEC, 72},
          {P_AE_SUS, 110}, {P_AE_REL, 34}, {P_XM_VCO2, 10}, {P_XM_FFREQ, 1}, {P_LFO_FREQ, 50}, {P_VINTAGE, 22},
          {P_VINTAGE_MODE, 1}, {P_DIST, 34}, {P_GLIDE, 1}, {P_GLIDE_RATE, 20}, {P_GLIDE_MODE, GM_RATE_A}, {P_FX_ON, 1},
          {P_FXA_TYPE, FX_OFF}, {P_FXB_TYPE, FX_ROO}, {P_FXB_MIX, 12}, {P_FXB_P1, 30}, {P_FXB_P2, 30}, {P_AT_AMT, 36}}},
    };
}

std::vector<Program> build()
{
    std::vector<Program> v;
    Program init;
    programInit(init);
    v.push_back(init);
    for (auto &d : signatureDefs())
        v.push_back(make(d));
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> a = build();   /* (the engine's data: plain, no destructor work at unload) */
    return a;
}
} // namespace

const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
const int NLEGACY = 0;
const Program *const LEGACY = nullptr;
} // namespace f5
