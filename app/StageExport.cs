using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The front stage without its controls, for the plug-in's screen (round 28-29): the theme's street, the theme's car
/// cut out and graded into that street's light, a soft dark pool behind the car so it stands out and a shadow where
/// the tyres meet the road. The plug-in carries one of these per theme.
/// </summary>
public static class StageExport
{
    public static Bitmap Compose(Theme th, int w, int h)
    {
        var bg = Backdrops.For(th, w, h) ?? Streets.Render(th, w, h, Scenes.Hash(th.Name) | 1u);
        var body = Stage.PickFor(th.Name, th.Accent);
        var (cast, amount) = Streets.Cast(th);
        int ch = h, cw = (int)(ch * 1568f / 672f);
        var car = Stage.CarCut(body, th.Accent, 0, cw, ch, cast, amount);
        var o = new Bitmap(w, h);
        using var g = Graphics.FromImage(o);
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        g.DrawImage(bg, 0, 0, w, h);
        float k = h * .86f / ch;   // the car fills most of the height, its tyres near the bottom
        float dw = cw * k, dh = ch * k;
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(w / 2f - dw * .55f, h * .12f, dw * 1.1f, dh * .95f);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(110, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(0, 0, 0, 0) } };
            g.FillPath(pg, path);
        }
        float gy = h * .985f - dh * .13f;
        using (var sp = new GraphicsPath())
        {
            sp.AddEllipse(w / 2f - dw * .40f, gy - dh * .06f, dw * .80f, dh * .14f);
            using var sg = new PathGradientBrush(sp) { CenterColor = Color.FromArgb(200, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(0, 0, 0, 0) } };
            g.FillPath(sg, sp);
        }
        g.DrawImage(car, (w - dw) / 2, h * .985f - dh, dw, dh);
        return o;
    }
}
