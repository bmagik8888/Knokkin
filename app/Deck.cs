using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The STEREO DECK (it used to be the bass designer page): the same controls, now built into a car stereo head
/// unit. It has a chrome bezel around a brushed black faceplate, a disc slot and a release button. A glass LCD
/// shows the line writer (genre, key, length) with a spectrum that dances to the 808. Rubber buttons with LEDs
/// handle the length, GENERATE, legato and filter. The tone knobs sit on the right, and the nine effects are the
/// preset buttons along the bottom.
/// </summary>
public sealed partial class MainForm
{
    static readonly RectangleF DeckR = new(22, 68, 716, 382);
    static readonly RectangleF LcdR = new(38, 104, 252, 104);

    void DrawDragon(Graphics g)
    {
        var f0 = DeckR;
        // the chrome bezel
        using (var p = Round(f0, 16))
        {
            using var br = new LinearGradientBrush(f0, Color.Black, Color.Black, 90f);
            br.InterpolationColors = new ColorBlend
            {
                Colors = new[] { Hex("#d7dbe0"), Hex("#6c7178"), Hex("#2b2e33"), Hex("#8d9299"), Hex("#3a3d42") },
                Positions = new[] { 0f, .12f, .5f, .88f, 1f },
            };
            g.FillPath(br, p);
            using var pen = new Pen(Color.Black, 1.2f); g.DrawPath(pen, p);
        }
        // the faceplate: brushed black metal
        var plate = RectangleF.Inflate(f0, -6, -6);
        using (var p = Round(plate, 11))
        {
            using var br = new LinearGradientBrush(plate, Hex("#202328"), Hex("#08090b"), 90f); g.FillPath(br, p);
            var st = g.Save(); g.SetClip(p, CombineMode.Intersect);
            using (var pen = new Pen(Color.FromArgb(7, 255, 255, 255), .6f))
                for (float y = plate.Y + 2; y < plate.Bottom; y += 2.2f) g.DrawLine(pen, plate.X, y, plate.Right, y);
            // a soft sheen across the top
            using (var sheen = new LinearGradientBrush(new RectangleF(plate.X, plate.Y, plate.Width, 60), Color.FromArgb(26, 255, 255, 255), Color.Transparent, 90f))
                g.FillRectangle(sheen, plate.X, plate.Y, plate.Width, 60);
            g.Restore(st);
            using var pen2 = new Pen(Color.FromArgb(40, 255, 255, 255), .8f); g.DrawPath(pen2, p);
        }
        // mounting screws
        foreach (var (sx, sy) in new[] { (plate.X + 10, plate.Y + 10), (plate.Right - 10, plate.Y + 10), (plate.X + 10, plate.Bottom - 10), (plate.Right - 10, plate.Bottom - 10) })
        {
            using (var br = new LinearGradientBrush(new RectangleF(sx - 4, sy - 4, 8, 8), Hex("#c9cdd3"), Hex("#4a4e55"), 45f)) g.FillEllipse(br, sx - 4, sy - 4, 8, 8);
            using var pen = new Pen(Hex("#1a1c20"), 1.1f); g.DrawLine(pen, sx - 2.6f, sy + 2.6f, sx + 2.6f, sy - 2.6f);
        }

        // top row: the name, the disc slot, the release button
        using (var f = F(12, true)) Spaced(g, Logo.Brand, f, Hex("#e9ebee"), 54, 77, .22f, 1);
        using (var f = F(6, true)) Spaced(g, "STEREO DECK · 8FA · 808 DSP", f, A(Accent, .9), 55, 93, .18f, 1);
        var slot = new RectangleF(304, 84, 88, 5);
        using (var p = Round(slot, 2.5f))
        {
            using var br = new SolidBrush(Color.Black); g.FillPath(br, p);
            using var pen = new Pen(Color.FromArgb(70, 255, 255, 255), .7f); g.DrawLine(pen, slot.X + 3, slot.Bottom + .8f, slot.Right - 3, slot.Bottom + .8f);
        }
        using (var f = F(5.5f, true)) Spaced(g, "SUB OUT", f, A(Color.White, .35), slot.X + slot.Width / 2, 93, .2f);
        // the deck's own UNDO / REDO / RESET (round 63, as the plug-in): every knob, button and effect on this page
        DeckButton(g, "deckundo", new RectangleF(400, 76, 46, 20), "UNDO", false, 6.4f);
        DeckButton(g, "deckredo", new RectangleF(450, 76, 46, 20), "REDO", false, 6.4f);
        DeckButton(g, "deckreset", new RectangleF(500, 76, 48, 20), "RESET", false, 6.4f);
        var rel = new RectangleF(684, 78, 30, 16);
        DeckButton(g, null, rel, "REL", false, 5.5f);
        // RANDOM rolls the whole deck (tone, filter, legato, the nine effects); LOCK keeps it as it is (round 37)
        var dr = new RectangleF(552, 76, 74, 20); var dl = new RectangleF(630, 76, 50, 20);
        DeckButton(g, "deckrandom", dr, "   RANDOM", !deckLock && dr.Contains(mouse), 6.4f);
        DrawDie(g, new RectangleF(dr.X + 9, dr.Y + 4, 12, 12), dr.Contains(mouse) && !deckLock);
        if (deckLock) { using var veil = new SolidBrush(A(Color.Black, .5)); using var vp = Round(dr, 4); g.FillPath(veil, vp); }
        DeckButton(g, "decklock", dl, deckLock ? "   LOCKED" : "   LOCK", deckLock, 6.4f);
        DrawPadlock(g, dl.X + 9, dl.Y + 5.5f, deckLock);

        // the LCD: the line writer
        var gr = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
        DrawLcd(g, gr.Name);

        DeckButton(g, "len4", new RectangleF(38, 216, 124, 22), "− SHORTER", false, 8);
        DeckButton(g, "len8", new RectangleF(166, 216, 124, 22), "LONGER +", false, 8);

        // GENERATE: the big lit button
        var gen = new RectangleF(38, 246, 252, 36);
        bool gh = gen.Contains(mouse);
        using (var p = Round(gen, 7))
        {
            for (int k = 3; k >= 1; --k) { using var glow = new Pen(A(T.Accent2, (gh ? .16 : .08) * k / 3), 2 + k * 3); g.DrawPath(glow, p); }
            using var br = new LinearGradientBrush(gen, Mix(T.Accent2, Color.White, gh ? .22 : .08), Mix(T.Accent2, Color.Black, .35), 90f); g.FillPath(br, p);
            using var pen = new Pen(A(Mix(T.Accent2, Color.White, .45), .9f)); g.DrawPath(pen, p);
        }
        buttons["generate"] = gen;
        using (var f = F(11, true)) Spaced(g, "GENERATE LINE", f, InkOn(T.Accent2), gen.X + gen.Width / 2, gen.Y + 11, .16f);

        DeckButton(g, "legato", new RectangleF(38, 290, 124, 22), "LEGATO · " + Engine.LegatoNames[Math.Clamp(engine.Legato, 0, Engine.LegatoNames.Length - 1)], engine.Legato > 0, 6.8f);
        DeckButton(g, "dfilter", new RectangleF(166, 290, 124, 22), "FILTER · " + Engine.FilterNames[Math.Clamp(engine.FilterType, 0, Engine.FilterNames.Length - 1)], engine.FilterType > 0, 6.8f);

        // the capture ear: how CAPTURE and LOAD hear the 808 and bass (NeuralNote-style controls)
        using (var f = F(6.5f, true)) Spaced(g, "CAPTURE EAR · 808 & BASS DETECTOR", f, A(Color.White, .62), 40, 320, .12f, 1);
        DeckButton(g, "det:lp", new RectangleF(38, 332, 48, 22), $"LP {detect.LowPassHz:0}", false, 5.8f);
        DeckButton(g, "det:sens", new RectangleF(88, 332, 48, 22), $"SENS {detect.NoteSens:0}", detect.NoteSens >= 60, 5.8f);
        DeckButton(g, "det:split", new RectangleF(138, 332, 50, 22), $"SPLIT {detect.SplitSens:0}", detect.SplitSens >= 50, 5.8f);
        DeckButton(g, "det:min", new RectangleF(190, 332, 50, 22), $"MIN {detect.MinNoteMs:0}", false, 5.8f);
        DeckButton(g, "det:bend", new RectangleF(242, 332, 48, 22), detect.Bends ? "BENDS" : "NO BEND", detect.Bends, 5.8f);
        // 808 TYPE (round 55): the website lessons - WavGrind's 9 patterns and Splice's 8 types - for CREATIVE and COMPLEX
        DeckButton(g, "pat:typeback", new RectangleF(38, 358, 16, 20), "◀", false, 6.0f);
        DeckButton(g, "pat:type", new RectangleF(56, 358, 216, 20), "808 TYPE · " + Types808.Names[Math.Clamp(type808, 0, Types808.Names.Length - 1)], type808 > 0, 5.8f);
        DeckButton(g, "pat:typefwd", new RectangleF(274, 358, 16, 20), "▶", false, 6.0f);

        // the tone section
        using (var f = F(7.5f, true)) Spaced(g, "TONE · STACK · GROWL · SUB · FM · FILTER · ADSR", f, A(Color.White, .82), 306, 104, .12f, 1);
        using (var pen = new Pen(Color.FromArgb(30, 255, 255, 255), .7f)) g.DrawLine(pen, 306, 117, 718, 117);
        foreach (var m in minis) DrawMiniKnob(g, m);

        // the nine effects as the deck's preset buttons
        using (var f = F(6.5f, true)) Spaced(g, "PRESETS · 9 EFFECTS + THE QUAKE STAGE · TAP TO SWITCH · BARS: LEVEL", f, A(Color.White, .55), 306, 318, .12f, 1);
        for (int i = 0; i < engine.Fx.Slots.Length; ++i)
        {
            var s = engine.Fx.Slots[i];
            // the nine effects on the first row, the QUAKE stage on the second (round 54, as the plug-in)
            int col = i < FxRack.Quake ? i : i - FxRack.Quake;
            var r = new RectangleF(306 + col * 46.2f, i < FxRack.Quake ? 326 : 355, 43, 20);
            DeckButton(g, "fx" + i, r, s.Name, s.On, 6.0f);
            // the effect's LEVEL: click or drag along the bar (or roll the wheel) to turn the effect up or down
            var bar = new RectangleF(r.X, r.Y + 22, 43, 5);
            buttons["fxl" + i] = RectangleF.Inflate(bar, 0, 2);
            bool lh = RectangleF.Inflate(bar, 0, 2).Contains(mouse) || fxlDrag == i;
            using (var bp = Round(bar, 3)) { using var bb = new SolidBrush(A(Color.Black, .6)); g.FillPath(bb, bp); using var pen = new Pen(A(Color.White, lh ? .5 : .18), .7f); g.DrawPath(pen, bp); }
            float fw = (float)Math.Clamp(s.Level / 1.5, 0, 1) * (bar.Width - 2);
            if (fw > 0.5f) using (var fp = Round(new RectangleF(bar.X + 1, bar.Y + 1, fw, bar.Height - 2), 2.5f)) { using var fb = new SolidBrush(A(Accent, s.On ? (lh ? 1 : .85) : .35)); g.FillPath(fb, fp); }
            using (var mk = new SolidBrush(A(Color.White, .5))) g.FillRectangle(mk, bar.X + 1 + (bar.Width - 2) / 1.5f, bar.Y, .8f, bar.Height);
            if (lh) using (var f = F(5.4f, true)) Spaced(g, $"{s.Level * 100:0}%", f, Color.White, bar.X + bar.Width / 2, bar.Y - 6.5f, .05f);
        }
        using (var f = F(7, true)) Spaced(g, "◀ QUAKE STAGE", f, A(Accent, .9), 306 + 6 * 46.2f + 6, 360, .14f, 1);
        using (var f = F(5.6f)) Spaced(g, "TONE · COLOUR · NOISE · WIDTH", f, A(Color.White, .45), 306 + 6 * 46.2f + 6, 371, .08f, 1);

        // the bottom lip: how lines are written (pattern) and where they land (grid, range, names)
        using (var pen = new Pen(Color.FromArgb(26, 255, 255, 255), .7f)) g.DrawLine(pen, plate.X + 16, 386, plate.Right - 16, 386);
        DrawPatternRows(g, 402);
        using (var f = F(6, true)) Spaced(g, "PATTERN WRITES THE LINE · GRID, RANGE AND SCALE APPLY TO WHAT YOU HEAR, SAVE AND IMPORT", f, A(Color.White, .34), 56, 430, .06f, 1);
    }

