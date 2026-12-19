namespace Subline;

/// <summary>
/// The playback engine. The core is the original's (decompiled formulas in MECHANICS.md): two sample voices with
/// glide, tail decay, release, the tanh drive with anti-aliasing and volume in dB. Added for OXBLOOD: an amp
/// envelope, a resonant filter with its own envelope and drive, FM, three legato modes, swing, note velocity,
/// the nine-effect rack and stereo output.
/// </summary>
public sealed class Engine
{
    public const int SampleRate = 44100;
    public Sound[] Sounds;
    readonly object gate = new();

    // the line page and the original's settings
    public volatile int Train;
    public double Slide, Tail = 100, Drive, Volume, LoopLevel = 0.5, Swing;
    public bool LoopAudioOn = true;
    // the sound page (seconds / 0..1)
    public double Attack = 0, Decay = 3, Sustain = 1, Release = 0.006, Fm = 0;
    public int FilterType;           // 0 off, 1 LP24, 2 LP12, 3 BP, 4 HP
    public double Cutoff = 1, Reso = 0, FDrive = 0, EnvAmt = 0, EnvDecay = 0.3;
    public int Legato;               // 0 slides only, 1 always glide, 2 glide scaled by the interval
    // Unison and the Dragon stage: not in the original (it has two sample voices and no stack); added from the
    // Bass Dragon pages the person supplied. The stack detunes and pans copies of the sample; the Dragon stage
    // adds a growling sub-octave and a hot fold. Our own numbers, marked in MECHANICS.md.
    public int Unison = 1;           // 1..8 copies per note
    public double Detune = 12, Spread = 55, UniLevel = 70, Dragon = 0, SubLevel = 0;
    public readonly FxRack Fx = new();
    public volatile bool Playing;
    /// <summary>How loud the output is right now (0..1, fast attack, ~150 ms fall): the trunk's subs follow it.</summary>
    public volatile float Meter;
    double meterEnv;

    public static readonly string[] FilterNames = { "OFF", "LP 24", "LP 12", "BP", "HP" };
    public static readonly string[] LegatoNames = { "SLIDES", "ALWAYS", "SCALED" };

    Line line; double bpm = 140; float[] loopAudio; int bars = 4;
    double pos;   // samples since the start of the loop
    struct Ev { public double At; public int Note, Hold, Swoop; public bool Slide, Chord, Glide; public float Vel, Pan, Fine; public double GlideSec; }   // Glide: a slide note starting here (round 63)
    Ev[] events = Array.Empty<Ev>(); int nextEv; double builtSwing = -1;
    public double PlayTick => line == null ? 0 : pos / SamplesPerTick % line.Ticks;
    double SamplesPerTick => SampleRate * 60.0 / bpm / 24;

    sealed class Voice
    {
        public bool On, Holding; public int Hold, Fade, Sound, Stage; public double Pos, Semi, Target, Glide, Tail = 1, Rel = 1, Level = 1, Env, Vel = 1, FmPhase, Pan;
        public readonly double[] UPos = new double[8];   // one read head per unison copy
    }
    readonly Voice v1 = new(), v2 = new();
    // chord voices: the piano roll can stack notes; the lowest note of a stack is the 808 line (v1/v2, with glide),
    // the others ring here, each on its own
    readonly Voice[] chordVoices = Enumerable.Range(0, 7).Select(_ => new Voice()).ToArray();
    readonly double smooth = 1 - Math.Exp(-1 / (0.01 * SampleRate));
    readonly int fadeLen = Math.Max(1, (int)(SampleRate * 0.001));
    double sVol = 1, sPre = 1, sMix, sPost = 1, sCut = 1; bool smoothed;
    double lastX, lastF;
    double s1, s2, s3, s4, fenv;
    double lastNote = 36, dragonPhase, subPhase, subAt = 1;

    public void SetLine(Line l, double newBpm, int newBars, float[] audio)
    {
        lock (gate) { line = l; bpm = newBpm > 0 ? newBpm : 140; bars = newBars; loopAudio = audio; builtSwing = -1; Fx.Bpm = bpm; }
    }

