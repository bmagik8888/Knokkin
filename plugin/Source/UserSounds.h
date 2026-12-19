#pragma once
// YOUR SOUNDS: the person's own 808s, basses, donks, subs and Reese basses. Files or whole folders are copied into
// Documents/KNOKKIN/Sounds/<pack>/, one pack per folder, with the pack's type (808, BASS, DONK, SUB, REESE) and an
// optional artwork picture kept in library.txt there. Each sound is read into memory at the bank's rate, and its
// pitch is found (the strongest repeat between 25 and 400 Hz) so it plays the line's notes in tune; when no clear
// pitch is found it plays as if it were a C. Read in the background when the plug-in opens; never freed while the
// DLL unloads.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_graphics/juce_graphics.h>
#include <thread>
#include <mutex>
#include <functional>
#include <map>
#include <deque>
#include <set>
#include "Dsp.h"
#include "Background.h"

namespace knokk
{
/// linked: a folder of the person's own (knokkin-sound-folders.txt) read where it is, each sound loaded when first
/// chosen (round 58: 1,500 drum-kit 808s and basses are too many to copy or hold in memory)
/// display: the name KNOKKIN shows (round 63: a KNOKKIN name of its own, never the pack's or producer's; `name` stays
/// the key its settings are kept under)
struct UserPack { juce::String name, type; juce::File folder, artwork; int first = 0, count = 0; bool linked = false; juce::String display; };

/// KNOKKIN's own names for the person's sounds (round 63), the same in the desktop app (Sounds.cs SoundNames): each
/// pack gets a word picked by its folder (FNV-1a of the lower-case path), and its sounds that word, the type and a
/// number: "Obsidian 808s" holds "Obsidian 808 01", "Obsidian 808 02"...
struct SoundNames
{
    static const juce::StringArray& words()
    {
        static const juce::StringArray w { "Obsidian", "Thunder", "Velvet", "Granite", "Midnight", "Crimson", "Shadow", "Titan", "Cobalt", "Ember", "Onyx", "Phantom",
            "Vortex", "Basalt", "Inferno", "Glacier", "Monsoon", "Tremor", "Eclipse", "Rumble", "Nova", "Venom", "Quake", "Static", "Haze", "Iron", "Smoke", "Steel",
            "Storm", "Blaze", "Frost", "Magma", "Raven", "Cyclone", "Bedrock", "Avalanche", "Eruption", "Gravity", "Hollow", "Kingpin", "Lowrider", "Marble", "Nebula",
            "Outlaw", "Pressure", "Rogue", "Sable", "Torque", "Undertow", "Viper", "Warlord", "Zenith", "Atlas", "Bandit", "Canyon", "Dynamo", "Echo", "Falcon",
            "Ghost", "Harbor", "Jaguar", "Legend", "Mirage", "Reign" };
        return w;
    }
    static uint32_t fnv (const juce::String& s)
    {
        uint32_t h = 2166136261u;
        for (auto c : s.toLowerCase().replaceCharacter ('/', '\\').toStdString()) { h ^= (uint8_t) c; h *= 16777619u; }
        return h;
    }
    static juce::String plural (const juce::String& t) { return t == "BASS" ? "Bass" : t == "SUB" ? "Subs" : t == "DONK" ? "Donks" : t == "REESE" ? "Reese" : "808s"; }
    static juce::String single (const juce::String& t) { return t == "BASS" ? "Bass" : t == "SUB" ? "Sub" : t == "DONK" ? "Donk" : t == "REESE" ? "Reese" : "808"; }
    static juce::String roman (int k) { static const char* r[] = { "", "", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X" }; return k < 11 ? juce::String (r[k]) : juce::String (k); }
};

class UserSounds
{
public:
    static UserSounds& get() { static UserSounds* u = new UserSounds(); return *u; }
    static constexpr int kBase = kUserSound;   // an engine sound index at or above this is one of these
    static juce::File root() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("KNOKKIN").getChildFile ("Sounds"); }
    static const juce::StringArray& types() { static const juce::StringArray t { "808", "BASS", "DONK", "SUB", "REESE" }; return t; }

    std::shared_ptr<const std::vector<Sound>> sounds() const { std::lock_guard<std::mutex> g (m); return list; }
    std::vector<UserPack> packs() const { std::lock_guard<std::mutex> g (m); return packList; }
    int count() const { std::lock_guard<std::mutex> g (m); return list ? (int) list->size() : 0; }
    bool loading() const { return busy.load(); }
    int packOf (int sound) const { std::lock_guard<std::mutex> g (m); for (int i = 0; i < (int) packList.size(); ++i) if (sound >= packList[(size_t) i].first && sound < packList[(size_t) i].first + packList[(size_t) i].count) return i; return -1; }

    void ensureLoaded() { std::lock_guard<std::mutex> g (m); if (started && (busy.load() || (list && ! list->empty()))) return; started = true; startLoad(); }
    /// Asked to stop, waited for a moment only (round 63: never long enough to freeze the host).
    void shutdown() { stop.store (true); waitIdle (busy, 1500); }

    /// Copy audio files into a pack (a new one named after their folder, or `packName`), then read the library again.
    /// Runs in the background; takeMessage() says how it went.
    void addFiles (juce::Array<juce::File> files, juce::String packName, juce::String type)
    {
        background ([files, packName, type]
        {
            auto name = packName.isNotEmpty() ? packName : files.isEmpty() ? juce::String ("My Sounds") : files[0].getParentDirectory().getFileName();
            return copyIn (files, name, type, {});
        });
    }

    /// A whole folder (and its sub-folders) becomes one pack; a picture in it (cover, artwork, folder, or the first
    /// image) becomes the pack's artwork.
    void addFolder (juce::File folder, juce::String type)
    {
        background ([folder, type]
        {
            auto files = folder.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            if (files.isEmpty()) return juce::String ("No sounds in ") + folder.getFileName();
            auto pics = folder.findChildFiles (juce::File::findFiles, true, "*.png;*.jpg;*.jpeg");
            juce::File pick;
            for (auto& p : pics) { auto n = p.getFileNameWithoutExtension().toLowerCase(); if (n.contains ("cover") || n.contains ("art") || n.contains ("folder")) { pick = p; break; } }
            if (pick == juce::File() && ! pics.isEmpty()) pick = pics[0];
            return copyIn (files, folder.getFileName(), type, pick);
        });
    }

    juce::String takeMessage() { std::lock_guard<std::mutex> g (m); auto s = message; message = {}; return s; }

    void setArtwork (const juce::String& pack, const juce::File& image)
    {
        auto dir = root().getChildFile (pack);
        for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "artwork.*")) old.deleteFile();
        auto to = dir.getChildFile ("artwork" + image.getFileExtension().toLowerCase());
        image.copyFileTo (to);
        { std::lock_guard<std::mutex> g (m); for (auto& p : packList) if (p.name == pack) p.artwork = to; art.erase (pack); }
    }

