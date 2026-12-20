using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace Subline;

/// <summary>The face: laid out at 760 x 470 and scaled to the window (1.5x by default).</summary>
public sealed partial class MainForm : Form
{
    const float W = 760, H = 470;
    static Color Bg = Hex("#050506"), Ink = Hex("#0e0f12"), Outline = Hex("#484a54"), Track = Hex("#32343b"),
        TextC = Hex("#dbdcde"), Dim = Hex("#94959f"), Accent = Hex("#ff3030"), Edge = Hex("#2f323b"), Pale = Hex("#ffc8c8"), Deep = Hex("#a3081c");
    static Color Hex(string h) => ColorTranslator.FromHtml(h);
    static Color A(Color c, double a) => Color.FromArgb((int)Math.Clamp(a * 255, 0, 255), c);
    static Color InkOn(Color c) => (0.2126 * c.R + 0.7152 * c.G + 0.0722 * c.B) > 140 ? Hex("#141008") : Color.White;

    enum View { Main, Dragon, Themes, Genres, Keys, Neural }
    static Theme T = ThemeBank.All[0];
    int themeIndex, themeFamily, themePage;
    int genreIndex, pickBars = 8;   // a new session starts on 8 bars
    bool genreLock;                           // a locked genre is left alone by the dice
    View genreBack = View.Main;               // where the genre page returns to
    bool blank = true;                        // the plug-in opens with an empty line, ready for CAPTURE
    readonly bool[] knobLock = new bool[4];   // a locked knob keeps its value when a line is rolled
    Key pickKey = new() { Pc = 5, Minor = true };
    View view = View.Main;
    public static int TestTheme = -1;
    public static string TestGenre;   // --genre <name>: a test picture in that genre (not saved)
    public static string TestView = "";
    public static string TestScene = "";
    public static int TestBody = -1;
    public static string FramesDir;                        // a test option: save the face at a few times, then exit
    public static double[] FrameTimes = { 0, .5, 1 };       // those times, in seconds
    public static double TestTime = double.NaN;             // freezes the face at this time while it is set

    // the themes worn this session, so BACK and FORWARD on the front can return to them like a browser
    readonly List<int> themeHistory = new(); int themeHistPos = -1; bool walkingHistory;

    void ApplyTheme(int i, bool save = true)
    {
        themeIndex = Math.Clamp(i, 0, ThemeBank.All.Count - 1);
        if (!walkingHistory && (themeHistPos < 0 || themeHistory[themeHistPos] != themeIndex))
        {
            if (themeHistPos < themeHistory.Count - 1) themeHistory.RemoveRange(themeHistPos + 1, themeHistory.Count - themeHistPos - 1);
            themeHistory.Add(themeIndex); themeHistPos = themeHistory.Count - 1;
        }
        T = ThemeBank.All[themeIndex];
        Bg = T.Bg; Ink = T.Ink; Outline = T.Outline; Track = T.Track; TextC = T.Text; Dim = T.Dim;
        Accent = T.Accent; Edge = T.Edge; Pale = T.Pale; Deep = T.Deep;
        paintShift = 0;   // a new skin brings its own paint; the car you picked stays (round 58: car over the theme)
        BackColor = Bg;
        if (save) ThemeBank.Save(themeIndex);
        stageKey = null;
        Invalidate();
    }

    readonly string shotPath;
    public int ExitCode;
    public void StartInEdit() { editing = true; RollEnter(); }

    public static Size TestSize = Size.Empty;              // a test option: --size 1860x1230
    public static bool ShowList;   // a test option: picture with the 808 list open
    public static bool TestLock;   // a test option: picture with a locked bar
    public static string[] TestMine = Array.Empty<string>();
    int frames;
    readonly System.Windows.Forms.Timer timer = new() { Interval = 16 };
    readonly Engine engine = new();
    AudioOut audio;

    LoopInfo loop; Line line; uint seed = 0x5EED0001;
    bool[] locks;
    readonly Stack<Line> undo = new();
    string status = "";
    bool editing, trainsOpen, busy;
    float scale = 1.5f, offX, offY;
    PointF mouse;

    // knobs: id, name, min, max, default, value
    sealed class Knob { public string Id, Name, Unit; public double Min, Max, Def, Val; public PointF C; public float S = 1; }
    readonly Knob[] knobs =
    {
        new() { Id = "rolls", Name = "ROLLS", Min = 0, Max = 100, Def = 30, Val = 30, Unit = "%" },
        new() { Id = "slide", Name = "SLIDE", Min = 0, Max = 100, Def = 0, Val = 0, Unit = "%" },
        new() { Id = "drive", Name = "DRIVE", Min = 0, Max = 100, Def = 0, Val = 0, Unit = "%" },
        new() { Id = "stops", Name = "DENSITY", Min = 0, Max = 100, Def = 40, Val = 40, Unit = "%" },
    };
    Knob K(string id) => knobs.First(k => k.Id == id);
    double tail = 100, volume = 0, bpm = 140;

    sealed class Mini
    {
        public string Id, Label, Unit = ""; public double Val, Min, Max, Def; public PointF C; public float R = 15;
        public Func<double, string> Fmt;
        public string Text => Fmt != null ? Fmt(Val) : $"{Val:0}{Unit}";
    }
    readonly List<Mini> minis = new();
    Mini miniDrag; float miniY0; double miniV0;

    // what's being dragged
    string dragId; float dragY0; double dragV0;

    public MainForm(string screenshot)
    {
        shotPath = screenshot;
        Text = $"{Logo.Brand} — 808 bass engine · EightFold Audio ({Logo.Mark})";
        try { Icon = Logo.MakeIcon(Hex("#f5b53d"), Hex("#ff4a3d"), Hex("#121318"), Hex("#f4f5f7")); } catch { }
        themeIndex = TestTheme >= 0 ? Math.Clamp(TestTheme, 0, ThemeBank.All.Count - 1)
            : shotPath != null ? Math.Max(0, ThemeBank.IndexOf(ThemeBank.Default)) : ThemeBank.Load();
        ApplyTheme(themeIndex, save: false);
        if (TestBody >= 0) photoBody = Math.Clamp(TestBody, 0, Stage.Bodies.Length - 1);
        if (TestView == "dragon") view = View.Dragon;
        else if (TestView == "themes") view = View.Themes;
        else if (TestView == "genres") view = View.Genres;
        else if (TestView == "keys") view = View.Keys;
        else if (TestView == "neural") view = View.Neural;
        else if (TestView.StartsWith("neural:", StringComparison.Ordinal))
        {
            // a picture of the page with a transcription on it: --view neural:<file.wav>
            view = View.Neural;
            var au = Wav.ReadMono(TestView[7..]); SetNeuralSource(au, Path.GetFileNameWithoutExtension(TestView[7..]));
            nnNotes = Neural.Transcribe(au, Engine.SampleRate, nn, null, CancellationToken.None, out nnNote, out nnOnset);
        }
        else if (TestView == "roll") editing = true;
        DoubleBuffered = true;
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
        BackColor = Bg;
        var wa = Screen.PrimaryScreen?.WorkingArea ?? new Rectangle(0, 0, 1600, 900);
        float s = Math.Min(1.5f, Math.Min(wa.Width * 0.92f / W, wa.Height * 0.88f / H));
        ClientSize = new Size((int)(W * s), (int)(H * s));
        if (TestSize.Width > 200 && TestSize.Height > 150) ClientSize = TestSize;
        AllowDrop = true;
        KeyPreview = true;
        if (shotPath != null) { StartPosition = FormStartPosition.Manual; Location = new Point(wa.Left + 30, wa.Top + 30); }
        else { StartPosition = FormStartPosition.CenterScreen; RestoreSize(); }
        MinimumSize = SizeFromClientSize(new Size((int)(W * MinZoom / 100f), (int)(H * MinZoom / 100f)));

        // two knobs each side of the car stage
        // four knobs in a row on the control strip, under the car
        for (int ki = 0; ki < 4; ++ki) { knobs[ki].C = new PointF(62 + ki * 60, 356); knobs[ki].S = KnobS; }
        LoadCar();
        if (TestBody < 0 && shotPath == null) LoadCarPick();   // test pictures keep each theme's own car
        LoadKnobLocks();
        if (TestView.StartsWith("car:", StringComparison.Ordinal))
        {
            var parts = TestView[4..].Split(':');
            int cs = Array.FindIndex(TrunkCar.Styles, x => x.Name.Equals(parts[0], StringComparison.OrdinalIgnoreCase)); if (cs >= 0) carStyle = cs;
            if (parts.Length > 1 && int.TryParse(parts[1], out int inch)) { int r = Array.IndexOf(TrunkCar.RimSizes, inch); if (r >= 0) rimIndex = r; }
        }

        // the Dragon page: four columns of compact knobs, in engine order
        (string id, string label, double lo, double hi, double val, string unit)[] setups =
        {
            ("unison", "UNISON", 1, 8, 1, ""), ("detune", "DETUNE", 0, 50, 12, "¢"),
            ("spread", "SPREAD", 0, 100, 55, "%"), ("level", "LEVEL", 0, 100, 70, "%"),
            ("dragon", "GROWL", 0, 100, 0, "%"),
            ("sub", "SUB", 0, 100, 0, "%"), ("fm", "FM", 0, 100, 0, "%"),
            ("swing", "SWING", 0, 100, 0, "%"), ("cutoff", "CUTOFF", 0, 100, 100, "%"),
            ("reso", "RESO", 0, 100, 0, "%"),
            ("attack", "ATTACK", 0, 200, 0, " ms"), ("decay", "DECAY", 1, 2000, 300, " ms"),
            ("sustain", "SUSTAIN", 0, 100, 100, "%"), ("release", "RELEASE", 1, 400, 6, " ms"),
        };
        for (int i = 0; i < setups.Length; ++i)
        {
            var (id, label, lo, hi, val, unit) = setups[i];
            var m = new Mini { Id = id, Label = label, Min = lo, Max = hi, Val = val, Def = val, Unit = unit, R = 18 };
            m.C = new PointF(336 + (i % 5) * 84, 146 + (i / 5) * 66);
            if (id == "unison") m.Fmt = v => v.ToString("0");
            minis.Add(m);
        }
        SyncMinis();

        LoadGenre();
        if (TestGenre != null) { int tg = Array.FindIndex(Gen.Genres, x => x.Name.Equals(TestGenre, StringComparison.OrdinalIgnoreCase)); if (tg >= 0) genreIndex = tg; }
        blank = string.IsNullOrEmpty(TestView) || TestView is "themes" or "genres";
        SetLoop(TestView is "rolldemo" or "scales" or "rollscale" ? Gen.Demo() : Stretch(Gen.Demo(), 8), keepSeed: true, fresh: false);
        if (blank) { bpm = Gen.TempoOf(genreIndex).Typical; loop.Bpm = bpm; PushEngine(); }   // the genre's own tempo
        status = blank ? "Empty line: CAPTURE what's playing, drop a loop, or press KNOKK" : "Drop a WAV loop here, LOAD LOOP, or CAPTURE what's playing · SPACE plays";
        if (TestView == "generate") Generate();
        if (shotPath == null) LoadMine();
        else
        {
            foreach (var p in TestMine) { var mine = Sound.FromFile(p); engine.Train = engine.AddSound(mine); status = $"Added {mine.Name}: root {mine.Root:0.00} ({(mine.Tuned ? "tuned" : "pitch unclear")})"; }
            if (ShowList) trainsOpen = true;
        }
        if (TestLock) ToggleLock(1);
        if (TestView == "favs") { trainsOpen = true; soundTab = "FAVS"; }
        if (TestView == "yours") { foreach (var ls in Sound.LinkedSounds()) engine.AddSound(ls); trainsOpen = true; soundTab = "MINE"; trainPage = 1; }
        if (TestView == "type808") { patMode = PatMode.Complex; type808 = 9; view = View.Dragon; Rewrite(); }
        if (TestView == "rolldemo") { editing = true; RollDemo(); }
        else if (TestView == "scales") { editing = true; RollDemo(); scaleIndex = 3; scaleRoot = loop.Key.Pc; scaleLock = true; scaleOpen = true; }
        else if (TestView == "rollscale") { editing = true; RollDemo(); scaleIndex = 6; scaleRoot = loop.Key.Pc; scaleLock = true; }
        else if (editing) RollEnter();

        // a picture for a check: render the car now, so it's in the first frames
        if (shotPath != null && !editing) { scale = Math.Min(ClientSize.Width / W, ClientSize.Height / H); EnsureScene(true); }
        timer.Tick += (_, _) => Frame();
        timer.Start();
        if (shotPath == null) { audio = new AudioOut(engine); if (!audio.Ok) status = "No sound output was found; you can still write and save lines."; }
    }

    // `--runtiming file.txt`: show the window as a person would see it, paint for a few seconds, write how long each
    // frame took, then close. The screenshot path paints into a hidden window, which can be slower than the real one.
    public static string RunTimingPath;
    public static int RunTimingMs = 4000;

    protected override bool ShowWithoutActivation => shotPath != null;

    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    protected override void OnShown(EventArgs e)
    {
        base.OnShown(e);
        if (shotPath != null) SetWindowPos(Handle, new IntPtr(1), 0, 0, 0, 0, 0x0001 | 0x0002 | 0x0010);   // bottom, no move, no size, no activate
        if (RunTimingPath != null)
        {
            var stop = new System.Windows.Forms.Timer { Interval = 200 };
            stop.Tick += (_, _) =>
            {
                if (life.ElapsedMilliseconds < RunTimingMs) return;
                stop.Stop();
                try { File.WriteAllLines(RunTimingPath, timing.Append($"{frames} frames, {ClientSize.Width}x{ClientSize.Height}")); } catch { }
                Close();
            };
            stop.Start();
        }
    }

    protected override void OnFormClosed(FormClosedEventArgs e) { capture.Stop(); audio?.Dispose(); base.OnFormClosed(e); }

    void Frame()
    {
        frames++;
        if (frames % 15 == 0) DeckWatch();   // the deck's undo steps (round 63)
        if (shotPath != null && frames == 120) { SaveShot(); return; }
        if (engine.Playing || capture.Running || listening || shotPath != null || frames % 4 == 0) Invalidate();
    }

    void SaveShot()
    {
        try
        {
            timer.Stop();
            if (FramesDir != null)
            {
                // the same face at a few moments, so moving weather can be seen frame by frame
                Directory.CreateDirectory(FramesDir);
                foreach (var tsec in FrameTimes)
                {
                    TestTime = tsec;
                    using var fb = new Bitmap(ClientSize.Width, ClientSize.Height);
                    using (var fg = Graphics.FromImage(fb)) Draw(fg, ClientSize);
                    fb.Save(Path.Combine(FramesDir, $"frame-{tsec:0.00}s.png"), ImageFormat.Png);
                }
                TestTime = double.NaN;
                ExitCode = 0;
                Close();
                return;
            }
            var dir = Path.GetDirectoryName(Path.GetFullPath(shotPath));
            if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
            using var bmp = new Bitmap(ClientSize.Width, ClientSize.Height);
            using (var g = Graphics.FromImage(bmp)) Draw(g, ClientSize);
            bmp.Save(shotPath, ImageFormat.Png);
            if (Timing) File.WriteAllLines(Path.ChangeExtension(shotPath, ".timing.txt"), timing.Prepend($"saved at {life.ElapsedMilliseconds} ms"));
            ExitCode = 0;
        }
        catch (Exception ex) { Console.Error.WriteLine("screenshot failed: " + ex.Message); ExitCode = 1; }
        Close();
    }

    // ------------------------------------------------------------------ state

    void SetLoop(LoopInfo l, bool keepSeed = false, bool fresh = true)
    {
        if (fresh) blank = false;   // a captured, loaded or generated loop gets a line written over it
        loop = l; bpm = l.Bpm;
        locks = new bool[Math.Max(1, l.Bars)];
        heard = null; followBass = false;
        if (!keepSeed) seed = (uint)Environment.TickCount * 2654435761u + 7;
        undo.Clear();
        Rewrite();
    }

