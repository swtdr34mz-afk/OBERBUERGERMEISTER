/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* An effect slot as the OB-6's (Operation Manual, "Effects"): a TYPE, MIX (dry .. wet), PARAMETER 1 and 2, CLK SYNC.
 * Slot A has the delays, chorus, flangers, phasers and the ring modulator; slot B those and the four reverbs. Built on
 * Fx.h's machines:
 *   bbd / ddL      the BBD and the digital ping-pong delay (time, feedback); synced: the OB-6's 2d .. 16d, 1 s at most
 *   CHO            the bucket-brigade chorus (rate, depth)
 *   FL1 / FL2      the flanger with a high feedback / with none (the tape flange)
 *   PH1 / PH2 / PH3 six stages: high, lower, and the original's middle resonance
 *   Rin            the ring modulator: a fixed frequency, or (parameter 2 on) a ratio to the lowest key
 *   HAL / rOO / PLA / SPr  the plate tank set as a hall, a room, a plate and a spring (a dispersive chirp before it,
 *                  parameter 2 its tone)
 * The MIX knob crossfades the dry signal and the effect's, the same for every type. */
#pragma once
#include "Fx.h"

namespace f5
{
class ObFx
{
public:
    void prepare(float sampleRate)
    {
        sr = sampleRate;
        fx.prepare(sampleRate);
        plate.prepare(sampleRate);
        clear();
    }
    void clear()
    {
        fx.clear();
        plate.clear();
        for (auto &c : chirp)
            for (float &s : c)
                s = 0.0f;
        sMix = tMix;
    }
    static bool isReverb(int t) { return t >= FX_HAL; }
    /* each block: all on, the type, MIX, the two parameters (0..127), sync, the tempo, the lowest key's Hz */
    void set(bool allOn, int t, float mix, float p1, float p2, bool sync, float bpm, float trackHz)
    {
        type = t < 0 ? 0 : t >= NFXTYPE ? NFXTYPE - 1 : t;
        bool on = allOn && type != FX_OFF;
        tMix = clampf(mix, 0.0f, 127.0f) / 127.0f;
        bool rv = isReverb(type);
        /* the machine under the type */
        int ft = TK_CHORUS;
        float tm = p1, mx = 127.0f, misc = 0.0f;
        switch (type) {
        case FX_BBD: ft = TK_BBD; misc = p2; mx = 127.0f; break;
        case FX_DDL: ft = TK_DELAY; misc = p2; mx = 127.0f; break;
        case FX_CHO: ft = TK_CHORUS; mx = p2; misc = 95.0f; break;
        case FX_FL1: ft = TK_FLANGER; mx = p2; misc = 112.0f; break;
        case FX_FL2: ft = TK_FLANGER; mx = p2; misc = 0.0f; break;
        case FX_PH1: ft = TK_PHASER; mx = p2; misc = 118.0f; break;
        case FX_PH2: ft = TK_PHASER; mx = p2; misc = 52.0f; break;
        case FX_PH3: ft = TK_PHASER; mx = p2; misc = 84.0f; break;
        case FX_RIN: ft = TK_RINGMOD; mx = 127.0f; misc = p2 >= 64.0f ? 127.0f : 0.0f; break;
        default: break;
        }
        /* the delays synced: the OB-6's six note values onto Fx.h's eleven (2d 1/2 Dot, 4d 1/4 Dot, 4t 1/4 T, 8d 1/8 Dot,
           8t 1/8 T, 16d 1/16 Dot) */
        if (sync && (type == FX_BBD || type == FX_DDL)) {
            static const int MAP[6] = {1, 3, 5, 6, 8, 9};
            int k = (int)clampf(p1 * 6.0f / 128.0f, 0.0f, 5.0f);
            tm = ((float)MAP[k] + 0.5f) * 128.0f / 11.0f;
        }
        fx.set(on && !rv, ft, tm, mx, misc, sync, bpm, trackHz);
        /* the reverbs: MIX, DAMPING, PRE-DELAY (the early reflections), DECAY, TONE */
        float dmp = 40.0f, pre = 10.0f + p2 * 0.6f, dec = p1, tone = 0.0f;
        switch (type) {
        case FX_HAL: dmp = 34.0f; dec = 40.0f + p1 * 0.68f; pre = 18.0f + p2 * 0.7f; break;
        case FX_ROO: dmp = 66.0f; dec = 8.0f + p1 * 0.55f; pre = 2.0f + p2 * 0.35f; tone = 6.0f; break;
        case FX_PLA: dmp = 18.0f; dec = 24.0f + p1 * 0.72f; pre = 1.0f + p2 * 0.3f; tone = 10.0f; break;
        case FX_SPR: dmp = 58.0f; dec = 12.0f + p1 * 0.6f; pre = 0.0f; tone = (p2 - 64.0f) * 0.9f; break;
        default: break;
        }
        plate.set(on && rv, 127.0f, dmp, pre, dec, tone);
        spring = type == FX_SPR;
    }
    void process(float *L, float *R, int n)
    {
        const float kp = 1.0f - std::exp(-1.0f / (0.02f * sr));
        float wl[256], wr[256];
        int done = 0;
        while (done < n) {
            int m = n - done < 256 ? n - done : 256;
            float *l = L + done, *r = R + done;
            std::memcpy(wl, l, sizeof(float) * (size_t)m);
            std::memcpy(wr, r, sizeof(float) * (size_t)m);
            if (spring)                              /* the spring's chirp: a chain of first-order allpasses */
                for (int i = 0; i < m; i++) {
                    float x0 = wl[i], x1 = wr[i];
                    for (int k = 0; k < 8; k++) {
                        float y0 = -0.62f * x0 + chirp[0][k], y1 = -0.62f * x1 + chirp[1][k];
                        chirp[0][k] = x0 + 0.62f * y0;
                        chirp[1][k] = x1 + 0.62f * y1;
                        x0 = y0;
                        x1 = y1;
                    }
                    wl[i] = x0;
                    wr[i] = x1;
                }
            fx.process(wl, wr, m);
            plate.process(wl, wr, m);
            for (int i = 0; i < m; i++) {
                sMix += (tMix - sMix) * kp;
                float d = minf(1.0f, 2.0f * (1.0f - sMix)), w = minf(1.0f, 2.0f * sMix);
                l[i] = l[i] * d + wl[i] * w;
                r[i] = r[i] * d + wr[i] * w;
            }
            done += m;
        }
        for (auto &c : chirp)
            for (float &s : c)
                s = flushDn(s);
    }


private:
    Effect fx;
    Plate plate;
    float sr = 44100.0f, tMix = 0.0f, sMix = 0.0f;
    int type = FX_OFF;
    bool spring = false;
    float chirp[2][8] = {};
};
} // namespace f5
