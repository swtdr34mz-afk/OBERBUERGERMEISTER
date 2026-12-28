/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER; the engine's frame from F1VE) */
#include "Engine.h"
#include "EnvReach.h"
#include <algorithm>
#include <vector>

namespace f5
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* PROPHET 67's: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the
     * band-limited step) and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
/* each unison voice's place in the detune */
const float U_DET[MAXV] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.9f, 0.9f, -0.1f};
/* VOICE SPREAD: each voice's own value (-1..1), every other voice the other side */
const float SPREAD[MAXV] = {-1.0f, 1.0f, -0.6f, 0.6f, -0.2f, 0.2f, -0.8f, 0.8f, -0.4f, 0.4f, -0.1f, 0.1f};
/* a synced LFO's cycle in beats (LFOSYNC_NAME's order) */
const float LFO_BEATS[16] = {16, 8, 4, 3, 2, 1.5f, 4.0f / 3.0f, 1, 0.75f, 2.0f / 3.0f, 0.5f, 0.375f, 1.0f / 3.0f,
                             0.25f, 1.0f / 6.0f, 0.125f};
const float DIV_SPB[NDIVIDE] = {0.5f, 1, 2, 4.0f / 3.0f, 2, 3, 4, 4, 6, 8};   /* steps a beat (the arp's VALUE) */
const bool DIV_SWING[NDIVIDE] = {false, false, false, false, true, false, false, true, false, false};

enum { K_ARP = 1000, K_UNI = 2000, K_SEQ = 3000 };
constexpr float VOICE_GAIN = 0.16f;           /* a voice's level: leaves room so a five-note chord passes the output clean (the limiter only rides it) */

/* the times as the Take 5 takes them: each stage's knob (0..127) to its time constant, from a table measured against
   a Take 5 with C0PYC4T (EnvCal.h: log2 seconds at 13 knob positions, a curve between them) */
#include "EnvCal.h"
inline float envCalSec(int stage, float v)
{
    float x = (v < 0.0f ? 0.0f : v > 127.0f ? 127.0f : v) * (12.0f / 127.0f);
    int i = (int)x;
    if (i > 11) i = 11;
    float f = x - (float)i;
    return std::exp2(ENV_CAL[stage][i] + (ENV_CAL[stage][i + 1] - ENV_CAL[stage][i]) * f);
}
inline float glideSec(float v) { return 0.0005f * std::exp2(v * (14.3f / 127.0f)); }                    /* .. 10 s */
inline float lfoShape(int sh, float ph, float held)
{
    switch (sh) {
    case LS_SINE: return sinTurn(ph);                                                               /* bipolar */
    case LS_SAW: return ph;                                                                         /* the rest 0..1 */
    case LS_REVSAW: return 1.0f - ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : 0.0f;
    default: return held;
    }
}
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    { Program p; programInit(p); prog = p; };
    tab = blepTables();
    uint32_t s = 0x51F15EEDu;
    for (int i = 0; i < MAXV; i++) {
        V[i].seed = 0x1234567u + 7919u * (uint32_t)i;
        V[i].spread = SPREAD[i];
        V[i].idx = i;
        for (float &t : V[i].vt)                 /* VINTAGE: each voice's own, for good */
            t = rndF(s);
    }
    std::memset(splitMap, 0xFF, sizeof splitMap);
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    for (auto &v : V) {
        uint32_t s = v.seed;
        float sp = v.spread, vt[5];
        int ix = v.idx;
        std::memcpy(vt, v.vt, sizeof vt);
        v = Voice();
        v.seed = s;
        v.spread = sp;
        v.idx = ix;
        std::memcpy(v.vt, vt, sizeof vt);
    }
    od.prepare(sr);
    fxA.prepare(sr);
    fxB.prepare(sr);
    finish.prepare(sr);
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    warmK = 1.0f - std::exp(-2.0f * PI * 120.0f / sr);
    hfK = 1.0f - std::exp(-2.0f * PI * 6000.0f / sr);
    limK = 1.0f - std::exp(-1.0f / (0.15f * sr));
    limA = 1.0f - std::exp(-1.0f / (0.0008f * sr));
    limG = 1.0f;
    std::memset(hfLP, 0, sizeof hfLP);
    hfL = hfR = hfE = 0.0f;
    warmL = warmR = 0.0f;
    dcL = dcR = dcxL = dcxR = 0.0f;
    for (float &c : ctl)
        c = 0.0f;
    gpos = CH;
}

void Engine::setProgram(const Program &p)
{
    if (playing)
        seqPlay(false);                          /* (a new program: the sequencer stops; PLAY starts it) */
    prog = p;
    prog.p[P_SEQ_PLAY] = 0;
    rec = false;
    seqTrans = 0;
}
void Engine::setParam(int p, float v)
{
    if (p < 0 || p >= NPARAM)
        return;
    const float old = prog.p[p];
    prog.set(p, clampf(v, (float)PARAMS[p].lo, (float)PARAMS[p].hi));
    if (p == P_UNISON && old != prog.p[p])
        allOff();
}
void Engine::setVoices(int n)
{
    n = n <= 6 ? 6 : 12;
    if (n == nVoices)
        return;
    nVoices = n;
    for (int i = n; i < MAXV; i++)
        if (V[i].e[1].st != ES_IDLE || V[i].e[2].st != ES_IDLE) {
            V[i].pend = false;
            V[i].gate = V[i].sus = false;
            if (V[i].fade >= 1.0f)
                V[i].fade = 0.9999f;
        }
}

/* ------------------------------------------------------------------- notes --- */
void Engine::noteOn(int note, float vel)
{
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] > 0)
        keyAgain[note] = keyClock;
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] < 255)
        keyCount[note]++;
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    int n = note;
    if (note < P[P_SPLIT_POINT])                  /* LOW SPLIT: under the split point an octave or two down */
        n -= P[P_SPLIT_2] ? 24 : P[P_SPLIT_1] ? 12 : 0;
    n = n < 0 ? 0 : n;
    splitMap[note] = (int8_t)n;
    key(n, vel, true);
}
void Engine::noteOff(int note)
{
    /* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off):
       the key counted twice, the old note-off does not cut the new note */
    if (note >= 0 && note < 128) {
        if (keyCount[note] > 1 && keyClock - keyAgain[note] < 1024) {
            keyCount[note]--;
            return;
        }
        keyCount[note] = 0;
    }
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    int n = splitMap[note] >= 0 ? splitMap[note] : note;
    splitMap[note] = -1;
    key(n, 0.0f, false);
}

