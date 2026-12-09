using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

namespace Subline;

/// <summary>
/// The streets exported from the KNOKKIN' mockup: one photograph for every theme, already graded to that theme's
/// colours and weather. The manifest next to them says which file belongs to which theme and which place it shows.
/// The photograph fills the stage (cropped to the stage's shape, never stretched); when a theme has no photograph
/// the caller falls back to the drawn street in Streets.cs.
/// </summary>
public static class Backdrops
{
    sealed class Entry { public string File, Place, Weather, Dir; }

    static Dictionary<string, Entry> map;
    static readonly Dictionary<string, Bitmap> cache = new();
    static readonly object gate = new();
    static string root;
    static bool looked;

    static string Root
    {
        get
        {
            if (looked) return root;
            looked = true;
            var dir = AppContext.BaseDirectory;
            for (int i = 0; i < 6 && !string.IsNullOrEmpty(dir); ++i)
            {
                var p = Path.Combine(dir, "assets", "scenes", "export");
                if (Directory.Exists(p)) { root = p; return root; }
                dir = Path.GetDirectoryName(dir.TrimEnd(Path.DirectorySeparatorChar));
            }
            return root;
        }
    }

    static Dictionary<string, Entry> Map
    {
        get
        {
            if (map != null) return map;
            map = new Dictionary<string, Entry>(StringComparer.OrdinalIgnoreCase);
            if (Root == null) return map;
            // the mockup's export, then assets/scenes/extra: streets made here for themes the export has no
            // picture for (Redline, 8FA Signature), kept apart so add-themes.cmd never deletes them
            foreach (var dir in new[] { Root, Path.Combine(Path.GetDirectoryName(Root), "extra") })
            {
                var csv = Path.Combine(dir, "manifest.csv");
                if (!File.Exists(csv)) continue;
                foreach (var line in File.ReadLines(csv).Skip(1))
                {
                    var p = line.Split(',');
                    if (p.Length < 5) continue;
                    map.TryAdd(p[1].Trim(), new Entry { File = p[0].Trim(), Place = p[3].Trim(), Weather = p[4].Trim(), Dir = dir });
                }
            }
            return map;
        }
    }

    /// <summary>The weather word for a theme (SNOW, RAIN, FOG or CLEAR), so the stage can draw it moving.</summary>
    public static string Weather(Theme t) => Map.TryGetValue(t.Name, out var e) ? e.Weather : "CLEAR";

    /// <summary>
    /// The 24 Holiday themes keep a photograph shot for the season, and its weather is already in the picture: snow
    /// on the roofs and the tree, fireworks over the street, lanterns in mist. The stage draws no moving weather over
    /// those, so a frozen flake never sits behind a falling one. WET is the exception: that picture shows a wet street
    /// with no falling rain in it, so light rain over it is one weather, not two. The list matches OWN_PHOTO in the
    /// mockup's export.html and knokkin.js.
    /// </summary>
    static readonly HashSet<string> OwnPhoto = new(StringComparer.OrdinalIgnoreCase)
    {
        "April Fools", "Boxing Day", "Christmas", "Cinco de Mayo", "Day of the Dead", "Diwali", "Earth Day", "Easter",
        "Father's Day", "Groundhog", "Halloween", "Hanukkah", "Independence", "Juneteenth", "Kwanzaa", "Lantern Festival",
        "Lunar New Year", "Mardi Gras", "Mother's Day", "New Year's Eve", "New Year", "St Patrick", "Thanksgiving", "Valentine"
    };

    /// <summary>True when the theme's photograph carries its own weather, so the stage adds none.</summary>
    public static bool HasOwnWeather(Theme t) => OwnPhoto.Contains(t.Name);

    /// <summary>The place and weather a theme parks in, for the line on the stage, or null if it has no photograph.</summary>
    public static string Describe(Theme t)
    {
        if (!Map.TryGetValue(t.Name, out var e)) return null;
        return e.Weather == "CLEAR" ? e.Place : e.Place + " · " + e.Weather;
    }

    /// <summary>Theme t's street as a w x h picture, cropped to fill (never stretched), or null. The file is named
    /// after the theme; the manifest's file name is used when the name alone finds nothing.</summary>
    public static Bitmap For(Theme t, int w, int h)
    {
        if (w < 8 || h < 8) return null;
        if (Root == null) return null;
        Map.TryGetValue(t.Name, out var e);
        string named = t.Name + ".jpg";
        string key = named + "|" + w + "x" + h;
        lock (gate)
        {
            if (cache.TryGetValue(key, out var hit)) return hit;
            if (cache.Count > 24) { foreach (var b in cache.Values) b.Dispose(); cache.Clear(); }
            string path = Path.Combine(Root, named);
            if (!File.Exists(path) && e != null) path = Path.Combine(e.Dir ?? Root, e.File);
            if (!File.Exists(path)) return null;
            Bitmap bmp = null;
            try
            {
                using var src = Image.FromFile(path);
                bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
                using var g = Graphics.FromImage(bmp);
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                float k = Math.Max(w / (float)src.Width, h / (float)src.Height);
                float dw = src.Width * k, dh = src.Height * k;
                g.DrawImage(src, (w - dw) / 2, (h - dh) / 2, dw, dh);
                cache[key] = bmp;
                return bmp;
            }
            catch { bmp?.Dispose(); return null; }
        }
    }
}
