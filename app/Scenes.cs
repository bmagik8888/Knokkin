using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

namespace Subline;

/// <summary>
/// The four street scenes the person asked for, plus the studio: the hood at dusk, the club, the big-box lot
/// at night and the road at sunset. Each is drawn here from gradients, silhouettes and lights - no photographs,
/// no shop signs or logos - and tinted with the skin's accent so a theme and its street still belong together.
/// The stage paints a scene, a soft shadow where the car sits and then the car itself (Stage.CarCut) on top.
/// </summary>
public static class Scenes
{
    public sealed class Scene
    {
        public string Key, Name, About;
        public Scene(string key, string name, string about) { Key = key; Name = name; About = about; }
    }

    public static readonly Scene[] All =
    {
        new("hood",   "THE HOOD",   "a block at dusk - porch lights, street lamps, parked cars"),
        new("club",   "THE CLUB",   "neon beams, speaker stacks and a crowd on the floor"),
        new("lot",    "WALMART LOT","a big-box store at night - lit windows, poles, parking lines"),
        new("road",   "THE ROAD",   "a highway at sunset - hills, poles, tail lights and speed"),
        new("studio", "STUDIO",     "the clean studio the car was photographed in"),
    };

    static readonly Dictionary<string, Bitmap> cache = new();
    static readonly LinkedList<string> order = new();
    static readonly object gate = new();

