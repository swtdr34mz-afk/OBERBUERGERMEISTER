/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FAKE5) */
/* OBERBÜRGERMEISTER's engine: a Sequential OB-6 (Operation Manual 1.2, the OS 1.6.6 addendum), six voices or
 * twelve, built on F1VE's band-limited oscillators, voice handling, arpeggiator, sequencer and clock.
 *
 *   VCOs       VCO 1 sawtooth into pulse, VCO 2 triangle into sawtooth into pulse (SHAPE continuous), PULSE WIDTH
 *              square in the middle, narrow at both ends; FREQUENCY in semitones, VCO 2's DETUNE, SYNC 1 to 2, VCO 2's
 *              LOW FREQ (an LFO for X-MOD) and KEYBOARD off; the sub an octave under VCO 1, white noise. All at the
 *              filter's rate (4x HIGH, 2x ECO), so X-MOD's FM and sync stay clean
 *   filter     the SEM's 2-pole state-variable filter: LP - NOTCH - HP on the MODE knob, BP on its switch (or blended
 *              by X-MOD's NORM-BP); it rings but never self-oscillates; TRACK off, half, full
 *   envelopes  FILTER (bipolar AMOUNT, VELOCITY) and LOUDNESS (AMOUNT, VELOCITY), ADSR
 *   LFO        one for all the voices: sine, saw, reverse saw, square, random (at the top: noise), 0.022 .. 500 Hz or
 *              synced; INITIAL AMT plus the mod wheel onto VCO 1, VCO 2, PW 1, PW 2, AMP, FILTER FREQ, FILTER MODE
 *   X-MOD      the filter envelope and VCO 2 (at audio rate) onto VCO 1, SHAPE 1, PW 1, FILTER FREQ, FILTER MODE,
 *              NORM-BP
 *   DETUNE     the oscillators' drift; in unison the stack's detune. VINTAGE (the addendum's Rev 4 mode): each voice
 *              its own tuning, cutoff, envelope times and level, for good
 *   play       PORTAMENTO (four modes), UNISON (1..12 voices, KEY MODE) with CHORD MEMORY, HOLD, LOW SPLIT, the
 *              ARPEGGIATOR, the 64-step SEQUENCER, the clock; MPE (the addendum's: bend, pressure, CC 74)
 *   effects    DISTORTION, EFFECT A, EFFECT B in series (ObFx.h)
 *
 * The engine renders in chunks of 16 samples (the modulation's rate); notes land on the next chunk. All calls from
 * the audio thread. */
#pragma once
#include "Dsp.h"
#include "ObFx.h"
#include "Finish.h"
#include <cstdint>
#include <cmath>
#include "swtd_vcm.h"
#include "Params.h"

