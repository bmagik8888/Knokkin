using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Numerics;
using System.Runtime.InteropServices;
using System.Runtime.CompilerServices;

namespace Subline;

/// <summary>
/// The main face: the car is the plugin, and the car is a photograph. The person's own studio renders sit in the
/// stage (Stage.cs grades them to the skin's paint), and their parts are the controls: the subs open the 808 bank,
/// the lid opens the themes, the open door's speaker pod opens the designer, the paint and the body change the car,
/// the tail lights play, the front writes a new line. A glass panel overlaps the bottom of the car with the knobs,
/// the line, NEW LINE and EDIT; under it a row of the line's notes with their frequencies and an 808 scope.
/// </summary>
public sealed partial class MainForm
{
    static readonly RectangleF HeroR = new(7, 61, 746, 300);
    static readonly RectangleF PanelR = new(24, 314, 712, 110);
    static readonly RectangleF MapR = new(286, 320, 298, 98);
    static readonly RectangleF NewLineR = new(594, 320, 90, 34), UndoR = new(688, 320, 42, 16), RedoR = new(688, 338, 42, 16);
    static readonly RectangleF EditBtnR = new(594, 358, 136, 18);
    static readonly RectangleF ScopeR = new(470, 430, 170, 28);
    const float KnobS = .6f;

    Bitmap stagePic, carPic; string stageKey, stagePending;
    RectangleF stageRect;                 // where the photograph sits inside the stage
    int photoBody = -1;                    // -1: the skin picks the body, as the hand-off does
    int paintShift;                        // degrees on top of the skin's hue (the PAINT control)

    // every skin drives its own car; the BODY control can swap it until the next skin is picked
    int BodyIndex => photoBody >= 0 && photoBody < Stage.Bodies.Length ? photoBody : Stage.ForTheme(T.Name, T.Accent);
    Stage.Body CurrentBody => Stage.Bodies[BodyIndex];
    // the car in the picture on screen right now (a new skin's car is rendered in the background for a moment)
    int shownBody = -1;
    Stage.Body ShownBody => shownBody >= 0 && shownBody < Stage.Bodies.Length ? Stage.Bodies[shownBody] : CurrentBody;

    static float PhotoRatio => 1568f / 672f;
    /// <summary>Where the photograph goes so the WHOLE car shows on its street (round 24, the person's request): the
    /// car's own outline (its solid pixels, open lid, doors and tyres included) is fitted inside the stage between
    /// the title row and the glass panel, centred, with the street showing all round it.</summary>
    RectangleF PhotoFit(RectangleF r)
    {
        var box = CarBox();
        var target = new RectangleF(r.X + 18, r.Y + 46, r.Width - 36, PanelR.Y - 8 - (r.Y + 46));
        float wp = Math.Min(target.Width / Math.Max(.05f, box.Width), target.Height * PhotoRatio / Math.Max(.05f, box.Height));
        float hp = wp / PhotoRatio;
        float x = target.X + (target.Width - box.Width * wp) / 2 - box.X * wp;
        float y = target.Bottom - (box.Y + box.Height) * hp;
        return new RectangleF(x, y, wp, hp);
    }

    // the car's outline inside its cut-out picture (fractions), measured once per picture
    Bitmap boxFor; RectangleF carBox = new(.08f, .08f, .84f, .86f);

