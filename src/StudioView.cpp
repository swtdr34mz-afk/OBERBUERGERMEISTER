/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* STUDIO (see StudioView.h), in the EDIT look of HERZRASEN and PROBLEM 6's LCD skin: one dark backlit glass, every
 * part drawn as glowing LCD segments - the knobs as rings of lit segments, the switches as boxes that light, the
 * names in a 5x7 dot matrix, each section a lit frame with its title in a gap of its top line. Segments that are
 * off stay faintly there, as on real glass. */
#include "StudioView.h"
#include <array>
#include <cmath>

using juce::Colour;
using namespace f5;

namespace {
constexpr float kPi = 3.14159265f;
const Colour CY(0xff00e6ff), AM(0xffffaa46), PU(0xffc04dff), WHITE(0xffffffff);
/* a knob as a ring of lit segments (the LCD skin's knob of PROBLEM 6): filled up to the value (from the middle when
 * bipolar), a glow round the lit ones, the dark ones faintly there; a short bar and a hub in the middle */
void segKnob(juce::Graphics &g, juce::Rectangle<float> k, float pos, float a0, float a1, bool bipolar, juce::Colour col, bool dead = false)
{
    using namespace juce;
    const auto c = k.getCentre();
    const float R = k.getWidth() * 0.5f * 0.96f, th = jmax(3.0f, R * 0.24f);
    const int n = jlimit(11, 21, (int)(R * 0.62f));
    auto fill = [&](const Path &p, bool on) {
        if (!on) { g.setColour(col.withAlpha(dead ? 0.05f : 0.09f)); g.fillPath(p); return; }
        g.setColour(col.withAlpha(0.14f));
        g.strokePath(p, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.22f));
        g.strokePath(p, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.95f));
        g.fillPath(p);
    };
    for (int i = 0; i < n; i++) {
        const float t0 = a0 + (a1 - a0) * (float)i / (float)n + 0.045f, t1 = a0 + (a1 - a0) * (float)(i + 1) / (float)n - 0.045f;
        Path p;
        p.addCentredArc(c.x, c.y, R, R, 0.0f, t0, t1, true);
        p.lineTo(c.getPointOnCircumference(R - th, t1));
        p.addCentredArc(c.x, c.y, R - th, R - th, 0.0f, t1, t0, false);
        p.closeSubPath();
        const float k0 = ((float)i + 0.5f) / (float)n;
        bool on = bipolar ? ((k0 - 0.5f) * (pos - 0.5f) >= 0.0f && std::abs(k0 - 0.5f) <= std::abs(pos - 0.5f) + 0.5f / (float)n * 0.5f)
                          : k0 <= pos + 0.5f / (float)n * 0.5f;
        if (bipolar && std::abs(pos - 0.5f) < 0.02f) on = std::abs(k0 - 0.5f) < 0.5f / (float)n + 1e-3f;
        fill(p, on && !dead);
    }
    if (dead) return;
    const float ang = a0 + pos * (a1 - a0);
    Path bar, hub;
    bar.addLineSegment(Line<float>(c.getPointOnCircumference(R * 0.22f, ang), c.getPointOnCircumference(R - th - jmax(2.0f, R * 0.12f), ang)), jmax(1.8f, R * 0.13f));
    hub.addEllipse(Rectangle<float>(R * 0.26f, R * 0.26f).withCentre(c));
    fill(bar, true);
    fill(hub, true);
}

const char *glyph(juce::juce_wchar ch)
{
    switch (juce::CharacterFunctions::toUpperCase(ch)) {
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110";
    case 'D': return "11110100011000110001100011000111110";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01110100011000010111100011000101111";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "01110001000010000100001000010001110";
    case 'J': return "00111000100001000010000101001001100";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110101100011000110001";
    case 'N': return "10001100011100110101100111000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'Q': return "01110100011000110001101011001001101";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001100010101000100";
    case 'W': return "10001100011000110101101011010101010";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    case 'Z': return "11111000010001000100010001000011111";
    case '0': return "01110100011001110101110011000101110";
    case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111";
    case '3': return "11111000100010000010000011000101110";
    case '4': return "00010001100101010010111110001000010";
    case '5': return "11111100001111000001000011000101110";
    case '6': return "00110010001000011110100011000101110";
    case '7': return "11111000010001000100010000100001000";
    case '8': return "01110100011000101110100011000101110";
    case '9': return "01110100011000101111000010001001100";
    case '-': return "00000000000000011111000000000000000";
    case '+': return "00000001000010011111001000010000000";
    case '/': return "00001000010001000100010001000010000";
    case '&': return "01100100101010001000101011001001101";
    case '.': return "00000000000000000000000000110001100";
    case ',': return "00000000000000000000001100010001000";
    case ':': return "00000011000110000000011000110000000";
    case '#': return "01010010101111101010111110101001010";
    case '<': return "00010001000100010000010000010000010";
    case '>': return "01000001000001000001000100010001000";
    case '(': return "00010001000100001000010000010000010";
    case ')': return "01000001000001000010000100010001000";
    case '\'': return "00100001000100000000000000000000000";
    case '!': return "00100001000010000100001000000000100";
    case '?': return "01110100010000100010001000000000100";
    case '_': return "00000000000000000000000000000011111";
    case '*': return "00000001001010101110101010010000000";
    case '=': return "00000000001111100000111110000000000";
    default: return "00000000000000000000000000000000000";
    }
}

