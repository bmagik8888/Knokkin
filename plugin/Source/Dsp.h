#pragma once
// The KNOKK BANK and the 808 voice, carried over from the desktop app (Sounds.cs and Engine.cs).
// Sounds are rendered once at 44.1 kHz and played back at any host rate with cubic interpolation.
#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <functional>
#include <algorithm>
#include <random>
#include <thread>

namespace knokk
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kBankRate = 44100;
constexpr int kUserSound = 100000;   // an engine sound at or above this is one of YOUR SOUNDS

/// A sound's samples, shared between copies of the sound list (round 63: picking one of YOUR SOUNDS used to copy every
/// loaded sound's audio on the screen's thread). Written only while a new sound is being made.
class Samples
{
public:
    Samples() : p (std::make_shared<std::vector<float>>()) {}
    Samples (std::vector<float> v) : p (std::make_shared<std::vector<float>> (std::move (v))) {}
    Samples& operator= (std::vector<float>&& v) { p = std::make_shared<std::vector<float>> (std::move (v)); return *this; }
    size_t size() const { return p->size(); }
    bool empty() const { return p->empty(); }
    const float& operator[] (size_t i) const { return (*p)[i]; }
    float& operator[] (size_t i) { return (*p)[i]; }
    const float* data() const { return p->data(); }
    std::vector<float>::const_iterator begin() const { return p->cbegin(); }
    std::vector<float>::const_iterator end() const { return p->cend(); }
    operator const std::vector<float>&() const { return *p; }
private:
    std::shared_ptr<std::vector<float>> p;
};

struct Sound { std::string name, category; Samples data; double root = 24; double play = 0; std::string path; };   // path: a linked sound read when it is first chosen (round 58)   // play: semitones the line is moved up for this section

inline double frac (double x) { return x - std::floor (x); }
inline double Saw (double p) { return 2 * p - 1; }
inline double Sq (double p, double w = .5) { return p < w ? 1 : -1; }
inline double Tri (double p) { return 1 - 4 * std::abs (p - .5); }
inline double Sin (double p) { return std::sin (2 * kPi * p); }

/// An 808: sine body with a pitch drop, optional second harmonic, saturation ("grit") and a click.
inline Sound make808 (std::string name, double drop, double dropMs, double decay, double grit, double click, double sub2, double detune)
{
    const int sr = kBankRate, n = (int) (sr * std::min (3.0, decay * 1.6 + 0.3));
    Sound s { std::move (name), "808", std::vector<float> ((size_t) n), 24 + detune / 100 };
    double f0 = 32.703 * std::pow (2, detune / 1200), phase = 0;
    for (int i = 0; i < n; ++i)
    {
        double t = i / (double) sr;
        double ratio = 1 + (drop - 1) * std::exp (-t / (dropMs / 1000));
        phase += 2 * kPi * f0 * ratio / sr;
        double env = std::exp (-t / decay) * std::min (1.0, t / 0.0015);
        double v = (std::sin (phase) + sub2 * std::sin (2 * phase + 0.3)) * env;
        if (grit > 0) v = std::tanh (v * (1 + grit * 6)) / std::tanh (1 + grit * 6) * (0.75 + 0.25 * env);
        v += click * std::exp (-t / 0.004) * std::sin (2 * kPi * 1800 * t);
        s.data[(size_t) i] = (float) (v * 0.82 * std::min (1.0, (n - i) / (sr * 0.05)));
    }
    return s;
}

using Osc = std::function<double (double, double)>;

/// A bass patch at C2: an oscillator recipe, an amplitude shape and a 2-pole low-pass that can sweep.
inline Sound bass (std::string name, double seconds, Osc osc, double attack, double decay, double sustain, double cut, double cutEnv, double cutDecay, double reso, double drive = 0)
{
    const int sr = kBankRate, n = (int) (sr * seconds);
    const double f0 = 65.406;
    std::vector<double> raw ((size_t) n);
    double ph = 0, lp = 0, bp = 0, peak = 1e-9;
    for (int i = 0; i < n; ++i)
    {
        double t = i / (double) sr;
        ph += f0 / sr; if (ph >= 1) ph -= 1;
        double x = osc (ph, t);
        double fc = std::min (16000.0, cut + cutEnv * std::exp (-t / cutDecay));
        double f = 2 * std::sin (kPi * fc / sr), q = 1 - reso * 0.9;
        double hp = x - lp - q * bp; bp += f * hp; lp += f * bp;
        double y = lp;
        if (drive > 0) y = std::tanh (y * (1 + drive * 4));
        double amp = t < attack ? t / attack : sustain + (1 - sustain) * std::exp (-(t - attack) / decay);
        y *= amp * std::min (1.0, (n - i) / (sr * 0.03));
        raw[(size_t) i] = y; peak = std::max (peak, std::abs (y));
    }
    Sound s { std::move (name), "BASS", std::vector<float> ((size_t) n), 36 };
    for (int i = 0; i < n; ++i) s.data[(size_t) i] = (float) (raw[(size_t) i] / peak * 0.8);
    return s;
}

/// A plucked string (Karplus-Strong) for the finger basses.
inline Sound pluck (std::string name, double damp, double bright)
{
    const int sr = kBankRate, n = sr * 3, period = (int) std::round (sr / 65.406);
    std::mt19937 rng (7); std::uniform_real_distribution<double> u (-1, 1);
    std::vector<double> buf ((size_t) period);
    for (int i = 0; i < period; ++i) buf[(size_t) i] = u (rng) * bright + std::sin (2 * kPi * i / period) * (1 - bright);
    std::vector<double> raw ((size_t) n); int k = 0; double peak = 1e-9;
    for (int i = 0; i < n; ++i)
    {
        int nx = (k + 1) % period;
        double v = buf[(size_t) k]; buf[(size_t) k] = damp * 0.5 * (buf[(size_t) k] + buf[(size_t) nx]); k = nx;
        raw[(size_t) i] = v; peak = std::max (peak, std::abs (v));
    }
    Sound s { std::move (name), "BASS", std::vector<float> ((size_t) n), 36 };
    for (int i = 0; i < n; ++i) s.data[(size_t) i] = (float) (raw[(size_t) i] / peak * 0.8 * std::min (1.0, (n - i) / (sr * 0.05)));
    return s;
}