    /// <summary>The deck's glass display: genre and key (each a touch area), the length, and a dancing spectrum.</summary>
    void DrawLcd(Graphics g, string genre)
    {
        var r = LcdR;
        var lcd = Mix(T.Accent2, Color.White, .25);
        using (var p = Round(r, 6))
        {
            using var br = new LinearGradientBrush(r, Hex("#05070a"), Hex("#0d1116"), 90f); g.FillPath(br, p);
            using var tint = new SolidBrush(A(T.Accent2, .06)); g.FillPath(tint, p);
            var st = g.Save(); g.SetClip(p, CombineMode.Intersect);
            using (var pen = new Pen(Color.FromArgb(14, 0, 0, 0), 1)) for (float y = r.Y; y < r.Bottom; y += 2) g.DrawLine(pen, r.X, y, r.Right, y);
            // a diagonal glass reflection
            using (var path = new GraphicsPath())
            {
                path.AddPolygon(new[] { new PointF(r.X + r.Width * .55f, r.Y), new PointF(r.Right, r.Y), new PointF(r.Right, r.Y + r.Height * .35f), new PointF(r.X + r.Width * .35f, r.Bottom) , new PointF(r.X + r.Width * .2f, r.Bottom) });
                using var gl = new LinearGradientBrush(r, Color.FromArgb(18, 255, 255, 255), Color.FromArgb(0, 255, 255, 255), 45f);
                g.FillPath(gl, path);
            }
            g.Restore(st);
            using var pen2 = new Pen(Color.FromArgb(90, 0, 0, 0), 2); g.DrawPath(pen2, p);
            using var pen3 = new Pen(A(T.Accent2, .30), .8f); g.DrawPath(pen3, p);
        }
        using (var f = F(6, true))
        {
            Spaced(g, "SRC · LINE WRITER", f, A(lcd, .65), r.X + 8, r.Y + 6, .18f, 1);
            Spaced(g, engine.Playing ? "▶ PLAY" : "■ STOP", f, A(lcd, .65), r.Right - 8, r.Y + 6, .14f, -1);
        }
        // genre (tap to pick)
        var gR = new RectangleF(r.X + 4, r.Y + 16, r.Width - 8, 30);
        buttons["dgenre"] = gR;
        bool gh = gR.Contains(mouse);
        using (var f = F(6, true)) Spaced(g, "GENRE", f, A(lcd, .55), r.X + 8, r.Y + 19, .18f, 1);
        using (var f = F(14, true)) Spaced(g, genre.ToUpperInvariant(), f, gh ? Color.White : lcd, r.X + 8, r.Y + 27, .10f, 1);
        // key (tap to pick) and the length
        var kR = new RectangleF(r.X + 4, r.Y + 48, r.Width * .62f, 28);
        buttons["dkey"] = kR;
        bool kh = kR.Contains(mouse);
        using (var f = F(6, true)) Spaced(g, "KEY", f, A(lcd, .55), r.X + 8, r.Y + 51, .18f, 1);
        using (var f = F(11, true)) Spaced(g, Gen.KeyName(pickKey).ToUpperInvariant(), f, kh ? Color.White : lcd, r.X + 8, r.Y + 59, .08f, 1);
        using (var f = F(6, true)) Spaced(g, "LENGTH", f, A(lcd, .55), r.Right - 8, r.Y + 51, .18f, -1);
        using (var f = F(11, true)) Spaced(g, $"{pickBars} BARS", f, lcd, r.Right - 8, r.Y + 59, .08f, -1);
        // the spectrum: bass bars on the left, following the 808
        double lv = Math.Clamp(Level, 0, 1), t = FaceTime;
        int bars = 24; float bw = (r.Width - 16) / bars;
        for (int i = 0; i < bars; ++i)
        {
            double shape = Math.Exp(-i / 9.0);
            double v = .08 + (.15 + .85 * lv) * shape * (.55 + .45 * Math.Sin(t * 7 + i * .9));
            int segs = (int)Math.Round(Math.Clamp(v, 0, 1) * 6);
            for (int s = 0; s < 6; ++s)
            {
                float x = r.X + 8 + i * bw, y = r.Bottom - 7 - s * 3.4f;
                using var b = new SolidBrush(s < segs ? A(s >= 4 ? Accent : lcd, .9) : A(lcd, .08));
                g.FillRectangle(b, x, y, bw - 1.6f, 2.4f);
            }
        }
    }

