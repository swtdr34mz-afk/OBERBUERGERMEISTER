/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER; the panel's frame from F1VE) */
#include "PluginEditor.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "StudioView.h"
#include "ui/P6Parts.h"
#include "ui/Render.h"

using namespace f5ui;
using namespace f5;
using Panel = ObmPanel;

namespace
{
constexpr float KD = 70.0f;                      /* a knob's size (with its scale) */
constexpr float BW = 30.0f, BH = 17.0f;          /* a button's cap (the OB-6's small oblong keys) */
constexpr float LS = 11.0f;                      /* the legends' size */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */

/* ------------------------------------------------------------------------- a right click --- */
/* a right click on a control: the host's own menu for its parameter (MIDI learn, automation, ...), as the DAW offers
 * it; the value never changes. True: it was a right click (the control does nothing else with it). */
static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto menu = ctx->getContextMenuForParameter(p))
                    menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a parameter's knob (target: which, now: the LFO chosen), or an endless encoder (onTurn, or a parameter stepped) */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Panel &p, Target t, std::function<void(juce::RangedAudioParameter *)> touched, KnobKind k = KnobKind::pot)
        : panel(p), target(std::move(t)), onTouch(std::move(touched)), kind(k), shownKind(k), bodyKind(k)
    {
    }
    Knob(Panel &p, std::function<void(int)> turn)
        : panel(p), onTurn(std::move(turn)), kind(KnobKind::encoder), shownKind(KnobKind::encoder), bodyKind(KnobKind::pot)
    {
        shownPos = 0.5f;                         /* (an endless encoder: its dot at the top) */
    }
    bool stepped = false;                        /* an encoder bound to a parameter: each detent one step */

    /* the knob's cap (its body is rendered into the panel's picture, PROBLEM 6's way): 68 % of its square */
    juce::Rectangle<float> cap() const
    {
        auto r = getLocalBounds().toFloat();
        float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.68f;
        return r.withSizeKeepingCentre(d, d);
    }
    bool scaled() const { return kind != KnobKind::encoder && kind != KnobKind::plain; }
    bool bipolarNow() const { return shownKind == KnobKind::bipolar; }
    void paint(juce::Graphics &g) override
    {
        /* the knob turns as a whole: its flutes (rendered at eight steps within one flute), the wear on its top and its
           mark turn with its value; the lamp's light on it stays where the lamp is */
        const float pos = juce::jlimit(0.0f, 1.0f, shownPos), ang = -2.36f + pos * 4.72f;
        const int seed = 1 + getX() * 7 + getY() * 131;
        const float per = juce::MathConstants<float>::twoPi / (float)rvart::KNOB_FLUTES;
        float ph = std::fmod(ang + 10.0f * per, per) / per;
        rvart::knobBody(g, cap(), seed, rvart::BLACK, juce::jlimit(0, rvart::KNOB_PHASES - 1, (int)(ph * (float)rvart::KNOB_PHASES)));
        rvart::knobTopWear(g, cap(), seed, ang);
        rvart::knobDot(g, cap(), juce::jlimit(0.0f, 1.0f, shownPos), 2.36f / juce::MathConstants<float>::pi, rvart::BLACK,
                       1 + getX() * 7 + getY() * 131);
    }
    void poll() override
    {
        if (!target)
            return;
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        KnobKind k = kind;
        if (kind == KnobKind::pot)
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                k = ip->getRange().getStart() < 0 ? KnobKind::bipolar : KnobKind::pot;
        if (pos != shownPos || k != shownKind) {
            shownPos = pos;
            shownKind = k;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target ? target() : nullptr);
        if (rightClick)
            return;
        startY = e.position.y;
        acc = 0.0f;
        if (!target)
            return;
        if (auto *p = target()) {
            startV = p->getValue();
            p->beginChangeGesture();
            if (onTouch)
                onTouch(p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())   /* (a right drag turns nothing) */
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        if (!target || stepped) {
            float step = fine ? 14.0f : 7.0f;
            int n = (int)((dy - acc) / step);
            if (n != 0) {
                acc += (float)n * step;
                turn(n);
            }
            return;
        }
        auto *p = target();
        if (!p)
            return;
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), range = hi - lo;
            if (range <= 40) {                       /* a few values: a step every so many pixels */
                float px = juce::jlimit(3.0f, 18.0f, 200.0f / (float)juce::jmax(1, range)) * (fine ? 3.0f : 1.0f);
                int v0 = (int)std::lround(p->convertFrom0to1(startV));
                set(p, juce::jlimit(lo, hi, v0 + (int)std::lround(dy / px)));
            } else {                                 /* many: the travel in 220 pixels (fine: 900) */
                float v = juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 900.0f : 220.0f));
                set(p, (int)std::lround(p->convertFrom0to1(v)));
            }
        } else                                       /* a continuous one (VOLUME): its travel in 220 pixels */
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 900.0f : 220.0f)));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        if (target && !stepped)
            if (auto *p = target())
                p->endChangeGesture();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d == 0)
            return;
        if (!target || stepped) {
            turn(d);
            return;
        }
        if (auto *p = target()) {
            if (onTouch)
                onTouch(p);
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                int range = ip->getRange().getEnd() - ip->getRange().getStart();
                int step = range > 300 ? 8 : 1;
                p->beginChangeGesture();
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d * step));
                p->endChangeGesture();
            } else {
                p->beginChangeGesture();
                p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + (float)d * 0.01f));
                p->endChangeGesture();
            }
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !target || stepped)
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }

private:
    void turn(int n)
    {
        if (onTurn) {
            onTurn(n);
            return;
        }
        if (auto *p = target())
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                if (onTouch)
                    onTouch(p);
                p->beginChangeGesture();
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + n));
                p->endChangeGesture();
            }
    }
    void set(juce::RangedAudioParameter *p, int v) { p->setValueNotifyingHost(p->convertTo0to1((float)v)); }
    Panel &panel;
    Target target;
    std::function<void(juce::RangedAudioParameter *)> onTouch;
    std::function<void(int)> onTurn;
    KnobKind kind, shownKind, bodyKind;
    float shownPos = -1.0f, startY = 0.0f, acc = 0.0f, bodyScale = 0.0f, startV = 0.0f;
    bool rightClick = false;
    juce::Image body;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = target ? target() : nullptr; return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on) : onPress(std::move(press)), isOn(std::move(on))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it sets (none: a function key) */
    float fw = BW, fh = BH;                                /* its key's size (PROGRAM SELECT's are small and square) */
    bool key = false;                                     /* a program key (0-9): PROBLEM 6's stepped key with its LED */
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(fw, fh); }
    void paint(juce::Graphics &g) override
    {
        if (key) {
            p6p::drawKeycap(g, cap(), lit, true, down, isMouseOver(), true);
            return;
        }
        p6p::drawButtonLight(g, cap(), lit, down, isMouseOver());   /* (its body is in the panel's picture) */
    }
    bool hitTest(int x, int y) override
    {
        return cap().expanded(5.0f, 5.0f).contains((float)x, (float)y);
    }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!down)
            return;
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    bool lit = false, down = false;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* ----------------------------------------------------------------------------- LEDs --- */
class Leds : public juce::Component, public Panel::Live
{
public:
    Leds(std::vector<juce::Point<float>> at, std::function<float(int)> level, std::function<void(int)> pick = {})
        : pts(std::move(at)), level(std::move(level)), pick(std::move(pick)), shown(pts.size(), -1.0f)
    {
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it chooses (none: it only shows) */
    const std::vector<juce::Point<float>> &points() const { return pts; }   /* (in the panel's units) */
    void moveBy(float dy)                                   /* (its LEDs with it: they are kept in the panel's places) */
    {
        for (auto &q : pts)
            q.y += dy;
        setTopLeftPosition(getX(), getY() + (int)std::lround(dy));
    }
    void paint(juce::Graphics &g) override
    {
        for (size_t i = 0; i < pts.size(); i++)
            p6p::drawLed(g, pts[i] - getPosition().toFloat(), 3.0f, shown[i]);
    }
    void poll() override
    {
        bool ch = false;
        for (size_t i = 0; i < pts.size(); i++) {
            float v = std::round(juce::jlimit(0.0f, 1.0f, level((int)i)) * 16.0f) / 16.0f;
            if (v != shown[i]) {
                shown[i] = v;
                ch = true;
            }
        }
        if (ch)
            repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr) || !pick)
            return;
        float best = 1e9f;
        int bi = 0;
        for (size_t i = 0; i < pts.size(); i++) {
            float d = (pts[i] - getPosition().toFloat()).getDistanceFrom(e.position);
            if (d < best) {
                best = d;
                bi = (int)i;
            }
        }
        pick(bi);
    }
    void fit()
    {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;   /* (a union of empty rectangles stays empty: by hand) */
        for (auto &p : pts) {
            x0 = juce::jmin(x0, p.x);
            y0 = juce::jmin(y0, p.y);
            x1 = juce::jmax(x1, p.x);
            y1 = juce::jmax(y1, p.y);
        }
        setBounds(juce::Rectangle<float>(x0, y0, x1 - x0, y1 - y0).expanded(16.0f).toNearestInt());
    }

private:
    std::vector<juce::Point<float>> pts;
    std::function<float(int)> level;
    std::function<void(int)> pick;
    std::vector<float> shown;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* --------------------------------------------------------------------- the program display --- */
class Seg : public juce::Component, public Panel::Live
{
public:
    Seg(Panel &p, std::function<juce::String()> what = {}, int digits = 3) : panel(p), custom(std::move(what)), n(digits) {}
    void poll() override
    {
        juce::String s = text();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        p6p::drawSegWindow(g, r);
        p6p::drawSegText(g, r.reduced(3.0f, 2.0f), last.upToFirstOccurrenceOf(".", false, false), n);
        p6p::drawSegGlass(g, r);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!custom && !e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }

private:
    juce::String text() const
    {
        if (custom)
            return custom();
        int pr = panel.proc.getCurrentProgram();
        bool fac = pr < NFACTORY;
        int idx = fac ? pr : pr - NFACTORY;
        /* as the OB-6 counts: three digits from 000 (the factory), yours from 100 */
        juce::String s = juce::String(fac ? idx : 100 + idx).paddedLeft('0', 3);
        return s + (panel.proc.edited() ? "." : "");
    }
    Panel &panel;
    std::function<juce::String()> custom;
    int n = 3;
    juce::String last;
};
} // namespace

