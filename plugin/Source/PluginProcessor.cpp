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
        // each effect's own LEVEL (round 52): how loud the effect is in the sound, 100% = as set
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fx" + String (i) + "lvl", 1 }, nm + " Level", NormalisableRange<float> (0, 150, 1), 100.f));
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

static std::atomic<int> liveInstances { 0 };

KnokkinProcessor::KnokkinProcessor() : AudioProcessor (buses()), params (*this, nullptr, "KNOKKIN", layout())
{
    ++liveInstances;
    engine.bank = &bank();
    line = std::make_shared<knokk::Line> (8 * knokk::TPB);   // a new plug-in opens with an empty line, ready to KNOKK
    internalBpm.store (kGenres[std::clamp (genre(), 0, kNumGenres - 1)].typical);
    barLock.assign (8, false);
    statusText = "Empty line: press KNOKK, play MIDI from your DAW, or CAPTURE a loop for Knokk Finder";
    nnSettings.lowKey = 21; nnSettings.highKey = 48;
    knokk::UserSounds::get().ensureLoaded();   // YOUR SOUNDS are read in the background too
    body = loadCarPick();   // the car the person picked last (a session's own car replaces it when it loads)
    startTimerHz (4);
    knokk::KitLibrary::get().ensureLoaded();   // the person's MIDI kits are read in the background   // Knokk Finder listens to the low end only (up to C3)
}

KnokkinProcessor::~KnokkinProcessor()
{
    nnCancel.store (true);
    if (nnThread && nnThread->joinable()) nnThread->join();
    // the last KNOKKIN closing: stop the kit reader and let go of the finder's engine here, on the host's thread,
    // so nothing is left to do while the DLL unloads (that's where FL Studio hung on exit)
    stopTimer();
    if (--liveInstances == 0)
    {
        knokk::UserSounds::get().shutdown();
        knokk::KitLibrary::get().shutdown();
        knokk::Neural::get().shutdown();
    }
}

int KnokkinProcessor::genre() const { return (int) params.getRawParameterValue ("genre")->load(); }

bool KnokkinProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void KnokkinProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; engine.prepare (sampleRate);
    lastTickEnd = -1; releaseAt = -1; patNote = -1;
    capBuf.assign ((size_t) (sampleRate * 60), 0.f);   // a minute of capture
    evBuf.reserve (1024); hitBuf.reserve (512); outBuf.ensureSize (8192); monoBuf.assign ((size_t) std::max (4096, samplesPerBlock * 2), 0.f);
}

void KnokkinProcessor::syncEngine (knokk::Engine& e) const
{
    auto P = [this] (const char* id) { return (double) params.getRawParameterValue (id)->load(); };
    int us = userSound.load();
    e.sound = us >= 0 ? knokk::kUserSound + us : (int) P ("sound"); e.slide = P ("slide"); e.drive = P ("drive"); e.tail = P ("tail"); e.volumeDb = P ("volume");
    e.unison = (int) P ("unison"); e.detune = P ("detune"); e.spread = P ("spread"); e.uniLevel = P ("unilevel");
    e.dragon = P ("growl"); e.subLevel = P ("sub"); e.fm = P ("fm") / 100; e.cutoff = P ("cutoff") / 100; e.reso = P ("reso") / 100;
    e.attack = P ("attack") / 1000; e.decay = std::max (.005, P ("decay") / 1000); e.sustain = P ("sustain") / 100; e.release = std::max (.001, P ("release") / 1000);
    e.filterType = (int) P ("filter"); e.legato = (int) P ("legato");
    const auto& defs = knokk::FxRack::paramDefs();
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        juce::String id = "fx" + juce::String (i);
        e.fx.on[i] = params.getRawParameterValue (id)->load() > 0.5f;
        e.fx.lvl[i] = params.getRawParameterValue (id + "lvl")->load() / 100.0;
        for (size_t j = 0; j < defs[(size_t) i].size(); ++j) e.fx.p[i][j] = params.getRawParameterValue (id + "p" + juce::String ((int) j))->load();
    }
}

void KnokkinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    // the clock: the DAW's when it plays, our own when PLAY is on
    double bpm = internalBpm.load(), ppq = 0; bool playing = false, dawPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) { playing = dawPlaying = true; ppq = pos->getPpqPosition().orFallback (0.0); }
        }
    // the DAW leads: when it stops after playing, KNOKKIN stops with it (its own PLAY too)
    if (wasDawPlaying && ! dawPlaying) internalPlay.store (false);
    wasDawPlaying = dawPlaying;
    if (double pf = playFromPpq.exchange (-1); pf >= 0) { internalPpq = pf; lastTickEnd = -1; }
    if (! playing && internalPlay.load()) { playing = true; ppq = internalPpq; internalPpq += n / sr * bpm / 60.0; }
    if (internalPlay.load()) nowPpq.store (ppq);   // where the line is now (Ctrl+Space pauses here)
    if (! internalPlay.load() && playFromPpq.load() < 0) internalPpq = 0;
    lastBpm.store (bpm); running.store (playing);

    // CAPTURE: keep what comes in before the outputs are written over it. While the DAW plays, recording starts on
    // the next bar line, so the capture lines up with the bars and the line written from it does too.
    int nin = getTotalNumInputChannels();
    {
        int from = 0;
        if (capArmed.load())
        {
            // the computer's own sound is marked at the same moment, so either source starts on the bar line
            if (! dawPlaying) { capArmed.store (false); capturing.store (true); capWrite.store (0); capBpm.store (0); capLoopMark.store (loopbackOn ? loopback.indexAt (knokk::Loopback::now100ns()) : -1); }
            else
            {
                double barPpq = std::ceil (ppq / 4 - 1e-9) * 4, off = (barPpq - ppq) * 60.0 / bpm * sr;
                if (off < n)
                {
                    from = std::max (0, (int) off); capArmed.store (false); capturing.store (true); capWrite.store (0); capBpm.store (bpm);
                    capLoopMark.store (loopbackOn ? loopback.indexAt (knokk::Loopback::now100ns() + (long long) (from / sr * 1e7)) : -1);
                }
            }
        }
        float lvl = 0;
        for (int c = 0; c < nin; ++c) lvl = std::max (lvl, buffer.getMagnitude (c, 0, n));
        inLevel.store (std::max (lvl, inLevel.load() * 0.9f));
        if (nin > 0 && capturing.load() && ! capBuf.empty())
        {
            int w = capWrite.load();
            for (int i = from; i < n && w < (int) capBuf.size(); ++i, ++w)
            {
                float s = 0; for (int c = 0; c < nin; ++c) s += buffer.getSample (c, i);
                capBuf[(size_t) w] = s / (float) nin;
            }
            capWrite.store (w);
            if (w >= (int) capBuf.size()) capturing.store (false);
        }
    }
    buffer.clear();
    { const juce::SpinLock::ScopedTryLockType l (userLock); if (l.isLocked() && userAudio != userShared) userAudio = userShared; }
    engine.user = userAudio.get();
    syncEngine (engine);
    engine.fx.bpm = bpm;

    // kind 0 off, 1 on (line), 2 on (MIDI in), 3 off (MIDI in)
    auto& evs = evBuf; evs.clear();
    auto& out = outBuf; out.clear();
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        if (msg.isNoteOn()) evs.push_back ({ m.samplePosition, 2, midiIn (msg.getNoteNumber()), false, msg.getVelocity() });
        else if (msg.isNoteOff()) evs.push_back ({ m.samplePosition, 3, midiIn (msg.getNoteNumber()), false, 0 });
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) evs.push_back ({ m.samplePosition, 3, -1, false, 0 });
    }

    // the line, in time with the clock; SWING pushes the off-beat 16ths late by up to half a 16th
    std::shared_ptr<const knokk::Line> ln;
    { const juce::SpinLock::ScopedTryLockType l (lineLock); if (l.isLocked()) ln = line; }
    bool pattern = params.getRawParameterValue ("pattern")->load() > 0.5f && ! capturing.load() && ! capArmed.load();
    double swing = params.getRawParameterValue ("swing")->load() / 100.0 * 3;
    if (playing && pattern && ln && ln->ticks > 0)
    {
        double tps = bpm / 60.0 * knokk::BEAT / sr, t0 = ppq * knokk::BEAT, t1 = t0 + n * tps;
        if (lastTickEnd < 0 || std::abs (t0 - lastTickEnd) > 2)
        {
            if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, patNote + knokk::kMidiShift)), 0); }
            patNote = -1; releaseAt = -1;
        }
        auto& hits = hitBuf; hits.clear();
        for (long long k = (long long) std::ceil (t0 - 4); k < t1; ++k)
        {
            int idx = (int) (((k % ln->ticks) + ln->ticks) % ln->ticks);
            double at = (double) k + (idx % 12 == 6 ? swing : 0.0);
            bool fresh = lastTickEnd < 0 || std::abs (t0 - lastTickEnd) > 2 ? at >= t0 - 1e-9 : at >= t0 - 1e-9;
            if (ln->notes[(size_t) idx] != 0 && ! ln->muted (idx) && fresh && at < t1) hits.push_back ({ at, k, idx });
        }
        for (long long k = (long long) std::ceil (t0 - 1e-9); k < t1; ++k)
            if (k == releaseAt && patNote >= 0)
            {
                bool retrig = false; for (auto& h : hits) if (h.k == k) retrig = true;
                int at = std::clamp ((int) ((k - t0) / tps), 0, n - 1);
                if (! retrig) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, patNote + knokk::kMidiShift)), at); patNote = -1; releaseAt = -1; }
            }
        for (auto& h : hits)
        {
            int at = std::clamp ((int) ((h.at - t0) / tps), 0, n - 1);
            int note = ln->notes[(size_t) h.idx];
            bool sl = (ln->flags[(size_t) h.idx] & 1) != 0 && patNote >= 0;
            const int M = knokk::kMidiShift;   // MIDI out sits in the exported octave (on key in FL Studio)
            if (patNote >= 0 && ! sl) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, patNote + M)), at); }
            int vel = ln->vel (h.idx);
            evs.push_back ({ at, 1, note, sl, vel, ln->pan (h.idx) });
            out.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, note + M), (juce::uint8) juce::jlimit (1, 127, vel)), at);
            if (sl && patNote >= 0 && patNote != note) out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, patNote + M)), at);
            patNote = note; releaseAt = h.k + std::max<int> (1, ln->holds[(size_t) h.idx]);
        }
        // slide notes, FL Studio's way (round 63): where one starts, the 808 that's sounding glides to its pitch over
        // the slide note's length and stays there until the note ends; out as MIDI as FL writes slide notes
        for (long long k = (long long) std::ceil (t0 - 1e-9); k < t1; ++k)
        {
            int idx = (int) (((k % ln->ticks) + ln->ticks) % ln->ticks);
            int s = ln->slideNoteAt (idx);
            if (s < 0 || ln->muted (s) || patNote != ln->notes[(size_t) s]) continue;
            int target = ln->notes[(size_t) s] + ln->swoop (s);
            if (target < 0 || target > 127) continue;
            int at = std::clamp ((int) ((k - t0) / tps), 0, n - 1), lenT = ln->slideLen (s);
            double glide = lenT * 60.0 / std::max (40.0, bpm) / knokk::BEAT;
            evs.push_back ({ at, 4, target, false, lenT });
            out.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, target + knokk::kMidiShift), (juce::uint8) juce::jlimit (1, 127, ln->vel (s))), at);
            out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, target + knokk::kMidiShift)), std::min (n - 1, at + std::max (1, (int) (glide * sr))));
        }
        lastTickEnd = t1;
        playTickNow.store (std::fmod (t1, (double) ln->ticks));
    }
    else
    {
        if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, patNote + knokk::kMidiShift)), 0); }
        patNote = -1; releaseAt = -1; lastTickEnd = -1;
    }

    int au = auditionNote.exchange (-1);
    if (au >= 0) { evs.push_back ({ 0, 1, au, false, 100 }); auditionPlaying = au; auditionLeft = (int) (sr * 0.6); }

    std::stable_sort (evs.begin(), evs.end(), [] (const PEv& a, const PEv& b) { return a.at < b.at; });
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    bool mono = R == nullptr;
    if (mono) { if ((int) monoBuf.size() < n) monoBuf.resize ((size_t) n); std::fill (monoBuf.begin(), monoBuf.begin() + n, 0.f); R = monoBuf.data(); }
    int pos = 0; size_t e = 0;
    while (pos < n)
    {
        int next = e < evs.size() ? std::max (pos, evs[e].at) : n;
        if (next > pos) { engine.render (L + pos, R + pos, next - pos); pos = next; }
        while (e < evs.size() && evs[e].at <= pos)
        {
            const auto& v = evs[e++];
            if (v.kind == 1) engine.noteOn (v.note, v.slide, v.vel / 100.0, -1, v.pan / 64.0);
            else if (v.kind == 4) engine.slideTo (v.note, std::max (1, v.vel) * 60.0 / std::max (40.0, bpm) / knokk::BEAT);
            else if (v.kind == 2) { bool legatoIn = engine.playingNote() >= 0 && engine.slide > 0; engine.noteOn (v.note, legatoIn, juce::jlimit (0.2, 1.27, v.vel / 100.0)); }
            else if (v.kind == 3 && v.note < 0) engine.allOff();
            else engine.noteOff (v.note);
        }
        if (e >= evs.size() && pos < n) { engine.render (L + pos, R + pos, n - pos); pos = n; }
    }
    // LOOP: the captured or loaded loop plays with the line, locked to the same bars (stretched to the tempo)
    if (loopOn.load() && playing && loopBars > 0)
    {
        const juce::SpinLock::ScopedTryLockType lk (loopLock);
        if (lk.isLocked() && ! loopAudio.empty())
        {
            double tps = bpm / 60.0 * knokk::BEAT / sr, t0 = ppq * knokk::BEAT, loopTicks = (double) loopBars * knokk::TPB;
            double len = (double) loopAudio.size();
            for (int i = 0; i < n; ++i)
            {
                double ft = std::fmod (t0 + i * tps, loopTicks); if (ft < 0) ft += loopTicks;
                double sp = ft / loopTicks * len; int k = (int) sp; double fr = sp - k;
                float a = loopAudio[(size_t) std::min (k, (int) len - 1)], b = loopAudio[(size_t) std::min (k + 1, (int) len - 1)];
                float v = (float) (a + (b - a) * fr) * .6f;
                L[i] += v; R[i] += v;
            }
        }
    }
    if (mono) for (int i = 0; i < n; ++i) L[i] = (L[i] + monoBuf[(size_t) i]) * .5f;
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
        if (! patLock && ! followBeat) { static const int modes[] = { 0, 1, 3 }; patMode = modes[(seed >> 7) % 3]; }
    }
    writeLine();
    generated = true;
    remember();
    bool locks = false; for (bool b : barLock) locks = locks || b;
    int rolled = 0; for (bool k : knobLock) if (! k) ++rolled;
    if (followBeat && ! beatRhythm.hits.empty()) { statusText = "Knokk on your beat's kick (" + juce::String ((int) beatRhythm.hits.size()) + " kicks) - pattern " + historyLabel(); return; }
    if (patMode == 3 && lastKit.isNotEmpty()) { statusText = lastKit + " - pattern " + historyLabel(); return; }
    statusText = locks ? "A knokk around the locked bars"
               : rolled > 0 ? "Knokk - " + juce::String (rolled) + " unlocked knob" + (rolled == 1 ? "" : "s") + " rolled"
                            : juce::String ("Knokk - every knob is locked");
    if (lastRhythm.isNotEmpty() && (patMode == 0 || patMode == 1)) statusText << " - rhythm from " << lastRhythm;
    statusText << " - pattern " << historyLabel();
}

/// The KNOKK history: every pattern written is kept (up to 300), newest last, so UNDO on the front can bring back
/// one from 20 KNOKKs ago; KNOKK after stepping back adds the new one at the end and keeps the rest.
void KnokkinProcessor::remember()
{
    auto l = currentLine();
    if (! history.empty() && history.back() == l) { historyPos = (int) history.size() - 1; return; }
    history.push_back (l);
    if (history.size() > 300) history.erase (history.begin());
    historyPos = (int) history.size() - 1;
}

bool KnokkinProcessor::historyStep (int dir)
{
    if (history.empty()) { statusText = "No patterns yet: press KNOKK"; return false; }
    int np = historyPos + dir;
    if (np < 0) { statusText = "That's the first pattern of this session (1/" + juce::String ((int) history.size()) + ")"; return false; }
    if (np >= (int) history.size()) { statusText = "That's the newest pattern - KNOKK writes another"; return false; }
    historyPos = np;
    auto l = std::make_shared<knokk::Line> (*history[(size_t) np]);
    int nb = l->ticks / knokk::TPB;
    for (int i = 0; i < 7; ++i) if (barChoices[i] == nb) { if (auto* prm = params.getParameter ("bars")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); }
    barLock.resize ((size_t) nb, false);
    setLine (l);
    generated = false;   // a knob move doesn't write over a pattern brought back
    statusText = juce::String (dir < 0 ? "Back to" : "Forward to") + " pattern " + historyLabel() + (dir < 0 ? " - REDO goes forward again" : "");
    return true;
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
    knobSeen = { params.getRawParameterValue ("rolls")->load(), params.getRawParameterValue ("slide")->load(), params.getRawParameterValue ("density")->load() };
    int g = genre(), k = key(), nb = bars();
    auto loop = knokk::stock (k % 12, k < 12, nb, g, shownBpm());
    if (following && hasHeard && ! heardLoop.chords.empty())
    {
        // the captured song's own chords, repeated or cut to the loop's length
        loop.chords.clear();
        for (int q = 0; q < nb * 4; ++q) loop.chords.push_back (heardLoop.chords[(size_t) (q % (int) heardLoop.chords.size())]);
        loop.keyPc = heardLoop.keyPc; loop.keyMinor = heardLoop.keyMinor;
    }
    knokk::Line l (nb * knokk::TPB);
    bool usedKit = false;
    // the rhythm: a captured beat's kick when it's followed (every mode but SUB lands on it); else, for COMPLEX and
    // CREATIVE, a real rhythm from the person's MIDI kits for the genre (so it is the genre's own), else its style
    knokk::Rhythm kitR; const knokk::Rhythm* rh = nullptr;
    bool onBeat = followBeat && ! beatRhythm.hits.empty() && patMode != 2;
    lastRhythm = {};
    if (onBeat) rh = &beatRhythm;
    else if ((patMode == 0 || patMode == 1) && kitRhythm (kitR)) rh = &kitR;
    if ((patMode == 0 || patMode == 1) && ! onBeat && type808 > 0)
    {
        // an 808 TYPE chosen on the deck writes the line its way over the same chords
        l = knokk::writeType (loop, type808, seed, params.getRawParameterValue ("slide")->load());
        lastRhythm = juce::String ("808 TYPE ") + knokk::typeNames()[type808];
    }
    else if (patMode == 3 && ! onBeat && writeKit (l)) usedKit = true;
    else if (patMode == 0 || patMode == 1 || patMode == 3)   // COMPLEX: the genre's style; CREATIVE: the same rhythms with a melodic, sliding 808
        l = knokk::write (loop, params.getRawParameterValue ("density")->load(), params.getRawParameterValue ("slide")->load(),
                          params.getRawParameterValue ("rolls")->load(), seed, g, patMode == 0 ? 1 : 0, rh);
    else writeSimple (loop, l);
    // ROLLS, SLIDE and DENSITY work on every line the way they work in the original (Knobs.h): the kits, the kit
    // rhythms and the 808 TYPES too (the genre templates already use the original's rules inside write())
    if (! onBeat && patMode != 2 && (usedKit || rh == &kitR || ((patMode == 0 || patMode == 1) && type808 > 0)))
    {
        const auto& gd = kGenres[std::clamp (g, 0, kNumGenres - 1)];
        const auto* st = knokk::styleFor (g);
        lastKnobs = knokk::applyKnobs (l, loop, params.getRawParameterValue ("density")->load(), params.getRawParameterValue ("rolls")->load(),
                                       params.getRawParameterValue ("slide")->load(), seed, gd.roll, gd.slide, st == nullptr || st->slide > 0);
    }
    else lastKnobs = {};
    if (patMode != 3) lastKit = {};
    finishLine (l);
    // locked bars keep exactly what they had
    auto old = currentLine();
    if (old->ticks == l.ticks)
        for (int b = 0; b < nb; ++b)
            if (barLocked (b))
                for (int t = b * knokk::TPB; t < (b + 1) * knokk::TPB && t < l.ticks; ++t)
                l.copyTick (*old, t, t);
    if ((int) barLock.size() != nb) barLock.resize ((size_t) nb, false);
    setLine (std::make_shared<knokk::Line> (l));
}