    void setPackType (const juce::String& pack, const juce::String& type)
    {
        auto meta = readMeta(); meta.set (pack, type); writeMeta (meta);
        std::lock_guard<std::mutex> g (m);
        for (auto& p : packList) if (p.name == pack) p.type = type;
        if (list) { auto copy = std::make_shared<std::vector<Sound>> (*list); for (auto& p : packList) if (p.name == pack) for (int i = p.first; i < p.first + p.count; ++i) { (*copy)[(size_t) i].category = type.toStdString(); (*copy)[(size_t) i].play = type == "DONK" || type == "REESE" ? 12 : 0; } list = copy; }
        ++version;
    }

    /// The linked folders (and single files), one a line, shared with the desktop app.
    static juce::File linksFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("EightFoldAudio").getChildFile ("knokkin-sound-folders.txt"); }
    static juce::StringArray links() { juce::StringArray a; a.addLines (linksFile().loadFileAsString()); a.trim(); a.removeEmptyStrings(); a.removeDuplicates (true); return a; }

    /// Link a folder where it is (nothing copied): its sounds are read when they're first chosen.
    void linkFolder (juce::File folder)
    {
        background ([folder]
        {
            auto a = links(); if (! a.contains (folder.getFullPathName())) a.add (folder.getFullPathName());
            linksFile().getParentDirectory().createDirectory(); linksFile().replaceWithText (a.joinIntoString ("\n"));
            return "Linked " + folder.getFileName() + " to YOUR SOUNDS (read where it is)";
        });
    }

    /// A linked sound's audio, read now if it hasn't been (call it on the message thread when a sound is chosen).
    void ensureData (int i)
    {
        std::string path;
        {
            std::lock_guard<std::mutex> g (m);
            if (! list || i < 0 || i >= (int) list->size()) return;
            const auto& s = (*list)[(size_t) i];
            if (! s.data.empty() || s.path.empty()) return;
            path = s.path;
        }
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        Sound got;
        std::string cat;
        { std::lock_guard<std::mutex> g (m); cat = (*list)[(size_t) i].category; }
        if (! read (fm, juce::File (juce::String (path)), juce::String (cat), got)) return;
        std::lock_guard<std::mutex> g (m);
        if (! list || i >= (int) list->size() || (*list)[(size_t) i].path != path) return;
        auto copy = std::make_shared<std::vector<Sound>> (*list);
        auto& s = (*copy)[(size_t) i];
        s.data = std::move (got.data); s.root = got.root;
        list = copy;
        ++version;
    }

    /// Only the copies kept in Documents/KNOKKIN/Sounds go; the person's own files stay where they were. A linked pack
    /// is only taken off the list of links: nothing of the person's is deleted.
    void removePack (const juce::String& pack)
    {
        juce::File linkedFolder;
        { std::lock_guard<std::mutex> g (m); for (auto& p : packList) if (p.name == pack && p.linked) linkedFolder = p.folder; }
        if (linkedFolder != juce::File())
        {
            background ([pack, linkedFolder]
            {
                auto a = links(); a.removeString (linkedFolder.getFullPathName());
                linksFile().replaceWithText (a.joinIntoString ("\n"));
                return juce::String ("Unlinked the pack (your files stay where they are)");
            });
            return;
        }
        background ([pack]
        {
            root().getChildFile (pack).deleteRecursively();
            auto meta = readMeta(); meta.remove (juce::StringRef (pack)); writeMeta (meta);
            return juce::String ("Removed the pack from YOUR SOUNDS");
        });
    }

    /// The pack's artwork, read once and kept.
    juce::Image artwork (const juce::String& pack)
    {
        std::lock_guard<std::mutex> g (m);
        if (auto it = art.find (pack); it != art.end()) return it->second;
        juce::Image img;
        for (auto& p : packList) if (p.name == pack && p.artwork.existsAsFile()) img = juce::ImageFileFormat::loadFrom (p.artwork);
        if (img.isValid() && (img.getWidth() > 512 || img.getHeight() > 512)) img = img.rescaled (512, 512 * img.getHeight() / img.getWidth(), juce::Graphics::highResamplingQuality);
        art[pack] = img;
        return img;
    }

    void reloadNow() { auto r = loadAll(); { std::lock_guard<std::mutex> g (m); list = r.first; packList = r.second; art.clear(); } ++version; }

    static juce::String guessType (const juce::String& s)
    {
        auto t = s.toLowerCase();
        if (t.contains ("reese")) return "REESE";
        if (t.contains ("donk")) return "DONK";
        if (t.contains ("sub")) return "SUB";
        if (t.contains ("808")) return "808";
        if (t.contains ("bass")) return "BASS";
        return "808";
    }

