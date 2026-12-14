namespace Subline;

/// <summary>One effect slot: on/off and up to three 0..1 settings.</summary>
public sealed class FxSlot
{
    public string Id, Name; public bool On; public string[] ParamNames; public double[] P;
    /// <summary>The effect's LEVEL (round 52, as the plug-in): how much of it you hear, 0..1.5 (1 = as set).</summary>
    public double Level = 1;
    public FxSlot(string id, string name, bool on, string[] names, double[] p) { Id = id; Name = name; On = on; ParamNames = names; P = p; }
}

/// <summary>
/// The nine-effect rack, in signal order: Mangle, Destroy, Bitcrush, Phase, Chorus, Flange, Echo, Space, Verb.
/// Our own designs (simple waveshapers, a 4-stage phaser, modulated delays, a tempo echo, a Haas widener and a
/// small Schroeder/Freeverb-style reverb). Mono in, stereo out.
/// </summary>
public sealed class FxRack
{
    const int SR = Engine.SampleRate;
    public readonly FxSlot[] Slots =
    {
        new("mangle",  "MANGLE",   false, new[] { "AMOUNT", "OUTPUT" },          new[] { .35, .7 }),
        new("destroy", "DESTROY",  false, new[] { "FOLD", "MIX" },               new[] { .3, .5 }),
        new("crush",   "BITCRUSH", false, new[] { "BITS", "RATE", "MIX" },       new[] { .4, .3, .6 }),
        new("phase",   "PHASE",    false, new[] { "RATE", "DEPTH", "MIX" },      new[] { .25, .6, .5 }),
        new("chorus",  "CHORUS",   false, new[] { "RATE", "MIX" },               new[] { .3, .4 }),
        new("flange",  "FLANGE",   false, new[] { "RATE", "FDBK", "MIX" },       new[] { .2, .5, .4 }),
        new("echo",    "ECHO",     false, new[] { "TIME", "FDBK", "MIX" },       new[] { .5, .35, .25 }),
        new("space",   "SPACE",    false, new[] { "WIDTH", "MIX" },              new[] { .5, .5 }),
        new("verb",    "VERB",     false, new[] { "SIZE", "COLOR", "MIX" },      new[] { .5, .5, .2 }),
    };
    public double Bpm = 140;

    // state
    double crushHold, crushCount;
    readonly double[] ap = new double[4]; double phLfo, phFb;
    readonly float[] modBuf = new float[4096]; int modPos; double chLfo, flLfo; double flFb;
    readonly float[] echoL = new float[SR * 2], echoR = new float[SR * 2]; int echoPos;
    readonly float[] haas = new float[2048]; int haasPos;
    readonly Comb[] combsL, combsR; readonly AllPass[] apL, apR;

    sealed class Comb { readonly float[] b; int i; double store; public Comb(int n) { b = new float[n]; } public double Run(double x, double fb, double damp) { double o = b[i]; store = o * (1 - damp) + store * damp; b[i] = (float)(x + store * fb); if (++i >= b.Length) i = 0; return o; } }
    sealed class AllPass { readonly float[] b; int i; public AllPass(int n) { b = new float[n]; } public double Run(double x) { double o = b[i]; b[i] = (float)(x + o * .5); if (++i >= b.Length) i = 0; return o - x; } }

    public FxRack()
    {
        int[] c = { 1116, 1188, 1277, 1356, 1422, 1491 };
        combsL = c.Select(n => new Comb(n)).ToArray(); combsR = c.Select(n => new Comb(n + 23)).ToArray();
        apL = new[] { new AllPass(556), new AllPass(441) }; apR = new[] { new AllPass(579), new AllPass(464) };
    }

    public FxSlot this[string id] => Slots.First(s => s.Id == id);
    public bool Any => Slots.Any(s => s.On);

    static double Mix(double dry, double wet, double m) => dry + (wet - dry) * m;

    float ModRead(double delaySamples)
    {
        double rp = modPos - delaySamples; while (rp < 0) rp += modBuf.Length;
        int i = (int)rp; double f = rp - i; float a = modBuf[i % modBuf.Length], b = modBuf[(i + 1) % modBuf.Length];
        return (float)(a + (b - a) * f);
    }