void Engine::key(int note, float vel, bool down)
{
    int at = -1;
    for (int i = 0; i < nKeys; i++)
        if (keys[i] == note)
            at = i;
    if (down) {
        if (at >= 0)
            return;
        bool wasHeld = nKeys > 0;
        if (playing && rec) {                    /* RECORD held while it plays: a key transposes (middle C as recorded) */
            seqTrans = note - 60;
            return;
        }
        if (nKeys < NKEYS) {
            keys[nKeys] = (int8_t)note;
            keyVel[nKeys++] = vel;
        }
        /* the LFO synced: its cycle from the start with the first key (as the OB-6's) */
        if (P[P_LFO_SYNC] && !wasHeld) {
            lfoZero = pos;
            lfo1Ph = 0.0f;
        }
        /* RECORD: into the sequence (and heard) */
        if (rec) {
            SeqData &s = prog.seq;
            if (recFresh) {
                for (int k = 0; k < SEQ_NOTES; k++)
                    s.note[recStep][k] = PN_REST;
                recFresh = false;
            }
            for (int k = 0; k < SEQ_NOTES; k++)
                if (s.note[recStep][k] == PN_REST) {
                    s.note[recStep][k] = (uint8_t)(note + 2);
                    s.vel[recStep][k] = (uint8_t)clampf(vel * 127.0f, 1.0f, 127.0f);
                    break;
                }
            recHeld++;
        }
        if (P[P_ARP_ON] && !playing) {
            if (P[P_ARP_RELATCH] && holdOn && !wasHeld)
                arpLatched = false;              /* a new chord: the old one goes */
            if (arpLatched && !wasHeld && !holdOn)
                arpLatched = false;
            arpRebuild();
            if (arpI < 0 && !(hostSync && hostPlaying)) {   /* the first note: at once, the clock from here */
                pos = 0.0;
                stepIdx = 0;
                stepHigh = true;
                arpStep();
            }
            return;
        }
        anyHeld = wasHeld;                       /* (glide's A modes: legato or not) */
        if (P[P_UNISON])
            unisonUpdate(!wasHeld);
        else
            playNote(note, note, vel);
    } else {
        if (at < 0)
            return;
        for (int i = at; i < nKeys - 1; i++) {
            keys[i] = keys[i + 1];
            keyVel[i] = keyVel[i + 1];
        }
        nKeys--;
        if (rec && recHeld > 0 && --recHeld == 0) {
            SeqData &s = prog.seq;
            recStep = (recStep + 1) % SEQ_STEPS;
            s.length = (uint8_t)std::max<int>(s.length, recStep == 0 ? SEQ_STEPS : recStep);
            recFresh = true;
        }
        if (P[P_ARP_ON] && !playing) {
            stopNote(note);                     /* (a voice the key started before the program switched the arp on) */
            if (nKeys == 0)
                stopNote(K_UNI);                /* (and the unison voices from before: with the arp on, its own notes play unison) */
            if (holdOn || susOn) {
                arpLatched = true;
                return;
            }
            arpRebuild();
            return;
        }
        if (P[P_UNISON]) {
            unisonUpdate(false, true);
            stopNote(note);                     /* (a voice the key started before the program switched unison on) */
        } else {
            stopNote(note);
            if (nKeys == 0) {                   /* the last key up: the unison's and the arp's voices of the program before */
                stopNote(K_UNI);
                if (!playing)
                    stopNote(K_ARP);
            }
        }
    }
}

void Engine::playNote(int k, int note, float vel)
{
    /* the arp's and the sequencer's notes with UNISON on: each a stack of its own */
    int n = 1;
    float det = 0.0f;
    if (P[P_UNISON] && k >= K_ARP) {
        n = std::max(1, std::min<int>(P[P_UNI_VOICES], nVoices));
        det = 2.0f + (float)P[P_VINTAGE] * 0.26f;
        uniN = n;
    }
    for (int j = 0; j < n; j++) {
        int i = findVoice(note);
        if (i < 0)
            return;
        startVoice(V[i], k, note, vel, n > 1 ? U_DET[j] * det : 0.0f, true);
    }
}

void Engine::stopNote(int k)
{
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        if (v.pend && v.pkey == k) {
            v.pend = false;                      /* (the note it was taken for, let go before it began) */
            continue;
        }
        if (v.key == k && v.gate) {
            if (susOn || holdOn)
                v.sus = true;
            else
                releaseVoice(v);
            v.gate = false;
        }
    }
}

int Engine::findVoice(int note)
{
    /* a free one (the one that last played this note, else the longest silent), else the oldest let go, else the
     * oldest */
    int best = -1;
    uint32_t bestAge = 0xFFFFFFFFu;
    for (int i = 0; i < nVoices; i++) {
        Voice &v = V[i];
        bool idle = v.e[1].st == ES_IDLE && v.e[2].st == ES_IDLE && !v.pend && !v.gate;
        if (idle && v.note == note && v.used)
            return i;
        if (idle && v.age < bestAge) {
            best = i;
            bestAge = v.age;
        }
    }
    if (best >= 0)
        return best;
    for (int pass = 0; pass < 2 && best < 0; pass++) {
        bestAge = 0xFFFFFFFFu;
        for (int i = 0; i < nVoices; i++) {
            Voice &v = V[i];
            if (pass == 0 && (v.gate || v.sus))
                continue;
            if (v.age < bestAge) {
                best = i;
                bestAge = v.age;
            }
        }
    }
    return best;
}

void Engine::envGate(Env &e, int ei)
{
    if (ei == 2) {
        e.dly = 0.0f;
        e.st = ES_ATT;
        return;
    }
    e.dly = 0.0f;
    e.st = ES_ATT;
}

void Engine::startVoice(Voice &v, int k, int note, float vel, float det, bool retrig)
{
    v.kSh1 = v.kSh2 = -1.0f;
    bool busy = (v.e[1].st != ES_IDLE || v.e[2].st != ES_IDLE) && v.key >= 0;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const bool own = mpe && noteCh >= 2;
        v.ch = noteCh;
        v.mbend = own ? chBend[noteCh] : 0.0f;
        v.mpress = own ? chPress[noteCh] : 0.0f;
        v.mslide = own ? chSlide[noteCh] : 0.0f;
    }
    float lvl = maxf(v.e[1].v, v.e[2].v);
    if (busy && v.key != k && retrig && lvl > 0.001f && v.note != note) {
        /* taken while it sounds: out in 4.5 ms, then this note */
        v.pend = true;
        v.pnote = note;
        v.pkey = k;
        v.pvel = vel;
        v.pdet = det;
        if (v.fade >= 1.0f)
            v.fade = 0.9999f;
        v.gate = false;
        v.age = ++ageN;
        return;
    }
    bool fresh = v.e[1].st == ES_IDLE && v.e[2].st == ES_IDLE;
    float from = v.used ? v.p1 : lastPitch;      /* (polyphonic glide: each voice from where it was) */
    float from2 = v.used ? v.p2 : lastPitch;
    v.key = k;
    v.note = note;
    v.vel = vel;
    v.uniDet = det;
    v.gate = true;
    v.sus = false;
    v.age = ++ageN;
    v.fade = 1.0f;
    v.pend = false;
    v.rnd = rndF(v.seed);
    v.starts++;
    /* glide */
    int gm = P[P_GLIDE_MODE];
    bool legatoOnly = gm == GM_RATE_A || gm == GM_TIME_A;
    bool glideOn = P[P_GLIDE] && P[P_GLIDE_RATE] > 0 && (!legatoOnly || anyHeld);
    v.t1 = v.t2 = (float)note;
    if (glideOn) {
        bool timeMode = gm >= GM_TIME;
        float r1 = (float)P[P_GLIDE_RATE], r2 = r1;
        float T1 = glideSec(r1), T2 = glideSec(r2);
        v.p1 = r1 > 0.0f ? from : (float)note;
        v.p2 = r2 > 0.0f ? from2 : (float)note;
        v.gr1 = r1 > 0.0f ? (timeMode ? maxf(std::fabs((float)note - from), 0.01f) / T1 : 12.0f / T1) : 0.0f;
        v.gr2 = r2 > 0.0f ? (timeMode ? maxf(std::fabs((float)note - from2), 0.01f) / T2 : 12.0f / T2) : 0.0f;
    } else {
        v.p1 = v.p2 = (float)note;
        v.gr1 = v.gr2 = 0.0f;
    }
    v.used = true;
    lastPitch = (float)note;
    if (retrig || fresh) {
        for (int i = 0; i < 3; i++)
            envGate(v.e[i], i);
    }
    if (fresh) {
        v.smOk = false;
        v.e[0].v = v.e[1].v = v.e[2].v = 0.0f;
    }
}