/* ---------------------------------------------------------------------------------- OLED --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void poll() override
    {
        juce::String s = signature();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff000000));
        g.fillRoundedRectangle(r, 2.0f);
        auto in = r.reduced(7.0f, 5.0f);
        auto &proc = panel.proc;
        auto mono = [&](float h) { return font(Face::mono, h); };
        auto sans = [&](float h) { return font(Face::label, h); };
        bool transient = Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        auto page = panel.page;
        if (page == Panel::P_HOME && panel.msg.isNotEmpty() && transient) {
            g.setColour(col::oled);
            g.setFont(sans(15.0f));
            g.drawFittedText(panel.msg, in.toNearestInt(), Justification::centred, 3, 0.8f);
            return;
        }
        if (page == Panel::P_HOME) {
            /* the corners: BPM, CLK DIVIDE; ARP, EFFECT; the program large between */
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText("BPM", in.withHeight(12.0f), Justification::centredLeft, false);
            g.drawText("VALUE", in.withHeight(12.0f), Justification::centredRight, false);
            g.setColour(col::oled);
            g.setFont(mono(14.0f));
            auto row2 = in.withTrimmedTop(12.0f).withHeight(15.0f);
            g.drawText(String((int)std::lround(proc.bpmNow.load())), row2, Justification::centredLeft, false);
            g.drawText(DIVIDE_NAME[jlimit(0, NDIVIDE - 1, proc.value(P_DIVIDE))], row2, Justification::centredRight, false);
            auto mid = in.withTrimmedTop(30.0f).withTrimmedBottom(30.0f);
            if (panel.shownParam >= 0 || panel.shownGlobal) {
                String n, v;
                what(n, v);
                if (transient && !panel.shownGlobal && (panel.shownParam == P_O1_SHAPE || panel.shownParam == P_O2_SHAPE)) {
                    /* an oscillator's SHAPE: its name and value, and the wave it makes */
                    g.setFont(sans(12.5f));
                    auto head = mid.removeFromTop(14.0f);
                    g.drawText(n, head, Justification::centredLeft, true);
                    g.drawText(v, head, Justification::centredRight, true);
                    f5::OWave w;
                    bool two = panel.shownParam == P_O2_SHAPE;
                    w.set((float)proc.value(panel.shownParam) / 127.0f, (float)proc.value(two ? P_O2_PW : P_O1_PW) / 127.0f, two);
                    std::vector<float> ys(160);
                    for (size_t i = 0; i < ys.size(); i++) {
                        float ph = std::fmod((float)i / (float)ys.size() * 2.0f, 1.0f);   /* two cycles */
                        ys[i] = w.at(ph);
                    }
                    trace(g, mid.reduced(2.0f, 2.0f), ys, 1.0f);
                } else if (transient) {
                    g.setFont(sans(12.5f));
                    g.drawText(n, mid.removeFromTop(14.0f), Justification::centred, true);
                    g.setFont(sans(v.length() > 11 ? 16.0f : 21.0f));
                    g.drawFittedText(v, mid.toNearestInt(), Justification::centred, 1, 0.6f);
                } else
                    nameAndScope(g, mid);
            } else
                nameAndScope(g, mid);
            auto bot = in.withTrimmedTop(in.getHeight() - 28.0f);
            g.setFont(mono(13.0f));
            g.setColour(proc.value(P_ARP_ON) ? col::oled : col::oledDim);
            g.drawText(PARAMS[P_ARP_MODE].choice[jlimit(0, NARPMODE - 1, proc.value(P_ARP_MODE))], bot.withHeight(15.0f), Justification::centredLeft, false);
            g.setColour(proc.value(P_FX_ON) ? col::oled : col::oledDim);
            g.drawText(String(FXTYPE_SHORT[jlimit(0, NFXTYPE - 1, proc.value(P_FXA_TYPE))]) + " > " + FXTYPE_SHORT[jlimit(0, NFXTYPE - 1, proc.value(P_FXB_TYPE))],
                       bot.withHeight(15.0f), Justification::centredRight, false);
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText("ARP", bot.withTrimmedTop(15.0f), Justification::centredLeft, false);
            g.drawText("EFFECTS A > B", bot.withTrimmedTop(15.0f), Justification::centredRight, false);
            return;
        }
        if (page == Panel::P_SEQ) {
            auto s = proc.seqCopy();
            bool rec = proc.recording.load();
            int st = rec ? proc.recStepNow.load() : jmax(0, proc.seqStepNow.load());
            g.setColour(col::oled);
            g.setFont(sans(13.5f));
            String head = rec ? (proc.value(P_SEQ_PLAY) ? "TRANSPOSE: play a key" : "RECORD") : "SEQUENCER";
            g.drawText(head, in.removeFromTop(16.0f), Justification::centredLeft, true);
            g.setFont(mono(13.0f));
            g.drawText("Step " + String(st + 1) + " / " + String(jmax<int>(s.length, rec ? st + 1 : 1)) +
                           (proc.seqTransNow.load() ? "  T" + String(proc.seqTransNow.load() > 0 ? "+" : "") + String(proc.seqTransNow.load()) : String()),
                       in.removeFromTop(16.0f), Justification::centredLeft, false);
            static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            int show = rec && st > 0 ? st - 1 : st;
            String notes;
            for (int k = 0; k < SEQ_NOTES; k++) {
                int n = s.note[show % SEQ_STEPS][k];
                if (n == PN_TIE && k == 0)
                    notes = "tie";
                else if (n >= 2)
                    notes += String(N[(n - 2) % 12]) + String((n - 2) / 12 - 2) + " ";
            }
            g.drawFittedText(notes.isEmpty() ? String("rest") : notes, in.removeFromTop(30.0f).toNearestInt(), Justification::centredTop, 2, 0.7f);
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText(rec ? "program: rest   write: tie" : "PLAY starts, RECORD records", in, Justification::centredLeft, true);
            return;
        }
        /* a page of lines: the one in hand large */
        auto es = panel.entries();
        if (es.empty())
            return;
        int it = jlimit(0, (int)es.size() - 1, panel.item);
        String title = page == Panel::P_PROGRAM ? "PROGRAM" : "GLOBALS";
        g.setColour(col::oledDim);
        g.setFont(sans(11.0f));
        g.drawText(title, in.removeFromTop(13.0f), Justification::centredLeft, false);
        g.setColour(col::oled);
        g.setFont(sans(14.0f));
        g.drawText(String(it + 1) + ". " + es[(size_t)it].label, in.removeFromTop(18.0f), Justification::centredLeft, true);
        auto &e = es[(size_t)it];
        int v = e.get();
        g.setFont(sans(22.0f));
        g.drawFittedText(e.text ? e.text(v) : String(v), in.removeFromTop(32.0f).toNearestInt(), Justification::centred, 1, 0.6f);
        if (it + 1 < (int)es.size()) {
            g.setColour(col::oledDim);
            g.setFont(sans(11.5f));
            g.drawText(String(it + 2) + ". " + es[(size_t)it + 1].label, in, Justification::centredLeft, true);
        }
    }
    /* the glass over it (as on PROBLEM 6): the room's window out of focus, the lamp's soft diagonal band, the top a touch
       brighter, its lip lit, its foot in the bezel's shadow; a little dust */
    void paintOverChildren(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(r, 2.0f);
        g.reduceClipRegion(clip);
        const float w = r.getWidth(), h = r.getHeight();
        {   /* the window, far out of focus: a soft cool glow at the top right, no edges */
            float cx = r.getX() + w * 0.74f, cy = r.getY() + h * 0.05f;
            ColourGradient win(Colour(0xffe6efff).withAlpha(0.10f), cx, cy, Colour(0xffe6efff).withAlpha(0.0f), cx + w * 0.30f, cy, true);
            win.addColour(0.45, Colour(0xffe6efff).withAlpha(0.05f));
            g.setGradientFill(win);
            g.fillEllipse(Rectangle<float>(w * 0.62f, h * 0.9f).withCentre({cx, cy}));
        }
        {   /* the lamp's sheen: a wide diagonal band, its edges fading out softly */
            Graphics::ScopedSaveState s2(g);
            g.addTransform(AffineTransform::shear(-0.55f, 0.0f).translated(h * 0.55f * 0.5f + r.getY() * 0.55f, 0.0f));
            float bx = r.getX() + w * 0.30f, bw = w * 0.30f;
            ColourGradient bg(Colours::white.withAlpha(0.0f), bx - bw * 0.5f, 0.0f, Colours::white.withAlpha(0.0f), bx + bw * 0.5f, 0.0f, false);
            bg.addColour(0.30, Colours::white.withAlpha(0.025f));
            bg.addColour(0.50, Colours::white.withAlpha(0.06f));
            bg.addColour(0.70, Colours::white.withAlpha(0.025f));
            g.setGradientFill(bg);
            g.fillRect(Rectangle<float>(bx - bw * 0.5f, r.getY(), bw, h));
        }
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + h * 0.5f, false));
        g.fillRect(r);
        g.setColour(Colours::white.withAlpha(0.16f));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, r.getBottom(), Colours::transparentBlack, 0.0f, r.getBottom() - 4.0f, false));
        g.fillRect(r.withTop(r.getBottom() - 4.0f));
        Random rnd(4711);                              /* a little dust, mostly near the edges */
        for (int i = 0; i < 26; i++) {
            float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h;
            float edge = jmin(jmin(x - r.getX(), r.getRight() - x), jmin(y - r.getY(), r.getBottom() - y));
            if (edge > 18.0f && rnd.nextFloat() < 0.7f)
                continue;
            float s = rnd.nextFloat() < 0.9f ? 0.6f + rnd.nextFloat() * 0.6f : 1.3f + rnd.nextFloat() * 0.8f;
            g.setColour(Colours::white.withAlpha(0.10f + rnd.nextFloat() * 0.14f));
            g.fillEllipse(x, y, s, s * (0.7f + rnd.nextFloat() * 0.5f));
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d)
            panel.valueTurn(d);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        /* a right click: the host's menu for the parameter on show */
        if (hostMenu(*this, e, panel.shownGlobal ? panel.shownGlobal : panel.shownParam >= 0 ? panel.proc.param(panel.shownParam) : nullptr))
            return;
        dragged = false;
        dragFrom = 0;
        if (panel.page == Panel::P_HOME)
            panel.programMenu(getScreenBounds());
        else if (panel.page != Panel::P_SEQ)
            panel.entryMenu(getScreenBounds());
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragFrom == 0)
            return;
        int px = e.mods.isShiftDown() ? 8 : 2;  /* 2 px a step; shift for fine */
        int steps = (dragFrom - e.getPosition().y) / px;
        if (steps != 0) {
            panel.valueTurn(steps);
            dragFrom -= steps * px;
            dragged = true;
        }
    }
