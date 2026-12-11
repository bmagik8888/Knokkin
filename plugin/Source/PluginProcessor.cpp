#include "PluginProcessor.h"
#include "PluginEditor.h"

const int KnokkinProcessor::barChoices[7] = { 1, 2, 4, 8, 16, 32, 64 };

const std::vector<knokk::Sound>& KnokkinProcessor::bank()
{
    static const std::vector<knokk::Sound> b = knokk::buildBank();
    return b;
}

juce::StringArray KnokkinProcessor::keyNames()
{
    juce::StringArray k;
    for (int m = 0; m < 2; ++m)
        for (int pc = 0; pc < 12; ++pc) k.add (juce::String (knokk::noteName (pc)) + (m == 0 ? " minor" : " major"));
    return k;
}

juce::AudioProcessorValueTreeState::ParameterLayout KnokkinProcessor::layout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto F = [&] (const char* id, const char* name, float lo, float hi, float def, float step = 1)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def)); };
    StringArray genres; for (int i = 0; i < kNumGenres; ++i) genres.add (kGenres[i].name);
    StringArray bars; for (int b : barChoices) bars.add (String (b) + (b == 1 ? " bar" : " bars"));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "sound", 1 }, "Sound", 0, (int) bank().size() - 1, 0));
    F ("rolls", "Rolls", 0, 100, 30); F ("slide", "Slide", 0, 100, 0); F ("drive", "Drive", 0, 100, 0);
    F ("density", "Density", 0, 100, 40); F ("tail", "Tail", 0, 100, 100); F ("volume", "Volume", -24, 6, 0, 0.1f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genre", genres, 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames(), 5));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", bars, 3));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "pattern", 1 }, "Play line with DAW", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "genrelock", 1 }, "Genre lock", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "theme", 1 }, "Theme", 0, (int) pluginThemes().size() - 1, defaultTheme()));
    // the deck (the desktop's Dragon page), with the desktop's defaults
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "unison", 1 }, "Unison", 1, 8, 1));
    F ("detune", "Detune", 0, 50, 12); F ("spread", "Spread", 0, 100, 55); F ("unilevel", "Unison level", 0, 100, 70);
    F ("growl", "Growl", 0, 100, 0); F ("sub", "Sub", 0, 100, 0); F ("fm", "FM", 0, 100, 0); F ("swing", "Swing", 0, 100, 0);
    F ("cutoff", "Cutoff", 0, 100, 100); F ("reso", "Reso", 0, 100, 0);
    F ("attack", "Attack", 0, 200, 0); F ("decay", "Decay", 1, 2000, 300); F ("sustain", "Sustain", 0, 100, 100); F ("release", "Release", 1, 400, 6);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "filter", 1 }, "Filter", StringArray { "OFF", "LP 24", "LP 12", "BP", "HP" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "legato", 1 }, "Legato", StringArray { "SLIDES", "ALWAYS", "SCALED" }, 0));
    const auto& defs = knokk::FxRack::paramDefs();
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        String nm = knokk::FxRack::names()[i];
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "fx" + String (i), 1 }, nm, false));
        for (size_t j = 0; j < defs[(size_t) i].size(); ++j)
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fx" + String (i) + "p" + String ((int) j), 1 }, nm + " " + defs[(size_t) i][j].first,
                                                                 NormalisableRange<float> (0, 1, 0.01f), (float) defs[(size_t) i][j].second));
    }
    return { p.begin(), p.end() };
}

juce::AudioProcessor::BusesProperties KnokkinProcessor::buses()
{
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    // CAPTURE listens to audio coming into the plug-in: in a DAW it is a side-chain input (off until routed);
    // the standalone app listens to the computer's input
    return b.withInput ("Capture", juce::AudioChannelSet::stereo(), juce::JUCEApplicationBase::isStandaloneApp());
}

KnokkinProcessor::KnokkinProcessor() : AudioProcessor (buses()), params (*this, nullptr, "KNOKKIN", layout())
{
    engine.bank = &bank();
    line = std::make_shared<knokk::Line> (8 * knokk::TPB);   // a new plug-in opens with an empty line, ready to KNOKK
    internalBpm.store (kGenres[std::clamp (genre(), 0, kNumGenres - 1)].typical);
    barLock.assign (8, false);
    statusText = "Empty line: press KNOKK, play MIDI from your DAW, or capture audio for Neural Note";
}

KnokkinProcessor::~KnokkinProcessor()
{
    nnCancel.store (true);
    if (nnThread && nnThread->joinable()) nnThread->join();
}

int KnokkinProcessor::genre() const { return (int) params.getRawParameterValue ("genre")->load(); }

bool KnokkinProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void KnokkinProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate; engine.prepare (sampleRate);
    lastTickEnd = -1; releaseAt = -1; patNote = -1;
    capBuf.assign ((size_t) (sampleRate * 60), 0.f);   // a minute of capture
}

