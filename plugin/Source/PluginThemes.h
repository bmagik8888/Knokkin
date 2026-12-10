#pragma once
// The theme bank in the plug-in: the desktop app's 160 skins, each with its own street, car and colours.
// Resources/themes/themes.txt and t000.jpg ... t159.jpg are exported by the desktop app (Subline --stageexportall).
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "BinaryData.h"

struct ThemeRow { juce::String name, family, car, about, place; juce::Colour accent, accent2, bg, text; };

inline const std::vector<ThemeRow>& pluginThemes()
{
    static const std::vector<ThemeRow> rows = []
    {
        std::vector<ThemeRow> r;
        auto txt = juce::String::fromUTF8 (BinaryData::themes_txt, BinaryData::themes_txtSize);
        for (auto& line : juce::StringArray::fromLines (txt))
        {
            auto p = juce::StringArray::fromTokens (line, "|", "");
            if (p.size() < 9) continue;
            auto col = [] (const juce::String& h) { return juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) h.substring (1).getHexValue32())); };
            r.push_back ({ p[0], p[1], p[6], p[7], p[8], col (p[2]), col (p[3]), col (p[4]), col (p[5]) });
        }
        if (r.empty()) r.push_back ({ "Redline", "Hood Cars", "MUSCLE SEDAN", "", "THE HOOD", juce::Colour (0xffff3030), juce::Colour (0xffe8c48a), juce::Colour (0xff050506), juce::Colour (0xfff4e5e7) });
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

inline juce::Image themeImage (int i)
{
    juce::String res = "t" + juce::String (i).paddedLeft ('0', 3) + "_jpg";
    int size = 0;
    if (auto* data = BinaryData::getNamedResource (res.toRawUTF8(), size)) return juce::ImageCache::getFromMemory (data, size);
    return {};
}