    public void Stop() { lock (gate) { Playing = false; pos = 0; nextEv = 0; v1.On = v2.On = false; foreach (var c in chordVoices) c.On = false; } }
    public void Start() => StartAt(0);

    /// <summary>Play from a grid tick (the piano roll's ruler sets it).</summary>
    public void StartAt(double tick)
    {
        lock (gate)
        {
            pos = Math.Max(0, tick) * SamplesPerTick; Playing = true; v1.On = v2.On = false;
            foreach (var c in chordVoices) c.On = false;
            nextEv = 0; while (nextEv < events.Length && events[nextEv].At < pos) nextEv++;
        }
    }

    /// <summary>Play one stop by itself (a preview when the sound changes or a note is drawn).</summary>
    public void Audition(int note) { lock (gate) Trigger(note, false, (int)(SampleRate * 0.8), 1); }

    /// <summary>The line as timed events: swing pushes the off-beat 16ths (tick 6 of each 8th) late by up to half a 16th.</summary>
    void BuildEvents()
    {
        var list = new List<Ev>(); double spt = SamplesPerTick;
        if (line?.Poly != null)
        {
            // the piano roll: every unmuted note at its own length; the lowest of a stack leads, the rest are chord voices
            double prevAt = -1;
            foreach (var n in line.Poly.Where(n => !n.Mute && n.Start >= 0 && n.Start < line.Ticks).OrderBy(n => n.Start).ThenBy(n => n.Pitch))
            {
                double at = n.Start * spt + (n.Start % 12 == 6 ? Swing / 100 * 3 * spt : 0);
                bool chord = Math.Abs(at - prevAt) < 0.5;
                list.Add(new Ev { At = at, Note = n.Pitch, Slide = n.Slide, Hold = Math.Max(1, (int)(n.Len * spt)), Vel = Math.Clamp(n.Vel, 1, 127) / 100f,
                    Pan = n.Pan / 100f, Fine = n.Fine, Chord = chord });
                // the slide note, FL Studio's way: from where it starts, the 808 glides to its pitch over its length
                if (!chord && n.Swoop != 0 && n.Pitch + n.Swoop is >= 0 and <= 127)
                    list.Add(new Ev { At = at + Math.Clamp(n.SwAt, 0, Math.Max(0, n.Len - 1)) * spt + 0.5, Note = n.Pitch + n.Swoop, Fine = n.Fine, Glide = true, GlideSec = Math.Max(1, n.SwLen) * spt / SampleRate });
                prevAt = at;
            }
        }
        else if (line != null)
            for (int t = 0; t < line.Ticks; ++t)
            {
                if (line.Notes[t] == 0) continue;
                double at = t * spt + (t % 12 == 6 ? Swing / 100 * 3 * spt : 0);
                int hold = (line.Flags[t] & 2) != 0 ? (int)(line.Holds[t] * spt) : int.MaxValue;
                list.Add(new Ev { At = at, Note = line.Notes[t], Slide = (line.Flags[t] & 1) != 0, Hold = hold, Vel = (line.Vel?[t] ?? 100) / 100f });
                int sw = line.Swoop[t];
                if (sw != 0 && line.Notes[t] + sw is >= 0 and <= 127)
                    list.Add(new Ev { At = at + line.SwAt[t] * spt + 0.5, Note = line.Notes[t] + sw, Glide = true, GlideSec = line.SlideLen(t) * spt / SampleRate });
            }
        list = list.OrderBy(x => x.At).ToList();   // stable: a chord's lead note stays first
        events = list.ToArray(); builtSwing = Swing;
        nextEv = 0; double p = line == null ? 0 : pos % (line.Ticks * spt);
        while (nextEv < events.Length && events[nextEv].At < p) nextEv++;
    }