void Engine::releaseVoice(Voice &v)
{
    for (auto &e : v.e)
        if (e.st != ES_IDLE)
            e.st = ES_REL;
    v.sus = false;
}

void Engine::unisonUpdate(bool newKey, bool keyUp)
{
    if (nKeys == 0) {
        stopNote(K_UNI);
        anyHeld = false;
        uniNote = -1;
        return;
    }
    /* the note with priority */
    int km = P[P_UNI_KEYMODE], pick = nKeys - 1;
    for (int i = 0; i < nKeys; i++) {
        if (km == KM_LOW && keys[i] < keys[pick])
            pick = i;
        if (km == KM_HIGH && keys[i] > keys[pick])
            pick = i;
    }
    int note = keys[pick];
    float vel = keyVel[pick];
    /* a key let go: if the stack still plays the right note, nothing happens; if it falls back to a held key, it
       moves there legato. (It used to strike again on every key let go, so fast playing left extra notes behind.) */
    if (keyUp && note == uniNote)
        return;
    bool retrig = !keyUp && (newKey || P[P_UNI_RETRIG]);
    uniNote = note;
    /* the voices: N stacked, or CHORD MEMORY's notes (doubled when there are voices for it) */
    int offs[MAXV], n = 0, want = std::min<int>(P[P_UNI_VOICES], nVoices);
    float dets[MAXV];
    float det = 2.0f + (float)P[P_VINTAGE] * 0.26f;
    int cc = chordCount(prog);
    if (cc > 1) {
        int reps = std::max(1, std::min(want / cc, nVoices / cc));
        for (int r = 0; r < reps; r++)
            for (int i = 0; i < CHORD_N && n < nVoices; i++)
                if (prog.chord[i] >= 0) {
                    offs[n] = prog.chord[i];
                    dets[n++] = r ? (r & 1 ? det * 0.6f : -det * 0.6f) : 0.0f;
                }
    } else {
        n = std::max(1, want);
        for (int i = 0; i < n; i++) {
            offs[i] = 0;
            dets[i] = n > 1 ? U_DET[i] * det : 0.0f;
        }
    }
    /* voices already on the unison: move them (legato) or strike again */
    int k = 0;
    for (int i = 0; i < nVoices && k < n; i++) {
        Voice &v = V[i];
        if (v.key == K_UNI && (v.gate || v.sus) && !retrig) {
            float tgt = (float)(note + offs[k]);
            v.t1 = v.t2 = tgt;
            int gm = P[P_GLIDE_MODE];
            if (P[P_GLIDE] && P[P_GLIDE_RATE] > 0) {
                bool tm = gm >= GM_TIME;
                float r1 = (float)P[P_GLIDE_RATE], r2 = r1;
                v.gr1 = r1 > 0 ? (tm ? std::fabs(tgt - v.p1) / glideSec(r1) : 12.0f / glideSec(r1)) : 0.0f;
                v.gr2 = r2 > 0 ? (tm ? std::fabs(tgt - v.p2) / glideSec(r2) : 12.0f / glideSec(r2)) : 0.0f;
            } else {
                v.p1 = v.p2 = tgt;
                v.gr1 = v.gr2 = 0.0f;
            }
            v.note = note + offs[k];
            v.vel = vel;
            v.gate = true;
            v.sus = false;
            k++;
        }
    }
    uniN = n;
    if (k == 0) {
        for (int i = 0; i < MAXV; i++)
            if (V[i].key == K_UNI && i >= n) {
                V[i].key = -1;
                if (V[i].gate || V[i].sus)
                    releaseVoice(V[i]);
                V[i].gate = V[i].sus = false;
            }
        /* a stack starts together: if one of its voices still rings and has to fade out first (4.5 ms), the others
           wait for it, or the stack would flam like two players a hair apart */
        bool wait = false;
        for (int j = 0; j < n && j < nVoices; j++) {
            const Voice &v = V[j];
            wait = wait || ((v.e[1].st != ES_IDLE || v.e[2].st != ES_IDLE) && maxf(v.e[1].v, v.e[2].v) > 0.001f);
        }
        for (int j = 0; j < n && j < nVoices; j++) {
            Voice &v = V[j];
            if (!wait) {
                startVoice(v, K_UNI, note + offs[j], vel, dets[j], true);
                continue;
            }
            v.pend = true;
            v.pnote = note + offs[j];
            v.pkey = K_UNI;
            v.pvel = vel;
            v.pdet = dets[j];
            v.key = K_UNI;
            if (v.fade >= 1.0f)
                v.fade = 0.9999f;
            v.gate = false;
            v.age = ++ageN;
        }
    }
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on && !holdOn) {
        for (auto &v : V)
            if (v.sus) {
                releaseVoice(v);
                v.sus = false;
            }
        if (arpLatched) {
            arpLatched = false;
            arpRebuild();
        }
    }
}
void Engine::hold(bool on)
{
    holdOn = on;
    if (!on)
        sustain(susOn);
}
void Engine::bend(float v) { bendV = clampf(v, -1.0f, 1.0f); }
void Engine::mpeBend(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { bend(x); return; }
    chBend[ch] = clampf(x, -1.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mbend = chBend[ch];
}
void Engine::mpePressure(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { pressure(x); return; }
    chPress[ch] = clampf(x, 0.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mpress = chPress[ch];
}
void Engine::mpeSlide(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) return;
    chSlide[ch] = clampf(x, 0.0f, 1.0f) - 0.5f;
    for (auto &v : V)
        if (v.ch == ch) v.mslide = chSlide[ch];
}
void Engine::modWheel(float v) { mwV = clampf(v, 0.0f, 1.0f); }
void Engine::pressure(float v) { prV = clampf(v, 0.0f, 1.0f); }
void Engine::breath(float v) { brV = clampf(v, 0.0f, 1.0f); }
void Engine::foot(float v) { ftV = clampf(v, 0.0f, 1.0f); }
void Engine::expression(float v) { exV = clampf(v, 0.0f, 1.0f); }

void Engine::allOff()
{
    for (auto &k : keyCount)
        k = 0;
    nKeys = 0;
    arpN = 0;
    arpI = -1;
    arpLatched = false;
    anyHeld = false;
    recHeld = 0;
    for (auto &s : sounding)
        s = 0;
    for (auto &v : V) {
        v.gate = v.sus = false;
        v.pend = false;
        releaseVoice(v);
    }
}
void Engine::panic()
{
    allOff();
    for (auto &v : V) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
        v.key = -1;
        v.fade = 1.0f;
        v.amp = 0.0f;
    }
    for (auto &v : V) {                          /* (a broken number: everything from the start) */
        v.s1 = v.s2 = 0.0f;
        v.smOk = false;
        v.o1.clear();
        v.o2.clear();
        v.subR.clear();
        v.os1 = HalfBand();
        v.os2 = HalfBand();
    }
    od.clear();
    fxA.clear();
    fxB.clear();
    finish.clear();
    playing = false;
    prog.p[P_SEQ_PLAY] = 0;
    std::memset(splitMap, 0xFF, sizeof splitMap);
}

void Engine::host(bool playing_, double ppq, double bpm, bool sync)
{
    hostSync = sync;
    if (bpm > 10.0)
        hostBpm = bpm;
    if (playing_ && !hostPlaying) {
        stepIdx = -1;
        pStep = -1;                              /* (the sequencer starts with the DAW's play, from its first step) */
    }
    hostPlaying = playing_;
    hostPpq = ppq;
    if (sync && playing_)
        pos = ppq;
}