void KnokkinProcessor::syncEngine (knokk::Engine& e) const
{
    auto P = [this] (const char* id) { return (double) params.getRawParameterValue (id)->load(); };
    e.sound = (int) P ("sound"); e.slide = P ("slide"); e.drive = P ("drive"); e.tail = P ("tail"); e.volumeDb = P ("volume");
    e.unison = (int) P ("unison"); e.detune = P ("detune"); e.spread = P ("spread"); e.uniLevel = P ("unilevel");
    e.dragon = P ("growl"); e.subLevel = P ("sub"); e.fm = P ("fm") / 100; e.cutoff = P ("cutoff") / 100; e.reso = P ("reso") / 100;
    e.attack = P ("attack") / 1000; e.decay = std::max (.005, P ("decay") / 1000); e.sustain = P ("sustain") / 100; e.release = std::max (.001, P ("release") / 1000);
    e.filterType = (int) P ("filter"); e.legato = (int) P ("legato");
    const auto& defs = knokk::FxRack::paramDefs();
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        juce::String id = "fx" + juce::String (i);
        e.fx.on[i] = params.getRawParameterValue (id)->load() > 0.5f;
        for (size_t j = 0; j < defs[(size_t) i].size(); ++j) e.fx.p[i][j] = params.getRawParameterValue (id + "p" + juce::String ((int) j))->load();
    }
}

void KnokkinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    // CAPTURE: keep what comes in before the outputs are written over it
    int nin = getTotalNumInputChannels();
    if (nin > 0)
    {
        float lvl = 0;
        for (int c = 0; c < nin; ++c) lvl = std::max (lvl, buffer.getMagnitude (c, 0, n));
        inLevel.store (std::max (lvl, inLevel.load() * 0.9f));
        if (capturing.load() && ! capBuf.empty())
        {
            int w = capWrite.load();
            for (int i = 0; i < n && w < (int) capBuf.size(); ++i, ++w)
            {
                float s = 0; for (int c = 0; c < nin; ++c) s += buffer.getSample (c, i);
                capBuf[(size_t) w] = s / (float) nin;
            }
            capWrite.store (w);
            if (w >= (int) capBuf.size()) capturing.store (false);
        }
    }
    buffer.clear();
    syncEngine (engine);

    // the clock: the DAW's when it plays, our own when PLAY is on
    double bpm = internalBpm.load(), ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) { playing = true; ppq = pos->getPpqPosition().orFallback (0.0); }
        }
    if (! playing && internalPlay.load()) { playing = true; ppq = internalPpq; internalPpq += n / sr * bpm / 60.0; }
    if (! internalPlay.load()) internalPpq = 0;
    lastBpm.store (bpm); running.store (playing);
    engine.fx.bpm = bpm;

    struct Ev { int at; int kind; int note; bool slide; int vel; };   // kind 0 off, 1 on (line), 2 on (MIDI in), 3 off (MIDI in)
    std::vector<Ev> evs;
    juce::MidiBuffer out;
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        if (msg.isNoteOn()) evs.push_back ({ m.samplePosition, 2, msg.getNoteNumber(), false, msg.getVelocity() });
        else if (msg.isNoteOff()) evs.push_back ({ m.samplePosition, 3, msg.getNoteNumber(), false, 0 });
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) evs.push_back ({ m.samplePosition, 3, -1, false, 0 });
    }

    // the line, in time with the clock; SWING pushes the off-beat 16ths late by up to half a 16th
    std::shared_ptr<const knokk::Line> ln;
    { const juce::SpinLock::ScopedTryLockType l (lineLock); if (l.isLocked()) ln = line; }
    bool pattern = params.getRawParameterValue ("pattern")->load() > 0.5f;
    double swing = params.getRawParameterValue ("swing")->load() / 100.0 * 3;
    if (playing && pattern && ln && ln->ticks > 0)
    {
        double tps = bpm / 60.0 * knokk::BEAT / sr, t0 = ppq * knokk::BEAT, t1 = t0 + n * tps;
        if (lastTickEnd < 0 || std::abs (t0 - lastTickEnd) > 2)
        {
            if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), 0); }
            patNote = -1; releaseAt = -1;
        }
        struct Hit { double at; long long k; int idx; };
        std::vector<Hit> hits;
        for (long long k = (long long) std::ceil (t0 - 4); k < t1; ++k)
        {
            int idx = (int) (((k % ln->ticks) + ln->ticks) % ln->ticks);
            double at = (double) k + (idx % 12 == 6 ? swing : 0.0);
            bool fresh = lastTickEnd < 0 || std::abs (t0 - lastTickEnd) > 2 ? at >= t0 - 1e-9 : at >= t0 - 1e-9;
            if (ln->notes[(size_t) idx] != 0 && fresh && at < t1) hits.push_back ({ at, k, idx });
        }
        for (long long k = (long long) std::ceil (t0 - 1e-9); k < t1; ++k)
            if (k == releaseAt && patNote >= 0)
            {
                bool retrig = false; for (auto& h : hits) if (h.k == k) retrig = true;
                int at = std::clamp ((int) ((k - t0) / tps), 0, n - 1);
                if (! retrig) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), at); patNote = -1; releaseAt = -1; }
            }
        for (auto& h : hits)
        {
            int at = std::clamp ((int) ((h.at - t0) / tps), 0, n - 1);
            int note = ln->notes[(size_t) h.idx];
            bool sl = (ln->flags[(size_t) h.idx] & 1) != 0 && patNote >= 0;
            if (patNote >= 0 && ! sl) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), at); }
            evs.push_back ({ at, 1, note, sl, 100 });
            out.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), at);
            if (sl && patNote >= 0 && patNote != note) out.addEvent (juce::MidiMessage::noteOff (1, patNote), at);
            patNote = note; releaseAt = h.k + std::max<int> (1, ln->holds[(size_t) h.idx]);
        }
        lastTickEnd = t1;
        playTickNow.store (std::fmod (t1, (double) ln->ticks));
    }
    else
    {
        if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), 0); }
        patNote = -1; releaseAt = -1; lastTickEnd = -1;
    }

    int au = auditionNote.exchange (-1);
    if (au >= 0) { evs.push_back ({ 0, 1, au, false, 100 }); auditionPlaying = au; auditionLeft = (int) (sr * 0.6); }

    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    std::vector<float> tmpR; if (R == nullptr) { tmpR.assign ((size_t) n, 0.f); R = tmpR.data(); }
    int pos = 0; size_t e = 0;
    while (pos < n)
    {
        int next = e < evs.size() ? std::max (pos, evs[e].at) : n;
        if (next > pos) { engine.render (L + pos, R + pos, next - pos); pos = next; }
        while (e < evs.size() && evs[e].at <= pos)
        {
            const auto& v = evs[e++];
            if (v.kind == 1) engine.noteOn (v.note, v.slide, v.vel / 100.0);
            else if (v.kind == 2) { bool legatoIn = engine.playingNote() >= 0 && engine.slide > 0; engine.noteOn (v.note, legatoIn, juce::jlimit (0.2, 1.27, v.vel / 100.0)); }
            else if (v.kind == 3 && v.note < 0) engine.allOff();
            else engine.noteOff (v.note);
        }
        if (e >= evs.size() && pos < n) { engine.render (L + pos, R + pos, n - pos); pos = n; }
    }
    if (! tmpR.empty()) for (int i = 0; i < n; ++i) L[i] = (L[i] + tmpR[(size_t) i]) * .5f;
    if (auditionPlaying >= 0) { auditionLeft -= n; if (auditionLeft <= 0) { engine.noteOff (auditionPlaying); auditionPlaying = -1; } }
    float peak = buffer.getMagnitude (0, 0, n);
    meterEnv = std::max (peak, meterEnv * 0.85f); meterNow.store (meterEnv);
    midi.swapWith (out);
}

