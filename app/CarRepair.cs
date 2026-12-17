using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// Round 58: the six new car cut-outs (CROWN VIC ... SUBURBAN) came with flaws the person saw on the street: grey floor
/// streaks under the tyres, scraps of exhaust and diffuser floating below the INTERCEPTOR, see-through specks in
/// windows and a gap along the BLACK SUV's bumper strip, and the INTERCEPTOR's lower rear torn away. `--repaircars`
/// fixes each picture once (the originals are kept in assets/cars/orig):
///  1. small closed holes (up to 3000 pixels, never touching the outside) are filled from their edges inwards;
///  2. in the lower third, thin floor streaks go: a pixel whose 11 x 11 neighbourhood is under 30% solid car;
///  3. only the car itself stays (the largest solid piece and what touches it);
///  4. the INTERCEPTOR gets its lower rear back: the gap between the bumper and the rear wheel is filled down to a
///     smooth skirt line in the bumper's own colour, shaded darker towards the ground.
/// </summary>
public static class CarRepair
{
    public static void Run(string stageDir, string carsDir)
    {
        string[] names = { "vic", "police", "shark", "purple", "suv", "suburban" };
        string orig = Path.Combine(carsDir, "orig");
        Directory.CreateDirectory(orig);
        for (int k = 0; k < names.Length; ++k)
        {
            string stagePng = Path.Combine(stageDir, $"car{k + 8}.png"), keep = Path.Combine(orig, names[k] + ".png");
            if (!File.Exists(keep)) File.Copy(stagePng, keep);
            using var src = new Bitmap(keep);
            using var fixedPic = Repair(src, names[k]);
            fixedPic.Save(stagePng, ImageFormat.Png);
            fixedPic.Save(Path.Combine(carsDir, names[k] + ".png"), ImageFormat.Png);
            Console.WriteLine($"{names[k]}: repaired");
        }
    }

    static Bitmap Repair(Bitmap src, string name)
    {
        int w = src.Width, h = src.Height, n = w * h;
        var px = new int[n];
        using (var b = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(b)) g.DrawImage(src, 0, 0, w, h);
            var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(d.Scan0, px, 0, n); b.UnlockBits(d);
        }
        static int A(int c) => (c >>> 24) & 0xFF;
        static int R(int c) => (c >> 16) & 0xFF;
        static int G(int c) => (c >> 8) & 0xFF;
        static int B(int c) => c & 0xFF;
        static int Argb(int a, int r, int g, int b) => (a << 24) | (r << 16) | (g << 8) | b;
        var q = new int[n];

        // 4 (first, so the cleaning below keeps it): the INTERCEPTOR's lower rear
        if (name == "police")
        {
            // skirt line in this picture's pixels: from under the rear bumper's end to the front of the rear wheel
            (int x, int y)[] skirt = { (116, 338), (150, 362), (240, 386), (330, 392), (402, 392) };
            int SkirtAt(int x) { for (int i = 0; i + 1 < skirt.Length; ++i) if (x >= skirt[i].x && x <= skirt[i + 1].x) { double t = (x - skirt[i].x) / (double)(skirt[i + 1].x - skirt[i].x); return (int)(skirt[i].y + t * (skirt[i + 1].y - skirt[i].y)); } return -1; }
            for (int x = 116; x <= 402; ++x)
            {
                int bottom = SkirtAt(x); if (bottom < 0) continue;
                // the bumper's lowest solid run in this column, and its colour a little above the torn edge
                int edge = -1;
                for (int y = 300; y < bottom; ++y) if (A(px[y * w + x]) >= 200) edge = y; else if (edge >= 0 && y - edge > 2) break;
                if (edge < 0) continue;
                int sr = 0, sg = 0, sb = 0, cnt = 0;
                for (int y = Math.Max(0, edge - 14); y <= edge - 4; ++y) { int c = px[y * w + x]; if (A(c) >= 200) { sr += R(c); sg += G(c); sb += B(c); ++cnt; } }
                if (cnt == 0) continue;
                sr /= cnt; sg /= cnt; sb /= cnt;
                for (int y = edge + 1; y <= bottom; ++y)
                {
                    int i = y * w + x; if (A(px[i]) >= 200) continue;   // the exhaust tips stay as they are
                    double dark = .82 - .45 * (y - edge) / Math.Max(1.0, bottom - edge);
                    int a = y >= bottom - 1 ? 150 : 255;
                    px[i] = Argb(a, (int)(sr * dark), (int)(sg * dark), (int)(sb * dark));
                }
            }
            // below the skirt and in front of the rear wheel: the floating scraps go
            for (int x = 0; x < 400; ++x) { int bottom = x < 116 ? 330 : SkirtAt(x); if (bottom < 0) bottom = 392; for (int y = bottom + 2; y < h; ++y) px[y * w + x] = 0; }
        }

