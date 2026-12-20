#pragma once
// MIDI KITS: the person's own 808, bass, sub, Reese and donk MIDI packs, read from folders on their computer and
// turned into pattern ideas. Each file gives a pattern: its rhythm on the 96-ticks-a-bar grid, each note's length,
// its slides (overlapping notes) and its notes as steps above the pattern's home note, so KNOKK can play it in any
// key. Its genre comes from the folder and file names (Drill, Rage, West Coast, R&B...) or its tempo, its type from
// the names (Reese, donk, sub, bass, else 808). Nothing is copied: the files stay where they are, and only this
// summary is kept, in the person's own settings folder.
#include <juce_audio_basics/juce_audio_basics.h>
#include <thread>
#include <mutex>
#include "Writer.h"
#include "Background.h"
#include "BinaryData.h"

namespace knokk
{
struct KitNote { int t = 0, len = 6, iv = 0; bool slide = false; int swoop = 0; };
struct KitPattern { juce::String name, genre, type; double bpm = 140; int bars = 1, tonic = 0; bool minor = true; std::vector<KitNote> notes; };

/// Words that name each genre in a MIDI's folders or file name (round 63), in the order they're tried: a folder
/// named "UK Drill & UK Grime" is drill, "Trap vs West Coast" is west coast, "new jazz" is plugg, "trapsoul" R&B.
struct GenreWords { const char* genre; const char* words[7]; };
static const GenreWords kGenreWords[] = {
    { "Drill", { "drill", "cactus", "uk", "ukdrill", "nydrill", "pop smoke", "popsmoke" } },
    { "Baton Rouge", { "baton rouge", "batonrouge", "louisiana" } },
    { "Plugg", { "plugg", "pluggnb", "new jazz", "newjazz" } },
    { "Memphis", { "memphis" } },
    { "Phonk", { "phonk", "drift" } },
    { "Rage", { "rage", "whole lotta red", "opium" } },
    { "Detroit", { "detroit", "flint", "michigan" } },
    { "West Coast", { "west coast", "westcoast", "bay area", "g funk", "gfunk" } },
    { "Jersey Club", { "jersey", "jersey club" } },
    { "Reggaeton", { "reggaeton", "dembow", "perreo" } },
    { "Latin", { "midilatino", "latin", "urbano" } },
    { "Afrobeats", { "afro", "afrobeat", "afrobeats", "amapiano", "afroswing" } },
    { "Dancehall", { "dancehall" } },
    { "Grime", { "grime" } },
    { "Garage", { "garage", "ukg", "2step", "2 step" } },
    { "Tech House", { "tech house", "techhouse" } },
    { "House", { "house" } },
    { "Techno", { "techno" } },
    { "Trance", { "trance" } },
    { "Drum & Bass", { "dnb", "drum and bass", "drum n bass", "drumnbass", "jungle" } },
    { "Dubstep", { "dubstep", "riddim" } },
    { "Future Bass", { "future bass", "futurebass" } },
    { "R&B", { "rnb", "r and b", "trapsoul" } },
    { "Lo-Fi", { "lofi", "lo fi" } },
    { "Boom Bap", { "boom bap", "boombap" } },
    { "Funk", { "funk" } },
    { "Disco", { "disco" } },
    { "Soul", { "soul" } },
    { "Gospel", { "gospel" } },
    { "Jazz", { "jazz" } },
    { "Ambient", { "ambient" } },
    { "Rock & Metal", { "rock", "metal" } },
    { "Country", { "country" } },
    { "Synthwave", { "synthwave", "retrowave" } },
    { "??? Fusion", { "fusion" } },
    { "Pop", { "pop" } },
    { "Hip Hop", { "hip hop", "hiphop" } },
    { "Trap", { "trap", "hoodtrap", "atlanta", "dark and aggressive", "sad and emo", "new wave" } },
};
static constexpr int kNumGenreWords = (int) (sizeof (kGenreWords) / sizeof (kGenreWords[0]));

class KitLibrary{
public:
    // never destroyed while the DLL unloads (a reading thread can't be waited for there); shutdown() stops it when
    // the last KNOKKIN closes
    static KitLibrary& get() { static KitLibrary* k = new KitLibrary(); return *k; }
    void shutdown()
    {
        // asked to stop and waited for a moment only: a folder read that is still finishing ends by itself (round 63)
        stop.store (true);
        if (waitIdle (busy, 1500)) stop.store (false);
        std::lock_guard<std::mutex> g (m);
        if (! loaded) started = false;   // read again next time
    }

