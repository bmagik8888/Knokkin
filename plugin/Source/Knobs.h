#pragma once
// THE FOUR KNOBS ON EVERY LINE (round 56). Studied from the original's line writer (its page script "write"):
//   DENSITY: stops per bar = 1 + 8 (d/100)^2 + 0.9 (1 - fast), fast = clamp((bpm - 100) / 24, 0, 1)
//   ROLLS:   the 4th bar of a phrase is a roll fill with chance rolls/100, the 8th with min(1, 1.5 x rolls/100);
//            the 1st/3rd/5th/7th bars never roll; a roll = hits within a 16th-triplet (4 ticks) of each other
//   SLIDE:   chance (s/100)^2.6, halved under 120 BPM: into a chord change from a stop within an 8th (x0.7), a
//            pickup on the old root an 8th before a change (x0.5), between close stops a different pitch apart (x0.3);
//            the engine glides with tau = (s x 0.25/100 + 0.03) / 3 s (Dsp.h), DRIVE is its anti-aliased tanh (Dsp.h).
// The original applies these to its own one-bar rhythm table. KNOKKIN's lines come from the person's MIDI kits, the
// genre styles and the 808 TYPES, so the same rules are applied here to whatever line was written, measured from
// the knobs' defaults (DENSITY 40, ROLLS 30, SLIDE 0): at the defaults a kit plays exactly as it is, and every turn
// of a knob moves it the way the original's knob moves its lines. Our own code; none of the original's is copied.
#include "Writer.h"

