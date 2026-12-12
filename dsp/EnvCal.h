/* the Take 5 measured (C0PYC4T, 2nd take 2026-12-03): log2 of each stage's time constant at the knob 0, 1/12 .. 12/12
   (attack, decay, release; both envelopes), and the cutoff's cubic (octaves over 20 Hz in the knob 0..1). Made by
   tests/calibrate.py - not by hand. */
#pragma once
static const float ENV_CAL[3][13] = {
    {-10.9658f, -4.6953f, -3.5629f, -2.6144f, -1.9263f, -1.2940f, -0.5572f, 0.1090f, 0.8203f, 1.3852f, 1.8815f, 2.7062f, 3.7898f},
    {-3.2776f, -3.2276f, -3.1776f, -2.7514f, -1.9146f, -1.2354f, -0.5548f, 0.1294f, 0.9799f, 1.8013f, 2.6479f, 3.2211f, 3.8892f},
    {-11.2572f, -4.7529f, -2.7167f, -1.8295f, -1.0267f, -0.3398f, 0.3586f, 1.1244f, 1.9673f, 2.7861f, 3.6792f, 4.1795f, 4.3782f}};
static const float CUT_CAL[4] = {4.743001f, -6.924358f, 13.586681f, -1.000679f};