    /// <summary>A rubber head-unit button with an LED (lit when on); an optional preset number above the label.</summary>
    void DeckButton(Graphics g, string id, RectangleF r, string label, bool on, float font, string number = null)
    {
        if (id != null) buttons[id] = r;
        bool hv = id != null && r.Contains(mouse);
        using (var p = Round(r, 4))
        {
            using var br = new LinearGradientBrush(r, hv ? Hex("#3a3e45") : Hex("#2a2d33"), Hex("#0f1114"), 90f); g.FillPath(br, p);
            using var pen = new Pen(Color.Black, 1); g.DrawPath(pen, p);
            using var hi = new Pen(Color.FromArgb(hv ? 60 : 34, 255, 255, 255), .7f); g.DrawLine(hi, r.X + 4, r.Y + .8f, r.Right - 4, r.Y + .8f);
            if (on) { using var glow = new Pen(A(Accent, .45), 1); g.DrawPath(glow, p); }
        }
        // the LED
        float lx = r.X + 6, ly = number != null ? r.Y + 6 : r.Y + r.Height / 2;
        if (on)
        {
            using var gp = new GraphicsPath(); gp.AddEllipse(lx - 5, ly - 5, 10, 10);
            using var pg = new PathGradientBrush(gp) { CenterColor = A(Accent, .7), SurroundColors = new[] { A(Accent, 0) } };
            g.FillPath(pg, gp);
        }
        using (var led = new SolidBrush(on ? Mix(Accent, Color.White, .3) : Hex("#3a1416"))) g.FillEllipse(led, lx - 1.8f, ly - 1.8f, 3.6f, 3.6f);
        var txt = on ? Color.White : Hex("#c9ccd2");
        if (number != null)
        {
            using (var f = F(7, true)) Spaced(g, number, f, A(txt, .7), r.X + r.Width / 2 + 3, r.Y + 3, .1f);
            using (var f = F(font, true)) Spaced(g, label, f, txt, r.X + r.Width / 2, r.Y + 16, .06f);
        }
        else using (var f = F(font, true)) Spaced(g, label, f, txt, r.X + r.Width / 2 + 3, r.Y + r.Height / 2 - font * .62f, .10f);
    }