    void TriggerChord(int note, int holdSamples, double vel, double pan, double fine)
    {
        int s = Math.Clamp(Train, 0, Sounds.Length - 1);
        var v = chordVoices.FirstOrDefault(c => !c.On) ?? chordVoices.OrderBy(c => c.Level).First();
        v.Sound = s; v.Semi = v.Target = note + fine / 100 - Sounds[s].Root; v.Pos = 0; v.Tail = 1; v.Rel = 1; v.Level = 1; v.Fade = 0;
        v.Env = Attack <= 0.0005 ? 1 : 0; v.Stage = Attack <= 0.0005 ? 1 : 0; v.Vel = vel; v.FmPhase = 0; v.Pan = pan;
        for (int u = 0; u < v.UPos.Length; ++u) v.UPos[u] = u * 11.0;
        v.On = true; v.Holding = true; v.Hold = holdSamples;
    }

    void Trigger(int note, bool slide, int holdSamples, double vel, double pan = 0, double fine = 0)
    {
        int s = Math.Clamp(Train, 0, Sounds.Length - 1);
        double semi = note + fine / 100 - Sounds[s].Root;
        lastNote = note;
        bool glide = (slide || Legato > 0) && v1.On && v1.Sound == s && v1.Level > 0.05;
        if (glide)
        {
            double tau = (Slide * 0.25 / 100 + 0.03) / 3;
            if (Legato == 2) tau *= 0.5 + Math.Abs(semi - v1.Target) / 12;
            v1.Target = semi; v1.Glide = 1 - Math.Exp(-1 / (tau * SampleRate));
            v1.Vel = vel;
        }
        else
        {
            if (v1.On) { Copy(v1, v2); v2.Holding = false; v2.Hold = 0; v2.Stage = 2; }
            v1.Sound = s; v1.Semi = v1.Target = semi; v1.Pos = 0; v1.Tail = 1; v1.Rel = 1; v1.Level = 1; v1.Fade = 0;
            v1.Env = Attack <= 0.0005 ? 1 : 0; v1.Stage = Attack <= 0.0005 ? 1 : 0; v1.Vel = vel; v1.FmPhase = 0;
            for (int u = 0; u < v1.UPos.Length; ++u) v1.UPos[u] = u * 11.0;
            fenv = 1; subAt = 1;
        }
        v1.On = true; v1.Holding = true; v1.Hold = holdSamples; v1.Pan = pan;
    }

    /// <summary>An FL Studio slide note: the sounding 808 glides toward this pitch, reaching it after `seconds`, and
    /// stays there until the note ends.</summary>
    void SlideTo(int note, double fine, double seconds)
    {
        if (!v1.On) return;
        var snd = Sounds[Math.Min(v1.Sound, Sounds.Length - 1)];
        v1.Target = note + fine / 100 - snd.Root;
        v1.Glide = 1 - Math.Exp(-1 / (Math.Max(0.004, seconds / 3) * SampleRate));
        lastNote = note;
    }

    static void Copy(Voice a, Voice b)
    {
        b.On = a.On; b.Holding = a.Holding; b.Hold = a.Hold; b.Fade = a.Fade; b.Pos = a.Pos; b.Semi = a.Semi; b.Target = a.Target; b.Glide = a.Glide;
        b.Tail = a.Tail; b.Rel = a.Rel; b.Level = a.Level; b.Sound = a.Sound; b.Env = a.Env; b.Stage = a.Stage; b.Vel = a.Vel; b.FmPhase = a.FmPhase; b.Pan = a.Pan;
        for (int u = 0; u < a.UPos.Length; ++u) b.UPos[u] = a.UPos[u];
    }

    /// <summary>One voice, now a stack: up to eight read heads at slightly different speeds, panned around the
    /// centre. Unison = 1 is the original's single-sample voice exactly.</summary>
    static double Limit(double x)
    {
        // a soft safety knee: untouched below 0.92, asymptotic to 1 above it, so a hot stack cannot hard-clip
        const double k = .92;
        if (x > k) return k + (1 - k) * Math.Tanh((x - k) / (1 - k));
        if (x < -k) return -k - (1 - k) * Math.Tanh((-x - k) / (1 - k));
        return x;
    }

