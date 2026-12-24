#include <vector>
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER; the parts from PROBLEM 6's classic look) */
/* PROBLEM 6's pieces, as its classic (OG) panel draws them: the knobs' printed scale, a rendered button's light (cyan
 * from inside, its glow spilling on the panel), the walnut cheeks, the small square LEDs, the stepped program keys,
 * the cyan seven-segment displays behind glass. */
#include "P6Parts.h"
#include "Look.h"
#include <cmath>
#include "../../common/SwtdPicture.h"

namespace p6p
{

/* ------------------------------------------------------------------------------- the knob --- */
/* seen from above: white scale ticks around it, the black ribbed body, a chrome ring, a dark spun-metal cap and its
 * white line */
/* the scale printed round a knob (its square): ticks, and '-' '+' for a bipolar one */
void drawKnobScale(juce::Graphics &g, juce::Rectangle<float> r, float a0, float a1, bool bipolar)
{

    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    g.setColour(f5ui::col::legend);
    for (int i = 0; i <= 10; i++) {
        float a = a0 + (a1 - a0) * (float)i / 10.0f;
        g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.77f, a), c.getPointOnCircumference(R * 0.89f, a)), jmax(1.0f, d * 0.022f));
    }
    if (bipolar) {
        g.setFont(f5ui::font(f5ui::Face::title, jmax(8.0f, d * 0.17f)));
        auto pm = c.getPointOnCircumference(R * 0.86f, a0 - 0.36f), pp = c.getPointOnCircumference(R * 0.86f, a1 + 0.36f);
        g.drawText("-", Rectangle<float>(10.0f, 10.0f).withCentre(pm), Justification::centred, false);
        g.drawText("+", Rectangle<float>(10.0f, 10.0f).withCentre(pp), Justification::centred, false);
    }
}


/* --------------------------------------------------------------------------- the pieces --- */
/* over a true dark cap: lit, red glowing through its fine grid (brightest in the middle), the glow
 * spilling on the panel round it; pressed a hair darker; under the mouse a faint sheen */
void drawButtonLight(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over)
{

    using namespace juce;
    auto face = r.reduced(1.6f).translated(0.0f, down ? 0.5f : 0.0f);
    if (on) {
        g.setGradientFill(ColourGradient((true ? Colour(0xff00d8ff) : Colour(0xffff2a10)).withAlpha(0.32f), r.getCentreX(), r.getCentreY(), Colours::transparentBlack,
                                         r.getRight() + r.getWidth() * 0.4f, r.getCentreY(), true));
        g.fillEllipse(r.expanded(r.getWidth() * 0.45f, r.getHeight() * 0.9f));
        ColourGradient lit(Colour(0xffffa070), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f, Colour(0xffc81808),
                           face.getRight(), face.getBottom(), true);
        lit.addColour(0.45, Colour(0xffff4a1c));
        if (true) {                  /* (the OG look: its lit buttons cyan, the LCD's colour) */
            lit = ColourGradient(Colour(0xffd8fdff), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f, Colour(0xff007ea8),
                                 face.getRight(), face.getBottom(), true);
            lit.addColour(0.45, Colour(0xff18dcff));
        }
        g.setGradientFill(lit);
        g.fillRoundedRectangle(face, 1.8f);
        g.setColour(Colours::white.withAlpha(0.28f));
        g.drawLine(face.getX() + 2.0f, face.getY() + 0.7f, face.getRight() - 2.0f, face.getY() + 0.7f, 1.0f);
    }
    if (down) {
        g.setColour(Colours::black.withAlpha(0.22f));
        g.fillRoundedRectangle(face, 1.8f);
    } else if (over) {
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRoundedRectangle(face, 1.8f);
    }
}

/* An end cheek of bead-blasted, dark anodised aluminium (PROBLEM 6's own, no wood): a fine vertical brushing, the lamp's
 * soft sheen down it, a polished chamfer on the edge towards the panel and on the outer edge, two countersunk screws, a
 * few hairline marks. right: which side (the chamfers mirrored) */
/* a walnut end cheek: true pixel by pixel at the screen's density - the grain's long streaks, a ray fleck here and
 * there, the oiled finish's soft sheen; its inner edge rounded into shadow */
