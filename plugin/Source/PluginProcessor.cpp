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
    StringArray genres; for (int i = 0; i < kNumGenres; ++i) genres.add (kGenres[i].name);
    StringArray bars; for (int b : barChoices) bars.add (String (b) + (b == 1 ? " bar" : " bars"));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "sound", 1 }, "Sound", 0, (int) bank().size() - 1, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rolls", 1 }, "Rolls", NormalisableRange<float> (0, 100, 1), 30.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "slide", 1 }, "Slide", NormalisableRange<float> (0, 100, 1), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (0, 100, 1), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "density", 1 }, "Density", NormalisableRange<float> (0, 100, 1), 40.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tail", 1 }, "Tail", NormalisableRange<float> (0, 100, 1), 100.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (-24, 6, 0.1f), 0.0f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genre", genres, 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames(), 5));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", bars, 3));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "pattern", 1 }, "Play line with DAW", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "genrelock", 1 }, "Genre lock", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "theme", 1 }, "Theme", 0, (int) pluginThemes().size() - 1, defaultTheme()));
    return { p.begin(), p.end() };
}

KnokkinProcessor::KnokkinProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "KNOKKIN", layout())
{
    engine.bank = &bank();
    line = std::make_shared<knokk::Line> (8 * knokk::TPB);   // a new plug-in opens with an empty line, ready to KNOKK
    statusText = "Empty line: press KNOKK, or play MIDI notes from your DAW";
}

int KnokkinProcessor::genre() const { return (int) params.getRawParameterValue ("genre")->load(); }

bool KnokkinProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void KnokkinProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate; engine.hostRate = sampleRate; engine.reset();
    lastTickEnd = -1; releaseAt = -1; patNote = -1;
}

void KnokkinProcessor::syncEngine()
{
    engine.sound = (int) params.getRawParameterValue ("sound")->load();
    engine.slide = params.getRawParameterValue ("slide")->load();
    engine.drive = params.getRawParameterValue ("drive")->load();
    engine.tail = params.getRawParameterValue ("tail")->load();
    engine.volumeDb = params.getRawParameterValue ("volume")->load();
}

void KnokkinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    syncEngine();

    // the clock: the DAW's when it plays, our own when PLAY is on in the standalone app
    double bpm = kGenres[std::clamp (genre(), 0, kNumGenres - 1)].typical, ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) { playing = true; ppq = pos->getPpqPosition().orFallback (0.0); }
        }
    if (! playing && internalPlay.load()) { playing = true; ppq = internalPpq; internalPpq += n / sr * bpm / 60.0; }
    if (! internalPlay.load()) internalPpq = 0;
    lastBpm.store (bpm); running.store (playing);

    struct Ev { int at; int kind; int note; bool slide; int vel; };   // kind 0 off, 1 on (pattern), 2 on (MIDI in), 3 off (MIDI in)
    std::vector<Ev> evs;
    juce::MidiBuffer out;

    // MIDI from the DAW plays the 808 straight away; overlapping notes glide when SLIDE is up
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        if (msg.isNoteOn()) evs.push_back ({ m.samplePosition, 2, msg.getNoteNumber(), false, msg.getVelocity() });
        else if (msg.isNoteOff()) evs.push_back ({ m.samplePosition, 3, msg.getNoteNumber(), false, 0 });
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) evs.push_back ({ m.samplePosition, 3, -1, false, 0 });
    }

    // the line, in time with the clock
    std::shared_ptr<const knokk::Line> ln;
    { const juce::SpinLock::ScopedTryLockType l (lineLock); if (l.isLocked()) ln = line; }
    bool pattern = params.getRawParameterValue ("pattern")->load() > 0.5f;
    if (playing && pattern && ln && ln->ticks > 0)
    {
        double tps = bpm / 60.0 * knokk::BEAT / sr, t0 = ppq * knokk::BEAT, t1 = t0 + n * tps;
        if (lastTickEnd < 0 || std::abs (t0 - lastTickEnd) > 2)   // a jump (loop, locate): let the old note go
        {
            if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), 0); }
            patNote = -1; releaseAt = -1;
        }
        for (long long k = (long long) std::ceil (t0 - 1e-9); k < t1; ++k)
        {
            int at = std::clamp ((int) ((k - t0) / tps), 0, n - 1);
            if (k == releaseAt && patNote >= 0) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), at); patNote = -1; releaseAt = -1; }
            int idx = (int) (((k % ln->ticks) + ln->ticks) % ln->ticks);
            int note = ln->notes[(size_t) idx];
            if (note == 0) continue;
            bool sl = (ln->flags[(size_t) idx] & 1) != 0 && patNote >= 0;
            if (patNote >= 0 && ! sl) { evs.push_back ({ at, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), at); }
            evs.push_back ({ at, 1, note, sl, 100 });
            out.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), at);
            if (sl && patNote >= 0 && patNote != note) out.addEvent (juce::MidiMessage::noteOff (1, patNote), at);
            patNote = note; releaseAt = k + std::max<int> (1, ln->holds[(size_t) idx]);
        }
        lastTickEnd = t1;
        playTickNow.store (std::fmod (t1, (double) ln->ticks));
    }
    else
    {
        if (patNote >= 0) { evs.push_back ({ 0, 0, patNote, false, 0 }); out.addEvent (juce::MidiMessage::noteOff (1, patNote), 0); }
        patNote = -1; releaseAt = -1; lastTickEnd = -1;
    }

    // a preview from the editor (a new sound picked)
    int au = auditionNote.exchange (-1);
    if (au >= 0) { evs.push_back ({ 0, 1, au, false, 100 }); auditionPlaying = au; auditionLeft = (int) (sr * 0.6); }

    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
    auto* L = buffer.getWritePointer (0);
    int pos = 0; size_t e = 0;
    while (pos < n)
    {
        int next = e < evs.size() ? std::max (pos, evs[e].at) : n;
        if (next > pos) { engine.render (L + pos, next - pos); pos = next; }
        while (e < evs.size() && evs[e].at <= pos)
        {
            const auto& v = evs[e++];
            if (v.kind == 1) engine.noteOn (v.note, v.slide, v.vel / 100.0);
            else if (v.kind == 2) { bool legato = engine.playingNote() >= 0 && engine.slide > 0; engine.noteOn (v.note, legato, juce::jlimit (0.2, 1.27, v.vel / 100.0)); }
            else if (v.kind == 3 && v.note < 0) engine.allOff();
            else engine.noteOff (v.note);
        }
        if (e >= evs.size() && pos < n) { engine.render (L + pos, n - pos); pos = n; }
    }
    if (auditionPlaying >= 0) { auditionLeft -= n; if (auditionLeft <= 0) { engine.noteOff (auditionPlaying); auditionPlaying = -1; } }
    for (int c = 1; c < buffer.getNumChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);
    float peak = buffer.getMagnitude (0, 0, n);
    meterEnv = std::max (peak, meterEnv * 0.85f); meterNow.store (meterEnv);
    midi.swapWith (out);
}