/// A donk: a short hollow knock at C2 with a fast pitch drop and a ringing band-pass.
inline Sound donk (std::string name, double drop, double dropMs, double decay, double ring, double knock)
{
    const int sr = kBankRate, n = (int) (sr * (decay * 5 + .15));
    std::vector<double> raw ((size_t) n); double ph = 0, peak = 1e-9, lp = 0, bp = 0;
    const double f0 = 65.406;
    for (int i = 0; i < n; ++i)
    {
        double t = i / (double) sr;
        double f = f0 * (1 + (drop - 1) * std::exp (-t / (dropMs / 1000)));
        ph += f / sr; if (ph >= 1) ph -= 1;
        double x = std::sin (2 * kPi * ph) + .35 * (ph < .5 ? 1 : -1);
        double fc = std::min (8000.0, f * (3 + ring * 2)), g = 2 * std::sin (kPi * fc / sr), q = .12;
        double hp = x - lp - q * bp; bp += g * hp; lp += g * bp;
        double y = (1 - ring) * x + ring * bp * 1.6;
        y += knock * std::exp (-t / .003) * std::sin (2 * kPi * 2400 * t);
        y *= std::exp (-t / decay) * std::min (1.0, t / .001);
        raw[(size_t) i] = std::tanh (y * 1.4); peak = std::max (peak, std::abs (raw[(size_t) i]));
    }
    Sound s { std::move (name), "DONK", std::vector<float> ((size_t) n), 36 };
    for (int i = 0; i < n; ++i) s.data[(size_t) i] = (float) (raw[(size_t) i] / peak * .8 * std::min (1.0, (n - i) / (sr * .01)));
    return s;
}

/// A Reese: detuned saws drifting against each other, low-passed with a slow sweep, optional drive.
inline Sound reese (std::string name, double detuneHz, int voices, double cut, double sweep, double drive)
{
    const int sr = kBankRate, n = sr * 3;
    std::vector<double> raw ((size_t) n), ph ((size_t) voices); double peak = 1e-9, lp = 0, bp = 0;
    const double f0 = 65.406;
    for (int i = 0; i < n; ++i)
    {
        double t = i / (double) sr, x = 0;
        for (int v = 0; v < voices; ++v)
        {
            double off = voices == 1 ? 0 : (v / (double) (voices - 1) - .5) * 2 * detuneHz;
            ph[(size_t) v] += (f0 + off) / sr; if (ph[(size_t) v] >= 1) ph[(size_t) v] -= 1;
            x += 2 * ph[(size_t) v] - 1;
        }
        x /= voices;
        double fc = cut * (1 + sweep * std::sin (2 * kPi * .35 * t)), g = 2 * std::sin (kPi * std::min (12000.0, fc) / sr), q = .55;
        double hp = x - lp - q * bp; bp += g * hp; lp += g * bp;
        double y = lp; if (drive > 0) y = std::tanh (y * (1 + drive * 3));
        y *= std::min (1.0, t / .008) * std::min (1.0, (n - i) / (sr * .04));
        raw[(size_t) i] = y; peak = std::max (peak, std::abs (y));
    }
    Sound s { std::move (name), "REESE", std::vector<float> ((size_t) n), 36 };
    for (int i = 0; i < n; ++i) s.data[(size_t) i] = (float) (raw[(size_t) i] / peak * .8);
    return s;
}

/// A sub at C1: sine (with some triangle), soft-clipped by warmth, an optional octave on top.
inline Sound sub (std::string name, double warmth, double tri, double seconds, double octave = 0, int transpose = 0)
{
    const int sr = kBankRate, n = (int) (sr * seconds);
    Sound s { std::move (name), "SUB", std::vector<float> ((size_t) n), 24.0 + transpose };
    double ph = 0, f0 = 32.703 * std::pow (2, transpose / 12.0);
    for (int i = 0; i < n; ++i)
    {
        double t = i / (double) sr;
        ph += f0 / sr; if (ph >= 1) ph -= 1;
        double v = (1 - tri) * std::sin (2 * kPi * ph) + tri * (1 - 4 * std::abs (ph - .5)) + octave * std::sin (4 * kPi * ph);
        if (warmth > 0) v = std::tanh (v * (1 + warmth * 3)) / std::tanh (1 + warmth * 3);
        double env = std::min (1.0, t / .004) * (seconds < 1 ? std::exp (-t / (seconds * .4)) : std::exp (-t / (seconds * .9)));
        s.data[(size_t) i] = (float) (v * env * .8 * std::min (1.0, (n - i) / (sr * .05)));
    }
    return s;
}

inline const std::vector<std::string>& sectionNames() { static const std::vector<std::string> s { "808", "BASS", "DONK", "REESE", "SUB" }; return s; }

