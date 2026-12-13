#pragma once
// The desktop app's drawing kit, for the plug-in's face: the same colours per theme (Themes.cs), letter-spaced text
// (MainForm.Spaced), rounded boxes, the dice, the padlock, the knobs and the 8FA badge (Logo.cs). Everything is drawn
// in the desktop's 760 x 470 face units, scaled to the window, so the plug-in looks and lays out like the app.
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "PluginThemes.h"

namespace face
{
using juce::Colour;
using R = juce::Rectangle<float>;
using P = juce::Point<float>;
constexpr float W = 760, H = 470;

inline Colour hex (juce::uint32 rgb) { return Colour (0xff000000u | rgb); }
inline Colour A (Colour c, double a) { return c.withAlpha ((float) juce::jlimit (0.0, 1.0, a)); }
inline Colour mix (Colour a, Colour b, double t)
{
    auto L = [t] (int x, int y) { return (juce::uint8) juce::jlimit (0, 255, (int) (x + (y - x) * t)); };
    return Colour (L (a.getRed(), b.getRed()), L (a.getGreen(), b.getGreen()), L (a.getBlue(), b.getBlue()), L (a.getAlpha(), b.getAlpha()));
}
inline double lum (Colour c) { return (0.2126 * c.getRed() + 0.7152 * c.getGreen() + 0.0722 * c.getBlue()) / 255.0; }
inline Colour inkOn (Colour c) { return lum (c) * 255 > 140 ? hex (0x141008) : juce::Colours::white; }
inline juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
inline const juce::String& DOT() { static const juce::String d = juce::String::fromUTF8 (" \xc2\xb7 "); return d; }

/// The face's colours for a theme, made the way Themes.cs makes them.
struct Palette
{
    Colour bg, ink, edge, track, outline, text, dim, accent, accent2, pale, deep, knobHi, knobLo;
    bool light = false;
    Colour deckText() const { return light ? hex (0xdbdcde) : text; }
    Colour deckDim() const { return light ? hex (0x94959f) : dim; }
    Colour soft (double a) const { return light ? A (text, std::min (1.0, a + .2)) : A (dim, a); }
    Colour strong() const { return light ? deep : accent; }
    Colour paleOrDeep() const { return light ? deep : pale; }
};

inline Palette paletteFor (const ThemeRow& t)
{
    Palette p; auto b = t.bg, a = t.accent, a2 = t.accent2;
    p.light = lum (b) > .55;
    auto text = p.light ? mix (hex (0x15161a), a, .10) : mix (hex (0xf4f5f7), a, .08);
    auto panel = p.light ? mix (b, juce::Colours::white, .55) : mix (b, juce::Colours::white, .035);
    p.bg = b; p.ink = panel; p.text = text;
    p.dim = p.light ? mix (hex (0x565a63), a, .12) : mix (hex (0x9a9ca6), a, .12);
    p.edge = p.light ? mix (b, text, .22) : mix (b, text, .13);
    p.track = p.light ? mix (b, text, .14) : mix (b, text, .18);
    p.outline = p.light ? mix (b, text, .38) : mix (b, text, .30);
    p.accent = a; p.accent2 = a2; p.pale = mix (a, juce::Colours::white, .55); p.deep = mix (a, juce::Colours::black, .45);
    p.knobHi = p.light ? mix (panel, a2, .10) : mix (panel, text, .08);
    p.knobLo = p.light ? mix (panel, text, .12) : mix (panel, juce::Colours::black, .42);
    return p;
}

// ------------------------------------------------------------------------------------------------ text

inline juce::Font F (float em, bool bold = false)
{
   #if JUCE_MAC
    juce::Font f (juce::FontOptions ("Helvetica Neue", em, bold ? juce::Font::bold : juce::Font::plain));
    return f.withPointHeight (em * 0.95f);
   #else
    juce::Font f (juce::FontOptions ("Segoe UI", em, bold ? juce::Font::bold : juce::Font::plain));
    return f.withPointHeight (em);
   #endif
}

inline float advance (const juce::Font& f, float em, bool bold, juce::juce_wchar c)
{
    static std::map<std::tuple<int, bool, juce::juce_wchar>, float> cache;
    auto key = std::make_tuple ((int) std::round (em * 100), bold, c);
    auto it = cache.find (key);
    if (it != cache.end()) return it->second;
    float w = juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (c));
    cache[key] = w;
    return w;
}

