#pragma once
// The car on its street, painted the way the desktop's Stage.CarCut paints it: pixels near the render's own paint hue
// turn to the theme's colour (plus the PAINT control's turn), chrome, interiors and glass keep theirs, and the street's
// light is cast over it, strongest in the shadows.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginThemes.h"

namespace stage
{
inline void hsl (double r, double g, double b, double& h, double& s, double& l)
{
    double mx = std::max (r, std::max (g, b)), mn = std::min (r, std::min (g, b));
    l = (mx + mn) / 2; h = 0; s = 0;
    if (mx > mn)
    {
        double d = mx - mn;
        s = l > .5 ? d / (2 - mx - mn) : d / (mx + mn);
        if (mx == r) h = (g - b) / d + (g < b ? 6 : 0);
        else if (mx == g) h = (b - r) / d + 2;
        else h = (r - g) / d + 4;
        h *= 60;
    }
}

inline void fromHsl (double h, double s, double l, double& r, double& g, double& b)
{
    h = std::fmod (std::fmod (h, 360) + 360, 360) / 360;
    s = juce::jlimit (0.0, 1.0, s); l = juce::jlimit (0.0, 1.0, l);
    double q = l < .5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    auto ch = [&] (double t)
    {
        if (t < 0) t += 1; if (t > 1) t -= 1;
        if (t < 1.0 / 6) return p + (q - p) * 6 * t;
        if (t < .5) return q;
        if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
        return p;
    };
    r = ch (h + 1.0 / 3); g = ch (h); b = ch (h - 1.0 / 3);
}

inline juce::Image carInput (int b) { return namedImage ("car" + juce::String (b) + "_png"); }
inline juce::Image carWindows (int b) { return namedImage ("win" + juce::String (b) + "_png"); }

/// Where the car's solid pixels sit inside its cut-out (fractions), measured once per car.
inline juce::Rectangle<float> carBox (int b)
{
    static std::map<int, juce::Rectangle<float>> cache;
    if (auto it = cache.find (b); it != cache.end()) return it->second;
    juce::Rectangle<float> box (.08f, .08f, .84f, .86f);
    auto img = carInput (b);
    if (img.isValid())
    {
        juce::Image::BitmapData d (img, juce::Image::BitmapData::readOnly);
        int w = img.getWidth(), h = img.getHeight(), x0 = w, x1 = -1, y0 = h, y1 = -1;
        for (int y = 0; y < h; y += 2)
            for (int x = 0; x < w; x += 2)
                if (d.getPixelColour (x, y).getAlpha() > 40) { x0 = std::min (x0, x); x1 = std::max (x1, x); y0 = std::min (y0, y); y1 = y; }
        if (x1 > x0 && y1 > y0) box = { x0 / (float) w, y0 / (float) h, (x1 - x0 + 2) / (float) w, (y1 - y0 + 2) / (float) h };
    }
    cache[b] = box;
    return box;
}

/// The car painted for a theme at w x h (the cut-out's own size when w is 0). Cached: the last few stay.
/// The painted cars and theme cards kept for reuse. Never freed while the plug-in's DLL unloads: by then Windows'
/// graphics (Direct2D) and the Mac's are gone, and freeing a picture there crashes the host on exit (FL Studio).
/// clearImageCaches() lets go of them while JUCE is alive, when the last KNOKKIN window closes.
using ImageCacheList = std::vector<std::pair<juce::String, juce::Image>>;
inline ImageCacheList& carCache() { static auto* c = new ImageCacheList(); return *c; }
inline ImageCacheList& sceneCache() { static auto* c = new ImageCacheList(); return *c; }
inline void clearImageCaches() { carCache().clear(); sceneCache().clear(); }

inline juce::Image paintedCar (int b, const ThemeRow& th, int shift, int w = 0)
{
    auto& cache = carCache();
    auto src = carInput (b), win = carWindows (b);
    const auto& bodies = carBodies();
    if (! src.isValid() || b < 0 || b >= (int) bodies.size()) return {};
    int h = w > 0 ? std::max (8, (int) std::round (w * src.getHeight() / (double) src.getWidth())) : src.getHeight();
    if (w <= 0) w = src.getWidth();
    juce::String key = juce::String (b) + "|" + th.accent.toString() + "|" + th.cast.toString() + "|" + juce::String (th.castAmount) + "|" + juce::String (shift) + "|" + juce::String (w);
    for (auto& c : cache) if (c.first == key) return c.second;
    if (w != src.getWidth()) src = src.rescaled (w, h, juce::Graphics::highResamplingQuality);
    win = win.rescaled (w, h, juce::Graphics::mediumResamplingQuality);
    juce::Image out (juce::Image::ARGB, w, h, true);
    {
        juce::Image::BitmapData sd (src, juce::Image::BitmapData::readOnly), wd (win, juce::Image::BitmapData::readOnly), od (out, juce::Image::BitmapData::writeOnly);
        double ph, ps, pl; hsl (th.accent.getRed() / 255.0, th.accent.getGreen() / 255.0, th.accent.getBlue() / 255.0, ph, ps, pl);
        bool neutral = ps < .22;
        double manual = shift, turnNeutral = manual * .4, sat, bri;
        if (neutral) { sat = .96 + pl * .28; bri = 1.12 + pl * .16; }
        else { sat = .72 + ps * .55; bri = .98 + pl * .26; }
        double cr = th.cast.getRed() / 255.0, cg = th.cast.getGreen() / 255.0, cb = th.cast.getBlue() / 255.0, amount = th.castAmount;
        double bodyHue = bodies[(size_t) b].hue;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                auto c = sd.getPixelColour (x, y);
                int al = c.getAlpha();
                if (al < 4) continue;
                if (wd.getPixelColour (x, y).getRed() > 128) { od.setPixelColour (x, y, c); continue; }   // glass: already tinted
                double hh, ss, ll; hsl (c.getRed() / 255.0, c.getGreen() / 255.0, c.getBlue() / 255.0, hh, ss, ll);
                if (neutral) { hh += turnNeutral; ss *= sat; }
                else
                {
                    double d = std::fmod (hh - bodyHue + 540, 360) - 180;
                    double prox = juce::jlimit (0.0, 1.0, 1 - std::abs (d) / 70.0);
                    prox = prox * prox * (3 - 2 * prox) * juce::jlimit (0.0, 1.0, (ss - .09) / .14);
                    double turn = std::fmod (ph + manual - hh + 540, 360) - 180;
                    hh += turn * prox;
                    ss *= 1 + (sat - 1) * prox;
                }
                ll = ((ll - .5) * 1.14 + .5) * bri;
                double r1, g1, b1; fromHsl (hh, ss, ll, r1, g1, b1);
                r1 *= 255; g1 *= 255; b1 *= 255;
                double shade = .35 + .65 * (1 - ll), k = amount * juce::jlimit (0.0, 1.0, shade);
                r1 = r1 * (1 - k) + r1 * cr * k * 1.15; g1 = g1 * (1 - k) + g1 * cg * k * 1.15; b1 = b1 * (1 - k) + b1 * cb * k * 1.15;
                od.setPixelColour (x, y, juce::Colour ((juce::uint8) juce::jlimit (0, 255, (int) r1), (juce::uint8) juce::jlimit (0, 255, (int) g1),
                                                       (juce::uint8) juce::jlimit (0, 255, (int) b1), (juce::uint8) al));
            }
    }
    cache.push_back ({ key, out });
    if (cache.size() > 12) cache.erase (cache.begin());
    return out;
}

