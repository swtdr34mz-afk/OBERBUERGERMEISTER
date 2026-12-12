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
        /* POLY: the 80s OB brass. Two saws a good way apart (VCO 2 13 cents up) and loose: DETUNE high so every
         * voice drifts on its own, VINTAGE on, VCM high - six or twelve voice cards that each sound a little
         * different, panned wide like the old Eight Voice's modules; the sub for the chest. The SEM filter low and a
         * touch resonant (it bulks the sound out), TRACK half; its envelope a little slower than the loudness (the
         * swell of a section), settling high; velocity on both (play harder: brighter and louder). Pressure opens it
         * further. A little grit, no chorus (the width is the voices'), a short hall behind */
        {"SIG Rathaus Brass",
         {{P_O1_SHAPE, 0}, {P_O2_SHAPE, 64}, {P_O2_DETUNE, 13}, {P_O1_LEVEL, 116}, {P_O2_LEVEL, 112}, {P_SUB, 26},
          {P_CUTOFF, 400}, {P_RESO, 30}, {P_TRACK, TR_HALF}, {P_FE_ATT, 42}, {P_FE_DEC, 72}, {P_FE_SUS, 70},
          {P_FE_REL, 62}, {P_FE_AMT, 70}, {P_FE_VEL, 1}, {P_AE_ATT, 20}, {P_AE_DEC, 72}, {P_AE_SUS, 118},
          {P_AE_REL, 62}, {P_AE_VEL, 1}, {P_LFO_FREQ, 54}, {P_VINTAGE, 50}, {P_VINTAGE_MODE, 1}, {P_VCM, 85}, {P_DIST, 18},
          {P_FX_ON, 1}, {P_FXA_TYPE, FX_OFF}, {P_FXB_TYPE, FX_HAL}, {P_FXB_MIX, 20}, {P_FXB_P1, 50}, {P_FXB_P2, 46},
          {P_SPREAD, 100}, {P_AT_AMT, 34}}},
        /* PAD: the OB pad as on the records - two saws detuned against each other, VCO 2 an octave up and quieter
         * (the shimmer), the sub under; the SEM filter half open and resonant enough to sing, the mode a little
         * towards the notch (the hollow, airy middle only an SEM does); the filter envelope opens slowly and stays
         * (it blooms), a slow LFO breathes on the cutoff; loose tuning, every voice its own card, wide. No chorus:
         * the voices make the width; a long hall */
        {"SIG Amtsblatt Pad",
         {{P_O1_SHAPE, 0}, {P_O2_SHAPE, 64}, {P_O2_FREQ, 12}, {P_O2_DETUNE, -11}, {P_O1_LEVEL, 118}, {P_O2_LEVEL, 92},
          {P_SUB, 22}, {P_CUTOFF, 520}, {P_RESO, 46}, {P_FMODE, 20}, {P_TRACK, TR_HALF}, {P_FE_ATT, 74},
          {P_FE_DEC, 96}, {P_FE_SUS, 74}, {P_FE_REL, 84}, {P_FE_AMT, 36}, {P_AE_ATT, 66}, {P_AE_DEC, 86},
          {P_AE_SUS, 122}, {P_AE_REL, 86}, {P_LFO_FREQ, 26}, {P_LFO_AMT, 10}, {P_LFO_SHAPE, LS_SINE},
          {P_LFO_VCO1, 0}, {P_LFO_VCO2, 0}, {P_LFO_FFREQ, 1}, {P_VINTAGE, 56}, {P_VINTAGE_MODE, 1}, {P_VCM, 90},
          {P_DIST, 10}, {P_FX_ON, 1}, {P_FXA_TYPE, FX_OFF}, {P_FXB_TYPE, FX_HAL}, {P_FXB_MIX, 34}, {P_FXB_P1, 80},
          {P_FXB_P2, 56}, {P_SPREAD, 118}, {P_AT_AMT, 24}}},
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