private:
    int dragFrom = 0;
    bool dragged = false;
    /* the program's name; while it sounds, the output's scope under it */
    void nameAndScope(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        auto &proc = panel.proc;
        if (proc.scopeLevel.load() < 0.0005f) {
            name(g, mid);
            return;
        }
        g.setColour(col::oled);
        g.setFont(font(Face::label, 15.0f));
        g.drawFittedText(proc.programName(), mid.removeFromTop(17.0f).toNearestInt(), juce::Justification::centred, 1, 0.65f);
        std::vector<float> ys(ObmProcessor::SCOPE_N);
        float pk = 0.0f;
        for (size_t i = 0; i < ys.size(); i++) {
            ys[i] = proc.scope[i].load(std::memory_order_relaxed);
            pk = std::max(pk, std::fabs(ys[i]));
        }
        trace(g, mid.reduced(2.0f, 1.0f), ys, 1.0f / std::max(0.05f, pk));   /* (scaled to fill it: a quiet sound shows too) */
    }
    /* a wave drawn across r (values -1..1 times gain), one line */
    static void trace(juce::Graphics &g, juce::Rectangle<float> r, const std::vector<float> &ys, float gain)
    {
        if (ys.size() < 2) return;
        juce::Path p;
        for (size_t i = 0; i < ys.size(); i++) {
            float x = r.getX() + r.getWidth() * (float)i / (float)(ys.size() - 1);
            float y = r.getCentreY() - juce::jlimit(-1.0f, 1.0f, ys[i] * gain) * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(col::oledDim);
        g.fillRect(r.getX(), r.getCentreY() - 0.25f, r.getWidth(), 0.5f);
        g.setColour(col::oled);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void name(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        g.setColour(col::oled);
        g.setFont(font(Face::label, 20.0f));
        g.drawFittedText(panel.proc.programName(), mid.toNearestInt(), juce::Justification::centred, 1, 0.65f);
    }
    void what(juce::String &name, juce::String &val) const
    {
        if (panel.shownGlobal) {
            name = panel.shownGlobal->getName(30);
            val = panel.shownGlobal->getCurrentValueAsText();
            return;
        }
        int p = panel.shownParam;
        name = PARAMS[p].name;
        if (p == P_FXA_P1 || p == P_FXA_P2)
            name = juce::String("A ") + FXTYPE_SHORT[panel.proc.value(P_FXA_TYPE)] + " " + fxKnobName(panel.proc.value(P_FXA_TYPE), p - P_FXA_P1);
        if (p == P_FXB_P1 || p == P_FXB_P2)
            name = juce::String("B ") + FXTYPE_SHORT[panel.proc.value(P_FXB_TYPE)] + " " + fxKnobName(panel.proc.value(P_FXB_TYPE), p - P_FXB_P1);
        val = panel.valueText(p, panel.proc.value(p));
    }
    juce::String signature() const
    {
        auto &proc = panel.proc;
        bool transient = juce::Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        juce::String s;
        s << (int)panel.page << "|" << panel.item << "|" << proc.getCurrentProgram() << "|" << (int)std::lround(proc.bpmNow.load()) << "|"
          << (int)transient << "|" << panel.shownParam << "|" << panel.msg << "|"
          << proc.value(P_DIVIDE) << proc.value(P_ARP_MODE) << proc.value(P_ARP_ON) << proc.value(P_FXA_TYPE) << proc.value(P_FXB_TYPE)
          << proc.value(P_FX_ON);
        juce::String n, v;
        if (panel.page == Panel::P_HOME) {
            if (panel.shownParam >= 0 || panel.shownGlobal)
                what(n, v);
            s << n << v << proc.programName();
            if (proc.scopeLevel.load() >= 0.0005f || panel.shownParam == P_O1_SHAPE || panel.shownParam == P_O2_SHAPE)
                s << "|" << proc.scopeSeq.load();          /* (the scope moves: repaint) */
        } else if (panel.page == Panel::P_SEQ) {
            auto sd = proc.seqCopy();
            uint64_t h = 1469598103934665603ull;
            for (size_t i = 0; i < sizeof sd; i++)
                h = (h ^ reinterpret_cast<const uint8_t *>(&sd)[i]) * 1099511628211ull;
            s << (juce::int64)h << proc.seqStepNow.load() << "|" << proc.recStepNow.load() << (int)proc.recording.load()
              << proc.seqTransNow.load() << proc.value(P_SEQ_PLAY);
        } else {
            for (auto &e : panel.entries())
                s << e.get() << ",";
        }
        return s;
    }
    Panel &panel;
    juce::String last;
};

/* ============================================================================ the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *lv = dynamic_cast<Live *>(raw))
        live.push_back(lv);
    parts.push_back(std::move(c));
    return raw;
}

Panel::ObmPanel(ObmProcessor &p) : proc(p)
{
    f5ui::printScale = 1.2f;             /* (the desktop panel's legends: larger, readable on a 1080p screen) */
    setLookAndFeel(&look);
    setSize(W, H);
    bank = bankOf(proc.getCurrentProgram());
    build();
    for (auto *c : getChildren()) {           /* (each control to its band's place) */
        if (firstOrder)
            break;
        auto b = c->getBounds();
        const float dy = bandShift((float)b.getCentreY());
        if (auto *l = dynamic_cast<Leds *>(c))
            l->moveBy(dy);
        else
            c->setTopLeftPosition(b.getX(), b.getY() + (int)dy);
    }
    startTimerHz(30);
}
Panel::~ObmPanel()
{
    stopTimer();
    if (dialog != nullptr)                       /* (an open WRITE dialog goes with the editor: it uses its look) */
        delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

juce::String Panel::valueText(int p, int v) const
{
    char t[40];
    bool synced = false;
    int fxType = proc.value(p == P_FXB_P1 || p == P_FXB_P2 ? P_FXB_TYPE : P_FXA_TYPE);
    if (p == P_LFO_FREQ)
        synced = proc.value(P_LFO_SYNC) != 0;
    if (p == P_FXA_P1)
        synced = proc.value(P_FXA_SYNC) != 0;
    if (p == P_FXB_P1)
        synced = proc.value(P_FXB_SYNC) != 0;
    paramText(p, v, t, sizeof t, synced, fxType);
    return juce::String(t);
}

void Panel::message(const juce::String &m)
{
    msg = m;
    shownParam = -1;
    shownGlobal = nullptr;
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    page = P_HOME;
}

void Panel::touch(int p)
{
    shownParam = p;
    shownGlobal = nullptr;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}
void Panel::touchGlobal(juce::RangedAudioParameter *p)
{
    shownGlobal = p;
    shownParam = -1;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}

int Panel::bankOf(int pr) const { return pr < NFACTORY ? pr / 10 : (pr - NFACTORY) / 10; }

void Panel::gotoProgram(int index)
{
    if (index < 0 || index >= proc.programCount())
        return;
    proc.setCurrentProgram(index);
    bank = bankOf(index);
    shownParam = -1;
    shownGlobal = nullptr;
    msg.clear();
    page = P_HOME;
}

/* the pages' lines */
std::vector<Panel::Entry> Panel::entries() const
{
    std::vector<Entry> es;
    auto *self = const_cast<Panel *>(this);
    auto pe = [&](int p, const char *label = nullptr) {
        Entry e;
        e.label = label ? label : PARAMS[p].name;
        e.lo = PARAMS[p].lo;
        e.hi = PARAMS[p].hi;
        e.get = [self, p] { return self->proc.value(p); };
        e.set = [self, p](int v) { self->proc.setValue(p, v); };
        e.text = [self, p](int v) { return self->valueText(p, v); };
        es.push_back(e);
    };
    switch (page) {
    case P_PROGRAM:
        /* what the OB-6 keeps behind a held button or in its globals, here per program */
        for (int p : std::initializer_list<int>{P_DIST, P_GLIDE_MODE, P_UNI_VOICES, P_UNI_KEYMODE, P_UNI_RETRIG, P_ARP_RELATCH,
                      P_PB_RANGE, P_PGM_VOL, P_SPLIT_POINT, P_VCM, P_FINISH})
            pe(p);
        break;
    case P_GLOBAL: {
        auto gp = [&](const char *id, const char *label) {
            auto *q = proc.apvts.getParameter(id);
            Entry e;
            e.label = label;
            auto *ip = dynamic_cast<juce::AudioParameterInt *>(q);
            auto *cp = dynamic_cast<juce::AudioParameterChoice *>(q);
            e.lo = ip ? ip->getRange().getStart() : 0;
            e.hi = ip ? ip->getRange().getEnd() : cp ? cp->choices.size() - 1 : 1;
            e.get = [q, ip, cp] { return ip ? ip->get() : cp ? cp->getIndex() : (q->getValue() > 0.5f ? 1 : 0); };
            e.set = [q, ip, cp](int v) {
                q->beginChangeGesture();
                if (ip)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else if (cp)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else
                    q->setValueNotifyingHost(v ? 1.0f : 0.0f);
                q->endChangeGesture();
            };
            e.text = [q, ip, cp](int v) { return (ip || cp) ? q->getText(q->convertTo0to1((float)v), 20) : q->getText(v ? 1.0f : 0.0f, 20); };
            es.push_back(e);
        };
        gp("voices", "Voices");
        gp("quality", "Quality (CPU)");
        gp("host_sync", "Host Sync");
        gp("transpose", "Transpose");
        gp("master_coarse", "Master Coarse");
        gp("master_fine", "Master Fine");
        {
            Entry e;
            e.label = "Window Size";
            e.lo = 5;
            e.hi = 16;
            e.get = [self] { return (int)std::lround(self->proc.uiScale.load() * 10.0f); };
            e.set = [self](int v) {
                if (auto *ed = self->findParentComponentOfClass<ObmEditor>())
                    ed->setSize((int)std::lround(W * v / 10.0), (int)std::lround(H * v / 10.0));
            };
            e.text = [](int v) { return juce::String(v * 10) + " %"; };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Compare (the saved sound)";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.compare ? 1 : 0; };
            e.set = [self](int v) { self->proc.setCompare(v != 0); };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "MPE";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.mpeOn.load() ? 1 : 0; };
            e.set = [self](int v) { self->proc.mpeOn = v != 0; };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Panic (all notes off)";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->proc.command(ObmProcessor::C_PANIC); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Init Patch";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->gotoProgram(0); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        break;
    }
    default: break;
    }
    return es;
}

void Panel::openPage(Page p, int at)
{
    page = p;
    item = at;
    msg.clear();
}

void Panel::selectTurn(int d)
{
    if (page == P_HOME) {
        openPage(P_PROGRAM);
        return;
    }
    if (page == P_SEQ) {
        if (d < 0)
            proc.command(ObmProcessor::C_BACK);
        return;
    }
    auto es = entries();
    item = juce::jlimit(0, juce::jmax(0, (int)es.size() - 1), item + d);
}

void Panel::valueTurn(int d)
{
    if (page == P_HOME) {
        if (shownGlobal) {
            shownGlobal->beginChangeGesture();
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(shownGlobal))
                shownGlobal->setValueNotifyingHost(shownGlobal->convertTo0to1((float)(ip->get() + d)));
            else
                shownGlobal->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, shownGlobal->getValue() + 0.01f * (float)d));
            shownGlobal->endChangeGesture();
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else if (shownParam >= 0) {
            int range = PARAMS[shownParam].hi - PARAMS[shownParam].lo;
            proc.setValue(shownParam, proc.value(shownParam) + d * (range > 300 ? 4 : 1));
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else
            gotoProgram(((proc.getCurrentProgram() + d) % proc.programCount() + proc.programCount()) % proc.programCount());
        return;
    }
    if (page == P_SEQ)
        return;
    auto es = entries();
    if (es.empty())
        return;
    auto &e = es[(size_t)juce::jlimit(0, (int)es.size() - 1, item)];
    e.set(juce::jlimit(e.lo, e.hi, e.get() + d));
}

