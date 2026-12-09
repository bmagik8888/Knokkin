using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The deck's centrepiece: an 808 played out of a car's trunk. An original drawing, all from shapes: a lifted
/// classic sedan seen from the rear three-quarters, sitting on big rims, trunk popped with two subwoofers and a
/// neon-lit lid. The subs push with the 808's level, the car rocks a little, the tail lights and neon pulse, and
/// the rims spin while it plays. Body styles use the street names of the cars this look comes from (box, bubble,
/// donk, glasshouse, slab); rim sizes run 22 to 30 inches.
/// </summary>
public static class TrunkCar
{
    /// <summary>A body style: roof height and C-pillar slant, roundness, hood length, bumper depth and rim design.</summary>
    public sealed record Style(string Name, string About, float Round, float Roof, float CSlant, float Front, float Bumper, int Rim);

    // Rim: 0 six straight spokes, 1 five twisted spokes, 2 five-spoke dish, 3 ten-spoke mesh, 4 wire "elbows" that poke out
    public static readonly Style[] Styles =
    {
        new("BOX",        "square-body full-size, late 70s to 80s lines", 2f, 22, 8, 0, 9, 0),
        new("BUBBLE",     "rounded 90s full-size, soft curves",           10f, 26, 24, 2, 8, 1),
        new("DONK",       "early 70s full-size, long hood, big chrome",   4f, 24, 16, -14, 11, 2),
        new("GLASSHOUSE", "mid 70s, tall roof and big windows",           4f, 15, 6, -8, 10, 3),
        new("SLAB",       "candy paint, pop trunk, poking elbow rims",    3f, 23, 14, -6, 9, 4),
        new("VIC",        "late 90s full-size sedan: round body, big rear glass, full-width tail lamp", 10f, 24, 22, 0, 8, 1),
    };
    public static readonly int[] RimSizes = { 22, 24, 26, 28, 30 };

    // the view: rear three-quarters. XC is the near rear corner, XR the far rear corner. The side recedes to the
    // left toward a vanishing point; heights are true at the corner ("corner units") and shrink with distance.
    const float XC = 196, XR = 352, H = 80, K = 420;
    static float Fs(float x) => (x + K) / (XC + K);
    static PointF P(float x, float yc) => new(x, H + (yc - H) * Fs(x));
    static PointF R(float x, float yc) { float f = 1 - (x - XC) * 0.0004f; return new PointF(x, H + (yc - H) * f); }