void KnokkinProcessor::setParam (const juce::String& id, float value)
{
    if (auto* prm = params.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

/// KNOKK (the desktop's NEW LINE): a new seed, the unlocked knobs rolled for the genre, then the line written.
void KnokkinProcessor::knokk (bool newSeed)
{
    if (newSeed)
    {
        seed = seed * 1664525u + 1013904223u ^ (uint32_t) juce::Time::getMillisecondCounter();
        randomizeKnobs();
    }
    writeLine();
    generated = true;
    bool locks = false; for (bool b : barLock) locks = locks || b;
    int rolled = 0; for (bool k : knobLock) if (! k) ++rolled;
    statusText = locks ? "A knokk around the locked bars"
               : rolled > 0 ? "Knokk - " + juce::String (rolled) + " unlocked knob" + (rolled == 1 ? "" : "s") + " rolled"
                            : juce::String ("Knokk - every knob is locked");
}

/// The four front knobs roll unless locked, within musical ranges bent by the genre (MainForm.RandomizeKnobs).
void KnokkinProcessor::randomizeKnobs()
{
    const auto& gr = kGenres[std::clamp (genre(), 0, kNumGenres - 1)];
    uint32_t s = seed ^ 0x9E3779B9u;
    auto next = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) (s & 0xFFFFFF) / 16777215.0; };
    if (! knobLock[0]) setParam ("rolls", (float) std::round (std::clamp ((18 + next() * 58) * gr.roll, 0.0, 100.0)));
    if (! knobLock[1]) setParam ("slide", (float) std::round (std::clamp ((next() * 46) * gr.slide, 0.0, 100.0)));
    if (! knobLock[2]) setParam ("drive", (float) std::round (std::clamp ((next() * 58) * (.55 + gr.density * .55), 0.0, 100.0)));
    if (! knobLock[3]) setParam ("density", (float) std::round (std::clamp ((16 + next() * 54) * gr.density, 0.0, 100.0)));
}

