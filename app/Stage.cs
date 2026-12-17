using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// The photographic stage: the person's own car renders (one studio pose, nine bodies) are colour-graded to the
/// skin's paint exactly the way the OX8 hand-off describes — a hue turn of at most 42 degrees from the body's own
/// paint, a small saturation lift and a brightness lift — so a preset repaints a real photograph instead of a
/// drawing. Grading runs once per body + paint + size and is cached; small thumbnails are graded from a small copy
/// so a page of 24 cards never stalls the window.
/// </summary>
public static partial class Stage
{
    public sealed class Body
    {
        public string Name, File, About;
        public float Hue;     // the render's own paint hue, from the hand-off
        /// <summary>Where the trunk sits in the photograph (fractions of its width and height): the open lid, the sub
        /// box and the bumper under it. Only this part knocks and rattles with the 808.</summary>
        public RectangleF Trunk = new(.10f, .08f, .30f, .62f);
        /// <summary>The open door's speaker pod, for the STEREO DECK control.</summary>
        public PointF Door = new(.78f, .55f);
        /// <summary>The tyres measured on the photograph (centre and radii in its pixels): kept whole in the cut-out,
        /// and the line through their bottoms is where the studio floor starts.</summary>
        public (int cx, int cy, int rx, int ry)[] Wheels = Array.Empty<(int, int, int, int)>();
        /// <summary>Parts of the car the matte took for studio or floor (round 44: the person found the rocker under the
        /// doors missing on the box sedan and the wagon): areas of the photograph (its pixels) that are always car.</summary>
        public PointF[][] Keep = Array.Empty<PointF[]>();
        /// <summary>False for a car only the skins that name it drive (Theme.Car): the colour pick passes over it.</summary>
        public bool Auto = true;
        /// <summary>Where you see into the car (the STEREO DECK hotspot), as fractions of the photo; X below 0 = estimated from the door.</summary>
        public PointF Cabin = new(-1, -1);
        public Body(string name, string file, float hue, string about) { Name = name; File = file; Hue = hue; About = about; }
        public Body(string name, string file, float hue, string about, float tx, float ty, float tw, float th, float dx, float dy) : this(name, file, hue, about)
        { Trunk = new RectangleF(tx, ty, tw, th); Door = new PointF(dx, dy); }
        /// <summary>True when the trunk is on the right of the photograph (the truck's bed).</summary>
        public bool TrunkRight => Trunk.X + Trunk.Width / 2 > .5f;
    }

