#pragma once
// The KNOKK BANK and the 808 voice, carried over from the desktop app (Sounds.cs and Engine.cs).
// Sounds are rendered once at 44.1 kHz and played back at any host rate with cubic interpolation.
#include <vector>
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

struct Sound { std::string name, category; std::vector<float> data; double root = 24; };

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
    // keep each section together, in the bank's order
    std::vector<Sound> out;
    for (auto& cat : sectionNames())
    {
        for (auto& s : list) if (s.category == cat) out.push_back (std::move (s));
        for (auto& s : made) if (s.category == cat) out.push_back (std::move (s));
    }
    return out;
}

/// The 808 voice pair of the desktop engine: a new note starts on voice 1 while voice 2 lets the old one ring out;
/// a slid (overlapping) note glides voice 1 instead. TAIL shortens every note, DRIVE is the original's tanh with
/// antiderivative anti-aliasing, VOLUME is in dB.
class Engine
{
public:
    const std::vector<Sound>* bank = nullptr;
    int sound = 0;
    double slide = 0, tail = 100, drive = 0, volumeDb = 0;
    double hostRate = 44100;

    void reset() { v1 = {}; v2 = {}; lastX = lastF = 0; }

    void noteOn (int note, bool slideInto, double vel)
    {
        if (bank == nullptr || bank->empty()) return;
        int s = std::clamp (sound, 0, (int) bank->size() - 1);
        double semi = note - (*bank)[(size_t) s].root;
        bool glide = slideInto && v1.on && v1.snd == s && v1.level > 0.05;
        if (glide)
        {
            double tau = (slide * 0.25 / 100 + 0.03) / 3;
            v1.target = semi; v1.glide = 1 - std::exp (-1 / (tau * hostRate)); v1.vel = vel;
        }
        else
        {
            if (v1.on) { v2 = v1; v2.holding = false; }
            v1 = {}; v1.snd = s; v1.semi = v1.target = semi; v1.vel = vel; v1.on = true;
        }
        v1.on = true; v1.holding = true; v1.note = note;
    }

    void noteOff (int note) { if (v1.on && v1.note == note) v1.holding = false; if (v2.on && v2.note == note) v2.holding = false; }
    void allOff() { v1.holding = v2.holding = false; }
    int playingNote() const { return v1.on ? v1.note : -1; }

    /// Adds the engine's output into a mono buffer.
    void render (float* out, int n)
    {
        if (bank == nullptr || bank->empty()) return;
        double t = tail / 100, tailCoef = 1, p8 = std::pow (t, 8);
        if (p8 < 1) tailCoef = std::exp (-1 / ((t * 3 * t / (1 - p8) + 0.06) * hostRate));
        double relCoef = 1 - std::exp (-1 / (0.006 * hostRate));
        double d = drive / 100, pre = d * 5 + 1, post = 0.4 / pre + 0.6, mix = std::min (1.0, d * 10), vol = std::pow (10, volumeDb / 20);
        for (int i = 0; i < n; ++i)
        {
            double y = run (v1, tailCoef, relCoef) + run (v2, tailCoef, relCoef);
            // the original's drive: tanh with first-order antiderivative anti-aliasing, F(x) = log(cosh(x))
            double xd = y * pre, ax = std::abs (xd);
            double F = ax + std::log (1 + std::exp (-2 * ax)) - 0.6931471805599453;
            double diff = xd - lastX, sh = std::abs (diff) <= 0.001 ? std::tanh (0.5 * (xd + lastX)) : (F - lastF) / diff;
            lastX = xd; lastF = F;
            y = (sh * post - y) * mix + y;
            y *= vol * 0.8;   // a little headroom: two voices overlap for a moment at every new note
            const double k = .92;   // soft safety knee
            if (y > k) y = k + (1 - k) * std::tanh ((y - k) / (1 - k));
            if (y < -k) y = -k - (1 - k) * std::tanh ((-y - k) / (1 - k));
            out[i] += (float) y;
        }
    }

private:
    struct Voice { bool on = false, holding = false; int snd = 0, note = -1; double pos = 0, semi = 0, target = 0, glide = 0, tail = 1, rel = 1, level = 1, vel = 1; int fade = 0; };
    Voice v1, v2;
    double lastX = 0, lastF = 0;

    double run (Voice& v, double tailCoef, double relCoef)
    {
        if (! v.on) return 0;
        const auto& dat = (*bank)[(size_t) std::min (v.snd, (int) bank->size() - 1)].data;
        if (! v.holding) v.rel -= v.rel * relCoef;
        if (v.semi != v.target) { v.semi += (v.target - v.semi) * v.glide; if (std::abs (v.semi - v.target) < 0.002) v.semi = v.target; }
        double rate = std::pow (2, v.semi / 12) * kBankRate / hostRate;
        int i = (int) v.pos; double fr = v.pos - i;
        if (i + 3 >= (int) dat.size()) { v.on = false; return 0; }
        double y0 = i > 0 ? dat[(size_t) i - 1] : dat[(size_t) i], y1 = dat[(size_t) i], y2 = dat[(size_t) i + 1], y3 = dat[(size_t) i + 2];
        double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        double s = ((c3 * fr + c2) * fr + c1) * fr + y1;
        int fadeLen = std::max (1, (int) (hostRate * 0.001));
        double fadeIn = std::min (1.0, (v.fade + 1) / (double) fadeLen); v.fade++;
        v.level = v.tail * v.rel;
        s *= v.level * fadeIn * v.vel;
        v.pos += std::max (0.01, rate);
        v.tail *= tailCoef;
        if ((! v.holding && v.rel < 1e-4) || v.tail < 1e-5) v.on = false;
        return s;
    }
};
} // namespace knokk
