namespace Subline;

/// <summary>
/// The CAPTURE ear for 808s and bass: it turns the low end of a loop into notes. Its controls follow the
/// audio-to-MIDI plug-in NeuralNote: note sensitivity, split sensitivity, minimum note length, pitch bends (808
/// glides) and snapping to the key. NeuralNote uses a trained network (basic-pitch) for any instrument. This one
/// is our own signal-processing detector, tuned only for bass:
///  1. the loop is low-passed twice at LOW-PASS (280 Hz by default; an 808 lives below that) and decimated by 8;
///  2. every 64 samples a YIN pitch estimate (28-260 Hz) is taken over a 512-sample window, with its confidence;
///  3. a frame is voiced when it is loud enough (NOTE SENS) and its pitch is confident;
///  4. a note starts at silence-to-sound, at a fresh hit (an energy jump, SPLIT SENS) or at a pitch jump;
///     a pitch that glides there without a new hit becomes a slide into the next note (BENDS);
///  5. notes shorter than MIN NOTE are dropped; each note's pitch is the median of its frames, folded into
///     the 808 register; starts and ends snap to the 16th grid (6 of 96 ticks per bar).
/// </summary>
public static class BassDetect
{
    public sealed class Settings
    {
        public double NoteSens = 60;     // 0..100: higher hears quieter and less certain notes
        public double SplitSens = 50;    // 0..100: higher splits on smaller hits and smaller pitch moves
        public double MinNoteMs = 90;    // shorter notes are dropped
        public bool Bends = true;        // a glide between notes is kept as a slide
        public double LowPassHz = 280;   // what the ear keeps of the loop (the 808 and bass live below it)
    }

    public sealed class Result
    {
        public List<PNote> Notes = new();
        public int VoicedFrames, Frames;
        public double Confidence;        // mean pitch confidence of the voiced frames, 0..1
    }

    const int Dec = 8, Win = 512, Hop = 64;
    const double MinHz = 28, MaxHz = 260;

    public static Result Detect(float[] audio, int sr, double bpm, int bars, Settings s)
    {
        var res = new Result();
        if (audio == null || audio.Length < sr / 4 || bpm <= 0) return res;
        // 1. two 2-pole low-passes at 280 Hz, then keep every 8th sample
        double fs = sr / (double)Dec;
        var lowp = new float[audio.Length];
        double a1 = 0, b1 = 0, a2 = 0, b2 = 0, f = 2 * Math.Sin(Math.PI * Math.Clamp(s.LowPassHz, 80, 600) / sr), q = 1.2;
        for (int i = 0; i < audio.Length; ++i)
        {
            double hp = audio[i] - a1 - q * b1; b1 += f * hp; a1 += f * b1;
            double hp2 = a1 - a2 - q * b2; b2 += f * hp2; a2 += f * b2;
            lowp[i] = (float)a2;
        }
        int n = audio.Length / Dec;
        var x = new double[n];
        for (int i = 0; i < n; ++i) x[i] = lowp[i * Dec];

        // 2. frames: energy and YIN pitch
        int frames = Math.Max(0, (n - Win) / Hop);
        var midi = new double[frames]; var conf = new double[frames]; var rms = new double[frames];
        int tauMin = (int)(fs / MaxHz), tauMax = Math.Min(Win / 2, (int)(fs / MinHz));
        var d = new double[tauMax + 1];
        double maxRms = 1e-9;
        for (int fr = 0; fr < frames; ++fr)
        {
            int o = fr * Hop;
            double e = 0; for (int i = 0; i < Win; ++i) e += x[o + i] * x[o + i];
            rms[fr] = Math.Sqrt(e / Win); maxRms = Math.Max(maxRms, rms[fr]);
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                double sum = 0;
                for (int i = 0; i < Win - tauMax; ++i) { double dv = x[o + i] - x[o + i + tau]; sum += dv * dv; }
                d[tau] = sum;
            }
            // cumulative-mean-normalised difference; first dip under the threshold
            double run = 0, thr = .10 + .25 * Math.Clamp(s.NoteSens, 0, 100) / 100;
            int best = -1; double bestVal = 1;
            var cm = new double[tauMax + 1]; cm[0] = 1;
            for (int tau = 1; tau <= tauMax; ++tau) { run += d[tau]; cm[tau] = run > 0 ? d[tau] * tau / run : 1; }
            for (int tau = Math.Max(2, tauMin); tau < tauMax; ++tau)
                if (cm[tau] < thr) { while (tau + 1 < tauMax && cm[tau + 1] < cm[tau]) ++tau; best = tau; bestVal = cm[tau]; break; }
            if (best < 0)
                for (int tau = Math.Max(2, tauMin); tau < tauMax; ++tau) if (cm[tau] < bestVal) { bestVal = cm[tau]; best = tau; }
            double t2 = best;
            if (best > 1 && best < tauMax)
            {
                double l = cm[best - 1], c = cm[best], r = cm[best + 1], den = l - 2 * c + r;
                if (Math.Abs(den) > 1e-12) t2 = best + .5 * (l - r) / den;
            }
            double hz = best > 0 ? fs / t2 : 0;
            midi[fr] = hz > 0 ? 69 + 12 * Math.Log2(hz / 440) : 0;
            conf[fr] = Math.Clamp(1 - bestVal, 0, 1);
        }
        res.Frames = frames;

