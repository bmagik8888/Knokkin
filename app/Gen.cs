using System.Text.RegularExpressions;

namespace Subline;

/// <summary>A chord: root pitch class, type (0 major, 1 minor, 2 dim, 3 aug, 4 sus2, 5 sus4, 6 power) and where it really starts.</summary>
public struct Chord
{
    public int Pc; public int Type; public int At;
    public bool Minor { get => Type == 1 || Type == 2; set => Type = value ? 1 : 0; }
    public static readonly string[] Suffix = { "", "m", "dim", "aug", "sus2", "sus4", "5" };
    public static readonly int[][] Tones = { new[] { 0, 4, 7 }, new[] { 0, 3, 7 }, new[] { 0, 3, 6 }, new[] { 0, 4, 8 }, new[] { 0, 2, 7 }, new[] { 0, 5, 7 }, new[] { 0, 7 } };
    public bool Has(int pc) { int root = Pc; var tones = Tones[Type]; return tones.Any(i => (root + i) % 12 == pc); }
    public bool Same(Chord o) => o.Pc == Pc && o.Type == Type;
}
public struct Key { public int Pc; public bool Minor; }

/// <summary>A loop the line is written over: tempo, length, key and one chord per beat.</summary>
public sealed class LoopInfo
{
    public string Name = "";
    public double Bpm = 140;
    public int Bars = 4;
    public Key Key;
    public Chord[] Chords = Array.Empty<Chord>();
    public double[] Hits;          // how hard the loop is struck on each 8th (0..1), null for the demo
    public float[] Audio;          // mono at Engine.SampleRate, null for the demo
}

/// <summary>An 808 line on the 96-ticks-per-bar grid: note (0 = none), flags (1 slide, 2 release early), held ticks,
/// and Swoop: FL Studio's slide note, in semitones from the note (0 = none). A short slide note starts with the note;
/// the 808 starts on its note and glides to the slide note's pitch over 1/12 of a beat, then stays there.</summary>
public sealed class Line
{
    public int Ticks;
    public byte[] Notes, Flags, Holds, Vel;
    public sbyte[] Swoop;
    /// <summary>Round 63, FL Studio's way: where each slide note starts (ticks after its note) and how long it glides
    /// (0 = 2 ticks, 1/12 of a beat).</summary>
    public byte[] SwAt, SwLen;
    public int SlideLen(int t) => SwLen[t] > 0 ? SwLen[t] : 2;
    /// <summary>The piano roll's notes (chords, lengths, velocity, pan, fine pitch, mute, colour). Null for a line the
    /// writer made and nobody edited yet; when set, playback and MIDI use it and the arrays above are its mono view.</summary>
    public List<PNote> Poly;
    public Line(int ticks) { Ticks = ticks; Notes = new byte[ticks]; Flags = new byte[ticks]; Holds = new byte[ticks]; Vel = new byte[ticks]; Swoop = new sbyte[ticks]; SwAt = new byte[ticks]; SwLen = new byte[ticks]; Array.Fill(Vel, (byte)100); }
    /// <summary>How long a slide note lasts, in beats: FL's "1/3 step", 1/12 of a beat.</summary>
    public const double SwoopBeats = 1.0 / 12;
    public Line Clone()
    {
        var l = new Line(Ticks); Notes.CopyTo(l.Notes, 0); Flags.CopyTo(l.Flags, 0); Holds.CopyTo(l.Holds, 0); Vel.CopyTo(l.Vel, 0); Swoop.CopyTo(l.Swoop, 0); SwAt.CopyTo(l.SwAt, 0); SwLen.CopyTo(l.SwLen, 0);
        l.Poly = Poly?.Select(n => n.Copy()).ToList();
        return l;
    }

    /// <summary>The writer's mono line as piano-roll notes: each stop lasts until the next one (or its early release).</summary>
    public List<PNote> ToNotes()
    {
        var list = new List<PNote>();
        for (int t = 0; t < Ticks; ++t)
        {
            if (Notes[t] == 0) continue;
            int len = Holds[t] > 0 ? Holds[t] : 6;
            list.Add(new PNote { Start = t, Len = Math.Max(1, Math.Min(len, Ticks - t)), Pitch = Notes[t], Vel = Vel[t], Slide = (Flags[t] & 1) != 0, Swoop = Swoop[t], SwAt = SwAt[t], SwLen = SlideLen(t) });
        }
        return list;
    }

    /// <summary>Write the mono view of Poly back into the arrays: the lowest unmuted note at each start wins.</summary>
    public void SyncFromPoly()
    {
        if (Poly == null) return;
        Array.Clear(Notes); Array.Clear(Flags); Array.Clear(Holds); Array.Clear(Swoop); Array.Clear(SwAt); Array.Clear(SwLen); Array.Fill(Vel, (byte)100);
        foreach (var n in Poly.Where(n => !n.Mute && n.Start >= 0 && n.Start < Ticks).OrderBy(n => n.Start).ThenByDescending(n => n.Pitch))
        {
            Notes[n.Start] = (byte)Math.Clamp(n.Pitch, 1, 127);
            Flags[n.Start] = (byte)((n.Slide ? 1 : 0) | 2);
            Holds[n.Start] = (byte)Math.Clamp(n.Len, 1, 255);
            Vel[n.Start] = (byte)Math.Clamp(n.Vel, 1, 127);
            Swoop[n.Start] = (sbyte)Math.Clamp(n.Swoop, -24, 36);
            SwAt[n.Start] = (byte)Math.Clamp(n.SwAt, 0, Math.Max(0, Math.Min(254, n.Len - 1)));
            SwLen[n.Start] = (byte)Math.Clamp(n.SwLen, 1, 255);
        }
    }
}

/// <summary>One note in the piano roll, on the 96-ticks-per-bar grid.</summary>
public sealed class PNote
{
    public int Start, Len = 6, Pitch = 36, Vel = 100, Pan, Fine, Color;   // Vel 1..127, Pan -100..100, Fine -100..100 cents, Color 0..15
    /// <summary>The slide note, in semitones from Pitch (0 = none): the 808 glides there over 1/12 of a beat.</summary>
    public int Swoop;
    /// <summary>Round 63, FL Studio's way: the slide note is a note of its own: it starts SwAt ticks into the note and
    /// the glide takes SwLen ticks; the 808 stays at its pitch until the note ends.</summary>
    public int SwAt, SwLen = 2;
    public bool Slide, Mute, Sel;
    public int End => Start + Len;
    public PNote Copy() => (PNote)MemberwiseClone();
}

public sealed class Template
{
    public int Role, Kind; public int[] Hits; public double Weight = 1;
    public Template(int role, int kind, params int[] hits) { Role = role; Kind = kind; Hits = hits; }
}

/// <summary>
/// A genre for the generator: four scale degrees for its stock progression, its chord qualities, and how it
/// bends the paper's Density, Rolls and Slide. Written from the Bass Dragon pages the person supplied (the
/// original Bayse binary has no genre list of its own); the numbers are our own settings, marked so in the sheet.
/// </summary>
public sealed class Genre
{
    public string Name;
    public int[] Degrees;
    public bool[] Minor;          // one quality per degree
    public double Density = 1, Roll = 1, Slide = 1, Swing;
    public int Register;          // semitones added to the written line
    public Genre(string name, int[] deg, bool[] minor, double density, double roll, double slide, double swing = 0, int register = 0)
    { Name = name; Degrees = deg; Minor = minor; Density = density; Roll = roll; Slide = slide; Swing = swing; Register = register; }
}

public static class Gen
{
    public const int TPB = 96, BEAT = 24, LOW = 22, HIGH = 40;
    public static readonly string[] Sharps = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    public static readonly string[] Flats = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    static readonly int[] MajorSet = { 0, 2, 4, 5, 7, 9, 11 };
    static readonly double[] MajorProfile = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static readonly double[] MinorProfile = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    static readonly double[] PriorMinor = { .375, .012, .118, .108, .1, .195, .092 };
    static readonly double[] PriorMajor = { .192, .144, .096, .25, .115, .202, .01 };

    // Our own one-bar rhythms (role 1: odd bars, start on the one; 2: answers; 4: phrase ends). Kind 3 = a roll.
    public static readonly Template[] Templates =
    {
        new(1,0, 0), new(1,0, 0,36), new(1,1, 0,36,72), new(1,1, 0,24,60), new(1,1, 0,12,48,72),
        new(1,1, 0,36,48,84), new(1,1, 0,18,36,66,84), new(1,1, 0,36,54,72,84), new(1,1, 0,12,36,60,72,84),
        new(1,1, 0,12,24,48,60,72,84), new(1,1, 0,12,24,36,48,60,72,84),
        new(2,0, 12,48), new(2,1, 24,60,84), new(2,0, 36,72), new(2,0, 0,48), new(2,0, 48,84), new(2,0, 24),
        new(2,1, 12,36,72,84), new(2,1, 24,48,66,84), new(2,1, 6,36,60,72,90), new(2,1, 0,24,36,60,72,84),
        new(2,1, 12,24,36,48,60,72,84),
        new(4,1, 0,36,72,84), new(4,1, 0,24,48,72,84,90), new(4,1, 12,36,60,72,78,84,90), new(4,0, 0,48,72),
        new(4,1, 0,18,36,48,66,84),
        new(4,3, 0,36,72,76,80,84,88,92), new(4,3, 0,24,48,54,60,66,72,84), new(4,3, 0,36,64,68,72,76,80,84),
        new(4,3, 0,12,36,48,52,56,60,64,68,72,84), new(2,3, 24,48,51,54,57,60,72), new(1,3, 0,36,72,75,78,81,84),
        new(1,3, 0,36,40,44,48,72,84),
    };

