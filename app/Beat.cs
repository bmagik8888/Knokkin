namespace Subline;

/// <summary>
/// Hearing a beat (round 52, the plug-in's Beat.h): where its kick drum hits on the bar grid, so the 808 follows the
/// person's kick; and the low end found by the same neural network the plug-in's Knokk Finder uses, so CAPTURE and LOAD
/// find the bass line as well as the plug-in does.
/// </summary>
public static class Beat
{
    public sealed class Info { public Gen.Rhythm Kick = new() { FromBeat = true }; public double Offset; public int Onsets; }

    /// <summary>Kicks in mono audio that starts on a bar line: the low band (below ~150 Hz), a 10 ms rise is a kick,
    /// peaks 70 ms apart; the delay found by aligning them to 16ths (or, for a longer possible delay, by the first kick);
    /// each kick on the nearest 16th or 1/3-beat step.</summary>
    public static Info HearKicks(float[] a, int rate, double bpm, int bars, double maxDelay = .09)
    {
        var o = new Info(); o.Kick.Ticks = bars * Gen.TPB;
        if (a == null || a.Length < 1000 || bpm <= 0 || bars <= 0) return o;
        double c1 = 1 - Math.Exp(-2 * Math.PI * 150 / rate), c0 = 1 - Math.Exp(-2 * Math.PI * 30 / rate);
        double l1 = 0, l2 = 0, d0 = 0, e = 0, rel = Math.Exp(-1 / (rate * .03)), mx = 0;
        int hop = Math.Max(1, (int)(rate * .002));
        var env = new List<double>(a.Length / hop + 2);
        for (int i = 0; i < a.Length; ++i)
        {
            double x = a[i]; l1 += c1 * (x - l1); l2 += c1 * (l1 - l2); d0 += c0 * (l2 - d0);
            double y = Math.Abs(l2 - d0); e = Math.Max(y, e * rel);
            if (i % hop == 0) { env.Add(e); mx = Math.Max(mx, e); }
        }
        if (mx < 1e-4) return o;
        var on = new double[env.Count];
        for (int f = 5; f < env.Count; ++f) on[f] = Math.Max(0, env[f] - env[f - 5]) / mx;
        double top = on.Max();
        var nz = on.Where(v => v > .01).OrderBy(v => v).ToList();
        double med = nz.Count > 0 ? nz[nz.Count / 2] : 0, thr = Math.Max(top * .28, med * 2.2);
        int minGap = (int)(.07 * rate / hop);
        var peaks = new List<(double t, double s)>();
        for (int f = 1; f + 1 < on.Length; ++f)
        {
            if (on[f] < thr || on[f] < on[f - 1] || on[f] < on[f + 1]) continue;
            double t = (double)f * hop / rate - .0075;   // the 10 ms rise peaks ~7.5 ms after the hit starts
            if (peaks.Count > 0 && (t - peaks[^1].t) * rate / hop < minGap) { if (on[f] > peaks[^1].s) peaks[^1] = (t, on[f]); continue; }
            peaks.Add((t, on[f]));
        }
        o.Onsets = peaks.Count;
        if (peaks.Count == 0) return o;
        // round 63, as the plug-in: the 16ths, the beats and the bar lines all count, so a delay is never taken for one
        // a 16th longer; the first kick on the bar line it was captured from wins when it fits as well
        double six = 60.0 / bpm / 4, beat = six * 4, bar = beat * 4, best = -1e9, lo = -.02, hi = maxDelay;
        for (double off = lo; off <= hi + 1e-9; off += .0005)
        {
            double sc = 0;
            for (int k = 0; k < peaks.Count; ++k)
            {
                double t = peaks[k].t - off;
                sc += (Math.Cos(2 * Math.PI * t / six) + .8 * Math.Cos(2 * Math.PI * t / beat) + .5 * Math.Cos(2 * Math.PI * t / bar)) * peaks[k].s * (k == 0 ? 2 : 1);
            }
            if (sc > best) { best = sc; o.Offset = off; }
        }
        if (maxDelay > .09 && peaks[0].t <= maxDelay + .02 && Math.Abs(peaks[0].t - o.Offset) > .02)
        {
            double t0 = peaks[0].t, sc = 0, sc0 = 0;
            foreach (var (t, s) in peaks) { sc += Math.Cos(2 * Math.PI * (t - o.Offset) / six) * s; sc0 += Math.Cos(2 * Math.PI * (t - t0) / six) * s; }
            if (sc0 >= sc * .9) o.Offset = t0;
        }
        double tickS = 60.0 / bpm / Gen.BEAT;
        foreach (var (t, _) in peaks)
        {
            double tk = (t - o.Offset) / tickS;
            int s16 = (int)Math.Round(tk / 6) * 6, s3 = (int)Math.Round(tk / 8) * 8;
            int at = Math.Abs(tk - s3) + .8 < Math.Abs(tk - s16) ? s3 : s16;
            if (at < 0) at = 0;
            if (at >= o.Kick.Ticks) continue;
            if (o.Kick.Hits.Count == 0 || o.Kick.Hits[^1] != at) o.Kick.Hits.Add(at);
        }
        return o;
    }

