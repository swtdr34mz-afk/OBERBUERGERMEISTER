/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* PROBLEM 6's classic parts (P6Parts.cpp): drawn over or beside the rendered knobs and buttons (Render.h) */
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace p6p
{
void drawKnobScale(juce::Graphics &, juce::Rectangle<float> r, float a0, float a1, bool bipolar);
void drawButtonLight(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over);
void drawWoodCheek(juce::Graphics &g, juce::Rectangle<float> r, bool right, int seed);
void drawLed(juce::Graphics &, juce::Point<float> c, float r, float level);
void drawStepKey(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour base, bool led, bool hasLed, bool down, bool over);
void drawKeycap(juce::Graphics &, juce::Rectangle<float> r, bool led, bool hasLed, bool down, bool over, bool dark = false);
void drawSegWindow(juce::Graphics &, juce::Rectangle<float> r);
void drawSegGlass(juce::Graphics &, juce::Rectangle<float> r);
void drawSegText(juce::Graphics &, juce::Rectangle<float> r, const juce::String &text, int n);
} // namespace p6p
