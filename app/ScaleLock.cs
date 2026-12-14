namespace Subline;

/// <summary>
/// Everything stays in the scale (the person's request, round 17). A written line, a line heard in a capture,
/// an imported MIDI file and both exports (MIDI and WAV) all land on the notes of the current scale: the
/// piano roll's chosen scale, or the loop's own key (natural minor or major on its root). Every note goes to the
/// nearest note of the scale, ties going down, the way the roll's IN SCALE does. The roll's IN SCALE starts on too.
/// </summary>
public sealed partial class MainForm
{
    Line heard;                                   // the line the detector heard in the last capture or loop
    readonly BassDetect.Settings detect = new();

    int SnapPitch(int p) => Math.Clamp(Scales.Nearest(p, CurRoot, CurScale.Iv), 1, 127);

    /// <summary>Move every note of a line onto the scale (both its piano-roll notes and its mono view).</summary>
    void SnapToScale(Line l)
    {
        if (l == null) return;
        // a slide note lands in the scale too: its pitch is snapped, then kept as an interval from the snapped note
        for (int t = 0; t < l.Ticks; ++t)
            if (l.Notes[t] > 0)
            {
                int to = l.Swoop[t] != 0 ? SnapPitch(l.Notes[t] + l.Swoop[t]) : 0;
                l.Notes[t] = (byte)SnapPitch(l.Notes[t]);
                if (l.Swoop[t] != 0) l.Swoop[t] = (sbyte)Math.Clamp(to - l.Notes[t], -24, 36);
            }
        if (l.Poly != null)
            foreach (var n in l.Poly)
            {
                int to = n.Swoop != 0 ? SnapPitch(n.Pitch + n.Swoop) : 0;
                n.Pitch = SnapPitch(n.Pitch);
                if (n.Swoop != 0) n.Swoop = Math.Clamp(to - n.Pitch, -24, 36);
            }
    }

    Line Snapped(Line l) { var c = l.Clone(); SnapToScale(c); return c; }

    /// <summary>Use what the detector heard as the line, when it heard enough to be a line.</summary>
    bool ApplyHeard(BassDetect.Result r)
    {
        if (r == null || r.Notes.Count < 3) return false;
        int ticks = Math.Max(1, loop.Bars) * Gen.TPB;
        var l = new Line(ticks) { Poly = r.Notes.Where(n => n.Start < ticks).Select(n => n.Copy()).ToList() };
        foreach (var n in l.Poly) n.Len = Math.Max(1, Math.Min(n.Len, ticks - n.Start));
        SnapToScale(l);
        l.SyncFromPoly();
        heard = l; followBass = true;
        undo.Push(line.Clone());
        Rewrite();
        return true;
    }

    string HeardNote(BassDetect.Result r) =>
        r == null || r.Notes.Count < 3 ? "" : $" · heard {r.Notes.Count} bass notes ({r.Confidence * 100:0}% sure), locked to {ScaleLabel}";

    /// <summary>Run the detector again on the current loop (after a detector setting changes).</summary>
    void Redetect()
    {
        if (loop.Audio == null) { status = "Detector settings are kept for the next CAPTURE or loop"; return; }
        var r = BassDetect.Detect(loop.Audio, Engine.SampleRate, loop.Bpm, loop.Bars, detect);
        status = ApplyHeard(r) ? "Re-listened" + HeardNote(r) : "The detector heard too little with these settings";
    }

    void DetectCommand(string id, bool back)
    {
        int dir = back ? -1 : 1;
        static double Step(double v, double[] steps, int dir)
        {
            int i = Array.FindIndex(steps, s => Math.Abs(s - v) < 1e-6); if (i < 0) i = 0;
            return steps[((i + dir) % steps.Length + steps.Length) % steps.Length];
        }
        switch (id)
        {
            case "det:sens": detect.NoteSens = Step(detect.NoteSens, new double[] { 20, 40, 60, 80, 95 }, dir); break;
            case "det:split": detect.SplitSens = Step(detect.SplitSens, new double[] { 10, 30, 50, 70, 90 }, dir); break;
            case "det:min": detect.MinNoteMs = Step(detect.MinNoteMs, new double[] { 40, 60, 90, 130, 200 }, dir); break;
            case "det:bend": detect.Bends = !detect.Bends; break;
            case "det:lp": detect.LowPassHz = Step(detect.LowPassHz, new double[] { 150, 200, 250, 280, 350, 450 }, dir); break;
        }
        Redetect();
        Invalidate();
    }