inline float spacedWidth (const juce::String& s, float em, bool bold, float spacing)
{
    auto f = F (em, bold); float total = 0; int n = s.length();
    for (int i = 0; i < n; ++i) total += s[i] == ' ' ? em * 0.28f : advance (f, em, bold, s[i]);
    return total + em * spacing * (float) std::max (0, n - 1);
}

/// MainForm.Spaced: text with letter spacing (em), centred on x (align 0), left at x (1) or right edge at x (-1);
/// y is the top of the text. Returns the width.
/// Each label's glyphs are laid out once and kept (laying text out every frame is what costs the most CPU).
struct SpacedText { juce::GlyphArrangement ga; float width = 0; };
/// The laid-out labels hold fonts, so the cache is never left for the program's exit to free: by then the system's
/// font service is gone and freeing a font there crashes (macOS). clearTextCache() empties it while JUCE is alive.
inline std::map<juce::String, SpacedText>& textCache() { static auto* c = new std::map<juce::String, SpacedText>(); return *c; }
inline void clearTextCache() { textCache().clear(); }
inline const SpacedText& spacedLayout (const juce::String& s, float em, bool bold, float spacing)
{
    auto& cache = textCache();
    juce::String key; key << s << "|" << (int) std::round (em * 100) << (bold ? "b" : "r") << (int) std::round (spacing * 1000);
    auto it = cache.find (key);
    if (it != cache.end()) return it->second;
    if (cache.size() > 4000) cache.clear();
    auto f = F (em, bold);
    SpacedText t; t.width = spacedWidth (s, em, bold, spacing);
    float px = 0, sp = em * spacing, base = f.getAscent();
    for (int i = 0; i < s.length(); ++i)
    {
        auto ch = s[i];
        float w = ch == ' ' ? em * 0.28f : advance (f, em, bold, ch);
        if (ch != ' ') t.ga.addLineOfText (f, juce::String::charToString (ch), px, base);
        px += w + sp;
    }
    return cache.emplace (key, std::move (t)).first->second;
}

inline float spaced (juce::Graphics& g, const juce::String& s, float em, bool bold, Colour c, float x, float y, float spacing, int align = 0)
{
    const auto& t = spacedLayout (s, em, bold, spacing);
    float px = align == 0 ? x - t.width / 2 : align == 1 ? x : x - t.width;
    g.setColour (c); t.ga.draw (g, juce::AffineTransform::translation (px, y));
    return t.width;
}

/// Plain text cut with an ellipsis to fit maxW.
inline juce::String fit (const juce::String& s, float em, bool bold, float maxW)
{
    if (spacedWidth (s, em, bold, 0) <= maxW) return s;
    auto t = s;
    while (t.length() > 1 && spacedWidth (t + U ("\xe2\x80\xa6"), em, bold, 0) > maxW) t = t.dropLastCharacters (1);
    return t.trimEnd() + U ("\xe2\x80\xa6");
}

// ------------------------------------------------------------------------------------------------ shapes

inline void fillRound (juce::Graphics& g, R r, float rad, Colour c) { g.setColour (c); g.fillRoundedRectangle (r, rad); }
inline void strokeRound (juce::Graphics& g, R r, float rad, Colour c, float w = 1) { g.setColour (c); g.drawRoundedRectangle (r, rad, w); }
inline void fillRoundV (juce::Graphics& g, R r, float rad, Colour top, Colour bottom)
{
    g.setGradientFill (juce::ColourGradient::vertical (top, r.getY(), bottom, r.getBottom())); g.fillRoundedRectangle (r, rad);
}

