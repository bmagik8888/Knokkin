#pragma once
// The theme bank in the plug-in: the desktop app's 160 skins plus 44 new themes, each with its own street, car and colours, and the
// 14 cars. Resources/stage is exported by the desktop app (Subline --pluginstage): themes.txt, bodies.txt, every
// theme's street (b000.jpg ...) and every car cut out unpainted (car0.png ...) with its window mask (win0.png ...).
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "BinaryData.h"

struct ThemeRow
{
    juce::String name, family, car, about, place;
    juce::Colour accent, accent2, bg, text, cast;
    double castAmount = 0; int body = 0;
    juce::String weather { "CLEAR" };   // SNOW, RAIN, WET, FOG, CLEAR, or NONE when the street's photograph has its own
};

inline juce::Colour hexColour (const juce::String& h) { return juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) h.substring (1).getHexValue32())); }

inline const std::vector<ThemeRow>& pluginThemes()
{
    static const std::vector<ThemeRow> rows = []
    {
        std::vector<ThemeRow> r;
        auto txt = juce::String::fromUTF8 (BinaryData::themes_txt, BinaryData::themes_txtSize);
        for (auto& line : juce::StringArray::fromLines (txt))
        {
            auto p = juce::StringArray::fromTokens (line, "|", "");
            if (p.size() < 12) continue;
            r.push_back ({ p[0], p[1], p[6], p[7], p[8], hexColour (p[2]), hexColour (p[3]), hexColour (p[4]), hexColour (p[5]), hexColour (p[9]), p[10].getDoubleValue(), p[11].getIntValue(), p.size() > 12 ? p[12] : juce::String ("CLEAR") });
        }
        if (r.empty()) r.push_back ({ "Redline", "Hood Cars", "MUSCLE SEDAN", "", "THE HOOD", juce::Colour (0xffff3030), juce::Colour (0xffe8c48a), juce::Colour (0xff050506), juce::Colour (0xfff4e5e7), juce::Colours::white, 0, 3 });
        return r;
    }();
    return rows;
}

inline int defaultTheme()
{
    const auto& t = pluginThemes();
    for (int i = 0; i < (int) t.size(); ++i) if (t[(size_t) i].name == "Redline") return i;
    return 0;
}

/// The families in bank order, with ALL first (the desktop's ThemeBank.Families).
inline const juce::StringArray& themeFamilies()
{
    static const juce::StringArray f = []
    {
        juce::StringArray a; a.add ("All");
        for (auto& t : pluginThemes()) if (! a.contains (t.family)) a.add (t.family);
        return a;
    }();
    return f;
}

struct BodyRow
{
    juce::String name, about; double hue = 0; juce::Rectangle<float> trunk; juce::Point<float> door; bool teal = false;
    juce::Point<float> cabin { -1, -1 };   // round 58: where you see into the car (STEREO DECK); -1 = estimated from the door
    bool trunkRight() const { return trunk.getCentreX() > .5f; }
};

inline const std::vector<BodyRow>& carBodies()
{
    static const std::vector<BodyRow> rows = []
    {
        std::vector<BodyRow> r;
        auto txt = juce::String::fromUTF8 (BinaryData::bodies_txt, BinaryData::bodies_txtSize);
        for (auto& line : juce::StringArray::fromLines (txt))
        {
            auto p = juce::StringArray::fromTokens (line, "|", "");
            if (p.size() < 10) continue;
            r.push_back ({ p[0], p[1], p[2].getDoubleValue(),
                           { p[3].getFloatValue(), p[4].getFloatValue(), p[5].getFloatValue(), p[6].getFloatValue() },
                           { p[7].getFloatValue(), p[8].getFloatValue() }, p[9] == "1" });
            if (p.size() >= 12) r.back().cabin = { p[10].getFloatValue(), p[11].getFloatValue() };
        }
        return r;
    }();
    return rows;
}

inline juce::Image namedImage (const juce::String& res)
{
    int size = 0;
    if (auto* data = BinaryData::getNamedResource (res.toRawUTF8(), size)) return juce::ImageCache::getFromMemory (data, size);
    return {};
}

/// A theme's street, at the stage's shape (746 x 300).
inline juce::Image themeStreet (int i) { return namedImage ("b" + juce::String (i).paddedLeft ('0', 3) + "_jpg"); }