    public void Process(double x, out double L, out double R)
    {
        FxSlot s; double d1 = x;
        if ((s = Slots[0]).On) { double k = 1 + s.P[0] * 12; x = (Math.Tanh(k * x + .3 * s.P[0]) - Math.Tanh(.3 * s.P[0])) / Math.Tanh(k) * (0.4 + s.P[1]); x = Mix(d1, x, s.Level); }
        d1 = x;
        if ((s = Slots[1]).On)
        {
            double g = 1 + s.P[0] * 6, y = x * g;
            for (int i = 0; i < 4 && Math.Abs(y) > 1; ++i) y = y > 1 ? 2 - y : -2 - y;   // fold back inside ±1
            x = Mix(x, Math.Clamp(y, -1, 1) * .8, s.P[1]); x = Mix(d1, x, s.Level);
        }
        d1 = x;
        if ((s = Slots[2]).On)
        {
            int hold = 1 + (int)(s.P[1] * 24);
            if (++crushCount >= hold) { crushCount = 0; double levels = Math.Pow(2, 16 - s.P[0] * 13); crushHold = Math.Round(x * levels) / levels; }
            x = Mix(x, crushHold, s.P[2]); x = Mix(d1, x, s.Level);
        }
        d1 = x;
        if ((s = Slots[3]).On)
        {
            phLfo += 2 * Math.PI * (0.05 + s.P[0] * 3) / SR;
            double f = 200 + (1 - Math.Cos(phLfo)) * .5 * (400 + s.P[1] * 3000);
            double a = (1 - Math.Tan(Math.PI * f / SR)) / (1 + Math.Tan(Math.PI * f / SR)), y = x + phFb * .5;
            for (int i = 0; i < 4; ++i) { double o = a * y + ap[i]; ap[i] = y - a * o; y = o; }
            phFb = y;
            x = Mix(x, (x + y) * .5, s.P[2] * 2 > 1 ? 1 : s.P[2] * 2); x = Mix(d1, x, s.Level);
        }
        modBuf[modPos] = (float)x;
        L = R = x;
        double dL = L, dR = R;
        if ((s = Slots[4]).On)
        {
            chLfo += 2 * Math.PI * (0.1 + s.P[0] * 2) / SR;
            double dl = SR * (0.012 + 0.004 * Math.Sin(chLfo)), dr = SR * (0.014 + 0.004 * Math.Cos(chLfo));
            L = Mix(L, ModRead(dl), s.P[1] * .6); R = Mix(R, ModRead(dr), s.P[1] * .6);
            L = Mix(dL, L, s.Level); R = Mix(dR, R, s.Level);
        }
        dL = L; dR = R;
        if ((s = Slots[5]).On)
        {
            flLfo += 2 * Math.PI * (0.05 + s.P[0] * 1.5) / SR;
            double d = SR * (0.001 + 0.003 * (1 + Math.Sin(flLfo)) * .5);
            double y = ModRead(d) + flFb * s.P[1] * .85; flFb = y;
            L = Mix(L, (L + y) * .6, s.P[2]); R = Mix(R, (R + y) * .6, s.P[2]);
            L = Mix(dL, L, s.Level); R = Mix(dR, R, s.Level);
        }
        dL = L; dR = R;
        if (++modPos >= modBuf.Length) modPos = 0;
        if ((s = Slots[6]).On)
        {
            double[] notes = { .125, .1875, .25, .375, .5, .75, 1 };   // fraction of a bar: 1/8, dotted 1/8, 1/4, dotted 1/4, 1/2...
            double beats = notes[Math.Clamp((int)(s.P[0] * (notes.Length - 1) + .5), 0, notes.Length - 1)] * 4;
            int dly = Math.Clamp((int)(beats * 60 / Bpm * SR), 1, echoL.Length - 1);
            int rp = (echoPos - dly + echoL.Length) % echoL.Length;
            double el = echoL[rp], er = echoR[rp];
            echoL[echoPos] = (float)(L + er * s.P[1] * .9); echoR[echoPos] = (float)(R + el * s.P[1] * .9);   // ping-pong
            if (++echoPos >= echoL.Length) echoPos = 0;
            L += el * s.P[2]; R += er * s.P[2];
            L = Mix(dL, L, s.Level); R = Mix(dR, R, s.Level);
        }
        dL = L; dR = R;
        if ((s = Slots[7]).On)
        {
            haas[haasPos] = (float)R;
            int d = 1 + (int)(s.P[0] * 900);
            double delayed = haas[(haasPos - d + haas.Length) % haas.Length];
            if (++haasPos >= haas.Length) haasPos = 0;
            double mid = (L + R) * .5, side = (L - R) * .5 + (L - delayed) * .5 * s.P[1];
            L = mid + side * (1 + s.P[0]); R = mid - side * (1 + s.P[0]);
            L = Mix(dL, L, s.Level); R = Mix(dR, R, s.Level);
        }
        dL = L; dR = R;
        if ((s = Slots[8]).On)
        {
            double fb = .7 + s.P[0] * .28, damp = .1 + (1 - s.P[1]) * .6, inp = (L + R) * .015;
            double wl = 0, wr = 0;
            foreach (var c in combsL) wl += c.Run(inp, fb, damp);
            foreach (var c in combsR) wr += c.Run(inp, fb, damp);
            foreach (var a in apL) wl = a.Run(wl);
            foreach (var a in apR) wr = a.Run(wr);
            L = Mix(L, L * .8 + wl * 3, s.P[2]); R = Mix(R, R * .8 + wr * 3, s.P[2]);
            L = Mix(dL, L, s.Level); R = Mix(dR, R, s.Level);
        }
    }
}