    void Run(Voice v, double tailCoef, double relCoef, double atkStep, double decCoef, out double L, out double R)
    {
        L = R = 0;
        if (!v.On) return;
        var snd = Sounds[Math.Min(v.Sound, Sounds.Length - 1)]; var d = snd.Data;
        if (v.Holding) { if (--v.Hold < 1) { v.Holding = false; v.Stage = 2; } }
        if (!v.Holding) v.Rel -= v.Rel * relCoef;
        // amp envelope: attack ramp, then decay toward sustain
        if (v.Stage == 0) { v.Env += atkStep; if (v.Env >= 1) { v.Env = 1; v.Stage = 1; } }
        else if (v.Stage == 1) v.Env = Sustain + (v.Env - Sustain) * decCoef;
        if (v.Semi != v.Target) { v.Semi += (v.Target - v.Semi) * v.Glide; if (Math.Abs(v.Semi - v.Target) < 0.002) v.Semi = v.Target; }
        double rate = Math.Pow(2, v.Semi / 12);
        if (Fm > 0)
        {
            double hz = 440 * Math.Pow(2, (v.Semi + snd.Root - 69) / 12);
            v.FmPhase += 2 * Math.PI * hz / SampleRate;
            rate *= 1 + Fm * 0.6 * Math.Sin(v.FmPhase);
        }
        int n = Math.Clamp(Unison, 1, 8);
        double cents = Detune, spread = Spread / 100, norm = 1 / Math.Sqrt(n);
        for (int u = 0; u < n; ++u)
        {
            double off = n == 1 ? 0 : (u / (n - 1.0) - 0.5) * cents;
            double ru = Math.Max(0.01, rate * Math.Pow(2, off / 1200));
            double p = v.UPos[u]; int i = (int)p; double fr = p - i;
            if (i + 3 >= d.Length) { v.UPos[u] = d.Length - 4; continue; }
            double y0 = i > 0 ? d[i - 1] : d[i], y1 = d[i], y2 = d[i + 1], y3 = d[i + 2];
            double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            double s = ((c3 * fr + c2) * fr + c1) * fr + y1;
            double pan = n == 1 ? 0 : (u / (n - 1.0) - 0.5) * 2 * spread;
            L += s * Math.Cos((pan + 1) * Math.PI / 4) * norm;
            R += s * Math.Sin((pan + 1) * Math.PI / 4) * norm;
            v.UPos[u] += ru;
        }
        double fadeIn = Math.Min(1, (v.Fade + 1) / (double)fadeLen); v.Fade++;
        v.Level = v.Tail * v.Rel * v.Env;
        double gain = v.Level * fadeIn * v.Vel * (n == 1 ? 1 : .6 + .4 * UniLevel / 100);
        L *= gain; R *= gain;
        // the note's own pan (piano roll), on top of the unison spread
        if (v.Pan != 0) { L *= Math.Min(1, 1 - v.Pan); R *= Math.Min(1, 1 + v.Pan); }
        // the centre read head decides when a one-shot sample has run out
        v.Pos += Math.Max(0.01, rate);
        if ((int)v.Pos + 3 >= d.Length) v.On = false;
        v.Tail *= tailCoef;
        if ((!v.Holding && v.Rel < 1e-4) || v.Tail < 1e-5) v.On = false;
    }

    double Shape(double x)
    {
        // the original's drive: tanh with first-order antiderivative anti-aliasing, F(x) = log(cosh(x))
        double xd = x * sPre, ax = Math.Abs(xd);
        double F = ax + Math.Log(1 + Math.Exp(-2 * ax)) - 0.6931471805599453;
        double diff = xd - lastX, y = Math.Abs(diff) <= 0.001 ? Math.Tanh(0.5 * (xd + lastX)) : (F - lastF) / diff;
        lastX = xd; lastF = F;
        return (y * sPost - x) * sMix + x;
    }