/// The whole bank: the desktop app's hand-made sounds, then every section topped up to 55 with sounds made by the
/// same recipes from a fixed seed (so the bank is the same in every session and every DAW).
inline std::vector<Sound> buildBank()
{
    std::vector<Sound> list;
    #include "SoundList.inc"
    static const char* words[] = { "Amber","Ash","Atlas","Bayou","Blaze","Bolt","Brick","Bronze","Cabin","Canal","Cedar","Chrome","Cobalt",
        "Comet","Copper","Coral","Crest","Delta","Dune","Dusk","Echo","Ember","Falcon","Fjord","Flare","Frost","Garnet","Glacier","Harbor",
        "Haze","Indigo","Ivory","Jade","Jet","Kiln","Lagoon","Lunar","Mesa","Midnight","Mirage","Nectar","Neon","Nova","Opal","Orbit",
        "Pecan","Pepper","Prism","Quake","Raven","Ridge","Ruby","Saffron","Sable","Sierra","Smoke","Solar","Summit","Tundra","Vortex","Willow","Zenith" };
    static const char* stones[] = { "Bluestone","Cobble","Dolomite","Feldspar","Gneiss","Hematite","Ironstone","Lava Rock","Mica","Pyrite",
        "Sandstone","Scoria","Tuff","Limestone","Bauxite","Breccia","Chert","Diorite","Gabbro","Jet Stone" };
    constexpr int nWords = (int) (sizeof (words) / sizeof (words[0])), nStones = (int) (sizeof (stones) / sizeof (stones[0]));
    auto taken = [&] (const std::string& n) { for (auto& s : list) if (s.name == n) return true; return false; };
    std::vector<std::string> newNames;
    auto name = [&] (const std::string& prefix, const char** pool, int poolN, int i, const std::string& suffix)
    {
        for (int k = 0;; ++k)
        {
            std::string w = std::string (pool[(i + k) % poolN]) + (k >= poolN ? " " + std::to_string (k / poolN + 1) : "");
            std::string n = prefix + w + suffix;
            if (! taken (n) && std::find (newNames.begin(), newNames.end(), n) == newNames.end()) { newNames.push_back (n); return n; }
        }
    };
    auto count = [&] (const std::string& c) { int n = 0; for (auto& s : list) if (s.category == c) ++n; return n; };
    std::vector<std::function<Sound()>> jobs;
    auto R = [] (std::mt19937& r) { return std::uniform_real_distribution<double> (0, 1) (r); };
    for (int i = 0, need = 55 - count ("808"); i < need; ++i)
    {
        std::mt19937 r ((unsigned) (808000 + i)); auto n = name ("", stones, nStones, i, "");
        double drop = 1.5 + R (r) * 4.5, ms = 10 + R (r) * 70, dec = .4 + R (r) * 1.6, grit = R (r), click = R (r) * .4, s2 = R (r) * .4;
        jobs.push_back ([=] { return make808 (n, drop, ms, dec, grit, click, s2, 0); });
    }
    for (int i = 0, need = 55 - count ("BASS"); i < need; ++i)
    {
        std::mt19937 r ((unsigned) (5050 + i)); int kind = i % 6;
        double w = .2 + R (r) * .5, idx = .8 + R (r) * 2.4, det = .2 + R (r) * .8;
        Osc osc = kind == 0 ? Osc ([] (double p, double) { return Saw (p); })
                : kind == 1 ? Osc ([w] (double p, double) { return Sq (p, w); })
                : kind == 2 ? Osc ([] (double p, double) { return Tri (p) + .3 * Sin (2 * p); })
                : kind == 3 ? Osc ([idx] (double p, double t) { return std::sin (2 * kPi * p + idx * std::exp (-t / .2) * std::sin (4 * kPi * p)); })
                : kind == 4 ? Osc ([det] (double p, double t) { return .5 * (Saw (p) + Saw (frac (p + t * det))); })
                : Osc ([] (double p, double) { return Sin (p) + .5 * Sin (2 * p) + .25 * Sin (3 * p); });
        const char* kn[] = { " Saw", " Pulse", " Tri", " FM", " Drift", " Organ" };
        auto n = name ("", words, nWords, i * 7, kn[kind]);
        double atk = .002 + R (r) * .015, dec = .15 + R (r) * 1.3, sus = R (r) * .9, cut = 250 + R (r) * 2500, cenv = R (r) * 2800,
               cdec = .05 + R (r) * .4, reso = R (r) * .75, drv = R (r) < .5 ? 0 : R (r) * .8;
        jobs.push_back ([=] { return bass (n, 2.4, osc, atk, dec, sus, cut, cenv, cdec, reso, drv); });
    }
    for (int i = 0, need = 55 - count ("DONK"); i < need; ++i)
    {
        std::mt19937 r ((unsigned) (3600 + i)); auto n = name ("Donk ", words, nWords, i * 3, "");
        double drop = 1.3 + R (r) * 2.3, ms = 8 + R (r) * 16, dec = .08 + R (r) * .22, ring = .05 + R (r) * .85, knock = R (r) * .6;
        jobs.push_back ([=] { return donk (n, drop, ms, dec, ring, knock); });
    }
    for (int i = 0, need = 55 - count ("REESE"); i < need; ++i)
    {
        std::mt19937 r ((unsigned) (7300 + i)); auto n = name ("Reese ", words, nWords, i * 5 + 1, "");
        double det = .15 + R (r) * 1.15, cut = 350 + R (r) * 1550, sweep = .05 + R (r) * .55, drv = R (r) * 1.2; int voices = R (r) < .5 ? 2 : 3;
        jobs.push_back ([=] { return reese (n, det, voices, cut, sweep, drv); });
    }
    for (int i = 0, need = 55 - count ("SUB"); i < need; ++i)
    {
        std::mt19937 r ((unsigned) (2400 + i)); auto n = name ("Sub ", words, nWords, i * 11 + 2, "");
        double warm = R (r) * .6, tri = R (r) < .4 ? R (r) * .5 : 0, secs = .6 + R (r) * 2.4, oct = R (r) < .3 ? R (r) * .3 : 0; int tr = R (r) < .12 ? -12 : 0;
        jobs.push_back ([=] { return sub (n, warm, tri, secs, oct, tr); });
    }
    std::vector<Sound> made (jobs.size());
    {
        std::vector<std::thread> pool; unsigned nt = std::max (1u, std::thread::hardware_concurrency());
        for (unsigned w = 0; w < nt; ++w)
            pool.emplace_back ([&, w] { for (size_t j = w; j < jobs.size(); j += nt) made[j] = jobs[j](); });
        for (auto& t : pool) t.join();
    }
    // keep each section together, in the bank's order. Donks and Reese basses are made at C2 and speak in the octave
    // above an 808 line (a donk bounces around 80-150 Hz, a Reese needs its upper harmonics), so the line plays them
    // an octave up; 808s, basses and subs stay where the line is written.
    for (auto& s : list) if (s.category == "DONK" || s.category == "REESE") s.play = 12;
    for (auto& s : made) if (s.category == "DONK" || s.category == "REESE") s.play = 12;
    std::vector<Sound> out;
    for (auto& cat : sectionNames())
    {
        for (auto& s : list) if (s.category == cat) out.push_back (std::move (s));
        for (auto& s : made) if (s.category == cat) out.push_back (std::move (s));
    }
    return out;
}

