using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The piano roll (EDIT): a full note editor in the spirit of a DAW's roll. Tools: draw, paint, select, slice, erase,
/// mute; chord stamps; snap from none to a bar; zoom and scroll both ways; a lane for velocity, pan and fine pitch;
/// and the usual edit tools: quantize, chop, glue, legato, arpeggiate, strum, flip, humanize, fit to the key,
/// duplicate, slide, colour, halve/double length, copy/cut/paste, transpose, nudge, undo and redo.
/// Notes live in Line.Poly; the 808 plays the lowest note of a stack with glide and the rest as chord voices.
/// </summary>
public sealed partial class MainForm
{
    enum RollTool { Draw, Paint, Select, Slice, Erase, Mute, Zoom, Play }   // FL: P B E C D T Z Y
    enum RDrag { None, Move, Resize, Paint, Rubber, Slice, Erase, Mute, Lane, Scroll, ZoomBox, Scrub, LaneRubber, LaneGroup, SlideMove, SlideLen, PendingDraw, RulerPick, RulerSel }
    bool slideDraw;   // FL Studio's slide toggle (round 63): a note drawn over a note becomes its slide note
    MouseButtons pendingButton;
    List<(PNote n, double v)> laneOrig = new();   // round 58: the highlighted bars' values when a group drag starts
    // FL's note properties box (double-click a note), as the plug-in: velocity, pan, fine, slide note, porta, mute, start, length
    PNote propsNote; List<PNote> propsBefore;
    RectangleF PropsBox => propsNote == null ? RectangleF.Empty : new RectangleF(Math.Min(Grid.Right - 222, Math.Max(Grid.X, Tx(propsNote.Start) + 12)), Grid.Y + 6, 222, 150);
    static readonly string[] PropRows = { "VELOCITY", "PAN", "FINE", "SLIDE NOTE", "PORTA (SLIDE IN)", "MUTE", "START", "LENGTH" };
    int lastScrubStart = -1;

    static readonly (string Name, int Ticks)[] Snaps = { ("NONE", 1), ("1/32", 3), ("1/6 BEAT", 4), ("1/16", 6), ("1/3 BEAT", 8), ("1/8", 12), ("1/4", 24), ("1/2", 48), ("BAR", 96) };
    static readonly (string Name, int[] Iv)[] Stamps =
    {
        ("OFF", new[] { 0 }), ("OCTAVE", new[] { 0, 12 }), ("POWER", new[] { 0, 7 }), ("MAJOR", new[] { 0, 4, 7 }), ("MINOR", new[] { 0, 3, 7 }),
        ("SUS2", new[] { 0, 2, 7 }), ("SUS4", new[] { 0, 5, 7 }), ("DIM", new[] { 0, 3, 6 }), ("AUG", new[] { 0, 4, 8 }), ("MAJ7", new[] { 0, 4, 7, 11 }),
        ("MIN7", new[] { 0, 3, 7, 10 }), ("DOM7", new[] { 0, 4, 7, 10 }), ("MIN9", new[] { 0, 3, 7, 10, 14 }), ("ADD9", new[] { 0, 4, 7, 14 }),
    };
    static readonly string[] Lanes = { "VELOCITY", "PAN", "FINE PITCH" };
    static readonly Color[] NoteColors = new[] { "#ff9f1c", "#ffd166", "#a7e22e", "#2ecc71", "#2ec4b6", "#4cc9f0", "#4361ee", "#7f5af0", "#b388ff", "#f72585", "#ff5d8f", "#c08552", "#adb5bd", "#f5f7ff", "#ff3b30" }
        .Select(ColorTranslator.FromHtml).ToArray();
    const int PMin = 12, PMax = 108;

    RollTool tool = RollTool.Draw;
    int snapIndex = 3, stampIndex, laneIndex, paintColor, lastLen = 6, topPitch = 48;
    double viewTicks, scrollT;
    float rowH = 11;
    bool keyRows = true, ghostChords = true;
    // the scale chooser: -1 follows the loop's key (minor or major on its root)
    int scaleIndex = -1, scaleRoot = -1;
    bool scaleLock = true, scaleOpen;   // IN SCALE starts on: everything stays in the scale
    Scales.Scale CurScale => scaleIndex >= 0 ? Scales.All[scaleIndex] : Scales.All[loop.Key.Minor ? 2 : 1];
    int CurRoot => scaleRoot >= 0 ? scaleRoot : loop.Key.Pc;
    bool InScale(int p) => Scales.In(p, CurRoot, CurScale.Iv);
    /// <summary>With IN SCALE on, a drawn, painted, moved or stamped note lands on the nearest note of the scale.</summary>
    int Fit(int p) => scaleLock ? Math.Clamp(Scales.Nearest(p, CurRoot, CurScale.Iv), PMin, PMax) : p;
    string PcName(int pc) { var s = Gen.NoteName(60 + pc, new Key { Pc = CurRoot, Minor = loop.Key.Minor }); return s.TrimEnd('0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '-'); }
    string ScaleLabel => $"{PcName(CurRoot)} {CurScale.Short}";
    List<PNote> clip = new();
    readonly Stack<Line> redo = new();

    RDrag rdrag; PointF rDown; double downTick; int downPitch; PNote dragNote; Line preDrag; bool dragChanged, muteTo;
    List<(PNote n, int start, int pitch, int len)> dragOrig = new();
    HashSet<PNote> rubberBase = new();
    int lastPaintTick, lastAuditioned = -1;

    // layout (face units)
    static readonly RectangleF RollPanel = new(24, 112, 712, 320);
    static readonly RectangleF Grid = new(68, 132, 664, 222);
    static readonly RectangleF Keys88 = new(28, 132, 38, 222);
    static readonly RectangleF Ruler = new(68, 116, 664, 15);
    static readonly RectangleF LaneR = new(68, 360, 664, 54);
    static readonly RectangleF ScrollR = new(68, 419, 664, 6);

    int SnapT => (ModifierKeys & Keys.Alt) != 0 ? 1 : Snaps[snapIndex].Ticks;
    double VT => viewTicks <= 0 || viewTicks > line.Ticks ? line.Ticks : viewTicks;
    int VisibleRows => (int)(Grid.Height / rowH);
    float Tx(double t) => Grid.X + (float)((t - scrollT) * Grid.Width / VT);
    double TickAt(float x) => scrollT + (x - Grid.X) * VT / Grid.Width;
    float Py(int p) => Grid.Y + (topPitch - p) * rowH;
    int PitchAt(float y) => topPitch - (int)Math.Floor((y - Grid.Y) / rowH);
    List<PNote> Notes => line.Poly;
    List<PNote> Targets => Notes.Any(n => n.Sel) ? Notes.Where(n => n.Sel).ToList() : Notes.ToList();

    // ------------------------------------------------------------------ state helpers

    void EnsurePoly()
    {
        if (line.Poly != null) return;
        line.Poly = line.ToNotes();
        line.SyncFromPoly();
        PushEngine();
    }

    /// <summary>Open the roll: notes ready, the whole loop in view, the line in the middle of the keys.</summary>
    void RollEnter()
    {
        EnsurePoly();
        // drill and Jersey club open on FL Studio's 1/3 beat (triplet 8ths), the rest on the 16ths (round 63)
        bool trip = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)].Name is "Drill" or "Jersey Club";
        if (trip && snapIndex == 3) snapIndex = 4; else if (!trip && snapIndex == 4) snapIndex = 3;
        viewTicks = line.Ticks > 4 * Gen.TPB ? 4 * Gen.TPB : line.Ticks; scrollT = 0;
        FocusPitches();
    }

    void FocusPitches()
    {
        var ps = Notes.Select(n => n.Pitch).ToList();
        int mid = ps.Count > 0 ? (ps.Min() + ps.Max()) / 2 : 30;
        topPitch = mid + VisibleRows / 2;
        ClampView();
    }

    void ClampView()
    {
        rowH = Math.Clamp(rowH, 6, 24);
        topPitch = Math.Clamp(topPitch, PMin + VisibleRows - 1, PMax);
        viewTicks = Math.Clamp(VT, 12, line.Ticks);
        scrollT = Math.Clamp(scrollT, 0, Math.Max(0, line.Ticks - VT));
    }

    void Snapshot() { undo.Push(line.Clone()); redo.Clear(); }

    void Commit(string msg = null)
    {
        Notes.RemoveAll(n => n.Len < 1 || n.Start >= line.Ticks || n.End <= 0);
        foreach (var n in Notes) { n.Start = Math.Max(0, n.Start); n.Len = Math.Clamp(n.Len, 1, line.Ticks - n.Start); n.Pitch = Math.Clamp(n.Pitch, PMin, PMax); }
        line.SyncFromPoly();
        PushEngine();
        if (msg != null) status = msg;
        Invalidate();
    }

    void Undo()
    {
        if (undo.Count == 0) { status = "Nothing to undo"; return; }
        redo.Push(line.Clone()); line = undo.Pop(); if (editing) EnsurePoly(); PushEngine(); status = "Undone";
    }

    void Redo()
    {
        if (redo.Count == 0) { status = "Nothing to redo"; return; }
        undo.Push(line.Clone()); line = redo.Pop(); if (editing) EnsurePoly(); PushEngine(); status = "Redone";
    }

    /// <summary>A slide note's own box: where its glide starts, how long it lasts, at the pitch it glides to.</summary>
    RectangleF SlideRect(PNote n)
    {
        float h = rowH - 1.6f, x = Tx(n.Start + n.SwAt);
        return new RectangleF(x, Py(n.Pitch + n.Swoop) + .6f, Math.Max(Math.Max(h * .9f + 4, 9), Tx(n.Start + n.SwAt + Math.Max(1, n.SwLen)) - x - .8f), h);
    }

    /// <summary>The note whose slide note is under the mouse (edge: on its right end, its length).</summary>
    PNote SlideAt(PointF p, out bool edge)
    {
        edge = false;
        if (!Grid.Contains(p)) return null;
        for (int i = Notes.Count - 1; i >= 0; --i)
        {
            var n = Notes[i]; if (n.Swoop == 0 || n.Mute) continue;
            var r = SlideRect(n); r.Inflate(0, .5f);
            if (r.Contains(p)) { edge = r.Width > 10 && p.X >= r.Right - 3; return n; }
        }
        return null;
    }

    PNote NoteAt(PointF p, out bool edge)
    {
        edge = false;
        if (!Grid.Contains(p)) return null;
        for (int i = Notes.Count - 1; i >= 0; --i)
        {
            var n = Notes[i];
            float x0 = Tx(n.Start), x1 = Tx(n.End), y = Py(n.Pitch);
            if (p.X >= x0 && p.X <= x1 + 1 && p.Y >= y && p.Y < y + rowH)
            {
                edge = x1 - x0 > 7 && p.X >= x1 - Math.Min(5, (x1 - x0) / 3);
                return n;
            }
        }
        return null;
    }

    int SnapFloor(double t) { int s = SnapT; return (int)Math.Floor(t / s) * s; }
    int SnapRound(double t) { int s = SnapT; return (int)Math.Round(t / s) * s; }

    void Audition(int pitch)
    {
        if (engine.Playing || pitch == lastAuditioned) return;
        lastAuditioned = pitch; engine.Audition(pitch);
    }

    // ------------------------------------------------------------------ drawing

    Color NoteColor(PNote n) => n.Color == 0 ? Accent : NoteColors[(n.Color - 1) % NoteColors.Length];