void drawWoodCheek(juce::Graphics &g, juce::Rectangle<float> r, bool right, int seed)
{
    using namespace juce;
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = jmax(1, (int)std::ceil(r.getWidth() * sc)), h = jmax(1, (int)std::ceil(r.getHeight() * sc));
    Image img = swtd::picture(Image::RGB, w, h, false);
    auto hsh = [seed](int a, int b) { uint32 x = (uint32)a * 374761393u + (uint32)b * 668265263u + (uint32)seed * 2246822519u;
                                       x = (x ^ (x >> 13)) * 1274126177u; return (float)((x ^ (x >> 16)) & 0xffff) / 65535.0f; };
    auto vn = [&](float x, float y) {    /* value noise, smooth */
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float fx = x - (float)xi, fy = y - (float)yi;
        fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
        float a = hsh(xi, yi), b = hsh(xi + 1, yi), c = hsh(xi, yi + 1), d = hsh(xi + 1, yi + 1);
        return (a + (b - a) * fx) * (1.0f - fy) + (c + (d - c) * fx) * fy;
    };
    auto to8 = [](float c) { return (uint8)jlimit(0, 255, (int)(255.0f * std::pow(jlimit(0.0f, 1.0f, c), 1.0f / 2.2f) + 0.5f)); };
    /* The OB-6's walnut cheek, its top edge seen from above: oiled satin walnut, mid brown (not red), a dense fine grain
       running its length - many thin dark lines of their own strength, gently wavering, a broader figure of lighter and
       darker streaks, open pores as short dark dashes. The board's top rounded over at both edges: lit from the lamp's
       side, its shadow side darker, a soft sheen along the grain. Years of use: hand-polished where it is held (the
       front), grime in the grain by the panel, a few dents and scratches, dust in the seam. */
    Random wr(seed * 31 + 5);
    struct Mark { float u, v, a, b, kind; };
    std::vector<Mark> marks;
    for (int i = 0; i < 7; i++)
        marks.push_back({ wr.nextFloat() * r.getWidth(), wr.nextFloat() * r.getHeight(), 0.6f + wr.nextFloat() * 1.6f,
                          (wr.nextFloat() - 0.5f) * 1.2f, (float)(i < 3 ? 0 : 1) });   /* (0: a dent, 1: a scratch) */
    {
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        const float W0 = r.getWidth(), H0 = r.getHeight();
        for (int y = 0; y < h; y++) {
            const float v = (float)y / sc;
            for (int x = 0; x < w; x++) {
                const float u = (float)x / sc, e = u / W0;              /* (0: left edge, 1: right edge) */
                const float inner = right ? e : 1.0f - e;               /* (0: by the panel) */
                float warp = 5.0f * (vn(v * 0.0045f, 3.1f) - 0.5f) + 2.2f * (vn(v * 0.02f, u * 0.04f + 7.0f) - 0.5f)
                             + 0.5f * (vn(v * 0.09f, u * 0.2f) - 0.5f);
                float gu = u + warp;
                /* the fine lines: each its own darkness and width */
                float q = gu / 1.45f;
                int li = (int)std::floor(q);
                float fq = q - (float)li;
                float st = hsh(li, 17), wd = 0.10f + 0.16f * hsh(li, 29);
                float line = std::exp(-std::pow((fq - 0.5f) / wd, 2.0f)) * (0.12f + 0.55f * st * st);
                /* the year rings: broader, softer, every few lines */
                float q2 = gu / 6.3f + 0.4f * vn(v * 0.003f, 9.0f);
                float ring = std::exp(-std::pow((q2 - std::floor(q2) - 0.6f) / 0.16f, 2.0f));
                float figure = vn(gu * 0.07f + 11.0f, v * 0.006f);       /* (lighter and darker streaks) */
                float fibre = (vn(gu * 3.0f, v * 0.09f) - 0.5f) * 0.10f;
                float pore = hsh((int)(gu * 2.2f), (int)(v * 0.11f)) > 0.955f ? 0.72f : 1.0f;
                float k = (0.80f + 0.42f * figure) * (1.0f - 0.38f * line) * (1.0f - 0.20f * ring) * (1.0f + fibre) * pore;
                /* walnut, satin: mid brown, a touch of olive in the dark lines */
                float rr = 0.178f * k, gg = 0.086f * k * (1.0f + 0.10f * line), bb = 0.044f * k;
                /* the profile: rounded over at both edges (radius 18 % of the width) */
                float ex = 0.0f;
                if (e < 0.18f) ex = -(1.0f - e / 0.18f);
                else if (e > 0.82f) ex = (e - 0.82f) / 0.18f;
                float nx = ex * 0.95f, nz = std::sqrt(jmax(0.05f, 1.0f - nx * nx));
                float diff = jmax(0.0f, -nx * 0.62f + nz * 0.78f);           /* (the lamp from the left, above) */
                float lit = 0.30f + 0.85f * diff;
                /* the satin sheen: along the grain, broken by it; brightest on the rounded edge towards the lamp */
                float spec = std::pow(jmax(0.0f, -nx * 0.45f + nz * 0.89f), 24.0f) * (0.05f + 0.05f * (1.0f - line))
                             * (0.7f + 0.6f * vn(v * 0.02f, gu * 0.3f));
                float edgeSpec = std::exp(-std::pow((e - 0.07f) / 0.04f, 2.0f)) * 0.035f;
                /* use: polished towards the front (the bottom), grime by the panel */
                float pol = 0.9f + 0.18f * std::pow(v / H0, 3.0f);
                float grime = 1.0f - 0.22f * std::exp(-inner / 0.12f) * (0.6f + 0.6f * vn(v * 0.05f, 2.0f));
                float m = lit * pol * grime;
                rr = rr * m + spec + edgeSpec; gg = gg * m + spec * 0.92f + edgeSpec * 0.85f; bb = bb * m + spec * 0.85f + edgeSpec * 0.7f;
                for (auto &mk : marks) {
                    float du = u - mk.u, dv = v - mk.v;
                    if (mk.kind == 0) {                                     /* a dent: a dark pit, its lit rim */
                        float d = std::sqrt(du * du + dv * dv * 0.6f) / mk.a;
                        if (d < 1.4f) {
                            float f = d < 1.0f ? 0.72f + 0.2f * d : 1.0f + 0.12f * (1.4f - d);
                            rr *= f; gg *= f; bb *= f;
                        }
                    } else {                                                /* a scratch: lighter, across or along */
                        float ang = mk.b * 2.0f, al = du * std::cos(ang) + dv * std::sin(ang), ac = -du * std::sin(ang) + dv * std::cos(ang);
                        if (std::fabs(al) < mk.a * 7.0f && std::fabs(ac) < 0.35f) {
                            float f = 1.0f + 0.35f * (1.0f - std::fabs(ac) / 0.35f);
                            rr *= f; gg *= f * 0.98f; bb *= f * 0.95f;
                        }
                    }
                }
                /* the seam to the panel: a dark gap with dust in it */
                if (inner < 0.035f) {
                    float d = inner / 0.035f;
                    rr *= 0.25f + 0.75f * d; gg *= 0.25f + 0.75f * d; bb *= 0.25f + 0.75f * d;
                    if (hsh(x, y * 3) > 0.985f) { rr += 0.06f; gg += 0.058f; bb += 0.054f; }
                }
                bd.setPixelColour(x, y, Colour(to8(rr), to8(gg), to8(bb)));
            }
        }
    }
    g.drawImage(img, r, RectanglePlacement::stretchToFit);
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float r, float level)   /* a small square red LED */
{

    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    auto body = Rectangle<float>(r * 2.6f, r * 1.9f).withCentre(c);
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient((true ? Colour(0xff10d8ff) : Colour(0xffff3a1a)).withAlpha(0.6f * level), c.x, c.y, Colours::transparentBlack, c.x + r * 3.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(r * 7.0f, r * 6.0f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRoundedRectangle(body.expanded(1.0f), 1.5f);
    if (true)                        /* (the OG look: its LEDs cyan, like its digits) */
        g.setGradientFill(ColourGradient(Colour(0xff0f3c46).interpolatedWith(Colour(0xffd0fcff), level), c.x, c.y,
                                         Colour(0xff08262d).interpolatedWith(Colour(0xff12c8f0), level), body.getRight(), body.getBottom(), true));
    else
        g.setGradientFill(ColourGradient(Colour(0xff5a1510).interpolatedWith(Colour(0xffffb070), level), c.x, c.y,
                                         Colour(0xff3a0c09).interpolatedWith(Colour(0xffff2a10), level), body.getRight(), body.getBottom(), true));
    g.fillRoundedRectangle(body, 1.2f);
    g.setColour(Colours::white.withAlpha(0.10f + 0.2f * level));
    g.fillRect(body.reduced(body.getWidth() * 0.2f, 0.0f).withHeight(body.getHeight() * 0.3f).translated(0.0f, 0.6f));
}

/* a Prophet-6 key (the program keys, BANK and TENS SELECT; dark: GLIDE, UNISON): upright, sunk in a black gap, its
 * top face above, its sloping front face below, a round red LED in the top face */
/* The classic's stepped key, seen from above and a little in front, the lamp up and to the left: a raised back block
 * with its LED (a red dome in a hole), a lower front with a flat landing framed by moulded, textured slopes; set in a
 * black slot. Each facet lit flat, its matte plastic's grain, the edges catching the light. */
void drawStepKey(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour base, bool led, bool hasLed, bool down, bool over)
{
    using namespace juce;
    r = r.withSizeKeepingCentre(jmin(r.getWidth(), 37.0f), r.getHeight());      /* (the classic's: room between the keys) */
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setColour(Colour(0xff050505));                                             /* the slot */
    g.fillRoundedRectangle(r.expanded(2.2f, 2.0f).translated(0.0f, 0.6f), 2.0f);
    /* each key a moulded part of its own: sitting a hair aside or askew in its slot, its plastic a shade off */
    Random jr((int)(r.getX() * 13.0f) * 7919 + (int)(r.getY() * 7.0f) + 11);
    const float odd = jr.nextInt(7) < 2 ? 1.0f : 0.0f;   /* (about every third or fourth key a little off) */
    const float jx = (jr.nextFloat() - 0.5f) * 1.2f * odd, jy = (jr.nextFloat() - 0.5f) * 0.8f * odd, jang = (jr.nextFloat() - 0.5f) * 0.03f * odd;
    const float grime = jr.nextFloat() * jr.nextFloat(), yel = jr.nextFloat() < 0.3f ? 0.04f * jr.nextFloat() : 0.0f;
    base = base.withMultipliedBrightness(0.96f + 0.08f * jr.nextFloat());
    if (yel > 0.0f) base = base.interpolatedWith(Colour(0xffb8ad8c), yel * 4.0f);   /* (a few a touch yellowed) */
    Graphics::ScopedSaveState jss(g);
    g.addTransform(AffineTransform::rotation(jang, r.getCentreX(), r.getCentreY()).translated(jx, jy));
    auto k = r.translated(0.0f, down ? 0.9f : 0.0f);
    if (down) base = base.darker(0.08f);
    const float w = k.getWidth(), h = k.getHeight(), x0 = k.getX(), y0 = k.getY();
    auto shade = [&](float f) { return base.withMultipliedBrightness(f); };
    const float backB = y0 + h * 0.44f, stepB = backB + h * 0.035f;             /* (the back block, its step's face) */
    const float lx0 = x0 + w * 0.17f, lx1 = x0 + w * 0.83f, ly1 = y0 + h * 0.80f;   /* (the landing) */
    /* the front: its slopes as four trapezoids round the landing */
    auto quad = [&](Point<float> a, Point<float> b, Point<float> c, Point<float> d, Colour col) {
        Path p; p.startNewSubPath(a); p.lineTo(b); p.lineTo(c); p.lineTo(d); p.closeSubPath();
        g.setColour(col); g.fillPath(p);
    };
    const float fy0 = stepB, fy1 = y0 + h;
    quad({x0, fy0}, {lx0, fy0}, {lx0, ly1}, {x0, fy1}, shade(1.04f));                 /* left slope: towards the lamp */
    quad({lx1, fy0}, {x0 + w, fy0}, {x0 + w, fy1}, {lx1, ly1}, shade(0.80f));         /* right slope: away */
    quad({x0, fy1}, {lx0, ly1}, {lx1, ly1}, {x0 + w, fy1}, shade(0.86f));             /* front slope */
    g.setGradientFill(ColourGradient(shade(1.00f), 0.0f, fy0, shade(0.95f), 0.0f, ly1, false));
    g.fillRect(Rectangle<float>(lx0, fy0, lx1 - lx0, ly1 - fy0));                      /* the landing */
    g.setColour(shade(0.74f));                                                         /* the step's face, under the block */
    g.fillRect(Rectangle<float>(x0, backB, w, stepB - backB));
    g.setGradientFill(ColourGradient(shade(1.07f), 0.0f, y0, shade(1.0f), 0.0f, backB, false));
    g.fillRoundedRectangle(Rectangle<float>(x0, y0, w, backB - y0 + 0.5f), 1.2f);       /* the back block's top */
    /* the grain: the slopes moulded rough, the tops a fine matte */
    {
        Random rnd((int)(x0 * 31.0f + y0 * 17.0f));
        const int n = (int)(w * h * 0.9f);
        for (int i = 0; i < n; i++) {
            float px = x0 + rnd.nextFloat() * w, py = y0 + rnd.nextFloat() * h;
            bool slope = py > stepB && (px < lx0 || px > lx1 || py > ly1);
            float a = (slope ? 0.10f + 0.10f * rnd.nextFloat() : 0.03f + 0.03f * rnd.nextFloat()) * (base.getBrightness() < 0.3f ? 0.35f : 1.0f);
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(a));
            g.fillRect(px, py, 1.0f / sc, 1.0f / sc);
        }
    }
    if (grime > 0.15f) {                 /* (where the finger lands: a little grime, a shine worn in) */
        auto pc = Point<float>(k.getCentreX() + (jr.nextFloat() - 0.5f) * w * 0.2f, (stepB + ly1) * 0.5f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.10f * grime), pc.x, pc.y, Colours::transparentBlack, pc.x + w * 0.35f, pc.y, true));
        g.fillEllipse(Rectangle<float>(w * 0.7f, (ly1 - stepB) * 1.1f).withCentre(pc));
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f * grime), pc.x - 1.0f, pc.y - 1.0f, Colours::transparentWhite, pc.x + w * 0.2f, pc.y, true));
        g.fillEllipse(Rectangle<float>(w * 0.4f, (ly1 - stepB) * 0.6f).withCentre(pc.translated(-1.0f, -1.0f)));
    }
    /* the edges: lit towards the lamp, dark away */
    g.setColour(Colours::white.withAlpha(0.35f));
    g.drawLine(x0 + 1.0f, y0 + 0.6f, x0 + w - 1.5f, y0 + 0.6f, 0.8f);                 /* back block's top edge */
    g.drawLine(x0 + 0.6f, y0 + 1.0f, x0 + 0.6f, backB, 0.8f);
    g.setColour(Colours::white.withAlpha(0.22f));
    g.drawLine(lx0, fy0 + 0.4f, lx1, fy0 + 0.4f, 0.7f);                                /* landing's back edge */
    g.drawLine(lx0, fy0, lx0, ly1, 0.6f);                                              /* its left fold */
    g.setColour(Colours::black.withAlpha(0.22f));
    g.drawLine(lx1, fy0, lx1, ly1, 0.6f);
    g.drawLine(lx0, ly1, lx1, ly1, 0.6f);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.drawRoundedRectangle(k, 1.2f, 0.8f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.05f));
        g.fillRoundedRectangle(k, 1.2f);
    }
    if (hasLed) {                        /* the LED: a red dome in its hole in the back block */
        auto c = Point<float>(k.getCentreX(), y0 + (backB - y0) * 0.52f);
        float lr = jmin(w * 0.10f, (backB - y0) * 0.30f, 4.0f);
        if (led) {
            g.setGradientFill(ColourGradient(Colour(0xff10d8ff).withAlpha(0.55f), c.x, c.y, Colours::transparentBlack, c.x + lr * 4.2f, c.y, true));
            g.fillEllipse(Rectangle<float>(lr * 8.4f, lr * 8.4f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.65f));
        g.fillEllipse(Rectangle<float>(lr * 2.7f, lr * 2.5f).withCentre(c.translated(0.0f, -0.2f)));
        g.setGradientFill(ColourGradient(led ? Colour(0xffd8fdff) : Colour(0xff1c6a78), c.x - lr * 0.4f, c.y - lr * 0.45f,
                                         led ? Colour(0xff10c4ee) : Colour(0xff06242b), c.x + lr * 0.9f, c.y + lr, true));   /* (cyan, like the digits) */
        g.fillEllipse(Rectangle<float>(lr * 2.1f, lr * 2.1f).withCentre(c));
        g.setColour(Colours::white.withAlpha(led ? 0.75f : 0.45f));                    /* (the dome's glints) */
        g.fillEllipse(Rectangle<float>(lr * 0.65f, lr * 0.5f).withCentre(c.translated(-lr * 0.38f, -lr * 0.42f)));
        g.setColour(Colours::white.withAlpha(0.18f));
        g.fillEllipse(Rectangle<float>(lr * 0.5f, lr * 0.35f).withCentre(c.translated(lr * 0.35f, lr * 0.45f)));
    }
}

