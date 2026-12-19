#pragma once
// Hearing a beat's rhythm: where its kick drum hits, on the bar grid. CAPTURE uses it so the 808 lands with the
// person's own kick (in trap, drill and grime the 808 follows the kick), and KNOKK keeps that rhythm while it writes
// new notes, slides and bounces over it.
#include <vector>
#include <cmath>
#include <algorithm>
#include "Writer.h"

namespace knokk
{
struct BeatInfo { Rhythm kick; double offset = 0; int onsets = 0; double strength = 0; };

/// Kicks in `a` (mono, at `rate`), which starts on a bar line at `bpm` and lasts `bars` bars. The low band (below
/// ~150 Hz) is followed; a jump in its level is a kick. The capture's own delay (the sound card) is found as the
/// shift that puts the kicks closest to the 16th grid, between -20 and +90 ms, and each kick lands on the nearest
/// 16th or 1/3-beat (triplet 8th) step.
inline BeatInfo hearKicks (const std::vector<float>& a, double rate, double bpm, int bars, double maxDelay = .09)
{
    BeatInfo out; out.kick.ticks = bars * TPB; out.kick.fromBeat = true;
    if (a.size() < 1000 || rate <= 0 || bpm <= 0 || bars <= 0) return out;
    const double pi = 3.14159265358979;
    // low band: two one-pole low-passes at 150 Hz, minus a 30 Hz one (no DC, no rumble)
    double c1 = 1 - std::exp (-2 * pi * 150 / rate), c0 = 1 - std::exp (-2 * pi * 30 / rate);
    double l1 = 0, l2 = 0, d0 = 0;
    const int hop = std::max (1, (int) (rate * .002));   // 2 ms frames
    std::vector<double> env; env.reserve (a.size() / (size_t) hop + 2);
    double e = 0, rel = std::exp (-1 / (rate * .03)), mx = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        double x = a[i]; l1 += c1 * (x - l1); l2 += c1 * (l1 - l2); d0 += c0 * (l2 - d0);
        double y = std::abs (l2 - d0); e = std::max (y, e * rel);
        if (i % (size_t) hop == 0) { env.push_back (e); mx = std::max (mx, e); }
    }
    if (mx < 1e-4) return out;
    // onset strength: how much the low band rose over the last 10 ms
    std::vector<double> on (env.size(), 0.0);
    for (size_t f = 5; f < env.size(); ++f) on[f] = std::max (0.0, env[f] - env[f - 5]) / mx;
    // peaks at least 70 ms apart, above a level set by the loudest
    double top = *std::max_element (on.begin(), on.end());
    std::vector<double> nz; for (double v : on) if (v > .01) nz.push_back (v);
    double med = 0; if (! nz.empty()) { std::nth_element (nz.begin(), nz.begin() + (long) nz.size() / 2, nz.end()); med = nz[nz.size() / 2]; }
    double thr = std::max (top * .28, med * 2.2);
    int minGap = (int) (.07 * rate / hop);
    std::vector<std::pair<double, double>> peaks;   // time (s), strength
    for (size_t f = 1; f + 1 < on.size(); ++f)
    {
        if (on[f] < thr || on[f] < on[f - 1] || on[f] < on[f + 1]) continue;
        double t = (double) f * hop / rate - .0075;   // the 10 ms rise peaks ~7.5 ms after the hit starts (measured)
        if (! peaks.empty() && (t - peaks.back().first) * rate / hop < minGap) { if (on[f] > peaks.back().second) peaks.back() = { t, on[f] }; continue; }
        peaks.push_back ({ t, on[f] });
    }
    out.onsets = (int) peaks.size(); out.strength = top;
    if (peaks.empty()) return out;
    // the delay: the shift that brings the kicks onto the 16ths (the first kick counts most: beats start on one)
    // round 63: the 16ths alone can't tell a delay from one a 16th longer, so the beats and the bar line count too
    // (kicks land on beats far more than between them, and the strongest on the one): the shift that puts the most
    // kick on the 16ths, the beats and the bar lines wins, searched every 0.5 ms
    double six = 60.0 / bpm / 4, beat = six * 4, bar = beat * 4, best = -1e9, lo = -.02, hi = maxDelay;
    for (double off = lo; off <= hi + 1e-9; off += .0005)
    {
        double sc = 0;
        for (size_t k = 0; k < peaks.size(); ++k)
        {
            double t = peaks[k].first - off;
            sc += (std::cos (2 * pi * t / six) + .8 * std::cos (2 * pi * t / beat) + .5 * std::cos (2 * pi * t / bar)) * peaks[k].second * (k == 0 ? 2 : 1);
        }
        if (sc > best) { best = sc; out.offset = off; }
    }
    // the first kick on the bar line it was captured from (within 20 ms) is the surest of all
    if (maxDelay > .09 && peaks.front().first <= maxDelay + .02 && std::abs (peaks.front().first - out.offset) > .02)
    {
        double t0 = peaks.front().first, sc = 0, sc0 = 0;
        for (auto& [t, s] : peaks) { sc += std::cos (2 * pi * (t - out.offset) / six) * s; sc0 += std::cos (2 * pi * (t - t0) / six) * s; }
        if (sc0 >= sc * .9) out.offset = t0;
    }
    const double tickS = 60.0 / bpm / BEAT;
    std::vector<int> hits;
    for (auto& [t, s] : peaks)
    {
        double tk = (t - out.offset) / tickS;
        int s16 = (int) std::lround (tk / 6) * 6, s3 = (int) std::lround (tk / 8) * 8;
        int at = std::abs (tk - s3) + .8 < std::abs (tk - s16) ? s3 : s16;   // the 16th unless the hit sits clearly on a 1/3 beat
        if (at < 0) at = 0;
        if (at >= out.kick.ticks) continue;
        if (hits.empty() || hits.back() != at) hits.push_back (at);
    }
    out.kick.hits = hits;
    return out;
}
} // namespace knokk