void KnokkinProcessor::knokk (bool newSeed)
{
    int g = genre();
    int key = (int) params.getRawParameterValue ("key")->load();
    int bars = barChoices[std::clamp ((int) params.getRawParameterValue ("bars")->load(), 0, 6)];
    double bpm = running.load() ? lastBpm.load() : kGenres[std::clamp (g, 0, kNumGenres - 1)].typical;
    if (newSeed) seed = seed * 1664525u + 1013904223u ^ (uint32_t) juce::Time::getMillisecondCounter();
    auto loop = knokk::stock (key % 12, key < 12, bars, g, bpm);
    auto l = std::make_shared<knokk::Line> (knokk::write (loop,
        params.getRawParameterValue ("density")->load(), params.getRawParameterValue ("slide")->load(),
        params.getRawParameterValue ("rolls")->load(), seed, g));
    { const juce::SpinLock::ScopedLockType lk (lineLock); line = l; }
    int stops = 0; for (auto v : l->notes) if (v) ++stops;
    statusText = juce::String (kGenres[g].name) + " in " + keyNames()[key] + " - " + juce::String (bars) + " bars, " + juce::String (stops) + " stops";
}

void KnokkinProcessor::clearLine()
{
    int bars = barChoices[std::clamp ((int) params.getRawParameterValue ("bars")->load(), 0, 6)];
    auto l = std::make_shared<knokk::Line> (bars * knokk::TPB);
    { const juce::SpinLock::ScopedLockType lk (lineLock); line = l; }
    statusText = "Line cleared";
}

juce::File KnokkinProcessor::writeMidiFile()
{
    auto l = currentLine();
    int g = genre(); int key = (int) params.getRawParameterValue ("key")->load();
    auto bytes = knokk::midiFile (*l, lastBpm.load());
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                 .getChildFile ("KNOKKIN " + juce::String (kGenres[g].name).replaceCharacters ("?&/\\", "    ").trim() + " " + keyNames()[key] + " " + juce::String ((int) std::round (lastBpm.load())) + " BPM.mid");
    f.replaceWithData (bytes.data(), bytes.size());
    return f;
}

void KnokkinProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = params.copyState();
    auto l = currentLine();
    juce::MemoryBlock mb;
    mb.append (l->notes.data(), l->notes.size()); mb.append (l->flags.data(), l->flags.size()); mb.append (l->holds.data(), l->holds.size());
    state.setProperty ("line", mb.toBase64Encoding(), nullptr);
    state.setProperty ("ticks", l->ticks, nullptr);
    state.setProperty ("seed", (juce::int64) seed, nullptr);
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
    state.removeProperty ("line", nullptr); state.removeProperty ("ticks", nullptr); state.removeProperty ("seed", nullptr);
    params.replaceState (state);
}

juce::AudioProcessorEditor* KnokkinProcessor::createEditor() { return new KnokkinEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KnokkinProcessor(); }