void drawKeycap(juce::Graphics &g, juce::Rectangle<float> r, bool led, bool hasLed, bool down, bool over, bool dark)
{

    using namespace juce;
    if (true) {                      /* the classic's stepped keys (grey, black; red for WRITE) */
        drawStepKey(g, r, dark ? Colour(0xff1f2023) : Colour(0xffa4a5a8), led, hasLed, down, over);
        return;
    }
    g.setColour(Colour(0xff050505));     /* the gap around it */
    g.fillRoundedRectangle(r.expanded(2.5f), 3.5f);
    auto key = r.translated(0.0f, down ? 1.2f : 0.0f);
    Colour topA = dark ? Colour(0xff2e2f32) : Colour(0xffcfcfcb), topB = dark ? Colour(0xff222326) : Colour(0xffbdbdb9);
    Colour frontA = dark ? Colour(0xff1a1b1d) : Colour(0xffb0b0ac), frontB = dark ? Colour(0xff101112) : Colour(0xff9d9d99);
    float split = key.getY() + key.getHeight() * (down ? 0.70f : 0.64f);
    auto front = key.withTop(split);
    auto top = key.withBottom(split);
    g.setGradientFill(ColourGradient(frontA, front.getX(), front.getY(), frontB, front.getX(), front.getBottom(), false));
    g.fillRoundedRectangle(front, 2.0f);
    g.fillRect(front.withHeight(3.0f));
    g.setGradientFill(ColourGradient(topA, top.getX(), top.getY(), topB, top.getX(), top.getBottom(), false));
    g.fillRoundedRectangle(top, 2.0f);
    g.fillRect(top.withTop(top.getBottom() - 3.0f));
    g.setColour(Colours::white.withAlpha(dark ? 0.10f : 0.55f));          /* the edge between the faces catches the light */
    g.drawLine(key.getX() + 1.5f, split, key.getRight() - 1.5f, split, 1.0f);
    g.setColour(Colours::black.withAlpha(dark ? 0.6f : 0.18f));
    g.drawLine(key.getX() + 1.5f, split + 1.0f, key.getRight() - 1.5f, split + 1.0f, 1.0f);
    g.setColour(Colours::white.withAlpha(dark ? 0.12f : 0.6f));
    g.drawLine(key.getX() + 2.0f, key.getY() + 0.8f, key.getRight() - 2.0f, key.getY() + 0.8f, 1.0f);
    g.setColour(Colours::black.withAlpha(0.5f));
    g.drawRoundedRectangle(key, 2.0f, 1.0f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.07f));
        g.fillRoundedRectangle(key, 2.0f);
    }
    if (hasLed) {
        auto c = Point<float>(top.getCentreX(), top.getY() + top.getHeight() * 0.42f);
        float lr = jmin(key.getWidth() * 0.10f, 4.2f);
        if (led) {
            g.setGradientFill(ColourGradient(Colour(0xffff2a10).withAlpha(0.65f), c.x, c.y, Colours::transparentBlack, c.x + lr * 3.8f, c.y, true));
            g.fillEllipse(Rectangle<float>(lr * 7.6f, lr * 7.6f).withCentre(c));
        }
        g.setColour(dark ? Colour(0xff0a0a0a) : Colour(0xff4a4a48));
        g.fillEllipse(Rectangle<float>(lr * 2.7f, lr * 2.7f).withCentre(c));
        g.setGradientFill(ColourGradient(led ? Colour(0xffffb080) : Colour(0xff8a1c14), c.x - lr * 0.3f, c.y - lr * 0.35f,
                                         led ? Colour(0xffe8200c) : Colour(0xff40100c), c.x + lr, c.y + lr, true));
        g.fillEllipse(Rectangle<float>(lr * 2.0f, lr * 2.0f).withCentre(c));
    }
}