    static Color Mix(Color a, Color b, double t) => Color.FromArgb(
        (int)(a.A + (b.A - a.A) * t), (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
    static Color A(Color c, double a) => Color.FromArgb((int)Math.Clamp(a * 255, 0, 255), c);

    /// <summary>Draw the car into box (designed at 376 x 180). level 0..1 is the 808's loudness now, time in seconds.</summary>
    public static void Draw(Graphics g, RectangleF box, Theme t, Style st, int rimInches, double level, double time, bool playing, bool hover)
    {
        var save = g.Save();
        const float DW = 376, DH = 180;
        float sc = Math.Min(box.Width / DW, box.Height / DH);
        g.TranslateTransform(box.X + (box.Width - DW * sc) / 2 + 16 * sc, box.Y + (box.Height - DH * sc) / 2 + 2 * sc);
        g.ScaleTransform(sc, sc);
        g.SmoothingMode = SmoothingMode.AntiAlias;

        double lv = Math.Clamp(level, 0, 1);
        float shake = (float)(lv * 1.4 * Math.Sin(time * 47));
        float spin = playing ? (float)(time * 140 % 360) : 0;

        // candy paint from the theme's accent: deep at the rocker, bright on the shoulder
        var paint = t.Accent;
        if (t.Light) paint = Mix(paint, Color.Black, .15);
        var paintHi = Mix(paint, Color.White, .38);
        var paintLo = Mix(paint, Color.Black, .58);
        var chromeHi = Color.FromArgb(245, 247, 252); var chromeMid = Color.FromArgb(150, 156, 168); var chromeLo = Color.FromArgb(52, 55, 64);

        float Rw = 26 + rimInches * 0.52f;             // tyre radius at the corner: 28s give about 40.5
        float wheelCy = 172 - Rw;
        float lift = (Rw - 40.6f) * 0.7f;              // bigger rims raise the whole body
        float belt = 50 - lift, bottom = 120 - lift, roof = st.Roof - lift;
        float xf = st.Front, rnd = st.Round;

        // the floor: a show-light pool and the car's shadow
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(-30, 128, 420, 60);
            using var pg = new PathGradientBrush(path) { CenterColor = A(t.Accent, .14 + .30 * lv), SurroundColors = new[] { A(t.Accent, 0) } };
            g.FillPath(pg, path);
        }
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(-10, 150, 380, 28);
            using var pg = new PathGradientBrush(path) { CenterColor = A(Color.Black, .85), SurroundColors = new[] { A(Color.Black, 0) } };
            g.FillPath(pg, path);
        }

        g.TranslateTransform(0, shake);

        // far rear tyre, seen from behind under the tail
        var farTop = R(XR - 14, wheelCy - Rw); var farBot = R(XR - 14, wheelCy + Rw);
        TyreBand(g, new RectangleF(XR - 28, farTop.Y, 26, farBot.Y - farTop.Y));

        // undercarriage: frame rails, axle, differential, lift links, exhaust tips
        using (var br = new SolidBrush(Color.FromArgb(20, 21, 25)))
        {
            g.FillPolygon(br, new[] { R(XC + 4, bottom - 4), R(XR - 2, bottom - 4), R(XR - 10, bottom + 14), R(XC + 12, bottom + 14) });
            g.FillPolygon(br, new[] { P(XC - 4, bottom - 2), P(xf + 14, bottom - 2), P(xf + 14, bottom + 8), P(XC - 4, bottom + 10) });
        }
        var nearC = P(XC - 32, wheelCy);
        var axleY = R((XC + XR) / 2, wheelCy).Y;
        using (var pen = new Pen(Color.FromArgb(46, 48, 56), 4)) g.DrawLine(pen, nearC.X + 14, nearC.Y, XR - 16, axleY);
        using (var br = new SolidBrush(Color.FromArgb(38, 40, 47))) g.FillEllipse(br, (XC + XR) / 2 - 9, axleY - 8, 18, 15);
        using (var pen = new Pen(Color.FromArgb(70, 74, 84), 2)) { g.DrawLine(pen, XC + 22, bottom + 6, XC + 30, wheelCy - 12); g.DrawLine(pen, XR - 30, bottom + 6, XR - 36, wheelCy - 12); }
        foreach (float ex in new[] { XC + 28, XR - 26 })
        {
            using var eb = new LinearGradientBrush(new RectangleF(ex - 6, bottom + 2, 12, 8), chromeHi, chromeLo, 90f);
            g.FillEllipse(eb, ex - 6, bottom + 2, 12, 8);
            using var hole = new SolidBrush(Color.FromArgb(10, 10, 12)); g.FillEllipse(hole, ex - 3.5f, bottom + 4, 7, 4.5f);
        }

        // ---- body side, receding to the left
        var side = new GraphicsPath();
        side.AddPolygon(new[]
        {
            P(XC, belt), P(xf + rnd + 6, belt + 1), P(xf, belt + 6 + rnd * .6f), P(xf - 1, bottom - 8 - rnd * .3f), P(xf + rnd + 6, bottom), P(XC, bottom)
        });
        var topY = P(xf, belt).Y - 2;
        using (var br = new LinearGradientBrush(new RectangleF(xf - 2, topY, XC - xf + 4, bottom - topY + 4), paintHi, paintLo, 90f))
        {
            br.InterpolationColors = new ColorBlend { Colors = new[] { paintHi, paint, Mix(paint, Color.Black, .22), paintLo }, Positions = new[] { 0f, .2f, .62f, 1f } };
            g.FillPath(br, side);
        }
        // shoulder highlight (the long wet reflection of candy paint) and the body crease
        using (var pen = new Pen(A(Color.White, .5), 1.5f)) g.DrawLine(pen, P(XC - 2, belt + 3), P(xf + 8, belt + 4));
        using (var pen = new Pen(A(Color.White, .12), 6)) g.DrawLine(pen, P(XC - 4, belt + 9), P(xf + 10, belt + 9));
        using (var pen = new Pen(A(Color.Black, .35), 1)) g.DrawLine(pen, P(XC - 1, belt + 26), P(xf + 4, belt + 26));
        using (var pen = new Pen(A(Color.White, .14), 1)) g.DrawLine(pen, P(XC - 1, belt + 25), P(xf + 4, belt + 25));
        // chrome rocker trim
        using (var pen = new Pen(chromeMid, 2.4f)) g.DrawLine(pen, P(XC - 1, bottom - 7), P(xf + 5, bottom - 7));
        using (var pen = new Pen(A(Color.White, .65), .8f)) g.DrawLine(pen, P(XC - 1, bottom - 8), P(xf + 5, bottom - 8));
        // doors: cut lines and chrome handles
        float cb = XC - 44, ct = cb - st.CSlant, at = 76, ab = 50;
        using (var pen = new Pen(A(Color.Black, .5), .9f))
        {
            g.DrawLine(pen, P(cb + 2, belt + 1), P(cb + 2, bottom - 10));
            g.DrawLine(pen, P(112, belt + 1), P(112, bottom - 9));
            g.DrawLine(pen, P(ab + 4, belt + 1), P(ab + 4, bottom - 9));
        }
        foreach (float hx in new[] { cb - 12, 102f })
        {
            var hp = P(hx, belt + 10);
            using var hb = new LinearGradientBrush(new RectangleF(hp.X, hp.Y, 8, 2.6f), chromeHi, chromeLo, 90f);
            g.FillRectangle(hb, hp.X, hp.Y, 8 * Fs(hx), 2.4f);
        }
        // gas door, side marker, front bumper corner, a chrome badge on the quarter
        var gd = P(XC - 18, belt + 12); using (var gp = new Pen(A(Color.Black, .45), .8f)) g.DrawRectangle(gp, gd.X, gd.Y, 7, 6);
        var mk = P(xf + 10, belt + 14);
        using (var mb = new SolidBrush(Color.FromArgb(255, 170, 40))) g.FillRectangle(mb, mk.X, mk.Y, 5, 2.6f);
        var rmk = P(XC - 6, belt + 14);
        using (var mb = new SolidBrush(Color.FromArgb(220, 30, 30))) g.FillRectangle(mb, rmk.X, rmk.Y, 4, 2.6f);
        using (var fb = new LinearGradientBrush(new RectangleF(xf - 4, P(xf, bottom - 12).Y, 16, 14), chromeHi, chromeLo, 90f))
            g.FillPolygon(fb, new[] { P(xf + 14, bottom - st.Bumper - 1), P(xf - 3, bottom - st.Bumper), P(xf - 3, bottom - 1), P(xf + 14, bottom) });
        var badge = P(XC - 30, belt + 18);
        using (var bf = new Font("Segoe UI", 4.5f, FontStyle.Bold | FontStyle.Italic, GraphicsUnit.Pixel)) using (var bb = new SolidBrush(A(chromeHi, .85))) g.DrawString(st.Name.ToLowerInvariant(), bf, bb, badge);

        // ---- greenhouse: windows with reflections, pillars, mirror
        var house = new[] { P(cb, belt), P(ct, roof), P(at, roof + 1.5f), P(ab, belt) };
        using (var br = new LinearGradientBrush(new RectangleF(ab, P(at, roof).Y - 1, cb - ab, belt - roof + 6), paintHi, paint, 90f)) g.FillPolygon(br, house);
        // the sloping rear window behind the C-pillar, running down to the trunk deck (a sedan, not a wagon)
        var rwTop = R(XC + 14, roof + 2); var rwDeck = R(XC + 24, belt + 1);
        using (var br = new LinearGradientBrush(new RectangleF(ct, roof - 2, XC + 26 - ct, belt - roof + 6), Color.FromArgb(56, 64, 78), Color.FromArgb(10, 12, 16), 60f))
            g.FillPolygon(br, new[] { P(ct + 1, roof + 1), rwTop, rwDeck, P(cb + 1, belt) });
        using (var pen = new Pen(paintHi, 2.2f)) g.DrawLine(pen, P(ct, roof), rwTop);
        using (var pen = new Pen(paint, 3.6f)) g.DrawLine(pen, P(cb, belt), P(ct, roof));
        // the trunk deck between the window and the lid's hinge
        using (var br = new SolidBrush(paintHi)) g.FillPolygon(br, new[] { P(cb, belt), rwDeck, R(XC + 6, belt + 1), P(XC, belt) });
        float wi = st.Name == "GLASSHOUSE" ? 2.2f : 4f;
        var glass = new[] { P(cb - wi - 3, belt - 2), P(ct - 2, roof + wi), P(at + 3, roof + wi + 1), P(ab + 6, belt - 2) };
        using (var br = new LinearGradientBrush(new RectangleF(ab, P(at, roof).Y, cb - ab, belt - roof), Color.FromArgb(78, 90, 108), Color.FromArgb(10, 12, 18), 75f))
            g.FillPolygon(br, glass);
        using (var clip = new GraphicsPath())
        {
            clip.AddPolygon(glass);
            var gs = g.Save(); g.SetClip(clip, CombineMode.Intersect);
            using var refl = new SolidBrush(A(Color.White, .11));
            g.FillPolygon(refl, new[] { new PointF(100, 0), new PointF(128, 0), new PointF(98, 80), new PointF(70, 80) });
            using var refl2 = new SolidBrush(A(Color.White, .05));
            g.FillPolygon(refl2, new[] { new PointF(136, 0), new PointF(144, 0), new PointF(114, 80), new PointF(106, 80) });
            // the headrests inside
            using var hr = new SolidBrush(A(Color.Black, .45));
            var h1 = P(cb - 20, belt - 10); var h2 = P(96, belt - 10);
            g.FillEllipse(hr, h1.X, h1.Y, 8, 7); g.FillEllipse(hr, h2.X, h2.Y, 7, 6.5f);
            g.Restore(gs);
        }
        var bTop = P(112, roof + wi); var bBot = P(112, belt - 2);
        bool glassHouse = st.Name == "GLASSHOUSE";
        using (var pen = new Pen(glassHouse ? chromeMid : Mix(paint, Color.Black, .35), glassHouse ? 1.4f : 3.2f)) g.DrawLine(pen, bTop, bBot);
        using (var pen = new Pen(chromeMid, 1)) g.DrawPolygon(pen, glass);
        var mir = P(ab + 2, belt - 3);
        using (var mb = new LinearGradientBrush(new RectangleF(mir.X - 7, mir.Y - 3, 8, 6), paintHi, paintLo, 90f)) g.FillEllipse(mb, mir.X - 7, mir.Y - 3, 8, 6);
        // the hood's top edge and a hint of windshield
        using (var pen = new Pen(A(Color.White, .25), 1)) g.DrawLine(pen, P(ab - 2, belt + .5f), P(xf + 8, belt + 1.5f));

        // ---- the rear face
        var rear = new GraphicsPath();
        rear.AddPolygon(new[] { R(XC, belt), R(XR, belt), R(XR + 2, bottom), R(XC, bottom) });
        using (var br = new LinearGradientBrush(new RectangleF(XC - 2, belt - 2, XR - XC + 8, bottom - belt + 4), paint, paintLo, 90f))
        {
            br.InterpolationColors = new ColorBlend { Colors = new[] { paintHi, paint, paintLo }, Positions = new[] { 0f, .3f, 1f } };
            g.FillPath(br, rear);
        }
        using (var pen = new Pen(A(Color.White, .35), 1.2f)) g.DrawLine(pen, XC + .5f, belt + 2, XC + .5f, bottom - 3);

        // trunk opening and its speaker box
        float oT = belt + 4, oB = belt + 44 - (st.Name == "BUBBLE" ? 2 : 0);
        var open = new[] { R(XC + 7, oT), R(XR - 7, oT), R(XR - 7, oB), R(XC + 7, oB) };
        using (var br = new SolidBrush(Color.FromArgb(14, 14, 17))) g.FillPolygon(br, open);
        using (var br = new LinearGradientBrush(new RectangleF(XC + 7, oT, XR - XC - 14, oB - oT), Color.FromArgb(46, 47, 54), Color.FromArgb(22, 23, 27), 90f))
            g.FillRectangle(br, XC + 10, oT + 3, XR - XC - 20, oB - oT - 5);
        using (var pen = new Pen(A(Color.White, .025)))
            for (float yy = oT + 5; yy < oB - 2; yy += 2.2f) g.DrawLine(pen, XC + 11, yy, XR - 11, yy);
        using (var tl = new SolidBrush(A(t.Accent, .07 + .25 * lv))) g.FillRectangle(tl, XC + 10, oT + 3, XR - XC - 20, oB - oT - 5);
        float subR = (oB - oT) / 2 - 2.5f, subY = (oT + oB) / 2, mid = (XC + XR) / 2;
        Sub(g, XC + 12 + subR + 2, subY, subR, lv, time, t);
        Sub(g, XR - 12 - subR - 2, subY, subR, lv, time + .013, t);
        foreach (float ty in new[] { subY - subR * .55f, subY + subR * .55f })
        {
            using var tb = new LinearGradientBrush(new RectangleF(mid - 5, ty - 4, 10, 8), chromeHi, chromeLo, 45f);
            g.FillEllipse(tb, mid - 5, ty - 4, 10, 8);
            using var td = new SolidBrush(Color.FromArgb(30, 30, 36)); g.FillEllipse(td, mid - 2.5f, ty - 2, 5, 4);
        }
        using (var pen = new Pen(A(Color.Black, .7), 1.2f)) g.DrawPolygon(pen, open);

        // tail panel: lights, plate, trim
        float tpT = oB + 1, tpB = bottom - st.Bumper + 2;
        double tailGlow = playing ? .55 + .45 * lv : .45;
        foreach (var (x0, x1) in new[] { (XC + 4, XC + 46), (XR - 46, XR - 2) })
        {
            var r = RectangleF.FromLTRB(x0, tpT + 1, x1, tpB - 1);
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(r.X - 14, r.Y - 12, r.Width + 28, r.Height + 24);
                using var pg = new PathGradientBrush(path) { CenterColor = A(Color.FromArgb(255, 40, 30), .35 * tailGlow), SurroundColors = new[] { A(Color.Red, 0) } };
                g.FillPath(pg, path);
            }
            using (var br = new LinearGradientBrush(r, Color.FromArgb(255, (int)(70 + 120 * tailGlow), 60), Color.FromArgb(120, 0, 8), 90f)) g.FillRectangle(br, r);
            using (var pen = new Pen(A(Color.Black, .35), .7f)) for (float lx = r.X + 6; lx < r.Right; lx += 6) g.DrawLine(pen, lx, r.Y, lx, r.Bottom);
            using (var pen = new Pen(chromeMid, 1)) g.DrawRectangle(pen, r.X, r.Y, r.Width, r.Height);
        }
        var plate = RectangleF.FromLTRB(mid - 15, tpT + 2, mid + 15, tpB - 1);
        using (var pb = new SolidBrush(Color.FromArgb(232, 232, 226))) g.FillRectangle(pb, plate);
        using (var pen = new Pen(chromeMid, 1)) g.DrawRectangle(pen, plate.X, plate.Y, plate.Width, plate.Height);
        using (var pf = new Font("Segoe UI", Math.Max(5, plate.Height * .62f), FontStyle.Bold, GraphicsUnit.Pixel))
        using (var tb = new SolidBrush(Color.FromArgb(30, 40, 90)))
        using (var fmt = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
            g.DrawString("8FA", pf, tb, plate, fmt);
        using (var pen = new Pen(chromeMid, 1)) g.DrawLine(pen, XC + 4, tpT, XR - 2, tpT);

        // chrome bumper across the back, wrapping onto the side
        var bump = RectangleF.FromLTRB(XC - 3, bottom - st.Bumper + 1, XR + 5, bottom + 1);
        using (var path = Rounded(bump, 3))
        using (var br = new LinearGradientBrush(bump, chromeHi, chromeLo, 90f))
        {
            br.InterpolationColors = new ColorBlend { Colors = new[] { chromeHi, Color.FromArgb(205, 210, 220), chromeMid, chromeLo, chromeMid }, Positions = new[] { 0f, .25f, .5f, .8f, 1f } };
            g.FillPath(br, path);
        }
        using (var br = new LinearGradientBrush(new RectangleF(XC - 26, P(XC - 24, bottom - st.Bumper).Y, 26, st.Bumper + 2), chromeHi, chromeLo, 90f))
            g.FillPolygon(br, new[] { P(XC, bottom - st.Bumper + 1), P(XC - 24, bottom - st.Bumper + 2), P(XC - 24, bottom), P(XC, bottom + 1) });

        // ---- the popped lid: its underside faces us, with neon and two 6x9s
        float lidBot = belt + 2, lidTop = belt - 46;
        var lid = new[] { new PointF(XC + 16, lidBot), new PointF(XR - 16, lidBot), new PointF(XR - 6, lidTop), new PointF(XC + 6, lidTop) };
        using (var br = new LinearGradientBrush(new RectangleF(XC, lidTop, XR - XC, lidBot - lidTop), paintHi, paint, 90f)) g.FillPolygon(br, lid);
        var liner = new[] { new PointF(XC + 20, lidBot - 2), new PointF(XR - 20, lidBot - 2), new PointF(XR - 10, lidTop + 4), new PointF(XC + 10, lidTop + 4) };
        using (var br = new LinearGradientBrush(new RectangleF(XC + 4, lidTop, XR - XC - 8, lidBot - lidTop), Color.FromArgb(34, 35, 41), Color.FromArgb(18, 19, 23), 90f)) g.FillPolygon(br, liner);
        double neon = playing ? .55 + .45 * lv : .5;
        for (int k = 3; k >= 1; --k) { using var np = new Pen(A(t.Accent2, .12 * neon), 2 + k * 2.4f) { LineJoin = LineJoin.Round }; g.DrawPolygon(np, liner); }
        using (var np = new Pen(Mix(t.Accent2, Color.White, .35 * neon), 1.4f) { LineJoin = LineJoin.Round }) g.DrawPolygon(np, liner);
        float lm = (lidTop + lidBot) / 2;
        foreach (float sx in new[] { XC + 38, XR - 38 })
        {
            using var ob = new LinearGradientBrush(new RectangleF(sx - 15, lm - 10, 30, 20), chromeHi, chromeLo, 60f);
            g.FillEllipse(ob, sx - 15, lm - 10, 30, 20);
            using var oc = new LinearGradientBrush(new RectangleF(sx - 12, lm - 8, 24, 16), Color.FromArgb(60, 62, 70), Color.FromArgb(10, 10, 12), 60f);
            g.FillEllipse(oc, sx - 12, lm - 8, 24, 16);
            using var od = new SolidBrush(Color.FromArgb(70, 72, 80)); g.FillEllipse(od, sx - 3.5f, lm - 2.5f, 7, 5);
        }
        using (var nf = new Font("Segoe UI", 15, FontStyle.Bold, GraphicsUnit.Pixel))
        using (var fmt = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
        {
            var nr = new RectangleF(mid - 26, lm - 11, 52, 22);
            for (int k = 3; k >= 1; --k) using (var gb = new SolidBrush(A(t.Accent, .18 * neon))) g.DrawString("8FA", nf, gb, new RectangleF(nr.X + k * .4f, nr.Y + k * .4f, nr.Width, nr.Height), fmt);
            using var tb = new SolidBrush(Mix(t.Accent, Color.White, .45 * neon));
            g.DrawString("8FA", nf, tb, nr, fmt);
        }
        using (var pen = new Pen(chromeMid, 1.4f)) { g.DrawLine(pen, XC + 11, oT + 4, XC + 14, lidTop + 14); g.DrawLine(pen, XR - 11, oT + 4, XR - 14, lidTop + 14); }

        // ---- wheels: wells, the far front, then the near rear
        foreach (var (wx, near) in new[] { (40f, false), (XC - 32, true) })
        {
            float f = Fs(wx);
            var c = P(wx, wheelCy);
            float ry = Rw * f, rx = ry * .58f;
            var well = new RectangleF(c.X - rx - 5, c.Y - ry - 6, (rx + 5) * 2, (ry + 6) * 2);
            var gs = g.Save();
            g.SetClip(side, CombineMode.Intersect);
            using (var wb = new SolidBrush(Color.FromArgb(10, 10, 12))) g.FillEllipse(wb, well);
            using (var pen = new Pen(chromeMid, 1.2f)) g.DrawArc(pen, well, 180, 180);
            g.Restore(gs);
            Wheel(g, c, rx, ry, rimInches, st.Rim, paint, spin * (near ? 1 : 1.05f), near ? 15 : 10);
        }
        g.Restore(save);
    }

    static GraphicsPath Rounded(RectangleF r, float rad)
    {
        var p = new GraphicsPath(); float d = rad * 2;
        p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90); p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure(); return p;
    }