    // ------------------------------------------------------------------ MIDI in and out

    /// <summary>Read a standard MIDI file (format 0 or 1): every note on any channel, on the 96-per-bar grid.</summary>
    public static List<PNote> ReadMidi(byte[] b, out double bpm)
    {
        bpm = 0;
        var notes = new List<PNote>();
        int pos = 0;
        int Be(int at, int len) { int v = 0; for (int i = 0; i < len; ++i) v = (v << 8) | b[at + i]; return v; }
        if (b.Length < 14 || b[0] != 'M' || b[1] != 'T' || b[2] != 'h' || b[3] != 'd') throw new InvalidDataException("not a MIDI file");
        int ppq = Be(12, 2); if ((ppq & 0x8000) != 0 || ppq == 0) throw new InvalidDataException("SMPTE timing isn't supported");
        pos = 8 + Be(4, 4);
        while (pos + 8 <= b.Length)
        {
            bool trk = b[pos] == 'M' && b[pos + 1] == 'T' && b[pos + 2] == 'r' && b[pos + 3] == 'k';
            int len = Be(pos + 4, 4), p = pos + 8, end = Math.Min(b.Length, p + len);
            pos = end;
            if (!trk) continue;
            long t = 0; int run = 0;
            var on = new Dictionary<int, (long t, int v)>();
            int Vlq() { int v = 0; while (p < end) { int c = b[p++]; v = (v << 7) | (c & 0x7f); if ((c & 0x80) == 0) break; } return v; }
            while (p < end)
            {
                t += Vlq();
                if (p >= end) break;
                int st = b[p];
                if (st == 0xff)
                {
                    int type = b[p + 1]; p += 2; int ml = Vlq();
                    if (type == 0x51 && ml == 3 && bpm == 0) bpm = 60000000.0 / Be(p, 3);
                    p += ml; continue;
                }
                if (st == 0xf0 || st == 0xf7) { p++; p += Vlq(); continue; }
                if ((st & 0x80) != 0) { run = st; p++; }
                int kind = run & 0xf0, d1 = b[p], d2 = kind is 0xc0 or 0xd0 ? 0 : b[p + 1];
                p += kind is 0xc0 or 0xd0 ? 1 : 2;
                int key = (run & 0x0f) * 128 + d1;
                if (kind == 0x90 && d2 > 0) on[key] = (t, d2);
                else if ((kind == 0x80 || (kind == 0x90 && d2 == 0)) && on.Remove(key, out var s))
                {
                    int g0 = (int)Math.Round(s.t * (double)Gen.BEAT / ppq), g1 = (int)Math.Round(t * (double)Gen.BEAT / ppq);
                    notes.Add(new PNote { Start = g0, Len = Math.Max(1, g1 - g0), Pitch = d1, Vel = s.v });
                }
            }
        }
        return notes.OrderBy(n => n.Start).ThenBy(n => n.Pitch).ToList();
    }

    /// <summary>LOAD a .mid: the whole file becomes the line (the loop grows to its length), locked to the scale.</summary>
    void ImportMidi(string path)
    {
        try
        {
            var notes = ReadMidi(File.ReadAllBytes(path), out double fileBpm);
            if (notes.Count == 0) { status = "That MIDI file has no notes"; return; }
            if (fileBpm > 0 && loop.Audio == null) { bpm = Math.Round(fileBpm); loop.Bpm = bpm; }
            LoadNotesAsLine(notes, $"Imported {Path.GetFileName(path)}");
            PushEngine();
        }
        catch (Exception ex) { status = "Couldn't read that MIDI file: " + ex.Message; }
        Invalidate();
    }