/// A small picture of a theme's car parked on its street (theme cards, the bank's card).
inline juce::Image scene (int theme, int body, int shift, int w, int h)
{
    auto& cache = sceneCache();
    juce::String key = juce::String (theme) + "|" + juce::String (body) + "|" + juce::String (shift) + "|" + juce::String (w) + "x" + juce::String (h);
    for (auto& c : cache) if (c.first == key) return c.second;
    const auto& th = pluginThemes()[(size_t) juce::jlimit (0, (int) pluginThemes().size() - 1, theme)];
    juce::Image out (juce::Image::RGB, std::max (1, w), std::max (1, h), true);
    {
        juce::Graphics g (out);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        auto st = themeStreet (theme);
        if (st.isValid())
        {
            float k = std::max (w / (float) st.getWidth(), h / (float) st.getHeight());
            g.setOpacity (1.0f); g.drawImage (st, juce::Rectangle<float> ((w - st.getWidth() * k) / 2, (h - st.getHeight() * k) / 2, st.getWidth() * k, st.getHeight() * k));
        }
        auto box = carBox (body);
        float ratio = 1568.f / 672.f;
        float wp = std::min (w * .94f / box.getWidth(), h * .9f * ratio / box.getHeight()), hp = wp / ratio;
        int pw = std::max (16, (int) std::round (wp));
        auto car = paintedCar (body, th, shift, pw);
        float x = (w - box.getWidth() * wp) / 2 - box.getX() * wp, y = h * .98f - (box.getY() + box.getHeight()) * hp;
        float gy = y + (box.getY() + box.getHeight()) * hp;
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.6f), w / 2.f, gy, juce::Colours::transparentBlack, w / 2.f + box.getWidth() * wp * .5f, gy, true);
        { juce::Graphics::ScopedSaveState ss (g); g.addTransform (juce::AffineTransform::scale (1, .12f, w / 2.f, gy)); g.setGradientFill (sh); g.fillEllipse (w / 2.f - box.getWidth() * wp * .5f, gy - box.getWidth() * wp * .5f, box.getWidth() * wp, box.getWidth() * wp); }
        g.setOpacity (1.0f); if (car.isValid()) g.drawImage (car, juce::Rectangle<float> (x, y, wp, hp));
    }
    cache.push_back ({ key, out });
    if (cache.size() > 64) cache.erase (cache.begin());
    return out;
}
} // namespace stage