    // trunk rectangles and door pods read off each photograph (x, y, width, height as fractions)
    public static readonly Body[] Bodies =
    {
        new("BOX SEDAN",   "doors.jpg",    178, "1989 teal box sedan · wire rims · trunk sub wall", .10f, .09f, .30f, .54f, .77f, .52f) { Wheels = new[] { (830,488,96,108), (448,492,82,58), (1290,445,68,86) },
                                                                                                                         Keep = new[] { new PointF[] { new(900,455), new(1240,445), new(1240,470), new(1230,473), new(1080,497), new(930,509), new(900,509) } } },
        new("BOAT TAIL",   "cars/boat.jpg",  16, "burnt-orange 71 boat-tail coupe",                   .09f, .09f, .32f, .62f, .80f, .55f) { Wheels = new[] { (802,485,104,113), (465,482,80,53), (1268,445,74,68) } },
        new("FASTBACK",    "cars/fastback.jpg", 288, "blue-violet fastback muscle car",               .11f, .11f, .29f, .58f, .75f, .55f) { Wheels = new[] { (731,490,112,114), (452,487,74,53), (1272,415,78,86) } },
        new("MUSCLE SEDAN","cars/sedan.jpg",  356, "candy-red four-door · black vinyl roof",           .09f, .11f, .29f, .60f, .79f, .50f) { Wheels = new[] { (697,505,106,105), (425,495,78,52), (1292,423,82,78) } },
        // WIDEBODY and DONK: the door hangs open and the doorway shows the interior (round 44; the closed door painted
        // on the body was the extra one)
        // the convertible was taken out at the person's request (round 21): its themes now drive the other bodies
        new("WIDEBODY",    "cars/wide-open.jpg", 52, "yellow widebody restomod",                      .10f, .10f, .27f, .61f, .79f, .50f) { Wheels = new[] { (730,470,112,110), (435,485,85,45), (1290,405,72,85) },
                                                                                                                         Keep = new[] { new PointF[] { new(777,349), new(816,349), new(853,373), new(860,467), new(840,469), new(800,387), new(777,367) } } },
        new("DONK",        "cars/donk-open.jpg", 316, "magenta box sedan, lifted, four 15s",          .13f, .10f, .27f, .58f, .79f, .50f) { Wheels = new[] { (740,485,92,105), (455,492,85,53), (1220,450,70,70) } },
        new("WAGON",       "cars/wagon.jpg",  34, "copper 70s estate, sub wall under the tailgate",   .11f, .08f, .26f, .66f, .80f, .52f) { Wheels = new[] { (802,488,95,108), (510,497,80,48), (1275,440,66,62) },
                                                                                                                         Keep = new[] { new PointF[] { new(880,425), new(1240,410), new(1240,455), new(1200,456), new(910,496), new(880,496) } } },
        new("TRUCK",       "cars/truck.jpg", 190, "turquoise El Camino-style, four 15s in the bed",   .66f, .33f, .27f, .38f, .18f, .50f) { Wheels = new[] { (812,492,107,118), (335,478,70,68), (1160,505,90,57) } },
        // round 57: six new cars, ready cut-outs (PNG alpha) in the photographs' 7:3 frame, the same order as the
        // plug-in's bodies.txt (index 8-13); the new skins name their car, older skins never pick these by colour
        new("CROWN VIC",   "cars/vic.png",      220, "blue crown vic · open trunk · subs · open door",        .12f, .06f, .30f, .56f, .84f, .50f) { Auto = false, Cabin = new(.66f, .40f) },
        new("INTERCEPTOR", "cars/police.png",   120, "black-and-white interceptor · light bar · open trunk",  .11f, .13f, .28f, .53f, .72f, .52f) { Auto = false, Cabin = new(.67f, .36f) },
        new("SHARK CAMO",  "cars/shark.png",     65, "olive camo crown vic · shark teeth · push bar",        .67f, .20f, .24f, .55f, .69f, .56f) { Auto = false, Cabin = new(.60f, .38f) },
        new("PURPLE SLAB", "cars/purple.png",   279, "purple slab · open trunk · subs · open door",          .12f, .09f, .30f, .58f, .83f, .50f) { Auto = false, Cabin = new(.64f, .38f) },
        new("BLACK SUV",   "cars/suv.png",      120, "black SUV · tailgate subs · open door",                .13f, .10f, .24f, .56f, .80f, .50f) { Auto = false, Cabin = new(.69f, .40f) },
        new("SUBURBAN",    "cars/suburban.png", 353, "red suburban · tailgate subs · open door",             .10f, .08f, .27f, .62f, .80f, .56f) { Auto = false, Cabin = new(.71f, .46f) },
    };
    public static readonly Body Candy = new("CANDY 808", "candy.jpg", 0, "the painted candy car");

    /// <summary>
    /// The car a skin wears: every skin has its own. The candidates are the bodies whose own paint is close enough
    /// to the skin's colour to repaint believably (within 75 degrees, or any body for a grey or black skin); the
    /// skin's name then picks one of them, so two skins of the same colour still drive different cars.
    /// </summary>
    public static int ForTheme(string themeName, Color paint)
    {
        // a skin that names its car drives it (round 57: the new skins and the new cars)
        int ti = ThemeBank.IndexOf(themeName);
        if (ti >= 0 && ThemeBank.All[ti].Car >= 0 && ThemeBank.All[ti].Car < Bodies.Length) return ThemeBank.All[ti].Car;
        var (h, s, _) = Hsl(paint);
        var cands = new List<int>();
        for (int i = 0; i < Bodies.Length; ++i)
        {
            if (!Bodies[i].Auto) continue;
            double d = Math.Abs(((Bodies[i].Hue - h + 540) % 360) - 180);
            // the two teal cars were shot against a wall of their own colour, which shows through their glass:
            // they only wear teal skins, so the glass never turns another colour
            if (TealBody(Bodies[i])) { if (s >= .22 && d <= 35) cands.Add(i); continue; }
            if (s < .22 || d <= 75) cands.Add(i);
        }
        if (cands.Count == 0) return Pick(paint);
        uint hash = 2166136261;
        foreach (char c in themeName) hash = (hash ^ c) * 16777619;
        return cands[(int)(hash % (uint)cands.Count)];
    }