    static string SceneFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "scenes.txt");
    static Dictionary<string, int> picks;

    static Dictionary<string, int> Picks
    {
        get
        {
            if (picks != null) return picks;
            picks = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
            try
            {
                if (File.Exists(SceneFile))
                    foreach (var line in File.ReadAllLines(SceneFile))
                    {
                        int eq = line.IndexOf('=');
                        if (eq <= 0) continue;
                        if (int.TryParse(line[(eq + 1)..].Trim(), out int i) && i >= 0 && i < All.Length)
                            picks[line[..eq].Trim()] = i;
                    }
            }
            catch { }
            return picks;
        }
    }

    /// <summary>The scene a skin wears by default: the family decides, with a couple of street-wise exceptions.</summary>
    public static int DefaultFor(string family, string name)
    {
        var n = name.ToLowerInvariant();
        switch (family)
        {
            case "Hood Cars": return 0;
            case "Urban": return n.Contains("corner") || n.Contains("gas") || n.Contains("store") || n.Contains("lot") ? 2 : 0;
            case "Music": return 1;
            case "Gaming": return 1;
            case "Retro": return 3;
            case "Nature": return 3;
            case "Space": return 3;
            case "Sports": return 2;
            case "Food": return 2;
            case "Cartoon": return 4;
            case "Elements": return 4;
            case "Studio": return 4;
            case "Holidays": return 0;
            default: return 0;
        }
    }

    public static int ForTheme(Theme t)
    {
        if (Picks.TryGetValue(t.Name, out int i)) return i;
        // hood cars, music and studio skins keep their family's street; every other skin picks its own
        if (t.Family is "Hood Cars" or "Music" or "Studio") return DefaultFor(t.Family, t.Name);
        return (int)(Hash(t.Name + "|scene") % 4);
    }

    public static uint Hash(string s)
    {
        uint h = 2166136261;
        foreach (char c in s) h = (h ^ c) * 16777619;
        h ^= h >> 15; h *= 0x2c1b3c6d; h ^= h >> 12;
        return h;
    }

    static readonly string[] Moods = { "CLEAR NIGHT", "BLUE HOUR", "GOLDEN HOUR", "RAIN", "FOG", "NEON" };

    /// <summary>The mood a skin's street is in for a given car (each skin and car pair has its own).</summary>
    public static string MoodName(uint variant) => Moods[variant % (uint)Moods.Length];

    public static void SetForTheme(string theme, int index)
    {
        Picks[theme] = Math.Clamp(index, 0, All.Length - 1);
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(SceneFile));
            File.WriteAllLines(SceneFile, Picks.Select(kv => $"{kv.Key}={kv.Value}"));
        }
        catch { }
    }

    /// <summary>The colour cast a scene throws on the paint, and how strongly.</summary>
    public static (Color tint, double amount) Cast(int scene)
    {
        switch (scene)
        {
            case 0: return (Color.FromArgb(255, 150, 110, 80), .22);
            case 1: return (Color.FromArgb(255, 190, 90, 200), .30);
            case 2: return (Color.FromArgb(255, 150, 190, 255), .20);
            case 3: return (Color.FromArgb(255, 255, 170, 120), .26);
            default: return (Color.FromArgb(255, 255, 255, 255), 0);
        }
    }

    static void VGradient(Graphics g, RectangleF r, params (float at, Color c)[] stops)
    {
        if (r.Width < 1 || r.Height < 1) return;
        using var br = new LinearGradientBrush(r, stops[0].c, stops[stops.Length - 1].c, 90f);
        var cb = new ColorBlend { Colors = stops.Select(s => s.c).ToArray(), Positions = stops.Select(s => Math.Clamp(s.at, 0, 1)).ToArray() };
        br.InterpolationColors = cb;
        g.FillRectangle(br, r);
    }

    static void Glow(Graphics g, float cx, float cy, float rx, float ry, Color c, double a)
    {
        if (rx < 1 || ry < 1) return;
        using var path = new GraphicsPath();
        path.AddEllipse(cx - rx, cy - ry, rx * 2, ry * 2);
        using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb((int)Math.Clamp(a * 255, 0, 255), c), SurroundColors = new[] { Color.FromArgb(0, c) } };
        g.FillPath(pg, path);
    }

    static void Noise(Graphics g, RectangleF r, int seed, int count, double a)
    {
        var rnd = new Random(seed);
        using var br = new SolidBrush(Color.FromArgb((int)(a * 255), Color.White));
        for (int i = 0; i < count; ++i)
            g.FillRectangle(br, r.X + (float)rnd.NextDouble() * r.Width, r.Y + (float)rnd.NextDouble() * r.Height, 1, 1);
    }

    public static Bitmap Render(int index, Color accent, Color accent2, bool lightSkin, int w, int h, uint variant = 0)
    {
        index = Math.Clamp(index, 0, All.Length - 1);
        w = Math.Max(32, w); h = Math.Max(16, h);
        string key = $"{index}|{accent.ToArgb()}|{accent2.ToArgb()}|{w}x{h}|{variant}";
        lock (gate) if (cache.TryGetValue(key, out var hit)) return hit;

        var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            var r = new RectangleF(0, 0, w, h);
            switch (index)
            {
                case 0: Hood(g, r, accent, accent2); break;
                case 1: Club(g, r, accent, accent2); break;
                case 2: Lot(g, r, accent, accent2); break;
                case 3: Road(g, r, accent, accent2); break;
                default: Studio(g, r, accent); break;
            }
            if (variant != 0) Personalise(g, bmp, r, index, accent, accent2, variant);
            // a soft skin tint over the far light, so the street and the paint agree
            using (var br = new LinearGradientBrush(r, Color.FromArgb(22, accent), Color.Transparent, 90f)) g.FillRectangle(br, r);
            // the floor shadow under the car (a wide soft pool; the car itself is painted later)
            Glow(g, w * .5f, h * .805f, w * .31f, h * .035f, Color.Black, .78);
            Glow(g, w * .43f, h * .815f, w * .20f, h * .03f, Color.Black, .58);
            Noise(g, r, 1701 + index * 77 + w, Math.Max(60, w * h / 1500), .045);
        }
        lock (gate)
        {
            cache[key] = bmp; order.AddLast(key);
            while (order.Count > 10) { cache.Remove(order.First.Value); order.RemoveFirst(); }
        }
        return bmp;
    }

    /// <summary>
    /// Make the street belong to one skin and one car: the variant (a hash of the skin's name and the car) may
    /// mirror the street, sets its mood (clear night, blue hour, golden hour, rain, fog or neon), tints the sky
    /// with its own hue and hangs its own lights, so no two skin-and-car pairs share a background.
    /// </summary>
    static void Personalise(Graphics g, Bitmap bmp, RectangleF r, int index, Color accent, Color accent2, uint v)
    {
        float w = r.Width, h = r.Height;
        var rnd = new Random((int)(v & 0x7fffffff));
        if (((v >> 4) & 1) == 1)
        {
            using var copy = (Bitmap)bmp.Clone();
            var st = g.Save();
            g.TranslateTransform(w, 0); g.ScaleTransform(-1, 1);
            g.DrawImage(copy, 0, 0, w, h);
            g.Restore(st);
        }
        // the sky's own hue
        var sky = HueColor((v >> 8) % 360, .55, .45);
        using (var br = new LinearGradientBrush(new RectangleF(0, 0, w, h * .62f), Color.FromArgb(46, sky), Color.FromArgb(0, sky), 90f))
            g.FillRectangle(br, 0, 0, w, h * .62f);
        switch (v % 6)
        {
            case 0:   // clear night: a darker sky, more stars
                using (var br = new LinearGradientBrush(new RectangleF(0, 0, w, h * .5f), Color.FromArgb(70, 0, 0, 0), Color.FromArgb(0, 0, 0, 0), 90f)) g.FillRectangle(br, 0, 0, w, h * .5f);
                using (var sb = new SolidBrush(Color.FromArgb(120, 230, 235, 255)))
                    for (int i = 0; i < 70; ++i) g.FillRectangle(sb, (float)rnd.NextDouble() * w, (float)rnd.NextDouble() * h * .32f, 1, 1);
                break;
            case 1:   // blue hour
                using (var br = new SolidBrush(Color.FromArgb(44, 40, 90, 210))) g.FillRectangle(br, 0, 0, w, h * .78f);
                Glow(g, w * .5f, h * .55f, w * .6f, h * .15f, Color.FromArgb(255, 120, 160, 255), .14);
                break;
            case 2:   // golden hour
                using (var br = new SolidBrush(Color.FromArgb(40, 255, 150, 60))) g.FillRectangle(br, 0, 0, w, h);
                Glow(g, w * (.2f + (float)rnd.NextDouble() * .6f), h * .6f, w * .45f, h * .2f, Color.FromArgb(255, 255, 180, 90), .30);
                break;
            case 3:   // rain: streaks and a wet sheen on the ground
                using (var pen = new Pen(Color.FromArgb(34, 215, 225, 240), Math.Max(1f, h * .0025f)))
                    for (int i = 0; i < 240; ++i)
                    {
                        float x = (float)rnd.NextDouble() * w, y = (float)rnd.NextDouble() * h, len = h * (.03f + (float)rnd.NextDouble() * .04f);
                        g.DrawLine(pen, x, y, x - len * .25f, y + len);
                    }
                using (var br = new LinearGradientBrush(new RectangleF(0, h * .74f, w, h * .26f), Color.FromArgb(40, 190, 205, 230), Color.FromArgb(0, 190, 205, 230), 90f))
                    g.FillRectangle(br, 0, h * .74f, w, h * .26f);
                break;
            case 4:   // fog along the horizon
                Glow(g, w * .5f, h * .66f, w * .75f, h * .16f, Color.FromArgb(255, 200, 205, 215), .26);
                Glow(g, w * .25f, h * .70f, w * .35f, h * .08f, Color.FromArgb(255, 210, 215, 225), .16);
                break;
            default:  // neon: the skin's colours wash the street
                Glow(g, w * .22f, h * .38f, w * .30f, h * .32f, accent, .22);
                Glow(g, w * .80f, h * .34f, w * .28f, h * .30f, accent2, .20);
                using (var pen = new Pen(Color.FromArgb(170, accent2), Math.Max(1.2f, h * .006f))) g.DrawLine(pen, w * .06f, h * .25f, w * .30f, h * .25f);
                using (var pen = new Pen(Color.FromArgb(170, accent), Math.Max(1.2f, h * .006f))) g.DrawLine(pen, w * .70f, h * .22f, w * .94f, h * .22f);
                break;
        }
        // the skin's own lights hung in the street
        int lights = 3 + rnd.Next(4);
        for (int i = 0; i < lights; ++i)
        {
            float x = w * (.04f + (float)rnd.NextDouble() * .92f), y = h * (.14f + (float)rnd.NextDouble() * .48f);
            var c = rnd.Next(3) switch { 0 => accent, 1 => accent2, _ => Color.FromArgb(255, 255, 200, 140) };
            Glow(g, x, y, w * (.03f + (float)rnd.NextDouble() * .05f), h * (.04f + (float)rnd.NextDouble() * .06f), c, .22 + rnd.NextDouble() * .2);
            using var lb = new SolidBrush(Color.FromArgb(220, Color.FromArgb(255, Math.Min(255, c.R + 60), Math.Min(255, c.G + 60), Math.Min(255, c.B + 60))));
            g.FillEllipse(lb, x - 1.5f, y - 1.5f, 3, 3);
        }
    }

    static Color HueColor(double hue, double s, double l)
    {
        double c = (1 - Math.Abs(2 * l - 1)) * s, hp = hue / 60, x = c * (1 - Math.Abs(hp % 2 - 1)), m = l - c / 2;
        (double r, double g, double b) = hp switch { < 1 => (c, x, 0d), < 2 => (x, c, 0d), < 3 => (0d, c, x), < 4 => (0d, x, c), < 5 => (x, 0d, c), _ => (c, 0d, x) };
        return Color.FromArgb(255, (int)((r + m) * 255), (int)((g + m) * 255), (int)((b + m) * 255));
    }

    // ------------------------------------------------------------------ the hood at dusk
    static void Hood(Graphics g, RectangleF r, Color accent, Color accent2)
    {
        float w = r.Width, h = r.Height;
        VGradient(g, r, (0f, Color.FromArgb(6, 8, 20)), (.40f, Color.FromArgb(16, 20, 44)), (.66f, Color.FromArgb(58, 34, 54)), (.78f, Color.FromArgb(38, 22, 32)), (1f, Color.FromArgb(7, 8, 13)));
        // stars
        var rnd = new Random(44);
        using (var sb = new SolidBrush(Color.FromArgb(90, 220, 225, 240)))
            for (int i = 0; i < 60; ++i)
            {
                float x = (float)rnd.NextDouble() * w, y = (float)rnd.NextDouble() * h * .30f;
                g.FillRectangle(sb, x, y, 1, 1);
            }
        // far city blocks
        for (int i = 0; i < 16; ++i)
        {
            float x = i * w / 16f, bw = w / 16f + 1;
            float bh = h * (.03f + .05f * (float)rnd.NextDouble());
            using var br = new SolidBrush(Color.FromArgb(255, 10, 13, 24));
            g.FillRectangle(br, x, h * .50f - bh, bw, bh);
            for (int k = 0; k < 4; ++k)
                if (rnd.NextDouble() < .45)
                {
                    using var wb = new SolidBrush(Color.FromArgb(150, 240, 190, 120));
                    g.FillRectangle(wb, x + 2 + (float)rnd.NextDouble() * (bw - 6), h * .50f - bh + 3 + (float)rnd.NextDouble() * (bh - 6), 1.4f, 1.4f);
                }
        }
        // horizon haze
        Glow(g, w * .55f, h * .55f, w * .55f, h * .18f, Color.FromArgb(255, 210, 130, 80), .30);
        // houses across the block
        float baseY = h * .655f;
        for (int i = 0; i < 7; ++i)
        {
            float x = -w * .02f + i * w / 6.6f;
            float bw = w / 7.4f, bh = h * (.12f + .05f * (i % 3));
            var body = Color.FromArgb(255, 36 + i % 3 * 8, 40 + i % 2 * 8, 58 + i % 4 * 7);
            using (var br = new SolidBrush(body)) g.FillRectangle(br, x, baseY - bh, bw, bh);
            // pitched roof
            using (var br = new SolidBrush(Color.FromArgb(255, 18, 21, 33)))
                g.FillPolygon(br, new[] { new PointF(x - bw * .04f, baseY - bh + 1), new PointF(x + bw * .5f, baseY - bh - h * .055f), new PointF(x + bw * 1.04f, baseY - bh + 1) });
            // porch light and a lit window
            Glow(g, x + bw * .78f, baseY - bh * .42f, w * .05f, h * .07f, Color.FromArgb(255, 255, 190, 110), .42);
            using (var wb = new SolidBrush(Color.FromArgb(235, 255, 205, 135))) g.FillRectangle(wb, x + bw * .70f, baseY - bh * .46f, bw * .09f, bh * .18f);
            if (i % 2 == 0) { using var wb2 = new SolidBrush(Color.FromArgb(170, 195, 215, 245)); g.FillRectangle(wb2, x + bw * .20f, baseY - bh * .55f, bw * .14f, bh * .2f); }
            if (i % 3 == 1) { using var wb3 = new SolidBrush(Color.FromArgb(200, 255, 215, 150)); g.FillRectangle(wb3, x + bw * .40f, baseY - bh * .38f, bw * .10f, bh * .16f); }
        }
        // a parked silhouette at the curb, far left
        using (var sb = new SolidBrush(Color.FromArgb(255, 6, 8, 14)))
        {
            g.FillEllipse(sb, w * .015f, h * .70f, w * .055f, h * .035f);
            g.FillEllipse(sb, w * .90f, h * .705f, w * .06f, h * .035f);
        }
        // sidewalk and curb
        VGradient(g, new RectangleF(0, h * .655f, w, h * .085f), (0f, Color.FromArgb(38, 40, 46)), (1f, Color.FromArgb(22, 24, 30)));
        using (var br = new SolidBrush(Color.FromArgb(255, 56, 56, 62))) g.FillRectangle(br, 0, h * .737f, w, 1.2f);
        // asphalt
        VGradient(g, new RectangleF(0, h * .738f, w, h * .262f), (0f, Color.FromArgb(19, 21, 27)), (.55f, Color.FromArgb(10, 11, 16)), (1f, Color.FromArgb(5, 6, 9)));
        // lane line at the right, catching the lamps
        using (var pen = new Pen(Color.FromArgb(120, 220, 190, 130), Math.Max(1.2f, h * .008f)))
            g.DrawLine(pen, w * .885f, h * .86f, w * .965f, h * 1.02f);
        // street lamps
        foreach (var fx in new[] { .085f, .915f })
        {
            float x = w * fx;
            using (var pen = new Pen(Color.FromArgb(255, 16, 18, 24), Math.Max(1.4f, w * .004f))) g.DrawLine(pen, x, h * .30f, x, h * .74f);
            using (var pen = new Pen(Color.FromArgb(255, 20, 22, 28), Math.Max(1.4f, w * .004f))) g.DrawLine(pen, x, h * .30f, x + (fx < .5f ? w * .05f : -w * .05f), h * .30f);
            float lx = x + (fx < .5f ? w * .05f : -w * .05f);
            Glow(g, lx, h * .30f, w * .10f, h * .16f, Color.FromArgb(255, 255, 190, 120), .55);
            using (var lb = new SolidBrush(Color.FromArgb(255, 255, 220, 160))) g.FillEllipse(lb, lx - w * .005f, h * .295f, w * .010f, h * .012f);
            // the lamp's wash on the asphalt
            Glow(g, lx, h * .82f, w * .16f, h * .07f, Color.FromArgb(255, 240, 170, 110), .16);
        }
        // tree silhouettes at both shoulders
        foreach (var (fx, dir) in new[] { (.02f, 1f), (.98f, -1f) })
        {
            float x = w * fx;
            using var pen = new Pen(Color.FromArgb(255, 7, 9, 14), Math.Max(1.5f, w * .006f));
            g.DrawLine(pen, x, h * .72f, x, h * .40f);
            using var tb = new SolidBrush(Color.FromArgb(255, 9, 12, 18));
            for (int i = 0; i < 7; ++i)
                g.FillEllipse(tb, x + dir * (w * .015f + i * w * .006f) - w * .035f, h * (.36f + (i % 3) * .035f), w * .08f, h * .09f);
        }
        // puddles with the lamps in them
        using (var pb = new SolidBrush(Color.FromArgb(110, 18, 20, 28))) g.FillEllipse(pb, w * .06f, h * .875f, w * .16f, h * .03f);
        Glow(g, w * .145f, h * .885f, w * .07f, h * .02f, Color.FromArgb(255, 230, 165, 105), .16);
        Glow(g, w * .55f, h * .61f, w * .38f, h * .10f, accent, .06);
    }

    // ------------------------------------------------------------------ the club
    static void Club(Graphics g, RectangleF r, Color accent, Color accent2)
    {
        float w = r.Width, h = r.Height;
        VGradient(g, r, (0f, Color.FromArgb(5, 3, 8)), (.55f, Color.FromArgb(14, 7, 20)), (1f, Color.FromArgb(6, 4, 9)));
        // back wall wash
        Glow(g, w * .5f, h * .34f, w * .55f, h * .5f, accent, .10);
        Glow(g, w * .18f, h * .28f, w * .3f, h * .4f, accent2, .08);
        // ceiling truss
        using (var pen = new Pen(Color.FromArgb(70, 120, 120, 140), Math.Max(1f, h * .004f)))
        {
            g.DrawLine(pen, 0, h * .105f, w, h * .105f);
            for (int i = 0; i < 9; ++i) g.DrawLine(pen, w * i / 8f, h * .105f, w * (i + .5f) / 8f, h * .16f);
        }
        // light beams from the rig
        var beams = new[] { (.50f, -.30f, accent, .12), (.50f, .28f, accent2, .10), (.32f, -.52f, Color.White, .05), (.68f, .50f, accent, .08), (.50f, .02f, Color.White, .07) };
        foreach (var (fx, ang, col, al) in beams)
        {
            var st = g.Save();
            g.TranslateTransform(w * fx, h * .10f);
            g.RotateTransform((float)(ang * 90));
            using var path = new GraphicsPath();
            path.AddPolygon(new[] { new PointF(-w * .02f, 0), new PointF(w * .02f, 0), new PointF(w * .16f, h * .95f), new PointF(-w * .16f, h * .95f) });
            using var br = new LinearGradientBrush(new RectangleF(-w * .16f, 0, w * .32f, h), Color.FromArgb((int)(al * 255), col), Color.FromArgb(0, col), 90f);
            g.FillPath(br, path);
            g.Restore(st);
        }
        // bokeh
        var rnd = new Random(7);
        for (int i = 0; i < 26; ++i)
        {
            float x = (float)rnd.NextDouble() * w, y = h * (.05f + (float)rnd.NextDouble() * .6f), rad = h * (.008f + (float)rnd.NextDouble() * .02f);
            var c = rnd.NextDouble() < .5 ? accent : accent2;
            Glow(g, x, y, rad, rad, c, .10 + rnd.NextDouble() * .20);
        }
        // speaker stacks at the wings
        foreach (var fx in new[] { .045f, .955f })
        {
            float x = w * fx, bw = w * .075f;
            using (var sb = new SolidBrush(Color.FromArgb(255, 9, 9, 12))) g.FillRectangle(sb, x - bw / 2, h * .35f, bw, h * .38f);
            for (int k = 0; k < 3; ++k)
            {
                float cy = h * (.42f + k * .09f);
                using (var pen = new Pen(Color.FromArgb(90, 90, 90, 105), Math.Max(1f, h * .006f))) g.DrawEllipse(pen, x - bw * .32f, cy - bw * .22f, bw * .64f, bw * .44f);
                using (var cb = new SolidBrush(Color.FromArgb(255, 20, 20, 26))) g.FillEllipse(cb, x - bw * .24f, cy - bw * .17f, bw * .48f, bw * .34f);
            }
        }
        // neon strip across the back
        using (var pen = new Pen(Color.FromArgb(170, accent), Math.Max(1.4f, h * .006f))) g.DrawLine(pen, w * .07f, h * .335f, w * .93f, h * .335f);
        using (var pen = new Pen(Color.FromArgb(90, accent2), Math.Max(1f, h * .004f))) g.DrawLine(pen, w * .07f, h * .345f, w * .93f, h * .345f);
        // crowd: heads and shoulders along the bottom
        var cr = new Random(19);
        for (int i = 0; i < 22; ++i)
        {
            float x = (float)cr.NextDouble() * w, y = h * (.79f + (float)cr.NextDouble() * .11f), rad = h * (.018f + (float)cr.NextDouble() * .016f);
            using var sb = new SolidBrush(Color.FromArgb(255, 4 + cr.Next(6), 4 + cr.Next(5), 8 + cr.Next(8)));
            g.FillEllipse(sb, x - rad, y - rad, rad * 2, rad * 2);
            using var body = new SolidBrush(Color.FromArgb(255, 5 + cr.Next(6), 5 + cr.Next(5), 9 + cr.Next(8)));
            g.FillEllipse(body, x - rad * 1.8f, y + rad * .5f, rad * 3.6f, rad * 2.2f);
        }
        // floor: dark and wet, neon smeared across it
        VGradient(g, new RectangleF(0, h * .74f, w, h * .26f), (0f, Color.FromArgb(18, 8, 20)), (1f, Color.FromArgb(4, 3, 7)));
        using (var pen = new Pen(Color.FromArgb(45, accent), Math.Max(1.6f, h * .008f))) g.DrawLine(pen, w * .2f, h * .80f, w * .8f, h * .86f);
        Glow(g, w * .5f, h * .78f, w * .4f, h * .06f, accent, .10);
        Glow(g, w * .12f, h * .5f, w * .06f, h * .2f, accent2, .12);
    }

    // ------------------------------------------------------------------ the big-box lot at night
    static void Lot(Graphics g, RectangleF r, Color accent, Color accent2)
    {
        float w = r.Width, h = r.Height;
        VGradient(g, r, (0f, Color.FromArgb(3, 5, 12)), (.5f, Color.FromArgb(7, 12, 24)), (1f, Color.FromArgb(4, 6, 11)));
        // stars above the lot lights
        var rnd = new Random(93);
        using (var sb = new SolidBrush(Color.FromArgb(70, 210, 225, 245)))
            for (int i = 0; i < 40; ++i) g.FillRectangle(sb, (float)rnd.NextDouble() * w, (float)rnd.NextDouble() * h * .22f, 1, 1);
        // the store: long low facade with a lit sign band
        float sx = w * .055f, sw = w * .89f, sy = h * .20f, sh = h * .43f;
        using (var br = new SolidBrush(Color.FromArgb(255, 17, 23, 34))) g.FillRectangle(br, sx, sy, sw, sh);
        using (var br = new SolidBrush(Color.FromArgb(255, 11, 15, 23))) g.FillRectangle(br, sx, sy, sw, h * .04f);
        // sign band: cool white light, generic
        var band = new RectangleF(sx + w * .015f, sy + h * .035f, sw - w * .03f, h * .085f);
        using (var br = new LinearGradientBrush(band, Color.FromArgb(255, 205, 225, 245), Color.FromArgb(255, 140, 175, 215), 90f)) g.FillRectangle(br, band);
        using (var br = new SolidBrush(Color.FromArgb(210, 40, 70, 110)))
            for (int i = 0; i < 4; ++i) g.FillRectangle(br, band.X + band.Width * (.12f + i * .21f), band.Y + band.Height * .38f, band.Width * .11f, band.Height * .22f);
        Glow(g, band.X + band.Width / 2, band.Y + band.Height / 2, band.Width * .6f, band.Height * 1.5f, Color.FromArgb(255, 190, 215, 245), .30);
        // window bays and lit doors
        for (int i = 0; i < 11; ++i)
        {
            float x = sx + w * .02f + i * (sw - w * .04f) / 11f;
            using var br = new SolidBrush(Color.FromArgb(255, 32, 42, 56));
            g.FillRectangle(br, x, sy + h * .145f, (sw - w * .04f) / 11f - w * .006f, sh - h * .18f);
            using var lb = new SolidBrush(Color.FromArgb(140 + (i % 3) * 30, 225, 205, 170));
            g.FillRectangle(lb, x + 1, sy + h * .155f, (sw - w * .04f) / 11f - w * .008f, sh - h * .20f);
            if (i is 5 or 6)
            {
                Glow(g, x + (sw - w * .04f) / 22f, sy + h * .33f, w * .04f, h * .10f, Color.FromArgb(255, 230, 210, 170), .25);
            }
        }
        // columns along the walkway
        for (int i = 0; i < 9; ++i)
        {
            float x = sx + i * sw / 8f;
            using var br = new SolidBrush(Color.FromArgb(255, 12, 16, 24));
            g.FillRectangle(br, x - w * .004f, sy + h * .13f, w * .008f, sh - h * .13f);
        }
        // canopy line
        using (var br = new SolidBrush(Color.FromArgb(255, 9, 12, 18))) g.FillRectangle(br, sx - w * .01f, sy + h * .125f, sw + w * .02f, h * .025f);
        // bollards near the doors
        using (var bb = new SolidBrush(Color.FromArgb(255, 30, 34, 42)))
            foreach (var fx in new[] { .16f, .38f, .60f, .82f }) g.FillRectangle(bb, w * fx, h * .58f, w * .006f, h * .035f);
        // the lot floor
        VGradient(g, new RectangleF(0, h * .63f, w, h * .37f), (0f, Color.FromArgb(16, 20, 28)), (.5f, Color.FromArgb(9, 11, 17)), (1f, Color.FromArgb(4, 5, 9)));
        // parking lines in perspective
        using (var pen = new Pen(Color.FromArgb(110, 210, 210, 220), Math.Max(1f, h * .006f)))
        {
            for (int i = -2; i <= 7; ++i)
            {
                float topx = w * (.5f + i * .075f), botx = w * (.5f + i * .17f);
                g.DrawLine(pen, topx, h * .655f, botx, h * 1.02f);
            }
        }
        // light poles with white heads
        foreach (var fx in new[] { .10f, .50f, .90f })
        {
            float x = w * fx;
            using (var pen = new Pen(Color.FromArgb(255, 16, 19, 25), Math.Max(1.6f, w * .004f))) g.DrawLine(pen, x, h * .18f, x, h * .62f);
            Glow(g, x, h * .175f, w * .09f, h * .12f, Color.FromArgb(255, 225, 235, 255), .45);
            using (var lb = new SolidBrush(Color.FromArgb(255, 245, 250, 255))) g.FillEllipse(lb, x - w * .007f, h * .168f, w * .014f, h * .012f);
            Glow(g, x, h * .78f, w * .12f, h * .05f, Color.FromArgb(255, 220, 235, 255), .10);
        }
        // far parked cars
        var cr = new Random(31);
        for (int i = 0; i < 5; ++i)
        {
            float x = w * (.08f + i * .20f), y = h * .635f;
            using var cb = new SolidBrush(Color.FromArgb(255, 10 + cr.Next(8), 12 + cr.Next(8), 18 + cr.Next(10)));
            g.FillEllipse(cb, x, y - h * .025f, w * .075f, h * .035f);
            g.FillEllipse(cb, x + w * .012f, y - h * .045f, w * .048f, h * .03f);
        }
        // wet reflections under the sign
        Glow(g, w * .5f, h * .78f, w * .34f, h * .05f, accent2, .05);
        Glow(g, w * .5f, h * .665f, w * .42f, h * .035f, Color.FromArgb(255, 160, 200, 255), .07);
    }

    // ------------------------------------------------------------------ the road at sunset
    static void Road(Graphics g, RectangleF r, Color accent, Color accent2)
    {
        float w = r.Width, h = r.Height;
        VGradient(g, r, (0f, Color.FromArgb(24, 14, 44)), (.35f, Color.FromArgb(76, 30, 58)), (.58f, Color.FromArgb(190, 82, 58)), (.70f, Color.FromArgb(244, 150, 82)), (.76f, Color.FromArgb(255, 203, 130)), (.80f, Color.FromArgb(96, 60, 52)), (1f, Color.FromArgb(10, 9, 14)));
        // sun
        Glow(g, w * .735f, h * .705f, w * .16f, h * .22f, Color.FromArgb(255, 255, 200, 120), .65);
        using (var sb = new SolidBrush(Color.FromArgb(255, 255, 230, 170))) g.FillEllipse(sb, w * .715f, h * .69f, w * .04f, h * .045f);
        // hills
        using (var hb = new SolidBrush(Color.FromArgb(255, 48, 30, 44)))
        {
            var pts = new List<PointF> { new(0, h * .76f) };
            var rnd = new Random(5);
            for (float x = 0; x <= w; x += w / 14f) pts.Add(new PointF(x, h * (.735f - (float)rnd.NextDouble() * .06f)));
            pts.Add(new PointF(w, h * .76f));
            g.FillPolygon(hb, pts.ToArray());
        }
        using (var hb = new SolidBrush(Color.FromArgb(255, 24, 16, 26)))
            g.FillPolygon(hb, new[] { new PointF(0, h * .78f), new PointF(w * .18f, h * .735f), new PointF(w * .4f, h * .775f), new PointF(w * .62f, h * .73f), new PointF(w * .86f, h * .778f), new PointF(w, h * .74f), new PointF(w, h * .80f), new PointF(0, h * .80f) });
        // treeline
        using (var tb = new SolidBrush(Color.FromArgb(255, 12, 10, 16)))
            for (int i = 0; i < 26; ++i) g.FillEllipse(tb, w * i / 25f - w * .02f, h * (.735f + (i % 3) * .012f), w * .05f, h * .06f);
        // highway
        VGradient(g, new RectangleF(0, h * .79f, w, h * .21f), (0f, Color.FromArgb(26, 24, 30)), (.3f, Color.FromArgb(16, 15, 20)), (1f, Color.FromArgb(6, 6, 9)));
        // lane lines running to the horizon
        using (var pen = new Pen(Color.FromArgb(150, 245, 225, 180), Math.Max(1.2f, h * .008f)))
        {
            g.DrawLine(pen, w * .14f, h * 1.02f, w * .405f, h * .795f);
            g.DrawLine(pen, w * .86f, h * 1.02f, w * .595f, h * .795f);
            for (int i = 0; i < 4; ++i)
            {
                float y0 = h * (.84f + i * .045f), y1 = y0 + h * .018f;
                float x0 = w * (.5f - .045f + i * .004f), x1 = w * (.5f - .095f + i * .022f);
                g.DrawLine(pen, x0 - w * .02f, y0, x1 - w * .02f, y1);
            }
        }
        // poles and wires on the right
        for (int i = 0; i < 4; ++i)
        {
            float x = w * (.80f + i * .055f), top = h * (.44f - i * .015f), bot = h * (.80f + i * .01f);
            using var pen = new Pen(Color.FromArgb(255, 18, 14, 20), Math.Max(1.3f, w * .0035f));
            g.DrawLine(pen, x, top, x, bot);
            g.DrawLine(pen, x - w * .015f, top + h * .035f, x + w * .015f, top + h * .035f);
        }
        // street lamps, warm
        foreach (var (fx, fy) in new[] { (.06f, .60f), (.94f, .56f) })
        {
            float x = w * fx;
            using (var pen = new Pen(Color.FromArgb(255, 16, 13, 18), Math.Max(1.4f, w * .004f))) g.DrawLine(pen, x, h * .30f, x, h * .80f);
            Glow(g, x, h * .30f, w * .10f, h * .14f, Color.FromArgb(255, 255, 190, 120), .40);
            using (var lb = new SolidBrush(Color.FromArgb(255, 255, 220, 160))) g.FillEllipse(lb, x - w * .006f, h * .295f, w * .012f, h * .012f);
            Glow(g, x, h * .82f, w * .13f, h * .05f, Color.FromArgb(255, 240, 170, 110), .12);
        }
        // a little neon on the far left
        using (var pen = new Pen(Color.FromArgb(150, accent), Math.Max(1.2f, h * .005f))) g.DrawLine(pen, w * .015f, h * .68f, w * .07f, h * .68f);
        Glow(g, w * .04f, h * .68f, w * .06f, h * .06f, accent, .20);
        // speed streaks
        using (var pen = new Pen(Color.FromArgb(45, 255, 235, 210), Math.Max(1f, h * .004f)))
            for (int i = 0; i < 9; ++i)
            {
                float y = h * (.855f + (i % 5) * .026f);
                g.DrawLine(pen, w * (.02f + i * .09f), y, w * (.12f + i * .09f), y);
            }
        Glow(g, w * .5f, h * .78f, w * .5f, h * .06f, Color.FromArgb(255, 255, 170, 110), .14);
    }

    // ------------------------------------------------------------------ the studio (the original stage)
    static void Studio(Graphics g, RectangleF r, Color accent)
    {
        float w = r.Width, h = r.Height;
        VGradient(g, r, (0f, Color.FromArgb(9, 22, 26)), (.55f, Color.FromArgb(11, 26, 30)), (.62f, Color.FromArgb(8, 16, 20)), (1f, Color.FromArgb(4, 6, 9)));
        Glow(g, w * .5f, h * .30f, w * .55f, h * .55f, Color.FromArgb(255, 70, 150, 150), .10);
        // a polished floor line
        using (var br = new LinearGradientBrush(new RectangleF(0, h * .62f, w, h * .38f), Color.FromArgb(20, 255, 255, 255), Color.FromArgb(0, 255, 255, 255), 90f)) g.FillRectangle(br, 0, h * .62f, w, h * .38f);
        using (var pen = new Pen(Color.FromArgb(40, 220, 245, 245), 1f)) g.DrawLine(pen, 0, h * .62f, w, h * .62f);
        Glow(g, w * .5f, h * .805f, w * .3f, h * .05f, Color.Black, .55);
        Glow(g, w * .5f, h * .55f, w * .4f, h * .18f, accent, .05);
    }
}