/* ----------------------------------------------------------------- the sequencer --- */
void Engine::seqPlay(bool on)
{
    if (on == playing)
        return;
    playing = on;
    prog.p[P_SEQ_PLAY] = on ? 1 : 0;
    if (on) {
        pStep = -1;
        if (rec) {                               /* (PLAY ends a recording: RECORD then transposes) */
            rec = false;
            recHeld = 0;
        }
        if (!hostSync) {                         /* (host sync: it waits for the DAW's play) */
            pos = 0.0;
            stepIdx = 0;
            stepHigh = true;
            seqStepNext();
        }
    } else {
        for (int k = 0; k < SEQ_NOTES; k++)
            if (sounding[k]) {
                stopNote(K_SEQ + k);
                sounding[k] = 0;
            }
        pStep = -1;
        seqTrans = 0;
    }
}
void Engine::seqRecord(bool on)
{
    rec = on;
    if (on && !playing) {
        recStep = 0;
        recHeld = 0;
        recFresh = true;
        prog.seq.length = 0;
        for (auto &st : prog.seq.note)
            for (auto &n : st)
                n = PN_REST;
    }
}
void Engine::seqRest()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqTie()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = k == 0 ? PN_TIE : PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqBack()
{
    if (rec && recStep > 0) {
        recStep--;
        recFresh = true;
    }
}
void Engine::storeChord()
{
    for (auto &c : prog.chord)
        c = -1;
    if (nKeys < 2)
        return;                                  /* (one key: CHORD MEMORY cleared) */
    int8_t sorted[NKEYS];
    int n = nKeys;
    for (int i = 0; i < n; i++)
        sorted[i] = keys[i];
    std::sort(sorted, sorted + n);
    for (int i = 0; i < CHORD_N && i < n; i++)
        prog.chord[i] = (int8_t)(sorted[i] - sorted[0]);
}

int Engine::seqStep() const { return playing ? pStep : (rec ? recStep : -1); }
bool Engine::clockBeat() const { return pos - std::floor(pos) < 0.5; }

void Engine::clockChunk()
{
    float dt = (float)CH / sr;
    bpmCur = hostSync ? (float)hostBpm : (float)P[P_BPM];
    pos += (double)(dt * bpmCur / 60.0f);
    float spb = DIV_SPB[(int)P[P_DIVIDE]];
    double x = pos * spb;
    if (DIV_SWING[(int)P[P_DIVIDE]]) {                /* swing: of each pair of steps the first two thirds of the time */
        double pr = x * 0.5, base = std::floor(pr), f = pr - base;
        x = base * 2.0 + (f < 2.0 / 3.0 ? f * 1.5 : 1.0 + (f - 2.0 / 3.0) * 3.0);
    }
    long s = (long)std::floor(x);
    if (s < stepIdx - 1 || s > stepIdx + 64)     /* (the host jumped: from here) */
        stepIdx = s - 1;
    bool arp = P[P_ARP_ON] && !playing && arpN > 0;
    if (s != stepIdx) {
        stepIdx = s;
        stepHigh = true;
        if (arp)
            arpStep();
        /* HOST SYNC with the DAW stopped: the sequencer waits (silent) and starts with the DAW's play */
        if (playing && !(hostSync && !hostPlaying))
            seqStepNext();
        else if (playing)
            for (int k = 0; k < SEQ_NOTES; k++)
                if (sounding[k]) {
                    stopNote(K_SEQ + k);
                    sounding[k] = 0;
                }
    } else if (stepHigh && x - (double)s >= 0.5) {
        stepHigh = false;
        /* the gate's second half: the arp's note let go, the sequencer's (unless the next step is a tie) */
        if (arpPlaying >= 0) {
            stopNote(K_ARP);
            arpPlaying = -1;
        }
        if (playing && pStep >= 0) {
            const SeqData &sd = prog.seq;
            int nx = sd.length ? (pStep + 1) % sd.length : 0;
            if (sd.note[nx][0] != PN_TIE)
                for (int k = 0; k < SEQ_NOTES; k++)
                    if (sounding[k]) {
                        stopNote(K_SEQ + k);
                        sounding[k] = 0;
                    }
        }
    }
}

void Engine::arpRebuild()
{
    if (arpLatched && nKeys == 0)
        return;                                  /* (held: the notes stay) */
    if (arpLatched && nKeys > 0 && !P[P_ARP_RELATCH]) {
        for (int i = 0; i < nKeys; i++) {        /* held, more keys: added */
            bool in = false;
            for (int j = 0; j < arpN; j++)
                in |= arpNotes[j] == keys[i];
            if (!in && arpN < NKEYS) {
                arpNotes[arpN] = keys[i];
                arpVel[arpN++] = keyVel[i];
            }
        }
        return;
    }
    arpN = nKeys;
    for (int i = 0; i < nKeys; i++) {
        arpNotes[i] = keys[i];
        arpVel[i] = keyVel[i];
    }
    if (arpN == 0) {
        arpI = -1;
        if (arpPlaying >= 0) {
            stopNote(K_ARP);
            arpPlaying = -1;
        }
    }
}

void Engine::arpStep()
{
    if (arpN == 0)
        return;
    if (arpPlaying >= 0) {
        stopNote(K_ARP);
        arpPlaying = -1;
    }
    int8_t order[NKEYS];
    float ov[NKEYS];
    int n = arpN;
    for (int i = 0; i < n; i++) {
        order[i] = arpNotes[i];
        ov[i] = arpVel[i];
    }
    int mode = P[P_ARP_MODE];
    if (mode != AM_ASSIGN)
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && order[j] < order[j - 1]; j--) {
                std::swap(order[j], order[j - 1]);
                std::swap(ov[j], ov[j - 1]);
            }
    int oct = std::max(1, (int)P[P_ARP_OCT]), rep = 0;
    int total = n * oct;
    if (arpRep < rep && arpI >= 0)
        arpRep++;                                /* REPEAT: each note again */
    else {
        arpRep = 0;
        switch (mode) {
        case AM_DOWN: arpI = arpI <= 0 ? total - 1 : arpI - 1; break;
        case AM_UPDOWN:
            if (total == 1)
                arpI = 0;
            else if (arpI < 0) {
                arpI = 0;
                arpDir = 1;
            } else {
                arpI += arpDir;
                if (arpI >= total) {
                    arpI = total - 2;
                    arpDir = -1;
                } else if (arpI < 0) {
                    arpI = 1;
                    arpDir = 1;
                }
            }
            break;
        case AM_RANDOM: arpI = (int)(rndU(noiseSeed) % (uint32_t)total); break;
        default: arpI = arpI + 1 >= total ? 0 : arpI + 1;
        }
    }
    if (arpI >= total || arpI < 0)
        arpI = 0;
    int o = arpI / n, k = arpI % n;
    int note = order[k] + 12 * o;
    while (note > 127)
        note -= 12;
    arpPlaying = note;
    anyHeld = false;
    playNote(K_ARP, note, ov[k]);
}

void Engine::seqStepNext()
{
    const SeqData &s = prog.seq;
    if (s.length == 0)
        return;
    pStep = (pStep + 1) % s.length;
    const uint8_t *st = s.note[pStep];
    if (st[0] == PN_TIE)
        return;                                 /* the notes before go on */
    for (int k = 0; k < SEQ_NOTES; k++)
        if (sounding[k]) {
            stopNote(K_SEQ + k);
            sounding[k] = 0;
        }
    for (int k = 0; k < SEQ_NOTES; k++)
        if (st[k] >= 2) {
            int note = std::min(127, std::max(0, st[k] - 2 + seqTrans));
            playNote(K_SEQ + k, note, s.vel[pStep][k] / 127.0f);
            sounding[k] = st[k];
        }
}