void Panel::entryMenu(juce::Rectangle<int> screen)
{
    auto es = entries();
    if (es.empty())
        return;
    int it = juce::jlimit(0, (int)es.size() - 1, item);
    auto e = es[(size_t)it];
    juce::PopupMenu m;
    m.addSectionHeader(e.label);
    int cur = e.get();
    if (e.hi - e.lo > 64) {                      /* a long range: in groups of 32 */
        for (int g0 = e.lo; g0 <= e.hi; g0 += 32) {
            juce::PopupMenu sub;
            int g1 = juce::jmin(e.hi, g0 + 31);
            for (int v = g0; v <= g1; v++)
                sub.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
            m.addSubMenu((e.text ? e.text(g0) : juce::String(g0)) + "  ..  " + (e.text ? e.text(g1) : juce::String(g1)), sub, true,
                         nullptr, cur >= g0 && cur <= g1);
        }
    } else {
        for (int v = e.lo; v <= e.hi; v++)
            m.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(200), [self, e](int r) {
        if (self && r > 0)
            e.set(e.lo + r - 1);
    });
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i).paddedLeft('0', 3) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSeparator();
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, juce::String(100 + u) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(260), [self](int r) {
        if (self && r == 900000)
            self->proc.mpeOn = !self->proc.mpeOn.load();
        else if (self && r > 0)
            self->gotoProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("WRITE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);   /* Folder, Import... */
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, ObmProcessor::programFolder(), ".obm", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1) {
                               int k = pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self);
                               if (k >= 0) {
                                   self->bank = self->bankOf(k);
                                   self->message("Written: U" + juce::String(k - NFACTORY + 1).paddedLeft('0', 2));
                               }
                           }
                       }),
                       true);
}

/* ------------------------------------------------------------------------------- the build --- */
namespace L
{
/* the places (panel units), as the OB-6's panel has them: MODULATION on the left (AFTERTOUCH, X-MOD, LFO); along the
 * top CLOCK, ARPEGGIATOR, SEQUENCER, EFFECTS; under them OSCILLATORS, MIXER, FILTER, ENVELOPES, OUTPUT; the bottom
 * strip: play and the programs */
constexpr float FACE_B = 618;                    /* the face's bottom (the lip under it) */
constexpr float TOPK = 90;                       /* the top strip's knobs */
constexpr float MK = 110, MB1 = 216, MB2 = 296, MB3 = 376;   /* MODULATION: its knobs, its three rows of buttons */
constexpr float AT[2] = {92, 164}, XM[3] = {248, 324, 0}, LF[3] = {428, 498, 572};
constexpr float LO1 = 252, LO2 = 376;            /* the lower right's two rows */
constexpr float V1[2] = {672, 752}, V2[3] = {840, 920, 1000};
constexpr float MX[2] = {1098, 1176};
constexpr float FL[3] = {1268, 1344, 1404};
constexpr float EV[6] = {1471, 1536, 1601, 1666, 1731, 1796};
constexpr float OUTX[2] = {1870, 1938};
constexpr float CLX[4] = {664, 728, 798, 868};   /* TAP TEMPO, BPM, its digits, VALUE */
constexpr float ARX[3] = {1032, 1096, 1162};     /* ON/OFF, OCTAVES, MODE */
constexpr float SQX[2] = {1286, 1338};
constexpr float FXX[8] = {1400, 1456, 1520, 1594, 1670, 1730, 1792, 1854};   /* ON, EFFECT, TYPE, digits, MIX, CLK SYNC, digits 1 2, knob 1 */
constexpr float FX2 = 1924;
constexpr float BR = 524;                        /* the bottom strip's buttons */
constexpr float SK = KD * 0.66f;                 /* its small knobs */
constexpr float PROG0 = 1142, PROGD = 42.0f;     /* PROGRAM SELECT: 0 .. 9 */
constexpr float progX(int i) { return PROG0 + PROGD * (float)i; }
constexpr float OLX = 1752, OLY = 474, OLW = 166, OLH = 100;
} // namespace L

