using Microsoft.ML.OnnxRuntime;
using Microsoft.ML.OnnxRuntime.Tensors;

namespace Subline;

/// <summary>
/// NEURAL NOTE: audio to MIDI with a trained network, the way NeuralNote v1 does it. NeuralNote (Damien Ronssin,
/// Apache-2.0) v1 ran Spotify's Basic Pitch; v2 runs MuScriptor, whose weights are licensed for non-commercial use
/// only and are hundreds of megabytes, so this plug-in ships Basic Pitch (Apache-2.0, 230 KB, assets/neural).
/// The steps follow basic_pitch/inference.py and note_creation.py:
///  1. the audio is made mono at 22 050 Hz and 3 840 zeros (half the overlap) go in front;
///  2. it is cut into windows of 43 844 samples every 36 164 samples (30 frames of 256 overlap), zero-padded;
///  3. the network gives, per window, 172 frames x 88 keys of note and onset likelihoods (plus pitch contours);
///  4. 15 frames are dropped at each end of every window and the rest joined, trimmed to the audio's length;
///  5. notes: onsets are also inferred from jumps in the note likelihood; every onset peak above the onset
///     threshold starts a note on its key, which lasts until the note likelihood stays under the frame
///     threshold for 11 frames; too-short notes are dropped; then the "melodia trick" turns the strongest
///     leftover energy into notes, walking forward and back from it;
///  6. frames become seconds with Basic Pitch's own window alignment.
/// NeuralNote's controls map onto the thresholds: NOTE SENS = 1 - onset threshold, SPLIT SENS = 1 - frame
/// threshold, MIN NOTE in milliseconds, plus a key range.
/// </summary>
public static class Neural
{
    public const int Sr = 22050, Hop = 256, WinSamples = Sr * 2 - Hop, Fps = Sr / Hop, WinFrames = Fps * 2,
        OverlapFrames = 30, OverlapLen = OverlapFrames * Hop, HopSize = WinSamples - OverlapLen, Keys = 88, MidiOffset = 21;
    const double MagicAlignment = 0.0018;

    public sealed class Settings
    {
        public double NoteSens = 50;      // 0..100 -> onset threshold 1 - x (Basic Pitch's default 0.5)
        public double SplitSens = 70;     // 0..100 -> frame threshold 1 - x (default 0.3)
        public double MinNoteMs = 127.7;  // Basic Pitch's default
        public int LowKey = 21, HighKey = 108;
        public double OnsetThresh => Math.Clamp(1 - NoteSens / 100, .02, .98);
        public double FrameThresh => Math.Clamp(1 - SplitSens / 100, .02, .98);
    }

    public sealed class Note { public double Start, End; public int Pitch; public double Amp; }

    static InferenceSession session;
    static readonly object gate = new();
    public static string ModelPath => Path.Combine(AppContext.BaseDirectory, "assets", "neural", "basic-pitch.onnx");
    public static bool Available => File.Exists(ModelPath);

    static InferenceSession Session()
    {
        lock (gate)
        {
            if (session != null) return session;
            var o = new SessionOptions { GraphOptimizationLevel = GraphOptimizationLevel.ORT_ENABLE_ALL };
            session = new InferenceSession(ModelPath, o);
            return session;
        }
    }

    /// <summary>Mono audio at any rate to 22 050 Hz: a windowed-sinc low-pass under the new Nyquist, then
    /// interpolation.</summary>
    public static float[] Resample(float[] x, int sr)
    {
        if (sr == Sr) return x;
        double ratio = Sr / (double)sr, cut = Math.Min(1, ratio) * .45;   // cycles per input sample
        const int half = 24;
        var taps = new double[half * 2 + 1]; double sum = 0;
        for (int i = -half; i <= half; ++i)
        {
            double s = i == 0 ? 2 * cut : Math.Sin(2 * Math.PI * cut * i) / (Math.PI * i);
            double w = .42 - .5 * Math.Cos(2 * Math.PI * (i + half) / (2 * half)) + .08 * Math.Cos(4 * Math.PI * (i + half) / (2 * half));
            taps[i + half] = s * w; sum += taps[i + half];
        }
        for (int i = 0; i < taps.Length; ++i) taps[i] /= sum;
        int n = (int)(x.Length * ratio);
        var y = new float[n];
        Parallel.For(0, n, j =>
        {
            double pos = j / ratio; int i0 = (int)pos; double fr = pos - i0;
            double a = 0, b = 0;
            for (int k = -half; k <= half; ++k)
            {
                int ia = i0 + k, ib = i0 + 1 + k;
                if (ia >= 0 && ia < x.Length) a += x[ia] * taps[k + half];
                if (ib >= 0 && ib < x.Length) b += x[ib] * taps[k + half];
            }
            y[j] = (float)(a + (b - a) * fr);
        });
        return y;
    }

