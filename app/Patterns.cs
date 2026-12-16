namespace Subline;

/// <summary>
/// How a line is written (round 17, from the 808 Finder 2 features the person pointed to; our own rules):
///  - CREATIVE: one 808 note per chord, on its root, sliding into the next chord when it is close by;
///  - COMPLEX: the full genre writer (rhythm templates, rolls, cuts and slides) - what NEW LINE always did;
///  - SUB: a clean sub under the chords, in one of five feels: HOLD (each chord held), BARS (one hit per bar),
///    HALF (every half bar), BEATS (every beat) or PUSH (every beat, pushed an 8th early).
/// FOLLOW picks what the line follows: the chord ROOTS, or the BASS LINE the detector heard in a capture.
/// SPIN writes a new pattern in the current mode. Every line then goes through the same finish: onto the
/// scale, into the 808 range (LOW..HIGH), the OCTAVE shift, then the QUANTIZE grid. The finish applies to what
/// you hear, the MIDI and WAV you save, and anything you import.
/// </summary>
public sealed partial class MainForm
{
    enum PatMode { Creative, Complex, Sub, Kits }
    PatMode patMode = PatMode.Kits;                 // as the plug-in: the person's own MIDI kits first
    Knobs.Report lastKnobs;                         // what ROLLS, SLIDE and DENSITY did to the last line
    int type808;                                  // 808 TYPE (round 55): 0 AUTO = the genre's own pattern
    bool patLock = true;                            // the front's PATTERN lock (unlocked: KNOKK picks the mode)
    string lastKit = "";
    static string PatName(PatMode m) => m switch { PatMode.Creative => "CREATIVE", PatMode.Complex => "COMPLEX", PatMode.Sub => "SUB", _ => "KITS" };
    int subStyle;                                   // 0 HOLD, 1 BARS, 2 HALF, 3 BEATS, 4 PUSH
    static readonly string[] SubStyles = { "HOLD", "BARS", "HALF", "BEATS", "PUSH" };
    bool followBass;                                // true: follow the heard bass line (when there is one)
    int quantIndex = 1;                             // OFF, 1/16, 1/8, 1/4, BAR
    static readonly string[] QuantNames = { "OFF", "1/16", "1/8", "1/4", "BAR" };
    static readonly int[] QuantTicks = { 0, 6, 12, 24, 96 };
    int rangeLow = Gen.LOW, rangeHigh = Gen.HIGH + 6, octShift;
    int nameStyle = 1;                              // 0 FL (C5), 1 standard (C4), 2 Ableton/Logic (C3)
    static readonly string[] NameStyles = { "FL C5", "STD C4", "ABL C3" };
    static readonly int[] NameShifts = { 1, 0, -1 };

    /// <summary>CREATIVE and SUB lines: written from the loop's chords, one per beat.</summary>
    Line WriteSimple(LoopInfo a)
    {
        int ticks = Math.Max(1, a.Bars) * Gen.TPB;
        var l = new Line(ticks) { Poly = new List<PNote>() };
        if (a.Chords == null || a.Chords.Length == 0) return l;
        int Root(int pc, int near)
        {
            // the chord's root in the 808's register, closest to the previous note
            int best = 0, bd = 99;
            for (int p = rangeLow; p <= rangeHigh; ++p)
                if (((p - pc) % 12 + 12) % 12 == 0 && Math.Abs(p - near) < bd) { bd = Math.Abs(p - near); best = p; }
            return best > 0 ? best : rangeLow + ((pc - rangeLow) % 12 + 12) % 12;
        }
        int keyRoot = Root(a.Key.Pc, rangeLow + 6);
        var hits = new List<(int t, int len, int pitch, bool slide)>();
        if (patMode == PatMode.Creative || (patMode == PatMode.Sub && subStyle == 0))
        {
            // one note per chord change, held until the next change
            int prev = keyRoot, start = 0; Chord cur = Gen.ChordAt(a, 0);
            for (int t = Gen.BEAT; t <= ticks; t += Gen.BEAT)
            {
                var c = t < ticks ? Gen.ChordAt(a, t) : default;
                if (t < ticks && c.Pc == cur.Pc) continue;
                int p = patMode == PatMode.Sub ? Root(cur.Pc, keyRoot) : Root(cur.Pc, prev);
                bool slide = patMode == PatMode.Creative && hits.Count > 0 && Math.Abs(p - prev) <= 7 && p != prev;
                hits.Add((start, t - start, p, slide));
                prev = p; start = t; cur = c;
            }
        }
        else
        {
            int step = subStyle switch { 1 => Gen.TPB, 2 => Gen.TPB / 2, _ => Gen.BEAT };
            int push = subStyle == 4 ? Gen.BEAT / 2 : 0;
            for (int t = 0; t < ticks; t += step)
            {
                int at = Math.Max(0, t - (t > 0 ? push : 0));
                var c = Gen.ChordAt(a, Math.Min(ticks - 1, t));
                hits.Add((at, step - (subStyle == 3 || subStyle == 4 ? 4 : 0), Root(c.Pc, keyRoot), false));
            }
        }
        foreach (var (t, len, p, slide) in hits)
            l.Poly.Add(new PNote { Start = t, Len = Math.Max(1, Math.Min(len, ticks - t)), Pitch = p, Slide = slide, Vel = 110 });
        l.SyncFromPoly();
        return l;
    }

