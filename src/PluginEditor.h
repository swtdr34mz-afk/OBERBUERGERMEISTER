/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* The editor: OBERBÜRGERMEISTER's front panel, drawn at 1960 x 690 and scaled to the window (drag the corner): the
 * OB-6's sections (OSCILLATORS, MIXER, FILTER, ENVELOPES on plates; LFO, X-MOD, the display, CLOCK, ARPEGGIATOR,
 * SEQ, EFFECTS A and B), the keyboard version's TRANSPOSE and LOW SPLIT, VOICES (6 or 12) and HOST SYNC. No keys:
 * played from MIDI. The OLED shows the program, a touched control's value, the PROGRAM and GLOBALS pages. */
#pragma once
#include "ui/Render.h"
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "SectionZoom.h"
#include "Welcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class StudioView;
class ObmPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1680, H = 636;
    explicit ObmPanel(ObmProcessor &);
    ~ObmPanel() override;
    void paint(juce::Graphics &) override;

    ObmProcessor &proc;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    std::vector<szoom::Section> zoomSections();
    std::function<void()> onStudio;              /* STUDIO: the mouse's view */
    /* the layout's own check: every printed line against every control (a knob with its scale, a button's cap, an
       LED, a display), and the controls against each other; empty: clean (tools/snapshot.cpp prints it) */
    juce::StringArray layoutProblems();
    std::vector<juce::Rectangle<float>> printedLines;   /* (the lines paintBackgroundRaw drew, for the check) */
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> printedLabels;   /* (and its legends' ink) */
    static inline bool firstOrder = false;   /* (the MPC skin's renderer: the bands as written, it cuts its pages from them) */

    /* what the display shows */
    enum Page { P_HOME, P_PROGRAM, P_GLOBAL, P_SEQ };
    struct Entry {
        juce::String label;
        std::function<int()> get;
        std::function<void(int)> set;
        int lo = 0, hi = 127;
        std::function<juce::String(int)> text;
    };
    Page page = P_HOME;
    int item = 0;
    std::vector<Entry> entries() const;
    void openPage(Page p, int at = 0);
    void selectTurn(int d);
    void valueTurn(int d);
    void touch(int p);                           /* a parameter in hand */
    void touchGlobal(juce::RangedAudioParameter *);
    void entryMenu(juce::Rectangle<int> screen);
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void message(const juce::String &);          /* a line on the display for a moment */
    juce::String valueText(int p, int v) const;
    int bankOf(int program) const;               /* (banks of 16: factory 1.., your programs 1..) */
    void gotoProgram(int index);

    int bank = 0;
    int fxSel = 0;                               /* EFFECT: the slot the knobs edit (0 A, 1 B), as on the OB-6 */
    int shownParam = -1;
    juce::RangedAudioParameter *shownGlobal = nullptr;
    double shownAt = -10.0;
    juce::String msg;
    juce::Component *oledView = nullptr;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    void paintBackgroundRaw(juce::Graphics &, float sc);
    juce::Image sheen;                       /* (the lamp's reflection in the metal, at its density) */
    float sheenDensity = 0.0f;
    static constexpr float BAND_S = 0.0f, BAND_E = 0.0f;   /* (no bands moved: the panel as written) */
    static float bandY(float y) { return y < BAND_S ? y + (BAND_E - BAND_S) : (y < BAND_E ? y - BAND_S : y); }
    static float bandShift(float y) { return bandY(y) - y; }

    f5ui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
    float backgroundScale = 0.0f;
    std::vector<double> taps;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
    template <class T, class... A> T *add(A &&...a);
    friend class Oled;
};

class ObmEditor : public juce::AudioProcessorEditor
{
public:
    explicit ObmEditor(ObmProcessor &);
    void resized() override;
    bool sized = false;                      /* (resizes during the constructor keep nothing) */

private:
    ObmProcessor &proc;
    juce::SharedResourcePointer<f5ui::UiResources> resources;   // (before the panel: freed after it)
    /* the rendered knobs', buttons' and panels' pictures: freed with the last editor (no images left in statics when
       the host unloads the plugin - FL Studio hung on closing otherwise) */
public:   /* (the processor keeps it alive while the plugin is loaded) */
    struct Rendered {
        ~Rendered() { rvart::releaseRendered(); }
    };
private:
    juce::SharedResourcePointer<Rendered> rendered;
    ObmPanel panel;
    szoom::Driver zoom{*this, panel, (float)ObmPanel::W, (float)ObmPanel::H, f5ui::col::legend, f5ui::col::legend, &panel.sharp};   /* (the section zoom) */
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "oberbuergermeister", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "oberbuergermeister" };
    /* the first start of a new player: the welcome card over everything (Welcome.h) */
    std::unique_ptr<welcome::Card> welcomeCard;
    std::unique_ptr<StudioView> studio;
public:
    void showView(int v);                    /* 0: the panel, 1: STUDIO */
    ~ObmEditor() override;
private:
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ObmEditor)
};