    static juce::File settingsDir() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("EightFoldAudio"); }
    static juce::File foldersFile() { return settingsDir().getChildFile ("knokkin-midi-folders.txt"); }
    static juce::File cacheFile() { return settingsDir().getChildFile ("knokkin-kits-v4.txt"); }   // v3: slide notes both ways, kick rhythms; v4: genres by the deepest folder, KNOKKIN originals (round 63)

    juce::StringArray folders() const
    {
        juce::StringArray a; a.addLines (foldersFile().loadFileAsString());
        a.trim(); a.removeEmptyStrings(); a.removeDuplicates (true);
        return a;
    }

    void addFolder (const juce::File& f)
    {
        auto a = folders();
        if (! a.contains (f.getFullPathName())) a.add (f.getFullPathName());
        settingsDir().createDirectory();
        foldersFile().replaceWithText (a.joinIntoString ("\n"));
        rescan();
    }

    /// KNOKKIN ORIGINALS (round 63): KNOKKIN's own bass and 808 MIDI patterns for every genre, 12 each, unpacked into
    /// Documents/KNOKKIN/MIDI Kits/KNOKKIN Originals/<genre> the first time (or when a newer set ships) and added to
    /// the MIDI folders, so they're read with the person's own kits and can be dragged into the DAW.
    static juce::File originalsDir() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("KNOKKIN").getChildFile ("MIDI Kits").getChildFile ("KNOKKIN Originals"); }
    static constexpr const char* kOriginalsVersion = "r64b-944";   // 900 a genre, 944 in the six remade in round 64b
    static bool originalsInstalled() { return originalsDir().getChildFile ("version.txt").loadFileAsString().trim() == kOriginalsVersion; }
    void installOriginals()
    {
        if (originalsInstalled()) return;
        auto dir = originalsDir();
        dir.deleteRecursively();   // KNOKKIN's own folder: the older set goes, the new one comes in whole
        if (! dir.createDirectory()) return;
        juce::MemoryInputStream mi (BinaryData::originals_zip, (size_t) BinaryData::originals_zipSize, false);
        juce::ZipFile z (mi);
        if (z.getNumEntries() == 0 || ! z.uncompressTo (dir, true).wasOk()) return;
        dir.getChildFile ("version.txt").replaceWithText (kOriginalsVersion);
        auto a = folders();
        if (! a.contains (dir.getFullPathName())) { a.add (dir.getFullPathName()); settingsDir().createDirectory(); foldersFile().replaceWithText (a.joinIntoString ("\n")); }
    }

    /// Load the summary (or read the folders the first time) without blocking the caller.
    void ensureLoaded()
    {
        std::lock_guard<std::mutex> g (m);
        if (started) return;
        started = true;
        auto cache = cacheFile();
        // round 64: even the summary (39,000 patterns) is read on the background thread, never on the host's
        bool fresh = originalsInstalled() && cache.existsAsFile() && cache.getLastModificationTime() >= foldersFile().getLastModificationTime();
        startScan (fresh);
    }

    void rescan() { std::lock_guard<std::mutex> g (m); started = true; loaded = false; startScan(); }
    void scanNow() { installOriginals(); auto p = scan (folders()); auto text = serialize (p); { std::lock_guard<std::mutex> g (m); pats = std::move (p); loaded = true; started = true; } writeCache (text); }

    bool ready() const { std::lock_guard<std::mutex> g (m); return loaded; }
    bool scanning() const { return busy.load(); }
    int count() const { std::lock_guard<std::mutex> g (m); return (int) pats.size(); }
    KitPattern at (int i) const { std::lock_guard<std::mutex> g (m); return i >= 0 && i < (int) pats.size() ? pats[(size_t) i] : KitPattern {}; }

    /// The genre's family, so a Phonk or Plugg beat can use trap 808s when there are none of its own.
    static juce::String family (const juce::String& g)
    {
        if (g == "Baton Rouge") return "Baton Rouge";   // its own sound (round 53): trap kits would not be it
        if (g == "Detroit") return "Detroit";           // its own bounce (round 54)
        if (g == "Trap" || g == "Rage" || g == "Plugg" || g == "Phonk" || g == "Memphis" || g == "Jersey Club") return "Trap";
        if (g == "Drill" || g == "Grime") return "Drill";
        if (g == "Hip Hop" || g == "Boom Bap" || g == "Lo-Fi" || g == "West Coast") return "Hip Hop";
        if (g == "R&B" || g == "Soul" || g == "Gospel" || g == "Pop" || g == "Afrobeats") return "R&B";
        if (g == "Latin" || g == "Reggaeton" || g == "Dancehall") return "Latin";
        return g;
    }

    /// Patterns for a genre and a sound type, best match first: same genre and type, same family and type, same
    /// genre any type, same family any type. Empty when the genre has none (house, techno...).
    std::vector<int> matching (const juce::String& genre, const juce::String& type) const
    {
        std::lock_guard<std::mutex> g (m);
        auto alike = [&] (const juce::String& t) { return t == type || (type == "SUB" && t == "808") || (type == "DONK" && t == "808") || (type == "REESE" && (t == "BASS" || t == "808")); };
        for (int pass = 0; pass < 4; ++pass)
        {
            std::vector<int> v;
            for (int i = 0; i < (int) pats.size(); ++i)
            {
                const auto& p = pats[(size_t) i];
                bool gOk = pass == 0 || pass == 2 ? p.genre == genre : family (p.genre) == family (genre);
                bool tOk = pass < 2 ? p.type == type : alike (p.type) || pass == 3;
                if (gOk && tOk) v.push_back (i);
            }
            if (v.size() >= 3 || (pass == 3 && ! v.empty())) return v;
        }
        return {};
    }

    juce::String summary() const
    {
        std::lock_guard<std::mutex> g (m);
        std::map<juce::String, int> byG, byT;
        for (auto& p : pats) { byG[p.genre]++; byT[p.type]++; }
        juce::String s; s << (int) pats.size() << " patterns:";
        for (auto& [k, v] : byT) s << " " << k << " " << v;
        s << " |";
        for (auto& [k, v] : byG) s << " " << k << " " << v;
        return s;
    }

    // ------------------------------------------------------------------------------------------------ reading a file

    static bool nameKey (const juce::String& name, int& pc, bool& minor)
    {
        // "D Min", "C# Min", "Fm", "(c minor)", "Eb Min", "F#", "EMIN" ...
        static const char* names[] = { "C", "C#", "Db", "D", "D#", "Eb", "E", "F", "F#", "Gb", "G", "G#", "Ab", "A", "A#", "Bb", "B" };
        static const int pcs[] = { 0, 1, 1, 2, 3, 3, 4, 5, 6, 6, 7, 8, 8, 9, 10, 10, 11 };
        auto toks = juce::StringArray::fromTokens (name.replaceCharacters ("()[]_-.,", "        "), " ", "");
        for (int i = 0; i < toks.size(); ++i)
        {
            auto t = toks[i].trim(); if (t.isEmpty()) continue;
            for (int n = 16; n >= 0; --n)
            {
                juce::String nm (names[n]);
                if (! t.startsWithIgnoreCase (nm)) continue;
                auto rest = t.substring (nm.length()).toLowerCase();
                auto next = i + 1 < toks.size() ? toks[i + 1].toLowerCase() : juce::String();
                bool isMin = rest == "m" || rest == "min" || rest == "minor" || (rest.isEmpty() && (next == "min" || next == "minor" || next == "m"));
                bool isMaj = rest == "maj" || rest == "major" || (rest.isEmpty() && (next == "maj" || next == "major"));
                // a bare letter only counts next to "min"/"maj", so the word "A" or "Can't" is never a key
                if (isMin || isMaj || (rest.isEmpty() && nm.length() == 2 && t.length() == 2 && i > 0))
                { pc = pcs[n]; minor = ! isMaj; return true; }
                break;
            }
        }
        return false;
    }

    /// A drum MIDI that isn't an 808 or bass line (round 58: the drum vaults keep hats, snares and kicks beside the
    /// 808s): skipped when a folder is read, never when the file itself is in the list.
    static bool drumOnly (const juce::String& name)
    {
        auto n = name.toLowerCase();
        if (n.contains ("808") || n.contains ("bass") || n.contains ("sub")) return false;
        for (auto w : { "snare", "hi hat", "hihat", "hi-hat", "hats", "clap", "perc", "rim", "crash", "ride", "shaker", "tom ", "kick", "cymbal" })
            if (n.contains (w)) return true;
        auto toks = juce::StringArray::fromTokens (n.replaceCharacters ("()[]_-.,", "        "), " ", "");
        return toks.contains ("hh") || toks.contains ("oh") || toks.contains ("ch");
    }

    static juce::String guessType (const juce::String& path)
    {
        auto p = path.toLowerCase();
        if (p.contains ("reese")) return "REESE";
        if (p.contains ("donk")) return "DONK";
        if (p.contains (" sub ") || p.contains ("sub bass") || p.contains ("\\sub")) return "SUB";
        auto file = juce::File (path).getFileName().toLowerCase();
        if (file.contains ("808") || file.contains ("kick")) return "808";
        if (p.contains ("bass") && ! p.contains ("808")) return "BASS";
        return "808";
    }

    /// The person's own labels (round 54): knokkin-kit-genres.txt beside the folder list, one "Genre|part of a file
    /// name" a line; a file whose name holds that part belongs to that genre whatever its folder says.
    static const juce::StringPairArray& labels()
    {
        static juce::StringPairArray l = []
        {
            juce::StringPairArray a;
            juce::StringArray lines; lines.addLines (settingsDir().getChildFile ("knokkin-kit-genres.txt").loadFileAsString());
            for (auto& ln : lines) { int bar = ln.indexOfChar ('|'); if (bar > 0) a.set (ln.substring (bar + 1).trim().toLowerCase(), ln.substring (0, bar).trim()); }
            return a;
        }();
        return l;
    }

    static juce::String guessGenre (const juce::String& path, double bpm, const juce::String& type)
    {
        auto named = namedGenre (path);
        if (named.isNotEmpty()) return named;
        if (bpm < 100 && bpm >= 70) return type == "BASS" ? "R&B" : "Hip Hop";
        if (bpm < 70) return "R&B";
        return "Trap";
    }

    /// The genre a MIDI's labels, folders or file name give it, or nothing.
    static juce::String namedGenre (const juce::String& path)
    {
        {
            auto file = juce::File (path).getFileNameWithoutExtension().toLowerCase();
            auto& l = labels();
            for (int i = 0; i < l.size(); ++i) if (file.contains (l.getAllKeys()[i])) return l.getAllValues()[i];
        }
        auto p = path.toLowerCase().replace ("/", "\\");
        if (p.contains ("jaystacksbeats") && p.contains ("bonus")) return "Drill";   // the vault's bonus: UK and NY drill songs
        // round 63: the genre a MIDI's own folders name, the deepest first (a Trap folder inside a "Trap vs West Coast"
        // kit is trap), then its file name; whole words only, so "garage" is never rage. KNOKKIN's own originals sit
        // in a folder named after their genre.
        auto parts = juce::StringArray::fromTokens (p, "\\", "");
        juce::StringArray order;
        for (int i = parts.size() - 2; i >= 0; --i) order.add (parts[i]);
        order.add (juce::File (path).getFileNameWithoutExtension().toLowerCase());
        for (auto& c : order)
        {
            for (int g = 0; g < kNumGenreWords; ++g) if (c.trim() == juce::String (kGenreWords[g].genre).toLowerCase()) return kGenreWords[g].genre;
            juce::String norm = " ";
            for (auto ch : c.replace ("r&b", "rnb").replace ("&", " and ").replace ("lo-fi", "lofi").replace ("hip-hop", "hiphop"))
                norm << (juce::CharacterFunctions::isLetterOrDigit (ch) ? juce::String::charToString (ch) : juce::String (" "));
            norm << " ";
            while (norm.contains ("  ")) norm = norm.replace ("  ", " ");
            for (int g = 0; g < kNumGenreWords; ++g)
                for (auto* w : kGenreWords[g].words)
                    if (w != nullptr && norm.contains (" " + juce::String (w) + " ")) return kGenreWords[g].genre;
        }
        return {};
    }

    /// Windows refuses paths over 260 characters unless they're written in its long form (\?\D:\...): deep
    /// pack folders were skipped without it.
    static juce::File longPath (const juce::File& f)
    {
       #if JUCE_WINDOWS
        auto p = f.getFullPathName();
        if (p.length() >= 240 && ! p.startsWith ("\\\\")) return juce::File ("\\\\?\\" + p);
       #endif
        return f;
    }

    static bool readFile (const juce::File& f0, KitPattern& out)
    {
        auto f = longPath (f0);
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        if (! in.openedOk() || ! mf.readFrom (in)) return false;
        int tpq = mf.getTimeFormat();
        if (tpq <= 0) return false;
        double bpm = 0;
        juce::MidiMessageSequence tempos; mf.findAllTempoEvents (tempos);
        if (tempos.getNumEvents() > 0) bpm = 60.0 / tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote();
        auto name = f.getFileNameWithoutExtension();
        {
            // a tempo in the name wins: many packs are exported at a default tempo
            auto lower = (f.getParentDirectory().getFileName() + " " + name).toLowerCase();
            int at = lower.indexOf ("bpm");
            if (at > 0)
            {
                int e = at; while (e > 0 && ! juce::CharacterFunctions::isDigit (lower[e - 1])) --e;
                int b = e; while (b > 0 && juce::CharacterFunctions::isDigit (lower[b - 1])) --b;
                double nb = lower.substring (b, e).getDoubleValue();
                if (nb >= 50 && nb <= 220) bpm = nb;
            }
        }
        if (bpm < 40 || bpm > 240) bpm = 140;
        struct N { double s, e; int p; };
        std::vector<N> all;
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence seq (*mf.getTrack (t)); seq.updateMatchedPairs();
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                auto* e = seq.getEventPointer (i);
                if (! e->message.isNoteOn()) continue;
                double s = e->message.getTimeStamp() / tpq, en = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / tpq : s + .25;
                all.push_back ({ s, std::max (s + 1.0 / 48, en), e->message.getNoteNumber() });
            }
        }
        if (all.size() < 2) return false;
        std::sort (all.begin(), all.end(), [] (const N& a, const N& b) { return a.s != b.s ? a.s < b.s : a.p < b.p; });
        // FL Studio slide notes (drill): a short note (up to 0.3 beat) starting with a longer note is that note's slide
        // note (the 808 rises or falls to it), kept as the interval and taken out of the notes. A short note inside a
        // held note (not at its start) is a slide in the middle: it becomes a note that slides in and holds to the end
        // of the note it bends, since the pitch stays where the slide took it.
        std::map<size_t, int> swoopOf;
        {
            std::vector<bool> gone (all.size());
            for (size_t a = 0; a < all.size(); ++a)
            {
                double la = all[a].e - all[a].s; if (la > .3) continue;
                for (size_t b = 0; b < all.size(); ++b)
                {
                    if (b == a || gone[b] || all[b].p == all[a].p || all[b].e - all[b].s <= la) continue;
                    if (std::abs (all[b].s - all[a].s) <= .07) { gone[a] = true; if (! swoopOf.count (b)) swoopOf[b] = all[a].p - all[b].p; break; }
                    if (all[a].s > all[b].s + .07 && all[a].s < all[b].e - .02) { all[a].e = all[b].e; break; }
                }
            }
            std::vector<N> kept; std::map<size_t, int> remap;
            for (size_t a = 0; a < all.size(); ++a) if (! gone[a]) { if (swoopOf.count (a)) remap[kept.size()] = swoopOf[a]; kept.push_back (all[a]); }
            all = kept; swoopOf = remap;
        }
        if (all.size() < 2) return false;
        // the lowest voice: one note at a time, the lowest when several start together
        std::vector<N> mono; std::vector<int> monoSwoop;
        for (size_t k = 0; k < all.size(); ++k)
        {
            auto& n = all[k]; int sw = swoopOf.count (k) ? swoopOf[k] : 0;
            if (! mono.empty() && std::abs (mono.back().s - n.s) < 1.0 / 32) { if (n.p < mono.back().p) { mono.back() = n; monoSwoop.back() = sw; } continue; }
            mono.push_back (n); monoSwoop.push_back (sw);
        }
        double origin = std::floor (mono.front().s / 4) * 4;
        double lastEnd = 0; for (auto& n : mono) lastEnd = std::max (lastEnd, n.e - origin);
        int needBars = std::max (1, (int) std::ceil (lastEnd / 4 - .02)), bars = 1;
        while (bars < needBars && bars < 8) bars *= 2;
        int ticks = bars * TPB;
        int lowest = 127; for (auto& n : mono) lowest = std::min (lowest, n.p);
        int pc = -1; bool minor = true;
        if (! nameKey (name, pc, minor) && ! nameKey (f.getParentDirectory().getFileName(), pc, minor))
        {
            double h[12] = {};
            for (auto& n : mono) { double w = n.e - n.s; if (std::fmod (n.s - origin, 4.0) < .05) w *= 3; h[n.p % 12] += w; }
            pc = (int) (std::max_element (h, h + 12) - h); minor = true;
        }
        int base = lowest - ((lowest - pc) % 12 + 12) % 12;   // the home note at or below the lowest note
        out = {}; out.name = name; out.bpm = bpm; out.bars = bars; out.tonic = pc; out.minor = minor;
        out.type = guessType (f.getFullPathName()); out.genre = guessGenre (f.getFullPathName(), bpm, out.type);
        for (size_t i = 0; i < mono.size(); ++i)
        {
            int t = (int) std::round ((mono[i].s - origin) * BEAT);
            if (t < 0 || t >= ticks) continue;
            // a kick pattern (drill and grime kits: the 808 follows the kick) rings to the next hit, like an 808
            bool kick = name.containsIgnoreCase ("kick");
            double end = kick ? (i + 1 < mono.size() ? mono[i + 1].s : origin + bars * 4.0) : mono[i].e;
            bool slideNext = i + 1 < mono.size() && mono[i + 1].s < end - 1.0 / 32;   // overlapping notes glide
            if (i + 1 < mono.size()) end = std::min (end, mono[i + 1].s);
            int len = std::clamp ((int) std::round ((end - mono[i].s) * BEAT), 1, 255);
            bool slide = i > 0 && mono[i - 1].e > mono[i].s + 1.0 / 32 && mono[i - 1].p != mono[i].p;
            juce::ignoreUnused (slideNext);
            if (! out.notes.empty() && out.notes.back().t == t) continue;
            out.notes.push_back ({ t, len, mono[i].p - base, slide, std::clamp (monoSwoop[i], -24, 36) });
        }
        // round 63: a pack that names no genre goes by how it plays: on the 1/3 beat with slides at drill tempo is
        // drill; fast (168 BPM and up) with no slide or slide note at all is the Detroit bounce
        if (namedGenre (f.getFullPathName()).isEmpty() && out.notes.size() >= 4)
        {
            int third = 0, slides = 0;
            for (auto& n : out.notes) { if (n.t % 8 == 0 && n.t % 12 != 0) ++third; if (n.slide || n.swoop != 0) ++slides; }
            if (out.bpm >= 135 && out.bpm <= 150 && third * 10 >= (int) out.notes.size() * 3 && slides > 0) out.genre = "Drill";
            else if (out.bpm >= 168 && out.bpm <= 195 && slides == 0) out.genre = "Detroit";
        }
        return out.notes.size() >= 2;
    }