    static readonly Dictionary<string, Bitmap> src = new();
    static readonly Dictionary<string, Bitmap> small = new();
    static readonly Dictionary<string, Bitmap> graded = new();
    static readonly LinkedList<string> order = new();
    static readonly object gate = new();

    public static string AssetDir => Path.Combine(AppContext.BaseDirectory, "assets");

    static Bitmap Load(string file)
    {
        lock (gate)
        {
            if (src.TryGetValue(file, out var b)) return b;
            var path = Path.Combine(AssetDir, file.Replace('/', Path.DirectorySeparatorChar));
            b = new Bitmap(path);
            src[file] = b;
            return b;
        }
    }

    static Bitmap SmallOf(string file)
    {
        lock (gate)
        {
            if (small.TryGetValue(file, out var b)) return b;
            var full = Load(file);   // shared and cached: never disposed here
            int w = 340, h = Math.Max(1, full.Height * w / full.Width);
            b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
            using (var g = Graphics.FromImage(b)) { g.InterpolationMode = InterpolationMode.HighQualityBicubic; lock (full) g.DrawImage(full, 0, 0, w, h); }
            small[file] = b;
            return b;
        }
    }

    /// <summary>HSL of a colour: hue in degrees, saturation and lightness 0..1.</summary>
    public static (double h, double s, double l) Hsl(Color c)
    {
        double r = c.R / 255.0, g = c.G / 255.0, b = c.B / 255.0;
        double mx = Math.Max(r, Math.Max(g, b)), mn = Math.Min(r, Math.Min(g, b)), l = (mx + mn) / 2, h = 0, s = 0;
        if (mx > mn)
        {
            double d = mx - mn;
            s = l > .5 ? d / (2 - mx - mn) : d / (mx + mn);
            if (mx == r) h = (g - b) / d + (g < b ? 6 : 0);
            else if (mx == g) h = (b - r) / d + 2;
            else h = (r - g) / d + 4;
            h *= 60;
        }
        return (h, s, l);
    }

    static Color FromHsl(double h, double s, double l)
    {
        h = ((h % 360) + 360) % 360 / 360;
        s = Math.Clamp(s, 0, 1); l = Math.Clamp(l, 0, 1);
        double q = l < .5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
        double Ch(double t)
        {
            if (t < 0) t += 1; if (t > 1) t -= 1;
            if (t < 1.0 / 6) return p + (q - p) * 6 * t;
            if (t < .5) return q;
            if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
            return p;
        }
        return Color.FromArgb((int)(Ch(h + 1.0 / 3) * 255), (int)(Ch(h) * 255), (int)(Ch(h - 1.0 / 3) * 255));
    }