/* --------------------------------------------------------------- modulation --- */
float Engine::lfoHz() const
{
    if (P[P_LFO_SYNC]) {
        int i = (int)clampf((float)P[P_LFO_FREQ] * 16.0f / 128.0f, 0.0f, 15.0f);
        return bpmCur / 60.0f / LFO_BEATS[i];
    }
    return 0.022f * std::exp2((float)P[P_LFO_FREQ] * (14.47f / 127.0f));   /* 0.022 .. 500 Hz */
}

void Engine::envChunk(Env &e, int ei, const Voice &v, float *tgt, float *k, int *mode)
{
    *mode = 0;
    float dt = (float)CH / sr;
    /* VINTAGE (Rev 4 mode): each voice's envelopes a little faster or slower, more as DETUNE turns */
    float tsc = (1.0f + (P[P_VINTAGE_MODE] ? v.vt[3] * (0.06f + 0.22f * (float)P[P_VINTAGE] / 127.0f) : 0.0f)) * vcm[v.idx].env;
    if (v.key == K_UNI || (v.key >= K_ARP && P[P_UNISON]))
        tsc = 1.0f;                              /* (a unison stack is one note: its voices' envelopes run in step) */
    if (e.st == ES_DELAY) {
        e.dly -= dt;
        if (e.dly <= 0.0f)
            e.st = ES_ATT;
    }
    if (ei == 2) {                               /* the gate: on, off */
        float T = e.st == ES_REL ? 0.004f : 0.0015f;
        *tgt = e.st == ES_REL || e.st == ES_IDLE ? 0.0f : 1.0f;
        *k = 1.0f - std::exp(-1.0f / (T * sr));
        *mode = 1;
        return;
    }
    const float *Q = P + (ei == 0 ? P_FE_ATT : P_AE_ATT);   /* attack, decay, sustain, release */
    float sus = (float)Q[2] / 127.0f;
    if (e.st == ES_ATT && e.v >= 1.0f)
        e.st = ES_DEC;
    switch (e.st) {
    case ES_ATT: {
        float T = envCalSec(0, (float)Q[0]) * tsc;
        *tgt = 1.3f;                             /* (an analog curve: charging toward past the top) */
        *k = 1.0f - std::exp(-1.609f / (T * sr));
        *mode = 2;
        break;
    }
    case ES_DEC: {
        float T = envCalSec(1, (float)Q[1]) * tsc;
        *tgt = sus;
        *k = 1.0f - std::exp(-4.6f / (T * sr));
        *mode = 1;
        break;
    }
    case ES_REL: {
        float T = envCalSec(2, (float)Q[3]) * tsc;
        *tgt = 0.0f;
        *k = 1.0f - std::exp(-4.6f / (T * sr));
        *mode = 1;
        break;
    }
    default:
        *tgt = e.v;
        *k = 0.0f;
    }
}