/* ------------------------------------------------------------------------- seven segments --- */
static int segMask(juce::juce_wchar ch)
{
    enum { A = 1, B = 2, C = 4, D = 8, E = 16, F = 32, G = 64 };
    switch (juce::CharacterFunctions::toUpperCase(ch)) {
    case '0': case 'O': return A | B | C | D | E | F;
    case '1': return B | C;
    case '2': case 'Z': return A | B | G | E | D;
    case '3': return A | B | G | C | D;
    case '4': return F | G | B | C;
    case '5': case 'S': return A | F | G | C | D;
    case '6': return A | F | G | E | D | C;
    case '7': return A | B | C;
    case '8': return A | B | C | D | E | F | G;
    case '9': return A | B | C | D | F | G;
    case 'A': return A | B | C | E | F | G;
    case 'B': return C | D | E | F | G;
    case 'C': return A | D | E | F;
    case 'D': return B | C | D | E | G;
    case 'E': return A | D | E | F | G;
    case 'F': return A | E | F | G;
    case 'G': return A | C | D | E | F;
    case 'H': case 'K': case 'X': return B | C | E | F | G;
    case 'I': return E | F;
    case 'J': return B | C | D | E;
    case 'L': return D | E | F;
    case 'M': case 'N': return A | B | C | E | F;
    case 'P': return A | B | E | F | G;
    case 'Q': return A | B | C | F | G;
    case 'R': return E | G;
    case 'T': return D | E | F | G;
    case 'U': case 'V': case 'W': return B | C | D | E | F;
    case 'Y': return B | C | D | F | G;
    case '-': case '+': return G;
    case '_': return D;
    case '=': return D | G;
    case '\'': return F;
    default: return 0;
    }
}