    void DrawPianoRoll(Graphics g)
    {
        EnsurePoly();
        ClampView();
        DrawRollToolbars(g);

        using (var p = Round(RollPanel, 6))
        {
            using var br = new SolidBrush(Ink); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        bool Black(int n) => n % 12 is 1 or 3 or 6 or 8 or 10;
        bool InKey(int n) => InScale(n);

        var st = g.Save();
        g.SetClip(new RectangleF(Grid.X, Grid.Y, Grid.Width, Grid.Height));
        // rows: black keys darker, the key's notes lit, the root marked
        for (int n = topPitch; n > topPitch - VisibleRows - 1 && n >= PMin; --n)
        {
            float y = Py(n);
            double a = Black(n) ? .012 : .035;
            if (keyRows) a = InKey(n) ? a + .035 : a * .35;
            using (var br = new SolidBrush(A(TextC, a))) g.FillRectangle(br, Grid.X, y, Grid.Width, rowH - .6f);
            if (keyRows && InKey(n)) { using var sb = new SolidBrush(A(Accent, ((n - CurRoot) % 12 + 12) % 12 == 0 ? .10 : .035)); g.FillRectangle(sb, Grid.X, y, Grid.Width, rowH - .6f); }
            if (n % 12 == 0) { using var cp = new Pen(A(TextC, .10)); g.DrawLine(cp, Grid.X, y + rowH - .5f, Grid.Right, y + rowH - .5f); }
        }
        // ghost chords: the loop's chord tones, beat by beat
        if (ghostChords && loop.Chords.Length > 0)
            for (int h = 0; h < loop.Chords.Length && h * Gen.BEAT < line.Ticks; ++h)
            {
                var c = loop.Chords[h];
                float x0 = Tx(h * Gen.BEAT), x1 = Tx((h + 1) * Gen.BEAT);
                if (x1 < Grid.X || x0 > Grid.Right) continue;
                using var gb = new SolidBrush(A(Accent2(), .07));
                for (int n = topPitch; n > topPitch - VisibleRows - 1 && n >= PMin; --n)
                    if (c.Has(n % 12)) g.FillRectangle(gb, x0, Py(n) + 1, x1 - x0, rowH - 2.5f);
            }
        // grid lines: snap, beats, bars
        int step = Snaps[snapIndex].Ticks; while (Tx(step) - Tx(0) < 5) step *= 2;
        for (int t = (int)(scrollT / step) * step; t <= scrollT + VT + step; t += step)
        {
            var c = t % Gen.TPB == 0 ? A(TextC, .20) : t % Gen.BEAT == 0 ? A(TextC, .09) : A(TextC, .04);
            using var pen = new Pen(c); g.DrawLine(pen, Tx(t), Grid.Y, Tx(t), Grid.Bottom);
        }
        // the end of the loop
        if (Tx(line.Ticks) < Grid.Right) { using var eb = new SolidBrush(A(Color.Black, .35)); g.FillRectangle(eb, Tx(line.Ticks), Grid.Y, Grid.Right - Tx(line.Ticks), Grid.Height); }

        // slides: dotted ramps into a sliding note from the previous lead note
        var leads = Notes.Where(n => !n.Mute).GroupBy(n => n.Start).Select(gr => gr.OrderBy(n => n.Pitch).First()).OrderBy(n => n.Start).ToList();
        for (int i = 1; i < leads.Count; ++i)
            if (leads[i].Slide)
            {
                using var pen = new Pen(A(NoteColor(leads[i]), .7), 1.4f) { DashStyle = DashStyle.Dot };
                float x = Tx(leads[i].Start);
                g.DrawLine(pen, Math.Max(Tx(leads[i - 1].Start), x - 14), Py(leads[i - 1].Pitch) + rowH / 2, x, Py(leads[i].Pitch) + rowH / 2);
            }

        // notes
        PNote hover = null; bool hoverEdge = false;
        if (rdrag == RDrag.None) hover = NoteAt(mouse, out hoverEdge);
        using var nameFont = F(Math.Min(8, rowH - 2.5f), true);
        foreach (var n in Notes)
        {
            float x = Tx(n.Start), w = Math.Max(2.5f, Tx(n.End) - x - .8f), y = Py(n.Pitch) + .6f, h = rowH - 1.6f;
            if (x > Grid.Right || x + w < Grid.X || y > Grid.Bottom || y + h < Grid.Y) continue;
            var col = NoteColor(n);
            double vel = Math.Clamp(n.Vel / 127.0, .05, 1);
            var r = new RectangleF(x, y, w, h);
            using (var p = Round(r, Math.Min(2.5f, h / 3)))
            {
                if (n.Mute)
                {
                    using var mb = new SolidBrush(A(Dim, .18)); g.FillPath(mb, p);
                    using var mp = new Pen(A(Dim, .6)) { DashStyle = DashStyle.Dash }; g.DrawPath(mp, p);
                }
                else
                {
                    using var br = new LinearGradientBrush(new RectangleF(x, y - .5f, w, h + 1), Mix(col, Color.White, n.Sel ? .38 : .14), Mix(col, Color.Black, .25), 90f);
                    var st2 = g.Save();
                    g.FillPath(br, p);
                    // velocity shows as how full the note is lit
                    using (var vb = new SolidBrush(A(Color.Black, .45 * (1 - vel)))) g.FillPath(vb, p);
                    g.Restore(st2);
                    using var pen = new Pen(n.Sel ? Color.White : n == hover ? A(Color.White, .8) : Mix(col, Color.Black, .55), n.Sel ? 1.3f : 1f);
                    g.DrawPath(pen, p);
                }
            }
            if (n.Slide && !n.Mute)
            {
                using var sb = new SolidBrush(A(Color.White, .85));
                g.FillPolygon(sb, new[] { new PointF(x + 2, y + 1.5f), new PointF(x + 2 + h * .55f, y + h / 2), new PointF(x + 2, y + h - 1.5f) });
            }
            if (w > 22 && rowH >= 9)
            {
                using var tb = new SolidBrush(n.Mute ? Dim : A(Color.Black, .78));
                g.DrawString(Gen.NoteName(n.Pitch, loop.Key), nameFont, tb, x + (n.Slide ? h * .6f + 3 : 3), y + h / 2 - nameFont.Size * .62f);
            }
            if (n == hover && hoverEdge) { using var ep = new Pen(A(Color.White, .9), 1.5f); g.DrawLine(ep, x + w - 2, y + 2, x + w - 2, y + h - 2); }
        }

        // slide notes (FL Studio's): a short mark at the pitch the 808 rises to, with the slide triangle and a thin
        // line from the note it starts on
        foreach (var n in Notes)
        {
            if (n.Swoop == 0 || n.Mute) continue;
            int sp = n.Pitch + n.Swoop; if (sp < 0 || sp > 127) continue;
            var sr = SlideRect(n); float x = sr.X, y = sr.Y, h = sr.Height, w = sr.Width;
            if (x > Grid.Right || x + w < Grid.X || y > Grid.Bottom || y + h < Grid.Y) continue;
            var col = Mix(NoteColor(n), Color.White, .35);
            using (var lp = new Pen(A(col, .65), 1f)) g.DrawBezier(lp, x, Py(n.Pitch) + rowH / 2, x + w * .35f, Py(n.Pitch) + rowH / 2, x + w * .5f, y + h / 2, x + w, y + h / 2);
            using (var p = Round(new RectangleF(x, y, w, h), Math.Min(2f, h / 3)))
            {
                using var sb = new SolidBrush(A(col, .92)); g.FillPath(sb, p);
                using var pp = new Pen(A(Color.Black, .55)); g.DrawPath(pp, p);
            }
            using var tb2 = new SolidBrush(A(Color.Black, .8));
            g.FillPolygon(tb2, new[] { new PointF(x + 2, y + 1.5f), new PointF(x + 2 + h * .55f, y + h / 2), new PointF(x + 2, y + h - 1.5f) });
        }

        // rubber band and slice previews
        if (rdrag == RDrag.Rubber)
        {
            var rr = RectangleF.FromLTRB(Math.Min(rDown.X, mouse.X), Math.Min(rDown.Y, mouse.Y), Math.Max(rDown.X, mouse.X), Math.Max(rDown.Y, mouse.Y));
            using var rb = new SolidBrush(A(Accent, .10)); g.FillRectangle(rb, rr);
            using var rp = new Pen(A(Accent, .8)) { DashStyle = DashStyle.Dash }; g.DrawRectangle(rp, rr.X, rr.Y, rr.Width, rr.Height);
        }
        if (rdrag == RDrag.Slice)
        {
            float sx = Tx(SnapRound(downTick));
            using var sp = new Pen(Color.White, 1.4f) { DashStyle = DashStyle.Dash };
            g.DrawLine(sp, sx, Math.Min(rDown.Y, mouse.Y) - 4, sx, Math.Max(rDown.Y, mouse.Y) + 4);
        }
        if (engine.Playing) { using var pen = new Pen(A(TextC, .75), 1.2f); float px = Tx(engine.PlayTick); g.DrawLine(pen, px, Grid.Y, px, Grid.Bottom); }
        g.Restore(st);

        DrawKeyboard(g, Black);
        DrawRuler(g);
        DrawLane(g);
        DrawRollScroll(g);
        DrawRollFooter(g);
        if (rdrag == RDrag.ZoomBox)
        {
            var zr = RectangleF.FromLTRB(Math.Min(rDown.X, mouse.X), Math.Min(rDown.Y, mouse.Y), Math.Max(rDown.X, mouse.X), Math.Max(rDown.Y, mouse.Y));
            using var zb = new SolidBrush(A(Accent, .12)); g.FillRectangle(zb, zr); using var zp = new Pen(A(Accent, .9)); g.DrawRectangle(zp, zr.X, zr.Y, zr.Width, zr.Height);
        }
        DrawPropsBox(g);
        if (scaleOpen) DrawScalePicker(g);
    }

    static readonly RectangleF ScalePanel = new(56, 112, 648, 318);

    /// <summary>The scale chooser: a root, one of the scales, and whether drawn notes are kept on it.</summary>
    void DrawScalePicker(Graphics g)
    {
        // the controls under the panel stop answering while it is open
        foreach (var k in buttons.Keys.Where(k => ScalePanel.IntersectsWith(buttons[k])).ToList()) buttons.Remove(k);
        using (var sh = new SolidBrush(A(Color.Black, .45))) g.FillRectangle(sh, RollPanel);
        using (var p = Round(ScalePanel, 8))
        {
            using var br = new SolidBrush(Mix(Ink, Bg, .3)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, .7), 1.4f); g.DrawPath(pen, p);
        }
        using (var f = F(15, true)) Spaced(g, "SCALE", f, TextC, 76, 122, .14f, 1);
        using (var f = F(7)) Spaced(g, "LIGHTS THE KEYS · IN SCALE KEEPS DRAWN NOTES ON THEM · ESC CLOSES", f, Soft(.8), 686, 128, .06f, -1);

        using (var f = F(6.5f, true)) Spaced(g, "ROOT", f, Soft(.8), 76, 148, .16f, 1);
        for (int pc = 0; pc < 12; ++pc)
            Chip(g, "pr:sroot:" + pc, new RectangleF(76 + pc * 51, 159, 47, 21), PcName(pc), pc == CurRoot, font: 8.5f);

        using (var f = F(6.5f, true)) Spaced(g, $"SCALE · {Scales.All.Length} TO CHOOSE FROM", f, Soft(.8), 76, 189, .16f, 1);
        int cur = Array.IndexOf(Scales.All, CurScale);
        for (int i = 0; i < Scales.All.Length; ++i)
        {
            var r = new RectangleF(76 + (i % 5) * 122, 200 + (i / 5) * 26, 117, 22);
            Chip(g, "pr:sc:" + i, r, Scales.All[i].Short, i == cur, font: 7.5f);
        }

        var s = CurScale;
        string notes = string.Join("  ", s.Iv.Select(i => PcName((CurRoot + i) % 12)));
        using (var f = F(10, true)) Spaced(g, $"{PcName(CurRoot)} {s.Name.ToUpperInvariant()}", f, T.Light ? Deep : Accent, 76, 362, .06f, 1);
        using (var f = F(8)) Spaced(g, $"{notes}   ·   {Scales.Steps(s.Iv)}", f, TextC, 76, 380, .04f, 1);

        Chip(g, "pr:lock", new RectangleF(76, 400, 128, 22), scaleLock ? "IN SCALE · ON" : "IN SCALE · OFF", scaleLock, hot: true, font: 7.5f);
        Chip(g, "pr:sfollow", new RectangleF(210, 400, 140, 22), "FOLLOW LOOP KEY", scaleIndex < 0 && scaleRoot < 0, font: 7.5f);
        Chip(g, "pr:op:scale", new RectangleF(356, 400, 150, 22), "MOVE NOTES INTO SCALE", false, font: 7.5f);
        Chip(g, "pr:sclose", new RectangleF(606, 400, 82, 22), "DONE", false, font: 7.5f);
    }

