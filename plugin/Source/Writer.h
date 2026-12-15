#pragma once
// The KNOKK line writer, carried over from the desktop app (Gen.cs: Rng, Templates, Stock, Write, Relink, Midi).
// A line lives on a 96-ticks-per-bar grid (24 per beat), like the original Bayse's writer.
#include <vector>
#include <map>
#include <set>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <functional>
#include <string>
#include "GenreData.h"

namespace knokk
{
constexpr int TPB = 96, BEAT = 24, LOW = 22, HIGH = 40;

struct Chord { int pc = 0; bool minor = true; int at = 0; };

struct Loop { double bpm = 140; int bars = 8; int keyPc = 5; bool keyMinor = true; std::vector<Chord> chords; };

/// flags: 1 slides in, 2 released early (holds is its length), 4 muted (kept, but not played or exported)
/// swoops: the drill slide note (FL Studio's slide notes, as Jay Cactus writes drill 808s), semitones from the note.
/// A short slide note starts with the note; the 808 starts on its note and glides to the slide note's pitch by the
/// slide note's end, and stays there until the note ends (round 49; round 48 had it gliding the other way). 0 = none.
/// pans: the piano roll's PAN lane, -64 (left) .. 63 (right), 0 centre.
struct Line
{
    int ticks = 0;
    std::vector<uint8_t> notes, flags, holds, vels;   // vels 0 = the default 100
    std::vector<int8_t> swoops, pans;
    explicit Line (int t = 0) : ticks (t), notes ((size_t) t), flags ((size_t) t), holds ((size_t) t), vels ((size_t) t), swoops ((size_t) t), pans ((size_t) t) {}
    int pan (int t) const { return t >= 0 && t < (int) pans.size() ? pans[(size_t) t] : 0; }
    bool empty() const { for (auto n : notes) if (n) return false; return true; }
    int vel (int t) const { int v = t >= 0 && t < (int) vels.size() ? vels[(size_t) t] : 0; return v > 0 ? v : 100; }
    int swoop (int t) const { return t >= 0 && t < (int) swoops.size() && notes[(size_t) t] != 0 ? swoops[(size_t) t] : 0; }
    bool muted (int t) const { return (flags[(size_t) t] & 4) != 0; }
    void copyTick (const Line& o, int to, int from)
    {
        notes[(size_t) to] = o.notes[(size_t) from]; flags[(size_t) to] = o.flags[(size_t) from]; holds[(size_t) to] = o.holds[(size_t) from];
        vels[(size_t) to] = from < (int) o.vels.size() ? o.vels[(size_t) from] : 0;
        swoops[(size_t) to] = from < (int) o.swoops.size() ? o.swoops[(size_t) from] : 0;
        pans[(size_t) to] = from < (int) o.pans.size() ? o.pans[(size_t) from] : 0;
    }
};

/// How long a slide note lasts, in beats: FL's "1/3 step" (1/12 of a beat), the length his are drawn with.
constexpr double kSwoopBeats = 1.0 / 12;

/// MIDI out (dragged, saved, sent to the DAW and read back in) sits 3 octaves above the 808 register the line is
/// written in: the line's C1 (24) is MIDI 60, FL Studio's C5, where 808 samples and FL's own piano roll start, so a
/// dragged pattern lands on key in the octave the person's own drill MIDI uses (Jay Cactus's 808s sit at 49-66).
constexpr int kMidiShift = 36;

/// A rhythm to write over instead of the genre's templates: hits (ticks from the start of a cycle) and how long a
/// cycle is (whole bars). From the person's own MIDI kits for the genre, or from the kick of a captured beat.
/// From a kit, also each hit's note: its interval from the kit's home note, its length and its slide note, so COMPLEX
/// and CREATIVE move, ring and slide the way that genre's real patterns do (round 52).
struct Rhythm
{
    std::vector<int> hits; int ticks = 0; std::vector<int> lens; bool fromBeat = false;
    std::vector<int> ivs, swoops;
    int at (int t) const { if (ticks <= 0) return -1; int pos = t % ticks; for (size_t i = 0; i < hits.size(); ++i) if (hits[i] == pos) return (int) i; return -1; }
};

/// mulberry32, exactly as Gen.Rng
struct Rng
{
    uint32_t a;
    explicit Rng (uint32_t seed) : a (seed) {}
    double next()
    {
        a += 0x6D2B79F5u;
        uint32_t t = (a ^ (a >> 15)) * (1u | a);
        t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
};

struct Template { int role, kind; std::vector<int> hits; double weight = 1; };

inline const std::vector<Template>& templates()
{
    static const std::vector<Template> t = {
        {1,0,{0}}, {1,0,{0,36}}, {1,1,{0,36,72}}, {1,1,{0,24,60}}, {1,1,{0,12,48,72}},
        {1,1,{0,36,48,84}}, {1,1,{0,18,36,66,84}}, {1,1,{0,36,54,72,84}}, {1,1,{0,12,36,60,72,84}},
        {1,1,{0,12,24,48,60,72,84}}, {1,1,{0,12,24,36,48,60,72,84}},
        {2,0,{12,48}}, {2,1,{24,60,84}}, {2,0,{36,72}}, {2,0,{0,48}}, {2,0,{48,84}}, {2,0,{24}},
        {2,1,{12,36,72,84}}, {2,1,{24,48,66,84}}, {2,1,{6,36,60,72,90}}, {2,1,{0,24,36,60,72,84}},
        {2,1,{12,24,36,48,60,72,84}},
        {4,1,{0,36,72,84}}, {4,1,{0,24,48,72,84,90}}, {4,1,{12,36,60,72,78,84,90}}, {4,0,{0,48,72}},
        {4,1,{0,18,36,48,66,84}},
        {4,3,{0,36,72,76,80,84,88,92}}, {4,3,{0,24,48,54,60,66,72,84}}, {4,3,{0,36,64,68,72,76,80,84}},
        {4,3,{0,12,36,48,52,56,60,64,68,72,84}}, {2,3,{24,48,51,54,57,60,72}}, {1,3,{0,36,72,75,78,81,84}},
        {1,3,{0,36,40,44,48,72,84}},
    };
    return t;
}


/// Each genre's own bass style (round 37): one-bar rhythms from sparse to dense, how the notes move (0 roots,
/// 1 root and fifth, 2 octave jumps, 3 walking, 4 root/octave/fifth funk), whether the 808 rolls, how much it slides,
/// and how long each note is held (0 = until the next one, else ticks: a house bass is short, a trap 808 rings).
struct Style { std::vector<std::vector<int>> pats; int pitch = 0; bool rolls = false; double slide = 1; int gate = 0; const char* name = ""; };

inline const Style* styleFor (int genre)
{
    static const Style trap   { { {0}, {0,36}, {0,36,72}, {0,24,36,72}, {0,30,60}, {0,36,42,72,90}, {0,30,36,66,84}, {0,36,54,72}, {0,6,36,48,72,78},
                                  {0,18,36,66,84}, {0,18,36,60,72,90}, {0,12,36,54,72,84} }, 0, true, 1, 0, "trap" };
    // drill (round 48, from the person's Jay Cactus and drill 808 MIDI): an 8th-note grid, a long note on the one,
    // the movement late in the bar (beats 2 to 4: 48, 60, 72, 84), the odd 16th push (66, 90)
    static const Style drill  { { {0}, {0,72}, {0,60,84}, {0,48,72,84}, {0,36,60,72,84}, {0,48,60,72,84}, {0,36,48,60,72,84}, {0,36,48,60,66,72,84},
                                  {0,24,48,60,72,84,90}, {0,12,36,48,60,72,84} }, 0, false, 1.4, 0, "drill" };
    // Baton Rouge (round 53, the NBA YoungBoy / Fredo Bang sound, from what defines it; we can't listen to their songs
    // here): a bouncy, syncopated 808 with dotted-8th pushes (18, 30, 66) and quick 16th doubles, long notes that glide
    // into each other, walking the minor scale down under the sample (pitch mode 6), octave dips at phrase ends
    static const Style baton  { { {0,36}, {0,30,48}, {0,18,36,66}, {0,30,36,66,84}, {0,18,42,60,78}, {0,18,30,48,66,84}, {0,12,36,54,72,90},
                                  {0,18,36,48,66,78,90} }, 6, false, 1.9, 0, "baton rouge" };
    static const Style boombap{ { {0}, {0,60}, {0,36,60}, {0,42,60,90}, {0,18,60,78}, {0,30,48,78}, {0,24,36,60,84}, {0,18,36,48,66,84} }, 0, false, .8, 0, "boom bap" };
    static const Style westc  { { {0,60}, {0,36,60}, {0,42,60,84}, {0,30,48,78}, {0,18,48,66,84}, {0,24,42,60,84} }, 4, false, 1.8, 0, "g-funk" };
    static const Style rnb    { { {0}, {0,60}, {0,36,60}, {0,42,72}, {0,30,48,78}, {0,30,60,78} }, 0, false, 1.4, 0, "r&b" };
    static const Style house  { { {12,36,60,84}, {6,30,54,78}, {12,36,60,78,84}, {12,30,36,60,84}, {12,24,36,60,72,84}, {12,36,42,60,84,90}, {6,12,36,60,66,84} }, 2, false, .3, 9, "house" };
    static const Style trance { { {12,36,60,84}, {12,18,36,42,60,66,84,90}, {6,12,18,30,36,42,54,60,66,78,84,90} }, 0, false, 0, 5, "rolling" };
    static const Style techno { { {12,36,60,84}, {0,12,24,36,48,60,72,84}, {6,12,18,30,36,42,54,60,66,78,84,90} }, 0, false, .2, 5, "techno" };
    static const Style dnb    { { {0}, {0,60}, {0,24,66}, {0,42,60}, {0,36,60,90}, {0,42,48,84}, {0,30,60,84}, {0,18,42,60,78} }, 0, false, 1.3, 0, "dnb" };
    static const Style dub    { { {0}, {0,48}, {0,36,48}, {0,48,66,72}, {0,12,48,66,72}, {0,24,36,48,60,84} }, 0, false, 1.1, 0, "half-time" };
    static const Style fbass  { { {0,48}, {0,36,48,84}, {0,24,36,48,72} }, 0, false, 1, 0, "future" };
    static const Style jersey { { {0,16,32,48,72}, {0,16,32,56,72,88}, {0,16,32,48,64,72,80}, {0,12,16,32,48,60,64,72,80} }, 0, true, .5, 10, "jersey bounce" };
    static const Style garage { { {0,30,66}, {0,30,48,66,90}, {0,18,30,48,66,84} }, 0, false, .7, 14, "2-step" };
    static const Style grime  { { {0}, {0,36}, {0,36,66}, {0,24,36,66,84} }, 0, false, .5, 12, "grime" };
    static const Style afro   { { {0,36,60}, {0,24,42,60,78}, {0,18,36,60,78}, {0,30,48,66,84}, {0,18,30,48,66,84} }, 4, false, .8, 14, "afro" };
    static const Style dembow { { {0,36,48,84}, {0,18,48,66}, {0,30,36,48,78,84}, {0,18,36,48,66,84}, {0,18,36,42,48,66,84,90} }, 0, false, .6, 14, "dembow" };
    static const Style funk   { { {0,18,36,48,66}, {0,12,18,30,48,60,66,78}, {0,6,18,30,36,48,60,66,78,90} }, 4, false, .6, 8, "funk" };
    static const Style disco  { { {12,36,60,84}, {0,12,24,36,48,60,72,84} }, 2, false, .2, 10, "disco" };
    static const Style soul   { { {0,48}, {0,24,48,72}, {0,24,36,48,72} }, 3, false, .7, 0, "soul" };
    static const Style jazz   { { {0,24,48,72}, {0,24,48,64,72} }, 3, false, .3, 20, "walking" };
    static const Style lofi   { { {0}, {0,60}, {0,36,60}, {0,30,48,78} }, 0, false, 1.2, 0, "lo-fi" };
    static const Style ambient{ { {0}, {0,48} }, 0, false, 1.5, 0, "ambient" };
    static const Style rock   { { {0,24,48,72}, {0,12,24,36,48,60,72,84}, {0,12,24,36,48,60,72,78,84,90} }, 0, false, .1, 10, "rock" };
    static const Style country{ { {0,48}, {0,24,48,72} }, 1, false, .2, 18, "root-fifth" };
    static const Style synth  { { {0,24,48,72}, {0,12,24,36,48,60,72,84} }, 2, false, .2, 10, "8ths" };
    static const Style pop    { { {0,48}, {0,24,48,72}, {0,24,36,48,72}, {0,12,24,36,48,60,72,84} }, 0, false, .5, 0, "pop" };
    const std::string n = kGenres[std::clamp (genre, 0, kNumGenres - 1)].name;
    if (n == "Baton Rouge") return &baton;
    if (n == "Trap" || n == "Rage" || n == "Plugg" || n == "Detroit" || n == "Phonk") return &trap;
    if (n == "Drill") return &drill;
    if (n == "Hip Hop" || n == "Boom Bap") return &boombap;
    if (n == "West Coast") return &westc;
    if (n == "R&B") return &rnb;
    if (n == "House" || n == "Tech House") return &house;
    if (n == "Trance") return &trance;
    if (n == "Techno") return &techno;
    if (n == "Drum & Bass") return &dnb;
    if (n == "Dubstep") return &dub;
    if (n == "Future Bass") return &fbass;
    if (n == "Jersey Club") return &jersey;
    if (n == "Garage") return &garage;
    if (n == "Grime") return &grime;
    if (n == "Afrobeats") return &afro;
    if (n == "Dancehall" || n == "Reggaeton" || n == "Latin") return &dembow;
    if (n == "Funk") return &funk;
    if (n == "Disco") return &disco;
    if (n == "Soul" || n == "Gospel") return &soul;
    if (n == "Jazz") return &jazz;
    if (n == "Lo-Fi") return &lofi;
    if (n == "Ambient") return &ambient;
    if (n == "Rock & Metal") return &rock;
    if (n == "Country") return &country;
    if (n == "Synthwave") return &synth;
    if (n == "Pop") return &pop;
    return nullptr;   // ??? Fusion: the open writer, anything goes
}

inline bool chordMinor (bool keyMinor, int degree)
{
    int d = ((degree % 12) + 12) % 12;
    if (keyMinor) return d == 0 || d == 3 || d == 5 || d == 7 || d == 10;
    return d == 2 || d == 4 || d == 9 || d == 11;
}

/// The stock progression a genre suggests, one chord per beat (Gen.Stock): a 4- or 8-bar phrase, repeated.
inline Loop stock (int keyPc, bool keyMinor, int bars, int genre, double bpm)
{
    const auto& gr = kGenres[std::clamp (genre, 0, kNumGenres - 1)];
    bars = std::clamp (bars, 1, 256);
    int phrase = bars >= 8 ? 8 : 4;
    Loop l; l.bpm = bpm; l.bars = bars; l.keyPc = keyPc; l.keyMinor = keyMinor;
    for (int b = 0; b < bars; ++b)
    {
        int step = gr.deg[b % 4]; bool minor = gr.minor[b % 4];
        if (phrase == 8 && b % 8 == 7) { step = 7; minor = chordMinor (keyMinor, 7); }
        int pc = (keyPc + step) % 12;
        for (int q = 0; q < 4; ++q) l.chords.push_back ({ pc, minor, 0 });
    }
    return l;
}

/// Every stop holds to the next one (wrapping), unless flagged to release early.
inline void relink (Line& l)
{
    for (int t = 0; t < l.ticks; ++t)
    {
        if (l.notes[(size_t) t] == 0) { l.holds[(size_t) t] = 0; continue; }
        int j = 1;
        while (j < l.ticks && (l.notes[(size_t) ((t + j) % l.ticks)] == 0 || (l.flags[(size_t) ((t + j) % l.ticks)] & 4))) ++j;
        if ((l.flags[(size_t) t] & 2) && l.holds[(size_t) t] > 0) j = std::min (j, (int) l.holds[(size_t) t]);
        l.holds[(size_t) t] = (uint8_t) std::min (255, j);
    }
}

/// Gen.Write: rhythm from one-bar templates (A B A C A B A D), chord changes placed on hits, roots in the 808
/// register, rolls, slides and early releases.
inline Line write (const Loop& a, double stops, double slide, double rolls, uint32_t seed, int genre, int flavour = 0, const Rhythm* rhythm = nullptr)
{
    Rng r (seed);
    const auto& gr = kGenres[std::clamp (genre, 0, kNumGenres - 1)];
    const int bars = a.bars, ticks = bars * TPB;
    Line line (ticks);
    const int nch = (int) a.chords.size();
    double fast = std::clamp ((a.bpm - 100) / 24, 0.0, 1.0);
    double target = (1 + 8 * std::pow (stops / 100, 2) + .9 * (1 - fast)) * gr.density;
    double rollP = std::clamp (rolls / 100 * gr.roll, 0.0, .95);
    double slideP = std::clamp (std::pow (slide / 100, 2.6) * (a.bpm >= 120 ? 1 : .5) * gr.slide, 0.0, .98);

    std::vector<int> pcs;
    for (auto& c : a.chords) if (std::find (pcs.begin(), pcs.end(), c.pc) == pcs.end()) pcs.push_back (c.pc);
    auto spanFrom = [&] (int f) { int mn = 999, mx = -999; for (int pc : pcs) { int n = f + ((pc - f) % 12 + 12) % 12; mn = std::min (mn, n); mx = std::max (mx, n); } return mx - mn; };
    int floorN = 24;
    for (int f : { 23, 22 }) if (spanFrom (f) <= spanFrom (floorN) - 3) floorN = f;
    std::set<int> lowPc;
    for (int pc : { 10, 11 }) if (12 + pc >= floorN) lowPc.insert (pc);
    for (int pc : { 10, 11 })
    {
        int othersMin = 999, cnt = 0, nOthers = 0;
        for (int p : pcs) if (p != pc) { othersMin = std::min (othersMin, 24 + p); ++nOthers; }
        for (auto& c : a.chords) if (c.pc == pc) ++cnt;
        double share = cnt / (double) std::max (1, nch);
        if (share >= .75 || (share > 0 && nOthers > 0 && othersMin >= 27 && othersMin - (12 + pc) <= 5)) lowPc.insert (pc);
    }
    auto startOf = [&] (int q) { return q * BEAT + (q > 0 ? a.chords[(size_t) q].at : 0); };

    auto fit = [&] (const Template& t, std::initializer_list<int> at)
    {
        double s = 0; int cnt = 0;
        for (int b : at)
        {
            if (b >= bars) continue;
            ++cnt;
            for (int q = 4 * b + 1; q < 4 * b + 4 && q < nch; ++q)
            {
                if (a.chords[(size_t) q].pc == a.chords[(size_t) q - 1].pc) continue;
                int c = startOf (q) - b * TPB;
                bool any = false; for (int h : t.hits) if (h == c || h == c - 12) any = true;
                s += any ? 1.2 : -1.2;
            }
        }
        return cnt > 0 ? std::exp (s / cnt) : 1.0;
    };
    auto pick = [&] (int role, bool roll, double nudge, std::function<bool (const Template&)> ok, std::initializer_list<int> at) -> Template
    {
        if (roll) nudge += 3;
        std::vector<Template> pool;
        for (auto& t : templates()) if (t.role == role && (roll ? t.kind == 3 : t.kind != 3)) pool.push_back (t);
        if (ok) { std::vector<Template> f; for (auto& t : pool) if (ok (t)) f.push_back (t); if (! f.empty()) pool = f; }
        if (pool.empty()) for (auto& t : templates()) if (roll ? t.kind == 3 : t.kind != 3) pool.push_back (t);
        std::vector<double> mass; for (auto& t : pool) mass.push_back (t.weight * fit (t, at));
        std::map<size_t, double> count;
        for (size_t i = 0; i < pool.size(); ++i) count[pool[i].hits.size()] += mass[i];
        std::vector<double> w; double sum = 0;
        for (size_t i = 0; i < pool.size(); ++i) { w.push_back (std::exp (-std::abs ((double) pool[i].hits.size() - target - nudge) / 1.1) * mass[i] / count[pool[i].hits.size()]); sum += w.back(); }
        double x = r.next() * sum;
        for (size_t i = 0; i < w.size(); ++i) if ((x -= w[i]) < 0) return pool[i];
        return pool.back();
    };

    Template empty { 2, 0, {} };
    double uB = r.next();
    int changes = 0; for (int i = 1; i < nch; ++i) if (a.chords[(size_t) i].pc != a.chords[(size_t) i - 1].pc) ++changes;
    bool still = changes < bars / 2.0;
    auto onOne = [] (const Template& t) { return ! t.hits.empty() && t.hits[0] == 0; };
    auto late = [] (const Template& t) { return ! t.hits.empty() && t.hits[0] != 0; };
    auto A = pick (1, false, still ? 0 : -.5, [&] (const Template& t) { return onOne (t) && (double) t.hits.size() <= target + 3; }, { 0, 2, 4, 6 });
    auto B = uB < .1 * (1 - stops / 100) ? empty : uB < .2 ? A : pick (2, false, -1, nullptr, { 1, 5 });
    if (still && A.hits.size() + B.hits.size() < 3) B = pick (2, false, 0, [&] (const Template& t) { return late (t) && t.hits.size() >= 2; }, { 1, 5 });
    auto sameChord = [&] (int bar) { return bar * 4 < nch && a.chords[(size_t) bar * 4].pc == a.chords[(size_t) bar * 4 - 1].pc; };
    if (B.hits.size() == 1 && onOne (B) && (sameChord (1) || sameChord (5))) B = pick (2, false, -1, late, { 1, 5 });
    double uC = r.next();
    auto C = uC < rollP ? pick (4, true, 0, nullptr, { 3 }) : uC < rollP + (1 - rollP) * .5 && ! B.hits.empty() ? B : pick (4, false, 0, nullptr, { 3 });
    auto D = pick (4, r.next() < std::min (1.0, rollP * 1.5), 2, nullptr, { 7 });
    if (C.hits.size() < 2) C = pick (4, false, 0, [] (const Template& t) { return t.hits.size() >= 2; }, { 3 });
    // the genre's own style replaces the open templates: its rhythms, from sparse to dense with the DENSITY knob
    const Style* style = styleFor (genre);
    if (style != nullptr && ! style->pats.empty())
    {
        int np = (int) style->pats.size();
        int base = std::clamp ((int) std::round (std::clamp (stops / 100 * gr.density, 0.0, 1.0) * (np - 1)), 0, np - 1);
        auto at = [&] (int i) { Template t { 1, 1, style->pats[(size_t) std::clamp (i, 0, np - 1)] }; return t; };
        auto jitter = [&] { double u = r.next(); return u < .25 ? -1 : u < .5 ? 1 : 0; };
        auto jit2 = [&] { double u = r.next(); return u < .2 ? -2 : u < .4 ? -1 : u < .6 ? 1 : u < .75 ? 2 : 0; };
        A = at (base); B = at (base + jit2()); C = at (base + jit2()); D = at (std::min (np - 1, base + 1 + (r.next() < .4 ? 1 : 0)));
        // each idea varies inside the style: a hit pushed a 16th, a pickup into the next bar, a hit left out
        auto vary = [&] (Template& t, bool fill)
        {
            auto& h = t.hits;
            if (h.size() > 1 && r.next() < .35)
            {
                size_t k = 1 + (size_t) (r.next() * (double) (h.size() - 1)); if (k >= h.size()) k = h.size() - 1;
                int to = h[k] + (r.next() < .5 ? -6 : 6);
                if (to > 0 && to < TPB && std::find (h.begin(), h.end(), to) == h.end()) h[k] = to;
            }
            if (fill && r.next() < .45) { int pu = r.next() < .5 ? 90 : 84; if (std::find (h.begin(), h.end(), pu) == h.end()) h.push_back (pu); }
            if (h.size() > 2 && r.next() < .15) h.erase (h.begin() + 1 + (std::ptrdiff_t) (r.next() * (double) (h.size() - 1)) % (std::ptrdiff_t) (h.size() - 1));
            std::sort (h.begin(), h.end());
        };
        vary (B, false); vary (C, false); vary (D, true);
        // trap-family 808 rolls: the last beat of a bar turns into 32nds or a triplet run
        auto roll = [&] (Template& t)
        {
            std::vector<int> h; for (int x : t.hits) if (x < 72) h.push_back (x);
            if (r.next() < .5) for (int x : { 72, 75, 78, 81, 84 }) h.push_back (x); else for (int x : { 72, 80, 88 }) h.push_back (x);
            t.hits = h;
        };
        if (style->rolls) { if (r.next() < rollP) roll (C); if (r.next() < std::min (1.0, rollP * 1.5)) roll (D); }
        slideP = std::clamp (slideP * style->slide, 0.0, .98);
    }
    if (flavour == 1) { slideP = std::clamp (slideP * 1.6 + .08, 0.0, .98); rollP = std::clamp (rollP * 1.3, 0.0, .95); }
    const Template* order[8] = { &A, &B, &A, &C, &A, &B, &A, &D };

    const bool isDrill = style != nullptr && std::string (style->name) == "drill";
    // 1. rhythm: the genre's templates, or a real rhythm (the person's MIDI kits for the genre, or the kick of the
    // captured beat) so the 808 lands where that genre's 808s land, KNOKK after KNOKK
    std::vector<char> hit ((size_t) ticks);
    const bool useRhythm = rhythm != nullptr && rhythm->ticks > 0 && ! rhythm->hits.empty();
    if (useRhythm)
    {
        for (int start = 0; start < ticks; start += rhythm->ticks)
            for (int h : rhythm->hits) if (start + h < ticks && h >= 0) hit[(size_t) (start + h)] = 1;
        // a kit rhythm varies a little each KNOKK (a hit left out or pushed a 16th); a captured beat's kick never moves
        if (! rhythm->fromBeat)
            for (int t = 0; t < ticks; ++t)
                if (hit[(size_t) t] && t % TPB != 0 && r.next() < .08 * (1 - stops / 200))
                { hit[(size_t) t] = 0; int to = t + (r.next() < .5 ? 6 : -6); if (to > 0 && to < ticks && to % TPB != 0) hit[(size_t) to] = 1; }
    }
    else
        for (int b = 0; b < bars; ++b) for (int t : order[b % 8]->hits) { int at = b * TPB + t; if (at < ticks) hit[(size_t) at] = 1; }
    // UK drill's bounce: runs on the 1/3-beat grid (FL Studio's "1/3 beat", triplet 8ths, 8 ticks apart), mostly at the
    // end of every second bar leading back into the one, sometimes on beat 3 or a 1/3-beat pickup into the next bar
    const bool onBeat = useRhythm && rhythm->fromBeat;   // a captured beat's kick: the 808 hits there and nowhere else
    if (isDrill && ! onBeat)
        for (int b = 0; b < bars; ++b)
        {
            bool phraseEnd = b % 2 == 1;
            double u = r.next(), want = (phraseEnd ? .7 : .28) * (.75 + stops / 200);
            if (u >= want) continue;
            static const int cells[4][4] = { { 72, 80, 88, -1 }, { 48, 56, 64, -1 }, { 80, 88, -1, -1 }, { 64, 72, 80, 88 } };
            double v = r.next(); int c = v < .5 ? 0 : v < .72 ? 2 : v < .9 ? 1 : 3;
            int from = cells[c][0], to = from + 24 * (c == 3 ? 2 : 1); if (c == 2) to = 96;
            for (int t = b * TPB + from; t < b * TPB + std::min (96, to) && t < ticks; ++t) hit[(size_t) t] = 0;
            for (int k = 0; k < 4 && cells[c][k] >= 0; ++k) { int at = b * TPB + cells[c][k]; if (at < ticks) hit[(size_t) at] = 1; }
        }
    auto Hit = [&] (int t) { return t >= 0 && t < ticks && hit[(size_t) t]; };
    auto inRoll = [&] (int t) { for (int d = 1; d <= 4; ++d) if (Hit (t - d) || Hit (t + d)) return true; return false; };
    auto runTail = [&] (int t) { for (int d = 5; d <= 12; ++d) if (Hit (t - d)) return true; return false; };
    auto pickupAt = [&] (int b) { int p = b - 12; r.next(); if (p < 0 || Hit (p) || inRoll (p) || runTail (p)) return -1; hit[(size_t) p] = 1; return p; };

    const std::vector<char> beatHits = hit;
    const bool kitShape = useRhythm && ! rhythm->fromBeat && rhythm->ivs.size() == rhythm->hits.size() && ! rhythm->ivs.empty();
    // 2. where each chord change lands
    std::vector<int> chordOf ((size_t) ticks);
    std::vector<std::pair<int, int>> cut;
    for (int h = 0; h < nch; ++h)
    {
        int b = startOf (h);
        if (b >= ticks) break;
        if (h > 0 && a.chords[(size_t) h].pc == a.chords[(size_t) h - 1].pc) continue;
        bool barLine = b % TPB == 0, even = barLine && h > 0 && (b / TPB) % 2 == 1; double u = r.next();
        int sw = -1;
        if (barLine && (b / TPB) % 8 == 7) { for (int d = 1; d <= 6; ++d) if (b + d < ticks) hit[(size_t) (b + d)] = 0; hit[(size_t) b] = 1; sw = b; }
        else if (hit[(size_t) b]) { int p = even && u < .2 ? pickupAt (b) : -1; if (p >= 0) hit[(size_t) b] = 0; sw = p >= 0 ? p : b; }
        for (int d = 1; d <= 12 && sw < 0; ++d) if (Hit (b - d) && ! inRoll (b - d) && ! runTail (b - d)) sw = b - d;
        if (sw < 0 && barLine && h > 0 && u < (even ? .3 : .2)) sw = pickupAt (b);
        if (sw < 0 && even && u < .9)
        {
            for (int d = 1; d <= 48 && sw < 0; ++d) if (Hit (b + d)) sw = b + d;
            if (sw < 0 && b + 24 < ticks) { sw = b + (r.next() < .8 ? 24 : 12); hit[(size_t) sw] = 1; }
        }
        for (int d = 1; d <= (barLine ? 24 : 6) && sw < 0; ++d) if (Hit (b + d)) sw = b + d;
        if (sw < 0) { hit[(size_t) b] = 1; sw = b; }
        if (sw > b) cut.push_back ({ b, h });
        for (int t = sw; t < ticks; ++t) chordOf[(size_t) t] = h;
    }
    if (nch > 0 && a.chords.front().pc != a.chords.back().pc)
        for (int d = 1; d <= 12; ++d) if (Hit (ticks - d) && ! inRoll (ticks - d) && ! runTail (ticks - d)) { for (int t = ticks - d; t < ticks; ++t) chordOf[(size_t) t] = 0; break; }

    if (onBeat) hit = beatHits;   // chord changes move to the kicks; no hit is added between them
    // 3. pitches
    auto rootNote = [&] (int pc) { return (lowPc.count (pc) ? 12 : 24) + pc; };
    auto octave = [&] (int n) { return n + 12 <= HIGH ? n + 12 : n - 12 >= LOW ? n - 12 : n; };
    int creativeFrom = bars >= 4 && r.next() < .2 ? ticks - 36 : ticks;
    int last = 0, lastAt = -99, lastChord = -1, inChord = 0;
    int pmode = style != nullptr && style->pitch == 6 ? 6 : flavour == 1 ? 5 : style != nullptr ? style->pitch : 0;   // Baton Rouge keeps its walk in CREATIVE too   // CREATIVE: a melodic 808 that jumps octaves, fifths and sevenths
    auto fold = [&] (int n) { while (n > HIGH + 6) n -= 12; while (n < LOW) n += 12; return n; };
    for (int t = 0; t < ticks; ++t)
    {
        if (! hit[(size_t) t]) continue;
        int ch = chordOf[(size_t) t], root = rootNote (a.chords[(size_t) ch].pc), note;
        const auto& cc = a.chords[(size_t) ch];
        if (t - lastAt <= 4) note = last;
        else if (ch != lastChord) { note = root; lastChord = ch; inChord = 0; }
        else if (pmode == 1) note = ++inChord % 2 ? fold (root + 7) : root;                                   // root and fifth
        else if (pmode == 2) note = ++inChord % 2 ? (root + 12 <= HIGH + 12 ? root + 12 : root) : root;       // octave jumps
        else if (pmode == 3)                                                                                  // walking
        {
            ++inChord;
            int nextT = t + 1; while (nextT < ticks && ! hit[(size_t) nextT]) ++nextT;
            bool beforeChange = nextT < ticks && chordOf[(size_t) nextT] != ch;
            int third = root + (cc.minor ? 3 : 4), fifth = root + 7;
            note = beforeChange ? fold (rootNote (a.chords[(size_t) chordOf[(size_t) nextT]].pc) - 1) : fold (inChord % 3 == 1 ? third : inChord % 3 == 2 ? fifth : root + 12);
        }
        else if (pmode == 4) { int k = ++inChord % 4; note = k == 1 ? root + 12 <= HIGH + 12 ? root + 12 : root : k == 2 ? fold (root + 7) : k == 3 ? fold (root + 10) : root; }   // funk
        else if (pmode == 5)
        {
            ++inChord;
            double u = r.next(); bool offBeat = t % BEAT != 0;
            note = u < (offBeat ? .25 : .45) ? root : u < (offBeat ? .62 : .72) ? (root + 12 <= HIGH + 12 ? root + 12 : root - 12)
                 : u < .84 ? fold (root + 7) : u < .94 ? fold (root + 10) : fold (root + (cc.minor ? 3 : 4));
        }
        else if (pmode == 6)
        {
            // Baton Rouge: the 808 walks the key's minor scale under the chord - on the beat the root (or its octave),
            // off the beat a step down (b7), the fifth below or the minor third; the last hit before a chord change
            // leads into the next root from a step above, and it glides in
            ++inChord;
            int nextT = t + 1; while (nextT < ticks && ! hit[(size_t) nextT]) ++nextT;
            bool beforeChange = nextT < ticks && chordOf[(size_t) nextT] != ch;
            double u = r.next(); bool onBeatT = t % BEAT == 0;
            int b7 = root - 2, fifthDown = root - 5, third = root + (cc.minor ? 3 : 4);
            if (beforeChange && u < .55) note = fold (rootNote (a.chords[(size_t) chordOf[(size_t) nextT]].pc) + 2);
            else if (onBeatT) note = u < .7 ? root : fold (root + 12);
            else note = u < .35 ? fold (b7) : u < .6 ? fold (fifthDown) : u < .78 ? fold (third) : u < .9 ? root : fold (root + 12);
        }
        else note = t >= creativeFrom ? octave (root) : root;
        // the kit's own movement on the chord: COMPLEX keeps the root and takes the kit's octave jumps; CREATIVE takes
        // the kit's melody (its intervals from home) onto each chord's root
        if (kitShape && t - lastAt > 4)
            if (int k = rhythm->at (t); k >= 0)
            {
                int iv = rhythm->ivs[(size_t) k];
                if (flavour == 1) note = fold (root + iv);
                else if (iv >= 12 && root + 12 <= HIGH + 12) note = root + 12;
            }
        line.notes[(size_t) t] = (uint8_t) std::clamp (note + gr.reg, 1, 127); last = note; lastAt = t;
    }

    // 4. slides, then early releases where the next chord would clash
    int prevAt = -1;
    for (int t = 0; t < ticks; ++t)
    {
        if (line.notes[(size_t) t] == 0) continue;
        bool change = prevAt >= 0 && chordOf[(size_t) t] != chordOf[(size_t) prevAt];
        if (change && t - prevAt <= 12 && line.notes[(size_t) prevAt] != line.notes[(size_t) t] && r.next() < slideP * .7) line.flags[(size_t) t] |= 1;
        else if (! onBeat && change && t - prevAt > 12 && t >= 12 && t - 12 < startOf (chordOf[(size_t) t]) && r.next() < slideP * .5)
        { line.notes[(size_t) t - 12] = (uint8_t) rootNote (a.chords[(size_t) chordOf[(size_t) prevAt]].pc); line.flags[(size_t) t] |= 1; }
        else if (! change && t - prevAt <= 24 && t - prevAt > 4 && line.notes[(size_t) prevAt] != line.notes[(size_t) t] && r.next() < slideP * (flavour == 1 ? .55 : .3)) line.flags[(size_t) t] |= 1;
        prevAt = t;
    }
    // Baton Rouge: long 808s that glide into the next note when it moves (portamento), and an octave dip that slides
    // back up at the end of every second bar
    if (style != nullptr && std::string (style->name) == "baton rouge")
    {
        double glideP = std::min (.95, .45 + .5 * slide / 100);
        int prev = -1;
        for (int t = 0; t < ticks; ++t)
        {
            if (! line.notes[(size_t) t]) continue;
            if (prev >= 0 && t - prev <= 24 && line.notes[(size_t) t] != line.notes[(size_t) prev] && r.next() < glideP) line.flags[(size_t) t] |= 1;
            prev = t;
        }
        for (int b = 1; b < bars; b += 2)
        {
            int last = -1; for (int t = b * TPB; t < (b + 1) * TPB && t < ticks; ++t) if (line.notes[(size_t) t]) last = t;
            if (last > b * TPB + 48 && r.next() < .6 && line.notes[(size_t) last] - 12 >= LOW) { line.notes[(size_t) last] = (uint8_t) (line.notes[(size_t) last] - 12); line.flags[(size_t) last] |= 1; }
        }
    }
    // drill slide notes (FL Studio's): the 808 keeps hitting the chord's root and each hit glides to a slide note, and
    // the slide notes make the melody, as in the person's Jay Cactus files (808.mid of "Active": B3 hits sliding to
    // F#4, C#5; F#4 D4 C#4 B3 each sliding up an octave; C#4 hits sliding C#5 A4 G#4 F#4 down the scale; B3 hits
    // sliding B5 B4 B5 B4). Each run of close hits (8ths and 1/3-beat bounces) gets one shape: an octave on every hit,
    // a fall down the scale from the octave, a climb to the octave, or octaves bouncing; SLIDE sets how many runs do.
    if (isDrill)
    {
        std::vector<int> steps = a.keyMinor ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 };
        auto inKeyPc = [&] (int n) { int d = ((n - a.keyPc) % 12 + 12) % 12; return std::find (steps.begin(), steps.end(), d) != steps.end(); };
        auto scaleBelow = [&] (int n) { int m = n - 1; while (! inKeyPc (m)) --m; return m; };
        auto scaleAbove = [&] (int n) { int m = n + 1; while (! inKeyPc (m)) ++m; return m; };
        std::vector<int> at; for (int t = 0; t < ticks; ++t) if (line.notes[(size_t) t]) at.push_back (t);
        double share = std::clamp (.3 + .6 * slide / 100, 0.0, .95);
        size_t i = 0;
        while (i < at.size())
        {
            size_t j = i + 1; while (j < at.size() && at[j] - at[j - 1] <= 12) ++j;   // a run: hits an 8th or less apart
            size_t len = j - i;
            bool longOne = len == 1 && (j < at.size() ? at[j] : ticks) - at[i] >= 36;
            if (r.next() < (longOne ? share * .35 : share))
            {
                double u = r.next();
                int shape = len == 1 ? (u < .7 ? 0 : 2) : u < .38 ? 0 : u < .68 ? 1 : u < .84 ? 2 : 3;   // 0 octave, 1 fall, 2 climb, 3 bounce
                int base = line.notes[(size_t) at[i]], top = base + 12;
                int fall = top;
                for (size_t q = i; q < j; ++q)
                {
                    int n = line.notes[(size_t) at[q]], goal = n;
                    size_t k = q - i;
                    if (shape == 0) goal = n + 12;
                    else if (shape == 1) { goal = k == 0 ? top : scaleBelow (fall); if (k > 0) fall = goal; if (goal <= n) goal = n + 12; }
                    else if (shape == 2) { static const int climb[] = { 3, 7, 12, 14, 15 }; int c = climb[std::min<size_t> (k, 4)]; goal = n + c; if (! inKeyPc (goal)) goal = scaleAbove (goal); }
                    else goal = n + (k % 2 == 0 ? 24 : 12);
                    if (goal != n && goal <= 127 && goal - n <= 36) line.swoops[(size_t) at[q]] = (int8_t) (goal - n);
                }
            }
            i = j;
        }
        // the 1/3-beat bounce notes ring only to the next one (they're short in drill), the rest ring on
        for (size_t q = 0; q + 1 < at.size(); ++q)
            if (at[q] % 8 == 0 && at[q] % 12 != 0 && at[q + 1] - at[q] == 8) { line.flags[(size_t) at[q]] |= 2; line.holds[(size_t) at[q]] = 8; }
    }
    for (auto [b, h] : cut)
        for (int t = b - 1; t >= 0; --t) if (line.notes[(size_t) t] != 0)
        {
            const auto& c = a.chords[(size_t) h]; int pc = line.notes[(size_t) t] % 12;
            if (pc != c.pc && pc != (c.pc + (c.minor ? 3 : 4)) % 12 && pc != (c.pc + 7) % 12) { line.flags[(size_t) t] |= 2; line.holds[(size_t) t] = (uint8_t) std::min (255, b - t); }
            break;
        }
    // the genre's note length: a house or disco bass is short and punchy, a trap 808 rings to the next hit
    if (style != nullptr && style->gate > 0)
        for (int t = 0; t < ticks; ++t)
        {
            if (line.notes[(size_t) t] == 0 || (line.flags[(size_t) t] & 2)) continue;
            int nx = t + 1; while (nx < ticks && line.notes[(size_t) nx] == 0) ++nx;
            if (nx < ticks && (line.flags[(size_t) nx] & 1)) continue;   // it slides into the next one
            line.flags[(size_t) t] |= 2; line.holds[(size_t) t] = (uint8_t) std::clamp (std::min (style->gate, (nx < ticks ? nx : ticks) - t), 1, 255);
        }
    // the kit's note lengths (a drill 808 that rings, a choppy rage stab) and its own slide notes
    if (kitShape)
        for (int t = 0; t < ticks; ++t)
        {
            if (! line.notes[(size_t) t]) continue;
            int k = rhythm->at (t); if (k < 0) continue;
            int nx = t + 1; while (nx < ticks && line.notes[(size_t) nx] == 0) ++nx;
            if (k < (int) rhythm->swoops.size() && rhythm->swoops[(size_t) k] != 0 && line.notes[(size_t) t] + rhythm->swoops[(size_t) k] <= 127)
                line.swoops[(size_t) t] = (int8_t) rhythm->swoops[(size_t) k];
            if (nx < ticks && (line.flags[(size_t) nx] & 1)) continue;
            int len = k < (int) rhythm->lens.size() ? rhythm->lens[(size_t) k] : 0;
            if (len > 0 && len < nx - t) { line.flags[(size_t) t] |= 2; line.holds[(size_t) t] = (uint8_t) std::clamp (len, 1, 255); }
        }
    relink (line);
    return line;
}

/// Standard MIDI file, format 0, 96 PPQ (one grid tick = 4 MIDI ticks), channel 1 (Gen.Midi).
inline std::vector<uint8_t> midiFile (const Line& line, double bpm, int shift = kMidiShift)
{
    constexpr int Q = 4;
    struct Ev { int t, order; uint8_t st, n, v; };
    std::vector<Ev> ev;
    for (int t = 0; t < line.ticks; ++t)
    {
        int n = line.notes[(size_t) t]; if (n == 0 || line.muted (t)) continue;
        n = std::clamp (n + shift, 0, 127);
        int end = t + line.holds[(size_t) t];
        bool intoSlide = end < line.ticks && (line.flags[(size_t) end] & 1);
        int off = std::min (end * Q + (intoSlide ? 2 : -2), line.ticks * Q - 1);
        if (int sw = line.swoop (t); sw != 0 && n + sw >= 0 && n + sw <= 127)
        {
            // the slide note: short (1/12 of a beat), starting with the note and overlapping it, as FL Studio writes
            // slide notes to MIDI and as his drill files have them
            int sl = std::max (2, (int) std::round (kSwoopBeats * 96));
            ev.push_back ({ t * Q, 2, 0x90, (uint8_t) (n + sw), (uint8_t) std::clamp (line.vel (t), 1, 127) });
            ev.push_back ({ std::min (t * Q + sl, line.ticks * Q - 1), 0, 0x80, (uint8_t) (n + sw), 0 });
        }
        ev.push_back ({ t * Q, 1, 0x90, (uint8_t) n, (uint8_t) std::clamp (line.vel (t), 1, 127) });
        ev.push_back ({ std::max (t * Q + 1, off), 0, 0x80, (uint8_t) n, 0 });
    }
    std::stable_sort (ev.begin(), ev.end(), [] (const Ev& x, const Ev& y) { return x.t != y.t ? x.t < y.t : x.order < y.order; });
    std::vector<uint8_t> track;
    auto vlq = [&] (int v) { uint8_t b[5]; int k = 0; b[k++] = (uint8_t) (v & 0x7f); while ((v >>= 7) > 0) b[k++] = (uint8_t) ((v & 0x7f) | 0x80); while (k > 0) track.push_back (b[--k]); };
    int us = (int) std::round (60000000.0 / (bpm > 0 ? bpm : 140));
    for (uint8_t b : { (uint8_t) 0, (uint8_t) 0xff, (uint8_t) 0x51, (uint8_t) 3, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us }) track.push_back (b);
    int lastT = 0;
    for (auto& e : ev) { vlq (e.t - lastT); track.push_back (e.st); track.push_back (e.n); track.push_back (e.v); lastT = e.t; }
    for (uint8_t b : { (uint8_t) 0, (uint8_t) 0xff, (uint8_t) 0x2f, (uint8_t) 0 }) track.push_back (b);
    std::vector<uint8_t> o;
    auto be32 = [&] (uint32_t v) { o.push_back ((uint8_t) (v >> 24)); o.push_back ((uint8_t) (v >> 16)); o.push_back ((uint8_t) (v >> 8)); o.push_back ((uint8_t) v); };
    for (char c : std::string ("MThd")) o.push_back ((uint8_t) c);
    be32 (6); for (uint8_t b : { 0, 0, 0, 1, 0, 96 }) o.push_back (b);
    for (char c : std::string ("MTrk")) o.push_back ((uint8_t) c);
    be32 ((uint32_t) track.size()); o.insert (o.end(), track.begin(), track.end());
    return o;
}

inline const char* noteName (int n)
{
    static const char* names[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return names[((n % 12) + 12) % 12];
}
} // namespace knokk