    /// <summary>mulberry32, so the same seed gives the same line.</summary>
    public sealed class Rng
    {
        uint a;
        public Rng(uint seed) { a = seed; }
        public double Next()
        {
            unchecked
            {
                a += 0x6D2B79F5;
                uint t = (a ^ (a >> 15)) * (1 | a);
                t = (t + ((t ^ (t >> 7)) * (61 | t))) ^ t;
                return (t ^ (t >> 14)) / 4294967296.0;
            }
        }
    }

    public static string[] NamesFor(Key k)
    {
        int major = k.Minor ? (k.Pc + 3) % 12 : k.Pc;
        return new[] { 5, 10, 3, 8, 1, 6 }.Contains(major) ? Flats : Sharps;
    }
    public static string Label(Chord c, Key k) => NamesFor(k)[c.Pc] + Chord.Suffix[c.Type];
    public static string KeyName(Key k) => NamesFor(k)[k.Pc] + (k.Minor ? " minor" : " major");
    /// <summary>Octave numbering: 0 standard (middle C = C4), +1 FL Studio (C5), -1 Ableton/Logic (C3).</summary>
    public static int NameShift;
    /// <summary>A note's name as it lands in the DAW (the exported octave, MidiShift), as the plug-in names them.</summary>
    public static string NoteName(int n, Key k) => NamesFor(k)[n % 12] + ((n + MidiShift) / 12 - 1 + NameShift);

    public static int BarsOf(double seconds, double bpm) =>
        Math.Min(64, (int)Math.Pow(2, Math.Round(Math.Log2(Math.Max(1, seconds * bpm / 240)))));   // up to 64 bars (round 22)

    /// <summary>"Dusk 140 BPM F Min.wav" -> 140 and F minor.</summary>
    public static (int bpm, Key? key) ParseName(string name)
    {
        int bpm = 0; Key? key = null;
        var m = Regex.Match(name, @"(\d{2,3})\s*bpm", RegexOptions.IgnoreCase);
        if (!m.Success) m = Regex.Match(name, @"\b(\d{2,3})(?=\s+[A-G](?:#|b)?\s?(?:min|maj|m)\b)", RegexOptions.IgnoreCase);
        if (m.Success) bpm = int.Parse(m.Groups[1].Value);
        var k = Regex.Match(name, @"(?:^|[\s_\-\[(.])([A-G])\s?(#|b)?\s?(min(?:or)?|maj(?:or)?|m)(?=$|[\s_\-\])).])", RegexOptions.IgnoreCase);
        if (k.Success)
        {
            int pc = "C D EF G A B".IndexOf(char.ToUpper(k.Groups[1].Value[0]));
            if (k.Groups[2].Success) pc += k.Groups[2].Value == "#" ? 1 : -1;
            key = new Key { Pc = (pc + 12) % 12, Minor = !k.Groups[3].Value.StartsWith("maj", StringComparison.OrdinalIgnoreCase) };
        }
        return (bpm, key);
    }

    public static int[] ScaleOf(Key k)
    {
        int[] minor = { 0, 2, 3, 5, 7, 8, 10 };
        return (k.Minor ? minor : MajorSet).Select(d => (k.Pc + d) % 12).ToArray();
    }

    // ---------------------------------------------------------------- the loop: key and one chord per beat