/* the LCD look (PROBLEM 6's LCD skin): text in a 5x7 dot matrix, lit dots glowing, dark ones faintly there */
void dotText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float h, juce::Colour col,
             juce::Justification j = juce::Justification::centred, bool on = true)
{
    const float px = juce::jmax(0.9f, h / 8.2f);
    float w = (float)t.length() * 6.0f * px - px, sx = 1.0f;
    if (w > r.getWidth() && w > 0.0f) { sx = r.getWidth() / w; w = r.getWidth(); }
    const float hh = 7.0f * px;
    const float x = j.testFlags(juce::Justification::left) ? r.getX() : j.testFlags(juce::Justification::right) ? r.getRight() - w : r.getCentreX() - w * 0.5f;
    const float y = j.testFlags(juce::Justification::top) ? r.getY() : j.testFlags(juce::Justification::bottom) ? r.getBottom() - hh : r.getCentreY() - hh * 0.5f;
    juce::Path lit, off;
    const float dot = px * 0.86f;
    for (int i = 0; i < t.length(); i++) {
        const char *gl = glyph(t[i]);
        const float cx = x + (float)i * 6.0f * px * sx;
        for (int k = 0; k < 35; k++)
            (gl[k] == '1' ? lit : off).addRectangle(cx + (float)(k % 5) * px * sx, y + (float)(k / 5) * px, dot * sx, dot);
    }
    g.setColour(col.withAlpha(0.045f));
    g.fillPath(off);
    if (!on) { g.setColour(col.withAlpha(0.3f)); g.fillPath(lit); return; }
    g.setColour(col.withAlpha(0.16f));
    g.strokePath(lit, juce::PathStrokeType(2.2f));
    g.setColour(col.withAlpha(0.95f));
    g.fillPath(lit);
}
/* a lit outline (a frame, a box) with its glow */
void glowStroke(juce::Graphics &g, const juce::Path &p, juce::Colour col, float w)
{
    g.setColour(col.withAlpha(0.12f));
    g.strokePath(p, juce::PathStrokeType(w + 3.5f));
    g.setColour(col.withAlpha(0.9f));
    g.strokePath(p, juce::PathStrokeType(w));
}
/* a section's frame: its title in a gap of the top line */
void frame(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, juce::Colour col, float th = 11.0f)
{
    const float px = juce::jmax(0.9f, th / 8.2f), tw = (float)title.length() * 6.0f * px - px;
    const float gx0 = r.getX() + 14.0f, gx1 = gx0 + tw + 12.0f, cr = 5.0f;
    juce::Path p;
    p.startNewSubPath(gx1, r.getY());
    p.lineTo(r.getRight() - cr, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + cr);
    p.lineTo(r.getRight(), r.getBottom() - cr);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - cr, r.getBottom());
    p.lineTo(r.getX() + cr, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - cr);
    p.lineTo(r.getX(), r.getY() + cr);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + cr, r.getY());
    p.lineTo(gx0, r.getY());
    glowStroke(g, p, col, 1.4f);
    dotText(g, title, juce::Rectangle<float>(gx0 + 6.0f, r.getY() - th * 0.5f - 1.0f, tw + 2.0f, th + 2.0f), th, col, juce::Justification::centredLeft);
}

bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto menu = ctx->getContextMenuForParameter(p))
                    menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
/* a parameter set by the panel's way (int steps), with its gesture */
struct Edit {
    juce::RangedAudioParameter *p;
    explicit Edit(juce::RangedAudioParameter *q) : p(q) { if (p) p->beginChangeGesture(); }
    ~Edit() { if (p) p->endChangeGesture(); }
};
int lo(juce::RangedAudioParameter *p) { return (int)p->getNormalisableRange().start; }
int hi(juce::RangedAudioParameter *p) { return (int)p->getNormalisableRange().end; }
int ival(juce::RangedAudioParameter *p) { return (int)std::lround(p->convertFrom0to1(p->getValue())); }
void setI(juce::RangedAudioParameter *p, int v) { p->setValueNotifyingHost(p->convertTo0to1((float)juce::jlimit(lo(p), hi(p), v))); }
juce::String textOf(juce::RangedAudioParameter *p, int v) { return p->getText(p->convertTo0to1((float)v), 40); }
/* a box that lights (a switch, a choice, a button) */
void litBox(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour col, bool on, bool over)
{
    if (on) { g.setColour(col.withAlpha(0.16f)); g.fillRoundedRectangle(r, 3.0f); }
    juce::Path b;
    b.addRoundedRectangle(r, 3.0f);
    glowStroke(g, b, on ? col : col.withAlpha(over ? 0.6f : 0.32f), on ? 1.5f : 1.0f);
}
} // namespace

using Part = StudioView::Part;