private:
    mutable std::mutex m;
    std::shared_ptr<const std::vector<Sound>> list = std::make_shared<std::vector<Sound>>();
    std::vector<UserPack> packList;
    std::map<juce::String, juce::Image> art;
    bool started = false;
    std::atomic<bool> busy { false }, stop { false };
public:
    std::atomic<int> version { 0 };   // goes up whenever the list changes
private:
    std::mutex qm;                                    // the jobs waiting, and whether a thread works through them
    std::deque<std::function<juce::String()>> jobs;
    bool working = false;

    static juce::String exts() { return "wav;aif;aiff;flac;mp3;ogg"; }
    static juce::File metaFile() { return root().getChildFile ("library.txt"); }
    static juce::StringPairArray readMeta()
    {
        juce::StringPairArray a;
        for (auto& l : juce::StringArray::fromLines (metaFile().loadFileAsString())) { auto p = juce::StringArray::fromTokens (l, "|", ""); if (p.size() >= 2) a.set (p[0], p[1]); }
        return a;
    }
    static void writeMeta (const juce::StringPairArray& a)
    {
        juce::String s; for (auto& k : a.getAllKeys()) s << k << "|" << a[k] << "\n";
        root().createDirectory(); metaFile().replaceWithText (s);
    }

    juce::String message;
    void startLoad() { background ([] { return juce::String(); }); }

    /// Jobs wait in a queue and one thread works through them, reading the library again after each: the screen never
    /// waits for files to be copied or read, nor for an earlier job to end (round 63).
    void background (std::function<juce::String()> job)
    {
        {
            std::lock_guard<std::mutex> g (qm);
            jobs.push_back (std::move (job));
            stop.store (false);
            if (working) return;
            working = true; busy.store (true);
        }
        startDetached ([this]
        {
            for (;;)
            {
                std::function<juce::String()> next;
                {
                    std::lock_guard<std::mutex> g (qm);
                    if (jobs.empty() || stop.load()) { jobs.clear(); working = false; busy.store (false); return; }
                    next = std::move (jobs.front()); jobs.pop_front();
                }
                auto msg = next();
                auto r = loadAll();
                if (! stop.load()) { std::lock_guard<std::mutex> g (m); list = r.first; packList = r.second; art.clear(); if (msg.isNotEmpty()) message = msg; }
                ++version;
            }
        });
    }

    static juce::String copyIn (const juce::Array<juce::File>& files, const juce::String& packName, juce::String type, const juce::File& artwork)
    {
        auto dir = root().getChildFile (juce::File::createLegalFileName (packName)); dir.createDirectory();
        int copied = 0;
        for (auto& f : files)
        {
            if (! f.hasFileExtension (exts())) continue;
            auto to = dir.getChildFile (f.getFileName());
            if (to.existsAsFile() || f.copyFileTo (to)) ++copied;
            if (copied >= 1000) break;
        }
        if (type.isEmpty()) type = guessType (packName + " " + (files.isEmpty() ? juce::String() : files[0].getFileName()));
        auto meta = readMeta(); meta.set (dir.getFileName(), type); writeMeta (meta);
        if (artwork.existsAsFile())
        {
            for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "artwork.*")) old.deleteFile();
            artwork.copyFileTo (dir.getChildFile ("artwork" + artwork.getFileExtension().toLowerCase()));
        }
        return "Added " + juce::String (copied) + " sound" + (copied == 1 ? "" : "s") + " to YOUR SOUNDS as " + type + ": " + dir.getFileName();
    }

    std::pair<std::shared_ptr<const std::vector<Sound>>, std::vector<UserPack>> loadAll()
    {
        auto v = std::make_shared<std::vector<Sound>>(); std::vector<UserPack> packsOut;
        auto meta = readMeta();
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        auto dirs = root().findChildFiles (juce::File::findDirectories, false);
        dirs.sort();
        for (auto& d : dirs)
        {
            UserPack p; p.name = d.getFileName(); p.folder = d; p.type = meta[p.name].isNotEmpty() ? meta[p.name] : guessType (p.name); p.first = (int) v->size();
            auto arts = d.findChildFiles (juce::File::findFiles, false, "artwork.*"); if (! arts.isEmpty()) p.artwork = arts[0];
            auto files = d.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            files.sort();
            for (auto& f : files)
            {
                if (stop.load()) break;
                Sound s; if (read (fm, f, p.type, s)) v->push_back (std::move (s));
            }
            p.count = (int) v->size() - p.first;
            if (p.count > 0) packsOut.push_back (p);
        }
        // the linked folders: listed now, read when chosen
        for (auto& line : links())
        {
            if (stop.load()) break;
            juce::File src (line);
            juce::Array<juce::File> files;
            if (src.existsAsFile()) files.add (src);
            else if (src.isDirectory())
            {
                files = src.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
                // a whole drum kit (not an 808 or bass folder): only its 808s, basses and subs
                auto fn = src.getFileName().toLowerCase();
                if (! (fn.contains ("808") || fn.contains ("bass") || fn.contains ("sub") || fn.contains ("reese")))
                    for (int k = files.size(); --k >= 0;)
                    { auto n = files[k].getFileName().toLowerCase(); if (! (n.contains ("808") || n.contains ("bass") || n.contains ("sub") || n.contains ("reese"))) files.remove (k); }
            }
            if (files.isEmpty()) continue;
            files.sort();
            if (files.size() > 400) files.removeRange (400, files.size() - 400);
            auto dir = src.existsAsFile() ? src.getParentDirectory() : src;
            UserPack p; p.linked = true; p.folder = src;
            p.name = juce::File::createLegalFileName (dir.getParentDirectory().getFileName().trimCharactersAtStart ("!@#$ ").trim() + " - " + dir.getFileName());
            for (auto& q : packsOut) if (q.name == p.name) p.name << " 2";
            p.type = meta[p.name].isNotEmpty() ? meta[p.name] : guessType (dir.getFileName() + " " + files[0].getFileName());
            auto arts = root().getChildFile (p.name).findChildFiles (juce::File::findFiles, false, "artwork.*"); if (! arts.isEmpty()) p.artwork = arts[0];
            p.first = (int) v->size();
            for (auto& f : files)
            {
                Sound s; s.name = f.getFileNameWithoutExtension().toStdString(); s.category = p.type.toStdString(); s.path = f.getFullPathName().toStdString();
                s.play = p.type == "DONK" || p.type == "REESE" ? 12 : 0; s.root = p.type == "808" || p.type == "SUB" ? 24 : 36;
                v->push_back (std::move (s));
            }
            p.count = (int) v->size() - p.first;
            packsOut.push_back (p);
        }
        // KNOKKIN's own names for every pack and its sounds (round 63): the producer's and pack's names stay hidden
        std::set<juce::String> used;
        for (auto& p : packsOut)
        {
            auto h = SoundNames::fnv (p.folder.getFullPathName());
            juce::String w = SoundNames::words()[(int) (h % (uint32_t) SoundNames::words().size())], disp = w;
            for (int k = 2; used.count (disp) > 0; ++k) disp = w + " " + SoundNames::roman (k);
            used.insert (disp);
            p.display = disp + " " + SoundNames::plural (p.type);
            for (int i = 0; i < p.count; ++i)
                (*v)[(size_t) (p.first + i)].name = (disp + " " + SoundNames::single (p.type) + " " + juce::String (i + 1).paddedLeft ('0', 2)).toStdString();
        }
        return { v, packsOut };
    }

    static bool read (juce::AudioFormatManager& fm, const juce::File& f, const juce::String& type, Sound& out)
    {
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->lengthInSamples <= 0) return false;
        int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 12));
        juce::AudioBuffer<float> b ((int) r->numChannels, len); r->read (&b, 0, len, 0, true, true);
        std::vector<float> mono ((size_t) len);
        for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < len; ++i) mono[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
        // to the bank's rate (linear: these are low sounds)
        double ratio = r->sampleRate / kBankRate; int n = (int) (len / ratio);
        std::vector<float> d ((size_t) std::max (1, n));
        for (int i = 0; i < n; ++i) { double sp = i * ratio; int k = (int) sp; double fr = sp - k; d[(size_t) i] = (float) (mono[(size_t) std::min (k, len - 1)] * (1 - fr) + mono[(size_t) std::min (k + 1, len - 1)] * fr); }
        float peak = 0; for (float x : d) peak = std::max (peak, std::abs (x));
        if (peak < 1e-4f) return false;
        for (auto& x : d) x *= .8f / peak;
        out.name = f.getFileNameWithoutExtension().toStdString(); out.category = type.toStdString(); out.data = std::move (d);
        out.play = type == "DONK" || type == "REESE" ? 12 : 0;
        double hz = pitch (out.data);
        out.root = hz > 0 ? 69 + 12 * std::log2 (hz / 440.0) : (type == "808" || type == "SUB" ? 24 : 36);
        return true;
    }

    /// The strongest repeat (autocorrelation) between 25 and 400 Hz, measured after the attack and the pitch drop
    /// (from 80 ms), refined between samples, and put on the nearest note when it is within a third of a semitone of it
    /// (808s are tuned to a note; a sound tuned in between keeps its own pitch).
    static double pitch (const std::vector<float>& d)
    {
        const int sr = kBankRate, lo = sr / 400, hi = sr / 25;
        int a = (int) (sr * .08), n = std::min ((int) d.size() - a, (int) (sr * .45));
        if (n < hi * 3) { a = (int) (sr * .03); n = std::min ((int) d.size() - a, (int) (sr * .45)); }
        int len = n - hi;
        if (len < hi) return 0;
        double e0 = 0; for (int i = 0; i < len; ++i) e0 += d[(size_t) (a + i)] * d[(size_t) (a + i)];
        std::vector<double> c ((size_t) hi + 2, 0.0);
        for (int lag = lo; lag <= hi + 1 && a + len + lag <= (int) d.size(); ++lag)
        {
            double s = 0, e1 = 0;
            for (int i = 0; i < len; ++i) { s += d[(size_t) (a + i)] * d[(size_t) (a + i + lag)]; e1 += d[(size_t) (a + i + lag)] * d[(size_t) (a + i + lag)]; }
            c[(size_t) lag] = s / std::sqrt (e0 * e1 + 1e-12);
        }
        // the first strong peak (so an octave below isn't taken for the note)
        double top = 0; for (int lag = lo; lag <= hi; ++lag) top = std::max (top, c[(size_t) lag]);
        if (top < .6) return 0;
        int best = 0;
        for (int lag = lo + 1; lag < hi; ++lag)
            if (c[(size_t) lag] >= c[(size_t) lag - 1] && c[(size_t) lag] >= c[(size_t) lag + 1] && c[(size_t) lag] > top * .9) { best = lag; break; }
        if (best == 0) return 0;
        double y0 = c[(size_t) best - 1], y1 = c[(size_t) best], y2 = c[(size_t) best + 1], den = y0 - 2 * y1 + y2;
        double lag = best + (std::abs (den) > 1e-9 ? .5 * (y0 - y2) / den : 0);
        double note = 69 + 12 * std::log2 ((double) sr / lag / 440.0), near = std::round (note);
        return 440 * std::pow (2, ((std::abs (note - near) < .34 ? near : note) - 69) / 12);
    }
};
} // namespace knokk
