#pragma once
// NEURAL NOTE in the plug-in: the desktop's Neural.cs in C++. Spotify's Basic Pitch network (Apache-2.0, the model
// NeuralNote v1 runs) turns audio into notes. The network runs in ONNX Runtime, which is loaded at run time from
// next to the plug-in (Windows: onnxruntime.dll beside the .vst3 binary; Mac: Contents/Frameworks), so a missing
// library only turns Neural Note off and never stops the plug-in from loading.
#include <juce_core/juce_core.h>
#include <vector>
#include <atomic>
#include <cmath>
#include <algorithm>
#include "onnxruntime_c_api.h"
#include "BinaryData.h"

namespace knokk
{
struct NeuralSettings
{
    double noteSens = 50, splitSens = 70, minNoteMs = 127.7;
    int lowKey = 21, highKey = 108;
    double onsetThresh() const { return std::clamp (1 - noteSens / 100, .02, .98); }
    double frameThresh() const { return std::clamp (1 - splitSens / 100, .02, .98); }
};

struct NeuralNote { double start, end; int pitch; double amp; };

class Neural
{
public:
    static constexpr int Sr = 22050, Hop = 256, WinSamples = Sr * 2 - Hop, Fps = Sr / Hop, WinFrames = Fps * 2,
        OverlapFrames = 30, OverlapLen = OverlapFrames * Hop, HopSize = WinSamples - OverlapLen, Keys = 88, MidiOffset = 21;

    // never destroyed while the plug-in's DLL unloads: freeing ONNX Runtime there (inside Windows' loader lock) makes
    // the host hang on exit. shutdown() releases it when the last KNOKKIN closes, on the host's own thread.
    static Neural& get() { static Neural* n = new Neural(); return *n; }
    void shutdown()
    {
        const juce::ScopedLock sl (lock);
        if (api != nullptr)
        {
            if (session != nullptr) api->ReleaseSession (session);
            if (memInfo != nullptr) api->ReleaseMemoryInfo (memInfo);
           #if ! JUCE_MAC
            if (env != nullptr) api->ReleaseEnv (env);
           #endif
        }
        session = nullptr; memInfo = nullptr;
       #if ! JUCE_MAC
        env = nullptr; api = nullptr;
        lib.close();
       #endif
        // on a Mac the library stays loaded and its environment is kept for the next KNOKKIN: unloading ONNX
        // Runtime there leaves its own locks destroyed, and the host crashes when it quits
        tried = false; error = {};
    }
    bool available() { ensure(); return session != nullptr; }
    juce::String problem() { ensure(); return error; }

    /// Mono audio at any rate to 22 050 Hz: a windowed-sinc low-pass, then interpolation.
    static std::vector<float> resample (const std::vector<float>& x, double sr)
    {
        if (std::abs (sr - Sr) < 1) return x;
        double ratio = Sr / sr, cut = std::min (1.0, ratio) * .45;
        const int half = 24; std::vector<double> taps (2 * half + 1); double sum = 0;
        for (int i = -half; i <= half; ++i)
        {
            double s = i == 0 ? 2 * cut : std::sin (2 * juce::MathConstants<double>::pi * cut * i) / (juce::MathConstants<double>::pi * i);
            double w = .42 - .5 * std::cos (2 * juce::MathConstants<double>::pi * (i + half) / (2.0 * half)) + .08 * std::cos (4 * juce::MathConstants<double>::pi * (i + half) / (2.0 * half));
            taps[(size_t) (i + half)] = s * w; sum += taps[(size_t) (i + half)];
        }
        for (auto& t : taps) t /= sum;
        int n = (int) (x.size() * ratio); std::vector<float> y ((size_t) n);
        for (int j = 0; j < n; ++j)
        {
            double pos = j / ratio; int i0 = (int) pos; double fr = pos - i0, a = 0, b = 0;
            for (int k = -half; k <= half; ++k)
            {
                int ia = i0 + k, ib = i0 + 1 + k;
                if (ia >= 0 && ia < (int) x.size()) a += x[(size_t) ia] * taps[(size_t) (k + half)];
                if (ib >= 0 && ib < (int) x.size()) b += x[(size_t) ib] * taps[(size_t) (k + half)];
            }
            y[(size_t) j] = (float) (a + (b - a) * fr);
        }
        return y;
    }