    /// <summary>A check without the window: every genre's line, exported and read back, must be inside the scale;
    /// a rendered line, listened to by the detector, should come back with the same notes.</summary>
    public string ScaleSelfTest()
    {
        var log = new List<string>();
        int bad = 0, total = 0;
        for (int gi = 0; gi < Gen.Genres.Length; ++gi)
        {
            genreIndex = gi;
            SetLoop(Gen.Stock(new Key { Pc = 5, Minor = true }, 4, gi, 140));
            var back = ReadMidi(Gen.Midi(Snapped(line), loop.Bpm), out _);
            int off = back.Count(n => !InScale(n.Pitch));
            bad += off; total += back.Count;
            log.Add($"{gi:00} {Gen.Genres[gi].Name,-12} notes={back.Count} out-of-scale={off}");
        }
        log.Insert(0, $"scale lock: {total} exported notes, {bad} outside {ScaleLabel}");
        // pattern modes, grid and octave
        SetLoop(Gen.Stock(new Key { Pc = 5, Minor = true }, 4, 0, 140));
        foreach (var (mode, sub) in new[] { (PatMode.Creative, 0), (PatMode.Complex, 0), (PatMode.Sub, 0), (PatMode.Sub, 1), (PatMode.Sub, 2), (PatMode.Sub, 3), (PatMode.Sub, 4) })
        {
            patMode = mode; subStyle = sub; Rewrite();
            var ns = line.Poly ?? line.ToNotes();
            log.Add($"mode {mode}{(mode == PatMode.Sub ? " " + SubStyles[sub] : "")}: {ns.Count} notes, starts {string.Join(",", ns.Take(8).Select(n => n.Start))}, out-of-scale {ns.Count(n => !InScale(n.Pitch))}, range {ns.Min(n => n.Pitch)}..{ns.Max(n => n.Pitch)}");
        }
        patMode = PatMode.Complex; quantIndex = 2; Rewrite();
        var q8 = line.Poly ?? line.ToNotes();
        log.Add($"grid 1/8: {q8.Count} notes, off-grid starts {q8.Count(n => n.Start % 12 != 0)}");
        quantIndex = 1; octShift = 1; Rewrite();
        var up = line.Poly ?? line.ToNotes();
        log.Add($"octave +1: range {up.Min(n => n.Pitch)}..{up.Max(n => n.Pitch)}");
        octShift = 0;
        // import: a MIDI with notes outside the scale comes in locked to it
        var outside = new Line(Gen.TPB) { Poly = new List<PNote> { new() { Start = 0, Len = 24, Pitch = 30 }, new() { Start = 24, Len = 24, Pitch = 35 }, new() { Start = 48, Len = 24, Pitch = 40 } } };
        outside.SyncFromPoly();
        var tmp = Path.Combine(Path.GetTempPath(), "knokkin-import-test.mid");
        File.WriteAllBytes(tmp, Gen.Midi(outside, 140));
        ImportMidi(tmp);
        var imp = line.Poly ?? line.ToNotes();
        log.Add($"import F#1 B1 E2 into {ScaleLabel}: -> {string.Join(" ", imp.Select(n => Gen.NoteName(n.Pitch, loop.Key)))} · {status}");
        try { File.Delete(tmp); } catch { }
        // the detector: render the demo line with an 808 and listen to it
        genreIndex = 0;
        SetLoop(Gen.Demo(), keepSeed: true);
        var truth = line.ToNotes();
        engine.Train = 0; engine.SetLine(line, loop.Bpm, loop.Bars, null);
        var st = engine.Bounce();
        var mono = new float[st.Length / 2];
        for (int i = 0; i < mono.Length; ++i) mono[i] = (st[2 * i] + st[2 * i + 1]) / 65536f;
        var sw = System.Diagnostics.Stopwatch.StartNew();
        var r = BassDetect.Detect(mono, Engine.SampleRate, loop.Bpm, loop.Bars, detect);
        int hit = truth.Count(t => r.Notes.Any(n => Math.Abs(n.Start - t.Start) <= 6 && (n.Pitch - t.Pitch) % 12 == 0));
        log.Add($"detector: {truth.Count} written notes, {r.Notes.Count} heard, {hit} matched in time and pitch class, confidence {r.Confidence:0.00}, {sw.ElapsedMilliseconds} ms");
        log.Add("written: " + string.Join(" ", truth.Select(n => $"{n.Start}:{n.Pitch}")));
        log.Add("heard:   " + string.Join(" ", r.Notes.Select(n => $"{n.Start}:{n.Pitch}{(n.Slide ? "~" : "")}")));
        return string.Join(Environment.NewLine, log) + Environment.NewLine;
    }
}