void KnokkinProcessor::writeLine()
{
    int g = genre(), k = key(), nb = bars();
    auto loop = knokk::stock (k % 12, k < 12, nb, g, shownBpm());
    knokk::Line l (nb * knokk::TPB);
    if (patMode == 1)
        l = knokk::write (loop, params.getRawParameterValue ("density")->load(), params.getRawParameterValue ("slide")->load(),
                          params.getRawParameterValue ("rolls")->load(), seed, g);
    else writeSimple (loop, l);
    finishLine (l);
    // locked bars keep exactly what they had
    auto old = currentLine();
    if (old->ticks == l.ticks)
        for (int b = 0; b < nb; ++b)
            if (barLocked (b))
                for (int t = b * knokk::TPB; t < (b + 1) * knokk::TPB && t < l.ticks; ++t)
                { l.notes[(size_t) t] = old->notes[(size_t) t]; l.flags[(size_t) t] = old->flags[(size_t) t]; l.holds[(size_t) t] = old->holds[(size_t) t]; }
    if ((int) barLock.size() != nb) barLock.resize ((size_t) nb, false);
    setLine (std::make_shared<knokk::Line> (l));
}

/// CREATIVE (one note per chord, sliding when close) and SUB (a clean sub in one of five feels), as Patterns.cs.
void KnokkinProcessor::writeSimple (const knokk::Loop& a, knokk::Line& l) const
{
    const int ticks = l.ticks;
    if (a.chords.empty()) return;
    auto chordAt = [&] (int t) { return a.chords[(size_t) std::clamp (t / knokk::BEAT, 0, (int) a.chords.size() - 1)]; };
    auto root = [&] (int pc, int nearP)
    {
        int best = 0, bd = 99;
        for (int p = rangeLow; p <= rangeHigh; ++p)
            if (((p - pc) % 12 + 12) % 12 == 0 && std::abs (p - nearP) < bd) { bd = std::abs (p - nearP); best = p; }
        return best > 0 ? best : rangeLow + ((pc - rangeLow) % 12 + 12) % 12;
    };
    int keyRoot = root (a.keyPc, rangeLow + 6);
    struct Hit { int t, len, p; bool slide; };
    std::vector<Hit> hits;
    if (patMode == 0 || subStyle == 0)
    {
        int prev = keyRoot, start = 0; auto cur = chordAt (0);
        for (int t = knokk::BEAT; t <= ticks; t += knokk::BEAT)
        {
            auto c = t < ticks ? chordAt (t) : knokk::Chord {};
            if (t < ticks && c.pc == cur.pc) continue;
            int p = patMode == 2 ? root (cur.pc, keyRoot) : root (cur.pc, prev);
            bool slide = patMode == 0 && ! hits.empty() && std::abs (p - prev) <= 7 && p != prev;
            hits.push_back ({ start, t - start, p, slide });
            prev = p; start = t; cur = c;
        }
    }
    else
    {
        int step = subStyle == 1 ? knokk::TPB : subStyle == 2 ? knokk::TPB / 2 : knokk::BEAT;
        int push = subStyle == 4 ? knokk::BEAT / 2 : 0;
        for (int t = 0; t < ticks; t += step)
        {
            int at = std::max (0, t - (t > 0 ? push : 0));
            hits.push_back ({ at, step - (subStyle == 3 || subStyle == 4 ? 4 : 0), root (chordAt (std::min (ticks - 1, t)).pc, keyRoot), false });
        }
    }
    for (auto& h : hits)
    {
        if (h.t < 0 || h.t >= ticks) continue;
        l.notes[(size_t) h.t] = (uint8_t) h.p;
        l.flags[(size_t) h.t] = (uint8_t) ((h.slide ? 1 : 0) | 2);
        l.holds[(size_t) h.t] = (uint8_t) std::clamp (std::min (h.len, ticks - h.t), 1, 255);
    }
}