    double Filter(double x)
    {
        if (FilterType == 0) return x;
        double hz = 30 * Math.Pow(2, sCut * 9.2 + EnvAmt * fenv * 5);
        double g = 1 - Math.Exp(-2 * Math.PI * Math.Min(hz, 18000) / SampleRate), k = Reso * 3.6;
        double inx = Math.Tanh(x * (1 + FDrive * 4) - k * s4);
        s1 += g * (inx - s1); s2 += g * (s1 - s2); s3 += g * (s2 - s3); s4 += g * (s3 - s4);
        double outv = FilterType switch { 1 => s4 * (1 + k * .35), 2 => s2, 3 => (s2 - s4) * 2, _ => x - s4 };
        return outv / (1 + FDrive * .6);
    }

    /// <summary>Fill interleaved stereo 16-bit samples.</summary>
    public void Render(short[] buf, int frames)
    {
        lock (gate)
        {
            double t = Tail / 100, tailCoef = 1, p8 = Math.Pow(t, 8);
            if (p8 < 1) tailCoef = Math.Exp(-1 / ((t * 3 * t / (1 - p8) + 0.06) * SampleRate));
            double d = Drive / 100, pre = d * 5 + 1, post = 0.4 / pre + 0.6, mix = Math.Min(1, d * 10), vol = Math.Pow(10, Volume / 20);
            double relCoef = 1 - Math.Exp(-1 / (Math.Max(0.006, Release) * SampleRate));
            double atkStep = 1 / (Math.Max(0.0005, Attack) * SampleRate), decCoef = Math.Exp(-1 / (Math.Max(0.005, Decay) * SampleRate));
            double fenvCoef = Math.Exp(-1 / (Math.Max(0.01, EnvDecay) * SampleRate));
            if (!smoothed) { sVol = vol; sPre = pre; sMix = mix; sPost = post; sCut = Cutoff; smoothed = true; }
            if (line != null && builtSwing != Swing) BuildEvents();
            double spt = SamplesPerTick, loopLenD = line == null ? 0 : line.Ticks * spt;
            int audioLen = (int)(bars * 4 * 60.0 / bpm * SampleRate);
            for (int f = 0; f < frames; ++f)
            {
                double loopS = 0;
                if (Playing && line != null && loopLenD > 0)
                {
                    double p = pos % loopLenD;
                    if (p < 1 && pos >= 1) nextEv = 0;   // wrapped
                    while (nextEv < events.Length && events[nextEv].At <= p)
                    {
                        var e = events[nextEv++];
                        if (e.Glide) SlideTo(e.Note, e.Fine, e.GlideSec);   // a slide note: the 808 glides there and stays
                        else if (e.Chord) TriggerChord(e.Note, e.Hold, e.Vel, e.Pan, e.Fine);
                        else Trigger(e.Note, e.Slide, e.Hold, e.Vel, e.Pan, e.Fine);
                    }
                    if (LoopAudioOn && loopAudio != null && audioLen > 0)
                    {
                        int li = (int)(pos % audioLen);
                        if (li < loopAudio.Length) loopS = loopAudio[li] * LoopLevel;
                    }
                    pos += 1;
                }
                Run(v1, tailCoef, relCoef, atkStep, decCoef, out double l1, out double r1);
                Run(v2, tailCoef, relCoef, atkStep, decCoef, out double l2, out double r2);
                foreach (var cv in chordVoices)
                {
                    if (!cv.On) continue;
                    Run(cv, tailCoef, relCoef, atkStep, decCoef, out double lc, out double rc);
                    l2 += lc * .8; r2 += rc * .8;
                }
                double mid = (l1 + l2 + r1 + r2) * .25, side = ((l1 + l2) - (r1 + r2)) * .5;
                fenv *= fenvCoef;
                sVol += (vol - sVol) * smooth; sPre += (pre - sPre) * smooth; sMix += (mix - sMix) * smooth; sPost += (post - sPost) * smooth; sCut += (Cutoff - sCut) * smooth;
                double y = Shape(Filter(mid)) * sVol;
                if (Dragon > 0 || SubLevel > 0)
                {
                    // the Dragon stage: a growling sub-octave under a hot fold, mixed in by intensity
                    double g = Math.Clamp(Dragon / 100, 0, 1), sg = Math.Clamp(SubLevel / 100, 0, 1);
                    dragonPhase += 2 * Math.PI * (18 + 44 * g) / SampleRate;
                    subPhase += 2 * Math.PI * (440 * Math.Pow(2, (lastNote - 69) / 12)) * .5 / SampleRate;
                    subAt += (1 - subAt) * .002;
                    double sub = Math.Sin(subPhase) * subAt * (g * .55 + sg * .45);
                    double hot = Math.Tanh((y + sub) * (1 + 2.4 * g) * (1 + .28 * g * Math.Sin(dragonPhase)));
                    y = y * (1 - .6 * g) + hot * (.6 * g) + sub * .5;
                }
                Fx.Process(y, out double L, out double R);
                L += side * sVol; R -= side * sVol;
                L += loopS; R += loopS;
                L = Limit(L); R = Limit(R);
                double pk = Math.Max(Math.Abs(L), Math.Abs(R));
                meterEnv = pk > meterEnv ? pk : meterEnv * 0.99985;
                buf[2 * f] = (short)Math.Clamp(L * 32000, -32767, 32767);
                buf[2 * f + 1] = (short)Math.Clamp(R * 32000, -32767, 32767);
            }
            Meter = (float)Math.Min(1, meterEnv * 1.25);
        }
    }