static juce::Path segment(float x0, float y0, float x1, float y1, float t)   /* a bar with pointed ends */
{
    juce::Path p;
    float h = t * 0.5f;
    if (y0 == y1) {
        p.startNewSubPath(x0, y0);
        p.lineTo(x0 + h, y0 - h);
        p.lineTo(x1 - h, y0 - h);
        p.lineTo(x1, y0);
        p.lineTo(x1 - h, y0 + h);
        p.lineTo(x0 + h, y0 + h);
    } else {
        p.startNewSubPath(x0, y0);
        p.lineTo(x0 + h, y0 + h);
        p.lineTo(x0 + h, y1 - h);
        p.lineTo(x0, y1);
        p.lineTo(x0 - h, y1 - h);
        p.lineTo(x0 - h, y0 + h);
    }
    p.closeSubPath();
    return p;
}

/* the digits' colour: red, or in the OG look cyan (the LCD's, its lit buttons') */
static juce::Colour segOnC() { return juce::Colour(0xff36e8ff); }
static juce::Colour segOffC() { return juce::Colour(0xff0a2c33); }

void drawSegWindow(juce::Graphics &g, juce::Rectangle<float> r)
{

    using namespace juce;
    g.setColour(Colour(0xff0a0a0b));
    g.fillRoundedRectangle(r.expanded(3.0f), 3.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(r.expanded(3.0f), 3.0f, 1.0f);
    g.setGradientFill(ColourGradient(true ? Colour(0xff06191d) : Colour(0xff230604), r.getX(), r.getY(), true ? Colour(0xff030b0d) : Colour(0xff120303), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(),
                                     r.getY() + r.getHeight() * 0.45f, false));
    g.fillRect(r.withHeight(r.getHeight() * 0.45f));
}

/* the display's glass, over its digits (the OG look): a home studio's room in it - the window's soft square of
 * daylight off to one side, the lamp's sheen in a band across, the bezel's lip catching the light, a little dust and a
 * smear where a thumb has been; each display its own */
void drawSegGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;

    Random rnd((int)(r.getX() * 3.0f) * 131 + (int)(r.getWidth() * 7.0f));
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    const float w = r.getWidth(), h = r.getHeight();
    /* the window: a soft, slightly cool square of daylight, its frame's bars dark across it */
    {
        float wx = r.getX() + w * (0.55f + 0.3f * rnd.nextFloat()), wy = r.getY() - h * (0.2f + 0.3f * rnd.nextFloat());
        float ww = jmax(h * 1.4f, w * 0.35f), wh = h * 1.1f;
        Rectangle<float> win(wx - ww * 0.5f, wy, ww, wh);
        for (int i = 6; i >= 1; i--) {               /* (out of focus: soft) */
            g.setColour(Colour(0xffdfeaff).withAlpha(0.02f));
            g.fillRoundedRectangle(win.expanded((float)i * h * 0.05f), h * 0.1f);
        }
        g.setColour(Colour(0xffe8f0ff).withAlpha(0.07f));
        g.fillRect(win);
        g.setColour(Colours::black.withAlpha(0.05f));
        g.fillRect(win.withX(win.getCentreX() - 1.0f).withWidth(2.0f));
        g.fillRect(win.withY(win.getCentreY() - 1.0f).withHeight(2.0f));
    }
    /* the lamp's sheen: a soft diagonal band */
    {
        float bx = r.getX() + w * (0.1f + 0.3f * rnd.nextFloat()), bw = w * 0.18f;
        Path band;
        band.startNewSubPath(bx, r.getBottom());
        band.lineTo(bx + h * 0.9f, r.getY());
        band.lineTo(bx + h * 0.9f + bw, r.getY());
        band.lineTo(bx + bw, r.getBottom());
        band.closeSubPath();
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.0f), bx, 0.0f, Colours::white.withAlpha(0.0f), bx + bw + h, 0.0f, false));
        ColourGradient bg(Colours::white.withAlpha(0.0f), bx, r.getY(), Colours::white.withAlpha(0.0f), bx + bw, r.getY(), false);
        bg.addColour(0.5, Colours::white.withAlpha(0.11f));
        g.setGradientFill(bg);
        g.fillPath(band);
    }
    /* the glass's top half a touch brighter (the room above), its lip lit, its foot in the bezel's shadow */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + h * 0.5f, false));
    g.fillRect(r);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawHorizontalLine((int)r.getY(), r.getX() + 1.0f, r.getRight() - 1.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 3.0f, false));
    g.fillRect(r.withHeight(3.0f));
    /* a smear (a thumb, wiped) and the dust on it */
    if (rnd.nextFloat() < 0.7f) {
        auto c = Point<float>(r.getX() + w * (0.15f + 0.7f * rnd.nextFloat()), r.getY() + h * (0.3f + 0.5f * rnd.nextFloat()));
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.035f), c.x, c.y, Colours::transparentWhite, c.x + h * 0.6f, c.y, true));
        g.fillEllipse(Rectangle<float>(h * 1.3f, h * 0.9f).withCentre(c));
    }
    for (int i = 0, n = (int)(w * h / 90.0f); i < n; i++) {
        float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h, sz = 0.5f + 0.9f * rnd.nextFloat() * rnd.nextFloat();
        g.setColour(Colours::white.withAlpha(0.10f + 0.18f * rnd.nextFloat()));
        g.fillEllipse(x, y, sz, sz);
    }
}

