using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The NEURAL NOTE page (round 22): NeuralNote's audio-to-MIDI inside the plug-in. Bring audio in (the last
/// CAPTURE or loaded loop, LOAD AUDIO, or a WAV dropped on the page), TRANSCRIBE it with the Basic Pitch network
/// (Neural.cs, on this computer), then tune NOTE SENS, SPLIT SENS, MIN NOTE and the key RANGE: the notes update at
/// once without running the network again, as NeuralNote does. Every note found shows in the preview; USE AS 808
/// LINE turns the bass voice (or every note, folded) into the line, SAVE MIDI writes all of them to a file.
/// </summary>
public sealed partial class MainForm
{
    readonly Neural.Settings nn = new();
    float[] nnAudio; string nnName = "";
    float[,] nnNote, nnOnset;
    List<Neural.Note> nnNotes = new();
    bool nnBusy, nnBassOnly = true; double nnProgress; CancellationTokenSource nnCts;
    int nnRange = 1;   // KNOKK FINDER listens to the low end only by default (round 38). 0 all keys, 1 bass (to C3), 2 low bass (to C2), 3 no sub (from C2)
    static readonly (string Name, int Lo, int Hi)[] NnRanges = { ("ALL KEYS", 21, 108), ("BASS · TO C3", 21, 48), ("LOW · TO C2", 21, 36), ("ABOVE C2", 36, 108) };
    View nnBack = View.Main;

    void SetNeuralSource(float[] audio, string name)
    {
        nnAudio = audio; nnName = name; nnNote = nnOnset = null; nnNotes = new();
    }

    void OpenNeural()
    {
        if (view != View.Neural) nnBack = view;
        trainsOpen = false; editing = false;
        if (nnAudio == null && loop.Audio != null) SetNeuralSource(loop.Audio, loop.Name);
        view = View.Neural;
        status = Neural.Available ? "Knokk Finder: bring in a loop, then TRANSCRIBE to find its bass line" : "The Knokk Finder model is missing next to the program";
        Invalidate();
    }

    void NeuralLoad(string path)
    {
        if (path.EndsWith(".mid", StringComparison.OrdinalIgnoreCase) || path.EndsWith(".midi", StringComparison.OrdinalIgnoreCase)) { ImportMidi(path); return; }
        try { SetNeuralSource(Wav.ReadMono(path), Path.GetFileNameWithoutExtension(path)); status = $"Loaded {nnName} for Knokk Finder · press TRANSCRIBE"; NeuralTranscribe(); }
        catch (Exception ex) { status = "Couldn't read that audio: " + ex.Message; }
        Invalidate();
    }

    void NeuralTranscribe()
    {
        if (nnAudio == null) { status = "Nothing to transcribe yet: CAPTURE, LOAD AUDIO or drop a WAV here"; return; }
        if (nnBusy) { nnCts?.Cancel(); return; }
        if (!Neural.Available) { status = "The Knokk Finder model is missing next to the program"; return; }
        nnBusy = true; nnProgress = 0; nnCts = new CancellationTokenSource();
        var audio = nnAudio; var ct = nnCts.Token; var set = nn;
        status = "Transcribing with the neural network…";
        Task.Run(() =>
        {
            try
            {
                var notes = Neural.Transcribe(audio, Engine.SampleRate, set, p => { nnProgress = p; try { BeginInvoke(Invalidate); } catch { } }, ct, out var note, out var onset);
                BeginInvoke(() =>
                {
                    nnNote = note; nnOnset = onset; nnNotes = notes; nnBusy = false;
                    status = $"Knokk Finder found {notes.Count} notes in {audio.Length / (double)Engine.SampleRate:0.0} s" + (notes.Count > 0 ? $" ({Gen.NoteName(notes.Min(x => x.Pitch), loop.Key)} to {Gen.NoteName(notes.Max(x => x.Pitch), loop.Key)})" : "");
                    Invalidate();
                });
            }
            catch (OperationCanceledException) { BeginInvoke(() => { nnBusy = false; status = "Transcription cancelled"; Invalidate(); }); }
            catch (Exception ex) { BeginInvoke(() => { nnBusy = false; status = "Knokk Finder couldn't run: " + ex.Message; Invalidate(); }); }
        });
    }