    /// <summary>The network's note and onset likelihoods for the whole audio: [frames, 88] each.</summary>
    public static (float[,] note, float[,] onset) Posteriors(float[] audio22k, Action<double> progress, CancellationToken ct)
    {
        var sess = Session();
        string input = sess.InputMetadata.Keys.First();
        var outs = sess.OutputMetadata.Keys.ToList();
        // Basic Pitch's own names: note = :1, onset = :2, contour = :0
        string noteName = outs.Contains("StatefulPartitionedCall:1") ? "StatefulPartitionedCall:1" : outs[1 % outs.Count];
        string onsetName = outs.Contains("StatefulPartitionedCall:2") ? "StatefulPartitionedCall:2" : outs[2 % outs.Count];
        int origLen = audio22k.Length;
        var padded = new float[OverlapLen / 2 + origLen];
        Array.Copy(audio22k, 0, padded, OverlapLen / 2, origLen);
        int windows = Math.Max(1, (padded.Length + HopSize - 1) / HopSize);
        int keep = WinFrames - OverlapFrames, olap = OverlapFrames / 2;
        int nFrames = (int)(origLen / (double)HopSize * keep);
        nFrames = Math.Clamp(nFrames, 1, windows * keep);
        var note = new float[nFrames, Keys]; var onset = new float[nFrames, Keys];
        for (int w = 0; w < windows; ++w)
        {
            ct.ThrowIfCancellationRequested();
            var t = new DenseTensor<float>(new[] { 1, WinSamples, 1 });
            int start = w * HopSize;
            for (int i = 0; i < WinSamples && start + i < padded.Length; ++i) t[0, i, 0] = padded[start + i];
            using var res = sess.Run(new[] { NamedOnnxValue.CreateFromTensor(input, t) }, new[] { noteName, onsetName });
            var nt = res.First(r => r.Name == noteName).AsTensor<float>();
            var ot = res.First(r => r.Name == onsetName).AsTensor<float>();
            for (int f = olap; f < WinFrames - olap; ++f)
            {
                int at = w * keep + (f - olap);
                if (at >= nFrames) break;
                for (int k = 0; k < Keys; ++k) { note[at, k] = nt[0, f, k]; onset[at, k] = ot[0, f, k]; }
            }
            progress?.Invoke((w + 1) / (double)windows);
        }
        return (note, onset);
    }

    /// <summary>Basic Pitch's frame-to-seconds, with its window alignment.</summary>
    public static double FrameTime(int frame)
    {
        double original = frame * (double)Hop / Sr;
        int windowNumber = frame / WinFrames;
        double offset = (double)Hop / Sr * (WinFrames - WinSamples / (double)Hop) + MagicAlignment;
        return original - offset * windowNumber;
    }

