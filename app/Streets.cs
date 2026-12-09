using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>
/// The car's surroundings (round 19). Every skin parks its car outside at night in a place that fits its
/// name, like the person's two street photos: wet asphalt that mirrors the lights, fog, storefronts and lamps,
/// and depth of field behind the car. There is no separate scene control any more: the skin decides. There
/// are seven places (downtown, the hood, a store lot, the highway, a palm boulevard, the open road, a stadium
/// lot), five kinds of weather (wet, rain, snow, fog, clear), and decorations read from the skin's name
/// (holiday lights, lanterns, fireworks, pumpkins, palms, an aurora, planets...). Everything is drawn here from
/// shapes and light, with no photographs, signs, text or logos, then softened and grained to look like a lens.
/// </summary>
public static class Streets
{
    public enum Place { Downtown, Hood, StoreLot, Highway, Boulevard, OpenRoad, Stadium }
    public enum Weather { Wet, Rain, Snow, Fog, Clear }

    public sealed class Look
    {
        public Place Place; public Weather Weather; public string Deco = ""; public bool Dusk;
        public Color Neon1, Neon2;
        public string Name => Place switch
        {
            Place.Downtown => "DOWNTOWN", Place.Hood => "THE HOOD", Place.StoreLot => "STORE LOT", Place.Highway => "HIGHWAY",
            Place.Boulevard => "PALM BOULEVARD", Place.OpenRoad => "OPEN ROAD", _ => "STADIUM LOT",
        } + Weather switch { Weather.Rain => " · RAIN", Weather.Snow => " · SNOW", Weather.Fog => " · FOG", Weather.Clear => " · CLEAR", _ => " · WET" };
    }

    static bool Has(string s, params string[] words) => words.Any(w => s.Contains(w, StringComparison.OrdinalIgnoreCase));

    /// <summary>Where a skin parks, in what weather, with which decorations - read from its name and family.</summary>
    public static Look For(Theme t)
    {
        string n = t.Name, f = t.Family;
        var look = new Look { Neon1 = t.Accent, Neon2 = t.Accent2, Weather = Weather.Wet, Place = Place.Downtown };
        // places
        if (f == "Hood Cars" || Has(n, "Thanksgiving", "Juneteenth", "Father", "Mother", "Easter", "Kwanzaa", "Groundhog", "April", "Block Party", "Trap House", "Streetlight")) look.Place = Place.Hood;
        else if (f == "Food" || Has(n, "Boxing Day", "Concrete")) look.Place = Place.StoreLot;
        else if (f == "Sports" && !Has(n, "Surf", "Snowboard", "Volleyball", "Skate")) look.Place = Place.Stadium;
        else if (Has(n, "Surf", "Ocean", "Tropical", "Volleyball", "Cinco", "Water", "Mango", "Watermelon", "70s", "Synthwave", "Polaroid")) look.Place = Place.Boulevard;
        else if (f == "Nature" || f == "Space" || Has(n, "Earth", "Air", "Magma", "Volcano", "Snowboard", "Eclipse", "Comet", "Dream", "Zen")) look.Place = Place.OpenRoad;
        else if (Has(n, "Skyline", "Rooftop", "Motorsport", "Lightning", "Storm", "Speedrun", "Esports", "Y2K", "Platinum")) look.Place = Place.Highway;
        // weather
        if (Has(n, "Christmas", "Hanukkah", "Arctic", "Ice", "Snowboard", "Hockey", "Boxing Day", "New Year's Eve", "Aurora", "Lunar New")) look.Weather = Weather.Snow;
        else if (Has(n, "Rain", "Storm", "Noir", "90s VHS", "Lo-Fi", "Drill", "Subway", "Water", "Swamp")) look.Weather = Weather.Rain;
        else if (Has(n, "Halloween", "Smoke", "Dream", "Spooky", "Day of the Dead", "Dungeon", "Forest", "Midnight")) look.Weather = Weather.Fog;
        else if (look.Place is Place.OpenRoad or Place.Boulevard && !Has(n, "Ocean", "Rain")) look.Weather = Weather.Clear;
        look.Dusk = look.Place is Place.Boulevard or Place.OpenRoad && Has(n, "70s", "Desert", "Canyon", "Sunburst", "Mango", "Orange", "Volcano", "Synthwave", "Solar", "Tropical", "Surf", "Cinco", "Meadow");
        // decorations
        if (Has(n, "Christmas", "Hanukkah", "Kwanzaa", "Valentine", "Festival", "Block Party", "Diwali", "Easter", "Mardi Gras", "Juneteenth", "Mother", "Father")) look.Deco = "lights";
        if (Has(n, "Lunar New", "Lantern", "Diwali")) look.Deco = "lanterns";
        if (Has(n, "New Year", "Independence", "Starburst", "Supernova", "Cinco", "Juneteenth")) look.Deco += " fireworks";
        if (Has(n, "Halloween", "Day of the Dead", "Spooky", "Thanksgiving")) look.Deco += " pumpkins";
        if (Has(n, "Aurora", "Arctic")) look.Deco += " aurora";
        if (Has(n, "Saturn", "Mars", "Lunar", "Nebula", "Andromeda", "Black Hole", "Observatory", "Space Cadet", "Eclipse", "Comet", "Solar")) look.Deco += " planet";
        if (Has(n, "Desert", "Canyon", "Cinco")) look.Deco += " cactus";
        if (Has(n, "Forest", "Swamp", "Meadow", "Earth", "St Patrick")) look.Deco += " pines";
        if (Has(n, "Sakura")) look.Deco += " blossoms";
        if (Has(n, "Lightning", "Storm")) look.Deco += " lightning";
        if (Has(n, "Graffiti", "Concrete", "Neon Alley", "Comic", "Sketch")) look.Deco += " graffiti";
        if (Has(n, "Volcano", "Magma", "Fire", "Solar Flare")) look.Deco += " embers";
        return look;
    }

    /// <summary>The colour a place throws on the car's paint, and how much.</summary>
    public static (Color tint, double amount) Cast(Theme t)
    {
        var l = For(t);
        var city = l.Dusk ? Color.FromArgb(255, 255, 170, 120) : l.Place switch
        {
            Place.Highway or Place.Stadium => Color.FromArgb(255, 255, 196, 140),
            Place.StoreLot => Color.FromArgb(255, 190, 215, 255),
            Place.OpenRoad => Color.FromArgb(255, 150, 170, 230),
            _ => Mix(Color.FromArgb(255, 120, 200, 210), l.Neon1, .35),
        };
        return (city, l.Weather == Weather.Snow ? .16 : .24);
    }

    static readonly Dictionary<string, Bitmap> cache = new();
    static readonly LinkedList<string> order = new();
    static readonly object gate = new();