    /// <summary>A setting changed: the notes are made again from the network's output (instant).</summary>
    void NeuralRefresh()
    {
        nn.LowKey = NnRanges[nnRange].Lo; nn.HighKey = NnRanges[nnRange].Hi;
        if (nnNote != null) nnNotes = Neural.ToNotes(nnNote, nnOnset, nn);
    }

    List<Neural.Note> NnKept => nnBassOnly ? Neural.LowestVoice(nnNotes) : nnNotes;

    void NeuralCommand(string id, bool back)
    {
        int dir = back ? -1 : 1;
        static double Step(double v, double[] steps, int dir)
        {
            int i = 0; double best = double.MaxValue;
            for (int k = 0; k < steps.Length; ++k) if (Math.Abs(steps[k] - v) < best) { best = Math.Abs(steps[k] - v); i = k; }
            return steps[Math.Clamp(i + dir, 0, steps.Length - 1)];
        }
        switch (id)
        {
            case "load":
                using (var d = new OpenFileDialog { Filter = "Audio (WAV)|*.wav" }) if (d.ShowDialog(this) == DialogResult.OK) NeuralLoad(d.FileName);
                return;
            case "loop":
                if (loop.Audio == null) { status = "No loop yet: CAPTURE or LOAD one first"; break; }
                SetNeuralSource(loop.Audio, loop.Name); NeuralTranscribe(); break;
            case "go": NeuralTranscribe(); break;
            case "sens": nn.NoteSens = Step(nn.NoteSens, new double[] { 10, 20, 30, 40, 50, 60, 70, 80, 90 }, dir); NeuralRefresh(); break;
            case "split": nn.SplitSens = Step(nn.SplitSens, new double[] { 10, 20, 30, 40, 50, 60, 70, 80, 90 }, dir); NeuralRefresh(); break;
            case "min": nn.MinNoteMs = Step(nn.MinNoteMs, new double[] { 30, 60, 90, 127.7, 180, 250, 400 }, dir); NeuralRefresh(); break;
            case "range": nnRange = ((nnRange + dir) % NnRanges.Length + NnRanges.Length) % NnRanges.Length; NeuralRefresh(); break;
            case "keep": nnBassOnly = !nnBassOnly; break;
            case "line":
                {
                    var kept = NnKept;
                    if (kept.Count == 0) { status = "Nothing transcribed yet: press TRANSCRIBE"; break; }
                    var ticks = Neural.ToTicks(kept, loop.Bpm, 3);
                    LoadNotesAsLine(ticks, "Knokk Finder line");
                    break;
                }
            case "save":
                {
                    var kept = NnKept;
                    if (kept.Count == 0) { status = "Nothing transcribed yet: press TRANSCRIBE"; break; }
                    var ticks = Neural.ToTicks(kept, loop.Bpm, 1);
                    int end = ticks.Max(p => p.End);
                    var l = new Line(Math.Max(Gen.TPB, (end + Gen.TPB - 1) / Gen.TPB * Gen.TPB)) { Poly = ticks };
                    using var d = new SaveFileDialog { Filter = "MIDI file|*.mid", FileName = $"{(string.IsNullOrEmpty(nnName) ? "Knokk Finder" : nnName)} {loop.Bpm:0} BPM.mid" };
                    if (d.ShowDialog(this) == DialogResult.OK) { File.WriteAllBytes(d.FileName, Gen.Midi(l, loop.Bpm)); status = $"Saved {ticks.Count} notes to {Path.GetFileName(d.FileName)}"; }
                    break;
                }
            case "back": view = nnBack == View.Neural ? View.Main : nnBack; break;
        }
        Invalidate();
    }