/// Every line's finish (Patterns.cs Finish): onto the key's scale, into the 808 range, the octave shift, the grid.
void KnokkinProcessor::finishLine (knokk::Line& l) const
{
    int k = key(), pc = k % 12; bool minor = k < 12;
    static const int minorSet[] = { 0, 2, 3, 5, 7, 8, 10 }, majorSet[] = { 0, 2, 4, 5, 7, 9, 11 };
    auto inScale = [&] (int n) { int d = ((n - pc) % 12 + 12) % 12; for (int i = 0; i < 7; ++i) if ((minor ? minorSet : majorSet)[i] == d) return true; return false; };
    int lo = std::min (rangeLow, rangeHigh - 11), hi = std::max (rangeHigh, lo + 11);
    auto fold = [&] (int p)
    {
        if (p <= 0) return p;
        if (! inScale (p)) p = inScale (p - 1) ? p - 1 : p + 1;
        while (p > hi) p -= 12;
        while (p < lo) p += 12;
        return std::clamp (p + 12 * octShift, 1, 127);
    };
    for (auto& n : l.notes) if (n) n = (uint8_t) fold (n);
    static const int quant[] = { 0, 6, 12, 24, 96 };
    int q = quant[std::clamp (quantIndex, 0, 4)];
    if (q <= 6) return;
    knokk::Line o (l.ticks);
    for (int t = 0; t < l.ticks; ++t)
    {
        if (! l.notes[(size_t) t]) continue;
        int s2 = std::min (l.ticks - 1, (int) std::round (t / (double) q) * q);
        int hold = l.holds[(size_t) t] > 0 ? l.holds[(size_t) t] : q;
        int len = std::min (std::max (q / 2, (int) std::round (hold / (double) q) * q), l.ticks - s2);
        if (o.notes[(size_t) s2] && o.holds[(size_t) s2] >= len) continue;
        o.notes[(size_t) s2] = l.notes[(size_t) t]; o.flags[(size_t) s2] = (uint8_t) ((l.flags[(size_t) t] & 1) | 2); o.holds[(size_t) s2] = (uint8_t) std::clamp (len, 1, 255);
    }
    l = o;
}

void KnokkinProcessor::rewrite()
{
    if (! generated) return;
    writeLine();
}

void KnokkinProcessor::toggleBarLock (int b)
{
    if ((int) barLock.size() < bars()) barLock.resize ((size_t) bars(), false);
    if (b < 0 || b >= (int) barLock.size()) return;
    barLock[(size_t) b] = ! barLock[(size_t) b];
    statusText = barLock[(size_t) b] ? "Bar " + juce::String (b + 1) + " is locked: KNOKK and the knobs leave it as it is" : "Bar " + juce::String (b + 1) + " is unlocked again";
}

/// RESET on the front: knobs, tail, volume, paint and body back to the start, bar locks off, the line emptied.
void KnokkinProcessor::resetFront()
{
    internalPlay.store (false);
    setParam ("rolls", 30); setParam ("slide", 0); setParam ("drive", 0); setParam ("density", 40);
    setParam ("tail", 100); setParam ("volume", 0);
    body = -1; paint = 0;
    std::fill (barLock.begin(), barLock.end(), false);
    internalBpm.store (kGenres[std::clamp (genre(), 0, kNumGenres - 1)].typical);
    clearLine();
    statusText = "Reset: knobs, paint and body back to the start, the line is empty";
}

void KnokkinProcessor::setBars (int choice)
{
    choice = std::clamp (choice, 0, 6);
    setParam ("bars", (float) choice);
    int nb = barChoices[choice], ticks = nb * knokk::TPB;
    auto old = currentLine();
    auto l = std::make_shared<knokk::Line> (ticks);
    bool blank = old->empty();
    if (! blank && old->ticks > 0)
        for (int t = 0; t < ticks; ++t)
        {
            if (t >= old->ticks && ticks <= old->ticks) break;
            int s = t % old->ticks;
            l->notes[(size_t) t] = old->notes[(size_t) s]; l->flags[(size_t) t] = old->flags[(size_t) s]; l->holds[(size_t) t] = old->holds[(size_t) s];
        }
    barLock.resize ((size_t) nb, false);
    setLine (l);
    statusText = juce::String (nb) + (nb == 1 ? " bar" : " bars") + (blank ? "" : ticks > old->ticks ? " - the line repeats to fill them" : " - the first bars are kept");
}

/// Wear a genre: the tempo moves to where it lives (a lesson as much as a setting); a written line is written again.
void KnokkinProcessor::pickGenre (int g, const juce::String& how)
{
    g = std::clamp (g, 0, kNumGenres - 1);
    setParam ("genre", (float) g);
    const auto& gr = kGenres[g];
    juce::String tempo;
    if (running.load())
    {
        double b = lastBpm.load();
        bool half = b * 2 >= gr.lo && b * 2 <= gr.hi, dbl = b / 2 >= gr.lo && b / 2 <= gr.hi;
        tempo = b >= gr.lo && b <= gr.hi ? "your DAW's " + juce::String (b, 0) + " BPM fits"
              : half ? "your DAW's " + juce::String (b, 0) + " BPM works as half-time"
              : dbl ? "your DAW's " + juce::String (b, 0) + " BPM works as double-time"
              : "your DAW is at " + juce::String (b, 0) + " BPM, outside " + gr.name + "'s usual range";
    }
    else { internalBpm.store (gr.typical); tempo = "tempo set to " + juce::String (gr.typical) + " BPM"; }
    rewrite();
    statusText = how + gr.name + ": " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM, " + tempo;
}