/// A rhythm from the person's MIDI kits for this genre and sound: the hits of one of its patterns (the seed picks it,
/// so a knob move keeps it and KNOKK brings another). False when the genre has none (house, techno...).
bool KnokkinProcessor::kitRhythm (knokk::Rhythm& out)
{
    auto& lib = knokk::KitLibrary::get();
    lib.ensureLoaded();
    if (! lib.ready()) return false;
    int g = std::clamp (genre(), 0, kNumGenres - 1);
    auto keepUser = userList();
    auto list = lib.matching (kGenres[g].name, currentSound().category);
    if (list.empty()) return false;
    knokk::Rng r (seed ^ 0xB0A7u);
    auto p = lib.at (list[(size_t) std::min ((int) list.size() - 1, (int) (r.next() * list.size()))]);
    // the genre must be the pattern's own (or its family's): a trap rhythm under a house line would be wrong
    if (knokk::KitLibrary::family (p.genre) != knokk::KitLibrary::family (kGenres[g].name)) return false;
    out = {}; out.ticks = std::max (1, p.bars) * knokk::TPB;
    for (auto& n : p.notes)
        if (n.t >= 0 && n.t < out.ticks && (out.hits.empty() || out.hits.back() != n.t))
        { out.hits.push_back (n.t); out.lens.push_back (n.len); out.ivs.push_back (n.iv); out.swoops.push_back (std::clamp (n.swoop, -24, 36)); }
    if (out.hits.size() < 2) return false;
    lastRhythm = p.name;
    return true;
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
    juce::ignoreUnused (minor);
    auto steps = scaleSteps();
    auto inScale = [&] (int n) { int d = ((n - pc) % 12 + 12) % 12; return std::find (steps.begin(), steps.end(), d) != steps.end(); };
    int lo = std::min (rangeLow, rangeHigh - 11), hi = std::max (rangeHigh, lo + 11);
    auto fold = [&] (int p)
    {
        if (p <= 0) return p;
        if (! inScale (p)) p = inScale (p - 1) ? p - 1 : inScale (p + 1) ? p + 1 : inScale (p - 2) ? p - 2 : p + 2;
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
        o.swoops[(size_t) s2] = l.swoops[(size_t) t]; o.vels[(size_t) s2] = l.vels[(size_t) t]; o.pans[(size_t) s2] = l.pans[(size_t) t]; o.swoopAt[(size_t) s2] = l.swoopAt[(size_t) t]; o.swoopLen[(size_t) s2] = l.swoopLen[(size_t) t];
    }
    l = o;
}

void KnokkinProcessor::rewrite()
{
    knobSeen = { params.getRawParameterValue ("rolls")->load(), params.getRawParameterValue ("slide")->load(), params.getRawParameterValue ("density")->load() };
    if (generated) { writeLine(); return; }
    // round 64: a line of the person's own (edited, loaded, captured) answers the knobs too, as Bayse's does: they
    // work on the line as it was before the first knob move, so turning a knob back brings it back
    auto cur = currentLine();
    if (cur->empty()) return;
    if (! knobBase || knobBase->ticks != cur->ticks) knobBase = std::make_shared<knokk::Line> (*cur);
    knokk::Line l (*knobBase);
    int g = genre(), k = key();
    auto loop = knokk::stock (k % 12, k < 12, std::max (1, l.ticks / knokk::TPB), g, shownBpm());
    if (following && hasHeard && ! heardLoop.chords.empty()) { loop.keyPc = heardLoop.keyPc; loop.keyMinor = heardLoop.keyMinor; }
    const auto& gd = kGenres[std::clamp (g, 0, kNumGenres - 1)];
    const auto* st = knokk::styleFor (g);
    lastKnobs = knokk::applyKnobs (l, loop, knobSeen[2], knobSeen[0], knobSeen[1], seed, gd.roll, gd.slide, st == nullptr || st->slide > 0);
    keepKnobBase = true;
    setLine (std::make_shared<knokk::Line> (l));
    keepKnobBase = false;
}

/// ROLLS, SLIDE or DENSITY moved (the screen, the mouse wheel, the DAW's automation): the line follows at once.
void KnokkinProcessor::knobsMoved()
{
    std::array<float, 3> now { params.getRawParameterValue ("rolls")->load(), params.getRawParameterValue ("slide")->load(), params.getRawParameterValue ("density")->load() };
    if (knobSeen[0] < 0) { knobSeen = now; return; }   // the values a session opened with
    if (now != knobSeen) rewrite();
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
    body = -1; paint = 0; saveCarPick (-1);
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
            l->copyTick (*old, t, s);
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
    int snd = soundForGenre (g);
    if (userSound.load() < 0) setParam ("sound", (float) snd);   // one of YOUR SOUNDS stays loaded when the genre changes
    knokk (true);   // the whole pattern switches to one that belongs to the genre (its style, its knobs, its sound)
    statusText = how + gr.name + ": " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM, " + tempo + ", " + currentSoundName() + (patMode == 3 && lastKit.isNotEmpty() ? " - " + lastKit : juce::String());
}

juce::String KnokkinProcessor::patternStatus() const
{
    static const char* subs[] = { "HOLD", "BARS", "HALF", "BEATS", "PUSH" };
    static const char* q[] = { "OFF", "1/16", "1/8", "1/4", "BAR" };
    juce::String s = patMode == 3 ? juce::String ("MIDI KITS: patterns from your own MIDI packs (") + juce::String (knokk::KitLibrary::get().count()) + ")"
                   : patMode == 0 ? "CREATIVE: a melodic 808 on the genre's rhythms" : patMode == 2 ? juce::String ("SUB - ") + subs[subStyle] + ": a clean sub under the chords" : "COMPLEX: the full genre pattern";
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
    autoSaveMidi (bytes, "Line");
    return f;
}

/// Like a drum plug-in keeping what you used: Documents/KNOKKIN/MIDI/<YYYY-MM-DD>/KNOKKIN - <genre> - <key> - <BPM> BPM
/// - <sound> - <time>.mid. The same MIDI dragged twice is kept once.
juce::File KnokkinProcessor::autoSaveMidi (const std::vector<uint8_t>& bytes, const juce::String& what)
{
    if (bytes.empty() || ! autoSave) return {};
    if (bytes == lastSavedBytes && lastAutoSave.existsAsFile()) return lastAutoSave;
    auto now = juce::Time::getCurrentTime();
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("KNOKKIN").getChildFile ("MIDI").getChildFile (now.formatted ("%Y-%m-%d"));
    if (! dir.createDirectory()) return {};
    int g = std::clamp (genre(), 0, kNumGenres - 1);
    auto keepUser = userList();
    const auto& sound = currentSound();
    juce::String name = "KNOKKIN - " + juce::String (kGenres[g].name).replace ("?", "").trim() + " - " + keyLabel (key()) + " - " + juce::String ((int) std::round (lastBpm.load())) + " BPM - "
                      + juce::String (sound.category) + " " + juce::String (sound.name) + (what == "Line" ? juce::String() : " - " + what) + " - " + now.formatted ("%H.%M.%S");
    auto f = dir.getChildFile (juce::File::createLegalFileName (name) + ".mid");
    if (f.replaceWithData (bytes.data(), bytes.size())) { lastSavedBytes = bytes; lastAutoSave = f; }
    return f;
}