    /// The network's note and onset likelihoods, [frames][88] each. Returns false when ONNX Runtime isn't there.
    bool posteriors (const std::vector<float>& a22, std::vector<float>& note, std::vector<float>& onset, int& frames, std::atomic<float>* progress, std::atomic<bool>* cancel)
    {
        if (! available()) return false;
        const int origLen = (int) a22.size();
        std::vector<float> padded ((size_t) (OverlapLen / 2 + origLen));
        std::copy (a22.begin(), a22.end(), padded.begin() + OverlapLen / 2);
        int windows = std::max (1, ((int) padded.size() + HopSize - 1) / HopSize);
        int keep = WinFrames - OverlapFrames, olap = OverlapFrames / 2;
        frames = std::clamp ((int) (origLen / (double) HopSize * keep), 1, windows * keep);
        note.assign ((size_t) frames * Keys, 0.f); onset.assign ((size_t) frames * Keys, 0.f);
        std::vector<float> win ((size_t) WinSamples);
        int64_t shape[3] = { 1, WinSamples, 1 };
        const char* inNames[1] = { inputName.toRawUTF8() };
        const char* outNames[2] = { noteName.toRawUTF8(), onsetName.toRawUTF8() };
        for (int w = 0; w < windows; ++w)
        {
            if (cancel != nullptr && cancel->load()) return false;
            std::fill (win.begin(), win.end(), 0.f);
            int start = w * HopSize;
            for (int i = 0; i < WinSamples && start + i < (int) padded.size(); ++i) win[(size_t) i] = padded[(size_t) (start + i)];
            OrtValue* in = nullptr; OrtValue* outs[2] = { nullptr, nullptr };
            if (! ok (api->CreateTensorWithDataAsOrtValue (memInfo, win.data(), win.size() * sizeof (float), shape, 3, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in))) return false;
            bool good = ok (api->Run (session, nullptr, inNames, &in, 1, outNames, 2, outs));
            if (good)
            {
                float* nd = nullptr; float* od = nullptr;
                api->GetTensorMutableData (outs[0], (void**) &nd); api->GetTensorMutableData (outs[1], (void**) &od);
                for (int f = olap; f < WinFrames - olap; ++f)
                {
                    int at = w * keep + (f - olap);
                    if (at >= frames) break;
                    for (int k = 0; k < Keys; ++k) { note[(size_t) at * Keys + k] = nd[f * Keys + k]; onset[(size_t) at * Keys + k] = od[f * Keys + k]; }
                }
            }
            api->ReleaseValue (in); if (outs[0]) api->ReleaseValue (outs[0]); if (outs[1]) api->ReleaseValue (outs[1]);
            if (! good) return false;
            if (progress != nullptr) progress->store ((w + 1) / (float) windows);
        }
        return true;
    }

    static double frameTime (int frame)
    {
        double original = frame * (double) Hop / Sr;
        int windowNumber = frame / WinFrames;
        double offset = (double) Hop / Sr * (WinFrames - WinSamples / (double) Hop) + 0.0018;
        return original - offset * windowNumber;
    }

