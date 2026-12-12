/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER) */
/* STUDIO (see StudioView.h): drawn as vectors at the screen's own resolution, in the STUDIO look of the other
 * synths (DR34MLESS, HOLYMOLY): smoked glass cards, each part of the voice its own colour of light, the curves on
 * phosphor screens. Here in the OB-6's colours: cyan light, a gold name. */
#include "StudioView.h"
#include <array>
#include <cmath>

using juce::Colour;
using namespace f5;
namespace {
constexpr float kPi = 3.14159265f;
const Colour TXT(0xffe8ebf4), DIM(0xff8088a6), GLASS(0xcc0e1116), GLASS2(0xd813171d), EDGE(0xff2a323c), WHITE(0xffffffff);
const Colour C_OSC(0xffdfeaf2), C_FLT(0xff35d6ec), C_ENV(0xffe8b84a), C_VCA(0xff8fb8ff), C_E3(0xfff07ad8), C_LFO(0xffb48cff),
    C_MOD(0xffff6f9a), C_FX(0xff6fd0ff), C_SEQ(0xff48f0b8), C_HEAD(0xff35d6ec), C_GOLD(0xffc9a24a);

juce::Font label(float h) { return f5ui::font(f5ui::Face::label, h); }
juce::Font title(float h) { return f5ui::font(f5ui::Face::title, h); }
juce::Font mono(float h) { return f5ui::font(f5ui::Face::mono, h); }

void glowStroke(juce::Graphics &g, const juce::Path &p, Colour c, float core, float spread = 1.0f)
{
    auto st = [&](float w) { return juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
    g.setColour(c.withAlpha(0.06f)); g.strokePath(p, st(core * 6.0f * spread));
    g.setColour(c.withAlpha(0.13f)); g.strokePath(p, st(core * 3.2f * spread));
    g.setColour(c.withAlpha(0.95f)); g.strokePath(p, st(core));
    g.setColour(WHITE.withAlpha(0.35f)); g.strokePath(p, st(core * 0.35f));
}
void glowText(juce::Graphics &g, const juce::String &s, juce::Rectangle<float> r, juce::Justification j, Colour c, float glow = 1.0f)
{
    for (int k = 0; k < 3; k++) {
        float o = 1.0f + (float)k * 1.3f;
        g.setColour(c.withAlpha(0.05f * glow));
        g.drawText(s, r.translated(o, 0), j); g.drawText(s, r.translated(-o, 0), j);
        g.drawText(s, r.translated(0, o), j); g.drawText(s, r.translated(0, -o), j);
    }
    g.setColour(c); g.drawText(s, r, j);
}
/* a phosphor screen, and the glass over it */
void screen(juce::Graphics &g, juce::Rectangle<float> r, Colour tint)
{
    juce::ColourGradient bg(Colour(0xff0a0a1a).interpolatedWith(tint, 0.05f), r.getCentreX(), r.getCentreY(), Colour(0xff030308), r.getX(), r.getY(), true);
    g.setGradientFill(bg); g.fillRoundedRectangle(r, 5.0f);
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    for (float y = r.getY() + 1.5f; y < r.getBottom(); y += 3.0f) { g.setColour(Colour(0x09ffffff)); g.fillRect(r.getX(), y, r.getWidth(), 0.6f); }
    for (int k = 1; k < 8; k++) { float x = r.getX() + r.getWidth() * (float)k / 8.0f; g.setColour(tint.withAlpha(0.06f)); g.drawLine(x, r.getY(), x, r.getBottom(), 0.6f); }
    for (int k = 1; k < 4; k++) { float y = r.getY() + r.getHeight() * (float)k / 4.0f; g.setColour(tint.withAlpha(0.06f)); g.drawLine(r.getX(), y, r.getRight(), y, 0.6f); }
}
void screenGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    juce::ColourGradient sh(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX() + r.getWidth() * 0.35f, r.getY() + r.getHeight() * 0.7f, false);
    g.setGradientFill(sh); g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Colour(0xff2c2c4c)); g.drawRoundedRectangle(r, 5.0f, 1.0f);
}
void corners(juce::Graphics &g, juce::Rectangle<float> r, Colour c, float len, float th)
{
    g.setColour(c);
    auto L = [&](float x, float y, float dx, float dy) { g.drawLine(x, y, x + dx * len, y, th); g.drawLine(x, y, x, y + dy * len, th); };
    L(r.getX(), r.getY(), 1, 1); L(r.getRight(), r.getY(), -1, 1); L(r.getX(), r.getBottom(), 1, -1); L(r.getRight(), r.getBottom(), -1, -1);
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
} // namespace

using Part = StudioView::Part;