/* ------------------------------------------------------------------------------- a knob --- */
/* a ring of lit segments (from the middle when bipolar), its name above, its value below, all in dots */
class SKnob : public Part
{
public:
    SKnob(std::function<juce::RangedAudioParameter *()> t, juce::String l, Colour c, float d = 38.0f) : target(std::move(t)), name(std::move(l)), colour(c), diam(d) {}
    void paint(juce::Graphics &g) override
    {
        auto *p = target();
        if (!p) return;
        auto r = getLocalBounds().toFloat();
        const auto kc = hover ? colour.brighter(0.35f) : colour;
        dotText(g, name, r.withHeight(13.0f).reduced(1.0f, 0.0f), 10.0f, kc);
        const float rad = diam * 0.5f;
        const juce::Point<float> c(r.getCentreX(), 17.0f + rad + 6.0f);
        segKnob(g, juce::Rectangle<float>(rad * 2.0f + 12.0f, rad * 2.0f + 12.0f).withCentre(c), p->getValue(), kPi * 1.25f, kPi * 2.75f, lo(p) < 0, kc);
        dotText(g, textOf(p, ival(p)).trim().toUpperCase(), juce::Rectangle<float>(r.getX() + 1.0f, c.y + rad + 10.0f, r.getWidth() - 2.0f, 11.0f), 9.0f, kc);
    }
    void poll() override { if (auto *p = target()) if (p != last || p->getValue() != shown) { last = p; shown = p->getValue(); repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target(); f.label = name; return f; }
    void mouseEnter(const juce::MouseEvent &) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent &) override { hover = false; repaint(); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menu = hostMenu(*this, e, target());
        if (menu) return;
        if (auto *p = target()) { startV = p->getValue(); edit = std::make_unique<Edit>(p); }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (menu || !p || !edit) return;
        const float nv = startV - (float)e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f);
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, nv));
    }
    void mouseUp(const juce::MouseEvent &) override { edit.reset(); menu = false; }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (auto *p = target(); p && !e.mods.isPopupMenu()) { Edit ed(p); p->setValueNotifyingHost(p->getDefaultValue()); }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = target();
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (!p || !d) return;
        Edit ed(p);
        setI(p, ival(p) + d * (hi(p) - lo(p) > 200 ? 4 : 1));
    }
    std::function<juce::RangedAudioParameter *()> target;
    juce::String name;

private:
    Colour colour;
    float diam, shown = -1.0f, startV = 0;
    juce::RangedAudioParameter *last = nullptr;
    std::unique_ptr<Edit> edit;
    bool menu = false, hover = false;
};

/* ------------------------------------------------------------------- a list (a choice) --- */
/* a lit box with the choice in dots and an arrow: click - all of them in a menu; the wheel steps through them */
class SList : public Part
{
public:
    SList(std::function<juce::RangedAudioParameter *()> t, juce::String l, Colour c) : target(std::move(t)), name(std::move(l)), colour(c) {}
    void paint(juce::Graphics &g) override
    {
        auto *p = target();
        if (!p) return;
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        if (name.isNotEmpty())
            dotText(g, name, r.removeFromLeft(juce::jmin(r.getWidth() * 0.4f, (float)name.length() * 6.0f * 1.22f + 10.0f)), 10.0f, colour,
                    juce::Justification::centredLeft);
        litBox(g, r, colour, false, hover);
        juce::Path ar;
        float ax = r.getRight() - 11, ay = r.getCentreY();
        ar.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour(colour.withAlpha(0.85f)); g.fillPath(ar);
        dotText(g, textOf(p, ival(p)).trim().toUpperCase(), r.reduced(8, 0).withTrimmedRight(14), 10.0f, colour, juce::Justification::centredLeft);
    }
    void poll() override { if (auto *p = target()) if (p != last || ival(p) != shown) { last = p; shown = ival(p); repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target(); f.label = name; return f; }
    void mouseEnter(const juce::MouseEvent &) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent &) override { hover = false; repaint(); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (hostMenu(*this, e, p) || !p) return;
        juce::PopupMenu m;
        int n = hi(p) - lo(p) + 1, cur = ival(p);
        for (int v = lo(p); v <= hi(p); v++)
            m.addItem(v - lo(p) + 1, textOf(p, v).trim(), true, v == cur);
        auto opt = juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()).withMaximumNumColumns(n > 24 ? 3 : 1);
        juce::Component::SafePointer<SList> sp(this);
        m.showMenuAsync(opt, [sp, p](int r) { if (r > 0 && sp != nullptr) { Edit ed(p); setI(p, lo(p) + r - 1); } });
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = target();
        int d = w.deltaY > 0 ? -1 : w.deltaY < 0 ? 1 : 0;
        if (!p || !d) return;
        Edit ed(p);
        setI(p, ival(p) + d);
    }
    std::function<juce::RangedAudioParameter *()> target;
    juce::String name;

private:
    Colour colour;
    int shown = -99999;
    juce::RangedAudioParameter *last = nullptr;
    bool hover = false;
};

/* ------------------------------------------------------- segments (a few choices, all seen) --- */
/* each choice its own box, the one chosen lit; one name alone: a switch (on: lit) */
class SSeg : public Part
{
public:
    SSeg(juce::StringArray n, Colour c, std::function<juce::RangedAudioParameter *()> t) : names(std::move(n)), colour(c), target(std::move(t)) {}
    int cur() { auto *p = target(); return p ? ival(p) - lo(p) : 0; }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        int n = names.size(), c = cur();
        const float gap = n > 1 ? 4.0f : 0.0f, w = (r.getWidth() - gap * (float)(n - 1)) / (float)n;
        for (int k = 0; k < n; k++) {
            auto cell = juce::Rectangle<float>(r.getX() + (float)k * (w + gap), r.getY(), w, r.getHeight());
            const bool on = n == 1 ? c > 0 : k == c;
            litBox(g, cell, colour, on, hover);
            dotText(g, names[k], cell.reduced(5.0f, 0.0f), 9.5f, colour, juce::Justification::centred, on);
        }
    }
    void poll() override { int c = cur(); if (c != shown) { shown = c; repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target(); f.label = names.joinIntoString(" / "); return f; }
    void mouseEnter(const juce::MouseEvent &) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent &) override { hover = false; repaint(); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (hostMenu(*this, e, p) || !p) return;
        int n = names.size();
        int k = n == 1 ? (cur() > 0 ? 0 : 1) : juce::jlimit(0, n - 1, (int)(e.position.x / (float)getWidth() * (float)n));
        Edit ed(p);
        setI(p, lo(p) + k);
        repaint();
    }