/* --------------------------------------------------------------- the voice --- */
void Engine::voiceChunk(Voice &v, float *Lo, float *Ro)
{
    const float dt = (float)CH / sr, isr = 1.0f / sr;
    /* the wheels and the pressure (MPE: the note's own) */
    const float at = mpe && v.ch >= 2 ? v.mpress : ctl[2];
    const float atAmt = (float)P[P_AT_AMT] / 127.0f;
    const float atA = at * atAmt;                /* (the pressure times AMOUNT, both ways) */
    /* the LFO: INITIAL AMT plus the mod wheel (and the pressure, if it goes there) */
    float lAmt = clampf((float)P[P_LFO_AMT] / 127.0f + ctl[1] + (P[P_AT_LFO] ? atA : 0.0f), 0.0f, 1.0f);
    const float lfo = lfo1Out, lfoU = P[P_LFO_SHAPE] == LS_SINE || P[P_LFO_SHAPE] == LS_RANDOM ? 0.5f + 0.5f * lfo : lfo;
    const float lPitch = lfo * lAmt * lAmt * 24.0f;          /* (semitones: vibrato at the start of the knob, wild at its end) */

    /* DETUNE: the oscillators' drift (a slow wander, each voice its own); VINTAGE: each voice's own for good */
    const float slop = (float)P[P_VINTAGE] / 127.0f, vm = P[P_VINTAGE_MODE] ? 1.0f : 0.0f;
    {
        if (--v.drn <= 0) {
            v.dt1 = rndF(v.seed);
            v.dt2 = rndF(v.seed);
            v.drn = (int)((1.5f + 2.5f * (float)(rndU(v.seed) & 1023u) / 1023.0f) / dt);
        }
        /* (a slow analogue drift, a new aim every 1.5 to 4 s, followed over about a second: never a jitter -
            two oscillators jittering together wobble) */
        float kd = 1.0f - std::exp(-dt / 1.2f);
        v.dr1 += (v.dt1 - v.dr1) * kd;
        v.dr2 += (v.dt2 - v.dr2) * kd;
    }
    float c1 = slop * (v.dr1 * 11.0f + v.rnd * 3.0f) + 0.4f * v.dr1 + vm * v.vt[0] * (3.0f + 9.0f * slop),
          c2 = slop * (v.dr2 * 11.0f) + 0.4f * v.dr2 + vm * v.vt[1] * (3.0f + 9.0f * slop);
    /* glide */
    if (v.gr1 > 0.0f)
        v.p1 = v.p1 < v.t1 ? minf(v.p1 + v.gr1 * dt, v.t1) : maxf(v.p1 - v.gr1 * dt, v.t1);
    else
        v.p1 = v.t1;
    if (v.gr2 > 0.0f)
        v.p2 = v.p2 < v.t2 ? minf(v.p2 + v.gr2 * dt, v.t2) : maxf(v.p2 - v.gr2 * dt, v.t2);
    else
        v.p2 = v.t2;
    float bendS = ctl[0] * (float)P[P_PB_RANGE] + (mpe && v.ch >= 2 ? v.mbend * 48.0f : 0.0f);
    float k2 = P[P_O2_KEY] ? v.p2 : 60.0f;
    float n1 = v.p1 + (float)P[P_O1_FREQ] + tuneSemis + (c1 + v.uniDet + swtd_vcm_cents(&vcm[v.idx], v.p1)) * 0.01f + bendS + (P[P_LFO_VCO1] ? lPitch : 0.0f) +
               (P[P_AT_VCO1] ? atA * 12.0f : 0.0f);
    float n2 = k2 + (float)P[P_O2_FREQ] + (float)P[P_O2_DETUNE] * 0.01f + tuneSemis + (c2 - v.uniDet * 0.8f + swtd_vcm_cents(&vcm[v.idx], k2)) * 0.01f +
               (P[P_O2_KEY] ? bendS : 0.0f) + (P[P_LFO_VCO2] ? lPitch : 0.0f) + (P[P_AT_VCO2] ? atA * 12.0f : 0.0f);
    /* the rate everything here runs at: HIGH 4x, ECO 2x (each halved from 88.2 kHz up) */
    int os = quality ? 4 : 2;
    if (sr > 80000.0f)
        os /= 2;
    if (sr > 160000.0f)
        os = 1;
    const float fos = sr * (float)os, iso = 1.0f / (float)os;
    float inc1 = minf(hzOf(n1) * isr, 0.45f);
    float inc2 = minf(hzOf(n2) * isr * (P[P_O2_LOFREQ] ? 1.0f / 160.0f : 1.0f), 0.45f);   /* (LOW FREQ: seven octaves down) */
    {
        const float ka = 1.0f - std::exp(-(float)CH / (0.012f * sr));
        float t1 = (float)P[P_O1_SHAPE] / 127.0f, t2 = (float)P[P_O2_SHAPE] / 127.0f;
        v.kSh1 = v.kSh1 < 0.0f ? t1 : v.kSh1 + (t1 - v.kSh1) * ka;
        v.kSh2 = v.kSh2 < 0.0f ? t2 : v.kSh2 + (t2 - v.kSh2) * ka;
    }
    /* PULSE WIDTH: the knob's middle a square, both ends a narrow pulse; the LFO's share */
    float pw1 = (float)P[P_O1_PW] / 127.0f + (P[P_LFO_PW1] ? 0.45f * lAmt * (lfo) : 0.0f);
    float pw2 = (float)P[P_O2_PW] / 127.0f + (P[P_LFO_PW2] ? 0.45f * lAmt * (lfo) : 0.0f);
    const bool sync = P[P_SYNC] != 0;
    /* the envelopes */
    float et[3], ek[3];
    int em[3];
    for (int i = 0; i < 3; i++)
        envChunk(v.e[i], i, v, &et[i], &ek[i], &em[i]);
    /* the filter: FREQUENCY ten octaves from 20 Hz, TRACK, the envelope, the LFO, the pressure, MPE's slide */
    float famt = (float)P[P_FE_AMT] / 127.0f + swtd_reach_more(&ENV_REACH, (float)P[P_FE_AMT]) / 8.0f;
    if (P[P_FE_VEL])
        famt *= 0.2f + 0.8f * v.vel;
    const float trk = P[P_TRACK] == TR_FULL ? 1.0f : P[P_TRACK] == TR_HALF ? 0.5f : 0.0f;
    float oct0 = (float)P[P_CUTOFF] * (10.0f / 1023.0f) + vcm[v.idx].cutoff + slop * 0.14f * v.dr2 + trk * (v.p1 - 60.0f) / 12.0f +
                 vm * v.vt[2] * (0.08f + 0.25f * slop) + (P[P_LFO_FFREQ] ? lfo * lAmt * 5.0f : 0.0f) +
                 (P[P_AT_FFREQ] ? atA * 4.0f : 0.0f) + (mpe && v.ch >= 2 ? v.mslide * 5.0f : 0.0f);
    float mode = (float)P[P_FMODE] / 127.0f + (P[P_LFO_FMODE] ? 0.5f * lfo * lAmt : 0.0f) + (P[P_AT_FMODE] ? 0.5f * atA : 0.0f);
    float reso = clampf((float)P[P_RESO] / 127.0f + vcm[v.idx].reso, 0.0f, 1.0f);
    /* the amplifier: AMOUNT, VELOCITY, the LFO, the pressure; VINTAGE: each voice a touch louder or softer */
    float ampAmt = (float)P[P_AE_AMT] / 127.0f;
    if (P[P_AE_VEL])
        ampAmt *= 0.18f + 0.82f * v.vel;
    if (P[P_LFO_AMP])
        ampAmt *= 1.0f - lAmt * lfoU;
    if (P[P_AT_AMP])
        ampAmt *= clampf(1.0f + atA, 0.0f, 1.6f);
    ampAmt *= (1.0f + vm * v.vt[4] * 0.06f) * vcm[v.idx].level;
    float pgm = P[P_PGM_VOL] <= 0 ? 0.0f : VOICE_GAIN * std::pow((float)P[P_PGM_VOL] * 0.01f, 1.3f);
    if ((v.key == K_UNI || (v.key >= K_ARP && P[P_UNISON])) && uniN > 1)
        pgm *= 1.0f / std::sqrt((float)uniN);    /* (a stack as loud as a fat note, not N notes) */
    /* PAN SPREAD: every other voice the other way; in unison DETUNE spreads the stack too */
    float spr = (float)P[P_SPREAD] / 127.0f;
    if (v.key == K_UNI && uniN > 1)
        spr = maxf(spr, slop);
    float pan = clampf(v.spread * spr, -1.0f, 1.0f), th = (pan + 1.0f) * (0.25f * PI);
    /* the mixer */
    float tgt[NSM];
    tgt[SM_G1] = 0.5f * (float)P[P_O1_LEVEL] / 127.0f;
    tgt[SM_G2] = 0.5f * (float)P[P_O2_LEVEL] / 127.0f;
    tgt[SM_GS] = 0.5f * (float)P[P_SUB] / 127.0f;
    tgt[SM_GN] = 0.45f * (float)P[P_NOISE] / 127.0f;
    tgt[SM_CUT] = oct0;
    tgt[SM_ENV] = famt * 8.0f;
    tgt[SM_RES] = reso;
    tgt[SM_MODE] = mode;
    tgt[SM_BP] = P[P_BP] ? 1.0f : 0.0f;
    tgt[SM_AMP] = ampAmt;
    tgt[SM_PGM] = pgm;
    tgt[SM_PANL] = std::cos(th) * 1.41421f;
    tgt[SM_PANR] = std::sin(th) * 1.41421f;
    tgt[SM_INC1] = inc1;
    tgt[SM_INC2] = inc2;
    tgt[SM_SH1] = v.kSh1;
    tgt[SM_SH2] = v.kSh2;
    tgt[SM_PW1] = pw1;
    tgt[SM_PW2] = pw2;
    tgt[SM_XF] = (float)P[P_XM_FENV] / 127.0f;
    tgt[SM_XV] = (float)P[P_XM_VCO2] / 127.0f;
    if (!v.smOk) {
        for (int i = 0; i < NSM; i++)
            v.sm[i] = tgt[i];
        v.smOk = true;
    }
    float cur[NSM], stp[NSM];
    const float inv = 1.0f / (float)CH;
    for (int i = 0; i < NSM; i++) {
        cur[i] = v.sm[i];
        stp[i] = (tgt[i] - v.sm[i]) * inv;
        v.sm[i] = tgt[i];
    }
    /* X-MOD's destinations */
    const bool xVco1 = P[P_XM_VCO1], xSh1 = P[P_XM_SHAPE1], xPw1 = P[P_XM_PW1], xFf = P[P_XM_FFREQ], xFm = P[P_XM_FMODE],
               xBp = P[P_XM_NORMBP];
    const bool xAny = (xVco1 || xSh1 || xPw1 || xFf || xFm || xBp) && (P[P_XM_FENV] != 0 || P[P_XM_VCO2] != 0 ||
                                                                       cur[SM_XF] != 0.0f || cur[SM_XV] != 0.0f);
    const float steal = 1.0f / (0.0045f * sr);
    const float fmax = 0.33f * fos, wk = PI / fos;
    /* the SEM's filter: a 2-pole state-variable (Simper's, zero-delay) with what makes the SEM sound as it does:
       - its integrators are OTAs (CA3080): a hot signal bends them, the filter slows and rounds off (tanh slope,
         taken at the last state, the "pivot");
       - its resonance is a pot to ground with diodes across the band path: the louder the band, the more damping,
         so the peak rings and sings but never runs away (no self-oscillation, as the manual says) and a quiet
         input rings more than a loud chord */
    auto svf = [&v](float x, float g, float k, float &lp, float &bp, float &hp) {
        /* (driven a little harder and a hair lopsided, as the SEM's discrete OTAs are: the fizz and goo the 2-pole is
            known for - "precise yet fizzy/gooey", never harsh) */
        float u = (x - k * v.s1 - v.s2) * 0.38f;
        float sl = std::fabs(u) < 1e-6f ? 1.0f : softT(u + 0.12f * u * u) / u;   /* (the OTA's slope at the pivot) */
        float b = v.s1 * 0.3f;
        float kk = k + 0.25f * b * b / (1.0f + b * b);              /* (the diodes: damping grows with the band) */
        float gg = g * sl;
        float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1;
        float v3 = x - v.s2, v1 = a1 * v.s1 + a2 * v3, v2 = v.s2 + gg * v1;
        v.s1 = 2.0f * v1 - v.s1;
        v.s2 = 2.0f * v2 - v.s2;
        if (std::fabs(v.s1) > 5.0f) {                               /* (the op-amps' rails, only near them) */
            float m = std::fabs(v.s1) - 5.0f;
            v.s1 = std::copysign(5.0f + 3.0f * softT(m * (1.0f / 3.0f)), v.s1);
        }
        lp = v2;
        bp = v1;
        hp = x - kk * v1 - v2;
    };
    OWave w1, w2;
    float amax = 0.0f;

    for (int s = 0; s < CH; s++) {
        for (int i = 0; i < NSM; i++)
            cur[i] += stp[i];
        for (int i = 0; i < 3; i++) {
            Env &e = v.e[i];
            if (em[i] == 2) {
                e.v += (et[i] - e.v) * ek[i];
                if (e.v >= 1.0f) {
                    e.v = 1.0f;
                    if (i < 2)
                        e.st = ES_DEC;           /* (the top: decay from here, this very sample) */
                    ek[i] = 0.0f;
                }
            } else if (em[i] == 1)
                e.v += (et[i] - e.v) * ek[i];
        }
        float ae = v.e[1].v;
        if (v.fade < 1.0f) {                     /* taken: out on a smooth curve, then the note it was taken for */
            v.fade -= steal;
            if (v.fade <= 0.0f) {
                v.fade = 1.0f;
                for (auto &e : v.e) {
                    e.v = 0.0f;
                    e.st = ES_IDLE;
                }
                if (v.pend) {
                    v.pend = false;
                    startVoice(v, v.pkey, v.pnote, v.pvel, v.pdet, true);
                    for (int i = 0; i < 3; i++)
                        envChunk(v.e[i], i, v, &et[i], &ek[i], &em[i]);
                } else
                    v.key = -1;
                continue;
            }
            float f = v.fade;
            ae *= f * f * (3.0f - 2.0f * f);
        }
        const float fe = v.e[0].v;
        const float nz = rndF(v.seed);
        const float xf = cur[SM_XF] * fe;        /* X-MOD's filter envelope (VCO 2's comes each step below) */
        w2.set(cur[SM_SH2], cur[SM_PW2], true);
        float i1 = cur[SM_INC1] * iso, i2 = cur[SM_INC2] * iso;
        float baseOct = cur[SM_CUT] + cur[SM_ENV] * fe;
        float k = 2.0f - 1.94f * std::sqrt(clampf(cur[SM_RES], 0.0f, 1.0f));
        float sub = 0.0f, yos[4];
        for (int q = 0; q < os; q++) {
            int wr1 = 0, wr2 = 0;
            float wd1 = 0.0f, wd2 = 0.0f;
            float o2 = v.o2.tick(tab, w2, i2, -1.0f, wr2, wd2);
            float x = xf + cur[SM_XV] * o2;       /* X-MOD: the sum of its two sources */
            float ii = i1, sh1 = cur[SM_SH1], p1 = cur[SM_PW1], oct = baseOct, md = cur[SM_MODE], bp = cur[SM_BP];
            if (xAny) {
                if (xVco1)
                    ii = clampf(i1 * fexp2(clampf(x, -1.0f, 1.0f) * 4.0f), 1e-7f, 0.45f);
                if (xSh1)
                    sh1 += x;
                if (xPw1)
                    p1 += 0.45f * x;
                if (xFf)
                    oct += x * 6.0f;
                if (xFm)
                    md += 0.5f * x;
                if (xBp)
                    bp += x;
            }
            w1.set(sh1, p1, false);
            float o1 = v.o1.tick(tab, w1, ii, sync && wr2 ? wd2 : -1.0f, wr1, wd1);
            if (wr1) {                           /* the sub: a square an octave under VCO 1 */
                v.flip = -v.flip;
                v.subR.add(tab, 2.0f * v.flip, minf(wd1, 0.999f), 0);
            }
            sub = v.subR.out(v.flip);
            float in = cur[SM_G1] * o1 + cur[SM_G2] * o2 + cur[SM_GS] * sub + (cur[SM_GN] + 2e-5f) * nz;
            {   /* the mixer runs hot, as the manual says it may: pushed, it rounds off a little lopsided (even harmonics:
                   the OB's rasp and weight when the VCOs are up, clean when they are down) */
                float hot = in * 1.12f;
                in = 1.5f * softT((hot + 0.05f * hot * hot) * (1.0f / 1.5f));
            }
            float hz = minf(20.0f * fexp2(clampf(oct, -1.0f, 10.4f)), fmax);
            float g = tanW(wk * hz);
            float lp, bpo, hp;
            svf(in, g, k, lp, bpo, hp);
            md = clampf(md, 0.0f, 1.0f);
            float lw = clampf(2.0f - 2.0f * md, 0.0f, 1.0f), hw = clampf(2.0f * md, 0.0f, 1.0f);
            float norm = lw * lp + hw * hp;
            bp = clampf(bp, 0.0f, 1.0f);
            yos[q] = norm + bp * (bpo * (0.55f + 0.45f * k) * 1.5f - norm);
            v.lastO2 = o2;
        }
        float y;
        if (os == 4)
            y = v.os1.down(v.os2.down(yos[0], yos[1]), v.os2.down(yos[2], yos[3]));
        else if (os == 2)
            y = v.os1.down(yos[0], yos[1]);
        else
            y = yos[0];
        float amp = clampf(cur[SM_AMP] * ae, 0.0f, 1.3f);
        amax = maxf(amax, amp);
        /* the VCA: round at the top, as an analogue one driven by a hot filter */
        float out = knee(y, 1.0f, 1.6f) * amp * cur[SM_PGM];   /* (clean, only a hot filter peak rounds off) */
        Lo[s] += out * cur[SM_PANL];
        Ro[s] += out * cur[SM_PANR];
    }
    v.amp = amax;
    /* finished: its loudness envelope at its end, its key let go */
    Env &A = v.e[1];
    if (A.st == ES_REL && A.v < 3.2e-4f && !v.pend) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
        if (!v.gate)
            v.key = -1;
    }
    v.s1 = flushDn(v.s1);
    v.s2 = flushDn(v.s2);
    v.os1.flush();
    v.os2.flush();
}