    void Rewrite()
    {
        // a line the detector heard in a capture stays as heard until NEW LINE writes a fresh one
        if (followBass && heard != null && heard.Ticks == loop.Bars * Gen.TPB)
        {
            // round 64, as the plug-in: a heard line answers ROLLS, SLIDE and DENSITY too (from the line as heard)
            line = heard.Clone();
            var gdh = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
            lastKnobs = Knobs.Apply(line, loop, K("stops").Val, K("rolls").Val, K("slide").Val, seed, gdh.Roll, gdh.Slide, gdh.Slide > 0);
            Finish(line); if (editing) line.Poly ??= line.ToNotes(); PushEngine(); return;
        }
        if (blank) { line = new Line(Math.Max(1, loop.Bars) * Gen.TPB); PushEngine(); return; }
        // as the plug-in: KITS writes one of the person's patterns as it is; COMPLEX and CREATIVE write the genre over a
        // real rhythm (a captured beat's kick when it's followed, else one of the genre's kits); SUB a clean sub
        string gname = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)].Name;
        bool onBeat = followBeat && beatRhythm != null && patMode != PatMode.Sub;
        Gen.Rhythm rh = onBeat ? beatRhythm : patMode is PatMode.Complex or PatMode.Creative ? KitCache.RhythmFor(gname, seed) : null;
        Line next = null; lastKit = "";
        if (patMode is PatMode.Creative or PatMode.Complex && !onBeat && type808 > 0) next = Types808.Write(loop, type808, seed, K("slide").Val);
        if (patMode == PatMode.Kits && !onBeat) next = KitCache.WriteKit(loop, gname, seed, out lastKit);
        if (next == null && patMode != PatMode.Sub)
            next = Gen.Write(loop, K("stops").Val, K("slide").Val, K("rolls").Val, seed, genreIndex, patMode == PatMode.Creative ? 1 : 0, rh);
        // ROLLS, SLIDE and DENSITY work on every line, the original's way (Knobs.cs): kits, kit rhythms and 808 TYPES too
        bool typed = patMode is PatMode.Creative or PatMode.Complex && type808 > 0;
        if (next != null && !onBeat && patMode != PatMode.Sub && (lastKit.Length > 0 || typed || (rh != null && !rh.FromBeat)))
        {
            var gd = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
            lastKnobs = Knobs.Apply(next, loop, K("stops").Val, K("rolls").Val, K("slide").Val, seed, gd.Roll, gd.Slide, gd.Slide > 0);
        }
        else lastKnobs = null;
        next ??= WriteSimple(loop);
        // a locked bar keeps what it has while the other bars are written again
        bool sameLength = line != null && line.Ticks == next.Ticks;
        if (locks != null && sameLength)
            for (int b = 0; b < loop.Bars && b < locks.Length; ++b)
                if (locks[b])
                    for (int t = b * Gen.TPB, e = Math.Min(next.Ticks, (b + 1) * Gen.TPB); t < e; ++t)
                    { next.Notes[t] = line.Notes[t]; next.Flags[t] = line.Flags[t]; next.Holds[t] = line.Holds[t]; next.Vel[t] = line.Vel[t]; next.Swoop[t] = line.Swoop[t]; next.SwAt[t] = line.SwAt[t]; next.SwLen[t] = line.SwLen[t]; }
        // a locked bar that was edited in the piano roll keeps its chords, velocities and colours too
        if (locks != null && sameLength && line.Poly != null && locks.Any(v => v))
        {
            bool Locked(int t) { int b = t / Gen.TPB; return b < locks.Length && locks[b]; }
            next.Poly = next.ToNotes().Where(n => !Locked(n.Start)).Concat(line.Poly.Where(n => Locked(n.Start)).Select(n => n.Copy())).ToList();
            next.SyncFromPoly();
        }
        line = next;
        Finish(line);   // everything stays in the scale, the 808 range and the grid
        if (editing) line.Poly ??= line.ToNotes();
        PushEngine();
    }

    void ToggleLock(int b)
    {
        if (locks == null || b < 0 || b >= locks.Length) return;
        locks[b] = !locks[b];
        status = locks[b] ? $"Bar {b + 1} is locked: KNOKK and the knobs leave it as it is" : $"Bar {b + 1} is unlocked again";
        Invalidate();
    }

    void PushEngine()
    {
        engine.Slide = K("slide").Val; engine.Drive = K("drive").Val; engine.Tail = tail; engine.Volume = volume;
        SyncMinis();
        engine.SetLine(line, loop.Bpm, loop.Bars, loop.Audio);
    }

    void NewLine()
    {
        seed = seed * 1664525u + 1013904223u ^ (uint)Environment.TickCount;
        followBass = false;   // SPIN / KNOKK writes a fresh pattern (the heard line is kept for FOLLOW)
        blank = false;
        RandomizeKnobs();
        if (!patLock && !followBeat) patMode = new[] { PatMode.Creative, PatMode.Complex, PatMode.Kits }[(seed >> 7) % 3];
        undo.Push(line.Clone());
        Rewrite();
        Remember();
        bool barLocks = locks != null && locks.Any(v => v);
        int rolled = knobLock.Count(v => !v);
        status = barLocks ? "A knokk around the locked bars" : rolled > 0 ? $"Knokk - {rolled} unlocked knob{(rolled == 1 ? "" : "s")} rolled" : "Knokk - every knob is locked";
        if (followBeat && beatRhythm != null) status = $"Knokk on your beat's kick ({beatRhythm.Hits.Count} kicks)";
        else if (patMode == PatMode.Kits && lastKit.Length > 0) status = "KITS: " + lastKit;
        status += $" - pattern {HistoryLabel}";
    }

    // ------------------------------------------------------------------ the KNOKK history (front UNDO / REDO)
    readonly List<Line> history = new(); int historyPos = -1;
    string HistoryLabel => history.Count == 0 ? "0/0" : $"{historyPos + 1}/{history.Count}";
    void Remember()
    {
        history.Add(line.Clone());
        if (history.Count > 300) history.RemoveAt(0);
        historyPos = history.Count - 1;
    }
    void HistoryStep(int dir)
    {
        if (history.Count == 0) { status = "No patterns yet: press KNOKK"; return; }
        int np = historyPos + dir;
        if (np < 0) { status = $"That's the first pattern of this session (1/{history.Count})"; return; }
        if (np >= history.Count) { status = "That's the newest pattern - KNOKK writes another"; return; }
        historyPos = np;
        line = history[np].Clone();
        PushEngine();
        status = $"{(dir < 0 ? "Back to" : "Forward to")} pattern {HistoryLabel}";
        Invalidate();
    }
    // the captured beat's kick: while followed, every KNOKK lands on it (FOLLOW ROOTS lets it go)
    Gen.Rhythm beatRhythm; bool followBeat;


    /// <summary>NEW LINE rolls the four knobs unless they are locked: rolls, slide, drive and density all change
    /// within musical ranges, bent by the genre the line is written in. Locked knobs keep exactly what they show.</summary>
    void RandomizeKnobs()
    {
        var gr = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
        uint s = seed ^ 0x9E3779B9u;
        double Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777215.0; }
        if (!knobLock[0]) K("rolls").Val = Math.Round(Math.Clamp((18 + Next() * 58) * gr.Roll, 0, 100));
        if (!knobLock[1]) K("slide").Val = Math.Round(Math.Clamp((Next() * 46) * gr.Slide, 0, 100));
        if (!knobLock[2]) K("drive").Val = Math.Round(Math.Clamp((Next() * 58) * (.55 + gr.Density * .55), 0, 100));
        if (!knobLock[3]) K("stops").Val = Math.Round(Math.Clamp((16 + Next() * 54) * gr.Density, 0, 100));
        PushEngine();
    }

    // ------------------------------------------------------------------ genre: pick, roll, lock, tempo

    static string GenreFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "genre.txt");

    void LoadGenre()
    {
        if (shotPath != null) return;
        try
        {
            if (!File.Exists(GenreFile)) return;
            var parts = File.ReadAllText(GenreFile).Trim().Split('|');
            int gi = Array.FindIndex(Gen.Genres, x => x.Name == parts[0]);
            if (gi >= 0) genreIndex = gi;
            genreLock = parts.Length > 1 && parts[1] == "1";
        }
        catch { }
    }

    void SaveGenre()
    {
        if (shotPath != null) return;
        try { Directory.CreateDirectory(Path.GetDirectoryName(GenreFile)); File.WriteAllText(GenreFile, $"{Gen.Genres[genreIndex].Name}|{(genreLock ? 1 : 0)}"); } catch { }
    }

    /// <summary>Wear a genre: without a loop of your own the tempo moves to where that genre lives (its BPM range
    /// is a lesson as much as a setting); with a captured or loaded loop the loop's tempo stays and you are told if
    /// it sits outside the genre's usual range. A written line is written again in the new style.</summary>
    void PickGenre(int gi, string how)
    {
        genreIndex = Math.Clamp(gi, 0, Gen.Genres.Length - 1);
        var gr = Gen.Genres[genreIndex]; var tp = Gen.TempoOf(genreIndex);
        string tempo;
        if (loop.Audio == null)
        {
            bpm = tp.Typical; loop.Bpm = bpm;
            tempo = $"tempo set to {tp.Typical} BPM";
        }
        else
        {
            double b = loop.Bpm;
            bool half = b * 2 >= tp.Lo && b * 2 <= tp.Hi, dbl = b / 2 >= tp.Lo && b / 2 <= tp.Hi;
            tempo = b >= tp.Lo && b <= tp.Hi ? $"your loop's {b:0} BPM fits"
                : half ? $"your loop's {b:0} BPM works as half-time ({b * 2:0})"
                : dbl ? $"your loop's {b:0} BPM works as double-time ({b / 2:0})"
                : $"your loop is {b:0} BPM, outside {gr.Name}'s usual range";
        }
        if (!blank) { undo.Push(line.Clone()); Rewrite(); } else PushEngine();
        SaveGenre();
        status = $"{how}{gr.Name}: {tp.Lo}-{tp.Hi} BPM, {tempo}";
        Invalidate();
    }

    void RandomGenre()
    {
        if (genreLock) { status = $"{Gen.Genres[genreIndex].Name} is locked: unlock the genre to roll it"; Invalidate(); return; }
        int n = Gen.Genres.Length, pick = Random.Shared.Next(n);
        if (n > 1 && pick == genreIndex) pick = (pick + 1 + Random.Shared.Next(n - 1)) % n;
        PickGenre(pick, "Random genre - ");
        // the whole pattern switches to one that belongs to the new genre (round 38)
        string picked = status; NewLine(); status = picked;
    }

    void ToggleGenreLock()
    {
        genreLock = !genreLock; SaveGenre();
        status = genreLock ? $"{Gen.Genres[genreIndex].Name} is locked: the dice leave it alone" : "Genre unlocked: the dice can roll it";
        Invalidate();
    }

    /// <summary>BACK / FORWARD on the front: walk the themes worn this session; past either end, step through the
    /// bank in order.</summary>
    void StepTheme(int dir)
    {
        int n = ThemeBank.All.Count, next;
        int hp = themeHistPos + dir;
        walkingHistory = true;
        if (hp >= 0 && hp < themeHistory.Count) { themeHistPos = hp; next = themeHistory[hp]; ApplyTheme(next); }
        else
        {
            walkingHistory = false;
            next = ((themeIndex + dir) % n + n) % n;
            if (dir < 0)
            {
                // stepping back past the start of the history: the older theme goes in front of it
                ApplyThemeNoHistory(next); themeHistory.Insert(0, next); themeHistPos = 0;
            }
            else ApplyTheme(next);
        }
        walkingHistory = false;
        themeFamily = 0; themePage = themeIndex / 24;
        status = $"{(dir < 0 ? "Back" : "Forward")} to {T.Name} ({T.Family})";
    }

    void ApplyThemeNoHistory(int i) { walkingHistory = true; ApplyTheme(i); walkingHistory = false; }

    /// <summary>RESET on the front: the knobs, tail, volume, paint and body back to where they start, the bar locks
    /// off and the line emptied (CTRL+Z brings the old line back). The theme, genre and sound stay.</summary>
    void ResetFront()
    {
        if (engine.Playing) TogglePlay();
        foreach (var k in knobs) k.Val = k.Def;
        tail = 100; volume = 0; paintShift = 0; photoBody = -1; stageKey = null; SaveCarPick();
        if (locks != null) Array.Fill(locks, false);
        if (line != null) undo.Push(line.Clone());
        blank = true;
        if (loop.Audio == null) { bpm = Gen.TempoOf(genreIndex).Typical; loop.Bpm = bpm; }
        Rewrite();
        status = "Reset: knobs, paint and body back to the start, the line is empty (CTRL+Z brings it back)";
        Invalidate();
    }

    void OpenGenres() { if (view != View.Genres) genreBack = view; view = View.Genres; Invalidate(); }

    void LoadLoop(string path)
    {
        if (busy) return;
        if (path.EndsWith(".mid", StringComparison.OrdinalIgnoreCase) || path.EndsWith(".midi", StringComparison.OrdinalIgnoreCase)) { ImportMidi(path); return; }
        busy = true; status = "Listening to the loop…"; Invalidate();
        Task.Run(() =>
        {
            try
            {
                var audioData = Wav.ReadMono(path);
                var (nb, key) = Gen.ParseName(Path.GetFileNameWithoutExtension(path));
                double useBpm = nb > 0 ? nb : bpm;
                var l = Gen.Analyse(audioData, Engine.SampleRate, useBpm, key);
                l.Audio = audioData; l.Name = Path.GetFileNameWithoutExtension(path);
                SetNeuralSource(audioData, l.Name);
                var hr = Beat.NeuralLow(l.Audio, Engine.SampleRate, l.Bpm, l.Bars, Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)].Name is "Drill" or "Jersey Club") ?? BassDetect.Detect(l.Audio, Engine.SampleRate, l.Bpm, l.Bars, detect);   // the plug-in's Knokk Finder network, else the DSP detector
                BeginInvoke(() =>
                {
                    SetLoop(l);
                    ApplyHeard(hr);
                    status = (nb > 0 ? $"Heard {Gen.KeyName(l.Key)} over {l.Bars} bar{(l.Bars > 1 ? "s" : "")}" :
                        $"No tempo in the file name: using {useBpm:0} BPM (drag BPM to change)") + HeardNote(hr);
                    busy = false; Invalidate();
                });
            }
            catch (Exception ex) { BeginInvoke(() => { status = "Couldn't read that loop: " + ex.Message; busy = false; Invalidate(); }); }
        });
    }

    // ------------------------------------------------------------------ CAPTURE: hear what the computer is playing

    readonly SoundCapture capture = new();
    bool listening, captureWired;

    void ToggleCapture()
    {
        if (listening) return;
        if (capture.Running) { capture.Stop(); return; }
        if (busy) return;
        if (!captureWired) { capture.Finished += () => BeginInvoke(CaptureDone); captureWired = true; }
        if (engine.Playing) engine.Stop();   // our own 808 would end up in the recording
        capture.Start();
        status = "Capturing what your computer plays: start the beat, then press STOP (30 s at most)";
        Invalidate();
    }

    void CaptureDone()
    {
        if (capture.Error != null) { status = capture.Error; Invalidate(); return; }
        var raw = capture.Take();
        double peak = raw.Length > 0 ? raw.Max(v => Math.Abs(v)) : 0;
        if (raw.Length < Engine.SampleRate * 2 || peak < 0.003)
        {
            status = peak < 0.003 ? "Nothing was playing. Start the music first, then press CAPTURE" : "That was too short: capture at least a few seconds";
            Invalidate(); return;
        }
        listening = busy = true; status = "Listening to the capture…"; Invalidate();
        Task.Run(() =>
        {
            try
            {
                float g = 0.9f / Math.Max(1e-4f, raw.Max(v => Math.Abs(v)));
                for (int i = 0; i < raw.Length; ++i) raw[i] *= g;
                var l = Gen.AnalyseCapture(raw, Engine.SampleRate);
                l.Name = "Capture";
                SetNeuralSource((float[])raw.Clone(), "Capture");
                // as the plug-in: the capture is lined up on its bar line by its kick (the sound comes back late), the
                // kick becomes the 808's rhythm, and the low end is found by the neural network (Knokk Finder's)
                var au = l.Audio ?? raw;
                var bi = Beat.HearKicks(au, Engine.SampleRate, l.Bpm, l.Bars, .25);
                int shift = bi.Onsets > 0 ? (int)Math.Round(bi.Offset * Engine.SampleRate) : 0;
                if (shift > 0 && shift < au.Length) { var sh = new float[au.Length]; Array.Copy(au, shift, sh, 0, au.Length - shift); au = sh; if (l.Audio != null) l.Audio = au; }
                if (shift != 0) bi = Beat.HearKicks(au, Engine.SampleRate, l.Bpm, l.Bars);
                var hr = Beat.NeuralLow(au, Engine.SampleRate, l.Bpm, l.Bars, Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)].Name is "Drill" or "Jersey Club") ?? BassDetect.Detect(au, Engine.SampleRate, l.Bpm, l.Bars, detect);
                BeginInvoke(() =>
                {
                    SetLoop(l);
                    if (bi.Kick.Hits.Count >= 2) { beatRhythm = bi.Kick; followBeat = true; }
                    ApplyHeard(hr);
                    status = $"Heard {Gen.KeyName(l.Key)} at about {l.Bpm:0} BPM (tempo guessed; drag BPM if it's off)" + HeardNote(hr);
                    listening = busy = false; Invalidate();
                });
            }
            catch (Exception ex) { BeginInvoke(() => { status = "Couldn't read the capture: " + ex.Message; listening = busy = false; Invalidate(); }); }
        });
    }

    void Reanalyse()
    {
        if (loop.Audio == null) { loop.Bpm = bpm; Rewrite(); return; }
        var audioData = loop.Audio; var name = loop.Name; var key = loop.Key;
        var l = Gen.Analyse(audioData, Engine.SampleRate, bpm, key);
        l.Audio = audioData; l.Name = name;
        loop = l; Rewrite();
    }

    void SaveMidi()
    {
        using var d = new SaveFileDialog { Filter = "MIDI file|*.mid", FileName = $"808 line {Gen.KeyName(loop.Key)} {loop.Bpm:0} BPM.mid" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        File.WriteAllBytes(d.FileName, Gen.Midi(Snapped(line), loop.Bpm));
        status = $"Saved {Path.GetFileName(d.FileName)} · locked to {ScaleLabel}";
    }

    void SaveAudio()
    {
        using var d = new SaveFileDialog { Filter = "WAV audio|*.wav", FileName = $"808 line {loop.Bpm:0} BPM.wav" };
        if (d.ShowDialog(this) != DialogResult.OK) return;
        // the bounce plays the line locked to the scale, then the engine goes back to the line as it is
        engine.SetLine(Snapped(line), loop.Bpm, loop.Bars, loop.Audio);
        Wav.WriteStereo16(d.FileName, engine.Bounce());
        PushEngine();
        status = $"Saved {Path.GetFileName(d.FileName)} · locked to {ScaleLabel}";
    }

    double resumeTick;   // where Ctrl+Space paused

    void TogglePlay()
    {
        if (engine.Playing) engine.Stop(); else engine.Start();
        Invalidate();
    }

    // ------------------------------------------------------------------ layout rectangles (face units)

    static readonly RectangleF StripR = new(24, 20, 168, 26), PrevR = new(24, 20, 29, 26), NextR = new(163, 20, 29, 26), LabelR = new(53, 20, 110, 26);
    RectangleF ScreenR => editing ? new RectangleF(24, 70, 712, 352) : new RectangleF(24, 70, 712, 180);
    static readonly RectangleF CardR = new(24, 262, 712, 184);
    static readonly PointF DieC = new(24 + 280 + 76, 262 + 6 + 76);
    static readonly RectangleF CarStageR = new(206, 268, 348, 172);
    static RectangleF CarClickR => HeroR;
    int carStyle = 0, rimIndex = 3;   // BOX on 28s
    /// <summary>The car the person picked (BODY or FAVS), by name, shared with the plug-in: it stays when the theme changes.</summary>
    static string CarPickFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "knokkin-car-pick.txt");
    void SaveCarPick() { try { Directory.CreateDirectory(Path.GetDirectoryName(CarPickFile)); File.WriteAllText(CarPickFile, photoBody >= 0 && photoBody < Stage.Bodies.Length ? Stage.Bodies[photoBody].Name : ""); } catch { } }
    void LoadCarPick() { try { if (!File.Exists(CarPickFile)) return; string n = File.ReadAllText(CarPickFile).Trim(); int i = Array.FindIndex(Stage.Bodies, b => b.Name == n); if (i >= 0) photoBody = i; } catch { } }
    static string CarFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "car.txt");
    void LoadCar()
    {
        try
        {
            if (!File.Exists(CarFile)) return;
            var parts = File.ReadAllText(CarFile).Trim().Split(' ');
            int s = Array.FindIndex(TrunkCar.Styles, x => x.Name == parts[0]); if (s >= 0) carStyle = s;
            if (parts.Length > 1 && int.TryParse(parts[1], out int inch)) { int r = Array.IndexOf(TrunkCar.RimSizes, inch); if (r >= 0) rimIndex = r; }
        }
        catch { }
    }
    void SaveCar()
    {
        try { Directory.CreateDirectory(Path.GetDirectoryName(CarFile)); File.WriteAllText(CarFile, $"{TrunkCar.Styles[carStyle].Name} {TrunkCar.RimSizes[rimIndex]}"); } catch { }
    }

    static string KnobLockFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "knoblocks.txt");
    void LoadKnobLocks()
    {
        try
        {
            if (!File.Exists(KnobLockFile)) return;
            var s = File.ReadAllText(KnobLockFile).Trim();
            for (int i = 0; i < knobLock.Length && i < s.Length; ++i) knobLock[i] = s[i] == '1';
        }
        catch { }
    }
    void SaveKnobLocks()
    {
        try { Directory.CreateDirectory(Path.GetDirectoryName(KnobLockFile)); File.WriteAllText(KnobLockFile, string.Concat(knobLock.Select(v => v ? '1' : '0'))); } catch { }
    }
    RectangleF EditR => editing ? RectangleF.Empty : new RectangleF(EditBtnR.X, EditBtnR.Y, 64, EditBtnR.Height);
    readonly Dictionary<string, RectangleF> buttons = new();
    const float X0 = 34, X1 = 700;

    // ------------------------------------------------------------------ painting

    // with KNOKKIN_TIMING=1 a screenshot run also writes how long start-up and each frame took
    static readonly bool Timing = Environment.GetEnvironmentVariable("KNOKKIN_TIMING") == "1";
    readonly System.Diagnostics.Stopwatch life = System.Diagnostics.Stopwatch.StartNew();
    readonly List<string> timing = new();

    // the breakdown of one frame: Mark("name") closes the part that started at the previous mark. Only with
    // KNOKKIN_TIMING=1, so the shipping path does nothing.
    static string profPart;
    static long profAt;
    static readonly List<string> prof = new();
    static void Mark(string part)
    {
        if (!Timing) return;
        long now = System.Diagnostics.Stopwatch.GetTimestamp();
        if (profPart != null) prof.Add($"{profPart,-12} {(now - profAt) * 1000.0 / System.Diagnostics.Stopwatch.Frequency,7:0.0} ms");
        profPart = part; profAt = now;
    }

    // GDI+ queues its drawing, so a mark flushes first: without this the work lands in whichever part comes next
    static void Mark(Graphics g, string part)
    {
        if (!Timing) return;
        g.Flush(FlushIntention.Sync);
        Mark(part);
    }
    protected override void OnPaint(PaintEventArgs e)
    {
        if (!Timing) { Draw(e.Graphics, ClientSize); return; }
        var sw = System.Diagnostics.Stopwatch.StartNew();
        Draw(e.Graphics, ClientSize);
        timing.Add($"frame {frames} at {life.ElapsedMilliseconds} ms took {sw.ElapsedMilliseconds} ms");
        // steady state, not warm-up: a visible window has painted a while, a screenshot has only a few frames
        if (profPart != null && frames >= (RunTimingPath != null ? 150 : 40)) { timing.AddRange(prof); prof.Clear(); profPart = null; }
    }

    // the sheen over the whole face never changes at a given window size: one gradient brush across the face costs
    // more than the stage does, so it is drawn into a bitmap once and copied per frame
    Bitmap sheen; Size sheenSize;

    void DrawSheen(Graphics g, Size size)
    {
        if (sheen == null || sheenSize != size)
        {
            sheen?.Dispose();
            var b = new Bitmap(Math.Max(2, size.Width), Math.Max(2, size.Height), PixelFormat.Format32bppPArgb);
            using (var gs = Graphics.FromImage(b))
            {
                gs.SmoothingMode = SmoothingMode.AntiAlias;
                gs.TranslateTransform(offX, offY); gs.ScaleTransform(scale, scale);
                using (var br = new LinearGradientBrush(new PointF(0, 0), new PointF(W, H * 0.8f), Color.Transparent, A(Color.White, 0.025)))
                {
                    var blend = new ColorBlend { Colors = new[] { Color.Transparent, Color.Transparent, A(Color.White, 0.03), A(Color.White, 0.008), Color.Transparent }, Positions = new[] { 0f, .52f, .521f, .78f, 1f } };
                    br.InterpolationColors = blend;
                    using var p = Round(new RectangleF(7, 7, W - 14, H - 14), 7); gs.FillPath(br, p);
                }
            }
            sheen = b; sheenSize = size;
        }
        var st = g.Save();
        g.ResetTransform();
        g.DrawImageUnscaled(sheen, 0, 0);
        g.Restore(st);
    }

    void Draw(Graphics g, Size size)
    {
        scale = Math.Min(size.Width / W, size.Height / H);
        offX = (size.Width - W * scale) / 2; offY = (size.Height - H * scale) / 2;
        Mark(g, "clear");
        g.Clear(Bg);
        Mark(g, "frame");   // the border and the faint sheen over the whole face
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        g.TranslateTransform(offX, offY); g.ScaleTransform(scale, scale);

        // frame: the border, then the faint sheen, which is drawn once and copied from there on
        using (var p = Round(new RectangleF(6.5f, 6.5f, W - 13, H - 13), 8)) using (var pen = new Pen(Outline, 1)) g.DrawPath(pen, p);
        DrawSheen(g, size);

        var tsw = Timing ? System.Diagnostics.Stopwatch.StartNew() : null;
        DrawHeader(g);
        Mark(g, "header");
        long tHead = tsw?.ElapsedMilliseconds ?? 0;
        if (view == View.Main)
        {
            if (editing) DrawPianoRoll(g);
            else
            {
                Mark(g, "hero");
                DrawHero(g); long tHero = tsw?.ElapsedMilliseconds ?? 0;
                Mark(g, "strip");
                DrawStrip(g);
                Mark(g, "idle");
                if (Timing && timing.Count < 3) timing.Add($"  header {tHead} ms, hero {tHero - tHead} ms, strip {tsw.ElapsedMilliseconds - tHero} ms");
            }
            if (trainsOpen) DrawTrains(g);
        }
        else
        {
            if (!DrawCarBackdrop(g))
            {
                using (var sc = new SolidBrush(A(T.Bg, T.Light ? .92 : .72))) g.FillRectangle(sc, 0, 60, W, H - 60);
                ThemeBank.Motif(g, T, new RectangleF(0, 60, W, H - 60), .55);
            }
            if (view == View.Themes) DrawThemeBank(g);
            else if (view == View.Genres) DrawGenrePicker(g);
            else if (view == View.Keys) DrawKeyPicker(g);
            else if (view == View.Neural) DrawNeural(g);
            else DrawDragon(g);
        }
        DrawGrip(g, size);
    }

    static GraphicsPath Round(RectangleF r, float rad)
    {
        var p = new GraphicsPath(); float d = rad * 2;
        p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90); p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure(); return p;
    }

    static Font F(float size, bool bold = false) => new("Segoe UI", size, bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel);

    /// <summary>Text with letter spacing (em), centred on cx when align = 0, left at x when 1, right edge at x when -1.</summary>
    static float Spaced(Graphics g, string s, Font f, Color c, float x, float y, float em, int align = 0)
    {
        var fmt = StringFormat.GenericTypographic; float sp = f.Size * em;
        var widths = s.Select(ch => ch == ' ' ? f.Size * 0.28f : g.MeasureString(ch.ToString(), f, 1000, fmt).Width).ToArray();
        float total = widths.Sum() + sp * (s.Length - 1);
        float px = align == 0 ? x - total / 2 : align == 1 ? x : x - total;
        using var br = new SolidBrush(c);
        for (int i = 0; i < s.Length; ++i) { g.DrawString(s[i].ToString(), f, br, px, y, fmt); px += widths[i] + sp; }
        return total;
    }

    void DrawHeader(Graphics g)
    {
        using (var pen = new Pen(A(Accent, .15))) g.DrawLine(pen, 7, 59.5f, 753, 59.5f);
        // the 808 picker
        using (var p = Round(StripR, 4))
        {
            using var br = new SolidBrush(A(Ink, .5)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, .4)); g.DrawPath(pen, p);
        }
        foreach (var (r, left) in new[] { (PrevR, true), (NextR, false) })
        {
            bool hv = r.Contains(mouse);
            if (hv) { using var hb = new SolidBrush(A(Accent, .12)); g.FillRectangle(hb, r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2); }
            using var pen = new Pen(hv ? TextC : Dim, 1.5f) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round };
            float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
            if (left) g.DrawLines(pen, new[] { new PointF(cx + 2.5f, cy - 5), new PointF(cx - 2.5f, cy), new PointF(cx + 2.5f, cy + 5) });
            else g.DrawLines(pen, new[] { new PointF(cx - 2.5f, cy - 5), new PointF(cx + 2.5f, cy), new PointF(cx - 2.5f, cy + 5) });
        }
        using (var f = F(11, true))
        {
            string name = engine.Sounds[Math.Min(engine.Train, engine.Sounds.Length - 1)].Name;
            if (name.Length > 14) name = name[..13].TrimEnd() + "…";
            float w = Spaced(g, name, f, TextC, LabelR.X + LabelR.Width / 2 - 5, 26.5f, .03f);
            float tx = LabelR.X + LabelR.Width / 2 - 5 + w / 2 + 7;
            using var br = new SolidBrush(Dim);
            g.FillPolygon(br, new[] { new PointF(tx - 3, 31), new PointF(tx + 3, 31), new PointF(tx, 35) });
        }
        // which kind of sound is loaded, and where it sits in its own list
        using (var f = F(6.5f, true))
        {
            int cur = Math.Min(engine.Train, engine.Sounds.Length - 1);
            string cat = CatOf(cur); var items = TabItems(cat);
            string tag = $"{SoundTabNames[Array.IndexOf(SoundTabs, cat)]} · {items.IndexOf(cur) + 1} OF {items.Count}";
            Spaced(g, tag, f, A(Accent, .85), StripR.X + 2, 9.5f, .14f, 1);
        }
        // loop info
        using (var f = F(9))
        {
            string info = blank ? $"Empty line · ready to capture · {loop.Bpm:0} BPM" : $"{(loop.Audio == null ? "Demo · " : "")}{Gen.KeyName(loop.Key)} · {loop.Bars} bar{(loop.Bars > 1 ? "s" : "")} · {loop.Bpm:0} BPM";
            using var br = new SolidBrush(Dim);
            var sz = g.MeasureString(info, f);
            g.DrawString(info, f, br, 736 - sz.Width, 9.5f);
            buttons.Clear();
            DrawSizeChip(g, 736 - sz.Width - 8);
        }
        // commands, right to left
        float right = 736;
        bool rec = capture.Running;
        string capLabel = rec ? $"STOP {(int)capture.Seconds / 60}:{(int)capture.Seconds % 60:00}" : listening ? "LISTENING" : "CAPTURE";
        foreach (var (id, label) in new[] { ("dragon", "DECK"), ("themes", "THEMES"), ("save", "MIDI"), ("audio", "WAV"), ("play", engine.Playing ? "STOP" : "PLAY"), ("load", "LOAD"), ("capture", capLabel) })
        {
            using var f = F(8.5f, true);
            float tw = 0; foreach (char ch in label) tw += ch == ' ' ? 2.6f : g.MeasureString(ch.ToString(), f, 100, StringFormat.GenericTypographic).Width + 0.6f;
            bool dot = id == "capture";
            float pad = 10 + (dot ? 11 : 0);
            var r = new RectangleF(right - tw - pad, 31, tw + pad, 20);
            buttons[id] = r; right = r.X - 4;
            bool hv = r.Contains(mouse), on = (id == "play" && engine.Playing) || (dot && (rec || listening)) || (id == "dragon" && view == View.Dragon) || (id == "themes" && view == View.Themes);
            using var p = Round(r, 4);
            using (var br = new SolidBrush(on && dot ? A(Accent, .12) : on ? A(Accent, .10) : A(Ink, .6))) g.FillPath(br, p);
            using (var pen = new Pen(hv || on ? A(Accent, .55) : Edge)) g.DrawPath(pen, p);
            float cx = r.X + r.Width / 2 + (dot ? 6 : 0);
            Spaced(g, label, f, on ? Accent : TextC, cx, 35.5f, .06f);
            if (dot)
            {
                // the record light: steady red when idle, beating with the sound while it listens
                double glow = rec ? .35 + .65 * Math.Min(1, capture.Level * 3) : listening ? .5 + .5 * Math.Sin(frames / 5.0) : .85;
                float dx = r.X + 11, dy = r.Y + r.Height / 2;
                using (var gp = new GraphicsPath())
                {
                    gp.AddEllipse(dx - 7, dy - 7, 14, 14);
                    using var pg = new PathGradientBrush(gp) { CenterColor = A(Accent, .55 * glow), SurroundColors = new[] { A(Accent, 0) } };
                    g.FillPath(pg, gp);
                }
                using var db = new SolidBrush(A(rec ? Hex("#ff5a4a") : Accent, Math.Max(.5, glow))); g.FillEllipse(db, dx - 3, dy - 3, 6, 6);
            }
        }
        // brand, centred in the space between the 808 box and the commands
        // the 8FA signature badge, then the name, as one group centred in the free space
        // a small die between the 808 picker and the badge: a random 808 sound
        var rnd8 = new RectangleF(StripR.Right + 7, StripR.Y + 3, 20, 20);
        buttons["rnd808"] = rnd8;
        DrawDie(g, rnd8, rnd8.Contains(mouse));
        float bcx = (rnd8.Right + 4 + right) / 2;
        using (var gl = new LinearGradientBrush(new RectangleF(bcx - 100, 10, 200, 44), A(Accent, .10), Color.Transparent, 90f))
            g.FillRectangle(gl, bcx - 100, 10, 200, 44);
        using var wf = F(18, true);
        float ww = SpacedWidth(g, Logo.Brand, wf, .2f), badge = 40, gap = 7, gx = bcx - (badge + gap + ww) / 2;
        Logo.Draw(g, new RectangleF(gx, 9, badge, badge), Accent, T.Accent2, T.Light ? Hex("#1a1b20") : Ink, T.Light ? Hex("#f4f5f7") : TextC);
        buttons["logo"] = new RectangleF(gx, 9, badge, badge);
        float tcx = gx + badge + gap + ww / 2;
        using (var f = F(5.5f)) Spaced(g, "EIGHTFOLD AUDIO · 8FA", f, Soft(.9), tcx, 12, .26f);
        Spaced(g, Logo.Brand, wf, TextC, tcx, 20, .2f);
        using (var f = F(5.5f)) Spaced(g, T.Name.ToUpperInvariant(), f, Accent, tcx, 43, .14f);
    }

    static float SpacedWidth(Graphics g, string s, Font f, float em)
    {
        var fmt = StringFormat.GenericTypographic;
        return s.Sum(ch => ch == ' ' ? f.Size * 0.28f : g.MeasureString(ch.ToString(), f, 1000, fmt).Width) + f.Size * em * (s.Length - 1);
    }

    float Xt(int t) => X0 + t * (X1 - X0) / (float)line.Ticks;

    void DrawScreen(Graphics g)
    {
        var sr = ScreenR;
        using (var p = Round(sr, 6))
        {
            using var br = new SolidBrush(Ink); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        var st = g.Save();
        using (var clip = Round(new RectangleF(sr.X + 1, sr.Y + 1, sr.Width - 2, sr.Height - 2), 5)) g.SetClip(clip);
        // inner shadow at the top
        using (var br = new LinearGradientBrush(new RectangleF(sr.X, sr.Y, sr.Width, 18), A(Color.Black, T.Light ? .10 : .55), Color.Transparent, 90f)) g.FillRectangle(br, sr.X, sr.Y, sr.Width, 18);
        g.TranslateTransform(sr.X + 1, sr.Y + 1);
        DrawMap(g);
        g.Restore(st);
        if (!string.IsNullOrEmpty(status) && !editing)
        {
            using var f = F(10); using var br = new SolidBrush(Dim);
            var sz = g.MeasureString(status, f);
            using var bg = new SolidBrush(Ink);
            g.FillRectangle(bg, sr.X + sr.Width / 2 - sz.Width / 2 - 4, sr.Bottom - 20, sz.Width + 8, 15);
            g.DrawString(status, f, br, sr.X + sr.Width / 2 - sz.Width / 2, sr.Bottom - 20);
        }
    }

    void DrawMap(Graphics g)
    {
        // the pitches drawn: every stop, and where its slide note takes it
        var notes = Enumerable.Range(0, line.Ticks).Where(t => line.Notes[t] > 0)
            .SelectMany(t => line.Swoop[t] != 0 ? new[] { (int)line.Notes[t], line.Notes[t] + line.Swoop[t] } : new[] { (int)line.Notes[t] }).ToArray();
        int low = notes.Length > 0 ? notes.Min() - 2 : 22, high = notes.Length > 0 ? notes.Max() + 2 : 34;
        if (high - low < 8) { int extra = 8 - (high - low); low -= extra / 2; high += (extra + 1) / 2; }
        float step = 96f / (high - low);
        const float NoteBottom = 146, Top = 30;
        float Y(int n) => NoteBottom - (n - low) * step;
        using (var pen = new Pen(A(TextC, .05)))
        using (var f = F(8)) using (var br = new SolidBrush(Soft(.55)))
            for (int n = low; n <= high; ++n)
            {
                g.DrawLine(pen, X0, Y(n), X1, Y(n));
                if (n % 12 == 0 || n % 12 == loop.Key.Pc) g.DrawString(Gen.NoteName(n, loop.Key), f, br, 9, Y(n) - 6);
            }
        int bars = loop.Bars;
        using (var f = F(9))
            for (int b = 0; b <= bars; ++b)
            {
                float bx = X0 + b * (X1 - X0) / bars, seg = (X1 - X0) / bars;
                using var pen = new Pen(A(TextC, b == 0 || b == bars ? .08 : .06)); g.DrawLine(pen, bx, Top, bx, 158);
                if (b >= bars) continue;
                bool on = locks != null && b < locks.Length && locks[b];
                if (on) { using var lp = new Pen(A(Accent, .6)); g.DrawLine(lp, bx + 1, 157, bx + seg - 1, 157); }
                using (var br = new SolidBrush(on ? Accent : Soft(.85))) g.DrawString((b + 1).ToString(), f, br, bx + 1, 161);
                float lx = bx + seg - 20;
                using (var bp = Round(new RectangleF(lx - 5, 31, 18, 18), 3))
                {
                    using var bb = new SolidBrush(A(Ink, .82)); g.FillPath(bb, bp);
                    using var be = new Pen(on ? A(Accent, .55) : A(TextC, .09)); g.DrawPath(be, bp);
                }
                DrawPadlock(g, lx, 36, on);
                buttons["lock" + b] = new RectangleF(lx - 6, 30, 20, 20);
            }
        // chords along the top
        using (var f = F(10, true))
            for (int h = 0; h < loop.Chords.Length; ++h)
            {
                if (h > 0 && loop.Chords[h].Pc == loop.Chords[h - 1].Pc && loop.Chords[h].Minor == loop.Chords[h - 1].Minor) continue;
                int from = h * 24 + (h > 0 ? loop.Chords[h].At : 0);
                float cx = Xt(from);
                using var pen = new Pen(Accent); g.DrawLine(pen, cx, 13, cx, 25);
                using var br = new SolidBrush(TextC); g.DrawString(Gen.Label(loop.Chords[h], loop.Key), f, br, cx + 5, 12);
            }
        // the line: rail, slide tunnels, stop marks
        var stops = new List<(int t, int n, bool slide, int hold)>();
        for (int t = 0; t < line.Ticks; ++t) if (line.Notes[t] != 0) stops.Add((t, line.Notes[t], (line.Flags[t] & 1) != 0, line.Holds[t]));
        float s16 = 6 * (X1 - X0) / line.Ticks;
        var rail = new GraphicsPath(); var tunnels = new GraphicsPath();
        for (int i = 0; i < stops.Count; ++i)
        {
            var e = stops[i]; float ys = Y(e.n), xs = Xt(e.t), xe = Xt(Math.Min(line.Ticks, e.t + e.hold));
            bool nextSlide = i + 1 < stops.Count && stops[i + 1].slide;
            float endX = nextSlide ? Xt(stops[i + 1].t) - s16 : xe;
            rail.StartFigure();
            int sw = line.Swoop[e.t];
            if (sw != 0 && endX - xs > s16 * .5f)
            {
                // a slide note: the 808 rises (or falls) to its pitch within 1/12 of a beat and stays there
                float yr = Y(e.n + sw), xr = xs + Math.Min(s16 * .45f, (endX - xs) * .5f);
                rail.AddLine(xs, ys, xr, yr); rail.AddLine(xr, yr, Math.Max(xr + 0.1f, endX), yr);
            }
            else rail.AddLine(xs, ys, Math.Max(xs + 0.1f, endX), ys);
            if (i > 0 && e.slide) { var pv = stops[i - 1]; tunnels.StartFigure(); tunnels.AddLine(Math.Max(Xt(pv.t), xs - s16), Y(pv.n), xs, ys); }
        }
        for (int k = 4; k >= 1; --k) { using var glow = new Pen(A(Accent, .09), 3 + k * 2.2f) { StartCap = LineCap.Round, EndCap = LineCap.Round }; g.DrawPath(glow, rail); g.DrawPath(glow, tunnels); }
        using (var pen = new Pen(Accent, 2) { DashStyle = DashStyle.Custom, DashPattern = new[] { 1f, 2f }, DashCap = DashCap.Round }) g.DrawPath(pen, tunnels);
        using (var pen = new Pen(Accent, 3) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawPath(pen, rail);
        using (var b1 = new SolidBrush(Deep)) using (var b2 = new SolidBrush(Pale))
            foreach (var e in stops) { float xs = Xt(e.t), ys = Y(e.n); g.FillEllipse(b1, xs - 2.5f, ys - 2.5f, 5, 5); g.FillEllipse(b2, xs - 1.5f, ys - 1.5f, 3, 3); }
        rail.Dispose(); tunnels.Dispose();

        // the train: where playback is
        if (engine.Playing && stops.Count > 0)
        {
            double pt = engine.PlayTick; int ti = (int)pt;
            var cur = stops.LastOrDefault(s => s.t <= ti); if (cur.n == 0) cur = stops[^1];
            float tx = X0 + (float)pt * (X1 - X0) / line.Ticks, ty = Y(cur.n);
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(tx - 18, ty - 18, 36, 36);
                using var pg = new PathGradientBrush(path) { CenterColor = A(Accent, .7), SurroundColors = new[] { A(Accent, 0) } };
                g.FillEllipse(pg, tx - 18, ty - 18, 36, 36);
            }
            using var bp = new SolidBrush(Pale); g.FillEllipse(bp, tx - 5, ty - 5, 10, 10);
            using var bt = new SolidBrush(TextC); g.FillEllipse(bt, tx - 2.5f, ty - 2.5f, 5, 5);
        }
    }

    /// <summary>A small padlock: a locked bar is left alone by NEW LINE and by the knobs.</summary>
    static void DrawPadlock(Graphics g, float x, float y, bool on)
    {
        using var pen = new Pen(on ? Accent : A(Dim, .7), 1.1f) { StartCap = LineCap.Round, EndCap = LineCap.Round };
        g.DrawRectangle(pen, x, y + 3.5f, 7, 5);
        using (var shackle = new GraphicsPath())
        {
            shackle.AddArc(x + 1.5f, y + .2f, 4, 4, 180, 180);
            g.DrawPath(pen, shackle);
        }
        g.DrawLine(pen, x + 1.5f, y + 2.2f, x + 1.5f, y + 3.5f);
        if (on) g.DrawLine(pen, x + 5.5f, y + 2.2f, x + 5.5f, y + 3.5f);
    }

    Color DeckText => T.Light ? Hex("#dbdcde") : TextC;
    Color DeckDim => T.Light ? Hex("#94959f") : Dim;
    Color Soft(double a) => T.Light ? A(TextC, Math.Min(1, a + .2)) : A(Dim, a);

    void DrawDeck(Graphics g)
    {
        using (var p = Round(CardR, 6))
        {
            using var br = new LinearGradientBrush(CardR, Hex("#101114"), Hex("#0b0c0f"), 90f); g.FillPath(br, p);
            using var pen = new Pen(Edge); g.DrawPath(pen, p);
        }
        // the stage: the 808 plays out of the trunk of a car on big rims (click the car for a new line)
        var stage = CarStageR;
        using (var p = Round(stage, 8))
        {
            using var br = new LinearGradientBrush(stage, Hex("#07080a"), Mix(Hex("#0b0c0f"), Accent, .06), 90f); g.FillPath(br, p);
            var gs = g.Save(); g.SetClip(p, CombineMode.Intersect);
            // a garage-floor horizon and a show light from above
            using (var hp = new Pen(A(Color.White, .05))) g.DrawLine(hp, stage.X, stage.Y + stage.Height * .62f, stage.Right, stage.Y + stage.Height * .62f);
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(stage.X + stage.Width * .15f, stage.Y - 60, stage.Width * .7f, 150);
                using var pg = new PathGradientBrush(path) { CenterColor = A(Color.White, .07), SurroundColors = new[] { A(Color.White, 0) } };
                g.FillPath(pg, path);
            }
            double t = Environment.TickCount64 / 1000.0;
            if (shotPath != null) t = 1.234;
            TrunkCar.Draw(g, new RectangleF(stage.X + 2, stage.Y + 3, stage.Width - 4, stage.Height - 18), T, TrunkCar.Styles[carStyle], TrunkCar.RimSizes[rimIndex],
                engine.Playing ? engine.Meter : shotPath != null ? .55 : 0, t, engine.Playing || shotPath != null, stage.Contains(mouse));
            g.Restore(gs);
            using var pen = new Pen(stage.Contains(mouse) ? A(Accent, .5) : Edge); g.DrawPath(pen, p);
        }
        bool carHover = CarClickR.Contains(mouse);
        using (var f = F(8.5f))
        {
            var st = TrunkCar.Styles[carStyle];
            DrawMini(g, f, "carstyle", $"BODY · {st.Name}", stage.X + 9, stage.Bottom - 14, 1);
            DrawMini(g, f, "rims", $"RIMS · {TrunkCar.RimSizes[rimIndex]}\"", stage.Right - 9, stage.Bottom - 14, -1);
        }
        using (var f = F(8.5f, true)) Spaced(g, "KNOKK", f, carHover ? TextC : DeckDim, stage.X + stage.Width / 2, stage.Bottom - 14, .14f);
        foreach (var k in knobs) DrawKnob(g, k);
        // the settings the face keeps small: tail, volume, tempo, loop audio
        using var sf = F(8.5f);
        DrawMini(g, sf, "tail", $"TAIL {tail:0}%", 38, 428, 1);
        DrawMini(g, sf, "volume", $"VOLUME {volume:+0.0;-0.0;0.0} dB", 112, 428, 1);
        DrawMini(g, sf, "bpm", $"BPM {bpm:0}", 722 - 84, 428, -1);
        DrawMini(g, sf, "loopaudio", loop.Audio == null ? "LOOP —" : engine.LoopAudioOn ? "LOOP ON" : "LOOP OFF", 722, 428, -1);
    }

    void DrawMini(Graphics g, Font f, string id, string text, float x, float y, int align)
    {
        var r = buttons.TryGetValue(id, out var old) ? old : RectangleF.Empty;
        bool hv = r.Contains(mouse) || dragId == id;
        float w = Spaced(g, text, f, hv ? DeckText : A(DeckDim, .8), x, y, .12f, align);
        buttons[id] = new RectangleF(align == 1 ? x - 2 : x - w - 2, y - 2, w + 4, 15);
    }

    void DrawDie(Graphics g)
    {
        // a cube seen from above and a little to the side: top face plus two side faces, red pips on top
        var st = g.Save();
        float bob = (float)Math.Sin(frames / 60.0 * Math.PI * 2 / 7) * 1.5f;
        g.TranslateTransform(DieC.X, DieC.Y - 4 + bob);
        g.RotateTransform(-12 + (float)Math.Sin(frames / 220.0) * 2);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(-58, 10, 116, 44);
            using var pg = new PathGradientBrush(path) { CenterColor = A(Color.Black, .85), SurroundColors = new[] { A(Color.Black, 0) } };
            g.FillPath(pg, path);
        }
        var side = new[] { new PointF(-28, 28), new PointF(28, 28), new PointF(34, 20), new PointF(34, -36), new PointF(28, -28) };
        using (var br = new SolidBrush(Hex("#1c1d23"))) g.FillPolygon(br, new[] { new PointF(28, -28), new PointF(34, -36), new PointF(34, 20), new PointF(28, 28) });
        using (var br = new SolidBrush(Hex("#24262d"))) g.FillPolygon(br, new[] { new PointF(-28, -28), new PointF(-22, -36), new PointF(34, -36), new PointF(28, -28) });
        var face = new RectangleF(-28, -28, 56, 56);
        using (var p = Round(face, 10))
        {
            using var br = new LinearGradientBrush(face, Hex("#4b4e5b"), Hex("#1c1d23"), 45f);
            br.InterpolationColors = new ColorBlend { Colors = new[] { Hex("#4b4e5b"), Hex("#2c2e37"), Hex("#1c1d23") }, Positions = new[] { 0f, .52f, 1f } };
            g.FillPath(br, p);
            using var pen = new Pen(A(TextC, .24)); g.DrawPath(pen, p);
        }
        foreach (var (px, py) in new[] { (-14f, -14f), (14f, -14f), (0f, 0f), (-14f, 14f), (14f, 14f) })
        {
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(px - 11, py - 11, 22, 22);
                using var pg = new PathGradientBrush(path) { CenterColor = A(Accent, .55), SurroundColors = new[] { A(Accent, 0) } };
                g.FillPath(pg, path);
            }
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(px - 5, py - 5, 10, 10);
                using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(px - 1.4f, py - 2), CenterColor = Hex("#ff8674"), SurroundColors = new[] { Hex("#a3081c") } };
                g.FillPath(pg, path);
            }
        }
        g.Restore(st);
    }

    const float Start = 135, Arc = 270;
    void DrawKnob(Graphics g, Knob k)
    {
        float m = 46, r = 35.6f, body = 27.8f, inner = 19.3f; var c = PointF.Empty;
        var knobSave = g.Save();
        g.TranslateTransform(k.C.X, k.C.Y); g.ScaleTransform(k.S, k.S);
        double pos = (k.Val - k.Min) / (k.Max - k.Min);
        for (int i = 3; i >= 1; --i) { using var sb = new SolidBrush(A(Color.Black, .18)); g.FillEllipse(sb, c.X - body - i * 2, c.Y - body - i * 2 + i * 2, (body + i * 2) * 2, (body + i * 2) * 2); }
        using (var pen = new Pen(Track, 3) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawArc(pen, c.X - r, c.Y - r, 2 * r, 2 * r, Start, Arc);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(c.X - body, c.Y - body, 2 * body, 2 * body);
            using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(c.X - body * .25f, c.Y - body * .45f), CenterColor = Hex("#2a2c33"), SurroundColors = new[] { Hex("#121318") } };
            g.FillPath(pg, path);
            using var pen = new Pen(Outline); g.DrawPath(pen, path);
        }
        using (var pen = new Pen(A(TextC, .026), .5f)) for (float rr = inner + 3; rr < body - 2; rr += 2) g.DrawEllipse(pen, c.X - rr, c.Y - rr, 2 * rr, 2 * rr);
        using (var br = new SolidBrush(Bg)) g.FillEllipse(br, c.X - inner, c.Y - inner, 2 * inner, 2 * inner);
        using (var pen = new Pen(Edge)) g.DrawEllipse(pen, c.X - inner, c.Y - inner, 2 * inner, 2 * inner);
        using (var pen = new Pen(A(TextC, .25), .7f)) g.DrawArc(pen, c.X - body + 1, c.Y - body + 1, 2 * body - 2, 2 * body - 2, 200, 110);
        float end = Start + Arc * (float)pos;
        if (end - Start > .1f)
        {
            foreach (var (wdt, al) in new[] { (12f, .1), (8f, .18), (5.5f, .3) }) { using var gp = new Pen(A(Accent, al), wdt) { StartCap = LineCap.Round, EndCap = LineCap.Round }; g.DrawArc(gp, c.X - r, c.Y - r, 2 * r, 2 * r, Start, end - Start); }
            using var pen = new Pen(Accent, 3.5f) { StartCap = LineCap.Round, EndCap = LineCap.Round }; g.DrawArc(pen, c.X - r, c.Y - r, 2 * r, 2 * r, Start, end - Start);
        }
        double a = end * Math.PI / 180;
        using (var br = new SolidBrush(Pale)) g.FillEllipse(br, c.X + r * (float)Math.Cos(a) - 1.75f, c.Y + r * (float)Math.Sin(a) - 1.75f, 3.5f, 3.5f);
        using (var pen = new Pen(Accent, 2) { StartCap = LineCap.Round, EndCap = LineCap.Round })
            g.DrawLine(pen, c.X + (body - 2) * (float)Math.Cos(a), c.Y + (body - 2) * (float)Math.Sin(a), c.X + (inner + 3) * (float)Math.Cos(a), c.Y + (inner + 3) * (float)Math.Sin(a));
        bool hv = Dist(mouse, k.C) < m * .8f * k.S || dragId == k.Id;
        if (hv) { using var pen = new Pen(A(TextC, .26)); g.DrawEllipse(pen, c.X - body, c.Y - body, 2 * body, 2 * body); }
        using (var f = F(13, true))
        {
            string txt = $"{k.Val:0}{k.Unit}";
            var sz = g.MeasureString(txt, f, 200, StringFormat.GenericTypographic);
            using var glow = new SolidBrush(A(Accent, .25));
            g.DrawString(txt, f, glow, c.X - sz.Width / 2 + .6f, c.Y - sz.Height / 2 + 1.6f, StringFormat.GenericTypographic);
            using var br = new SolidBrush(T.Light ? Deep : Accent);
            g.DrawString(txt, f, br, c.X - sz.Width / 2, c.Y - sz.Height / 2 + 1, StringFormat.GenericTypographic);
        }
        using (var f = F(10)) Spaced(g, k.Name, f, hv ? DeckText : DeckDim, c.X, c.Y + 46 - 3, .14f);
        g.Restore(knobSave);
        // the knob's own padlock: click it to keep this value through NEW LINE
        int ki = Array.IndexOf(knobs, k);
        if (ki < 0) return;
        var lr = new RectangleF(k.C.X + 18 * k.S, k.C.Y - 38 * k.S, 12, 12);
        buttons["klock:" + ki] = new RectangleF(lr.X - 2, lr.Y - 2, 16, 16);
        bool lhv = lr.Contains(mouse), lon = knobLock[ki];
        using (var lb = new SolidBrush(A(lon ? Accent : Color.Black, lon ? .18 : .35))) g.FillEllipse(lb, lr.X - 1.5f, lr.Y - 1.5f, 15, 15);
        using (var lp = new Pen(A(lon ? Accent : Dim, lhv ? .95 : .5), .9f)) g.DrawEllipse(lp, lr.X - 1.5f, lr.Y - 1.5f, 15, 15);
        DrawPadlock(g, lr.X + 3, lr.Y + 2.5f, lon);
    }

    void DrawEditKey(Graphics g)
    {
        var r = EditR; bool hv = r.Contains(mouse);
        using var p = Round(r, 3);
        using (var br = new SolidBrush(A(Bg, .8))) g.FillPath(br, p);
        using (var pen = new Pen(hv ? A(Accent, .5) : Edge)) g.DrawPath(pen, p);
        using var f = F(8, true); Spaced(g, editing ? "DONE" : "EDIT", f, editing ? Accent : TextC, r.X + r.Width / 2, r.Y + 2.5f, .14f);
    }

    // ------------------------------------------------------------------ the sound list: 808s, bass sounds and your own, kept apart

    static readonly string[] SoundTabs = { "808", "BASS", "DONK", "REESE", "SUB", "MINE", "FAVS" };
    static readonly string[] SoundTabNames = { "808s", "BASS", "DONK", "REESE", "SUBS", "YOURS", "FAVS" };
    static readonly string[] FavKinds = { "sound", "theme", "car" };
    static int FavTotal => FavKinds.Sum(k => Favorites.List(k).Count);
    string[] FavNow => new[] { engine.Sounds[Math.Clamp(engine.Train, 0, engine.Sounds.Length - 1)].Name, T.Name, CurrentBody.Name };

    /// <summary>A five-point star: gold when it's a favourite, an outline otherwise.</summary>
    static void DrawStar(Graphics g, float cx, float cy, float rad, bool on, bool hot = false)
    {
        var pts = new PointF[10];
        for (int i = 0; i < 10; ++i)
        {
            double a = -Math.PI / 2 + i * Math.PI / 5, rr = i % 2 == 0 ? rad : rad * .45;
            pts[i] = new PointF(cx + (float)(Math.Cos(a) * rr), cy + (float)(Math.Sin(a) * rr));
        }
        if (on) { using var br = new SolidBrush(Color.FromArgb(255, 214, 92)); g.FillPolygon(br, pts); }
        using var pen = new Pen(on ? Color.FromArgb(255, 236, 160) : Color.FromArgb(hot ? 220 : 110, 255, 255, 255), 1f);
        g.DrawPolygon(pen, pts);
    }

    RectangleF FavItem(int c, int j) => new(TrainsR.X + 12 + c * 158, TrainsR.Y + 58 + j * 17, 154, 16);
    RectangleF FavAdd(int c) => new(TrainsR.X + 12 + c * 158, TrainsR.Y + 324, 154, 20);

    /// <summary>FAVS (round 55, as the plug-in): your go-to sounds, themes and cars in three columns. Click one to use it,
    /// right-click to take it away; the chips at the bottom add what you have on now.</summary>
    void DrawFavs(Graphics g)
    {
        var tr = TrainsR; string[] heads = { "SOUNDS", "THEMES", "CARS" }; var now = FavNow;
        using var f = F(9f);
        using var fmt = new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap };
        for (int c = 0; c < 3; ++c)
        {
            var list = Favorites.List(FavKinds[c]);
            using (var hf = F(7.5f, true)) Spaced(g, $"{heads[c]} · {list.Count}", hf, A(Accent, .9), tr.X + 18 + c * 158, tr.Y + 40, .14f, 1);
            int rows = Math.Min(list.Count, 15);
            for (int j = 0; j < rows; ++j)
            {
                var r = FavItem(c, j); buttons[$"fav:{c}:{j}"] = r;
                bool on = list[j] == now[c], hv = r.Contains(mouse);
                if (hv || on) { using var hb = new SolidBrush(A(Accent, on ? .2 : .1)); using var hp = Round(r, 3); g.FillPath(hb, hp); }
                DrawStar(g, r.X + 9, r.Y + 8, 4.5f, true);
                using var br = new SolidBrush(on ? Hex("#ffffff") : hv ? Hex("#dbdcde") : Hex("#b3b4bd"));
                g.DrawString(list[j], f, br, new RectangleF(r.X + 18, r.Y + 2, r.Width - 20, 14), fmt);
            }
            if (list.Count == 0)
            {
                using var eb = new SolidBrush(Hex("#6c6d76")); using var ef = F(7.5f);
                g.DrawString(c == 0 ? "Tap the star by any sound" : c == 1 ? "Right-click a skin in THEMES" : "Add the car you're driving", ef, eb, new RectangleF(tr.X + 14 + c * 158, tr.Y + 60, 150, 30));
            }
            bool has = Favorites.Has(FavKinds[c], now[c]);
            string what = c == 0 ? "SOUND" : c == 1 ? "THEME" : "CAR";
            Chip(g, "fav+:" + c, FavAdd(c), (has ? "− TAKE AWAY THIS " : "+ ADD THIS ") + what, !has, font: 6.6f);
        }
        using var hf2 = F(7.5f); using var hb2 = new SolidBrush(Hex("#7c7d86"));
        g.DrawString("Your go-to sounds, themes and cars · click one to use it · right-click to take it away · shared with the plug-in", hf2, hb2, tr.X + 14, tr.Bottom - 18);
    }

    /// <summary>A click in FAVS: use the favourite, take it away (right-click), or add what you have on now.</summary>
    bool FavClick(bool right)
    {
        var now = FavNow;
        for (int c = 0; c < 3; ++c)
        {
            if (FavAdd(c).Contains(mouse))
            {
                status = Favorites.Toggle(FavKinds[c], now[c]) ? $"{now[c]} is in your FAVS" : $"{now[c]} left your FAVS";
                Invalidate(); return true;
            }
            var list = Favorites.List(FavKinds[c]);
            for (int j = 0; j < Math.Min(list.Count, 15); ++j)
            {
                if (!FavItem(c, j).Contains(mouse)) continue;
                string name = list[j];
                if (right) { Favorites.Toggle(FavKinds[c], name); status = $"{name} left your FAVS"; Invalidate(); return true; }
                if (c == 0)
                {
                    int i = Array.FindIndex(engine.Sounds, s => s.Name == name);
                    if (i < 0) { status = $"{name} isn't in this KNOKKIN's bank (right-click to take it away)"; Invalidate(); return true; }
                    SelectTrain(i); status = $"Wearing {name} from your FAVS";
                }
                else if (c == 1)
                {
                    int ti = ThemeBank.IndexOf(name);
                    if (ti < 0) { status = $"{name} isn't a theme here"; Invalidate(); return true; }
                    ApplyTheme(ti); status = $"Theme {name} from your FAVS";
                }
                else
                {
                    int bi = Array.FindIndex(Stage.Bodies, b => b.Name == name);
                    if (bi < 0) { status = $"{name} isn't a car here"; Invalidate(); return true; }
                    photoBody = bi; stageKey = null; SaveCarPick(); status = $"Car: {name} from your FAVS";
                }
                Invalidate(); return true;
            }
        }
        return false;
    }
    string soundTab = "808";
    string CatOf(int i) => engine.Sounds[i].Mine || engine.Sounds[i].Linked ? "MINE" : engine.Sounds[i].Category;
    List<int> TabItems(string cat) => Enumerable.Range(0, engine.Sounds.Length).Where(i => CatOf(i) == cat).ToList();

    /// <summary>The 808 bank: a full page with tabs, the open tab's sounds in columns, and a card with the car and the
    /// chosen sound's scope. Clicking a sound plays it; WEAR IT keeps it and closes the page.</summary>
    void DrawTrains(Graphics g)
    {
        var tr = TrainsR;
        DrawCarBackdrop(g);
        using (var p = Round(tr, 8))
        {
            using var br = new SolidBrush(A(Hex("#08090b"), .86)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, .4)); g.DrawPath(pen, p);
        }
        using (var hf = F(15, true)) Spaced(g, "KNOKK BANK", hf, Hex("#f2f3f5"), tr.X + 16, tr.Y + 9, .16f, 1);
        // tabs: the 808s, the bass sounds and your own never mix
        for (int k = 0; k < SoundTabs.Length; ++k)
        {
            var r = TabRect(k); bool on = soundTab == SoundTabs[k], hv = r.Contains(mouse);
            using (var p = Round(r, 9))
            {
                using var br = new SolidBrush(on ? A(Accent, .2) : hv ? A(Accent, .08) : A(Color.White, .03)); g.FillPath(br, p);
                using var pen = new Pen(on ? Accent : A(Color.White, .16)); g.DrawPath(pen, p);
            }
            using var tf = F(7.5f, true);
            Spaced(g, $"{SoundTabNames[k]} · {(SoundTabs[k] == "FAVS" ? FavTotal : TabItems(SoundTabs[k]).Count)}", tf, on ? Accent : hv ? Hex("#dbdcde") : Hex("#94959f"), r.X + r.Width / 2, r.Y + 4.5f, .08f);
        }
        Chip(g, "bankclose", new RectangleF(tr.Right - 50, tr.Y + 8, 40, 18), "ESC", false, font: 7);
        using var f = F(9.5f);
        using var fmt = new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap };
        var sounds = engine.Sounds; var items = TabItems(soundTab);
        if (soundTab == "FAVS") DrawFavs(g);
        trainPage = Math.Clamp(trainPage, 0, TrainPages - 1);
        if (soundTab != "FAVS" && TrainPages > 1)
        {
            Chip(g, "trainprev", new RectangleF(tr.X + 12, tr.Y + 352, 22, 16), "◀", false, font: 6.5f);
            using (var pf = F(7f, true)) Spaced(g, $"PAGE {trainPage + 1} / {TrainPages}", pf, Hex("#94959f"), tr.X + 82, tr.Y + 355, .08f);
            Chip(g, "trainnext", new RectangleF(tr.X + 130, tr.Y + 352, 22, 16), "▶", false, font: 6.5f);
        }
        for (int k = 0; k < TrainCount && soundTab != "FAVS"; ++k)
        {
            int j = trainPage * TrainPer + k;
            var r = TrainItem(k); bool hv = r.Contains(mouse), on = j < items.Count && items[j] == engine.Train;
            if (hv || on) { using var hb = new SolidBrush(A(Accent, on ? .2 : .1)); using var hp = Round(r, 3); g.FillPath(hb, hp); }
            if (on) { using var bar = new SolidBrush(Accent); g.FillRectangle(bar, r.X, r.Y + 3, 2, r.Height - 6); }
            if (j == items.Count)
            {
                using var ab = new SolidBrush(hv ? Accent : Hex("#dbdcde"));
                g.DrawString(soundTab == "BASS" ? "+ ADD YOUR OWN SOUND…" : "+ ADD YOUR 808…", f, ab, new RectangleF(r.X + 8, r.Y + 3, r.Width - 10, 15), fmt);
                continue;
            }
            using var br = new SolidBrush(on ? Hex("#ffffff") : hv ? Hex("#dbdcde") : Hex("#b3b4bd"));
            g.DrawString(sounds[items[j]].Name, f, br, new RectangleF(r.X + 8, r.Y + 3, r.Width - 26, 15), fmt);
            bool fav = Favorites.Has("sound", sounds[items[j]].Name);
            if (fav || hv) DrawStar(g, r.Right - 10, r.Y + r.Height / 2, 4.5f, fav, StarR(r).Contains(mouse));
        }
        // the card: the car, the sound's name and kind, its scope, WEAR IT
        var card = CardRect;
        using (var p = Round(card, 8))
        {
            using var br = new SolidBrush(A(Hex("#111317"), .92)); g.FillPath(br, p);
            using var pen = new Pen(A(TextC, .14)); g.DrawPath(pen, p);
        }
        var pic = new RectangleF(card.X + 8, card.Y + 8, card.Width - 16, 92);
        try
        {
            var cs = g.Save();
            using (var pp = Round(pic, 6)) g.SetClip(pp, CombineMode.Intersect);
            if (stagePic != null && carPic != null)
            {
                // the car parked on its theme's street, as on the front
                float sw = pic.Width, sh = sw * stagePic.Height / stagePic.Width;
                var sr = new RectangleF(pic.X, pic.Y + (pic.Height - sh) / 2, sw, sh);
                g.DrawImage(stagePic, sr);
                float cw = sw * .96f, ch = cw * carPic.Height / carPic.Width;
                g.DrawImage(carPic, new RectangleF(pic.X + (sw - cw) / 2, sr.Y + sh * .012f, cw, ch));
            }
            else g.DrawImage(Stage.Grade(CurrentBody, T.Accent, paintShift, Math.Max(60, (int)(pic.Width * scale)), Math.Max(40, (int)(pic.Height * scale)), false), pic);
            g.Restore(cs);
        }
        catch { }
        int cur = Math.Clamp(engine.Train, 0, sounds.Length - 1);
        var s = sounds[cur];
        using (var nf = F(14, true)) Spaced(g, s.Name.ToUpperInvariant(), nf, Hex("#f2f3f5"), card.X + 10, pic.Bottom + 8, .1f, 1);
        double hz = 440 * Math.Pow(2, (s.Root - 69) / 12);
        using (var sf = F(6.8f)) Spaced(g, $"{SoundTabNames[Array.IndexOf(SoundTabs, CatOf(cur))]} · ROOT {Gen.NoteName((int)Math.Round(s.Root), new Key { Pc = 0 })} · {hz:0.0} HZ · {s.Data.Length / (double)Engine.SampleRate:0.0} S", sf, Soft(.85), card.X + 10, pic.Bottom + 28, .1f, 1);
        foreach (var (i, c) in new[] { (0, T.Pale), (1, T.Accent), (2, T.Accent2) })
        {
            using var sw = new SolidBrush(c);
            using var sp = Round(new RectangleF(card.X + 10 + i * 22, pic.Bottom + 42, 18, 7), 3); g.FillPath(sw, sp);
        }
        DrawScope(g, new RectangleF(card.X + 8, pic.Bottom + 56, card.Width - 16, 56));
        var wear = new RectangleF(card.X + 8, card.Bottom - 40, card.Width - 16, 32);
        bool wh = wear.Contains(mouse);
        using (var p = Round(wear, 6))
        {
            using var br = new LinearGradientBrush(wear, Mix(T.Accent2, Color.White, wh ? .18 : .05), Mix(T.Accent2, Color.Black, .28), 90f); g.FillPath(br, p);
            using var pen = new Pen(A(Mix(T.Accent2, Color.White, .35), .8)); g.DrawPath(pen, p);
        }
        buttons["wearit"] = wear;
        using (var wf = F(9.5f, true)) Spaced(g, "WEAR IT", wf, InkOn(T.Accent2), wear.X + wear.Width / 2, wear.Y + 6, .18f);
        using (var wf = F(6)) Spaced(g, "LOAD THIS SOUND", wf, A(InkOn(T.Accent2), .78), wear.X + wear.Width / 2, wear.Y + 20, .12f);
        using var hf2 = F(7.5f);
        using var hb2 = new SolidBrush(Hex("#7c7d86"));
        string foot = soundTab switch
        {
            "808" => "808s tuned to C1 with a pitch drop · click one to hear it · the star keeps it in FAVS",
            "BASS" => "Bass synths, plucks and subs tuned to C2 · click one to hear it",
            "FAVS" => "",
            "MINE" => items.Count > 0 ? "Your own sounds and linked kits · click to hear (a linked one loads then) · right-click removes your own · star: FAVS" : "Drop WAVs onto the sound box, or add them here",
            _ => "Click one to hear it · the star (or a right-click) keeps it in FAVS",
        };
        if (foot.Length > 0) g.DrawString(foot, hf2, hb2, tr.X + 14, tr.Bottom - 18);
    }

    // the page: tabs on top, three columns of the open tab's sounds, the card on the right
    // a page of the open tab at a time (round 58: the linked kits put over a thousand sounds in YOURS)
    const int TrainCols = 3, TrainPer = 48;
    int trainPage;
    int TrainPages => Math.Max(1, (TabItems(soundTab).Count + 1 + TrainPer - 1) / TrainPer);
    int TrainCount => Math.Min(TrainPer, TabItems(soundTab).Count + 1 - Math.Clamp(trainPage, 0, TrainPages - 1) * TrainPer);
    int TrainRows => 16;
    void ShowTrainPage() { int idx = TabItems(soundTab).IndexOf(engine.Train); trainPage = idx < 0 ? 0 : idx / TrainPer; }
    RectangleF TrainsR => new(24, 66, 712, 390);
    RectangleF CardRect => new(TrainsR.Right - 222, TrainsR.Y + 36, 212, 326);
    RectangleF TabRect(int k) => new(TrainsR.X + 150 + k * 72, TrainsR.Y + 10, 68, 18);
    static RectangleF StarR(RectangleF item) => new(item.Right - 20, item.Y, 20, item.Height);
    RectangleF TrainItem(int j) => new(TrainsR.X + 12 + (j / TrainRows) * 158, TrainsR.Y + 38 + (j % TrainRows) * (312f / TrainRows), 154, 312f / TrainRows);

    /// <summary>The arrows and the wheel step through the sounds of the same kind only.</summary>
    void StepTrain(int dir)
    {
        var items = TabItems(CatOf(Math.Min(engine.Train, engine.Sounds.Length - 1)));
        if (items.Count == 0) return;
        int k = items.IndexOf(engine.Train);
        SelectTrain(items[((k < 0 ? 0 : k) + dir + items.Count) % items.Count]);
    }

    // ------------------------------------------------------------------ your own 808s

    static string MineList => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "Subline", "my808s.txt");

    void LoadMine()
    {
        try
        {
            if (!File.Exists(MineList)) return;
            foreach (var p in File.ReadAllLines(MineList).Where(File.Exists).Distinct()) { try { var ms = Sound.FromFile(p); ms.Name = Sound.SoundNames.ForFile(p); engine.AddSound(ms); } catch { } }
        }
        catch { }
        try { foreach (var s in Sound.LinkedSounds()) engine.AddSound(s); } catch { }   // the linked drum-kit folders, shared with the plug-in
    }

    void SaveMine()
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(MineList));
            File.WriteAllLines(MineList, engine.Sounds.Where(s => s.Mine).Select(s => s.Path));
        }
        catch { }
    }

    void AddMine(IEnumerable<string> paths)
    {
        int last = -1, count = 0; string msg = null;
        foreach (var p in paths)
        {
            if (engine.Sounds.Any(s => s.Mine && string.Equals(s.Path, p, StringComparison.OrdinalIgnoreCase))) { last = Array.FindIndex(engine.Sounds, s => s.Mine && string.Equals(s.Path, p, StringComparison.OrdinalIgnoreCase)); continue; }
            try
            {
                var s = Sound.FromFile(p); s.Name = Sound.SoundNames.ForFile(p);
                last = engine.AddSound(s); count++;
                msg = s.Tuned ? $"Added {s.Name}: it sounds like {Gen.NoteName((int)Math.Round(s.Root), new Key { Pc = 0 })}, tuned to play the line's notes"
                              : $"Added {s.Name}: its pitch wasn't clear, so it plays as if it were a C";
            }
            catch (Exception ex) { msg = $"Couldn't use {Path.GetFileName(p)}: {ex.Message}"; }
        }
        if (count > 1) msg = $"Added {count} of your 808s";
        if (msg != null) status = msg;
        if (last >= 0) { SaveMine(); SelectTrain(last); }
        Invalidate();
    }

    void PickMine()
    {
        using var d = new OpenFileDialog { Filter = "808 sounds (WAV)|*.wav", Multiselect = true, Title = "Choose your own 808 sounds" };
        if (d.ShowDialog(this) == DialogResult.OK) AddMine(d.FileNames);
    }

    // ------------------------------------------------------------------ the Dragon page, the theme bank and the pickers

    Mini M(string id) => minis.First(m => m.Id == id);

    /// <summary>Publish the Dragon knobs to the engine; called after every drag or generate.</summary>
    void SyncMinis()
    {
        if (minis.Count == 0) return;
        engine.Unison = (int)Math.Round(M("unison").Val);
        engine.Detune = M("detune").Val;
        engine.Spread = M("spread").Val;
        engine.UniLevel = M("level").Val;
        engine.Dragon = M("dragon").Val;
        engine.SubLevel = M("sub").Val;
        engine.Fm = M("fm").Val / 100;
        engine.Swing = M("swing").Val;
        engine.Cutoff = M("cutoff").Val / 100;
        engine.Reso = M("reso").Val / 100;
        engine.Attack = M("attack").Val / 1000;
        engine.Decay = Math.Max(.005, M("decay").Val / 1000);
        engine.Sustain = M("sustain").Val / 100;
        engine.Release = Math.Max(.001, M("release").Val / 1000);
    }

    /// <summary>Write a new line from the chosen genre, key and length, then show the face again.</summary>
    void Generate()
    {
        var gr = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)];
        if (!knobLock[3]) K("stops").Val = Math.Clamp(Math.Round(gr.Density * 40), 0, 100);
        if (!knobLock[0]) K("rolls").Val = Math.Clamp(Math.Round(30 * gr.Roll), 0, 100);
        if (!knobLock[1]) K("slide").Val = Math.Clamp(Math.Round(20 * gr.Slide), 0, 100);
        M("swing").Val = Math.Clamp(Math.Round(gr.Swing), 0, 100);
        RandomizeKnobs();
        SyncMinis();
        loop = Gen.Stock(pickKey, pickBars, genreIndex, bpm);
        SetLoop(loop);
        Remember();
        view = View.Main;
        int rolled = knobLock.Count(v => !v);
        status = $"{gr.Name} in {Gen.KeyName(pickKey)} · {pickBars} bars" + (rolled > 0 ? $", {rolled} knob{(rolled == 1 ? "" : "s")} rolled" : ", knobs locked");
        Invalidate();
    }

    void DrawPanel(Graphics g, RectangleF r, float rad = 8)
    {
        using var p = Round(r, rad);
        using (var br = new SolidBrush(A(Ink, .94))) g.FillPath(br, p);
        using (var pen = new Pen(Edge)) g.DrawPath(pen, p);
    }

    void Chip(Graphics g, string id, RectangleF r, string label, bool on, bool hot = false, float font = 8.5f)
    {
        bool hv = r.Contains(mouse) || dragId == id;
        buttons[id] = r;
        using var p = Round(r, 4);
        using (var br = new SolidBrush(on ? A(Accent, hot ? .26 : .16) : A(Bg, .55))) g.FillPath(br, p);
        using (var pen = new Pen(on ? Accent : hv ? A(TextC, .5) : Edge, on ? 1.4f : 1f)) g.DrawPath(pen, p);
        using var f = F(font, true);
        Spaced(g, label, f, on ? (T.Light ? Deep : Accent) : hv ? TextC : Soft(.9), r.X + r.Width / 2, r.Y + (r.Height - font) / 2 - .5f, .06f);
    }

    // ------------------------------------------------------------------ theme bank

    void DrawThemeBank(Graphics g)
    {
        var area = new RectangleF(24, 66, 712, 388);
        DrawPanel(g, area);
        using (var f = F(17, true)) Spaced(g, "THEME BANK", f, TextC, 46, 76, .12f, 1);
        using (var f = F(7.5f)) Spaced(g, "CLICK A SKIN TO WEAR IT · RIGHT-CLICK: FAVOURITE · RANDOM (R) · ESC BACK", f, Soft(.8), 714, 84, .08f, -1);

        // the family chips shrink together to fit one row (18 families since round 57)
        float x = 46, fs = 7.5f;
        for (int pass = 0; pass < 6; ++pass)
        {
            float total = 0;
            using (var f = F(fs, true))
                foreach (var fam in ThemeBank.Families) { string lb = fam.ToUpperInvariant(); total += g.MeasureString(lb, f, 1000, StringFormat.GenericTypographic).Width + lb.Length * .45f * fs / 7.5f + 9 * fs / 7.5f + 2.5f; }
            if (total <= 714 - 46 || fs <= 5.6f) break;
            fs = Math.Max(5.6f, fs * (714 - 46) / total - .05f);
        }
        for (int i = 0; i < ThemeBank.Families.Length; ++i)
        {
            using var f = F(fs, true);
            string label = ThemeBank.Families[i].ToUpperInvariant();
            float w = g.MeasureString(label, f, 1000, StringFormat.GenericTypographic).Width + label.Length * .45f * fs / 7.5f + 9 * fs / 7.5f;
            Chip(g, "fam" + i, new RectangleF(x, 106, w, 20), label, themeFamily == i, font: fs);
            x += w + 2.5f;
        }

        var list = themeFamily <= 0 ? ThemeBank.All : ThemeBank.All.Where(t => t.Family == ThemeBank.Families[themeFamily]).ToList();
        int pages = Math.Max(1, (list.Count + 23) / 24);
        themePage = Math.Clamp(themePage, 0, pages - 1);
        int start = themePage * 24;
        for (int i = 0; i < 24 && start + i < list.Count; ++i)
        {
            var th = list[start + i];
            int gi = ThemeBank.IndexOf(th.Name);
            float cx = 46 + (i % 6) * 117, cy = 136 + (i / 6) * 63;
            var r = new RectangleF(cx, cy, 110, 55);
            buttons["th" + i] = r;
            bool on = gi == themeIndex, hv = r.Contains(mouse);
            using (var p = Round(r, 4))
            {
                using (var br = new SolidBrush(th.Bg)) g.FillPath(br, p);
                using (var pen = new Pen(on ? th.Accent : hv ? th.Text : th.Edge, on ? 2f : 1f)) g.DrawPath(pen, p);
            }
            // the car in this skin's paint (rendered in the background; the skin's colours until it's ready)
            var pic = new RectangleF(r.X + 1.5f, r.Y + 1.5f, r.Width - 3, 31);
            var thumb = ThumbFor(th, pic.Width, pic.Height);
            var cs = g.Save();
            using (var pp = Round(new RectangleF(pic.X, pic.Y, pic.Width, pic.Height + 6), 3)) g.SetClip(pp, CombineMode.Intersect);
            g.SetClip(pic, CombineMode.Intersect);
            if (thumb != null) g.DrawImage(thumb, pic);
            else
            {
                using var br = new LinearGradientBrush(pic, Mix(th.Bg, th.Accent, .35), th.Bg, 90f); g.FillRectangle(br, pic);
                using var ab = new SolidBrush(th.Accent); g.FillEllipse(ab, pic.X + pic.Width / 2 - 18, pic.Y + 10, 36, 12);
            }
            g.Restore(cs);
            if (on) { using var br = new SolidBrush(th.Accent); g.FillEllipse(br, r.Right - 11, r.Y + 5, 6, 6); }
            if (Favorites.Has("theme", th.Name)) DrawStar(g, r.X + 9, r.Y + 9, 5.5f, true);
            using (var f = F(8.5f, true))
            using (var br = new SolidBrush(th.Text))
            using (var fmt = new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap })
                g.DrawString(th.Name, f, br, new RectangleF(r.X + 6, r.Y + 33, r.Width - 10, 13), fmt);
            using (var f = F(5.8f))
            using (var br = new SolidBrush(th.Dim))
                g.DrawString(th.Family.ToUpperInvariant(), f, br, r.X + 6, r.Y + 44);
            using (var br = new SolidBrush(th.Accent2)) g.FillRectangle(br, r.X + 1, r.Bottom - 3, r.Width - 2, 2);
        }

        using (var f = F(8))
            Spaced(g, $"{list.Count} THEMES · PAGE {themePage + 1}/{pages} · NOW WEARING {T.Name.ToUpperInvariant()}", f, Soft(.85), 46, 404, .08f, 1);
        // RANDOM: a die button that picks any skin in the bank
        var rr = new RectangleF(384, 400, 106, 22);
        Chip(g, "random", rr, "   RANDOM", true, hot: rr.Contains(mouse));
        DrawPip(g, rr.X + 16, rr.Y + 11);
        Chip(g, "shuffle", new RectangleF(498, 400, 92, 22), "SHUFFLE", false);
        Chip(g, "themeprev", new RectangleF(598, 400, 50, 22), "PREV", false);
        Chip(g, "themenext", new RectangleF(654, 400, 54, 22), "NEXT", false);
    }

    // ------------------------------------------------------------------ dragon page

    void PickBox(Graphics g, string id, RectangleF r, string label, string value)
    {
        buttons[id] = r;
        bool hv = r.Contains(mouse);
        using (var p = Round(r, 4))
        {
            using var br = new SolidBrush(A(Bg, .55)); g.FillPath(br, p);
            using var pen = new Pen(hv ? A(Accent, .6) : Edge); g.DrawPath(pen, p);
        }
        using (var f = F(6.5f)) Spaced(g, label, f, Soft(.8), r.X + 9, r.Y + 5, .14f, 1);
        using (var f = F(11, true)) Spaced(g, value, f, hv ? TextC : (T.Light ? Deep : Pale), r.X + 9, r.Y + 16, .06f, 1);
        using (var pen = new Pen(hv ? Accent : Dim, 1.3f) { StartCap = LineCap.Round, EndCap = LineCap.Round, LineJoin = LineJoin.Round })
            g.DrawLines(pen, new[] { new PointF(r.Right - 17, r.Y + 19), new PointF(r.Right - 13, r.Y + 23), new PointF(r.Right - 9, r.Y + 19) });
    }

    void DrawMiniKnob(Graphics g, Mini m)
    {
        var c = m.C; float r = m.R, body = r * .74f;
        double pos = Math.Clamp((m.Val - m.Min) / (m.Max - m.Min), 0, 1);
        buttons["mini:" + m.Id] = new RectangleF(c.X - r - 12, c.Y - r - 4, r * 2 + 24, r * 2 + 26);
        bool hv = Dist(mouse, c) < r + 6 || miniDrag == m;
        using (var pen = new Pen(Track, r * .15f) { StartCap = LineCap.Round, EndCap = LineCap.Round })
            g.DrawArc(pen, c.X - r, c.Y - r, 2 * r, 2 * r, Start, Arc);
        using (var path = new GraphicsPath())
        {
            path.AddEllipse(c.X - body, c.Y - body, 2 * body, 2 * body);
            using var pg = new PathGradientBrush(path) { CenterPoint = new PointF(c.X - body * .3f, c.Y - body * .4f), CenterColor = T.KnobHi, SurroundColors = new[] { T.KnobLo } };
            g.FillPath(pg, path);
            using var pen = new Pen(Outline); g.DrawPath(pen, path);
        }
        float end = Start + Arc * (float)pos;
        if (end - Start > .1f)
        {
            using (var gp = new Pen(A(Accent, .2), r * .45f) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawArc(gp, c.X - r, c.Y - r, 2 * r, 2 * r, Start, end - Start);
            using var pen = new Pen(Accent, 2.2f) { StartCap = LineCap.Round, EndCap = LineCap.Round }; g.DrawArc(pen, c.X - r, c.Y - r, 2 * r, 2 * r, Start, end - Start);
        }
        double a = end * Math.PI / 180;
        using (var pen = new Pen(Accent, 1.6f) { StartCap = LineCap.Round, EndCap = LineCap.Round })
            g.DrawLine(pen, c.X + (body - 3) * (float)Math.Cos(a), c.Y + (body - 3) * (float)Math.Sin(a), c.X + (body * .45f) * (float)Math.Cos(a), c.Y + (body * .45f) * (float)Math.Sin(a));
        using (var f = F(8, true))
        {
            string txt = m.Text;
            var sz = g.MeasureString(txt, f, 100, StringFormat.GenericTypographic);
            var plate = new RectangleF(c.X - sz.Width / 2 - 3.5f, c.Y - sz.Height / 2 - 1, sz.Width + 7, sz.Height + 2);
            using (var pp = Round(plate, 4))
            {
                using var pb = new SolidBrush(A(Mix(T.KnobLo, Color.Black, .35), .92)); g.FillPath(pb, pp);
                using var pe = new Pen(A(Color.White, .07f)); g.DrawPath(pe, pp);
            }
            using var br = new SolidBrush(hv ? TextC : (T.Light ? Deep : Accent));
            g.DrawString(txt, f, br, c.X - sz.Width / 2, c.Y - sz.Height / 2 + 1, StringFormat.GenericTypographic);
        }
        using (var f = F(6.8f)) Spaced(g, m.Label, f, hv ? TextC : Soft(.9), c.X, c.Y + r + 4, .10f);
    }

    // ------------------------------------------------------------------ genre and key pickers

    /// <summary>The genre page: every genre with its usual BPM range; picking one keeps you here so its tempo lesson
    /// can be read. RANDOM and LOCK work as on the front; BACK (or ESC) returns to where you came from.</summary>
    void DrawGenrePicker(Graphics g)
    {
        var area = new RectangleF(24, 66, 712, 388);
        DrawPanel(g, area);
        using (var f = F(16, true)) Spaced(g, "GENRE", f, TextC, 46, 76, .14f, 1);
        using (var f = F(7.5f)) Spaced(g, $"{Gen.Genres.Length} GENRES · EACH WITH ITS OWN TEMPO · ESC BACK", f, Soft(.8), 470, 84, .08f, -1);
        Chip(g, "rndgenre", new RectangleF(486, 76, 84, 22), "   RANDOM", !genreLock, hot: !genreLock && new RectangleF(486, 76, 84, 22).Contains(mouse), font: 7.5f);
        DrawPip(g, 500, 87);
        Chip(g, "genrelock", new RectangleF(576, 76, 70, 22), genreLock ? "   LOCKED" : "   LOCK", genreLock, font: 7.5f);
        DrawPadlock(g, 582, 81, genreLock);
        Chip(g, "genreback", new RectangleF(652, 76, 62, 22), "BACK", false, font: 7.5f);
        for (int i = 0; i < Gen.Genres.Length; ++i)
        {
            var gr = Gen.Genres[i]; var tp = Gen.TempoOf(i);
            var r = new RectangleF(44 + (i % 6) * 112, 106 + (i / 6) * 38, 104, 34);   // seven rows fit above the lesson
            bool hv = r.Contains(mouse), on = i == genreIndex;
            buttons["genre" + i] = r;
            using (var p = Round(r, 4))
            {
                using (var br = new SolidBrush(on ? A(Accent, .18) : A(Bg, .5))) g.FillPath(br, p);
                using (var pen = new Pen(on ? Accent : hv ? A(TextC, .45) : Edge, on ? 1.4f : 1f)) g.DrawPath(pen, p);
            }
            using (var f = F(8.5f, true)) Spaced(g, gr.Name.ToUpperInvariant(), f, on ? (T.Light ? Deep : Accent) : hv ? TextC : (T.Light ? TextC : Pale), r.X + 8, r.Y + 6, .04f, 1);
            using (var f = F(6.8f, true)) Spaced(g, $"{tp.Lo}-{tp.Hi} BPM", f, on ? TextC : Soft(.85), r.X + 8, r.Y + 19, .06f, 1);
            if (on && genreLock) DrawPadlock(g, r.Right - 16, r.Y + 5, true);
        }
        // the lesson for the picked genre
        var cur = Gen.Genres[Math.Clamp(genreIndex, 0, Gen.Genres.Length - 1)]; var t = Gen.TempoOf(genreIndex);
        var lr = new RectangleF(44, 374, 672, 72);
        using (var p = Round(lr, 6))
        {
            using var br = new SolidBrush(A(Accent, .08)); g.FillPath(br, p);
            using var pen = new Pen(A(Accent, .45)); g.DrawPath(pen, p);
        }
        using (var f = F(11, true)) Spaced(g, cur.Name.ToUpperInvariant(), f, T.Light ? Deep : Accent, lr.X + 12, lr.Y + 9, .08f, 1);
        using (var f = F(8, true)) Spaced(g, $"USUALLY {t.Lo}-{t.Hi} BPM · NEW LINES START AT {t.Typical} · NOW {bpm:0} BPM", f, TextC, lr.Right - 12, lr.Y + 11, .06f, -1);
        // where the tempo sits inside the genre's range: a ruler from 60 to 180 with the range lit
        var bar = new RectangleF(lr.X + 12, lr.Y + 30, lr.Width - 24, 6);
        float BX(double b) => bar.X + (float)((Math.Clamp(b, 60, 180) - 60) / 120 * bar.Width);
        using (var br = new SolidBrush(A(TextC, .10))) g.FillRectangle(br, bar);
        using (var br = new SolidBrush(A(Accent, .75))) g.FillRectangle(br, BX(t.Lo), bar.Y, Math.Max(2, BX(t.Hi) - BX(t.Lo)), bar.Height);
        using (var br = new SolidBrush(Color.White)) g.FillEllipse(br, BX(bpm) - 3.5f, bar.Y - 1, 7, 8);
        using (var f = F(5.6f)) foreach (int b in new[] { 60, 90, 120, 150, 180 }) Spaced(g, b.ToString(), f, Soft(.6), BX(b), bar.Bottom + 1, 0);
        using (var f = F(8))
        using (var br = new SolidBrush(Soft(.95)))
            g.DrawString(t.Lesson, f, br, new RectangleF(lr.X + 12, lr.Y + 48, lr.Width - 24, 22));
    }

    void DrawKeyPicker(Graphics g)
    {
        var area = new RectangleF(24, 66, 712, 388);
        DrawPanel(g, area);
        using (var f = F(16, true)) Spaced(g, "KEY", f, TextC, 46, 76, .14f, 1);
        using (var f = F(7.5f)) Spaced(g, "THE KEY OF THE NEW LOOP · ESC BACK", f, Soft(.8), 714, 84, .08f, -1);
        using (var f = F(7, true)) Spaced(g, "MINOR", f, Soft(.8), 60, 106, .16f, 1);
        using (var f2 = F(7, true)) Spaced(g, "MAJOR", f2, Soft(.8), 60, 214, .16f, 1);
        for (int pc = 0; pc < 12; ++pc)
        {
            for (int row = 0; row < 2; ++row)
            {
                bool minor = row == 0;
                var r = new RectangleF(60 + (pc % 6) * 108, (row == 0 ? 122 : 230) + (pc / 6) * 40, 100, 32);
                bool on = pickKey.Pc == pc && pickKey.Minor == minor, hv = r.Contains(mouse);
                buttons[$"key{(minor ? 1 : 0)}_{pc}"] = r;
                using (var p = Round(r, 4))
                {
                    using (var br = new SolidBrush(on ? A(Accent, .2) : A(Bg, .5))) g.FillPath(br, p);
                    using (var pen = new Pen(on ? Accent : hv ? A(TextC, .45) : Edge, on ? 1.5f : 1f)) g.DrawPath(pen, p);
                }
                using (var f = F(10, true))
                    Spaced(g, Gen.Sharps[pc] != Gen.Flats[pc] ? $"{Gen.Sharps[pc]} / {Gen.Flats[pc]} {(minor ? "minor" : "major")}" : Gen.KeyName(new Key { Pc = pc, Minor = minor }), f, on ? (T.Light ? Deep : Accent) : hv ? TextC : (T.Light ? TextC : Pale), r.X + r.Width / 2, r.Y + 9, .06f);
            }
        }
        using (var f = F(8)) Spaced(g, $"PICKED: {Gen.KeyName(pickKey)} · PRESS GENERATE ON THE STEREO DECK", f, A(Accent, .85), 60, 320, .08f, 1);
        using (var f = F(7)) Spaced(g, "A MINOR KEY SUITS MOST 808 LINES; MAJOR IS HERE FOR POP, GOSPEL AND COUNTRY.", f, Soft(.65), 60, 342, .04f, 1);
    }

    static float Dist(PointF a, PointF b) => (float)Math.Sqrt((a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y));

    // ------------------------------------------------------------------ input

    PointF Face(Point p) => new((p.X - offX) / scale, (p.Y - offY) / scale);

    /// <summary>The die beside the badge: any sound in the bank (yours included), never the one already on.</summary>
    void RandomSound()
    {
        int n = engine.Sounds.Length;
        if (n == 0) return;
        int pick = Random.Shared.Next(n);
        if (n > 1 && pick == engine.Train) pick = (pick + 1 + Random.Shared.Next(n - 1)) % n;
        SelectTrain(pick);
        status = $"Random 808: {engine.Sounds[pick].Name}";
    }

    /// <summary>A rounded die face with five pips, for the random buttons.</summary>
    void DrawDie(Graphics g, RectangleF r, bool hover)
    {
        using (var p = Round(r, 4))
        {
            using var br = new LinearGradientBrush(r, A(Mix(Ink, Color.White, .10), .95), A(Ink, .95), 90f); g.FillPath(br, p);
            using var pen = new Pen(hover ? Accent : A(Accent, .55), 1.1f); g.DrawPath(pen, p);
        }
        float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, s = r.Width * .22f, d = r.Width * .14f;
        using var pb = new SolidBrush(hover ? Color.White : (T.Light ? Deep : Pale));
        foreach (var (dx, dy) in new[] { (-1f, -1f), (1f, -1f), (0f, 0f), (-1f, 1f), (1f, 1f) })
            g.FillEllipse(pb, cx + dx * s - d / 2, cy + dy * s - d / 2, d, d);
    }

    void SelectTrain(int i)
    {
        engine.Train = (i + engine.Sounds.Length) % engine.Sounds.Length;
        engine.Sounds[engine.Train].EnsureLoaded();   // a linked sound is read when it's first chosen (round 58)
        if (!engine.Playing) engine.Audition(24 + loop.Key.Pc);
        Invalidate();
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        mouse = Face(e.Location);
        if (fxlDrag >= 0) { SetFxLevel(fxlDrag); return; }
        if (miniDrag != null)
        {
            float dy = miniY0 - mouse.Y;
            double fine = (ModifierKeys & Keys.Shift) != 0 ? .2 : 1;
            double span = miniDrag.Max - miniDrag.Min;
            double nv = Math.Clamp(miniV0 + dy * span / 150 * fine, miniDrag.Min, miniDrag.Max);
            miniDrag.Val = miniDrag.Id == "unison" ? Math.Round(nv) : Math.Round(nv * 10) / 10;
            SyncMinis();
            Invalidate(); return;
        }
        if (dragId != null)
        {
            float dy = dragY0 - mouse.Y;
            double fine = (ModifierKeys & Keys.Shift) != 0 ? .2 : 1;
            var k = knobs.FirstOrDefault(x => x.Id == dragId);
            if (k != null)
            {
                double was = k.Val;
                k.Val = Math.Round(Math.Clamp(dragV0 + dy * (k.Max - k.Min) / 160 * fine, k.Min, k.Max));
                // round 64, as Bayse: ROLLS, SLIDE and DENSITY rewrite the line while the knob turns, DRIVE sounds at once
                if (k.Val != was && k.Id is "stops" or "slide" or "rolls") { if (!knobUndone) { undo.Push(line.Clone()); knobUndone = true; } Rewrite(); }
                else if (k.Id == "drive" || k.Id == "slide") PushEngine();
            }
            else if (dragId == "tail") { tail = Math.Round(Math.Clamp(dragV0 + dy * .7 * fine, 0, 100)); PushEngine(); }
            else if (dragId == "volume") { volume = Math.Round(Math.Clamp(dragV0 + dy * .2 * fine, -24, 6) * 10) / 10; PushEngine(); }
            else if (dragId == "bpm") bpm = Math.Round(Math.Clamp(dragV0 + dy * .4 * fine, 60, 200));
            Invalidate(); return;
        }
        if (rdrag != RDrag.None) { RollMouseMove(); return; }
        bool inRoll = editing && view == View.Main;
        Cursor = buttons.Any(b => b.Value.Contains(mouse)) || (view == View.Dragon && minis.Any(m => Dist(mouse, m.C) < m.R + 6)) ? Cursors.Hand
            : inRoll && Grid.Contains(mouse) ? (tool == RollTool.Erase ? Cursors.No : NoteAt(mouse, out bool ed) is { } && ed ? Cursors.SizeWE : tool == RollTool.Select ? Cursors.Cross : Cursors.Arrow)
            : inRoll && (LaneR.Contains(mouse) || Keys88.Contains(mouse) || Ruler.Contains(mouse)) ? Cursors.Hand : Cursors.Default;
        Invalidate();
    }

    int fxlDrag = -1;   // an effect's LEVEL bar being dragged
    void SetFxLevel(int i)
    {
        if (!buttons.TryGetValue("fxl" + i, out var r)) return;
        var sl = engine.Fx.Slots[i];
        sl.Level = Math.Round(Math.Clamp((mouse.X - r.X) / r.Width, 0, 1) * 150) / 100;
        status = $"{sl.Name} level {sl.Level * 100:0}%";
        Invalidate();
    }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        mouse = Face(e.Location);
        if (view == View.Dragon)
            for (int i = 0; i < engine.Fx.Slots.Length; ++i)
                if (buttons.TryGetValue("fxl" + i, out var fr) && fr.Contains(mouse)) { fxlDrag = i; Capture = true; SetFxLevel(i); return; }
        // the Dragon knobs come first: they sit under no other control
        foreach (var m in minis)
        {
            if (!buttons.TryGetValue("mini:" + m.Id, out var mr) || !mr.Contains(mouse)) continue;
            if (e.Clicks == 2) { m.Val = m.Def; SyncMinis(); PushEngine(); Invalidate(); return; }
            miniDrag = m; miniY0 = mouse.Y; miniV0 = m.Val; Capture = true; return;
        }
        if (view == View.Main)
        {
            if (trainsOpen)
            {
                for (int k = 0; k < SoundTabs.Length; ++k)
                    if (TabRect(k).Contains(mouse)) { soundTab = SoundTabs[k]; trainPage = 0; Invalidate(); return; }
                // WEAR IT loads the sound and keeps the bank open; only ESC (or the ESC chip) goes back to the front
                if (buttons.TryGetValue("wearit", out var wr) && wr.Contains(mouse))
                {
                    SelectTrain(engine.Train); status = $"Wearing {engine.Sounds[Math.Clamp(engine.Train, 0, engine.Sounds.Length - 1)].Name}"; Invalidate(); return;
                }
                if (buttons.TryGetValue("bankclose", out var cr) && cr.Contains(mouse)) { trainsOpen = false; Invalidate(); return; }
                if (soundTab == "FAVS")
                {
                    if (FavClick(e.Button == MouseButtons.Right)) return;
                    if (TrainsR.Contains(mouse)) return;
                    if (mouse.Y > 60) return;
                }
                var items = TabItems(soundTab);
                int n = items.Count;
                if (TrainPages > 1 && buttons.TryGetValue("trainprev", out var tpr) && tpr.Contains(mouse)) { trainPage = Math.Max(0, trainPage - 1); Invalidate(); return; }
                if (TrainPages > 1 && buttons.TryGetValue("trainnext", out var tnx) && tnx.Contains(mouse)) { trainPage = Math.Min(TrainPages - 1, trainPage + 1); Invalidate(); return; }
                if (TrainsR.Contains(mouse) && !Enumerable.Range(0, TrainCount).Any(k => TrainItem(k).Contains(mouse))) return;   // a click on the panel itself keeps it open
                for (int k = 0; k < TrainCount; ++k)
                {
                    int j = trainPage * TrainPer + k;
                    if (!TrainItem(k).Contains(mouse)) continue;
                    if (j == n) { PickMine(); return; }
                    int i = items[j];
                    if (StarR(TrainItem(k)).Contains(mouse) || (e.Button == MouseButtons.Right && !engine.Sounds[i].Mine))
                    {
                        string fn = engine.Sounds[i].Name;
                        status = Favorites.Toggle("sound", fn) ? $"{fn} is in your FAVS" : $"{fn} left your FAVS";
                        Invalidate(); return;
                    }
                    if (e.Button == MouseButtons.Right)
                    {
                        if (engine.Sounds[i].Mine)
                        {
                            string name = engine.Sounds[i].Name;
                            engine.RemoveSound(i); SaveMine(); status = $"Removed {name} (the file itself is untouched)";
                            Invalidate(); return;   // the list stays open
                        }
                        return;
                    }
                    SelectTrain(i); Invalidate(); return;   // hear it; the bank stays open
                }
                if (mouse.Y > 60) return;   // clicks outside the bank don't send you back to the front (the top bar still works)
            }
            if (PrevR.Contains(mouse)) { StepTrain(-1); return; }
            if (NextR.Contains(mouse)) { StepTrain(1); return; }
            if (LabelR.Contains(mouse)) { soundTab = CatOf(Math.Min(engine.Train, engine.Sounds.Length - 1)); trainsOpen = true; ShowTrainPage(); Invalidate(); return; }
            if (!editing && EditR.Contains(mouse)) { editing = true; RollEnter(); status = "Piano roll · P draw · B paint · E select · C slice · D erase · T mute"; Invalidate(); return; }
        }
        foreach (var (id, r) in buttons)
        {
            if (!r.Contains(mouse)) continue;
            if (id.StartsWith("pr:", StringComparison.Ordinal)) { RollCommand(id[3..]); return; }
            if (id.StartsWith("lock", StringComparison.Ordinal)) { ToggleLock(int.Parse(id[4..])); return; }
            if (id.StartsWith("klock:", StringComparison.Ordinal))
            {
                int ki = int.Parse(id[6..]);
                knobLock[ki] = !knobLock[ki]; SaveKnobLocks();
                status = knobLock[ki] ? $"{knobs[ki].Name} is locked: KNOKK keeps it at {knobs[ki].Val:0}{knobs[ki].Unit}" : $"{knobs[ki].Name} is unlocked: KNOKK will roll it";
                Invalidate(); return;
            }
            if (id.StartsWith("mini:", StringComparison.Ordinal)) return;
            if (id.StartsWith("det:", StringComparison.Ordinal)) { DetectCommand(id, e.Button == MouseButtons.Right); return; }
            if (id.StartsWith("pat:", StringComparison.Ordinal) || id.StartsWith("grid:", StringComparison.Ordinal)) { PatternCommand(id, e.Button == MouseButtons.Right); return; }
            if (id.StartsWith("fam", StringComparison.Ordinal)) { themeFamily = int.Parse(id[3..]); themePage = 0; Invalidate(); return; }
            if (id.StartsWith("th", StringComparison.Ordinal) && int.TryParse(id[2..], out int thSlot))
            {
                if (e.Button == MouseButtons.Right)
                {
                    var tl = ThemeList; int at = Math.Max(0, themePage) * 24 + thSlot;
                    if (at < tl.Count) status = Favorites.Toggle("theme", tl[at].Name) ? $"{tl[at].Name} is in your FAVS" : $"{tl[at].Name} left your FAVS";
                    Invalidate(); return;
                }
                PickTheme(thSlot); return;
            }
            if (id.StartsWith("genre", StringComparison.Ordinal) && int.TryParse(id[5..], out int gsel)) { PickGenre(gsel, ""); return; }   // stay on the page to read its lesson
            if (id.StartsWith("nn:", StringComparison.Ordinal)) { NeuralCommand(id[3..], e.Button == MouseButtons.Right); return; }
            if (id.StartsWith("fx", StringComparison.Ordinal)) { int fi = int.Parse(id[2..]); engine.Fx.Slots[fi].On = !engine.Fx.Slots[fi].On; Invalidate(); return; }
            if (id.StartsWith("key", StringComparison.Ordinal))
            {
                var parts = id[3..].Split('_');
                pickKey = new Key { Minor = parts[0] == "1", Pc = int.Parse(parts[1]) };
                view = View.Dragon; Invalidate(); return;
            }
            switch (id)
            {
                case "dragon": view = view == View.Dragon ? View.Main : View.Dragon; Invalidate(); return;
                case "themes": if (view == View.Themes) view = View.Main; else { view = View.Themes; themeFamily = 0; themePage = themeIndex / 24; } Invalidate(); return;
                case "generate": Generate(); return;
                case "deckrandom": RandomDeck(); return;
            case "deckundo": DeckUndo(); return;
            case "deckredo": DeckRedo(); return;
            case "deckreset": DeckReset(); return;
                case "decklock": deckLock = !deckLock; status = deckLock ? "Stereo deck locked: RANDOM leaves every knob and effect as it is" : "Stereo deck unlocked: RANDOM rolls it"; Invalidate(); return;
                case "dgenre": case "fgenre": OpenGenres(); return;
                case "rndgenre": RandomGenre(); return;
                case "themeback": StepTheme(-1); return;
                case "themefwd": StepTheme(1); return;
                case "reset": ResetFront(); return;
                case "genrelock": ToggleGenreLock(); return;
                case "genreback": view = genreBack == View.Genres ? View.Main : genreBack; Invalidate(); return;
                case "dkey": view = View.Keys; Invalidate(); return;
                case "len4": StepPickBars(-1); return;
                case "len8": StepPickBars(1); return;
                case "bars": StepBars(e.Button == MouseButtons.Right ? -1 : 1); return;
                case "legato": engine.Legato = (engine.Legato + 1) % Engine.LegatoNames.Length; status = "Legato: " + Engine.LegatoNames[engine.Legato]; Invalidate(); return;
                case "dfilter": engine.FilterType = (engine.FilterType + 1) % Engine.FilterNames.Length; Invalidate(); return;
                case "themeprev": themePage = Math.Max(0, themePage - 1); Invalidate(); return;
                case "themenext": themePage++; Invalidate(); return;
                case "shuffle": ShuffleTheme(); return;
                case "random": RandomTheme(); return;
                case "carstyle":
                    carStyle = (carStyle + (e.Button == MouseButtons.Right ? TrunkCar.Styles.Length - 1 : 1)) % TrunkCar.Styles.Length; SaveCar();
                    status = $"Body: {TrunkCar.Styles[carStyle].Name} · {TrunkCar.Styles[carStyle].About}"; break;
                case "rims":
                    rimIndex = (rimIndex + (e.Button == MouseButtons.Right ? TrunkCar.RimSizes.Length - 1 : 1)) % TrunkCar.RimSizes.Length; SaveCar();
                    status = $"Sitting on {TrunkCar.RimSizes[rimIndex]}s"; break;
                case "logo": status = $"{Logo.Brand} by EightFold Audio · {Logo.Mark}"; break;
                case "save": SaveMidi(); break;
                case "audio": SaveAudio(); break;
                case "play": TogglePlay(); break;
                case "capture": ToggleCapture(); break;
                case "load": using (var d = new OpenFileDialog { Filter = "WAV loops or MIDI|*.wav;*.mid;*.midi|WAV loops|*.wav|MIDI files|*.mid;*.midi" }) if (d.ShowDialog(this) == DialogResult.OK) LoadLoop(d.FileName); break;
                case "newline": case "hs:newline": NewLine(); break;
                case "hist:back": HistoryStep(-1); break;
                case "hist:fwd": HistoryStep(1); break;
                case "frontpat":
                {
                    var order = new[] { PatMode.Creative, PatMode.Complex, PatMode.Kits, PatMode.Sub };
                    int at = Array.IndexOf(order, patMode);
                    var nm = order[(at + (e.Button == MouseButtons.Right ? 3 : 1)) % 4];
                    PatternCommand(nm switch { PatMode.Creative => "pat:creative", PatMode.Complex => "pat:complex", PatMode.Kits => "pat:kits", _ => "pat:sub" }, false);
                    break;
                }
                case "frontpatback": case "frontpatfwd":
                {
                    var order = new[] { PatMode.Creative, PatMode.Complex, PatMode.Kits, PatMode.Sub };
                    var nm = order[(Array.IndexOf(order, patMode) + (id == "frontpatback" ? 3 : 1)) % 4];
                    PatternCommand(nm switch { PatMode.Creative => "pat:creative", PatMode.Complex => "pat:complex", PatMode.Kits => "pat:kits", _ => "pat:sub" }, false);
                    break;
                }
                case "frontpatrnd": patMode = new[] { PatMode.Creative, PatMode.Complex, PatMode.Kits }[new Random().Next(3)]; NewLine(); status = $"Pattern: {PatName(patMode)} - " + status; break;
                case "fgenreback": case "fgenrefwd":
                {
                    int n = Gen.Genres.Length; PickGenre(((genreIndex + (id == "fgenreback" ? -1 : 1)) % n + n) % n, ""); break;
                }
                case "frontpatlock": patLock = !patLock; status = patLock ? $"PATTERN is locked: it stays {PatName(patMode)}" : "PATTERN is unlocked: every KNOKK picks CREATIVE, COMPLEX or KITS for you"; break;
                case "rnd808": RandomSound(); return;
                case "rndtheme": RandomTheme(); stageKey = null; Invalidate(); return;
                case "size:+": StepZoom(1); return;
                case "size:-": StepZoom(-1); return;
                case "size:name": StepZoom(e.Button == MouseButtons.Right ? -1 : 1); return;
                case "hs:bank": case "soundname": soundTab = CatOf(Math.Min(engine.Train, engine.Sounds.Length - 1)); trainsOpen = true; ShowTrainPage(); break;
                case "hs:themes": view = View.Themes; themeFamily = 0; themePage = themeIndex / 24; break;
                case "hs:designer": view = View.Dragon; break;
                case "hs:rims": paintShift = (paintShift + (e.Button == MouseButtons.Right ? -10 : 10)); if (paintShift > 60) paintShift = -60; if (paintShift < -60) paintShift = 60; status = $"Paint: {paintShift:+0;-0;0}° on {T.Name}"; stageKey = null; break;
                case "hs:paint": paintShift = (paintShift + (e.Button == MouseButtons.Right ? -10 : 10)); if (paintShift > 60) paintShift = -60; if (paintShift < -60) paintShift = 60; status = $"Paint: {paintShift:+0;-0;0}° on {T.Name}"; stageKey = null; break;
                case "hs:body": photoBody = ((photoBody < 0 ? BodyIndex : photoBody) + (e.Button == MouseButtons.Right ? Stage.Bodies.Length - 1 : 1)) % Stage.Bodies.Length; status = $"Body: {CurrentBody.Name} · {CurrentBody.About} · kept when you change theme (RESET: the theme's own car)"; stageKey = null; SaveCarPick(); break;
                case "hs:play": TogglePlay(); break;
                case "neural": OpenNeural(); return;
                case "editroll": editing = true; RollEnter(); status = "Piano roll · P draw · B paint · E select · C slice · D erase · T mute"; break;
                case "loopaudio": if (loop.Audio != null) { engine.LoopAudioOn = !engine.LoopAudioOn; } break;
                case "tail": case "volume": case "bpm":
                    if (editing) break;
                    dragId = id; dragY0 = mouse.Y; dragV0 = id == "tail" ? tail : id == "volume" ? volume : bpm; Capture = true; break;
            }
            Invalidate(); return;
        }
        if (editing && view == View.Main) { RollMouseDown(e); return; }
        if (!editing && view == View.Main)
        {
            foreach (var k in knobs)
                if (Dist(mouse, k.C) < 40 * k.S)
                {
                    if (e.Clicks == 2) { k.Val = k.Def; KnobDone(k); Invalidate(); return; }
                    dragId = k.Id; dragY0 = mouse.Y; dragV0 = k.Val; Capture = true; return;
                }
            if (CarClickR.Contains(mouse)) { NewLine(); Invalidate(); return; }
        }
    }

    List<Theme> ThemeList => themeFamily <= 0 ? ThemeBank.All : ThemeBank.All.Where(t => t.Family == ThemeBank.Families[themeFamily]).ToList();

    void PickTheme(int slot)
    {
        var list = ThemeList;
        int start = Math.Max(0, themePage) * 24;
        if (start + slot >= list.Count) return;
        ApplyTheme(ThemeBank.IndexOf(list[start + slot].Name));
    }

    /// <summary>RANDOM: any skin from the whole bank (not just this family), and the bank turns to its page.</summary>
    void RandomTheme()
    {
        int n = ThemeBank.All.Count, pick = Random.Shared.Next(n);
        if (n > 1 && pick == themeIndex) pick = (pick + 1 + Random.Shared.Next(n - 1)) % n;
        ApplyTheme(pick);
        themeFamily = 0; themePage = pick / 24;
        status = $"Random skin: {T.Name} ({T.Family})";
    }

    /// <summary>A tiny die face (five pips) for the RANDOM button.</summary>
    void DrawPip(Graphics g, float cx, float cy)
    {
        using (var p = Round(new RectangleF(cx - 6, cy - 6, 12, 12), 2.5f))
        {
            using var br = new SolidBrush(A(T.Light ? Deep : Accent, .25)); g.FillPath(br, p);
            using var pen = new Pen(T.Light ? Deep : Accent, 1.1f); g.DrawPath(pen, p);
        }
        using var pb = new SolidBrush(T.Light ? Deep : Pale);
        foreach (var (dx, dy) in new[] { (-3f, -3f), (3f, -3f), (0f, 0f), (-3f, 3f), (3f, 3f) }) g.FillEllipse(pb, cx + dx - 1.1f, cy + dy - 1.1f, 2.2f, 2.2f);
    }

    void ShuffleTheme()
    {
        var list = ThemeList;
        if (list.Count == 0) return;
        int pick = Random.Shared.Next(list.Count);
        if (list.Count > 1 && list[pick].Name == T.Name) pick = (pick + 1) % list.Count;
        ApplyTheme(ThemeBank.IndexOf(list[pick].Name));
    }

    protected override void OnMouseUp(MouseEventArgs e)
    {
        if (fxlDrag >= 0) { fxlDrag = -1; Capture = false; Invalidate(); return; }
        if (miniDrag != null) { miniDrag = null; Capture = false; Invalidate(); }
        if (dragId != null)
        {
            var k = knobs.FirstOrDefault(x => x.Id == dragId);
            if (k != null) KnobDone(k);
            else if (dragId == "bpm" && Math.Abs(bpm - loop.Bpm) > .1) { loop.Bpm = bpm; Reanalyse(); status = $"Tempo {bpm:0} BPM"; }
            dragId = null; Capture = false; Invalidate();
        }
        if (rdrag != RDrag.None) RollMouseUp();
    }

    bool knobUndone;   // this knob turn already has its undo step (round 64)
    void KnobDone(Knob k)
    {
        if (k.Id == "stops" || k.Id == "slide" || k.Id == "rolls") { if (!knobUndone) undo.Push(line.Clone()); Rewrite(); }
        else PushEngine();
        knobUndone = false;
    }

    protected override void OnMouseWheel(MouseEventArgs e)
    {
        mouse = Face(e.Location); int dir = Math.Sign(e.Delta);
        if (view == View.Main && editing && RollWheel(e)) { Invalidate(); return; }
        if (view == View.Dragon)
            for (int i = 0; i < engine.Fx.Slots.Length; ++i)
                if (buttons.TryGetValue("fxl" + i, out var fr) && fr.Contains(mouse))
                {
                    var sl = engine.Fx.Slots[i]; sl.Level = Math.Clamp(Math.Round(sl.Level * 100 + dir * 5) / 100, 0, 1.5);
                    status = $"{sl.Name} level {sl.Level * 100:0}%"; Invalidate(); return;
                }
        if (view == View.Dragon)
            foreach (var m in minis)
                if (Dist(mouse, m.C) < m.R + 8)
                {
                    double step = m.Id == "unison" ? 1 : (m.Max - m.Min) / 100;
                    m.Val = Math.Clamp(m.Val + dir * step, m.Min, m.Max);
                    if (m.Id != "unison") m.Val = Math.Round(m.Val * 10) / 10;
                    SyncMinis(); Invalidate(); return;
                }
        if (view == View.Themes)
        {
            if (themeFamily >= 0 && themeFamily < ThemeBank.Families.Length)
                themePage = Math.Max(0, themePage + (dir > 0 ? 1 : -1));
            Invalidate(); return;
        }
        foreach (var k in knobs) if (!editing && view == View.Main && Dist(mouse, k.C) < 40 * k.S) { k.Val = Math.Clamp(k.Val + dir, k.Min, k.Max); KnobDone(k); Invalidate(); return; }
        if (buttons.TryGetValue("tail", out var tr) && tr.Contains(mouse)) { tail = Math.Clamp(tail + dir, 0, 100); PushEngine(); }
        else if (buttons.TryGetValue("volume", out var vr) && vr.Contains(mouse)) { volume = Math.Clamp(volume + dir * .5, -24, 6); PushEngine(); }
        else if (buttons.TryGetValue("bars", out var bbr) && bbr.Contains(mouse) && view == View.Main && !editing) StepBars(dir);
        else if (buttons.TryGetValue("bpm", out var br) && br.Contains(mouse)) { bpm = Math.Clamp(bpm + dir, 60, 200); loop.Bpm = bpm; Reanalyse(); }
        else if (StripR.Contains(mouse) && view == View.Main) StepTrain(-dir);
        Invalidate();
    }

    protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
    {
        // arrows would move focus; in the roll they transpose and nudge
        var k = keyData & Keys.KeyCode;
        if (editing && view == View.Main && (k is Keys.Up or Keys.Down or Keys.Left or Keys.Right) && RollKey(new KeyEventArgs(keyData))) { Invalidate(); return true; }
        return base.ProcessCmdKey(ref msg, keyData);
    }

    protected override void OnKeyDown(KeyEventArgs e)
    {
        if (SizeKey(e)) { e.Handled = e.SuppressKeyPress = true; base.OnKeyDown(e); return; }
        if (editing && view == View.Main && e.KeyCode != Keys.Space && e.KeyCode != Keys.Escape && RollKey(e)) { e.Handled = e.SuppressKeyPress = true; Invalidate(); base.OnKeyDown(e); return; }
        if (view == View.Themes && e.KeyCode == Keys.R) { RandomTheme(); e.Handled = true; return; }
        if (e.KeyCode == Keys.Escape && trainsOpen) { trainsOpen = false; Invalidate(); return; }
        if (e.KeyCode == Keys.Escape && editing && scaleOpen) { scaleOpen = false; Invalidate(); return; }
        // FL Studio's transport keys (round 58): Space plays / stops from the start, Ctrl+Space plays / pauses (it carries
        // on where it paused), Home goes back to the start, R records (CAPTURE), numpad + / - the next / previous pattern
        if (e.KeyCode == Keys.Space && e.Control)
        {
            if (engine.Playing) { resumeTick = engine.PlayTick; engine.Stop(); status = "Paused · Ctrl+Space carries on, Space plays from the start"; }
            else { engine.StartAt(resumeTick); status = $"Playing on from bar {(int)resumeTick / Gen.TPB + 1}"; }
            e.Handled = true; Invalidate();
        }
        else if (e.KeyCode == Keys.Space) { resumeTick = 0; TogglePlay(); e.Handled = true; }
        else if (e.KeyCode == Keys.Home) { resumeTick = 0; if (engine.Playing) engine.StartAt(0); status = "Back to the start (Home)"; Invalidate(); }
        else if (e.KeyCode == Keys.R && !e.Control && !e.Alt) { ToggleCapture(); Invalidate(); }
        else if (e.KeyCode is Keys.Add or Keys.Subtract && !e.Control) { HistoryStep(e.KeyCode == Keys.Add ? 1 : -1); Invalidate(); }
        else if (e.KeyCode == Keys.Z && e.Control) { Undo(); Invalidate(); }
        else if (e.KeyCode == Keys.Y && e.Control) { Redo(); Invalidate(); }
        else if (e.KeyCode == Keys.Escape)
        {
            view = view == View.Genres ? (genreBack == View.Genres ? View.Main : genreBack) : view == View.Keys ? View.Dragon : view == View.Neural ? (nnBack == View.Neural ? View.Main : nnBack) : View.Main;
            if (view == View.Main) { trainsOpen = false; editing = false; }
            Invalidate();
        }
        else if (e.KeyCode == Keys.N) { NewLine(); Invalidate(); }
        base.OnKeyDown(e);
    }

    protected override void OnDragEnter(DragEventArgs e)
    {
        if (e.Data?.GetDataPresent(DataFormats.FileDrop) == true) e.Effect = DragDropEffects.Copy;
    }

    protected override void OnDragDrop(DragEventArgs e)
    {
        if (e.Data?.GetData(DataFormats.FileDrop) is not string[] files || files.Length == 0) return;
        var at = Face(PointToClient(new Point(e.X, e.Y)));
        // onto the 808 box (or its open list): your own 808s; anywhere else: a loop to write over
        if (StripR.Contains(at) || (trainsOpen && TrainsR.Contains(at))) { AddMine(files.Where(f => f.EndsWith(".wav", StringComparison.OrdinalIgnoreCase))); }
        else if (view == View.Neural) NeuralLoad(files[0]);
        else LoadLoop(files[0]);
    }
}
