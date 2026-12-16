#pragma once
// 808 TYPES (round 55): the 808 techniques taught by WavGrind's "808 Patterns For Trap And Drill" (nine patterns: where
// the notes land, how long they ring, where the slides go) and Splice's "The 8 types of 808s" (static, sustain-conscious,
// friendly neighbor, chord follower, ghost, gliding, reverse glide, etude), written as rules of our own over the loop's
// chords - no MIDI or text of theirs is copied. With Unison's and The Sonic Secrets' advice: leave space between the notes,
// keep the 808 in key, slides are overlapping notes on a mono 808, change something on the last bar of every loop.
#include "Writer.h"

namespace knokk
{
inline const char* const* typeNames()
{
    static const char* n[] = { "AUTO", "LOCK TO KICK", "CALL & RESPONSE", "LEAVE SPACE", "BEFORE THE SNARE", "END-OF-BAR ROLL", "ONE PER BAR",
                               "3-3-2 BOUNCE", "OCTAVE JUMP", "DRILL SLIDE", "STATIC", "SUSTAIN-CONSCIOUS", "FRIENDLY NEIGHBOR", "CHORD FOLLOWER",
                               "GHOST 808", "GLIDING", "REVERSE GLIDE", "808 ETUDE" };
    return n;
}
constexpr int kNumTypes = 18;

inline const char* typeLesson (int t)
{
    static const char* l[] = {
        "the genre's own pattern",
        "the 808 hits with the kick (1, 7, 11; the last hit moves to 15 in bar 2) - easy and hard-hitting",
        "on the one with the kick, then it answers in the kick's gaps (7 and 14) - bouncier",
        "one long 808 on the one, then nothing until beat 4 - room for a vocal",
        "the one, then a hit just before the snare (7) - a lot of bounce from one move",
        "the kick pattern, with two short hits at the very end of every 4th bar pushing into the loop",
        "one 808 on the one, held all bar: the movement comes from the chords",
        "short 808s on 1, 4, 7, 9, 12 and 15 - the 3-3-2 gaps of drill hats",
        "up an octave on 7 and back down, a short note a step below pulling into the loop",
        "the one glides up to the minor third, bar 2 glides down a step on 11 - 2 or 3 slides every 4 bars",
        "one note the whole way, whatever the chords - a drone that holds the beat together",
        "every note stops before the next hit, so the 808 breathes with the kick",
        "a short neighbour note a step above or below leads into each new chord",
        "a new 808 exactly where each chord starts, held until the next",
        "quiet, short ghost hits between the main ones - felt more than heard",
        "the notes glide into each other: root, fifth, octave",
        "each bar starts an octave up and glides down onto the note",
        "the 808 plays a melody: the chord's tones in 8ths, gliding now and then" };
    return l[std::clamp (t, 0, kNumTypes - 1)];
}

/// A line of one 808 type over the loop's chords (one chord per beat). seed varies the small choices; slide (0..100)
/// sets how many glides the gliding types use.
inline Line writeType (const Loop& a, int type, uint32_t seed, double slide)
{
    Rng r (seed ^ 0x808u);
    const int bars = std::max (1, a.bars), ticks = bars * TPB, nch = (int) a.chords.size();
    Line line (ticks);
    if (nch == 0 || type <= 0) return line;
    auto chordAt = [&] (int t) { return a.chords[(size_t) std::clamp (t / BEAT, 0, nch - 1)]; };
    auto home = [] (int pc) { int n = 24 + pc; return n > 33 ? n - 12 : n; };   // C1..A1, like the kits
    std::vector<int> steps = a.keyMinor ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 };
    auto inKey = [&] (int n) { int d = ((n - a.keyPc) % 12 + 12) % 12; return std::find (steps.begin(), steps.end(), d) != steps.end(); };
    auto stepBelow = [&] (int n) { int m = n - 1; while (! inKey (m)) --m; return m; };
    auto stepAbove = [&] (int n) { int m = n + 1; while (! inKey (m)) ++m; return m; };
    struct Hit { int t, len = 0, pitch = 0, vel = 0, swoop = 0; bool slide = false; };
    std::vector<Hit> hits;
    auto put = [&] (int t, int pitchOff = 0) { if (t >= 0 && t < ticks) hits.push_back ({ t, 0, home (chordAt (t).pc) + pitchOff }); };
    for (int b = 0; b < bars; ++b)
    {
        int o = b * TPB; bool second = b % 2 == 1, loopEnd = b % 4 == 3;
        auto cell = [&] (std::initializer_list<int> ts) { for (int x : ts) put (o + x); };
        switch (type)
        {
            case 1: case 11: case 12: case 14: if (second) cell ({ 0, 36, 84 }); else cell ({ 0, 36, 60 }); break;
            case 2: cell ({ 0, 36, 78 }); break;
            case 3: cell ({ 0, 72 }); break;
            case 4: cell ({ 0, 36 }); break;
            case 5: cell ({ 0, 36, 60 }); if (loopEnd) { put (o + 84); put (o + 90); hits[hits.size() - 2].len = 6; hits.back().len = 6; } break;
            case 6: case 13: case 16: cell ({ 0 }); break;
            case 7: for (int x : { 0, 18, 36, 48, 66, 84 }) { put (o + x); if (! hits.empty() && hits.back().t == o + x) hits.back().len = 12; } break;
            case 8: put (o); put (o + 36, 12); hits.back().len = 18; put (o + 60); if (second) { put (o + 84); hits.back().pitch = stepBelow (hits.back().pitch); hits.back().len = 12; } break;
            case 9: put (o); if (! second) { put (o + 36); hits.back().pitch = home (chordAt (o).pc) + (a.keyMinor ? 3 : 4); hits.back().slide = r.next() < .5 + slide / 200; }
                    else { put (o + 60); hits.back().pitch = stepBelow (home (chordAt (o + 60).pc)); hits.back().slide = true; } break;
            case 10: cell ({ 0, 36, 60 }); for (auto& h : hits) if (h.t >= o) h.pitch = home (a.keyPc); break;
            case 15: cell ({ 0, 36, 60, 84 }); break;
            case 17: for (int x = 0; x < TPB; x += 12) put (o + x); break;
            default: break;
        }
        // the change at the end of every loop (4 bars): a pickup a step below into the next bar, where the type has room
        if (loopEnd && type != 5 && type != 7 && type != 17 && type != 8 && type != 6 && type != 13)
            if (o + 90 < ticks && (hits.empty() || hits.back().t < o + 84)) { put (o + 90); hits.back().pitch = stepBelow (home (chordAt (o + 96 < ticks ? o + 96 : o).pc)); hits.back().len = 6; }
    }
    // the types that move the pitch or the shape
    if (type == 13)
    {
        hits.clear(); int last = -1;
        for (int q = 0; q < nch && q * BEAT < ticks; ++q) if (a.chords[(size_t) q].pc != last) { last = a.chords[(size_t) q].pc; put (q * BEAT); }
    }
    if (type == 12)
        for (size_t i = 0; i + 1 < hits.size(); ++i)
            if (chordAt (hits[i + 1].t).pc != chordAt (hits[i].t).pc && hits[i + 1].t - 12 > hits[i].t)
            { Hit n { hits[i + 1].t - 12, 12, r.next() < .5 ? stepAbove (hits[i + 1].pitch) : stepBelow (hits[i + 1].pitch) }; hits.insert (hits.begin() + (long) i + 1, n); ++i; }
    if (type == 14)
    {
        std::vector<Hit> ghosts;
        for (int b = 0; b < bars; ++b) for (int x : { 18, 66, 90 }) { int t = b * TPB + x; if (r.next() < .7) ghosts.push_back ({ t, 3, home (chordAt (t).pc), 42 }); }
        for (auto& g : ghosts) { bool clash = false; for (auto& h : hits) if (std::abs (h.t - g.t) < 6) clash = true; if (! clash) hits.push_back (g); }
    }
    if (type == 15)
    {
        static const int moves[] = { 0, 7, 12, 7 };
        int k = 0; double glide = std::clamp (.55 + slide / 200, 0.0, 1.0);
        for (auto& h : hits) { h.pitch += moves[k++ % 4]; if (k > 1 && r.next() < glide) h.slide = true; }
    }
    if (type == 16) for (auto& h : hits) { h.pitch += 12; h.swoop = -12; }
    if (type == 17)
    {
        int k = 0;
        for (auto& h : hits)
        {
            const auto& c = chordAt (h.t); int third = c.minor ? 3 : 4;
            const int arp[] = { 0, 7, 12, third + 12, 12, 7, 10, 7 };
            h.pitch += arp[k++ % 8]; if (! inKey (h.pitch)) h.pitch = stepBelow (h.pitch);
            if (r.next() < .12 + slide / 400) h.slide = true;
        }
    }
    if (type == 11)   // sustain-conscious: every note stops halfway to the next hit
        for (size_t i = 0; i < hits.size(); ++i) { int nx = i + 1 < hits.size() ? hits[i + 1].t : ticks; hits[i].len = std::max (3, (nx - hits[i].t) / 2); }
    std::sort (hits.begin(), hits.end(), [] (const Hit& x, const Hit& y) { return x.t < y.t; });
    for (auto& h : hits)
    {
        if (h.t < 0 || h.t >= ticks) continue;
        int p = h.pitch; while (p > HIGH + 12) p -= 12; while (p < LOW) p += 12;
        line.notes[(size_t) h.t] = (uint8_t) std::clamp (p, 1, 127);
        line.flags[(size_t) h.t] = (uint8_t) ((h.slide ? 1 : 0) | (h.len > 0 ? 2 : 0));
        line.holds[(size_t) h.t] = (uint8_t) std::clamp (h.len > 0 ? h.len : 1, 1, 255);
        line.vels[(size_t) h.t] = (uint8_t) (h.vel > 0 ? h.vel : 0);
        line.swoops[(size_t) h.t] = (int8_t) h.swoop;
    }
    relink (line);
    return line;
}
} // namespace knokk
