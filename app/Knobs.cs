namespace Subline;

/// <summary>
/// THE FOUR KNOBS ON EVERY LINE (round 56, the same as the plug-in's Knobs.h). Studied from the original's line
/// writer: DENSITY sets stops per bar (1 + 8 (d/100)^2 + 0.9 (1 - fast)); ROLLS makes the phrase's 4th bar a roll fill
/// with chance rolls/100 and the 8th with min(1, 1.5 x rolls/100); SLIDE is (s/100)^2.6, halved under 120 BPM, into a
/// chord change from a stop within an 8th (x0.7), a pickup an 8th before a change (x0.5), between close stops a
/// different pitch apart (x0.3). The engine's glide (tau = (s x 0.25/100 + 0.03)/3 s) and DRIVE (anti-aliased tanh) are
/// in Engine.cs. Applied to the kits, kit rhythms and 808 TYPES, measured from the defaults (40, 30, 0): at the defaults
/// a kit plays exactly as it is. Our own code.
/// </summary>
public static class Knobs
{
    public sealed class Report { public int Added, Removed, Rolls, RollsRemoved, Slides; }

    public static double StopsPerBar(double stops, double bpm)
    {
        double fast = Math.Clamp((bpm - 100) / 24, 0, 1);
        return 1 + 8 * Math.Pow(Math.Clamp(stops, 0, 100) / 100, 2) + .9 * (1 - fast);
    }

