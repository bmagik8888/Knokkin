using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// The car's matte (round 18). The person found studio wall showing through the door gaps and windows, studio
/// floor and its reflections left under the car, a teal halo round the body, and black tyres cut away. Each car
/// photo is now cut in six steps:
///  1. walk the backdrop in from the borders along its smooth gradient (as before);
///  2. build a model of the empty studio behind the car: average the backdrop in 16-pixel cells, then fill the
///     cells the car covers by repeated neighbour averaging, so every pixel knows what wall or floor lies behind it;
///  3. holes: inside the car's outline, large patches that match that model (door gaps, open windows, the
///     convertible's cabin) are backdrop too;
///  4. the ground: each photo's tyres are measured (Stage.Bodies, wheel ellipses). Below the line through the
///     tyres' bottoms everything except the tyres is studio floor and its reflections; above it, dark or
///     backdrop-coloured pixels under the body are removed up to the first part of the car;
///  5. the tyres are always kept whole, even black on black;
///  6. edges: the largest piece is kept, its outline is pulled in by one pixel and softened over three, and in
///     a four-pixel band the backdrop's cyan spill is taken out of the colour.
/// </summary>
public static partial class Stage
{
    /// <summary>The edge band of each matte: pixels whose colour has backdrop spill to remove.</summary>
    static readonly Dictionary<string, bool[]> edges = new();
    /// <summary>The windows of each matte: closed-in holes the studio showed through, drawn as tinted glass.</summary>
    static readonly Dictionary<string, bool[]> glass = new();

    static bool TealBody(Body b) => Math.Abs(((b.Hue - 185 + 540) % 360) - 180) < 30;

    static byte[] Matte(Body body)
    {
        string file = body.File;
        lock (gate) if (masks.TryGetValue(file, out var cached)) return cached;
        var full = Load(file);
        int w = full.Width, h = full.Height, n = w * h;
        var px = new int[n];
        using (var argb = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            using (var g = Graphics.FromImage(argb)) lock (full) g.DrawImage(full, 0, 0, w, h);
            var data = argb.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);
            argb.UnlockBits(data);
        }
        // round 57: the new cars (CROWN VIC ... SUBURBAN) come as cut-outs already (a PNG with its own alpha, the same
        // 7:3 frame as the photographs): the alpha is the matte, no studio to take out, no spill band
        if (file.EndsWith(".png", StringComparison.OrdinalIgnoreCase))
        {
            var pa = new byte[n];
            for (int i = 0; i < n; ++i) pa[i] = (byte)((px[i] >> 24) & 0xFF);
            lock (gate) { masks[file] = pa; edges[file] = new bool[n]; glass[file] = new bool[n]; }
            return pa;
        }
        static int R(int c) => (c >> 16) & 0xFF;
        static int G(int c) => (c >> 8) & 0xFF;
        static int B(int c) => c & 0xFF;
        bool teal = TealBody(body);

        // 1. the backdrop walk
        var bg = new bool[n]; var q = new int[n]; int qh = 0, qt = 0;
        void Push(int i) { if (!bg[i]) { bg[i] = true; q[qt++] = i; } }
        for (int x = 0; x < w; ++x) { Push(x); Push((h - 1) * w + x); }
        for (int y = 0; y < h; ++y) { Push(y * w); Push(y * w + w - 1); }
        while (qh < qt)
        {
            int i = q[qh++], x = i % w, y = i / w, c = px[i];
            void Near(int j) { if (bg[j]) return; int v = px[j]; if (Math.Abs(B(v) - B(c)) + Math.Abs(G(v) - G(c)) + Math.Abs(R(v) - R(c)) < 10) Push(j); }
            if (x > 0) Near(i - 1); if (x < w - 1) Near(i + 1); if (y > 0) Near(i - w); if (y < h - 1) Near(i + w);
        }