    Color Accent2() => T.Accent2;
    static Color Mix(Color a, Color b, double t) => Color.FromArgb(
        (int)(a.A + (b.A - a.A) * t), (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));

    void DrawKeyboard(Graphics g, Func<int, bool> black)
    {
        var st = g.Save();
        g.SetClip(Keys88);
        int hoverKey = Keys88.Contains(mouse) ? PitchAt(mouse.Y) : -1;
        using var f = F(Math.Min(7.5f, rowH - 2.5f), true);
        for (int n = topPitch; n > topPitch - VisibleRows - 1 && n >= PMin; --n)
        {
            float y = Py(n);
            bool bk = black(n), hv = n == hoverKey || (dragNote != null && dragNote.Pitch == n && rdrag == RDrag.Move);
            var c = bk ? Hex("#15161b") : Hex("#e9e9ee");
            // the scale lights its keys on the keyboard: the root strongest, the other scale notes softer
            bool inS = keyRows && InScale(n), isRoot = inS && ((n - CurRoot) % 12 + 12) % 12 == 0;
            if (inS) c = Mix(c, Accent, isRoot ? .75 : bk ? .45 : .30);
            else if (keyRows && !bk) c = Hex("#b9b9c0");
            if (hv) c = Mix(c, Color.White, .45);
            using (var br = new SolidBrush(c)) g.FillRectangle(br, Keys88.X, y, bk ? Keys88.Width * .66f : Keys88.Width, rowH - .6f);
            if (bk) { using var wb = new SolidBrush(inS ? Mix(Hex("#d6d6dc"), Accent, .3) : Hex("#d6d6dc")); g.FillRectangle(wb, Keys88.X + Keys88.Width * .66f, y, Keys88.Width * .34f, rowH - .6f); }
            if (inS) { using var dot = new SolidBrush(isRoot ? Color.White : A(Color.White, .7)); g.FillEllipse(dot, Keys88.X + 2, y + rowH / 2 - 1.5f, 3, 3); }
            if ((n % 12 == 0 || isRoot) && rowH >= 8)
            {
                using var tb = new SolidBrush(isRoot ? (bk ? Color.White : Deep) : Hex("#555761"));
                var name = Gen.NoteName(n, loop.Key);
                var sz = g.MeasureString(name, f, 100, StringFormat.GenericTypographic);
                g.DrawString(name, f, tb, Keys88.Right - sz.Width - 2, y + rowH / 2 - sz.Height / 2, StringFormat.GenericTypographic);
            }
        }
        g.Restore(st);
        using var pen = new Pen(Edge); g.DrawRectangle(pen, Keys88.X, Keys88.Y, Keys88.Width, Keys88.Height);
    }

    void DrawRuler(Graphics g)
    {
        var st = g.Save();
        g.SetClip(new RectangleF(Ruler.X, Ruler.Y - 2, Ruler.Width, Ruler.Height + 2));
        using (var br = new SolidBrush(A(Bg, .6))) g.FillRectangle(br, Ruler);
        using var f = F(8, true); using var cf = F(7.5f, true);
        for (int t = 0; t <= line.Ticks; t += Gen.BEAT)
        {
            float x = Tx(t);
            bool bar = t % Gen.TPB == 0;
            using var pen = new Pen(A(TextC, bar ? .45 : .18)); g.DrawLine(pen, x, Ruler.Bottom - (bar ? 9 : 4), x, Ruler.Bottom);
            if (bar && t < line.Ticks) { using var tb = new SolidBrush(TextC); g.DrawString((t / Gen.TPB + 1).ToString(), f, tb, x + 2, Ruler.Y); }
        }
        for (int h = 0; h < loop.Chords.Length; ++h)
        {
            if (h > 0 && loop.Chords[h].Same(loop.Chords[h - 1])) continue;
            using var cb = new SolidBrush(Accent);
            g.DrawString(Gen.Label(loop.Chords[h], loop.Key), cf, cb, Tx(h * Gen.BEAT) + 14, Ruler.Y + .5f);
        }
        if (engine.Playing)
        {
            float px = Tx(engine.PlayTick);
            using var pb = new SolidBrush(TextC);
            g.FillPolygon(pb, new[] { new PointF(px - 4, Ruler.Y + 4), new PointF(px + 4, Ruler.Y + 4), new PointF(px, Ruler.Bottom) });
        }
        g.Restore(st);
        using var lp = new Pen(Edge); g.DrawLine(lp, Ruler.X, Ruler.Bottom, Ruler.Right, Ruler.Bottom);
        using (var f2 = F(6.5f)) using (var db = new SolidBrush(Soft(.7))) g.DrawString("PLAY\nFROM", f2, db, 32, 115);
    }

    void DrawLane(Graphics g)
    {
        using (var br = new SolidBrush(A(Bg, .55))) g.FillRectangle(br, LaneR);
        using (var pen = new Pen(Edge)) g.DrawRectangle(pen, LaneR.X, LaneR.Y, LaneR.Width, LaneR.Height);
        using (var f = F(6.5f, true)) using (var db = new SolidBrush(Accent))
            g.DrawString(Lanes[laneIndex] == "FINE PITCH" ? "FINE" : Lanes[laneIndex] == "VELOCITY" ? "VEL" : "PAN", f, db, 30, LaneR.Y + 2);
        using (var f = F(6)) using (var db = new SolidBrush(Soft(.6))) g.DrawString("click to\nswitch", f, db, 30, LaneR.Y + 14);
        buttons["pr:lane"] = new RectangleF(26, LaneR.Y, 40, LaneR.Height);
        bool centred = laneIndex != 0;
        if (centred) { using var mp = new Pen(A(TextC, .15)) { DashStyle = DashStyle.Dot }; g.DrawLine(mp, LaneR.X, LaneR.Y + LaneR.Height / 2, LaneR.Right, LaneR.Y + LaneR.Height / 2); }
        var st = g.Save();
        g.SetClip(LaneR);
        for (int t = 0; t <= line.Ticks; t += Gen.TPB) { using var bp = new Pen(A(TextC, .12)); g.DrawLine(bp, Tx(t), LaneR.Y, Tx(t), LaneR.Bottom); }
        bool anySel = Notes.Any(n => n.Sel);
        // the highlight, shaded across the lane (round 58), and the band being dragged
        foreach (var n in Notes.Where(n => n.Sel)) { using var hb = new SolidBrush(A(Accent, .12)); g.FillRectangle(hb, Tx(n.Start), LaneR.Y, Math.Max(2, Tx(n.End) - Tx(n.Start)), LaneR.Height); }
        if (rdrag == RDrag.LaneRubber) { float x0 = Math.Min(rDown.X, mouse.X), x1 = Math.Max(rDown.X, mouse.X), y0 = Math.Clamp(Math.Min(rDown.Y, mouse.Y), LaneR.Y, LaneR.Bottom), y1 = Math.Clamp(Math.Max(rDown.Y, mouse.Y), LaneR.Y, LaneR.Bottom); if (y1 - y0 < 4) { y0 = LaneR.Y; y1 = LaneR.Bottom; } using var rb = new SolidBrush(A(Accent, .16)); g.FillRectangle(rb, x0, y0, x1 - x0, y1 - y0); using var rp = new Pen(A(Accent, .9)); g.DrawRectangle(rp, x0, y0, x1 - x0, y1 - y0); }
        foreach (var n in Notes.OrderBy(n => n.Sel))
        {
            float x = Tx(n.Start);
            if (x < LaneR.X - 2 || x > LaneR.Right + 2) continue;
            float v = (float)LaneValue(n);
            float yBase = centred ? LaneR.Y + LaneR.Height / 2 : LaneR.Bottom - 2, y = LaneR.Bottom - 3 - v * (LaneR.Height - 7);
            var col = n.Mute ? A(Dim, .5) : !anySel || n.Sel ? NoteColor(n) : A(NoteColor(n), .35);
            using var pen = new Pen(col, 1.6f); g.DrawLine(pen, x + 1, yBase, x + 1, y);
            using var hb = new SolidBrush(col); g.FillEllipse(hb, x - 1.6f, y - 2.6f, 5.2f, 5.2f);
        }
        g.Restore(st);
    }

    /// <summary>The note's lane value as 0..1 (bottom to top).</summary>
    double LaneValue(PNote n) => laneIndex switch
    {
        0 => (n.Vel - 1) / 126.0,
        1 => (n.Pan + 100) / 200.0,
        _ => (n.Fine + 100) / 200.0,
    };

    void SetLaneValue(PNote n, double v)
    {
        v = Math.Clamp(v, 0, 1);
        if (laneIndex == 0) n.Vel = (int)Math.Round(1 + v * 126);
        else if (laneIndex == 1) n.Pan = (int)Math.Round(v * 200 - 100);
        else n.Fine = (int)Math.Round(v * 200 - 100);
    }

    void DrawRollScroll(Graphics g)
    {
        using (var br = new SolidBrush(A(TextC, .06))) using (var p = Round(ScrollR, 3)) g.FillPath(br, p);
        float x0 = ScrollR.X + (float)(scrollT / line.Ticks) * ScrollR.Width, w = (float)(VT / line.Ticks) * ScrollR.Width;
        using (var br = new SolidBrush(ScrollR.Contains(mouse) || rdrag == RDrag.Scroll ? A(Accent, .8) : A(TextC, .28)))
        using (var p = Round(new RectangleF(x0, ScrollR.Y, Math.Max(10, w), ScrollR.Height), 3)) g.FillPath(br, p);
    }

    void DrawRollFooter(Graphics g)
    {
        float x = 26;
        Chip(g, "pr:lane", new RectangleF(x, 437, 86, 18), "LANE · " + Lanes[laneIndex].Split(' ')[0], true, font: 6.8f); x += 90;
        Chip(g, "pr:zoomout", new RectangleF(x, 437, 22, 18), "−", false, font: 9); x += 25;
        Chip(g, "pr:zoomin", new RectangleF(x, 437, 22, 18), "+", false, font: 9); x += 25;
        Chip(g, "pr:fit", new RectangleF(x, 437, 34, 18), "FIT", false, font: 6.8f); x += 37;
        Chip(g, "pr:rows", new RectangleF(x, 437, 60, 18), "KEY ROWS", keyRows, font: 6.8f); x += 63;
        Chip(g, "pr:ghost", new RectangleF(x, 437, 58, 18), "CHORDS", ghostChords, font: 6.8f); x += 61;
        Chip(g, "pr:lock", new RectangleF(x, 437, 64, 18), "IN SCALE", scaleLock, font: 6.8f); x += 67;

        var hn = NoteAt(mouse, out _);
        int sel = Notes.Count(n => n.Sel);
        string info = hn != null
            ? $"{Gen.NoteName(hn.Pitch, loop.Key)} · BAR {hn.Start / Gen.TPB + 1}.{hn.Start % Gen.TPB / Gen.BEAT + 1} · LEN {hn.Len} · VEL {hn.Vel} · PAN {hn.Pan:+0;-0;0} · FINE {hn.Fine:+0;-0;0}¢{(hn.Slide ? " · SLIDE" : "")}{(hn.Swoop != 0 ? $" · SLIDE NOTE {hn.Swoop:+0;-0}" : "")}{(hn.Mute ? " · MUTED" : "")}"
            : $"{Notes.Count} NOTES{(sel > 0 ? $" · {sel} SELECTED" : "")} · {ToolHint()}";
        using var f = F(6.8f);
        if (SpacedWidth(g, info, f, .03f) > 734 - x) info = hn != null ? info : $"{Notes.Count} NOTES{(sel > 0 ? $" · {sel} SELECTED" : "")} · {ScaleLabel}";
        Spaced(g, info, f, Soft(.85), 734, 441.5f, .03f, -1);
    }