/// The nine-effect rack of the desktop (Fx.cs), in signal order: Mangle, Destroy, Bitcrush, Phase, Chorus, Flange,
/// Echo, Space, Verb. Mono in, stereo out, at any sample rate.
struct FxRack
{
    // round 54: the QUAKE stage after the nine (Cymatics QUAKE's documented controls, our own designs): SHAPE (tone),
    // HEAT / METAL / PUSH (its three colour-and-distortion modes), NOISE (analog noise) and WIDTH
    static constexpr int kSlots = 15, kQuake = 9;
    static const char* const* names() { static const char* n[kSlots] = { "MANGLE", "DESTROY", "BITCRUSH", "PHASE", "CHORUS", "FLANGE", "ECHO", "SPACE", "VERB",
                                                                          "SHAPE", "HEAT", "METAL", "PUSH", "NOISE", "WIDTH" }; return n; }
    static const std::vector<std::vector<std::pair<const char*, double>>>& paramDefs()
    {
        static const std::vector<std::vector<std::pair<const char*, double>>> d = {
            { { "AMOUNT", .35 }, { "OUTPUT", .7 } }, { { "FOLD", .3 }, { "MIX", .5 } }, { { "BITS", .4 }, { "RATE", .3 }, { "MIX", .6 } },
            { { "RATE", .25 }, { "DEPTH", .6 }, { "MIX", .5 } }, { { "RATE", .3 }, { "MIX", .4 } }, { { "RATE", .2 }, { "FDBK", .5 }, { "MIX", .4 } },
            { { "TIME", .5 }, { "FDBK", .35 }, { "MIX", .25 } }, { { "WIDTH", .5 }, { "MIX", .5 } }, { { "SIZE", .5 }, { "COLOR", .5 }, { "MIX", .2 } },
            { { "TONE", .5 }, { "BITE", .3 } }, { { "DRIVE", .4 }, { "TONE", .6 }, { "MIX", .8 } }, { { "DRIVE", .4 }, { "RING", .3 }, { "MIX", .6 } },
            { { "DRIVE", .4 }, { "BODY", .5 }, { "MIX", .8 } }, { { "AMOUNT", .25 }, { "COLOR", .5 } }, { { "AMOUNT", .5 }, { "LOW MONO", .6 } } };
        return d;
    }
    bool on[kSlots] {};
    double p[kSlots][3] {};
    /// each effect's LEVEL (round 52): how much of it you hear, 0 (none, as if off) .. 1 (as set) .. 1.5 (pushed)
    double lvl[kSlots] { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    double bpm = 140, sr = 44100;

    void prepare (double rate)
    {
        sr = rate;
        modBuf.assign ((size_t) std::max (4096, (int) (rate * 0.1)), 0.f); modPos = 0;
        echoL.assign ((size_t) (rate * 2), 0.f); echoR.assign ((size_t) (rate * 2), 0.f); echoPos = 0;
        haas.assign (4096, 0.f); haasPos = 0;
        double k = rate / 44100.0;
        int c[] = { 1116, 1188, 1277, 1356, 1422, 1491 };
        combsL.clear(); combsR.clear();
        for (int n : c) { combsL.emplace_back ((int) (n * k)); combsR.emplace_back ((int) ((n + 23) * k)); }
        apL = { AllPass ((int) (556 * k)), AllPass ((int) (441 * k)) }; apR = { AllPass ((int) (579 * k)), AllPass ((int) (464 * k)) };
        crushHold = crushCount = phLfo = phFb = chLfo = flLfo = flFb = 0; for (auto& a : ap) a = 0;
        shLp = htLp = mtPh = puEnv = puLow = nzLp = nzEnv = wdLp = 0; wdBuf.assign (2048, 0.f); wdPos = 0;
    }
    bool any() const { for (bool b : on) if (b) return true; return false; }

    void process (double x, double& L, double& R)
    {
        auto mix = [] (double dry, double wet, double m) { return dry + (wet - dry) * m; };
        double d1 = x;
        if (on[0]) { double k = 1 + p[0][0] * 12; x = (std::tanh (k * x + .3 * p[0][0]) - std::tanh (.3 * p[0][0])) / std::tanh (k) * (0.4 + p[0][1]); x = mix (d1, x, lvl[0]); }
        d1 = x;
        if (on[1]) { double g = 1 + p[1][0] * 6, y = x * g; for (int i = 0; i < 4 && std::abs (y) > 1; ++i) y = y > 1 ? 2 - y : -2 - y; x = mix (x, std::clamp (y, -1.0, 1.0) * .8, p[1][1]); x = mix (d1, x, lvl[1]); }
        d1 = x;
        if (on[2])
        {
            int hold = 1 + (int) (p[2][1] * 24 * sr / 44100);
            if (++crushCount >= hold) { crushCount = 0; double levels = std::pow (2, 16 - p[2][0] * 13); crushHold = std::round (x * levels) / levels; }
            x = mix (x, crushHold, p[2][2]); x = mix (d1, x, lvl[2]);
        }
        d1 = x;
        if (on[3])
        {
            phLfo += 2 * kPi * (0.05 + p[3][0] * 3) / sr;
            double f = 200 + (1 - std::cos (phLfo)) * .5 * (400 + p[3][1] * 3000);
            double a = (1 - std::tan (kPi * f / sr)) / (1 + std::tan (kPi * f / sr)), y = x + phFb * .5;
            for (int i = 0; i < 4; ++i) { double o = a * y + ap[i]; ap[i] = y - a * o; y = o; }
            phFb = y; x = mix (x, (x + y) * .5, std::min (1.0, p[3][2] * 2)); x = mix (d1, x, lvl[3]);
        }
        // the QUAKE stage, mono: SHAPE, HEAT, METAL, PUSH, NOISE
        if (on[9])
        {
            // SHAPE: a tilt around 250 Hz (TONE: dark .. bright) and a little odd-harmonic BITE
            double d0 = x; shLp += (1 - std::exp (-2 * kPi * 250 / sr)) * (x - shLp);
            double tilt = (p[9][0] - .5) * 2, lo = shLp, hi = x - shLp;
            double y = lo * (1 - tilt * .6) + hi * (1 + tilt * 1.4);
            double bite = p[9][1] * 3; y = y + bite * .15 * (y * y * y) / (1 + std::abs (y * y * y));
            x = mix (d0, y, lvl[9]);
        }
        if (on[10])
        {
            // HEAT: warm, uneven tube-style drive, then a tone filter
            double d0 = x, k = 1 + p[10][0] * 9, bias = .2;
            double y = (std::tanh (k * (x + bias * .3)) - std::tanh (k * bias * .3)) / std::tanh (k) * .9;
            htLp += (1 - std::exp (-2 * kPi * (600 + p[10][1] * 9000) / sr)) * (y - htLp);
            x = mix (d0, mix (x, htLp, p[10][2]), lvl[10]);
        }
        if (on[11])
        {
            // METAL: hard clip folded back, with a ring of metal (a sine at 40..900 Hz) on it
            double d0 = x, k = 1 + p[11][0] * 14, y = x * k;
            for (int i = 0; i < 3 && std::abs (y) > 1; ++i) y = y > 1 ? 2 - y : -2 - y;
            y = std::clamp (y, -1.0, 1.0) * .8;
            mtPh += 2 * kPi * (40 + p[11][1] * 860) / sr; if (mtPh > 2 * kPi) mtPh -= 2 * kPi;
            y = y * (1 - p[11][1] * .5) + y * std::sin (mtPh) * p[11][1] * .5;
            x = mix (d0, mix (x, y, p[11][2]), lvl[11]);
        }
        if (on[12])
        {
            // PUSH: louder and denser - a fast compressor into a soft clip, with BODY lifting the lows
            double d0 = x, a = std::abs (x);
            puEnv = a > puEnv ? puEnv + (a - puEnv) * .3 : puEnv * (1 - 1 / (sr * .08));
            double g = (1 + p[12][0] * 6) / (1 + puEnv * p[12][0] * 5);
            puLow += (1 - std::exp (-2 * kPi * 120 / sr)) * (x - puLow);
            double y = x * g + puLow * p[12][1] * 1.5; y = y / (1 + std::abs (y) * .6);
            x = mix (d0, mix (x, y, p[12][2]), lvl[12]);
        }
        if (on[13])
        {
            // NOISE: analog hiss that rides the 808's level; COLOR from dark to bright
            double d0 = x, a = std::abs (x);
            nzEnv = a > nzEnv ? a : nzEnv * (1 - 1 / (sr * .12));
            nzSeed = nzSeed * 1664525u + 1013904223u; double w = ((nzSeed >> 8) / 8388608.0) - 1;
            nzLp += (1 - std::exp (-2 * kPi * (300 + p[13][1] * 12000) / sr)) * (w - nzLp);
            x = mix (d0, x + nzLp * nzEnv * p[13][0] * .35, lvl[13]);
        }
        modBuf[(size_t) modPos] = (float) x;
        L = R = x;
        double dL = L, dR = R;
        auto level = [&] (int i) { L = mix (dL, L, lvl[i]); R = mix (dR, R, lvl[i]); };
        if (on[4])
        {
            chLfo += 2 * kPi * (0.1 + p[4][0] * 2) / sr;
            L = mix (L, modRead (sr * (0.012 + 0.004 * std::sin (chLfo))), p[4][1] * .6); R = mix (R, modRead (sr * (0.014 + 0.004 * std::cos (chLfo))), p[4][1] * .6);
            level (4);
        }
        dL = L; dR = R;
        if (on[5])
        {
            flLfo += 2 * kPi * (0.05 + p[5][0] * 1.5) / sr;
            double y = modRead (sr * (0.001 + 0.003 * (1 + std::sin (flLfo)) * .5)) + flFb * p[5][1] * .85; flFb = y;
            L = mix (L, (L + y) * .6, p[5][2]); R = mix (R, (R + y) * .6, p[5][2]);
            level (5);
        }
        dL = L; dR = R;
        if (++modPos >= (int) modBuf.size()) modPos = 0;
        if (on[6])
        {
            static const double notes[] = { .125, .1875, .25, .375, .5, .75, 1 };
            double beats = notes[std::clamp ((int) (p[6][0] * 6 + .5), 0, 6)] * 4;
            int n = (int) echoL.size(), dly = std::clamp ((int) (beats * 60 / bpm * sr), 1, n - 1);
            int rp = (echoPos - dly + n) % n;
            double el = echoL[(size_t) rp], er = echoR[(size_t) rp];
            echoL[(size_t) echoPos] = (float) (L + er * p[6][1] * .9); echoR[(size_t) echoPos] = (float) (R + el * p[6][1] * .9);
            if (++echoPos >= n) echoPos = 0;
            L += el * p[6][2]; R += er * p[6][2];
            level (6);
        }
        dL = L; dR = R;
        if (on[7])
        {
            int n = (int) haas.size(); haas[(size_t) haasPos] = (float) R;
            int d = 1 + (int) (p[7][0] * 900 * sr / 44100);
            double delayed = haas[(size_t) ((haasPos - d + n) % n)];
            if (++haasPos >= n) haasPos = 0;
            double mid = (L + R) * .5, side = (L - R) * .5 + (L - delayed) * .5 * p[7][1];
            L = mid + side * (1 + p[7][0]); R = mid - side * (1 + p[7][0]);
            level (7);
        }
        dL = L; dR = R;
        if (on[8])
        {
            double fb = .7 + p[8][0] * .28, damp = .1 + (1 - p[8][1]) * .6, inp = (L + R) * .015, wl = 0, wr = 0;
            for (auto& c : combsL) wl += c.run (inp, fb, damp);
            for (auto& c : combsR) wr += c.run (inp, fb, damp);
            for (auto& a : apL) wl = a.run (wl);
            for (auto& a : apR) wr = a.run (wr);
            L = mix (L, L * .8 + wl * 3, p[8][2]); R = mix (R, R * .8 + wr * 3, p[8][2]);
            level (8);
        }
        dL = L; dR = R;
        if (on[14])
        {
            // WIDTH: the highs spread out (a short delay against the other side), the lows stay in the middle
            double mid = (L + R) * .5;
            wdLp += (1 - std::exp (-2 * kPi * (60 + p[14][1] * 300) / sr)) * (mid - wdLp);
            double high = mid - wdLp; int n = (int) wdBuf.size();
            wdBuf[(size_t) wdPos] = (float) high; double dly = wdBuf[(size_t) ((wdPos - (int) (sr * .012) + n * 4) % n)];
            if (++wdPos >= n) wdPos = 0;
            double side = (dly - high * .3) * p[14][0] * 1.2;
            L += side; R -= side;
            level (14);
        }
    }

private:
    struct Comb { std::vector<float> b; int i = 0; double store = 0; explicit Comb (int n) : b ((size_t) std::max (1, n)) {} double run (double x, double fb, double damp) { double o = b[(size_t) i]; store = o * (1 - damp) + store * damp; b[(size_t) i] = (float) (x + store * fb); if (++i >= (int) b.size()) i = 0; return o; } };
    struct AllPass { std::vector<float> b; int i = 0; explicit AllPass (int n) : b ((size_t) std::max (1, n)) {} double run (double x) { double o = b[(size_t) i]; b[(size_t) i] = (float) (x + o * .5); if (++i >= (int) b.size()) i = 0; return o - x; } };
    std::vector<float> modBuf, echoL, echoR, haas; int modPos = 0, echoPos = 0, haasPos = 0;
    std::vector<Comb> combsL, combsR; std::vector<AllPass> apL, apR;
    double crushHold = 0, crushCount = 0, ap[4] {}, phLfo = 0, phFb = 0, chLfo = 0, flLfo = 0, flFb = 0;
    double shLp = 0, htLp = 0, mtPh = 0, puEnv = 0, puLow = 0, nzLp = 0, nzEnv = 0, wdLp = 0; uint32_t nzSeed = 0x1234567u;
    std::vector<float> wdBuf = std::vector<float> (2048, 0.f); int wdPos = 0;
    float modRead (double d) const
    {
        int n = (int) modBuf.size(); double rp = modPos - d; while (rp < 0) rp += n;
        int i = (int) rp; double f = rp - i; float a = modBuf[(size_t) (i % n)], b = modBuf[(size_t) ((i + 1) % n)];
        return (float) (a + (b - a) * f);
    }
};

/// The desktop engine (Engine.cs) at any sample rate: a voice pair with glide (a new note starts on voice 1 while
/// voice 2 lets the old one go), TAIL, the amp envelope, FM, unison (up to 8 read heads, detuned and spread), the
/// resonant filter with its own envelope, the original's anti-aliased tanh DRIVE, the growl (Dragon) stage with its
/// sub-octave, the nine-effect rack, VOLUME and a soft safety knee. Stereo out.
class Engine
{
public:
    const std::vector<Sound>* bank = nullptr;
    const std::vector<Sound>* user = nullptr;   // YOUR SOUNDS (kept alive by whoever set it)
    int sound = 0;
    /// The sound behind an engine index: the bank's, or one of YOUR SOUNDS at kUserSound and above.
    const Sound* at (int s) const
    {
        if (s >= kUserSound && user != nullptr && ! user->empty()) return &(*user)[(size_t) std::min (s - kUserSound, (int) user->size() - 1)];
        if (bank == nullptr || bank->empty()) return nullptr;
        return &(*bank)[(size_t) std::clamp (s, 0, (int) bank->size() - 1)];
    }
    double slide = 0, tail = 100, drive = 0, volumeDb = 0;
    double attack = 0, decay = 0.3, sustain = 1, release = 0.006, fm = 0;
    int filterType = 0;   // 0 off, 1 LP24, 2 LP12, 3 BP, 4 HP
    double cutoff = 1, reso = 0, fdrive = 0, envAmt = 0, envDecay = 0.3;
    int legato = 0;       // 0 slides only, 1 always glide, 2 glide scaled by the interval
    int unison = 1; double detune = 12, spread = 55, uniLevel = 70, dragon = 0, subLevel = 0;
    double hostRate = 44100;
    FxRack fx;
    static const char* const* filterNames() { static const char* n[5] = { "OFF", "LP 24", "LP 12", "BP", "HP" }; return n; }
    static const char* const* legatoNames() { static const char* n[3] = { "SLIDES", "ALWAYS", "SCALED" }; return n; }