    bool deckLock;

    // ------------------------------------------------------------------ the deck's undo (round 63, as the plug-in)
    readonly List<double[]> deckUndo = new(), deckRedo = new();
    double[] deckSeen, deckFrom, deckDefault; bool deckMoving; int deckSettle;

    double[] DeckNow()
    {
        var v = new List<double>(minis.Select(m => m.Val)) { engine.FilterType, engine.Legato };
        foreach (var sl in engine.Fx.Slots) { v.Add(sl.On ? 1 : 0); v.Add(sl.Level); v.AddRange(sl.P); }
        return v.ToArray();
    }

    void DeckApply(double[] v)
    {
        int k = 0;
        foreach (var m in minis) if (k < v.Length) m.Val = v[k++];
        if (k < v.Length) engine.FilterType = (int)v[k++];
        if (k < v.Length) engine.Legato = (int)v[k++];
        foreach (var sl in engine.Fx.Slots)
        {
            if (k < v.Length) sl.On = v[k++] > .5;
            if (k < v.Length) sl.Level = v[k++];
            for (int j = 0; j < sl.P.Length && k < v.Length; ++j) sl.P[j] = v[k++];
        }
        SyncMinis(); deckSeen = DeckNow(); deckMoving = false; Invalidate();
    }

    /// <summary>A few times a second: a deck change that has stopped moving becomes one undo step.</summary>
    void DeckWatch()
    {
        if (minis.Count == 0) return;
        var now = DeckNow();
        deckDefault ??= now;
        if (deckSeen == null) { deckSeen = now; return; }
        if (!now.SequenceEqual(deckSeen)) { if (!deckMoving) { deckFrom = deckSeen; deckMoving = true; } deckSeen = now; deckSettle = 0; return; }
        if (deckMoving && ++deckSettle >= 2)
        {
            deckMoving = false;
            if (!deckFrom.SequenceEqual(now)) { deckUndo.Add(deckFrom); if (deckUndo.Count > 100) deckUndo.RemoveAt(0); deckRedo.Clear(); }
        }
    }