// ------------------------------------------------------------------------------------------------ YOUR SOUNDS

const knokk::Sound& KnokkinProcessor::currentSound() const
{
    int us = userSound.load();
    if (us >= 0)
    {
        const juce::SpinLock::ScopedLockType l (userLock);
        if (userShared && us < (int) userShared->size()) return (*userShared)[(size_t) us];   // the list is never changed in place, and userShared keeps it alive
    }
    return bank()[(size_t) std::clamp ((int) params.getRawParameterValue ("sound")->load(), 0, (int) bank().size() - 1)];
}

void KnokkinProcessor::chooseUserSound (int i)
{
    knokk::UserSounds::get().ensureData (i);   // a linked sound is read when it's first chosen
    refreshUserSounds();
    auto l = userList();
    if (! l || i < 0 || i >= (int) l->size()) return;
    userSound.store (i);
    statusText = "YOUR SOUNDS: " + juce::String ((*l)[(size_t) i].category) + " " + juce::String ((*l)[(size_t) i].name);
}

void KnokkinProcessor::chooseBankSound (int i)
{
    userSound.store (-1);
    setParam ("sound", (float) std::clamp (i, 0, (int) bank().size() - 1));
}

void KnokkinProcessor::refreshUserSounds()
{
    auto& lib = knokk::UserSounds::get();
    juce::String keep; int us = userSound.load();
    { auto old = userList(); if (old && us >= 0 && us < (int) old->size()) keep = juce::String ((*old)[(size_t) us].category) + "|" + juce::String ((*old)[(size_t) us].name); }
    auto now = lib.sounds();
    {
        // the list the audio thread may still hold is let go here, on the screen's thread, never there (round 63)
        const juce::SpinLock::ScopedLockType l (userLock);
        if (userShared && userShared != now) userRetired.push_back (userShared);
        userShared = now;
    }
    userSeen = lib.version.load();
    if (userPending.isNotEmpty()) { keep = userPending; }
    if (keep.isEmpty()) { if (us >= 0 && (! now || us >= (int) now->size())) userSound.store (-1); return; }
    int found = -1;
    if (now) for (int i = 0; i < (int) now->size(); ++i) if (juce::String ((*now)[(size_t) i].category) + "|" + juce::String ((*now)[(size_t) i].name) == keep) { found = i; break; }
    if (found >= 0 || ! lib.loading()) { userSound.store (found); userPending = {}; }
    if (found >= 0 && (*now)[(size_t) found].data.empty() && ! (*now)[(size_t) found].path.empty()) lib.ensureData (found);   // picked up again next timer tick
}

void KnokkinProcessor::timerCallback()
{
    if (capturing.load()) liveListen();
    if (knokk::UserSounds::get().version.load() != userSeen) refreshUserSounds();
    knobsMoved();
    deckWatch();
    {
        const juce::SpinLock::ScopedLockType l (userLock);
        if (userShared != userAudio) return;   // the audio thread hasn't taken the new list yet
    }
    for (auto it = userRetired.begin(); it != userRetired.end();) it = it->use_count() == 1 ? userRetired.erase (it) : it + 1;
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
    auto keepUser = userList();
    knokk::Engine e; e.bank = &bank(); e.user = keepUser.get(); syncEngine (e); e.prepare (rate); e.fx.bpm = bpm;
    double spt = rate * 60.0 / bpm / knokk::BEAT, swing = params.getRawParameterValue ("swing")->load() / 100.0 * 3;
    int total = (int) (ln->ticks * spt + rate);
    juce::AudioBuffer<float> b (2, total); b.clear();
    struct Ev { int at; int kind; int note; bool slide; int vel = 100; };
    std::vector<Ev> evs; int cur = -1;
    for (int t = 0; t < ln->ticks; ++t)
    {
        int nn = ln->notes[(size_t) t]; if (nn == 0 || ln->muted (t)) continue;
        int at = (int) ((t + (t % 12 == 6 ? swing : 0)) * spt);
        bool sl = (ln->flags[(size_t) t] & 1) && cur >= 0;
        evs.push_back ({ at, 1, nn, sl, ln->vel (t) });
        if (int sw = ln->swoop (t); sw != 0 && nn + sw >= 0 && nn + sw <= 127 && ln->slideNoteAt (t + ln->slideStart (t)) == t)
            evs.push_back ({ (int) ((t + ln->slideStart (t)) * spt), 4, nn + sw, false, ln->slideLen (t) });
        evs.push_back ({ (int) ((t + std::max<int> (1, ln->holds[(size_t) t])) * spt), 0, nn, false, 0 });
        cur = nn;
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& c) { return a.at != c.at ? a.at < c.at : a.kind < c.kind; });
    int pos = 0;
    for (auto& v : evs)
    {
        int at = std::clamp (v.at, 0, total);
        if (at > pos) { e.render (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, at - pos); pos = at; }
        if (v.kind == 1) e.noteOn (v.note, v.slide, v.vel / 100.0);
        else if (v.kind == 4) e.slideTo (v.note, std::max (1, v.vel) * 60.0 / std::max (40.0, bpm) / knokk::BEAT);
        else e.noteOff (v.note);
    }
    if (pos < total) e.render (b.getWritePointer (0) + pos, b.getWritePointer (1) + pos, total - pos);
    auto f = tempFile ("audio", ".wav");
    writeWav (f, b, rate);
    return f;
}

juce::File KnokkinProcessor::writeSoundFile()
{
    auto keepUser = userList();
    const auto& s = currentSound();
    juce::AudioBuffer<float> b (1, (int) s.data.size());
    b.copyFrom (0, 0, s.data.data(), (int) s.data.size());
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::File::createLegalFileName ("KNOKKIN " + juce::String (s.category) + " " + juce::String (s.name)) + ".wav");
    writeWav (f, b, knokk::kBankRate);
    return f;
}

// ------------------------------------------------------------------------------------------------ capture

void KnokkinProcessor::startCapture()
{
    capWrite.store (0); capLoopMark.store (-1); liveBarsDone = 0;
    // the side-chain when a track is routed into KNOKKIN, and the computer's own sound (the DAW's master out) in any
    // case: FL Studio gives an instrument no input of its own, so that's what CAPTURE listens to there
    loopbackOn = loopback.start (sr);
    capArmed.store (true);
    juce::String ears = loopbackOn ? "listening to your computer's sound" + juce::String (hasInput() ? " and the side-chain" : "")
                                   : hasInput() ? "listening to the side-chain" : "nothing to listen to (" + juce::String (loopback.problem()) + ")";
    statusText = running.load() ? "CAPTURE starts on the next bar line, " + ears + " - the 808 follows your kick bar by bar"
                                : "Capturing, " + ears + " - play your beat; STOP when it has played";
}

/// What CAPTURE has heard so far, from the bar line it started on: the side-chain when something came in through
/// it, else the computer's sound. `whole`: round to the nearest bar (at the end); else whole bars only (while listening).
std::vector<float> KnokkinProcessor::capturedSoFar (double& bpm, int& nbars, bool whole)
{
    bpm = capBpm.load() > 0 ? capBpm.load() : internalBpm.load();
    double spBar = sr * 240.0 / bpm;
    int n = capWrite.load(); float scPeak = 0;
    for (int i = 0; i < n && i < (int) capBuf.size(); ++i) scPeak = std::max (scPeak, std::abs (capBuf[(size_t) i]));
    std::vector<float> a;
    if (n > 0 && scPeak >= 0.003f) { a.assign (capBuf.begin(), capBuf.begin() + std::min (n, (int) capBuf.size())); captureSource = "the side-chain"; }
    else if (loopbackOn && capLoopMark.load() >= 0) { a = loopback.copy (capLoopMark.load()); captureSource = "your computer's sound"; }
    nbars = (int) (whole ? std::round (a.size() / spBar) : std::floor (a.size() / spBar));
    return a;
}

/// While CAPTURE runs: each finished bar, the kicks heard so far become the 808's rhythm (the line updates as it
/// listens); when the bars asked for are in (and the DAW plays), CAPTURE finishes by itself.
void KnokkinProcessor::liveListen()
{
    if (! capturing.load()) return;
    double bpm; int nb;
    auto a = capturedSoFar (bpm, nb, false);
    if (nb < 1 || nb <= liveBarsDone) return;
    liveBarsDone = nb;
    a.resize ((size_t) std::round (nb * sr * 240.0 / bpm), 0.f);
    auto bi = knokk::hearKicks (a, sr, bpm, nb, captureSource != "the side-chain" ? .25 : .09);
    int target = std::min (16, bars());
    if (bi.kick.hits.size() >= 1)
    {
        beatRhythm = bi.kick; followBeat = true;
        writeLine(); generated = true;
        statusText = "Listening to " + captureSource + ": bar " + juce::String (nb) + " - " + juce::String ((int) bi.kick.hits.size()) + " kicks, the 808 follows them"
                   + (running.load() ? " (finishes at bar " + juce::String (target) + ")" : "");
    }
    else statusText = "Listening to " + captureSource + ": bar " + juce::String (nb) + " - no kick heard yet";
    if (running.load() && nb >= target) stopCapture();
}

