namespace Subline;

/// <summary>
/// One playable sound: a buffer recorded (here: synthesized) at a known root note. 808s sit at C1 (24), the bass
/// synths at C2 (36). The engine pitches each one to the line's notes, as the original does with its 808 table.
/// </summary>
public sealed class Sound
{
    public string Name; public float[] Data; public double Root = 24;
    public string Category = "808";   // "808", "BASS", "DONK", "REESE", "SUB" or "MINE"
    public bool Mine; public string Path; public bool Tuned = true;
    /// <summary>Round 58: a sound in one of the person's linked drum-kit folders (knokkin-sound-folders.txt, shared with
    /// the plug-in): listed by name and read from where it is the first time it's chosen.</summary>
    public bool Linked, Loaded = true; public string Pack = "";

    /// <summary>Read a linked sound now if it hasn't been (its pitch found like YOUR 808s).</summary>
    public void EnsureLoaded()
    {
        if (Loaded || string.IsNullOrEmpty(Path)) return;
        Loaded = true;
        try { var s = FromFile(Path); Root = s.Root; Tuned = s.Tuned; Data = s.Data; } catch { }
    }

    static string LinksFile => System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "knokkin-sound-folders.txt");

    /// <summary>Every sound in the linked folders (a drum kit that isn't an 808 or bass folder gives only its 808s,
    /// basses and subs; at most 400 a folder), not yet read.</summary>
    public static List<Sound> LinkedSounds()
    {
        var list = new List<Sound>();
        if (!File.Exists(LinksFile)) return list;
        var used = new HashSet<string>();
        string[] exts = { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg" };
        bool Bassy(string s) { s = s.ToLowerInvariant(); return s.Contains("808") || s.Contains("bass") || s.Contains("sub") || s.Contains("reese"); }
        foreach (var line in File.ReadAllLines(LinksFile).Select(l => l.Trim()).Where(l => l.Length > 0).Distinct())
        {
            IEnumerable<string> files;
            string dir;
            if (File.Exists(line)) { files = new[] { line }; dir = System.IO.Path.GetDirectoryName(line) ?? ""; }
            else if (Directory.Exists(line))
            {
                dir = line;
                try { files = Directory.EnumerateFiles(line, "*.*", SearchOption.AllDirectories).Where(f => exts.Contains(System.IO.Path.GetExtension(f).ToLowerInvariant())).ToList(); }
                catch { continue; }
                if (!Bassy(System.IO.Path.GetFileName(line))) files = files.Where(f => Bassy(System.IO.Path.GetFileName(f)));
            }
            else continue;
            string folderType = Bassy(System.IO.Path.GetFileName(dir)) ? System.IO.Path.GetFileName(dir).ToLowerInvariant() : "";
            var sorted = files.OrderBy(x => x, StringComparer.OrdinalIgnoreCase).Take(400).ToList();
            if (sorted.Count == 0) continue;
            // round 63: KNOKKIN's own names, as the plug-in (UserSounds.h SoundNames): the pack's and producer's stay hidden
            string packType = SoundNames.GuessType(System.IO.Path.GetFileName(dir) + " " + System.IO.Path.GetFileName(sorted[0]));
            string word = SoundNames.Word(File.Exists(line) ? line : dir, used);
            string pack = word + " " + SoundNames.Plural(packType);
            int k = 0;
            foreach (var f in sorted)
            {
                string probe = (folderType + " " + System.IO.Path.GetFileName(f)).ToLowerInvariant();
                string cat = probe.Contains("reese") ? "REESE" : probe.Contains("sub") ? "SUB" : probe.Contains("808") ? "808" : probe.Contains("bass") ? "BASS" : "808";
                list.Add(new Sound { Name = $"{word} {SoundNames.Single(packType)} {++k:00}", Path = f, Linked = true, Loaded = false, Pack = pack, Category = cat,
                                     Root = cat is "808" or "SUB" ? 24 : 36, Data = new float[8] });
            }
        }
        return list;
    }

    // ------------------------------------------------------------------ stock 808s (all made here from numbers)

    /// <summary>KNOKKIN's own names for the person's sounds (round 63), the same rule as the plug-in: each pack a word
    /// picked by its folder (FNV-1a of the lower-case path), its sounds that word, the type and a number.</summary>
    public static class SoundNames
    {
        static readonly string[] Words = { "Obsidian", "Thunder", "Velvet", "Granite", "Midnight", "Crimson", "Shadow", "Titan", "Cobalt", "Ember", "Onyx", "Phantom",
            "Vortex", "Basalt", "Inferno", "Glacier", "Monsoon", "Tremor", "Eclipse", "Rumble", "Nova", "Venom", "Quake", "Static", "Haze", "Iron", "Smoke", "Steel",
            "Storm", "Blaze", "Frost", "Magma", "Raven", "Cyclone", "Bedrock", "Avalanche", "Eruption", "Gravity", "Hollow", "Kingpin", "Lowrider", "Marble", "Nebula",
            "Outlaw", "Pressure", "Rogue", "Sable", "Torque", "Undertow", "Viper", "Warlord", "Zenith", "Atlas", "Bandit", "Canyon", "Dynamo", "Echo", "Falcon",
            "Ghost", "Harbor", "Jaguar", "Legend", "Mirage", "Reign" };
        static readonly string[] Roman = { "", "", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X" };
        public static uint Fnv(string s)
        {
            uint h = 2166136261u;
            foreach (byte c in System.Text.Encoding.UTF8.GetBytes(s.ToLowerInvariant().Replace('/', '\\'))) { h ^= c; h *= 16777619u; }
            return h;
        }
        public static string Word(string folder, HashSet<string> used)
        {
            string w = Words[Fnv(folder) % (uint)Words.Length], d = w;
            for (int k = 2; used != null && used.Contains(d); ++k) d = w + " " + (k < Roman.Length ? Roman[k] : k.ToString());
            used?.Add(d);
            return d;
        }
        public static string GuessType(string s)
        {
            s = s.ToLowerInvariant();
            return s.Contains("reese") ? "REESE" : s.Contains("donk") ? "DONK" : s.Contains("sub") ? "SUB" : s.Contains("808") ? "808" : s.Contains("bass") ? "BASS" : "808";
        }
        public static string Plural(string t) => t switch { "BASS" => "Bass", "SUB" => "Subs", "DONK" => "Donks", "REESE" => "Reese", _ => "808s" };
        public static string Single(string t) => t switch { "BASS" => "Bass", "SUB" => "Sub", "DONK" => "Donk", "REESE" => "Reese", _ => "808" };
        /// <summary>One of the person's own files added on its own: its folder's word, the type and a number from the file.</summary>
        public static string ForFile(string path)
        {
            string dir = System.IO.Path.GetDirectoryName(path) ?? "", t = GuessType(System.IO.Path.GetFileName(path));
            return $"{Word(dir, null)} {Single(t)} {Fnv(System.IO.Path.GetFileName(path)) % 99 + 1:00}";
        }
    }

    /// <summary>An 808: sine body with a pitch drop, optional second harmonic, saturation ("grit") and a click.</summary>
    public static Sound Make808(string name, double drop, double dropMs, double decay, double grit, double click, double sub2, double detune)
    {
        int sr = Engine.SampleRate, n = (int)(sr * Math.Min(3.0, decay * 1.6 + 0.3));
        var d = new float[n];
        double f0 = 32.703 * Math.Pow(2, detune / 1200), phase = 0;
        for (int i = 0; i < n; ++i)
        {
            double t = i / (double)sr;
            double ratio = 1 + (drop - 1) * Math.Exp(-t / (dropMs / 1000));
            phase += 2 * Math.PI * f0 * ratio / sr;
            double env = Math.Exp(-t / decay) * Math.Min(1, t / 0.0015);
            double s = (Math.Sin(phase) + sub2 * Math.Sin(2 * phase + 0.3)) * env;
            if (grit > 0) s = Math.Tanh(s * (1 + grit * 6)) / Math.Tanh(1 + grit * 6) * (0.75 + 0.25 * env);
            s += click * Math.Exp(-t / 0.004) * Math.Sin(2 * Math.PI * 1800 * t);
            d[i] = (float)(s * 0.82 * Math.Min(1, (n - i) / (sr * 0.05)));
        }
        return new Sound { Name = name, Data = d, Root = 24 + detune / 100, Category = "808" };
    }

    // ------------------------------------------------------------------ stock bass synths

    delegate double Osc(double phase, double t);

    /// <summary>A bass patch rendered at C2 for a few seconds: an oscillator recipe, an amplitude shape and a 2-pole low-pass that can sweep.</summary>
    static Sound Bass(string name, double seconds, Osc osc, double attack, double decay, double sustain, double cut, double cutEnv, double cutDecay, double reso, double drive = 0)
    {
        int sr = Engine.SampleRate, n = (int)(sr * seconds);
        var d = new float[n];
        const double f0 = 65.406;   // C2
        double ph = 0, lp = 0, bp = 0, peak = 1e-9;
        var raw = new double[n];
        for (int i = 0; i < n; ++i)
        {
            double t = i / (double)sr;
            ph += f0 / sr; if (ph >= 1) ph -= 1;
            double x = osc(ph, t);
            double fc = Math.Min(16000, cut + cutEnv * Math.Exp(-t / cutDecay));
            double f = 2 * Math.Sin(Math.PI * fc / sr), q = 1 - reso * 0.9;
            double hp = x - lp - q * bp; bp += f * hp; lp += f * bp;   // state-variable low-pass
            double y = lp;
            if (drive > 0) y = Math.Tanh(y * (1 + drive * 4));
            double amp = t < attack ? t / attack : sustain + (1 - sustain) * Math.Exp(-(t - attack) / decay);
            y *= amp * Math.Min(1, (n - i) / (sr * 0.03));
            raw[i] = y; peak = Math.Max(peak, Math.Abs(y));
        }
        for (int i = 0; i < n; ++i) d[i] = (float)(raw[i] / peak * 0.8);
        return new Sound { Name = name, Data = d, Root = 36, Category = "BASS" };
    }

    static double Saw(double p) => 2 * p - 1;
    static double Sq(double p, double w = .5) => p < w ? 1 : -1;
    static double Tri(double p) => 1 - 4 * Math.Abs(p - .5);
    static double Sin(double p) => Math.Sin(2 * Math.PI * p);

    /// <summary>A plucked string (Karplus-Strong) for the finger bass.</summary>
    static Sound Pluck(string name, double damp, double bright)
    {
        int sr = Engine.SampleRate, n = sr * 3, period = (int)Math.Round(sr / 65.406);
        var rng = new Random(7); var buf = new double[period];
        for (int i = 0; i < period; ++i) buf[i] = (rng.NextDouble() * 2 - 1) * bright + Math.Sin(2 * Math.PI * i / period) * (1 - bright);
        var d = new float[n]; int k = 0; double peak = 1e-9; var raw = new double[n];
        for (int i = 0; i < n; ++i)
        {
            int nx = (k + 1) % period;
            double v = buf[k]; buf[k] = damp * 0.5 * (buf[k] + buf[nx]); k = nx;
            raw[i] = v; peak = Math.Max(peak, Math.Abs(v));
        }
        for (int i = 0; i < n; ++i) d[i] = (float)(raw[i] / peak * 0.8 * Math.Min(1, (n - i) / (sr * 0.05)));
        return new Sound { Name = name, Data = d, Root = 36, Category = "BASS" };
    }

    public static Sound[] All()
    {
        var list = new List<Sound>
        {
            // 808s: the first 18 keep their places from before, then the EightFold six
            Make808("Boulder",     3.2, 28, 0.70, 0.15, 0.10, 0.05, 15),
            Make808("Quarry",      2.4, 40, 0.90, 0.30, 0.05, 0.10, 30),
            Make808("Undertow",    1.8, 60, 1.20, 0.05, 0.00, 0.00, 20),
            Make808("Basalt",      4.0, 18, 0.60, 0.45, 0.20, 0.10,  7),
            Make808("Cinder",      2.8, 30, 0.80, 0.60, 0.12, 0.15,  4),
            Make808("Granite",     3.6, 24, 1.00, 0.25, 0.15, 0.05, 32),
            Make808("Rumble",      2.0, 50, 1.40, 0.10, 0.02, 0.20, 31),
            Make808("Torrent",     5.0, 14, 0.55, 0.70, 0.25, 0.10,  9),
            Make808("Tectonic",    2.6, 36, 1.10, 0.35, 0.08, 0.25, 23),
            Make808("Obsidian",    3.0, 26, 0.75, 0.20, 0.18, 0.00, 11),
            Make808("Monolith",    2.2, 45, 1.30, 0.40, 0.05, 0.30, 22),
            Make808("Furnace",     3.4, 22, 0.65, 0.85, 0.15, 0.10, 15),
            Make808("Gravel",      4.4, 16, 0.50, 0.55, 0.30, 0.05, 32),
            Make808("Bedrock",     1.6, 70, 1.60, 0.00, 0.00, 0.05, 44),
            Make808("Riptide",     3.8, 20, 0.85, 0.50, 0.10, 0.20, 22),
            Make808("Cavern",      2.1, 55, 1.25, 0.15, 0.04, 0.35,  5),
            Make808("Ironclad",    4.8, 15, 0.70, 0.95, 0.22, 0.15,  4),
            Make808("Thunderhead", 2.9, 32, 1.05, 0.30, 0.10, 0.10, -4),
            Make808("Oxblood",     3.3, 26, 1.15, 0.50, 0.14, 0.18,  0),
            Make808("Bull Run",    4.6, 17, 0.80, 0.70, 0.26, 0.12,  0),
            Make808("Eightfold",   2.5, 38, 1.50, 0.25, 0.06, 0.22,  0),
            Make808("Iron Horn",   3.9, 21, 0.95, 0.80, 0.20, 0.30,  0),
            Make808("Concrete",    5.2, 12, 0.45, 0.40, 0.35, 0.05,  0),
            Make808("Long Haul",   1.9, 48, 1.85, 0.20, 0.03, 0.15,  0),
            // round 8: sixteen more 808s
            Make808("Magma Core",  3.5, 24, 1.20, 0.65, 0.12, 0.20,  0),
            Make808("Slate",       2.3, 42, 0.95, 0.10, 0.06, 0.00,  0),
            Make808("Flint",       5.5, 11, 0.40, 0.50, 0.40, 0.05,  0),
            Make808("Pumice",      1.7, 65, 1.70, 0.05, 0.00, 0.10,  0),
            Make808("Shale",       3.1, 29, 0.90, 0.35, 0.09, 0.25,  0),
            Make808("Marble",      2.0, 52, 1.35, 0.00, 0.02, 0.00,  0),
            Make808("Onyx",        4.2, 19, 0.75, 0.90, 0.18, 0.20,  0),
            Make808("Quartz",      2.7, 34, 1.00, 0.20, 0.25, 0.08,  0),
            Make808("Jasper",      3.7, 23, 1.10, 0.45, 0.10, 0.35,  0),
            Make808("Andesite",    2.4, 44, 1.45, 0.30, 0.05, 0.12,  0),
            Make808("Landslide",   6.0, 10, 0.95, 0.75, 0.30, 0.15,  0),
            Make808("Avalanche",   4.5, 30, 1.90, 0.55, 0.08, 0.25,  0),
            Make808("Sinkhole",    1.5, 80, 2.00, 0.10, 0.00, 0.05,  0),
            Make808("Fault Line",  3.3, 27, 0.85, 1.00, 0.20, 0.40,  0),
            Make808("Aftershock",  2.9, 33, 1.25, 0.40, 0.16, 0.10,  0),
            Make808("Seismic",     5.0, 16, 1.60, 0.60, 0.22, 0.30,  0),
        };
        var rnd = new Random(11);
        list.AddRange(new[]
        {
            Bass("Sub Pressure",   3.0, (p, t) => Sin(p) + .12 * Sin(2 * p), .004, .8, .85, 900, 0, 1, 0),
            Bass("Reese Grind",    3.0, (p, t) => .5 * (Saw((p + t * 0.55) % 1) + Saw((p + t * 0.9) % 1)), .01, 1, .9, 700, 600, .4, .4, .5),
            Bass("Round Body",     3.0, (p, t) => Saw(p), .005, .6, .7, 420, 900, .12, .25),
            Bass("Acid Line",      2.0, (p, t) => Saw(p), .002, .25, .25, 300, 3200, .09, .85, .3),
            Bass("Square Knock",   2.0, (p, t) => Sq(p), .002, .35, .3, 650, 1800, .06, .3),
            Bass("Pulse Pluck",    1.6, (p, t) => Sq(p, .25), .002, .18, .1, 500, 2600, .05, .45),
            Bass("FM Punch",       2.5, (p, t) => Math.Sin(2 * Math.PI * p + 2.2 * Math.Exp(-t / .12) * Math.Sin(4 * Math.PI * p)), .002, .5, .6, 4000, 0, 1, 0),
            Bass("Growl Unit",     3.0, (p, t) => Math.Sin(2 * Math.PI * p + 1.6 * Math.Sin(2 * Math.PI * p * 1.5 + 3 * Math.Sin(2 * Math.PI * 5 * t))), .006, 1, .9, 1400, 0, 1, .2, .6),
            Bass("Rubber Band",    2.0, (p, t) => Sin(p) + .3 * Tri(p), .003, .4, .5, 1500, 0, 1, 0),
            Bass("Organ Floor",    3.0, (p, t) => Sin(p) + .5 * Sin(2 * p) + .25 * Sin(3 * p), .01, 2, .95, 3000, 0, 1, 0),
            Bass("Neo Keys Bass",  2.5, (p, t) => Tri(p) + .2 * Sin(2 * p) * Math.Exp(-t / .05), .003, .7, .45, 2200, 0, 1, 0),
            Bass("Analog Saw",     3.0, (p, t) => Saw(p), .004, .9, .8, 1100, 1400, .25, .35),
            Bass("Garage Bounce",  1.8, (p, t) => Sin(p) + .4 * Sq(p) * Math.Exp(-t / .08), .002, .3, .35, 1600, 0, 1, .2, .4),
            Bass("Detroit Stab",   1.5, (p, t) => .6 * Saw(p) + .6 * Sq(p, .4), .002, .2, .15, 800, 2400, .07, .6),
            Bass("Wide Drift",     3.0, (p, t) => .5 * (Saw(p) + Saw((p + t * 0.35) % 1)), .02, 1.2, .9, 1200, 300, .5, .2),
        });
        list.Add(Pluck("Velvet Finger", 0.996, 0.25));
        // round 8: sixteen more bass sounds
        list.AddRange(new[]
        {
            Bass("Wobble Unit",    3.0, (p, t) => .5 * (Saw(p) + Saw((p + t * .4) % 1)) * (.55 + .45 * Math.Sin(2 * Math.PI * 4 * t)), .004, 1, .9, 800, 900, .3, .5, .4),
            Bass("Hoover Lite",    3.0, (p, t) => (Saw(p) + Saw((p + t * .7) % 1) + Saw((p + t * 1.3) % 1)) / 3, .02, 1.2, .9, 1800, 600, .5, .3, .3),
            Bass("Deep Sine",      3.0, (p, t) => Sin(p), .006, 2, .95, 800, 0, 1, 0),
            Bass("Triangle Sub",   3.0, (p, t) => Tri(p), .004, 1.5, .85, 900, 0, 1, 0),
            Bass("Ladder Saw",     2.5, (p, t) => Saw(p), .003, .6, .6, 600, 2000, .2, .55, .3),
            Bass("Fat Pulse",      3.0, (p, t) => .5 * (Sq(p, .35) + Sq((p + t * .4) % 1, .35)), .004, .9, .8, 1300, 800, .25, .25),
            Bass("Bell Bass",      2.5, (p, t) => Math.Sin(2 * Math.PI * p + 1.8 * Math.Exp(-t / .3) * Math.Sin(2 * Math.PI * 3.5 * p)), .002, .7, .35, 5000, 0, 1, 0),
            Bass("Distorted Saw",  3.0, (p, t) => Saw(p), .003, .9, .85, 1500, 1200, .2, .3, 1),
            Bass("Grime Square",   2.0, (p, t) => Sq(p), .002, .4, .5, 2000, 1500, .1, .35, .8),
            Bass("Dub Sub",        3.0, (p, t) => Sin(p) + .05 * Sin(3 * p), .02, 2, .9, 700, 0, 1, 0, .2),
            Bass("Funk Synth",     1.8, (p, t) => Saw(p), .002, .3, .3, 250, 3000, .15, .7, .2),
            Bass("House Organ",    2.0, (p, t) => Sin(p) + .7 * Sin(2 * p) + .3 * Sin(4 * p), .003, .3, .2, 3500, 0, 1, 0),
            Bass("Growl Mid",      3.0, (p, t) => Math.Sin(2 * Math.PI * p + 2.2 * Math.Sin(2 * Math.PI * p * 2 + 2 * Math.Sin(2 * Math.PI * 3 * t))), .005, 1, .9, 1800, 0, 1, .3, .7),
            Bass("Rolling Trance", 1.2, (p, t) => Saw(p), .002, .12, 0, 900, 2000, .06, .4),
        });
        list.Add(Pluck("Slap Pluck", 0.990, 0.55));
        list.Add(Pluck("Fretless", 0.998, 0.10));
        // round 17 (the person's request): three new families, each with its own tab in the bank
        list.AddRange(new[]
        {
            // DONK: the bouncy, hollow "donk" - a short sine/square knock with a fast pitch drop and a ringing band-pass
            Donk("Donk Classic",  2.2, 14, .16, .55, .30),
            Donk("Donk Hollow",   1.8, 10, .22, .75, .15),
            Donk("Donk Knocker",  3.0, 18, .12, .40, .55),
            Donk("Donk Rubber",   1.5, 22, .28, .65, .20),
            Donk("Donk Bounce",   2.6,  9, .10, .50, .45),
            Donk("Donk Woody",    1.4, 12, .18, .85, .05),
            Donk("Donk Pumper",   2.0, 16, .24, .60, .35),
            Donk("Donk Tin Can",  3.4,  8, .09, .90, .60),
        });
        list.AddRange(new[]
        {
            // REESE: two or three detuned saws drifting against each other, low-passed, with a slow phasing wobble
            Reese("Reese Classic",  .35, 2, 650, .30, 0),
            Reese("Reese Wide",     .80, 3, 900, .25, .2),
            Reese("Reese Neuro",    .55, 3, 1400, .55, .7),
            Reese("Reese Dark",     .25, 2, 380, .15, 0),
            Reese("Reese Tear",    1.20, 3, 1800, .45, .9),
            Reese("Reese Velvet",   .18, 2, 520, .10, .1),
            Reese("Reese Hover",    .60, 3, 1100, .35, .4),
            Reese("Reese Grit",     .45, 2, 1000, .40, 1.2),
        });
        list.AddRange(new[]
        {
            // SUB: pure low end - sine, rounded triangle and soft-clipped sines, long and clean
            Sub("Sub Sine",      0, 0, 2.5),
            Sub("Sub Warm",      .18, .05, 2.5),
            Sub("Sub Triangle",  0, .45, 2.5),
            Sub("Sub Driven",    .55, 0, 2.2),
            Sub("Sub Octave",    0, 0, 2.5, .25),
            Sub("Sub Short",     .10, 0, .6),
            Sub("Sub Pressure+", .35, .10, 3.0, .12),
            Sub("Sub Deep 30",   0, 0, 3.0, 0, -12),
        });
        FillSections(list);
        return list.ToArray();
    }

    /// <summary>The person's minimum (round 22): every section of the bank holds at least this many sounds.</summary>
    public const int MinPerSection = 55;

    static readonly string[] Words =
    {
        "Amber", "Ash", "Atlas", "Bayou", "Blaze", "Bolt", "Brick", "Bronze", "Cabin", "Canal", "Cedar", "Chrome", "Cobalt",
        "Comet", "Copper", "Coral", "Crest", "Delta", "Dune", "Dusk", "Echo", "Ember", "Falcon", "Fjord", "Flare", "Frost",
        "Garnet", "Glacier", "Harbor", "Haze", "Indigo", "Ivory", "Jade", "Jet", "Kiln", "Lagoon", "Lunar", "Mesa",
        "Midnight", "Mirage", "Nectar", "Neon", "Nova", "Opal", "Orbit", "Pecan", "Pepper", "Prism", "Quake", "Raven",
        "Ridge", "Ruby", "Saffron", "Sable", "Sierra", "Smoke", "Solar", "Summit", "Tundra", "Vortex", "Willow", "Zenith",
    };
    static readonly string[] Stones =
    {
        "Bluestone", "Cobble", "Dolomite", "Feldspar", "Gneiss", "Hematite", "Ironstone", "Lava Rock", "Mica", "Pyrite",
        "Sandstone", "Scoria", "Tuff", "Limestone", "Bauxite", "Breccia", "Chert", "Diorite", "Gabbro", "Jet Stone",
    };

    /// <summary>Tops every section up to MinPerSection with new sounds made by the same recipes, each with its own
    /// settings drawn from a fixed seed (so the bank is the same every time) and its own name. Made in parallel.</summary>
    static void FillSections(List<Sound> list)
    {
        var names = new HashSet<string>(list.Select(x => x.Name), StringComparer.OrdinalIgnoreCase);
        var jobs = new List<Func<Sound>>();
        string Name(string prefix, string[] pool, int i, string suffix = "")
        {
            for (int k = 0; ; ++k)
            {
                string w = pool[(i + k) % pool.Length] + (k >= pool.Length ? $" {k / pool.Length + 1}" : "");
                string n = (prefix + w + suffix).Trim();
                if (names.Add(n)) return n;
            }
        }
        int Count(string cat) => list.Count(x => x.Category == cat);
        // 808s
        for (int i = 0, need = MinPerSection - Count("808"); i < need; ++i)
        {
            var r = new Random(808_000 + i); string n = Name("", Stones, i);
            double drop = 1.5 + r.NextDouble() * 4.5, ms = 10 + r.NextDouble() * 70, dec = .4 + r.NextDouble() * 1.6, grit = r.NextDouble(), click = r.NextDouble() * .4, sub2 = r.NextDouble() * .4;
            jobs.Add(() => Make808(n, drop, ms, dec, grit, click, sub2, 0));
        }
        // bass synths
        for (int i = 0, need = MinPerSection - Count("BASS"); i < need; ++i)
        {
            var r = new Random(5050 + i);
            int kind = i % 6; double w = .2 + r.NextDouble() * .5, idx = .8 + r.NextDouble() * 2.4, det = .2 + r.NextDouble() * .8;
            Osc osc = kind switch
            {
                0 => (p, t) => Saw(p),
                1 => (p, t) => Sq(p, w),
                2 => (p, t) => Tri(p) + .3 * Sin(2 * p),
                3 => (p, t) => Math.Sin(2 * Math.PI * p + idx * Math.Exp(-t / .2) * Math.Sin(4 * Math.PI * p)),
                4 => (p, t) => .5 * (Saw(p) + Saw((p + t * det) % 1)),
                _ => (p, t) => Sin(p) + .5 * Sin(2 * p) + .25 * Sin(3 * p),
            };
            string kindName = kind switch { 0 => " Saw", 1 => " Pulse", 2 => " Tri", 3 => " FM", 4 => " Drift", _ => " Organ" };
            string n = Name("", Words, i * 7, kindName);
            double atk = .002 + r.NextDouble() * .015, dec = .15 + r.NextDouble() * 1.3, sus = r.NextDouble() * .9, cut = 250 + r.NextDouble() * 2500,
                cenv = r.NextDouble() * 2800, cdec = .05 + r.NextDouble() * .4, reso = r.NextDouble() * .75, drive = r.NextDouble() < .5 ? 0 : r.NextDouble() * .8;
            jobs.Add(() => Bass(n, 2.4, osc, atk, dec, sus, cut, cenv, cdec, reso, drive));
        }
        // donks
        for (int i = 0, need = MinPerSection - Count("DONK"); i < need; ++i)
        {
            var r = new Random(3600 + i); string n = Name("Donk ", Words, i * 3);
            double drop = 1.3 + r.NextDouble() * 2.3, ms = 8 + r.NextDouble() * 16, dec = .08 + r.NextDouble() * .22, ring = .05 + r.NextDouble() * .85, knock = r.NextDouble() * .6;
            jobs.Add(() => Donk(n, drop, ms, dec, ring, knock));
        }
        // reeses
        for (int i = 0, need = MinPerSection - Count("REESE"); i < need; ++i)
        {
            var r = new Random(7300 + i); string n = Name("Reese ", Words, i * 5 + 1);
            double det = .15 + r.NextDouble() * 1.15, cut = 350 + r.NextDouble() * 1550, sweep = .05 + r.NextDouble() * .55, drive = r.NextDouble() * 1.2;
            int voices = r.NextDouble() < .5 ? 2 : 3;
            jobs.Add(() => Reese(n, det, voices, cut, sweep, drive));
        }
        // subs
        for (int i = 0, need = MinPerSection - Count("SUB"); i < need; ++i)
        {
            var r = new Random(2400 + i); string n = Name("Sub ", Words, i * 11 + 2);
            double warm = r.NextDouble() * .6, tri = r.NextDouble() < .4 ? r.NextDouble() * .5 : 0, secs = .6 + r.NextDouble() * 2.4, oct = r.NextDouble() < .3 ? r.NextDouble() * .3 : 0;
            int tr = r.NextDouble() < .12 ? -12 : 0;
            jobs.Add(() => Sub(n, warm, tri, secs, oct, tr));
        }
        var made = new Sound[jobs.Count];
        Parallel.For(0, jobs.Count, i => made[i] = jobs[i]());
        // keep each section together in the bank's order
        foreach (var cat in new[] { "808", "BASS", "DONK", "REESE", "SUB" })
        {
            int at = list.FindLastIndex(x => x.Category == cat) + 1;
            var add = made.Where(x => x.Category == cat).ToList();
            list.InsertRange(at, add);
        }
    }

    /// <summary>A donk: a short knock at C2 (sine plus a little square), pitch dropping from `drop` x in `dropMs`,
    /// a decay of `decay` s, a ringing band-pass around the 3rd-5th harmonic (`ring`) and a click (`knock`).</summary>
    static Sound Donk(string name, double drop, double dropMs, double decay, double ring, double knock)
    {
        int sr = Engine.SampleRate, n = (int)(sr * (decay * 5 + .15));
        var raw = new double[n]; double ph = 0, peak = 1e-9, lp = 0, bp = 0;
        const double f0 = 65.406;
        for (int i = 0; i < n; ++i)
        {
            double t = i / (double)sr;
            double f = f0 * (1 + (drop - 1) * Math.Exp(-t / (dropMs / 1000)));
            ph += f / sr; if (ph >= 1) ph -= 1;
            double x = Math.Sin(2 * Math.PI * ph) + .35 * (ph < .5 ? 1 : -1);
            // the hollow ring: a resonant band-pass that follows the pitch
            double fc = Math.Min(8000, f * (3 + ring * 2)), g = 2 * Math.Sin(Math.PI * fc / sr), q = .12;
            double hp = x - lp - q * bp; bp += g * hp; lp += g * bp;
            double y = (1 - ring) * x + ring * bp * 1.6;
            y += knock * Math.Exp(-t / .003) * Math.Sin(2 * Math.PI * 2400 * t);
            y *= Math.Exp(-t / decay) * Math.Min(1, t / .001);
            raw[i] = Math.Tanh(y * 1.4); peak = Math.Max(peak, Math.Abs(raw[i]));
        }
        var d = new float[n];
        for (int i = 0; i < n; ++i) d[i] = (float)(raw[i] / peak * .8 * Math.Min(1, (n - i) / (sr * .01)));
        return new Sound { Name = name, Data = d, Root = 36, Category = "DONK" };
    }

    /// <summary>A Reese: `voices` saws detuned by `detuneHz` Hz drifting against each other, a low-pass at `cut` Hz
    /// with a slow sweep (`sweep`, 0..1) and optional drive.</summary>
    static Sound Reese(string name, double detuneHz, int voices, double cut, double sweep, double drive)
    {
        int sr = Engine.SampleRate, n = sr * 3;
        var raw = new double[n]; var ph = new double[voices]; double peak = 1e-9, lp = 0, bp = 0;
        const double f0 = 65.406;
        for (int i = 0; i < n; ++i)
        {
            double t = i / (double)sr, x = 0;
            for (int v = 0; v < voices; ++v)
            {
                double off = voices == 1 ? 0 : (v / (double)(voices - 1) - .5) * 2 * detuneHz;
                ph[v] += (f0 + off) / sr; if (ph[v] >= 1) ph[v] -= 1;
                x += 2 * ph[v] - 1;
            }
            x /= voices;
            double fc = cut * (1 + sweep * Math.Sin(2 * Math.PI * .35 * t)), g = 2 * Math.Sin(Math.PI * Math.Min(12000, fc) / sr), q = .55;
            double hp = x - lp - q * bp; bp += g * hp; lp += g * bp;
            double y = lp; if (drive > 0) y = Math.Tanh(y * (1 + drive * 3));
            y *= Math.Min(1, t / .008) * Math.Min(1, (n - i) / (sr * .04));
            raw[i] = y; peak = Math.Max(peak, Math.Abs(y));
        }
        var d = new float[n];
        for (int i = 0; i < n; ++i) d[i] = (float)(raw[i] / peak * .8);
        return new Sound { Name = name, Data = d, Root = 36, Category = "REESE" };
    }

    /// <summary>A sub at C1: sine (with `tri` of a triangle), soft-clipped by `warmth`, an optional octave on top,
    /// `seconds` long with a slow tail; `transpose` in semitones (the Deep 30 sits an octave lower).</summary>
    static Sound Sub(string name, double warmth, double tri, double seconds, double octave = 0, int transpose = 0)
    {
        int sr = Engine.SampleRate, n = (int)(sr * seconds);
        var d = new float[n]; double ph = 0, f0 = 32.703 * Math.Pow(2, transpose / 12.0);
        for (int i = 0; i < n; ++i)
        {
            double t = i / (double)sr;
            ph += f0 / sr; if (ph >= 1) ph -= 1;
            double s = (1 - tri) * Math.Sin(2 * Math.PI * ph) + tri * (1 - 4 * Math.Abs(ph - .5)) + octave * Math.Sin(4 * Math.PI * ph);
            if (warmth > 0) s = Math.Tanh(s * (1 + warmth * 3)) / Math.Tanh(1 + warmth * 3);
            double env = Math.Min(1, t / .004) * (seconds < 1 ? Math.Exp(-t / (seconds * .4)) : Math.Exp(-t / (seconds * .9)));
            d[i] = (float)(s * env * .8 * Math.Min(1, (n - i) / (sr * .05)));
        }
        return new Sound { Name = name, Data = d, Root = 24 + transpose, Category = "SUB" };
    }

    // ------------------------------------------------------------------ your own WAVs

    /// <summary>One of the person's own 808 WAVs: trimmed, levelled and tuned by ear (its pitch found by autocorrelation).</summary>
    public static Sound FromFile(string path)
    {
        var x = Wav.ReadMono(path);
        int sr = Engine.SampleRate;
        float peak = 0; int peakAt = 0;
        for (int i = 0; i < x.Length; ++i) if (Math.Abs(x[i]) > peak) { peak = Math.Abs(x[i]); peakAt = i; }
        if (peak < 1e-4f) throw new InvalidDataException("That file is silent.");
        int start = 0; while (start < x.Length && Math.Abs(x[start]) < peak * 0.01f) ++start;
        int len = Math.Min(x.Length - start, sr * 6);
        var d = new float[len + 4];
        float gain = 0.82f / peak;
        for (int i = 0; i < len; ++i) d[i] = x[start + i] * gain * (float)Math.Min(1, (len - i) / (sr * 0.01));
        // pitch: normalised autocorrelation over 250 ms, 25..130 Hz, once the opening pitch drop has settled
        int pk = Math.Max(0, peakAt - start);
        int from = pk + (int)(sr * 0.15);
        if (from + sr * 0.3 > len) from = pk + (int)(sr * 0.05);
        int n = Math.Min((int)(sr * 0.25), len - from - sr / 25 - 1);
        double root = 24, best = 0; int bestLag = 0;
        if (n > sr / 20)
        {
            int lo = sr / 130, hi = sr / 25;
            var rr = new double[hi + 2];
            for (int lag = lo - 1; lag <= hi + 1; ++lag)
            {
                double xy = 0, xx = 0, yy = 0;
                for (int i = from; i < from + n; i += 2) { xy += d[i] * d[i + lag]; xx += d[i] * d[i]; yy += d[i + lag] * d[i + lag]; }
                rr[lag] = xy / (Math.Sqrt(xx * yy) + 1e-12);
            }
            for (int lag = lo; lag <= hi; ++lag) if (rr[lag] > best) { best = rr[lag]; bestLag = lag; }
            if (best >= 0.5 && bestLag > 0)
            {
                for (int lag = lo; lag < bestLag; ++lag)
                    if (rr[lag] >= rr[lag - 1] && rr[lag] >= rr[lag + 1] && rr[lag] > best * 0.85) { bestLag = lag; break; }
                double a = rr[bestLag - 1], b = rr[bestLag], c = rr[bestLag + 1], den = a - 2 * b + c;
                double exact = bestLag + (Math.Abs(den) > 1e-12 ? 0.5 * (a - c) / den : 0);
                root = 69 + 12 * Math.Log2(sr / exact / 440);
            }
        }
        return new Sound { Name = System.IO.Path.GetFileNameWithoutExtension(path), Data = d, Root = root, Mine = true, Path = path, Tuned = best >= 0.5, Category = "MINE" };
    }
}
