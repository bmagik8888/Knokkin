using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The person's signature: an 8FA monogram in a hexagon badge, drawn from lines and rings (no font), so it looks the
/// same at any size. The 8 is two stacked rings in the accent colour; F and A are drawn strokes in the text colour.
/// </summary>
public static class Logo
{
    public const string Brand = "KNOKKIN'", Maker = "EIGHTFOLD AUDIO", Mark = "8FA";

    /// <summary>Draw the badge into r (kept square, centred).</summary>
    public static void Draw(Graphics g, RectangleF r, Color accent, Color accent2, Color ink, Color text, bool glow = true)
    {
        float s = Math.Min(r.Width, r.Height);
        var st = g.Save();
        g.TranslateTransform(r.X + (r.Width - s) / 2, r.Y + (r.Height - s) / 2);
        g.ScaleTransform(s / 100f, s / 100f);
        var hex = new[] { new PointF(50, 3), new PointF(93, 27), new PointF(93, 73), new PointF(50, 97), new PointF(7, 73), new PointF(7, 27) };
        using (var path = new GraphicsPath())
        {
            path.AddPolygon(hex);
            if (glow)
                for (int k = 3; k >= 1; --k)
                {
                    using var gp = new Pen(Color.FromArgb(28, accent), 5 + k * 5) { LineJoin = LineJoin.Round };
                    g.DrawPath(gp, path);
                }
            using (var fill = new PathGradientBrush(path) { CenterPoint = new PointF(42, 36), CenterColor = Mix(ink, accent, .18), SurroundColors = new[] { Mix(ink, Color.Black, .35) } })
                g.FillPath(fill, path);
            using var edge = new LinearGradientBrush(new RectangleF(0, 0, 100, 100), accent, accent2, 60f);
            using var pen = new Pen(edge, 5) { LineJoin = LineJoin.Round };
            g.DrawPath(pen, path);
            using var inner = new Pen(Color.FromArgb(60, text), 1.2f) { LineJoin = LineJoin.Round };
            using var small = new GraphicsPath();
            small.AddPolygon(hex.Select(p => new PointF(50 + (p.X - 50) * .86f, 50 + (p.Y - 50) * .86f)).ToArray());
            g.DrawPath(inner, small);
        }
        // the 8: two stacked rings, the lower one larger
        using (var eight = new LinearGradientBrush(new RectangleF(14, 28, 26, 48), Mix(accent, Color.White, .25), accent, 90f))
        using (var p8 = new Pen(eight, 6.2f))
        {
            g.DrawEllipse(p8, 26 - 8.5f, 39 - 8.5f, 17, 17);
            g.DrawEllipse(p8, 26 - 11f, 61.5f - 11f, 22, 22);
        }
        // F and A
        using (var pl = new Pen(text, 6f) { StartCap = LineCap.Square, EndCap = LineCap.Square, LineJoin = LineJoin.Miter })
        {
            g.DrawLine(pl, 47, 30, 47, 73);
            g.DrawLine(pl, 47, 30, 60, 30);
            g.DrawLine(pl, 47, 50, 57, 50);
        }
        using (var pa = new Pen(text, 6f) { StartCap = LineCap.Flat, EndCap = LineCap.Flat, LineJoin = LineJoin.Miter, MiterLimit = 3 })
        {
            g.DrawLines(pa, new[] { new PointF(65.5f, 74), new PointF(74, 29), new PointF(82.5f, 74) });
            g.DrawLine(pa, 68.5f, 59, 79.5f, 59);
        }
        // a signature underline in the second accent
        using (var ul = new Pen(accent2, 2.4f) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawLine(ul, 40, 82, 86, 82);
        g.Restore(st);
    }

    /// <summary>The badge as a window icon.</summary>
    public static Icon MakeIcon(Color accent, Color accent2, Color ink, Color text)
    {
        using var bmp = new Bitmap(64, 64);
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Color.Transparent);
            Draw(g, new RectangleF(0, 0, 64, 64), accent, accent2, ink, text, glow: false);
        }
        return Icon.FromHandle(bmp.GetHicon());
    }

    static Color Mix(Color a, Color b, double t) => Color.FromArgb(
        (int)(a.A + (b.A - a.A) * t), (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
}