    RectangleF CarBox()
    {
        if (carPic == null || boxFor == carPic) return carBox;
        boxFor = carPic; int w = carPic.Width, h = carPic.Height;
        var data = carPic.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        try
        {
            int x0 = w, x1 = -1, y0 = h, y1 = -1; var row = new byte[data.Stride];
            for (int y = 0; y < h; ++y)
            {
                Marshal.Copy(data.Scan0 + y * data.Stride, row, 0, data.Stride);
                for (int x = 0; x < w; ++x)
                    if (row[x * 4 + 3] > 40) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; y1 = y; }
            }
            if (x1 > x0 && y1 > y0) carBox = new RectangleF(x0 / (float)w, y0 / (float)h, (x1 - x0 + 1) / (float)w, (y1 - y0 + 1) / (float)h);
        }
        finally { carPic.UnlockBits(data); }
        return carBox;
    }

    string SceneKey(int w, int h) => $"{T.Name}|{BodyIndex}|{T.Accent.ToArgb()}|{paintShift}|{w}|{h}";

    /// <summary>Each skin and car pair has its own street (mood, mirror, sky hue, lights). Never 0 (0 = plain).</summary>
    uint SceneVariant => Scenes.Hash($"{T.Name}|{BodyIndex}") | 1u;

    /// <summary>Make sure the stage for the current scene, body, skin and size exists or is on its way. The scene is
    /// drawn first, then the car is cut out of the photograph and graded into that scene's light, so the paint and
    /// the street share one light instead of looking like two pictures stacked.</summary>
    void EnsureScene(bool wait)
    {
        float k = .9f;
        int w = Math.Clamp((int)(HeroR.Width * scale * k), 200, 1500), h = Math.Clamp((int)(HeroR.Height * scale * k), 80, 640);
        string key = SceneKey(w, h);
        if (key == stageKey || key == stagePending) return;
        var body = CurrentBody; int bodyIdx = BodyIndex; var paint = T.Accent; int shift = paintShift; 
        var theme = T; uint variant = SceneVariant;
        int cw = Math.Max(16, (int)(h * PhotoRatio)), ch = h;
        // the skin decides where its car is parked: an outdoor street that fits its name (Streets.cs)
        var (cast, amount) = Streets.Cast(theme);
        if (wait)
        {
            var bg = Backdrops.For(theme, w, h) ?? Streets.Render(theme, w, h, variant);
            var car = Stage.CarCut(body, paint, shift, cw, ch, cast, amount);
            stagePic?.Dispose(); carPic?.Dispose();
            stagePic = (Bitmap)bg.Clone(); carPic = (Bitmap)car.Clone(); shownBody = bodyIdx;
            stageKey = key; stagePending = null;
            return;
        }
        stagePending = key;
        Task.Run(() =>
        {
            try
            {
                var bg = Backdrops.For(theme, w, h) ?? Streets.Render(theme, w, h, variant);
                var car = Stage.CarCut(body, paint, shift, cw, ch, cast, amount);
                var bgCopy = (Bitmap)bg.Clone(); var carCopy = (Bitmap)car.Clone();
                BeginInvoke(() =>
                {
                    if (stagePending != key) { bgCopy.Dispose(); carCopy.Dispose(); return; }
                    stagePic?.Dispose(); carPic?.Dispose();
                    stagePic = bgCopy; carPic = carCopy; shownBody = bodyIdx; stageKey = key; stagePending = null;
                    Invalidate();
                });
            }
            catch
            {
                // a failed render must not freeze the old car on screen: forget it so the next frame tries again
                try { BeginInvoke(() => { if (stagePending == key) stagePending = null; }); } catch { }
            }
        });
    }

    double FaceTime => !double.IsNaN(TestTime) ? TestTime : shotPath != null ? 1.234 : Environment.TickCount64 / 1000.0;
    double Level => engine.Playing ? engine.Meter : shotPath != null ? .6 : 0;

    void DrawHero(Graphics g)
    {
        Mark(g, "hero.scene");
        EnsureScene(false);
        var r = HeroR;
        var st = g.Save();
        g.SetClip(r);
        Mark(g, "hero.back");
        using (var br = new LinearGradientBrush(r, Hex("#0a1417"), Hex("#050709"), 90f)) g.FillRectangle(br, r);
        stageRect = PhotoFit(r);
        if (stagePic != null)
        {
            EnsureStill();
            Mark(g, "hero.street");
            DrawStill(g, bgStill, opaque: true);
            Mark(g, "hero.car");
            if (carPic != null) { DrawBassWaves(g); DrawCar(g); }
            Mark(g, "hero.life");
            DrawStageLife(g);
            Mark(g, "hero.wx");
            DrawWeatherLayer(g);
            Mark(g, "hero.shade");
        }
        else
        {
            using var f = F(10); Spaced(g, "WARMING UP THE CAR...", f, Dim, r.X + r.Width / 2, r.Y + r.Height / 2 - 6, .2f);
        }
        // a soft vignette and the fade into the panel, already drawn once
        DrawStill(g, shadeStill);
        Mark(g, "hero.ui");
        // the car's name, top left
        var body = ShownBody;
        using (var f = F(14, true)) Spaced(g, body.Name, f, Hex("#f2f3f5"), r.X + 20, r.Y + 10, .14f, 1);
        using (var f = F(6.8f)) Spaced(g, body.About.ToUpperInvariant(), f, Hex("#b9bcc4"), r.X + 21, r.Y + 29, .1f, 1);
        using (var f = F(6.8f)) Spaced(g, $"PARKED · {Backdrops.Describe(T) ?? Streets.For(T).Name}", f, A(Accent, .9), r.X + 21, r.Y + 41, .12f, 1);
        DrawFrontPicks(g);
        if (!string.IsNullOrEmpty(status))
        {
            using var f = F(7.5f);
            var sz = g.MeasureString(status, f, 300);
            using var bg = new SolidBrush(A(Color.Black, .45));
            var sr = new RectangleF(r.X + 14, r.Y + 54, Math.Min(300, sz.Width) + 14, sz.Height + 4);
            using (var p = Round(sr, 7)) g.FillPath(bg, p);
            using var tb = new SolidBrush(Hex("#d4d6db"));
            g.DrawString(status, f, tb, new RectangleF(sr.X + 7, sr.Y + 2, 300, sz.Height + 2));
        }
        g.Restore(st);
        if (stagePic != null) DrawHotspots(g);
    }

    // the stage's still parts at the window's own pixel size: the street, and the car with its ground shadow.
    // Scaling a big picture well costs tens of milliseconds, so it happens once per car, skin, scene and window
    // size; every frame then only copies them pixel for pixel.
    Bitmap bgStill, carStill, shadeStill; string stillKey; Rectangle stillRect;

    void EnsureStill()
    {
        var dr = Rectangle.Round(new RectangleF(offX + HeroR.X * scale, offY + HeroR.Y * scale, HeroR.Width * scale, HeroR.Height * scale));
        string k = $"{stageKey}|{RuntimeHelpers.GetHashCode(stagePic)}|{RuntimeHelpers.GetHashCode(carPic)}|{dr}";
        if (k == stillKey && bgStill != null) return;
        if (dr.Width < 2 || dr.Height < 2) return;
        Bitmap Layer(Action<Graphics> paint, PixelFormat format)
        {
            var b = new Bitmap(dr.Width, dr.Height, format);
            using var gs = Graphics.FromImage(b);
            gs.SmoothingMode = SmoothingMode.AntiAlias;
            gs.InterpolationMode = InterpolationMode.HighQualityBicubic;
            gs.PixelOffsetMode = PixelOffsetMode.HighQuality;
            gs.TranslateTransform(offX - dr.X, offY - dr.Y); gs.ScaleTransform(scale, scale);
            paint(gs);
            return b;
        }
        bgStill?.Dispose(); carStill?.Dispose(); shadeStill?.Dispose();
        // the street is opaque, so it is copied over the pixels rather than blended with them (SourceCopy in
        // DrawStill); blending a full stage costs more than the whole weather layer
        bgStill = Layer(gs => gs.DrawImage(stagePic, HeroR), PixelFormat.Format32bppPArgb);
        carStill = carPic == null ? null : Layer(gs => { DrawBacklight(gs); DrawContactShadow(gs, stageRect, 0, 0); gs.DrawImage(carPic, stageRect); }, PixelFormat.Format32bppPArgb);
        // the vignette and the fade to the panel never change either: they are drawn once here and copied per frame,
        // because a full-stage gradient brush costs more than every drop of weather together
        shadeStill = Layer(gs => Shade(gs, HeroR), PixelFormat.Format32bppPArgb);
        stillKey = k; stillRect = dr;
    }

    /// <summary>The car stands out from its street (round 24): the street is dimmed a little right around the car and a
    /// soft light glows behind it, like a photographer's back light, so the body's outline reads against the night.</summary>
    void DrawBacklight(Graphics g)
    {
        var b = CarBox();
        var cr = new RectangleF(stageRect.X + b.X * stageRect.Width, stageRect.Y + b.Y * stageRect.Height, b.Width * stageRect.Width, b.Height * stageRect.Height);
        float cx = cr.X + cr.Width / 2, cy = cr.Y + cr.Height * .55f;
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(cx - cr.Width * .72f, cy - cr.Height * .85f, cr.Width * 1.44f, cr.Height * 1.7f);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(120, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(0, 0, 0, 0) }, FocusScales = new PointF(.55f, .5f) };
            g.FillPath(pg, path);
        }
        var lightC = Mix(Color.White, T.Accent2, .25);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(cx - cr.Width * .58f, cr.Y - cr.Height * .12f, cr.Width * 1.16f, cr.Height * .95f);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(70, lightC), SurroundColors = new[] { Color.FromArgb(0, lightC) }, FocusScales = new PointF(.35f, .3f) };
            g.FillPath(pg, path);
        }
    }

    /// <summary>The dark edges and the fade to the panel, drawn in the stage's own pixel size once.</summary>
    void Shade(Graphics g, RectangleF r)
    {
        using (var path = new GraphicsPath())
        {
            path.AddRectangle(new RectangleF(r.X - r.Width * .15f, r.Y - r.Height * .4f, r.Width * 1.3f, r.Height * 1.7f));
            using var pg = new PathGradientBrush(path) { CenterColor = Color.Transparent, SurroundColors = new[] { A(Color.Black, .40) }, FocusScales = new PointF(.65f, .5f) };
            g.FillRectangle(pg, r);
        }
        using var fade = new LinearGradientBrush(new RectangleF(r.X, PanelR.Y - 4, r.Width, r.Bottom - PanelR.Y + 4), Color.Transparent, A(Bg, .9), 90f);
        g.FillRectangle(fade, r.X, PanelR.Y - 4, r.Width, r.Bottom - PanelR.Y + 4);
    }

    void DrawStill(Graphics g, Bitmap b, bool opaque = false)
    {
        if (b == null) return;
        var st = g.Save();
        g.ResetTransform();
        // the bitmap is already at the window's pixel size, so it is copied, not scaled. The street is opaque, so it
        // is copied over the pixels; blending it pixel by pixel is what made a frame cost 40 ms and more.
        if (opaque) g.CompositingMode = CompositingMode.SourceCopy;
        g.DrawImageUnscaled(b, stillRect.X, stillRect.Y);
        g.Restore(st);
    }

    /// <summary>The front's picks at the stage's top right: a die for a random theme (a theme brings its own car
    /// and its own street), and the genre: its name and BPM range (click to open the genre page), a die and a lock.</summary>
    void DrawFrontPicks(Graphics g)
    {
        var r = HeroR;
        var gr = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
        var tp = Gen.TempoOf(genreIndex);
        // genre: [GENRE  TRAP  130-150 BPM ▾][die][lock]
        var lockR = new RectangleF(r.Right - 14 - 24, r.Y + 10, 24, 24);
        var dieR = new RectangleF(lockR.X - 28, r.Y + 10, 24, 24);
        // round 54: arrows step through the genres on either side of it
        var gfwd = new RectangleF(dieR.X - 28, r.Y + 10, 24, 24);
        var gen = new RectangleF(gfwd.X - 176, r.Y + 10, 172, 24);
        var gback = new RectangleF(gen.X - 28, r.Y + 10, 24, 24);
        bool gh = gen.Contains(mouse);
        using (var p = Round(gen, 8))
        {
            using var br = new SolidBrush(gh ? A(Accent, .30) : A(Color.Black, .58)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, gh ? .95 : .55)); g.DrawPath(pen, p);
        }
        using (var f = F(6, true)) Spaced(g, "GENRE", f, A(Hex("#d9dbe0"), .7), gen.X + 9, gen.Y + 3.5f, .16f, 1);
        using (var f = F(8.5f, true))
        using (var br = new SolidBrush(Hex("#f2f3f5")))
        using (var fmt = new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap })
            g.DrawString(gr.Name.ToUpperInvariant(), f, br, new RectangleF(gen.X + 8, gen.Y + 10.5f, 92, 13), fmt);
        using (var f = F(6.6f, true)) Spaced(g, $"{tp.Lo}-{tp.Hi} BPM", f, A(Accent, .95), gen.Right - 20, gen.Y + 12.5f, .08f, -1);
        using (var pen = new Pen(A(Hex("#d9dbe0"), .85), 1.3f) { StartCap = LineCap.Round, EndCap = LineCap.Round })
            g.DrawLines(pen, new[] { new PointF(gen.Right - 14, gen.Y + 10), new PointF(gen.Right - 10.5f, gen.Y + 13.5f), new PointF(gen.Right - 7, gen.Y + 10) });
        buttons["fgenre"] = gen;
        bool dh = dieR.Contains(mouse);
        using (var p = Round(dieR, 7))
        {
            using var br = new SolidBrush(dh && !genreLock ? A(Accent, .35) : A(Color.Black, .58)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, genreLock ? .25 : dh ? .95 : .55)); g.DrawPath(pen, p);
        }
        DrawDie(g, new RectangleF(dieR.X + 4, dieR.Y + 4, 16, 16), dh && !genreLock);
        if (genreLock) { using var veil = new SolidBrush(A(Color.Black, .55)); using var vp = Round(dieR, 7); g.FillPath(veil, vp); }
        buttons["rndgenre"] = dieR;
        bool lh = lockR.Contains(mouse);
        using (var p = Round(lockR, 7))
        {
            using var br = new SolidBrush(genreLock ? A(Accent, .32) : lh ? A(Accent, .18) : A(Color.Black, .58)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, genreLock || lh ? .95 : .55)); g.DrawPath(pen, p);
        }
        DrawPadlock(g, lockR.X + 8, lockR.Y + 7, genreLock);
        buttons["genrelock"] = lockR;
        // the random-theme die: a new theme brings a new car and a new street
        var fwd = new RectangleF(gback.X - 30, r.Y + 10, 24, 24);
        var rt = new RectangleF(fwd.X - 68, r.Y + 10, 64, 24);
        bool rh = rt.Contains(mouse);
        using (var p = Round(rt, 8))
        {
            using var br = new SolidBrush(rh ? A(Accent, .35) : A(Color.Black, .58)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, rh ? .9 : .55)); g.DrawPath(pen, p);
        }
        DrawDie(g, new RectangleF(rt.X + 4, rt.Y + 4, 16, 16), rh);
        using (var f = F(7, true)) Spaced(g, "THEME", f, Hex("#f2f3f5"), rt.X + 24, rt.Y + 8, .12f, 1);
        buttons["rndtheme"] = rt;
        // BACK and FORWARD through the themes on either side of the die, and RESET before them
        void Arrow(string id, RectangleF ar, int dir)
        {
            bool ah = ar.Contains(mouse);
            using (var p = Round(ar, 7))
            {
                using var br = new SolidBrush(ah ? A(Accent, .35) : A(Color.Black, .58)); g.FillPath(br, p);
                using var pen = new Pen(A(Accent, ah ? .95 : .55)); g.DrawPath(pen, p);
            }
            float cx = ar.X + ar.Width / 2, cy = ar.Y + ar.Height / 2;
            using var ap = new Pen(ah ? Color.White : Hex("#e6e7ea"), 1.6f) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round };
            g.DrawLines(ap, new[] { new PointF(cx - dir * 2.5f, cy - 5), new PointF(cx + dir * 2.5f, cy), new PointF(cx - dir * 2.5f, cy + 5) });
            buttons[id] = ar;
        }
        var back = new RectangleF(rt.X - 28, rt.Y, 24, 24);
        Arrow("themeback", back, -1);
        Arrow("themefwd", fwd, 1);
        Arrow("fgenreback", gback, -1);
        Arrow("fgenrefwd", gfwd, 1);
        // the forward arrow sits between the die and the genre: the die moves left to make room
        var reset = new RectangleF(back.X - 58, rt.Y, 54, 24);
        bool zh = reset.Contains(mouse);
        using (var p = Round(reset, 8))
        {
            using var br = new SolidBrush(zh ? A(Accent, .35) : A(Color.Black, .58)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, zh ? .95 : .55)); g.DrawPath(pen, p);
        }
        using (var f = F(7, true)) Spaced(g, "RESET", f, Hex("#f2f3f5"), reset.X + reset.Width / 2, reset.Y + 8, .12f);
        buttons["reset"] = reset;
        // under the genre: a one-line tempo lesson
        using (var f = F(6.2f))
        {
            string tip = $"{gr.Name.ToUpperInvariant()} USUALLY RUNS {tp.Lo}-{tp.Hi} BPM · NOW {bpm:0}";
            float tw = SpacedWidth(g, tip, f, .08f) + 14;
            var tr = new RectangleF(lockR.Right - tw, gen.Bottom + 4, tw, 14);
            using (var p = Round(tr, 6)) { using var br = new SolidBrush(A(Color.Black, .45)); g.FillPath(br, p); }
            bool inRange = bpm >= tp.Lo && bpm <= tp.Hi;
            Spaced(g, tip, f, inRange ? Hex("#cfd1d6") : Hex("#ffb070"), tr.Right - 7, tr.Y + 3, .08f, -1);
        }
    }

    /// <summary>Bass rings leaving the trunk while it plays, behind the car.</summary>
    void DrawBassWaves(Graphics g)
    {
        double lv = Level;
        if (lv < .03 || stageRect.Width < 8) return;
        var tb = ShownBody.Trunk;
        float cx = stageRect.X + (tb.X + tb.Width * .55f) * stageRect.Width, cy = stageRect.Y + (tb.Y + tb.Height * .6f) * stageRect.Height;
        var st = g.Save(); g.SetClip(HeroR, CombineMode.Intersect);
        for (int k = 0; k < 3; ++k)
        {
            float ph = (float)((FaceTime * .55 + k / 3.0) % 1.0);
            float rad = stageRect.Width * (.05f + ph * .13f);
            using var pen = new Pen(A(T.Accent2, .20 * lv * (1 - ph)), 1.1f);
            g.DrawEllipse(pen, cx - rad, cy - rad * .62f, rad * 2, rad * 1.24f);
        }
        g.Restore(st);
    }

    // where the cut-out car meets the ground: for each column of the picture, its lowest solid pixel (0..1 of height)
    Bitmap contactFor; float[] contactBottom; float contactLow;

    void MeasureContact()
    {
        if (contactFor == carPic && contactBottom != null) return;
        contactFor = carPic; int w = carPic.Width, h = carPic.Height;
        contactBottom = new float[w]; contactLow = 0;
        var data = carPic.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        try
        {
            var row = new byte[data.Stride];
            var bottom = new int[w]; Array.Fill(bottom, -1);
            for (int y = 0; y < h; ++y)
            {
                Marshal.Copy(data.Scan0 + y * data.Stride, row, 0, data.Stride);
                for (int x = 0; x < w; ++x) if (row[x * 4 + 3] > 140) bottom[x] = y;
            }
            for (int x = 0; x < w; ++x) { contactBottom[x] = bottom[x] < 0 ? -1 : bottom[x] / (float)h; contactLow = Math.Max(contactLow, contactBottom[x]); }
        }
        finally { carPic.UnlockBits(data); }
    }

    /// <summary>A dark, soft shadow where the tyres and the bumper touch the ground (columns whose lowest point
    /// is near the car's lowest point), plus a faint wide pool under the whole body. It tightens a little with
    /// each bass hit, as the body drops on its springs.</summary>
    void DrawContactShadow(Graphics g, RectangleF dst, double lv, double t)
    {
        MeasureContact();
        int n = contactBottom.Length;
        if (n < 8 || contactLow <= 0) return;
        float x0 = -1, x1 = -1;
        for (int x = 0; x < n; ++x) if (contactBottom[x] >= 0) { if (x0 < 0) x0 = x; x1 = x; }
        float bodyL = dst.X + x0 / n * dst.Width, bodyR = dst.X + x1 / n * dst.Width;
        float groundY = dst.Y + contactLow * dst.Height;
        float pulse = (float)(1 + .08 * Math.Clamp(lv, 0, 1) * Math.Sin(t * 41));
        // the wide pool under the whole body
        using (var path = new GraphicsPath())
        {
            float pw = (bodyR - bodyL) * .56f * pulse, ph = dst.Height * .045f;
            path.AddEllipse((bodyL + bodyR) / 2 - pw, groundY - ph * .9f, pw * 2, ph * 2);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(150, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(0, 0, 0, 0) } };
            g.FillPath(pg, path);
        }
        // tight dark blots at each contact run (tyres, low bumper)
        // a column touches the ground when it is the lowest point of its neighbourhood (a tyre's bottom, a bumper
        // corner) and sits in the lower part of the car; in a three-quarter view the far wheels sit higher
        int win = Math.Max(2, n / 28), step = Math.Max(1, n / 220);
        for (int x = 0; x < n; x += step)
        {
            float b = contactBottom[x];
            if (b < 0 || b < contactLow - .30f) continue;
            float lowest = b;
            for (int k = Math.Max(0, x - win); k <= Math.Min(n - 1, x + win); ++k) lowest = Math.Max(lowest, contactBottom[k]);
            if (b < lowest - .012f) continue;
            float cx = dst.X + (x + .5f) / n * dst.Width;
            float cy = dst.Y + b * dst.Height;
            float rx = dst.Width * .012f * pulse, ry = dst.Height * .014f;
            using var path = new GraphicsPath();
            path.AddEllipse(cx - rx, cy - ry * .8f, rx * 2, ry * 2);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(70, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(0, 0, 0, 0) } };
            g.FillPath(pg, path);
        }
    }

    /// <summary>The car, cut out of its photograph, on the scene. While the bass plays only the trunk (lid, sub box
    /// and bumper under it) knocks and rattles; the rest of the body stays still.</summary>
    void DrawCar(Graphics g)
    {
        var dst = stageRect;
        if (dst.Width < 8 || carPic == null) return;
        double lv = Level, t = FaceTime;
        var st = g.Save();
        g.SetClip(HeroR, CombineMode.Intersect);
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        // the body never moves: its shadow and the car, already scaled to the screen, are copied in as they are
        DrawStill(g, carStill);
        if (lv < .03) { g.Restore(st); return; }

        // only the trunk knocks: its part of the photograph is redrawn on a grid of tiles over the still body, each
        // tile pushed by a smooth field that is zero at the trunk's edges (so no seam shows where it meets the body)
        // and strongest at the lid; every bass hit (the level) kicks it, with a fast rattle riding on top
        var tr = ShownBody.Trunk;
        float amp = (float)(dst.Width * .0055 * (.25 + lv));
        double knock = Math.Pow(Math.Clamp(lv, 0, 1), 1.5);
        const int cols = 10, rows = 8;
        var im = g.InterpolationMode; g.InterpolationMode = InterpolationMode.Bilinear;   // small moving tiles: fast filtering is enough
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
            {
                float u0 = i / (float)cols, u1 = (i + 1) / (float)cols, v0 = j / (float)rows, v1 = (j + 1) / (float)rows;
                float u = (u0 + u1) / 2, v = (v0 + v1) / 2;
                // zero at every edge of the trunk rectangle; the lid (upper part) swings the most
                float wx = (float)Math.Sin(Math.PI * u), wy = (float)Math.Sin(Math.PI * Math.Pow(v, .75));
                float lid = v < .45f ? 1.6f : 1f;
                float w8 = wx * wy * lid;
                float dx = (float)((Math.Sin(t * 57 + u * 9) * .6 + Math.Sin(t * 113 + v * 13) * .4) * amp * w8 * .55);
                float dy = (float)((Math.Cos(t * 43 + v * 7) * .5 + knock * Math.Sin(t * 19)) * amp * w8);
                var src = new RectangleF((tr.X + u0 * tr.Width) * carPic.Width, (tr.Y + v0 * tr.Height) * carPic.Height,
                                         (u1 - u0) * tr.Width * carPic.Width + 1, (v1 - v0) * tr.Height * carPic.Height + 1);
                var dd = new RectangleF(dst.X + (tr.X + u0 * tr.Width) * dst.Width + dx, dst.Y + (tr.Y + v0 * tr.Height) * dst.Height + dy,
                                        (u1 - u0) * tr.Width * dst.Width + 1.2f, (v1 - v0) * tr.Height * dst.Height + 1.2f);
                g.DrawImage(carPic, dd, src, GraphicsUnit.Pixel);
            }
        g.InterpolationMode = im;
        // rattle marks and dust shaken off the trunk seal
        double rl = Math.Clamp(lv, 0, 1);
        if (rl > .04)
        {
            float tx = dst.X + tr.X * dst.Width, ty = dst.Y + tr.Y * dst.Height, tw = tr.Width * dst.Width, th = tr.Height * dst.Height;
            for (int i = 0; i < 4; ++i)
            {
                float fx = tx + tw * (.22f + i * .15f) + (float)Math.Sin(t * 9 + i) * 2;
                float fy = ty + th * (.36f + (i % 2) * .02f);
                using var pen = new Pen(A(Hex("#e8e2d2"), .10 + .28 * rl), .9f);
                g.DrawArc(pen, fx, fy, dst.Width * .035f, dst.Height * .035f, 200, 120);
            }
            var rnd = new Random(77);
            for (int i = 0; i < 9; ++i)
            {
                float fx = tx + tw * (.2f + (float)rnd.NextDouble() * .6f);
                float fy = ty + th * (.38f + (float)rnd.NextDouble() * .08f) + (float)((t * 26 + i * 13) % 9) * .4f;
                using var db = new SolidBrush(A(Hex("#efe7d4"), .06 + .20 * rl));
                g.FillEllipse(db, fx, fy, 1.4f, 1.4f);
            }
        }
        g.Restore(st);
    }

    // ------------------------------------------------------------------ the car's parts as controls

    (string id, string label, float fx, float fy, float dx, float dy)[] Hotspots()
    {
        // the trunk's parts follow each car's own trunk (on the left for most, in the bed on the right for the truck)
        var b = ShownBody; var tr = b.Trunk; bool right = b.TrunkRight;
        float Tx(float f) => tr.X + tr.Width * (right ? 1 - f : f);
        // inside the vehicle (the cabin, a little in from the door): the stereo deck and PLAY; KNOKK on the door
        float cx = b.Door.X + (right ? .15f : -.15f), cy = b.Door.Y - .09f;
        if (b.Cabin.X >= 0) { cx = b.Cabin.X; cy = b.Cabin.Y; }   // measured on the newer cars (round 58)
        float playDx = b.Cabin.X >= 0 ? (cx < b.Door.X ? -.05f : .05f) : (right ? .05f : -.05f);
        return new[]
        {
            ("hs:bank", "KNOKK BANK", Tx(.62f), tr.Y + tr.Height * .62f, 4f, -26f),
            ("hs:themes", "THEMES", Tx(.28f), tr.Y + tr.Height * .22f, right ? 14f : -14f, 26f),
            ("hs:designer", "STEREO DECK", cx, cy, 0f, -34f),
            ("hs:paint", $"PAINT · {paintShift:+0;-0;0}°", .600f, .800f, 0f, -6f),
            ("hs:body", $"BODY · {b.Name}", .500f, .330f, 0f, -20f),
            ("hs:play", engine.Playing ? "STOP" : "PLAY", cx + playDx, cy + .07f, playDx > 0 ? 26f : -26f, 22f),
            ("hs:newline", "KNOKK", b.Door.X, b.Door.Y, right ? -34f : 34f, 18f),
        };
    }

    void DrawHotspots(Graphics g)
    {
        if (stageRect.Width <= 1) return;
        var placed = new List<RectangleF>();
        foreach (var (id, label, fx, fy, dx, dy) in Hotspots())
        {
            var p = new PointF(stageRect.X + fx * stageRect.Width, stageRect.Y + fy * stageRect.Height);
            if (!HeroR.Contains(p)) continue;
            using var f = F(7, true);
            float tw = SpacedWidth(g, label, f, .12f) + 16;
            var pill = new RectangleF(p.X + dx - tw / 2, p.Y + dy - 8, tw, 16);
            if (pill.Bottom > PanelR.Y - 2) pill.Y = PanelR.Y - 18;
            pill.X = Math.Clamp(pill.X, HeroR.X + 3, HeroR.Right - pill.Width - 3);
            pill.Y = Math.Clamp(pill.Y, HeroR.Y + 3, HeroR.Bottom - pill.Height - 3);
            // no label on top of another (round 58): step below the one it meets, or above it at the bottom edge
            for (int tries = 0; tries < 8; ++tries)
            {
                int k = placed.FindIndex(q => RectangleF.Inflate(q, 3, 2).IntersectsWith(pill));
                if (k < 0) break;
                float down = placed[k].Bottom + 3;
                pill.Y = down + pill.Height <= HeroR.Bottom - 3 && down + pill.Height <= PanelR.Y - 2 ? down : placed[k].Y - pill.Height - 3;
            }
            placed.Add(pill);
            var hit = RectangleF.Union(pill, new RectangleF(p.X - 12, p.Y - 12, 24, 24));
            bool hv = hit.Contains(mouse);
            buttons[id] = hit;
            // the anchor: a ring on the part, a thin leader, the label
            double pulse = .5 + .5 * Math.Sin(frames / 14.0 + label.Length);
            using (var pen = new Pen(A(Accent, hv ? .95 : .55 + .25 * pulse), 1.2f)) g.DrawEllipse(pen, p.X - 5, p.Y - 5, 10, 10);
            using (var dot = new SolidBrush(hv ? Color.White : A(Accent, .9))) g.FillEllipse(dot, p.X - 2, p.Y - 2, 4, 4);
            using (var pen = new Pen(A(Color.White, hv ? .6 : .28), .8f)) g.DrawLine(pen, p.X, p.Y, pill.X + pill.Width / 2, pill.Y + pill.Height / 2);
            using (var pp = Round(pill, 8))
            {
                using var br = new SolidBrush(hv ? A(Accent, .85) : A(Color.Black, .62)); g.FillPath(br, pp);
                using var pen = new Pen(A(Accent, hv ? 1 : .6)); g.DrawPath(pen, pp);
            }
            Spaced(g, label, f, hv ? (T.Light ? Hex("#111111") : Color.White) : Hex("#e6e7ea"), pill.X + pill.Width / 2, pill.Y + 3.6f, .12f);
        }
    }

    /// <summary>The street's own weather, moving: snow falls, rain streaks and splashes, fog slides, and the theme's
    /// light breathes; the 808 level drives the gust and the glow (SceneLife.cs).</summary>
    // KNOKKIN_NOWEATHER=1 draws the stage without the weather layer, to measure what the layer costs
    static readonly bool NoWeather = Environment.GetEnvironmentVariable("KNOKKIN_NOWEATHER") == "1";

    void DrawWeatherLayer(Graphics g)
    {
        // the caller has already clipped to HeroR, so the layer only has to fill it. A theme whose own photograph
        // shows the weather gets no moving layer: two weathers at once read as frozen drops behind falling ones.
        // WET is the exception: that picture shows a wet street with no falling rain, so light rain suits it.
        if (NoWeather || stagePic == null || HeroR.Width < 40) return;
        if (Backdrops.HasOwnWeather(T) && Backdrops.Weather(T) != "WET") return;
        SceneLife.Draw(g, HeroR, T, Backdrops.Weather(T), Level, FaceTime);
    }

    /// <summary>The living parts of the photograph: the subs breathe with the 808 and the tail lamps bloom.</summary>
    void DrawStageLife(Graphics g)
    {
        double lv = Level, t = FaceTime;
        bool live = engine.Playing || shotPath != null;
        if (!live || stageRect.Width < 8) return;
        var st = g.Save();
        g.SetClip(HeroR, CombineMode.Intersect);
        var tb = ShownBody.Trunk; bool rt = ShownBody.TrunkRight;
        float Tx(float f) => tb.X + tb.Width * (rt ? 1 - f : f);
        foreach (var (fx, fy, r) in new[] { (Tx(.55f), tb.Y + tb.Height * .62f, .031f), (Tx(.72f), tb.Y + tb.Height * .60f, .026f) })
        {
            float cx = stageRect.X + fx * stageRect.Width, cy = stageRect.Y + fy * stageRect.Height;
            float rad = (float)(r * stageRect.Width * (1 + .05 * Math.Sin(t * 6)));
            using var path = new GraphicsPath(); path.AddEllipse(cx - rad, cy - rad, rad * 2, rad * 2);
            using var pg = new PathGradientBrush(path) { CenterColor = A(T.Accent2, .05 + .17 * lv), SurroundColors = new[] { A(T.Accent2, 0) } };
            g.FillPath(pg, path);
        }
        // the tail lamps catch the beat
        float tx = stageRect.X + Tx(.95f) * stageRect.Width, ty = stageRect.Y + (tb.Y + tb.Height * .68f) * stageRect.Height;
        float tr = .05f * stageRect.Width;
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(tx - tr, ty - tr * .55f, tr * 2, tr * 1.1f);
            using var pg = new PathGradientBrush(path) { CenterColor = A(Color.FromArgb(255, 60, 40), .10 + .32 * lv), SurroundColors = new[] { A(Color.Red, 0) } };
            g.FillPath(pg, path);
        }
        g.Restore(st);
    }


    /// <summary>The line on the lid's LED screen: glowing bars per stop, chord names and the playhead.</summary>
    void DrawLed(Graphics g, RectangleF r)
    {
        var ns = line.Notes.Where(x => x > 0).Select(x => (int)x).ToArray();
        if (ns.Length == 0) return;
        int lo = ns.Min() - 1, hi = ns.Max() + 1;
        float Y(int n) => r.Bottom - 4 - (n - lo) * (r.Height - 8) / Math.Max(1, hi - lo);
        float X(double t) => r.X + 3 + (float)(t * (r.Width - 6) / line.Ticks);
        using (var pen = new Pen(Color.FromArgb(40, 255, 255, 255), .5f))
            for (int b = 1; b < loop.Bars; ++b) g.DrawLine(pen, X(b * Gen.TPB), r.Y, X(b * Gen.TPB), r.Bottom);
        var col = Mix(Accent, Color.White, .2);
        for (int t = 0; t < line.Ticks; ++t)
        {
            if (line.Notes[t] == 0) continue;
            float x0 = X(t), x1 = X(Math.Min(line.Ticks, t + line.Holds[t])) - 1, y = Y(line.Notes[t]);
            using (var gp = new Pen(A(Accent, .35), 4.5f)) g.DrawLine(gp, x0, y, Math.Max(x0 + .5f, x1), y);
            using (var pen = new Pen(col, 1.8f)) g.DrawLine(pen, x0, y, Math.Max(x0 + .5f, x1), y);
        }
        if (engine.Playing) { using var pen = new Pen(A(Color.White, .8), .8f); float px = X(engine.PlayTick); g.DrawLine(pen, px, r.Y, px, r.Bottom); }
    }

    // ------------------------------------------------------------------ the glass panel over the car, and the note row

    void DrawStrip(Graphics g)
    {
        using (var p = Round(PanelR, 10))
        {
            using var br = new LinearGradientBrush(PanelR, A(Mix(Hex("#15171b"), Ink, .4), .9), A(Mix(Hex("#0b0c0f"), Ink, .4), .95), 90f); g.FillPath(br, p);
            using var pen = new Pen(A(TextC, .14)); g.DrawPath(pen, p);
            using var hi = new Pen(A(Color.White, .06)); g.DrawLine(hi, PanelR.X + 10, PanelR.Y + 1, PanelR.Right - 10, PanelR.Y + 1);
        }
        foreach (var k in knobs) DrawKnob(g, k);
        using (var sf = F(7.5f))
        {
            DrawMini(g, sf, "tail", $"TAIL {tail:0}%", 38, 406, 1);
            DrawMini(g, sf, "volume", $"VOLUME {volume:+0.0;-0.0;0.0} dB", 112, 406, 1);
            DrawMini(g, sf, "bpm", $"BPM {bpm:0}", 596, 384, 1);
            DrawMini(g, sf, "bars", $"{loop.Bars} BARS", 648, 384, 1);
            DrawMini(g, sf, "loopaudio", loop.Audio == null ? "LOOP —" : engine.LoopAudioOn ? "LOOP ON" : "LOOP OFF", 730, 384, -1);
            int cur = Math.Min(engine.Train, engine.Sounds.Length - 1);
            DrawMini(g, sf, "soundname", $"808 · {engine.Sounds[cur].Name.ToUpperInvariant()}", 596, 402, 1);
        }
        DrawLineMap(g, MapR);
        bool hv = NewLineR.Contains(mouse);
        using (var p = Round(NewLineR, 6))
        {
            using var br = new LinearGradientBrush(NewLineR, Mix(T.Accent2, Color.White, hv ? .18 : .05), Mix(T.Accent2, Color.Black, .28), 90f); g.FillPath(br, p);
            using var pen = new Pen(A(Mix(T.Accent2, Color.White, .35), hv ? 1 : .65), 1.2f); g.DrawPath(pen, p);
        }
        buttons["newline"] = NewLineR;
        using (var f = F(9.5f, true)) Spaced(g, "KNOKK", f, InkOn(T.Accent2), NewLineR.X + NewLineR.Width / 2, NewLineR.Y + 7, .16f);
        using (var f = F(5.8f)) Spaced(g, $"PATTERN {HistoryLabel}", f, A(InkOn(T.Accent2), .78), NewLineR.X + NewLineR.Width / 2, NewLineR.Y + 22, .1f);
        // the KNOKK history: every pattern written this session, one step back or forward (Ctrl+Z / Ctrl+Y)
        Chip(g, "hist:back", UndoR, "◀ UNDO", false, historyPos > 0, 5.8f);
        Chip(g, "hist:fwd", RedoR, "REDO ▶", false, historyPos + 1 < history.Count, 5.8f);
        // the deck's PATTERN on the front, with its lock (unlocked, every KNOKK picks CREATIVE, COMPLEX or KITS)
        // arrows step the pattern, the die picks one (and KNOKKs), the lock keeps it (round 54, as the plug-in)
        var pb = new RectangleF(178, 399, 10, 15); var pr = new RectangleF(189, 399, 50, 15); var pf = new RectangleF(240, 399, 10, 15);
        var pd = new RectangleF(252, 399, 14, 15); var lk = new RectangleF(268, 399, 15, 15);
        Chip(g, "frontpat", pr, PatName(patMode), false, pr.Contains(mouse), 5.4f);
        foreach (var (id, ar, dir) in new[] { ("frontpatback", pb, -1), ("frontpatfwd", pf, 1) })
        {
            bool ah = ar.Contains(mouse);
            using (var p = Round(ar, 4)) { using var br = new SolidBrush(ah ? A(Accent, .35) : A(Color.Black, .5)); g.FillPath(br, p); using var pen = new Pen(A(Accent, ah ? .95 : .45), .8f); g.DrawPath(pen, p); }
            float cx = ar.X + ar.Width / 2, cy = ar.Y + ar.Height / 2;
            using var ap = new Pen(ah ? Color.White : Hex("#e6e7ea"), 1.1f);
            g.DrawLines(ap, new[] { new PointF(cx - dir * 1.6f, cy - 3), new PointF(cx + dir * 1.6f, cy), new PointF(cx - dir * 1.6f, cy + 3) });
            buttons[id] = ar;
        }
        bool pdh = pd.Contains(mouse);
        using (var p = Round(pd, 4)) { using var br = new SolidBrush(pdh ? A(Accent, .35) : A(Color.Black, .5)); g.FillPath(br, p); }
        DrawDie(g, RectangleF.Inflate(pd, -2, -2), pdh);
        buttons["frontpatrnd"] = pd;
        buttons["frontpatlock"] = lk;
        using (var lb = new SolidBrush(A(patLock ? Accent : Color.Black, patLock ? .18 : .35))) g.FillEllipse(lb, lk);
        using (var lp = new Pen(A(patLock ? Accent : Dim, lk.Contains(mouse) ? .95 : .5), .9f)) g.DrawEllipse(lp, lk);
        DrawPadlock(g, lk.X + 4.5f, lk.Y + 4, patLock);
        Chip(g, "editroll", new RectangleF(EditBtnR.X, EditBtnR.Y, 64, EditBtnR.Height), "EDIT ROLL", false, font: 6.6f);
        Chip(g, "neural", new RectangleF(EditBtnR.X + 68, EditBtnR.Y, EditBtnR.Width - 68, EditBtnR.Height), "KNOKK FINDER", view == View.Neural, font: 6.6f);
        DrawNoteRow(g);
        DrawScope(g, ScopeR);
        using (var f = F(6)) Spaced(g, "NOW WEARING", f, Soft(.7), 736, 432, .14f, -1);
        using (var f = F(9, true)) Spaced(g, T.Name.ToUpperInvariant(), f, TextC, 736, 442, .08f, -1);
    }

    /// <summary>The notes the line uses, low to high, each with its frequency (like a tuner's chips).</summary>
    void DrawNoteRow(Graphics g)
    {
        var ns = line.Notes.Where(x => x > 0).Select(x => (int)x).Distinct().OrderBy(x => x).Take(8).ToArray();
        float x = 24;
        double ptick = engine.Playing ? engine.PlayTick : -1;
        int playing = ptick >= 0 ? Enumerable.Range(0, line.Ticks).Where(t => line.Notes[t] > 0 && t <= ptick).Select(t => (int)line.Notes[t]).DefaultIfEmpty(0).Last() : 0;
        foreach (int n in ns)
        {
            var r = new RectangleF(x, 430, 52, 28);
            bool on = n == playing;
            using (var p = Round(r, 5))
            {
                using var br = new SolidBrush(on ? A(Accent, .25) : A(Ink, .9)); g.FillPath(br, p);
                using var pen = new Pen(on ? Accent : Edge); g.DrawPath(pen, p);
            }
            using (var f = F(9, true)) Spaced(g, Gen.NoteName(n, loop.Key), f, on ? Accent : TextC, r.X + r.Width / 2, r.Y + 3, .04f);
            double hz = 440 * Math.Pow(2, (n - 69) / 12.0);
            using (var f = F(5.8f)) Spaced(g, $"{hz:0.0} HZ", f, Soft(.7), r.X + r.Width / 2, r.Y + 17, .08f);
            x += 56;
        }
    }

    /// <summary>The line in a compact screen: chords along the top, the rail with its stops, slides, bar locks.</summary>
    void DrawLineMap(Graphics g, RectangleF r)
    {
        using (var p = Round(r, 6))
        {
            using var br = new SolidBrush(A(Mix(Ink, Color.Black, .45), .95)); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        using (var f = F(6.2f, true)) Spaced(g, Logo.Brand + " LINE", f, Accent, r.X + 8, r.Y + 5, .16f, 1);
        using (var f = F(6.2f)) Spaced(g, $"{Gen.KeyName(loop.Key).ToUpperInvariant()} · {loop.Bars} BARS", f, Soft(.8), r.Right - 8, r.Y + 5, .12f, -1);
        float x0 = r.X + 8, x1 = r.Right - 8, top = r.Y + 27, bottom = r.Bottom - 20;
        float Xt(double t) => x0 + (float)(t * (x1 - x0) / line.Ticks);
        var ns = line.Notes.Where(n => n > 0).Select(n => (int)n).ToArray();
        int lo = ns.Length > 0 ? ns.Min() - 2 : 22, hi = ns.Length > 0 ? ns.Max() + 2 : 34;
        if (hi - lo < 8) { int ex = 8 - (hi - lo); lo -= ex / 2; hi += (ex + 1) / 2; }
        float Y(int n) => bottom - (n - lo) * (bottom - top) / (hi - lo);
        using (var pen = new Pen(A(TextC, .045))) for (int n = lo; n <= hi; n += 2) g.DrawLine(pen, x0, Y(n), x1, Y(n));
        int bars = loop.Bars;
        using (var f = F(7))
            for (int b = 0; b <= bars; ++b)
            {
                float bx = x0 + b * (x1 - x0) / bars;
                using var pen = new Pen(A(TextC, .09)); g.DrawLine(pen, bx, top - 6, bx, bottom + 3);
                if (b >= bars) continue;
                // long loops: a number and a padlock only every few bars, so they never crowd
                float seg = (x1 - x0) / bars; int every = 1; while (seg * every < 26) every *= 2;
                if (b % every != 0) continue;
                bool on = locks != null && b < locks.Length && locks[b];
                using (var br = new SolidBrush(on ? Accent : Soft(.75))) g.DrawString((b + 1).ToString(), f, br, bx + 2, r.Bottom - 15);
                if (every == 1) { DrawPadlock(g, bx + 13, r.Bottom - 14, on); buttons["lock" + b] = new RectangleF(bx, r.Bottom - 17, 24, 15); }
            }
        if (blank)
            using (var f = F(7.5f)) Spaced(g, "EMPTY · CAPTURE A LOOP OR PRESS KNOKK", f, Soft(.6), (x0 + x1) / 2, (top + bottom) / 2 - 5, .12f);
        else using (var f = F(7, true))
            for (int h = 0; h < loop.Chords.Length; ++h)
            {
                if (h > 0 && loop.Chords[h].Same(loop.Chords[h - 1])) continue;
                float cx = Xt(h * Gen.BEAT + (h > 0 ? loop.Chords[h].At : 0));
                if (cx > x1 - 10) continue;
                using var tb = new SolidBrush(TextC); g.DrawString(Gen.Label(loop.Chords[h], loop.Key), f, tb, cx + 1, r.Y + 14);
            }
        var stops = new List<(int t, int n, bool slide, int hold)>();
        for (int t = 0; t < line.Ticks; ++t) if (line.Notes[t] != 0) stops.Add((t, line.Notes[t], (line.Flags[t] & 1) != 0, line.Holds[t]));
        using var rail = new GraphicsPath(); using var tunnels = new GraphicsPath();
        float s16 = 6 * (x1 - x0) / line.Ticks;
        for (int i = 0; i < stops.Count; ++i)
        {
            var e = stops[i]; float ys = Y(e.n), xs = Xt(e.t), xe = Xt(Math.Min(line.Ticks, e.t + e.hold));
            bool nextSlide = i + 1 < stops.Count && stops[i + 1].slide;
            float endX = nextSlide ? Xt(stops[i + 1].t) - s16 : xe;
            rail.StartFigure(); rail.AddLine(xs, ys, Math.Max(xs + .1f, endX - 1), ys);
            if (i > 0 && e.slide) { var pv = stops[i - 1]; tunnels.StartFigure(); tunnels.AddLine(Math.Max(Xt(pv.t), xs - s16), Y(pv.n), xs, ys); }
        }
        for (int k = 3; k >= 1; --k) { using var glow = new Pen(A(Accent, .10), 2 + k * 2) { StartCap = LineCap.Round, EndCap = LineCap.Round }; g.DrawPath(glow, rail); }
        using (var pen = new Pen(A(Accent, .8), 1.5f) { DashStyle = DashStyle.Dot }) g.DrawPath(pen, tunnels);
        using (var pen = new Pen(Mix(Accent, Color.White, .25), 2.4f) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawPath(pen, rail);
        if (engine.Playing)
        {
            float px = Xt(engine.PlayTick);
            using var pen = new Pen(A(TextC, .6)); g.DrawLine(pen, px, top - 6, px, bottom + 3);
        }
    }

    /// <summary>The loaded sound's first 120 ms, like a scope.</summary>
    void DrawScope(Graphics g, RectangleF r)
    {
        using (var p = Round(r, 5))
        {
            using var br = new SolidBrush(A(Mix(Ink, Color.Black, .4), .95)); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        var s = engine.Sounds[Math.Clamp(engine.Train, 0, engine.Sounds.Length - 1)];
        double hz = 440 * Math.Pow(2, (s.Root - 69) / 12);
        using (var f = F(5.6f)) Spaced(g, $"808 SCOPE · {hz:0.0} HZ", f, Soft(.75), r.Right - 5, r.Y + 3, .1f, -1);
        int n = Math.Min(s.Data.Length, (int)(Engine.SampleRate * .12));
        if (n < 8) return;
        var pts = new PointF[120];
        float mid = r.Y + r.Height / 2 + 3, amp = r.Height * .34f;
        double pulse = .75 + .25 * Level;
        for (int i = 0; i < pts.Length; ++i)
        {
            int idx = i * (n - 1) / (pts.Length - 1);
            pts[i] = new PointF(r.X + 5 + i * (r.Width - 10) / (pts.Length - 1), mid - (float)(s.Data[idx] * amp * pulse));
        }
        using (var gp = new Pen(A(Accent, .22), 3.5f)) g.DrawLines(gp, pts);
        using (var pen = new Pen(Accent, 1.1f)) g.DrawLines(pen, pts);
    }

    // ------------------------------------------------------------------ the car behind the other pages, and car pictures for the theme cards

    Bitmap backdrop; string backdropKey;

    /// <summary>The car, dimmed, behind the designer, themes and pickers (like a photo behind frosted glass).</summary>
    bool DrawCarBackdrop(Graphics g)
    {
        var r = new RectangleF(7, 61, 746, 402);
        int w = Math.Clamp((int)(r.Width * scale * .6f), 240, 900), h = Math.Clamp((int)(r.Height * scale * .6f), 160, 520);
        string key = $"{T.Accent.ToArgb()}|{paintShift}|{w}x{h}";
        if (backdropKey != key)
        {
            try { var made = Stage.Backdrop(T.Accent, paintShift, w, h); backdrop?.Dispose(); backdrop = (Bitmap)made.Clone(); backdropKey = key; }
            catch { return false; }
        }
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        float iw = r.Height * backdrop.Width / backdrop.Height;
        var st = g.Save(); g.SetClip(r, CombineMode.Intersect);
        using (var dark = new SolidBrush(A(Bg, .92))) g.FillRectangle(dark, r);
        g.DrawImage(backdrop, r.X + (r.Width - iw) / 2, r.Y, iw, r.Height);
        g.Restore(st);
        using var dim = new SolidBrush(A(Bg, .78)); g.FillRectangle(dim, r);
        return true;
    }

    readonly Dictionary<string, Bitmap> thumbs = new();
    readonly HashSet<string> thumbsPending = new();

    /// <summary>A theme card's picture: that theme's car parked on that theme's own street, made in the
    /// background (the card shows the theme's colours until it's ready).</summary>
    Bitmap ThumbFor(Theme th, float w, float h)
    {
        int pw = Math.Max(40, (int)(w * scale)), ph = Math.Max(20, (int)(h * scale));
        string key = $"{th.Name}|{pw}x{ph}|{th.Accent.ToArgb()}";
        if (thumbs.TryGetValue(key, out var bmp)) return bmp;
        if (!thumbsPending.Add(key)) return null;
        Task.Run(() =>
        {
            Bitmap made = null;
            try
            {
                var body = Stage.PickFor(th.Name, th.Accent);
                var (cast, amount) = Streets.Cast(th);
                int sw = pw * 2, sh = Math.Max(ph * 2, (int)(sw / 2.48f));
                var street = (Bitmap)(Backdrops.For(th, sw, sh) ?? Streets.Render(th, sw, sh, Scenes.Hash($"{th.Name}|thumb") | 1u)).Clone();
                int ch = (int)(sh * .92f), cw = (int)(ch * 1568f / 672f);
                using var car = (Bitmap)Stage.CarCut(body, th.Accent, 0, cw, ch, cast, amount).Clone();
                made = new Bitmap(pw, ph);
                using var g = Graphics.FromImage(made);
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                // the street fills the card; the car sits in its middle, a little zoomed toward its trunk
                float k = Math.Max(pw / (float)sw, ph / (float)sh);
                g.DrawImage(street, (pw - sw * k) / 2, (ph - sh * k) / 2, sw * k, sh * k);
                float kc = ph * 1.04f / ch;
                g.DrawImage(car, (pw - cw * kc) / 2, ph - ch * kc * .98f, cw * kc, ch * kc);
                street.Dispose();
            }
            catch { made?.Dispose(); made = null; }
            try { BeginInvoke(() => { thumbsPending.Remove(key); if (made != null) { thumbs[key] = made; Invalidate(); } }); } catch { }
        });
        return null;
    }
}