private:
    juce::StringArray names;
    Colour colour;
    std::function<juce::RangedAudioParameter *()> target;
    int shown = -1;
    bool hover = false;
};

/* ---------------------------------------------------------------------- the envelopes --- */
/* attack, decay, sustain, release as a lit line: the corners dragged (attack, decay sideways; sustain up and down;
 * release sideways) */
class EnvGraph : public Part
{
public:
    EnvGraph(ObmProcessor &p, int a, int d, int s, int r, Colour c) : proc(p), pa(a), pd(d), ps(s), pr(r), colour(c) {}
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(1.0f); }
    std::array<juce::Point<float>, 5> pts() const
    {
        auto r = area().reduced(10.0f, 12.0f);
        float seg = r.getWidth() / 4.4f;
        auto t = [&](int p) { return (float)proc.value(p) / 127.0f * seg; };
        float sus = r.getBottom() - r.getHeight() * (float)proc.value(ps) / 127.0f;
        juce::Point<float> p0(r.getX(), r.getBottom()), p1(p0.x + t(pa) + 2, r.getY()), p2(p1.x + t(pd) + 2, sus), p3(p2.x + seg * 0.7f, sus),
            p4(p3.x + t(pr) + 2, r.getBottom());
        return {p0, p1, p2, p3, p4};
    }
    void paint(juce::Graphics &g) override
    {
        auto r = area();
        litBox(g, r, colour, false, false);
        /* the faint grid of the glass */
        for (int k = 1; k < 8; k++) { g.setColour(colour.withAlpha(0.05f)); g.fillRect(r.getX() + r.getWidth() * (float)k / 8.0f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f); }
        auto P = pts();
        juce::Path line;
        line.startNewSubPath(P[0]);
        auto curve = [&](juce::Point<float> a, juce::Point<float> b, bool up) {
            for (int i = 1; i <= 16; i++) {
                float t = (float)i / 16.0f, k = up ? t : 1.0f - std::pow(1.0f - t, 2.6f);
                line.lineTo(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * k);
            }
        };
        curve(P[0], P[1], true);
        curve(P[1], P[2], false);
        line.lineTo(P[3]);
        curve(P[3], P[4], false);
        glowStroke(g, line, colour, 1.8f);
        for (int i : {1, 2, 3, 4}) {
            const bool h = i == hot;
            juce::Path d;
            d.addRectangle(juce::Rectangle<float>(h ? 9.0f : 7.0f, h ? 9.0f : 7.0f).withCentre(P[i]));
            g.setColour(colour.withAlpha(h ? 1.0f : 0.85f)); g.fillPath(d);
        }
    }
    void poll() override
    {
        int s = proc.value(pa) * 7 + proc.value(pd) * 131 + proc.value(ps) * 1777 + proc.value(pr) * 31337;
        if (s != sum) { sum = s; repaint(); }
    }
    swtd::Found tip() override { swtd::Found f; int p = hot == 1 ? pa : hot == 2 ? pd : hot == 4 ? pr : hot == 3 ? ps : -1; f.param = p >= 0 ? proc.param(p) : nullptr; f.label = "Envelope"; return f; }
    void mouseMove(const juce::MouseEvent &e) override
    {
        auto P = pts();
        int h = -1;
        for (int i : {1, 2, 4}) if (P[i].getDistanceFrom(e.position) < 12) h = i;
        if (h < 0 && std::abs(e.position.y - P[2].y) < 8 && e.position.x > P[2].x && e.position.x < P[3].x) h = 3;
        if (h != hot) { hot = h; repaint(); }
    }
    void mouseExit(const juce::MouseEvent &) override { hot = -1; repaint(); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        mouseMove(e);
        int p = hot == 1 ? pa : hot == 2 ? pd : hot == 3 ? ps : hot == 4 ? pr : -1;
        if (hostMenu(*this, e, p >= 0 ? proc.param(p) : nullptr) || hot < 0) return;
        grab = hot;
        startT = proc.value(hot == 2 ? pd : hot == 4 ? pr : pa);
        startS = proc.value(ps);
        edits.clear();
        edits.push_back(std::make_unique<Edit>(proc.param(grab == 2 ? pd : grab == 4 ? pr : grab == 1 ? pa : ps)));
        if (grab == 2) edits.push_back(std::make_unique<Edit>(proc.param(ps)));
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (grab < 0) return;
        float seg = (area().getWidth() - 20.0f) / 4.4f;
        int dt = (int)std::lround((float)e.getDistanceFromDragStartX() / seg * 127.0f);
        int ds = (int)std::lround(-(float)e.getDistanceFromDragStartY() / (area().getHeight() - 24.0f) * 127.0f);
        if (grab == 1) setI(proc.param(pa), startT + dt);
        if (grab == 2) { setI(proc.param(pd), startT + dt); setI(proc.param(ps), startS + ds); }
        if (grab == 3) setI(proc.param(ps), startS + ds);
        if (grab == 4) setI(proc.param(pr), startT + dt);
    }
    void mouseUp(const juce::MouseEvent &) override { grab = -1; edits.clear(); }

private:
    ObmProcessor &proc;
    int pa, pd, ps, pr;
    Colour colour;
    int sum = -1, hot = -1, grab = -1, startT = 0, startS = 0;
    std::vector<std::unique_ptr<Edit>> edits;
};

