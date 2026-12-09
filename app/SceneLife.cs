using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// The street keeps moving after the photograph is drawn: snow falls in three depths and is carried by a gusting
/// wind; rain falls as long streaks with fast near drops and slow far ones, and rings spread where it lands; fog
/// slides past in bands; a clear night has motes in the lamplight.
///
/// Every drop is placed from its index and the clock, so nothing is stored between frames and the scene never
/// repeats on a short cycle. Each drop travels over a span that starts and ends outside the stage, so it enters and
/// leaves off screen: no drop pops in at an edge. Small drops are drawn without anti-aliasing, because at this
/// size the eye cannot tell and the fill is cheaper.
/// </summary>
public static class SceneLife
{
    static float Hash(int i)
    {
        unchecked
        {
            uint x = (uint)i * 2654435761u;
            x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
            return (x & 0xffffff) / 16777216f;
        }
    }

    /// <summary>A value folded into [0, span). The caller offsets it so the wrap happens off screen.</summary>
    static float Wrap(float v, float span) => ((v % span) + span) % span;

    // drops per frame, from the stage's area: few enough that a frame stays light on a large window
    static int SnowCount(RectangleF r) => Math.Clamp((int)(r.Width * r.Height / 2200), 30, 240);
    static int RainCount(RectangleF r) => Math.Clamp((int)(r.Width * r.Height / 2600), 24, 190);

    /// <summary>One flat fill at a given opacity. A gradient here costs more than every drop of rain together.</summary>
    static void Fill(Graphics g, RectangleF r, Color c, float alpha)
    {
        if (alpha <= 0.004f) return;
        using var br = new SolidBrush(Color.FromArgb((int)(255 * Math.Clamp(alpha, 0, 1)), c));
        g.FillRectangle(br, r);
    }

    static Color Mix(Color a, Color b, float k) => Color.FromArgb(
        (int)(a.R + (b.R - a.R) * k), (int)(a.G + (b.G - a.G) * k), (int)(a.B + (b.B - a.B) * k));

    /// <summary>Weather for the stage. Call between Save/Restore with the stage already clipped.</summary>
    public static void Draw(Graphics g, RectangleF r, Theme t, string weather, double level, double time)
    {
        if (r.Width < 40 || r.Height < 20) return;
        double lv = Math.Clamp(level, 0, 1);
        float W = r.Width, H = r.Height;
        var st = g.Save();
        g.SmoothingMode = SmoothingMode.None;

        // the wind: two slow gusts added, so it rises and falls and does not repeat on a short cycle
        float wind = (float)(.55 + .45 * Math.Sin(time * .11) + .3 * Math.Sin(time * .31 + 1.7));
        float gust = 1f + (float)(.5 * lv);

        if (weather == "SNOW") Snow(g, r, W, H, wind, gust, time, lv);
        else if (weather == "RAIN") Rain(g, r, W, H, wind, gust, time, lv);
        else if (weather == "WET") LightRain(g, r, W, H, wind, time, lv);
        else if (weather == "FOG") Fog(g, r, W, H, wind, time, lv);
        else Clear(g, r, W, H, wind, time, lv);

        // Haze lying on the road, tinted with the theme's light and breathing with the 808. Three wide bands, not an
        // ellipse: a flat ellipse shows its own curved edge on the street, and this reads as air.
        Color haze = Mix(Color.FromArgb(214, 226, 236), t.Accent2, .5f);
        float mist = weather switch { "FOG" => .030f, "CLEAR" => .026f, _ => .018f };
        for (int i = 0; i < 3; ++i)
            Fill(g, new RectangleF(r.X, r.Y + H * (.64f + i * .13f), W, H * .12f),
                haze, (float)(mist * (1 + i * .5f) * (.75 + .55 * lv)));

        g.Restore(st);
    }

    static void Snow(Graphics g, RectangleF r, float W, float H, float wind, float gust, double t, double lv)
    {
        int n = SnowCount(r);
        using var br = new SolidBrush(Color.White);
        for (int i = 0; i < n; ++i)
        {
            float a = Hash(i * 3 + 1), c = Hash(i * 11 + 3);
            float d = Hash(i * 13 + 5);
            float near = d * d;                                  // most flakes sit far away
            float speed = (9 + 42 * near) * gust;                 // near flakes rush past
            float y = Wrap(c * (H + 30) + (float)(t * speed), H + 30) - 15;
            float drift = (float)(t * (7 + 26 * near) * (wind - .35));
            float sway = (float)Math.Sin(t * (.8 + .6 * d) + i * .7) * (4 + 10 * near);
            float x = Wrap(a * W + drift + sway, W + 24) - 12;

            float rad = .6f + 2.4f * near * (1f + .25f * (float)lv);
            int al = (int)((34 + 150 * near) * (.7 + .4 * lv));
            if (near > .55f)                                      // a big flake has a soft edge, not a hard dot
            {
                br.Color = Color.FromArgb(al / 4, 236, 242, 255);
                g.FillEllipse(br, r.X + x - rad * 2f, r.Y + y - rad * 2f, rad * 4f, rad * 4f);
            }
            br.Color = Color.FromArgb(al, 240, 246, 255);
            g.FillEllipse(br, r.X + x - rad, r.Y + y - rad, rad * 2, rad * 2);
        }
    }