void Panel::build()
{
    using juce::Rectangle;
    using namespace L;
    auto P = [this](int p) { return [this, p]() -> juce::RangedAudioParameter * { return proc.param(p); }; };
    auto touchP = [this](int p) { return [this, p](juce::RangedAudioParameter *) { touch(p); }; };
    auto place = [](juce::Component *c, float x, float y, float w, float h) { c->setBounds(Rectangle<float>(w, h).withCentre({x, y}).toNearestInt()); };
    auto knob = [&](float x, float y, int p, KnobKind k = KnobKind::pot, float size = KD) {
        auto *c = add<Knob>(*this, P(p), touchP(p), k);
        place(c, x, y, size, size);
        return c;
    };
    auto enc = [&](float x, float y, int p, float size = KD) {   /* a knob on a stepped parameter: a step a detent */
        auto *c = add<Knob>(*this, P(p), touchP(p), KnobKind::pot);
        c->stepped = true;
        place(c, x, y, size, size);
        return c;
    };
    auto encoder = [&](float x, float y, std::function<void(int)> f, float size) {
        auto *c = add<Knob>(*this, std::move(f));
        place(c, x, y, size, size);
        return c;
    };
    auto button = [&](float x, float y, std::function<void()> press, std::function<bool()> on) {
        auto *b = add<Btn>(std::move(press), std::move(on));
        place(b, x, y, BW * 2.2f, BH * 3.2f);
        return b;
    };
    auto leds = [&](std::vector<juce::Point<float>> pts, std::function<float(int)> lv, std::function<void(int)> pick = {}) {
        auto *l = add<Leds>(std::move(pts), std::move(lv), std::move(pick));
        l->fit();
        return l;
    };
    auto toggle = [this](int p) {
        return [this, p] {
            proc.setValue(p, proc.value(p) ? 0 : 1);
            touch(p);
        };
    };
    auto isOn = [this](int p) { return [this, p] { return proc.value(p) != 0; }; };
    auto tbtn = [&](float x, float y, int p) { button(x, y, toggle(p), isOn(p))->param = P(p); };
    auto glob = [this](const char *id) { return proc.apvts.getParameter(id); };
    auto gknob = [&](float x, float y, const char *id, float size) {
        auto *k = add<Knob>(*this, [glob, id] { return glob(id); }, [this](juce::RangedAudioParameter *q) { touchGlobal(q); });
        place(k, x, y, size, size);
        return k;
    };
    auto list = [&](float x, float y0, int n, int p, int col = 0) {   /* a column of LEDs for a choice (click one) */
        std::vector<juce::Point<float>> pts;
        for (int i = 0; i < n; i++)
            pts.push_back({x, y0 + 13.0f * (float)i});
        leds(pts, [this, p, col](int i) { return proc.value(p) == col + i ? 1.0f : 0.0f; },
             [this, p, col](int i) {
                 proc.setValue(p, col + i);
                 touch(p);
             })->param = P(p);
    };

    /* MODULATION: AFTERTOUCH */
    knob(128, MK, P_AT_AMT);
    tbtn(AT[0], MB1, P_AT_VCO1);
    tbtn(AT[1], MB1, P_AT_VCO2);
    tbtn(AT[0], MB2, P_AT_LFO);
    tbtn(AT[1], MB2, P_AT_AMP);
    tbtn(AT[0], MB3, P_AT_FFREQ);
    tbtn(AT[1], MB3, P_AT_FMODE);
    /* X-MOD */
    knob(XM[0], MK, P_XM_FENV);
    knob(XM[1], MK, P_XM_VCO2);
    tbtn(XM[0], MB1, P_XM_VCO1);
    tbtn(XM[1], MB1, P_XM_SHAPE1);
    tbtn(XM[0], MB2, P_XM_PW1);
    tbtn(XM[1], MB2, P_XM_NORMBP);
    tbtn(XM[0], MB3, P_XM_FFREQ);
    tbtn(XM[1], MB3, P_XM_FMODE);
    /* LFO: FREQUENCY, SHAPE (its five LEDs); LFO SYNC, INITIAL AMT; the six destinations */
    knob(LF[0], MK, P_LFO_FREQ);
    enc(LF[1], MK, P_LFO_SHAPE);
    list(548, MK - 28, NLFOSHAPE, P_LFO_SHAPE);
    tbtn(LF[0], MB1 - 6, P_LFO_SYNC);
    knob(LF[2] - 22, MB1 - 12, P_LFO_AMT);
    tbtn(LF[0], MB2, P_LFO_VCO1);
    tbtn(LF[1], MB2, P_LFO_VCO2);
    button(LF[2], MB2,                       /* PULSE WIDTH: off, 1, 2, both (its two LEDs) */
           [this] {
               int st = ((proc.value(P_LFO_PW1) ? 1 : 0) + (proc.value(P_LFO_PW2) ? 2 : 0) + 1) % 4;
               proc.setValue(P_LFO_PW1, st & 1);
               proc.setValue(P_LFO_PW2, st >> 1);
               touch(P_LFO_PW1);
           },
           [this] { return proc.value(P_LFO_PW1) || proc.value(P_LFO_PW2); })->param = P(P_LFO_PW1);
    leds({{LF[2] - 9.0f, MB2 - 17.0f}, {LF[2] + 9.0f, MB2 - 17.0f}}, [this](int i) { return proc.value(i ? P_LFO_PW2 : P_LFO_PW1) ? 1.0f : 0.0f; },
         [this](int i) {
             int p = i ? P_LFO_PW2 : P_LFO_PW1;
             proc.setValue(p, proc.value(p) ? 0 : 1);
             touch(p);
         })->param = P(P_LFO_PW1);
    tbtn(LF[0], MB3, P_LFO_AMP);
    tbtn(LF[1], MB3, P_LFO_FFREQ);
    tbtn(LF[2], MB3, P_LFO_FMODE);

    /* CLOCK: TAP TEMPO, BPM, its digits, VALUE (its ten LEDs) */
    button(CLX[0], TOPK,
           [this] {
               double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
               if (!taps.empty() && now - taps.back() > 2.0)
                   taps.clear();
               taps.push_back(now);
               if (taps.size() > 4)
                   taps.erase(taps.begin());
               if (taps.size() >= 2) {
                   double avg = (taps.back() - taps.front()) / (double)(taps.size() - 1);
                   proc.setValue(P_BPM, (int)std::lround(60.0 / avg));
                   touch(P_BPM);
               }
           },
           [this] { return proc.beatLed.load(); });
    knob(CLX[1], TOPK, P_BPM);
    add<Seg>(*this, [this] { return juce::String((int)std::lround(proc.bpmNow.load())); }, 3)->setBounds(Rectangle<float>(66, 36).withCentre({CLX[2], TOPK}).toNearestInt());
    enc(CLX[3], TOPK, P_DIVIDE);
    list(910, TOPK - 30, 5, P_DIVIDE);
    list(954, TOPK - 30, 5, P_DIVIDE, 5);
    /* ARPEGGIATOR: ON/OFF, OCTAVES (three LEDs), MODE (five LEDs) */
    tbtn(ARX[0], TOPK, P_ARP_ON);
    enc(ARX[1], TOPK, P_ARP_OCT);
    enc(ARX[2], TOPK, P_ARP_MODE);
    list(1202, TOPK - 30, NARPMODE, P_ARP_MODE);
    /* SEQUENCER: RECORD, PLAY */
    button(SQX[0], TOPK, [this] { proc.command(ObmProcessor::C_RECORD, proc.recording.load() ? 0 : 1); }, [this] { return proc.recording.load(); });
    tbtn(SQX[1], TOPK, P_SEQ_PLAY);
    /* EFFECTS: ON/OFF; EFFECT (A or B, its two LEDs); TYPE, MIX, CLK SYNC, 1, 2 on the slot chosen; the digits: A's and
     * B's types, the chosen one's 1 and 2 */
    {
        auto fx = [this](int off) { return [this, off]() -> juce::RangedAudioParameter * { return proc.param((fxSel ? P_FXB_TYPE : P_FXA_TYPE) + off); }; };
        auto fxTouch = [this](int off) { return [this, off](juce::RangedAudioParameter *) { touch((fxSel ? P_FXB_TYPE : P_FXA_TYPE) + off); }; };
        auto fknob = [&](float x, float y, int off, float size, bool step) {
            auto *c = add<Knob>(*this, fx(off), fxTouch(off), KnobKind::pot);
            c->stepped = step;
            place(c, x, y, size, size);
        };
        tbtn(FXX[0], TOPK, P_FX_ON);
        button(FXX[1], TOPK, [this] { fxSel = 1 - fxSel; }, [] { return false; });
        leds({{FXX[1] - 10.0f, TOPK - 22.0f}, {FXX[1] + 10.0f, TOPK - 22.0f}}, [this](int i) { return fxSel == i ? 1.0f : 0.0f; },
             [this](int i) { fxSel = i; });
        fknob(FXX[2], TOPK, 0, KD, true);
        auto typeOf = [this](int p) { return juce::String(FXTYPE_SHORT[juce::jlimit(0, NFXTYPE - 1, proc.value(p))]); };
        add<Seg>(*this, [typeOf] { return typeOf(P_FXA_TYPE); }, 3)->setBounds(Rectangle<float>(66, 30).withCentre({FXX[3], TOPK - 17.0f}).toNearestInt());
        add<Seg>(*this, [typeOf] { return typeOf(P_FXB_TYPE); }, 3)->setBounds(Rectangle<float>(66, 30).withCentre({FXX[3], TOPK + 17.0f}).toNearestInt());
        fknob(FXX[4], TOPK, 1, KD, false);
        button(FXX[5], TOPK,
               [this] {
                   int p = (fxSel ? P_FXB_TYPE : P_FXA_TYPE) + 4;
                   proc.setValue(p, proc.value(p) ? 0 : 1);
                   touch(p);
               },
               [this] { return proc.value((fxSel ? P_FXB_TYPE : P_FXA_TYPE) + 4) != 0; })->param = fx(4);
        auto val = [this](int off) { return [this, off] { return juce::String(proc.value((fxSel ? P_FXB_TYPE : P_FXA_TYPE) + off)).paddedLeft(' ', 3); }; };
        add<Seg>(*this, val(2), 3)->setBounds(Rectangle<float>(52, 30).withCentre({FXX[6], TOPK - 17.0f}).toNearestInt());
        add<Seg>(*this, val(3), 3)->setBounds(Rectangle<float>(52, 30).withCentre({FXX[6], TOPK + 17.0f}).toNearestInt());
        fknob(FXX[7], TOPK, 2, KD * 0.9f, false);
        fknob(FX2, TOPK, 3, KD * 0.9f, false);
    }

    /* OSCILLATORS: VCO 1 (FREQUENCY, SYNC; SHAPE, PULSE WIDTH), VCO 2 (FREQUENCY, DETUNE, LOW FREQ; SHAPE, PULSE
     * WIDTH, KEYBOARD) */
    knob(V1[0], LO1, P_O1_FREQ, KnobKind::bipolar);
    tbtn(V1[1], LO1, P_SYNC);
    knob(V1[0], LO2, P_O1_SHAPE);
    knob(V1[1], LO2, P_O1_PW);
    knob(V2[0], LO1, P_O2_FREQ, KnobKind::bipolar);
    knob(V2[1], LO1, P_O2_DETUNE);
    tbtn(V2[2], LO1, P_O2_LOFREQ);
    knob(V2[0], LO2, P_O2_SHAPE);
    knob(V2[1], LO2, P_O2_PW);
    tbtn(V2[2], LO2, P_O2_KEY);
    /* MIXER */
    knob(MX[0], LO1, P_O1_LEVEL);
    knob(MX[1], LO1, P_O2_LEVEL);
    knob(MX[0], LO2, P_SUB);
    knob(MX[1], LO2, P_NOISE);
    /* FILTER: FREQUENCY, RESONANCE; the mode (LP - NOTCH - HP), BP, TRACK (HALF, FULL) */
    knob(FL[0], LO1, P_CUTOFF);
    knob(FL[2] - 22.0f, LO1, P_RESO);
    knob(FL[0], LO2, P_FMODE);
    tbtn(FL[1], LO2, P_BP);
    button(FL[2], LO2,
           [this] {
               proc.setValue(P_TRACK, (proc.value(P_TRACK) + 1) % NTRACK);
               touch(P_TRACK);
           },
           [] { return false; })->param = P(P_TRACK);
    leds({{FL[2] - 13.0f, LO2 - 19.0f}, {FL[2] + 13.0f, LO2 - 19.0f}}, [this](int i) { return proc.value(P_TRACK) == i + 1 ? 1.0f : 0.0f; },
         [this](int i) {
             proc.setValue(P_TRACK, proc.value(P_TRACK) == i + 1 ? 0 : i + 1);
             touch(P_TRACK);
         })->param = P(P_TRACK);
    /* ENVELOPES: FILTER ENVELOPE over LOUDNESS ENVELOPE */
    {
        const int fe[5] = {P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, P_FE_AMT}, ae[5] = {P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, P_AE_AMT};
        for (int i = 0; i < 5; i++) {
            knob(EV[i], LO1, fe[i]);
            knob(EV[i], LO2, ae[i]);
        }
        tbtn(EV[5], LO1, P_FE_VEL);
        tbtn(EV[5], LO2, P_AE_VEL);
    }
    /* OUTPUT: PAN SPREAD, PRGM VOL; MASTER VOLUME, VOICES (6 / 12) */
    knob(OUTX[0], LO1, P_SPREAD);
    knob(OUTX[1], LO1, P_PGM_VOL);
    gknob(OUTX[0], LO2, "volume", KD);
    button(OUTX[1], LO2,
           [this, glob] {
               auto *q = glob("voices");
               q->beginChangeGesture();
               q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
               q->endChangeGesture();
               touchGlobal(q);
           },
           [] { return false; })->param = [glob] { return glob("voices"); };
    leds({{OUTX[1] - 10.0f, LO2 - 19.0f}, {OUTX[1] + 10.0f, LO2 - 19.0f}}, [glob](int i) { return (glob("voices")->getValue() > 0.5f) == (i == 1) ? 1.0f : 0.0f; },
         [this, glob](int i) {
             auto *q = glob("voices");
             q->beginChangeGesture();
             q->setValueNotifyingHost(i ? 1.0f : 0.0f);
             q->endChangeGesture();
             touchGlobal(q);
         })->param = [glob] { return glob("voices"); };

    /* the bottom strip */
    {
        auto tp = [this, glob](int d) {
            return [this, glob, d] {
                auto *q = glob("transpose");
                int v = juce::jlimit(-2, 2, (int)std::lround(q->convertFrom0to1(q->getValue())) + d);
                q->beginChangeGesture();
                q->setValueNotifyingHost(q->convertTo0to1((float)v));
                q->endChangeGesture();
                touchGlobal(q);
            };
        };
        button(76, BR, tp(-1), [] { return false; })->param = [glob] { return glob("transpose"); };
        button(190, BR, tp(1), [] { return false; })->param = [glob] { return glob("transpose"); };
        std::vector<juce::Point<float>> tpp;
        for (int i = 0; i < 5; i++)
            tpp.push_back({109.0f + 12.5f * (float)i, BR});
        leds(tpp, [glob](int i) {
            auto *q = glob("transpose");
            return (int)std::lround(q->convertFrom0to1(q->getValue())) == i - 2 ? 1.0f : 0.0f;
        })->param = [glob] { return glob("transpose"); };
        button(262, BR,                       /* WHL RANGE: the bend's range, 2 / 5 / 7 / 12 */
               [this] {
                   static const int R[4] = {2, 5, 7, 12};
                   int v = proc.value(P_PB_RANGE), k = 0;
                   while (k < 4 && R[k] <= v)
                       k++;
                   proc.setValue(P_PB_RANGE, R[k % 4]);
                   touch(P_PB_RANGE);
               },
               [] { return false; })->param = P(P_PB_RANGE);
        button(330, BR, [this] { proc.command(ObmProcessor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); });
        knob(398, BR - 4, P_GLIDE_RATE, KnobKind::pot, SK);
        tbtn(470, BR, P_GLIDE);
        button(548, BR,                       /* KEY MODE: low, high, last (unison's note priority) */
               [this] {
                   proc.setValue(P_UNI_KEYMODE, (proc.value(P_UNI_KEYMODE) + 1) % NKEYMODE);
                   touch(P_UNI_KEYMODE);
               },
               [] { return false; })->param = P(P_UNI_KEYMODE);
        knob(620, BR - 4, P_VINTAGE, KnobKind::pot, SK);
        button(690, BR,
               [this] {
                   if (proc.keysHeld.load() > 0) {   /* keys held: CHORD MEMORY (one key: cleared) */
                       proc.command(ObmProcessor::C_CHORD);
                       if (proc.keysHeld.load() > 1) {
                           proc.setValue(P_UNISON, 1);
                           message("Chord stored");
                       } else
                           message("Chord memory cleared");
                       return;
                   }
                   proc.setValue(P_UNISON, proc.value(P_UNISON) ? 0 : 1);
                   touch(P_UNI_VOICES);
               },
               isOn(P_UNISON))->param = P(P_UNISON);
        tbtn(756, BR, P_VINTAGE_MODE);
        auto split = [this](int p, int other) {
            return [this, p, other] {
                bool on = proc.value(p) == 0;
                proc.setValue(p, on ? 1 : 0);
                if (on)
                    proc.setValue(other, 0);
                touch(p);
            };
        };
        button(822, BR, split(P_SPLIT_2, P_SPLIT_1), isOn(P_SPLIT_2))->param = P(P_SPLIT_2);
        button(880, BR, split(P_SPLIT_1, P_SPLIT_2), isOn(P_SPLIT_1))->param = P(P_SPLIT_1);
        /* BANK: factory or yours; the program's number; TENS: the next ten; 0 .. 9 */
        button(950, BR,
               [this] {
                   bool fac = proc.getCurrentProgram() < NFACTORY;
                   if (fac) {
                       if (proc.userPrograms.empty())
                           message("No programs of your own yet:\nWRITE keeps one");
                       else
                           gotoProgram(NFACTORY);
                   } else
                       gotoProgram(0);
               },
               [this] { return proc.getCurrentProgram() >= NFACTORY; });
        add<Seg>(*this)->setBounds(Rectangle<float>(82, 42).withCentre({1018.0f, BR}).toNearestInt());
        button(1086, BR,
               [this] {
                   bool fac = proc.getCurrentProgram() < NFACTORY;
                   int n = fac ? NFACTORY : (int)proc.userPrograms.size(), banks = juce::jmax(1, (n + 9) / 10);
                   bank = (bank + 1) % banks;
                   message(juce::String(fac ? "FACTORY" : "YOUR") + " PROGRAMS " + juce::String(bank * 10) + "-" + juce::String(bank * 10 + 9) + ":\npick one with 0-9");
               },
               [] { return false; });
        for (int i = 0; i < 10; i++) {
            auto *pb = button(progX(i), BR + 2,
                   [this, i] {
                       bool fac = proc.getCurrentProgram() < NFACTORY;
                       int base = fac ? 0 : NFACTORY, n = fac ? NFACTORY : (int)proc.userPrograms.size();
                       int k = bank * 10 + i;
                       if (k < n)
                           gotoProgram(base + k);
                   },
                   [this, i] {
                       int pr = proc.getCurrentProgram();
                       return bankOf(pr) == bank && (pr < NFACTORY ? pr : pr - NFACTORY) % 10 == i;
                   });
            pb->key = true;
            pb->fw = 34.0f;
            pb->fh = 30.0f;
        }
        /* WRITE, GLOBALS, PROGRAM (the program's own settings); the display, SELECT and VALUE */
        button(1582, BR,
               [this] {
                   if (proc.recording.load() && !proc.value(P_SEQ_PLAY)) {   /* (recording: WRITE ties) */
                       proc.command(ObmProcessor::C_TIE);
                       return;
                   }
                   writeDialog();
               },
               [] { return false; });
        button(1640, BR, [this] { openPage(page == P_GLOBAL ? P_HOME : P_GLOBAL); }, [this] { return page == P_GLOBAL; });
        button(1700, BR,
               [this] {
                   if (proc.recording.load() && !proc.value(P_SEQ_PLAY)) {   /* (recording: PROGRAM puts a rest) */
                       proc.command(ObmProcessor::C_REST);
                       return;
                   }
                   openPage(page == P_PROGRAM ? P_HOME : P_PROGRAM);
               },
               [this] { return page == P_PROGRAM; });
        auto *o = add<Oled>(*this);
        o->setBounds(Rectangle<float>(OLX, OLY, OLW, OLH).toNearestInt());
        oledView = o;
        /* PHONE (on the lip, by the ?): the phone remote's QR code, lit while the remote is on */
        /* STUDIO (on the lip): everything on one screen for the mouse */
        button(1250, FACE_B + 23, [this] { if (onStudio) onStudio(); }, [] { return false; });
        button(1428, FACE_B + 23, [this] { proc.remote.showPanel(*this, juce::Rectangle<int>(48, 30).withCentre({1428, (int)FACE_B + 23})); },
               [this] { return proc.remote.isEnabled(); });
        encoder(1950, BR - 26, [this](int d) { selectTurn(d); }, SK * 0.92f);
        encoder(1950, BR + 30, [this](int d) { valueTurn(d); }, SK * 0.92f);
    }
}