namespace f5
{
constexpr int MAXV = 12, CH = 16, NKEYS = 32;
/* the values ramped across a chunk */
enum {
    SM_G1, SM_G2, SM_GS, SM_GN, SM_CUT, SM_ENV, SM_RES, SM_MODE, SM_BP, SM_AMP, SM_PGM, SM_PANL, SM_PANR, SM_INC1, SM_INC2,
    SM_SH1, SM_SH2, SM_PW1, SM_PW2, SM_XF, SM_XV, NSM
};

/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own p: whole numbers) */
struct Live : Program {
    float p[NPARAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int i = 0; i < NPARAM; i++)
            p[i] = o.p[i];
        return *this;
    }
    void set(int i, float v)
    {
        p[i] = v;
        Program::p[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
};

class Engine
{
public:
    float limiterGain() const { return limG; }
    float voiceAmp(int i) const { return V[i].e[1].v; }   /* (for the tests) */
    float voicePitch(int i) const { return V[i].p1; }
    long voiceStarts(int i) const { return V[i].starts; }
    int voiceKey(int i) const { return V[i].key; }
    Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setVoices(int n);                       /* 6 or 12 */
    void setQuality(int q) { quality = q ? 1 : 0; }   /* 1 HIGH: 4x; 0 ECO: 2x */
    void setTune(int coarse, int fineCents) { tuneSemis = (float)coarse + (float)fineCents * 0.01f; }
    int voiceCount() const { return nVoices; }

    void noteOn(int note, float vel);            /* vel 0..1 */
    /* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74:
       its cutoff) come on its channel; channel 1 stays for everything. noteChannel: the next note-on's channel */
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v);
    void mpePressure(int ch, float v);
    void mpeSlide(int ch, float v);
    void noteOff(int note);
    void sustain(bool on);
    void bend(float v);                          /* -1..1 */
    void modWheel(float v);                      /* 0..1 */
    void pressure(float v);
    void breath(float v);
    void foot(float v);
    void expression(float v);
    void allOff();
    int keyDown(int note) const { return note >= 0 && note < 128 ? keyCount[note] : 0; }
    void panic();
    /* the host's transport: playing, its position (quarters), its tempo; sync: follow it (else the program's BPM) */
    void host(bool playing, double ppq, double bpm, bool sync);

    void render(float *L, float *R, int n);

    /* the panel's buttons that act on the engine */
    void seqPlay(bool on);
    void seqRecord(bool on);                     /* RECORD: played notes into the sequence (while it plays: transpose) */
    void seqRest();
    void seqTie();
    void seqBack();
    int seqRecStep() const { return recStep; }
    bool seqRecording() const { return rec; }
    bool seqPlaying() const { return playing; }
    int seqTransposition() const { return seqTrans; }
    void hold(bool on);
    bool holding() const { return holdOn; }
    void storeChord();                           /* UNISON pressed with keys held: CHORD MEMORY (one key: cleared) */
    const SeqData &seqData() const { return prog.seq; }

    /* for the editor */
    int voicesSounding() const;
    float voiceLevel(int v) const { return v >= 0 && v < MAXV ? V[v].amp : 0.0f; }
    int seqStep() const;                         /* the step playing (-1 none) */
    bool clockBeat() const;                      /* the TAP TEMPO LED: the first half of a beat */
    float bpmNow() const { return bpmCur; }
    float lfoValue(int) const { return lfo1Out; }
    float meter() const { return meterLvl; }

private:
    struct Env {
        float v = 0.0f, dly = 0.0f;
        uint8_t st = 0;                          /* ES_* */
    };
    enum { ES_IDLE, ES_DELAY, ES_ATT, ES_DEC, ES_REL };

    struct Voice {
        int note = -1, key = -1;                 /* key: the id of what plays it (a key, the arp, the sequencer) */
        long starts = 0;                         /* (how often it was struck: for the tests) */
        int ch = 0;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
        float mbend = 0.0f, mpress = 0.0f, mslide = 0.0f;
        bool gate = false, sus = false, used = false;
        float vel = 0.0f, uniDet = 0.0f, rnd = 0.0f;
        float kSh1 = -1.0f, kSh2 = -1.0f;      /* the SHAPE knobs, glided (12 ms): a jump is no click (-1: not yet) */
        float p1 = 60.0f, p2 = 60.0f, t1 = 60.0f, t2 = 60.0f;   /* the oscillators' pitch now, where it glides */
        float gr1 = 0.0f, gr2 = 0.0f;            /* glide speed (semitones a second), 0: none */
        OOsc o1, o2;
        BlRing subR;
        float flip = 1.0f;
        Env e[3];                                /* FILTER, LOUDNESS, (a gate: unused) */
        float lph = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;              /* the SVF's two states */
        HalfBand os1, os2;
        float sm[NSM] = {};
        bool smOk = false;
        float vt[5] = {};                        /* VINTAGE's own: VCO 1 and 2, cutoff, env times, level */
        float dr1 = 0, dr2 = 0, dt1 = 0, dt2 = 0;
        int drn = 0;
        uint32_t seed = 1, age = 0;
        float fade = 1.0f, amp = 0.0f;
        int pnote = -1, pkey = -1;
        float pvel = 0.0f, pdet = 0.0f;
        bool pend = false;
        float spread = 0.0f;
        int idx = 0;
        float lastO2 = 0.0f;
    };

    Live prog;
    const float *P = prog.p;
    Voice V[MAXV];
    int nVoices = 6, quality = 1;
    float sr = 44100.0f, tuneSemis = 0.0f;
    const float *tab = nullptr;
    uint32_t ageN = 0, noiseSeed = 0x2545F491u, lfoSeed = 0x9E3779B9u;
    float bendV = 0, mwV = 0, prV = 0, brV = 0, ftV = 0, exV = 0;
    float ctl[6] = {};
    bool mpe = false;
    int noteCh = 0;
    float chBend[17] = {}, chPress[17] = {}, chSlide[17] = {};
    bool susOn = false, holdOn = false;
    bool hostPlaying = false, hostSync = true;
    double hostPpq = 0.0, hostBpm = 120.0;
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;
    /* the keys held, in order */
    int8_t keys[NKEYS];
    int8_t splitMap[128];                        /* (LOW SPLIT: the note each key played, for its release) */
    float keyVel[NKEYS];
    int nKeys = 0;
    float lastPitch = 60.0f;
    bool anyHeld = false;
    /* the LFO (one for all) */
    float lfo1Ph = 0.0f, lfo1Sh = 0.0f, lfo1Out = 0.0f;
    double lfoZero = 0.0;                        /* (synced: where the first key put its start) */
    /* the clock */
    double pos = 0.0;
    float bpmCur = 120.0f;
    long stepIdx = -1;
    bool stepHigh = false;
    /* the arp */
    int8_t arpNotes[NKEYS];
    float arpVel[NKEYS];
    int arpN = 0, arpI = -1, arpDir = 1, arpRep = 0, arpPlaying = -1;
    bool arpLatched = false;
    /* the sequencer */
    bool playing = false, rec = false;
    int pStep = -1, recStep = 0, recHeld = 0, seqTrans = 0;
    bool recFresh = true;
    uint8_t sounding[SEQ_NOTES] = {};
    /* the output */
    float lastOut = 0.0f, meterLvl = 0.0f;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcK = 0.999f;
    float warmL = 0, warmR = 0, warmK = 0.01f;   /* the output stage's low warmth */
    float hfL = 0, hfR = 0, hfE = 0, hfK = 0.5f; /* the output's guard against shrill highs */
    float hfLP[2][3] = {};
    float limG = 1.0f, limK = 0.001f, limA = 0.03f;            /* (the output limiter: its gain, its release) */
    int idleN = 0;                               /* (samples of silence with no voice: past a second the output stage rests) */                       /* (its lows: three one-poles at 6 kHz, so only the real highs are left) */
    int uniN = 1;
    Overdrive od;
    obfin::Finish finish;                        /* FINISH: the console at the end (EQ, an exciter that listens) */
    swtd_vcm_card_t vcm[MAXV];                   /* VCM: each voice its card */
    int vcmAmt = -1;
    ObFx fxA, fxB;

    void key(int note, float vel, bool down);
    void playNote(int key, int note, float vel);
    void stopNote(int key);
    void startVoice(Voice &v, int key, int note, float vel, float det, bool retrig);
    int findVoice(int note);
    void unisonUpdate(bool newKey, bool keyUp = false);
    int uniNote = -1;                            /* (the note the unison stack plays) */
    void releaseVoice(Voice &v);
    void chunk();
    void clockChunk();
    void arpStep();
    void arpRebuild();
    void seqStepNext();
    void voiceChunk(Voice &v, float *L, float *R);
    float lfoHz() const;
    void envGate(Env &e, int ei);
    void envChunk(Env &e, int ei, const Voice &v, float *tgt, float *k, int *mode);
    unsigned char keyCount[128] = {};   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned keyAgain[128] = {};   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyClock = 0;
};
} // namespace f5