    void prepare (double rate) { hostRate = rate; fx.prepare (rate); reset(); }
    void reset() { v1 = {}; v2 = {}; lastX = lastF = 0; s1 = s2 = s3 = s4 = fenv = 0; smoothed = false; }

    /// glideSeconds > 0: this glide takes about that long whatever SLIDE says (a drill swoop's dive).
    void noteOn (int note, bool slideInto, double vel, double glideSeconds = -1, double pan = 0)
    {
        notePan = std::clamp (pan, -1.0, 1.0);   // the piano roll's PAN lane
        if (bank == nullptr || bank->empty()) return;
        int s = sound >= kUserSound && user != nullptr && ! user->empty() ? std::min (sound, kUserSound + (int) user->size() - 1) : std::clamp (sound, 0, (int) bank->size() - 1);
        const Sound* sd = at (s);
        double semi = note + sd->play - sd->root;
        lastNote = note + sd->play;
        bool glide = (slideInto || legato > 0) && v1.on && v1.snd == s && v1.level > 0.05;
        if (glide)
        {
            double tau = glideSeconds > 0 ? glideSeconds / 3 : (slide * 0.25 / 100 + 0.03) / 3;
            if (legato == 2 && glideSeconds <= 0) tau *= 0.5 + std::abs (semi - v1.target) / 12;
            v1.target = semi; v1.glide = 1 - std::exp (-1 / (tau * hostRate)); v1.vel = vel;
        }
        else
        {
            if (v1.on) { v2 = v1; v2.holding = false; v2.stage = 2; }
            v1 = {}; v1.snd = s; v1.semi = v1.target = semi; v1.vel = vel;
            v1.env = attack <= 0.0005 ? 1 : 0; v1.stage = attack <= 0.0005 ? 1 : 0;
            for (int u = 0; u < 8; ++u) v1.upos[u] = u * 11.0;
            fenv = 1; subAt = 1;
        }
        v1.on = true; v1.holding = true; v1.note = note;
    }
    /// An FL Studio slide note: the sounding note glides toward this pitch, reaching it after `seconds`, and stays
    /// there (its key, for note-off, is unchanged).
    void slideTo (int note, double seconds)
    {
        if (! v1.on) return;
        const Sound* sd = at (v1.snd); if (sd == nullptr) return;
        v1.target = note + sd->play - sd->root;
        v1.glide = 1 - std::exp (-1 / (std::max (0.004, seconds / 3) * hostRate));
        lastNote = note + sd->play;
    }
    void noteOff (int note) { if (v1.on && v1.note == note) { v1.holding = false; v1.stage = 2; } if (v2.on && v2.note == note) { v2.holding = false; v2.stage = 2; } }
    void allOff() { v1.holding = v2.holding = false; v1.stage = v2.stage = 2; }
    int playingNote() const { return v1.on && v1.holding ? v1.note : -1; }