namespace knokk
{
inline double stopsPerBar (double stops, double bpm)
{
    double fast = std::clamp ((bpm - 100) / 24, 0.0, 1.0);
    return 1 + 8 * std::pow (std::clamp (stops, 0.0, 100.0) / 100, 2) + .9 * (1 - fast);
}

struct KnobReport { int added = 0, removed = 0, rolls = 0, rollsRemoved = 0, slides = 0; };

/// DENSITY, ROLLS and SLIDE on a written line. genreRoll / genreSlide: the genre's multipliers; slides false for the
/// genres whose 808s never glide (Baton Rouge, Detroit).
inline KnobReport applyKnobs (Line& l, const Loop& a, double stops, double rolls, double slide, uint32_t seed,
                              double genreRoll = 1, double genreSlide = 1, bool slides = true)
{
    KnobReport rep;
    const int ticks = l.ticks, bars = std::max (1, ticks / TPB), nch = (int) a.chords.size();
    if (ticks <= 0 || nch == 0) return rep;
    Rng r (seed ^ 0x4B4E4F42u);
    auto on = [&] (int t) { return t >= 0 && t < ticks && l.notes[(size_t) t] != 0 && ! (l.flags[(size_t) t] & 4); };
    auto chordAt = [&] (int t) { return std::clamp (t / BEAT, 0, nch - 1); };
    auto prevHit = [&] (int t) { for (int u = t - 1; u >= 0; --u) if (on (u)) return u; return -1; };
    auto nextHit = [&] (int t) { for (int u = t + 1; u < ticks; ++u) if (on (u)) return u; return -1; };
    auto clear = [&] (int t) { l.notes[(size_t) t] = 0; l.flags[(size_t) t] = 0; l.holds[(size_t) t] = 0; l.vels[(size_t) t] = 0; l.swoops[(size_t) t] = 0; };
    auto cutAt = [&] (int t, int at) { if ((l.flags[(size_t) t] & 2) && t + l.holds[(size_t) t] > at) l.holds[(size_t) t] = (uint8_t) std::clamp (at - t, 1, 255); };
    auto rootNear = [&] (int pc, int near) { int best = 24 + pc; for (int n = 12 + pc; n <= 60; n += 12) if (std::abs (n - near) < std::abs (best - near)) best = n; return best; };
    auto put = [&] (int t, int note, int len, int vel)
    {
        int p = prevHit (t);
        if (p >= 0) cutAt (p, t);
        l.notes[(size_t) t] = (uint8_t) std::clamp (note, 1, 127); l.flags[(size_t) t] = 2;
        int nx = nextHit (t); int room = (nx < 0 ? ticks : nx) - t;
        l.holds[(size_t) t] = (uint8_t) std::clamp (std::min (len, room), 1, 255);
        l.vels[(size_t) t] = (uint8_t) std::clamp (vel, 1, 127); l.swoops[(size_t) t] = 0;
    };
    auto soundingNote = [&] (int t)
    {
        int p = prevHit (t);
        if (p < 0) { int nx = nextHit (t); return nx >= 0 ? (int) l.notes[(size_t) nx] : 24 + a.chords[0].pc; }
        int n = l.notes[(size_t) p];
        if (a.chords[(size_t) chordAt (t)].pc != a.chords[(size_t) chordAt (p)].pc) n = rootNear (a.chords[(size_t) chordAt (t)].pc, n);
        return n;
    };
    auto inRoll = [&] (int t) { int p = prevHit (t); return p >= 0 && t - p <= 4; };

    // ---- DENSITY: as many stops a bar as the knob asks, relative to what the line has at 40
    const double f = stopsPerBar (stops, a.bpm) / stopsPerBar (40, a.bpm);
    if (std::abs (f - 1) > .02)
        for (int b = 0; b < bars; ++b)
        {
            const int o = b * TPB;
            std::vector<int> main;
            for (int t = o; t < o + TPB; ++t) if (on (t) && ! inRoll (t)) main.push_back (t);
            int n = (int) main.size(), want = std::clamp ((int) std::lround (n * f), 1, 16);
            if (n == 0) want = f > 1.6 ? 1 : 0;
            want = std::min (want, std::max (n, (int) std::ceil (stopsPerBar (stops, a.bpm)) + 1));   // the original's top: about 9 a bar
            if (want < n)
            {
                // thin out: the one and the chord changes stay; 16th offbeats go first, then 8th offbeats, then beats
                std::vector<std::pair<double, int>> keep;
                for (int t : main)
                {
                    int p = prevHit (t);
                    double s = (t % TPB == 0 ? 100 : 0) + (p < 0 || a.chords[(size_t) chordAt (t)].pc != a.chords[(size_t) chordAt (p)].pc ? 40 : 0)
                             + (t % BEAT == 0 ? 8 : t % 12 == 0 ? 4 : 0) + r.next() * 3;
                    keep.push_back ({ s, t });
                }
                std::sort (keep.begin(), keep.end());
                for (int i = 0; i < n - want; ++i)
                {
                    int t = keep[(size_t) i].second, p = prevHit (t);
                    // the hits of a roll starting here go with it
                    for (int u = t + 1; u < ticks && u <= t + 4; ++u) if (on (u)) { clear (u); }
                    clear (t); ++rep.removed;
                    if (p >= 0 && (l.flags[(size_t) p] & 2)) { int nx = nextHit (p); l.holds[(size_t) p] = (uint8_t) std::clamp (std::min ((nx < 0 ? ticks : nx) - p, std::max ((int) l.holds[(size_t) p], 24)), 1, 255); }
                }
            }
            else if (want > n)
            {
                // fill in: 8ths in the gaps first (a pickup an 8th before a chord change most of all), then 16ths
                for (int pass = 0; pass < 2 && n < want; ++pass)
                {
                    const int step = pass == 0 ? 12 : 6, gap = pass == 0 ? 9 : 5;
                    std::vector<std::pair<double, int>> cand;
                    for (int t = o + step; t < o + TPB; t += step)
                    {
                        bool free = true;
                        for (int d = -gap; d <= gap && free; ++d) if (on (t + d)) free = false;
                        if (! free) continue;
                        int cq = chordAt (std::min (ticks - 1, t + 12));
                        double w = (t % BEAT == 0 ? 2 : 1.4) * (cq != chordAt (t) ? 3 : 1) * (t % TPB >= 48 ? 1.3 : 1);
                        cand.push_back ({ -w * (.6 + r.next()), t });
                    }
                    std::sort (cand.begin(), cand.end());
                    for (auto& c : cand)
                    {
                        if (n >= want) break;
                        int t = c.second, p = prevHit (t);
                        put (t, soundingNote (t), step, p >= 0 ? std::max (70, l.vel (p) - 8) : 96);
                        ++n; ++rep.added;
                    }
                }
            }
        }

    // ---- ROLLS: the phrase's answer bars get a roll fill on the knob; turned down, the line's own rolls go
    const double rel = rolls - 30;
    if (rel > 0)
    {
        const double p = std::clamp (rel / 70 * genreRoll, 0.0, .95);
        for (int b = 0; b < bars; ++b)
        {
            double chance = b % 8 == 7 ? std::min (1.0, p * 1.5) : b % 4 == 3 ? p : b % 2 == 1 ? std::max (0.0, (rolls - 60) / 40) * .5 : 0;
            if (bars == 1) chance = p;
            if (r.next() >= chance) continue;
            const int end = (b + 1) * TPB, len = rolls > 72 && r.next() < .5 ? 24 : 12, start = end - len;
            // 32nds, 16th triplets or 64ths; the genres that never glide (Baton Rouge, Detroit) never touch the
            // 1/3-beat grid either, so their rolls are 32nds or 16ths
            double u = r.next(); const int sp = slides ? (u < .5 ? 3 : u < .9 ? 4 : 2) : (u < .6 ? 3 : 6);
            int note = soundingNote (start);
            for (int t = start; t < end; ++t) if (on (t)) clear (t);
            bool climb = r.next() < .22;
            int k = 0, count = (len + sp - 1) / sp;
            for (int t = start; t < end; t += sp, ++k)
            {
                int nt = note + (climb && k >= count - 2 ? 12 : 0);
                if (nt > 60) nt -= 12;
                put (t, nt, sp, (int) std::lround (78 + 32.0 * k / std::max (1, count - 1)));
            }
            ++rep.rolls;
        }
    }
    else if (rel < 0)
    {
        const double q = -rel / 30;
        for (int t = 0; t < ticks; ++t)
            if (on (t) && inRoll (t) && r.next() < q) { clear (t); ++rep.rollsRemoved; }
        // a roll's first stop holds to the next stop again
        for (int t = 0; t < ticks; ++t)
            if (on (t) && (l.flags[(size_t) t] & 2) && l.holds[(size_t) t] <= 4) { int nx = nextHit (t); if (nx < 0 || nx - t > 4) l.holds[(size_t) t] = (uint8_t) std::clamp ((nx < 0 ? ticks : nx) - t, 1, 255); }
    }

    // ---- SLIDE: the original's three places for a slide, on the knob's steep curve
    double sp = slides ? std::clamp (std::pow (std::clamp (slide, 0.0, 100.0) / 100, 2.6) * (a.bpm >= 120 ? 1 : .5) * genreSlide, 0.0, .98) : 0;
    if (sp > 0)
    {
        int prevAt = -1;
        for (int t = 0; t < ticks; ++t)
        {
            if (! on (t)) continue;
            if (prevAt >= 0 && ! (l.flags[(size_t) t] & 1) && l.swoops[(size_t) t] == 0)
            {
                bool change = a.chords[(size_t) chordAt (t)].pc != a.chords[(size_t) chordAt (prevAt)].pc;
                int gap = t - prevAt; bool diff = l.notes[(size_t) prevAt] != l.notes[(size_t) t];
                bool slideIn = false;
                if (change && gap <= 12 && diff && r.next() < sp * .7) slideIn = true;
                else if (change && gap > 12 && t - 12 > prevAt + 4 && ! on (t - 12) && r.next() < sp * .5)
                {
                    put (t - 12, l.notes[(size_t) prevAt], 12, l.vel (prevAt)); prevAt = t - 12;
                    slideIn = l.notes[(size_t) prevAt] != l.notes[(size_t) t];
                }
                else if (! change && gap <= 24 && gap > 4 && diff && r.next() < sp * .3) slideIn = true;
                if (slideIn)
                {
                    l.flags[(size_t) t] |= 1; ++rep.slides;
                    // the stop before rings into it (a slide is an overlap on a mono 808)
                    if ((l.flags[(size_t) prevAt] & 2)) l.holds[(size_t) prevAt] = (uint8_t) std::clamp (t - prevAt, 1, 255);
                }
            }
            prevAt = t;
        }
    }
    return rep;
}
} // namespace knokk