juce::String KnokkinProcessor::patternStatus() const
{
    static const char* subs[] = { "HOLD", "BARS", "HALF", "BEATS", "PUSH" };
    static const char* q[] = { "OFF", "1/16", "1/8", "1/4", "BAR" };
    juce::String s = patMode == 0 ? "CREATIVE: one 808 note per chord" : patMode == 2 ? juce::String ("SUB - ") + subs[subStyle] + ": a clean sub under the chords" : "COMPLEX: the full genre pattern";
    return s + " - grid " + q[quantIndex] + " - 808 range " + juce::String (knokk::noteName (rangeLow % 12)) + juce::String (rangeLow / 12 - 1) + " to " + juce::String (knokk::noteName (rangeHigh % 12)) + juce::String (rangeHigh / 12 - 1) + " - oct " + (octShift > 0 ? "+" : "") + juce::String (octShift);
}

void KnokkinProcessor::clearLine()
{
    int bars = barChoices[std::clamp ((int) params.getRawParameterValue ("bars")->load(), 0, 6)];
    auto l = std::make_shared<knokk::Line> (bars * knokk::TPB);
    { const juce::SpinLock::ScopedLockType lk (lineLock); line = l; }
    barLock.resize ((size_t) bars, false);
    generated = false;
    statusText = "Line cleared";
}

juce::File KnokkinProcessor::tempFile (const juce::String& kind, const juce::String& ext) const
{
    int g = genre(); int key = (int) params.getRawParameterValue ("key")->load();
    auto name = "KNOKKIN " + kind + " " + juce::String (kGenres[g].name) + " " + keyNames()[key] + " " + juce::String ((int) std::round (lastBpm.load())) + " BPM";
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::File::createLegalFileName (name.replace ("?", "").trim()) + ext);
}

juce::File KnokkinProcessor::writeMidiFile()
{
    auto bytes = knokk::midiFile (*currentLine(), lastBpm.load());
    auto f = tempFile ("line", ".mid");
    f.replaceWithData (bytes.data(), bytes.size());
    return f;
}

static bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double rate)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, (unsigned) b.getNumChannels(), 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

juce::File KnokkinProcessor::writeWavFile()
{
    // the line through a copy of the engine, offline at 44.1 kHz: one loop plus a second for the tail and effects
    auto ln = currentLine();
    const double rate = 44100, bpm = lastBpm.load();
    knokk::Engine e; e.bank = &bank(); syncEngine (e); e.prepare (rate); e.fx.bpm = bpm;
    double spt = rate * 60.0 / bpm / knokk::BEAT, swing = params.getRawParameterValue ("swing")->load() / 100.0 * 3;
    int total = (int) (ln->ticks * spt + rate);
    juce::AudioBuffer<float> b (2, total); b.clear();
    struct Ev { int at; int kind; int note; bool slide; };
    std::vector<Ev> evs; int cur = -1;
    for (int t = 0; t < ln->ticks; ++t)
    {
        int nn = ln->notes[(size_t) t]; if (nn == 0) continue;
        int at = (int) ((t + (t % 12 == 6 ? swing : 0)) * spt);
        bool sl = (ln->flags[(size_t) t] & 1) && cur >= 0;
        evs.push_back ({ at, 1, nn, sl });
        evs.push_back ({ (int) ((t + std::max<int> (1, ln->holds[(size_t) t])) * spt), 0, nn, false });
        cur = nn;
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& c) { return a.at != c.at ? a.at < c.at : a.kind < c.kind; });
    int pos = 0;
    for (auto& v : evs)
    {
        int at = std::clamp (v.at, 0, total);
        if (at > pos) { e.render (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, at - pos); pos = at; }
        if (v.kind == 1) e.noteOn (v.note, v.slide, 1.0); else e.noteOff (v.note);
    }
    if (pos < total) e.render (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, total - pos);
    auto f = tempFile ("audio", ".wav");
    writeWav (f, b, rate);
    return f;
}

juce::File KnokkinProcessor::writeSoundFile()
{
    const auto& s = bank()[(size_t) std::clamp ((int) params.getRawParameterValue ("sound")->load(), 0, (int) bank().size() - 1)];
    juce::AudioBuffer<float> b (1, (int) s.data.size());
    b.copyFrom (0, 0, s.data.data(), (int) s.data.size());
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::File::createLegalFileName ("KNOKKIN " + juce::String (s.category) + " " + juce::String (s.name)) + ".wav");
    writeWav (f, b, knokk::kBankRate);
    return f;
}

// ------------------------------------------------------------------------------------------------ capture

void KnokkinProcessor::startCapture()
{
    capWrite.store (0); capturing.store (true);
    statusText = hasInput() ? "Capturing what comes into KNOKKIN... press STOP when it has played" :
                              "Nothing comes into KNOKKIN: route a track to its side-chain input, or drop a WAV on Neural Note";
}