    /// Writes (adds) n stereo samples.
    void render (float* L, float* R, int n)
    {
        if (bank == nullptr || bank->empty()) return;
        const double sr = hostRate;
        double t = tail / 100, tailCoef = 1, p8 = std::pow (t, 8);
        if (p8 < 1) tailCoef = std::exp (-1 / ((t * 3 * t / (1 - p8) + 0.06) * sr));
        double d = drive / 100, pre = d * 5 + 1, post = 0.4 / pre + 0.6, mix = std::min (1.0, d * 10), vol = std::pow (10, volumeDb / 20);
        double relCoef = 1 - std::exp (-1 / (std::max (0.006, release) * sr));
        double atkStep = 1 / (std::max (0.0005, attack) * sr), decCoef = std::exp (-1 / (std::max (0.005, decay) * sr));
        double fenvCoef = std::exp (-1 / (std::max (0.01, envDecay) * sr));
        double smooth = 1 - std::exp (-1 / (0.01 * sr));
        if (! smoothed) { sVol = vol; sPre = pre; sMix = mix; sPost = post; sCut = cutoff; smoothed = true; }
        for (int f = 0; f < n; ++f)
        {
            double l1, r1, l2, r2;
            run (v1, tailCoef, relCoef, atkStep, decCoef, l1, r1);
            run (v2, tailCoef, relCoef, atkStep, decCoef, l2, r2);
            double midS = (l1 + l2 + r1 + r2) * .25, side = ((l1 + l2) - (r1 + r2)) * .5;
            fenv *= fenvCoef;
            sVol += (vol - sVol) * smooth; sPre += (pre - sPre) * smooth; sMix += (mix - sMix) * smooth; sPost += (post - sPost) * smooth; sCut += (cutoff - sCut) * smooth;
            double y = shape (filter (midS)) * sVol;
            if (dragon > 0 || subLevel > 0)
            {
                double g = std::clamp (dragon / 100, 0.0, 1.0), sg = std::clamp (subLevel / 100, 0.0, 1.0);
                dragonPhase += 2 * kPi * (18 + 44 * g) / sr;
                subPhase += 2 * kPi * (440 * std::pow (2, (lastNote - 69) / 12.0)) * .5 / sr;
                subAt += (1 - subAt) * .002;
                double sub = std::sin (subPhase) * subAt * (g * .55 + sg * .45);
                double hot = std::tanh ((y + sub) * (1 + 2.4 * g) * (1 + .28 * g * std::sin (dragonPhase)));
                y = y * (1 - .6 * g) + hot * (.6 * g) + sub * .5;
            }
            double oL, oR; fx.process (y, oL, oR);
            oL += side * sVol; oR -= side * sVol;
            sPan += (notePan - sPan) * smooth;
            if (sPan != 0) { oL *= std::min (1.0, 1 - sPan); oR *= std::min (1.0, 1 + sPan); }
            L[f] += (float) limit (oL); R[f] += (float) limit (oR);
        }
    }

private:
    struct Voice { bool on = false, holding = false; int snd = 0, note = -1, stage = 0, fade = 0; double pos = 0, semi = 0, target = 0, glide = 0, tail = 1, rel = 1, level = 1, env = 1, vel = 1, fmPhase = 0; double upos[8] {}; };
    Voice v1, v2;
    double lastX = 0, lastF = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, fenv = 0, lastNote = 36, dragonPhase = 0, subPhase = 0, subAt = 1;
    double sVol = 1, sPre = 1, sMix = 0, sPost = 1, sCut = 1, notePan = 0, sPan = 0; bool smoothed = false;