    void DrawPropsBox(Graphics g)
    {
        if (propsNote == null) return;
        if (!Notes.Contains(propsNote)) { propsNote = null; return; }
        var B = PropsBox; var n = propsNote;
        using (var sh = Round(new RectangleF(B.X + 2, B.Y + 3, B.Width, B.Height), 6)) { using var sb = new SolidBrush(A(Color.Black, .5)); g.FillPath(sb, sh); }
        using (var p = Round(B, 6)) { using var bb = new SolidBrush(Mix(Ink, Color.Black, .2)); g.FillPath(bb, p); using var pen = new Pen(A(Accent, .9), 1.2f); g.DrawPath(pen, p); }
        int nsel = n.Sel ? Notes.Count(x => x.Sel) : 1;
        using (var f = F(6.8f, true)) Spaced(g, "NOTE PROPERTIES · " + (nsel > 1 ? $"{nsel} NOTES" : Gen.NoteName(n.Pitch, loop.Key)), f, Accent, B.X + 10, B.Y + 6, .1f, 1);
        string[] vals = { $"{n.Vel}", n.Pan == 0 ? "CENTRE" : n.Pan < 0 ? $"{-n.Pan} L" : $"{n.Pan} R", $"{n.Fine:+0;-0;0}¢", n.Swoop == 0 ? "OFF" : $"{n.Swoop:+0;-0}",
                          n.Slide ? "ON" : "OFF", n.Mute ? "ON" : "OFF", $"{n.Start / Gen.TPB + 1}:{n.Start % Gen.TPB / 6 + 1}:{n.Start % 6}", $"{n.Len} TICKS" };
        for (int r = 0; r < PropRows.Length; ++r)
        {
            float y = B.Y + 20 + r * 14f;
            using (var f = F(6, true)) Spaced(g, PropRows[r], f, Soft(.75), B.X + 10, y + 2, .06f, 1);
            using (var f = F(6.6f, true)) Spaced(g, vals[r], f, TextC, B.X + 130, y + 1.5f, .04f);
            for (int k = 0; k < 2; ++k)
            {
                var b = new RectangleF(B.X + 160 + k * 26, y, 22, 11.5f); bool hv = b.Contains(mouse);
                using (var bp = Round(b, 3)) { using var fb = new SolidBrush(A(hv ? Accent : Color.White, hv ? .35 : .08)); g.FillPath(fb, bp); using var pp = new Pen(A(Accent, .6), .7f); g.DrawPath(pp, bp); }
                using var f = F(7.5f, true); Spaced(g, k == 0 ? "−" : "+", f, TextC, b.X + b.Width / 2, b.Y + 1, 0);
            }
        }
        for (int k = 0; k < 2; ++k)
        {
            var b = new RectangleF(B.X + 10 + k * 104, B.Bottom - 18, 96, 13); bool hv = b.Contains(mouse);
            using (var bp = Round(b, 4)) { using var fb = new SolidBrush(A(k == 0 ? Accent : Color.White, hv ? .55 : .2)); g.FillPath(fb, bp); }
            using var f = F(6.4f, true); Spaced(g, k == 0 ? "ACCEPT" : "RESET", f, TextC, b.X + b.Width / 2, b.Y + 3, .1f);
        }
    }

    /// <summary>One field of the note properties box (-1 / +1); the whole selection takes it when the note is in it.</summary>
    void PropsChange(int field, int dir)
    {
        var tg = propsNote.Sel ? Notes.Where(x => x.Sel).ToList() : new List<PNote> { propsNote };
        int s = Math.Max(1, Snaps[snapIndex].Ticks);
        int[] swoops = { -12, 0, 3, 5, 7, 12, 19, 24 };
        Snapshot();
        foreach (var n in tg)
            switch (field)
            {
                case 0: n.Vel = Math.Clamp(n.Vel + dir * 5, 1, 127); break;
                case 1: n.Pan = Math.Clamp(n.Pan + dir * 10, -100, 100); break;
                case 2: n.Fine = Math.Clamp(n.Fine + dir * 5, -100, 100); break;
                case 3: { int k = Math.Max(0, Array.IndexOf(swoops, n.Swoop)); if (Array.IndexOf(swoops, n.Swoop) < 0) k = 1; n.Swoop = swoops[Math.Clamp(k + dir, 0, swoops.Length - 1)]; break; }
                case 4: n.Slide = !n.Slide; break;
                case 5: n.Mute = !n.Mute; break;
                case 6: n.Start = Math.Clamp(n.Start + dir * s, 0, line.Ticks - 1); break;
                default: n.Len = Math.Clamp(n.Len + dir * s, 1, line.Ticks - n.Start); break;
            }
        Commit("Note properties");
        if (field == 0 || field == 3) Audition(propsNote.Pitch + (field == 3 ? propsNote.Swoop : 0));
    }

    /// <summary>The note properties box takes the click when it is open (true: handled).</summary>
    bool PropsMouseDown(MouseEventArgs e, PNote hit)
    {
        if (propsNote != null)
        {
            var B = PropsBox;
            if (B.Contains(mouse))
            {
                for (int r = 0; r < PropRows.Length; ++r)
                    for (int k = 0; k < 2; ++k)
                        if (new RectangleF(B.X + 160 + k * 26, B.Y + 20 + r * 14f, 22, 11.5f).Contains(mouse)) { PropsChange(r, k == 0 ? -1 : 1); return true; }
                if (new RectangleF(B.X + 10, B.Bottom - 18, 96, 13).Contains(mouse)) { propsNote = null; status = "Note properties set"; Invalidate(); return true; }
                if (new RectangleF(B.X + 114, B.Bottom - 18, 96, 13).Contains(mouse)) { Snapshot(); Notes.Clear(); Notes.AddRange(propsBefore.Select(n => n.Copy())); propsNote = null; Commit("Note properties put back"); return true; }
                return true;
            }
            propsNote = null; Invalidate();
        }
        if (e.Clicks == 2 && hit != null && e.Button == MouseButtons.Left)
        {
            // FL: double-click a note opens its properties
            if (!hit.Sel) { foreach (var n in Notes) n.Sel = false; hit.Sel = true; }
            propsNote = hit; propsBefore = Notes.Select(n => n.Copy()).ToList();
            status = "Note properties: click − and + (ACCEPT closes, RESET puts it back)"; Invalidate(); return true;
        }
        return false;
    }

    string ToolHint() => tool switch
    {
        RollTool.Zoom => "DRAG A BOX TO ZOOM IN · RIGHT-CLICK ZOOMS OUT · PGUP / PGDN",
        RollTool.Play => "CLICK OR DRAG OVER NOTES TO HEAR THEM",
        RollTool.Draw => "CLICK DRAWS · EDGE RESIZES · RIGHT-CLICK DELETES",
        RollTool.Paint => "DRAG TO PAINT · RIGHT-DRAG DELETES",
        RollTool.Select => "DRAG A BOX · CTRL ADDS",
        RollTool.Slice => "DRAG DOWN THROUGH NOTES TO CUT",
        RollTool.Erase => "CLICK OR DRAG TO DELETE",
        _ => "CLICK OR DRAG TO MUTE",
    };

    void DrawRollToolbars(Graphics g)
    {
        float x = 24;
        using var f = F(7.2f, true);
        float Wd(string s, float pad = 14) => g.MeasureString(s, f, 1000, StringFormat.GenericTypographic).Width + s.Length * .5f + pad;
        foreach (var (t, label) in new[] { (RollTool.Draw, "DRAW"), (RollTool.Paint, "PAINT"), (RollTool.Select, "SELECT"), (RollTool.Slice, "SLICE"), (RollTool.Erase, "ERASE"), (RollTool.Mute, "MUTE"), (RollTool.Zoom, "ZOOM"), (RollTool.Play, "PLAY") })
        {
            float w = Wd(label, 8); Chip(g, "pr:tool:" + t, new RectangleF(x, 66, w, 20), label, tool == t, font: 6.6f); x += w + 2.5f;
        }
        x += 5;
        string sn = "SNAP · " + Snaps[snapIndex].Name; float sw = Wd(sn);
        Chip(g, "pr:snap", new RectangleF(x, 66, sw, 20), sn, false, font: 7.2f); x += sw + 3;
        string sp = "STAMP · " + Stamps[stampIndex].Name; float spw = Wd(sp);
        Chip(g, "pr:stamp", new RectangleF(x, 66, spw, 20), sp, stampIndex > 0, font: 7.2f); x += spw + 3;
        string cl = "COLOR"; float cw = Wd(cl) + 10;
        Chip(g, "pr:color", new RectangleF(x, 66, cw, 20), cl, false, font: 7.2f);
        using (var cb = new SolidBrush(paintColor == 0 ? Accent : NoteColors[(paintColor - 1) % NoteColors.Length])) g.FillEllipse(cb, x + cw - 12, 72.5f, 7, 7);
        x += cw + 3;
        string sc = "SCALE · " + ScaleLabel + " ▾"; float scw = Wd(sc);
        Chip(g, "pr:scale", new RectangleF(x, 66, scw, 20), sc, scaleOpen || scaleLock, font: 7.2f); x += scw + 3;
        { string sl = "SLIDE NOTE ◢"; float slw = Wd(sl); Chip(g, "pr:slidedraw", new RectangleF(x, 66, slw, 20), sl, slideDraw, font: 7.2f); }   // FL's slide toggle

        float right = 736;
        foreach (var (id, label) in new[] { ("pr:done", "DONE"), ("pr:redo", "REDO"), ("pr:undo", "UNDO") })
        {
            float w = Wd(label); right -= w; Chip(g, id, new RectangleF(right, 66, w, 20), label, id == "pr:done", hot: true, font: 7.2f); right -= 3;
        }

        x = 24;
        using var f2 = F(6.6f, true);
        float W2(string s) => g.MeasureString(s, f2, 1000, StringFormat.GenericTypographic).Width + s.Length * .45f + 10;
        foreach (var (id, label) in new[] { ("quantize", "QUANTIZE"), ("chop", "CHOP"), ("glue", "GLUE"), ("legato", "LEGATO"), ("arp", "ARP"), ("strum", "STRUM"),
                     ("fliph", "FLIP ↔"), ("flipv", "FLIP ↕"), ("humanize", "HUMANIZE"), ("scale", "TO SCALE"), ("dup", "DUPLICATE"), ("slide", "SLIDE"), ("swoop", "SLIDE NOTE"),
                     ("half", "½ LEN"), ("double", "2× LEN"), ("selall", "ALL"), ("clear", "CLEAR"), ("newline", "KNOKK") })
        {
            float w = W2(label);
            Chip(g, "pr:op:" + id, new RectangleF(x, 90, w, 17), label, false, font: 6.6f); x += w + 2.5f;
        }
    }

    // ------------------------------------------------------------------ commands