/// GDI's DrawArc angles (degrees clockwise from 3 o'clock) as a JUCE path.
inline juce::Path arc (float cx, float cy, float rx, float ry, float startDeg, float sweepDeg)
{
    juce::Path p;
    float a0 = juce::degreesToRadians (startDeg + 90), a1 = juce::degreesToRadians (startDeg + sweepDeg + 90);
    p.addCentredArc (cx, cy, rx, ry, 0, a0, a1, true);
    return p;
}

inline void line (juce::Graphics& g, float x0, float y0, float x1, float y1, Colour c, float w, bool roundCap = true)
{
    juce::Path p; p.startNewSubPath (x0, y0); p.lineTo (x1, y1);
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, roundCap ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt));
}

inline void polyline (juce::Graphics& g, std::initializer_list<P> pts, Colour c, float w)
{
    juce::Path p; bool first = true;
    for (auto& q : pts) { if (first) p.startNewSubPath (q); else p.lineTo (q); first = false; }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/// A PathGradientBrush on an ellipse: cIn at the centre fading to cOut at the rim; focus keeps cIn out to that share.
inline void radial (juce::Graphics& g, float cx, float cy, float rx, float ry, Colour cIn, Colour cOut, float focus = 0)
{
    if (rx <= 0 || ry <= 0) return;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (1, ry / rx, cx, cy));
    juce::ColourGradient cg (cIn, cx, cy, cOut, cx + rx, cy, true);
    if (focus > 0 && focus < 1) cg.addColour (focus, cIn);
    g.setGradientFill (cg); g.fillEllipse (cx - rx, cy - rx, rx * 2, rx * 2);
}

// ------------------------------------------------------------------------------------------------ the desktop's small parts