void KnokkinProcessor::stopCapture()
{
    bool wasArmed = capArmed.exchange (false);
    if (wasArmed) { capturing.store (false); loopback.stop(); loopbackOn = false; statusText = "Capture cancelled before it started"; return; }
    double bpm; int nb;
    auto a = capturedSoFar (bpm, nb, true);
    capturing.store (false);
    juce::String why = loopback.problem();
    loopback.stop(); loopbackOn = false;
    float peak = 0; for (float v : a) peak = std::max (peak, std::abs (v));
    if (a.size() < (size_t) sr || peak < 0.003f)
    {
        statusText = peak < 0.003f ? "Nothing was heard: play your beat while CAPTURE is on" + (why.isNotEmpty() ? " (" + why + ")" : juce::String()) : "That was too short: capture at least a second";
        return;
    }
    finishCapture (std::move (a), bpm, nb, peak);
}

/// What was captured becomes a loop as if it had been LOADed: lined up on its bar line, whole bars, then the kick
/// is followed and Knokk Finder finds the low end (the test calls this with audio of its own).
void KnokkinProcessor::finishCapture (std::vector<float> a, double bpm, int nb, float peak)
{
    nb = std::max (1, nb);
    double spBar = sr * 240.0 / bpm;
    // the delay the sound came back with (the DAW's buffer and the sound card) is found from the kicks and taken off,
    // so the captured loop starts exactly on its bar line, as a loaded file does, before Knokk Finder listens to it
    bool fromComputer = captureSource != "the side-chain";
    {
        auto pre = knokk::hearKicks (a, sr, bpm, std::max (1, nb), fromComputer ? .25 : .09);
        int shift = pre.onsets > 0 ? (int) std::round (pre.offset * sr) : 0;
        if (shift > 0 && shift < (int) a.size()) a.erase (a.begin(), a.begin() + shift);
        else if (shift < 0) a.insert (a.begin(), (size_t) -shift, 0.f);
        capDelayMs = shift * 1000.0 / sr;
    }
    a.resize ((size_t) std::round (nb * spBar), 0.f);
    float g = 0.9f / peak; for (auto& v : a) v *= g;
    {
        const juce::ScopedLock sl (nnLock);
        nnAudio = a; nnRate = sr; nnFrames = 0; nnNotes.clear();
    }
    setLoopAudio (a, sr, bpm, nb, false);   // the DAW already plays what was captured
    nnSourceName = "Capture";
    autoFollow = true;
    // the beat's kick is the 808's rhythm from now on (FOLLOW ROOTS lets it go); the line is written on it at once,
    // in the key it's in now, and again on the chords when Knokk Finder has heard them
    auto bi = knokk::hearKicks (a, sr, bpm, nb);
    int choice = 6; for (int i = 0; i < 7; ++i) if (barChoices[i] >= nb) { choice = i; break; }
    if (auto* prm = params.getParameter ("bars")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) choice));
    juce::String kicks;
    if (bi.kick.hits.size() >= 2)
    {
        beatRhythm = bi.kick; followBeat = true;
        knokk (false);
        kicks = juce::String ((int) bi.kick.hits.size()) + " kicks - the 808 follows your kick";
    }
    else kicks = "no clear kick, so the genre's rhythm is used";
    statusText = "Captured " + juce::String (nb) + (nb == 1 ? " bar" : " bars") + " from " + captureSource + " at " + juce::String ((int) std::round (bpm)) + " BPM (lined up "
               + juce::String ((int) std::round (capDelayMs)) + " ms): " + kicks + " - finding the low end...";
    transcribe();
}

void KnokkinProcessor::setLoopAudio (const std::vector<float>& a, double rate, double bpm, int bars, bool playIt)
{
    { const juce::SpinLock::ScopedLockType l (loopLock); loopAudio = a; loopRate = rate; }
    loopBpm = bpm; loopBars = bars; loopOn.store (playIt);
}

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
    // the loop's tempo: the DAW's when the loop is a whole number of bars at it, else the whole-bar tempo closest to
    // the genre's own (a 4-bar loop of 6.86 s is 140 BPM)
    double secs = len / r->sampleRate, dawBpm = lastBpm.load(), bpm = 0; int bars = 0;
    {
        double bDaw = secs * dawBpm / 240.0; int rb = (int) std::round (bDaw);
        // a loop is often exported with a tail after its last bar: whole bars at the DAW's (or KNOKKIN's) tempo
        // plus up to 1.5 s left over count as those bars
        for (double cand : { running.load() ? dawBpm : internalBpm.load(), (double) kGenres[std::clamp (genre(), 0, kNumGenres - 1)].typical })
        {
            int b = (int) std::floor (secs * cand / 240.0 + .04);
            double extra = secs - b * 240.0 / cand;
            if (bars == 0 && b >= 1 && extra > -.15 && extra <= 1.5) { bpm = cand; bars = b; }
        }
        if (bars > 0) {}
        else if (running.load() && rb >= 1 && std::abs (bDaw - rb) < .04 * rb) { bpm = dawBpm; bars = rb; }
        else
        {
            const auto& gr = kGenres[std::clamp (genre(), 0, kNumGenres - 1)];
            double best = 1e9;
            for (int b : { 1, 2, 4, 8, 16, 32 })
            {
                double t = b * 240.0 / secs;
                if (t < 60 || t > 200) continue;
                double score = std::abs (t - gr.typical) - (t >= gr.lo && t <= gr.hi ? 100 : 0);
                if (score < best) { best = score; bpm = t; bars = b; }
            }
            if (bars == 0) { bpm = dawBpm; bars = std::max (1, rb); }
        }
    }
    if (! running.load()) internalBpm.store (bpm);
    {
        const juce::ScopedLock sl (nnLock);
        // the loop is exactly its bars: the tail is cut (or a short loop padded) so it repeats in time
        nnAudio.resize ((size_t) std::max (1.0, std::round (bars * 240.0 / bpm * nnRate)), 0.f);
        setLoopAudio (nnAudio, nnRate, bpm, bars, false);   // Knokk Finder only reads it; LOOP ON plays it along
    }
    autoFollow = true;
    statusText = "Loaded " + f.getFileName() + ": " + juce::String (bars) + (bars == 1 ? " bar" : " bars") + " at " + juce::String (bpm, 1) + " BPM - finding the bass line...";
    transcribe();
    return true;
}