void KnokkinProcessor::stopCapture()
{
    capturing.store (false);
    int n = capWrite.load();
    float peak = 0; for (int i = 0; i < n; ++i) peak = std::max (peak, std::abs (capBuf[(size_t) i]));
    if (n < sr * 1 || peak < 0.003f) { statusText = peak < 0.003f ? "Nothing was heard: play the audio into KNOKKIN while capturing" : "That was too short: capture at least a second"; return; }
    {
        const juce::ScopedLock sl (nnLock);
        nnAudio.assign (capBuf.begin(), capBuf.begin() + n); nnRate = sr; nnFrames = 0; nnNotes.clear();
        float g = 0.9f / peak; for (auto& v : nnAudio) v *= g;
    }
    nnSourceName = "Capture";
    statusText = "Captured " + juce::String (n / sr, 1) + " s - transcribing...";
    transcribe();
}

// ------------------------------------------------------------------------------------------------ NEURAL NOTE

bool KnokkinProcessor::loadAudioFile (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples <= 0) { statusText = "Couldn't read " + f.getFileName(); return false; }
    int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 600));
    juce::AudioBuffer<float> b ((int) r->numChannels, len);
    r->read (&b, 0, len, 0, true, true);
    std::vector<float> mono ((size_t) len);
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < len; ++i) mono[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
    {
        const juce::ScopedLock sl (nnLock);
        nnAudio = std::move (mono); nnRate = r->sampleRate; nnFrames = 0; nnNotes.clear();
    }
    nnSourceName = f.getFileNameWithoutExtension();
    statusText = "Loaded " + f.getFileName() + " - transcribing...";
    transcribe();
    return true;
}

void KnokkinProcessor::transcribe()
{
    if (nnBusy.load()) return;
    if (! knokk::Neural::get().available()) { statusText = "Neural Note is off: " + knokk::Neural::get().problem(); return; }
    std::vector<float> a; double rate;
    { const juce::ScopedLock sl (nnLock); a = nnAudio; rate = nnRate; }
    if (a.empty()) { statusText = "Nothing to transcribe yet: CAPTURE or drop a WAV"; return; }
    if (nnThread && nnThread->joinable()) nnThread->join();
    nnBusy.store (true); nnCancel.store (false); nnProgress.store (0);
    auto settings = nnSettings;
    nnThread = std::make_unique<std::thread> ([this, a = std::move (a), rate, settings]
    {
        auto a22 = knokk::Neural::resample (a, rate);
        std::vector<float> note, onset; int frames = 0;
        bool done = knokk::Neural::get().posteriors (a22, note, onset, frames, &nnProgress, &nnCancel);
        if (done)
        {
            auto notes = knokk::Neural::toNotes (note, onset, frames, settings);
            const juce::ScopedLock sl (nnLock);
            nnNote = std::move (note); nnOnset = std::move (onset); nnFrames = frames; nnNotes = std::move (notes);
            nnStatus = "Neural Note found " + juce::String ((int) nnNotes.size()) + " notes in " + juce::String (a.size() / rate, 1) + " s";
        }
        else { const juce::ScopedLock sl (nnLock); nnStatus = nnCancel.load() ? "Transcription cancelled" : "Neural Note couldn't run: " + knokk::Neural::get().problem(); }
        nnBusy.store (false);
    });
}

void KnokkinProcessor::renote()
{
    const juce::ScopedLock sl (nnLock);
    if (nnFrames > 0) nnNotes = knokk::Neural::toNotes (nnNote, nnOnset, nnFrames, nnSettings);
}

std::vector<knokk::NeuralNote> KnokkinProcessor::neuralNotes (bool bassOnly) const
{
    const juce::ScopedLock sl (nnLock);
    return bassOnly ? knokk::Neural::lowestVoice (nnNotes) : nnNotes;
}

void KnokkinProcessor::neuralToLine (bool bassOnly)
{
    auto notes = neuralNotes (bassOnly);
    if (notes.empty()) { statusText = "Nothing transcribed yet"; return; }
    notesToLine (notes, "Neural Note line");
}

void KnokkinProcessor::notesToLine (const std::vector<knokk::NeuralNote>& notesIn, const juce::String& what)
{
    auto sorted = notesIn;
    std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    auto notes = knokk::Neural::lowestVoice (sorted);
    if (notes.empty()) { statusText = "No notes in it"; return; }
    generated = false;
    double bpm = lastBpm.load(), tps = bpm / 60.0 * knokk::BEAT;
    double end = 0; for (auto& n : notes) end = std::max (end, n.end);
    int needBars = (int) std::ceil (end * tps / knokk::TPB), choice = 6;
    for (int i = 0; i < 7; ++i) if (barChoices[i] >= needBars) { choice = i; break; }
    int bars = barChoices[choice], ticks = bars * knokk::TPB;
    if (auto* prm = params.getParameter ("bars")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) choice));
    auto l = std::make_shared<knokk::Line> (ticks);
    for (auto& n : notes)
    {
        int t = (int) std::round (n.start * tps / 3) * 3, len = std::max (3, (int) std::round ((n.end - n.start) * tps / 3) * 3);
        if (t < 0 || t >= ticks) continue;
        int p = n.pitch; while (p > knokk::HIGH + 12) p -= 12; while (p < knokk::LOW) p += 12;   // into the 808's register
        l->notes[(size_t) t] = (uint8_t) p; l->flags[(size_t) t] = 2; l->holds[(size_t) t] = (uint8_t) std::min (255, len);
    }
    setLine (l);
    barLock.assign ((size_t) bars, false);
    int stops = 0; for (auto v : l->notes) if (v) ++stops;
    statusText = what + ": " + juce::String (stops) + " stops over " + juce::String (bars) + " bars at " + juce::String ((int) std::round (bpm)) + " BPM";
}