    void DeckUndo()
    {
        DeckWatch();
        if (deckMoving) { deckMoving = false; if (!deckFrom.SequenceEqual(DeckNow())) { deckUndo.Add(deckFrom); deckRedo.Clear(); } }
        if (deckUndo.Count == 0) { status = "Nothing on the deck to undo"; Invalidate(); return; }
        deckRedo.Add(DeckNow()); var v = deckUndo[^1]; deckUndo.RemoveAt(deckUndo.Count - 1); DeckApply(v);
        status = $"Deck: undone ({deckUndo.Count} more)";
    }

    void DeckRedo()
    {
        if (deckRedo.Count == 0) { status = "Nothing on the deck to redo"; Invalidate(); return; }
        deckUndo.Add(DeckNow()); var v = deckRedo[^1]; deckRedo.RemoveAt(deckRedo.Count - 1); DeckApply(v);
        status = "Deck: redone";
    }

    /// <summary>Every deck knob, button and effect back to how KNOKKIN starts (UNDO brings yours back).</summary>
    void DeckReset()
    {
        DeckWatch();
        var before = DeckNow();
        if (deckDefault != null && !before.SequenceEqual(deckDefault)) { deckUndo.Add(before); deckRedo.Clear(); DeckApply(deckDefault); }
        status = "Deck reset: tone, filter, ADSR and every effect as KNOKKIN starts (UNDO brings yours back)";
        Invalidate();
    }

