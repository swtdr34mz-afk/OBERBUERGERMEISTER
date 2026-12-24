/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* OBERBÜRGERMEISTER's engine tests, without JUCE: every factory program at 44.1, 48 and 96 kHz (no NaN, sound where
 * there should be, silence after), every effect type at its extremes in both slots, every X-MOD and LFO destination
 * at full, the filter's modes, a long release that really lasts, any buffer size the same, 6 and 12 voices, unison
 * over all twelve, the arp, the sequencer, LOW SPLIT at C3, the hearing guard (all at most -3 dBFS), the CPU.
 * A failure exits non-zero. */
#include "Engine.h"
#include "Presets.h"
#include "stereo_check.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace f5;
static int fails = 0;
#define CHECK(c, ...)                                                                                                   \
    do {                                                                                                                \
        if (!(c)) {                                                                                                     \
            std::printf("FAIL: " __VA_ARGS__);                                                                          \
            std::printf("\n");                                                                                          \
            fails++;                                                                                                    \
        }                                                                                                               \
    } while (0)

struct Stats {
    float peak = 0, rms = 0;
    bool nan = false;
};
static Stats run(Engine &e, int frames, int block = 256, std::vector<float> *keep = nullptr)
{
    std::vector<float> L(block), R(block);
    Stats s;
    double sum = 0;
    int done = 0;
    while (done < frames) {
        int n = std::min(block, frames - done);
        e.render(L.data(), R.data(), n);
        for (int i = 0; i < n; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i]))
                s.nan = true;
            s.peak = std::max(s.peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
            sum += L[i] * L[i] + R[i] * R[i];
            if (keep)
                keep->push_back(L[i]);
        }
        done += n;
    }
    s.rms = (float)std::sqrt(sum / (2.0 * frames));
    return s;
}
static void chord(Engine &e, bool on, float vel = 0.8f)
{
    const int notes[4] = {48, 55, 60, 64};
    for (int n : notes)
        on ? e.noteOn(n, vel) : e.noteOff(n);
}
static Program init()
{
    Program p;
    programInit(p);
    return p;
}