/* -------------------------------------------------------------------------- the filter --- */
/* the SEM's curve as a lit line: low pass, notch, high pass as MODE turns them (or the band pass); drag the point -
 * sideways the frequency, up and down the resonance */
class FilterGraph : public Part
{
public:
    explicit FilterGraph(ObmProcessor &p, Colour c) : proc(p), colour(c) {}
    static float hzOf(int v) { return 20.0f * std::exp2((float)v * 10.0f / 1023.0f); }
    float xOf(float hz, juce::Rectangle<float> r) const { return r.getX() + r.getWidth() * std::log2(hz / 20.0f) / 10.0f; }
    float dbY(float db, juce::Rectangle<float> r) const { return r.getY() + r.getHeight() * (0.3f - db / 60.0f); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        litBox(g, r, colour, false, false);
        auto in = r.reduced(8.0f, 10.0f);
        for (float hz : {100.0f, 1000.0f, 10000.0f}) { g.setColour(colour.withAlpha(0.07f)); g.fillRect(xOf(hz, in), in.getY(), 1.0f, in.getHeight()); }
        const float fc = hzOf(proc.value(P_CUTOFF)), res = (float)proc.value(P_RESO) / 127.0f;
        const float k = 2.0f - 1.94f * std::sqrt(res), md = (float)proc.value(P_FMODE) / 127.0f;
        const bool bp = proc.value(P_BP) > 0;
        const float lw = juce::jlimit(0.0f, 1.0f, 2.0f - 2.0f * md), hw = juce::jlimit(0.0f, 1.0f, 2.0f * md);
        juce::Path line;
        for (int i = 0; i <= 200; i++) {
            float x = in.getX() + in.getWidth() * (float)i / 200.0f, hz = 20.0f * std::exp2(10.0f * (float)i / 200.0f);
            float w = hz / fc, re = 1.0f - w * w, im = k * w, den = re * re + im * im + 1e-9f;
            float nr = bp ? 0.0f : lw - hw * w * w, ni = bp ? k * w * 1.5f * (0.55f + 0.45f * k) : 0.0f;
            float db = juce::jlimit(-58.0f, 24.0f, 20.0f * std::log10(std::sqrt((nr * nr + ni * ni) / den) + 1e-6f));
            float y = juce::jmin(dbY(db, in), in.getBottom());
            if (!i) line.startNewSubPath(x, y); else line.lineTo(x, y);
        }
        glowStroke(g, line, colour, 1.8f);
        auto pt = handle(in);
        juce::Path d;
        d.addRectangle(juce::Rectangle<float>(hot ? 11.0f : 8.0f, hot ? 11.0f : 8.0f).withCentre(pt));
        g.setColour(colour); g.fillPath(d);
        for (float hz : {100.0f, 1000.0f, 10000.0f})
            dotText(g, hz < 1000 ? "100" : hz < 10000 ? "1K" : "10K", juce::Rectangle<float>(xOf(hz, in) - 20, in.getBottom() - 11, 40, 10), 8.0f, colour,
                    juce::Justification::centred, false);
        juce::String mode = bp ? "BAND PASS" : md < 0.2f ? "LOW PASS" : md > 0.8f ? "HIGH PASS" : std::abs(md - 0.5f) < 0.1f ? "NOTCH" : md < 0.5f ? "LP > NOTCH" : "NOTCH > HP";
        dotText(g, mode, in.removeFromTop(12).removeFromRight(150), 9.0f, colour, juce::Justification::centredRight);
    }
    juce::Point<float> handle(juce::Rectangle<float> in) const
    {
        return {juce::jlimit(in.getX(), in.getRight(), xOf(hzOf(proc.value(P_CUTOFF)), in)),
                in.getY() + in.getHeight() * (0.62f - 0.5f * (float)proc.value(P_RESO) / 127.0f)};
    }
    void poll() override
    {
        int s = proc.value(P_CUTOFF) + proc.value(P_RESO) * 1100 + proc.value(P_FMODE) * 151111 + proc.value(P_BP) * 99999999;
        if (s != sum) { sum = s; repaint(); }
    }
    swtd::Found tip() override { swtd::Found f; f.param = proc.param(P_CUTOFF); f.label = "Frequency"; return f; }
    void mouseMove(const juce::MouseEvent &e) override
    {
        bool h = handle(getLocalBounds().toFloat().reduced(9.0f, 11.0f)).getDistanceFrom(e.position) < 14;
        if (h != hot) { hot = h; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, proc.param(P_CUTOFF))) return;
        sf = proc.value(P_CUTOFF); sr = proc.value(P_RESO);
        e1 = std::make_unique<Edit>(proc.param(P_CUTOFF)); e2 = std::make_unique<Edit>(proc.param(P_RESO));
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e1) return;
        float w = (float)getWidth() - 18.0f;
        setI(proc.param(P_CUTOFF), sf + (int)std::lround((float)e.getDistanceFromDragStartX() / w * 1023.0f));
        setI(proc.param(P_RESO), sr + (int)std::lround(-(float)e.getDistanceFromDragStartY() / ((float)getHeight() * 0.5f) * 127.0f));
    }
    void mouseUp(const juce::MouseEvent &) override { e1.reset(); e2.reset(); }
    void mouseExit(const juce::MouseEvent &) override { hot = false; repaint(); }

private:
    ObmProcessor &proc;
    Colour colour;
    int sum = -1, sf = 0, sr = 0;
    bool hot = false;
    std::unique_ptr<Edit> e1, e2;
};