/* ------------------------------------------------------------------------------- a knob --- */
/* machined ring, dark glass centre, a light running round its scale; the value under its name */
class SKnob : public Part
{
public:
    SKnob(std::function<juce::RangedAudioParameter *()> t, juce::String l, Colour c, float d = 38.0f) : target(std::move(t)), name(std::move(l)), colour(c), diam(d) {}
    void paint(juce::Graphics &g) override
    {
        auto *p = target();
        if (!p) return;
        float cx = (float)getWidth() * 0.5f, R = diam * 0.5f, cy = R + 6.0f;
        const float a0 = -0.75f * kPi, a1 = 0.75f * kPi;
        bool bip = lo(p) < 0;
        float f = p->getValue(), av = a0 + (a1 - a0) * f, from = bip ? 0.0f : a0;
        juce::Path tr; tr.addCentredArc(cx, cy, R, R, 0, a0, a1, true);
        g.setColour(Colour(0xff17172a)); g.strokePath(tr, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (std::abs(av - from) > 0.01f) {
            juce::Path va; va.addCentredArc(cx, cy, R, R, 0, std::min(from, av), std::max(from, av), true);
            glowStroke(g, va, colour, 2.3f, 0.8f);
        }
        float br = R - 7.0f;
        g.setColour(Colour(0x90000000)); g.fillEllipse(cx - br - 1.5f, cy - br + 2.5f, br * 2 + 3, br * 2 + 3);
        juce::ColourGradient ring(Colour(0xff5c5e72), cx, cy - br, Colour(0xff141420), cx, cy + br, false);
        g.setGradientFill(ring); g.fillEllipse(cx - br, cy - br, br * 2, br * 2);
        for (int k = 0; k < 48; k++) {
            float a = (float)k / 48.0f * 2 * kPi, lit = 0.5f + 0.5f * std::cos(a);
            g.setColour(k % 2 ? Colour(0x30000000) : Colour::greyLevel(0.5f + 0.4f * lit).withAlpha(0.1f + 0.12f * lit));
            g.drawLine(cx + std::sin(a) * br * 0.84f, cy - std::cos(a) * br * 0.84f, cx + std::sin(a) * br * 0.99f, cy - std::cos(a) * br * 0.99f, 0.6f);
        }
        float cr = br * 0.78f;
        juce::ColourGradient cap(Colour(0xff25253a), cx, cy - cr, Colour(0xff08080e), cx, cy + cr, false);
        g.setGradientFill(cap); g.fillEllipse(cx - cr, cy - cr, cr * 2, cr * 2);
        juce::ColourGradient spec(Colour(0x22ffffff), cx, cy - cr, Colour(0x00ffffff), cx, cy, false);
        g.setGradientFill(spec); g.fillEllipse(cx - cr * 0.75f, cy - cr * 0.95f, cr * 1.5f, cr * 0.9f);
        float px = cx + std::sin(av) * cr * 0.8f, py = cy - std::cos(av) * cr * 0.8f;
        g.setColour(TXT.withAlpha(0.9f));
        g.drawLine(cx + std::sin(av) * cr * 0.25f, cy - std::cos(av) * cr * 0.25f, px, py, 1.7f);
        g.setColour(colour.withAlpha(0.35f)); g.fillEllipse(px - 3.5f, py - 3.5f, 7, 7);
        g.setColour(colour); g.fillEllipse(px - 1.6f, py - 1.6f, 3.2f, 3.2f);
        float ty = cy + R + 4.0f;
        g.setFont(label(13.5f));
        g.setColour(TXT.withAlpha(0.92f));
        g.drawFittedText(name, juce::Rectangle<int>(0, (int)ty, getWidth(), 16), juce::Justification::centred, 1, 0.8f);
        g.setFont(mono(12.5f));
        g.setColour(colour.withAlpha(0.85f).interpolatedWith(DIM, 0.3f));
        g.drawFittedText(textOf(p, ival(p)), juce::Rectangle<int>(0, (int)ty + 16, getWidth(), 15), juce::Justification::centred, 1, 0.75f);
    }
    void poll() override { if (auto *p = target()) if (p != last || p->getValue() != shown) { last = p; shown = p->getValue(); repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target(); f.label = name; return f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menu = hostMenu(*this, e, target());
        if (menu) return;
        if (auto *p = target()) { startV = ival(p); edit = std::make_unique<Edit>(p); }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (menu || !p || !edit) return;
        float d = (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
        int range = hi(p) - lo(p);
        float px = juce::jlimit(1.0f, 22.0f, 230.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        setI(p, startV + (int)std::lround(d / px));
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
        setI(p, ival(p) + d * (hi(p) - lo(p) > 200 ? 2 : 1));
    }
    std::function<juce::RangedAudioParameter *()> target;
    juce::String name;

private:
    Colour colour;
    float diam, shown = -1.0f, startV = 0;
    juce::RangedAudioParameter *last = nullptr;
    std::unique_ptr<Edit> edit;
    bool menu = false;
};

/* ------------------------------------------------------------------- a list (a choice) --- */
/* a glass box with the choice's name: click - all of them in a menu; the wheel steps through them */
class SList : public Part
{
public:
    float labelW = 0.0f;   /* (a fixed width for the name, so a column of them lines up) */
public:
    SList(std::function<juce::RangedAudioParameter *()> t, juce::String l, Colour c) : target(std::move(t)), name(std::move(l)), colour(c) {}
    void paint(juce::Graphics &g) override
    {
        auto *p = target();
        if (!p) return;
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        float lw = name.isEmpty() ? 0.0f : labelW > 0.0f ? labelW : juce::jmin(r.getWidth() * 0.4f, f5ui::textWidth(label(13.0f), name) + 12.0f);
        if (lw > 0) {
            g.setFont(label(13.0f)); g.setColour(DIM.brighter(0.3f));
            g.drawFittedText(name, r.removeFromLeft(lw).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
        g.setColour(hover ? GLASS2.brighter(0.1f) : GLASS2); g.fillRoundedRectangle(r, 4.0f);
        g.setColour(hover ? colour.withAlpha(0.6f) : EDGE.brighter(0.25f)); g.drawRoundedRectangle(r, 4.0f, 1.0f);
        juce::Path ar; float ax = r.getRight() - 11, ay = r.getCentreY();
        ar.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour(colour.withAlpha(0.7f)); g.fillPath(ar);
        g.setFont(mono(13.0f));
        glowText(g, textOf(p, ival(p)).trim(), r.reduced(8, 0).withTrimmedRight(12), juce::Justification::centredLeft, TXT, 0.5f);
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
        auto opt = juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth())
                       .withMaximumNumColumns(n > 120 ? 8 : n > 60 ? 5 : n > 24 ? 3 : 1);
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
class SSeg : public Part
{
public:
    /* a parameter's values lo..hi, or (get/set) a local choice */
    SSeg(juce::StringArray n, Colour c, std::function<juce::RangedAudioParameter *()> t) : names(std::move(n)), colour(c), target(std::move(t)) {}
    SSeg(juce::StringArray n, Colour c, std::function<int()> g, std::function<void(int)> s) : names(std::move(n)), colour(c), get(std::move(g)), set(std::move(s)) {}
    int cur() { if (target) { auto *p = target(); return p ? ival(p) - lo(p) : 0; } return get ? get() : 0; }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(GLASS2); g.fillRoundedRectangle(r, 4.0f);
        g.setColour(EDGE.brighter(0.25f)); g.drawRoundedRectangle(r, 4.0f, 1.0f);
        int n = names.size(), c = cur();
        bool toggle = n == 1;
        for (int k = 0; k < n; k++) {
            auto cell = r.withWidth(r.getWidth() / (float)n).withX(r.getX() + r.getWidth() * (float)k / (float)n);
            if (k > 0) { g.setColour(EDGE); g.drawLine(cell.getX(), cell.getY() + 5, cell.getX(), cell.getBottom() - 5, 1.0f); }
            bool on = toggle ? c > 0 : k == c;
            auto in = cell.reduced(2.5f);
            if (on) {
                juce::ColourGradient lit(colour.withAlpha(0.05f), 0, in.getY(), colour.withAlpha(0.26f), 0, in.getBottom(), false);
                g.setGradientFill(lit); g.fillRoundedRectangle(in, 3.0f);
                juce::Path bar; bar.startNewSubPath(in.getX() + 5, in.getBottom() - 1.2f); bar.lineTo(in.getRight() - 5, in.getBottom() - 1.2f);
                glowStroke(g, bar, colour, 1.5f, 0.6f);
            }
            g.setFont(label(n > 5 ? 12.5f : 13.5f));
            if (on) glowText(g, names[k], in.translated(0, -1), juce::Justification::centred, TXT, 0.6f);
            else { g.setColour(DIM.brighter(0.2f)); g.drawFittedText(names[k], in.translated(0, -1).toNearestInt(), juce::Justification::centred, 1, 0.75f); }
        }
    }
    void poll() override { int c = cur(); if (c != shown) { shown = c; repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target ? target() : nullptr; f.label = names.joinIntoString(" / "); return f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = target ? target() : nullptr;
        if (hostMenu(*this, e, p)) return;
        int n = names.size();
        int k = n == 1 ? (cur() > 0 ? 0 : 1) : juce::jlimit(0, n - 1, (int)(e.position.x / (float)getWidth() * (float)n));
        if (p) { Edit ed(p); setI(p, lo(p) + k); }
        else if (set) set(k);
        repaint();
    }

private:
    juce::StringArray names;
    Colour colour;
    std::function<juce::RangedAudioParameter *()> target;
    std::function<int()> get;
    std::function<void(int)> set;
    int shown = -1;
};

/* --------------------------------------------------------------------- a bar (amounts) --- */
/* a thin bar of light, dragged sideways (bipolar ones light from the middle) */
class SBar : public Part
{
public:
    SBar(std::function<juce::RangedAudioParameter *()> t, Colour c) : target(std::move(t)), colour(c) {}
    void paint(juce::Graphics &g) override
    {
        auto *p = target();
        if (!p) return;
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        auto tx = r.removeFromRight(48.0f);
        auto tr = r.withSizeKeepingCentre(r.getWidth() - 6, 4.0f);
        g.setColour(Colour(0xff17172a)); g.fillRoundedRectangle(tr, 2.0f);
        bool bip = lo(p) < 0;
        float f = p->getValue(), x0 = bip ? tr.getCentreX() : tr.getX(), x1 = tr.getX() + tr.getWidth() * f;
        if (std::abs(x1 - x0) > 0.5f) {
            juce::Path b; b.startNewSubPath(x0, tr.getCentreY()); b.lineTo(x1, tr.getCentreY());
            glowStroke(g, b, colour, 2.4f, 0.6f);
        }
        g.setColour(TXT); g.fillEllipse(x1 - 3.0f, tr.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setFont(mono(12.5f)); g.setColour(colour.interpolatedWith(TXT, 0.4f));
        g.drawText(textOf(p, ival(p)).trim(), tx, juce::Justification::centredRight);
    }
    void poll() override { if (auto *p = target()) if (p != last || p->getValue() != shown) { last = p; shown = p->getValue(); repaint(); } }
    swtd::Found tip() override { swtd::Found f; f.param = target(); return f; }
    void mouseDown(const juce::MouseEvent &e) override { if (hostMenu(*this, e, target())) return; edit = std::make_unique<Edit>(target()); mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (!p || !edit) return;
        float w = (float)getWidth() - 56.0f;
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, (e.position.x - 4.0f) / w));
    }
    void mouseUp(const juce::MouseEvent &) override { edit.reset(); }
    void mouseDoubleClick(const juce::MouseEvent &) override { if (auto *p = target()) { Edit ed(p); p->setValueNotifyingHost(p->getDefaultValue()); } }

private:
    std::function<juce::RangedAudioParameter *()> target;
    Colour colour;
    float shown = -1.0f;
    juce::RangedAudioParameter *last = nullptr;
    std::unique_ptr<Edit> edit;
};

/* ---------------------------------------------------------------------- the envelopes --- */
/* (delay,) attack, decay, sustain, release as a shape: the corners dragged (attack, decay sideways; sustain up and
 * down; release sideways) */
/* ---------------------------------------------------------------------- the envelopes --- */
/* (delay,) attack, decay, sustain, release as a shape: the corners dragged (attack, decay sideways; sustain up and
 * down; release sideways) */
class EnvGraph : public Part
{
public:
    EnvGraph(ObmProcessor &p, int a, int d, int s, int r, int dl, Colour c) : proc(p), pa(a), pd(d), ps(s), pr(r), pdl(dl), colour(c) {}
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(1.0f); }
    std::array<juce::Point<float>, 5> pts() const
    {
        auto r = area().reduced(10.0f, 12.0f);
        float seg = r.getWidth() / 4.4f;
        auto t = [&](int p) { return (float)proc.value(p) / 127.0f * seg; };
        float x = r.getX() + (pdl >= 0 ? t(pdl) * 0.6f : 0.0f);
        float sus = r.getBottom() - r.getHeight() * (float)proc.value(ps) / 127.0f;
        juce::Point<float> p0(x, r.getBottom()), p1(x + t(pa) + 2, r.getY()), p2(p1.x + t(pd) + 2, sus), p3(p2.x + seg * 0.7f, sus),
            p4(p3.x + t(pr) + 2, r.getBottom());
        return {p0, p1, p2, p3, p4};
    }
    void paint(juce::Graphics &g) override
    {
        auto r = area();
        screen(g, r, colour);
        auto P = pts();
        juce::Path fill, line;
        line.startNewSubPath(area().getX() + 10, P[0].y);
        line.lineTo(P[0]);
        auto curve = [&](juce::Path &pt, juce::Point<float> a, juce::Point<float> b, bool up) {
            for (int i = 1; i <= 16; i++) {
                float t = (float)i / 16.0f, k = up ? t : 1.0f - std::pow(1.0f - t, 2.6f);
                pt.lineTo(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * k);
            }
        };
        curve(line, P[0], P[1], true);
        curve(line, P[1], P[2], false);
        line.lineTo(P[3]);
        curve(line, P[3], P[4], false);
        fill = line;
        fill.lineTo(P[4].x, r.getBottom() - 12); fill.lineTo(P[0].x, r.getBottom() - 12); fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(colour.withAlpha(0.22f), 0, r.getY(), colour.withAlpha(0.02f), 0, r.getBottom(), false));
        g.fillPath(fill);
        glowStroke(g, line, colour, 1.8f, 0.7f);
        for (int i = 1; i < 5; i++) {
            if (i == 3) continue;
            bool h = i == hot;
            g.setColour(colour.withAlpha(h ? 0.45f : 0.2f)); g.fillEllipse(P[i].x - 6, P[i].y - 6, 12, 12);
            g.setColour(h ? WHITE : colour); g.fillEllipse(P[i].x - 2.5f, P[i].y - 2.5f, 5, 5);
        }
        screenGlass(g, r);
    }
    void poll() override
    {
        int s = proc.value(pa) * 7 + proc.value(pd) * 131 + proc.value(ps) * 1777 + proc.value(pr) * 31337 + (pdl >= 0 ? proc.value(pdl) * 7919 : 0);
        if (s != sum) { sum = s; repaint(); }
    }
    swtd::Found tip() override { swtd::Found f; int p = hot == 1 ? pa : hot == 2 ? pd : hot == 4 ? pr : -1; f.param = p >= 0 ? proc.param(p) : nullptr; f.label = "Envelope"; return f; }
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
        int ds = (int)std::lround(-(float)e.getDistanceFromDragStartY() / (area().getHeight() - 24.0f) * 100.0f);
        if (grab == 1) setI(proc.param(pa), startT + dt);
        if (grab == 2) { setI(proc.param(pd), startT + dt); setI(proc.param(ps), startS + ds); }
        if (grab == 3) setI(proc.param(ps), startS + ds);
        if (grab == 4) setI(proc.param(pr), startT + dt);
    }
    void mouseUp(const juce::MouseEvent &) override { grab = -1; edits.clear(); }

private:
    ObmProcessor &proc;
    int pa, pd, ps, pr, pdl;
    Colour colour;
    int sum = -1, hot = -1, grab = -1, startT = 0, startS = 0;
    std::vector<std::unique_ptr<Edit>> edits;
};

/* -------------------------------------------------------------------------- the filter --- */
/* the low pass as its curve (2 or 4 poles, the resonance's peak), the high pass shaded: drag the point - sideways the
 * cutoff, up and down the resonance */
class GlassButton : public Part
{
public:
    GlassButton(juce::String t, std::function<void(juce::Component &)> f, Colour c) : text(std::move(t)), onClick(std::move(f)), colour(c) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(GLASS2); g.fillRoundedRectangle(r, 4.0f);
        if (hover) { g.setColour(colour.withAlpha(0.1f)); g.fillRoundedRectangle(r, 4.0f); }
        g.setColour(hover ? colour.withAlpha(0.7f) : EDGE.brighter(0.3f)); g.drawRoundedRectangle(r, 4.0f, 1.1f);
        corners(g, r.reduced(3.0f), colour.withAlpha(hover ? 0.9f : 0.45f), 5.0f, 1.1f);
        g.setFont(title(15.5f));
        if (hover) glowText(g, text, r, juce::Justification::centred, TXT, 0.8f);
        else { g.setColour(TXT.withAlpha(0.88f)); g.drawText(text, r, juce::Justification::centred); }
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

/* the program: number and name on a screen (click: the program menu), the output's scope beside */
class ProgDisplay : public Part
{
public:
    ProgDisplay(ObmProcessor &p, ObmPanel &pn) : proc(p), panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        /* the screen, the number and the name drawn once (again when they change); only the scope's line each frame */
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        const float ps = juce::jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        int n = proc.getCurrentProgram();
        juce::String key = juce::String(n) + (proc.edited() ? "*" : "") + proc.programName() + juce::String(ps);
        if (key != cacheKey || !cache.isValid()) {
            cacheKey = key;
            cache = juce::Image(juce::Image::ARGB, (int)std::ceil((float)getWidth() * ps), (int)std::ceil((float)getHeight() * ps), true);
            juce::Graphics c(cache);
            c.addTransform(juce::AffineTransform::scale(ps));
            screen(c, r, C_HEAD);
            auto in = r.reduced(12.0f, 4.0f);
            in.removeFromRight(150.0f);
            c.setFont(mono(13.0f)); c.setColour(C_HEAD.withAlpha(0.85f));
            c.drawText(juce::String(n + 1).paddedLeft('0', 3) + (proc.edited() ? " *" : ""), in.removeFromTop(16), juce::Justification::centredLeft);
            c.setFont(title(22.0f));
            glowText(c, proc.programName(), in, juce::Justification::centredLeft, TXT, 0.8f);
        }
        g.drawImage(cache, getLocalBounds().toFloat());
        auto sc = r.reduced(12.0f, 4.0f).removeFromRight(150.0f).reduced(0, 6);
        juce::Path s;
        for (int i = 0; i < 150; i++) {
            float v = proc.scope[(size_t)(i * 3)].load();
            float x = sc.getX() + (float)i, y = sc.getCentreY() - juce::jlimit(-1.0f, 1.0f, v * 2.5f) * sc.getHeight() * 0.45f;
            if (!i) s.startNewSubPath(x, y); else s.lineTo(x, y);
        }
        glowStroke(g, s, C_FX, 1.2f, 0.5f);
        screenGlass(g, r);
    }
    void poll() override
    {
        int s = proc.scopeSeq.load();
        if (s != seq && ++tick % 2 == 0) { seq = s; repaint(); }   /* (the scope at 15 frames a second: enough to see) */
    }
    void mouseDown(const juce::MouseEvent &) override { panel.programMenu(getScreenBounds()); }
    swtd::Found tip() override { swtd::Found f; f.label = "Program"; return f; }

private:
    ObmProcessor &proc;
    ObmPanel &panel;
    int seq = -1, tick = 0;
    juce::Image cache;
    juce::String cacheKey;
};

/* ---------------------------------------------------------------------------- the view --- */
/* -------------------------------------------------------------------------- the filter --- */
/* the SEM's curve: low pass, notch, high pass as MODE turns them (or the band pass), the resonance's peak; drag the
 * point - sideways the frequency, up and down the resonance */
class FilterGraph : public Part
{
public:
    explicit FilterGraph(ObmProcessor &p) : proc(p) {}
    static float hzOf(int v) { return 20.0f * std::exp2((float)v * 10.0f / 1023.0f); }
    float xOf(float hz, juce::Rectangle<float> r) const { return r.getX() + r.getWidth() * std::log2(hz / 20.0f) / 10.0f; }
    float dbY(float db, juce::Rectangle<float> r) const { return r.getY() + r.getHeight() * (0.3f - db / 60.0f); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        screen(g, r, C_FLT);
        auto in = r.reduced(6.0f, 8.0f);
        const float fc = hzOf(proc.value(P_CUTOFF)), res = (float)proc.value(P_RESO) / 127.0f;
        const float k = 2.0f - 1.94f * std::sqrt(res), md = (float)proc.value(P_FMODE) / 127.0f;
        const bool bp = proc.value(P_BP) > 0;
        const float lw = juce::jlimit(0.0f, 1.0f, 2.0f - 2.0f * md), hw = juce::jlimit(0.0f, 1.0f, 2.0f * md);
        juce::Path line, fill;
        for (int i = 0; i <= 200; i++) {
            float x = in.getX() + in.getWidth() * (float)i / 200.0f, hz = 20.0f * std::exp2(10.0f * (float)i / 200.0f);
            float w = hz / fc;
            /* H = (lw - hw w^2 or the band's k w) / (1 - w^2 + j k w) */
            float re = 1.0f - w * w, im = k * w, den = re * re + im * im + 1e-9f;
            float nr, ni;
            if (bp) { nr = 0.0f; ni = k * w * 1.5f * (0.55f + 0.45f * k); }
            else { nr = lw - hw * w * w; ni = 0.0f; }
            float mag = std::sqrt((nr * nr + ni * ni) / den);
            float db = juce::jlimit(-58.0f, 24.0f, 20.0f * std::log10(mag + 1e-6f));
            float y = juce::jmin(dbY(db, in), in.getBottom());
            if (!i) line.startNewSubPath(x, y); else line.lineTo(x, y);
        }
        fill = line;
        fill.lineTo(in.getRight(), in.getBottom()); fill.lineTo(in.getX(), in.getBottom()); fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(C_FLT.withAlpha(0.2f), 0, in.getY(), C_FLT.withAlpha(0.02f), 0, in.getBottom(), false));
        g.fillPath(fill);
        glowStroke(g, line, C_FLT, 1.8f, 0.7f);
        auto pt = handle(in);
        g.setColour(C_FLT.withAlpha(hot ? 0.45f : 0.22f)); g.fillEllipse(pt.x - 7, pt.y - 7, 14, 14);
        g.setColour(hot ? WHITE : C_FLT); g.fillEllipse(pt.x - 2.6f, pt.y - 2.6f, 5.2f, 5.2f);
        g.setFont(mono(12.5f)); g.setColour(DIM);
        for (float hz : {100.0f, 1000.0f, 10000.0f})
            g.drawText(hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", juce::Rectangle<float>(xOf(hz, in) - 20, in.getBottom() - 15, 40, 14), juce::Justification::centred);
        juce::String mode = bp ? "BAND PASS" : md < 0.2f ? "LOW PASS" : md > 0.8f ? "HIGH PASS" : std::abs(md - 0.5f) < 0.1f ? "NOTCH" : md < 0.5f ? "LP > NOTCH" : "NOTCH > HP";
        g.drawText("SEM 12 dB  " + mode, in.removeFromTop(16).removeFromRight(220), juce::Justification::centredRight);
        screenGlass(g, r);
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
        bool h = handle(getLocalBounds().toFloat().reduced(7.0f, 9.0f)).getDistanceFrom(e.position) < 14;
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
        float w = (float)getWidth() - 14.0f;
        setI(proc.param(P_CUTOFF), sf + (int)std::lround((float)e.getDistanceFromDragStartX() / w * 1023.0f));
        setI(proc.param(P_RESO), sr + (int)std::lround(-(float)e.getDistanceFromDragStartY() / ((float)getHeight() * 0.5f) * 127.0f));
    }
    void mouseUp(const juce::MouseEvent &) override { e1.reset(); e2.reset(); }
    void mouseExit(const juce::MouseEvent &) override { hot = false; repaint(); }

private:
    ObmProcessor &proc;
    int sum = -1, sf = 0, sr = 0;
    bool hot = false;
    std::unique_ptr<Edit> e1, e2;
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
        add<GlassButton>("<", [this](juce::Component &) { step(-1); }, C_HEAD)->setBounds(420, 12, 36, 50);
        add<ProgDisplay>(proc, panel)->setBounds(460, 10, 600, 54);
        add<GlassButton>(">", [this](juce::Component &) { step(1); }, C_HEAD)->setBounds(1064, 12, 36, 50);
        add<SSeg>(juce::StringArray{"6", "12"}, C_HEAD, G("voices"))->setBounds(1180, 14, 100, 22);
        add<SSeg>(juce::StringArray{"HOST SYNC"}, C_SEQ, G("host_sync"))->setBounds(1124, 42, 156, 22);
        knob(1292, 0, G("volume"), "VOLUME", C_HEAD, 30);
        add<GlassButton>("PHONE", [this](juce::Component &c) { proc.remote.showPanel(*this, c.getBounds().expanded(0, 4)); }, C_FX)->setBounds(1400, 16, 100, 42);
        add<GlassButton>("WRITE", [this](juce::Component &) { panel.writeDialog(); }, C_HEAD)->setBounds(1680, 16, 100, 42);
        add<GlassButton>("PANEL", [this](juce::Component &) { if (onPanel) onPanel(); }, C_HEAD)->setBounds(1790, 16, 212, 42);
    }

    /* ---- row 1: the oscillators, the mixer, the filter, its envelope, the loudness envelope */
    const float Y1 = 74, H1 = 284;
    {
        float x = 18;
        card(x, Y1, 392, H1, "01", "OSCILLATORS", C_OSC);
        knob(x + 8, Y1 + 30, P(P_O1_FREQ), "VCO 1 FREQ", C_OSC);
        knob(x + 84, Y1 + 30, P(P_O1_SHAPE), "SHAPE", C_OSC);
        knob(x + 160, Y1 + 30, P(P_O1_PW), "PW", C_OSC);
        tog(x + 246, Y1 + 56, 130, P(P_SYNC), "SYNC", C_OSC);
        knob(x + 8, Y1 + 136, P(P_O2_FREQ), "VCO 2 FREQ", C_OSC);
        knob(x + 84, Y1 + 136, P(P_O2_DETUNE), "DETUNE", C_OSC);
        knob(x + 160, Y1 + 136, P(P_O2_SHAPE), "SHAPE", C_OSC);
        knob(x + 236, Y1 + 136, P(P_O2_PW), "PW", C_OSC);
        tog(x + 14, Y1 + 240, 176, P(P_O2_LOFREQ), "VCO 2 LOW FREQ", C_OSC);
        tog(x + 200, Y1 + 240, 176, P(P_O2_KEY), "VCO 2 KEYBOARD", C_OSC);
    }
    {
        float x = 420;
        card(x, Y1, 172, H1, "02", "MIXER", C_OSC);
        knob(x + 12, Y1 + 30, P(P_O1_LEVEL), "VCO 1", C_OSC);
        knob(x + 90, Y1 + 30, P(P_O2_LEVEL), "VCO 2", C_OSC);
        knob(x + 12, Y1 + 136, P(P_SUB), "SUB OCT", C_OSC);
        knob(x + 90, Y1 + 136, P(P_NOISE), "NOISE", C_OSC);
    }
    {
        float x = 602;
        card(x, Y1, 586, H1, "03", "FILTER  SEM 2-POLE", C_FLT);
        add<FilterGraph>(proc)->setBounds((int)x + 12, (int)Y1 + 32, 340, 200);
        knob(x + 360, Y1 + 30, P(P_CUTOFF), "FREQUENCY", C_FLT, 44);
        knob(x + 436, Y1 + 30, P(P_RESO), "RESONANCE", C_FLT);
        knob(x + 512, Y1 + 30, P(P_FMODE), "MODE", C_FLT);
        knob(x + 360, Y1 + 136, P(P_FE_AMT), "ENV AMT", C_ENV);
        tog(x + 446, Y1 + 150, 126, P(P_FE_VEL), "VELOCITY", C_ENV);
        tog(x + 446, Y1 + 180, 126, P(P_BP), "BAND PASS", C_FLT);
        add<SSeg>(juce::StringArray{"TRACK OFF", "HALF", "FULL"}, C_FLT, P(P_TRACK))->setBounds((int)x + 12, (int)Y1 + 244, 340, 26);
    }
    auto env = [&](float x, const char *code, const char *t, Colour c, int a, int d, int s, int r, int gw) {
        card(x, Y1, 400, H1, code, t, c);
        add<EnvGraph>(proc, a, d, s, r, -1, c)->setBounds((int)x + 12, (int)Y1 + 32, gw, 140);
        for (int i = 0; i < 4; i++)
            knob(x + 12 + (float)i * 76, Y1 + 180, P(a + i), i == 0 ? "ATTACK" : i == 1 ? "DECAY" : i == 2 ? "SUSTAIN" : "RELEASE", c);
    };
    env(1198, "04", "FILTER ENVELOPE", C_ENV, P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, 376);
    env(1608, "05", "LOUDNESS ENVELOPE", C_VCA, P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, 296);
    knob(1608 + 318, Y1 + 30, P(P_AE_AMT), "AMOUNT", C_VCA);
    tog(1608 + 318, Y1 + 120, 70, P(P_AE_VEL), "VELO", C_VCA);

    /* ---- row 2: the LFO, X-MOD, the aftertouch, the effects, the voice */
    const float Y2 = 368, H2 = 284;
    auto dests = [&](float x, float y, std::initializer_list<std::pair<int, const char *>> d, Colour c) {
        int i = 0;
        for (auto &[p, l] : d) {
            tog(x + (float)(i % 2) * 122, y + (float)(i / 2) * 30, 116, P(p), l, c);
            i++;
        }
    };
    {
        float x = 18;
        card(x, Y2, 410, H2, "06", "LFO", C_LFO);
        add<SList>(P(P_LFO_SHAPE), "SHAPE", C_LFO)->setBounds((int)x + 12, (int)Y2 + 34, 220, 26);
        tog(x + 244, Y2 + 35, 150, P(P_LFO_SYNC), "CLOCK SYNC", C_LFO);
        knob(x + 12, Y2 + 70, P(P_LFO_FREQ), "FREQUENCY", C_LFO);
        knob(x + 88, Y2 + 70, P(P_LFO_AMT), "INITIAL AMT", C_LFO);
        dests(x + 164, Y2 + 72, {{P_LFO_VCO1, "VCO 1"}, {P_LFO_VCO2, "VCO 2"}, {P_LFO_PW1, "PW 1"}, {P_LFO_PW2, "PW 2"},
                                 {P_LFO_AMP, "AMP"}, {P_LFO_FFREQ, "FILTR FREQ"}, {P_LFO_FMODE, "FILTR MODE"}}, C_LFO);
    }
    {
        float x = 438;
        card(x, Y2, 330, H2, "07", "X-MOD", C_MOD);
        knob(x + 12, Y2 + 34, P(P_XM_FENV), "FILTER ENV", C_MOD);
        knob(x + 12, Y2 + 140, P(P_XM_VCO2), "VCO 2", C_MOD);
        dests(x + 86, Y2 + 40, {{P_XM_VCO1, "VCO 1"}, {P_XM_SHAPE1, "SHAPE 1"}, {P_XM_PW1, "PW 1"}, {P_XM_FFREQ, "FILTR FREQ"},
                                {P_XM_FMODE, "FILTR MODE"}, {P_XM_NORMBP, "NORM-BP"}}, C_MOD);
    }
    {
        float x = 778;
        card(x, Y2, 330, H2, "08", "AFTERTOUCH", C_E3);
        knob(x + 12, Y2 + 34, P(P_AT_AMT), "AMOUNT", C_E3);
        dests(x + 86, Y2 + 40, {{P_AT_VCO1, "VCO 1"}, {P_AT_VCO2, "VCO 2"}, {P_AT_LFO, "LFO AMT"}, {P_AT_AMP, "LOUDNESS"},
                                {P_AT_FFREQ, "FILTR FREQ"}, {P_AT_FMODE, "FILTR MODE"}}, C_E3);
        knob(x + 12, Y2 + 140, P(P_PB_RANGE), "BEND RANGE", C_E3);
    }
    {
        float x = 1118;
        card(x, Y2, 520, H2, "09", "DISTORTION  EFFECTS A > B", C_FX);
        tog(x + 12, Y2 + 34, 110, P(P_FX_ON), "EFFECTS", C_FX);
        knob(x + 12, Y2 + 70, P(P_DIST), "DISTORTION", C_FX);
        for (int s = 0; s < 2; s++) {
            float y = Y2 + 34 + (float)s * 122;
            int b = s ? P_FXB_TYPE : P_FXA_TYPE;
            add<SList>(P(b), s ? "B" : "A", C_FX)->setBounds((int)x + 132, (int)y, 240, 26);
            tog(x + 382, y + 1, 126, P(b + 4), "CLOCK SYNC", C_FX);
            knob(x + 140, y + 32, P(b + 1), "MIX", C_FX, 32);
            knob(x + 216, y + 32, P(b + 2), "PARAM 1", C_FX, 32);
            knob(x + 292, y + 32, P(b + 3), "PARAM 2", C_FX, 32);
        }
    }
    {
        float x = 1648;
        card(x, Y2, 354, H2, "10", "VOICE", C_GOLD);
        knob(x + 12, Y2 + 34, P(P_VINTAGE), "DETUNE", C_GOLD);
        knob(x + 88, Y2 + 34, P(P_GLIDE_RATE), "PORTAMENTO", C_GOLD);
        knob(x + 164, Y2 + 34, P(P_VCM), "VCM", C_GOLD);
        knob(x + 240, Y2 + 34, P(P_SPREAD), "PAN SPREAD", C_GOLD);
        tog(x + 12, Y2 + 124, 104, P(P_VINTAGE_MODE), "VINTAGE", C_GOLD);
        tog(x + 124, Y2 + 124, 104, P(P_GLIDE), "PORTA", C_GOLD);
        tog(x + 236, Y2 + 124, 104, P(P_FINISH), "FINISH", C_GOLD);
        tog(x + 12, Y2 + 156, 104, P(P_UNISON), "UNISON", C_GOLD);
        add<SList>(P(P_UNI_VOICES), "", C_GOLD)->setBounds((int)x + 124, (int)Y2 + 156, 104, 24);
        add<SList>(P(P_UNI_KEYMODE), "", C_GOLD)->setBounds((int)x + 236, (int)Y2 + 156, 104, 24);
        knob(x + 12, Y2 + 190, P(P_PGM_VOL), "PRGM VOL", C_GOLD);
        add<SList>(P(P_GLIDE_MODE), "", C_GOLD)->setBounds((int)x + 96, (int)Y2 + 214, 244, 24);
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
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (!backdrop.isValid() || std::abs(sc - backdropScale) > 0.01f) {
        backdropScale = sc;
        int iw = (int)std::lround(W * sc), ih = (int)std::lround(H * sc);
        backdrop = juce::Image(juce::Image::RGB, iw, ih, false);
        juce::Graphics b(backdrop);
        b.addTransform(juce::AffineTransform::scale(sc));
        b.setGradientFill(juce::ColourGradient(Colour(0xff0b0d11), 0, 0, Colour(0xff11141a), 0, (float)H, false));
        b.fillAll();
        auto haze = [&](float x, float y, float r, Colour c) {
            juce::ColourGradient h(c, x, y, c.withAlpha(0.0f), x + r, y, true);
            b.setGradientFill(h); b.fillEllipse(x - r, y - r * 0.6f, r * 2, r * 1.2f);
        };
        haze(200, 640, 800, Colour(0x1a35d6ec));
        haze(1750, 40, 900, Colour(0x18c9a24a));
        haze(1000, 330, 1000, Colour(0x10204050));
        for (float x = 0; x < W; x += 40) { b.setColour(Colour(0x07ffffff)); b.drawLine(x, 0, x, (float)H, 0.5f); }
        for (float y = 0; y < H; y += 40) { b.setColour(Colour(0x07ffffff)); b.drawLine(0, y, (float)W, y, 0.5f); }
        for (auto &c : cards) {
            auto r = c.r;
            b.setColour(Colour(0x66000000)); b.fillRoundedRectangle(r.translated(0, 3), 7.0f);
            b.setColour(GLASS); b.fillRoundedRectangle(r, 7.0f);
            juce::ColourGradient top(Colour(0x10ffffff), 0, r.getY(), Colour(0x00ffffff), 0, r.getY() + 40, false);
            b.setGradientFill(top); b.fillRoundedRectangle(r, 7.0f);
            b.setColour(EDGE); b.drawRoundedRectangle(r, 7.0f, 1.0f);
            corners(b, r.reduced(4.0f), c.c.withAlpha(0.6f), 10.0f, 1.4f);
            b.setFont(mono(12.5f)); b.setColour(c.c.withAlpha(0.7f));
            b.drawText(c.code, juce::Rectangle<float>(r.getX() + 14, r.getY() + 8, 26, 18), juce::Justification::centredLeft);
            b.setFont(title(16.0f));
            glowText(b, c.title, juce::Rectangle<float>(r.getX() + 40, r.getY() + 7, r.getWidth() - 56, 20), juce::Justification::centredLeft, TXT, 0.6f);
        }
        /* the name: OB in gold, as on the panel */
        auto nameR = juce::Rectangle<float>(22, 10, 390, 40);
        auto fnt = f5ui::font(f5ui::Face::logo, 34.0f);
        b.setFont(fnt);
        const float wOB = f5ui::textWidth(fnt, "OB");
        glowText(b, "OB", nameR, juce::Justification::centredLeft, C_GOLD, 1.0f);
        glowText(b, juce::String::fromUTF8("ERB\xc3\x9cRGERMEISTER"), nameR.withTrimmedLeft(wOB), juce::Justification::centredLeft, TXT, 0.8f);
        b.setFont(label(12.5f)); b.setColour(DIM);
        b.drawText("POLY SYNTH  //  STUDIO", juce::Rectangle<float>(24, 50, 300, 16), juce::Justification::centredLeft);
        b.setFont(label(13.0f));
        b.drawText("VOICES", juce::Rectangle<float>(1120, 16, 56, 18), juce::Justification::centredLeft);
        b.drawText("SWTDR34MZ", juce::Rectangle<float>((float)W - 220, (float)H - 11, 200, 10), juce::Justification::centredRight);
        juce::Image::BitmapData bd(backdrop, juce::Image::BitmapData::readWrite);
        juce::Random gr(77);
        for (int y = 0; y < bd.height; y++)
            for (int x = 0; x < bd.width; x++) {
                auto c = bd.getPixelColour(x, y);
                int n = gr.nextInt(9) - 4;
                bd.setPixelColour(x, y, Colour((juce::uint8)juce::jlimit(0, 255, c.getRed() + n), (juce::uint8)juce::jlimit(0, 255, c.getGreen() + n),
                                               (juce::uint8)juce::jlimit(0, 255, c.getBlue() + n)));
            }
    }
    g.drawImage(backdrop, juce::Rectangle<float>(0, 0, (float)W, (float)H));
}