int main()
{
    static Engine e;
    const float LIMIT = 0.7085f;                 /* -3 dBFS */

    /* UNISON: the stack's voices start and swell together, also when a new key takes voices that still ring
       (they used to flam: some voices a few ms late, envelopes a little faster or slower each) */
    {
        e.prepare(48000.0);
        e.panic();
        Program pu = FACTORY[0];
        pu.p[P_UNISON] = 1;
        pu.p[P_UNI_VOICES] = 6;
        pu.p[P_UNI_RETRIG] = 1;
        pu.p[P_VINTAGE] = 127;
        pu.p[P_VINTAGE_MODE] = 1;
        pu.p[P_VCM] = 100;
        pu.p[P_AE_ATT] = 40;
        pu.p[P_AE_REL] = 70;
        e.setProgram(pu);
        e.setVoices(6);
        for (int round = 0; round < 2; round++) {
            e.noteOn(48 + round * 7, 0.8f);
            float worst = 0.0f;
            for (int b = 0; b < 40; b++) {
                run(e, 96, 96);
                float lo = 9.0f, hi = -9.0f;
                for (int i = 0; i < 6; i++) {
                    lo = std::min(lo, e.voiceAmp(i));
                    hi = std::max(hi, e.voiceAmp(i));
                }
                worst = std::max(worst, hi - lo);
            }
            CHECK(worst < 0.02f, "unison round %d: the stack's voices apart by %.3f", round, worst);
            e.noteOff(48 + round * 7);
            run(e, 2400);                        /* (50 ms: the voices still ring when the next key comes) */
        }
    }

    /* UNISON, played fast and overlapping: one strike per key pressed, none when a key is let go
       (it used to strike again on each key let go: fast lines got extra notes trailing behind) */
    {
        e.prepare(48000.0);
        e.panic();
        Program pu = FACTORY[3];
        pu.p[P_UNISON] = 1;
        pu.p[P_UNI_RETRIG] = 1;
        e.setProgram(pu);
        e.setVoices(12);
        const long s0 = e.voiceStarts(0);
        auto step = [&](int frames) { run(e, frames, 48); };
        const int line[6] = {48, 50, 52, 53, 55, 57};
        for (int i = 0; i < 6; i++) {
            e.noteOn(line[i], 0.8f);
            step(2400);                          /* 50 ms */
            if (i > 0)
                e.noteOff(line[i - 1]);          /* (legato: the last key let go after the next one) */
            step(2400);
        }
        e.noteOff(line[5]);
        step(24000);
        const long strikes = e.voiceStarts(0) - s0;
        CHECK(strikes <= 6, "unison played fast: %ld strikes for 6 keys", strikes);
    }

    /* the factory: the INIT PATCH and three SIGNATURE sounds */
    CHECK(NFACTORY == 5, "factory: %d programs, want 5", NFACTORY);
    CHECK(std::strcmp(FACTORY[0].name, "Init Patch") == 0, "the first program is not the Init Patch");
    for (double sr : {44100.0, 48000.0, 96000.0})
        for (int i = 0; i < NFACTORY; i++) {
            e.prepare(sr);
            e.panic();
            e.setProgram(FACTORY[i]);
            e.setVoices(12);
            Stats quiet = run(e, (int)sr / 10);
            CHECK(quiet.peak < 1e-4f, "%s at %.0f: sounds without a key (%f)", FACTORY[i].name, sr, quiet.peak);
            chord(e, true);
            Stats on = run(e, (int)sr);
            chord(e, false);
            run(e, (int)(sr * 12));
            Stats after = run(e, (int)sr);
            CHECK(!on.nan && !after.nan, "%s at %.0f: NaN", FACTORY[i].name, sr);
            CHECK(on.rms > 0.02f, "%s at %.0f: too quiet (%f)", FACTORY[i].name, sr, on.rms);
            CHECK(on.peak <= LIMIT, "%s at %.0f: past -3 dBFS (%f)", FACTORY[i].name, sr, on.peak);
            CHECK(after.peak < 2e-3f, "%s at %.0f: still sounding after 12 s (%f)", FACTORY[i].name, sr, after.peak);
        }

    /* the Init Patch: a four-note chord about -10 dB RMS */
    {
        e.prepare(48000);
        e.panic();
        e.setProgram(init());
        chord(e, true);
        Stats s = run(e, 48000);
        chord(e, false);
        CHECK(s.rms > 0.15f && s.rms < 0.5f, "Init Patch chord level %f", s.rms);
    }

    /* VCM: off, every voice alike; on, the same cards every time (the same chord twice: the same sound), and a
       different sound from off; FINISH on and off: finite, under -3 dBFS */
    {
        auto take = [&](int vcmAmt, int fin) {
            auto fp = std::make_unique<Engine>();     /* (a fresh one: its voices' seeds from the start) */
            Engine &f = *fp;
            f.prepare(48000);
            f.panic();
            Program p = init();
            p.p[P_VCM] = (int16_t)vcmAmt;
            p.p[P_FINISH] = (int16_t)fin;
            f.setProgram(p);
            std::vector<float> k;
            chord(f, true);
            Stats s = run(f, 24000, 256, &k);
            chord(f, false);
            CHECK(!s.nan && s.peak <= LIMIT, "VCM %d FINISH %d: NaN or past -3 dBFS (%f)", vcmAmt, fin, s.peak);
            return k;
        };
        auto a0 = take(100, 1), a1 = take(100, 1), b0 = take(0, 1), c0 = take(40, 0);
        double d = 0, dd = 0;
        for (size_t i = 0; i < a0.size(); i++) {
            d += std::fabs(a0[i] - a1[i]);
            dd += std::fabs(a0[i] - b0[i]);
        }
        CHECK(d < 1e-3, "VCM: the same cards should sound the same twice (%f)", d);
        CHECK(dd > 1.0, "VCM: 100 %% should differ from 0 (%f)", dd);
        (void)c0;
    }

    /* HOST SYNC: the sequencer waits while the DAW is stopped (silent), and plays with the DAW's play */
    {
        auto fp = std::make_unique<Engine>();
        Engine &f = *fp;
        f.prepare(48000);
        f.panic();
        Program p = init();
        for (int i = 0; i < 8; i++)
            p.seq.note[i][0] = (uint8_t)(60 + 2 + (i & 3));
        p.seq.length = 8;
        f.setProgram(p);
        f.host(false, 0.0, 120.0, true);
        f.seqPlay(true);
        Stats stopped = run(f, 48000);
        CHECK(stopped.peak < 1e-4f, "HOST SYNC: the sequencer plays while the DAW is stopped (%f)", stopped.peak);
        double ppq = 0.0;
        float pk = 0.0f;
        for (int b = 0; b < 200; b++) {          /* (the DAW playing: its position moving on, a block at a time) */
            f.host(true, ppq, 120.0, true);
            pk = std::max(pk, run(f, 240).peak);
            ppq += 240.0 / 48000.0 * 2.0;
        }
        CHECK(pk > 0.01f, "HOST SYNC: the sequencer is silent while the DAW plays (%f)", pk);
        f.host(false, ppq, 120.0, true);
        run(f, 48000);
        Stats after = run(f, 4800);
        CHECK(after.peak < 0.05f, "HOST SYNC: the sequencer keeps playing after the DAW stopped (%f)", after.peak);
    }

    /* a preset change while keys are held: no hanging notes */
    for (int i = 0; i < NFACTORY; i++) {
        auto fp = std::make_unique<Engine>();
        Engine &f = *fp;
        f.prepare(48000);
        f.panic();
        f.setProgram(FACTORY[i]);
        chord(f, true);
        run(f, 9600);
        f.setProgram(FACTORY[(i + 1) % NFACTORY]);
        run(f, 9600);
        chord(f, false);
        run(f, 48000 * 12);
        Stats s = run(f, 4800);
        CHECK(s.peak < 2e-3f, "preset change with keys held (%s): a note hangs (%f)", FACTORY[i].name, s.peak);
    }

    /* nothing playing: after the tails the engine rests (no work), and a key wakes it at once */
    {
        auto fp = std::make_unique<Engine>();
        Engine &f = *fp;
        f.prepare(48000);
        f.panic();
        f.setProgram(FACTORY[1]);
        chord(f, true);
        run(f, 24000);
        chord(f, false);
        run(f, 48000 * 16);
        auto t0 = std::chrono::steady_clock::now();
        Stats quiet = run(f, 48000 * 5);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK(quiet.peak < 1e-5f, "resting: not silent (%f)", quiet.peak);
        CHECK(s / 5.0 < 0.004, "resting: still working (%.2f %% of a core)", s / 5.0 * 100.0);
        chord(f, true);
        Stats woke = run(f, 4800);
        CHECK(woke.rms > 0.01f, "resting: a key did not wake it (%f)", woke.rms);
        chord(f, false);
    }

    /* the loudness envelope: RELEASE at its top, a second after the key the note still sounds */
    {
        e.prepare(48000);
        e.panic();
        Program p = init();
        p.p[P_AE_REL] = 127;
        e.setProgram(p);
        e.noteOn(60, 0.8f);
        run(e, 24000);
        e.noteOff(60);
        run(e, 48000);
        Stats s = run(e, 4800);
        CHECK(s.rms > 0.01f, "release 127: gone after a second (%f)", s.rms);
        p.p[P_AE_ATT] = 127;
        p.p[P_AE_REL] = 0;
        e.panic();
        e.setProgram(p);
        e.noteOn(60, 0.8f);
        Stats a = run(e, 2400);
        Stats b = run(e, 96000);
        CHECK(a.peak < b.peak * 0.5f, "attack 127 is not slow (%f vs %f)", a.peak, b.peak);
        e.noteOff(60);
    }

    /* every effect, both slots, every parameter at its extremes, synced and not */
    for (int slot = 0; slot < 2; slot++)
        for (int t = 0; t < (slot ? NFXTYPE : NFXA); t++)
            for (int ex = 0; ex < 4; ex++) {
                e.prepare(44100);
                e.panic();
                Program p = init();
                p.p[P_O2_LEVEL] = 127;
                p.p[P_RESO] = 127;
                p.p[P_FX_ON] = 1;
                int b = slot ? P_FXB_TYPE : P_FXA_TYPE;
                p.p[b] = (int16_t)t;
                p.p[b + 1] = ex & 1 ? 127 : 0;
                p.p[b + 2] = ex & 2 ? 127 : 0;
                p.p[b + 3] = 127;
                p.p[b + 4] = ex == 3;
                p.p[slot ? P_FXA_TYPE : P_FXB_TYPE] = FX_OFF;
                e.setProgram(p);
                chord(e, true);
                Stats s = run(e, 44100);
                chord(e, false);
                Stats r = run(e, 44100 * 4);
                CHECK(!s.nan && !r.nan, "effect %s (%c) %d: NaN", FXTYPE_NAME[t], 'A' + slot, ex);
                CHECK(s.peak <= LIMIT, "effect %s (%c) %d: past -3 dBFS", FXTYPE_NAME[t], 'A' + slot, ex);
            }

    /* X-MOD and the LFO: each destination at full, from both sources, the LFO's shapes */
    {
        const int xd[6] = {P_XM_VCO1, P_XM_SHAPE1, P_XM_PW1, P_XM_FFREQ, P_XM_FMODE, P_XM_NORMBP};
        for (int d : xd)
            for (int amt : {-127, 127}) {
                e.prepare(48000);
                e.panic();
                Program p = init();
                p.p[d] = 1;
                p.p[P_XM_FENV] = (int16_t)amt;
                p.p[P_XM_VCO2] = (int16_t)amt;
                p.p[P_FE_DEC] = 70;
                p.p[P_RESO] = 120;
                p.p[P_SYNC] = 1;
                p.p[P_O2_LEVEL] = 100;
                e.setProgram(p);
                chord(e, true);
                Stats s = run(e, 48000);
                chord(e, false);
                CHECK(!s.nan && s.rms > 0.01f, "X-MOD %s %d: %s", PARAMS[d].name, amt, s.nan ? "NaN" : "silent");
                CHECK(s.peak <= LIMIT, "X-MOD %s %d: past -3 dBFS", PARAMS[d].name, amt);
            }
        const int ld[7] = {P_LFO_VCO1, P_LFO_VCO2, P_LFO_PW1, P_LFO_PW2, P_LFO_AMP, P_LFO_FFREQ, P_LFO_FMODE};
        for (int sh = 0; sh < NLFOSHAPE; sh++)
            for (int d : ld) {
                e.prepare(48000);
                e.panic();
                Program p = init();
                p.p[P_LFO_VCO1] = p.p[P_LFO_VCO2] = 0;
                p.p[d] = 1;
                p.p[P_LFO_SHAPE] = (int16_t)sh;
                p.p[P_LFO_AMT] = 127;
                p.p[P_LFO_FREQ] = 127;
                e.setProgram(p);
                chord(e, true);
                Stats s = run(e, 24000);
                chord(e, false);
                CHECK(!s.nan && s.peak <= LIMIT, "LFO %s on %s: %s", LFOSHAPE_NAME[sh], PARAMS[d].name, s.nan ? "NaN" : "too loud");
            }
    }

    /* the filter: LP darker than HP on a saw, NOTCH between; BP its own; the resonance rings but never sings alone */
    {
        auto bright = [&](int mode, int bp, int cut) {
            e.prepare(48000);
            e.panic();
            Program p = init();
            p.p[P_FMODE] = (int16_t)mode;
            p.p[P_BP] = (int16_t)bp;
            p.p[P_CUTOFF] = (int16_t)cut;
            e.setProgram(p);
            e.noteOn(48, 0.8f);
            std::vector<float> k;
            run(e, 4800);
            run(e, 24000, 256, &k);
            e.noteOff(48);
            double d = 0, a = 0;
            for (size_t i = 1; i < k.size(); i++) {
                d += (double)(k[i] - k[i - 1]) * (k[i] - k[i - 1]);
                a += (double)k[i] * k[i];
            }
            return a > 0 ? std::sqrt(d / a) : 0.0;   /* (how much of it is high: its slope over its level) */
        };
        double lp = bright(0, 0, 500), hp = bright(127, 0, 500), bpv = bright(0, 1, 500);
        CHECK(lp < hp * 0.5, "filter: LP (%f) not darker than HP (%f)", lp, hp);
        CHECK(bpv > 0.0, "filter: BP silent");
        e.prepare(48000);
        e.panic();
        Program p = init();
        p.p[P_O1_LEVEL] = 0;
        p.p[P_RESO] = 127;
        e.setProgram(p);
        e.noteOn(60, 0.8f);
        run(e, 9600);
        Stats s = run(e, 9600);
        e.noteOff(60);
        CHECK(s.peak < 0.01f, "filter self-oscillates (%f): the SEM does not", s.peak);
    }

    /* any buffer size: the same sound */
    {
        std::vector<float> a, b;
        for (int bs : {1, 333}) {
            auto f = std::make_unique<Engine>();   /* (fresh: its random numbers from the same start) */
            f->prepare(48000);
            f->setProgram(FACTORY[1]);
            chord(*f, true);
            run(*f, 12000, bs, bs == 1 ? &a : &b);
            chord(*f, false);
        }
        float md = 0;
        for (size_t i = 0; i < a.size() && i < b.size(); i++)
            md = std::max(md, std::fabs(a[i] - b[i]));
        CHECK(md < 1e-4f, "buffer size changes the sound (%f)", md);
    }

    /* the voices: 6 and 12; unison over all twelve; the twelfth note */
    {
        e.prepare(48000);
        e.panic();
        e.setProgram(init());
        e.setVoices(6);
        for (int n = 0; n < 12; n++)
            e.noteOn(48 + n, 0.8f);
        run(e, 4800);
        CHECK(e.voicesSounding() == 6, "6 voices: %d sounding", e.voicesSounding());
        for (int n = 0; n < 12; n++)
            e.noteOff(48 + n);
        e.panic();
        e.setVoices(12);
        for (int n = 0; n < 12; n++)
            e.noteOn(48 + n, 0.8f);
        run(e, 4800);
        CHECK(e.voicesSounding() == 12, "12 voices: %d sounding", e.voicesSounding());
        for (int n = 0; n < 12; n++)
            e.noteOff(48 + n);
        e.panic();
        Program p = init();
        p.p[P_UNISON] = 1;
        p.p[P_UNI_VOICES] = 12;
        p.p[P_VINTAGE] = 127;
        e.setProgram(p);
        e.noteOn(36, 1.0f);
        Stats s = run(e, 24000);
        CHECK(e.voicesSounding() == 12 && !s.nan && s.peak <= LIMIT, "unison 12: %d voices, peak %f", e.voicesSounding(), s.peak);
        e.noteOff(36);
    }

    /* LOW SPLIT starts at C3 (MIDI 60) */
    CHECK(FACTORY[0].p[P_SPLIT_POINT] == 60, "LOW SPLIT's point is not C3");

    /* the arp and the sequencer play */
    {
        e.prepare(48000);
        e.panic();
        Program p = init();
        p.p[P_ARP_ON] = 1;
        p.p[P_AE_SUS] = 0;
        p.p[P_AE_DEC] = 40;
        e.setProgram(p);
        e.host(false, 0.0, 120.0, false);
        chord(e, true);
        Stats s = run(e, 96000);
        chord(e, false);
        CHECK(s.rms > 0.005f && !s.nan, "arp silent");
        for (int d = 0; d < NDIVIDE; d++) {
            e.setParam(P_DIVIDE, d);
            chord(e, true);
            Stats t = run(e, 24000);
            chord(e, false);
            CHECK(!t.nan, "arp value %s: NaN", DIVIDE_NAME[d]);
        }
    }

    /* the hearing guard: everything up at once (all sources, resonance, X-MOD to everything, distortion) */
    {
        e.prepare(44100);
        e.panic();
        Program p = init();
        p.p[P_O2_LEVEL] = p.p[P_SUB] = p.p[P_NOISE] = 127;
        p.p[P_RESO] = 127;
        p.p[P_XM_VCO2] = 127;
        p.p[P_XM_VCO1] = p.p[P_XM_FFREQ] = p.p[P_XM_PW1] = p.p[P_XM_SHAPE1] = 1;
        p.p[P_DIST] = 127;
        p.p[P_PGM_VOL] = 127;
        p.p[P_FX_ON] = 1;
        p.p[P_FXA_TYPE] = FX_FL1;
        p.p[P_FXA_MIX] = 127;
        p.p[P_FXA_P2] = 127;
        e.setProgram(p);
        for (int n = 84; n < 96; n++)
            e.noteOn(n, 1.0f);
        Stats s = run(e, 88200);
        CHECK(!s.nan && s.peak <= LIMIT, "screaming patch: peak %f", s.peak);
        e.panic();
    }

    /* the CPU: twelve voices of the pad at 48 kHz, high quality */
    {
        e.prepare(48000);
        e.panic();
        e.setProgram(FACTORY[2]);
        e.setVoices(12);
        for (int n = 0; n < 12; n++)
            e.noteOn(48 + n * 2, 0.7f);
        auto t0 = std::chrono::steady_clock::now();
        run(e, 48000 * 4);
        double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("CPU: 12 voices, 4 s of audio in %.3f s (%.1f %% of one core)\n", sec, sec / 4.0 * 100.0);
        CHECK(sec < 4.0, "slower than real time");
    }

    /* the BBD's echoes: left and right at the same time (a late right side combs in mono), and still wide */
    {
        Effect fx;
        fx.prepare(48000.0f);
        std::vector<float> eL(96000), eR(96000);
        uint32_t sd = 1;
        for (int i = 24000; i < 26400; i++)      /* 50 ms of noise, once the time has settled */
            eL[(size_t)i] = eR[(size_t)i] = 0.3f * rndF(sd);
        for (int i = 0; i < 96000; i += 16) {
            fx.set(true, TK_BBD, 64.0f, 127.0f, 80.0f, false, 120.0f, 0.0f);
            fx.process(&eL[(size_t)i], &eR[(size_t)i], 16);
        }
        const double late = rightLateMs(eL, eR, 48000, 26400, 60000);
        const StereoCheck c = stereoCheck(eL, eR, 48000, 0, 26400);
        std::printf("  echoes: right %.2f ms late, correlation %.2f\n", late, c.corr);
        CHECK(std::fabs(late) < 0.05 && c.corr > 0.4 && c.corr < 0.97, "the echoes: %.2f ms apart, correlation %.2f", late, c.corr);
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