    void RollCommand(string id)
    {
        if (id.StartsWith("tool:", StringComparison.Ordinal)) { tool = Enum.Parse<RollTool>(id[5..]); status = ToolHint(); return; }
        if (id.StartsWith("op:", StringComparison.Ordinal)) { RollOp(id[3..]); return; }
        switch (id)
        {
            case "snap": snapIndex = (snapIndex + ((ModifierKeys & Keys.Shift) != 0 ? Snaps.Length - 1 : 1)) % Snaps.Length; status = "Snap " + Snaps[snapIndex].Name + " · hold ALT to place freely"; break;
            case "stamp": stampIndex = (stampIndex + ((ModifierKeys & Keys.Shift) != 0 ? Stamps.Length - 1 : 1)) % Stamps.Length; status = stampIndex == 0 ? "Stamp off: single notes" : $"Stamp {Stamps[stampIndex].Name}: each click draws the chord"; break;
            case "color":
                paintColor = (paintColor + 1) % (NoteColors.Length + 1);
                if (Notes.Any(n => n.Sel)) { Snapshot(); foreach (var n in Notes.Where(n => n.Sel)) n.Color = paintColor; Commit("Coloured the selected notes"); }
                else status = "New notes take this colour; select notes first to recolour them";
                break;
            case "done": editing = false; status = "Edited line ready · SPACE plays"; break;
            case "undo": Undo(); break;
            case "redo": Redo(); break;
            case "lane": laneIndex = (laneIndex + 1) % Lanes.Length; status = "Lane: " + Lanes[laneIndex]; break;
            case "zoomin": Zoom(.5, Grid.X + Grid.Width / 2); break;
            case "zoomout": Zoom(2, Grid.X + Grid.Width / 2); break;
            case "fit": viewTicks = line.Ticks; scrollT = 0; FocusPitches(); break;
            case "rows": keyRows = !keyRows; break;
            case "ghost": ghostChords = !ghostChords; break;
            case "slidedraw": slideDraw = !slideDraw; if (slideDraw) tool = RollTool.Draw; status = slideDraw ? "SLIDE NOTE on (FL Studio's slide toggle): draw over a note and the 808 glides to that pitch from there" : "SLIDE NOTE off: new notes are normal notes"; break;
            case "scale": scaleOpen = !scaleOpen; break;
            case "sclose": scaleOpen = false; break;
            case "lock": scaleLock = !scaleLock; status = scaleLock ? $"IN SCALE: new and moved notes stay in {PcName(CurRoot)} {CurScale.Name}" : "IN SCALE off: any note can be drawn"; break;
            case "sfollow": scaleIndex = -1; scaleRoot = -1; keyRows = true; status = $"Scale follows the loop: {ScaleLabel}"; break;
            default:
                if (id.StartsWith("sroot:", StringComparison.Ordinal)) { scaleRoot = int.Parse(id[6..]); keyRows = true; status = $"Scale: {PcName(CurRoot)} {CurScale.Name}"; }
                else if (id.StartsWith("sc:", StringComparison.Ordinal)) { scaleIndex = int.Parse(id[3..]); if (scaleRoot < 0) scaleRoot = loop.Key.Pc; keyRows = true; status = $"Scale: {PcName(CurRoot)} {CurScale.Name}"; }
                break;
        }
        Invalidate();
    }

    void Zoom(double factor, float aroundX)
    {
        double at = TickAt(aroundX);
        viewTicks = Math.Clamp(VT * factor, 12, line.Ticks);
        scrollT = at - (aroundX - Grid.X) * viewTicks / Grid.Width;
        ClampView();
    }

    void RollOp(string op)
    {
        int s = Snaps[snapIndex].Ticks;
        if (op == "selall")
        {
            bool all = Notes.Count > 0 && Notes.All(n => n.Sel);
            foreach (var n in Notes) n.Sel = !all;
            status = all ? "Selection cleared" : $"Selected all {Notes.Count} notes"; Invalidate(); return;
        }
        if (op == "newline") { NewLine(); EnsurePoly(); redo.Clear(); status = "A fresh knokk from the writer"; Invalidate(); return; }
        var tg = Targets;
        if (tg.Count == 0 && op != "clear") { status = "No notes to work on"; return; }
        Snapshot();
        string msg = null;
        switch (op)
        {
            case "quantize":
                foreach (var n in tg) { int e = Math.Max(n.Start + s, (int)Math.Round(n.End / (double)s) * s); n.Start = (int)Math.Round(n.Start / (double)s) * s; n.Len = Math.Max(s, e - n.Start); }
                msg = $"Quantized {tg.Count} notes to {Snaps[snapIndex].Name}"; break;
            case "chop":
            {
                int made = 0;
                foreach (var n in tg.Where(n => n.Len > s))
                {
                    int end = n.End; n.Len = s;
                    for (int t = n.Start + s; t < end; t += s) { var c = n.Copy(); c.Start = t; c.Len = Math.Min(s, end - t); c.Slide = false; Notes.Add(c); made++; }
                }
                msg = $"Chopped into {Snaps[snapIndex].Name} pieces (+{made})"; break;
            }
            case "glue":
            {
                int joined = 0;
                foreach (var grp in tg.GroupBy(n => n.Pitch))
                {
                    var ord = grp.OrderBy(n => n.Start).ToList();
                    for (int i = 0; i < ord.Count - 1; ++i)
                        if (ord[i + 1].Start <= ord[i].End)
                        {
                            ord[i].Len = Math.Max(ord[i].End, ord[i + 1].End) - ord[i].Start;
                            Notes.Remove(ord[i + 1]); ord.RemoveAt(i + 1); --i; joined++;
                        }
                }
                msg = joined > 0 ? $"Glued {joined} joins" : "Nothing touching to glue (same pitch, end meets start)"; break;
            }
            case "legato":
            {
                var starts = tg.Select(n => n.Start).Distinct().OrderBy(t => t).ToList();
                foreach (var n in tg)
                {
                    int next = starts.FirstOrDefault(t => t > n.Start, -1);
                    n.Len = next > 0 ? next - n.Start : Math.Min(line.Ticks, (n.Start / Gen.TPB + 1) * Gen.TPB) - n.Start;
                }
                msg = "Legato: every note holds to the next"; break;
            }
            case "arp":
            {
                int done = 0;
                foreach (var grp in tg.GroupBy(n => n.Start).Where(gr => gr.Count() > 1))
                {
                    int i = 0;
                    foreach (var n in grp.OrderBy(n => n.Pitch)) { n.Start = grp.Key + i * s; n.Len = s; i++; }
                    done++;
                }
                msg = done > 0 ? $"Arpeggiated {done} chord{(done > 1 ? "s" : "")} upward in {Snaps[snapIndex].Name}" : "Arpeggiate works on stacked notes: draw chords with STAMP first"; break;
            }
            case "strum":
            {
                int done = 0;
                foreach (var grp in tg.GroupBy(n => n.Start).Where(gr => gr.Count() > 1))
                {
                    int i = 0;
                    foreach (var n in grp.OrderBy(n => n.Pitch)) { int end = n.End; n.Start = grp.Key + i * 2; n.Len = Math.Max(1, end - n.Start); i++; }
                    done++;
                }
                msg = done > 0 ? $"Strummed {done} chord{(done > 1 ? "s" : "")}, low to high" : "Strum works on stacked notes: draw chords with STAMP first"; break;
            }
            case "fliph":
            {
                int a = tg.Min(n => n.Start), b = tg.Max(n => n.End);
                foreach (var n in tg) n.Start = a + (b - n.End);
                msg = "Flipped in time"; break;
            }
            case "flipv":
            {
                int lo = tg.Min(n => n.Pitch), hi = tg.Max(n => n.Pitch);
                foreach (var n in tg) n.Pitch = lo + hi - n.Pitch;
                msg = "Flipped upside down"; break;
            }
            case "humanize":
            {
                var rnd = new Random();
                foreach (var n in tg)
                {
                    n.Vel = Math.Clamp(n.Vel + rnd.Next(-16, 17), 20, 127);
                    if (n.Start > 0 && rnd.NextDouble() < .5) { int d = rnd.Next(-1, 2); n.Start = Math.Max(0, n.Start + d); }
                }
                msg = "Humanized velocity and timing a little"; break;
            }
            case "scale":
            {
                int moved = 0;
                foreach (var n in tg)
                {
                    int to = Math.Clamp(Scales.Nearest(n.Pitch, CurRoot, CurScale.Iv), PMin, PMax);
                    if (to != n.Pitch) { n.Pitch = to; moved++; }
                }
                msg = moved > 0 ? $"Moved {moved} notes into {PcName(CurRoot)} {CurScale.Name}" : $"Every note is already in {PcName(CurRoot)} {CurScale.Name}"; break;
            }
            case "dup":
            {
                int a = tg.Min(n => n.Start), b = tg.Max(n => n.End);
                int span = Math.Max(Gen.BEAT, (int)Math.Ceiling((b - a) / (double)Gen.BEAT) * Gen.BEAT);
                foreach (var n in Notes) n.Sel = false;
                int made = 0;
                foreach (var n in tg) { var c = n.Copy(); c.Start += span; c.Sel = true; if (c.Start < line.Ticks) { Notes.Add(c); made++; } }
                msg = made > 0 ? $"Duplicated {made} notes after themselves" : "No room after the selection to duplicate into"; break;
            }
            case "slide":
            {
                bool to = tg.Any(n => !n.Slide);
                foreach (var n in tg) n.Slide = to;
                msg = to ? "Slide on: these notes glide in from the note before" : "Slide off"; break;
            }
            case "swoop":
            {
                // FL Studio's slide note: each click steps the selected notes' slide note through octave, fifth,
                // minor third, two octaves, an octave down, then off
                int[] cycle = { 12, 7, 3, 24, -12, 0 };
                int cur = tg[0].Swoop, i = Array.IndexOf(cycle, cur);
                int to = cycle[(i + 1) % cycle.Length];
                foreach (var n in tg) n.Swoop = n.Pitch + to is >= 0 and <= 127 ? to : 0;
                msg = to == 0 ? "Slide note off" : $"Slide note {(to > 0 ? "+" : "")}{to}: the 808 glides there over 1/12 of a beat and stays (click again to change)";
                break;
            }
            // FL's Claw machine, Scale levels, LFO and Limit; mute / unmute; quantize starts only (as the plug-in, round 52)
            case "claw": { int k = 0; var drop = tg.OrderBy(n => n.Start).Where(_ => k++ % 2 == 1).ToList(); Notes.RemoveAll(drop.Contains); msg = "Claw: every other note taken out"; break; }
            case "levels": { int s0 = tg.Min(n => n.Start), e0 = tg.Max(n => n.Start); foreach (var n in tg) n.Vel = (int)Math.Clamp(Math.Round(60 + 67.0 * (e0 > s0 ? (n.Start - s0) / (double)(e0 - s0) : 1)), 1, 127); msg = "Levels: velocities rise across the notes"; break; }
            case "lfo": { int s0 = tg.Min(n => n.Start); foreach (var n in tg) n.Vel = (int)Math.Clamp(Math.Round(95 + 30 * Math.Sin(2 * Math.PI * (n.Start - s0) / Gen.TPB)), 1, 127); msg = "LFO: velocities move in a wave, one a bar"; break; }
            case "limit": { int lo = rangeLow, hi = Math.Max(rangeHigh, lo + 11); foreach (var n in tg) { while (n.Pitch > hi) n.Pitch -= 12; while (n.Pitch < lo) n.Pitch += 12; } msg = "Limited into the 808 range"; break; }
            case "mutesel": case "unmutesel": foreach (var n in tg) n.Mute = op == "mutesel"; msg = op == "mutesel" ? "Muted" : "Unmuted"; break;
            case "qstart": foreach (var n in tg) n.Start = Math.Clamp((int)Math.Round(n.Start / (double)s) * s, 0, line.Ticks - 1); msg = $"Quantized the starts to {Snaps[snapIndex].Name}"; break;
            case "half": foreach (var n in tg) n.Len = Math.Max(1, n.Len / 2); msg = "Halved the lengths"; break;
            case "double": foreach (var n in tg) n.Len = Math.Min(line.Ticks - n.Start, n.Len * 2); msg = "Doubled the lengths"; break;
            case "clear": Notes.Clear(); msg = "Cleared the roll (UNDO brings it back)"; break;
        }
        Commit(msg);
    }