/* a lit segment, as a diffused LED shows it: a soft bloom round it, its face even, its edge a shade deeper */
static void litSegment(juce::Graphics &g, const juce::Path &seg, float t)
{
    using namespace juce;
    for (int i = 4; i >= 1; i--) {
        g.setColour(segOnC().withAlpha(0.055f));
        g.strokePath(seg, PathStrokeType(t * 0.32f * (float)i, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour(segOnC());
    g.fillPath(seg);
    g.setColour(segOnC().interpolatedWith(Colours::white, 0.35f).withAlpha(0.35f));   /* (the face: a touch brighter inside) */
    auto b = seg.getBounds();
    g.saveState();
    g.reduceClipRegion(seg);
    g.fillRect(b.reduced(b.getWidth() * 0.22f, b.getHeight() * 0.22f));
    g.restoreState();
    g.setColour(segOnC().darker(0.5f).withAlpha(0.45f));
    g.strokePath(seg, PathStrokeType(jmax(0.4f, t * 0.06f)));
}

void drawSegText(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, int n)
{
    using namespace juce;
    /* the characters and their points (a '.' lights the one before) */
    std::vector<std::pair<int, bool>> cs;
    for (auto ch : text) {
        if (ch == '.' && !cs.empty() && !cs.back().second)
            cs.back().second = true;
        else
            cs.push_back({segMask(ch), false});
    }
    while ((int)cs.size() < n)
        cs.push_back({0, false});
    cs.resize((size_t)n);

    auto in = r.reduced(r.getHeight() * 0.16f, r.getHeight() * 0.15f);
    float cw = in.getWidth() / (float)n, w = cw * 0.72f, h = in.getHeight(), t = jmin(w * 0.2f, h * 0.12f), gap = t * 0.18f;
    for (int i = 0; i < n; i++) {
        float x = in.getX() + cw * (float)i + (cw - w) * 0.3f, y = in.getY();
        Path segs[7] = {
            segment(x + gap, y + t * 0.5f, x + w - gap, y + t * 0.5f, t),                       /* a */
            segment(x + w - t * 0.5f, y + t * 0.5f + gap, x + w - t * 0.5f, y + h * 0.5f - gap, t), /* b */
            segment(x + w - t * 0.5f, y + h * 0.5f + gap, x + w - t * 0.5f, y + h - t * 0.5f - gap, t), /* c */
            segment(x + gap, y + h - t * 0.5f, x + w - gap, y + h - t * 0.5f, t),               /* d */
            segment(x + t * 0.5f, y + h * 0.5f + gap, x + t * 0.5f, y + h - t * 0.5f - gap, t), /* e */
            segment(x + t * 0.5f, y + t * 0.5f + gap, x + t * 0.5f, y + h * 0.5f - gap, t),     /* f */
            segment(x + gap, y + h * 0.5f, x + w - gap, y + h * 0.5f, t),                       /* g */
        };
        auto skew = AffineTransform::translation(-x, -(y + h)).sheared(-0.09f, 0.0f).translated(x, y + h);
        for (int s = 0; s < 7; s++) {
            segs[s].applyTransform(skew);
            bool lit = (cs[(size_t)i].first >> s) & 1;

            if (lit && true) {
                litSegment(g, segs[s], t);
                continue;
            }
            if (lit) {
                g.setColour(segOnC().withAlpha(0.28f));
                g.strokePath(segs[s], PathStrokeType(t * 0.9f, PathStrokeType::mitered, PathStrokeType::rounded));
            }
            g.setColour(lit ? segOnC() : segOffC());
            g.fillPath(segs[s]);
        }
        auto dp = Rectangle<float>(t, t).withCentre({x + w + t * 0.55f, y + h - t * 0.5f});

        g.setColour(cs[(size_t)i].second ? segOnC() : segOffC());
        g.fillEllipse(dp);
    }
}
/* ------------------------------------------------------------------------ fourteen segments --- */
} // namespace p6p