    static double limit (double x)
    {
        const double k = .92;
        if (x > k) return k + (1 - k) * std::tanh ((x - k) / (1 - k));
        if (x < -k) return -k - (1 - k) * std::tanh ((-x - k) / (1 - k));
        return x;
    }

    double shape (double x)
    {
        double xd = x * sPre, ax = std::abs (xd);
        double F = ax + std::log (1 + std::exp (-2 * ax)) - 0.6931471805599453;
        double diff = xd - lastX, y = std::abs (diff) <= 0.001 ? std::tanh (0.5 * (xd + lastX)) : (F - lastF) / diff;
        lastX = xd; lastF = F;
        return (y * sPost - x) * sMix + x;
    }

    double filter (double x)
    {
        if (filterType == 0) return x;
        double hz = 30 * std::pow (2, sCut * 9.2 + envAmt * fenv * 5);
        double g = 1 - std::exp (-2 * kPi * std::min (hz, 18000.0) / hostRate), k = reso * 3.6;
        double inx = std::tanh (x * (1 + fdrive * 4) - k * s4);
        s1 += g * (inx - s1); s2 += g * (s1 - s2); s3 += g * (s2 - s3); s4 += g * (s3 - s4);
        double o = filterType == 1 ? s4 * (1 + k * .35) : filterType == 2 ? s2 : filterType == 3 ? (s2 - s4) * 2 : x - s4;
        return o / (1 + fdrive * .6);
    }