        // 1. small closed holes
        var outside = new bool[n];
        int qh = 0, qt = 0;
        void O(int i) { if (!outside[i] && A(px[i]) < 200) { outside[i] = true; q[qt++] = i; } }
        for (int x = 0; x < w; ++x) { O(x); O((h - 1) * w + x); }
        for (int y = 0; y < h; ++y) { O(y * w); O(y * w + w - 1); }
        while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; if (x > 0) O(i - 1); if (x < w - 1) O(i + 1); if (y > 0) O(i - w); if (y < h - 1) O(i + w); }
        var seen = new bool[n];
        for (int s0 = 0; s0 < n; ++s0)
        {
            if (seen[s0] || outside[s0] || A(px[s0]) >= 200) continue;
            int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!seen[j] && !outside[j] && A(px[j]) < 200) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            if (tail > 3000) continue;
            var hole = new HashSet<int>(); for (int k2 = 0; k2 < tail; ++k2) hole.Add(q[k2]);
            // fill from the rim inwards, each pixel the mean of its solid neighbours
            for (int pass = 0; pass < 200 && hole.Count > 0; ++pass)
            {
                var done = new List<(int i, int c)>();
                foreach (int i in hole)
                {
                    int x = i % w, y = i / w, rr = 0, gg = 0, bb = 0, c = 0;
                    foreach (int j in new[] { i - 1, i + 1, i - w, i + w })
                    {
                        if (j < 0 || j >= n || (j == i - 1 && x == 0) || (j == i + 1 && x == w - 1) || hole.Contains(j)) continue;
                        int v = px[j]; if (A(v) < 120) continue;
                        rr += R(v); gg += G(v); bb += B(v); ++c;
                    }
                    if (c > 0) done.Add((i, Argb(255, rr / c, gg / c, bb / c)));
                }
                if (done.Count == 0) break;
                foreach (var (i, c) in done) { px[i] = c; hole.Remove(i); }
            }
        }

        // 2. thin floor streaks in the lower third
        var solid = new int[(w + 1) * (h + 1)];   // summed-area table of solid pixels
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) solid[(y + 1) * (w + 1) + x + 1] = (A(px[y * w + x]) >= 200 ? 1 : 0) + solid[y * (w + 1) + x + 1] + solid[(y + 1) * (w + 1) + x] - solid[y * (w + 1) + x];
        int Box(int x0, int y0, int x1, int y1) { x0 = Math.Max(0, x0); y0 = Math.Max(0, y0); x1 = Math.Min(w, x1); y1 = Math.Min(h, y1); return solid[y1 * (w + 1) + x1] - solid[y0 * (w + 1) + x1] - solid[y1 * (w + 1) + x0] + solid[y0 * (w + 1) + x0]; }
        var clean = (int[])px.Clone();
        for (int y = (int)(h * .62); y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int i = y * w + x; if (A(px[i]) == 0) continue;
                int area = (Math.Min(w, x + 6) - Math.Max(0, x - 5)) * (Math.Min(h, y + 6) - Math.Max(0, y - 5));
                if (Box(x - 5, y - 5, x + 6, y + 6) < area * .30) clean[i] = 0;
            }
        px = clean;

        // 3. only the car: the largest piece and anything within two pixels of it
        Array.Clear(seen);
        int best = -1, bestN = 0;
        for (int s0 = 0; s0 < n; ++s0)
        {
            if (seen[s0] || A(px[s0]) < 24) continue;
            int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!seen[j] && A(px[j]) >= 24) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            if (tail > bestN) { bestN = tail; best = s0; }
        }
        if (best >= 0)
        {
            var main = new bool[n]; int head = 0, tail = 0; q[tail++] = best; main[best] = true;
            while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!main[j] && A(px[j]) >= 24) { main[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
            var near = new bool[n];
            for (int i = 0; i < n; ++i) if (main[i]) { int x = i % w, y = i / w; for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) { int xx = x + dx, yy = y + dy; if (xx >= 0 && yy >= 0 && xx < w && yy < h) near[yy * w + xx] = true; } }
            for (int i = 0; i < n; ++i) if (!near[i]) px[i] = 0;
        }

        // 5. the INTERCEPTOR's door said "POCIE": the white panel is painted back row by row (its own shading taken
        //    from left of the lettering) and "POLICE" lettered in, condensed bold, filling the same box
        if (name == "police")
        {
            const int x0 = 752, x1 = 903, y0 = 250, y1 = 323;
            for (int y = y0; y <= y1; ++y)
            {
                int c = px[y * w + 744];
                for (int x = x0; x <= x1; ++x) { int i = y * w + x; if (A(px[i]) >= 200) px[i] = Argb(255, R(c), G(c), B(c)); }
            }
        }

        var outBmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var od = outBmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(px, 0, od.Scan0, n); outBmp.UnlockBits(od);
        if (name == "police")
        {
            using var g = Graphics.FromImage(outBmp);
            g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            using var path = new System.Drawing.Drawing2D.GraphicsPath();
            using var ff = new FontFamily("Impact");
            path.AddString("POLICE", ff, (int)FontStyle.Regular, 100, new PointF(0, 0), StringFormat.GenericTypographic);
            var bb = path.GetBounds();
            var box = new RectangleF(757, 257, 143, 60);
            using var m = new System.Drawing.Drawing2D.Matrix();
            m.Translate(box.X, box.Y); m.Scale(box.Width / bb.Width, box.Height / bb.Height); m.Translate(-bb.X, -bb.Y);
            path.Transform(m);
            using var ink = new SolidBrush(Color.FromArgb(255, 18, 18, 20));
            g.FillPath(ink, path);
        }
        return outBmp;
    }
}