    /// Basic Pitch's output_to_notes_polyphonic: inferred onsets, onset peaks, energy tolerance 11, the melodia trick.
    static std::vector<NeuralNote> toNotes (const std::vector<float>& frm, const std::vector<float>& ons, int n, const NeuralSettings& s)
    {
        const int K = Keys, tol = 11, maxIdx = Keys - 1;
        double onT = s.onsetThresh(), frT = s.frameThresh();
        int minLen = (int) std::round (s.minNoteMs / 1000 * Sr / Hop);
        int lo = std::clamp (s.lowKey - MidiOffset, 0, maxIdx), hi = std::clamp (s.highKey - MidiOffset, lo, maxIdx);
        std::vector<double> on ((size_t) n * K), fr ((size_t) n * K), diff ((size_t) n * K);
        auto I = [K] (int t, int k) { return (size_t) t * K + k; };
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k) { bool r = k >= lo && k <= hi; on[I (t, k)] = r ? ons[I (t, k)] : 0; fr[I (t, k)] = r ? frm[I (t, k)] : 0; }
        double maxOn = 0, maxDiff = 0;
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k)
        {
            maxOn = std::max (maxOn, on[I (t, k)]);
            if (t < 2) continue;
            double d = std::max (0.0, std::min (fr[I (t, k)] - fr[I (t - 1, k)], fr[I (t, k)] - fr[I (t - 2, k)]));
            diff[I (t, k)] = d; maxDiff = std::max (maxDiff, d);
        }
        if (maxDiff > 0) for (size_t i = 0; i < on.size(); ++i) on[i] = std::max (on[i], maxOn * diff[i] / maxDiff);
        std::vector<std::pair<int, int>> starts;
        for (int t = 1; t < n - 1; ++t) for (int k = 0; k < K; ++k)
            if (on[I (t, k)] > on[I (t - 1, k)] && on[I (t, k)] > on[I (t + 1, k)] && on[I (t, k)] >= onT) starts.push_back ({ t, k });
        std::reverse (starts.begin(), starts.end());
        auto rem = fr;
        std::vector<NeuralNote> notes;
        auto mean = [&] (int a, int b, int k) { double m = 0; for (int t = a; t < b; ++t) m += fr[I (t, k)]; return b > a ? m / (b - a) : 0.0; };
        auto add = [&] (int a, int b, int k) { notes.push_back ({ frameTime (a), frameTime (b), k + MidiOffset, mean (a, b, k) }); };
        auto clear3 = [&] (int t, int k) { rem[I (t, k)] = 0; if (k < maxIdx) rem[I (t, k + 1)] = 0; if (k > 0) rem[I (t, k - 1)] = 0; };
        for (auto [st, k] : starts)
        {
            if (st >= n - 1) continue;
            int i = st + 1, c = 0;
            while (i < n - 1 && c < tol) { c = rem[I (i, k)] < frT ? c + 1 : 0; ++i; }
            i -= c;
            if (i - st <= minLen) continue;
            for (int t = st; t < i; ++t) clear3 (t, k);
            add (st, i, k);
        }
        std::vector<std::pair<double, int>> cand;
        for (int t = 0; t < n; ++t) for (int k = 0; k < K; ++k) if (rem[I (t, k)] > frT) cand.push_back ({ rem[I (t, k)], t * K + k });
        std::sort (cand.begin(), cand.end(), [] (auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
        for (auto [v, idx] : cand)
        {
            int mid = idx / K, k = idx % K;
            if (rem[I (mid, k)] != v) continue;
            rem[I (mid, k)] = 0;
            int i = mid + 1, c = 0;
            while (i < n - 1 && c < tol) { c = rem[I (i, k)] < frT ? c + 1 : 0; clear3 (i, k); ++i; }
            int end = i - 1 - c;
            i = mid - 1; c = 0;
            while (i > 0 && c < tol) { c = rem[I (i, k)] < frT ? c + 1 : 0; clear3 (i, k); --i; }
            int start = std::max (0, i + 1 + c);
            if (end - start <= minLen) continue;
            add (start, end, k);
        }
        std::sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
        return notes;
    }

    /// Only the lowest sounding note at each moment: the bass line inside a transcription.
    static std::vector<NeuralNote> lowestVoice (const std::vector<NeuralNote>& all)
    {
        std::vector<NeuralNote> res;
        for (auto nt : all)
        {
            if (! res.empty() && nt.start < res.back().end - .03)
            {
                if (nt.pitch < res.back().pitch) { res.back().end = std::max (res.back().start + .03, nt.start); res.push_back (nt); }
                continue;
            }
            res.push_back (nt);
        }
        return res;
    }

private:
    const OrtApi* api = nullptr; OrtEnv* env = nullptr; OrtSession* session = nullptr; OrtMemoryInfo* memInfo = nullptr;
    juce::DynamicLibrary lib; bool tried = false; juce::String error, inputName, noteName, onsetName;
    juce::CriticalSection lock;

    bool ok (OrtStatus* st)
    {
        if (st == nullptr) return true;
        error = api->GetErrorMessage (st); api->ReleaseStatus (st); return false;
    }

    static juce::File libraryFile()
    {
        auto me = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #if JUCE_WINDOWS
        return me.getSiblingFile ("onnxruntime.dll");
       #elif JUCE_MAC
        return me.getParentDirectory().getSiblingFile ("Frameworks").getChildFile ("libonnxruntime.dylib");
       #else
        return me.getSiblingFile ("libonnxruntime.so");
       #endif
    }

    void ensure()
    {
        const juce::ScopedLock sl (lock);
        if (tried) return;
        tried = true;
        if (api == nullptr)
        {
            auto f = libraryFile();
            if (! f.existsAsFile() || ! lib.open (f.getFullPathName())) { error = "the neural engine (" + f.getFileName() + ") isn't next to the plug-in"; return; }
            using GetBase = const OrtApiBase* (ORT_API_CALL*) ();
            auto getBase = (GetBase) lib.getFunction ("OrtGetApiBase");
            if (getBase == nullptr || (api = getBase()->GetApi (ORT_API_VERSION)) == nullptr) { error = "the neural engine is the wrong version"; return; }
        }
        OrtSessionOptions* so = nullptr;
        if ((env == nullptr && ! ok (api->CreateEnv (ORT_LOGGING_LEVEL_WARNING, "knokkin", &env))) || ! ok (api->CreateSessionOptions (&so))) return;
        api->SetIntraOpNumThreads (so, 2);
        api->SetSessionGraphOptimizationLevel (so, ORT_ENABLE_ALL);
        bool made = ok (api->CreateSessionFromArray (env, BinaryData::basicpitch_onnx, (size_t) BinaryData::basicpitch_onnxSize, so, &session));
        api->ReleaseSessionOptions (so);
        if (! made) { session = nullptr; return; }
        ok (api->CreateCpuMemoryInfo (OrtArenaAllocator, OrtMemTypeDefault, &memInfo));
        OrtAllocator* alloc = nullptr; api->GetAllocatorWithDefaultOptions (&alloc);
        char* nm = nullptr;
        if (ok (api->SessionGetInputName (session, 0, alloc, &nm))) { inputName = nm; api->AllocatorFree (alloc, nm); }
        size_t nOut = 0; api->SessionGetOutputCount (session, &nOut);
        juce::StringArray outs;
        for (size_t i = 0; i < nOut; ++i) if (ok (api->SessionGetOutputName (session, i, alloc, &nm))) { outs.add (nm); api->AllocatorFree (alloc, nm); }
        // Basic Pitch's own names: note = :1, onset = :2, contour = :0
        noteName = outs.contains ("StatefulPartitionedCall:1") ? "StatefulPartitionedCall:1" : outs[1 % juce::jmax (1, outs.size())];
        onsetName = outs.contains ("StatefulPartitionedCall:2") ? "StatefulPartitionedCall:2" : outs[2 % juce::jmax (1, outs.size())];
    }
};
} // namespace knokk