    /// <summary>The body whose own paint is nearest this paint hue; neutral paints keep the box sedan.</summary>
    public static int Pick(Color paint)
    {
        var (h, s, _) = Hsl(paint);
        if (s < .22) return 0;
        int best = 0; double bd = 999;
        for (int i = 0; i < Bodies.Length; ++i)
        {
            if (!Bodies[i].Auto) continue;
            double d = Math.Abs(((Bodies[i].Hue - h + 540) % 360) - 180);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    }

    /// <summary>The short hue turn the hand-off allows: never more than 42 degrees, so the studio stays believable.</summary>
    public static double HueShift(double paintHue, double bodyHue, double manual = 0)
    {
        double shift = ((paintHue - bodyHue + 540) % 360) - 180;
        return Math.Clamp(shift + manual, -60, 60);
    }

    static readonly string[] CandyWords = { "candy", "bubblegum", "toon", "kool", "mango", "sunday", "crayon", "banana", "peach", "jelly" };

    /// <summary>The render a skin wears on its theme card: the same car the stage drives for that skin.</summary>
    public static Body PickFor(string themeName, Color paint) => Bodies[ForTheme(themeName, paint)];

    /// <summary>A graded copy of a render at the given size. Cached (the four most recent are kept).</summary>
    public static Bitmap Grade(Body body, Color paint, double manualShift, int w, int h, bool tiny)
    {
        w = Math.Max(8, w); h = Math.Max(8, h);
        paint = Color.FromArgb(255, paint);
        string key = $"{body.File}|{paint.ToArgb()}|{(int)Math.Round(manualShift)}|{w}x{h}|{(tiny ? 1 : 0)}";
        lock (gate)
        {
            if (graded.TryGetValue(key, out var hit)) return hit;
        }

        var (ph, ps, pl) = Hsl(paint);
        double shift, sat, bri;
        if (ps < .22) { shift = manualShift * .4; sat = .96 + pl * .28; bri = 1.12 + pl * .16; }
        else
        {
            shift = HueShift(ph, body.Hue, manualShift);
            sat = .72 + ps * .55;
            bri = .98 + pl * .26;
        }

        var shared = tiny ? SmallOf(body.File) : Load(body.File);
        Bitmap source; lock (shared) source = (Bitmap)shared.Clone();
        var img = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(img))
        {
            g.InterpolationMode = tiny ? InterpolationMode.HighQualityBicubic : InterpolationMode.HighQualityBilinear;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            // cover the target, keeping the middle of the car
            double sc = Math.Max(w / (double)source.Width, h / (double)source.Height);
            int dw = (int)Math.Ceiling(source.Width * sc), dh = (int)Math.Ceiling(source.Height * sc);
            g.DrawImage(source, (w - dw) / 2, (h - dh) / 2, dw, dh);
        }
        source.Dispose();

        var data = img.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        int stride = data.Stride;
        var px = new int[Math.Abs(stride) * h / 4];
        Marshal.Copy(data.Scan0, px, 0, px.Length);
        int words = Math.Abs(stride) / 4;
        Parallel.For(0, h, y =>
        {
            int row = y * words;
            for (int x = 0; x < w; ++x)
            {
                int v = px[row + x];
                int b0 = v & 0xFF, g0 = (v >> 8) & 0xFF, r0 = (v >> 16) & 0xFF;
                var c = Color.FromArgb(r0, g0, b0);
                var (hh, ss, ll) = Hsl(c);
                // a gentle hue-only turn: the backdrop turns too, the way the styled photo would
                hh += shift;
                ss *= sat;
                double contrast = 1.14;
                ll = ((ll - .5) * contrast + .5) * bri;
                var o = FromHsl(hh, ss, ll);
                px[row + x] = unchecked((int)0xFF000000) | (o.R << 16) | (o.G << 8) | o.B;
            }
        });
        Marshal.Copy(px, 0, data.Scan0, px.Length);
        img.UnlockBits(data);

        lock (gate)
        {
            graded[key] = img; order.AddLast(key);
            // the cache is only trimmed, never disposed: another paint may still be drawing the picture
            while (order.Count > 16)
            {
                var old = order.First.Value; order.RemoveFirst();
                graded.Remove(old);
            }
        }
        return img;
    }

    /// <summary>The stage behind the sheets: the night-street render, graded to the skin and dimmed right down.</summary>
    public static Bitmap Backdrop(Color paint, double shift, int w, int h) =>
        Grade(new Body("STREET", "hero.jpg", 178, ""), paint, shift, w, h, false);

    // ------------------------------------------------------------------ the car on a scene

    static readonly Dictionary<string, byte[]> masks = new();
    static readonly Dictionary<string, bool[]> shades = new();   // mask pixels that are floor shadow, not car