    /// <summary>The stereo deck's RANDOM: every tone knob, the filter, legato and the nine effects rolled within musical
    /// ranges (the same rule as the plug-in). LOCK keeps the deck as it is.</summary>
    void RandomDeck()
    {
        if (deckLock) { status = "The stereo deck is locked: unlock it to roll it"; Invalidate(); return; }
        var r = Random.Shared;
        double U(double lo, double hi) => lo + (hi - lo) * r.NextDouble();
        double Low(double hi) { double u = r.NextDouble(); return u * u * hi; }
        M("unison").Val = r.NextDouble() < .55 ? 1 : 2 + r.Next(4);
        M("detune").Val = Math.Round(U(4, 34)); M("spread").Val = Math.Round(U(25, 95)); M("level").Val = Math.Round(U(45, 100));
        M("dragon").Val = Math.Round(Low(65)); M("sub").Val = Math.Round(Low(60)); M("fm").Val = Math.Round(Low(35));
        var gr = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
        M("swing").Val = Math.Clamp(Math.Round(gr.Swing) + r.Next(11) - 5, 0, 100);
        engine.FilterType = r.NextDouble() < .45 ? 0 : 1 + r.Next(4);
        M("cutoff").Val = engine.FilterType == 0 ? 100 : Math.Round(U(45, 95)); M("reso").Val = Math.Round(Low(55));
        engine.Legato = r.Next(3);
        M("attack").Val = Math.Round(Low(18)); M("decay").Val = Math.Round(U(160, 1400)); M("sustain").Val = Math.Round(U(45, 100)); M("release").Val = Math.Round(U(6, 160));
        int on = 0;
        for (int i = 0; i < engine.Fx.Slots.Length; ++i)
        {
            var sl = engine.Fx.Slots[i];
            sl.On = r.NextDouble() < (i >= FxRack.Quake ? .18 : i >= 6 ? .4 : .22); if (sl.On) on++;
            for (int j = 0; j < sl.P.Length; ++j) sl.P[j] = Math.Round(U(.15, .85), 2);
        }
        SyncMinis();
        status = $"Stereo deck rolled: {engine.Unison} voice{(engine.Unison > 1 ? "s" : "")}, {on} effect{(on == 1 ? "" : "s")} on";
        Invalidate();
    }
}
