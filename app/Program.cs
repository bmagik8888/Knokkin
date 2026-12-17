namespace Subline;

static class Program
{
    [STAThread]
    static int Main(string[] args)
    {
        string shot = null, framesDir = null; bool edit = false;
        double[] frameTimes = { 0, .5, 1 };
        for (int i = 0; i < args.Length; ++i)
        {
            if (args[i] == "--screenshot" && i + 1 < args.Length) shot = args[++i];
            else if (args[i] == "--frames" && i + 1 < args.Length) framesDir = args[++i];
            else if (args[i] == "--at" && i + 1 < args.Length)
            {
                // the times to save, in seconds: --at 0,0.5,1
                var times = new List<double>();
                foreach (var piece in args[++i].Split(','))
                    if (double.TryParse(piece.Trim(), System.Globalization.NumberStyles.Float,
                            System.Globalization.CultureInfo.InvariantCulture, out double v)) times.Add(v);
                if (times.Count > 0) frameTimes = times.ToArray();
            }
            else if (args[i] == "--edit") edit = true;
            else if (args[i] == "--genre" && i + 1 < args.Length) MainForm.TestGenre = args[++i];
            else if (args[i] == "--lock") MainForm.TestLock = true;
            else if (args[i] == "--list") MainForm.ShowList = true;
            else if (args[i] == "--add808" && i + 1 < args.Length) MainForm.TestMine = MainForm.TestMine.Append(args[++i]).ToArray();
            else if (args[i] == "--theme" && i + 1 < args.Length) MainForm.TestTheme = int.Parse(args[++i]);
            else if (args[i] == "--size" && i + 1 < args.Length)
            {
                // a test option: the window size for a screenshot, e.g. --size 1860x1230 (the largest the app uses)
                var wh = args[++i].Split('x');
                if (wh.Length == 2 && int.TryParse(wh[0], out int ww) && int.TryParse(wh[1], out int hh))
                    MainForm.TestSize = new Size(ww, hh);
            }
            else if (args[i] == "--scene" && i + 1 < args.Length) MainForm.TestScene = args[++i];
            else if (args[i] == "--body" && i + 1 < args.Length) MainForm.TestBody = int.Parse(args[++i]);
            else if (args[i] == "--view" && i + 1 < args.Length) MainForm.TestView = args[++i].ToLowerInvariant();
            else if (args[i] == "--analyse" && i + 1 < args.Length)
            {
                // print what the loop listener hears: key, bars and the chord per beat
                string path = args[++i];
                var audio = Wav.ReadMono(path);
                var (nb, key) = Gen.ParseName(Path.GetFileNameWithoutExtension(path));
                var (tb, ts) = Gen.Tempo(audio, Engine.SampleRate);
                // no tempo in the name: treat it the way CAPTURE does
                var a = nb == 0 ? Gen.AnalyseCapture(audio, Engine.SampleRate) : Gen.Analyse(audio, Engine.SampleRate, nb, key);
                if (nb == 0) ts = audio.Length - a.Audio.Length;
                using var w = new StreamWriter(Path.ChangeExtension(path, ".txt"));
                w.WriteLine($"{Gen.KeyName(a.Key)} · {a.Bars} bars · {a.Bpm} BPM");
                w.WriteLine($"tempo by ear: {tb} BPM, first hit at {ts / (double)Engine.SampleRate:0.000} s");
                w.WriteLine(string.Join(" ", a.Chords.Select(c => Gen.Label(c, a.Key))));
                var l = Gen.Write(a, 40, 0, 30, 1);
                w.WriteLine(string.Join(" ", Enumerable.Range(0, l.Ticks).Where(t => l.Notes[t] > 0).Select(t => $"{t}:{Gen.NoteName(l.Notes[t], a.Key)}")));
                return 0;
            }
            else if (args[i] == "--capture-test" && i + 1 < args.Length)
            {
                // listen to the computer's sound for 3 seconds and report (a test of CAPTURE without the window)
                var c = new SoundCapture(); var done = new ManualResetEventSlim();
                c.Finished += () => done.Set();
                c.Start(); Thread.Sleep(3000); c.Stop(); done.Wait(5000);
                var x = c.Take();
                File.WriteAllText(args[++i], $"error: {c.Error ?? "none"}\nseconds: {x.Length / (double)Engine.SampleRate:0.00}\npeak: {(x.Length > 0 ? x.Max(v => Math.Abs(v)) : 0):0.0000}\n");
                return 0;
            }
            else if (args[i] == "--bounce" && i + 1 < args.Length)
            {
                // write the demo line as audio with every sound in turn (a test of the engine without speakers)
                var e = new Engine { Drive = 30, Slide = 40 };
                string outPath = args[++i];
                var loop = Gen.Demo();
                var line = Gen.Write(loop, 60, 60, 50, 1234);
                var all = new List<short>();
                for (int s = 0; s < 3; ++s) { e.Train = s * 6; e.SetLine(line, loop.Bpm, loop.Bars, null); all.AddRange(e.Bounce()); }
                Wav.WriteStereo16(outPath, all.ToArray());
                File.WriteAllBytes(Path.ChangeExtension(outPath, ".mid"), Gen.Midi(line, loop.Bpm));
                // the same line through the unison stack and the dragon stage
                e.Unison = 6; e.Detune = 14; e.Spread = 70; e.Dragon = 45; e.SubLevel = 30;
                var wide = new List<short>();
                for (int s = 0; s < 3; ++s) { e.Train = s * 6; e.SetLine(line, loop.Bpm, loop.Bars, null); wide.AddRange(e.Bounce()); }
                Wav.WriteStereo16(Path.ChangeExtension(outPath, ".unison.wav"), wide.ToArray());
                double Peak(List<short> a) => a.Count == 0 ? 0 : a.Max(v => Math.Abs((double)v)) / 32768;
                File.WriteAllText(Path.ChangeExtension(outPath, ".txt"), $"dry peak {Peak(all):0.000} ({all.Count} samples)\nunison peak {Peak(wide):0.000} ({wide.Count} samples)\n");
                return 0;
            }
            else if (args[i] == "--repaircars" && i + 2 < args.Length)
            {
                CarRepair.Run(args[i + 1], args[i + 2]);   // stage folder, assets/cars folder
                return 0;
            }
            else if (args[i] == "--drillcheck" && i + 1 < args.Length)
            {
                // drill lines: 8th-grid rhythm, how many notes carry a slide note, the MIDI's slide notes, and that
                // the 808 really ends up at the slide note's pitch (an octave slide must double the frequency)
                string path = args[++i];
                int dg = Array.FindIndex(Gen.Genres, x => x.Name == "Drill");
                var rows = new List<string>();
                int notes = 0, slides = 0, offGrid = 0, octave = 0, midiSlides = 0, bounce = 0;
                for (uint seed = 1; seed <= 200; ++seed)
                {
                    var l = Gen.Stock(new Key { Pc = 5, Minor = true }, 4, dg, 142);
                    var ln = Gen.Write(l, 40 + seed % 50, 50, 30, seed * 7919, dg);
                    for (int t = 0; t < ln.Ticks; ++t)
                    {
                        if (ln.Notes[t] == 0) continue;
                        ++notes; if (t % 6 != 0 && t % 8 != 0) ++offGrid; if (t % 8 == 0 && t % 12 != 0) ++bounce;
                        if (ln.Swoop[t] != 0) { ++slides; if (ln.Swoop[t] == 12) ++octave; }
                    }
                    var mid = Gen.Midi(ln, 142);
                    int on = 0; for (int k = 0; k + 2 < mid.Length; ++k) if (mid[k] == 0x90) ++on;
                    midiSlides += on - ln.Notes.Count(n => n > 0);
                }
                rows.Add($"drill lines 200, notes {notes}, with a slide note {slides} ({100.0 * slides / Math.Max(1, notes):0.0}%), octave {100.0 * octave / Math.Max(1, slides):0}%, off the 16th and 1/3-beat grids {offGrid}, on the 1/3-beat bounce {bounce}");
                rows.Add($"MIDI slide notes {midiSlides} (expected {slides})");
                // the sound: one long C1 with and without an octave slide note
                double Hz(bool swoop)
                {
                    var e = new Engine { Slide = 0, Tail = 100 };
                    var ln = new Line(Gen.TPB); ln.Notes[0] = 36; ln.Flags[0] = 2; ln.Holds[0] = 90; if (swoop) ln.Swoop[0] = 12;
                    e.SetLine(ln, 140, 1, null);
                    var b = e.Bounce(); int a0 = (int)(0.12 * Engine.SampleRate), a1 = (int)(0.22 * Engine.SampleRate), zc = 0;
                    for (int k = a0 + 1; k < a1; ++k) if ((b[2 * (k - 1)] < 0) != (b[2 * k] < 0)) ++zc;
                    return zc / 2.0 / (0.10);
                }
                double h0 = Hz(false), h1 = Hz(true);
                rows.Add($"808 pitch without slide note {h0:0.0} Hz, with an octave slide note {h1:0.0} Hz, ratio {h1 / Math.Max(1, h0):0.00}");
                // round 56: ROLLS, SLIDE and DENSITY on a kit-style line (Knobs.cs), as the plug-in's test
                var kl = Gen.Stock(new Key { Pc = 5, Minor = true }, 8, 0, 140);
                var kbase = Types808.Write(kl, 1, 77u, 0);
                (int n, int rolls, int slides) Count(Line l) { int n = 0, ro = 0, sl = 0, prev = -99; for (int t = 0; t < l.Ticks; ++t) if (l.Notes[t] != 0) { ++n; if (t - prev <= 4) ++ro; if ((l.Flags[t] & 1) != 0) ++sl; prev = t; } return (n, ro, sl); }
                Line At(double d, double ro, double sl, bool ok = true) { var l = kbase.Clone(); Knobs.Apply(l, kl, d, ro, sl, 5u, 1, 1, ok); return l; }
                var c0 = Count(kbase); var cDef = Count(At(40, 30, 0));
                var rolled = At(40, 100, 0); var unrolled = rolled.Clone(); Knobs.Apply(unrolled, kl, 40, 0, 0, 6u);
                int nLow = Count(At(0, 30, 0)).n, nHigh = Count(At(100, 30, 0)).n, rHi = Count(rolled).rolls, rGone = Count(unrolled).rolls, sHi = Count(At(40, 30, 100)).slides, sBaton = Count(At(40, 30, 100, false)).slides;
                bool knobsOk = cDef == c0 && nLow < c0.n && nHigh > c0.n && rHi > 0 && rGone == 0 && sHi > 0 && sBaton == 0;
                rows.Add($"knobs: default keeps the line {(cDef == c0 ? "yes" : "NO")}, density 0/40/100 = {nLow}/{c0.n}/{nHigh} stops, rolls 100 = {rHi} roll hits, rolls 0 leaves {rGone}, slide 100 = {sHi} slides, Baton Rouge {sBaton}{(knobsOk ? " ok" : " NO")}");
                bool pass = notes > 0 && offGrid == 0 && bounce > 0 && slides > notes * .2 && slides < notes * .75 && midiSlides == slides && Math.Abs(h1 / Math.Max(1, h0) - 2) < .12 && knobsOk;
                rows.Add(pass ? "PASS" : "FAIL");
                File.WriteAllLines(path, rows);
                return pass ? 0 : 1;
            }
            else if (args[i] == "--gencheck" && i + 1 < args.Length)
            {
                // write one line per genre, so every row of the new table can be checked without the window
                string path = args[++i];
                var rows = new List<string>();
                for (int g = 0; g < Gen.Genres.Length; ++g)
                {
                    var l = Gen.Stock(new Key { Pc = 5, Minor = true }, g % 2 == 0 ? 4 : 8, g, 140);
                    var ln = Gen.Write(l, 40, 20, 30, 1234, g);
                    rows.Add($"{g:00} {Gen.Genres[g].Name,-14} bars={l.Bars} notes={ln.Notes.Count(n => n > 0)} first={Gen.NoteName(ln.Notes.First(n => n > 0), l.Key)}");
                }
                File.WriteAllLines(path, rows);
                return 0;
            }
            else if (args[i] == "--carrender" && i + 1 < args.Length)
            {
                // render the trunk car alone: --carrender out.png [style] [rim inches] [width] [height]
                string path = args[++i];
                string style = i + 1 < args.Length && !args[i + 1].StartsWith("--") ? args[++i].ToUpperInvariant() : "BOX";
                int rim = i + 1 < args.Length && int.TryParse(args[i + 1], out int ri) ? (++i > 0 ? ri : 28) : 28;
                int w = i + 1 < args.Length && int.TryParse(args[i + 1], out int wi) ? (++i > 0 ? wi : 1068) : 1068;
                int h = i + 1 < args.Length && int.TryParse(args[i + 1], out int hi) ? (++i > 0 ? hi : 340) : 340;
                var sw = System.Diagnostics.Stopwatch.StartNew();
                var sc = new CarScene(style, rim, ColorTranslator.FromHtml("#c8102e"), ColorTranslator.FromHtml("#3a4652"), w, h);
                using var bmp = sc.Render();
                bmp.Save(path, System.Drawing.Imaging.ImageFormat.Png);
                File.WriteAllText(Path.ChangeExtension(path, ".txt"), $"{style} {rim}\" {w}x{h} in {sw.ElapsedMilliseconds} ms\n");
                return 0;
            }
            else if (args[i] == "--cutouts" && i + 1 < args.Length)
            {
                // every body cut from its studio, alpha only, 840 px wide for the web mock-up: --cutouts <dir>.
                // The page shows the car about 700 to 800 px wide, so 840 keeps it sharp and the set near 2 MB.
                string dir = args[++i]; Directory.CreateDirectory(dir);
                foreach (var body in Stage.Bodies.Append(Stage.Candy))
                {
                    using var cut = Stage.Bare(body);
                    int cw = 840, ch = Math.Max(1, (int)Math.Round(cut.Height * 840.0 / cut.Width));
                    using var small = new Bitmap(cw, ch, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
                    using (var g = Graphics.FromImage(small))
                    {
                        g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                        g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.HighQuality;
                        g.CompositingMode = System.Drawing.Drawing2D.CompositingMode.SourceCopy;
                        g.DrawImage(cut, 0, 0, cw, ch);
                    }
                    small.Save(Path.Combine(dir, Path.GetFileNameWithoutExtension(body.File) + ".png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                return 0;
            }
            else if (args[i] == "--streets" && i + 1 < args.Length)
            {
                // every theme's street alone (no car), to check the places by eye: --streets <dir> [first] [count]
                string dir = args[++i]; Directory.CreateDirectory(dir);
                int first = i + 1 < args.Length && int.TryParse(args[i + 1], out int fi) ? (++i > 0 ? fi : 0) : 0;
                int count = i + 1 < args.Length && int.TryParse(args[i + 1], out int ci) ? (++i > 0 ? ci : 8) : 8;
                for (int t = first; t < Math.Min(ThemeBank.All.Count, first + count); ++t)
                {
                    var th = ThemeBank.All[t];
                    var bmp = Streets.Render(th, 1000, 402, Scenes.Hash(th.Name + "|0") | 1u);
                    bmp.Save(Path.Combine(dir, $"{t:000}_{string.Concat(th.Name.Where(char.IsLetterOrDigit))}.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                return 0;
            }
            else if (args[i] == "--neural" && i + 2 < args.Length)
            {
                // NEURAL NOTE without the window: --neural <in.wav> <out.txt> writes every note it finds
                string inp = args[++i], outp = args[++i];
                var sw = System.Diagnostics.Stopwatch.StartNew();
                var audio = Wav.ReadMono(inp);
                var notes = Neural.Transcribe(audio, Engine.SampleRate, new Neural.Settings(), null, CancellationToken.None, out _, out _);
                var bass = Neural.LowestVoice(notes);
                var rows = new List<string> { $"{audio.Length / (double)Engine.SampleRate:0.00} s audio, {notes.Count} notes, {bass.Count} in the bass voice, {sw.ElapsedMilliseconds} ms" };
                rows.AddRange(notes.Select(n => $"{n.Start,7:0.000} {n.End,7:0.000} {n.Pitch,3} {Gen.NoteName(n.Pitch, new Key { Pc = 0 }),-4} {n.Amp:0.00}"));
                File.WriteAllLines(outp, rows);
                return 0;
            }
            else if (args[i] == "--themelist" && i + 1 < args.Length)
            {
                // every theme with its family and whether its exported street photograph is there
                File.WriteAllLines(args[++i], ThemeBank.All.Select(t => $"{t.Name}|{t.Family}|{(Backdrops.Describe(t) ?? "NO PHOTO")}"));
                return 0;
            }
            else if (args[i] == "--stageexportall" && i + 1 < args.Length)
            {
                // every theme's stage for the plug-in: t000.jpg... plus themes.csv (name, family, colours, car, place)
                string dir = args[++i]; Directory.CreateDirectory(dir);
                int w = i + 1 < args.Length && int.TryParse(args[i + 1], out int ww) ? (++i > 0 ? ww : 1280) : 1280;
                int h = i + 1 < args.Length && int.TryParse(args[i + 1], out int hh) ? (++i > 0 ? hh : 430) : 430;
                var rows = new List<string>();
                var enc = System.Drawing.Imaging.ImageCodecInfo.GetImageEncoders().First(c => c.FormatID == System.Drawing.Imaging.ImageFormat.Jpeg.Guid);
                var ep = new System.Drawing.Imaging.EncoderParameters(1); ep.Param[0] = new System.Drawing.Imaging.EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 82L);
                for (int t = 0; t < ThemeBank.All.Count; ++t)
                {
                    var th = ThemeBank.All[t];
                    using var o = StageExport.Compose(th, w, h);
                    o.Save(Path.Combine(dir, $"t{t:000}.jpg"), enc, ep);
                    var body = Stage.PickFor(th.Name, th.Accent);
                    string Hx(Color c) => $"#{c.R:x2}{c.G:x2}{c.B:x2}";
                    rows.Add(string.Join("|", th.Name, th.Family, Hx(th.Accent), Hx(th.Accent2), Hx(th.Bg), Hx(th.Text), body.Name, body.About, Backdrops.Describe(th) ?? Streets.For(th).Name));
                }
                File.WriteAllLines(Path.Combine(dir, "themes.txt"), rows);
                return 0;
            }
            else if (args[i] == "--pluginstage" && i + 1 < args.Length)
            {
                // the plug-in's stage parts: every theme's street (b000.jpg...), every car cut out unpainted (car0.png...)
                // with its window mask (win0.png...), themes.txt and bodies.txt
                string dir = args[++i]; Directory.CreateDirectory(dir);
                var enc = System.Drawing.Imaging.ImageCodecInfo.GetImageEncoders().First(c => c.FormatID == System.Drawing.Imaging.ImageFormat.Jpeg.Guid);
                var ep = new System.Drawing.Imaging.EncoderParameters(1); ep.Param[0] = new System.Drawing.Imaging.EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 80L);
                string Hx(Color c) => $"#{c.R:x2}{c.G:x2}{c.B:x2}";
                var rows = new List<string>();
                for (int t = 0; t < ThemeBank.All.Count; ++t)
                {
                    var th = ThemeBank.All[t];
                    using (var bg0 = Backdrops.For(th, 1119, 450) ?? Streets.Render(th, 1119, 450, Scenes.Hash($"{th.Name}|{Stage.ForTheme(th.Name, th.Accent)}") | 1u))
                    using (var bg = new Bitmap(bg0)) bg.Save(Path.Combine(dir, $"b{t:000}.jpg"), enc, ep);
                    int bi = Stage.ForTheme(th.Name, th.Accent); var body = Stage.Bodies[bi];
                    var (cast, amount) = Streets.Cast(th);
                    rows.Add(string.Join("|", th.Name, th.Family, Hx(th.Accent), Hx(th.Accent2), Hx(th.Bg), Hx(th.Text), body.Name, body.About,
                        Backdrops.Describe(th) ?? Streets.For(th).Name, Hx(cast), amount.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture), bi,
                        Backdrops.HasOwnWeather(th) && Backdrops.Weather(th) != "WET" ? "NONE" : Backdrops.Weather(th)));
                }
                File.WriteAllLines(Path.Combine(dir, "themes.txt"), rows);
                var brows = new List<string>();
                for (int b = 0; b < Stage.Bodies.Length; ++b)
                {
                    var body = Stage.Bodies[b];
                    var (car, win) = Stage.CarInput(body, 1176, 504);
                    car.Save(Path.Combine(dir, $"car{b}.png"), System.Drawing.Imaging.ImageFormat.Png);
                    using (var w8 = new Bitmap(win.Width / 2, win.Height / 2)) { using (var g = Graphics.FromImage(w8)) g.DrawImage(win, 0, 0, w8.Width, w8.Height); w8.Save(Path.Combine(dir, $"win{b}.png"), System.Drawing.Imaging.ImageFormat.Png); }
                    car.Dispose(); win.Dispose();
                    string F(float v) => v.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture);
                    brows.Add(string.Join("|", body.Name, body.About, F(body.Hue), F(body.Trunk.X), F(body.Trunk.Y), F(body.Trunk.Width), F(body.Trunk.Height), F(body.Door.X), F(body.Door.Y), Stage.IsTeal(body) ? 1 : 0));
                }
                File.WriteAllLines(Path.Combine(dir, "bodies.txt"), brows);
                return 0;
            }
            else if (args[i] == "--stageexport" && i + 1 < args.Length)
            {
                // the front stage without its controls (the theme's street with its car), for the plug-in's screen:
                // --stageexport out.jpg [theme name] [width] [height]
                string outp = args[++i];
                string tn = i + 1 < args.Length && !args[i + 1].StartsWith("--") ? args[++i] : ThemeBank.Default;
                int w = i + 1 < args.Length && int.TryParse(args[i + 1], out int ww) ? (++i > 0 ? ww : 1920) : 1920;
                int h = i + 1 < args.Length && int.TryParse(args[i + 1], out int hh) ? (++i > 0 ? hh : 640) : 640;
                var th = ThemeBank.All[Math.Max(0, ThemeBank.IndexOf(tn))];
                using var o = StageExport.Compose(th, w, h);
                o.Save(outp, System.Drawing.Imaging.ImageFormat.Jpeg);
                return 0;
            }
            else if (args[i] == "--mattes" && i + 1 < args.Length)
            {
                // every car cut out over a flat grey-blue card, to check the cut-outs by eye
                string dir = args[++i]; Directory.CreateDirectory(dir);
                foreach (var b in Stage.Bodies)
                {
                    using var cut = Stage.CarCut(b, ColorTranslator.FromHtml("#c8102e"), 0, 1176, 504, Color.White, 0);
                    using var card = new Bitmap(1176, 504);
                    using (var g = Graphics.FromImage(card)) { g.Clear(Color.FromArgb(70, 76, 96)); g.DrawImage(cut, 0, 0, 1176, 504); }
                    card.Save(Path.Combine(dir, b.Name.Replace(' ', '_').ToLowerInvariant() + ".png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                return 0;
            }
            else if (args[i] == "--scaletest" && i + 1 < args.Length)
            {
                // every genre exported and read back must sit in the scale; the detector listens to a rendered line
                string path = args[++i];
                var f = new MainForm("__test__.png");
                File.WriteAllText(path, f.ScaleSelfTest());
                return 0;
            }
            else if (args[i] == "--rolltest" && i + 1 < args.Length)
            {
                // exercise the piano roll's tools without showing the window
                string path = args[++i];
                var f = new MainForm("__test__.png");
                File.WriteAllText(path, f.RollSelfTest());
                return 0;
            }
            else if (args[i] == "--runtiming" && i + 1 < args.Length)
            {
                // show the real window and write how long each painted frame took (with KNOKKIN_TIMING=1)
                MainForm.RunTimingPath = args[++i];
                if (i + 1 < args.Length && args[i + 1] == "--seconds" && i + 2 < args.Length)
                    MainForm.RunTimingMs = (int)(double.Parse(args[i + 2], System.Globalization.CultureInfo.InvariantCulture) * 1000);
            }
            else if (args[i] == "--weathertime" && i + 1 < args.Length)
            {
                // how long the weather layer costs on its own, at the stage's sizes, without the rest of the face
                string path = args[++i];
                var rows = new List<string>();
                int snowIdx = Math.Max(0, ThemeBank.IndexOf("Christmas"));
                int rainIdx = Math.Max(0, ThemeBank.IndexOf("Subway"));
                foreach (var w in new[] { 746, 1119, 1500 })
                {
                    int h = Math.Max(60, (int)Math.Round(w * 300.0 / 746.0));
                    using var bmp = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
                    using var g = Graphics.FromImage(bmp);
                    foreach (var weather in new[] { "SNOW", "RAIN", "FOG", "CLEAR" })
                    {
                        var th = weather == "SNOW" ? ThemeBank.All[snowIdx] : ThemeBank.All[rainIdx];
                        for (int k = 0; k < 12; ++k) SceneLife.Draw(g, new RectangleF(0, 0, w, h), th, weather, .6, k * .05);
                        var sw = System.Diagnostics.Stopwatch.StartNew();
                        const int runs = 200;
                        for (int k = 0; k < runs; ++k) SceneLife.Draw(g, new RectangleF(0, 0, w, h), th, weather, .6, k * .016);
                        sw.Stop();
                        rows.Add($"{w}x{h} {weather,-5} {sw.Elapsed.TotalMilliseconds / runs:0.000} ms per frame");
                    }
                }
                File.WriteAllLines(path, rows);
                Console.WriteLine(string.Join(Environment.NewLine, rows));
                return 0;
            }
            else if (args[i] == "--help" || args[i] == "-h")
            {
                Console.WriteLine($"{Logo.Brand}: an 808 bass engine by EightFold Audio ({Logo.Mark}).\n  --screenshot <file.png>  draw about 120 frames, save the window as a PNG and exit\n  --theme <0..{ThemeBank.All.Count - 1}>         start on a theme\n  --view <dragon|themes|genres|keys|roll|rolldemo>  start on that page\n  --edit                   start in the piano roll\n  --frames <dir>           save the face at a few times (--at 0,0.5,1) and exit, to see the weather move\n  --at <t,t,t>             the times for --frames, in seconds (default 0,0.5,1)\n  --gencheck <file.txt>    write one generated line per genre and exit\n  --rolltest <file.txt>    run the piano roll's tools and write what they did");
                return 0;
            }
        }
        if (framesDir != null)
        {
            // a few frames of the same scene at different times, written as frame-0.00s.png and so on
            MainForm.FramesDir = Path.GetFullPath(framesDir);
            MainForm.FrameTimes = frameTimes;
            shot ??= Path.Combine(MainForm.FramesDir, "frame.png");
        }
        Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        var form = new MainForm(shot);
        if (edit) form.StartInEdit();
        Application.Run(form);
        return form.ExitCode;
    }
}
