namespace Subline;

/// <summary>
/// Loop length (round 22, the person's request): a new session starts on 8 bars, and the line can stretch
/// longer: 1, 2, 4, 8, 16, 32 or 64 bars. Stretching repeats what is there (chords and notes) to fill the new
/// bars; shrinking keeps the first bars. A loaded MIDI file brings its whole length (up to 256 bars).
/// </summary>
public sealed partial class MainForm
{
    public static readonly int[] BarChoices = { 1, 2, 4, 8, 16, 32, 64 };
    public const int MaxBars = 256;

    /// <summary>The same loop over `bars` bars: its chords repeat to fill longer loops; the audio stays.</summary>
    static LoopInfo Stretch(LoopInfo l, int bars)
    {
        bars = Math.Clamp(bars, 1, MaxBars);
        int beats = bars * 4, had = Math.Max(1, l.Chords.Length);
        var chords = new Chord[beats];
        for (int i = 0; i < beats; ++i) chords[i] = l.Chords[i % had];
        var hits = l.Hits == null || l.Hits.Length == 0 ? null : Enumerable.Range(0, bars * 8).Select(i => l.Hits[i % l.Hits.Length]).ToArray();
        return new LoopInfo { Name = l.Name, Bpm = l.Bpm, Bars = bars, Key = l.Key, Chords = chords, Audio = l.Audio, Hits = hits };
    }

    /// <summary>The same line over `ticks`: repeated to fill, or cut.</summary>
    static Line StretchLine(Line l, int ticks)
    {
        var n = new Line(ticks);
        if (l == null || l.Ticks == 0) return n;
        if (l.Poly != null)
        {
            n.Poly = new List<PNote>();
            for (int off = 0; off < ticks; off += l.Ticks)
                foreach (var p in l.Poly)
                {
                    if (p.Start + off >= ticks) continue;
                    var c = p.Copy(); c.Start += off; c.Len = Math.Max(1, Math.Min(c.Len, ticks - c.Start)); n.Poly.Add(c);
                }
            n.SyncFromPoly();
            return n;
        }
        for (int t = 0; t < ticks; ++t)
        {
            int s = t % l.Ticks;
            n.Notes[t] = l.Notes[s]; n.Flags[t] = l.Flags[s]; n.Vel[t] = l.Vel[s]; n.Swoop[t] = l.Swoop[s];
            n.Holds[t] = (byte)Math.Min(l.Holds[s], ticks - t);
        }
        return n;
    }

    /// <summary>Change the loop's length, keeping (and repeating) what's written.</summary>
    void SetBars(int bars)
    {
        bars = Math.Clamp(bars, 1, MaxBars);
        if (bars == loop.Bars) return;
        var old = line; var oldLocks = locks;
        loop = Stretch(loop, bars);
        pickBars = Math.Min(64, bars);
        locks = new bool[bars];
        if (oldLocks != null) for (int b = 0; b < bars && b < oldLocks.Length; ++b) locks[b] = oldLocks[b];
        if (old != null) undo.Push(old.Clone());
        int ticks = bars * Gen.TPB;
        line = StretchLine(old, ticks);
        if (heard != null) heard = StretchLine(heard, ticks);
        if (editing) line.Poly ??= line.ToNotes();
        PushEngine();
        status = $"{bars} bar{(bars == 1 ? "" : "s")}" + (blank ? "" : old != null && ticks > old.Ticks ? " - the line repeats to fill them" : " - the first bars are kept");
        Invalidate();
    }

    void StepBars(int dir)
    {
        int i = Array.FindIndex(BarChoices, b => b >= loop.Bars);
        if (i < 0) i = BarChoices.Length - 1;
        if (dir > 0) { if (BarChoices[i] == loop.Bars) i++; }
        else i--;
        i = Math.Clamp(i, 0, BarChoices.Length - 1);
        SetBars(BarChoices[i]);
    }

    void StepPickBars(int dir)
    {
        int i = Array.IndexOf(BarChoices, pickBars); if (i < 0) i = 3;
        pickBars = BarChoices[Math.Clamp(i + dir, 0, BarChoices.Length - 1)];
        Invalidate();
    }

    /// <summary>Notes on the grid become the line, with the loop as long as they are (whole bars).</summary>
    void LoadNotesAsLine(List<PNote> notes, string what, bool fold = true)
    {
        int end = notes.Count == 0 ? Gen.TPB : notes.Max(n => n.End);
        int bars = Math.Clamp((end + Gen.TPB - 1) / Gen.TPB, 1, MaxBars);
        var old = line;
        var keepHeard = heard;
        SetLoop(Stretch(loop, bars), keepSeed: true);
        pickBars = Math.Min(64, bars);
        int ticks = bars * Gen.TPB, moved = 0;
        var l = new Line(ticks) { Poly = new List<PNote>() };
        foreach (var n in notes.Where(n => n.Start < ticks))
        {
            var c = n.Copy();
            if (fold)
            {
                // fold into the 808's octaves, then onto the scale
                while (c.Pitch > Gen.HIGH + 12) c.Pitch -= 12;
                while (c.Pitch < Gen.LOW) c.Pitch += 12;
            }
            int s = SnapPitch(c.Pitch); if (s != c.Pitch) moved++; c.Pitch = s;
            c.Len = Math.Max(1, Math.Min(c.Len, ticks - c.Start));
            l.Poly.Add(c);
        }
        l.SyncFromPoly();
        if (old != null) undo.Push(old.Clone());
        heard = l; followBass = true; blank = false; Rewrite();
        status = $"{what}: {l.Poly.Count} notes over {bars} bar{(bars == 1 ? "" : "s")}, locked to {ScaleLabel}" + (moved > 0 ? $" ({moved} moved into the scale)" : "");
    }
}