void KnokkinProcessor::transcribe()
{
    if (nnBusy.load()) return;
    std::vector<float> a; double rate;
    { const juce::ScopedLock sl (nnLock); a = nnAudio; rate = nnRate; }
    if (a.empty()) { statusText = "Nothing to transcribe yet: CAPTURE or drop a WAV"; return; }
    if (nnThread && nnThread->joinable()) nnThread->join();
    nnBusy.store (true); nnCancel.store (false); nnProgress.store (0);
    auto settings = nnSettings;
    nnThread = std::make_unique<std::thread> ([this, a = std::move (a), rate, settings]
    {
        if (! knokk::Neural::get().available())   // loading the engine takes a moment: never on the screen's thread
        {
            { const juce::ScopedLock sl (nnLock); nnStatus = "Knokk Finder is off: " + knokk::Neural::get().problem(); }
            nnBusy.store (false); return;
        }
        auto a22 = knokk::Neural::resample (a, rate);
        std::vector<float> note, onset; int frames = 0;
        bool done = knokk::Neural::get().posteriors (a22, note, onset, frames, &nnProgress, &nnCancel);
        if (done)
        {
            auto notes = knokk::Neural::toNotes (note, onset, frames, settings);
            const juce::ScopedLock sl (nnLock);
            nnNote = std::move (note); nnOnset = std::move (onset); nnFrames = frames; nnNotes = std::move (notes);
            nnStatus = "Heard " + juce::String ((int) nnNotes.size()) + " notes in " + juce::String (a.size() / rate, 1) + " s";
            if (autoFollow) followPending.store (true);
        }
        else { const juce::ScopedLock sl (nnLock); nnStatus = nnCancel.load() ? "Transcription cancelled" : "Knokk Finder couldn't run: " + knokk::Neural::get().problem(); }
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

void KnokkinProcessor::notesToLine (const std::vector<knokk::NeuralNote>& notesIn, const juce::String& what, double atBpm)
{
    auto sorted = notesIn;
    std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    auto notes = knokk::Neural::lowestVoice (sorted);
    if (notes.empty()) { statusText = "No notes in it"; return; }
    generated = false;
    double bpm = atBpm > 0 ? atBpm : lastBpm.load(), tps = bpm / 60.0 * knokk::BEAT;
    double end = 0; for (auto& n : notes) end = std::max (end, n.end);
    int needBars = atBpm > 0 && loopBars > 0 ? loopBars : (int) std::ceil (end * tps / knokk::TPB - 0.05), choice = 6;
    for (int i = 0; i < 7; ++i) if (barChoices[i] >= needBars) { choice = i; break; }
    int bars = barChoices[choice], ticks = bars * knokk::TPB;
    if (auto* prm = params.getParameter ("bars")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) choice));
    auto l = std::make_shared<knokk::Line> (ticks);
    const bool trip = knokk::tripletGenre (kGenres[std::clamp (genre(), 0, kNumGenres - 1)].name);
    for (auto& n : notes)
    {
        // on the grid, as Bayse puts what it hears (round 63): the 16ths, and the 1/3 beat in drill and Jersey club
        int t = knokk::gridTick (n.start * tps, trip), len = std::max (trip ? 4 : 6, knokk::gridTick (n.end * tps, trip) - t);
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
    { juce::MemoryOutputStream mo; mf.writeTo (mo); auto* d = static_cast<const uint8_t*> (mo.getData()); autoSaveMidi (std::vector<uint8_t> (d, d + mo.getDataSize()), "Knokk Finder " + nnSourceName); }
    return f;
}

const juce::StringArray& KnokkinProcessor::scaleNames()
{
    static const juce::StringArray n { "KEY'S OWN", "HARMONIC MINOR", "MELODIC MINOR", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN", "MINOR PENT", "MAJOR PENT", "BLUES", "PHRYGIAN DOM" };
    return n;
}

std::vector<int> KnokkinProcessor::scaleSteps() const
{
    switch (scaleMode)
    {
        case 1: return { 0, 2, 3, 5, 7, 8, 11 };
        case 2: return { 0, 2, 3, 5, 7, 9, 11 };
        case 3: return { 0, 2, 3, 5, 7, 9, 10 };
        case 4: return { 0, 1, 3, 5, 7, 8, 10 };
        case 5: return { 0, 2, 4, 6, 7, 9, 11 };
        case 6: return { 0, 2, 4, 5, 7, 9, 10 };
        case 7: return { 0, 1, 3, 5, 6, 8, 10 };
        case 8: return { 0, 3, 5, 7, 10 };
        case 9: return { 0, 2, 4, 7, 9 };
        case 10: return { 0, 3, 5, 6, 7, 10 };
        case 11: return { 0, 1, 4, 5, 7, 8, 10 };
        default: break;
    }
    return key() < 12 ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 };
}

/// A note's name: as the key is written (Gen.NamesFor: flats for F, Bb, Eb, Ab, Db, Gb and their relative minors), or
/// all sharps, or all flats.
juce::String KnokkinProcessor::noteSpelled (int pc) const
{
    static const char* sharps[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flats[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    pc = ((pc % 12) + 12) % 12;
    bool useFlats = spelling == 2;
    if (spelling == 0) { int k = key(), major = k < 12 ? (k % 12 + 3) % 12 : k % 12; useFlats = major == 5 || major == 10 || major == 3 || major == 8 || major == 1 || major == 6; }
    return (useFlats ? flats : sharps)[pc];
}

juce::String KnokkinProcessor::keyLabel (int k) const
{
    juce::String name = noteSpelled (k % 12);
    return name + (scaleMode == 0 ? (k < 12 ? " minor" : " major") : " " + scaleNames()[scaleMode].toLowerCase());
}

/// MIDI KITS: one of the person's own patterns for this genre and this sound (808, bass, sub, Reese, donk), its
/// rhythm, lengths and slides kept, its notes moved onto this key's home note in the 808 register, repeated or cut to
/// the loop's bars. The seed picks it, so a knob move keeps the same pattern and KNOKK brings another.
bool KnokkinProcessor::writeKit (knokk::Line& l)
{
    auto& lib = knokk::KitLibrary::get();
    lib.ensureLoaded();
    if (! lib.ready()) { lastKit = "MIDI KITS are still being read..."; return false; }
    int g = genre();
    auto keepUser = userList();
    const auto& snd = currentSound();
    auto list = lib.matching (kGenres[std::clamp (g, 0, kNumGenres - 1)].name, snd.category);
    if (list.empty()) { lastKit = juce::String ("No MIDI KITS for ") + kGenres[g].name + ": the genre's own style wrote this one"; return false; }
    knokk::Rng r (seed ^ 0x51D3u);
    auto p = lib.at (list[(size_t) std::min ((int) list.size() - 1, (int) (r.next() * list.size()))]);
    int pc = key() % 12;
    int home = 24 + pc; if (home > 33) home -= 12;   // the home note in the 808 register (A#0 to A1)
    std::vector<int> pitches; for (auto& n : p.notes) pitches.push_back (home + n.iv);
    std::sort (pitches.begin(), pitches.end());
    int shift = 0, med = pitches[pitches.size() / 2];
    while (med + shift > knokk::HIGH) shift -= 12;
    while (med + shift < knokk::LOW + 2) shift += 12;
    int patTicks = p.bars * knokk::TPB;
    for (int start = 0; start < l.ticks; start += patTicks)
        for (auto& n : p.notes)
        {
            int t = start + n.t;
            if (t >= l.ticks) break;
            l.notes[(size_t) t] = (uint8_t) std::clamp (home + n.iv + shift, 1, 127);
            l.flags[(size_t) t] = (uint8_t) ((n.slide ? 1 : 0) | 2);
            l.swoops[(size_t) t] = (int8_t) std::clamp (n.swoop, -24, 36);   // the pack's own slide note
            l.holds[(size_t) t] = (uint8_t) std::clamp (std::min (n.len, l.ticks - t), 1, 255);
        }
    lastKit = "MIDI KITS: " + p.name + " (" + p.genre + " " + p.type + ", " + juce::String ((int) std::round (p.bpm)) + " BPM) in " + keyNames()[key()];
    return true;
}

// ------------------------------------------------------------------------------------------------ the bass engine

/// What CAPTURE or LOAD heard becomes the line: the bass voice, at the loop's tempo, on the bar grid; its key is
/// found (Krumhansl profiles weighted by how long each note sounds) and its chords, one per beat, from the bass
/// note that sounds longest in that beat. KNOKK then writes the genre's patterns over those chords.
void KnokkinProcessor::followHeard() { followNotes (neuralNotes (true), true); }

/// A MIDI file (a chord progression, a melody, a bass line): its lowest voice is the bass line, at the file's tempo.
void KnokkinProcessor::findFromMidi (std::vector<knokk::NeuralNote> notes, double bpm, const juce::String& name)
{
    std::sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    if (notes.empty()) { statusText = name + " has no notes"; return; }
    double end = 0; for (auto& n : notes) end = std::max (end, n.end);
    int need = std::max (1, (int) std::ceil (end * bpm / 240.0 - .05)), bars = 64;
    for (int b : barChoices) if (b >= need) { bars = b; break; }
    loopBpm = bpm; loopBars = bars;
    if (! running.load()) internalBpm.store (bpm);
    { const juce::SpinLock::ScopedLockType l (loopLock); loopAudio.clear(); }
    loopOn.store (false);
    nnSourceName = name;
    followNotes (knokk::Neural::lowestVoice (notes), false);
}

void KnokkinProcessor::followNotes (std::vector<knokk::NeuralNote> notes, bool fromNetwork)
{
    if (notes.empty()) { statusText = "No bass line was found in it: try a louder or longer loop"; return; }
    double bpm = loopBpm > 0 ? loopBpm : shownBpm(), spb = 60.0 / bpm;
    // the network hears each note a little after it starts: the delay that puts the most notes on the 16th grid is
    // taken off every note, so the line lands on the beat
    if (fromNetwork)
    {
        double six = spb / 4, best = -1e9, bestOff = 0;
        for (double off = -0.04; off <= 0.14; off += 0.0025)
        {
            double sc = 0;
            for (auto& n : notes) { double ph = (n.start - off) / six; sc += std::cos (2 * juce::MathConstants<double>::pi * ph) * (n.end - n.start); }
            if (sc > best) { best = sc; bestOff = off; }
        }
        for (auto& n : notes) { n.start = std::max (0.0, n.start - bestOff); n.end = std::max (n.start + .01, n.end - bestOff); }
    }
    double hist[12] = {};
    double onBar[12] = {}, barTotal = 0;
    for (auto& n : notes)
    {
        int pc = ((n.pitch % 12) + 12) % 12;
        hist[pc] += (n.end - n.start) * (0.5 + n.amp);
        double barPos = std::fmod (n.start / (spb * 4), 1.0);
        if (barPos < .05 || barPos > .95) { onBar[pc] += n.start < spb * 4 ? 6 : 1; barTotal += n.start < spb * 4 ? 6 : 1; }   // the first downbeat counts most
    }
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    int bestPc = 5; bool bestMinor = true; double bestScore = -1e9;
    for (int m = 0; m < 2; ++m)
        for (int pc = 0; pc < 12; ++pc)
        {
            double sc = 0; for (int i = 0; i < 12; ++i) sc += hist[(i + pc) % 12] * (m == 0 ? mnr[i] : maj[i]);
            if (m == 0) sc *= 1.04;   // 808 music leans minor
            double total = 0; for (double h : hist) total += h;
            if (barTotal > 0) sc += total * 6 * onBar[pc] / barTotal;   // the home note lands on the bar lines
            if (sc > bestScore) { bestScore = sc; bestPc = pc; bestMinor = m == 0; }
        }
    setParam ("key", (float) (bestMinor ? bestPc : 12 + bestPc));
    int bars = loopBars > 0 ? loopBars : std::max (1, (int) std::ceil (notes.back().end / (spb * 4)));
    knokk::Loop heard; heard.bpm = bpm; heard.bars = bars; heard.keyPc = bestPc; heard.keyMinor = bestMinor;
    int prevPc = bestPc;
    for (int q = 0; q < bars * 4; ++q)
    {
        double a = q * spb, b = a + spb, most = 0; int pc = -1;
        for (auto& n : notes) { double ov = std::min (b, n.end) - std::max (a, n.start); if (ov > most) { most = ov; pc = ((n.pitch % 12) + 12) % 12; } }
        if (pc < 0) pc = prevPc;
        heard.chords.push_back ({ pc, knokk::chordMinor (bestMinor, pc - bestPc), 0 });
        prevPc = pc;
    }
    heardLoop = heard; hasHeard = true; following = true;
    notesToLine (notes, "The heard bass line", bpm);
    heardLine = std::make_shared<knokk::Line> (*currentLine());
    // KNOKK FINDER only finds the low end: what you get is a pattern idea built on it, ready in one click
    knokk (true);
    juce::String chordNames; { int last = -1, shown = 0; for (auto& c : heard.chords) if (c.pc != last && shown < 8) { chordNames << noteSpelled (c.pc) << (c.minor ? "m " : " "); last = c.pc; ++shown; } }
    statusText = "Knokk Finder: " + chordNames.trim() + " | " + keyNames()[key()] + ", " + juce::String (bars) + (bars == 1 ? " bar" : " bars") + " at " + juce::String ((int) std::round (bpm))
               + " BPM - here's a " + kGenres[std::clamp (genre(), 0, kNumGenres - 1)].name + " idea on it; KNOKK for more";
}

void KnokkinProcessor::setFollowing (bool on)
{
    if (on && ! hasHeard) { statusText = "FOLLOW BASS needs a CAPTURE or a LOADed loop first: the bass engine finds the bass line in it"; return; }
    following = on;
    if (on) { knokk (true); statusText = "Ideas on the bass line Knokk Finder found - KNOKK for more"; }
    else { followBeat = false; knokk (true); statusText = "Back to the genre's own chords and rhythm"; }
}

/// The stereo deck's RANDOM: every tone knob, the filter, legato and the nine effects rolled within musical ranges.
void KnokkinProcessor::randomDeck()
{
    if (deckLock) { statusText = "The stereo deck is locked: unlock it to roll it"; return; }
    auto& rnd = juce::Random::getSystemRandom();
    auto U = [&] (double lo, double hi) { return (float) (lo + (hi - lo) * rnd.nextDouble()); };
    auto low = [&] (double hi) { double u = rnd.nextDouble(); return (float) (u * u * hi); };   // mostly small
    setParam ("unison", (float) (rnd.nextDouble() < .55 ? 1 : 2 + rnd.nextInt (4)));
    setParam ("detune", std::round (U (4, 34))); setParam ("spread", std::round (U (25, 95))); setParam ("unilevel", std::round (U (45, 100)));
    setParam ("growl", std::round (low (65))); setParam ("sub", std::round (low (60))); setParam ("fm", std::round (low (35)));
    const auto& gr = kGenres[std::clamp (genre(), 0, kNumGenres - 1)];
    setParam ("swing", (float) juce::jlimit (0, 100, gr.swing + rnd.nextInt (11) - 5));
    int ft = rnd.nextDouble() < .45 ? 0 : 1 + rnd.nextInt (4);
    setParam ("filter", (float) ft);
    setParam ("cutoff", std::round (ft == 0 ? 100.f : U (45, 95))); setParam ("reso", std::round (low (55)));
    setParam ("legato", (float) rnd.nextInt (3));
    setParam ("attack", std::round (low (18))); setParam ("decay", std::round (U (160, 1400))); setParam ("sustain", std::round (U (45, 100))); setParam ("release", std::round (U (6, 160)));
    int on = 0;
    const auto& defs = knokk::FxRack::paramDefs();
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        bool fxOn = rnd.nextDouble() < (i >= knokk::FxRack::kQuake ? .18 : i >= 6 ? .4 : .22);
        setParam ("fx" + juce::String (i), fxOn ? 1.f : 0.f); if (fxOn) ++on;
        for (size_t j = 0; j < defs[(size_t) i].size(); ++j) setParam ("fx" + juce::String (i) + "p" + juce::String ((int) j), std::round (U (.15, .85) * 100) / 100);
    }
    statusText = "Stereo deck rolled: " + juce::String ((int) params.getRawParameterValue ("unison")->load()) + " voice(s), " + juce::String (on) + " effect" + (on == 1 ? "" : "s") + " on";
}

/// The sound that suits a genre: its section and the bank's sounds made for that style.
int KnokkinProcessor::soundForGenre (int g) const
{
    struct Pick { const char* genre; const char* section; std::initializer_list<const char*> words; };
    static const Pick picks[] = {
        { "Hip Hop", "808", { "Boulder", "Bedrock", "Concrete", "Granite" } }, { "West Coast", "BASS", { "Funk Synth", "Rubber Band", "Acid Line", "Ladder Saw" } },
        { "Trap", "808", { "Boulder", "Quarry", "Tectonic", "Seismic", "Aftershock", "Furnace" } }, { "Drill", "808", { "Undertow", "Riptide", "Long Haul", "Slate", "Landslide" } },
        { "Phonk", "808", { "Magma Core", "Furnace", "Oxblood", "Iron Horn" } }, { "R&B", "SUB", { "Sub Warm", "Sub Sine", "Sub Pressure" } },
        { "Pop", "BASS", { "Round Body", "Pulse Pluck", "Analog Saw", "Rubber Band" } }, { "House", "BASS", { "House Organ", "Organ Floor", "Deep Sine" } },
        { "Tech House", "BASS", { "Garage Bounce", "FM Punch", "Acid Line" } }, { "Techno", "BASS", { "Acid Line", "Distorted Saw", "Rolling Trance" } },
        { "Trance", "BASS", { "Rolling Trance", "Ladder Saw", "Analog Saw" } }, { "Drum & Bass", "REESE", { "Reese Classic", "Reese Neuro", "Reese Dark", "Reese Tear" } },
        { "Dubstep", "REESE", { "Reese Neuro", "Reese Tear", "Reese Grit" } }, { "Future Bass", "BASS", { "Analog Saw", "Fat Pulse", "Wide Drift" } },
        { "Jersey Club", "808", { "Bull Run", "Eightfold", "Gravel", "Flint" } }, { "Garage", "SUB", { "Sub Short", "Sub Warm" } },
        { "Grime", "BASS", { "Grime Square", "Square Knock" } }, { "Afrobeats", "BASS", { "Pulse Pluck", "Velvet Finger", "Round Body" } },
        { "Dancehall", "SUB", { "Sub Sine", "Sub Short", "Sub Driven" } }, { "Reggaeton", "808", { "Concrete", "Bedrock", "Gravel" } },
        { "Latin", "BASS", { "Velvet Finger", "Round Body", "Slap Pluck" } }, { "Funk", "BASS", { "Slap Pluck", "Funk Synth", "Rubber Band" } },
        { "Disco", "BASS", { "Slap Pluck", "Fretless", "Funk Synth" } }, { "Soul", "BASS", { "Fretless", "Velvet Finger", "Neo Keys Bass" } },
        { "Gospel", "BASS", { "Neo Keys Bass", "Fretless", "Organ Floor" } }, { "Jazz", "BASS", { "Fretless", "Velvet Finger" } },
        { "Lo-Fi", "BASS", { "Round Body", "Triangle Sub", "Deep Sine" } }, { "Ambient", "SUB", { "Sub Sine", "Sub Triangle", "Sub Deep" } },
        { "Rock & Metal", "BASS", { "Distorted Saw", "Square Knock" } }, { "Country", "BASS", { "Velvet Finger", "Fretless", "Pulse Pluck" } },
        { "Synthwave", "BASS", { "Analog Saw", "Fat Pulse", "Ladder Saw" } }, { "Rage", "808", { "Magma Core", "Furnace", "Avalanche", "Sinkhole" } },
        { "Plugg", "808", { "Long Haul", "Marble", "Onyx", "Quartz" } }, { "Detroit", "808", { "Flint", "Gravel", "Concrete", "Iron Horn" } },
        { "Boom Bap", "BASS", { "Round Body", "Deep Sine", "Dub Sub" } }, { "Baton Rouge", "808", { "Avalanche", "Fault Line", "Magma Core", "Iron Horn", "Furnace" } },   // long, distorted 808s that glide (round 53)
        { "Memphis", "808", { "Oxblood", "Furnace", "Iron Horn", "Gravel" } },   // dark, heavy Memphis 808s (round 63)
    };
    const auto& b = bank();
    std::string name = kGenres[std::clamp (g, 0, kNumGenres - 1)].name;
    for (auto& p : picks)
    {
        if (name != p.genre) continue;
        std::vector<int> hits, section;
        for (int i = 0; i < (int) b.size(); ++i)
        {
            if (b[(size_t) i].category != p.section) continue;
            section.push_back (i);
            for (auto* w : p.words) if (b[(size_t) i].name.find (w) != std::string::npos) { hits.push_back (i); break; }
        }
        auto& from = hits.empty() ? section : hits;
        if (! from.empty()) return from[(size_t) juce::Random::getSystemRandom().nextInt ((int) from.size())];
    }
    return juce::Random::getSystemRandom().nextInt ((int) b.size());   // ??? Fusion: anything
}

// ------------------------------------------------------------------------------------------------ state

void KnokkinProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = params.copyState();
    auto l = currentLine();
    juce::MemoryBlock mb;
    mb.append (l->notes.data(), l->notes.size()); mb.append (l->flags.data(), l->flags.size()); mb.append (l->holds.data(), l->holds.size()); mb.append (l->vels.data(), l->vels.size()); mb.append (l->swoops.data(), l->swoops.size()); mb.append (l->pans.data(), l->pans.size());
    state.setProperty ("line", mb.toBase64Encoding(), nullptr);
    { juce::MemoryBlock sb; sb.append (l->swoopAt.data(), l->swoopAt.size()); sb.append (l->swoopLen.data(), l->swoopLen.size()); state.setProperty ("slides", sb.toBase64Encoding(), nullptr); }   // slide notes' own start and length (round 63)
    state.setProperty ("ticks", l->ticks, nullptr);
    state.setProperty ("seed", (juce::int64) seed, nullptr);
    juce::String kl, bl; for (bool b : knobLock) kl << (b ? "1" : "0"); for (bool b : barLock) bl << (b ? "1" : "0");
    state.setProperty ("knoblock", kl, nullptr); state.setProperty ("barlock", bl, nullptr);
    state.setProperty ("body", body, nullptr); state.setProperty ("paint", paint, nullptr); state.setProperty ("generated", generated, nullptr);
    state.setProperty ("bpm", internalBpm.load(), nullptr);
    state.setProperty ("decklock", deckLock, nullptr);
    { auto keepUser = userList(); auto& cs = currentSound(); state.setProperty ("usersound", userSound.load() >= 0 ? juce::String (cs.category) + "|" + juce::String (cs.name) : juce::String(), nullptr); }
    state.setProperty ("scale", scaleMode, nullptr); state.setProperty ("spelling", spelling, nullptr);
    state.setProperty ("pattern", juce::String (patMode) + "," + juce::String (subStyle) + "," + juce::String (quantIndex) + "," + juce::String (octShift) + ","
                                  + juce::String (rangeLow) + "," + juce::String (rangeHigh) + "," + juce::String (nameStyle), nullptr);
    state.setProperty ("patlock", patLock, nullptr);
    state.setProperty ("type808", type808, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void KnokkinProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    int ticks = state.getProperty ("ticks", 0);
    juce::MemoryBlock mb;
    if (ticks > 0 && mb.fromBase64Encoding (state.getProperty ("line").toString()) && ((int) mb.getSize() == ticks * 3 || (int) mb.getSize() == ticks * 4 || (int) mb.getSize() == ticks * 5 || (int) mb.getSize() == ticks * 6))
    {
        auto l = std::make_shared<knokk::Line> (ticks);
        auto* p = static_cast<const uint8_t*> (mb.getData());
        std::copy (p, p + ticks, l->notes.begin()); std::copy (p + ticks, p + 2 * ticks, l->flags.begin()); std::copy (p + 2 * ticks, p + 3 * ticks, l->holds.begin());
        if ((int) mb.getSize() >= ticks * 4) std::copy (p + 3 * ticks, p + 4 * ticks, l->vels.begin());
        if ((int) mb.getSize() >= ticks * 5) for (int i = 0; i < ticks; ++i) l->swoops[(size_t) i] = (int8_t) p[4 * ticks + i];
        if ((int) mb.getSize() == ticks * 6) for (int i = 0; i < ticks; ++i) l->pans[(size_t) i] = (int8_t) p[5 * ticks + i];
        juce::MemoryBlock sb;
        if (sb.fromBase64Encoding (state.getProperty ("slides").toString()) && (int) sb.getSize() == ticks * 2)
        { auto* q = static_cast<const uint8_t*> (sb.getData()); std::copy (q, q + ticks, l->swoopAt.begin()); std::copy (q + ticks, q + 2 * ticks, l->swoopLen.begin()); }
        const juce::SpinLock::ScopedLockType lk (lineLock); line = l;
    }
    seed = (uint32_t) (juce::int64) state.getProperty ("seed", (juce::int64) seed);
    auto kl = state.getProperty ("knoblock").toString(), bl = state.getProperty ("barlock").toString();
    for (int i = 0; i < 4 && i < kl.length(); ++i) knobLock[(size_t) i] = kl[i] == '1';
    barLock.clear(); for (int i = 0; i < bl.length(); ++i) barLock.push_back (bl[i] == '1');
    body = state.getProperty ("body", -1); paint = state.getProperty ("paint", 0); generated = state.getProperty ("generated", false);
    if (state.hasProperty ("bpm")) internalBpm.store ((double) state.getProperty ("bpm"));
    deckLock = state.getProperty ("decklock", false);
    userPending = state.getProperty ("usersound").toString(); userSound.store (-1);
    if (userPending.isNotEmpty()) refreshUserSounds();
    scaleMode = juce::jlimit (0, 11, (int) state.getProperty ("scale", 0)); spelling = juce::jlimit (0, 2, (int) state.getProperty ("spelling", 0));
    auto pat = juce::StringArray::fromTokens (state.getProperty ("pattern").toString(), ",", "");
    if (pat.size() == 7) { patMode = pat[0].getIntValue(); subStyle = pat[1].getIntValue(); quantIndex = pat[2].getIntValue(); octShift = pat[3].getIntValue();
                           rangeLow = pat[4].getIntValue(); rangeHigh = pat[5].getIntValue(); nameStyle = pat[6].getIntValue(); }
    patLock = (bool) state.getProperty ("patlock", true);
    type808 = juce::jlimit (0, knokk::kNumTypes - 1, (int) state.getProperty ("type808", 0));
    for (auto id : { "line", "ticks", "seed", "knoblock", "barlock", "body", "paint", "generated", "bpm", "pattern", "decklock", "scale", "spelling", "usersound", "patlock", "type808" }) state.removeProperty (id, nullptr);
    params.replaceState (state);
}

juce::AudioProcessorEditor* KnokkinProcessor::createEditor() { return new KnokkinEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KnokkinProcessor(); }

// The car the person picked, by name, shared with the desktop app (round 58: the car stays over the theme)
juce::File KnokkinProcessor::carPickFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("EightFoldAudio").getChildFile ("knokkin-car-pick.txt"); }
void KnokkinProcessor::saveCarPick (int b)
{
    carPickFile().getParentDirectory().createDirectory();
    carPickFile().replaceWithText (b >= 0 && b < (int) carBodies().size() ? carBodies()[(size_t) b].name : juce::String());
}
int KnokkinProcessor::loadCarPick()
{
    auto n = carPickFile().loadFileAsString().trim();
    for (int i = 0; i < (int) carBodies().size(); ++i) if (n.isNotEmpty() && carBodies()[(size_t) i].name == n) return i;
    return -1;
}

// ------------------------------------------------------------------------------------------------ the deck's undo

const juce::StringArray& KnokkinProcessor::deckIds()
{
    static const juce::StringArray ids = []
    {
        juce::StringArray a { "unison", "detune", "spread", "unilevel", "growl", "sub", "fm", "swing", "filter", "cutoff", "reso", "legato", "attack", "decay", "sustain", "release" };
        const auto& defs = knokk::FxRack::paramDefs();
        for (int i = 0; i < knokk::FxRack::kSlots; ++i)
        {
            juce::String id = "fx" + juce::String (i);
            a.add (id); a.add (id + "lvl");
            for (size_t j = 0; j < defs[(size_t) i].size(); ++j) a.add (id + "p" + juce::String ((int) j));
        }
        return a;
    }();
    return ids;
}

std::vector<float> KnokkinProcessor::deckNow() const
{
    std::vector<float> v; v.reserve ((size_t) deckIds().size());
    for (auto& id : deckIds()) if (auto* p = params.getRawParameterValue (id)) v.push_back (p->load()); else v.push_back (0);
    return v;
}

void KnokkinProcessor::deckApply (const std::vector<float>& v)
{
    for (int i = 0; i < deckIds().size() && i < (int) v.size(); ++i) setParam (deckIds()[i], v[(size_t) i]);
    deckSeen = deckNow(); deckMoving = false;
}

/// On the timer: a deck change that has stopped moving becomes one undo step.
void KnokkinProcessor::deckWatch()
{
    auto now = deckNow();
    if (deckSeen.empty()) { deckSeen = now; return; }
    if (now != deckSeen) { if (! deckMoving) { deckFrom = deckSeen; deckMoving = true; } deckSeen = now; deckSettle = 0; return; }
    if (deckMoving && ++deckSettle >= 2)
    {
        deckMoving = false;
        if (deckFrom != now) { deckUndoS.push_back (deckFrom); if (deckUndoS.size() > 100) deckUndoS.erase (deckUndoS.begin()); deckRedoS.clear(); }
    }
}

void KnokkinProcessor::deckUndo()
{
    deckWatch();
    if (deckMoving) { deckMoving = false; if (deckFrom != deckNow()) { deckUndoS.push_back (deckFrom); deckRedoS.clear(); } }
    if (deckUndoS.empty()) { statusText = "Nothing on the deck to undo"; return; }
    deckRedoS.push_back (deckNow());
    deckApply (deckUndoS.back()); deckUndoS.pop_back();
    statusText = "Deck: undone (" + juce::String ((int) deckUndoS.size()) + " more)";
}

void KnokkinProcessor::deckRedo()
{
    if (deckRedoS.empty()) { statusText = "Nothing on the deck to redo"; return; }
    deckUndoS.push_back (deckNow());
    deckApply (deckRedoS.back()); deckRedoS.pop_back();
    statusText = "Deck: redone";
}

/// Every deck knob, button and effect back to how KNOKKIN starts (one undo step: UNDO brings it back).
void KnokkinProcessor::deckReset()
{
    auto before = deckNow();
    for (auto& id : deckIds())
        if (auto* p = params.getParameter (id)) p->setValueNotifyingHost (p->getDefaultValue());
    auto after = deckNow();
    if (after != before) { deckUndoS.push_back (before); if (deckUndoS.size() > 100) deckUndoS.erase (deckUndoS.begin()); deckRedoS.clear(); }
    deckSeen = after; deckMoving = false;
    statusText = "Deck reset: tone, filter, ADSR and every effect as KNOKKIN starts (UNDO brings yours back)";
}