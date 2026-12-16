namespace Subline;

/// <summary>
/// 808 TYPES (round 55, as the plug-in's Types808.h): WavGrind's nine 808 patterns and Splice's eight types of 808 as
/// rules of our own over the loop's chords (nothing of theirs copied), with Unison's and The Sonic Secrets' advice:
/// leave space, stay in key, slides are overlapping notes, change something on the last bar of every loop.
/// </summary>
public static class Types808
{
    public static readonly string[] Names = { "AUTO", "LOCK TO KICK", "CALL & RESPONSE", "LEAVE SPACE", "BEFORE THE SNARE", "END-OF-BAR ROLL", "ONE PER BAR",
        "3-3-2 BOUNCE", "OCTAVE JUMP", "DRILL SLIDE", "STATIC", "SUSTAIN-CONSCIOUS", "FRIENDLY NEIGHBOR", "CHORD FOLLOWER", "GHOST 808", "GLIDING", "REVERSE GLIDE", "808 ETUDE" };
    public static readonly string[] Lessons = {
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

    sealed class Hit { public int T, Len, Pitch, Vel, Swoop; public bool Slide; }

    public static Line Write(LoopInfo a, int type, uint seed, double slide)
    {
        var r = new Gen.Rng(seed ^ 0x808u);
        int bars = Math.Max(1, a.Bars), ticks = bars * Gen.TPB, nch = a.Chords.Length, TPB = Gen.TPB, BEAT = Gen.BEAT;
        var line = new Line(ticks);
        if (nch == 0 || type <= 0) return line;
        Chord ChordAt(int t) => a.Chords[Math.Clamp(t / BEAT, 0, nch - 1)];
        int Home(int pc) { int n = 24 + pc; return n > 33 ? n - 12 : n; }
        int[] steps = a.Key.Minor ? new[] { 0, 2, 3, 5, 7, 8, 10 } : new[] { 0, 2, 4, 5, 7, 9, 11 };
        bool InKey(int n) => steps.Contains(((n - a.Key.Pc) % 12 + 12) % 12);
        int StepBelow(int n) { int m = n - 1; while (!InKey(m)) --m; return m; }
        int StepAbove(int n) { int m = n + 1; while (!InKey(m)) ++m; return m; }
        var hits = new List<Hit>();
        void Put(int t, int off = 0) { if (t >= 0 && t < ticks) hits.Add(new Hit { T = t, Pitch = Home(ChordAt(t).Pc) + off }); }
        for (int b = 0; b < bars; ++b)
        {
            int o = b * TPB; bool second = b % 2 == 1, loopEnd = b % 4 == 3;
            void Cell(params int[] ts) { foreach (int x in ts) Put(o + x); }
            switch (type)
            {
                case 1: case 11: case 12: case 14: if (second) Cell(0, 36, 84); else Cell(0, 36, 60); break;
                case 2: Cell(0, 36, 78); break;
                case 3: Cell(0, 72); break;
                case 4: Cell(0, 36); break;
                case 5: Cell(0, 36, 60); if (loopEnd) { Put(o + 84); Put(o + 90); hits[^2].Len = 6; hits[^1].Len = 6; } break;
                case 6: case 13: case 16: Cell(0); break;
                case 7: foreach (int x in new[] { 0, 18, 36, 48, 66, 84 }) { Put(o + x); if (hits.Count > 0 && hits[^1].T == o + x) hits[^1].Len = 12; } break;
                case 8: Put(o); Put(o + 36, 12); hits[^1].Len = 18; Put(o + 60); if (second) { Put(o + 84); hits[^1].Pitch = StepBelow(hits[^1].Pitch); hits[^1].Len = 12; } break;
                case 9:
                    Put(o);
                    if (!second) { Put(o + 36); hits[^1].Pitch = Home(ChordAt(o).Pc) + (a.Key.Minor ? 3 : 4); hits[^1].Slide = r.Next() < .5 + slide / 200; }
                    else { Put(o + 60); hits[^1].Pitch = StepBelow(Home(ChordAt(o + 60).Pc)); hits[^1].Slide = true; }
                    break;
                case 10: Cell(0, 36, 60); foreach (var h in hits.Where(h => h.T >= o)) h.Pitch = Home(a.Key.Pc); break;
                case 15: Cell(0, 36, 60, 84); break;
                case 17: for (int x = 0; x < TPB; x += 12) Put(o + x); break;
            }
            if (loopEnd && type is not (5 or 7 or 17 or 8 or 6 or 13) && o + 90 < ticks && (hits.Count == 0 || hits[^1].T < o + 84))
            { Put(o + 90); hits[^1].Pitch = StepBelow(Home(ChordAt(o + 96 < ticks ? o + 96 : o).Pc)); hits[^1].Len = 6; }
        }
        if (type == 13)
        {
            hits.Clear(); int last = -1;
            for (int q = 0; q < nch && q * BEAT < ticks; ++q) if (a.Chords[q].Pc != last) { last = a.Chords[q].Pc; Put(q * BEAT); }
        }
        if (type == 12)
            for (int i = 0; i + 1 < hits.Count; ++i)
                if (ChordAt(hits[i + 1].T).Pc != ChordAt(hits[i].T).Pc && hits[i + 1].T - 12 > hits[i].T)
                { hits.Insert(i + 1, new Hit { T = hits[i + 1].T - 12, Len = 12, Pitch = r.Next() < .5 ? StepAbove(hits[i + 1].Pitch) : StepBelow(hits[i + 1].Pitch) }); ++i; }
        if (type == 14)
        {
            var ghosts = new List<Hit>();
            for (int b = 0; b < bars; ++b) foreach (int x in new[] { 18, 66, 90 }) { int t = b * TPB + x; if (r.Next() < .7) ghosts.Add(new Hit { T = t, Len = 3, Pitch = Home(ChordAt(t).Pc), Vel = 42 }); }
            foreach (var g in ghosts) if (!hits.Any(h => Math.Abs(h.T - g.T) < 6)) hits.Add(g);
        }
        if (type == 15)
        {
            int[] moves = { 0, 7, 12, 7 }; int k = 0; double glide = Math.Clamp(.55 + slide / 200, 0, 1);
            foreach (var h in hits) { h.Pitch += moves[k++ % 4]; if (k > 1 && r.Next() < glide) h.Slide = true; }
        }
        if (type == 16) foreach (var h in hits) { h.Pitch += 12; h.Swoop = -12; }
        if (type == 17)
        {
            int k = 0;
            foreach (var h in hits)
            {
                int third = ChordAt(h.T).Minor ? 3 : 4; int[] arp = { 0, 7, 12, third + 12, 12, 7, 10, 7 };
                h.Pitch += arp[k++ % 8]; if (!InKey(h.Pitch)) h.Pitch = StepBelow(h.Pitch);
                if (r.Next() < .12 + slide / 400) h.Slide = true;
            }
        }
        hits.Sort((x, y) => x.T.CompareTo(y.T));
        if (type == 11) for (int i = 0; i < hits.Count; ++i) { int nx = i + 1 < hits.Count ? hits[i + 1].T : ticks; hits[i].Len = Math.Max(3, (nx - hits[i].T) / 2); }
        foreach (var h in hits)
        {
            int p = h.Pitch; while (p > Gen.HIGH + 12) p -= 12; while (p < Gen.LOW) p += 12;
            line.Notes[h.T] = (byte)Math.Clamp(p, 1, 127);
            line.Flags[h.T] = (byte)((h.Slide ? 1 : 0) | (h.Len > 0 ? 2 : 0));
            line.Holds[h.T] = (byte)Math.Clamp(h.Len > 0 ? h.Len : 1, 1, 255);
            line.Vel[h.T] = (byte)(h.Vel > 0 ? h.Vel : 100);
            line.Swoop[h.T] = (sbyte)h.Swoop;
        }
        return Gen.Relink(line);
    }
}