/// MainForm.DrawPadlock: a 7 x 9 padlock at x, y; open when off.
inline void padlock (juce::Graphics& g, const Palette& t, float x, float y, bool on)
{
    auto c = on ? t.accent : A (t.dim, .7);
    g.setColour (c);
    g.drawRect (R (x, y + 3.5f, 7, 5), 1.1f);
    g.strokePath (arc (x + 3.5f, y + 2.2f, 2, 2, 180, 180), juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    line (g, x + 1.5f, y + 2.2f, x + 1.5f, y + 3.5f, c, 1.1f);
    if (on) line (g, x + 5.5f, y + 2.2f, x + 5.5f, y + 3.5f, c, 1.1f);
}

/// MainForm.DrawDie(r, hover): a rounded die face with five pips, for the random buttons.
inline void die (juce::Graphics& g, const Palette& t, R r, bool hover)
{
    fillRoundV (g, r, 4, A (mix (t.ink, juce::Colours::white, .10), .95), A (t.ink, .95));
    strokeRound (g, r, 4, hover ? t.accent : A (t.accent, .55), 1.1f);
    float cx = r.getCentreX(), cy = r.getCentreY(), s = r.getWidth() * .22f, d = r.getWidth() * .14f;
    g.setColour (hover ? juce::Colours::white : t.paleOrDeep());
    for (auto [dx, dy] : { std::pair { -1.f, -1.f }, { 1.f, -1.f }, { 0.f, 0.f }, { -1.f, 1.f }, { 1.f, 1.f } })
        g.fillEllipse (cx + dx * s - d / 2, cy + dy * s - d / 2, d, d);
}

/// MainForm.DrawPip: the small die mark on RANDOM chips.
inline void pip (juce::Graphics& g, const Palette& t, float cx, float cy)
{
    R r (cx - 6, cy - 6, 12, 12);
    fillRound (g, r, 2.5f, A (t.strong(), .25)); strokeRound (g, r, 2.5f, t.strong(), 1.1f);
    g.setColour (t.paleOrDeep());
    for (auto [dx, dy] : { std::pair { -3.f, -3.f }, { 3.f, -3.f }, { 0.f, 0.f }, { -3.f, 3.f }, { 3.f, 3.f } })
        g.fillEllipse (cx + dx - 1.1f, cy + dy - 1.1f, 2.2f, 2.2f);
}

/// Logo.Draw: the 8FA badge, drawn from lines and rings.
inline void badge (juce::Graphics& g, R r, Colour accent, Colour accent2, Colour ink, Colour text, bool glow = true)
{
    float s = std::min (r.getWidth(), r.getHeight());
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (s / 100.f).translated (r.getX() + (r.getWidth() - s) / 2, r.getY() + (r.getHeight() - s) / 2));
    P hexPts[] = { { 50, 3 }, { 93, 27 }, { 93, 73 }, { 50, 97 }, { 7, 73 }, { 7, 27 } };
    juce::Path hp; hp.startNewSubPath (hexPts[0]); for (int i = 1; i < 6; ++i) hp.lineTo (hexPts[i]); hp.closeSubPath();
    if (glow)
        for (int k = 3; k >= 1; --k) { g.setColour (accent.withAlpha ((juce::uint8) 28)); g.strokePath (hp, juce::PathStrokeType (5.f + k * 5, juce::PathStrokeType::mitered)); }
    juce::ColourGradient fillG (mix (ink, accent, .18), 42, 36, mix (ink, juce::Colours::black, .35), 42 + 60, 36, true);
    g.setGradientFill (fillG); g.fillPath (hp);
    g.setGradientFill (juce::ColourGradient (accent, 25, 7, accent2, 75, 93, false));
    g.strokePath (hp, juce::PathStrokeType (5, juce::PathStrokeType::curved));
    juce::Path small; small.startNewSubPath (50 + (hexPts[0].x - 50) * .86f, 50 + (hexPts[0].y - 50) * .86f);
    for (int i = 1; i < 6; ++i) small.lineTo (50 + (hexPts[i].x - 50) * .86f, 50 + (hexPts[i].y - 50) * .86f);
    small.closeSubPath();
    g.setColour (text.withAlpha ((juce::uint8) 60)); g.strokePath (small, juce::PathStrokeType (1.2f));
    g.setGradientFill (juce::ColourGradient::vertical (mix (accent, juce::Colours::white, .25), 28, accent, 76));
    g.drawEllipse (26 - 8.5f, 39 - 8.5f, 17, 17, 6.2f);
    g.drawEllipse (26 - 11.f, 61.5f - 11.f, 22, 22, 6.2f);
    g.setColour (text);
    juce::Path fp; fp.startNewSubPath (47, 73); fp.lineTo (47, 30); fp.lineTo (60, 30); fp.startNewSubPath (47, 50); fp.lineTo (57, 50);
    g.strokePath (fp, juce::PathStrokeType (6, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    juce::Path ap; ap.startNewSubPath (65.5f, 74); ap.lineTo (74, 29); ap.lineTo (82.5f, 74); ap.startNewSubPath (68.5f, 59); ap.lineTo (79.5f, 59);
    g.strokePath (ap, juce::PathStrokeType (6, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    line (g, 40, 82, 86, 82, accent2, 2.4f);
}

/// MainForm.DrawKnob: the big front knob at c, scale s, value pos 0..1, its text and name.
inline void knob (juce::Graphics& g, const Palette& t, P c, float s, double pos, const juce::String& txt, const juce::String& name, bool hover)
{
    const float r = 35.6f, body = 27.8f, inner = 19.3f, start = 135, sweep = 270;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (s).translated (c.x, c.y));
    for (int i = 3; i >= 1; --i) { g.setColour (A (juce::Colours::black, .18)); float rr = body + i * 2; g.fillEllipse (-rr, -rr + i * 2, rr * 2, rr * 2); }
    g.setColour (t.track); g.strokePath (arc (0, 0, r, r, start, sweep), juce::PathStrokeType (3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient bg (hex (0x2a2c33), -body * .25f, -body * .45f, hex (0x121318), -body * .25f + body * 1.25f, -body * .45f, true);
    g.setGradientFill (bg); g.fillEllipse (-body, -body, body * 2, body * 2);
    g.setColour (t.outline); g.drawEllipse (-body, -body, body * 2, body * 2, 1);
    g.setColour (A (t.text, .026)); for (float rr = inner + 3; rr < body - 2; rr += 2) g.drawEllipse (-rr, -rr, rr * 2, rr * 2, .5f);
    g.setColour (t.bg); g.fillEllipse (-inner, -inner, inner * 2, inner * 2);
    g.setColour (t.edge); g.drawEllipse (-inner, -inner, inner * 2, inner * 2, 1);
    g.setColour (A (t.text, .25)); g.strokePath (arc (0, 0, body - 1, body - 1, 200, 110), juce::PathStrokeType (.7f));
    float end = start + sweep * (float) juce::jlimit (0.0, 1.0, pos);
    if (end - start > .1f)
    {
        for (auto [w, al] : { std::pair { 12.f, .1 }, { 8.f, .18 }, { 5.5f, .3 } })
        { g.setColour (A (t.accent, al)); g.strokePath (arc (0, 0, r, r, start, end - start), juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        g.setColour (t.accent); g.strokePath (arc (0, 0, r, r, start, end - start), juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    float a = juce::degreesToRadians (end), ca = std::cos (a), sa = std::sin (a);
    g.setColour (t.pale); g.fillEllipse (r * ca - 1.75f, r * sa - 1.75f, 3.5f, 3.5f);
    line (g, (body - 2) * ca, (body - 2) * sa, (inner + 3) * ca, (inner + 3) * sa, t.accent, 2);
    if (hover) { g.setColour (A (t.text, .26)); g.drawEllipse (-body, -body, body * 2, body * 2, 1); }
    float tw = spacedWidth (txt, 13, true, 0), th = F (13, true).getHeight();
    spaced (g, txt, 13, true, A (t.accent, .25), -tw / 2 + .6f, -th / 2 + 1.6f, 0, 1);
    spaced (g, txt, 13, true, t.light ? t.deep : t.accent, -tw / 2, -th / 2 + 1, 0, 1);
    spaced (g, name, 10, false, hover ? t.deckText() : t.deckDim(), 0, 43, .14f);
}

/// MainForm.DrawMiniKnob: the deck's small knobs.
inline void miniKnob (juce::Graphics& g, const Palette& t, P c, float r, double pos, const juce::String& txt, const juce::String& label, bool hover)
{
    const float start = 135, sweep = 270, body = r * .74f;
    g.setColour (t.track); g.strokePath (arc (c.x, c.y, r, r, start, sweep), juce::PathStrokeType (r * .15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient bg (t.knobHi, c.x - body * .3f, c.y - body * .4f, t.knobLo, c.x - body * .3f + body * 1.3f, c.y - body * .4f, true);
    g.setGradientFill (bg); g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
    g.setColour (t.outline); g.drawEllipse (c.x - body, c.y - body, body * 2, body * 2, 1);
    float end = start + sweep * (float) juce::jlimit (0.0, 1.0, pos);
    if (end - start > .1f)
    {
        g.setColour (A (t.accent, .2)); g.strokePath (arc (c.x, c.y, r, r, start, end - start), juce::PathStrokeType (r * .45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.accent); g.strokePath (arc (c.x, c.y, r, r, start, end - start), juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    float a = juce::degreesToRadians (end);
    line (g, c.x + (body - 3) * std::cos (a), c.y + (body - 3) * std::sin (a), c.x + body * .45f * std::cos (a), c.y + body * .45f * std::sin (a), t.accent, 1.6f);
    float tw = spacedWidth (txt, 8, true, 0), th = F (8, true).getHeight();
    R plate (c.x - tw / 2 - 3.5f, c.y - th / 2 - 1, tw + 7, th + 2);
    fillRound (g, plate, 4, A (mix (t.knobLo, juce::Colours::black, .35), .92)); strokeRound (g, plate, 4, A (juce::Colours::white, .07));
    spaced (g, txt, 8, true, hover ? t.text : t.strong(), c.x - tw / 2, c.y - th / 2 + 1, 0, 1);
    spaced (g, label, 6.8f, false, hover ? t.text : t.soft (.9), c.x, c.y + r + 4, .10f);
}
} // namespace face