    // ------------------------------------------------------------------ mouse

    void RollMouseDown(MouseEventArgs e)
    {
        var m = mouse;
        if (scaleOpen) { if (!ScalePanel.Contains(m)) scaleOpen = false; Invalidate(); return; }
        bool ctrl = (ModifierKeys & Keys.Control) != 0, shift = (ModifierKeys & Keys.Shift) != 0;
        preDrag = line.Clone(); dragChanged = false; rDown = m; dragNote = null; lastAuditioned = -1;
        if (ScrollR.Contains(m) || (m.Y >= ScrollR.Y - 3 && m.Y <= ScrollR.Bottom + 3 && m.X >= ScrollR.X && m.X <= ScrollR.Right))
        { rdrag = RDrag.Scroll; RollMouseMove(); Capture = true; return; }
        if (Ruler.Contains(m))
        {
            // round 63: a drag along the ruler highlights every note in that time (Shift adds); a click plays from there
            rubberBase = shift ? Notes.Where(n => n.Sel).ToHashSet() : new HashSet<PNote>();
            rdrag = RDrag.RulerPick; Capture = true; return;
        }
        if (Keys88.Contains(m)) { lastAuditioned = -1; Audition(PitchAt(m.Y)); return; }
        if (LaneR.Contains(m))
        {
            if (e.Button == MouseButtons.Right)
            {
                foreach (var n in LaneHits(m.X)) { Touch(); if (laneIndex == 0) n.Vel = 100; else if (laneIndex == 1) n.Pan = 0; else n.Fine = 0; }
                if (dragChanged) Commit("Reset to the default");
                return;
            }
            // FL / MPC (round 58): Ctrl or Shift, or a drag where no note is, highlights bars across the lane (Shift adds);
            // a drag on a highlighted bar moves every highlighted value by the same amount; otherwise the bar under the mouse
            // round 64: like the notes above, a drag that doesn't start on a bar's value dot highlights (a box); on a dot
            // it sets the values, and on a highlighted dot it moves all the highlighted ones together
            var nearest = Notes.Select(n => (n, d: Math.Abs(Tx(n.Start) - m.X) + Math.Abs(LaneR.Bottom - 3 - (float)LaneValue(n) * (LaneR.Height - 7) - m.Y)))
                .Where(x => Math.Abs(Tx(x.n.Start) - m.X) <= 5 && Math.Abs(LaneR.Bottom - 3 - (float)LaneValue(x.n) * (LaneR.Height - 7) - m.Y) <= 8)
                .OrderBy(x => x.d).Select(x => x.n).FirstOrDefault();
            if (ctrl || shift || nearest == null)
            {
                rubberBase = shift ? Notes.Where(n => n.Sel).ToHashSet() : new HashSet<PNote>();
                if (!shift) foreach (var n in Notes) n.Sel = false;
                rdrag = RDrag.LaneRubber; Capture = true; return;
            }
            if (nearest.Sel && Notes.Count(n => n.Sel) > 1)
            { laneOrig = Notes.Where(n => n.Sel).Select(n => (n, LaneValue(n))).ToList(); rdrag = RDrag.LaneGroup; Capture = true; return; }
            rdrag = RDrag.Lane; Capture = true; RollMouseMove(); return;
        }
        if (!Grid.Contains(m)) { if (propsNote != null) { propsNote = null; Invalidate(); } return; }
        downTick = TickAt(m.X); downPitch = PitchAt(m.Y);
        var hit = NoteAt(m, out bool edge);
        if (PropsMouseDown(e, hit)) return;
        if (tool == RollTool.Zoom)
        {
            if (e.Button == MouseButtons.Right) { viewTicks = line.Ticks; scrollT = 0; FocusPitches(); ClampView(); Invalidate(); return; }
            rdrag = RDrag.ZoomBox; Capture = true; return;
        }
        if (tool == RollTool.Play) { rdrag = RDrag.Scrub; lastScrubStart = -1; Capture = true; RollMouseMove(); return; }
        if (ctrl && hit == null && tool != RollTool.Select && e.Button == MouseButtons.Left)
        {
            // FL: Ctrl+drag makes a selection (Ctrl+Shift adds); Ctrl+click on empty space deselects
            rubberBase = shift ? Notes.Where(n => n.Sel).ToHashSet() : new HashSet<PNote>();
            if (!shift) foreach (var n in Notes) n.Sel = false;
            rdrag = RDrag.Rubber; Capture = true; return;
        }

        // a slide note answers first: FL Studio keeps it a note of its own (drag it in time and pitch, drag its end for
        // the glide length, right-click deletes it)
        if (tool is RollTool.Draw or RollTool.Paint or RollTool.Select && !ctrl)
        {
            var sh = SlideAt(m, out bool sEdge);
            if (sh != null)
            {
                if (e.Button == MouseButtons.Right) { Touch(); sh.Swoop = 0; Commit("Slide note deleted"); return; }
                foreach (var n in Notes) n.Sel = false; sh.Sel = true;
                dragNote = sh; dragOrig = new() { (sh, sh.SwAt, sh.Swoop, sh.SwLen) };
                rdrag = sEdge ? RDrag.SlideLen : RDrag.SlideMove; Capture = true; Audition(sh.Pitch + sh.Swoop); lastAuditioned = sh.Pitch + sh.Swoop; return;
            }
        }
        if (e.Button == MouseButtons.Right) { rdrag = RDrag.Erase; Capture = true; RollMouseMove(); return; }
        switch (tool)
        {
            case RollTool.Erase: rdrag = RDrag.Erase; Capture = true; RollMouseMove(); return;
            case RollTool.Mute:
                if (hit == null) return;
                muteTo = !hit.Mute; rdrag = RDrag.Mute; Capture = true; RollMouseMove(); return;
            case RollTool.Slice: rdrag = RDrag.Slice; Capture = true; return;
        }
        if (hit != null)
        {
            if (shift && tool != RollTool.Select) { Touch(); hit.Slide = !hit.Slide; Commit(hit.Slide ? "Slide on" : "Slide off"); return; }
            if (ctrl) { hit.Sel = !hit.Sel; Invalidate(); if (!hit.Sel) return; }
            else if (!hit.Sel) { foreach (var n in Notes) n.Sel = false; hit.Sel = true; }
            dragNote = hit; lastLen = hit.Len;
            dragOrig = Notes.Where(n => n.Sel).Select(n => (n, n.Start, n.Pitch, n.Len)).ToList();
            rdrag = edge ? RDrag.Resize : RDrag.Move; Capture = true;
            Audition(hit.Pitch);
            return;
        }
        if (tool == RollTool.Select)
        {
            rubberBase = ctrl ? Notes.Where(n => n.Sel).ToHashSet() : new HashSet<PNote>();
            if (!ctrl) foreach (var n in Notes) n.Sel = false;
            rdrag = RDrag.Rubber; Capture = true; return;
        }
        if (slideDraw && tool == RollTool.Draw && !shift)
        {
            // FL Studio's slide toggle: drawn over a note that plays there, it becomes that note's slide note
            int ts = Math.Clamp(SnapFloor(downTick), 0, line.Ticks - 1), ps = Fit(downPitch);
            var under = Notes.Where(n => !n.Mute && ts >= n.Start && ts < n.End).OrderBy(n => n.Pitch).FirstOrDefault();
            if (under == null) { status = "A slide note glides the note playing under it: draw it over a note (SLIDE NOTE is on)"; Invalidate(); return; }
            if (ps == under.Pitch) { status = "Draw the slide note above or below its note: the 808 glides to that pitch"; Invalidate(); return; }
            Touch();
            under.Swoop = Math.Clamp(ps - under.Pitch, -24, 36); under.SwAt = Math.Clamp(ts - under.Start, 0, Math.Max(0, under.Len - 1));
            under.SwLen = Math.Clamp(Math.Min(Math.Max(2, Snaps[snapIndex].Ticks), under.End - ts), 1, 255);
            foreach (var n in Notes) n.Sel = false; under.Sel = true;
            dragNote = under; dragOrig = new() { (under, under.SwAt, under.Swoop, under.SwLen) };
            rdrag = RDrag.SlideMove; Capture = true; Audition(ps); lastAuditioned = ps;
            Commit($"Slide note: {Gen.NoteName(under.Pitch, loop.Key)} glides to {Gen.NoteName(ps, loop.Key)} · drag it to move, drag its end for the glide");
            return;
        }
        if (tool == RollTool.Draw && !shift)
        {
            // round 63: a click on empty space draws (on release); a drag from empty space highlights, like the lane below
            rubberBase = new HashSet<PNote>(); pendingButton = e.Button;
            rdrag = RDrag.PendingDraw; Capture = true; return;
        }
        DrawAt();
    }

    /// <summary>Draw / paint on empty space: a new note (or chord) at the snapped spot, then it follows the mouse.</summary>
    void DrawAt()
    {
        foreach (var n in Notes) n.Sel = false;
        int t0 = Math.Clamp(SnapFloor(downTick), 0, line.Ticks - 1);
        Touch();
        var made = AddStamp(t0, downPitch);
        dragNote = made.FirstOrDefault();
        dragOrig = made.Select(n => (n, n.Start, n.Pitch, n.Len)).ToList();
        lastPaintTick = t0;
        rdrag = tool == RollTool.Paint ? RDrag.Paint : RDrag.Move; Capture = true;
        if (dragNote != null) Audition(dragNote.Pitch);
        Commit();
    }

    List<PNote> AddStamp(int t, int pitch)
    {
        var list = new List<PNote>();
        foreach (int iv in Stamps[stampIndex].Iv)
        {
            int p = Fit(Fit(pitch) + iv); if (p > PMax || list.Any(o => o.Pitch == p)) continue;
            var n = new PNote { Start = t, Len = Math.Max(1, Math.Min(lastLen, line.Ticks - t)), Pitch = p, Vel = 100, Color = paintColor, Sel = true, Slide = (ModifierKeys & Keys.Shift) != 0 && iv == 0 };
            Notes.Add(n); list.Add(n);
        }
        return list;
    }

    IEnumerable<PNote> LaneHits(float x)
    {
        bool anySel = Notes.Any(n => n.Sel);
        double tol = 4 * VT / Grid.Width;
        double t = TickAt(x);
        var near = Notes.Where(n => (!anySel || n.Sel) && Math.Abs(n.Start - t) <= tol).ToList();
        if (near.Count == 0)
        {
            // nothing right under the pointer: the closest note start within a beat
            var best = Notes.Where(n => !anySel || n.Sel).OrderBy(n => Math.Abs(n.Start - t)).FirstOrDefault();
            if (best != null && Math.Abs(best.Start - t) <= Gen.BEAT / 2.0) near.Add(best);
        }
        return near;
    }

    /// <summary>Record the state before the first change of a gesture, so one gesture is one undo step.</summary>
    void Touch()
    {
        if (dragChanged) return;
        undo.Push(preDrag ?? line.Clone()); redo.Clear(); dragChanged = true;
    }

