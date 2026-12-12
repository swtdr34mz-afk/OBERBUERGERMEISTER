/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER; the panel's frame from F1VE) */
#include "PluginEditor.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"

using namespace f5ui;
using namespace f5;
using Panel = ObmPanel;

namespace
{
constexpr float KD = 70.0f;                      /* a knob's size (with its scale) */
constexpr float BW = 34.0f, BH = 25.0f;          /* a button's */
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
    }
    bool stepped = false;                        /* an encoder bound to a parameter: each detent one step */

    void paint(juce::Graphics &g) override
    {
        /* the body drawn once at the screen's density and kept; only the line drawn each time */
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        auto r = getLocalBounds().toFloat();
        if (body.isNull() || sc != bodyScale || bodyKind != shownKind) {
            bodyScale = sc;
            bodyKind = shownKind;
            body = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), juce::jmax(1, (int)std::ceil(r.getHeight() * sc)), true);
            juce::Graphics bg(body);
            bg.addTransform(juce::AffineTransform::scale(sc));
            drawKnob(bg, r, shownKind, true);
            drawKnobWear(bg, r, shownKind, getX() * 31 + getY() * 17);
            if (auto *pa = getParentComponent())
                drawKnobLight(bg, r, shownKind, (float)getBounds().getCentreX() / (float)juce::jmax(1, pa->getWidth()),
                              (float)getBounds().getCentreY() / (float)juce::jmax(1, pa->getHeight()), getX() * 13 + getY() * 7);
        }
        g.drawImage(body, r, juce::RectanglePlacement::stretchToFit);
        drawKnobPointer(g, r, shownPos, shownKind);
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
    void paint(juce::Graphics &g) override
    {
        float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
        int k = (lit ? 1 : 0) | (down ? 2 : 0) | (isMouseOver() ? 4 : 0);
        auto r = getLocalBounds().toFloat();
        auto big = r;
        auto face = r.withSizeKeepingCentre(fw, fh);
        if (sc != cacheScale) {
            for (auto &c : cache)
                c = juce::Image();
            cacheScale = sc;
        }
        if (cache[k].isNull()) {
            cache[k] = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(big.getWidth() * sc)), juce::jmax(1, (int)std::ceil(big.getHeight() * sc)), true);
            juce::Graphics cg(cache[k]);
            cg.addTransform(juce::AffineTransform::scale(sc));
            /* (no two keys sit exactly alike: each a hair turned and moved, its own wear) */
            const int seed = getX() * 31 + getY() * 17;
            juce::Random rnd(seed);
            float ang = (rnd.nextFloat() - 0.5f) * 0.026f, ox = (rnd.nextFloat() - 0.5f) * 0.7f, oy = (rnd.nextFloat() - 0.5f) * 0.6f;
            cg.addTransform(juce::AffineTransform::rotation(ang, face.getCentreX(), face.getCentreY()).translated(ox, oy));
            drawButton(cg, face, lit, down, isMouseOver());
            drawButtonWear(cg, face.withTrimmedBottom(2.4f).reduced(1.0f), lit, seed);
        }
        g.drawImage(cache[k], big, juce::RectanglePlacement::stretchToFit);
    }
    bool hitTest(int x, int y) override
    {
        return getLocalBounds().toFloat().withSizeKeepingCentre(BW + 8.0f, BH + 8.0f).contains((float)x, (float)y);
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
    juce::Image cache[8];
    float cacheScale = 0.0f;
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
    void moveBy(float dy)                                   /* (its LEDs with it: they are kept in the panel's places) */
    {
        for (auto &q : pts)
            q.y += dy;
        setTopLeftPosition(getX(), getY() + (int)std::lround(dy));
    }
    void paint(juce::Graphics &g) override
    {
        for (size_t i = 0; i < pts.size(); i++)
            drawLed(g, pts[i] - getPosition().toFloat(), 7.0f, shown[i]);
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
    Seg(Panel &p) : panel(p) {}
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
        bool dots[3] = {false, false, last.endsWith(".")};
        drawSevenSeg(g, getLocalBounds().toFloat(), last.upToFirstOccurrenceOf(".", false, false), dots);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }

private:
    juce::String text() const
    {
        int pr = panel.proc.getCurrentProgram();
        bool fac = pr < NFACTORY;
        int idx = fac ? pr : pr - NFACTORY;
        /* as the OB-6 counts: three digits from 000 (the factory), yours from 100 */
        juce::String s = juce::String(fac ? idx : 100 + idx).paddedLeft('0', 3);
        return s + (panel.proc.edited() ? "." : "");
    }
    Panel &panel;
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
        for (int p : std::initializer_list<int>{P_GLIDE_MODE, P_UNI_VOICES, P_UNI_KEYMODE, P_UNI_RETRIG, P_ARP_RELATCH,
                      P_PB_RANGE, P_AT_DEST, P_AT_AMT, P_PGM_VOL, P_SPLIT_POINT, P_VINTAGE_MODE})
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
/* the places (panel units). The top band, on raised plates: OSCILLATORS, MIXER, FILTER, ENVELOPES. The middle band:
 * LFO, X-MOD, the display, CLOCK / ARPEGGIATOR / SEQUENCER, EFFECTS. The bottom row: play and the programs */
constexpr float T1 = 84, T2 = 186;               /* the plates' two rows */
constexpr float R1 = 360, R2 = 466;              /* the middle band's two rows */
constexpr float BOT = 590;                       /* the bottom row */
constexpr float SK = KD * 0.66f;                 /* the bottom row's small knobs */
constexpr float OSCX[6] = {135, 230, 325, 420, 512, 584};
constexpr float MIXX[2] = {682, 780};
constexpr float FRX = 896, FCX = 1000, FBX = 1104;
constexpr float ENVX[5] = {1262, 1380, 1498, 1616, 1734};
constexpr float ENV_VEL = 1846;
constexpr float LFOK = 104, LFOB = 182, LFOD[3] = {300, 372, 444};
constexpr float XMK = 542, XMD[3] = {624, 696, 768};
constexpr float PBL = 830, PBR = 1088, OLX = 870, OLY = 328, OLW = 178, OLH = 108, SELX = 914, VALX = 1004;
constexpr float CKX = 1162, ARX = 1236, OCX = 1314, SQX = 1386;
constexpr float FXX[6] = {1478, 1558, 1638, 1718, 1794, 1868};
constexpr float PROG0 = 1000, PROGD = 46.0f, PROGB = 25.0f;   /* PROGRAM SELECT: 0 .. 9 */
constexpr float progX(int i) { return PROG0 + PROGD * (float)i; }
constexpr float PNUM = 21.0f;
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
    auto enc = [&](float x, float y, int p) {         /* an encoder on a parameter: a step a detent */
        auto *c = add<Knob>(*this, P(p), touchP(p), KnobKind::encoder);
        c->stepped = true;
        place(c, x, y, KD * 0.92f, KD * 0.92f);
        return c;
    };
    auto encoder = [&](float x, float y, std::function<void(int)> f) {
        auto *c = add<Knob>(*this, std::move(f));
        place(c, x, y, KD * 0.92f, KD * 0.92f);
        return c;
    };
    auto button = [&](float x, float y, std::function<void()> press, std::function<bool()> on) {
        auto *b = add<Btn>(std::move(press), std::move(on));
        place(b, x, y, BW * 2.4f, BH * 2.6f);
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

    /* OSCILLATORS: VCO 1 over VCO 2 */
    knob(OSCX[0], T1, P_O1_FREQ, KnobKind::bipolar);
    knob(OSCX[2], T1, P_O1_SHAPE);
    knob(OSCX[3], T1, P_O1_PW);
    tbtn(OSCX[4], T1 + 15, P_SYNC);
    knob(OSCX[0], T2, P_O2_FREQ, KnobKind::bipolar);
    knob(OSCX[1], T2, P_O2_DETUNE);
    knob(OSCX[2], T2, P_O2_SHAPE);
    knob(OSCX[3], T2, P_O2_PW);
    tbtn(OSCX[4], T2 + 15, P_O2_LOFREQ);
    tbtn(OSCX[5], T2 + 15, P_O2_KEY);
    /* MIXER */
    knob(MIXX[0], T1, P_O1_LEVEL);
    knob(MIXX[1], T1, P_O2_LEVEL);
    knob(MIXX[0], T2, P_SUB);
    knob(MIXX[1], T2, P_NOISE);
    /* FILTER: RESONANCE over MODE, the big FREQUENCY, BP over TRACK (its two LEDs: HALF, FULL) */
    knob(FRX, T1, P_RESO);
    knob(FRX, T2, P_FMODE);
    knob(FCX, (T1 + T2) * 0.5f, P_CUTOFF, KnobKind::big, 150.0f);
    tbtn(FBX, T1 + 15, P_BP);
    button(FBX, T2 + 15,
           [this] {
               proc.setValue(P_TRACK, (proc.value(P_TRACK) + 1) % NTRACK);
               touch(P_TRACK);
           },
           [] { return false; })->param = P(P_TRACK);
    leds({{FBX - 14.0f, T2 - 22.0f}, {FBX + 14.0f, T2 - 22.0f}}, [this](int i) { return proc.value(P_TRACK) == i + 1 ? 1.0f : 0.0f; },
         [this](int i) {
             proc.setValue(P_TRACK, proc.value(P_TRACK) == i + 1 ? 0 : i + 1);
             touch(P_TRACK);
         })->param = P(P_TRACK);
    /* ENVELOPES: FILTER over LOUDNESS */
    {
        const int fe[5] = {P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, P_FE_AMT}, ae[5] = {P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, P_AE_AMT};
        for (int i = 0; i < 5; i++) {
            knob(ENVX[i], T1, fe[i]);
            knob(ENVX[i], T2, ae[i]);
        }
        tbtn(ENV_VEL, T1 + 15, P_FE_VEL);
        tbtn(ENV_VEL, T2 + 15, P_AE_VEL);
    }

    /* LFO: FREQUENCY over INITIAL AMT, SHAPE (its five LEDs) over SYNC, the six destinations */
    knob(LFOK, R1, P_LFO_FREQ);
    knob(LFOK, R2, P_LFO_AMT);
    button(LFOB, R1 + 15,
           [this] {
               proc.setValue(P_LFO_SHAPE, (proc.value(P_LFO_SHAPE) + 1) % NLFOSHAPE);
               touch(P_LFO_SHAPE);
           },
           [] { return false; })->param = P(P_LFO_SHAPE);
    {
        std::vector<juce::Point<float>> sp;
        for (int i = 0; i < NLFOSHAPE; i++)
            sp.push_back({218.0f, R1 - 34.0f + 17.0f * (float)i});
        leds(sp, [this](int i) { return proc.value(P_LFO_SHAPE) == i ? 1.0f : 0.0f; },
             [this](int i) {
                 proc.setValue(P_LFO_SHAPE, i);
                 touch(P_LFO_SHAPE);
             })->param = P(P_LFO_SHAPE);
    }
    tbtn(LFOB, R2 + 15, P_LFO_SYNC);
    tbtn(LFOD[0], R1 + 15, P_LFO_VCO1);
    tbtn(LFOD[1], R1 + 15, P_LFO_VCO2);
    /* PULSE WIDTH: off, 1, 2, both (its two LEDs) */
    button(LFOD[2], R1 + 15,
           [this] {
               int s = (proc.value(P_LFO_PW1) ? 1 : 0) + (proc.value(P_LFO_PW2) ? 2 : 0);
               s = (s + 1) % 4;
               proc.setValue(P_LFO_PW1, s & 1);
               proc.setValue(P_LFO_PW2, s >> 1);
               touch(P_LFO_PW1);
           },
           [this] { return proc.value(P_LFO_PW1) || proc.value(P_LFO_PW2); })->param = P(P_LFO_PW1);
    leds({{LFOD[2] - 12.0f, R1 - 20.0f}, {LFOD[2] + 12.0f, R1 - 20.0f}},
         [this](int i) { return proc.value(i ? P_LFO_PW2 : P_LFO_PW1) ? 1.0f : 0.0f; },
         [this](int i) {
             int p = i ? P_LFO_PW2 : P_LFO_PW1;
             proc.setValue(p, proc.value(p) ? 0 : 1);
             touch(p);
         })->param = P(P_LFO_PW1);
    tbtn(LFOD[0], R2 + 15, P_LFO_AMP);
    tbtn(LFOD[1], R2 + 15, P_LFO_FFREQ);
    tbtn(LFOD[2], R2 + 15, P_LFO_FMODE);
    /* X-MOD: its two sources, its six destinations */
    knob(XMK, R1, P_XM_FENV);
    knob(XMK, R2, P_XM_VCO2);
    tbtn(XMD[0], R1 + 15, P_XM_VCO1);
    tbtn(XMD[1], R1 + 15, P_XM_SHAPE1);
    tbtn(XMD[2], R1 + 15, P_XM_PW1);
    tbtn(XMD[0], R2 + 15, P_XM_FFREQ);
    tbtn(XMD[1], R2 + 15, P_XM_FMODE);
    tbtn(XMD[2], R2 + 15, P_XM_NORMBP);

    /* the display and its buttons: GLOBALS, PROGRAM, PHONE | COMPARE, WRITE, MPE; SELECT, VALUE; < > over it */
    {
        button(PBL, R1 - 22,
               [this] { openPage(page == P_GLOBAL ? P_HOME : P_GLOBAL); },
               [this] { return page == P_GLOBAL; });
        button(PBL, R1 + 46,
               [this] {
                   if (proc.recording.load() && !proc.value(P_SEQ_PLAY)) {   /* (recording: PROGRAM puts a rest) */
                       proc.command(ObmProcessor::C_REST);
                       return;
                   }
                   openPage(page == P_PROGRAM ? P_HOME : P_PROGRAM);
               },
               [this] { return page == P_PROGRAM; });
        button(PBL, R2 + 32, [this] { proc.remote.showPanel(*this, juce::Rectangle<int>(48, 30).withCentre({(int)PBL, (int)(R2 + 32)})); },
               [this] { return proc.remote.isEnabled(); });
        auto step = [this](int d) {
            return [this, d] {
                int n = proc.programCount();
                if (n > 0)
                    gotoProgram((proc.getCurrentProgram() + d + n) % n);
            };
        };
        button(OLX + 24, 306, step(-1), [] { return false; });
        button(OLX + OLW - 24, 306, step(1), [] { return false; });
        auto *o = add<Oled>(*this);
        o->setBounds(Rectangle<float>(OLX, OLY, OLW, OLH).toNearestInt());
        oledView = o;
        encoder(SELX, R2 + 20, [this](int d) { selectTurn(d); });
        encoder(VALX, R2 + 20, [this](int d) { valueTurn(d); });
        button(PBR, R1 - 22, [this] { proc.setCompare(!proc.compare); }, [this] { return proc.compare; });
        button(PBR, R1 + 46,
               [this] {
                   if (proc.recording.load() && !proc.value(P_SEQ_PLAY)) {   /* (recording: WRITE ties) */
                       proc.command(ObmProcessor::C_TIE);
                       return;
                   }
                   writeDialog();
               },
               [] { return false; });
        button(PBR, R2 + 32,
               [this] {
                   proc.mpeOn = !proc.mpeOn.load();
                   message(proc.mpeOn.load() ? "MPE on:\nchannels 2-16 each a note" : "MPE off");
               },
               [this] { return proc.mpeOn.load(); });
    }
    /* CLOCK: BPM over TAP TEMPO */
    enc(CKX, R1, P_BPM);
    button(CKX, R2 + 15,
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
    /* ARPEGGIATOR: ON over MODE, OCTAVES (three LEDs) over VALUE */
    tbtn(ARX, R1 + 15, P_ARP_ON);
    enc(ARX, R2, P_ARP_MODE);
    enc(OCX, R1, P_ARP_OCT);
    leds({{OCX - 40.0f, R1 - 26.0f}, {OCX - 40.0f, R1 - 9.0f}, {OCX - 40.0f, R1 + 8.0f}}, [this](int i) { return proc.value(P_ARP_OCT) == 3 - i ? 1.0f : 0.0f; },
         [this](int i) { proc.setValue(P_ARP_OCT, 3 - i); })->param = P(P_ARP_OCT);
    enc(OCX, R2, P_DIVIDE);
    /* SEQUENCER: RECORD over PLAY */
    button(SQX, R1 + 15, [this] { proc.command(ObmProcessor::C_RECORD, proc.recording.load() ? 0 : 1); },
           [this] { return proc.recording.load(); });
    tbtn(SQX, R2 + 15, P_SEQ_PLAY);
    /* EFFECTS: A over B (TYPE, MIX, 1, 2, CLK SYNC); ON over DISTORTION */
    for (int r = 0; r < 2; r++) {
        float y = r ? R2 : R1;
        int b = r ? P_FXB_TYPE : P_FXA_TYPE;
        enc(FXX[0], y, b);
        knob(FXX[1], y, b + 1);
        knob(FXX[2], y, b + 2);
        knob(FXX[3], y, b + 3);
        tbtn(FXX[4], y + 15, b + 4);
    }
    tbtn(FXX[5], R1 + 15, P_FX_ON);
    knob(FXX[5], R2, P_DIST);

    /* the bottom row: PORTAMENTO and its RATE, UNISON and DETUNE, HOLD, VINTAGE; TRANSPOSE, LOW SPLIT; BANK, the
     * program's number, 0 .. 9, FACTORY; PAN SPREAD, VOLUME; VOICES, HOST SYNC */
    {
        tbtn(96, BOT - 6, P_GLIDE);
        knob(164, BOT - 8, P_GLIDE_RATE, KnobKind::pot, SK);
        button(246, BOT - 6,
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
        knob(314, BOT - 8, P_VINTAGE, KnobKind::pot, SK);
        button(396, BOT - 6, [this] { proc.command(ObmProcessor::C_HOLD, proc.holdNow.load() ? 0 : 1); }, [this] { return proc.holdNow.load(); });
        tbtn(464, BOT - 6, P_VINTAGE_MODE);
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
        button(540, BOT - 6, tp(-1), [] { return false; })->param = [glob] { return glob("transpose"); };
        button(660, BOT - 6, tp(1), [] { return false; })->param = [glob] { return glob("transpose"); };
        std::vector<juce::Point<float>> tpp;
        for (int i = 0; i < 5; i++)
            tpp.push_back({574.0f + 13.0f * (float)i, BOT - 6.0f});
        leds(tpp, [this, glob](int i) {
            auto *q = glob("transpose");
            return (int)std::lround(q->convertFrom0to1(q->getValue())) == i - 2 ? 1.0f : 0.0f;
        })->param = [glob] { return glob("transpose"); };
        auto split = [this](int p, int other) {
            return [this, p, other] {
                bool on = proc.value(p) == 0;
                proc.setValue(p, on ? 1 : 0);
                if (on)
                    proc.setValue(other, 0);
                touch(p);
            };
        };
        button(726, BOT - 6, split(P_SPLIT_2, P_SPLIT_1), isOn(P_SPLIT_2))->param = P(P_SPLIT_2);
        button(790, BOT - 6, split(P_SPLIT_1, P_SPLIT_2), isOn(P_SPLIT_1))->param = P(P_SPLIT_1);
        button(866, BOT - 6,
               [this] {
                   bool fac = proc.getCurrentProgram() < NFACTORY;
                   int n = fac ? NFACTORY : (int)proc.userPrograms.size(), banks = juce::jmax(1, (n + 9) / 10);
                   bank = (bank + 1) % banks;
                   message(juce::String(fac ? "FACTORY" : "YOUR") + " BANK " + juce::String(bank) + ":\npick a program 0-9");
               },
               [] { return false; });
        auto *seg = add<Seg>(*this);
        seg->setBounds(Rectangle<float>(904, BOT - 26, 66, 38).toNearestInt());
        for (int i = 0; i < 10; i++) {
            auto *pb = button(progX(i), BOT - 6,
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
            pb->fw = pb->fh = PROGB;
        }
        button(1490, BOT - 6,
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
               [this] { return proc.getCurrentProgram() < NFACTORY; });
        knob(1566, BOT - 8, P_SPREAD, KnobKind::pot, SK);
        gknob(1640, BOT - 8, "volume", SK);
        button(1716, BOT - 6,
               [this, glob] {
                   auto *q = glob("voices");
                   q->beginChangeGesture();
                   q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
                   q->endChangeGesture();
                   touchGlobal(q);
               },
               [] { return false; })->param = [glob] { return glob("voices"); };
        leds({{1744.0f, BOT - 16.0f}, {1744.0f, BOT + 2.0f}}, [this, glob](int i) { return (glob("voices")->getValue() > 0.5f) == (i == 1) ? 1.0f : 0.0f; },
             [this, glob](int i) {
                 auto *q = glob("voices");
                 q->beginChangeGesture();
                 q->setValueNotifyingHost(i ? 1.0f : 0.0f);
                 q->endChangeGesture();
                 touchGlobal(q);
             })->param = [glob] { return glob("voices"); };
        button(1830, BOT - 6,
               [this, glob] {
                   auto *q = glob("host_sync");
                   q->beginChangeGesture();
                   q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
                   q->endChangeGesture();
                   touchGlobal(q);
               },
               [glob] { return glob("host_sync")->getValue() > 0.5f; })->param = [glob] { return glob("host_sync"); };
    }
}

/* ------------------------------------------------------------------------------ painting --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    paintBackgroundRaw(g, sc);
    /* the studio lamp to the synth's left, mirrored in the powder-coated metal */
    float d = juce::jmin(sc, 2.0f);
    if (sheen.isNull() || std::fabs(d - sheenDensity) > 0.01f) {
        sheenDensity = d;
        sheen = f5ui::makeSheen(W, H, d);
    }
    g.drawImage(sheen, juce::Rectangle<float>(0.0f, 0.0f, (float)W, (float)H), juce::RectanglePlacement::stretchToFit);
}

void Panel::paintBackgroundRaw(juce::Graphics &g, float sc)
{
    using namespace juce;
    using namespace L;
    const float cap = 36.0f, lipY = 640.0f;
    auto face = Rectangle<float>(cap, 0.0f, (float)W - 2.0f * cap, lipY);
    drawPanelFace(g, face, sc);
    drawEndCap(g, Rectangle<float>(0.0f, 0.0f, cap, (float)H), true);
    drawEndCap(g, Rectangle<float>((float)W - cap, 0.0f, cap, (float)H), false);
    drawLip(g, Rectangle<float>(cap, lipY, (float)W - 2.0f * cap, (float)H - lipY));
    for (float x : {cap, (float)W - cap}) {           /* the caps' shadow on the panel */
        bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.5f), x, 0.0f, Colours::transparentBlack, x + (left ? 10.0f : -10.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 10.0f, lipY) : Rectangle<float>(x - 10.0f, 0.0f, 10.0f, lipY));
    }
    /* the lip: the maker's tag, the name */
    drawTag(g, Rectangle<float>(64.0f, lipY + 13.0f, 230.0f, 26.0f), Colour(0xffe8e8e4));
    drawLogo(g, Rectangle<float>(1520.0f, lipY + 10.0f, 360.0f, 32.0f), Colour(0xfff0f0ec));

    auto C = [](float x, float y, float w, float h) { return Rectangle<float>(w, h).withCentre({x, y}); };
    auto under = [&](float x, float y, const String &t, float dy = 33.0f, float size = LS) { drawLegend(g, t, C(x, y + dy + 6.0f, 120.0f, 14.0f), size); };
    auto underB = [&](float x, float y, const String &t, float size = LS - 0.5f) { drawLegend(g, t, C(x, y + 24.0f, 84.0f, 14.0f), size); };
    auto underS = [&](float x, float y, const String &t) { drawLegend(g, t, C(x, y + 29.0f, 84.0f, 13.0f), LS - 1.0f); };
    auto small = [&](float x, float y, const String &t, float size = 9.5f, Justification j = Justification::centred) {
        if (j == Justification::centredLeft)          /* (from x on) */
            drawLegend(g, t, Rectangle<float>(x, y - 6.0f, 90.0f, 12.0f), size, j);
        else
            drawLegend(g, t, C(x, y, 90.0f, 12.0f), size, j);
    };
    auto title = [&](float x, float y, const String &t, float size = 13.5f) {
        g.setColour(col::legend);
        g.setFont(font(Face::title, size).withExtraKerningFactor(0.06f));
        g.drawText(t, C(x, y, 300.0f, 18.0f), Justification::centred, false);
    };
    auto vline = [&](float x, float y0, float y1) {
        g.setColour(col::line.withAlpha(0.85f));
        g.fillRect(Rectangle<float>(x - 0.7f, y0, 1.4f, y1 - y0));
    };
    auto side = [&](float x, float y, const String &t) {   /* a row's name, turned on its side */
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, x, y));
        drawLegend(g, t, C(x, y, 90.0f, 16.0f), 11.5f);
    };

    /* the plates */
    const float py0 = 18.0f, py1 = 270.0f;
    drawPlate(g, Rectangle<float>(52.0f, py0, 572.0f, py1 - py0), 16.0f, sc);
    drawPlate(g, Rectangle<float>(632.0f, py0, 198.0f, py1 - py0), 12.0f, sc);
    drawPlate(g, Rectangle<float>(838.0f, py0, 316.0f, py1 - py0), 12.0f, sc);
    drawPlate(g, Rectangle<float>(1162.0f, py0, 746.0f, py1 - py0), 16.0f, sc);
    drawWide(g, "OSCILLATORS", Rectangle<float>(188.0f, 242.0f, 300.0f, 24.0f), 21.0f, 1.18f);
    drawWide(g, "MIXER", Rectangle<float>(632.0f, 242.0f, 198.0f, 24.0f), 21.0f);
    drawWide(g, "FILTER", Rectangle<float>(940.0f, 242.0f, 120.0f, 24.0f), 21.0f);
    drawWide(g, "ENVELOPES", Rectangle<float>(1385.0f, 242.0f, 300.0f, 24.0f), 21.0f);
    /* OSCILLATORS */
    side(74.0f, T1, "VCO 1");
    side(74.0f, T2, "VCO 2");
    for (int o = 0; o < 2; o++) {
        float y = o ? T2 : T1;
        under(OSCX[0], y, "FREQUENCY");
        small(OSCX[0], y - 41.0f, "0", 9.5f);
        under(OSCX[2], y, "SHAPE");
        under(OSCX[3], y, "PULSE WIDTH");
        g.setColour(col::legend);
        if (o) {
            drawWaveIcon(g, Rectangle<float>(OSCX[2] - 40.0f, y + 14.0f, 13.0f, 8.0f), 0, 1.1f);
            drawWaveIcon(g, Rectangle<float>(OSCX[2] - 6.5f, y - 48.0f, 13.0f, 8.0f), 1, 1.1f);
        } else
            drawWaveIcon(g, Rectangle<float>(OSCX[2] - 40.0f, y + 14.0f, 13.0f, 8.0f), 1, 1.1f);
        drawWaveIcon(g, Rectangle<float>(OSCX[2] + 27.0f, y + 14.0f, 13.0f, 8.0f), 6, 1.1f);
        small(OSCX[3], y - 41.0f, "50%", 8.5f);
    }
    under(OSCX[1], T2, "DETUNE");
    small(OSCX[1], T2 - 41.0f, "0", 9.5f);
    underB(OSCX[4], T1 + 15, "SYNC");
    underB(OSCX[4], T2 + 15, "LOW FREQ");
    underB(OSCX[5], T2 + 15, "KEYBOARD");
    /* MIXER */
    under(MIXX[0], T1, "VCO 1");
    under(MIXX[1], T1, "VCO 2");
    under(MIXX[0], T2, "SUB OCTAVE");
    under(MIXX[1], T2, "NOISE");
    /* FILTER */
    under(FRX, T1, "RESONANCE");
    under(FRX, T2, "MODE");
    small(FRX - 33.0f, T2 + 26.0f, "LP", 8.5f);
    small(FRX, T2 - 41.0f, "NOTCH", 8.5f);
    small(FRX + 33.0f, T2 + 26.0f, "HP", 8.5f);
    under(FCX, (T1 + T2) * 0.5f, "FREQUENCY", 70.0f, 11.5f);
    underB(FBX, T1 + 15, "BP");
    underB(FBX, T2 + 15, "TRACK");
    small(FBX - 14.0f, T2 - 36.0f, "HALF", 8.0f);
    small(FBX + 14.0f, T2 - 36.0f, "FULL", 8.0f);
    /* ENVELOPES */
    side(1190.0f, T1, "FILTER");
    side(1190.0f, T2, "LOUDNESS");
    {
        const char *nm[5] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE", "AMOUNT"};
        for (int i = 0; i < 5; i++) {
            under(ENVX[i], T1, nm[i]);
            under(ENVX[i], T2, nm[i]);
        }
        small(ENVX[4], T1 - 41.0f, "0", 9.5f);
        underB(ENV_VEL, T1 + 15, "VELOCITY");
        underB(ENV_VEL, T2 + 15, "VELOCITY");
    }

    /* the middle band's dividers and titles */
    for (float x : {496.0f, 808.0f, 1116.0f, 1418.0f})
        vline(x, 292.0f, 548.0f);
    title(274, 304, "LFO");
    title(652, 304, "X-MOD");
    title(1162, 304, "CLOCK");
    title(1268, 304, "ARPEGGIATOR");
    title(1386, 304, "SEQ");
    title(1663, 304, "EFFECTS");
    /* LFO */
    under(LFOK, R1, "FREQUENCY");
    under(LFOK, R2, "INITIAL AMT");
    underB(LFOB, R1 + 15, "SHAPE");
    underB(LFOB, R2 + 15, "SYNC");
    g.setColour(col::legend);
    {
        const int icon[NLFOSHAPE] = {5, 1, 2, 3, 4};
        for (int i = 0; i < NLFOSHAPE; i++)
            drawWaveIcon(g, Rectangle<float>(230.0f, R1 - 38.5f + 17.0f * (float)i, 20.0f, 9.0f), icon[i], 1.2f);
    }
    underB(LFOD[0], R1 + 15, "VCO 1");
    underB(LFOD[1], R1 + 15, "VCO 2");
    underB(LFOD[2], R1 + 15, "PULSE WIDTH", LS - 1.5f);
    small(LFOD[2] - 12.0f, R1 - 33.0f, "1", 8.5f);
    small(LFOD[2] + 12.0f, R1 - 33.0f, "2", 8.5f);
    underB(LFOD[0], R2 + 15, "AMP");
    underB(LFOD[1], R2 + 15, "FILTR FREQ", LS - 1.5f);
    underB(LFOD[2], R2 + 15, "FILTR MODE", LS - 1.5f);
    /* X-MOD */
    under(XMK, R1, "FILTER ENV");
    under(XMK, R2, "VCO 2");
    small(XMK, R1 - 41.0f, "0", 9.5f);
    small(XMK, R2 - 41.0f, "0", 9.5f);
    underB(XMD[0], R1 + 15, "VCO 1");
    underB(XMD[1], R1 + 15, "SHAPE 1");
    underB(XMD[2], R1 + 15, "PW 1");
    underB(XMD[0], R2 + 15, "FILTR FREQ", LS - 1.5f);
    underB(XMD[1], R2 + 15, "FILTR MODE", LS - 1.5f);
    underB(XMD[2], R2 + 15, "NORM-BP", LS - 1.5f);
    /* the display: its frame, its buttons' names */
    {
        auto o = Rectangle<float>(OLX, OLY, OLW, OLH).expanded(5.0f);
        g.setColour(Colour(0xff111214));
        g.fillRoundedRectangle(o, 4.0f);
        g.setColour(Colours::black);
        g.drawRoundedRectangle(o, 4.0f, 1.2f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawLine(o.getX() + 4.0f, o.getBottom() + 0.6f, o.getRight() - 4.0f, o.getBottom() + 0.6f, 1.0f);
    }
    small(OLX + OLW * 0.5f, 306.0f, "<  program  >", 10.0f);
    underB(PBL, R1 - 22, "globals");
    underB(PBL, R1 + 46, "program");
    underB(PBL, R2 + 32, "phone");
    underB(PBR, R1 - 22, "compare");
    underB(PBR, R1 + 46, "write");
    underB(PBR, R2 + 32, "MPE");
    under(SELX, R2 + 20, "select", 31.0f);
    under(VALX, R2 + 20, "value", 31.0f);
    /* CLOCK, ARPEGGIATOR, SEQ */
    under(CKX, R1, "BPM");
    underB(CKX, R2 + 15, "TAP TEMPO");
    underB(ARX, R1 + 15, "ON/OFF");
    under(ARX, R2, "MODE");
    under(OCX, R1, "OCTAVES");
    for (int i = 0; i < 3; i++)
        small(OCX - 54.0f, R1 - 26.0f + 17.0f * (float)i, String(3 - i), 9.0f);
    under(OCX, R2, "VALUE");
    underB(SQX, R1 + 15, "RECORD");
    underB(SQX, R2 + 15, "PLAY");
    /* EFFECTS */
    for (int r = 0; r < 2; r++) {
        float y = r ? R2 : R1;
        drawLegend(g, r ? "B" : "A", C(1436.0f, y, 20.0f, 20.0f), 15.0f);
        under(FXX[0], y, "TYPE");
        under(FXX[1], y, "MIX");
        small(FXX[1] - 30.0f, y + 26.0f, "dry", 8.5f);
        small(FXX[1] + 31.0f, y + 26.0f, "wet", 8.5f);
        under(FXX[2], y, "1");
        under(FXX[3], y, "2");
        underB(FXX[4], y + 15, "CLK SYNC", LS - 1.5f);
    }
    underB(FXX[5], R1 + 15, "ON/OFF");
    under(FXX[5], R2, "DISTORTION");
    /* the bottom row */
    {
        underB(96, BOT - 3, "PORTAMENTO", LS - 1.5f);
        underS(164, BOT - 8, "RATE");
        underB(246, BOT - 3, "UNISON");
        underS(314, BOT - 8, "DETUNE");
        underB(396, BOT - 3, "HOLD");
        underB(464, BOT - 3, "VINTAGE");
        static const char *const TP[5] = {"-2", "-1", "0", "+1", "+2"};
        for (int i = 0; i < 5; i++)
            small(574.0f + 13.0f * (float)i, BOT - 20.0f, TP[i], 8.0f);
        underB(540, BOT - 3, "down");
        underB(660, BOT - 3, "up");
        drawLegend(g, "TRANSPOSE", C(600.0f, BOT + 42.0f, 100.0f, 13.0f), 10.0f);
        underB(726, BOT - 3, "-2 oct");
        underB(790, BOT - 3, "-1 oct");
        drawLegend(g, "LOW SPLIT", C(758.0f, BOT + 42.0f, 100.0f, 13.0f), 10.0f);
        g.setColour(col::line);
        g.drawLine(714.0f, BOT + 33.0f, 804.0f, BOT + 33.0f, 1.0f);
        g.drawLine(526.0f, BOT + 33.0f, 674.0f, BOT + 33.0f, 1.0f);
        /* BANK, in its outline, and the line along the numbers to PROGRAM SELECT */
        auto bb = C(866.0f, BOT + PNUM, 54.0f, 17.0f);
        g.drawRoundedRectangle(bb, 8.5f, 1.2f);
        drawLegend(g, "BANK", bb, 10.0f);
        for (int i = 0; i < 10; i++) {
            auto cc = C(progX(i), BOT + PNUM, 17.0f, 17.0f);
            g.setColour(col::line);
            g.drawEllipse(cc, 1.2f);
            drawLegend(g, String(i), cc, 9.5f);
            if (i < 9)
                g.drawLine(cc.getRight(), cc.getCentreY(), progX(i + 1) - 8.5f, cc.getCentreY(), 1.2f);
        }
        float xl = progX(0) - 12.0f, xr = progX(9) + 12.0f, xm = (xl + xr) * 0.5f;
        g.setColour(col::line);
        g.drawLine(xl, BOT + 42.0f, xm - 80.0f, BOT + 42.0f, 1.2f);
        g.drawLine(xm + 80.0f, BOT + 42.0f, xr, BOT + 42.0f, 1.2f);
        drawLegend(g, "PROGRAM SELECT", Rectangle<float>(xm - 75.0f, BOT + 35.0f, 150.0f, 14.0f), 10.0f);
        underB(1490, BOT - 3, "FACTORY");
        underS(1566, BOT - 8, "PAN SPREAD");
        underS(1640, BOT - 8, "VOLUME");
        underB(1716, BOT - 3, "VOICES");
        small(1764, BOT - 16.0f, "6", 9.5f, Justification::centredLeft);
        small(1764, BOT + 2.0f, "12", 9.5f, Justification::centredLeft);
        underB(1830, BOT - 3, "HOST SYNC");
    }
    /* a few years of use over it all (worn round the knobs played most) */
    drawWear(g, face, 1.0f / sc, {Point<float>(FCX, (T1 + T2) * 0.5f), Point<float>(FRX, T1), Point<float>(1640.0f, BOT - 8.0f),
                                  Point<float>(VALX, R2 + 20.0f), Point<float>(FXX[1], R2), Point<float>(ENVX[0], T2)});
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
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Leds *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("OBERBUERGERMEISTER")) {
        welcome::Card::Info wi;
        wi.plugin = "OBERBUERGERMEISTER";
        wi.title = "OBERBÜRGERMEISTER";
        wi.glow = f5ui::col::red;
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

void ObmEditor::resized()
{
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
std::vector<szoom::Section> ObmPanel::zoomSections()
{
    std::vector<szoom::Section> v;
    auto tab = [](float cx, float y, const char *t, float size) {
        auto f = font(Face::title, size).withExtraKerningFactor(0.06f);
        float tw = textWidth(f, t);
        return juce::Rectangle<float>(cx - tw * 0.5f - 3.0f, y - 9.0f, tw + 20.0f, 18.0f);
    };
    /* the plates: their names along the bottom */
    v.push_back({{52, 18, 572, 252}, {263, 242, 160, 24}});      /* OSCILLATORS */
    v.push_back({{632, 18, 198, 252}, {686, 242, 92, 24}});      /* MIXER */
    v.push_back({{838, 18, 316, 252}, {955, 242, 94, 24}});      /* FILTER */
    v.push_back({{1162, 18, 746, 252}, {1460, 242, 152, 24}});   /* ENVELOPES */
    /* the middle band: between its dividers, each name above */
    v.push_back({{52, 290, 444, 260}, tab(274, 304, "LFO", 13.5f)});
    v.push_back({{496, 290, 312, 260}, tab(652, 304, "X-MOD", 13.5f)});
    v.push_back({{1116, 290, 302, 260}, tab(1262, 304, "ARPEGGIATOR", 13.5f)});
    v.push_back({{1418, 290, 490, 260}, tab(1663, 304, "EFFECTS", 13.5f)});
    return v;
}
