/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* STUDIO: the same synth, laid out for a mouse - every control on one screen, the menus' hidden ones too (VCM,
 * FINISH, the glide mode, the unison's voices): the oscillators and the mixer, the SEM filter as a curve to drag
 * (MODE morphing it low pass > notch > high pass), the two envelopes as shapes to drag, the LFO, X-MOD and the
 * aftertouch with their destinations, the effects A > B. PANEL goes back to the OB-6's face; the choice is kept
 * with the project. */
#pragma once
#include "PluginEditor.h"

class StudioView : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 2020, H = 765;      /* (the panel's shape, at its own scale: the editor scales it to fit) */
    StudioView(ObmProcessor &, ObmPanel &);
    ~StudioView() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    std::function<void()> onPanel;               /* PANEL: back to the hardware's face */
    swtd::Found tipAt(juce::Component &, juce::Point<int>);

    ObmProcessor &proc;
    ObmPanel &panel;
    struct Part : juce::Component {
        virtual void poll() {}
        virtual swtd::Found tip() { return {}; }
    };

private:
    void timerCallback() override;
    void build();
    void step(int d);
    template <class T, class... A> T *add(A &&...a);
    std::vector<std::unique_ptr<Part>> parts;
    struct Card { juce::Rectangle<float> r; juce::String code, title; juce::Colour c; };
    std::vector<Card> cards;
    juce::Image backdrop;
    float backdropScale = 0.0f;
};
