namespace Subline;

/// <summary>
/// FAVS (round 55, as the plug-in's Favorites.h): the person's go-to sounds, themes and cars, one "kind|name" a line in
/// %APPDATA%\EightFoldAudio\knokkin-favorites.txt - the same file the plug-in uses, so both show the same favourites.
/// </summary>
public static class Favorites
{
    static List<string> items; static DateTime seen;
    public static string FilePath => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "knokkin-favorites.txt");

    static List<string> Items
    {
        get
        {
            var t = File.Exists(FilePath) ? File.GetLastWriteTimeUtc(FilePath) : DateTime.MinValue;
            if (items == null || t != seen)
            {
                items = File.Exists(FilePath) ? File.ReadAllLines(FilePath).Select(l => l.Trim()).Where(l => l.Length > 0).Distinct().ToList() : new List<string>();
                seen = t;
            }
            return items;
        }
    }

    public static bool Has(string kind, string name) => Items.Contains(kind + "|" + name);
    public static List<string> List(string kind) => Items.Where(s => s.StartsWith(kind + "|", StringComparison.Ordinal)).Select(s => s[(kind.Length + 1)..]).ToList();

    /// <summary>Add it, or take it away when it's there; true when it is a favourite now.</summary>
    public static bool Toggle(string kind, string name)
    {
        var l = Items; string key = kind + "|" + name;
        bool now = !l.Contains(key);
        if (now) l.Add(key); else l.Remove(key);
        try { Directory.CreateDirectory(Path.GetDirectoryName(FilePath)!); File.WriteAllLines(FilePath, l); seen = File.GetLastWriteTimeUtc(FilePath); } catch { }
        return now;
    }
}