/* ------------------------------------------------------------------ render --- */
void Engine::chunk()
{
    const float dt = (float)CH / sr;
    /* the wheels, the pressure and the pedals glide (5 ms) */
    {
        const float in[6] = {bendV, mwV, prV, brV, ftV, exV}, kc = 1.0f - std::exp(-dt / 0.005f);
        for (int i = 0; i < 6; i++)
            ctl[i] = flushDn(ctl[i] + (in[i] - ctl[i]) * kc);
    }
    if (P[P_VCM] != vcmAmt) {                    /* VCM: the cards for this amount */
        vcmAmt = P[P_VCM];
        swtd_vcm_make(vcm, MAXV, 1, swtd_vcm_seed("oberbuergermeister"), (float)vcmAmt / 100.0f);
    }
    clockChunk();
    /* the LFO: one for all the voices (random at the top of its range: noise, as the OB-6's hidden sixth shape) */
    {
        if (P[P_LFO_SYNC]) {
            int i = (int)clampf((float)P[P_LFO_FREQ] * 16.0f / 128.0f, 0.0f, 15.0f);
            double ph = (pos - lfoZero) / LFO_BEATS[i];
            float nph = (float)(ph - std::floor(ph));
            if (nph < lfo1Ph)
                lfo1Sh = rndF(lfoSeed);
            lfo1Ph = nph;
        } else {
            lfo1Ph += lfoHz() * dt;
            if (lfo1Ph >= 1.0f) {
                lfo1Ph -= std::floor(lfo1Ph);
                lfo1Sh = rndF(lfoSeed);
            }
        }
        int sh = P[P_LFO_SHAPE];
        if (sh == LS_RANDOM && P[P_LFO_FREQ] >= 127 && !P[P_LFO_SYNC])
            lfo1Out = rndF(lfoSeed);
        else
            lfo1Out = lfoShape(sh, lfo1Ph, lfo1Sh);
    }
    /* the voices */
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    float trackLo = 1e9f;
    bool anyVoice = false;
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        if (v.key < 0 && v.e[1].st == ES_IDLE && !v.pend) {
            v.amp = 0.0f;
            continue;
        }
        if (v.e[1].st == ES_IDLE && !v.pend && v.fade >= 1.0f) {
            if (!v.gate)
                v.key = -1;
            v.amp = 0.0f;
            continue;
        }
        voiceChunk(v, outL, outR);
        anyVoice = true;
        if (v.gate)
            trackLo = minf(trackLo, (float)v.note);
    }
    /* nothing playing and the tails (effects, reverb) died away three seconds ago: the output stage rests - no work while
       nothing sounds (a key wakes it at once) */
    if (anyVoice)
        idleN = 0;
    else if (idleN > 3 * (int)sr) {         /* (three seconds: a long delay's next echo is still heard) */
        meterLvl *= 0.985f;
        lastOut = 0.0f;
        return;
    }
    /* the DC let go (8 Hz) */
    for (int i = 0; i < CH; i++) {
        float xl = outL[i], xr = outR[i];
        dcL = xl - dcxL + dcK * dcL;
        dcR = xr - dcxR + dcK * dcR;
        dcxL = xl;
        dcxR = xr;
        outL[i] = dcL;
        outR[i] = dcR;
    }
    dcL = flushDn(dcL);
    dcR = flushDn(dcR);
    /* the output stage: a little weight under 120 Hz, and its top rounded as an analogue line stage's */
    for (int i = 0; i < CH; i++) {
        warmL += (outL[i] - warmL) * warmK;
        warmR += (outR[i] - warmR) * warmK;
        outL[i] = knee(outL[i] + 0.22f * warmL, 0.9f, 1.3f);   /* (clean for chords: only far past the top it rounds) */
        outR[i] = knee(outR[i] + 0.22f * warmR, 0.9f, 1.3f);
    }
    warmL = flushDn(warmL);
    warmR = flushDn(warmR);
    /* DISTORTION (analog, before the effects), EFFECT A, EFFECT B */
    od.process(outL, outR, CH, (float)P[P_DIST] / 127.0f);
    const float th = trackLo < 1e8f ? hzOf(trackLo) : 0.0f;
    const bool on = P[P_FX_ON] != 0;
    fxA.set(on, P[P_FXA_TYPE], (float)P[P_FXA_MIX], (float)P[P_FXA_P1], (float)P[P_FXA_P2], P[P_FXA_SYNC] != 0, bpmCur, th);
    fxA.process(outL, outR, CH);
    fxB.set(on, P[P_FXB_TYPE], (float)P[P_FXB_MIX], (float)P[P_FXB_P1], (float)P[P_FXB_P2], P[P_FXB_SYNC] != 0, bpmCur, th);
    fxB.process(outL, outR, CH);
    /* FINISH: a hint of a good console, its exciter listening to what is played (a bass, a line, chords) */
    if (P[P_FINISH]) {
        int lo = 127;
        for (int i = 0; i < nKeys; i++)
            lo = keys[i] < lo ? keys[i] : lo;
        finish.setContext(nKeys, lo);
        finish.process(outL, outR, CH);
    }
    /* hearing protection: nothing broken out (a broken number: silence, the engine from the start), loud shrill highs
       (over about 5 kHz) turned down by themselves, never past -3 dBFS */
    for (int i = 0; i < CH; i++) {
        if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) {
            panic();
            std::memset(outL, 0, sizeof outL);
            std::memset(outR, 0, sizeof outR);
            hfL = hfR = hfE = 0.0f;
            std::memset(hfLP, 0, sizeof hfLP);
            break;
        }
        /* (the lows: three one-poles at 6 kHz - 18 dB an octave; the highs what is left. A one-pole alone left the
            mids in "the highs" and dulled every loud chord: the guard now hears only what is really shrill) */
        float lo2[2] = {outL[i], outR[i]};
        for (int c = 0; c < 2; c++)
            for (int st = 0; st < 3; st++) {
                hfLP[c][st] += (lo2[c] - hfLP[c][st]) * hfK;
                lo2[c] = hfLP[c][st];
            }
        float hl = outL[i] - lo2[0], hr = outR[i] - lo2[1], a = maxf(std::fabs(hl), std::fabs(hr));
        hfE = a > hfE ? hfE + (a - hfE) * 0.02f : hfE * 0.9995f;
        float cut = clampf((hfE - 0.25f) * 2.5f, 0.0f, 0.85f);   /* (only when the highs alone are loud) */
        /* the limiter: it rides the gain (down within a millisecond, back up over 150 ms) instead of shaping the wave - a big chord
           comes out quieter, never distorted; a soft knee only as the last safety, above -3.5 dBFS */
        float l = outL[i] - cut * hl, r = outR[i] - cut * hr, pk = maxf(std::fabs(l), std::fabs(r));
        float want = pk > 0.62f ? 0.62f / pk : 1.0f;
        limG += (want - limG) * (want < limG ? limA : limK);
        outL[i] = knee(l * limG, 0.67f, 0.708f);
        outR[i] = knee(r * limG, 0.67f, 0.708f);
    }
    for (auto &c : hfLP)
        for (float &v : c)
            v = flushDn(v);
    float pk = 0.0f;
    for (int i = 0; i < CH; i++)
        pk = maxf(pk, maxf(std::fabs(outL[i]), std::fabs(outR[i])));
    meterLvl = maxf(pk, meterLvl * 0.985f);
    if (!anyVoice)
        idleN = pk < 1e-5f ? idleN + CH : 0;
    lastOut = 0.5f * (outL[CH - 1] + outR[CH - 1]);
}

void Engine::render(float *L, float *R, int n)
{
    keyClock += (unsigned)n;
    while (n > 0) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        int k = std::min(CH - gpos, n);
        std::memcpy(L, outL + gpos, sizeof(float) * (size_t)k);
        std::memcpy(R, outR + gpos, sizeof(float) * (size_t)k);
        gpos += k;
        L += k;
        R += k;
        n -= k;
    }
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (int i = 0; i < MAXV; i++)
        n += V[i].key >= 0 && (V[i].e[1].st != ES_IDLE || V[i].e[2].st != ES_IDLE);
    return n;
}
} // namespace f5