juce::File KnokkinProcessor::writeNeuralMidi (bool bassOnly)
{
    auto notes = neuralNotes (bassOnly);
    double bpm = lastBpm.load(); const int ppq = 96;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / bpm)), 0);
    for (auto& n : notes)
    {
        double a = n.start * bpm / 60 * ppq, b = std::max (a + 1, n.end * bpm / 60 * ppq);
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) juce::jlimit (1, 127, (int) std::round (n.amp * 127))), a);
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), b);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (ppq); mf.addTrack (seq);
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::File::createLegalFileName ("KNOKKIN neural " + nnSourceName + (bassOnly ? " bass" : " all")) + ".mid");
    f.deleteFile();
    if (auto os = f.createOutputStream()) mf.writeTo (*os);
    return f;
}

// ------------------------------------------------------------------------------------------------ state

void KnokkinProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = params.copyState();
    auto l = currentLine();
    juce::MemoryBlock mb;
    mb.append (l->notes.data(), l->notes.size()); mb.append (l->flags.data(), l->flags.size()); mb.append (l->holds.data(), l->holds.size());
    state.setProperty ("line", mb.toBase64Encoding(), nullptr);
    state.setProperty ("ticks", l->ticks, nullptr);
    state.setProperty ("seed", (juce::int64) seed, nullptr);
    juce::String kl, bl; for (bool b : knobLock) kl << (b ? "1" : "0"); for (bool b : barLock) bl << (b ? "1" : "0");
    state.setProperty ("knoblock", kl, nullptr); state.setProperty ("barlock", bl, nullptr);
    state.setProperty ("body", body, nullptr); state.setProperty ("paint", paint, nullptr); state.setProperty ("generated", generated, nullptr);
    state.setProperty ("bpm", internalBpm.load(), nullptr);
    state.setProperty ("pattern", juce::String (patMode) + "," + juce::String (subStyle) + "," + juce::String (quantIndex) + "," + juce::String (octShift) + ","
                                  + juce::String (rangeLow) + "," + juce::String (rangeHigh) + "," + juce::String (nameStyle), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void KnokkinProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    int ticks = state.getProperty ("ticks", 0);
    juce::MemoryBlock mb;
    if (ticks > 0 && mb.fromBase64Encoding (state.getProperty ("line").toString()) && (int) mb.getSize() == ticks * 3)
    {
        auto l = std::make_shared<knokk::Line> (ticks);
        auto* p = static_cast<const uint8_t*> (mb.getData());
        std::copy (p, p + ticks, l->notes.begin()); std::copy (p + ticks, p + 2 * ticks, l->flags.begin()); std::copy (p + 2 * ticks, p + 3 * ticks, l->holds.begin());
        const juce::SpinLock::ScopedLockType lk (lineLock); line = l;
    }
    seed = (uint32_t) (juce::int64) state.getProperty ("seed", (juce::int64) seed);
    auto kl = state.getProperty ("knoblock").toString(), bl = state.getProperty ("barlock").toString();
    for (int i = 0; i < 4 && i < kl.length(); ++i) knobLock[(size_t) i] = kl[i] == '1';
    barLock.clear(); for (int i = 0; i < bl.length(); ++i) barLock.push_back (bl[i] == '1');
    body = state.getProperty ("body", -1); paint = state.getProperty ("paint", 0); generated = state.getProperty ("generated", false);
    if (state.hasProperty ("bpm")) internalBpm.store ((double) state.getProperty ("bpm"));
    auto pat = juce::StringArray::fromTokens (state.getProperty ("pattern").toString(), ",", "");
    if (pat.size() == 7) { patMode = pat[0].getIntValue(); subStyle = pat[1].getIntValue(); quantIndex = pat[2].getIntValue(); octShift = pat[3].getIntValue();
                           rangeLow = pat[4].getIntValue(); rangeHigh = pat[5].getIntValue(); nameStyle = pat[6].getIntValue(); }
    for (auto id : { "line", "ticks", "seed", "knoblock", "barlock", "body", "paint", "generated", "bpm", "pattern" }) state.removeProperty (id, nullptr);
    params.replaceState (state);
}

juce::AudioProcessorEditor* KnokkinProcessor::createEditor() { return new KnokkinEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KnokkinProcessor(); }