    static void Fft(double[] re, double[] im)
    {
        int n = re.Length;
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { (re[i], re[j]) = (re[j], re[i]); (im[i], im[j]) = (im[j], im[i]); }
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            double ang = -2 * Math.PI / len, wr = Math.Cos(ang), wi = Math.Sin(ang);
            for (int i = 0; i < n; i += len)
            {
                double cr = 1, ci = 0;
                for (int j = 0; j < len / 2; ++j)
                {
                    int a = i + j, b = a + len / 2;
                    double tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
                }
            }
        }
    }

    static int PcOfFreq(double f) => ((((int)Math.Round(12 * Math.Log2(f / 440)) + 69) % 12) + 12) % 12;

    /// <summary>Hear a loop: chroma per beat, a bass vote per beat, beat loudness and 8th-note hits; then decide key and chords.</summary>
    public static LoopInfo Analyse(float[] x, int sr, double bpm, Key? givenKey)
    {
        double secs = x.Length / (double)sr;
        int bars = BarsOf(secs, bpm);
        int segs = bars * 4; double segLen = sr * 60.0 / bpm;
        var harm = new double[segs][]; var bass = new double[segs][];
        for (int i = 0; i < segs; ++i) { harm[i] = new double[12]; bass[i] = new double[12]; }
        int n = x.Length;

        // beat loudness
        var loud = new double[segs];
        for (int s = 0; s < segs; ++s)
        {
            int s0 = (int)(s * segLen), s1 = Math.Min(n, (int)((s + 1) * segLen)); double e = 0;
            for (int j = s0; j < s1; ++j) e += x[j] * x[j];
            loud[s] = s1 > s0 ? Math.Sqrt(e / (s1 - s0)) : 0;
        }
        double lm = Math.Max(1e-9, loud.Max());
        for (int s = 0; s < segs; ++s) loud[s] /= lm;

        // 8th-note hits: the 80 ms before each grid line against the 80 ms before those
        int end = Math.Min(n, (int)Math.Round(segs * segLen)), w80 = (int)(0.08 * sr), lead = (int)(0.01 * sr);
        var hits = new double[segs * 2];
        double Level(int from) { double e = 0; for (int j = from; j < from + w80; ++j) { int i = ((j % end) + end) % end; e += x[i] * x[i]; } return Math.Sqrt(e / w80); }
        if (end > 4 * w80) for (int e = 0; e < segs * 2; ++e) { int at = (int)Math.Round(e * segLen / 2) - lead; hits[e] = Math.Max(0, Level(at) - Level(at - w80)); }
        double hm = Math.Max(1e-9, hits.Max());
        for (int e = 0; e < hits.Length; ++e) hits[e] = Math.Round(hits[e] / hm * 100) / 100;

        // chroma: 16384-point Hann frames, hop 4096, spectral peaks 55..2500 Hz
        const int N = 16384;
        var win = new double[N]; for (int i = 0; i < N; ++i) win[i] = 0.5 - 0.5 * Math.Cos(2 * Math.PI * i / (N - 1));
        var pcOf = new int[N / 2];
        for (int k = 0; k < N / 2; ++k) { double f = k * (double)sr / N; pcOf[k] = k == 0 || f < 55 || f > 2500 ? -1 : PcOfFreq(f); }
        var re = new double[N]; var im = new double[N]; var mag = new double[N / 2];
        int limit = Math.Min(n, sr * 90);
        for (int start = 0; start < limit; start += N / 4)
        {
            int slot = (int)((start + 0.5 * N) / segLen);
            if (slot >= segs) break;
            for (int i = 0; i < N; ++i) { int j = start + i; re[i] = (j < n ? x[j] : 0) * win[i]; im[i] = 0; }
            Fft(re, im);
            for (int k = 1; k < N / 2; ++k) mag[k] = Math.Sqrt(re[k] * re[k] + im[k] * im[k]);
            for (int k = 2; k < N / 2 - 1; ++k)
            {
                int pc = pcOf[k];
                if (pc < 0 || mag[k] <= mag[k - 1] || mag[k] < mag[k + 1]) continue;
                harm[slot][pc] += mag[k];
            }
        }

        // bass: low-passed, decimated, one tuned DFT per note C1..B3 per 8th with harmonics summed in
        BassTrack(x, sr, Math.Min(n, (int)(segs * segLen)), segLen, bass);

        var a = Decide(harm, bass, loud, bpm, bars, givenKey);
        a.Hits = hits;
        return a;
    }

    static void BassTrack(float[] src, int sr, int n, double segLen, double[][] bass)
    {
        const int D = 8; double dsr = sr / (double)D;
        double k = 1 - Math.Exp(-2 * Math.PI * 1200 / sr), k2 = 1 - Math.Exp(-2 * Math.PI * 250 / sr);
        int m = n / D; var x = new double[m]; var y = new double[m];
        double a = 0, b = 0, c = 0, d = 0, a2 = 0, b2 = 0, c2 = 0, d2 = 0; int jj = 0;
        for (int i = 0; i < n && jj < m; ++i)
        {
            double s = src[i];
            a += (s - a) * k; b += (a - b) * k; c += (b - c) * k; d += (c - d) * k;
            a2 += (s - a2) * k2; b2 += (a2 - b2) * k2; c2 += (b2 - c2) * k2; d2 += (c2 - d2) * k2;
            if (i % D == D - 1) { x[jj] = d; y[jj++] = d2; }
        }
        int notes = 48;
        var T = new int[notes]; var wr = new double[notes]; var wi = new double[notes]; var g = new double[notes];
        for (int q = 0; q < notes; ++q)
        {
            double f = 32.703 * Math.Pow(2, q / 12.0);
            T[q] = (int)Math.Round(Math.Min(0.8, Math.Max(0.1, 24 / f)) * dsr);
            wr[q] = Math.Cos(2 * Math.PI * f / dsr); wi[q] = -Math.Sin(2 * Math.PI * f / dsr);
            g[q] = Math.Max(0.2, 1 - f / 300);
        }
        double eighth = segLen / 2 / D; var level = new double[bass.Length]; var mg = new double[notes];
        double[] posW = { 1, .6 };
        for (int e = 0; ; ++e)
        {
            int start = (int)Math.Round(e * eighth), seg = e / 2;
            if (seg >= bass.Length || start >= m) break;
            double en = 0; int cnt = 0;
            for (int i = start; i < Math.Min(m, (int)Math.Round((e + 1) * eighth)); ++i) { en += y[i] * y[i]; ++cnt; }
            level[seg] = Math.Max(level[seg], Math.Sqrt(en / Math.Max(1, cnt)));
            Array.Clear(mg);
            for (int q = 0; q < notes; ++q)
            {
                int want = Math.Min(T[q], (int)Math.Round(2 * eighth)), from = Math.Max(0, start + (int)Math.Round(eighth / 2) - (want >> 1)), len = Math.Min(want, m - from);
                if (len < want / 2 || len <= 1) continue;
                double r = 0, ii = 0, ws = 0, cr = 1, ci = 0;
                for (int i = 0; i < len; ++i)
                {
                    double w = 0.5 - 0.5 * Math.Cos(2 * Math.PI * i / len), sw = x[from + i] * w;
                    r += sw * cr; ii += sw * ci; ws += w;
                    double t = cr * wr[q] - ci * wi[q]; ci = cr * wi[q] + ci * wr[q]; cr = t;
                }
                mg[q] = Math.Sqrt(r * r + ii * ii) / ws;
            }
            var v = new double[12];
            for (int q = 0; q < 24; ++q)
            {
                double tot = mg[q] + .5 * mg[q + 12] + .3 * mg[Math.Min(notes - 1, q + 19)] + .2 * mg[q + 24];
                v[q % 12] += tot * Math.Min(1, 3 * mg[q] / (tot > 0 ? tot : 1)) * g[q];
            }
            for (int i = 0; i < 12; ++i) bass[seg][i] += v[i] * posW[e % 2];
        }
        double loudest = Math.Max(1e-12, level.Max());
        for (int s = 0; s < bass.Length; ++s)
        {
            double top = bass[s].Max(); if (top <= 0) top = 1;
            double gg = Math.Min(1, level[s] / (0.35 * loudest));
            for (int i = 0; i < 12; ++i) bass[s][i] = bass[s][i] / top * gg;
        }
    }

    static double Corr(double[] x, double[] y)
    {
        double mx = x.Average(), my = y.Average(), sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i) { sxy += (x[i] - mx) * (y[i] - my); sxx += (x[i] - mx) * (x[i] - mx); syy += (y[i] - my) * (y[i] - my); }
        return sxy / Math.Sqrt(sxx * syy + 1e-12);
    }

    static (Key key, int[] scale) KeyOf(double[] total, double[] low)
    {
        double tmax = Math.Max(1e-12, total.Max());
        var tn = total.Select(v => v / tmax).ToArray();
        int bestSet = 0; double bestScore = -1e9;
        for (int p = 0; p < 12; ++p)
        {
            var set = MajorSet.Select(d => (p + d) % 12).ToArray();
            double sc = 0;
            for (int i = 0; i < 12; ++i) sc += (set.Contains(i) ? 1 : -1.4) * tn[i];
            var rotMaj = Enumerable.Range(0, 12).Select(i => total[(p + i) % 12]).ToArray();
            var rotMin = Enumerable.Range(0, 12).Select(i => total[(set[5] + i) % 12]).ToArray();
            sc += 0.3 * Math.Max(Corr(rotMaj, MajorProfile), Corr(rotMin, MinorProfile));
            if (sc > bestScore) { bestScore = sc; bestSet = p; }
        }
        var s7 = MajorSet.Select(d => (bestSet + d) % 12).ToArray();
        double lmx = Math.Max(1e-12, low.Max());
        int tonic = s7[5]; double bestT = -1e9;
        for (int i = 0; i < 7; ++i)
        {
            double sc = .8 * low[s7[i]] / lmx + (i == 5 ? 1 : i == 0 ? .4 : 0);
            if (sc > bestT) { bestT = sc; tonic = s7[i]; }
        }
        int from = Array.IndexOf(s7, tonic);
        var scale = Enumerable.Range(0, 7).Select(i => s7[(from + i) % 7]).ToArray();
        return (new Key { Pc = tonic, Minor = (scale[2] - tonic + 12) % 12 == 3 }, scale);
    }

    struct Cand { public int R, T, F, Deg; public bool Major; }

    static LoopInfo Decide(double[][] harm, double[][] bass, double[] loud, double bpm, int bars, Key? given)
    {
        var total = new double[12]; var low = new double[12];
        for (int s = 0; s < harm.Length; ++s)
        {
            double hm = harm[s].Max(); if (hm <= 0) hm = 1;
            for (int i = 0; i < 12; ++i) { total[i] += harm[s][i] / hm + bass[s][i] * bass[s][i]; low[i] += bass[s][i] * bass[s][i]; }
        }
        Key key; int[] scale;
        if (given.HasValue) { key = given.Value; scale = ScaleOf(key); }
        else (key, scale) = KeyOf(total, low);

        var cands = new List<Cand>();
        for (int i = 0; i < 7; ++i) cands.Add(new Cand { R = scale[i], T = scale[(i + 2) % 7], F = scale[(i + 4) % 7], Deg = i });
        if (key.Minor) cands.Add(new Cand { R = scale[4], T = (scale[4] + 4) % 12, F = scale[1], Deg = 4, Major = true });
        for (int pc = 0; pc < 12; ++pc) if (!scale.Contains(pc)) cands.Add(new Cand { R = pc, T = (pc + 4) % 12, F = (pc + 7) % 12, Deg = -1, Major = true });
        var prior = key.Minor ? PriorMinor : PriorMajor; double pm = prior.Max();

        int n = harm.Length, m = cands.Count;
        var E = new double[n][];
        for (int s = 0; s < n; ++s)
        {
            E[s] = new double[m];
            double hm = harm[s].Max(); if (hm <= 0) hm = 1;
            double g = Math.Min(1, loud[s] / 0.35);
            if (harm[s].Sum() < 1e-6) continue;
            for (int j = 0; j < m; ++j)
            {
                var c = cands[j];
                E[s][j] = g * (harm[s][c.R] / hm + .6 * harm[s][c.T] / hm + .8 * harm[s][c.F] / hm + 3.5 * bass[s][c.R] + (c.Deg < 0 ? -.3 : .5 * prior[c.Deg] / pm));
            }
        }
        var score = new double[n][]; var back = new int[n][];
        for (int s = 0; s < n; ++s) { score[s] = new double[m]; back[s] = new int[m]; }
        for (int j = 0; j < m; ++j) score[0][j] = E[0][j];
        for (int s = 1; s < n; ++s)
        {
            double cost = s % 4 == 0 ? .3 : s % 2 == 0 ? .6 : 1;
            for (int j = 0; j < m; ++j)
            {
                double best = -1e9; int bi = 0;
                for (int i = 0; i < m; ++i) { double v = score[s - 1][i] - (cands[i].R == cands[j].R ? 0 : cost); if (v > best) { best = v; bi = i; } }
                score[s][j] = best + E[s][j]; back[s][j] = bi;
            }
        }
        int jb = 0;
        for (int i = 1; i < m; ++i) if (score[n - 1][i] > score[n - 1][jb]) jb = i;
        var chords = new Chord[n];
        for (int s = n - 1; s >= 0; --s) { var c = cands[jb]; chords[s] = new Chord { Pc = c.R, Minor = !c.Major && (c.T - c.R + 12) % 12 == 3 }; jb = back[s][jb]; }
        return new LoopInfo { Bpm = bpm, Bars = bars, Key = key, Chords = chords };
    }

    /// <summary>
    /// For a capture (no file name to read): the tempo from the onset envelope (10 ms hops, rises in log energy),
    /// whose autocorrelation is summed at 1, 2 and 4 beats for 70..180 BPM, folded into 85..170 (trap reads as
    /// 140, not 70). Also where the first clear hit is, so the line starts with the music. Our own; the original
    /// gets tempo from the DAW or the file name.
    /// </summary>
    public static (double bpm, int start) Tempo(float[] x, int sr)
    {
        int hop = sr / 100, n = x.Length / hop;
        if (n < 300) return (140, 0);
        var e = new double[n];
        for (int i = 0; i < n; ++i) { double s = 0; for (int j = i * hop; j < (i + 1) * hop; ++j) s += x[j] * x[j]; e[i] = Math.Log(1e-9 + s / hop); }
        var on = new double[n];
        for (int i = 1; i < n; ++i) on[i] = Math.Max(0, e[i] - e[i - 1]);
        double mean = on.Average(); for (int i = 0; i < n; ++i) on[i] = Math.Max(0, on[i] - mean);
        double Ac(double lag)
        {
            int l0 = (int)lag; double fr = lag - l0, s = 0;
            for (int i = 0; i + l0 + 1 < n; ++i) s += on[i] * (on[i + l0] * (1 - fr) + on[i + l0 + 1] * fr);
            return s;
        }
        double bestBpm = 140, best = -1;
        for (double bpm = 70; bpm <= 180; bpm += 0.5)
        {
            double beat = 6000 / bpm;   // hops per beat
            double s = Ac(beat) + .5 * Ac(2 * beat) + .25 * (4 * beat < n / 2 ? Ac(4 * beat) : 0);
            if (s > best) { best = s; bestBpm = bpm; }
        }
        while (bestBpm < 85) bestBpm *= 2;
        while (bestBpm > 170) bestBpm /= 2;
        // where the bars start: the beat phase whose grid catches the most onsets, then of its four beats the one
        // whose bar lines are hit hardest (the downbeat); the first such line in the capture is the start
        bestBpm = Math.Round(bestBpm);
        double B = 6000 / bestBpm; int steps = (int)Math.Ceiling(B);
        double Comb(double ph, double every) { double s = 0; for (double t = ph; t < n - 1; t += every) { int k = (int)Math.Round(t); s += on[Math.Min(n - 1, k)] + .5 * (k > 0 ? on[k - 1] : 0) + .5 * on[Math.Min(n - 1, k + 1)]; } return s; }
        double bestPh = 0, bs = -1;
        for (int p = 0; p < steps; ++p) { double s = Comb(p, B); if (s > bs) { bs = s; bestPh = p; } }
        double barPh = bestPh, bb = -1;
        for (int q = 0; q < 4; ++q) { double ph = bestPh + q * B, s = Comb(ph, 4 * B); if (s > bb) { bb = s; barPh = ph; } }
        while (barPh - 4 * B >= 0) barPh -= 4 * B;
        return (bestBpm, Math.Max(0, (int)Math.Round(barPh * hop) - hop / 2));
    }

    /// <summary>
    /// A capture starts anywhere in the music: find the tempo and the beat grid, then pick which of the four beats
    /// is the bar line, so chord changes land on bar lines the way they do in records (ties: the hardest-hit beat).
    /// Returns the loop and the audio from the chosen bar line on.
    /// </summary>
    public static LoopInfo AnalyseCapture(float[] raw, int sr)
    {
        var (tempo, start) = Tempo(raw, sr);
        double beatLen = sr * 60.0 / tempo;
        var first = Analyse(raw.Skip(start).ToArray(), sr, tempo, null);
        var changes = new int[4];
        for (int q = 1; q < first.Chords.Length; ++q) if (first.Chords[q].Pc != first.Chords[q - 1].Pc || first.Chords[q].Minor != first.Chords[q - 1].Minor) changes[q % 4]++;
        int shift = 0;
        for (int q = 1; q < 4; ++q) if (changes[q] > changes[shift]) shift = q;
        var audio = raw.Skip(start + (int)Math.Round(shift * beatLen)).ToArray();
        var a = shift == 0 ? first : Analyse(audio, sr, tempo, null);
        a.Audio = audio;
        return a;
    }

    /// <summary>The 30 genre families plus a fusion setting, as read from the Bass Dragon pages: name, four-bar
    /// progression (scale degrees), chord qualities, and how each bends Density/Rolls/Slide. Our own numbers.</summary>
    public static readonly Genre[] Genres =
    {
        new("Hip Hop",         new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.00, 1.00, 0.90, 14),
        // West Coast (the person's request, round 17): a laid-back minor bounce (i, iv, bVII, bVI) with long gliding
        // slides, off-beat stabs and few rolls, swung and sitting a step lower. Our own numbers, no artist's material.
        new("West Coast",      new[] { 0, 5, 10, 8 },  new[] { true, true, false, false },  1.12, 0.65, 1.40, 20, -2),
        new("Trap",            new[] { 0, 10, 5, 3 },  new[] { true, false, false, false }, 1.18, 1.55, 0.55,  2),
        new("Drill",           new[] { 0, 8, 3, 10 },  new[] { true, false, false, false }, 1.12, 1.30, 1.35,  0),
        new("Phonk",           new[] { 0, 3, 5, 4 },   new[] { true, false, false, true },  1.05, 1.20, 0.80,  8),
        new("R&B",             new[] { 0, 5, 1, 4 },   new[] { true, false, false, true },  0.85, 0.75, 1.10, 18),
        new("Pop",             new[] { 0, 4, 5, 3 },   new[] { false, true, false, true },  0.95, 0.90, 0.70, 20),
        new("House",           new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.00, 0.70, 0.80,  6),
        new("Tech House",      new[] { 0, 3, 5, 4 },   new[] { true, false, false, true },  1.15, 0.85, 0.70, 10),
        new("Techno",          new[] { 0, 0, 5, 5 },   new[] { true, true, false, false },  1.20, 0.50, 0.60,  0),
        new("Trance",          new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.10, 0.70, 0.60, 16),
        new("Drum & Bass",     new[] { 0, 10, 8, 5 },  new[] { true, false, false, false }, 1.25, 1.10, 0.65,  4),
        new("Dubstep",         new[] { 0, 3, 8, 10 },  new[] { true, false, false, false }, 1.05, 1.30, 0.95, 12),
        new("Future Bass",     new[] { 0, 8, 5, 3 },   new[] { true, false, false, false }, 0.95, 1.00, 0.85, 24),
        new("Jersey Club",     new[] { 0, 5, 0, 3 },   new[] { true, false, true, false },  1.30, 1.60, 0.50,  0),
        new("Garage",          new[] { 0, 5, 3, 8 },   new[] { true, false, false, false }, 1.05, 1.15, 0.75, 10),
        new("Grime",           new[] { 0, 10, 5, 3 },  new[] { true, false, false, false }, 1.15, 1.10, 0.60,  2),
        new("Afrobeats",       new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.02, 0.95, 0.80, 12),
        new("Dancehall",       new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.00, 1.10, 0.85, 10),
        new("Reggaeton",       new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.08, 1.05, 0.75,  8),
        new("Latin",           new[] { 0, 5, 1, 4 },   new[] { true, false, false, true },  1.00, 1.20, 0.90, 12),
        new("Funk",            new[] { 0, 3, 5, 4 },   new[] { true, false, false, true },  1.15, 1.35, 0.85, 14),
        new("Disco",           new[] { 0, 4, 5, 3 },   new[] { false, true, false, true },  1.05, 0.85, 0.70, 12),
        new("Soul",            new[] { 0, 5, 1, 4 },   new[] { true, false, false, true },  0.90, 0.80, 1.00, 18),
        new("Gospel",          new[] { 0, 4, 5, 0 },   new[] { false, true, false, false }, 0.95, 1.00, 0.95, 20),
        new("Jazz",            new[] { 0, 5, 1, 4 },   new[] { true, false, false, true },  0.95, 1.45, 1.15, 18),
        new("Lo-Fi",           new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  0.75, 0.70, 1.05, 16),
        new("Ambient",         new[] { 0, 3, 5, 4 },   new[] { true, false, false, true },  0.55, 0.60, 1.20, 24),
        new("Rock & Metal",    new[] { 0, 3, 5, 4 },   new[] { true, false, false, true },  1.10, 0.75, 0.60, 12),
        new("Country",         new[] { 0, 4, 5, 3 },   new[] { false, true, false, true },  0.90, 0.80, 0.65, 22),
        new("Synthwave",       new[] { 0, 5, 3, 4 },   new[] { true, false, false, true },  1.00, 0.90, 0.75, 12),
        // round 17, the person's list (genres named on 808 Finder 2's page; our own numbers):
        // Rage - busy, distorted, hard slides; Plugg - airy, sparse, long notes; Detroit - bouncy, fast, choppy;
        // Boom Bap - straight, swung and steady, hardly any rolls or slides
        new("Rage",            new[] { 0, 8, 10, 3 },  new[] { true, false, false, false }, 1.30, 1.45, 1.20,  0),
        new("Plugg",           new[] { 0, 3, 8, 10 },  new[] { true, false, false, false }, 0.75, 0.80, 1.05, 10),
        new("Detroit",         new[] { 0, 10, 8, 7 },  new[] { true, false, false, true },  1.35, 1.20, 0.00,  4),
        new("Boom Bap",        new[] { 0, 5, 3, 7 },   new[] { true, true, false, true },   0.95, 0.35, 0.40, 26),
        // round 27, the person's request: Baton Rouge - Louisiana street rap; dark minor (i, bVI, iv, v), hard 808s
        // that slide down into the next hit, busy rolls under sparse piano. Our own numbers, no artist's material.
        new("Baton Rouge",     new[] { 0, 8, 5, 7 },   new[] { true, false, true, true },   1.15, 1.35, 0.00,  4),
        new("??? Fusion",      new[] { 0, 6, 1, 7 },   new[] { true, false, false, true },  1.10, 1.40, 1.30, 10),
        // round 63: Memphis gets its own genre (its MIDIs had gone to Phonk); added last so saved lines keep theirs
        new("Memphis",         new[] { 0, 1, 3, 8 },   new[] { true, false, false, false }, 1.00, 1.05, 0.35,  6),
    };

    /// <summary>The tempo each genre usually lives at (low, high, the tempo a new line starts at) and a one-line
    /// lesson about why. These are common production conventions, not read from Bayse (it has no genre list).</summary>
    public static readonly Dictionary<string, (int Lo, int Hi, int Typical, string Lesson)> Tempos = new()
    {
        ["Hip Hop"]      = (85, 100, 92,  "Head-nod speed: the kick lands on 1 and 3 and the 808 has room to ring out between hits."),
        ["West Coast"]   = (88, 100, 94,  "G-funk rides slow and swung so long gliding 808s and whistles can stretch across the bar."),
        ["Trap"]         = (130, 150, 140, "Written fast so the hats can roll in 1/32s, but the drums feel half-time (like 70 BPM)."),
        ["Drill"]        = (138, 145, 142, "Sliding 808s and triplet hats over a half-time bounce; the snare sits late on beat 4."),
        ["Phonk"]        = (125, 145, 135, "Memphis cowbells and distorted 808s; drift phonk pushes the top end of the range."),
        ["R&B"]          = (60, 90, 75,   "Slow and smooth so the vocals breathe; the 808 holds long under the chords."),
        ["Pop"]          = (100, 130, 118, "Radio pop sits in the walking-to-dancing zone; the bass follows the chord roots."),
        ["House"]        = (118, 128, 124, "Four-on-the-floor: a kick on every beat, the bass in the gaps between kicks."),
        ["Tech House"]   = (124, 128, 126, "Tight, rolling bass grooves locked to the kick, a touch faster than deep house."),
        ["Techno"]       = (125, 140, 132, "Driving and hypnotic; one bass note repeated with small changes over many bars."),
        ["Trance"]       = (135, 142, 138, "Rolling off-beat bass under long builds and big chord breakdowns."),
        ["Drum & Bass"]  = (170, 176, 174, "Breakbeats at full speed while the sub-bass moves at half the pace underneath."),
        ["Dubstep"]      = (138, 142, 140, "Written at 140 but felt half-time: the snare on beat 3 leaves room for the wobble."),
        ["Future Bass"]  = (130, 160, 150, "Half-time drums with big side-chained chords; the bass pumps with the kick."),
        ["Jersey Club"]  = (130, 145, 140, "Bouncy triplet kick patterns and chopped vocals; the 808 hits short and often."),
        ["Garage"]       = (130, 136, 132, "UK garage skips: shuffled 2-step drums and a bouncing, swung bass line."),
        ["Grime"]        = (138, 142, 140, "Hard, square bass stabs at 140 with lots of space for the MC."),
        ["Afrobeats"]    = (95, 115, 105, "A rolling, syncopated groove; the bass dances around the kick instead of on it."),
        ["Dancehall"]    = (90, 110, 100, "The dembow-style riddim bounces; the bass answers the kick on the off-beats."),
        ["Reggaeton"]    = (88, 100, 95,  "The dembow beat (boom, ch-boom, chick) with the 808 locked to the kick."),
        ["Latin"]        = (90, 120, 100, "Latin pop and urbano grooves; the bass plays syncopated tumbao-style figures."),
        ["Funk"]         = (100, 120, 110, "Everything on the one: busy, syncopated bass with ghost notes and slides."),
        ["Disco"]        = (110, 125, 120, "Octave-jumping bass on a steady four-on-the-floor kick."),
        ["Soul"]         = (70, 100, 85,  "Warm and steady; the bass walks between chord tones under the vocal."),
        ["Gospel"]       = (70, 100, 84,  "Big chord changes and runs; the bass moves with the organ's left hand."),
        ["Jazz"]         = (80, 140, 110, "Swing feel; a walking bass plays a note on every beat through the changes."),
        ["Lo-Fi"]        = (70, 90, 80,   "Dusty and laid back; lazy swung drums and soft, round bass notes."),
        ["Ambient"]      = (60, 90, 70,   "Barely any pulse: long sustained bass tones that swell and fade."),
        ["Rock & Metal"] = (100, 160, 130, "The bass doubles the guitar riff, tight with the kick drum."),
        ["Country"]      = (85, 120, 100, "The bass alternates root and fifth on the beat, the classic boom-chick."),
        ["Synthwave"]    = (80, 118, 100, "Eighties driving bass: steady 8th notes pulsing under gated drums."),
        ["Rage"]         = (140, 165, 150, "Loud, distorted synths and hard-sliding 808s; fast and chaotic on purpose."),
        ["Plugg"]        = (140, 160, 150, "Airy bells and sparse, long 808 notes; the speed hides in the hats."),
        ["Detroit"]      = (170, 190, 180, "Written fast (170-190): a 3-3-2 bounce on the dotted quarter, one long 808 a chord, no slides."),
        ["Boom Bap"]     = (85, 95, 90,   "Dusty sampled drums with a hard snare on 2 and 4; the bass stays simple and steady."),
        ["Baton Rouge"]  = (140, 210, 162, "Louisiana: Baton Rouge street rap and New Orleans bounce (the Triggerman beat, written double time), legato 808s, no slides."),
        ["??? Fusion"]   = (80, 170, 128, "Anything goes: genres mixed together, so any tempo can work."),
        ["Memphis"]      = (125, 160, 140, "Dark Memphis rap: cowbells and a heavy, ringing 808 that bounces on the kick in a phrygian minor."),
    };

    public static (int Lo, int Hi, int Typical, string Lesson) TempoOf(int genre)
    {
        var name = Genres[Math.Clamp(genre, 0, Genres.Length - 1)].Name;
        return Tempos.TryGetValue(name, out var t) ? t : (80, 160, 120, "");
    }

    static bool ChordMinor(Key k, int degree)
    {
        int d = ((degree % 12) + 12) % 12;
        if (k.Minor) return d == 0 || d == 3 || d == 5 || d == 7 || d == 10;
        return d == 2 || d == 4 || d == 9 || d == 11;
    }

    /// <summary>The stock progression a genre suggests, one chord per beat, in a chosen key and length.</summary>
    public static LoopInfo Stock(Key key, int bars, int genre, double bpm = 140)
    {
        var gr = Genres[Math.Clamp(genre, 0, Genres.Length - 1)];
        bars = Math.Clamp(bars, 1, 256);
        int phrase = bars >= 8 ? 8 : 4;   // the stock progression is a 4- or 8-bar phrase, repeated to fill longer loops
        var chords = new Chord[bars * 4];
        for (int b = 0; b < bars; ++b)
        {
            int step = gr.Degrees[b % 4];
            bool minor = gr.Minor[b % 4];
            if (phrase == 8 && b % 8 == 7) { step = 7; minor = ChordMinor(key, 7); }
            int pc = (key.Pc + step) % 12;
            for (int q = 0; q < 4; ++q) chords[b * 4 + q] = new Chord { Pc = pc, Type = minor ? 1 : 0, At = 0 };
        }
        return new LoopInfo { Name = gr.Name, Bpm = bpm, Bars = bars, Key = key, Chords = chords };
    }

    /// <summary>A loop to start from before one is dropped: four bars in F minor at 140 BPM.</summary>
    public static LoopInfo Demo()
    {
        var k = new Key { Pc = 5, Minor = true };
        (int pc, bool min)[] prog = { (5, true), (1, false), (3, false), (0, true) };   // Fm, Db, Eb, Cm
        var chords = new Chord[16];
        for (int b = 0; b < 4; ++b) for (int q = 0; q < 4; ++q) chords[b * 4 + q] = new Chord { Pc = prog[b].pc, Minor = prog[b].min };
        return new LoopInfo { Name = "Demo progression", Bpm = 140, Bars = 4, Key = k, Chords = chords };
    }

    // ---------------------------------------------------------------- the 808 line

    public static Line Write(LoopInfo a, double stops, double slide, double rolls, uint seed, int genre = 0, int flavour = 0, Rhythm rhythm = null)
    {
        var r = new Rng(seed);
        var gr = Genres[Math.Clamp(genre, 0, Genres.Length - 1)];
        int bars = a.Bars, ticks = bars * TPB;
        var line = new Line(ticks);
        double fast = Math.Clamp((a.Bpm - 100) / 24, 0, 1);
        double target = (1 + 8 * Math.Pow(stops / 100, 2) + .9 * (1 - fast)) * gr.Density;
        double rollP = Math.Clamp(rolls / 100 * gr.Roll, 0, .95);
        double slideP = Math.Clamp(Math.Pow(slide / 100, 2.6) * (a.Bpm >= 120 ? 1 : .5) * gr.Slide, 0, .98);

        // register: roots from C1, A#/B drop an octave when that keeps the roots together
        var pcs = a.Chords.Select(c => c.Pc).Distinct().ToArray();
        int SpanFrom(int f) { var ns = pcs.Select(pc => f + ((pc - f) % 12 + 12) % 12).ToArray(); return ns.Max() - ns.Min(); }
        int floor = 24;
        foreach (int f in new[] { 23, 22 }) if (SpanFrom(f) <= SpanFrom(floor) - 3) floor = f;
        var lowPc = new HashSet<int>(new[] { 10, 11 }.Where(pc => 12 + pc >= floor));
        foreach (int pc in new[] { 10, 11 })
        {
            var others = pcs.Where(p => p != pc).Select(p => 24 + p).ToArray();
            double share = a.Chords.Count(c => c.Pc == pc) / (double)a.Chords.Length;
            if (share >= .75 || (share > 0 && others.Length > 0 && others.Min() >= 27 && others.Min() - (12 + pc) <= 5)) lowPc.Add(pc);
        }
        int StartOf(int q) => q * BEAT + (q > 0 ? a.Chords[q].At : 0);
        double meanHit = a.Hits != null && a.Hits.Length > 0 ? a.Hits.Average() : 0;

        double Fit(Template t, int[] at)
        {
            double s = 0; int cnt = 0;
            foreach (int b in at)
            {
                if (b >= bars) continue;
                ++cnt;
                for (int q = 4 * b + 1; q < 4 * b + 4 && q < a.Chords.Length; ++q)
                {
                    if (a.Chords[q].Pc == a.Chords[q - 1].Pc) continue;
                    int c = StartOf(q) - b * TPB;
                    s += t.Hits.Any(h => h == c || h == c - 12) ? 1.2 : -1.2;
                }
                if (a.Hits != null) foreach (int h in t.Hits) if (h % 12 == 0 && 8 * b + h / 12 < a.Hits.Length) s += .6 * (a.Hits[8 * b + h / 12] - meanHit);
            }
            return cnt > 0 ? Math.Exp(s / cnt) : 1;
        }
        Template Pick(int role, bool roll, double nudge, Func<Template, bool> ok, int[] at)
        {
            if (roll) nudge += 3;
            var pool = Templates.Where(t => t.Role == role && (roll ? t.Kind == 3 : t.Kind != 3)).ToList();
            if (ok != null) { var f = pool.Where(ok).ToList(); if (f.Count > 0) pool = f; }
            if (pool.Count == 0) pool = Templates.Where(t => roll ? t.Kind == 3 : t.Kind != 3).ToList();
            var mass = pool.Select(t => t.Weight * Fit(t, at)).ToArray();
            var count = new Dictionary<int, double>();
            for (int i = 0; i < pool.Count; ++i) count[pool[i].Hits.Length] = count.GetValueOrDefault(pool[i].Hits.Length) + mass[i];
            var w = pool.Select((t, i) => Math.Exp(-Math.Abs(t.Hits.Length - target - nudge) / 1.1) * mass[i] / count[t.Hits.Length]).ToArray();
            double x = r.Next() * w.Sum();
            for (int i = 0; i < w.Length; ++i) if ((x -= w[i]) < 0) return pool[i];
            return pool[^1];
        }

        var empty = new Template(2, 0);
        double uB = r.Next();
        bool still = Enumerable.Range(1, a.Chords.Length - 1).Count(i => a.Chords[i].Pc != a.Chords[i - 1].Pc) < bars / 2.0;
        bool OnOne(Template t) => t.Hits.Length > 0 && t.Hits[0] == 0;
        bool Late(Template t) => t.Hits.Length > 0 && t.Hits[0] != 0;
        var A = Pick(1, false, still ? 0 : -.5, t => OnOne(t) && t.Hits.Length <= target + 3, new[] { 0, 2, 4, 6 });
        var B = uB < .1 * (1 - stops / 100) ? empty : uB < .2 ? A : Pick(2, false, -1, null, new[] { 1, 5 });
        if (still && A.Hits.Length + B.Hits.Length < 3) B = Pick(2, false, 0, t => Late(t) && t.Hits.Length >= 2, new[] { 1, 5 });
        bool SameChord(int bar) => bar * 4 < a.Chords.Length && a.Chords[bar * 4].Pc == a.Chords[bar * 4 - 1].Pc;
        if (B.Hits.Length == 1 && OnOne(B) && (SameChord(1) || SameChord(5))) B = Pick(2, false, -1, Late, new[] { 1, 5 });
        double uC = r.Next();
        var C = uC < rollP ? Pick(4, true, 0, null, new[] { 3 }) : uC < rollP + (1 - rollP) * .5 && B.Hits.Length > 0 ? B : Pick(4, false, 0, null, new[] { 3 });
        var Dd = Pick(4, r.Next() < Math.Min(1, rollP * 1.5), 2, null, new[] { 7 });
        if (C.Hits.Length < 2) C = Pick(4, false, 0, t => t.Hits.Length >= 2, new[] { 3 });
        // Drill: its own 8th-note rhythms (from the person's Jay Cactus and drill 808 MIDI, as the plugin writes
        // them): a long note on the one, the movement late in the bar, the odd 16th push; DENSITY picks how busy
        bool drill = gr.Name == "Drill", baton = gr.Name == "Baton Rouge", detroit = gr.Name == "Detroit";
        var stylePats = drill ? DrillPats : baton ? BatonCalls : detroit ? DetroitCalls : null;
        if (stylePats != null)
        {
            var DrillPats = stylePats;   // the genre's own one-bar rhythms (drill, or Baton Rouge's bounce)
            int np = DrillPats.Length;
            int bi = Math.Clamp((int)Math.Round(Math.Clamp(stops / 100 * gr.Density, 0, 1) * (np - 1)), 0, np - 1);
            Template At(int i) => new(1, 1, DrillPats[Math.Clamp(i, 0, np - 1)].ToArray());
            int Jit2() { double u = r.Next(); return u < .2 ? -2 : u < .4 ? -1 : u < .6 ? 1 : u < .75 ? 2 : 0; }
            A = At(bi); B = At(bi + Jit2()); C = At(bi + Jit2()); Dd = At(Math.Min(np - 1, bi + 1 + (r.Next() < .4 ? 1 : 0)));
            void Vary(Template t, bool fill)
            {
                var h = t.Hits.ToList();
                if (h.Count > 1 && r.Next() < .35)
                {
                    int k = Math.Min(h.Count - 1, 1 + (int)(r.Next() * (h.Count - 1)));
                    int to = h[k] + (r.Next() < .5 ? -6 : 6);
                    if (to > 0 && to < TPB && !h.Contains(to)) h[k] = to;
                }
                if (fill && r.Next() < .45) { int pu = r.Next() < .5 ? 90 : 84; if (!h.Contains(pu)) h.Add(pu); }
                if (h.Count > 2 && r.Next() < .15) h.RemoveAt(1 + (int)(r.Next() * (h.Count - 1)) % (h.Count - 1));
                h.Sort(); t.Hits = h.ToArray();
            }
            if (baton || detroit)
            {
                // call and answer (round 54, as the plug-in, from the person's Warpath MIDI): answers after the calls,
                // the 8th bar a fill; the density picks how busy each part is
                var ans = baton ? BatonAnswers : DetroitAnswers; var fil = baton ? BatonFills : DetroitFills;
                double dens = Math.Clamp(stops / 100 * gr.Density, 0, 1);
                Template From(int[][] v, int jit) => new(1, 1, v[Math.Clamp((int)Math.Round(dens * (v.Length - 1)) + jit, 0, v.Length - 1)].ToArray());
                B = From(ans, 0); C = From(ans, r.Next() < .5 ? 1 : -1); Dd = From(fil, r.Next() < .4 ? 1 : 0);
            }
            else { Vary(B, false); Vary(C, false); Vary(Dd, true); }
            slideP = baton || detroit ? 0 : Math.Clamp(slideP * 1.4, 0, .98);
        }
        var order = new[] { A, B, A, C, A, B, A, Dd };

        if (flavour == 1) { slideP = Math.Clamp(slideP * 1.6 + .08, 0, .98); rollP = Math.Clamp(rollP * 1.3, 0, .95); }
        if (baton || detroit) slideP = 0;   // their 808s never glide (the person's MIDI)
        bool useRhythm = rhythm != null && rhythm.Ticks > 0 && rhythm.Hits.Count > 0;
        bool onBeat = useRhythm && rhythm.FromBeat;   // a captured beat's kick: the 808 hits there and nowhere else
        // 1. rhythm: the genre's templates, or a real rhythm (the person's MIDI kits for the genre, or the kick of the
        // captured beat) so the 808 lands where that genre's 808s land, KNOKK after KNOKK
        var hit = new bool[ticks];
        if (useRhythm)
        {
            for (int start = 0; start < ticks; start += rhythm.Ticks)
                foreach (int h in rhythm.Hits) if (h >= 0 && start + h < ticks) hit[start + h] = true;
            if (!rhythm.FromBeat)
                for (int t = 0; t < ticks; ++t)
                    if (hit[t] && t % TPB != 0 && r.Next() < .08 * (1 - stops / 200))
                    { hit[t] = false; int to = t + (r.Next() < .5 ? 6 : -6); if (to > 0 && to < ticks && to % TPB != 0) hit[to] = true; }
        }
        else
            for (int b = 0; b < bars; ++b) foreach (int t in order[b % 8].Hits) { int at = b * TPB + t; if (at < ticks) hit[at] = true; }
        // UK drill's bounce on FL's 1/3-beat grid (triplet 8ths, 8 ticks apart), mostly at the end of every second bar
        if (drill && !onBeat)
            for (int b = 0; b < bars; ++b)
            {
                bool phraseEnd = b % 2 == 1;
                double u = r.Next(), want = (phraseEnd ? .7 : .28) * (.75 + stops / 200);
                if (u >= want) continue;
                int[][] cells = { new[] { 72, 80, 88 }, new[] { 48, 56, 64 }, new[] { 80, 88 }, new[] { 64, 72, 80, 88 } };
                double v = r.Next(); int c = v < .5 ? 0 : v < .72 ? 2 : v < .9 ? 1 : 3;
                int from = cells[c][0], to = from + 24 * (c == 3 ? 2 : 1); if (c == 2) to = 96;
                for (int t = b * TPB + from; t < b * TPB + Math.Min(96, to) && t < ticks; ++t) hit[t] = false;
                foreach (int x in cells[c]) { int at = b * TPB + x; if (at < ticks) hit[at] = true; }
            }
        bool Hit(int t) => t >= 0 && t < ticks && hit[t];
        bool InRoll(int t) { for (int d = 1; d <= 4; ++d) if (Hit(t - d) || Hit(t + d)) return true; return false; }
        bool RunTail(int t) { for (int d = 5; d <= 12; ++d) if (Hit(t - d)) return true; return false; }
        int PickupAt(int b) { int p = b - 12; r.Next(); if (p < 0 || Hit(p) || InRoll(p) || RunTail(p)) return -1; hit[p] = true; return p; }
        var beatHits = (bool[])hit.Clone();
        bool kitShape = useRhythm && !rhythm.FromBeat && rhythm.Ivs.Count == rhythm.Hits.Count && rhythm.Ivs.Count > 0;

        // 2. where each chord change lands
        var chordOf = new int[ticks]; var cut = new List<(int b, int h)>();
        for (int h = 0; h < a.Chords.Length; ++h)
        {
            int b = StartOf(h);
            if (b >= ticks) break;
            if (h > 0 && a.Chords[h].Pc == a.Chords[h - 1].Pc) continue;
            bool barLine = b % TPB == 0, even = barLine && h > 0 && (b / TPB) % 2 == 1; double u = r.Next();
            int sw = -1;
            if (barLine && (b / TPB) % 8 == 7) { for (int d = 1; d <= 6; ++d) if (b + d < ticks) hit[b + d] = false; hit[b] = true; sw = b; }
            else if (hit[b]) { int p = even && u < .2 ? PickupAt(b) : -1; if (p >= 0) hit[b] = false; sw = p >= 0 ? p : b; }
            for (int d = 1; d <= 12 && sw < 0; ++d) if (Hit(b - d) && !InRoll(b - d) && !RunTail(b - d)) sw = b - d;
            if (sw < 0 && barLine && h > 0 && u < (even ? .3 : .2)) sw = PickupAt(b);
            if (sw < 0 && even && u < .9)
            {
                for (int d = 1; d <= 48 && sw < 0; ++d) if (Hit(b + d)) sw = b + d;
                if (sw < 0 && b + 24 < ticks) { sw = b + (r.Next() < .8 ? 24 : 12); hit[sw] = true; }
            }
            for (int d = 1; d <= (barLine ? 24 : 6) && sw < 0; ++d) if (Hit(b + d)) sw = b + d;
            if (sw < 0) { hit[b] = true; sw = b; }
            if (sw > b) cut.Add((b, h));
            for (int t = sw; t < ticks; ++t) chordOf[t] = h;
        }
        if (a.Chords[0].Pc != a.Chords[^1].Pc)
            for (int d = 1; d <= 12; ++d) if (Hit(ticks - d) && !InRoll(ticks - d) && !RunTail(ticks - d)) { for (int t = ticks - d; t < ticks; ++t) chordOf[t] = 0; break; }
        if (onBeat) hit = beatHits;   // chord changes move to the kicks; no hit is added between them

        // 3. pitches: every stop is its chord's root; a roll keeps its pitch; the phrase end may jump an octave;
        // CREATIVE: a melodic 808 (octaves, fifths, sevenths); a kit's own movement when the rhythm came from a kit
        int RootNote(int pc) => (lowPc.Contains(pc) ? 12 : 24) + pc;
        int Octave(int nn) => nn + 12 <= HIGH ? nn + 12 : nn - 12 >= LOW ? nn - 12 : nn;
        int Fold(int n) { while (n > HIGH + 6) n -= 12; while (n < LOW) n += 12; return n; }
        int creativeFrom = bars >= 4 && r.Next() < .2 ? ticks - 36 : ticks;
        int last = 0, lastAt = -99, lastChord = -1, inChordB = 0;
        for (int t = 0; t < ticks; ++t)
        {
            if (!hit[t]) continue;
            int ch = chordOf[t], root = RootNote(a.Chords[ch].Pc), note;
            var cc = a.Chords[ch];
            if (t - lastAt <= 4) note = last;
            else if (ch != lastChord) { note = root; lastChord = ch; inChordB = 0; }
            else if (baton || detroit)
            {
                // as the person's MIDI moves: the root rings; Baton Rouge stabs the octave on a short hit at the "and" of 3
                // and steps off on the answer bar's last hit; Detroit swaps to the fifth on the call's second hit now
                // and then; the fill bar runs down from the octave
                int bar = t / TPB, pos = t % TPB, nextT = t + 1; while (nextT < ticks && !hit[nextT]) ++nextT;
                bool shortHit = nextT - t <= 12, lastInBar = nextT >= (bar + 1) * TPB, fillBar = bar % 8 == 7, answerBar = bar % 2 == 1;
                double u = r.Next(); ++inChordB;
                note = root;
                int[] run = { 12, 10, 7, 5, 3, 0 };
                if (fillBar && pos >= 48) note = Fold(root + run[Math.Min(5, Math.Max(0, inChordB - 2))]);
                else if (baton && pos == 60 && shortHit && u < .5) note = root + 12 <= HIGH + 12 ? root + 12 : root;
                else if (baton && answerBar && lastInBar && u < .45) note = Fold(root + (u < .2 ? (cc.Minor ? 3 : 4) : u < .32 ? 2 : 7));
                else if (detroit && !answerBar && pos == 36 && u < .3) note = Fold(root + 7);
            }
            else if (flavour == 1)
            {
                double u = r.Next(); bool offBeat = t % BEAT != 0;
                note = u < (offBeat ? .25 : .45) ? root : u < (offBeat ? .62 : .72) ? (root + 12 <= HIGH + 12 ? root + 12 : root - 12)
                     : u < .84 ? Fold(root + 7) : u < .94 ? Fold(root + 10) : Fold(root + (cc.Minor ? 3 : 4));
            }
            else note = t >= creativeFrom ? Octave(root) : root;
            if (kitShape && t - lastAt > 4)
            {
                int k = rhythm.At(t);
                if (k >= 0)
                {
                    int iv = rhythm.Ivs[k];
                    if (flavour == 1) note = Fold(root + iv);
                    else if (iv >= 12 && root + 12 <= HIGH + 12) note = root + 12;
                }
            }
            line.Notes[t] = (byte)Math.Clamp(note, 1, 127); last = note; lastAt = t;
        }

        // 4. slides, then every stop rings to the next
        int prevAt = -1;
        for (int t = 0; t < ticks; ++t)
        {
            if (line.Notes[t] == 0) continue;
            bool change = prevAt >= 0 && chordOf[t] != chordOf[prevAt];
            if (change && t - prevAt <= 12 && line.Notes[prevAt] != line.Notes[t] && r.Next() < slideP * .7) line.Flags[t] |= 1;
            else if (!onBeat && change && t - prevAt > 12 && t >= 12 && t - 12 < StartOf(chordOf[t]) && r.Next() < slideP * .5)
            { line.Notes[t - 12] = (byte)RootNote(a.Chords[chordOf[prevAt]].Pc); line.Flags[t] |= 1; }
            else if (!change && t - prevAt <= 24 && t - prevAt > 4 && line.Notes[prevAt] != line.Notes[t] && r.Next() < slideP * (flavour == 1 ? .55 : .3)) line.Flags[t] |= 1;
            prevAt = t;
        }
        // 5. drill slide notes (FL Studio's): the 808 keeps hitting the chord's root and each hit glides to a slide note,
        // and the slide notes make the melody, as in the person's Jay Cactus files. Each run of close hits gets one shape:
        // an octave on every hit, a fall down the scale from the octave, a climb to the octave, or octaves bouncing.
        if (drill)
        {
            int[] steps = a.Key.Minor ? new[] { 0, 2, 3, 5, 7, 8, 10 } : new[] { 0, 2, 4, 5, 7, 9, 11 };
            bool InKeyPc(int n) => steps.Contains(((n - a.Key.Pc) % 12 + 12) % 12);
            int ScaleBelow(int n) { int m = n - 1; while (!InKeyPc(m)) --m; return m; }
            int ScaleAbove(int n) { int m = n + 1; while (!InKeyPc(m)) ++m; return m; }
            var at = new List<int>(); for (int t = 0; t < ticks; ++t) if (line.Notes[t] != 0) at.Add(t);
            double share = Math.Clamp(.3 + .6 * slide / 100, 0, .95);
            int i = 0;
            while (i < at.Count)
            {
                int j = i + 1; while (j < at.Count && at[j] - at[j - 1] <= 12) ++j;
                int len = j - i;
                bool longOne = len == 1 && (j < at.Count ? at[j] : ticks) - at[i] >= 36;
                if (r.Next() < (longOne ? share * .35 : share))
                {
                    double u = r.Next();
                    int shape = len == 1 ? (u < .7 ? 0 : 2) : u < .38 ? 0 : u < .68 ? 1 : u < .84 ? 2 : 3;
                    int top = line.Notes[at[i]] + 12, fall = top;
                    int[] climb = { 3, 7, 12, 14, 15 };
                    for (int q = i; q < j; ++q)
                    {
                        int n = line.Notes[at[q]], goal = n, k = q - i;
                        if (shape == 0) goal = n + 12;
                        else if (shape == 1) { goal = k == 0 ? top : ScaleBelow(fall); if (k > 0) fall = goal; if (goal <= n) goal = n + 12; }
                        else if (shape == 2) { goal = n + climb[Math.Min(k, 4)]; if (!InKeyPc(goal)) goal = ScaleAbove(goal); }
                        else goal = n + (k % 2 == 0 ? 24 : 12);
                        if (goal != n && goal <= 127 && goal - n <= 36) line.Swoop[at[q]] = (sbyte)(goal - n);
                    }
                }
                i = j;
            }
            for (int q = 0; q + 1 < at.Count; ++q)
                if (at[q] % 8 == 0 && at[q] % 12 != 0 && at[q + 1] - at[q] == 8) { line.Flags[at[q]] |= 2; line.Holds[at[q]] = 8; }
        }
        foreach (var (b, h) in cut)
            for (int t = b - 1; t >= 0; --t) if (line.Notes[t] != 0)
            {
                var c = a.Chords[h]; int pc = line.Notes[t] % 12;
                if (pc != c.Pc && pc != (c.Pc + (c.Minor ? 3 : 4)) % 12 && pc != (c.Pc + 7) % 12) { line.Flags[t] |= 2; line.Holds[t] = (byte)Math.Min(255, b - t); }
                break;
            }
        // the kit's note lengths and its own slide notes
        if (kitShape)
            for (int t = 0; t < ticks; ++t)
            {
                if (line.Notes[t] == 0) continue;
                int k = rhythm.At(t); if (k < 0) continue;
                int nx = t + 1; while (nx < ticks && line.Notes[nx] == 0) ++nx;
                if (k < rhythm.Swoops.Count && rhythm.Swoops[k] != 0 && line.Notes[t] + rhythm.Swoops[k] <= 127) line.Swoop[t] = (sbyte)rhythm.Swoops[k];
                if (nx < ticks && (line.Flags[nx] & 1) != 0) continue;
                int ln = k < rhythm.Lens.Count ? rhythm.Lens[k] : 0;
                if (ln > 0 && ln < nx - t) { line.Flags[t] |= 2; line.Holds[t] = (byte)Math.Clamp(ln, 1, 255); }
            }
        return Relink(line);
    }

    /// <summary>A rhythm to write over (round 51/52, as the plug-in): a captured beat's kick, or one of the person's MIDI
    /// kits for the genre (its hits, lengths, intervals from home and slide notes).</summary>
    public sealed class Rhythm
    {
        public List<int> Hits = new(), Lens = new(), Ivs = new(), Swoops = new();
        public int Ticks; public bool FromBeat; public string Name = "";
        public int At(int t) { if (Ticks <= 0) return -1; int pos = t % Ticks; return Hits.IndexOf(pos); }
    }

    /// <summary>Drill's one-bar rhythms from sparse to dense, on the 96-tick bar (8ths are 12 ticks).</summary>
    public static readonly int[][] DrillPats =
    {
        new[] { 0 }, new[] { 0, 72 }, new[] { 0, 60, 84 }, new[] { 0, 48, 72, 84 }, new[] { 0, 36, 60, 72, 84 }, new[] { 0, 48, 60, 72, 84 },
        new[] { 0, 36, 48, 60, 72, 84 }, new[] { 0, 36, 48, 60, 66, 72, 84 }, new[] { 0, 24, 48, 60, 72, 84, 90 }, new[] { 0, 12, 36, 48, 60, 72, 84 },
    };
    /// <summary>Baton Rouge and Detroit (round 54, measured in the person's Warpath 808 MIDI): calls (bars 1, 3, 5, 7),
    /// answers (2, 4, 6) and fills (8), each from sparse to dense, on the 96-tick bar.</summary>
    public static readonly int[][] BatonCalls = { new[] { 0, 72 }, new[] { 0, 24 }, new[] { 0, 36 }, new[] { 0, 36, 72 }, new[] { 0, 24, 60, 72 }, new[] { 0, 24, 72, 84 } };
    public static readonly int[][] BatonAnswers = { new[] { 24 }, new[] { 24, 60 }, new[] { 24, 60, 84 }, new[] { 24, 60, 72 }, new[] { 24, 36, 60, 84 } };
    public static readonly int[][] BatonFills = { new[] { 24, 60, 84, 90 }, new[] { 24, 60, 72, 76, 84 }, new[] { 24, 36, 60, 72, 78, 84 }, new[] { 24, 48, 60, 72, 84, 90 } };
    public static readonly int[][] DetroitCalls = { new[] { 0, 36, 72 }, new[] { 0, 36, 72, 84 }, new[] { 0, 24, 48, 72 } };
    public static readonly int[][] DetroitAnswers = { new[] { 24, 60 }, new[] { 24, 60, 84 }, new[] { 24, 48, 72 } };
    public static readonly int[][] DetroitFills = { new[] { 48, 60, 72, 84 }, new[] { 24, 48, 60, 72, 84 }, new[] { 24, 60, 72, 78, 84, 90 } };
    /// <summary>Slide-note intervals in semitones and how often each comes up in the person's drill MIDI.</summary>
    public static readonly int[] SwoopIntervals = { 12, 7, 3, 8, 19, 24, 15, 14, 5, 10 };
    public static readonly double[] SwoopWeights = { 226, 72, 36, 35, 23, 22, 20, 19, 17, 14 };
    /// <summary>How likely a slide note is on each 8th of the bar (scaled by SLIDE): mostly late in the bar.</summary>
    public static readonly double[] SwoopWhere = { .35, .25, .7, 1.1, 1.35, 1.6, 1.45, 1.6 };

    /// <summary>Every stop holds to the next one (wrapping), unless flagged to release early.</summary>
    public static Line Relink(Line l)
    {
        for (int t = 0; t < l.Ticks; ++t)
        {
            if (l.Notes[t] == 0) { l.Holds[t] = 0; continue; }
            int j = 1;
            while (j < l.Ticks && l.Notes[(t + j) % l.Ticks] == 0) ++j;
            if ((l.Flags[t] & 2) != 0 && l.Holds[t] > 0) j = Math.Min(j, l.Holds[t]);
            l.Holds[t] = (byte)Math.Min(255, j);
        }
        return l;
    }

    public static Chord ChordAt(LoopInfo a, int t)
    {
        var c = a.Chords[0];
        for (int q = 0; q < a.Chords.Length; ++q) if (q * BEAT + (q > 0 ? a.Chords[q].At : 0) <= t) c = a.Chords[q];
        return c;
    }

    /// <summary>MIDI out sits 3 octaves above the 808 register (C1 is MIDI 60, FL Studio's C5), as the plug-in.</summary>
    public const int MidiShift = 36;

    /// <summary>Standard MIDI file, format 0, 96 PPQ (one grid tick = 4 MIDI ticks), channel 1.</summary>
    public static byte[] Midi(Line line, double bpm)
    {
        const int Q = 4;
        var ev = new List<(int t, int order, byte st, byte n, byte v)>();
        // FL Studio's slide note: its own note at the pitch the 808 glides to, overlapping the note from where the
        // glide starts for as long as it takes (round 63)
        void AddSlideNote(int start, int pitch, int swoop, int vel, int at, int len)
        {
            pitch += MidiShift; int sp = pitch + swoop;
            if (swoop == 0 || sp < 0 || sp > 127) return;
            int s0 = (start + Math.Max(0, at)) * Q, sl = Math.Max(1, len) * Q;
            ev.Add((s0, 2, 0x90, (byte)sp, (byte)Math.Clamp(vel, 1, 127)));
            ev.Add((Math.Min(s0 + sl, line.Ticks * Q - 1), 0, 0x80, (byte)sp, 0));
        }
        if (line.Poly != null)
        {
            // the piano roll's notes as they are: chords, lengths and velocities; muted notes stay out
            foreach (var p in line.Poly.Where(p => !p.Mute))
            {
                byte n = (byte)Math.Clamp(p.Pitch + MidiShift, 0, 127);
                AddSlideNote(p.Start, p.Pitch, p.Swoop, p.Vel, p.SwAt, p.SwLen);
                ev.Add((p.Start * Q, 1, 0x90, n, (byte)Math.Clamp(p.Vel, 1, 127)));
                ev.Add((Math.Max(p.Start * Q + 1, p.End * Q - 1), 0, 0x80, n, 0));
            }
        }
        else
        for (int t = 0; t < line.Ticks; ++t)
        {
            int n = line.Notes[t]; if (n == 0) continue;
            n = Math.Clamp(n + MidiShift, 0, 127);
            int end = t + line.Holds[t];
            bool intoSlide = end < line.Ticks && (line.Flags[end] & 1) != 0;
            int off = Math.Min(end * Q + (intoSlide ? 2 : -2), line.Ticks * Q - 1);
            AddSlideNote(t, line.Notes[t], line.Swoop[t], line.Vel[t], line.SwAt[t], line.SlideLen(t));
            ev.Add((t * Q, 1, 0x90, (byte)n, 100));
            ev.Add((Math.Max(t * Q + 1, off), 0, 0x80, (byte)n, 0));
        }
        ev.Sort((x, y) => x.t != y.t ? x.t.CompareTo(y.t) : x.order.CompareTo(y.order));
        var track = new List<byte>();
        void Vlq(int v) { var b = new Stack<byte>(); b.Push((byte)(v & 0x7f)); while ((v >>= 7) > 0) b.Push((byte)((v & 0x7f) | 0x80)); track.AddRange(b); }
        int us = (int)Math.Round(60000000 / (bpm > 0 ? bpm : 140));
        track.AddRange(new byte[] { 0, 0xff, 0x51, 3, (byte)(us >> 16), (byte)(us >> 8), (byte)us });
        int last = 0;
        foreach (var e in ev) { Vlq(e.t - last); track.Add(e.st); track.Add(e.n); track.Add(e.v); last = e.t; }
        track.AddRange(new byte[] { 0, 0xff, 0x2f, 0 });
        var o = new List<byte>();
        void Be32(int v) { o.Add((byte)(v >> 24)); o.Add((byte)(v >> 16)); o.Add((byte)(v >> 8)); o.Add((byte)v); }
        o.AddRange("MThd"u8.ToArray()); Be32(6); o.AddRange(new byte[] { 0, 0, 0, 1, 0, 96 });
        o.AddRange("MTrk"u8.ToArray()); Be32(track.Count); o.AddRange(track);
        return o.ToArray();
    }
}