    /// <summary>The low end (up to C3) heard by the neural network, as the plug-in's Knokk Finder hears it: the lowest
    /// voice, its notes moved by the delay that puts the most of them on the 16th grid, on the bar grid at the loop's
    /// tempo, folded into the 808's register. Null when the network isn't there or hears too little.</summary>
    /// <summary>A heard time (ticks) on the grid: the nearest 16th, or the nearest 1/3 beat in drill and Jersey club when it
    /// sits clearly closer to it (round 63, as the plug-in).</summary>
    public static int GridTick(double tk, bool triplet)
    {
        int s16 = (int)Math.Round(tk / 6) * 6;
        if (!triplet) return Math.Max(0, s16);
        int s3 = (int)Math.Round(tk / 8) * 8;
        return Math.Max(0, Math.Abs(tk - s3) + .5 < Math.Abs(tk - s16) ? s3 : s16);
    }

    public static BassDetect.Result NeuralLow(float[] audio, int rate, double bpm, int bars, bool triplet = false)
    {
        if (!Neural.Available || audio == null || audio.Length < rate) return null;
        List<Neural.Note> notes;
        try { notes = Neural.Transcribe(audio, rate, new Neural.Settings { LowKey = 21, HighKey = 48 }, null, CancellationToken.None, out _, out _); }
        catch { return null; }
        var sorted = notes.OrderBy(n => n.Start).ThenBy(n => n.Pitch).ToList();
        var mono = new List<Neural.Note>();
        foreach (var n in sorted)
        {
            if (mono.Count > 0 && Math.Abs(mono[^1].Start - n.Start) < .03) { if (n.Pitch < mono[^1].Pitch) mono[^1] = n; continue; }
            if (mono.Count > 0 && mono[^1].End > n.Start + .03 && mono[^1].Pitch < n.Pitch) continue;   // a higher note under a held low one
            mono.Add(n);
        }
        if (mono.Count < 3) return null;
        double spb = 60.0 / bpm, six = spb / 4, bestOff = 0, best = -1e9;
        for (double off = -.04; off <= .14; off += .0025)
        {
            double sc = 0; foreach (var n in mono) sc += Math.Cos(2 * Math.PI * (n.Start - off) / six) * (n.End - n.Start);
            if (sc > best) { best = sc; bestOff = off; }
        }
        double tps = bpm / 60.0 * Gen.BEAT; int ticks = bars * Gen.TPB;
        var res = new BassDetect.Result { Confidence = .9 };
        foreach (var n in mono)
        {
            // on the grid, as Bayse puts what it hears (round 63)
            int t = GridTick(Math.Max(0, n.Start - bestOff) * tps, triplet), len = Math.Max(triplet ? 4 : 6, GridTick(Math.Max(0, n.End - bestOff) * tps, triplet) - t);
            if (t < 0 || t >= ticks) continue;
            int p = n.Pitch; while (p > Gen.HIGH + 12) p -= 12; while (p < Gen.LOW) p += 12;
            if (res.Notes.Count > 0 && res.Notes[^1].Start == t) continue;
            res.Notes.Add(new PNote { Start = t, Len = Math.Min(len, ticks - t), Pitch = p, Vel = (int)Math.Clamp(60 + 67 * n.Amp, 1, 127) });
        }
        return res.Notes.Count >= 3 ? res : null;
    }
}