    public static Report Apply(Line l, LoopInfo a, double stops, double rolls, double slide, uint seed, double genreRoll = 1, double genreSlide = 1, bool slides = true)
    {
        var rep = new Report();
        int ticks = l.Ticks, TPB = Gen.TPB, BEAT = Gen.BEAT, bars = Math.Max(1, ticks / TPB), nch = a.Chords.Length;
        if (ticks <= 0 || nch == 0) return rep;
        var r = new Gen.Rng(seed ^ 0x4B4E4F42u);
        bool On(int t) => t >= 0 && t < ticks && l.Notes[t] != 0 && (l.Flags[t] & 4) == 0;
        int ChordAt(int t) => Math.Clamp(t / BEAT, 0, nch - 1);
        int PrevHit(int t) { for (int u = t - 1; u >= 0; --u) if (On(u)) return u; return -1; }
        int NextHit(int t) { for (int u = t + 1; u < ticks; ++u) if (On(u)) return u; return -1; }
        void Clear(int t) { l.Notes[t] = 0; l.Flags[t] = 0; l.Holds[t] = 0; l.Vel[t] = 100; l.Swoop[t] = 0; }
        void CutAt(int t, int at) { if ((l.Flags[t] & 2) != 0 && t + l.Holds[t] > at) l.Holds[t] = (byte)Math.Clamp(at - t, 1, 255); }
        int RootNear(int pc, int near) { int best = 24 + pc; for (int n = 12 + pc; n <= 60; n += 12) if (Math.Abs(n - near) < Math.Abs(best - near)) best = n; return best; }
        void Put(int t, int note, int len, int vel)
        {
            int p = PrevHit(t); if (p >= 0) CutAt(p, t);
            l.Notes[t] = (byte)Math.Clamp(note, 1, 127); l.Flags[t] = 2;
            int nx = NextHit(t), room = (nx < 0 ? ticks : nx) - t;
            l.Holds[t] = (byte)Math.Clamp(Math.Min(len, room), 1, 255);
            l.Vel[t] = (byte)Math.Clamp(vel, 1, 127); l.Swoop[t] = 0;
        }
        int Sounding(int t)
        {
            int p = PrevHit(t);
            if (p < 0) { int nx = NextHit(t); return nx >= 0 ? l.Notes[nx] : 24 + a.Chords[0].Pc; }
            int n = l.Notes[p];
            if (a.Chords[ChordAt(t)].Pc != a.Chords[ChordAt(p)].Pc) n = RootNear(a.Chords[ChordAt(t)].Pc, n);
            return n;
        }
        bool InRoll(int t) { int p = PrevHit(t); return p >= 0 && t - p <= 4; }

        // DENSITY
        double f = StopsPerBar(stops, a.Bpm) / StopsPerBar(40, a.Bpm);
        if (Math.Abs(f - 1) > .02)
            for (int b = 0; b < bars; ++b)
            {
                int o = b * TPB;
                var main = new List<int>();
                for (int t = o; t < o + TPB; ++t) if (On(t) && !InRoll(t)) main.Add(t);
                int n = main.Count, want = Math.Clamp((int)Math.Round(n * f, MidpointRounding.AwayFromZero), 1, 16);
                if (n == 0) want = f > 1.6 ? 1 : 0;
                want = Math.Min(want, Math.Max(n, (int)Math.Ceiling(StopsPerBar(stops, a.Bpm)) + 1));
                if (want < n)
                {
                    var keep = new List<(double s, int t)>();
                    foreach (int t in main)
                    {
                        int p = PrevHit(t);
                        double s = (t % TPB == 0 ? 100 : 0) + (p < 0 || a.Chords[ChordAt(t)].Pc != a.Chords[ChordAt(p)].Pc ? 40 : 0)
                                 + (t % BEAT == 0 ? 8 : t % 12 == 0 ? 4 : 0) + r.Next() * 3;
                        keep.Add((s, t));
                    }
                    keep.Sort((x, y) => x.s.CompareTo(y.s));
                    for (int i = 0; i < n - want; ++i)
                    {
                        int t = keep[i].t, p = PrevHit(t);
                        for (int u = t + 1; u < ticks && u <= t + 4; ++u) if (On(u)) Clear(u);
                        Clear(t); ++rep.Removed;
                        if (p >= 0 && (l.Flags[p] & 2) != 0) { int nx = NextHit(p); l.Holds[p] = (byte)Math.Clamp(Math.Min((nx < 0 ? ticks : nx) - p, Math.Max((int)l.Holds[p], 24)), 1, 255); }
                    }
                }
                else if (want > n)
                    for (int pass = 0; pass < 2 && n < want; ++pass)
                    {
                        int step = pass == 0 ? 12 : 6, gap = pass == 0 ? 9 : 5;
                        var cand = new List<(double w, int t)>();
                        for (int t = o + step; t < o + TPB; t += step)
                        {
                            bool free = true;
                            for (int d = -gap; d <= gap && free; ++d) if (On(t + d)) free = false;
                            if (!free) continue;
                            int cq = ChordAt(Math.Min(ticks - 1, t + 12));
                            double w = (t % BEAT == 0 ? 2 : 1.4) * (cq != ChordAt(t) ? 3 : 1) * (t % TPB >= 48 ? 1.3 : 1);
                            cand.Add((-w * (.6 + r.Next()), t));
                        }
                        cand.Sort((x, y) => x.w.CompareTo(y.w));
                        foreach (var c in cand)
                        {
                            if (n >= want) break;
                            int t = c.t, p = PrevHit(t);
                            Put(t, Sounding(t), step, p >= 0 ? Math.Max(70, l.Vel[p] - 8) : 96);
                            ++n; ++rep.Added;
                        }
                    }
            }

        // ROLLS
        double rel = rolls - 30;
        if (rel > 0)
        {
            double p = Math.Clamp(rel / 70 * genreRoll, 0, .95);
            for (int b = 0; b < bars; ++b)
            {
                double chance = b % 8 == 7 ? Math.Min(1, p * 1.5) : b % 4 == 3 ? p : b % 2 == 1 ? Math.Max(0, (rolls - 60) / 40) * .5 : 0;
                if (bars == 1) chance = p;
                if (r.Next() >= chance) continue;
                int end = (b + 1) * TPB, len = rolls > 72 && r.Next() < .5 ? 24 : 12, start = end - len;
                double u = r.Next(); int sp = slides ? (u < .5 ? 3 : u < .9 ? 4 : 2) : (u < .6 ? 3 : 6);   // Baton Rouge / Detroit: no 1/3-beat grid
                int note = Sounding(start);
                for (int t = start; t < end; ++t) if (On(t)) Clear(t);
                bool climb = r.Next() < .22;
                int k = 0, count = (len + sp - 1) / sp;
                for (int t = start; t < end; t += sp, ++k)
                {
                    int nt = note + (climb && k >= count - 2 ? 12 : 0); if (nt > 60) nt -= 12;
                    Put(t, nt, sp, (int)Math.Round(78 + 32.0 * k / Math.Max(1, count - 1)));
                }
                ++rep.Rolls;
            }
        }
        else if (rel < 0)
        {
            double q = -rel / 30;
            for (int t = 0; t < ticks; ++t) if (On(t) && InRoll(t) && r.Next() < q) { Clear(t); ++rep.RollsRemoved; }
            for (int t = 0; t < ticks; ++t)
                if (On(t) && (l.Flags[t] & 2) != 0 && l.Holds[t] <= 4) { int nx = NextHit(t); if (nx < 0 || nx - t > 4) l.Holds[t] = (byte)Math.Clamp((nx < 0 ? ticks : nx) - t, 1, 255); }
        }

        // SLIDE
        double spv = slides ? Math.Clamp(Math.Pow(Math.Clamp(slide, 0, 100) / 100, 2.6) * (a.Bpm >= 120 ? 1 : .5) * genreSlide, 0, .98) : 0;
        if (spv > 0)
        {
            int prevAt = -1;
            for (int t = 0; t < ticks; ++t)
            {
                if (!On(t)) continue;
                if (prevAt >= 0 && (l.Flags[t] & 1) == 0 && l.Swoop[t] == 0)
                {
                    bool change = a.Chords[ChordAt(t)].Pc != a.Chords[ChordAt(prevAt)].Pc;
                    int gap = t - prevAt; bool diff = l.Notes[prevAt] != l.Notes[t], slideIn = false;
                    if (change && gap <= 12 && diff && r.Next() < spv * .7) slideIn = true;
                    else if (change && gap > 12 && t - 12 > prevAt + 4 && !On(t - 12) && r.Next() < spv * .5)
                    {
                        Put(t - 12, l.Notes[prevAt], 12, l.Vel[prevAt]); prevAt = t - 12;
                        slideIn = l.Notes[prevAt] != l.Notes[t];
                    }
                    else if (!change && gap <= 24 && gap > 4 && diff && r.Next() < spv * .3) slideIn = true;
                    if (slideIn)
                    {
                        l.Flags[t] |= 1; ++rep.Slides;
                        if ((l.Flags[prevAt] & 2) != 0) l.Holds[prevAt] = (byte)Math.Clamp(t - prevAt, 1, 255);
                    }
                }
                prevAt = t;
            }
        }
        return rep;
    }
}