    /// <summary>The finish every line goes through: scale, 808 range, octave shift and the quantize grid.</summary>
    void Finish(Line l)
    {
        if (l == null) return;
        SnapToScale(l);
        int lo = Math.Min(rangeLow, rangeHigh - 11), hi = Math.Max(rangeHigh, lo + 11);
        int Fold(int p)
        {
            if (p <= 0) return p;
            while (p > hi) p -= 12;
            while (p < lo) p += 12;
            return Math.Clamp(p + 12 * octShift, 1, 127);
        }
        int q = QuantTicks[Math.Clamp(quantIndex, 0, QuantTicks.Length - 1)];
        // the piano-roll notes when there are any, else the writer's mono view
        var notes = l.Poly ?? l.ToNotes();
        bool hadPoly = l.Poly != null;
        foreach (var n in notes) n.Pitch = Fold(n.Pitch);
        if (q > 6)
        {
            // a coarser grid: move each start to the nearest line of the grid; two notes landing together keep the longer
            var moved = new Dictionary<(int, int), PNote>();
            foreach (var n in notes.OrderBy(n => n.Start))
            {
                int s2 = Math.Min(l.Ticks - 1, (int)Math.Round(n.Start / (double)q) * q);
                n.Len = Math.Max(q / 2, (int)Math.Round(n.Len / (double)q) * q);
                n.Start = s2; n.Len = Math.Min(n.Len, l.Ticks - s2);
                if (moved.TryGetValue((s2, n.Pitch), out var old) && old.Len >= n.Len) continue;
                moved[(s2, n.Pitch)] = n;
            }
            notes = moved.Values.OrderBy(n => n.Start).ToList();
            hadPoly = true;
        }
        if (hadPoly) { l.Poly = notes; l.SyncFromPoly(); }
        else
            for (int t = 0; t < l.Ticks; ++t) if (l.Notes[t] > 0) l.Notes[t] = (byte)Fold(l.Notes[t]);
    }

    void PatternCommand(string id, bool back)
    {
        int dir = back ? -1 : 1;
        switch (id)
        {
            case "pat:creative": patMode = PatMode.Creative; followBass = false; break;
            case "pat:complex": patMode = PatMode.Complex; followBass = false; break;
            case "pat:kits": patMode = PatMode.Kits; followBass = false; break;
            case "pat:sub": if (patMode == PatMode.Sub) subStyle = (subStyle + dir + SubStyles.Length) % SubStyles.Length; patMode = PatMode.Sub; followBass = false; break;
            case "pat:follow":
                if (heard == null) { status = "FOLLOW BASS LINE needs a CAPTURE or a loop first: the detector hears the bass in it"; followBass = false; Invalidate(); return; }
                followBass = !followBass; if (!followBass) followBeat = false; break;
            case "pat:spin": NewLine(); return;
            case "pat:type": case "pat:typeback": case "pat:typefwd":
                {
                    int n = Types808.Names.Length, d = id == "pat:typeback" || (id == "pat:type" && back) ? -1 : 1;
                    type808 = (type808 + d + n) % n; followBass = false;
                    if (type808 > 0 && patMode is not (PatMode.Creative or PatMode.Complex)) patMode = PatMode.Complex;
                    undo.Push(line.Clone()); Rewrite(); Remember();
                    status = $"808 TYPE · {Types808.Names[type808]}: {Types808.Lessons[type808]}";
                    Invalidate(); return;
                }
            case "grid:quant": quantIndex = (quantIndex + dir + QuantNames.Length) % QuantNames.Length; break;
            case "grid:octdown": octShift = Math.Max(-2, octShift - 1); break;
            case "grid:octup": octShift = Math.Min(2, octShift + 1); break;
            case "grid:low": rangeLow = Math.Clamp(rangeLow + dir, 12, rangeHigh - 11); break;
            case "grid:high": rangeHigh = Math.Clamp(rangeHigh + dir, rangeLow + 11, 60); break;
            case "grid:names": nameStyle = (nameStyle + dir + NameStyles.Length) % NameStyles.Length; Gen.NameShift = NameShifts[nameStyle]; Invalidate(); return;
        }
        undo.Push(line.Clone());
        Rewrite();
        status = PatternStatus();
        Invalidate();
    }