        // 2. the empty studio behind the car
        const int cell = 16;
        int gw = (w + cell - 1) / cell, gh = (h + cell - 1) / cell;
        var sr = new double[gw * gh]; var sg = new double[gw * gh]; var sb = new double[gw * gh]; var cnt = new int[gw * gh];
        for (int i = 0; i < n; ++i)
        {
            if (!bg[i]) continue;
            int k = (i / w / cell) * gw + (i % w) / cell;
            sr[k] += R(px[i]); sg[k] += G(px[i]); sb[k] += B(px[i]); cnt[k]++;
        }
        var known = new bool[gw * gh];
        for (int k = 0; k < known.Length; ++k) if (cnt[k] >= cell * cell / 4) { known[k] = true; sr[k] /= cnt[k]; sg[k] /= cnt[k]; sb[k] /= cnt[k]; }
        for (int it = 0; it < 400; ++it)
            for (int gy = 0; gy < gh; ++gy)
                for (int gx = 0; gx < gw; ++gx)
                {
                    int k = gy * gw + gx; if (known[k]) continue;
                    double ar = 0, ag = 0, ab = 0; int m = 0;
                    void Add(int kk) { ar += sr[kk]; ag += sg[kk]; ab += sb[kk]; m++; }
                    if (gx > 0) Add(k - 1); if (gx < gw - 1) Add(k + 1); if (gy > 0) Add(k - gw); if (gy < gh - 1) Add(k + gw);
                    sr[k] = ar / m; sg[k] = ag / m; sb[k] = ab / m;
                }
        (double r, double g, double b) Studio(int x, int y)
        {
            double fx = Math.Clamp((x + .5) / cell - .5, 0, gw - 1), fy = Math.Clamp((y + .5) / cell - .5, 0, gh - 1);
            int x0 = (int)fx, y0 = (int)fy, x1 = Math.Min(gw - 1, x0 + 1), y1 = Math.Min(gh - 1, y0 + 1);
            double tx = fx - x0, ty = fy - y0;
            double L(double[] a) => (a[y0 * gw + x0] * (1 - tx) + a[y0 * gw + x1] * tx) * (1 - ty) + (a[y1 * gw + x0] * (1 - tx) + a[y1 * gw + x1] * tx) * ty;
            return (L(sr), L(sg), L(sb));
        }
        var diff = new float[n];
        Parallel.For(0, h, y =>
        {
            for (int x = 0; x < w; ++x)
            {
                int i = y * w + x, c = px[i];
                var (br, bgc, bb) = Studio(x, y);
                double dr = R(c) - br, dg = G(c) - bgc, db = B(c) - bb;
                diff[i] = (float)Math.Sqrt(dr * dr + dg * dg + db * db);
            }
        });