        // 3. voiced frames
        double sens = Math.Clamp(s.NoteSens, 0, 100) / 100;
        double gate = maxRms * (.22 - .19 * sens), confMin = .80 - .35 * sens;
        var voiced = new bool[frames];
        double confSum = 0;
        for (int fr = 0; fr < frames; ++fr)
        {
            voiced[fr] = rms[fr] > gate && conf[fr] > confMin && midi[fr] > 0;
            if (voiced[fr]) { res.VoicedFrames++; confSum += conf[fr]; }
        }
        res.Confidence = res.VoicedFrames > 0 ? confSum / res.VoicedFrames : 0;

        // 4. notes: start on sound, on a fresh hit, or on a pitch jump
        double split = Math.Clamp(s.SplitSens, 0, 100) / 100;
        double hitRatio = 1.9 - .7 * split;          // energy must jump by this much over the last 3 frames
        double jump = 1.3 - .7 * split;              // semitones away from the note's running pitch
        double secPerFrame = Hop / fs, ticksPerSec = bpm / 60 * Gen.BEAT;
        var raw = new List<(int a, int b, double pitch, bool slideIn, double vel)>();
        int start = -1; var pitches = new List<double>(); bool glide = false;
        void Close(int end, bool nextSlides)
        {
            if (start < 0 || pitches.Count == 0) { start = -1; return; }
            pitches.Sort();
            double med = pitches[pitches.Count / 2];
            double peak = 0; for (int k = start; k < end; ++k) peak = Math.Max(peak, rms[k]);
            raw.Add((start, end, med, glide, peak / maxRms));
            glide = nextSlides; start = -1; pitches.Clear();
        }
        // an 808 starts with a fast pitch drop (its "punch"): the first ~70 ms of a note never decide its pitch
        int settle = Math.Max(2, (int)Math.Ceiling(.07 / secPerFrame));
        for (int fr = 0; fr < frames; ++fr)
        {
            if (!voiced[fr]) { Close(fr, false); continue; }
            if (start < 0) { start = fr; continue; }
            double prev = Math.Max(1e-9, Math.Min(rms[Math.Max(0, fr - 3)], rms[Math.Max(0, fr - 1)]));
            bool hit = fr - start >= settle && rms[fr] / prev > hitRatio;
            bool moved = false;
            if (pitches.Count >= 2)
            {
                double run = pitches.OrderBy(v => v).ElementAt(pitches.Count / 2);
                moved = Math.Abs(midi[fr] - run) > jump && fr + 2 < frames && voiced[fr + 1] && voiced[fr + 2]
                        && Math.Abs(midi[fr + 1] - run) > jump && Math.Abs(midi[fr + 2] - run) > jump;
            }
            if (hit || moved)
            {
                Close(fr, moved && !hit && s.Bends);
                start = fr;
                continue;
            }
            if (fr - start >= settle) pitches.Add(midi[fr]);
        }
        Close(frames, false);

        // 5. length, register and grid
        int total = Math.Max(1, bars) * Gen.TPB;
        foreach (var (a, b, pitch, slideIn, vel) in raw)
        {
            double sec = (b - a) * secPerFrame;
            if (sec * 1000 < s.MinNoteMs) continue;
            // a frame turns voiced once its window is mostly filled by the note, so the window's start is the onset
            double t0 = a * Hop / fs, t1 = (b * Hop + Win / 2.0) / fs;
            int st = (int)Math.Round(t0 * ticksPerSec / 6) * 6, en = (int)Math.Round(t1 * ticksPerSec / 6) * 6;
            if (st >= total) continue;
            en = Math.Clamp(en, st + 6, total);
            int p = (int)Math.Round(pitch);
            while (p > Gen.HIGH) p -= 12;
            while (p < Gen.LOW) p += 12;
            var last = res.Notes.LastOrDefault();
            if (last != null && last.Start == st) { if (en - st > last.Len) { last.Len = en - st; last.Pitch = p; } continue; }
            if (last != null && last.End > st) last.Len = Math.Max(1, st - last.Start);
            // a slide needs a kept note right before it, at another pitch
            bool slide = slideIn && last != null && st - last.End <= 6 && last.Pitch != p;
            res.Notes.Add(new PNote { Start = st, Len = en - st, Pitch = p, Vel = (int)Math.Clamp(60 + 67 * vel, 1, 127), Slide = slide });
        }
        return res;
    }
}