/* a lit button (the program's arrows, WRITE, PANEL, PHONE) */
class GlassButton : public Part
{
public:
    GlassButton(juce::String t, std::function<void(juce::Component &)> f, Colour c) : text(std::move(t)), onClick(std::move(f)), colour(c) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        litBox(g, r, colour, false, hover);
        dotText(g, text, r.reduced(6.0f, 0.0f), 12.0f, colour, juce::Justification::centred, true);
    }
    swtd::Found tip() override { swtd::Found f; f.label = text; return f; }
    void mouseEnter(const juce::MouseEvent &) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent &) override { hover = false; repaint(); }
    void mouseUp(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu() && contains(e.getPosition()) && onClick) onClick(*this); }
    juce::String text;

private:
    std::function<void(juce::Component &)> onClick;
    Colour colour;
    bool hover = false;
};

/* the program: number and name in big dots (click: the program menu), the output's scope beside */
class ProgDisplay : public Part
{
public:
    ProgDisplay(ObmProcessor &p, ObmPanel &pn) : proc(p), panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        litBox(g, r, CY, false, false);
        auto in = r.reduced(12.0f, 6.0f);
        auto sc = in.removeFromRight(150.0f).reduced(0, 4);
        const int n = proc.getCurrentProgram();
        dotText(g, juce::String(n + 1).paddedLeft('0', 3) + (proc.edited() ? " *" : ""), in.removeFromTop(12.0f), 9.0f, CY, juce::Justification::centredLeft);
        dotText(g, proc.programName().toUpperCase(), in, 17.0f, CY, juce::Justification::centredLeft);
        juce::Path s;
        for (int i = 0; i < 150; i++) {
            float v = proc.scope[(size_t)(i * 3)].load();
            float x = sc.getX() + (float)i, y = sc.getCentreY() - juce::jlimit(-1.0f, 1.0f, v * 2.5f) * sc.getHeight() * 0.45f;
            if (!i) s.startNewSubPath(x, y); else s.lineTo(x, y);
        }
        glowStroke(g, s, CY, 1.2f);
    }
    void poll() override
    {
        int s = proc.scopeSeq.load();
        if (s != seq && ++tick % 2 == 0) { seq = s; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &) override { panel.programMenu(getScreenBounds()); }
    swtd::Found tip() override { swtd::Found f; f.label = "Program"; return f; }

private:
    ObmProcessor &proc;
    ObmPanel &panel;
    int seq = -1, tick = 0;
};
/* ---------------------------------------------------------------------------- the view --- */
template <class T, class... A> T *StudioView::add(A &&...a)
{
    auto p = std::make_unique<T>(std::forward<A>(a)...);
    auto *raw = p.get();
    addAndMakeVisible(*raw);
    parts.push_back(std::move(p));
    return raw;
}

StudioView::StudioView(ObmProcessor &p, ObmPanel &pn) : proc(p), panel(pn)
{
    setSize(W, H);
    build();
    startTimerHz(30);
}
StudioView::~StudioView() { stopTimer(); }
void StudioView::timerCallback()
{
    if (!isShowing()) return;
    for (auto &pt : parts) pt->poll();
}
void StudioView::resized() {}

swtd::Found StudioView::tipAt(juce::Component &c, juce::Point<int>)
{
    if (auto *pt = dynamic_cast<Part *>(&c)) return pt->tip();
    return {};
}

