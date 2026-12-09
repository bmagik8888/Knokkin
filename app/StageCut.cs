using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// The car on its own, for the web mock-up: the studio background is cut away and the paint stays as photographed,
/// so the page can hang the car over a street and grade it in CSS. The alpha, the edge band and the windows come
/// from the same matte the plugin uses, so the web stage and the plugin show the same car.
/// </summary>
public static partial class Stage
{
    /// <summary>The body's photograph at full size, transparent where the studio was, with no paint change.</summary>
    public static Bitmap Bare(Body body)
    {
        var alpha = Matte(body);
        bool[] edgeBand, glassMask; lock (gate) { edges.TryGetValue(body.File, out edgeBand); glass.TryGetValue(body.File, out glassMask); }
        var source = Load(body.File);
        int w = source.Width, h = source.Height;
        var img = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(img)) lock (source) g.DrawImage(source, 0, 0, w, h);

        var data = img.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        var px = new int[w * h];
        for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);

        bool tealBody = TealBody(body);
        for (int i = 0; i < px.Length; ++i)
        {
            int al = alpha[i];
            if (al < 4) { px[i] = 0; continue; }
            int v = px[i];
            int b0 = v & 0xFF, g0 = (v >> 8) & 0xFF, r0 = (v >> 16) & 0xFF;
            if (!tealBody)
            {
                bool edgePx = edgeBand != null && edgeBand[i];
                int spill = Math.Min(g0, b0) - r0;
                if (spill > 0) { double k0 = edgePx ? .85 : .5; g0 -= (int)(spill * k0); b0 -= (int)(spill * k0); }
            }
            if (glassMask != null && glassMask[i])
            {
                double lum = (r0 * .3 + g0 * .59 + b0 * .11) / 255;
                int gr = (int)(10 + lum * 70), gg = (int)(13 + lum * 74), gb = (int)(18 + lum * 82);
                px[i] = (Math.Min(255, al * 245 / 255) << 24) | (gr << 16) | (gg << 8) | gb;
                continue;
            }
            px[i] = (al << 24) | (r0 << 16) | (g0 << 8) | b0;
        }

        for (int y = 0; y < h; ++y) Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
        img.UnlockBits(data);
        return img;
    }
}