        // 3. holes: big patches inside the outline that look like the studio behind
        // teal paint is far brighter and richer than the wall behind it, so the same test works with a little less room
        double holeLimit = teal ? 17 : 20;
        var fg = new bool[n];
        for (int i = 0; i < n; ++i) fg[i] = !bg[i];
        var seen = new bool[n];
        for (int s = 0; s < n; ++s)
        {
            if (!fg[s] || seen[s] || diff[s] >= holeLimit) continue;
            int head = 0, tail = 0; q[tail++] = s; seen[s] = true;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                void T(int j) { if (!seen[j] && fg[j] && diff[j] < holeLimit) { seen[j] = true; q[tail++] = j; } }
                if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
            }
            if (tail >= 350) for (int k = 0; k < tail; ++k) fg[q[k]] = false;
        }

        // 4. and 5. the ground and the tyres
        var wheels = body.Wheels;
        bool InWheel(int x, int y)
        {
            foreach (var (cx, cy, rx, ry) in wheels)
            {
                double dx = (x - cx) / (rx * 1.04), dy = (y - cy) / (ry * 1.04);
                if (dx * dx + dy * dy <= 1) return true;
            }
            return false;
        }
        double[] floorY = new double[w];
        var floorCut = new bool[n];   // pixels taken out as floor or shadow: never filled back
        var lineCut = new bool[n];    // only the straight cuts: below the tyre line and under the sills
        if (wheels.Length > 0)
        {
            var pts = wheels.Select(wh => (x: wh.cx, y: wh.cy + wh.ry)).OrderBy(p => p.x).ToArray();
            for (int x = 0; x < w; ++x)
            {
                if (x <= pts[0].x) floorY[x] = pts[0].y;
                else if (x >= pts[^1].x) floorY[x] = pts[^1].y;
                else
                    for (int k = 0; k + 1 < pts.Length; ++k)
                        if (x >= pts[k].x && x <= pts[k + 1].x) { double t = (x - pts[k].x) / (double)(pts[k + 1].x - pts[k].x); floorY[x] = pts[k].y + (pts[k + 1].y - pts[k].y) * t; break; }
            }
            bool FloorLike(int i)
            {
                int c = px[i], r = R(c), g = G(c), b = B(c), mx = Math.Max(r, Math.Max(g, b)), mn = Math.Min(r, Math.Min(g, b));
                if (diff[i] < 38) return true;                                   // the studio itself
                if (mx < 52 && mx - mn < 26) return true;                        // dark underside and its shadow
                if (!teal && g > r + 18 && b > r + 18 && mx < 150) return true;  // the teal floor and its shade
                return false;
            }
            for (int x = 0; x < w; ++x)
            {
                int fy = (int)Math.Round(floorY[x]) + 2;
                for (int y = Math.Max(0, fy); y < h; ++y) if (!InWheel(x, y)) { fg[y * w + x] = false; floorCut[y * w + x] = true; lineCut[y * w + x] = true; }
                // up from the ground under the body, while it still looks like floor or shadow
                for (int y = Math.Min(h - 1, fy - 1), stop = Math.Max(0, fy - 140); y >= stop; --y)
                {
                    int i = y * w + x;
                    if (InWheel(x, y) || !FloorLike(i)) break;
                    fg[i] = false; floorCut[i] = true;
                }
            }
            // between the near wheel and the front wheel the floor shows under the sill: everything below the line
            // from the near tyre's shoulder to the front tyre's lower half is floor
            var near = wheels.OrderByDescending(wh => wh.ry).First();
            var others = wheels.Where(wh => wh != near).ToArray();
            var front = body.TrunkRight ? others.OrderBy(wh => wh.cx).FirstOrDefault() : others.OrderByDescending(wh => wh.cx).FirstOrDefault();
            var rear = others.FirstOrDefault(wh => wh != front);
            void Sill((int cx, int cy, int rx, int ry) other, double nearDrop, double otherDrop)
            {
                if (other.rx <= 0) return;
                int dir = other.cx > near.cx ? 1 : -1;
                double x0 = near.cx + dir * near.rx * .9, y0 = near.cy + near.ry * nearDrop;
                double x1 = other.cx - dir * other.rx * .9, y1 = other.cy + other.ry * otherDrop;
                int xa = (int)Math.Min(x0, x1), xb = (int)Math.Max(x0, x1);
                for (int x = Math.Max(0, xa); x <= Math.Min(w - 1, xb); ++x)
                {
                    double t = (x - x0) / (x1 - x0), sill = y0 + (y1 - y0) * t;
                    for (int y = Math.Max(0, (int)Math.Ceiling(sill)); y < h; ++y) if (!InWheel(x, y)) { fg[y * w + x] = false; floorCut[y * w + x] = true; lineCut[y * w + x] = true; }
                }
            }
            Sill(front, .05, .45);   // under the doors
            Sill(rear, .10, .10);    // under the trunk, between the rear tyres
            // the tyres are kept whole, except the light studio floor caught inside the edge of a measured ellipse
            foreach (var (cx, cy, rx, ry) in wheels)
                for (int y = Math.Max(0, cy - ry); y <= Math.Min(h - 1, cy + ry); ++y)
                    for (int x = Math.Max(0, cx - rx); x <= Math.Min(w - 1, cx + rx); ++x)
                    {
                        double dx = (x - cx) / (double)rx, dy = (y - cy) / (double)ry, rr = dx * dx + dy * dy;
                        if (rr > 1.03 * 1.03) continue;
                        int c = px[y * w + x], mx = Math.Max(R(c), Math.Max(G(c), B(c))), mn = Math.Min(R(c), Math.Min(G(c), B(c)));
                        bool lightFloor = mn > 120 && mx - mn < 45 && dy > .3;
                        bool tealFloor = !teal && G(c) > R(c) + 18 && B(c) > R(c) + 18 && dy > .5;
                        if (rr > .88 * .88 && (lightFloor || tealFloor)) continue;
                        fg[y * w + x] = true;
                    }
        }

        // round 45: a learned cut-out. When the photo has a mask beside it (cars/x.mask.png, made once by an image
        // segmentation network from the photo: smooth anti-aliased edges, whole windows, every pillar, mirror and lid),
        // that mask is the car's outline, and only the straight ground cuts still apply on top of it: everything below the
        // tyre line and under the sills is taken out, the tyres are kept whole.
        var learned = LoadMask(file, w, h);
        if (learned != null)
        {
            var la = new byte[n];
            for (int i = 0; i < n; ++i) la[i] = lineCut[i] ? (byte)0 : learned[i];
            // the floor cut feathered over a pixel so the ground line isn't a hard step
            var soft = (byte[])la.Clone();
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x)
                {
                    int i = y * w + x; if (la[i] == 0) continue;
                    bool nearCut = lineCut[i - 1] || lineCut[i + 1] || lineCut[i - w] || lineCut[i + w];
                    if (nearCut) soft[i] = (byte)((la[i - 1] + la[i + 1] + la[i - w] + la[i + w] + 4 * la[i]) / 8);
                }
            la = soft;
            foreach (var (cx, cy, rx, ry) in wheels)
                for (int y = Math.Max(0, cy - ry); y <= Math.Min(h - 1, cy + ry); ++y)
                    for (int x = Math.Max(0, cx - rx); x <= Math.Min(w - 1, cx + rx); ++x)
                    {
                        double dx = (x - cx) / (double)rx, dy = (y - cy) / (double)ry;
                        if (dx * dx + dy * dy <= .86 * .86) la[y * w + x] = 255;   // the tyre itself, never the floor at its rim
                    }
            // only the largest piece: stray specks of floor or reflection go
            {
                var on = new bool[n]; for (int i = 0; i < n; ++i) on[i] = la[i] >= 24;
                Array.Clear(seen); int best = -1, bestN = 0;
                for (int s0 = 0; s0 < n; ++s0)
                {
                    if (!on[s0] || seen[s0]) continue;
                    int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true;
                    while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!seen[j] && on[j]) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
                    if (tail > bestN) { bestN = tail; best = s0; }
                }
                var main = new bool[n];
                if (best >= 0) { int head = 0, tail = 0; q[tail++] = best; main[best] = true; while (head < tail) { int i = q[head++], x = i % w, y = i / w; void T(int j) { if (!main[j] && on[j]) { main[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); } }
                // the soft fringe next to the main piece stays; separate specks go
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        int i = y * w + x; if (la[i] == 0 || main[i]) continue;
                        bool touch = false;
                        for (int dy = -2; dy <= 2 && !touch; ++dy) for (int dx = -2; dx <= 2 && !touch; ++dx) { int xx = x + dx, yy = y + dy; if (xx >= 0 && yy >= 0 && xx < w && yy < h && main[yy * w + xx]) touch = true; }
                        if (!touch) la[i] = 0;
                    }
            }
            // see-through glass the network left open (a rear side window), and any gap closed in on every side: filled
            // with the photo itself, as long as it is a window-sized gap above the ground
            {
                var outer = new bool[n]; qh = qt = 0;
                void O(int i) { if (!outer[i] && la[i] < 250) { outer[i] = true; q[qt++] = i; } }
                for (int x = 0; x < w; ++x) { O(x); O((h - 1) * w + x); }
                for (int y = 0; y < h; ++y) { O(y * w); O(y * w + w - 1); }
                while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; if (x > 0) O(i - 1); if (x < w - 1) O(i + 1); if (y > 0) O(i - w); if (y < h - 1) O(i + w); }
                Array.Clear(seen);
                for (int s0 = 0; s0 < n; ++s0)
                {
                    if (la[s0] >= 250 || outer[s0] || seen[s0] || lineCut[s0]) continue;
                    int head = 0, tail = 0; q[tail++] = s0; seen[s0] = true; bool ground = false;
                    while (head < tail) { int i = q[head++], x = i % w, y = i / w; if (lineCut[i]) ground = true; void T(int j) { if (!seen[j] && !outer[j] && la[j] < 250) { seen[j] = true; q[tail++] = j; } } if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w); }
                    if (!ground && tail <= 40000) for (int k = 0; k < tail; ++k) la[q[k]] = 255;
                }
                // the soft rim around a filled gap closes too
                for (int y = 1; y < h - 1; ++y)
                    for (int x = 1; x < w - 1; ++x)
                    {
                        int i = y * w + x; if (la[i] >= 250 || outer[i]) continue;
                        if (la[i - 1] == 255 && la[i + 1] == 255 || la[i - w] == 255 && la[i + w] == 255) la[i] = 255;
                    }
            }
            // the windows keep the photo's own glass and reflections (the studio's cyan in them is toned down with the
            // rest of the spill when the car is graded): no separate glass, so no blocky patches in them
            var lglassMask = new bool[n];
            // the spill band: within four pixels of the outside
            var ldist = new byte[n]; qh = qt = 0;
            for (int i = 0; i < n; ++i) if (la[i] < 128) { ldist[i] = 0; q[qt++] = i; } else ldist[i] = 255;
            while (qh < qt)
            {
                int i = q[qh++], x = i % w, y = i / w, d = ldist[i] + 1;
                if (d > 4) continue;
                void T(int j) { if (ldist[j] > d) { ldist[j] = (byte)d; q[qt++] = j; } }
                if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
            }
            var ledge = new bool[n];
            if (!teal) for (int i = 0; i < n; ++i) ledge[i] = la[i] > 0 && ldist[i] <= 4;
            lock (gate) { masks[file] = la; edges[file] = ledge; glass[file] = lglassMask; }
            return la;
        }

        // 6. the largest piece, a one-pixel pull-in, a soft edge and the spill band
        Array.Clear(seen);
        int bestStart = -1, bestCount = 0;
        for (int s = 0; s < n; ++s)
        {
            if (!fg[s] || seen[s]) continue;
            int head = 0, tail = 0; q[tail++] = s; seen[s] = true;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                void T(int j) { if (!seen[j] && fg[j]) { seen[j] = true; q[tail++] = j; } }
                if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
            }
            if (tail > bestCount) { bestCount = tail; bestStart = s; }
        }
        var keep = new bool[n];
        if (bestStart >= 0)
        {
            int head = 0, tail = 0; q[tail++] = bestStart; keep[bestStart] = true;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                void T(int j) { if (!keep[j] && fg[j]) { keep[j] = true; q[tail++] = j; } }
                if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
            }
        }
        var enclosed = new bool[n];   // filled in from the closed outline: drawn as tinted glass
        // round 24: close the outline (notches the studio bit out of roofs, pillars and bumpers come back), with
        // a box of radius 5: grow the car by 5 pixels, then shrink it by 5
        {
            int rad = 5;
            bool[] Box(bool[] src, bool grow)
            {
                // a pixel is set when any (grow) / every (shrink) pixel of the box around it is set
                var ii = new int[(w + 1) * (h + 1)];
                for (int y = 0; y < h; ++y)
                {
                    int run = 0;
                    for (int x = 0; x < w; ++x) { run += src[y * w + x] ? 1 : 0; ii[(y + 1) * (w + 1) + x + 1] = ii[y * (w + 1) + x + 1] + run; }
                }
                var o = new bool[n];
                Parallel.For(0, h, y =>
                {
                    int y0 = Math.Max(0, y - rad), y1 = Math.Min(h, y + rad + 1);
                    for (int x = 0; x < w; ++x)
                    {
                        int x0 = Math.Max(0, x - rad), x1 = Math.Min(w, x + rad + 1);
                        int cnt = ii[y1 * (w + 1) + x1] - ii[y0 * (w + 1) + x1] - ii[y1 * (w + 1) + x0] + ii[y0 * (w + 1) + x0];
                        o[y * w + x] = grow ? cnt > 0 : cnt == (y1 - y0) * (x1 - x0);
                    }
                });
                return o;
            }
            var closed = Box(Box(keep, true), false);
            // never close over the floor under the body or below the tyres
            for (int i = 0; i < n; ++i) if (closed[i] && !keep[i] && !floorCut[i]) keep[i] = true;
            // the outline closed much wider (gaps up to 44 pixels), in the upper part of the car where the glass is: whatever it encloses is car (windows, the
            // gap under the lid, nicks along the roof), except what was taken out as floor
            rad = 32;
            var wide = Box(Box(keep, true), false);
            var reach = new bool[n]; qh = qt = 0;
            void Reach(int i) { if (!reach[i] && !wide[i]) { reach[i] = true; q[qt++] = i; } }
            for (int x = 0; x < w; ++x) { Reach(x); Reach((h - 1) * w + x); }
            for (int y = 0; y < h; ++y) { Reach(y * w); Reach(y * w + w - 1); }
            while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; if (x > 0) Reach(i - 1); if (x < w - 1) Reach(i + 1); if (y > 0) Reach(i - w); if (y < h - 1) Reach(i + w); }
            int top = n, bot = 0;
            for (int i = 0; i < n; ++i) if (keep[i]) { int y = i / w; if (y < top) top = y; if (y > bot) bot = y; }
            int glassLine = top + (int)((bot - top) * .55);
            for (int i = 0; i < n; ++i) if (!keep[i] && !reach[i] && !floorCut[i] && i / w < glassLine) { keep[i] = true; enclosed[i] = true; }
        }
        // holes inside the car are filled back in: pin-holes (glints that matched the studio) and, round 24, the
        // windows too, which become tinted glass instead of showing the street through the car
        var glassMask = new bool[n];
        var outside = new bool[n]; qh = qt = 0;
        void Out(int i) { if (!outside[i] && !keep[i]) { outside[i] = true; q[qt++] = i; } }
        for (int x = 0; x < w; ++x) { Out(x); Out((h - 1) * w + x); }
        for (int y = 0; y < h; ++y) { Out(y * w); Out(y * w + w - 1); }
        while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; if (x > 0) Out(i - 1); if (x < w - 1) Out(i + 1); if (y > 0) Out(i - w); if (y < h - 1) Out(i + w); }
        Array.Clear(seen);
        for (int s = 0; s < n; ++s)
        {
            if (keep[s] || outside[s] || seen[s]) continue;
            int head = 0, tail = 0; q[tail++] = s; seen[s] = true;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                void T(int j) { if (!seen[j] && !keep[j] && !outside[j]) { seen[j] = true; q[tail++] = j; } }
                if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
            }
            // a big hole is glass only where it looks like the studio behind; car parts the walk mistook for studio
            // (a teal pillar, a dark rocker) keep their own colour (round 44)
            for (int k = 0; k < tail; ++k) { keep[q[k]] = true; if (tail >= 350 && diff[q[k]] < 38) glassMask[q[k]] = true; }
        }
        // the parts measured by hand as always car
        foreach (var poly in body.Keep)
        {
            if (poly.Length < 3) continue;
            int bx0 = Math.Max(0, (int)poly.Min(p => p.X)), bx1 = Math.Min(w - 1, (int)poly.Max(p => p.X)), by0 = Math.Max(0, (int)poly.Min(p => p.Y)), by1 = Math.Min(h - 1, (int)poly.Max(p => p.Y));
            for (int y = by0; y <= by1; ++y)
                for (int x = bx0; x <= bx1; ++x)
                {
                    bool inside = false;
                    for (int a = 0, b = poly.Length - 1; a < poly.Length; b = a++)
                        if ((poly[a].Y > y) != (poly[b].Y > y) && x < (poly[b].X - poly[a].X) * (y - poly[a].Y) / (poly[b].Y - poly[a].Y) + poly[a].X) inside = !inside;
                    if (inside) { keep[y * w + x] = true; glassMask[y * w + x] = false; }
                }
        }
        // pull the outline in by one pixel (the halo lives there), then soften it over a 3x3
        var core = new bool[n];
        for (int y = 1; y < h - 1; ++y)
            for (int x = 1; x < w - 1; ++x)
            {
                int i = y * w + x;
                core[i] = keep[i] && keep[i - 1] && keep[i + 1] && keep[i - w] && keep[i + w];
            }
        var alpha = new byte[n];
        for (int y = 1; y < h - 1; ++y)
            for (int x = 1; x < w - 1; ++x)
            {
                int i = y * w + x, s = 0;
                for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) if (core[i + dy * w + dx]) s++;
                alpha[i] = (byte)(s * 255 / 9);
            }
        // the spill band: within four pixels of the outside
        var dist = new byte[n]; qh = qt = 0;
        for (int i = 0; i < n; ++i) if (!core[i]) { dist[i] = 0; q[qt++] = i; } else dist[i] = 255;
        while (qh < qt)
        {
            int i = q[qh++], x = i % w, y = i / w, d = dist[i] + 1;
            if (d > 4) continue;
            void T(int j) { if (dist[j] > d) { dist[j] = (byte)d; q[qt++] = j; } }
            if (x > 0) T(i - 1); if (x < w - 1) T(i + 1); if (y > 0) T(i - w); if (y < h - 1) T(i + w);
        }
        var edge = new bool[n];
        if (!teal) for (int i = 0; i < n; ++i) edge[i] = alpha[i] > 0 && dist[i] <= 4;
        for (int i = 0; i < n; ++i) if (enclosed[i] && diff[i] < 38) glassMask[i] = true;
        lock (gate) { masks[file] = alpha; edges[file] = edge; glass[file] = glassMask; }
        return alpha;
    }

    /// <summary>The learned mask beside a photo (cars/x.jpg -> cars/x.mask.png), as 0..255 per pixel, or null.</summary>
    static byte[] LoadMask(string file, int w, int h)
    {
        var path = Path.Combine(AssetDir, Path.ChangeExtension(file, ".mask.png").Replace('/', Path.DirectorySeparatorChar));
        if (!File.Exists(path)) return null;
        using var src = new Bitmap(path);
        using var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(bmp)) { g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; g.DrawImage(src, 0, 0, w, h); }
        var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var row = new int[w]; var a = new byte[w * h];
        for (int y = 0; y < h; ++y) { Marshal.Copy(d.Scan0 + y * d.Stride, row, 0, w); for (int x = 0; x < w; ++x) a[y * w + x] = (byte)((row[x] >> 8) & 0xFF); }
        bmp.UnlockBits(d);
        return a;
    }

    /// <summary>Take the backdrop's cyan out of an edge pixel: green and blue are pulled down toward red by how much
    /// their common part rises above it.</summary>
    static (int r, int g, int b) Despill(int r, int g, int b)
    {
        int spill = Math.Min(g, b) - r;
        if (spill <= 0) return (r, g, b);
        return (r, g - (int)(spill * .85), b - (int)(spill * .85));
    }
}