    /// <summary>Posteriors to notes: Basic Pitch's output_to_notes_polyphonic with inferred onsets and the melodia
    /// trick (energy tolerance 11 frames).</summary>
    public static List<Note> ToNotes(float[,] frames, float[,] onsetsIn, Settings s)
    {
        int n = frames.GetLength(0); const int K = Keys, energyTol = 11, maxIdx = Keys - 1;
        double onsetThresh = s.OnsetThresh, frameThresh = s.FrameThresh;
        int minLen = (int)Math.Round(s.MinNoteMs / 1000 * Sr / Hop);
        int lo = Math.Clamp(s.LowKey - MidiOffset, 0, maxIdx), hi = Math.Clamp(s.HighKey - MidiOffset, lo, maxIdx);
        var on = new double[n, K]; var fr = new double[n, K];
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k)
            {
                bool inRange = k >= lo && k <= hi;
                on[t, k] = inRange ? onsetsIn[t, k] : 0; fr[t, k] = inRange ? frames[t, k] : 0;
            }
        // inferred onsets: the smaller of the 1- and 2-frame rises, scaled to the onsets' peak
        double maxOn = 0, maxDiff = 0; var diff = new double[n, K];
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k)
            {
                maxOn = Math.Max(maxOn, on[t, k]);
                if (t < 2) continue;
                double d1 = fr[t, k] - fr[t - 1, k], d2 = fr[t, k] - fr[t - 2, k];
                double d = Math.Max(0, Math.Min(d1, d2)); diff[t, k] = d; maxDiff = Math.Max(maxDiff, d);
            }
        if (maxDiff > 0) for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k) on[t, k] = Math.Max(on[t, k], maxOn * diff[t, k] / maxDiff);
        // onset peaks over time, latest first
        var starts = new List<(int t, int k)>();
        for (int t = 1; t < n - 1; ++t) for (int k = 0; k < K; ++k)
                if (on[t, k] > on[t - 1, k] && on[t, k] > on[t + 1, k] && on[t, k] >= onsetThresh) starts.Add((t, k));
        starts.Reverse();
        var rem = (double[,])fr.Clone();
        var notes = new List<Note>();
        double Mean(int a, int b, int k) { double m = 0; for (int t = a; t < b; ++t) m += fr[t, k]; return b > a ? m / (b - a) : 0; }
        void Add(int a, int b, int k) => notes.Add(new Note { Start = FrameTime(a), End = FrameTime(b), Pitch = k + MidiOffset, Amp = Mean(a, b, k) });
        foreach (var (st, k) in starts)
        {
            if (st >= n - 1) continue;
            int i = st + 1, c = 0;
            while (i < n - 1 && c < energyTol) { c = rem[i, k] < frameThresh ? c + 1 : 0; i++; }
            i -= c;
            if (i - st <= minLen) continue;
            for (int t = st; t < i; ++t) { rem[t, k] = 0; if (k < maxIdx) rem[t, k + 1] = 0; if (k > 0) rem[t, k - 1] = 0; }
            Add(st, i, k);
        }
        // the melodia trick: the strongest energy left becomes a note, walking out until it fades. Energy only
        // ever drops to zero, so walking a list sorted by strength finds each next maximum.
        var cand = new List<(double v, int idx)>();
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k) if (rem[t, k] > frameThresh) cand.Add((rem[t, k], t * K + k));
        cand.Sort((a, b) => a.v != b.v ? b.v.CompareTo(a.v) : a.idx.CompareTo(b.idx));
        foreach (var (v, idx) in cand)
        {
            int mid = idx / K, k = idx % K;
            if (rem[mid, k] != v) continue;   // already taken by another note
            rem[mid, k] = 0;
            int i = mid + 1, c = 0;
            while (i < n - 1 && c < energyTol)
            {
                c = rem[i, k] < frameThresh ? c + 1 : 0;
                rem[i, k] = 0; if (k < maxIdx) rem[i, k + 1] = 0; if (k > 0) rem[i, k - 1] = 0;
                i++;
            }
            int end = i - 1 - c;
            i = mid - 1; c = 0;
            while (i > 0 && c < energyTol)
            {
                c = rem[i, k] < frameThresh ? c + 1 : 0;
                rem[i, k] = 0; if (k < maxIdx) rem[i, k + 1] = 0; if (k > 0) rem[i, k - 1] = 0;
                i--;
            }
            int start = Math.Max(0, i + 1 + c);
            if (end - start <= minLen) continue;
            Add(start, end, k);
        }
        return notes.OrderBy(x => x.Start).ThenBy(x => x.Pitch).ToList();
    }

    /// <summary>The whole thing: audio at the engine's rate in, notes in seconds out.</summary>
    public static List<Note> Transcribe(float[] audio, int sr, Settings s, Action<double> progress, CancellationToken ct, out float[,] note, out float[,] onset)
    {
        var a = Resample(audio, sr);
        (note, onset) = Posteriors(a, progress, ct);
        return ToNotes(note, onset, s);
    }

    /// <summary>The bass line inside a transcription: at any moment only the lowest sounding note.</summary>
    public static List<Note> LowestVoice(List<Note> all)
    {
        var res = new List<Note>();
        foreach (var nt in all.OrderBy(x => x.Start).ThenBy(x => x.Pitch))
        {
            var last = res.Count > 0 ? res[^1] : null;
            if (last != null && nt.Start < last.End - .03)
            {
                if (nt.Pitch < last.Pitch) { last.End = Math.Max(last.Start + .03, nt.Start); res.Add(new Note { Start = nt.Start, End = nt.End, Pitch = nt.Pitch, Amp = nt.Amp }); }
                continue;   // a higher note over the bass is left out
            }
            res.Add(new Note { Start = nt.Start, End = nt.End, Pitch = nt.Pitch, Amp = nt.Amp });
        }
        return res;
    }

    /// <summary>Seconds to the plug-in's grid (24 ticks a beat).</summary>
    public static List<PNote> ToTicks(IEnumerable<Note> notes, double bpm, int snap = 1)
    {
        double tps = bpm / 60.0 * Gen.BEAT;
        int Q(double sec) => (int)Math.Round(sec * tps / snap) * snap;
        return notes.Select(x => new PNote { Start = Math.Max(0, Q(x.Start)), Len = Math.Max(1, Q(x.End) - Math.Max(0, Q(x.Start))), Pitch = x.Pitch, Vel = Math.Clamp((int)Math.Round(x.Amp * 127), 1, 127) })
            .Where(p => p.Len > 0).OrderBy(p => p.Start).ToList();
    }
}
