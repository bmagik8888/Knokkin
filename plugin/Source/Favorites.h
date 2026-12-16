#pragma once
// FAVS (round 55): the person's go-to sounds, themes and cars, kept in knokkin-favorites.txt beside the other KNOKKIN
// settings (one "kind|name" a line: sound, theme or car), so every KNOKKIN - the plug-in in any DAW and the desktop app -
// shows the same favourites.
#include <juce_core/juce_core.h>

namespace knokk
{
class Favorites
{
public:
    static Favorites& get() { static Favorites* f = new Favorites(); return *f; }
    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("EightFoldAudio").getChildFile ("knokkin-favorites.txt");
    }
    bool has (const juce::String& kind, const juce::String& name) { load(); return items.contains (kind + "|" + name); }
    /// Add it, or take it away when it's there; true when it is a favourite now.
    bool toggle (const juce::String& kind, const juce::String& name)
    {
        load();
        auto key = kind + "|" + name;
        bool now = ! items.contains (key);
        if (now) items.add (key); else items.removeString (key);
        file().getParentDirectory().createDirectory();
        file().replaceWithText (items.joinIntoString ("\n"));
        return now;
    }
    juce::StringArray list (const juce::String& kind)
    {
        load();
        juce::StringArray v;
        for (auto& s : items) if (s.startsWith (kind + "|")) v.add (s.fromFirstOccurrenceOf ("|", false, false));
        return v;
    }
    void reload() { loaded = false; }

private:
    juce::StringArray items; bool loaded = false; juce::Time seen;
    void load()
    {
        auto f = file();
        if (loaded && f.getLastModificationTime() == seen) return;   // another KNOKKIN (or the desktop app) may have changed it
        items.clear(); items.addLines (f.loadFileAsString()); items.trim(); items.removeEmptyStrings(); items.removeDuplicates (false);
        seen = f.getLastModificationTime(); loaded = true;
    }
};
} // namespace knokk
