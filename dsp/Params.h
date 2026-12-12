/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* OBERBÜRGERMEISTER's parameters, laid out as the panel of a Sequential OB-6 (its Operation Manual 1.2 and the
 * OS 1.6.6 addendum): two VCOs with continuous SHAPE and PULSE WIDTH, the sub octave and noise, the SEM-style 2-pole
 * state-variable filter (LP - NOTCH - HP on one knob, BP on a switch), the filter and loudness envelopes, the LFO and
 * X-MOD with their destination switches, effects A and B and the distortion, the arpeggiator, the sequencer, glide,
 * unison. Every value is an integer; most knobs 0..127, the cutoff 0..1023 (smooth). */
#pragma once
#include <cstdint>

namespace f5
{
/* ------------------------------------------------------------------ choices --- */
enum LfoShape { LS_SINE, LS_SAW, LS_REVSAW, LS_SQUARE, LS_RANDOM, NLFOSHAPE };
enum GlideMode { GM_RATE, GM_RATE_A, GM_TIME, GM_TIME_A, NGLIDEMODE };
enum KeyMode { KM_LOW, KM_HIGH, KM_LAST, NKEYMODE };
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_RANDOM, AM_ASSIGN, NARPMODE };
enum Track { TR_OFF, TR_HALF, TR_FULL, NTRACK };
/* the effects (A: the first nine; B: all of them) */
enum FxType { FX_OFF, FX_BBD, FX_DDL, FX_CHO, FX_FL1, FX_FL2, FX_PH1, FX_PH2, FX_PH3, FX_RIN, FX_HAL, FX_ROO, FX_PLA, FX_SPR, NFXTYPE };
constexpr int NFXA = FX_RIN + 1;
enum Divide { DV_HALF, DV_QTR, DV_8, DV_8D, DV_8S, DV_8T, DV_16, DV_16S, DV_16T, DV_32, NDIVIDE };

/* ------------------------------------------------------------- the parameters --- */
enum Param {
    /* OSCILLATORS */
    P_O1_FREQ, P_O1_SHAPE, P_O1_PW, P_SYNC,
    P_O2_FREQ, P_O2_DETUNE, P_O2_SHAPE, P_O2_PW, P_O2_LOFREQ, P_O2_KEY,
    /* MIXER */
    P_O1_LEVEL, P_O2_LEVEL, P_SUB, P_NOISE,
    /* FILTER */
    P_CUTOFF, P_RESO, P_FMODE, P_BP, P_TRACK,
    /* FILTER ENVELOPE (ATT .. REL in a row), LOUDNESS ENVELOPE */
    P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, P_FE_AMT, P_FE_VEL,
    P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, P_AE_AMT, P_AE_VEL,
    /* LFO and its destinations */
    P_LFO_FREQ, P_LFO_AMT, P_LFO_SHAPE, P_LFO_SYNC,
    P_LFO_VCO1, P_LFO_VCO2, P_LFO_PW1, P_LFO_PW2, P_LFO_AMP, P_LFO_FFREQ, P_LFO_FMODE,
    /* X-MOD: two sources, six destinations */
    P_XM_FENV, P_XM_VCO2,
    P_XM_VCO1, P_XM_SHAPE1, P_XM_PW1, P_XM_FFREQ, P_XM_FMODE, P_XM_NORMBP,
    /* EFFECTS: on, A and B (type, mix, two parameters, clock sync), the distortion */
    P_FX_ON,
    P_FXA_TYPE, P_FXA_MIX, P_FXA_P1, P_FXA_P2, P_FXA_SYNC,
    P_FXB_TYPE, P_FXB_MIX, P_FXB_P1, P_FXB_P2, P_FXB_SYNC,
    P_DIST,
    /* DETUNE (the oscillators' drift, unison's detune), VINTAGE (the addendum's Rev 4 mode: each voice its own) */
    P_VINTAGE, P_VINTAGE_MODE,
    /* PORTAMENTO, UNISON */
    P_GLIDE, P_GLIDE_RATE, P_GLIDE_MODE,
    P_UNISON, P_UNI_VOICES, P_UNI_KEYMODE, P_UNI_RETRIG,
    /* CLOCK, ARPEGGIATOR, SEQUENCER */
    P_BPM, P_DIVIDE, P_ARP_ON, P_ARP_MODE, P_ARP_OCT, P_ARP_RELATCH, P_SEQ_PLAY,
    /* OUTPUT, the wheels, AFTERTOUCH (its AMOUNT and six destinations, as the panel's MODULATION has them), LOW SPLIT */
    P_PGM_VOL, P_SPREAD, P_PB_RANGE, P_AT_AMT, P_AT_VCO1, P_AT_VCO2, P_AT_LFO, P_AT_AMP, P_AT_FFREQ, P_AT_FMODE, P_SPLIT_1, P_SPLIT_2, P_SPLIT_POINT,
    P_VCM, P_FINISH,                             /* VCM: each voice its own card; FINISH: the console at the end */
    NPARAM
};

enum Kind : uint8_t {
    K_NUM,      /* a number as it is */
    K_SIGNED,   /* with its sign (+12, -3) */
    K_CHOICE,   /* a name from the list */
    K_ONOFF,
    K_NOTE,     /* a MIDI note's name (C3, F#4) */
    K_SEMIS,    /* a VCO's FREQ: the note it plays at C3 */
    K_LFOFREQ,  /* 0..127, a note value when synced */
    K_FXP1,     /* an effect's parameter 1 (a delay synced: a note value) */
    K_UNIVOICES /* 1..12 voices */
};

struct ParamDef {
    const char *id;           /* the host's id (stable: saved projects) */
    const char *name;         /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const FXTYPE_NAME[NFXTYPE];
extern const char *const FXTYPE_SHORT[NFXTYPE];
extern const char *const DIVIDE_NAME[NDIVIDE];
extern const char *const LFOSYNC_NAME[16];
extern const char *const DLYSYNC_NAME[6];
extern const char *const LFOSHAPE_NAME[NLFOSHAPE];
/* an effect's two parameters, as each type names them */
extern const char *const FXKNOB_NAME[NFXTYPE][2];

/* the value as the display shows it (synced: the LFO's or the delay's clock sync; fxType: the effect's parameters) */
void paramText(int p, int v, char *out, int n, bool synced = false, int fxType = 0);
const char *fxKnobName(int fxType, int knob);

/* the sequencer: in the program, not host parameters */
constexpr int SEQ_STEPS = 64, SEQ_NOTES = 12;
constexpr uint8_t PN_REST = 0, PN_TIE = 1;          /* a step's note slot: 0 rest, 1 tie, else note + 2 */
struct SeqData {
    uint8_t note[SEQ_STEPS][SEQ_NOTES];             /* PN_REST, PN_TIE, or MIDI note + 2 */
    uint8_t vel[SEQ_STEPS][SEQ_NOTES];
    uint8_t length;                                 /* steps (0: none recorded) */
};
void seqClear(SeqData &s);

/* a whole program: its parameters, its sequence, its chord memory */
constexpr int NAME_LEN = 20, CHORD_N = 12;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    SeqData seq;
    int8_t chord[CHORD_N];                          /* CHORD MEMORY's notes over the lowest (-1: none) */
};
void programInit(Program &p);                        /* the BASIC PROGRAM */
int chordCount(const Program &p);

} // namespace f5