// The street keeps moving (SceneLife.cs): snow in three depths carried by a gusting wind, rain as long streaks with
// rings where it lands, light rain on a wet street, fog sliding past in bands, motes in the lamplight on a clear night,
// and haze on the road breathing with the 808. Every drop is placed from its index and the clock.
namespace weather
{
inline float hash (int i)
{
    uint32_t x = (uint32_t) i * 2654435761u;
    x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
    return (x & 0xffffff) / 16777216.f;
}
inline float wrap (float v, float span) { return std::fmod (std::fmod (v, span) + span, span); }
inline int snowCount (juce::Rectangle<float> r) { return juce::jlimit (30, 240, (int) (r.getWidth() * r.getHeight() / 2200)); }
inline int rainCount (juce::Rectangle<float> r) { return juce::jlimit (24, 190, (int) (r.getWidth() * r.getHeight() / 2600)); }
inline void streak (juce::Graphics& g, float x0, float y0, float x1, float y1, float w, juce::Colour c)
{
    g.setColour (c); g.drawLine (x0, y0, x1, y1, w);
}

inline void draw (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent2, const juce::String& w, double level, double t)
{
    if (w == "NONE" || r.getWidth() < 40) return;
    double lv = juce::jlimit (0.0, 1.0, level);
    float W = r.getWidth(), H = r.getHeight();
    float wind = (float) (.55 + .45 * std::sin (t * .11) + .3 * std::sin (t * .31 + 1.7));
    float gust = 1.f + (float) (.5 * lv);
    if (w == "SNOW")
    {
        for (int i = 0, n = snowCount (r); i < n; ++i)
        {
            float a = hash (i * 3 + 1), c = hash (i * 11 + 3), d = hash (i * 13 + 5), nearF = d * d;
            float speed = (9 + 42 * nearF) * gust;
            float y = wrap (c * (H + 30) + (float) (t * speed), H + 30) - 15;
            float drift = (float) (t * (7 + 26 * nearF) * (wind - .35));
            float sway = (float) std::sin (t * (.8 + .6 * d) + i * .7) * (4 + 10 * nearF);
            float x = wrap (a * W + drift + sway, W + 24) - 12;
            float rad = .6f + 2.4f * nearF * (1.f + .25f * (float) lv);
            int al = (int) ((34 + 150 * nearF) * (.7 + .4 * lv));
            if (nearF > .55f) { g.setColour (juce::Colour ((juce::uint8) 236, 242, 255, (juce::uint8) juce::jlimit (0, 255, al / 4))); g.fillEllipse (r.getX() + x - rad * 2, r.getY() + y - rad * 2, rad * 4, rad * 4); }
            g.setColour (juce::Colour ((juce::uint8) 240, 246, 255, (juce::uint8) juce::jlimit (0, 255, al))); g.fillEllipse (r.getX() + x - rad, r.getY() + y - rad, rad * 2, rad * 2);
        }
    }
    else if (w == "RAIN")
    {
        for (int i = 0, n = rainCount (r); i < n; ++i)
        {
            float a = hash (i * 5 + 1), c = hash (i * 13 + 7), nearF = hash (i * 17 + 9); nearF *= nearF;
            float speed = (480 + 820 * nearF) * gust;
            float y = wrap (c * (H + 80) + (float) (t * speed), H + 80) - 40;
            float len = 14 + 66 * nearF, slant = (4 + 26 * nearF) * wind;
            float x = wrap (a * (W + 80) + slant * (y / H) - 40, W + 80) - 40;
            streak (g, r.getX() + x, r.getY() + y, r.getX() + x + slant, r.getY() + y + len, .8f + 1.1f * nearF,
                    juce::Colour ((juce::uint8) 206, 224, 244, (juce::uint8) std::min (215, (int) ((34 + 150 * nearF) * (.8 + .45 * lv)))));
        }
        for (int i = 0; i < 64; ++i)
        {
            float a = hash (i * 53 + 13), b = hash (i * 59 + 21), c = hash (i * 61 + 31);
            float y = wrap (c * (H + 40) + (float) (t * (260 + 300 * b)) * gust, H + 40) - 20;
            float x = wrap (a * (W + 40) + wind * (y / H) * 10 - 20, W + 40) - 20;
            streak (g, r.getX() + x, r.getY() + y, r.getX() + x + wind * 2.2f, r.getY() + y + 3 + 5 * b, .7f,
                    juce::Colour ((juce::uint8) 200, 218, 238, (juce::uint8) juce::jlimit (0, 255, (int) ((16 + 34 * b) * (.8 + .5 * lv)))));
        }
        for (int i = 0; i < 14; ++i)
        {
            double ph = std::fmod (t * (.55 + hash (i * 17) * .9) + hash (i * 19), 1.0);
            if (ph > .92) continue;
            float sx = r.getX() + hash (i * 23) * W, sy = r.getY() + H * (.74f + .24f * hash (i * 29)), rad = (float) (2 + 16 * ph);
            g.setColour (juce::Colour ((juce::uint8) 214, 228, 242, (juce::uint8) juce::jlimit (0, 255, (int) (30 * (1 - ph) * (.7 + .6 * lv)))));
            g.drawEllipse (sx - rad, sy - rad * .30f, rad * 2, rad * .60f, .7f);
        }
    }
    else if (w == "WET")
    {
        for (int i = 0, n = juce::jlimit (18, 120, (int) (rainCount (r) * .65f)); i < n; ++i)
        {
            float a = hash (i * 5 + 1), c = hash (i * 13 + 7), nearF = hash (i * 17 + 9); nearF *= nearF;
            float speed = (360 + 460 * nearF) * (1.f + (float) (.25 * lv));
            float y = wrap (c * (H + 60) + (float) (t * speed), H + 60) - 30;
            float len = 10 + 32 * nearF, slant = (3 + 14 * nearF) * wind;
            float x = wrap (a * (W + 60) + slant * (y / H) - 30, W + 60) - 30;
            streak (g, r.getX() + x, r.getY() + y, r.getX() + x + slant, r.getY() + y + len, .65f + .75f * nearF,
                    juce::Colour ((juce::uint8) 208, 226, 246, (juce::uint8) juce::jlimit (0, 255, (int) ((30 + 95 * nearF) * (.78 + .4 * lv)))));
        }
    }
    else if (w == "FOG")
    {
        float alpha = (float) (.030 + .018 * lv);
        for (int i = 0; i < 4; ++i)
        {
            float a = hash (i * 31 + 5), b = hash (i * 37 + 9), bw = W * (1.2f + .6f * b), bh = H * (.19f + .13f * a);
            float y = r.getY() + H * (.20f + .18f * i) + (float) (std::sin (t * .22 + i) * 5);
            float x = wrap ((float) (t * (6 + 12 * b) * (wind + .2)) + a * W, W + bw) - bw;
            g.setColour (juce::Colour (214, 226, 236).withAlpha (alpha)); g.fillRect (r.getX() + x, y, bw, bh);
        }
    }
    else
    {
        for (int i = 0; i < 36; ++i)
        {
            float a = hash (i * 41 + 3), b = hash (i * 43 + 7), c = hash (i * 47 + 11);
            float x = wrap (a * W + (float) (t * 4 * wind), W + 4) - 2, y = wrap (c * H + (float) (t * (2 + 7 * b)), H + 4) - 2;
            g.setColour (juce::Colour ((juce::uint8) 236, 240, 246, (juce::uint8) juce::jlimit (0, 255, (int) ((12 + 44 * b) * (.6 + .7 * lv)))));
            g.fillEllipse (r.getX() + x, r.getY() + y, 1.6f, 1.6f);
        }
    }
    auto haze = juce::Colour (214, 226, 236).interpolatedWith (accent2, .5f);
    float mist = w == "FOG" ? .030f : w == "CLEAR" ? .026f : .018f;
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (haze.withAlpha ((float) juce::jlimit (0.0, 1.0, mist * (1 + i * .5) * (.75 + .55 * lv))));
        g.fillRect (r.getX(), r.getY() + H * (.64f + i * .13f), W, H * .12f);
    }
}
} // namespace weather