    /// <summary>
    /// The car, cut out of its studio photograph. The backdrop is a smooth teal gradient with a polished floor;
    /// walking in from every border and following that gradient removes it, then a small opening rubs off the
    /// reflection wisps and only the largest piece (the car) is kept. The result is cached at full size per render.
    /// </summary>
    static byte[] MaskOf(string file)
    {
        lock (gate) if (masks.TryGetValue(file, out var cached)) return cached;

        var full = Load(file);   // cached: never disposed here
        int w = full.Width, h = full.Height, n = w * h;
        using var argb = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(argb)) lock (full) g.DrawImage(full, 0, 0, w, h);
        var data = argb.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var px = new int[n];
        Marshal.Copy(data.Scan0, px, 0, n);
        int stride = data.Stride;
        if (stride != w * 4)
        {
            // a padded stride: copy row by row
            for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * stride, px, y * w, w);
        }
        argb.UnlockBits(data);

        var bg = new bool[n];
        var q = new int[n];
        int qh = 0, qt = 0;
        void Push(int i) { if (!bg[i]) { bg[i] = true; q[qt++] = i; } }
        for (int x = 0; x < w; ++x) { Push(x); Push((h - 1) * w + x); }
        for (int y = 0; y < h; ++y) { Push(y * w); Push(y * w + w - 1); }
        while (qh < qt)
        {
            int i = q[qh++], x = i % w, y = i / w;
            int c = px[i], cb = c & 0xFF, cg = (c >> 8) & 0xFF, cr = (c >> 16) & 0xFF;
            if (x > 0) { int j = i - 1, v = px[j]; if (!bg[j] && Math.Abs((v & 0xFF) - cb) + Math.Abs(((v >> 8) & 0xFF) - cg) + Math.Abs(((v >> 16) & 0xFF) - cr) < 10) Push(j); }
            if (x < w - 1) { int j = i + 1, v = px[j]; if (!bg[j] && Math.Abs((v & 0xFF) - cb) + Math.Abs(((v >> 8) & 0xFF) - cg) + Math.Abs(((v >> 16) & 0xFF) - cr) < 10) Push(j); }
            if (y > 0) { int j = i - w, v = px[j]; if (!bg[j] && Math.Abs((v & 0xFF) - cb) + Math.Abs(((v >> 8) & 0xFF) - cg) + Math.Abs(((v >> 16) & 0xFF) - cr) < 10) Push(j); }
            if (y < h - 1) { int j = i + w, v = px[j]; if (!bg[j] && Math.Abs((v & 0xFF) - cb) + Math.Abs(((v >> 8) & 0xFF) - cg) + Math.Abs(((v >> 16) & 0xFF) - cr) < 10) Push(j); }
        }

        bool[] fg = new bool[n];
        for (int i = 0; i < n; ++i) fg[i] = !bg[i];
        // opening (disk r=3): erode then dilate
        var disk = new List<(int x, int y)>();
        for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) if (dx * dx + dy * dy <= 9) disk.Add((dx, dy));
        int[] ox = disk.Select(d => d.x).ToArray(), oy = disk.Select(d => d.y).ToArray();
        bool[] a = new bool[n], b = new bool[n];
        Array.Copy(fg, a, n);
        for (int pass = 0; pass < 1; ++pass)
        {
            Array.Copy(a, b, n);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    int i = y * w + x;
                    if (!a[i]) continue;
                    bool keep = true;
                    for (int k = 0; k < ox.Length; ++k)
                    {
                        int nx = x + ox[k], ny = y + oy[k];
                        if (nx < 0 || ny < 0 || nx >= w || ny >= h || !a[ny * w + nx]) { keep = false; break; }
                    }
                    b[i] = keep;
                }
            Array.Copy(b, a, n);
            // dilate
            Array.Clear(b);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    if (!a[y * w + x]) continue;
                    for (int k = 0; k < ox.Length; ++k)
                    {
                        int nx = x + ox[k], ny = y + oy[k];
                        if (nx >= 0 && ny >= 0 && nx < w && ny < h) b[ny * w + nx] = true;
                    }
                }
            Array.Copy(b, a, n);
        }
        // keep the largest piece: the car
        var seen = new bool[n];
        int bestStart = -1, bestCount = 0;
        for (int s = 0; s < n; ++s)
        {
            if (!a[s] || seen[s]) continue;
            int head = 0, tail = 0;
            q[tail++] = s; seen[s] = true;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                if (x > 0 && a[i - 1] && !seen[i - 1]) { seen[i - 1] = true; q[tail++] = i - 1; }
                if (x < w - 1 && a[i + 1] && !seen[i + 1]) { seen[i + 1] = true; q[tail++] = i + 1; }
                if (y > 0 && a[i - w] && !seen[i - w]) { seen[i - w] = true; q[tail++] = i - w; }
                if (y < h - 1 && a[i + w] && !seen[i + w]) { seen[i + w] = true; q[tail++] = i + w; }
            }
            if (tail > bestCount) { bestCount = tail; bestStart = s; }
        }
        var alpha = new byte[n];
        if (bestStart >= 0)
        {
            int head = 0, tail = 0;
            q[tail++] = bestStart;
            alpha[bestStart] = 255;
            while (head < tail)
            {
                int i = q[head++], x = i % w, y = i / w;
                void Take(int j) { if (a[j] && alpha[j] == 0) { alpha[j] = 255; q[tail++] = j; } }
                if (x > 0) Take(i - 1);
                if (x < w - 1) Take(i + 1);
                if (y > 0) Take(i - w);
                if (y < h - 1) Take(i + w);
            }
        }
        // grow the tyres back out of the kept car only (so dropped islands of floor never join it), then the soft
        // floor-shadow fringe beyond them, fading with distance
        var car = new bool[n];
        for (int i = 0; i < n; ++i) car[i] = alpha[i] == 255;
        var soft = RecoverTyres(px, car, w, h, q);
        for (int i = 0; i < n; ++i) if (car[i]) alpha[i] = 255;
        var shade = new bool[n];
        for (int i = 0; i < n; ++i) if (alpha[i] == 0 && soft[i] > 0) { alpha[i] = soft[i]; shade[i] = true; }
        lock (gate) { masks[file] = alpha; shades[file] = shade; }
        return alpha;
    }

    /// <summary>
    /// The gradient walk eats the bottom of black tyres where they meet the dark floor shadow, which left the car
    /// hovering. Rubber is near-black and colourless while the studio shadow keeps the backdrop's teal, so from the
    /// car's own pixels grow back into neighbouring dark, neutral pixels in the lower half of the picture.
    /// </summary>
    static byte[] RecoverTyres(int[] px, bool[] fg, int w, int h, int[] q)
    {
        int n = w * h, qh = 0, qt = 0;
        var dist = new ushort[n];
        int solid = Math.Max(4, h * 3 / 100), fade = Math.Max(solid + 4, h * 6 / 100);
        static bool Rubber(int c)
        {
            int b = c & 0xFF, g = (c >> 8) & 0xFF, r = (c >> 16) & 0xFF;
            int mx = Math.Max(r, Math.Max(g, b)), mn = Math.Min(r, Math.Min(g, b));
            return mx < 78 && mx - mn < 15;
        }
        int top = h * 45 / 100;
        var added = new bool[n];
        for (int y = top; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int i = y * w + x;
                if (fg[i]) q[qt++] = i;
            }
        while (qh < qt)
        {
            int i = q[qh++], x = i % w, y = i / w;
            int d = dist[i] + 1;
            if (d > fade) continue;
            void Try(int j, int jy)
            {
                if (jy < top || fg[j] || added[j] || !Rubber(px[j])) return;
                added[j] = true; dist[j] = (ushort)d; q[qt++] = j;
            }
            if (x > 0) Try(i - 1, y);
            if (x < w - 1) Try(i + 1, y);
            if (y > 0) Try(i - w, y - 1);
            if (y < h - 1) Try(i + w, y + 1);
        }
        // close to the car it's tyre (solid); further out it's the floor shadow, which fades away softly
        var soft = new byte[n];
        for (int i = 0; i < n; ++i)
        {
            if (!added[i]) continue;
            if (dist[i] <= solid) fg[i] = true;
            else { double f = 1 - (dist[i] - solid) / (double)(fade - solid); soft[i] = (byte)Math.Clamp(255.0 * f * f * .8, 0, 255); }
        }
        // blur the fringe so the photo's own hard shadow edge never shows
        int rad = Math.Max(2, h / 70);
        var tmp = new float[n];
        for (int y = 0; y < h; ++y)
        {
            float acc = 0; int row = y * w;
            for (int x = -rad; x < w; ++x)
            {
                if (x + rad < w) acc += soft[row + x + rad];
                if (x - rad - 1 >= 0) acc -= soft[row + x - rad - 1];
                if (x >= 0) tmp[row + x] = acc / (2 * rad + 1);
            }
        }
        for (int x = 0; x < w; ++x)
        {
            float acc = 0;
            for (int y = -rad; y < h; ++y)
            {
                if (y + rad < h) acc += tmp[(y + rad) * w + x];
                if (y - rad - 1 >= 0) acc -= tmp[(y - rad - 1) * w + x];
                if (y >= 0) soft[y * w + x] = (byte)Math.Clamp(acc / (2 * rad + 1), 0, 255);
            }
        }
        return soft;
    }

    /// <summary>A car cut from its photograph, graded to the paint and the scene's light. Transparent elsewhere.</summary>
    public static Bitmap CarCut(Body body, Color paint, double manualShift, int w, int h, Color cast, double castAmount)
    {
        w = Math.Max(16, w); h = Math.Max(16, h);
        paint = Color.FromArgb(255, paint);
        string key = $"cut|{body.File}|{paint.ToArgb()}|{(int)Math.Round(manualShift)}|{w}x{h}|{cast.ToArgb()}|{(int)(castAmount * 100)}";
        lock (gate) if (graded.TryGetValue(key, out var hit)) return hit;

        var alphaFull = Matte(body);
        bool[] edgeFull, glassFull; lock (gate) { edges.TryGetValue(body.File, out edgeFull); glass.TryGetValue(body.File, out glassFull); }
        var source = Load(body.File);   // cached: never disposed here
        var img = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(img))
        {
            g.InterpolationMode = InterpolationMode.HighQualityBilinear;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            double sc = Math.Max(w / (double)source.Width, h / (double)source.Height);
            int dw = (int)Math.Ceiling(source.Width * sc), dh = (int)Math.Ceiling(source.Height * sc);
            lock (source) g.DrawImage(source, (w - dw) / 2, (h - dh) / 2, dw, dh);
        }
        // the alpha mask, scaled the same way
        using (var maskFull = new Bitmap(source.Width, source.Height, PixelFormat.Format32bppArgb))
        {
            var md = maskFull.LockBits(new Rectangle(0, 0, maskFull.Width, maskFull.Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            var mrow = new int[maskFull.Width];
            for (int y = 0; y < maskFull.Height; ++y)
            {
                int rowBase = y * maskFull.Width;
                // blue = car; green 0 marks the edge band, whose backdrop spill is taken out
                for (int x = 0; x < maskFull.Width; ++x) { int al = alphaFull[rowBase + x]; mrow[x] = (al << 24) | (edgeFull != null && edgeFull[rowBase + x] ? 0x00FF00FF : 0x00FFFFFF) & (glassFull != null && glassFull[rowBase + x] ? 0x0000FFFF : 0x00FFFFFF); }
                Marshal.Copy(mrow, 0, md.Scan0 + y * md.Stride, maskFull.Width);
            }
            maskFull.UnlockBits(md);

            using var scaledMask = new Bitmap(w, h, PixelFormat.Format32bppArgb);
            using (var g = Graphics.FromImage(scaledMask))
            {
                g.InterpolationMode = InterpolationMode.HighQualityBilinear;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                double sc = Math.Max(w / (double)source.Width, h / (double)source.Height);
                int dw = (int)Math.Ceiling(source.Width * sc), dh = (int)Math.Ceiling(source.Height * sc);
                g.DrawImage(maskFull, (w - dw) / 2, (h - dh) / 2, dw, dh);
            }
            var data = img.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
            var mdata = scaledMask.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var px = new int[w * h];
            var mp = new int[w * h];
            for (int y = 0; y < h; ++y) { Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w); Marshal.Copy(mdata.Scan0 + y * mdata.Stride, mp, y * w, w); }
            var (ph, ps, pl) = Hsl(paint);
            bool neutral = ps < .22;
            double shift = manualShift * .4, sat, bri;
            if (neutral) { sat = .96 + pl * .28; bri = 1.12 + pl * .16; }
            else { sat = .72 + ps * .55; bri = .98 + pl * .26; }
            double cr2 = cast.R / 255.0, cg2 = cast.G / 255.0, cb2 = cast.B / 255.0;
            bool tealBody = TealBody(body);
            Parallel.For(0, h, y =>
            {
                for (int x = 0; x < w; ++x)
                {
                    int i = y * w + x;
                    int al = (mp[i] >> 24) & 0xFF;
                    if (al < 4) { px[i] = 0; continue; }
                    int v = px[i];
                    int b0 = v & 0xFF, g0 = (v >> 8) & 0xFF, r0 = (v >> 16) & 0xFF;
                    if (!tealBody)
                    {
                        // the studio's cyan, reflected in chrome and glass and caught at the outline, doesn't belong
                        // in another street: taken out fully at the edge and partly everywhere else
                        bool edgePx = ((mp[i] >> 8) & 0xFF) < 128;
                        int spill = Math.Min(g0, b0) - r0;
                        if (spill > 0) { double k0 = edgePx ? .85 : .5; g0 -= (int)(spill * k0); b0 -= (int)(spill * k0); }
                    }
                    if (((mp[i] >> 16) & 0xFF) < 128)
                    {
                        // a window: dark tinted glass with the photo's own reflections faintly in it
                        double lum = (r0 * .3 + g0 * .59 + b0 * .11) / 255;
                        int gr = (int)(10 + lum * 70), gg = (int)(13 + lum * 74), gb = (int)(18 + lum * 82);
                        px[i] = (Math.Min(255, al * 245 / 255) << 24) | (gr << 16) | (gg << 8) | gb;
                        continue;
                    }
                    var c = Color.FromArgb(r0, g0, b0);
                    var (hh, ss, ll) = Hsl(c);
                    if (neutral)
                    {
                        hh += shift; ss *= sat;
                    }
                    else
                    {
                        // re-paint only the body: pixels near the render's own paint hue take the skin's hue, while
                        // brown interiors, chrome and glass keep their own colour instead of turning with the paint
                        double d = ((hh - body.Hue + 540) % 360) - 180;
                        double prox = Math.Clamp(1 - Math.Abs(d) / 70.0, 0, 1);
                        prox = prox * prox * (3 - 2 * prox) * Math.Clamp((ss - .09) / .14, 0, 1);
                        double turn = ((ph + manualShift - hh + 540) % 360) - 180;
                        hh += turn * prox;
                        ss *= 1 + (sat - 1) * prox;
                    }
                    ll = ((ll - .5) * 1.14 + .5) * bri;
                    var o = FromHsl(hh, ss, ll);
                    double r1 = o.R, g1 = o.G, b1 = o.B;
                    // the scene's cast: strongest in the shadows, like a coloured room bouncing onto paint
                    double shade = .35 + .65 * (1 - ll);
                    double k = castAmount * Math.Clamp(shade, 0, 1);
                    r1 = r1 * (1 - k) + r1 * cr2 * k * 1.15;
                    g1 = g1 * (1 - k) + g1 * cg2 * k * 1.15;
                    b1 = b1 * (1 - k) + b1 * cb2 * k * 1.15;
                    px[i] = (al << 24) | (Math.Clamp((int)r1, 0, 255) << 16) | (Math.Clamp((int)g1, 0, 255) << 8) | Math.Clamp((int)b1, 0, 255);
                }
            });
            for (int y = 0; y < h; ++y) Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
            scaledMask.UnlockBits(mdata);
            img.UnlockBits(data);
        }

        lock (gate)
        {
            graded[key] = img; order.AddLast(key);
            while (order.Count > 16) { var old = order.First.Value; order.RemoveFirst(); graded.Remove(old); }
        }
        return img;
    }
}