    string PatternStatus() =>
        (followBass && heard != null ? "Following the heard BASS LINE" :
            patMode == PatMode.Kits ? (lastKit.Length > 0 ? "KITS: " + lastKit : $"KITS: patterns from your own MIDI packs ({KitCache.All.Count})") :
            patMode == PatMode.Creative ? "CREATIVE: a melodic 808 on the genre's rhythms" :
            patMode == PatMode.Sub ? $"SUB · {SubStyles[subStyle]}: a clean sub under the chords" : "COMPLEX: the full genre pattern")
        + $" · grid {QuantNames[quantIndex]} · 808 range {Gen.NoteName(rangeLow, loop.Key)}–{Gen.NoteName(rangeHigh, loop.Key)} · oct {octShift:+0;-0;0} · in {ScaleLabel}";

    /// <summary>The PATTERN and GRID rows on the stereo deck.</summary>
    void DrawPatternRows(Graphics g, float y)
    {
        using (var f = F(6.3f, true))
        {
            Spaced(g, "PATTERN", f, A(Color.White, .55), 40, y - 11, .16f, 1);
            Spaced(g, "GRID · RANGE · NAMES", f, A(Color.White, .55), 400, y - 11, .16f, 1);
        }
        DeckButton(g, "pat:creative", new RectangleF(38, y, 60, 22), "CREATIVE", patMode == PatMode.Creative && !followBass, 6.0f);
        DeckButton(g, "pat:complex", new RectangleF(100, y, 60, 22), "COMPLEX", patMode == PatMode.Complex && !followBass, 6.0f);
        DeckButton(g, "pat:kits", new RectangleF(162, y, 58, 22), $"KITS · {KitCache.All.Count}", patMode == PatMode.Kits && !followBass, 5.8f);
        DeckButton(g, "pat:sub", new RectangleF(222, y, 62, 22), "SUB · " + SubStyles[subStyle], patMode == PatMode.Sub && !followBass, 5.8f);
        DeckButton(g, "pat:follow", new RectangleF(286, y, 72, 22), followBass ? "FOLLOW · BASS" : "FOLLOW · ROOTS", followBass, 5.8f);
        DeckButton(g, "pat:spin", new RectangleF(360, y, 34, 22), "SPIN", false, 6.0f);
        DeckButton(g, "grid:quant", new RectangleF(400, y, 64, 22), "Q " + QuantNames[quantIndex], quantIndex > 0, 6.4f);
        DeckButton(g, "grid:octdown", new RectangleF(466, y, 22, 22), "−", false, 7.5f);
        using (var f = F(6.6f, true)) Spaced(g, $"OCT {octShift:+0;-0;0}", f, Hex("#c9ccd2"), 512, y + 7, .1f);
        DeckButton(g, "grid:octup", new RectangleF(536, y, 22, 22), "+", false, 7.5f);
        DeckButton(g, "grid:low", new RectangleF(562, y, 52, 22), "LO " + Gen.NoteName(rangeLow, loop.Key), false, 6.2f);
        DeckButton(g, "grid:high", new RectangleF(616, y, 52, 22), "HI " + Gen.NoteName(rangeHigh, loop.Key), false, 6.2f);
        DeckButton(g, "grid:names", new RectangleF(670, y, 52, 22), NameStyles[nameStyle], false, 6.2f);
    }
}