/* ------------------------------------------------------------------------------ painting --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    paintBackgroundRaw(g, sc);
}

void Panel::paintBackgroundRaw(juce::Graphics &g, float sc)
{
    using namespace juce;
    using namespace L;
    juce::ignoreUnused(sc);
    const float cheek = 40.0f;
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    auto face = Rectangle<float>(cheek, 0.0f, (float)W - 2.0f * cheek, FACE_B);
    /* the face: the OB-6's deep blue-black, here a little lighter, finely powder coated; the lamp's fall-off on it */
    {
        g.setGradientFill(ColourGradient(Colour(0xff30343b), face.getX(), face.getY(), Colour(0xff25282e), face.getX(), face.getBottom(), false));
        g.fillRect(face);
        Random rnd(6);
        for (int i = 0; i < 26000; i++) {        /* (the powder coat's grain: fine, light and dark) */
            float x = face.getX() + rnd.nextFloat() * face.getWidth(), y = rnd.nextFloat() * face.getHeight();
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.025f + 0.03f * rnd.nextFloat()));
            g.fillRect(x, y, 0.8f, 0.8f);
        }
        rvart::lampFalloff(g, face);
    }
    /* the lip under the face: black, the maker's tag and the name on it */
    {
        auto lip = Rectangle<float>(cheek, FACE_B, (float)W - 2.0f * cheek, (float)H - FACE_B);
        g.setGradientFill(ColourGradient(Colour(0xff1a1b1d), 0.0f, lip.getY(), Colour(0xff0b0b0c), 0.0f, lip.getBottom(), false));
        g.fillRect(lip);
        g.setColour(Colours::white.withAlpha(0.10f));
        g.fillRect(lip.withHeight(1.0f));
        drawTag(g, Rectangle<float>(70.0f, FACE_B + 10.0f, 220.0f, 25.0f), Colour(0xffe8e8e4));
        drawLogo(g, Rectangle<float>(1560.0f, FACE_B + 9.0f, 380.0f, 30.0f), Colour(0xfff0f0ec));
        drawLegend(g, "STUDIO", Rectangle<float>(1150.0f, FACE_B + 16.0f, 72.0f, 14.0f), 10.0f, Justification::centredRight);
        drawLegend(g, "PHONE", Rectangle<float>(1340.0f, FACE_B + 16.0f, 60.0f, 14.0f), 10.0f, Justification::centredRight);
    }
    /* the walnut cheeks (PROBLEM 6's), their shadow on the panel */
    p6p::drawWoodCheek(g, all.withWidth(cheek), false, 1);
    p6p::drawWoodCheek(g, all.withLeft((float)W - cheek), true, 2);
    for (float x : {cheek, (float)W - cheek}) {
        bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.55f), x, 0.0f, Colours::transparentBlack, x + (left ? 12.0f : -12.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 12.0f, (float)H) : Rectangle<float>(x - 12.0f, 0.0f, 12.0f, (float)H));
    }

    const Colour cy(0xff35d6ec);
    auto C = [](float x, float y, float w, float h) { return Rectangle<float>(w, h).withCentre({x, y}); };
    printedLabels.clear();
    auto note = [&](Rectangle<float> box, const String &t, float size, bool left) {   /* (the legend's ink, for the check) */
        float h = legendSize(size), w = jmin(box.getWidth(), textWidth(font(Face::title, h).withExtraKerningFactor(0.03f), t));
        auto r = left ? box.withWidth(w) : box.withSizeKeepingCentre(w, box.getHeight());
        printedLabels.push_back({r.withSizeKeepingCentre(r.getWidth(), h * 0.78f), t});
    };
    auto label = [&](float x, float y, const String &t, float size = 10.5f) {
        drawLegend(g, t, C(x, y, 92.0f, 13.0f), size);
        note(C(x, y, 92.0f, 13.0f), t, size, false);
    };
    auto underK = [&](float x, float y, const String &t, float size = 10.5f) { label(x, y + 41.0f, t, size); };   /* under a knob */
    auto underB = [&](float x, float y, const String &t, float size = 9.5f) { label(x, y + 20.0f, t, size); };    /* under a button */
    auto small = [&](float x, float y, const String &t, float size = 8.5f, Justification j = Justification::centred) {
        if (j == Justification::centredLeft) {
            drawLegend(g, t, Rectangle<float>(x, y - 6.0f, 80.0f, 12.0f), size, j);
            note(Rectangle<float>(x, y - 6.0f, 80.0f, 12.0f), t, size, true);
        } else {
            drawLegend(g, t, C(x, y, 80.0f, 12.0f), size, j);
            note(C(x, y, 80.0f, 12.0f), t, size, false);
        }
    };
    /* the OB-6's pinstripes: thin lines across, here cyan; a title sits on its line, the line broken round it */
    printedLines.clear();
    auto hline = [&](float x0, float x1, float y, float a = 0.85f) {
        g.setColour(cy.withAlpha(a));
        g.fillRect(Rectangle<float>(x0, y - 0.6f, x1 - x0, 1.2f));
        printedLines.push_back(Rectangle<float>(x0, y - 0.6f, x1 - x0, 1.2f));
    };
    auto title = [&](float x0, float x1, float y, const String &t, float size = 13.0f) {
        auto f = font(Face::title, size).withExtraKerningFactor(0.08f);
        float tw = textWidth(f, t), cx = (x0 + x1) * 0.5f;
        hline(x0, cx - tw * 0.5f - 9.0f, y);
        hline(cx + tw * 0.5f + 9.0f, x1, y);
        g.setColour(col::legend);
        g.setFont(f);
        g.drawText(t, C(cx, y, tw + 20.0f, size + 6.0f), Justification::centred, false);
    };
    auto vline = [&](float x, float y0, float y1) {
        g.setColour(cy.withAlpha(0.55f));
        g.fillRect(Rectangle<float>(x - 0.6f, y0, 1.2f, y1 - y0));
        printedLines.push_back(Rectangle<float>(x - 0.6f, y0, 1.2f, y1 - y0));
    };
    /* the stripes between the rows (the OB-6's long lines), and the blocks' borders */
    for (float y : {442.0f, 448.0f})
        hline(52.0f, (float)W - 52.0f, y, 0.75f);
    for (float y : {594.0f, 600.0f})
        hline(52.0f, (float)W - 52.0f, y, 0.6f);
    vline(620.0f, 14.0f, 438.0f);
    hline(626.0f, (float)W - 52.0f, 148.0f, 0.75f);
    hline(626.0f, (float)W - 52.0f, 154.0f, 0.75f);

    /* MODULATION */
    title(52.0f, 616.0f, 24.0f, "MODULATION", 14.0f);
    title(56.0f, 200.0f, 50.0f, "AFTERTOUCH", 10.5f);
    title(206.0f, 366.0f, 50.0f, "X-MOD", 10.5f);
    title(388.0f, 612.0f, 50.0f, "LFO", 10.5f);
    for (float x : {203.0f, 383.0f})
        vline(x, 44.0f, 438.0f);
    underK(128, MK, "AMOUNT");
    small(128, MK - 41.0f, "0", 9.0f);
    underB(AT[0], MB1, "VCO 1"); underB(AT[1], MB1, "VCO 2");
    underB(AT[0], MB2, "LFO AMT"); underB(AT[1], MB2, "LOUDNESS");
    underB(AT[0], MB3, "FILTR FREQ"); underB(AT[1], MB3, "FILTR MODE");
    underK(XM[0], MK, "FILTER ENV"); underK(XM[1], MK, "VCO 2");
    small(XM[0], MK - 41.0f, "0", 9.0f); small(XM[1], MK - 41.0f, "0", 9.0f);
    underB(XM[0], MB1, "VCO 1"); underB(XM[1], MB1, "SHAPE 1");
    underB(XM[0], MB2, "PW 1"); underB(XM[1], MB2, "NORM-BP");
    underB(XM[0], MB3, "FILTR FREQ"); underB(XM[1], MB3, "FILTR MODE");
    underK(LF[0], MK, "FREQUENCY");
    underK(LF[1], MK, "SHAPE");
    {
        static const char *const SH[NLFOSHAPE] = {"SINE", "SAWTOOTH", "REV SAW", "SQUARE", "RANDOM"};
        for (int i = 0; i < NLFOSHAPE; i++)
            small(555.0f, MK - 28.0f + 13.0f * (float)i, SH[i], 8.0f, Justification::centredLeft);
    }
    underB(LF[0], MB1 - 6, "LFO SYNC");
    underK(LF[2] - 22.0f, MB1 - 12, "INITIAL AMT");
    underB(LF[0], MB2, "VCO 1"); underB(LF[1], MB2, "VCO 2"); underB(LF[2], MB2, "PULSE WIDTH", 8.5f);
    small(LF[2] - 9.0f, MB2 - 29.0f, "1", 8.0f); small(LF[2] + 9.0f, MB2 - 29.0f, "2", 8.0f);
    underB(LF[0], MB3, "AMP"); underB(LF[1], MB3, "FILTR FREQ"); underB(LF[2], MB3, "FILTR MODE");

    /* CLOCK, ARPEGGIATOR, SEQUENCER, EFFECTS */
    title(626.0f, 990.0f, 24.0f, "CLOCK", 12.0f);
    title(996.0f, 1252.0f, 24.0f, "ARPEGGIATOR", 12.0f);
    title(1258.0f, 1366.0f, 24.0f, "SEQUENCER", 12.0f);
    title(1372.0f, (float)W - 52.0f, 24.0f, "EFFECTS", 12.0f);
    for (float x : {993.0f, 1255.0f, 1369.0f})
        vline(x, 38.0f, 144.0f);
    underB(CLX[0], TOPK, "TAP TEMPO");
    underK(CLX[1], TOPK, "BPM");
    underK(CLX[3], TOPK, "VALUE");
    {
        static const char *const DV[NDIVIDE] = {"HALF", "QTR", "8TH", "8TH D", "8TH S", "8TH T", "16TH", "16TH S", "16TH T", "32ND"};
        for (int i = 0; i < 5; i++) {
            small(916.0f, TOPK - 30.0f + 13.0f * (float)i, DV[i], 7.5f, Justification::centredLeft);
            small(960.0f, TOPK - 30.0f + 13.0f * (float)i, DV[i + 5], 7.5f, Justification::centredLeft);
        }
        static const char *const AM[NARPMODE] = {"UP", "DOWN", "UP/DOWN", "RANDOM", "ASSIGN"};
        for (int i = 0; i < NARPMODE; i++)
            small(1208.0f, TOPK - 30.0f + 13.0f * (float)i, AM[i], 7.5f, Justification::centredLeft);
    }
    underB(ARX[0], TOPK, "ON/OFF");
    underK(ARX[1], TOPK, "OCTAVES");
    underK(ARX[2], TOPK, "MODE");
    underB(SQX[0], TOPK, "RECORD");
    underB(SQX[1], TOPK, "PLAY");
    underB(FXX[0], TOPK, "ON/OFF");
    underB(FXX[1], TOPK, "EFFECT");
    small(FXX[1] - 10.0f, TOPK - 34.0f, "A", 8.5f);
    small(FXX[1] + 10.0f, TOPK - 34.0f, "B", 8.5f);
    underK(FXX[2], TOPK, "TYPE");
    underK(FXX[4], TOPK, "MIX");
    underB(FXX[5], TOPK, "CLK SYNC");
    underK(FXX[7], TOPK - 2.0f, "1");
    underK(FX2, TOPK - 2.0f, "2");

    /* OSCILLATORS, MIXER, FILTER, ENVELOPES, OUTPUT */
    title(626.0f, 1044.0f, 176.0f, "OSCILLATORS", 13.0f);
    title(1050.0f, 1222.0f, 176.0f, "MIXER", 13.0f);
    title(1228.0f, 1434.0f, 176.0f, "FILTER", 13.0f);
    title(1440.0f, 1826.0f, 176.0f, "ENVELOPES", 13.0f);
    title(1832.0f, (float)W - 52.0f, 176.0f, "OUTPUT", 13.0f);
    for (float x : {1047.0f, 1225.0f, 1434.0f, 1829.0f})
        vline(x, 166.0f, 438.0f);
    small(712.0f, 199.0f, "VCO 1", 9.5f);
    small(920.0f, 199.0f, "VCO 2", 9.5f);
    vline(796.0f, 194.0f, 434.0f);
    underK(V1[0], LO1, "FREQUENCY"); small(V1[0], LO1 - 41.0f, "0", 9.0f);
    underB(V1[1], LO1, "SYNC");
    underK(V1[1], LO2, "PULSE WIDTH");
    underK(V2[0], LO1, "FREQUENCY"); small(V2[0], LO1 - 41.0f, "0", 9.0f);
    underK(V2[1], LO1, "DETUNE"); small(V2[1], LO1 - 41.0f, "0", 9.0f);
    underB(V2[2], LO1, "LOW FREQ");
    underK(V2[1], LO2, "PULSE WIDTH");
    underB(V2[2], LO2, "KEYBOARD");
    g.setColour(col::legend);
    drawWaveIcon(g, Rectangle<float>(V1[0] - 41.0f, LO2 + 22.0f, 13.0f, 8.0f), 1, 1.1f);
    drawWaveIcon(g, Rectangle<float>(V1[0] + 28.0f, LO2 + 22.0f, 13.0f, 8.0f), 6, 1.1f);
    drawWaveIcon(g, Rectangle<float>(V2[0] - 41.0f, LO2 + 22.0f, 13.0f, 8.0f), 0, 1.1f);
    drawWaveIcon(g, Rectangle<float>(V2[0] - 6.5f, LO2 - 48.0f, 13.0f, 8.0f), 1, 1.1f);
    drawWaveIcon(g, Rectangle<float>(V2[0] + 28.0f, LO2 + 22.0f, 13.0f, 8.0f), 6, 1.1f);
    small(V1[1], LO2 - 41.0f, "50%", 8.0f);
    small(V2[1], LO2 - 41.0f, "50%", 8.0f);
    underK(MX[0], LO1, "VCO 1"); underK(MX[1], LO1, "VCO 2");
    underK(MX[0], LO2, "SUB OCTAVE"); underK(MX[1], LO2, "NOISE");
    underK(FL[0], LO1, "FREQUENCY");
    underK(FL[2] - 22.0f, LO1, "RESONANCE");
    underK(FL[0], LO2, "MODE");
    small(FL[0] - 30.0f, LO2 + 27.0f, "LP", 8.0f);
    small(FL[0], LO2 - 41.0f, "NOTCH", 8.0f);
    small(FL[0] + 31.0f, LO2 + 27.0f, "HP", 8.0f);
    underB(FL[1], LO2, "BP");
    underB(FL[2], LO2, "TRACK");
    small(FL[2] - 14.0f, LO2 - 30.0f, "HALF", 7.5f);
    small(FL[2] + 15.0f, LO2 - 30.0f, "FULL", 7.5f);
    small((EV[0] + EV[5]) * 0.5f, 199.0f, "FILTER ENVELOPE", 9.5f);
    small((EV[0] + EV[5]) * 0.5f, 432.0f, "LOUDNESS ENVELOPE", 9.5f);
    {
        const char *nm[5] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE", "AMOUNT"};
        for (int i = 0; i < 5; i++) {
            underK(EV[i], LO1, nm[i]);
            underK(EV[i], LO2, nm[i]);
        }
        small(EV[4], LO1 - 41.0f, "0", 9.0f);
        underB(EV[5], LO1, "VELOCITY");
        underB(EV[5], LO2, "VELOCITY");
    }
    underK(OUTX[0], LO1, "PAN SPREAD", 9.0f);
    underK(OUTX[1], LO1, "PRGM VOL", 9.5f);
    underK(OUTX[0] + 4.0f, LO2, "MASTER VOL", 9.5f);
    underB(OUTX[1], LO2, "VOICES");
    small(OUTX[1] - 10.0f, LO2 - 30.0f, "6", 8.0f);
    small(OUTX[1] + 10.0f, LO2 - 30.0f, "12", 8.0f);

    /* the bottom strip */
    {
        static const char *const TP[5] = {"-2", "-1", "0", "+1", "+2"};
        for (int i = 0; i < 5; i++)
            small(109.0f + 12.5f * (float)i, BR - 13.0f, TP[i], 7.5f);
        label(133.0f, BR + 22.0f, "TRANSPOSE", 9.5f);
        underB(262, BR, "WHL RANGE");
        underB(330, BR, "HOLD");
        label(398.0f, BR + 29.0f, "RATE", 9.5f);
        underB(470, BR, "PORTAMENTO", 9.0f);
        underB(548, BR, "KEY MODE");
        label(620.0f, BR + 29.0f, "DETUNE", 9.5f);
        underB(690, BR, "UNISON");
        underB(756, BR, "VINTAGE");
        underB(822, BR, "-2 OCT");
        underB(880, BR, "-1 OCT");
        hline(806.0f, 896.0f, BR + 37.0f, 0.6f);
        label(851.0f, BR + 47.0f, "LOW SPLIT", 9.0f);
        underB(950, BR, "BANK");
        label(1018.0f, BR + 32.0f, "BANK PROGRAM", 9.0f);
        underB(1086, BR, "TENS");
        for (int i = 0; i < 10; i++)
            label(progX(i), BR + 29.0f, String(i), 10.0f);
        underB(1582, BR, "WRITE");
        underB(1640, BR, "GLOBALS");
        underB(1700, BR, "PROGRAM");
        {   /* the display's bezel */
            auto o = Rectangle<float>(OLX, OLY, OLW, OLH).expanded(5.0f);
            g.setColour(Colour(0xff0e0f11));
            g.fillRoundedRectangle(o, 4.0f);
            g.setColour(Colours::black);
            g.drawRoundedRectangle(o, 4.0f, 1.2f);
            g.setColour(Colours::white.withAlpha(0.08f));
            g.drawLine(o.getX() + 4.0f, o.getBottom() + 0.6f, o.getRight() - 4.0f, o.getBottom() + 0.6f, 1.0f);
        }
        small(1950.0f, BR - 1.0f, "SELECT", 7.5f);
        small(1950.0f, BR + 55.0f, "VALUE", 7.5f);
    }

    /* a few years of use (worn round the knobs played most), dust only between the parts; then the knobs and buttons
     * rendered with their shadows on the coat (PROBLEM 6's), each a little different */
    std::vector<Rectangle<float>> keepOut;
    std::vector<Point<float>> played;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            keepOut.push_back(c->getBounds().toFloat());
            if (auto *kn = dynamic_cast<Knob *>(c))
                if (kn->getWidth() >= (int)KD - 1 && played.size() < 8 && (c->getX() * 7 + c->getY()) % 5 == 0)
                    played.push_back(c->getBounds().toFloat().getCentre());
        }
    rvart::wear(g, face, 1.0f / jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), played, keepOut);
    int seed = 1;
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto o = c->getBounds().toFloat().getTopLeft();
        if (auto *kn = dynamic_cast<Knob *>(c)) {
            /* (the OB-6 prints no scale round its knobs) */
            juce::ignoreUnused(kn);   /* (the knob draws its body itself: it turns) */
        } else if (auto *b = dynamic_cast<Btn *>(c)) {
            if (!b->key)
                rvart::buttonBody(g, b->cap() + o, 1, false, seed++);
        }
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under the section zoom: the whole panel at the size without the zoom, the shown section sharp on top) */
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    /* (a moment's message gone: home again) */
    if (msg.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() * 0.001 - shownAt > SHOW_FOR + 0.8)
        msg.clear();
}