    public static Bitmap Render(Theme t, int w, int h, uint variant)
    {
        w = Math.Max(64, w); h = Math.Max(32, h);
        string key = $"{t.Name}|{w}x{h}|{variant}";
        lock (gate) if (cache.TryGetValue(key, out var hit)) return hit;
        var look = For(t);
        var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var lights = new List<(float x, float y, float r, Color c, float baseY)>();
        var rnd = new Random((int)(variant & 0x7fffffff));
        bool mirror = ((variant >> 4) & 1) == 1;
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            if (mirror) { g.TranslateTransform(w, 0); g.ScaleTransform(-1, 1); }
            var s = new Scene(g, w, h, look, rnd, lights);
            s.Sky();
            s.Far();
            s.Ground();      // the road and pavements first: the buildings and poles stand on them
            switch (look.Place)
            {
                case Place.Downtown: s.Downtown(); break;
                case Place.Hood: s.Hood(); break;
                case Place.StoreLot: s.StoreLot(); break;
                case Place.Highway: s.Highway(); break;
                case Place.Boulevard: s.Boulevard(); break;
                case Place.OpenRoad: s.OpenRoad(); break;
                default: s.Stadium(); break;
            }
            s.Reflections();
            s.Decorate();
            s.Atmosphere();
        }
        // the lens: the background sits out of focus behind the car, then grain and a vignette
        Soften(bmp, Math.Max(1, w / 1000));   // only a touch out of focus: the street should read, like the photos
        using (var g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            if (mirror) { g.TranslateTransform(w, 0); g.ScaleTransform(-1, 1); }
            foreach (var (x, y, r, c, _) in lights.Where(l => l.r > 0))
                Glow(g, x, y, r * 2.4f, r * 2.4f, c, .16);   // bloom after the blur, like a lens
            g.ResetTransform();
            using var path = new GraphicsPath();
            path.AddEllipse(-w * .25f, -h * .45f, w * 1.5f, h * 1.9f);
            using var pg = new PathGradientBrush(path) { CenterColor = Color.FromArgb(0, 0, 0, 0), SurroundColors = new[] { Color.FromArgb(150, 0, 0, 0) }, FocusScales = new PointF(.55f, .5f) };
            g.FillRectangle(pg, 0, 0, w, h);
        }
        Bloom(bmp);
        Grain(bmp, (int)variant);
        lock (gate)
        {
            cache[key] = bmp; order.AddLast(key);
            while (order.Count > 8) { cache.Remove(order.First.Value); order.RemoveFirst(); }
        }
        return bmp;
    }

    // ------------------------------------------------------------------ drawing helpers

    static Color Mix(Color a, Color b, double t) => Color.FromArgb(255,
        (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
    static Color Alpha(Color c, double a) => Color.FromArgb((int)Math.Clamp(a * 255, 0, 255), c);

    static void Glow(Graphics g, float cx, float cy, float rx, float ry, Color c, double a)
    {
        if (rx < .5f || ry < .5f || a <= 0) return;
        using var path = new GraphicsPath();
        path.AddEllipse(cx - rx, cy - ry, rx * 2, ry * 2);
        using var pg = new PathGradientBrush(path) { CenterColor = Alpha(c, a), SurroundColors = new[] { Alpha(c, 0) } };
        g.FillPath(pg, path);
    }

    static void VGrad(Graphics g, RectangleF r, params (float at, Color c)[] stops)
    {
        if (r.Width < 1 || r.Height < 1) return;
        using var br = new LinearGradientBrush(new RectangleF(r.X, r.Y - .5f, r.Width, r.Height + 1), stops[0].c, stops[^1].c, 90f)
        { InterpolationColors = new ColorBlend { Colors = stops.Select(s => s.c).ToArray(), Positions = stops.Select(s => s.at).ToArray() } };
        g.FillRectangle(br, r);
    }

    /// <summary>One scene being drawn: the camera looks down a street toward a vanishing point just above the
    /// car's middle (the car photos were shot at about belt height, so the horizon sits near half height).</summary>
    sealed class Scene
    {
        readonly Graphics g; readonly float w, h; readonly Look look; readonly Random rnd;
        readonly List<(float x, float y, float r, Color c, float baseY)> lights;
        readonly float vx, vy;          // vanishing point
        public Scene(Graphics g, int w, int h, Look look, Random rnd, List<(float, float, float, Color, float)> lights)
        { this.g = g; this.w = w; this.h = h; this.look = look; this.rnd = rnd; this.lights = lights; vx = w * (.46f + (float)rnd.NextDouble() * .08f); vy = h * .50f; }

        float R(float a, float b) => a + (float)rnd.NextDouble() * (b - a);
        Color Warm => Color.FromArgb(255, 255, 196, 128);
        Color Sodium => Color.FromArgb(255, 255, 168, 80);
        Color Cool => Color.FromArgb(255, 200, 225, 255);
        Color Fog => look.Weather == Weather.Snow ? Color.FromArgb(255, 150, 160, 180) : Mix(Color.FromArgb(255, 70, 90, 110), look.Neon1, .18);

        void Light(float x, float y, float r, Color c, float baseY, double a = .55)
        {
            Glow(g, x, y, r * 4, r * 4, c, a * .35);
            Glow(g, x, y, r * 1.6f, r * 1.6f, c, a);
            using (var b = new SolidBrush(Mix(c, Color.White, .6))) g.FillEllipse(b, x - r * .45f, y - r * .45f, r * .9f, r * .9f);
            lights.Add((x, y, r, c, baseY));
        }

        // a point on the ground plane: x across (-1 left kerb .. 1 right kerb scaled), z depth (1 near .. far)
        PointF Ground(float x, float z) => new(vx + (x * w * .62f) / z, vy + (h * .58f) / z);
        PointF Up(PointF p, float height, float z) => new(p.X, p.Y - height * h / z);

        public void Sky()
        {
            if (look.Dusk)
                VGrad(g, new RectangleF(0, 0, w, vy + 4), (0f, Color.FromArgb(255, 18, 14, 40)), (.45f, Color.FromArgb(255, 70, 34, 70)), (.8f, Color.FromArgb(255, 196, 84, 64)), (1f, Color.FromArgb(255, 255, 160, 96)));
            else
                VGrad(g, new RectangleF(0, 0, w, vy + 4), (0f, Color.FromArgb(255, 4, 6, 12)), (.55f, Color.FromArgb(255, 10, 14, 24)), (1f, Mix(Color.FromArgb(255, 44, 40, 48), look.Neon1, .12)));
            if (look.Weather == Weather.Clear || look.Place == Place.OpenRoad)
                using (var b = new SolidBrush(Color.FromArgb(150, 230, 236, 255)))
                    for (int i = 0; i < 90; ++i) { float x = R(0, w), y = R(0, vy * .8f), s = R(.6f, 1.6f); g.FillEllipse(b, x, y, s, s); }
            // the city's own light on low cloud
            Glow(g, vx, vy, w * .7f, h * .32f, look.Dusk ? Color.FromArgb(255, 255, 170, 110) : Mix(Warm, look.Neon1, .3), look.Dusk ? .35 : .22);
        }

        public void Far()
        {
            if (look.Place is Place.OpenRoad)
            {
                // ranges of hills, paler with distance
                for (int layer = 0; layer < 3; ++layer)
                {
                    var c = Mix(look.Dusk ? Color.FromArgb(255, 80, 40, 60) : Color.FromArgb(255, 16, 20, 32), Color.FromArgb(255, 4, 5, 9), layer * .35);
                    var pts = new List<PointF> { new(0, h) };
                    float baseY = vy - h * (.10f - layer * .035f), amp = h * (.10f - layer * .02f);
                    for (float x = 0; x <= w + 20; x += w / 18f) pts.Add(new PointF(x, baseY - amp * (float)(.5 + .5 * Math.Sin(x / w * 9 + layer * 2 + rnd.NextDouble()))));
                    pts.Add(new PointF(w, h));
                    using var b = new SolidBrush(c); g.FillPolygon(b, pts.ToArray());
                }
                return;
            }
            if (look.Place is Place.Boulevard)
            {
                // the sea at the end of the boulevard, a moon or the sun on it
                VGrad(g, new RectangleF(0, vy - h * .04f, w, h * .06f), (0f, look.Dusk ? Color.FromArgb(255, 120, 60, 70) : Color.FromArgb(255, 14, 22, 40)), (1f, Color.FromArgb(255, 8, 10, 18)));
                float mx = vx + w * .18f, my = vy - h * .2f;
                Glow(g, mx, my, h * .16f, h * .16f, look.Dusk ? Color.FromArgb(255, 255, 190, 120) : Color.FromArgb(255, 220, 228, 255), .5);
                using (var b = new SolidBrush(look.Dusk ? Color.FromArgb(255, 255, 214, 150) : Color.FromArgb(255, 236, 240, 255))) g.FillEllipse(b, mx - h * .04f, my - h * .04f, h * .08f, h * .08f);
                using (var p = new Pen(Color.FromArgb(70, 255, 230, 200), 1.2f)) for (int i = 0; i < 6; ++i) g.DrawLine(p, mx - R(4, 30), vy - h * .03f + i * 2.4f, mx + R(4, 30), vy - h * .03f + i * 2.4f);
            }
            // a skyline in the haze: blocks with a scatter of lit windows
            float x0 = -20;
            while (x0 < w + 20)
            {
                float bw = R(w * .03f, w * .08f), bh = R(h * .08f, look.Place == Place.Highway ? h * .42f : h * .26f);
                var body = Color.FromArgb(255, 12, 15, 24);
                using (var b = new SolidBrush(body)) g.FillRectangle(b, x0, vy - bh, bw, bh + 2);
                using (var lb = new SolidBrush(Color.FromArgb(160, 255, 214, 150)))
                    for (int k = 0; k < (int)(bw * bh / 90); ++k)
                        if (rnd.NextDouble() < .35) g.FillRectangle(lb, x0 + R(2, bw - 3), vy - bh + R(3, bh - 3), 1.3f, 1.6f);
                if (rnd.NextDouble() < .25) Light(x0 + bw / 2, vy - bh - 2, 1.2f, Color.FromArgb(255, 255, 70, 60), vy, .5);
                x0 += bw + R(0, w * .02f);
            }
            using (var fog = new SolidBrush(Alpha(Fog, .22))) g.FillRectangle(fog, 0, vy - h * .45f, w, h * .45f);
        }

        // ------------------------------------------------------------------ places

        /// <summary>Storefronts down both sides of a wet street, like the person's photos: tall brick and stone
        /// fronts, big warm shop windows with a room inside, lit sign boxes, upper floors with a few lit windows,
        /// LED and sodium lamps on the kerb, and every window's light spilling on the pavement.</summary>
        /// kind 0: downtown shops; 1: the hood (two-storey houses with porches); 2: a low-rise boulevard.
        public void Downtown(int kind = 0)
        {
            Color[] walls = kind == 1
                ? new[] { Color.FromArgb(255, 60, 58, 56), Color.FromArgb(255, 44, 50, 58), Color.FromArgb(255, 70, 60, 50), Color.FromArgb(255, 52, 46, 52) }
                : kind == 2
                ? new[] { Color.FromArgb(255, 90, 70, 78), Color.FromArgb(255, 60, 80, 86), Color.FromArgb(255, 96, 86, 70), Color.FromArgb(255, 70, 66, 90) }
                : new[] { Color.FromArgb(255, 58, 40, 36), Color.FromArgb(255, 46, 44, 46), Color.FromArgb(255, 70, 62, 56), Color.FromArgb(255, 34, 40, 46), Color.FromArgb(255, 52, 36, 34) };
            foreach (int side in new[] { -1, 1 })
            {
                float z = .85f; int n = 0;
                while (z < 16)
                {
                    float z2 = z * R(1.22f, 1.42f);
                    float X = side * 1.2f;
                    float floors = kind == 1 ? R(1.9f, 2.5f) : kind == 2 ? R(1.6f, 2.6f) : R(3.2f, 6.5f), fh = .31f, top = floors * fh;
                    if (kind == 1) X = side * 1.5f;
                    var a = Ground(X, z); var b = Ground(X, z2);
                    double fog = Math.Clamp((z - 1) / 9, 0, .8);
                    var wall = Mix(walls[rnd.Next(walls.Length)], Fog, fog);
                    var at = Up(a, top, z); var bt = Up(b, top, z2);
                    // the wall, lit warmly from the shop below and darker toward the roof
                    using (var br = new LinearGradientBrush(new RectangleF(Math.Min(a.X, b.X) - 1, Math.Min(at.Y, bt.Y) - 1, Math.Abs(b.X - a.X) + 2, Math.Max(a.Y, b.Y) - Math.Min(at.Y, bt.Y) + 2), Mix(wall, Color.Black, .55), Mix(wall, Warm, .18), 90f))
                        g.FillPolygon(br, new[] { a, b, bt, at });
                    // brick courses / stone joints: faint horizontal lines
                    using (var p = new Pen(Alpha(Color.Black, .18 * (1 - fog)), Math.Max(.6f, 1.2f / z)))
                        for (float hy = .05f; hy < top; hy += .045f) g.DrawLine(p, Up(a, hy, z), Up(b, hy, z2));
                    // a cornice at each floor and the roof
                    using (var p = new Pen(Alpha(Mix(wall, Color.Black, .5), .9), Math.Max(1, 3f / z)))
                        for (int fl = 1; fl <= (int)floors; ++fl) g.DrawLine(p, Up(a, .36f + (fl - 1) * fh, z), Up(b, .36f + (fl - 1) * fh, z2));
                    // pilasters between the bays
                    using (var p = new Pen(Alpha(Mix(wall, Color.Black, .35), .8), Math.Max(1, 5f / z)))
                        foreach (float t in new[] { 0f, .5f, 1f }) { var q = Lerp(a, b, t); float zz = z + (z2 - z) * t; g.DrawLine(p, q, Up(q, top, zz)); }

                    // the shop window: glass full of warm light, a room inside, a door in one bay
                    bool open = rnd.NextDouble() < (kind == 1 ? .6 : .82);
                    var shop = rnd.NextDouble() < .7 ? Color.FromArgb(255, 255, 214, 160) : rnd.NextDouble() < .5 ? Color.FromArgb(255, 220, 236, 255) : Mix(look.Neon2, Color.White, .45);
                    for (int bay = 0; bay < 2; ++bay)
                    {
                        float t0 = bay * .5f + (kind == 1 ? .12f : .04f), t1 = bay * .5f + (kind == 1 ? .34f : .46f);
                        var p0 = Lerp(a, b, t0); var p1 = Lerp(a, b, t1);
                        float z0 = z + (z2 - z) * t0, z1 = z + (z2 - z) * t1;
                        float wb = kind == 1 ? .10f : .04f, wt = kind == 1 ? .26f : .31f;
                        var w0 = Up(p0, wb, z0); var w1 = Up(p1, wb, z1); var w0t = Up(p0, wt, z0); var w1t = Up(p1, wt, z1);
                        var box = new RectangleF(Math.Min(w0.X, w1.X), Math.Min(w0t.Y, w1t.Y), Math.Abs(w1.X - w0.X) + 1, Math.Max(w0.Y, w1.Y) - Math.Min(w0t.Y, w1t.Y) + 1);
                        if (box.Width < .5f || box.Height < .5f) continue;
                        var glass = open ? Mix(shop, Fog, fog * .6) : Mix(Color.FromArgb(255, 30, 34, 44), Fog, fog);
                        using (var br = new LinearGradientBrush(box, Mix(glass, Color.White, open ? .25 : 0), Mix(glass, Color.Black, open ? .35 : .4), 90f))
                            g.FillPolygon(br, new[] { w0, w1, w1t, w0t });
                        if (open)
                        {
                            // inside: a ceiling light line, shelves and a figure or two in silhouette
                            using (var p = new Pen(Alpha(Color.White, .85 - fog * .4), Math.Max(.8f, 2.2f / z)))
                                g.DrawLine(p, Up(Lerp(p0, p1, .1f), .28f, z0), Up(Lerp(p0, p1, .9f), .28f, z1));
                            using (var sb = new SolidBrush(Alpha(Mix(shop, Color.Black, .62), .75 - fog * .4)))
                            {
                                for (int k = 0; k < 3; ++k)
                                {
                                    float tt = .15f + k * .3f; var q = Lerp(p0, p1, tt); float zz = z0 + (z1 - z0) * tt;
                                    var q2 = Lerp(p0, p1, tt + .12f);
                                    g.FillPolygon(sb, new[] { Up(q, .05f, zz), Up(q2, .05f, zz), Up(q2, .17f, zz), Up(q, .17f, zz) });
                                }
                                if (rnd.NextDouble() < .6)
                                {
                                    var q = Up(Lerp(p0, p1, R(.2f, .8f)), .05f, z0); float s2 = h * .1f / z0;
                                    g.FillEllipse(sb, q.X - s2 * .16f, q.Y - s2 * 1.18f, s2 * .32f, s2 * .3f);
                                    g.FillRectangle(sb, q.X - s2 * .2f, q.Y - s2 * .9f, s2 * .4f, s2 * .9f);
                                }
                            }
                            var c = Lerp(w0, w1t, .5f);
                            Glow(g, c.X, c.Y, box.Width * .9f + 6, box.Height * .9f + 6, shop, .32 - fog * .2);
                            // the spill on the pavement in front
                            var sp = Ground(side * 1.08f, z0 + (z1 - z0) * .5f);
                            Glow(g, sp.X, sp.Y, box.Width * 1.1f + 4, h * .05f / z0 + 2, shop, .30 - fog * .2);
                            lights.Add((c.X, c.Y, 0, shop, sp.Y));
                        }
                        // mullions
                        using (var p = new Pen(Alpha(Color.FromArgb(255, 16, 14, 14), .85), Math.Max(.8f, 2.6f / z)))
                        {
                            g.DrawLine(p, Lerp(w0, w1, .5f), Lerp(w0t, w1t, .5f));
                            g.DrawLine(p, Up(p0, .22f, z0), Up(p1, .22f, z1));
                        }
                    }
                    // the sign box over the window: back-lit or a neon tube (shapes only, never words)
                    if (kind == 1)
                    {
                        var ridge = Up(Lerp(a, b, .5f), top + .2f, (z + z2) / 2);
                        using (var br = new SolidBrush(Mix(Color.FromArgb(255, 20, 20, 24), Fog, fog))) g.FillPolygon(br, new[] { at, bt, ridge });
                        var porch = Up(Lerp(a, b, .5f), .27f, (z + z2) / 2);
                        Light(porch.X, porch.Y, Math.Max(1.2f, 4 / z), Warm, Ground(side * 1.05f, z).Y, .7);
                        // a front-yard tree
                        if (rnd.NextDouble() < .6)
                        {
                            var tf = Ground(side * 1.25f, z * 1.15f); var tt = Up(tf, .9f, z * 1.15f);
                            using (var p = new Pen(Color.FromArgb(255, 10, 10, 12), Math.Max(1, 3.4f / z))) g.DrawLine(p, tf, tt);
                            using var tb = new SolidBrush(Mix(Color.FromArgb(255, 10, 16, 14), Fog, fog * .7));
                            for (int k = 0; k < 6; ++k) { float rr = h * .14f / z; g.FillEllipse(tb, tt.X - rr + R(-rr * .6f, rr * .6f), tt.Y - rr * .8f + R(-rr * .5f, rr * .4f), rr * 1.6f, rr * 1.3f); }
                        }
                    }
                    else if (rnd.NextDouble() < .8)
                    {
                        var c = rnd.NextDouble() < .55 ? look.Neon1 : rnd.NextDouble() < .5 ? look.Neon2 : Color.FromArgb(255, 255, 150, 70);
                        float t0 = R(.08f, .3f), t1 = t0 + R(.3f, .5f);
                        var n1 = Up(Lerp(a, b, t0), .335f, z); var n2 = Up(Lerp(a, b, t1), .335f, z); var n1t = Up(Lerp(a, b, t0), .40f, z); var n2t = Up(Lerp(a, b, t1), .40f, z);
                        using (var br = new SolidBrush(Alpha(Mix(c, Color.White, .45), .95 - fog * .5))) g.FillPolygon(br, new[] { n1, n2, n2t, n1t });
                        var mid = Lerp(n1, n2t, .5f);
                        Glow(g, mid.X, mid.Y, Math.Abs(n2.X - n1.X) * .9f + 8, (n1.Y - n1t.Y) * 3 + 6, c, .5 - fog * .25);
                        lights.Add((mid.X, mid.Y, 0, c, Ground(side * 1.05f, z).Y));
                    }
                    // upper floors: tall windows, a few lit warm or TV-blue, the rest dark glass catching the street
                    for (int fl = 1; fl < (int)floors; ++fl)
                        for (int k = 0; k < (kind == 1 ? 3 : 5); ++k)
                        {
                            int nk = kind == 1 ? 3 : 5; float t0 = (k + .2f) / nk, t1 = (k + .72f) / nk, hy = .40f + (fl - 1) * fh + .05f, hy2 = hy + .17f;
                            var p0 = Lerp(a, b, t0); var p1 = Lerp(a, b, t1);
                            float zz0 = z + (z2 - z) * t0, zz1 = z + (z2 - z) * t1;
                            double roll = rnd.NextDouble();
                            var col = roll < .22 ? Mix(Warm, Fog, fog) : roll < .28 ? Mix(Color.FromArgb(255, 150, 190, 255), Fog, fog) : Mix(Color.FromArgb(255, 22, 26, 34), Fog, fog * .8);
                            using var lb = new SolidBrush(Alpha(col, roll < .28 ? .85 : .9));
                            g.FillPolygon(lb, new[] { Up(p0, hy, zz0), Up(p1, hy, zz1), Up(p1, hy2, zz1), Up(p0, hy2, zz0) });
                            if (roll < .28) { var cc = Up(Lerp(p0, p1, .5f), hy + .08f, zz0); Glow(g, cc.X, cc.Y, 10 / z + 2, 10 / z + 2, col, .25); }
                        }
                    // a lamp on the kerb every other building: an LED head (cool) or a sodium one (warm)
                    if (n++ % 2 == 0)
                    {
                        var foot = Ground(side * 1.0f, z * 1.08f);
                        var topP = Up(foot, kind == 1 ? .95f : 1.15f, z * 1.08f);
                        var arm = new PointF(topP.X - side * w * .05f / z, topP.Y + 2 / z);
                        using (var p = new Pen(Color.FromArgb(255, 12, 13, 15), Math.Max(1, 4.2f / z))) { g.DrawLine(p, foot, topP); g.DrawLine(p, topP, arm); }
                        var lc = rnd.NextDouble() < .55 ? Color.FromArgb(255, 150, 255, 230) : Sodium;
                        // the cone of light through the haze
                        using (var cone = new GraphicsPath())
                        {
                            cone.AddPolygon(new[] { arm, new PointF(arm.X - w * .09f / z, foot.Y), new PointF(arm.X + w * .09f / z, foot.Y) });
                            using var cb = new LinearGradientBrush(new RectangleF(arm.X - w * .2f / z, arm.Y, w * .4f / z + 1, foot.Y - arm.Y + 1), Alpha(lc, .16), Alpha(lc, .02), 90f);
                            g.FillPath(cb, cone);
                        }
                        Light(arm.X, arm.Y, Math.Max(1.6f, 8 / z), lc, foot.Y, .85);
                    }
                    if (kind == 2 && look.Place == Place.Boulevard)
                    {
                        // a palm on the kerb in front of each building
                        var foot = Ground(side * 1.05f, z * 1.2f); var tp = Up(foot, R(1.4f, 1.9f), z * 1.2f); var bend = new PointF(tp.X + side * w * .015f / z, tp.Y);
                        using (var p = new Pen(Color.FromArgb(255, 12, 10, 14), Math.Max(1, 5 / z))) g.DrawBezier(p, foot, Lerp(foot, tp, .4f), Lerp(foot, bend, .8f), bend);
                        using var fb = new SolidBrush(Color.FromArgb(255, 9, 10, 13));
                        for (int k = 0; k < 10; ++k)
                        {
                            double ang = k / 10.0 * Math.PI * 2;
                            float len = w * .085f / z, dx = (float)Math.Cos(ang) * len, dy = (float)Math.Sin(ang) * len * .4f + len * .28f;
                            g.FillPolygon(fb, new[] { bend, new PointF(bend.X + dx * .5f, bend.Y + dy * .3f - len * .12f), new PointF(bend.X + dx, bend.Y + dy), new PointF(bend.X + dx * .5f, bend.Y + dy * .3f + len * .05f) });
                        }
                    }
                    // now and then an alley: a dark gap before the next front
                    z = z2 * (rnd.NextDouble() < .15 ? 1.12f : 1f);
                }
            }
        }

        static PointF Lerp(PointF a, PointF b, float t) => new(a.X + (b.X - a.X) * t, a.Y + (b.Y - a.Y) * t);

        /// <summary>The hood: two-storey houses with porches, yard trees and lit windows down a quiet wet street.</summary>
        public void Hood() => Downtown(1);

        /// <summary>Outside a big store at night: the long lit front, lot poles and the parked cars.</summary>
        public void StoreLot()
        {
            float top = vy - h * .34f, bot = vy + h * .07f;
            using (var b = new SolidBrush(Color.FromArgb(255, 30, 34, 42))) g.FillRectangle(b, w * .04f, top, w * .92f, bot - top);
            VGrad(g, new RectangleF(w * .06f, top + h * .025f, w * .88f, h * .045f), (0f, Color.FromArgb(255, 180, 200, 230)), (1f, Color.FromArgb(255, 110, 140, 190)));
            Glow(g, w * .5f, top + h * .05f, w * .5f, h * .1f, Cool, .3);
            for (int i = 0; i < 12; ++i)
            {
                float x = w * (.07f + i * .072f);
                using var b = new SolidBrush(Alpha(i is 5 or 6 ? Color.FromArgb(255, 255, 240, 210) : Mix(Warm, Color.White, .3), i is 5 or 6 ? .95 : .6));
                g.FillRectangle(b, x, top + h * .1f, w * .055f, bot - top - h * .11f);
            }
            Glow(g, w * .5f, bot - h * .05f, w * .14f, h * .09f, Color.FromArgb(255, 255, 240, 210), .4);
            foreach (float fx in new[] { .12f, .32f, .68f, .88f })
            {
                float z = fx is .32f or .68f ? 3.2f : 1.9f;
                var foot = Ground((fx - .5f) * 2.6f, z); var t = Up(foot, .95f, z);
                using (var p = new Pen(Color.FromArgb(255, 16, 17, 20), Math.Max(1.2f, 4 / z))) g.DrawLine(p, foot, t);
                Light(t.X, t.Y, Math.Max(2, 7 / z), Cool, foot.Y, .8);
                // the cone of light on the lot
                using var cone = new GraphicsPath();
                cone.AddPolygon(new[] { t, new PointF(t.X - w * .08f / z * 2, foot.Y), new PointF(t.X + w * .08f / z * 2, foot.Y) });
                using var cb = new LinearGradientBrush(new RectangleF(t.X - w * .2f, t.Y, w * .4f, foot.Y - t.Y + 1), Alpha(Cool, .10), Alpha(Cool, 0), 90f);
                g.FillPath(cb, cone);
            }
            using (var b = new SolidBrush(Color.FromArgb(255, 10, 12, 16)))
                for (int i = 0; i < 6; ++i)
                {
                    var p = Ground(R(-2.2f, 2.2f), R(4, 7)); float cw = w * .05f, ch = h * .03f;
                    g.FillEllipse(b, p.X - cw / 2, p.Y - ch, cw, ch); g.FillEllipse(b, p.X - cw * .3f, p.Y - ch * 1.7f, cw * .6f, ch);
                    Light(p.X - cw * .35f, p.Y - ch * .5f, 1, Color.FromArgb(255, 255, 50, 40), p.Y, .5);
                }
        }

        /// <summary>A highway at night: barriers to the horizon, sodium lamps, an overhead gantry and the skyline.</summary>
        public void Highway()
        {
            foreach (int side in new[] { -1, 1 })
            {
                var a = Ground(side * 1.1f, 1); var b = Ground(side * 1.1f, 20);
                using (var br = new SolidBrush(Color.FromArgb(255, 40, 40, 44))) g.FillPolygon(br, new[] { a, b, Up(b, .06f, 20), Up(a, .06f, 1) });
                for (float z = 1.3f; z < 14; z *= 1.45f)
                {
                    var foot = Ground(side * 1.12f, z); var top = Up(foot, .95f, z); var arm = new PointF(top.X - side * w * .06f / z, top.Y);
                    using (var p = new Pen(Color.FromArgb(255, 20, 20, 24), Math.Max(1, 3.5f / z))) { g.DrawLine(p, foot, top); g.DrawLine(p, top, arm); }
                    Light(arm.X, arm.Y + 2 / z, Math.Max(1.2f, 7 / z), Sodium, foot.Y, .8);
                }
            }
            // the overhead gantry with blank green boards
            var g1 = Up(Ground(-1.3f, 3.2f), .95f, 3.2f); var g2 = Up(Ground(1.3f, 3.2f), .95f, 3.2f);
            using (var p = new Pen(Color.FromArgb(255, 30, 32, 36), 3)) g.DrawLine(p, g1, g2);
            using (var b = new SolidBrush(Color.FromArgb(255, 12, 70, 44)))
                foreach (float t in new[] { .2f, .55f }) { var c = Lerp(g1, g2, t); g.FillRectangle(b, c.X, c.Y, w * .11f, h * .06f); }
            // tail lights far ahead
            for (int i = 0; i < 6; ++i) { var p = Ground(R(-.6f, .6f), R(6, 18)); Light(p.X, p.Y - 2, 1.2f, Color.FromArgb(255, 255, 40, 40), p.Y, .6); }
        }

        /// <summary>Palms down a low-rise boulevard of pastel shops toward the sea (drawn in Far).</summary>
        public void Boulevard() => Downtown(2);

        /// <summary>The open road: hills or desert, a few roadside lamps, the line running to the horizon.</summary>
        public void OpenRoad()
        {
            foreach (int side in new[] { -1, 1 })
                for (float z = 1.6f; z < 12; z *= 1.9f)
                {
                    var foot = Ground(side * 1.2f, z); var top = Up(foot, .8f, z);
                    using (var p = new Pen(Color.FromArgb(255, 14, 14, 18), Math.Max(1, 3 / z))) g.DrawLine(p, foot, top);
                    Light(top.X - side * 4 / z, top.Y, Math.Max(1.2f, 5 / z), Sodium, foot.Y, .7);
                }
            // a lone roadside stop on one side: a canopy flooded with white light, a lit kiosk behind it
            int sd = rnd.NextDouble() < .5 ? -1 : 1;
            const float za = 1.7f, zb = 3.0f;
            var c0 = Ground(sd * 1.3f, za); var c1 = Ground(sd * 2.0f, zb);
            var t0 = Up(c0, .55f, za); var t1 = Up(c1, .55f, zb); var t0b = Up(c0, .62f, za); var t1b = Up(c1, .62f, zb);
            using (var br = new SolidBrush(Color.FromArgb(255, 210, 220, 230))) g.FillPolygon(br, new[] { t0, t1, t1b, t0b });
            using (var br = new SolidBrush(Alpha(Mix(look.Neon1, Color.White, .3), .9))) g.FillPolygon(br, new[] { Up(c0, .62f, za), Up(c1, .62f, zb), Up(c1, .645f, zb), Up(c0, .645f, za) });
            using (var p = new Pen(Color.FromArgb(255, 30, 32, 36), Math.Max(1.5f, 4 / 1.6f))) { g.DrawLine(p, Lerp(c0, c1, .2f), Up(Lerp(c0, c1, .2f), .55f, za + (zb - za) * .2f)); g.DrawLine(p, Lerp(c0, c1, .8f), Up(Lerp(c0, c1, .8f), .55f, za + (zb - za) * .8f)); }
            var mid = Lerp(t0, t1, .5f);
            using (var cone = new GraphicsPath())
            {
                cone.AddPolygon(new[] { t0, t1, c1, c0 });
                using var cb = new LinearGradientBrush(new RectangleF(Math.Min(c0.X, c1.X) - 2, Math.Min(t0.Y, t1.Y), Math.Abs(c1.X - c0.X) + 4, Math.Max(c0.Y, c1.Y) - Math.Min(t0.Y, t1.Y) + 1), Color.FromArgb(70, 230, 240, 255), Color.FromArgb(25, 230, 240, 255), 90f);
                g.FillPath(cb, cone);
            }
            Glow(g, mid.X, mid.Y + h * .05f, Math.Abs(t1.X - t0.X) * .9f, h * .16f, Color.FromArgb(255, 230, 240, 255), .45);
            Glow(g, mid.X, c0.Y, Math.Abs(t1.X - t0.X), h * .05f, Color.FromArgb(255, 230, 240, 255), .35);
            lights.Add((mid.X, mid.Y, 0, Color.FromArgb(255, 230, 240, 255), (c0.Y + c1.Y) / 2));
            const float zc = 3.3f, zd = 4.4f;
            var k0 = Ground(sd * 2.2f, zc); var k1 = Ground(sd * 2.8f, zd);
            using (var br = new SolidBrush(Color.FromArgb(255, 34, 32, 34))) g.FillPolygon(br, new[] { k0, k1, Up(k1, .4f, zd), Up(k0, .4f, zc) });
            using (var br = new SolidBrush(Color.FromArgb(230, 255, 214, 150))) g.FillPolygon(br, new[] { Up(k0, .05f, zc), Up(k1, .05f, zd), Up(k1, .28f, zd), Up(k0, .28f, zc) });
            var km = Up(Lerp(k0, k1, .5f), .17f, (zc + zd) / 2); Glow(g, km.X, km.Y, w * .06f, h * .08f, Warm, .4); lights.Add((km.X, km.Y, 0, Warm, k0.Y));
        }

        /// <summary>The lot outside a stadium: the bowl on the horizon ringed with floodlights, light towers close by.</summary>
        public void Stadium()
        {
            float cx = vx, top = vy - h * .24f;
            using (var b = new SolidBrush(Color.FromArgb(255, 18, 20, 28))) g.FillEllipse(b, cx - w * .3f, top, w * .6f, h * .3f);
            Glow(g, cx, top + h * .02f, w * .35f, h * .1f, Color.FromArgb(255, 230, 240, 255), .45);
            for (int i = 0; i < 14; ++i) Light(cx - w * .27f + i * w * .54f / 13, top + h * .01f + (float)Math.Abs(i - 6.5) * .6f, 1.6f, Cool, vy, .6);
            foreach (int side in new[] { -1, 1 })
            {
                var foot = Ground(side * 1.6f, 1.8f); var t = Up(foot, 1.4f, 1.8f);
                using (var p = new Pen(Color.FromArgb(255, 16, 16, 20), 3)) g.DrawLine(p, foot, t);
                for (int r = 0; r < 2; ++r) for (int c = 0; c < 4; ++c) Light(t.X - 12 + c * 8, t.Y + r * 7, 2.4f, Cool, foot.Y, .85);
            }
            using (var b = new SolidBrush(Color.FromArgb(255, 10, 12, 16)))
                for (int i = 0; i < 7; ++i) { var p = Ground(R(-2.4f, 2.4f), R(3.5f, 8)); g.FillEllipse(b, p.X - w * .025f, p.Y - h * .028f, w * .05f, h * .03f); }
            // the street to the stadium: low shops and bars on both sides
            Downtown(2);
        }

        // ------------------------------------------------------------------ the ground, its reflections, the air

        public void Ground()
        {
            var road = look.Place is Place.OpenRoad && look.Deco.Contains("cactus") ? Color.FromArgb(255, 30, 24, 22) : Color.FromArgb(255, 16, 20, 24);
            if (look.Weather == Weather.Snow) road = Color.FromArgb(255, 70, 74, 84);
            VGrad(g, new RectangleF(0, vy, w, h - vy), (0f, Mix(road, Fog, .55)), (.25f, road), (1f, Mix(road, Color.Black, .45)));
            // pavements along the buildings, and the kerb stones
            if (look.Place is Place.Downtown or Place.Hood or Place.Boulevard)
                foreach (int sd in new[] { -1, 1 })
                {
                    var pave = look.Weather == Weather.Snow ? Color.FromArgb(255, 200, 206, 216) : Color.FromArgb(255, 40, 41, 44);
                    using (var br = new SolidBrush(pave)) g.FillPolygon(br, new[] { Ground(sd * 1.0f, .5f), Ground(sd * 1.0f, 60), Ground(sd * 1.6f, 60), Ground(sd * 1.6f, .5f) });
                    using (var p = new Pen(Color.FromArgb(140, 120, 122, 126), 2f)) g.DrawLine(p, Ground(sd * 1.0f, .5f), Ground(sd * 1.0f, 60));
                    // paving joints
                    using (var p = new Pen(Color.FromArgb(40, 0, 0, 0), 1f))
                        for (float z = .6f; z < 20; z *= 1.18f) g.DrawLine(p, Ground(sd * 1.0f, z), Ground(sd * 1.6f, z));
                }
            // kerbs or verges and the lane marks, running to the vanishing point
            using (var p = new Pen(Color.FromArgb(look.Weather == Weather.Snow ? 160 : 70, 200, 200, 190), 1.4f))
                foreach (float x in new[] { -1f, 1f }) g.DrawLine(p, Ground(x, 1), Ground(x, 40));
            using (var p = new Pen(Color.FromArgb(150, 236, 210, 120), 2f))
                for (float z = 1.05f; z < 30; z *= 1.6f) g.DrawLine(p, Ground(0, z), Ground(0, z * 1.25f));
            if (look.Place == Place.StoreLot)
                using (var p = new Pen(Color.FromArgb(110, 230, 230, 230), 1.2f))
                    for (float x = -3; x <= 3; x += .45f) g.DrawLine(p, Ground(x, 1.6f), Ground(x, 2.6f));
            if (look.Weather == Weather.Snow)
            {
                // snow banked at the kerbs
                using var b = new SolidBrush(Color.FromArgb(220, 230, 236, 246));
                foreach (int s in new[] { -1, 1 }) g.FillPolygon(b, new[] { Ground(s * 1.0f, 1), Ground(s * 1.0f, 40), Ground(s * 1.3f, 40), Ground(s * 1.6f, 1) });
            }
        }

        /// <summary>Wet asphalt mirrors every light as long streaks straight down from where it stands (broken up
        /// by ripples), and the road carries a cool sheen, like the person's rainy street photos.</summary>
        public void Reflections()
        {
            if (look.Weather is Weather.Snow) return;
            double wet = look.Weather == Weather.Rain ? 1 : look.Weather == Weather.Clear ? .45 : .85;
            foreach (var (x, y, r, c, baseY) in lights.ToArray())
            {
                float top = Math.Max(vy + 1, baseY), len = (h - top) * (r > 0 ? 1f : .75f);
                if (len < 2) continue;
                // the mirrored height: a light high above the ground reflects further down
                float wid = Math.Max(2.5f, r > 0 ? r * 1.6f : Math.Min(14, (baseY - y) * .12f + 3));
                using (var br = new LinearGradientBrush(new RectangleF(x - wid * 2, top, wid * 4, len), Alpha(c, .22 * wet), Alpha(c, 0), 90f))
                    g.FillRectangle(br, x - wid * 2, top, wid * 4, len);
                for (int k = 0; k < 3; ++k)
                {
                    float dx = R(-wid * .6f, wid * .6f), lw = Math.Max(1, wid * R(.25f, .6f));
                    using var br = new LinearGradientBrush(new RectangleF(x + dx - lw, top, lw * 2, len), Alpha(Mix(c, Color.White, .3), .45 * wet), Alpha(c, 0), 90f);
                    g.FillRectangle(br, x + dx - lw / 2, top, lw, len * R(.5f, 1f));
                }
            }
            // ripples breaking the streaks: faint dark horizontal dashes on the near road
            using (var p = new Pen(Color.FromArgb(60, 0, 0, 0), 1))
                for (int i = 0; i < 220; ++i) { float yy = R(vy + h * .05f, h), xx = R(0, w), l = R(4, 24) * (yy - vy) / h; g.DrawLine(p, xx, yy, xx + l, yy); }
            // a cool sheen across the road
            using var sheen = new LinearGradientBrush(new RectangleF(0, vy, w, h - vy), Alpha(Mix(Color.FromArgb(255, 90, 200, 210), look.Neon1, .3), .14 * wet), Color.FromArgb(0, 0, 0, 0), 90f);
            g.FillRectangle(sheen, 0, vy, w, h - vy);
        }

        public void Decorate()
        {
            string d = look.Deco;
            if (d.Contains("aurora"))
                for (int k = 0; k < 4; ++k)
                {
                    var c = k % 2 == 0 ? Color.FromArgb(255, 80, 255, 170) : look.Neon2;
                    using var path = new GraphicsPath();
                    float y0 = h * (.08f + k * .05f);
                    path.AddBezier(0, y0 + h * .1f, w * .3f, y0 - h * .05f, w * .6f, y0 + h * .15f, w, y0);
                    using var p = new Pen(Alpha(c, .16), h * .06f); g.DrawPath(p, path);
                }
            if (d.Contains("planet"))
            {
                float px = w * .78f, py = h * .2f, pr = h * .11f;
                using (var path = new GraphicsPath()) { path.AddEllipse(px - pr, py - pr, pr * 2, pr * 2); using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(px - pr * .4f, py - pr * .4f), CenterColor = Mix(look.Neon1, Color.White, .4), SurroundColors = new[] { Mix(look.Neon1, Color.Black, .7) } }; g.FillPath(pg, path); }
                using (var p = new Pen(Alpha(Mix(look.Neon2, Color.White, .4), .6), 2)) g.DrawEllipse(p, px - pr * 1.8f, py - pr * .35f, pr * 3.6f, pr * .7f);
            }
            if (d.Contains("lights"))
                foreach (int side in new[] { -1, 1 })
                {
                    // strings of bulbs hung from the buildings across the street
                    var a = Up(Ground(side * 1.2f, 1.4f), .5f, 1.4f); var b = Up(Ground(-side * .3f, 6f), .5f, 6f);
                    for (int i = 0; i <= 22; ++i)
                    {
                        float t = i / 22f; var p = Lerp(a, b, t); p.Y += (float)Math.Sin(t * Math.PI) * h * .05f;
                        var c = (i % 3) switch { 0 => look.Neon1, 1 => look.Neon2, _ => Warm };
                        Glow(g, p.X, p.Y, 6, 6, c, .5);
                        using var br = new SolidBrush(Mix(c, Color.White, .5)); g.FillEllipse(br, p.X - 1.3f, p.Y - 1.3f, 2.6f, 2.6f);
                    }
                }
            if (d.Contains("lanterns"))
                for (int i = 0; i < 9; ++i)
                {
                    float x = R(w * .05f, w * .95f), y = R(h * .08f, h * .35f), s = R(5, 10);
                    Glow(g, x, y, s * 2.5f, s * 2.5f, Color.FromArgb(255, 255, 80, 40), .35);
                    using var br = new SolidBrush(Color.FromArgb(230, 255, 90, 50)); g.FillEllipse(br, x - s * .6f, y - s * .8f, s * 1.2f, s * 1.6f);
                }
            if (d.Contains("fireworks"))
                for (int k = 0; k < 3; ++k)
                {
                    float cx = R(w * .1f, w * .9f), cy = R(h * .06f, h * .25f), rr = R(h * .06f, h * .12f);
                    var c = k % 2 == 0 ? look.Neon1 : look.Neon2;
                    Glow(g, cx, cy, rr * 1.4f, rr * 1.4f, c, .2);
                    using var p = new Pen(Alpha(Mix(c, Color.White, .4), .8), 1.1f);
                    for (int i = 0; i < 18; ++i) { double an = i / 18.0 * Math.PI * 2; g.DrawLine(p, cx + (float)Math.Cos(an) * rr * .3f, cy + (float)Math.Sin(an) * rr * .3f, cx + (float)Math.Cos(an) * rr, cy + (float)Math.Sin(an) * rr); }
                }
            if (d.Contains("pumpkins"))
                foreach (int side in new[] { -1, 1 })
                    for (int i = 0; i < 3; ++i)
                    {
                        var p = Ground(side * (1.15f + i * .05f), 1.3f + i * .6f); float s = w * .02f / (1 + i * .5f);
                        Glow(g, p.X, p.Y - s * .5f, s * 2, s * 1.5f, Color.FromArgb(255, 255, 120, 20), .5);
                        using var br = new SolidBrush(Color.FromArgb(255, 230, 100, 20)); g.FillEllipse(br, p.X - s, p.Y - s, s * 2, s * 1.4f);
                        lights.Add((p.X, p.Y - s * .5f, 0, Color.FromArgb(255, 255, 120, 20), p.Y));
                    }
            if (d.Contains("cactus"))
                foreach (int side in new[] { -1, 1 })
                {
                    var p = Ground(side * 1.7f, 1.6f); float s = h * .22f;
                    using var b = new SolidBrush(Color.FromArgb(255, 14, 18, 14));
                    g.FillRectangle(b, p.X - s * .07f, p.Y - s, s * .14f, s); g.FillRectangle(b, p.X - s * .3f, p.Y - s * .7f, s * .1f, s * .3f); g.FillRectangle(b, p.X + s * .2f, p.Y - s * .8f, s * .1f, s * .35f);
                    g.FillRectangle(b, p.X - s * .3f, p.Y - s * .45f, s * .25f, s * .08f); g.FillRectangle(b, p.X + s * .05f, p.Y - s * .5f, s * .25f, s * .08f);
                }
            if (d.Contains("pines"))
                using (var b = new SolidBrush(Color.FromArgb(255, 8, 14, 12)))
                    for (int i = 0; i < 16; ++i)
                    {
                        int side = i % 2 == 0 ? -1 : 1; var p = Ground(side * R(1.3f, 2.4f), R(1.5f, 7)); float s = h * .5f / (1 + (p.Y < vy + h * .1f ? 2 : 0));
                        s *= (p.Y - vy) / (h * .4f) + .3f;
                        g.FillPolygon(b, new[] { new PointF(p.X, p.Y - s), new PointF(p.X - s * .28f, p.Y), new PointF(p.X + s * .28f, p.Y) });
                    }
            if (d.Contains("blossoms"))
                using (var b = new SolidBrush(Color.FromArgb(150, 255, 170, 200)))
                    for (int i = 0; i < 120; ++i) { float s = R(1, 3); g.FillEllipse(b, R(0, w), R(0, h), s, s * .7f); }
            if (d.Contains("lightning"))
            {
                var pts = new List<PointF> { new(R(w * .2f, w * .8f), 0) };
                for (int i = 0; i < 7; ++i) pts.Add(new PointF(pts[^1].X + R(-w * .04f, w * .04f), pts[^1].Y + h * .06f));
                Glow(g, pts[3].X, pts[3].Y, w * .2f, h * .3f, Color.FromArgb(255, 200, 210, 255), .25);
                using var p = new Pen(Color.FromArgb(230, 235, 240, 255), 1.6f); g.DrawLines(p, pts.ToArray());
            }
            if (d.Contains("graffiti"))
                foreach (int side in new[] { -1, 1 })
                    for (int i = 0; i < 3; ++i)
                    {
                        var a = Up(Ground(side * 1.25f, 1.2f + i * .5f), .06f, 1.2f + i * .5f);
                        using var p = new Pen(Alpha(i % 2 == 0 ? look.Neon1 : look.Neon2, .5), 3);
                        g.DrawBezier(p, a.X, a.Y, a.X + side * -20, a.Y - 20, a.X + side * -40, a.Y + 5, a.X + side * -60, a.Y - 10);
                    }
            if (d.Contains("embers"))
                for (int i = 0; i < 60; ++i) { float x = R(0, w), y = R(0, h * .8f); Glow(g, x, y, 3, 3, Color.FromArgb(255, 255, 120, 30), .6); }
        }

        public void Atmosphere()
        {
            // haze where the street meets the sky, thicker in fog and rain
            double thick = look.Weather switch { Weather.Fog => .55, Weather.Rain => .4, Weather.Snow => .35, Weather.Clear => .12, _ => .28 };
            Glow(g, vx, vy, w * .9f, h * .22f, Fog, thick);
            if (look.Weather == Weather.Fog)
                using (var b = new SolidBrush(Alpha(Fog, .22))) g.FillRectangle(b, 0, 0, w, h);
            if (look.Weather == Weather.Rain)
                using (var p = new Pen(Color.FromArgb(46, 210, 220, 235), 1))
                    for (int i = 0; i < 420; ++i) { float x = R(0, w), y = R(0, h), l = R(h * .02f, h * .06f); g.DrawLine(p, x, y, x - l * .12f, y + l); }
            if (look.Weather == Weather.Snow)
                using (var b = new SolidBrush(Color.FromArgb(200, 240, 244, 255)))
                    for (int i = 0; i < 260; ++i) { float s = R(1, 3.2f); g.FillEllipse(b, R(0, w), R(0, h), s, s); }
            // drizzle bokeh: a few soft discs in front of the far lights
            foreach (var (x, y, r, c, _) in lights.Where(l => l.r > 2).Take(12))
                Glow(g, x + R(-8, 8), y + R(-6, 6), r * 3, r * 3, c, .12);
        }
    }

    // ------------------------------------------------------------------ the lens

    /// <summary>Three box blurs of the given radius (close to a gaussian): the street sits out of focus.</summary>
    static void Soften(Bitmap bmp, int radius)
    {
        int w = bmp.Width, h = bmp.Height;
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        var px = new int[w * h];
        for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);
        var tmp = new int[w * h];
        for (int pass = 0; pass < 3; ++pass)
        {
            BoxH(px, tmp, w, h, radius);
            BoxV(tmp, px, w, h, radius);
        }
        for (int y = 0; y < h; ++y) Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
        bmp.UnlockBits(data);
    }

    static void BoxH(int[] src, int[] dst, int w, int h, int r)
    {
        Parallel.For(0, h, y =>
        {
            int row = y * w; long sa = 0, sr = 0, sg = 0, sb = 0; int n = 0;
            for (int x = -r; x < w; ++x)
            {
                if (x + r < w) { int c = src[row + x + r]; sa += (c >> 24) & 0xFF; sr += (c >> 16) & 0xFF; sg += (c >> 8) & 0xFF; sb += c & 0xFF; n++; }
                if (x - r - 1 >= 0) { int c = src[row + x - r - 1]; sa -= (c >> 24) & 0xFF; sr -= (c >> 16) & 0xFF; sg -= (c >> 8) & 0xFF; sb -= c & 0xFF; n--; }
                if (x >= 0) dst[row + x] = (int)((sa / n) << 24 | (sr / n) << 16 | (sg / n) << 8 | (sb / n));
            }
        });
    }

    static void BoxV(int[] src, int[] dst, int w, int h, int r)
    {
        Parallel.For(0, w, x =>
        {
            long sa = 0, sr = 0, sg = 0, sb = 0; int n = 0;
            for (int y = -r; y < h; ++y)
            {
                if (y + r < h) { int c = src[(y + r) * w + x]; sa += (c >> 24) & 0xFF; sr += (c >> 16) & 0xFF; sg += (c >> 8) & 0xFF; sb += c & 0xFF; n++; }
                if (y - r - 1 >= 0) { int c = src[(y - r - 1) * w + x]; sa -= (c >> 24) & 0xFF; sr -= (c >> 16) & 0xFF; sg -= (c >> 8) & 0xFF; sb -= c & 0xFF; n--; }
                if (y >= 0) dst[y * w + x] = (int)((sa / n) << 24 | (sr / n) << 16 | (sg / n) << 8 | (sb / n));
            }
        });
    }

    /// <summary>The lens's glow: the bright parts are blurred wide and added back (lights bleed into the haze),
    /// then a gentle grade cools the shadows toward teal and warms the highlights, like a night street photo.</summary>
    static void Bloom(Bitmap bmp)
    {
        int w = bmp.Width, h = bmp.Height, sw = Math.Max(8, w / 4), sh = Math.Max(4, h / 4);
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        var px = new int[w * h];
        for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);
        // bright pass at quarter size
        var small = new int[sw * sh];
        for (int y = 0; y < sh; ++y)
            for (int x = 0; x < sw; ++x)
            {
                int c = px[Math.Min(h - 1, y * 4) * w + Math.Min(w - 1, x * 4)];
                int r = (c >> 16) & 0xFF, gg = (c >> 8) & 0xFF, b = c & 0xFF;
                int lum = (r * 3 + gg * 6 + b) / 10, k = Math.Max(0, lum - 120);
                small[y * sw + x] = (int)(0xFF000000u | (uint)((r * k / 135) << 16 | (gg * k / 135) << 8 | (b * k / 135)));
            }
        var tmp = new int[sw * sh];
        int rad = Math.Max(2, sw / 40);
        for (int pass = 0; pass < 3; ++pass) { BoxH(small, tmp, sw, sh, rad); BoxV(tmp, small, sw, sh, rad); }
        Parallel.For(0, h, y =>
        {
            for (int x = 0; x < w; ++x)
            {
                int c = px[y * w + x], bl = small[Math.Min(sh - 1, y / 4) * sw + Math.Min(sw - 1, x / 4)];
                double r = ((c >> 16) & 0xFF) + ((bl >> 16) & 0xFF) * 1.1, gg = ((c >> 8) & 0xFF) + ((bl >> 8) & 0xFF) * 1.1, b = (c & 0xFF) + (bl & 0xFF) * 1.1;
                double lum = (r * .3 + gg * .6 + b * .1) / 255;
                // teal shadows, warm highlights
                double sh2 = Math.Clamp(1 - lum * 2.2, 0, 1), hi = Math.Clamp(lum * 1.6 - .5, 0, 1);
                r += -6 * sh2 + 10 * hi; gg += 3 * sh2 + 4 * hi; b += 7 * sh2 - 6 * hi;
                px[y * w + x] = (int)(0xFF000000u | (uint)(Math.Clamp((int)r, 0, 255) << 16 | Math.Clamp((int)gg, 0, 255) << 8 | Math.Clamp((int)b, 0, 255)));
            }
        });
        for (int y = 0; y < h; ++y) Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
        bmp.UnlockBits(data);
    }

    /// <summary>Film grain: a faint, even noise so the flat drawn areas read as a photograph.</summary>
    static void Grain(Bitmap bmp, int seed)
    {
        int w = bmp.Width, h = bmp.Height;
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadWrite, PixelFormat.Format32bppArgb);
        var px = new int[w * h];
        for (int y = 0; y < h; ++y) Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);
        var rnd = new Random(seed);
        for (int i = 0; i < px.Length; ++i)
        {
            int c = px[i], d = rnd.Next(-7, 8);
            int r = Math.Clamp(((c >> 16) & 0xFF) + d, 0, 255), g = Math.Clamp(((c >> 8) & 0xFF) + d, 0, 255), b = Math.Clamp((c & 0xFF) + d, 0, 255);
            px[i] = (int)(0xFF000000u | (uint)(r << 16 | g << 8 | b));
        }
        for (int y = 0; y < h; ++y) Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
        bmp.UnlockBits(data);
    }
}