    void RollMouseMove()
    {
        var m = mouse;
        switch (rdrag)
        {
            case RDrag.PendingDraw:
                if (Math.Abs(m.X - rDown.X) > 4 || Math.Abs(m.Y - rDown.Y) > 4) { foreach (var n in Notes) n.Sel = false; rdrag = RDrag.Rubber; goto case RDrag.Rubber; }
                break;
            case RDrag.RulerPick:
                if (Math.Abs(m.X - rDown.X) > 4) { if (rubberBase.Count == 0) foreach (var n in Notes) n.Sel = false; rdrag = RDrag.RulerSel; goto case RDrag.RulerSel; }
                break;
            case RDrag.RulerSel:
            {
                double ta = TickAt(Math.Min(rDown.X, m.X)), tb = TickAt(Math.Max(rDown.X, m.X));
                foreach (var n in Notes) n.Sel = rubberBase.Contains(n) || (n.End > ta && n.Start <= tb);
                status = $"{Notes.Count(n => n.Sel)} notes highlighted in that time";
                break;
            }
            case RDrag.SlideMove:
            case RDrag.SlideLen:
            {
                if (dragNote == null || dragOrig.Count == 0) break;
                var (sn, at0, sw0, len0) = dragOrig[0];
                Touch();
                if (rdrag == RDrag.SlideMove)
                {
                    int dt = SnapRound(TickAt(m.X) - TickAt(rDown.X));
                    sn.SwAt = Math.Clamp(at0 + dt, 0, Math.Max(0, sn.Len - 1));
                    int p = Fit(Math.Clamp(PitchAt(m.Y), PMin, PMax));
                    if (p != sn.Pitch) sn.Swoop = Math.Clamp(p - sn.Pitch, -24, 36);
                    if (sn.Pitch + sn.Swoop != lastAuditioned) { lastAuditioned = sn.Pitch + sn.Swoop; Audition(lastAuditioned); }
                }
                else sn.SwLen = Math.Clamp(SnapRound(TickAt(m.X)) - (sn.Start + sn.SwAt), 1, 255);
                status = $"Slide note: {Gen.NoteName(sn.Pitch, loop.Key)} glides to {Gen.NoteName(sn.Pitch + sn.Swoop, loop.Key)}, {sn.SwAt} ticks in, over {sn.SwLen} ticks";
                line.SyncFromPoly(); PushEngine();
                break;
            }
            case RDrag.Scroll:
            {
                double frac = (m.X - ScrollR.X) / ScrollR.Width;
                scrollT = frac * line.Ticks - VT / 2; ClampView(); break;
            }
            case RDrag.Lane:
            {
                double v = (LaneR.Bottom - 3 - m.Y) / (LaneR.Height - 7);
                var hits = LaneHits(m.X).ToList();
                if (hits.Count > 0) { Touch(); foreach (var n in hits) SetLaneValue(n, v); line.SyncFromPoly(); PushEngine(); }
                break;
            }
            case RDrag.LaneRubber:
            {
                double ta = TickAt(Math.Min(rDown.X, m.X)), tb = TickAt(Math.Max(rDown.X, m.X));
                float y0 = Math.Min(rDown.Y, m.Y), y1 = Math.Max(rDown.Y, m.Y);
                bool box = y1 - y0 >= 4;
                foreach (var n in Notes)
                {
                    float vy = LaneR.Bottom - 3 - (float)LaneValue(n) * (LaneR.Height - 7);
                    n.Sel = rubberBase.Contains(n) || (box ? n.Start >= ta - 1 && n.Start <= tb && vy >= y0 - 3 && vy <= y1 + 3 : n.End > ta && n.Start <= tb);
                }
                status = $"{Notes.Count(n => n.Sel)} notes highlighted · drag a highlighted bar to move them all";
                break;
            }
            case RDrag.LaneGroup:
            {
                double d = (rDown.Y - m.Y) / (LaneR.Height - 7);
                Touch();
                foreach (var (n, v0) in laneOrig) SetLaneValue(n, v0 + d);
                line.SyncFromPoly(); PushEngine();
                status = $"{Lanes[laneIndex]} {(d >= 0 ? "+" : "")}{(int)Math.Round(d * (laneIndex == 0 ? 126 : 200))} on {laneOrig.Count} highlighted notes";
                break;
            }
            case RDrag.Move:
            {
                if (dragNote == null || dragOrig.Count == 0) break;
                int dt = SnapRound(TickAt(m.X) - downTick), dp = PitchAt(m.Y) - downPitch;
                int minStart = dragOrig.Min(o => o.start), maxEnd = dragOrig.Max(o => o.start + o.n.Len);
                dt = Math.Clamp(dt, -minStart, line.Ticks - maxEnd);
                int minP = dragOrig.Min(o => o.pitch), maxP = dragOrig.Max(o => o.pitch);
                dp = Math.Clamp(dp, PMin - minP, PMax - maxP);
                bool changed = false;
                foreach (var (n, st0, p0, _) in dragOrig)
                {
                    int np = dp == 0 ? p0 : Fit(p0 + dp);
                    if (n.Start != st0 + dt || n.Pitch != np) changed = true;
                    n.Start = st0 + dt; n.Pitch = np;
                }
                if (changed) { Touch(); line.SyncFromPoly(); PushEngine(); Audition(dragNote.Pitch); }
                break;
            }
            case RDrag.Resize:
            {
                if (dragNote == null) break;
                int dl = SnapRound(TickAt(m.X) - downTick), s = Math.Max(1, SnapT);
                foreach (var (n, st0, _, l0) in dragOrig)
                {
                    int nl = Math.Clamp(l0 + dl, Math.Min(s, l0), line.Ticks - st0);
                    if (nl != n.Len) { Touch(); n.Len = nl; }
                }
                lastLen = dragNote.Len; line.SyncFromPoly(); PushEngine();
                break;
            }
            case RDrag.Paint:
            {
                int t = Math.Clamp(SnapFloor(TickAt(m.X)), 0, line.Ticks - 1);
                int stepLen = Math.Max(lastLen, 1);
                if (t >= lastPaintTick + stepLen || t <= lastPaintTick - stepLen)
                {
                    int p = Fit(Math.Clamp(PitchAt(m.Y), PMin, PMax));
                    if (!Notes.Any(n => n.Start == t && n.Pitch == p)) { Touch(); AddStamp(t, p); Audition(p); line.SyncFromPoly(); PushEngine(); }
                    lastPaintTick = t;
                }
                break;
            }
            case RDrag.Rubber:
            {
                var rr = RectangleF.FromLTRB(Math.Min(rDown.X, m.X), Math.Min(rDown.Y, m.Y), Math.Max(rDown.X, m.X), Math.Max(rDown.Y, m.Y));
                foreach (var n in Notes)
                {
                    var nr = RectangleF.FromLTRB(Tx(n.Start), Py(n.Pitch), Tx(n.End), Py(n.Pitch) + rowH);
                    n.Sel = rubberBase.Contains(n) || rr.IntersectsWith(nr);
                }
                break;
            }
            case RDrag.Erase:
            {
                var hit = NoteAt(m, out _);
                if (hit != null) { Touch(); Notes.Remove(hit); line.SyncFromPoly(); PushEngine(); }
                break;
            }
            case RDrag.Mute:
            {
                var hit = NoteAt(m, out _);
                if (hit != null && hit.Mute != muteTo) { Touch(); hit.Mute = muteTo; line.SyncFromPoly(); PushEngine(); }
                break;
            }
            case RDrag.Scrub:
            {
                // the play tool: the note under the mouse sounds (FL's playback / scrub)
                double t = TickAt(m.X);
                var under = Notes.Where(n => t >= n.Start && t < n.End).OrderBy(n => n.Pitch).FirstOrDefault();
                if (under != null && under.Start != lastScrubStart) { lastScrubStart = under.Start; lastAuditioned = -1; Audition(under.Pitch + under.Swoop); status = "Playing " + Gen.NoteName(under.Pitch, loop.Key); }
                break;
            }
        }
        Invalidate();
    }

    void RollMouseUp()
    {
        if (rdrag == RDrag.Slice)
        {
            int t = SnapRound(downTick);
            int pa = PitchAt(rDown.Y), pb = PitchAt(mouse.Y), lo = Math.Min(pa, pb), hi = Math.Max(pa, pb);
            var cut = Notes.Where(n => n.Start < t && n.End > t && n.Pitch >= lo && n.Pitch <= hi).ToList();
            if (cut.Count > 0)
            {
                Touch();
                foreach (var n in cut) { var b = n.Copy(); b.Start = t; b.Len = n.End - t; b.Slide = false; n.Len = t - n.Start; Notes.Add(b); }
                status = $"Sliced {cut.Count} note{(cut.Count > 1 ? "s" : "")}";
            }
        }
        if (rdrag == RDrag.ZoomBox)
        {
            float x0 = Math.Min(rDown.X, mouse.X), x1 = Math.Max(rDown.X, mouse.X);
            if (x1 - x0 < 4) Zoom(1.6, rDown.X);
            else { double a = TickAt(x0), b = TickAt(x1); viewTicks = Math.Max(24, b - a); scrollT = a; if (Math.Abs(mouse.Y - rDown.Y) > 8) topPitch = PitchAt(Math.Min(rDown.Y, mouse.Y)) + 1; ClampView(); }
        }
        else if (rdrag == RDrag.Rubber && Math.Abs(mouse.X - rDown.X) < 3 && Math.Abs(mouse.Y - rDown.Y) < 3 && (ModifierKeys & Keys.Control) != 0 && rubberBase.Count == 0)
        { foreach (var n in Notes) n.Sel = false; status = "Nothing selected"; }   // FL: Ctrl+click on empty space deselects
        if (rdrag == RDrag.PendingDraw) { rdrag = RDrag.None; DrawAt(); rdrag = RDrag.None; Capture = false; dragOrig.Clear(); Invalidate(); return; }
        if (rdrag == RDrag.RulerPick)
        {
            double t = Math.Clamp(SnapFloor(TickAt(rDown.X)), 0, line.Ticks - 1);
            engine.StartAt(t); status = $"Playing from bar {(int)t / Gen.TPB + 1} · SPACE stops · drag along the ruler to highlight a time";
        }
        var was = rdrag;
        rdrag = RDrag.None; Capture = false; dragOrig.Clear();
        if (dragChanged || was == RDrag.Slice) Commit();
        Invalidate();
    }

    bool RollWheel(MouseEventArgs e)
    {
        if (!RollPanel.Contains(mouse) && !Keys88.Contains(mouse)) return false;
        int dir = Math.Sign(e.Delta);
        var mk = ModifierKeys;
        if ((mk & Keys.Alt) != 0)
        {
            var hit = NoteAt(mouse, out _);
            if (hit != null) { Snapshot(); hit.Vel = Math.Clamp(hit.Vel + dir * 6, 1, 127); Commit($"Velocity {hit.Vel}"); }
            return true;
        }
        if ((mk & Keys.Control) != 0 && (mk & Keys.Shift) != 0) { float keep = PitchAt(mouse.Y); rowH += dir; ClampView(); topPitch = (int)(keep + (mouse.Y - Grid.Y) / rowH); ClampView(); return true; }
        if ((mk & Keys.Control) != 0) { Zoom(dir > 0 ? .8 : 1.25, Math.Clamp(mouse.X, Grid.X, Grid.Right)); return true; }
        if ((mk & Keys.Shift) != 0) { scrollT -= dir * VT / 8; ClampView(); return true; }
        topPitch += dir * 3; ClampView();
        return true;
    }

    int lastSnapIdx = 3;   // Backspace brings this snap back