/* ============================================================================== the editor === */
ObmEditor::ObmEditor(ObmProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, ObmPanel::W, ObmPanel::H);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a section's name) */
    const double W = ObmPanel::W, H = ObmPanel::H;
    /* the window: never larger than the screen it opens on (a MacBook Air too); the first time as large as the screen
     * comfortably allows, after that as it was left */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.4, 1.6, fit);
    /* the size it was left at, read before the limits below resize the empty window (that resize would otherwise
     * overwrite it with the smallest size); a new instance: the size last used anywhere */
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("OBERBUERGERMEISTER", juce::jmin(1.0, juce::jmin(0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H)));
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "OBERBÜRGERMEISTER");
    addAndMakeVisible(help);
    help.place(0.74f, 0.962f, 0.016f);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    studio = std::make_unique<StudioView>(proc, panel);
    addChildComponent(*studio);
    studio->onPanel = [this] { showView(0); };
    panel.onStudio = [this] { showView(1); };
    if (proc.uiView.load() == 1)
        showView(1);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (studio != nullptr && studio->isParentOf(&c))
            return studio->tipAt(c, pt);
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Leds *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("OBERBUERGERMEISTER")) {
        welcome::Card::Info wi;
        wi.plugin = "OBERBUERGERMEISTER";
        wi.title = "OBERBÜRGERMEISTER";
        wi.glow = f5ui::col::cyan;
        for (int i = 1; i < f5::NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(f5::FACTORY[i].name).fromFirstOccurrenceOf("SIG ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<ObmEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

ObmEditor::~ObmEditor() { studio.reset(); }

void ObmEditor::showView(int v)
{
    proc.uiView = v;
    const bool st = v == 1;
    studio->setVisible(st);
    panel.setVisible(!st);
    help.setVisible(!st);
    resized();
}

void ObmEditor::resized()
{
    if (studio != nullptr) {
        studio->setBounds(0, 0, StudioView::W, StudioView::H);
        studio->setTransform(juce::AffineTransform::scale((float)getWidth() / (float)StudioView::W));
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.74f, 0.962f, 0.016f);
    float s = (float)getWidth() / (float)ObmPanel::W;
    zoom.resized();                          /* (the panel\'s scale, or the zoomed section\'s) */
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("OBERBUERGERMEISTER", (double)s);
}

/* the section zoom's sections: each frame and its name, as the panel's picture draws them */
juce::StringArray ObmPanel::layoutProblems()
{
    juce::StringArray out;
    {   /* (the background drawn once: its lines recorded) */
        juce::Image im(juce::Image::RGB, 8, 8, true);
        juce::Graphics g(im);
        g.addTransform(juce::AffineTransform::scale(8.0f / (float)W));
        paintBackgroundRaw(g, 1.0f);
    }
    struct Part { juce::String what; juce::Point<float> c; float r; juce::Rectangle<float> box; };
    std::vector<Part> parts;
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        juce::String nm = juce::String(typeid(*c).name()).fromLastOccurrenceOf("N", false, false) + " at " + juce::String((int)b.getCentreX()) + "," + juce::String((int)b.getCentreY());
        if (auto *k = dynamic_cast<Knob *>(c))
            parts.push_back({nm, b.getCentre(), (k->scaled() ? 0.45f : 0.36f) * b.getWidth(), {}});
        else if (auto *bt = dynamic_cast<Btn *>(c))
            parts.push_back({nm, {}, 0.0f, (bt->cap() + b.getPosition()).expanded(2.0f)});
        else if (auto *l = dynamic_cast<Leds *>(c)) {
            for (auto &q : l->points())                  /* (each LED: its body, not the glow's room) */
                parts.push_back({nm, {}, 0.0f, juce::Rectangle<float>(9.0f, 7.0f).withCentre(q)});
        }
        else if (dynamic_cast<szoom::Tab *>(c) == nullptr)   /* (a section's name: a click area over its title) */
            parts.push_back({nm, {}, 0.0f, b});
    }
    auto hits = [](const Part &p, juce::Rectangle<float> r) {
        if (p.r > 0.0f) {
            float x = juce::jlimit(r.getX(), r.getRight(), p.c.x), y = juce::jlimit(r.getY(), r.getBottom(), p.c.y);
            return p.c.getDistanceFrom({x, y}) < p.r;
        }
        return p.box.intersects(r);
    };
    for (auto &l : printedLines)
        for (auto &p : parts)
            if (hits(p, l))
                out.add("line " + l.toString() + " crosses " + p.what);
    for (size_t i = 0; i < printedLabels.size(); i++) {
        auto &a = printedLabels[i];
        for (auto &l : printedLines)
            if (a.first.intersects(l))
                out.add("legend '" + a.second + "' on a line " + l.toString());
        for (size_t j = i + 1; j < printedLabels.size(); j++)
            if (a.first.reduced(1.0f).intersects(printedLabels[j].first.reduced(1.0f)))
                out.add("legend '" + a.second + "' touches '" + printedLabels[j].second + "'");
        for (auto &p : parts) {
            Part q = p;
            if (q.r > 0.0f)
                q.r = q.r / 0.45f * 0.36f;   /* (a legend may sit by the scale's ticks, not on the knob) */
            if (hits(q, a.first.reduced(1.0f)))
                out.add("legend '" + a.second + "' on " + p.what);
        }
    }
    for (size_t i = 0; i < parts.size(); i++)
        for (size_t j = i + 1; j < parts.size(); j++) {
            auto &a = parts[i], &b = parts[j];
            bool o = a.r > 0.0f && b.r > 0.0f ? a.c.getDistanceFrom(b.c) < a.r + b.r - 2.0f
                   : a.r > 0.0f ? hits(a, b.box) : b.r > 0.0f ? hits(b, a.box) : a.box.intersects(b.box);
            if (o)
                out.add(a.what + " overlaps " + b.what);
        }
    return out;
}

std::vector<szoom::Section> ObmPanel::zoomSections()
{
    std::vector<szoom::Section> v;
    auto tab = [](float x0, float x1, float y, const char *t, float size) {
        auto f = font(Face::title, size).withExtraKerningFactor(0.08f);
        float tw = textWidth(f, t), cx = (x0 + x1) * 0.5f;
        return juce::Rectangle<float>(cx - tw * 0.5f - 4.0f, y - 9.0f, tw + 22.0f, 18.0f);
    };
    v.push_back({{52, 14, 566, 428}, tab(52, 616, 24, "MODULATION", 14.0f)});
    v.push_back({{626, 14, 364, 132}, tab(626, 990, 24, "CLOCK", 12.0f)});
    v.push_back({{996, 14, 256, 132}, tab(996, 1252, 24, "ARPEGGIATOR", 12.0f)});
    v.push_back({{1372, 14, 596, 132}, tab(1372, 1968, 24, "EFFECTS", 12.0f)});
    v.push_back({{626, 164, 418, 276}, tab(626, 1044, 176, "OSCILLATORS", 13.0f)});
    v.push_back({{1050, 164, 172, 276}, tab(1050, 1222, 176, "MIXER", 13.0f)});
    v.push_back({{1228, 164, 206, 276}, tab(1228, 1434, 176, "FILTER", 13.0f)});
    v.push_back({{1440, 164, 386, 276}, tab(1440, 1826, 176, "ENVELOPES", 13.0f)});
    v.push_back({{1832, 164, 136, 276}, tab(1832, 1968, 176, "OUTPUT", 13.0f)});
    return v;
}