    static void Rain(Graphics g, RectangleF r, float W, float H, float wind, float gust, double t, double lv)
    {
        int n = RainCount(r);
        using var pen = new Pen(Color.White) { StartCap = LineCap.Flat, EndCap = LineCap.Flat };
        for (int i = 0; i < n; ++i)
        {
            float a = Hash(i * 5 + 1), c = Hash(i * 13 + 7);
            float near = Hash(i * 17 + 9);
            near *= near;
            float speed = (480 + 820 * near) * gust;
            float y = Wrap(c * (H + 80) + (float)(t * speed), H + 80) - 40;
            float len = 14 + 66 * near;
            float slant = (4 + 26 * near) * wind;
            float x = Wrap(a * (W + 80) + slant * (y / H) - 40, W + 80) - 40;
            pen.Color = Color.FromArgb(Math.Min(215, (int)((34 + 150 * near) * (.8 + .45 * lv))), 206, 224, 244);
            pen.Width = .8f + 1.1f * near;
            g.DrawLine(pen, r.X + x, r.Y + y, r.X + x + slant, r.Y + y + len);
        }
        // the fine drizzle between the long drops
        pen.Width = .7f;
        for (int i = 0; i < 64; ++i)
        {
            float a = Hash(i * 53 + 13), b = Hash(i * 59 + 21), c = Hash(i * 61 + 31);
            float y = Wrap(c * (H + 40) + (float)(t * (260 + 300 * b)) * gust, H + 40) - 20;
            float x = Wrap(a * (W + 40) + wind * (y / H) * 10 - 20, W + 40) - 20;
            pen.Color = Color.FromArgb((int)((16 + 34 * b) * (.8 + .5 * lv)), 200, 218, 238);
            g.DrawLine(pen, r.X + x, r.Y + y, r.X + x + wind * 2.2f, r.Y + y + 3 + 5 * b);
        }
        // rings where the rain lands on the road, growing and fading
        for (int i = 0; i < 14; ++i)
        {
            double ph = (t * (.55 + Hash(i * 17) * .9) + Hash(i * 19)) % 1.0;
            if (ph > .92) continue;
            float sx = r.X + Hash(i * 23) * W;
            float sy = r.Y + H * (.74f + .24f * Hash(i * 29));
            float rad = (float)(2 + 16 * ph);
            pen.Color = Color.FromArgb((int)(30 * (1 - ph) * (.7 + .6 * lv)), 214, 228, 242);
            g.DrawEllipse(pen, sx - rad, sy - rad * .30f, rad * 2, rad * .60f);
        }
    }

    /// <summary>
    /// WET: the photograph already shows a wet street, so the rain is light. Short thin drops at half the speed of a
    /// downpour, fewer of them, and no rings on the road, which the photograph's own reflections carry.
    /// </summary>
    static void LightRain(Graphics g, RectangleF r, float W, float H, float wind, double t, double lv)
    {
        int n = Math.Clamp((int)(RainCount(r) * .65f), 18, 120);
        using var pen = new Pen(Color.White) { StartCap = LineCap.Flat, EndCap = LineCap.Flat };
        for (int i = 0; i < n; ++i)
        {
            float a = Hash(i * 5 + 1), c = Hash(i * 13 + 7);
            float near = Hash(i * 17 + 9);
            near *= near;
            float speed = (360 + 460 * near) * (1f + (float)(.25 * lv));
            float y = Wrap(c * (H + 60) + (float)(t * speed), H + 60) - 30;
            float len = 10 + 32 * near;
            float slant = (3 + 14 * near) * wind;
            float x = Wrap(a * (W + 60) + slant * (y / H) - 30, W + 60) - 30;
            pen.Color = Color.FromArgb((int)((30 + 95 * near) * (.78 + .4 * lv)), 208, 226, 246);
            pen.Width = .65f + .75f * near;
            g.DrawLine(pen, r.X + x, r.Y + y, r.X + x + slant, r.Y + y + len);
        }
    }

    static void Fog(Graphics g, RectangleF r, float W, float H, float wind, double t, double lv)
    {
        float alpha = (float)(.030 + .018 * lv);
        for (int i = 0; i < 4; ++i)
        {
            float a = Hash(i * 31 + 5), b = Hash(i * 37 + 9);
            float bw = W * (1.2f + .6f * b), bh = H * (.19f + .13f * a);
            float y = r.Y + H * (.20f + .18f * i) + (float)(Math.Sin(t * .22 + i) * 5);
            // the band is wider than the stage, so it enters and leaves fully off screen
            float x = Wrap((float)(t * (6 + 12 * b) * (wind + .2)) + a * W, W + bw) - bw;
            Fill(g, new RectangleF(x, y, bw, bh), Color.FromArgb(214, 226, 236), alpha);
        }
    }

    static void Clear(Graphics g, RectangleF r, float W, float H, float wind, double t, double lv)
    {
        using var br = new SolidBrush(Color.White);
        for (int i = 0; i < 36; ++i)
        {
            float a = Hash(i * 41 + 3), b = Hash(i * 43 + 7), c = Hash(i * 47 + 11);
            float x = Wrap(a * W + (float)(t * 4 * wind), W + 4) - 2;   // off the edge, so no mote pops in
            float y = Wrap(c * H + (float)(t * (2 + 7 * b)), H + 4) - 2;
            br.Color = Color.FromArgb((int)((12 + 44 * b) * (.6 + .7 * lv)), 236, 240, 246);
            g.FillEllipse(br, r.X + x, r.Y + y, 1.6f, 1.6f);
        }
    }
}