    bool RollKey(KeyEventArgs e)
    {
        bool ctrl = e.Control, shift = e.Shift;
        var sel = Notes.Where(n => n.Sel).ToList();
        switch (e.KeyCode)
        {
            case Keys.Back:   // FL: Backspace switches snap off and back
                if (snapIndex != 0) { lastSnapIdx = snapIndex; snapIndex = 0; } else snapIndex = lastSnapIdx;
                status = "Snap " + Snaps[snapIndex].Name; return true;
            case Keys.PageUp: Zoom(.75, Grid.X + Grid.Width / 2); return true;      // FL: PgUp / PgDn zoom
            case Keys.PageDown: Zoom(1.33, Grid.X + Grid.Width / 2); return true;
            case Keys.I when ctrl || shift: foreach (var n in Notes) n.Sel = !n.Sel; status = $"Selection inverted: {Notes.Count(n => n.Sel)} notes"; return true;
            case Keys.Q when shift && !ctrl: RollOp("qstart"); return true;          // FL: Shift+Q quantizes the starts
            case Keys.M when e.Alt: RollOp(shift ? "unmutesel" : "mutesel"); return true;   // FL: Alt+M / Alt+Shift+M
            case Keys.A when e.Alt: RollOp("arp"); return true;
            case Keys.Q when e.Alt: RollOp("quantize"); return true;
            case Keys.L when e.Alt: RollOp("legato"); return true;
            case Keys.U when e.Alt: RollOp("chop"); return true;
            case Keys.G when e.Alt: RollOp("glue"); return true;
            case Keys.Y when e.Alt: RollOp("fliph"); return true;
            case Keys.K when e.Alt: RollOp("limit"); return true;
            case Keys.X when e.Alt: RollOp("levels"); return true;
            case Keys.W when e.Alt: RollOp("claw"); return true;
            case Keys.O when e.Alt: RollOp("lfo"); return true;
            case Keys.H when e.Alt: RollOp("humanize"); return true;
            case Keys.S when e.Alt: RollOp("strum"); return true;
            case Keys.E when e.Alt: RollOp("newline"); return true;                 // FL's riff machine: a new KNOKK
            case Keys.W when !ctrl: RollOp("swoop"); return true;
            case Keys.Z when !ctrl: tool = RollTool.Zoom; status = "ZOOM: " + ToolHint(); return true;   // FL: Z zoom tool
            case Keys.Y when !ctrl: tool = RollTool.Play; status = "PLAY: " + ToolHint(); return true;   // FL: Y playback tool
            case Keys.N when !ctrl: tool = RollTool.Paint; status = "PAINT (drum mode): " + ToolHint(); return true;
            case Keys.Escape when propsNote != null: propsNote = null; return true;
            case Keys.Enter when propsNote != null: propsNote = null; return true;
            case Keys.O when !ctrl:                                                   // FL: O, portamento (slides in)
                if (sel.Count == 0) return true;
                Snapshot(); bool po = sel.Any(n => !n.Slide); foreach (var n in sel) n.Slide = po; Commit(po ? "Porta on: glides in from the note before" : "Porta off"); return true;
            case Keys.Delete:
                if (sel.Count == 0) return true;
                Snapshot(); Notes.RemoveAll(n => n.Sel); Commit($"Deleted {sel.Count} notes"); return true;
            case Keys.A when ctrl: foreach (var n in Notes) n.Sel = true; status = $"Selected all {Notes.Count} notes"; return true;
            case Keys.D when ctrl: foreach (var n in Notes) n.Sel = false; status = "Selection cleared"; return true;
            case Keys.C when ctrl: clip = (sel.Count > 0 ? sel : Notes).Select(n => n.Copy()).ToList(); status = $"Copied {clip.Count} notes"; return true;
            case Keys.X when ctrl:
                if (sel.Count == 0) return true;
                clip = sel.Select(n => n.Copy()).ToList(); Snapshot(); Notes.RemoveAll(n => n.Sel); Commit($"Cut {clip.Count} notes"); return true;
            case Keys.V when ctrl:
            {
                if (clip.Count == 0) { status = "Nothing copied yet"; return true; }
                int a = clip.Min(n => n.Start);
                int at = Grid.Contains(mouse) ? Math.Clamp(SnapFloor(TickAt(mouse.X)), 0, line.Ticks - 1) : a;
                Snapshot(); foreach (var n in Notes) n.Sel = false;
                foreach (var c in clip) { var n = c.Copy(); n.Start = at + (c.Start - a); n.Sel = true; if (n.Start < line.Ticks) Notes.Add(n); }
                Commit($"Pasted {clip.Count} notes"); return true;
            }
            case Keys.B when ctrl: RollOp("dup"); return true;
            case Keys.Q when ctrl: RollOp("quantize"); return true;
            case Keys.L when ctrl: RollOp("legato"); return true;
            case Keys.G when ctrl: RollOp("glue"); return true;
            case Keys.U when ctrl: RollOp("chop"); return true;
            case Keys.Z when ctrl && (shift || e.Alt): Redo(); return true;
            case Keys.Z when ctrl: Undo(); return true;
            case Keys.Y when ctrl: Redo(); return true;
            case Keys.Up: case Keys.Down:
            {
                var tg = sel.Count > 0 ? sel : null; if (tg == null) { topPitch += e.KeyCode == Keys.Up ? 1 : -1; ClampView(); return true; }
                int dir = e.KeyCode == Keys.Up ? 1 : -1, d = dir * (ctrl || shift ? 12 : 1);
                bool byStep = scaleLock && !(ctrl || shift);
                int To(PNote n) => byStep ? Scales.Step(n.Pitch, CurRoot, CurScale.Iv, dir) : n.Pitch + d;
                if (tg.Any(n => To(n) < PMin || To(n) > PMax)) return true;
                Snapshot(); foreach (var n in tg) n.Pitch = To(n);
                Commit(byStep ? $"Moved one step {(dir > 0 ? "up" : "down")} the {CurScale.Name} scale" : $"Transposed {d:+0;-0} semitone{(Math.Abs(d) > 1 ? "s" : "")}");
                lastAuditioned = -1; Audition(tg[0].Pitch); return true;
            }
            case Keys.Left: case Keys.Right:
            {
                if (sel.Count == 0) { scrollT += (e.KeyCode == Keys.Right ? 1 : -1) * VT / 8; ClampView(); return true; }
                int d = (e.KeyCode == Keys.Right ? 1 : -1) * (shift ? Gen.TPB : Snaps[snapIndex].Ticks);
                if (sel.Any(n => n.Start + d < 0 || n.End + d > line.Ticks)) return true;
                Snapshot(); foreach (var n in sel) n.Start += d; Commit("Nudged"); return true;
            }
            case Keys.Oemplus: case Keys.Add: Zoom(.5, Grid.X + Grid.Width / 2); return true;
            case Keys.OemMinus: case Keys.Subtract: Zoom(2, Grid.X + Grid.Width / 2); return true;
            case Keys.P when !ctrl: tool = RollTool.Draw; return true;
            case Keys.B: tool = RollTool.Paint; return true;
            case Keys.E when !ctrl: tool = RollTool.Select; return true;
            case Keys.C: tool = RollTool.Slice; return true;
            case Keys.D: tool = RollTool.Erase; return true;
            case Keys.T when !ctrl: tool = RollTool.Mute; return true;
            case Keys.S when !ctrl: RollOp("swoop"); return true;   // FL: S, slide notes (the 808 glides to the slide note's pitch)
            case Keys.M when !ctrl:
                if (sel.Count == 0) return true;
                Snapshot(); bool mt = sel.Any(n => !n.Mute); foreach (var n in sel) n.Mute = mt; Commit(mt ? "Muted" : "Unmuted"); return true;
        }
        return false;
    }

    /// <summary>For --view rolldemo: the roll with a chord, colours, a muted note, a slide and a selection, so a picture shows the tools at work.</summary>
    void RollDemo()
    {
        RollEnter();
        var lead = Notes.OrderBy(n => n.Start).ToList();
        for (int i = 0; i < lead.Count; ++i) { lead[i].Vel = 60 + (i * 23) % 67; if (lead[i].Start >= 2 * Gen.TPB && lead[i].Start < 3 * Gen.TPB) lead[i].Sel = true; }
        if (lead.Count > 3) { lead[3].Mute = true; lead[2].Slide = true; lead[1].Color = 6; }
        stampIndex = 4; lastLen = 18; paintColor = 9;
        foreach (var n in AddStamp(Gen.TPB + Gen.BEAT * 2 + 6, 29)) n.Sel = false;
        stampIndex = 4; paintColor = 9;
        line.SyncFromPoly(); PushEngine();
        status = "";
    }

    /// <summary>A quick test for --rolltest: draw, stamp, chop, glue, legato, duplicate, flip and undo without the window.</summary>
    public string RollSelfTest()
    {
        var log = new List<string>();
        RollEnter();
        int start = Notes.Count; log.Add($"writer notes: {start}");
        Snapshot(); Notes.Clear(); stampIndex = 4; lastLen = 24;
        AddStamp(0, 36); Commit(); log.Add($"minor stamp -> {Notes.Count} notes: {string.Join(",", Notes.Select(n => n.Pitch))}");
        RollOp("arp"); log.Add($"arp -> starts {string.Join(",", Notes.Select(n => n.Start))}");
        foreach (var n in Notes) n.Sel = true;
        RollOp("legato"); log.Add($"legato -> lens {string.Join(",", Notes.Select(n => n.Len))}");
        snapIndex = 3; RollOp("chop"); log.Add($"chop 1/16 -> {Notes.Count} notes");
        foreach (var n in Notes) n.Sel = true;
        RollOp("glue"); log.Add($"glue -> {Notes.Count} notes");
        RollOp("dup"); log.Add($"duplicate -> {Notes.Count} notes, copies selected {Notes.Count(n => n.Sel)}");
        RollOp("flipv"); log.Add($"flip vertical -> pitches {string.Join(",", Notes.Where(n => n.Sel).Select(n => n.Pitch))}");
        stampIndex = 3; AddStamp(48, 40); Commit(); log.Add($"major stamp at beat 3 -> {Notes.Count} notes");
        log.Add($"mono view: {line.Notes.Count(x => x > 0)} lead stops; midi bytes {Gen.Midi(line, 140).Length}");
        int before = Notes.Count; Undo(); log.Add($"undo -> {line.Poly?.Count} notes (was {before}); redo -> "); Redo(); log[^1] += $"{line.Poly?.Count}";
        // scales: F minor pentatonic, IN SCALE on: draw an E (out of scale), stamp a major chord, step up, move into scale
        scaleIndex = 6; scaleRoot = 5; scaleLock = true; stampIndex = 0; lastLen = 6;
        var e1 = AddStamp(0, 40); log.Add($"scale {ScaleLabel}: drew E2 -> {Gen.NoteName(e1[0].Pitch, loop.Key)}");
        stampIndex = 3; var ch = AddStamp(12, 36); log.Add($"major stamp on C2 kept in scale -> {string.Join(",", ch.Select(n => Gen.NoteName(n.Pitch, loop.Key)))}");
        log.Add($"step up from F1 -> {Gen.NoteName(Scales.Step(29, 5, CurScale.Iv, 1), loop.Key)}; harmonic minor of F -> {string.Join(" ", Scales.All[3].Iv.Select(i => PcName((5 + i) % 12)))}");
        scaleLock = false; stampIndex = 0; var raw = AddStamp(24, 40); scaleIndex = 3;
        foreach (var n in Notes) n.Sel = n == raw[0];
        RollOp("scale"); log.Add($"TO SCALE (F harmonic minor) moved E2 -> {Gen.NoteName(raw[0].Pitch, loop.Key)}");
        log.Add($"sounds: {engine.Sounds.Count(s => s.Category == "808")} 808s, {engine.Sounds.Count(s => s.Category == "BASS")} bass");
        Commit();
        var audio = engine.Bounce(); double peak = audio.Length == 0 ? 0 : audio.Max(v => Math.Abs((int)v)) / 32768.0;
        log.Add($"bounce {audio.Length / 2} frames, peak {peak:0.000}");
        return string.Join(Environment.NewLine, log);
    }
}
