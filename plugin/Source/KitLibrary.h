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

namespace knokk
{
struct KitNote { int t = 0, len = 6, iv = 0; bool slide = false; int swoop = 0; };
struct KitPattern { juce::String name, genre, type; double bpm = 140; int bars = 1, tonic = 0; bool minor = true; std::vector<KitNote> notes; };

class KitLibrary
{
public:
    // never destroyed while the DLL unloads (a reading thread can't be waited for there); shutdown() stops it when
    // the last KNOKKIN closes
    static KitLibrary& get() { static KitLibrary* k = new KitLibrary(); return *k; }
    void shutdown()
    {
        stop.store (true);
        if (worker && worker->joinable()) worker->join();
        worker.reset();
        stop.store (false);
        std::lock_guard<std::mutex> g (m);
        if (! loaded) started = false;   // read again next time
    }

    static juce::File settingsDir() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("EightFoldAudio"); }
    static juce::File foldersFile() { return settingsDir().getChildFile ("knokkin-midi-folders.txt"); }
    static juce::File cacheFile() { return settingsDir().getChildFile ("knokkin-kits-v3.txt"); }   // v3: slide notes both ways, kick rhythms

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

    /// Load the summary (or read the folders the first time) without blocking the caller.
    void ensureLoaded()
    {
        std::lock_guard<std::mutex> g (m);
        if (started) return;
        started = true;
        auto cache = cacheFile();
        if (cache.existsAsFile() && cache.getLastModificationTime() >= foldersFile().getLastModificationTime()) { loadCache (cache); loaded = true; return; }
        startScan();
    }

    void rescan() { std::lock_guard<std::mutex> g (m); started = true; loaded = false; startScan(); }
    void scanNow() { auto p = scan (folders()); std::lock_guard<std::mutex> g (m); pats = std::move (p); loaded = true; started = true; saveCache(); }

    bool ready() const { std::lock_guard<std::mutex> g (m); return loaded; }
    bool scanning() const { return busy.load(); }
    int count() const { std::lock_guard<std::mutex> g (m); return (int) pats.size(); }
    KitPattern at (int i) const { std::lock_guard<std::mutex> g (m); return i >= 0 && i < (int) pats.size() ? pats[(size_t) i] : KitPattern {}; }

    /// The genre's family, so a Phonk or Plugg beat can use trap 808s when there are none of its own.
    static juce::String family (const juce::String& g)
    {
        if (g == "Baton Rouge") return "Baton Rouge";   // its own sound (round 53): trap kits would not be it
        if (g == "Detroit") return "Detroit";           // its own bounce (round 54)
        if (g == "Trap" || g == "Rage" || g == "Plugg" || g == "Phonk" || g == "Jersey Club") return "Trap";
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
        {
            auto file = juce::File (path).getFileNameWithoutExtension().toLowerCase();
            auto& l = labels();
            for (int i = 0; i < l.size(); ++i) if (file.contains (l.getAllKeys()[i])) return l.getAllValues()[i];
        }
        auto p = path.toLowerCase().replace ("/", "\\");
        auto has = [&] (const char* w) { return p.contains (w); };
        if (has ("drill") || has ("cactus") || has ("\\uk") || (has ("jaystacksbeats") && has ("bonus"))) return "Drill";   // the vault's bonus: UK and NY drill songs
        if (has ("baton rouge")) return "Baton Rouge";
        if (has ("new jazz")) return "Plugg";
        if (has ("midilatino")) return "Latin";
        if (has ("memphis")) return "Phonk";
        if (has ("rage") || has ("whole lotta red")) return "Rage";
        if (has ("west coast")) return "West Coast";
        if (has ("r&b") || has ("rnb")) return "R&B";
        if (has ("lo-fi") || has ("lofi")) return "Lo-Fi";
        if (has ("\\latin") || has ("reggaeton")) return "Latin";
        if (has ("\\pop\\")) return "Pop";
        if (has ("jersey")) return "Jersey Club";
        if (has ("phonk")) return "Phonk";
        if (has ("plugg")) return "Plugg";
        if (has ("detroit")) return "Detroit";
        if (has ("boom bap")) return "Boom Bap";
        if (has ("hip hop") || has ("hiphop")) return "Hip Hop";
        if (has ("trap") || has ("atlanta") || has ("dark & aggressive") || has ("sad & emo") || has ("new wave")) return "Trap";
        if (bpm < 100 && bpm >= 70) return type == "BASS" ? "R&B" : "Hip Hop";
        if (bpm < 70) return "R&B";
        return "Trap";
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
        return out.notes.size() >= 2;
    }

private:
    mutable std::mutex m;
    std::vector<KitPattern> pats;
    bool started = false, loaded = false;
    std::atomic<bool> busy { false }, stop { false };
    std::unique_ptr<std::thread> worker;

    ~KitLibrary() { if (worker && worker->joinable()) worker->join(); }

    std::vector<KitPattern> scan (const juce::StringArray& dirs)
    {
        std::vector<KitPattern> v;
        for (auto& d : dirs)
        {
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
                if (v.size() >= 20000) return v;
            }
        }
        return v;
    }

    void startScan()   // called with the lock held
    {
        if (busy.load()) return;
        if (worker && worker->joinable()) worker->join();
        busy.store (true);
        auto dirs = folders();
        worker = std::make_unique<std::thread> ([this, dirs]
        {
            auto p = scan (dirs);
            if (! stop.load()) { std::lock_guard<std::mutex> g (m); pats = std::move (p); loaded = true; saveCache(); }
            busy.store (false);
        });
    }

    void saveCache() const   // with the lock held
    {
        juce::String s;
        for (auto& p : pats)
        {
            s << p.name.replaceCharacter ('|', '/') << "|" << p.genre << "|" << p.type << "|" << p.bpm << "|" << p.bars << "|" << p.tonic << "|" << (p.minor ? 1 : 0) << "|";
            for (auto& n : p.notes) s << n.t << "," << n.len << "," << n.iv << "," << (n.slide ? 1 : 0) << "," << n.swoop << ";";
            s << "\n";
        }
        settingsDir().createDirectory();
        cacheFile().replaceWithText (s);
    }

    void loadCache (const juce::File& f)
    {
        pats.clear();
        for (auto& line : juce::StringArray::fromLines (f.loadFileAsString()))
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