void StudioView::build()
{
    auto P = [this](int i) { return [this, i]() -> juce::RangedAudioParameter * { return proc.param(i); }; };
    auto G = [this](const char *id) { return [this, id]() -> juce::RangedAudioParameter * { return proc.apvts.getParameter(id); }; };
    constexpr float KW = 70.0f, KH = 80.0f;
    auto knob = [&](float x, float y, std::function<juce::RangedAudioParameter *()> t, const char *l, Colour c, float d = 38.0f) {
        add<SKnob>(std::move(t), l, c, d)->setBounds((int)x, (int)y, (int)KW, (int)KH);
    };
    auto tog = [&](float x, float y, float w, std::function<juce::RangedAudioParameter *()> t, const char *l, Colour c) {
        add<SSeg>(juce::StringArray{l}, c, std::move(t))->setBounds((int)x, (int)y, (int)w, 24);
    };
    auto card = [&](float x, float y, float w, float h, const char *code, const char *t, Colour c) { cards.push_back({{x, y, w, h}, code, t, c}); };

    /* ---- header: the name, the program (< >), VOICES, HOST SYNC, VOLUME, PHONE, WRITE, PANEL */
    {
        add<GlassButton>("<", [this](juce::Component &) { step(-1); }, CY)->setBounds(420, 12, 36, 50);
        add<ProgDisplay>(proc, panel)->setBounds(460, 10, 600, 54);
        add<GlassButton>(">", [this](juce::Component &) { step(1); }, CY)->setBounds(1064, 12, 36, 50);
        add<SSeg>(juce::StringArray{"6", "12"}, CY, G("voices"))->setBounds(1180, 14, 100, 22);
        add<SSeg>(juce::StringArray{"HOST SYNC"}, CY, G("host_sync"))->setBounds(1124, 42, 156, 22);
        knob(1292, 2, G("volume"), "VOLUME", CY, 22);
        add<GlassButton>("PHONE", [this](juce::Component &c) { proc.remote.showPanel(*this, c.getBounds().expanded(0, 4)); }, PU)->setBounds(1400, 16, 100, 42);
        add<GlassButton>("WRITE", [this](juce::Component &) { panel.writeDialog(); }, CY)->setBounds(1680, 16, 100, 42);
        add<GlassButton>("PANEL", [this](juce::Component &) { if (onPanel) onPanel(); }, CY)->setBounds(1790, 16, 212, 42);
    }

    /* ---- row 1: the oscillators, the mixer, the filter, its envelope, the loudness envelope */
    const float Y1 = 96, H1 = 310;
    {
        float x = 18;
        card(x, Y1, 392, H1, "01", "OSCILLATORS", CY);
        knob(x + 8, Y1 + 30, P(P_O1_FREQ), "VCO 1 FREQ", CY);
        knob(x + 84, Y1 + 30, P(P_O1_SHAPE), "SHAPE", CY);
        knob(x + 160, Y1 + 30, P(P_O1_PW), "PW", CY);
        tog(x + 246, Y1 + 56, 130, P(P_SYNC), "SYNC", CY);
        knob(x + 8, Y1 + 136, P(P_O2_FREQ), "VCO 2 FREQ", CY);
        knob(x + 84, Y1 + 136, P(P_O2_DETUNE), "DETUNE", CY);
        knob(x + 160, Y1 + 136, P(P_O2_SHAPE), "SHAPE", CY);
        knob(x + 236, Y1 + 136, P(P_O2_PW), "PW", CY);
        tog(x + 14, Y1 + 240, 176, P(P_O2_LOFREQ), "VCO 2 LOW FREQ", CY);
        tog(x + 200, Y1 + 240, 176, P(P_O2_KEY), "VCO 2 KEYBOARD", CY);
    }
    {
        float x = 420;
        card(x, Y1, 172, H1, "02", "MIXER", CY);
        knob(x + 12, Y1 + 30, P(P_O1_LEVEL), "VCO 1", CY);
        knob(x + 90, Y1 + 30, P(P_O2_LEVEL), "VCO 2", CY);
        knob(x + 12, Y1 + 136, P(P_SUB), "SUB OCT", CY);
        knob(x + 90, Y1 + 136, P(P_NOISE), "NOISE", CY);
    }
    {
        float x = 602;
        card(x, Y1, 586, H1, "03", "FILTER  SEM 2-POLE", CY);
        add<FilterGraph>(proc, CY)->setBounds((int)x + 12, (int)Y1 + 32, 340, 200);
        knob(x + 360, Y1 + 30, P(P_CUTOFF), "FREQUENCY", CY);
        knob(x + 436, Y1 + 30, P(P_RESO), "RESONANCE", CY);
        knob(x + 512, Y1 + 30, P(P_FMODE), "MODE", CY);
        knob(x + 360, Y1 + 136, P(P_FE_AMT), "ENV AMT", CY);
        tog(x + 446, Y1 + 150, 126, P(P_FE_VEL), "VELOCITY", CY);
        tog(x + 446, Y1 + 180, 126, P(P_BP), "BAND PASS", CY);
        add<SSeg>(juce::StringArray{"TRACK OFF", "HALF", "FULL"}, CY, P(P_TRACK))->setBounds((int)x + 12, (int)Y1 + 244, 340, 26);
    }
    auto env = [&](float x, const char *code, const char *t, Colour c, int a, int d, int s, int r, int gw) {
        card(x, Y1, 400, H1, code, t, c);
        add<EnvGraph>(proc, a, d, s, r, c)->setBounds((int)x + 12, (int)Y1 + 32, gw, 140);
        for (int i = 0; i < 4; i++)
            knob(x + 12 + (float)i * 76, Y1 + 180, P(a + i), i == 0 ? "ATTACK" : i == 1 ? "DECAY" : i == 2 ? "SUSTAIN" : "RELEASE", c);
    };
    env(1198, "04", "FILTER ENVELOPE", CY, P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, 376);
    env(1608, "05", "LOUDNESS ENVELOPE", CY, P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, 296);
    knob(1608 + 318, Y1 + 30, P(P_AE_AMT), "AMOUNT", CY);
    tog(1608 + 318, Y1 + 120, 70, P(P_AE_VEL), "VELO", CY);

    /* ---- row 2: the LFO, X-MOD, the aftertouch, the effects, the voice */
    const float Y2 = 430, H2 = 316;
    auto dests = [&](float x, float y, std::initializer_list<std::pair<int, const char *>> d, Colour c) {
        int i = 0;
        for (auto &[p, l] : d) {
            tog(x + (float)(i % 2) * 122, y + (float)(i / 2) * 30, 116, P(p), l, c);
            i++;
        }
    };
    {
        float x = 18;
        card(x, Y2, 410, H2, "06", "LFO", CY);
        add<SList>(P(P_LFO_SHAPE), "SHAPE", CY)->setBounds((int)x + 12, (int)Y2 + 34, 220, 26);
        tog(x + 244, Y2 + 35, 150, P(P_LFO_SYNC), "CLOCK SYNC", CY);
        knob(x + 12, Y2 + 70, P(P_LFO_FREQ), "FREQUENCY", CY);
        knob(x + 88, Y2 + 70, P(P_LFO_AMT), "INITIAL AMT", CY);
        dests(x + 164, Y2 + 72, {{P_LFO_VCO1, "VCO 1"}, {P_LFO_VCO2, "VCO 2"}, {P_LFO_PW1, "PW 1"}, {P_LFO_PW2, "PW 2"},
                                 {P_LFO_AMP, "AMP"}, {P_LFO_FFREQ, "FILTR FREQ"}, {P_LFO_FMODE, "FILTR MODE"}}, CY);
    }
    {
        float x = 438;
        card(x, Y2, 330, H2, "07", "X-MOD", CY);
        knob(x + 12, Y2 + 34, P(P_XM_FENV), "FILTER ENV", CY);
        knob(x + 12, Y2 + 140, P(P_XM_VCO2), "VCO 2", CY);
        dests(x + 86, Y2 + 40, {{P_XM_VCO1, "VCO 1"}, {P_XM_SHAPE1, "SHAPE 1"}, {P_XM_PW1, "PW 1"}, {P_XM_FFREQ, "FILTR FREQ"},
                                {P_XM_FMODE, "FILTR MODE"}, {P_XM_NORMBP, "NORM-BP"}}, CY);
    }
    {
        float x = 778;
        card(x, Y2, 330, H2, "08", "AFTERTOUCH", CY);
        knob(x + 12, Y2 + 34, P(P_AT_AMT), "AMOUNT", CY);
        dests(x + 86, Y2 + 40, {{P_AT_VCO1, "VCO 1"}, {P_AT_VCO2, "VCO 2"}, {P_AT_LFO, "LFO AMT"}, {P_AT_AMP, "LOUDNESS"},
                                {P_AT_FFREQ, "FILTR FREQ"}, {P_AT_FMODE, "FILTR MODE"}}, CY);
        knob(x + 12, Y2 + 140, P(P_PB_RANGE), "BEND RANGE", CY);
    }
    {
        float x = 1118;
        card(x, Y2, 520, H2, "09", "DISTORTION  EFFECTS A > B", PU);
        tog(x + 12, Y2 + 34, 110, P(P_FX_ON), "EFFECTS", PU);
        knob(x + 12, Y2 + 70, P(P_DIST), "DISTORTION", PU);
        for (int s = 0; s < 2; s++) {
            float y = Y2 + 34 + (float)s * 122;
            int b = s ? P_FXB_TYPE : P_FXA_TYPE;
            add<SList>(P(b), s ? "B" : "A", PU)->setBounds((int)x + 132, (int)y, 240, 26);
            tog(x + 382, y + 1, 126, P(b + 4), "CLOCK SYNC", PU);
            knob(x + 140, y + 32, P(b + 1), "MIX", PU, 32);
            knob(x + 216, y + 32, P(b + 2), "PARAM 1", PU, 32);
            knob(x + 292, y + 32, P(b + 3), "PARAM 2", PU, 32);
        }
    }
    {
        float x = 1648;
        card(x, Y2, 354, H2, "10", "VOICE", AM);
        knob(x + 12, Y2 + 34, P(P_VINTAGE), "DETUNE", AM);
        knob(x + 88, Y2 + 34, P(P_GLIDE_RATE), "PORTAMENTO", AM);
        knob(x + 164, Y2 + 34, P(P_VCM), "VCM", AM);
        knob(x + 240, Y2 + 34, P(P_SPREAD), "PAN SPREAD", AM);
        tog(x + 12, Y2 + 124, 104, P(P_VINTAGE_MODE), "VINTAGE", AM);
        tog(x + 124, Y2 + 124, 104, P(P_GLIDE), "PORTA", AM);
        tog(x + 236, Y2 + 124, 104, P(P_FINISH), "FINISH", AM);
        tog(x + 12, Y2 + 156, 104, P(P_UNISON), "UNISON", AM);
        add<SList>(P(P_UNI_VOICES), "", AM)->setBounds((int)x + 124, (int)Y2 + 156, 104, 24);
        add<SList>(P(P_UNI_KEYMODE), "", AM)->setBounds((int)x + 236, (int)Y2 + 156, 104, 24);
        knob(x + 12, Y2 + 190, P(P_PGM_VOL), "PRGM VOL", AM);
        add<SList>(P(P_GLIDE_MODE), "", AM)->setBounds((int)x + 96, (int)Y2 + 214, 244, 24);
    }
}

