/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
#include "Params.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace f5
{
const char *const LFOSHAPE_NAME[NLFOSHAPE] = {"Sine", "Sawtooth", "Rev Saw", "Square", "Random"};
static const char *const ONOFF[] = {"Off", "On"};
static const char *const GLIDEMODE[] = {"Fixed Rate", "Fixed Rate A", "Fixed Time", "Fixed Time A"};
static const char *const KEYMODE[] = {"Low", "High", "Last"};
static const char *const ARPMODE[] = {"Up", "Down", "Up+Down", "Random", "Assign"};
static const char *const TRACK[] = {"Off", "Half", "Full"};
const char *const FXTYPE_NAME[NFXTYPE] = {"Off",       "BBD Delay",  "Digital Delay", "Chorus",     "Flanger 1",
                                          "Flanger 2", "Phaser 1",   "Phaser 2",      "Phaser 3",   "Ring Mod",
                                          "Hall",      "Room",       "Plate",         "Spring"};
/* the OB-6's own three letters */
const char *const FXTYPE_SHORT[NFXTYPE] = {"OFF", "bbd", "ddL", "CHO", "FL1", "FL2", "PH1",
                                           "PH2", "PH3", "Rin", "HAL", "rOO", "PLA", "SPr"};
const char *const FXKNOB_NAME[NFXTYPE][2] = {
    {"-", "-"},         {"Time", "Feedback"}, {"Time", "Feedback"}, {"Rate", "Depth"},     {"Rate", "Depth"},
    {"Rate", "Depth"},  {"Rate", "Depth"},    {"Rate", "Depth"},    {"Rate", "Depth"},     {"Frequency", "Key Track"},
    {"Time", "Early"},  {"Time", "Early"},    {"Time", "Early"},    {"Decay", "Tone"}};
/* the arp's VALUE (the OB-6's ten) */
const char *const DIVIDE_NAME[NDIVIDE] = {"Half", "Qtr", "8th", "8th D", "8th S", "8th T", "16th", "16th S", "16th T", "32nd"};
/* a synced LFO's cycle, from four bars down to a 32nd */
const char *const LFOSYNC_NAME[16] = {"4 Bars", "2 Bars", "1 Bar", "1/2 Dot", "1/2", "1/4 Dot", "1/2 T", "1/4",
                                      "1/8 Dot", "1/4 T", "1/8", "1/16 Dot", "1/8 T", "1/16", "1/16 T", "1/32"};
/* a synced delay: the OB-6's six */
const char *const DLYSYNC_NAME[6] = {"2d", "4d", "4t", "8d", "8t", "16d"};

#define N(id, name, lo, hi, def) {id, name, lo, hi, def, K_NUM, nullptr}
#define S(id, name, lo, hi, def) {id, name, lo, hi, def, K_SIGNED, nullptr}
#define C(id, name, n, def, list) {id, name, 0, (n) - 1, def, K_CHOICE, list}
#define B(id, name, def) {id, name, 0, 1, def, K_ONOFF, ONOFF}

const ParamDef PARAMS[NPARAM] = {
    {"o1_freq", "VCO 1 Frequency", -24, 36, 0, K_SEMIS, nullptr},
    N("o1_shape", "VCO 1 Shape", 0, 127, 0),
    N("o1_pw", "VCO 1 Pulse Width", 0, 127, 64),
    B("sync", "VCO 1 Sync", 0),
    {"o2_freq", "VCO 2 Frequency", -24, 36, 0, K_SEMIS, nullptr},
    S("o2_detune", "VCO 2 Detune", -50, 50, 0),
    N("o2_shape", "VCO 2 Shape", 0, 127, 64),
    N("o2_pw", "VCO 2 Pulse Width", 0, 127, 64),
    B("o2_lofreq", "VCO 2 Low Freq", 0),
    B("o2_key", "VCO 2 Keyboard", 1),
    N("o1_level", "Mixer VCO 1", 0, 127, 127),
    N("o2_level", "Mixer VCO 2", 0, 127, 0),
    N("sub", "Mixer Sub Octave", 0, 127, 0),
    N("noise", "Mixer Noise", 0, 127, 0),
    N("cutoff", "Filter Frequency", 0, 1023, 1023),
    N("reso", "Filter Resonance", 0, 127, 0),
    N("fmode", "Filter Mode", 0, 127, 0),
    B("bp", "Filter BP", 0),
    C("track", "Filter Track", NTRACK, TR_OFF, TRACK),
    N("fe_att", "Filter Env Attack", 0, 127, 0),
    N("fe_dec", "Filter Env Decay", 0, 127, 0),
    N("fe_sus", "Filter Env Sustain", 0, 127, 0),
    N("fe_rel", "Filter Env Release", 0, 127, 0),
    S("fe_amt", "Filter Env Amount", -127, 127, 0),
    B("fe_vel", "Filter Env Velocity", 0),
    N("ae_att", "Loudness Attack", 0, 127, 0),
    N("ae_dec", "Loudness Decay", 0, 127, 0),
    N("ae_sus", "Loudness Sustain", 0, 127, 127),
    N("ae_rel", "Loudness Release", 0, 127, 10),
    N("ae_amt", "Loudness Amount", 0, 127, 127),
    B("ae_vel", "Loudness Velocity", 0),
    {"lfo_freq", "LFO Frequency", 0, 127, 64, K_LFOFREQ, nullptr},
    N("lfo_amt", "LFO Initial Amount", 0, 127, 0),
    C("lfo_shape", "LFO Shape", NLFOSHAPE, LS_SINE, LFOSHAPE_NAME),
    B("lfo_sync", "LFO Sync", 0),
    B("lfo_vco1", "LFO > VCO 1", 1),
    B("lfo_vco2", "LFO > VCO 2", 1),
    B("lfo_pw1", "LFO > Pulse Width 1", 0),
    B("lfo_pw2", "LFO > Pulse Width 2", 0),
    B("lfo_amp", "LFO > Amp", 0),
    B("lfo_ffreq", "LFO > Filter Freq", 0),
    B("lfo_fmode", "LFO > Filter Mode", 0),
    S("xm_fenv", "X-Mod Filter Env", -127, 127, 0),
    S("xm_vco2", "X-Mod VCO 2", -127, 127, 0),
    B("xm_vco1", "X-Mod > VCO 1", 0),
    B("xm_shape1", "X-Mod > Shape 1", 0),
    B("xm_pw1", "X-Mod > PW 1", 0),
    B("xm_ffreq", "X-Mod > Filter Freq", 0),
    B("xm_fmode", "X-Mod > Filter Mode", 0),
    B("xm_normbp", "X-Mod > Norm-BP", 0),
    B("fx_on", "Effects On", 0),
    C("fxa_type", "Effect A Type", NFXA, FX_CHO, FXTYPE_NAME),
    N("fxa_mix", "Effect A Mix", 0, 127, 64),
    {"fxa_p1", "Effect A Param 1", 0, 127, 40, K_FXP1, nullptr},
    N("fxa_p2", "Effect A Param 2", 0, 127, 64),
    B("fxa_sync", "Effect A Clock Sync", 0),
    C("fxb_type", "Effect B Type", NFXTYPE, FX_HAL, FXTYPE_NAME),
    N("fxb_mix", "Effect B Mix", 0, 127, 30),
    {"fxb_p1", "Effect B Param 1", 0, 127, 64, K_FXP1, nullptr},
    N("fxb_p2", "Effect B Param 2", 0, 127, 40),
    B("fxb_sync", "Effect B Clock Sync", 0),
    N("dist", "Distortion", 0, 127, 0),
    N("vintage", "Detune", 0, 127, 0),
    B("vintage_mode", "Vintage", 0),
    B("glide", "Portamento", 0),
    N("glide_rate", "Portamento Rate", 0, 127, 40),
    C("glide_mode", "Portamento Mode", NGLIDEMODE, GM_RATE, GLIDEMODE),
    B("unison", "Unison", 0),
    {"uni_voices", "Unison Voices", 1, 12, 6, K_UNIVOICES, nullptr},
    C("uni_keymode", "Unison Key Mode", NKEYMODE, KM_LAST, KEYMODE),
    B("uni_retrig", "Unison Env Retrig", 1),
    N("bpm", "BPM", 30, 250, 120),
    C("divide", "Arp Value", NDIVIDE, DV_16, DIVIDE_NAME),
    B("arp_on", "Arp On", 0),
    C("arp_mode", "Arp Mode", NARPMODE, AM_UP, ARPMODE),
    N("arp_oct", "Arp Octaves", 1, 3, 1),
    B("arp_relatch", "Arp Relatch", 0),
    B("seq_play", "Seq Play", 0),
    N("pgm_vol", "Program Volume", 0, 127, 100),
    N("spread", "Pan Spread", 0, 127, 0),
    N("pb_range", "Pitch Bend Range", 0, 12, 2),
    S("at_amt", "Aftertouch Amount", -127, 127, 0),
    B("at_vco1", "Aftertouch > VCO 1", 0),
    B("at_vco2", "Aftertouch > VCO 2", 0),
    B("at_lfo", "Aftertouch > LFO Amt", 0),
    B("at_amp", "Aftertouch > Loudness", 0),
    B("at_ffreq", "Aftertouch > Filter Freq", 1),
    B("at_fmode", "Aftertouch > Filter Mode", 0),
    B("split1", "Low Split -1 Oct", 0),
    B("split2", "Low Split -2 Oct", 0),
    {"split_point", "Low Split Point", 0, 127, 60, K_NOTE, nullptr},
    N("vcm", "VCM", 0, 100, 60),
    B("finish", "Finish", 1),
};

static const char *const NOTE12[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

const char *fxKnobName(int t, int k)
{
    if (t < 0 || t >= NFXTYPE || k < 0 || k > 1)
        return "";
    return FXKNOB_NAME[t][k];
}

/* a knob that morphs through waves (names at even steps): the name at a step, "A > B 40%" between two */
static void morphText(const char *const *w, int nw, float x, char *out, int n)
{
    x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
    float k = x * (float)(nw - 1);
    int a = (int)k;
    if (a > nw - 2) a = nw - 2;
    int pct = (int)std::lround((k - (float)a) * 100.0f);
    if (pct <= 0) std::snprintf(out, (size_t)n, "%s", w[a]);
    else if (pct >= 100) std::snprintf(out, (size_t)n, "%s", w[a + 1]);
    else std::snprintf(out, (size_t)n, "%s > %s %d%%", w[a], w[a + 1], pct);
}

void paramText(int p, int v, char *out, int n, bool synced, int fxType)
{
    const ParamDef &d = PARAMS[p];
    if (p == P_O1_SHAPE || p == P_O2_SHAPE) {   /* VCO 1: SAW into PULSE; VCO 2: TRI into SAW into PULSE (OWave) */
        static const char *const W1[2] = {"SAW", "PULSE"}, *const W2[3] = {"TRI", "SAW", "PULSE"};
        if (p == P_O1_SHAPE) morphText(W1, 2, (float)v / 127.0f, out, n);
        else morphText(W2, 3, (float)v / 127.0f, out, n);
        return;
    }
    switch (d.kind) {
    case K_SIGNED: std::snprintf(out, (size_t)n, v > 0 ? "+%d" : "%d", v); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    case K_NOTE: std::snprintf(out, (size_t)n, "%s%d", NOTE12[((v % 12) + 12) % 12], v / 12 - 2); break;
    case K_SEMIS: {
        int nt = 60 + v;                         /* (C3 = 60, as the split point) */
        std::snprintf(out, (size_t)n, "%s%d (%s%d)", NOTE12[((nt % 12) + 12) % 12], nt / 12 - 2, v > 0 ? "+" : "", v);
        break;
    }
    case K_LFOFREQ:
        if (synced)
            std::snprintf(out, (size_t)n, "%s", LFOSYNC_NAME[v * 16 / 128]);
        else
            std::snprintf(out, (size_t)n, "%d", v);
        break;
    case K_FXP1:
        if (synced && (fxType == FX_BBD || fxType == FX_DDL))
            std::snprintf(out, (size_t)n, "%s", DLYSYNC_NAME[v * 6 / 128]);
        else if (fxType == FX_RIN)
            std::snprintf(out, (size_t)n, "%d", v);
        else
            std::snprintf(out, (size_t)n, "%d", v);
        break;
    case K_UNIVOICES: std::snprintf(out, (size_t)n, v == 1 ? "1 Voice" : "%d Voices", v); break;
    default: std::snprintf(out, (size_t)n, "%d", v);
    }
}

void seqClear(SeqData &s) { std::memset(&s, 0, sizeof s); }

int chordCount(const Program &p)
{
    int n = 0;
    for (int8_t c : p.chord)
        n += c >= 0;
    return n;
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)PARAMS[i].def;
    seqClear(p.seq);
    for (auto &c : p.chord)
        c = -1;
}
} // namespace f5