    static void TyreBand(Graphics g, RectangleF r)
    {
        using (var path = Rounded(r, 9))
        using (var br = new LinearGradientBrush(r, Color.FromArgb(40, 41, 46), Color.FromArgb(8, 8, 10), 0f))
        {
            br.InterpolationColors = new ColorBlend { Colors = new[] { Color.FromArgb(14, 14, 16), Color.FromArgb(44, 45, 50), Color.FromArgb(12, 12, 14) }, Positions = new[] { 0f, .45f, 1f } };
            g.FillPath(br, path);
        }
        using var pen = new Pen(Color.FromArgb(60, 255, 255, 255), .6f);
        for (float y = r.Y + 6; y < r.Bottom - 6; y += 5) g.DrawLine(pen, r.X + 4, y, r.Right - 4, y);
    }

    /// <summary>One subwoofer: frame, rubber surround, cone and dust cap; it pushes out and blurs with the level.</summary>
    internal static void Sub(Graphics g, float cx, float cy, float r, double lv, double time, Theme t)
    {
        double push = lv * (.6 + .4 * Math.Sin(time * 2 * Math.PI * 46));   // ~46 Hz flutter on top of the hit
        float e = (float)(push * .09);
        using (var fb = new LinearGradientBrush(new RectangleF(cx - r, cy - r, 2 * r, 2 * r), Color.FromArgb(120, 124, 134), Color.FromArgb(20, 21, 25), 45f)) g.FillEllipse(fb, cx - r, cy - r, 2 * r, 2 * r);
        using (var pen = new Pen(Color.FromArgb(8, 8, 10), .8f)) g.DrawEllipse(pen, cx - r, cy - r, 2 * r, 2 * r);
        for (int k = 0; k < 8; ++k)
        {
            double a = k * Math.PI / 4;
            using var bolt = new SolidBrush(Color.FromArgb(170, 175, 185));
            g.FillEllipse(bolt, cx + (float)Math.Cos(a) * r * .9f - .9f, cy + (float)Math.Sin(a) * r * .9f - .9f, 1.8f, 1.8f);
        }
        float rs = r * (.82f + e);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(cx - rs, cy - rs, 2 * rs, 2 * rs);
            using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(cx - rs * .3f, cy - rs * .35f), CenterColor = Color.FromArgb(70, 72, 80), SurroundColors = new[] { Color.FromArgb(16, 16, 19) } };
            g.FillPath(pg, path);
        }
        float rc = r * (.62f + e * 1.2f);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(cx - rc, cy - rc, 2 * rc, 2 * rc);
            using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(cx + rc * .25f, cy + rc * .25f), CenterColor = Color.FromArgb(54, 56, 64), SurroundColors = new[] { Color.FromArgb(14, 14, 17) } };
            g.FillPath(pg, path);
        }
        // the cone's accent ring (a coloured surround stitch like a show sub)
        using (var pen = new Pen(A(t.Accent, .55 + .4 * lv), 1.1f)) g.DrawEllipse(pen, cx - rc, cy - rc, 2 * rc, 2 * rc);
        float rd = r * (.24f + e * .9f);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(cx - rd, cy - rd, 2 * rd, 2 * rd);
            using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(cx - rd * .4f, cy - rd * .45f), CenterColor = Color.FromArgb(150, 154, 166), SurroundColors = new[] { Color.FromArgb(26, 27, 32) } };
            g.FillPath(pg, path);
        }
        if (lv > .05)
        {
            using var blur = new Pen(A(Color.White, .10 * lv), 1.4f);
            g.DrawEllipse(blur, cx - rc - 2, cy - rc - 2, 2 * rc + 4, 2 * rc + 4);
        }
    }

    /// <summary>A tyre on a big chrome rim, drawn in a circle then squeezed into the side's perspective.</summary>
    static void Wheel(Graphics g, PointF c, float rx, float ry, int inches, int rim, Color lipColor, float spin, float tread)
    {
        var st = g.Save();
        // tread: the tyre's width toward the back of the car
        using (var br = new LinearGradientBrush(new RectangleF(c.X, c.Y - ry, tread + rx, 2 * ry), Color.FromArgb(34, 35, 40), Color.FromArgb(6, 6, 8), 0f))
            g.FillPolygon(br, new[] { new PointF(c.X, c.Y - ry), new PointF(c.X + tread, c.Y - ry * .97f), new PointF(c.X + tread, c.Y + ry * .97f), new PointF(c.X, c.Y + ry) });
        using (var br = new SolidBrush(Color.FromArgb(14, 14, 16))) g.FillEllipse(br, c.X + tread - rx * .95f, c.Y - ry * .97f, rx * 1.9f, ry * 1.94f);
        g.TranslateTransform(c.X, c.Y);
        g.ScaleTransform(rx / ry, 1);
        float R = ry, rr = R * inches / (inches + 6f);
        // sidewall
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(-R, -R, 2 * R, 2 * R);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(48, 49, 55), SurroundColors = new[] { Color.FromArgb(12, 12, 14) }, FocusScales = new PointF(.8f, .8f) };
            g.FillPath(pg, path);
        }
        // the lip: candy-coloured with chrome edges
        using (var lb = new LinearGradientBrush(new RectangleF(-rr, -rr, 2 * rr, 2 * rr), Mix(lipColor, Color.White, .45), Mix(lipColor, Color.Black, .4), 60f)) g.FillEllipse(lb, -rr, -rr, 2 * rr, 2 * rr);
        using (var pen = new Pen(Color.FromArgb(235, 238, 245), R * .045f)) g.DrawEllipse(pen, -rr, -rr, 2 * rr, 2 * rr);
        float ri = rr * .84f;
        using (var br = new LinearGradientBrush(new RectangleF(-ri, -ri, 2 * ri, 2 * ri), Color.FromArgb(40, 42, 50), Color.FromArgb(8, 8, 10), 120f)) g.FillEllipse(br, -ri, -ri, 2 * ri, 2 * ri);
        using (var pen = new Pen(Color.FromArgb(200, 205, 215), R * .03f)) g.DrawEllipse(pen, -ri, -ri, 2 * ri, 2 * ri);
        // spokes
        g.RotateTransform(spin);
        using var chrome = new LinearGradientBrush(new RectangleF(-ri, -ri, 2 * ri, 2 * ri), Color.FromArgb(250, 251, 255), Color.FromArgb(90, 95, 108), 45f);
        chrome.InterpolationColors = new ColorBlend { Colors = new[] { Color.FromArgb(250, 251, 255), Color.FromArgb(150, 156, 170), Color.FromArgb(235, 238, 245), Color.FromArgb(80, 84, 96) }, Positions = new[] { 0f, .4f, .62f, 1f } };
        int n = rim switch { 0 => 6, 1 => 5, 2 => 5, 3 => 10, _ => 24 };
        if (rim == 4)
        {
            // wire spokes to a hub that pokes out: the elbows
            var hub = new PointF(rx * .0f + R * .22f, R * .05f);
            using var wp = new Pen(Color.FromArgb(220, 225, 235), R * .018f);
            for (int k = 0; k < n; ++k)
            {
                double a = k * 2 * Math.PI / n;
                g.DrawLine(wp, (float)Math.Cos(a) * ri * .98f, (float)Math.Sin(a) * ri * .98f, hub.X + (float)Math.Cos(a + .6) * R * .12f, hub.Y + (float)Math.Sin(a + .6) * R * .12f);
            }
            for (int k = 0; k < 4; ++k)
            {
                float s = R * (.2f - k * .035f);
                g.FillEllipse(chrome, hub.X + k * R * .08f - s, hub.Y - s, 2 * s, 2 * s);
            }
            using var tip = new SolidBrush(lipColor);
            g.FillEllipse(tip, hub.X + R * .3f - R * .05f, hub.Y - R * .05f, R * .1f, R * .1f);
        }
        else
        {
            for (int k = 0; k < n; ++k)
            {
                var gs = g.Save();
                g.RotateTransform(k * 360f / n);
                float w0 = rim == 3 ? ri * .07f : rim == 2 ? ri * .22f : ri * .14f, w1 = rim == 3 ? ri * .05f : rim == 2 ? ri * .3f : ri * .1f;
                PointF[] spoke = rim == 1
                    ? new[] { new PointF(-w0, -ri * .2f), new PointF(w0, -ri * .2f), new PointF(w1 + ri * .18f, -ri * .98f), new PointF(-w1 + ri * .02f, -ri * .98f) }
                    : new[] { new PointF(-w0, -ri * .2f), new PointF(w0, -ri * .2f), new PointF(w1, -ri * .98f), new PointF(-w1, -ri * .98f) };
                g.FillPolygon(chrome, spoke);
                using var edge = new Pen(Color.FromArgb(70, 0, 0, 0), R * .012f); g.DrawPolygon(edge, spoke);
                g.Restore(gs);
            }
            if (rim == 2) { using var dish = new Pen(Color.FromArgb(225, 230, 240), R * .05f); g.DrawEllipse(dish, -ri * .55f, -ri * .55f, ri * 1.1f, ri * 1.1f); }
            // centre cap with lugs
            float rc = ri * .26f;
            g.FillEllipse(chrome, -rc, -rc, 2 * rc, 2 * rc);
            using (var lug = new SolidBrush(Color.FromArgb(60, 64, 74)))
                for (int k = 0; k < 6; ++k) { double a = k * Math.PI / 3; g.FillEllipse(lug, (float)Math.Cos(a) * rc * .7f - R * .02f, (float)Math.Sin(a) * rc * .7f - R * .02f, R * .04f, R * .04f); }
            using var cap = new SolidBrush(lipColor); g.FillEllipse(cap, -rc * .4f, -rc * .4f, rc * .8f, rc * .8f);
        }
        g.Restore(st);
    }
}