    void run (Voice& v, double tailCoef, double relCoef, double atkStep, double decCoef, double& L, double& R)
    {
        L = R = 0;
        if (! v.on) return;
        const Sound* sdp = at (v.snd);
        if (sdp == nullptr) { v.on = false; return; }
        const auto& snd = *sdp;
        const std::vector<float>& dat = snd.data;
        if (! v.holding) v.rel -= v.rel * relCoef;
        if (v.stage == 0) { v.env += atkStep; if (v.env >= 1) { v.env = 1; v.stage = 1; } }
        else if (v.stage == 1) v.env = sustain + (v.env - sustain) * decCoef;
        if (v.semi != v.target) { v.semi += (v.target - v.semi) * v.glide; if (std::abs (v.semi - v.target) < 0.002) v.semi = v.target; }
        double rate = std::pow (2, v.semi / 12) * kBankRate / hostRate;
        if (fm > 0)
        {
            double hz = 440 * std::pow (2, (v.semi + snd.root - 69) / 12);
            v.fmPhase += 2 * kPi * hz / hostRate;
            rate *= 1 + fm * 0.6 * std::sin (v.fmPhase);
        }
        int n = std::clamp (unison, 1, 8);
        double norm = 1 / std::sqrt ((double) n), sp = spread / 100;
        for (int u = 0; u < n; ++u)
        {
            double off = n == 1 ? 0 : (u / (n - 1.0) - 0.5) * detune;
            double ru = std::max (0.01, rate * std::pow (2, off / 1200));
            double p = v.upos[u]; int i = (int) p; double fr = p - i;
            if (i + 3 >= (int) dat.size()) { v.upos[u] = (double) dat.size() - 4; continue; }
            double y0 = i > 0 ? dat[(size_t) i - 1] : dat[(size_t) i], y1 = dat[(size_t) i], y2 = dat[(size_t) i + 1], y3 = dat[(size_t) i + 2];
            double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            double s = ((c3 * fr + c2) * fr + c1) * fr + y1;
            double pan = n == 1 ? 0 : (u / (n - 1.0) - 0.5) * 2 * sp;
            L += s * std::cos ((pan + 1) * kPi / 4) * norm; R += s * std::sin ((pan + 1) * kPi / 4) * norm;
            v.upos[u] += ru;
        }
        int fadeLen = std::max (1, (int) (hostRate * 0.001));
        double fadeIn = std::min (1.0, (v.fade + 1) / (double) fadeLen); v.fade++;
        v.level = v.tail * v.rel * v.env;
        double gain = v.level * fadeIn * v.vel * (n == 1 ? 1 : .6 + .4 * uniLevel / 100);
        L *= gain; R *= gain;
        v.pos += std::max (0.01, rate);
        if ((int) v.pos + 3 >= (int) dat.size()) v.on = false;
        v.tail *= tailCoef;
        if ((! v.holding && v.rel < 1e-4) || v.tail < 1e-5) v.on = false;
    }
};
} // namespace knokk