private:
    mutable std::mutex m;
    std::vector<KitPattern> pats;
    bool started = false, loaded = false;
    std::atomic<bool> busy { false }, stop { false };
    std::atomic<bool> again { false };

    std::vector<KitPattern> scan (const juce::StringArray& dirs)
    {
        std::vector<KitPattern> v;
        const auto own = originalsDir();
        for (auto& d : dirs)
        {
            if (juce::File (d) == own || juce::File (d).isAChildOf (own)) continue;   // KNOKKIN ORIGINALS come from the plug-in itself (below)
            juce::File f = longPath (juce::File (d));
            juce::Array<juce::File> files;
            if (f.existsAsFile()) files.add (f);
            else if (f.isDirectory()) files = f.findChildFiles (juce::File::findFiles, true, "*.mid;*.midi");
            const bool picked = f.existsAsFile();   // a file named in the list is always read
            for (auto& x : files)
            {
                if (stop.load()) return v;
                if (! picked && drumOnly (x.getFileNameWithoutExtension())) continue;
                KitPattern p;
                if (readFile (x, p)) v.push_back (std::move (p));
                if (v.size() >= 100000) return v;
            }
        }
        if (! stop.load()) { auto o = embeddedOriginals(); v.insert (v.end(), std::make_move_iterator (o.begin()), std::make_move_iterator (o.end())); }
        return v;
    }

    /// Called with the lock held; never waits. A scan asked for while one runs makes that one read the folders again.
    void startScan (bool fromCache = false)
    {
        stop.store (false);
        if (busy.load()) { again.store (true); return; }
        busy.store (true);
        startDetached ([this, fromCache]
        {
            auto cache = cacheFile();
            if (cache.existsAsFile())
            {
                // what was read before, at once; then the folders again unless it is up to date
                std::vector<KitPattern> p; parseLines (cache.loadFileAsString(), p);
                { std::lock_guard<std::mutex> g (m); if (! p.empty()) { pats = std::move (p); loaded = true; } }
                if (fromCache && loaded) { busy.store (false); return; }
            }
            do
            {
                again.store (false);
                installOriginals();
                auto p = scan (folders());
                if (stop.load()) break;
                auto text = serialize (p);   // written out before taking the lock: the screen never waits for it
                { std::lock_guard<std::mutex> g (m); pats = std::move (p); loaded = true; }
                writeCache (text);
            }
            while (again.load() && ! stop.load());
            busy.store (false);
        });
    }

    /// The summary as text, in one pass (round 64: it was built by appending to one string, which copied the whole
    /// text on every piece - minutes for 39,000 patterns, with the lock held, which could freeze the host).
    static juce::MemoryBlock serialize (const std::vector<KitPattern>& v)
    {
        juce::MemoryOutputStream s (v.size() * 400 + 1024);
        for (auto& p : v)
        {
            s << p.name.replaceCharacter ('|', '/') << "|" << p.genre << "|" << p.type << "|" << juce::String (p.bpm) << "|" << juce::String (p.bars) << "|" << juce::String (p.tonic) << "|" << (p.minor ? "1" : "0") << "|";
            for (auto& n : p.notes) s << juce::String (n.t) << "," << juce::String (n.len) << "," << juce::String (n.iv) << "," << (n.slide ? "1" : "0") << "," << juce::String (n.swoop) << ";";
            s << "\n";
        }
        return s.getMemoryBlock();
    }
    static void writeCache (const juce::MemoryBlock& text)
    {
        settingsDir().createDirectory();
        cacheFile().replaceWithData (text.getData(), text.getSize());
    }

    void loadCache (const juce::File& f) { pats.clear(); parseLines (f.loadFileAsString(), pats); }

    /// KNOKKIN ORIGINALS as the kit reader would read them, written by the generator beside the MIDI files and kept
    /// in the plug-in (round 64: 34,200 patterns are read in a second instead of opening every file).
    static std::vector<KitPattern> embeddedOriginals()
    {
        std::vector<KitPattern> v;
        // originals.txt inside the plug-in's originals.zip (its size is known there, so it is read in one go)
        juce::MemoryInputStream mi (BinaryData::originals_zip, (size_t) BinaryData::originals_zipSize, false);
        juce::ZipFile z (mi);
        int i = z.getIndexOfFileName ("originals.txt");
        if (i < 0) return v;
        std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (i));
        if (in == nullptr) return v;
        juce::MemoryBlock mb; in->readIntoMemoryBlock (mb, (juce::pointer_sized_int) z.getEntry (i)->uncompressedSize);
        parseLines (mb.toString(), v);
        return v;
    }

    static void parseLines (const juce::String& text, std::vector<KitPattern>& pats)
    {
        for (auto& line : juce::StringArray::fromLines (text))
        {
            auto c = juce::StringArray::fromTokens (line, "|", "");
            if (c.size() < 8) continue;
            KitPattern p; p.name = c[0]; p.genre = c[1]; p.type = c[2]; p.bpm = c[3].getDoubleValue(); p.bars = std::max (1, c[4].getIntValue());
            p.tonic = c[5].getIntValue(); p.minor = c[6] == "1";
            for (auto& n : juce::StringArray::fromTokens (c[7], ";", ""))
            {
                auto q = juce::StringArray::fromTokens (n, ",", "");
                if (q.size() >= 4) p.notes.push_back ({ q[0].getIntValue(), q[1].getIntValue(), q[2].getIntValue(), q[3] == "1", q.size() >= 5 ? q[4].getIntValue() : 0 });
            }
            if (p.notes.size() >= 2) pats.push_back (std::move (p));
        }
    }
};
} // namespace knokk
