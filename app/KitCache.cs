namespace Subline;

/// <summary>
/// The person's own MIDI kits, as the plug-in reads them (KitLibrary.h): the plug-in keeps what it read from the MIDI
/// folders in %APPDATA%\EightFoldAudio\knokkin-kits-v4.txt, one pattern a line: name|genre|type|bpm|bars|home|minor|
/// notes, each note "tick,length,interval from home,slide,slide note" on the 96-ticks-a-bar grid. The desktop app reads
/// the same list, so KITS, and the rhythms under COMPLEX and CREATIVE, are the same in both.
/// </summary>
public static class KitCache
{
    public sealed class Note { public int T, Len, Iv, Swoop; public bool Slide; }
    public sealed class Pattern { public string Name = "", Genre = "", Type = ""; public double Bpm; public int Bars = 1, Tonic; public bool Minor; public List<Note> Notes = new(); }

    static List<Pattern> all;
    public static string FilePath => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "knokkin-kits-v4.txt");

    public static List<Pattern> All
    {
        get
        {
            if (all != null) return all;
            all = new List<Pattern>();
            try { if (File.Exists(FilePath)) Parse(File.ReadAllLines(FilePath), all); } catch { }
            // KNOKKIN ORIGINALS (round 64): the plug-in's own 900 a genre, shipped with this app too, so the app has them
            // even before the plug-in has read anything (and never twice)
            try
            {
                string zp = Path.Combine(AppContext.BaseDirectory, "assets", "originals.zip");
                if (File.Exists(zp))
                {
                    var have = new HashSet<string>(all.Where(p => p.Name.StartsWith("KNOKKIN ", StringComparison.Ordinal)).Select(p => p.Name));
                    using var za = System.IO.Compression.ZipFile.OpenRead(zp); var en = za.GetEntry("originals.txt");
                    using var rd = new StreamReader(en.Open());
                    var lines = new List<string>(); string l; while ((l = rd.ReadLine()) != null) if (!have.Contains(l.Split('|')[0])) lines.Add(l);
                    Parse(lines, all);
                }
            }
            catch { }
            InstallOriginals();
            return all;
        }
    }

    /// <summary>The originals' MIDI files, unpacked once into Documents\KNOKKIN\MIDI Kits\KNOKKIN Originals (as the
    /// plug-in does) and added to the MIDI folders, so they can be dragged into the DAW. In the background.</summary>
    static void InstallOriginals()
    {
        const string version = "r64b-944";
        string dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "KNOKKIN", "MIDI Kits", "KNOKKIN Originals");
        string zip = Path.Combine(AppContext.BaseDirectory, "assets", "originals.zip");
        try { if (!File.Exists(zip) || (File.Exists(Path.Combine(dir, "version.txt")) && File.ReadAllText(Path.Combine(dir, "version.txt")).Trim() == version)) return; } catch { return; }
        Task.Run(() =>
        {
            try
            {
                if (Directory.Exists(dir)) Directory.Delete(dir, true);
                Directory.CreateDirectory(dir);
                System.IO.Compression.ZipFile.ExtractToDirectory(zip, dir, true);
                File.WriteAllText(Path.Combine(dir, "version.txt"), version);
                string folders = Path.Combine(Path.GetDirectoryName(FilePath)!, "knokkin-midi-folders.txt");
                var list = File.Exists(folders) ? File.ReadAllLines(folders).Select(x => x.Trim()).Where(x => x.Length > 0).ToList() : new List<string>();
                if (!list.Contains(dir, StringComparer.OrdinalIgnoreCase)) { list.Add(dir); Directory.CreateDirectory(Path.GetDirectoryName(folders)!); File.WriteAllLines(folders, list); }
            }
            catch { }
        });
    }

    static void Parse(IEnumerable<string> source, List<Pattern> all)
    {
        {
            {
                foreach (var line in source)
                {
                    var c = line.Split('|');
                    if (c.Length < 8) continue;
                    var p = new Pattern { Name = c[0], Genre = c[1], Type = c[2], Bpm = double.TryParse(c[3], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var b) ? b : 140,
                                          Bars = Math.Max(1, int.TryParse(c[4], out var bb) ? bb : 1), Tonic = int.TryParse(c[5], out var to) ? to : 0, Minor = c[6] == "1" };
                    foreach (var n in c[7].Split(';', StringSplitOptions.RemoveEmptyEntries))
                    {
                        var f = n.Split(',');
                        if (f.Length < 4) continue;
                        int.TryParse(f[0], out int t); int.TryParse(f[1], out int len); int.TryParse(f[2], out int iv);
                        int sw = f.Length > 4 && int.TryParse(f[4], out int s) ? s : 0;
                        p.Notes.Add(new Note { T = t, Len = Math.Max(1, len), Iv = iv, Slide = f[3] == "1", Swoop = Math.Clamp(sw, -24, 36) });
                    }
                    if (p.Notes.Count >= 2) all.Add(p);
                }
            }
        }
    }

    /// <summary>The genre's family, so a Phonk or Plugg beat can use trap 808s when there are none of its own.</summary>
    public static string Family(string g) => g switch
    {
        "Baton Rouge" => "Baton Rouge",   // its own sound (round 53), as the plug-in
        "Detroit" => "Detroit",           // its own bounce (round 54)
        "Trap" or "Rage" or "Plugg" or "Phonk" or "Memphis" or "Jersey Club" => "Trap",
        "Drill" or "Grime" => "Drill",
        "Hip Hop" or "Boom Bap" or "Lo-Fi" or "West Coast" => "Hip Hop",
        "R&B" or "Soul" or "Gospel" or "Pop" or "Afrobeats" => "R&B",
        "Latin" or "Reggaeton" or "Dancehall" => "Latin",
        _ => g
    };

    /// <summary>Patterns for a genre, best first: its own 808 patterns, then its family's, then any type.</summary>
    public static List<Pattern> Matching(string genre)
    {
        var a = All;
        foreach (var pass in new[] { 0, 1, 2 })
        {
            var v = a.Where(p => (pass == 0 ? p.Genre == genre : Family(p.Genre) == Family(genre)) && (pass < 2 ? p.Type == "808" : true)).ToList();
            if (v.Count >= 3 || (pass == 2 && v.Count > 0)) return v;
        }
        return new List<Pattern>();
    }

    /// <summary>One of the genre's kit patterns as a rhythm for COMPLEX and CREATIVE (the seed picks it).</summary>
    public static Gen.Rhythm RhythmFor(string genre, uint seed)
    {
        var list = Matching(genre);
        if (list.Count == 0) return null;
        var r = new Gen.Rng(seed ^ 0xB0A7u);
        var p = list[Math.Min(list.Count - 1, (int)(r.Next() * list.Count))];
        if (Family(p.Genre) != Family(genre)) return null;
        var rh = new Gen.Rhythm { Ticks = p.Bars * Gen.TPB, Name = p.Name };
        foreach (var n in p.Notes)
            if (n.T >= 0 && n.T < rh.Ticks && (rh.Hits.Count == 0 || rh.Hits[^1] != n.T)) { rh.Hits.Add(n.T); rh.Lens.Add(n.Len); rh.Ivs.Add(n.Iv); rh.Swoops.Add(n.Swoop); }
        return rh.Hits.Count >= 2 ? rh : null;
    }

    /// <summary>KITS: one of the person's patterns as it is (rhythm, lengths, slides, slide notes), on the key's home note in
    /// the 808 register, repeated or cut to the loop's bars.</summary>
    public static Line WriteKit(LoopInfo loop, string genre, uint seed, out string name)
    {
        name = "";
        var list = Matching(genre);
        if (list.Count == 0) return null;
        var r = new Gen.Rng(seed ^ 0x51D3u);
        var p = list[Math.Min(list.Count - 1, (int)(r.Next() * list.Count))];
        int ticks = Math.Max(1, loop.Bars) * Gen.TPB;
        var l = new Line(ticks);
        int home = 24 + loop.Key.Pc; if (home > 33) home -= 12;
        var pitches = p.Notes.Select(n => home + n.Iv).OrderBy(x => x).ToList();
        int shift = 0, med = pitches[pitches.Count / 2];
        while (med + shift > Gen.HIGH) shift -= 12;
        while (med + shift < Gen.LOW + 2) shift += 12;
        int patTicks = p.Bars * Gen.TPB;
        for (int start = 0; start < ticks; start += patTicks)
            foreach (var n in p.Notes)
            {
                int t = start + n.T; if (t >= ticks) break;
                l.Notes[t] = (byte)Math.Clamp(home + n.Iv + shift, 1, 127);
                l.Flags[t] = (byte)((n.Slide ? 1 : 0) | 2);
                l.Swoop[t] = (sbyte)n.Swoop;
                l.Holds[t] = (byte)Math.Clamp(Math.Min(n.Len, ticks - t), 1, 255);
            }
        name = $"{p.Name} ({p.Genre}, {p.Bpm:0} BPM)";
        return Gen.Relink(l);
    }
}