    /// <summary>Copy every setting (not the line or the sounds) to another engine.</summary>
    public void CopySettingsTo(Engine o)
    {
        o.Sounds = Sounds; o.Train = Train; o.Slide = Slide; o.Tail = Tail; o.Drive = Drive; o.Volume = Volume; o.Swing = Swing;
        o.Attack = Attack; o.Decay = Decay; o.Sustain = Sustain; o.Release = Release; o.Fm = Fm; o.FilterType = FilterType;
        o.Cutoff = Cutoff; o.Reso = Reso; o.FDrive = FDrive; o.EnvAmt = EnvAmt; o.EnvDecay = EnvDecay; o.Legato = Legato;
        o.Unison = Unison; o.Detune = Detune; o.Spread = Spread; o.UniLevel = UniLevel; o.Dragon = Dragon; o.SubLevel = SubLevel;
        for (int i = 0; i < Fx.Slots.Length; ++i) { o.Fx.Slots[i].On = Fx.Slots[i].On; o.Fx.Slots[i].Level = Fx.Slots[i].Level; Fx.Slots[i].P.CopyTo(o.Fx.Slots[i].P, 0); }
    }

    /// <summary>The line as audio, one loop long, with its effects (for AUDIO export and drag-out).</summary>
    public short[] Bounce()
    {
        var copy = new Engine(true);
        CopySettingsTo(copy); copy.LoopAudioOn = false;
        copy.SetLine(line, bpm, bars, null);
        copy.Start();
        int frames = (int)(line.Ticks * SamplesPerTick);
        var buf = new short[frames * 2];
        copy.Render(buf, frames);
        return buf;
    }

    public Engine() { Sounds = Sound.All(); }
    Engine(bool shareSounds) { Sounds = Array.Empty<Sound>(); }

    /// <summary>Add one of the person's own 808s to the end of the list (swapped whole, so playback never sees half a change).</summary>
    public int AddSound(Sound s) { lock (gate) { Sounds = Sounds.Append(s).ToArray(); return Sounds.Length - 1; } }
    public void RemoveSound(int i)
    {
        lock (gate)
        {
            if (i < 0 || i >= Sounds.Length || !Sounds[i].Mine) return;
            v1.On = v2.On = false;
            Sounds = Sounds.Where((_, k) => k != i).ToArray();
            if (Train >= Sounds.Length || Train == i) Train = 0; else if (Train > i) Train--;
        }
    }
}