    void NnRow(Graphics g, string id, float y, string label, string value)
    {
        using (var f = F(7, true)) Spaced(g, label, f, Soft(.85), 48, y + 6, .12f, 1);
        var r = new RectangleF(150, y, 106, 20);
        buttons["nn:" + id] = r;
        bool hv = r.Contains(mouse);
        using (var p = Round(r, 4))
        {
            using var br = new SolidBrush(hv ? A(Accent, .14) : A(Bg, .55)); g.FillPath(br, p);
            using var pen = new Pen(hv ? Accent : Edge); g.DrawPath(pen, p);
        }
        using (var f = F(8, true)) Spaced(g, value, f, T.Light ? Deep : Pale, r.X + r.Width / 2, r.Y + 5, .05f);
        using (var pen = new Pen(A(TextC, .5), 1.2f))
        {
            g.DrawLines(pen, new[] { new PointF(r.X + 8, r.Y + 6), new PointF(r.X + 5, r.Y + 10), new PointF(r.X + 8, r.Y + 14) });
            g.DrawLines(pen, new[] { new PointF(r.Right - 8, r.Y + 6), new PointF(r.Right - 5, r.Y + 10), new PointF(r.Right - 8, r.Y + 14) });
        }
    }

    void DrawNeural(Graphics g)
    {
        var area = new RectangleF(24, 66, 712, 388);
        DrawPanel(g, area);
        using (var f = F(16, true)) Spaced(g, "KNOKK FINDER", f, TextC, 46, 76, .14f, 1);
        using (var f = F(7)) Spaced(g, "FINDS THE LOW END · BASIC PITCH NETWORK · ON THIS COMPUTER · ESC BACK", f, Soft(.75), 714, 82, .06f, -1);
        // the source
        var src = new RectangleF(46, 104, 210, 38);
        using (var p = Round(src, 5))
        {
            using var br = new SolidBrush(A(Bg, .6)); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        using (var f = F(6.3f, true)) Spaced(g, "SOURCE", f, Soft(.7), src.X + 8, src.Y + 5, .14f, 1);
        string srcText = nnAudio == null ? "NOTHING YET · CAPTURE OR LOAD" : $"{(nnName.Length > 18 ? nnName[..17] + "…" : nnName).ToUpperInvariant()} · {nnAudio.Length / (double)Engine.SampleRate:0.0} S";
        using (var f = F(8.5f, true)) Spaced(g, srcText, f, nnAudio == null ? Soft(.6) : TextC, src.X + 8, src.Y + 19, .04f, 1);
        Chip(g, "nn:load", new RectangleF(46, 148, 102, 22), "LOAD AUDIO", false, font: 7.5f);
        Chip(g, "nn:loop", new RectangleF(154, 148, 102, 22), "USE MY LOOP", false, font: 7.5f);
        // NeuralNote's controls
        NnRow(g, "sens", 182, "NOTE SENS", $"{nn.NoteSens:0}%");
        NnRow(g, "split", 208, "SPLIT SENS", $"{nn.SplitSens:0}%");
        NnRow(g, "min", 234, "MIN NOTE", $"{nn.MinNoteMs:0} MS");
        NnRow(g, "range", 260, "RANGE", NnRanges[nnRange].Name);
        NnRow(g, "keep", 286, "KEEP", nnBassOnly ? "BASS LINE" : "ALL NOTES");
        // TRANSCRIBE with its progress
        var go = new RectangleF(46, 318, 210, 34);
        bool gh = go.Contains(mouse);
        using (var p = Round(go, 6))
        {
            using var br = new LinearGradientBrush(go, Mix(T.Accent2, Color.White, gh ? .18 : .05), Mix(T.Accent2, Color.Black, .28), 90f); g.FillPath(br, p);
            if (nnBusy) { using var pb = new SolidBrush(A(Color.White, .28)); g.FillRectangle(pb, go.X, go.Y, go.Width * (float)nnProgress, go.Height); }
            using var pen = new Pen(A(Mix(T.Accent2, Color.White, .35), .8)); g.DrawPath(pen, p);
        }
        buttons["nn:go"] = go;
        using (var f = F(9.5f, true)) Spaced(g, nnBusy ? $"TRANSCRIBING {nnProgress * 100:0}%" : "TRANSCRIBE", f, InkOn(T.Accent2), go.X + go.Width / 2, go.Y + 6, .16f);
        using (var f = F(6)) Spaced(g, nnBusy ? "CLICK TO CANCEL" : "RUNS THE NETWORK ON THE SOURCE", f, A(InkOn(T.Accent2), .78), go.X + go.Width / 2, go.Y + 21, .12f);
        using (var f = F(6.5f)) using (var br = new SolidBrush(Soft(.6)))
            g.DrawString("Settings re-make the notes at once. Basic Pitch by Spotify (Apache-2.0); NeuralNote by Damien Ronssin.", f, br, new RectangleF(46, 360, 212, 30));

        // the preview: every note found, the kept ones lit
        var pr = new RectangleF(272, 104, 442, 282);
        using (var p = Round(pr, 6))
        {
            using var br = new SolidBrush(A(Mix(Ink, Color.Black, .45), .95)); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        var kept = new HashSet<Neural.Note>();
        var keptList = NnKept;
        double total = nnAudio == null ? 4 : Math.Max(1, nnAudio.Length / (double)Engine.SampleRate);
        int lo = 24, hi = 72;
        if (nnNotes.Count > 0) { lo = nnNotes.Min(x => x.Pitch) - 2; hi = nnNotes.Max(x => x.Pitch) + 2; if (hi - lo < 24) { int ex = 24 - (hi - lo); lo -= ex / 2; hi += ex - ex / 2; } }
        float X(double s) => pr.X + 6 + (float)(s / total) * (pr.Width - 12);
        float Y(int pch) => pr.Bottom - 16 - (pch - lo) * (pr.Height - 30) / Math.Max(1, hi - lo);
        using (var pen = new Pen(A(TextC, .05)))
        using (var f = F(6)) using (var tb = new SolidBrush(Soft(.55)))
            for (int pch = lo; pch <= hi; ++pch)
                if (pch % 12 == 0) { g.DrawLine(pen, pr.X + 4, Y(pch), pr.Right - 4, Y(pch)); g.DrawString(Gen.NoteName(pch, new Key { Pc = 0 }), f, tb, pr.X + 6, Y(pch) - 9); }
        using (var pen = new Pen(A(TextC, .07)))
        using (var f = F(6)) using (var tb = new SolidBrush(Soft(.5)))
        {
            double barSec = 240.0 / Math.Max(30, loop.Bpm);
            int every = 1; while (barSec * every / total * pr.Width < 28) every *= 2;
            for (int b = 0; b * barSec <= total; b += every) { float x = X(b * barSec); g.DrawLine(pen, x, pr.Y + 4, x, pr.Bottom - 14); g.DrawString((b + 1).ToString(), f, tb, x + 2, pr.Bottom - 12); }
        }
        var keptSet = keptList.Select(k => (k.Pitch, Math.Round(k.Start, 3))).ToHashSet();
        var st = g.Save(); g.SetClip(pr, CombineMode.Intersect);
        foreach (var n in nnNotes)
        {
            bool on = keptSet.Contains((n.Pitch, Math.Round(n.Start, 3)));
            float x0 = X(n.Start), x1 = Math.Max(x0 + 1.5f, X(n.End)), y = Y(n.Pitch);
            using var br = new SolidBrush(on ? A(Accent, .45 + .55 * Math.Clamp(n.Amp, 0, 1)) : A(TextC, .22));
            g.FillRectangle(br, x0, y - 1.8f, x1 - x0, 3.6f);
        }
        g.Restore(st);
        if (nnNotes.Count == 0)
            using (var f = F(8)) Spaced(g, nnBusy ? "LISTENING…" : nnAudio == null ? "DROP A WAV HERE, LOAD AUDIO OR CAPTURE" : "PRESS TRANSCRIBE", f, Soft(.6), pr.X + pr.Width / 2, pr.Y + pr.Height / 2 - 5, .12f);
        using (var f = F(7, true)) Spaced(g, $"{nnNotes.Count} NOTES · {keptList.Count} KEPT ({(nnBassOnly ? "BASS LINE" : "ALL")})", f, Accent, pr.X + 8, pr.Y + 6, .1f, 1);
        // what to do with them
        Chip(g, "nn:line", new RectangleF(272, 396, 170, 24), "USE AS 808 LINE", keptList.Count > 0, font: 8f);
        Chip(g, "nn:save", new RectangleF(448, 396, 130, 24), "SAVE MIDI", false, font: 8f);
        Chip(g, "nn:back", new RectangleF(584, 396, 130, 24), "BACK", false, font: 8f);
        if (!string.IsNullOrEmpty(status))
            using (var f = F(7.5f)) using (var br = new SolidBrush(Soft(.85)))
                g.DrawString(status, f, br, new RectangleF(46, 426, 668, 14));
    }
}