void StudioView::step(int d)
{
    const int n = proc.programCount();
    if (n > 0)
        panel.gotoProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
}

void StudioView::paint(juce::Graphics &g)
{
    /* the glass: dark, a little lighter in the middle, a faint diagonal sheen; the frames lit */
    g.setGradientFill(juce::ColourGradient(Colour(0xff17191c), (float)W * 0.5f, (float)H * 0.45f, Colour(0xff0a0b0d), 0.0f, 0.0f, true));
    g.fillAll();
    {
        juce::Path sheen;
        sheen.startNewSubPath(1250.0f, 0.0f); sheen.lineTo(1340.0f, 0.0f); sheen.lineTo(1110.0f, (float)H); sheen.lineTo(1020.0f, (float)H); sheen.closeSubPath();
        g.setColour(juce::Colours::white.withAlpha(0.018f));
        g.fillPath(sheen);
    }
    for (auto &c : cards)
        frame(g, c.r, c.title, c.c);
    dotText(g, "OBERBUERGERMEISTER", juce::Rectangle<float>(22, 14, 380, 24), 21.0f, AM, juce::Justification::centredLeft);
    dotText(g, "POLY SYNTH / STUDIO", juce::Rectangle<float>(24, 46, 300, 12), 10.0f, CY, juce::Justification::centredLeft, false);
    dotText(g, "VOICES", juce::Rectangle<float>(1112, 19, 64, 12), 10.0f, CY, juce::Justification::centredLeft);
    dotText(g, "SWTDR34MZ", juce::Rectangle<float>((float)W - 140, (float)H - 11, 124, 9), 8.0f, CY, juce::Justification::centredRight, false);
}
