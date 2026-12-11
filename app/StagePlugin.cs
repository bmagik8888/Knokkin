using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// What the plug-in needs to draw the front stage the way this app does (round 33): each theme's street on its own,
/// and each car cut out BEFORE it is painted (the studio's cyan spill already taken out, the windows already tinted)
/// with a mask of its windows. The plug-in then paints the car with the same rule as CarCut, so BODY and PAINT work
/// there too.
/// </summary>
public static partial class Stage
{
    /// <summary>The car cut out at w x h: unpainted body colours with the cut-out's alpha, and a white-on-black window mask.</summary>
    public static (Bitmap car, Bitmap windows) CarInput(Body body, int w, int h)
    {
        var alphaFull = Matte(body);
        bool[] edgeFull, glassFull; lock (gate) { edges.TryGetValue(body.File, out edgeFull); glass.TryGetValue(body.File, out glassFull); }
        var source = Load(body.File);
        var img = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        double sc = Math.Max(w / (double)source.Width, h / (double)source.Height);
        int dw = (int)Math.Ceiling(source.Width * sc), dh = (int)Math.Ceiling(source.Height * sc);
        using (var g = Graphics.FromImage(img))
        {
            g.InterpolationMode = InterpolationMode.HighQualityBilinear;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            lock (source) g.DrawImage(source, (w - dw) / 2, (h - dh) / 2, dw, dh);
        }
        using var maskFull = new Bitmap(source.Width, source.Height, PixelFormat.Format32bppArgb);
        var md = maskFull.LockBits(new Rectangle(0, 0, maskFull.Width, maskFull.Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        var mrow = new int[maskFull.Width];
        for (int y = 0; y < maskFull.Height; ++y)
        {
            int rowBase = y * maskFull.Width;
            for (int x = 0; x < maskFull.Width; ++x) { int al = alphaFull[rowBase + x]; mrow[x] = (al << 24) | (edgeFull != null && edgeFull[rowBase + x] ? 0x00FF00FF : 0x00FFFFFF) & (glassFull != null && glassFull[rowBase + x] ? 0x0000FFFF : 0x00FFFFFF); }
            Marshal.Copy(mrow, 0, md.Scan0 + y * md.Stride, maskFull.Width);
        }
        maskFull.UnlockBits(md);
        using var scaledMask = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(scaledMask))
        {
            g.InterpolationMode = InterpolationMode.HighQualityBilinear;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.DrawImage(maskFull, (w - dw) / 2, (h - dh) / 2, dw, dh);
        }
        var win = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var data = img.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        var mdata = scaledMask.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var wdata = win.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        var px = new int[w * h]; var mp = new int[w * h]; var wp = new int[w * h];
        for (int y = 0; y < h; ++y) { Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w); Marshal.Copy(mdata.Scan0 + y * mdata.Stride, mp, y * w, w); }
        bool tealBody = TealBody(body);
        for (int i = 0; i < w * h; ++i)
        {
            int al = (mp[i] >> 24) & 0xFF;
            wp[i] = unchecked((int)0xFF000000);
            if (al < 4) { px[i] = 0; continue; }
            int v = px[i];
            int b0 = v & 0xFF, g0 = (v >> 8) & 0xFF, r0 = (v >> 16) & 0xFF;
            if (!tealBody)
            {
                bool edgePx = ((mp[i] >> 8) & 0xFF) < 128;
                int spill = Math.Min(g0, b0) - r0;
                if (spill > 0) { double k0 = edgePx ? .85 : .5; g0 -= (int)(spill * k0); b0 -= (int)(spill * k0); }
            }
            if (((mp[i] >> 16) & 0xFF) < 128)
            {
                double lum = (r0 * .3 + g0 * .59 + b0 * .11) / 255;
                int gr = (int)(10 + lum * 70), gg = (int)(13 + lum * 74), gb = (int)(18 + lum * 82);
                px[i] = (Math.Min(255, al * 245 / 255) << 24) | (gr << 16) | (gg << 8) | gb;
                wp[i] = unchecked((int)0xFFFFFFFF);
                continue;
            }
            px[i] = (al << 24) | (r0 << 16) | (g0 << 8) | b0;
        }
        for (int y = 0; y < h; ++y) { Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w); Marshal.Copy(wp, y * w, wdata.Scan0 + y * wdata.Stride, w); }
        img.UnlockBits(data); scaledMask.UnlockBits(mdata); win.UnlockBits(wdata);
        return (img, win);
    }

    public static bool IsTeal(Body b) => TealBody(b);
}
