// KnokkinTest: the plug-in without a DAW. Writes a line, plays it against a pretend DAW clock for eight bars,
// sends a few MIDI notes in, and saves what came out (WAV, MIDI, a picture of the screen) next to the given path.
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StageArt.h"

struct TestHead : juce::AudioPlayHead
{
    double bpm = 140, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setIsPlaying (playing); p.setPpqPosition (ppq);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

/// Load the built .vst3 the way a DAW does: scan it, make an instance, give it notes, check that sound comes out.
static int hostTest (const juce::String& path)
{
    juce::AudioPluginFormatManager fm; fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3; vst3.findAllTypesForFile (found, path);
    if (found.isEmpty()) { std::cout << "host: no plug-in found in " << path << std::endl << "FAIL" << std::endl; return 1; }
    auto& d = *found[0];
    std::cout << "host: found \"" << d.name << "\" by " << d.manufacturerName << " (" << d.pluginFormatName << ", " << (d.isInstrument ? "instrument" : "effect") << ", "
              << d.numInputChannels << " in / " << d.numOutputChannels << " out)" << std::endl;
    juce::String err;
    auto inst = fm.createPluginInstance (d, 48000, 512, err);
    if (inst == nullptr) { std::cout << "host: couldn't open it: " << err << std::endl << "FAIL" << std::endl; return 1; }
    inst->prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512); float peak = 0;
    for (int b = 0; b < 100; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 29, (juce::uint8) 110), 0);
        if (b == 60) midi.addEvent (juce::MidiMessage::noteOff (1, 29), 0);
        buf.clear(); inst->processBlock (buf, midi);
        peak = std::max (peak, buf.getMagnitude (0, 512));
    }
    int params = (int) inst->getParameters().size();
    bool editor = inst->hasEditor();
    std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
    std::cout << "host: " << params << " parameters, editor " << (editor && ed != nullptr ? "opens" : "missing") << ", note peak " << juce::String (peak, 3) << std::endl;
    bool edOk = editor && ed != nullptr;
    ed.reset(); inst->releaseResources();
    bool ok = peak > 0.05f && params >= 10 && edOk;
    std::cout << (ok ? "HOST PASS" : "HOST FAIL") << std::endl;
    return ok ? 0 : 1;
}

/// Every sound in the bank played through the processor at a few notes: its peak, so silent or broken sounds show.
static int soundsTest()
{
    KnokkinProcessor p; p.setPlayConfigDetails (0, 2, 48000, 480); p.prepareToPlay (48000, 480);
    TestHead head; head.playing = false; p.setPlayHead (&head);
    const auto& b = KnokkinProcessor::bank(); int bad = 0;
    for (int i = 0; i < (int) b.size(); ++i)
    {
        p.setParam ("sound", (float) i);
        float pk[3] = {}; double hiE = 0, allE = 0; float hpY = 0, hpX = 0;
        int notes[3] = { 24, 29, 36 };
        for (int k = 0; k < 3; ++k)
        {
            juce::AudioBuffer<float> buf (2, 480);
            for (int blk = 0; blk < 60; ++blk)
            {
                juce::MidiBuffer m;
                if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, notes[k], (juce::uint8) 110), 0);
                if (blk == 40) m.addEvent (juce::MidiMessage::noteOff (1, notes[k]), 0);
                p.processBlock (buf, m); pk[k] = std::max (pk[k], buf.getMagnitude (0, 0, 480));
                for (int q = 0; q < 480; ++q) { float x = buf.getSample (0, q); float y = 0.98f * (hpY + x - hpX); hpX = x; hpY = y; hiE += y * y; allE += x * x; }
            }
            for (int blk = 0; blk < 60; ++blk) { juce::MidiBuffer m; p.processBlock (buf, m); }
        }
        double rms = 0; for (float v : b[(size_t) i].data) rms += v * v; rms = std::sqrt (rms / std::max<size_t> (1, b[(size_t) i].data.size()));
        bool ok = pk[0] > .05f && pk[1] > .05f && pk[2] > .05f;
        if (! ok || i % 55 < 3 || i % 55 == 40) std::cout << (ok ? "ok  " : "BAD ") << b[(size_t) i].category << " " << b[(size_t) i].name << " root " << b[(size_t) i].root << " len " << b[(size_t) i].data.size()
                                          << " rms " << rms << " heard(>150Hz) " << std::sqrt (hiE / (3 * 40 * 480)) << " all " << std::sqrt (allE / (3 * 40 * 480)) << " peaks " << pk[0] << " " << pk[1] << " " << pk[2] << std::endl;
        if (! ok) ++bad;
    }
    std::cout << bad << " silent sounds" << std::endl;
    return bad == 0 ? 0 : 1;
}

/// YOUR SOUNDS: three made-up 808s with known notes go in as a folder with a cover picture; their notes must be found,
/// one must play in tune through the engine, the bank's YOURS tab is pictured, and a used line must be kept in the
/// KNOKKIN MIDI folder. Everything the test adds is taken out again.
static int yoursTest (const juce::File& outDir)
{
    outDir.createDirectory();
    auto src = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("KNOKKIN TEST 808s");
    src.deleteRecursively(); src.createDirectory();
    struct T { const char* name; double hz; int midi; } tests[] = { { "Test 808 A1", 55.0, 33 }, { "Test 808 C1", 32.703, 24 }, { "Test 808 F#1", 46.249, 30 } };
    for (auto& t : tests)
    {
        const int sr = 48000, n = sr * 2; juce::AudioBuffer<float> b (2, n); double ph = 0;
        for (int i = 0; i < n; ++i)
        {
            double tt = i / (double) sr, f = t.hz * (1 + 1.5 * std::exp (-tt / .01));
            ph += 2 * juce::MathConstants<double>::pi * f / sr;
            float y = (float) (std::tanh (2.2 * std::sin (ph)) * std::exp (-tt / .9) * .7);
            b.setSample (0, i, y); b.setSample (1, i, y);
        }
        auto f = src.getChildFile (juce::String (t.name) + ".wav");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        os.release(); w->writeFromAudioSampleBuffer (b, 0, n);
    }
    {
        juce::Image art (juce::Image::RGB, 300, 300, true);
        { juce::Graphics g (art); g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe0349a), 0, 0, juce::Colour (0xff2a1260), 300, 300, false)); g.fillAll();
          g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (64.f, juce::Font::bold)); g.drawText ("808", art.getBounds(), juce::Justification::centred); }
        juce::PNGImageFormat png; auto f = src.getChildFile ("cover.png");
        if (auto os = f.createOutputStream()) png.writeImageToStream (art, *os);
    }
    auto& lib = knokk::UserSounds::get();
    KnokkinProcessor p; p.setPlayConfigDetails (0, 2, 48000, 480); p.prepareToPlay (48000, 480);
    TestHead head; head.playing = false; p.setPlayHead (&head);
    auto wait = [&] { for (int i = 0; i < 400 && lib.loading(); ++i) juce::Thread::sleep (25); juce::Thread::sleep (30); p.refreshUserSounds(); };
    wait();
    int before = lib.count();
    lib.addFolder (src, {});
    wait();
    bool ok = true;
    auto packs = lib.packs(); int pi = -1;
    for (int i = 0; i < (int) packs.size(); ++i) if (packs[(size_t) i].name == src.getFileName()) pi = i;
    std::cout << "yours: " << before << " sounds before, " << lib.count() << " after; pack " << (pi >= 0 ? "found" : "MISSING") << std::endl;
    if (pi < 0) return 1;
    auto pk = packs[(size_t) pi];
    std::cout << "yours: pack \"" << pk.name << "\" type " << pk.type << ", " << pk.count << " sounds, artwork " << (lib.artwork (pk.name).isValid() ? "yes" : "NO") << std::endl;
    ok = ok && pk.count == 3 && pk.type == "808" && lib.artwork (pk.name).isValid();
    auto list = p.userList();
    for (int i = pk.first; i < pk.first + pk.count; ++i)
    {
        auto& s = (*list)[(size_t) i]; double want = 0;
        for (auto& t : tests) if (s.name == t.name) want = t.midi;
        bool good = std::abs (s.root - want) < .5;
        std::cout << "yours: " << s.name << " found at note " << juce::String (s.root, 2) << " (made at " << want << ") " << (good ? "ok" : "WRONG") << std::endl;
        ok = ok && good;
    }
    // play note 36 (C2) on the A1 test: the engine must sound at 65.4 Hz
    int a1 = -1; for (int i = pk.first; i < pk.first + pk.count; ++i) if ((*list)[(size_t) i].name == "Test 808 A1") a1 = i;
    p.chooseUserSound (a1);
    std::vector<float> outv; juce::AudioBuffer<float> buf (2, 480);
    for (int blk = 0; blk < 100; ++blk)
    {
        juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 110), 0);
        p.processBlock (buf, m); for (int q = 0; q < 480; ++q) outv.push_back (buf.getSample (0, q));
    }
    int cross = 0; for (size_t i = 48000 / 10 + 1; i < outv.size(); ++i) if (outv[i - 1] < 0 && outv[i] >= 0) ++cross;
    double hz = cross / ((outv.size() - 4800) / 48000.0);
    bool tuned = std::abs (12 * std::log2 (hz / 65.406)) < .5;
    std::cout << "yours: C2 on \"" << p.currentSoundName() << "\" plays at " << juce::String (hz, 1) << " Hz (C2 is 65.4) " << (tuned ? "ok" : "OUT OF TUNE") << std::endl;
    ok = ok && tuned;
    // the state keeps the choice
    juce::MemoryBlock st; p.getStateInformation (st);
    { KnokkinProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); bool kept = q.currentSoundName() == "Test 808 A1";
      std::cout << "yours: saved session reopens with " << q.currentSoundName() << " " << (kept ? "ok" : "LOST") << std::endl; ok = ok && kept; }
    // the bank's YOURS tab
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setSize (1140, 705);
        if (auto* ke = dynamic_cast<KnokkinEditor*> (ed.get())) ke->setPage (KnokkinEditor::bank);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("knokkin-bank-yours.png"); f.deleteFile();
        juce::PNGImageFormat png; if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
    }
    // a used line is kept in KNOKKIN / MIDI / <date>
    p.knokk (true);
    p.writeMidiFile();
    bool kept = p.lastAutoSave.existsAsFile();
    std::cout << "yours: line kept as " << p.lastAutoSave.getParentDirectory().getFileName() << " / " << p.lastAutoSave.getFileName() << " " << (kept ? "ok" : "MISSING") << std::endl;
    auto again = p.lastAutoSave; p.writeMidiFile(); bool once = p.lastAutoSave == again;
    std::cout << "yours: the same line dragged twice is kept once: " << (once ? "ok" : "NO") << std::endl;
    ok = ok && kept && once;
    auto day = p.lastAutoSave.getParentDirectory(); p.lastAutoSave.deleteFile();
    if (day.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0) day.deleteFile();
    // take the test pack out again
    p.chooseBankSound (0);
    lib.removePack (pk.name); wait();
    std::cout << "yours: test pack removed, " << lib.count() << " sounds left" << std::endl;
    src.deleteRecursively();
    lib.shutdown();
    std::cout << (ok ? "YOURS PASS" : "YOURS FAIL") << std::endl;
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String (argv[1]) == "--yours") return yoursTest (juce::File (juce::String (argv[2])));
    if (argc > 1 && juce::String (argv[1]) == "--sounds") return soundsTest();
    if (argc > 1 && juce::String (argv[1]) == "--loopback")
    {
        // CAPTURE's ears without a side-chain: listen to the computer for two seconds
        knokk::Loopback lb; bool ok = lb.start (48000);
        juce::Thread::sleep (2000);
        auto a = lb.copy(); float pk = 0; for (float v : a) pk = std::max (pk, std::abs (v));
        lb.stop();
        std::cout << "loopback: " << (ok ? "open" : "FAILED " + lb.problem()) << ", " << a.size() << " samples (" << juce::String (a.size() / 48000.0, 2) << " s), peak " << pk << std::endl;
        return ok && a.size() > 48000 ? 0 : 1;
    }
    if (argc > 1 && juce::String (argv[1]) == "--kits")
    {
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto& lib = knokk::KitLibrary::get();
        lib.scanNow();
        std::cout << "kits: " << lib.summary() << " in " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000, 1) << " s" << std::endl;
        for (int i = 0; i < lib.count(); i += std::max (1, lib.count() / 8))
        {
            auto p = lib.at (i); juce::String h; for (auto& n : p.notes) { if (n.t >= 96) break; h << n.t << (n.slide ? "~" : "") << "(" << n.iv << ") "; }
            std::cout << "  " << p.name << " | " << p.genre << " " << p.type << " " << p.bpm << " BPM, " << p.bars << " bars, home " << p.tonic << (p.minor ? "m" : "") << " | bar 1: " << h << std::endl;
        }
        {
            int drill = 0, jay = 0, sw = 0, swNotes = 0, notes = 0;
            for (int i = 0; i < lib.count(); ++i)
            {
                auto p = lib.at (i); if (p.genre != "Drill") continue;
                ++drill; bool any = false;
                for (auto& n : p.notes) { ++notes; if (n.swoop) { ++swNotes; any = true; } }
                if (any) ++sw;
            }
            for (int i = 0; i < lib.count(); ++i) { auto p = lib.at (i); if (p.genre == "Drill" && p.name.containsIgnoreCase ("bpm]")) ++jay; }
            std::cout << "kits: Drill " << drill << " patterns (" << sw << " with swoops, " << swNotes << " of " << notes << " notes swoop)" << std::endl;
        }
        KnokkinProcessor q; q.patMode = 3;
        for (auto gname : { "Trap", "Drill", "R&B", "West Coast", "Rage", "House" })
        {
            int gi = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == gname) gi = i;
            q.pickGenre (gi, "");
            int st = 0; for (auto n : q.currentLine()->notes) if (n) ++st;
            std::cout << "  " << gname << ": " << st << " stops - " << q.statusText << std::endl;
        }
        return lib.count() > 0 ? 0 : 1;
    }
    if (argc > 2 && juce::String (argv[1]) == "--car")
    {
        auto th = pluginThemes()[(size_t) defaultTheme()];
        auto car = stage::paintedCar (th.body, th, 0);
        auto small = car.rescaled (1000, 430, juce::Graphics::highResamplingQuality);
        std::cout << "car " << car.getWidth() << "x" << car.getHeight() << " valid " << car.isValid() << " fmt " << (int) car.getFormat()
                  << " small " << small.getWidth() << " fmt " << (int) small.getFormat() << " px " << small.getPixelAt (500, 250).toString() << std::endl;
        juce::PNGImageFormat png; juce::File f { juce::String (argv[2]) }; f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (small, *os);
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--host") return hostTest (juce::String (argv[2]));
    juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    KnokkinProcessor p; p.autoSave = false;   // the test's own lines don't go into the person's KNOKKIN MIDI folder
    std::cout << "step: bank" << std::endl;
    auto bankMs = juce::Time::getMillisecondCounterHiRes() - t0;
    const double sr = 48000; const int block = 480;
    p.setPlayConfigDetails (0, 2, sr, block);
    p.prepareToPlay (sr, block);
    TestHead head; p.setPlayHead (&head);
    if (auto* g = p.params.getParameter ("genre")) g->setValueNotifyingHost (g->convertTo0to1 (2));    // Trap
    if (auto* s = p.params.getParameter ("slide")) s->setValueNotifyingHost (s->convertTo0to1 (60));
    p.knokk (true);
    p.knobLock[0] = true; float rollsBefore = p.params.getRawParameterValue ("rolls")->load();
    p.toggleBarLock (1); auto beforeLock = *p.currentLine();
    p.knokk (true);
    bool knobLockOk = p.params.getRawParameterValue ("rolls")->load() == rollsBefore;
    bool barLockOk = true; for (int t = knokk::TPB; t < 2 * knokk::TPB; ++t) barLockOk = barLockOk && p.currentLine()->notes[(size_t) t] == beforeLock.notes[(size_t) t];
    p.knobLock[0] = false; p.toggleBarLock (1);
    std::cout << "step: knokk" << std::endl;
    auto line = p.currentLine();
    int stops = 0; for (auto n : line->notes) if (n) ++stops;

    juce::AudioBuffer<float> buf (2, block);
    std::vector<float> rec;
    int midiOn = 0, midiOff = 0;
    double seconds = 8 * 4 * 60.0 / head.bpm;   // eight bars
    int blocks = (int) (seconds * sr / block);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        for (const auto m : midi) { if (m.getMessage().isNoteOn()) ++midiOn; else if (m.getMessage().isNoteOff()) ++midiOff; }
        for (int i = 0; i < block; ++i) rec.push_back (buf.getSample (0, i));
        head.ppq += block / sr * head.bpm / 60.0;
    }
    // then the DAW stops and plays a note on its own
    std::cout << "step: played" << std::endl;
    head.playing = false;
    float midiPeak = 0;
    for (int b = 0; b < (int) (sr / block); ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 29, (juce::uint8) 110), 0);
        if (b == 50) midi.addEvent (juce::MidiMessage::noteOff (1, 29), 0);
        p.processBlock (buf, midi);
        midiPeak = std::max (midiPeak, buf.getMagnitude (0, 0, block));
        for (int i = 0; i < block; ++i) rec.push_back (buf.getSample (0, i));
    }
    float peak = 0; double rms = 0;
    for (float v : rec) { peak = std::max (peak, std::abs (v)); rms += v * v; }
    rms = std::sqrt (rms / std::max<size_t> (1, rec.size()));

    // save the audio
    {
        juce::AudioBuffer<float> all (1, (int) rec.size()); all.copyFrom (0, 0, rec.data(), (int) rec.size());
        juce::WavAudioFormat wav;
        auto f = outDir.getChildFile ("knokkin-test.wav"); f.deleteFile();
        if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 1, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples()); }
    }
    auto mid = p.writeMidiFile();
    mid.copyFileTo (outDir.getChildFile ("knokkin-test.mid"));

    // save the state and load it into a fresh copy: the line must come back
    juce::MemoryBlock state; p.getStateInformation (state);
    KnokkinProcessor q; q.setStateInformation (state.getData(), (int) state.getSize());
    int stops2 = 0; for (auto n : q.currentLine()->notes) if (n) ++stops2;

    // drag-out files: the line as audio and the sound as a one-shot
    std::cout << "step: wav" << std::endl;
    auto wavOut = p.writeWavFile(); wavOut.copyFileTo (outDir.getChildFile ("knokkin-line.wav"));
    auto sndOut = p.writeSoundFile(); sndOut.copyFileTo (outDir.getChildFile ("knokkin-sound.wav"));

    // NEURAL NOTE on the line's own audio: the bass notes must come back
    bool nnAvail = knokk::Neural::get().available();
    std::cout << "step: neural-check" << std::endl;
    int nnAll = 0, nnBass = 0; double nnMs = 0;
    if (nnAvail)
    {
        auto t1 = juce::Time::getMillisecondCounterHiRes();
        p.loadAudioFile (wavOut);
    std::cout << "step: neural-run" << std::endl;
        for (int w = 0; w < 1200 && (p.nnBusy.load() || ! p.nnHasResult()); ++w) juce::Thread::sleep (100);
        nnMs = juce::Time::getMillisecondCounterHiRes() - t1;
        nnAll = (int) p.neuralNotes (false).size(); nnBass = (int) p.neuralNotes (true).size();
        if (p.followPending.exchange (false)) p.followHeard();
    }
    // the bass engine: the loop's tempo, its key and a line on the bars, then KNOKK over the heard chords
    juce::String followReport;
    {
        int fstops = 0; for (auto n : p.currentLine()->notes) if (n) ++fstops;
        if (std::getenv ("KNOKK_DEBUG")) for (auto& nn : p.neuralNotes (true)) std::cout << "  note " << nn.start << "-" << nn.end << " p" << nn.pitch << std::endl;
        followReport << "follow: key " << KnokkinProcessor::keyNames()[p.key()] << ", loop " << juce::String (p.loopBpm, 1) << " BPM, " << p.loopBars << " bars, "
                     << fstops << " stops, following " << (p.following ? "yes" : "no");
        p.knokk (true);
        int kst = 0; for (auto n : p.currentLine()->notes) if (n) ++kst;
        followReport << ", KNOKK over its chords " << kst << " stops\n";
    }
    // round 52: CAPTURE finds the low end as well as LOAD does. The same beat (the line's audio with a kick on every
    // bar and beat 3) is LOADed as a file, then handed to CAPTURE the way the computer's sound comes back: 75 ms late
    juce::String capReport; bool capOk = ! nnAvail;
    if (nnAvail)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (wavOut));
        std::vector<float> src;
        if (rd != nullptr) { juce::AudioBuffer<float> b ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (&b, 0, b.getNumSamples(), 0, true, true); for (int i = 0; i < b.getNumSamples(); ++i) src.push_back (b.getSample (0, i)); }
        const int bars8 = 8; const double r48 = 48000, sec = bars8 * 240.0 / head.bpm;
        std::vector<float> beat ((size_t) (sec * r48), 0.f);
        for (size_t i = 0; i < beat.size(); ++i) { double sp = i * 44100.0 / r48; size_t k = (size_t) sp; if (k + 1 < src.size()) beat[i] = (float) (src[k] + (src[k + 1] - src[k]) * (sp - k)) * .7f; }
        for (int b = 0; b < bars8; ++b)
            for (double beatAt : { 0.0, 2.0 })
            {
                int a0 = (int) ((b * 4 + beatAt) * 60.0 / head.bpm * r48);
                for (int i = 0; i < (int) (.25 * r48) && a0 + i < (int) beat.size(); ++i) { double x = i / r48; beat[(size_t) (a0 + i)] += (float) (std::sin (2 * 3.14159 * (55 + 100 * std::exp (-x * 45)) * x) * std::exp (-x * 14) * .5); }
            }
        auto runNotes = [&] { for (int w = 0; w < 1200 && p.nnBusy.load(); ++w) juce::Thread::sleep (50); juce::Thread::sleep (100); for (int w = 0; w < 1200 && p.nnBusy.load(); ++w) juce::Thread::sleep (50); p.followPending.store (false); return p.neuralNotes (true); };
        auto f = outDir.getChildFile ("knokkin-beat.wav"); f.deleteFile();
        { juce::AudioBuffer<float> b (1, (int) beat.size()); b.copyFrom (0, 0, beat.data(), (int) beat.size()); juce::WavAudioFormat wav;
          if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release())) if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), r48, 1, 24, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); } }
        p.loadAudioFile (f); auto loaded = runNotes();
        std::vector<float> late ((size_t) (.075 * r48), 0.f); juce::Random nz (3); for (auto& v : late) v = (nz.nextFloat() - .5f) * .002f;
        late.insert (late.end(), beat.begin(), beat.end());
        float pk = 0; for (float v : late) pk = std::max (pk, std::abs (v));
        p.captureSource = "your computer's sound";
        p.finishCapture (late, head.bpm, bars8, pk); auto captured = runNotes();
        int matched = 0;
        for (auto& n : loaded) for (auto& m : captured) if (m.pitch == n.pitch && std::abs (m.start - n.start) < .03) { ++matched; break; }
        capOk = ! loaded.empty() && matched * 10 >= (int) loaded.size() * 8 && std::abs ((int) captured.size() - (int) loaded.size()) <= std::max (2, (int) loaded.size() / 7) && std::abs (p.capDelayMs - 75) < 6;
        capReport << "capture vs load: load heard " << (int) loaded.size() << " low notes, capture (75 ms late) heard " << (int) captured.size() << ", " << matched
                  << " the same (pitch, start within 30 ms); delay found " << juce::String (p.capDelayMs, 1) << " ms " << (capOk ? "ok" : "NO") << juce::newLine;
        p.followBeat = false; p.following = false;
    }
    // each genre's own style: the first bar's hits for a few genres, and the sound each one picks
    juce::String styleReport;
    for (auto gname : { "Trap", "House", "Drum & Bass", "Reggaeton", "Jazz", "Country", "Baton Rouge" })
    {
        int gi = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == gname) gi = i;
        p.following = false;
        p.pickGenre (gi, "");
        p.knokk (true);
        auto l = p.currentLine(); juce::String hits;
        for (int t = 0; t < knokk::TPB; ++t) if (l->notes[(size_t) t]) hits << t << (l->flags[(size_t) t] & 2 ? "s" : "") << " ";
        styleReport << "style " << gname << ": " << hits << "| " << KnokkinProcessor::bank()[(size_t) (int) p.params.getRawParameterValue ("sound")->load()].category
                    << " " << KnokkinProcessor::bank()[(size_t) (int) p.params.getRawParameterValue ("sound")->load()].name << "\n";
    }
    // drill swoops (round 48): KNOKK in Drill writes them in every pattern mode, they reach the MIDI file as a short
    // high note starting with the note, and the session keeps them
    juce::String drillReport; bool drillOk = false;
    {
        int gi = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == "Drill") gi = i;
        int modeKeep = p.patMode; int sw = 0, notesN = 0, midiPairs = 0; std::map<int, int> heights;
        p.setParam ("slide", 60);
        for (int mode : { 1, 0 })
            for (int k = 0; k < 6; ++k)
            {
                p.patMode = mode; p.following = false; p.pickGenre (gi, ""); p.knokk (true);
                auto l = p.currentLine();
                for (int t = 0; t < l->ticks; ++t) if (l->notes[(size_t) t]) { ++notesN; if (int v = l->swoop (t)) { ++sw; heights[v]++; } }
                auto bytes = knokk::midiFile (*l, 142);
                juce::MemoryInputStream in (bytes.data(), bytes.size(), false); juce::MidiFile mf; mf.readFrom (in);
                juce::MidiMessageSequence seq (*mf.getTrack (0)); seq.updateMatchedPairs();
                for (int i = 0; i < seq.getNumEvents(); ++i)
                {
                    auto* e = seq.getEventPointer (i); if (! e->message.isNoteOn() || e->noteOffObject == nullptr) continue;
                    double len = e->noteOffObject->message.getTimeStamp() - e->message.getTimeStamp();
                    for (int j = 0; j < seq.getNumEvents(); ++j)
                    {
                        auto* f = seq.getEventPointer (j);
                        if (j != i && f->message.isNoteOn() && f->message.getTimeStamp() == e->message.getTimeStamp() && f->message.getNoteNumber() != e->message.getNoteNumber() && len <= 12   /* slide notes go up or down */) { ++midiPairs; break; }
                    }
                }
            }
        // the session keeps them
        juce::MemoryBlock st; p.getStateInformation (st);
        int kept = 0; { KnokkinProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); auto l = q.currentLine(); for (int t = 0; t < l->ticks; ++t) if (l->swoop (t)) ++kept; }
        int before = 0; { auto l = p.currentLine(); for (int t = 0; t < l->ticks; ++t) if (l->swoop (t)) ++before; }
        juce::String hs; for (auto& [h, c] : heights) hs << "+" << h << " x" << c << " ";
        // the sound: a slide note an octave up makes the 808 rise to it and stay there (FL Studio's slide notes)
        double ratio = 0;
        {
            knokk::Engine e; e.bank = &KnokkinProcessor::bank(); e.sound = 0; e.prepare (48000);
            auto hz = [&] (bool slideUp)
            {
                e.reset(); std::vector<float> L (48000), R (48000);
                e.noteOn (36, false, 1); if (slideUp) e.slideTo (48, .03);
                e.render (L.data(), R.data(), 48000);
                // crossings of the signal around its own middle, from 0.08 to 0.28 s (the sample is still sounding)
                double mean = 0; for (int i = 3840; i < 13440; ++i) mean += L[(size_t) i]; mean /= 9600;
                int c = 0; for (int i = 3841; i < 13440; ++i) if (L[(size_t) i - 1] < mean && L[(size_t) i] >= mean) ++c;
                return c / .2;
            };
            double a0 = hz (false), a1 = hz (true); ratio = a0 > 0 ? a1 / a0 : 0;
        }
        bool rises = std::abs (ratio - 2) < .12;
        drillOk = sw > 0 && midiPairs >= sw && kept == before && rises;
        drillReport << "drill slide notes: " << sw << " of " << notesN << " notes (" << juce::String (100.0 * sw / std::max (1, notesN), 0) << "%), heights " << hs
                    << "| slide notes in the MIDI file " << midiPairs << " | octave slide sounds " << juce::String (ratio, 2) << "x the note (2 = an octave up) " << " | kept by the session " << kept << "/" << before << " " << (drillOk ? "ok" : "NO") << "\n";
        {
            // a picture of a Drill line in the piano roll, its swoops drawn
            p.patMode = 1; p.knokk (true);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setSize (1140, 705);
            if (auto* ke = dynamic_cast<KnokkinEditor*> (ed.get())) ke->setPage (KnokkinEditor::roll);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("knokkin-roll-drill.png"); f.deleteFile();
            juce::PNGImageFormat png; if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        }
        p.patMode = modeKeep; p.setParam ("slide", 0);
    }
    // round 51: UK drill's 1/3-beat bounce and melodic slide notes; a beat's kick heard and followed; the KNOKK
    // history; MIDI out on key in FL's octave; COMPLEX and CREATIVE on the genre's own kit rhythms
    juce::String r51; bool r51ok = false;
    {
        int gi = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == "Drill") gi = i;
        int trip = 0, notesN = 0, sw = 0, shaped = 0, octs = 0; p.setParam ("slide", 50);
        for (int k = 0; k < 10; ++k)
        {
            p.patMode = 1; p.following = false; p.followBeat = false; p.pickGenre (gi, ""); p.knokk (true);
            auto l = p.currentLine(); int prevSw = 0, prevT = -99;
            for (int t = 0; t < l->ticks; ++t)
            {
                if (! l->notes[(size_t) t]) continue;
                ++notesN; if (t % 8 == 0 && t % 12 != 0) ++trip;
                if (int v = l->swoop (t)) { ++sw; if (v == 12) ++octs; if (prevSw != 0 && t - prevT <= 12 && v != prevSw) ++shaped; prevSw = v; } else prevSw = 0;
                prevT = t;
            }
        }
        // a beat: 4 bars at 140 with kicks on known steps, snares, hats and a chord pad over it
        const double bpm = 140, rate = 48000; const int bars = 4;
        std::vector<int> kicksAt = { 0, 30, 60, 96, 132, 168, 192, 222, 252, 264, 288, 336, 360 };   // ticks (6 = a 16th)
        double tickS = 60.0 / bpm / knokk::BEAT; std::vector<float> beat ((size_t) (bars * 4 * 60.0 / bpm * rate));
        juce::Random rr (7);
        auto add = [&] (double at, std::function<float (double)> f, double len) { int a0 = (int) (at * rate); for (int i = 0; i < (int) (len * rate) && a0 + i < (int) beat.size(); ++i) beat[(size_t) (a0 + i)] += f (i / rate); };
        for (int t : kicksAt) add (t * tickS + .012, [] (double x) { return (float) (std::sin (2 * 3.14159 * (50 + 90 * std::exp (-x * 40)) * x) * std::exp (-x * 9) * .9); }, .35);
        for (int b = 0; b < bars; ++b) add ((b * 96 + 48) * tickS + .012, [&] (double x) { return (float) ((rr.nextFloat() * 2 - 1) * std::exp (-x * 25) * .5 + std::sin (2 * 3.14159 * 190 * x) * std::exp (-x * 30) * .3); }, .2);
        for (int h = 0; h < bars * 16; ++h) add (h * 6 * tickS + .012, [&] (double x) { return (float) ((rr.nextFloat() * 2 - 1) * std::exp (-x * 120) * .25); }, .04);
        for (size_t i = 0; i < beat.size(); ++i) { double x = i / rate; beat[i] += (float) (.08 * (std::sin (2 * 3.14159 * 349.2 * x) + std::sin (2 * 3.14159 * 415.3 * x) + std::sin (2 * 3.14159 * 523.3 * x))); }
        auto bi = knokk::hearKicks (beat, rate, bpm, bars);
        int found = 0; for (int t : kicksAt) if (std::find (bi.kick.hits.begin(), bi.kick.hits.end(), t) != bi.kick.hits.end()) ++found;
        int extra = (int) bi.kick.hits.size() - found;
        // followed: every KNOKK lands its 808 on those kicks
        p.beatRhythm = bi.kick; p.followBeat = true; p.setBars (2);
        int onKick = 0, stops = 0;
        for (int k = 0; k < 4; ++k)
        {
            p.patMode = k % 2; p.knokk (true); auto l = p.currentLine();
            for (int t = 0; t < l->ticks; ++t) if (l->notes[(size_t) t] && t % 8 != 0) {}   // (drill bounces may add 1/3-beat hits)
            for (int t = 0; t < l->ticks; ++t) if (l->notes[(size_t) t]) { ++stops; if (std::find (kicksAt.begin(), kicksAt.end(), t) != kicksAt.end()) ++onKick; }
        }
        p.followBeat = false;
        // the history: five KNOKKs, back three, forward one
        for (int k = 0; k < 5; ++k) p.knokk (true);
        auto h = p.history; int pos0 = p.historyPos;
        p.historyStep (-1); p.historyStep (-1); p.historyStep (-1);
        bool back3 = p.historyPos == pos0 - 3 && p.currentLine()->notes == h[(size_t) pos0 - 3]->notes;
        p.historyStep (1); bool fwd1 = p.historyPos == pos0 - 2;
        // MIDI out: the lowest exported note
        p.knokk (true); auto bytes = knokk::midiFile (*p.currentLine(), 140);
        int lo = 127, hi = 0;
        { juce::MemoryInputStream in (bytes.data(), bytes.size(), false); juce::MidiFile mf; mf.readFrom (in); auto* tr = mf.getTrack (0);
          for (int i = 0; i < tr->getNumEvents(); ++i) if (tr->getEventPointer (i)->message.isNoteOn()) { int nn = tr->getEventPointer (i)->message.getNoteNumber(); lo = std::min (lo, nn); hi = std::max (hi, nn); } }
        // COMPLEX on a Trap kit rhythm
        int tg = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == "Trap") tg = i;
        p.patMode = 1; p.pickGenre (tg, ""); p.knokk (true); auto kitName = p.lastRhythm;
        bool kitsThere = knokk::KitLibrary::get().ready() && knokk::KitLibrary::get().count() > 0;
        r51ok = trip > 0 && sw > notesN / 5 && shaped > 0 && found >= (int) kicksAt.size() - 1 && extra <= 1 && onKick * 10 >= stops * 7 && back3 && fwd1 && lo >= 46 && (! kitsThere || kitName.isNotEmpty());
        r51 << "drill bounce: " << trip << " notes on the 1/3-beat grid of " << notesN << ", slide notes " << sw << " (" << octs << " octaves, " << shaped << " moving in runs)" << juce::newLine
            << "kick heard: " << found << "/" << (int) kicksAt.size() << " kicks, " << extra << " extra, delay " << juce::String (bi.offset * 1000, 0) << " ms; 808 on the kick " << onKick << "/" << stops << juce::newLine
            << "history: back 3 " << (back3 ? "ok" : "NO") << ", forward 1 " << (fwd1 ? "ok" : "NO") << " (" << p.historyLabel() << ")" << juce::newLine
            << "midi out notes " << lo << "-" << hi << " (60 = FL's C5)" << juce::newLine
            << "complex trap rhythm from: " << (kitName.isEmpty() ? juce::String ("(no kits)") : kitName) << " " << (r51ok ? "ok" : "NO") << juce::newLine;
        p.setParam ("slide", 0);
    }
    // round 54: Baton Rouge and Detroit as the person's Warpath MIDI has them: no slide notes, no glides, (almost) no
    // 1/3-beat hits, the call on the one; KITS has their own files; CREATIVE, COMPLEX and KITS all keep to that
    juce::String batonReport; bool batonOk = true;
    for (auto gname : { "Baton Rouge", "Detroit" })
    {
        int gi = 0; for (int i = 0; i < kNumGenres; ++i) if (juce::String (kGenres[i].name) == gname) gi = i;
        int notesN = 0, glides = 0, swoops = 0, third = 0, bars = 0, onOne = 0, offRoot = 0; juce::String kitName;
        p.followBeat = false; p.following = false; p.setParam ("slide", 60);
        for (int k = 0; k < 12; ++k)
        {
            static const int modes[] = { 0, 1, 3 };
            p.patMode = modes[k % 3]; p.pickGenre (gi, ""); p.knokk (true);
            if (p.patMode == 3 && p.lastKit.isNotEmpty()) kitName = p.lastKit;
            auto l = p.currentLine(); int key = p.key() % 12;
            auto lp = knokk::stock (key, p.key() < 12, std::max (1, l->ticks / knokk::TPB), gi, 160);
            for (int b = 0; b < l->ticks / knokk::TPB; b += 2) { ++bars; if (l->notes[(size_t) (b * knokk::TPB)]) ++onOne; }
            for (int t = 0; t < l->ticks; ++t)
            {
                if (! l->notes[(size_t) t]) continue;
                ++notesN;
                if (l->flags[(size_t) t] & 1) ++glides;
                if (l->swoop (t)) ++swoops;
                if (t % 8 == 0 && t % 12 != 0) ++third;
                int chordPc = lp.chords[(size_t) std::min ((int) lp.chords.size() - 1, t / knokk::BEAT)].pc;
                if (l->notes[(size_t) t] % 12 != chordPc) ++offRoot;
            }
        }
        bool ok = notesN > 0 && glides == 0 && swoops == 0 && third * 100 <= notesN * 3 && onOne * 10 >= bars * 7 && kitName.isNotEmpty();
        batonOk = batonOk && ok;
        batonReport << gname << ": " << notesN << " notes, slide notes " << swoops << ", glides " << glides << ", on 1/3 beats " << third << ", calls on the one " << onOne << "/" << bars
                    << ", off the root " << offRoot << ", KITS " << kitName << " " << (ok ? "ok" : "NO") << juce::newLine;
        p.setParam ("slide", 0);
    }
    // round 54: the QUAKE stage - each effect changes the sound, stays finite and never runs away
    juce::String quakeReport; bool quakeOk = true;
    {
        auto run = [&] (int slot)
        {
            knokk::Engine e; e.bank = &KnokkinProcessor::bank(); e.sound = 0; e.prepare (48000);
            if (slot >= 0) { e.fx.on[slot] = true; for (size_t j = 0; j < knokk::FxRack::paramDefs()[(size_t) slot].size(); ++j) e.fx.p[slot][j] = .7; }
            std::vector<float> L (24000), R (24000); e.noteOn (36, false, 1); e.render (L.data(), R.data(), 24000);
            double diff = 0, pk = 0; bool finite = true;
            for (size_t i = 0; i < L.size(); ++i) { finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); pk = std::max (pk, (double) std::abs (L[i])); diff += std::abs (L[i] - R[i]); }
            return std::tuple { L, finite, pk, diff };
        };
        auto [dry, f0, p0, d0] = run (-1);
        for (int sl = knokk::FxRack::kQuake; sl < knokk::FxRack::kSlots; ++sl)
        {
            auto [wet, f1, p1, d1] = run (sl);
            double ch = 0; for (size_t i = 0; i < wet.size(); ++i) ch += std::abs (wet[i] - dry[i]);
            bool ok = f1 && p1 < 1.01 && (ch > 1 || d1 > 1);
            quakeOk = quakeOk && ok;
            quakeReport << knokk::FxRack::names()[sl] << (ok ? " ok " : " NO ");
        }
        quakeReport = "quake stage: " + quakeReport + juce::newLine;
    }
    // round 55: the 808 TYPES (WavGrind's patterns, Splice's types) and FAVS
    juce::String typeReport; bool typeOk = true;
    {
        auto loop = knokk::stock (5, true, 8, 0, 140);
        for (int ty = 1; ty < knokk::kNumTypes; ++ty)
        {
            auto l = knokk::writeType (loop, ty, 1234u + (uint32_t) ty, 50);
            int n = 0, slides = 0, sw = 0, ghosts = 0; bool one = l.notes[0] != 0;
            for (int t = 0; t < l.ticks; ++t) if (l.notes[(size_t) t]) { ++n; if (l.flags[(size_t) t] & 1) ++slides; if (l.swoop (t)) ++sw; if (l.vel (t) < 60) ++ghosts; }
            bool ok = n > 0 && (one || ty == 13) && (slides == 0 || ty == 9 || ty == 15 || ty == 17) && (sw == 0 || ty == 16) && (ty != 14 || ghosts > 0) && (ty != 16 || sw > 0) && (ty != 9 || slides > 0);
            typeOk = typeOk && ok;
            typeReport << knokk::typeNames()[ty] << " " << n << (ok ? "" : " NO") << ", ";
        }
        // FAVS: a favourite comes back, and goes again
        auto& f = knokk::Favorites::get(); juce::String probe = "KNOKKIN test sound";
        bool added = f.toggle ("sound", probe), listed = f.list ("sound").contains (probe), removed = ! f.toggle ("sound", probe), gone = ! f.has ("sound", probe);
        bool favOk = added && listed && removed && gone; typeOk = typeOk && favOk;
        typeReport = "808 types: " + typeReport + "favs " + (favOk ? "ok" : "NO") + juce::newLine;
        p.type808 = 0;
    }
    // round 56: ROLLS, SLIDE and DENSITY work on every line, the original's way (Knobs.h)
    {
        auto loop = knokk::stock (5, true, 8, 0, 140);
        auto base = knokk::writeType (loop, 1, 77u, 0);   // a plain kick-locked line, like a kit
        auto count = [] (const knokk::Line& l, int& rollsN, int& slidesN) { int n = 0; rollsN = slidesN = 0; int prev = -99;
            for (int t = 0; t < l.ticks; ++t) if (l.notes[(size_t) t]) { ++n; if (t - prev <= 4) ++rollsN; if (l.flags[(size_t) t] & 1) ++slidesN; prev = t; } return n; };
        int r0, s0; int n0 = count (base, r0, s0);
        auto at = [&] (double d, double ro, double sl, bool slides = true) { auto l = base; knokk::applyKnobs (l, loop, d, ro, sl, 5u, 1, 1, slides); return l; };
        int rr, ss;
        int nDef = count (at (40, 30, 0), rr, ss); bool same = nDef == n0 && rr == r0 && ss == s0;
        int nLow = count (at (0, 30, 0), rr, ss), nHigh = count (at (100, 30, 0), rr, ss);
        count (at (40, 100, 0), rr, ss); int rollsHi = rr;
        auto rolled = at (40, 100, 0); int rollsN2, s2; count (rolled, rollsN2, s2);
        auto unrolled = rolled; knokk::applyKnobs (unrolled, loop, 40, 0, 0, 6u); int rollsGone, s3; count (unrolled, rollsGone, s3);
        count (at (40, 30, 100), rr, ss); int slidesHi = ss;
        count (at (40, 30, 100, false), rr, ss); int slidesBaton = ss;
        bool ok = same && nLow < n0 && nHigh > n0 && rollsHi > 0 && rollsGone == 0 && slidesHi > 0 && slidesBaton == 0;
        typeOk = typeOk && ok;
        typeReport << "knobs: default keeps the line " << (same ? "yes" : "NO") << ", density 0/40/100 = " << nLow << "/" << n0 << "/" << nHigh
                   << " stops, rolls 100 = " << rollsHi << " roll hits, rolls 0 leaves " << rollsGone << ", slide 100 = " << slidesHi
                   << " slides, Baton Rouge " << slidesBaton << (ok ? " ok" : " NO") << juce::newLine;
    }
    // the DAW leads: its PLAY plays the line, its STOP stops KNOKKIN (its own PLAY too)
    juce::String dawReport; bool dawOk = false;
    {
        p.knokk (true); juce::AudioBuffer<float> b2 (2, block);
        p.internalPlay.store (true); head.playing = true; head.ppq = 0; float pk = 0;
        for (int i = 0; i < 60; ++i) { juce::MidiBuffer m; p.processBlock (b2, m); pk = std::max (pk, b2.getMagnitude (0, 0, block)); head.ppq += block / sr * head.bpm / 60; }
        bool ranWithDaw = p.isRunning() && pk > .01f;
        head.playing = false; { juce::MidiBuffer m; p.processBlock (b2, m); }
        dawOk = ranWithDaw && ! p.internalPlay.load() && ! p.isRunning();
        dawReport << "daw sync: plays with the DAW " << (ranWithDaw ? "yes" : "NO") << ", stops when the DAW stops " << (! p.internalPlay.load() && ! p.isRunning() ? "yes" : "NO") << "\n";
    }
    // the piano roll's edit tools and undo
    juce::String rollReport; bool rollOk = false;
    {
        p.patMode = 1; p.knokk (true);
        LineView lv (p);
        int n0 = (int) lv.notes().size();
        lv.op ("selall"); lv.snapIndex = 1; lv.op ("chop"); int nChop = (int) lv.notes().size();
        lv.undo(); int nUndo = (int) lv.notes().size();
        lv.redo(); int nRedo = (int) lv.notes().size();
        lv.op ("deselect"); lv.op ("selall"); lv.op ("octup"); int top = 0; for (auto& n : lv.notes()) top = std::max (top, n.pitch);
        lv.op ("mute"); bool allMuted = true; for (auto& n : lv.notes()) allMuted = allMuted && n.mute;
        auto mid = knokk::midiFile (*p.currentLine(), 140);
        lv.op ("mute"); lv.op ("copy"); lv.op ("deselect"); lv.op ("legato"); lv.op ("quantize"); lv.op ("humanize");
        lv.op ("selall"); int nAll = (int) lv.notes().size(); lv.op ("claw"); int nClaw = (int) lv.notes().size();
        lv.op ("selall"); lv.op ("levels"); auto lvn = lv.notes(); bool rising = lvn.size() < 2 || lvn.back().vel > lvn.front().vel;
        lv.op ("lfo"); lv.op ("limit"); lv.op ("mutesel"); bool mutedAll = true; for (auto& n : lv.notes()) mutedAll = mutedAll && n.mute;
        lv.op ("unmutesel"); lv.op ("nudger"); lv.op ("nudgel");
        rollOk = nChop > n0 && nUndo == n0 && nRedo == nChop && allMuted && mid.size() < 40 && nClaw == (nAll + 1) / 2 && rising && mutedAll;
        rollReport << "roll: " << n0 << " notes, chop to 1/32 -> " << nChop << ", undo -> " << nUndo << ", redo -> " << nRedo << ", muted MIDI " << (int) mid.size() << " bytes, top " << top << "\n" << "  claw " << nAll << "->" << nClaw << ", rising " << (int) rising << ", muted " << (int) mutedAll;
    }
    // the stereo deck: RANDOM rolls it, LOCK keeps it
    float cut0 = p.params.getRawParameterValue ("decay")->load(); p.randomDeck();
    bool deckRolled = p.params.getRawParameterValue ("decay")->load() != cut0;
    p.deckLock = true; float cut1 = p.params.getRawParameterValue ("decay")->load(); p.randomDeck();
    bool deckKept = p.params.getRawParameterValue ("decay")->load() == cut1; p.deckLock = false;
    // play the line on KNOKKIN's own clock so the trunk knocks in the picture
    p.internalPlay.store (true); head.playing = false;
    for (int b = 0; b < 40; ++b) { juce::MidiBuffer m; p.processBlock (buf, m); }

    // a picture of every page
    std::cout << "step: pictures" << std::endl;
    double frameMs = 0;
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1140, 705);
        auto* ke = dynamic_cast<KnokkinEditor*> (ed.get());
        const char* names[] = { "knokkin-screen.png", "knokkin-deck.png", "knokkin-roll.png", "knokkin-unused.png", "knokkin-themes.png", "knokkin-genres.png", "knokkin-keys.png", "knokkin-bank.png" };
        for (int pg = 0; pg < 8; ++pg)
        {
            if (pg == 3) continue;   // Neural Note isn't a page of the plug-in any more: CAPTURE and LOAD use its engine
            if (ke != nullptr) ke->setPage ((KnokkinEditor::Page) pg);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile (names[pg]); f.deleteFile();
            juce::PNGImageFormat png;
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        }
        if (ke != nullptr)
        {
            // the bank's FAVS tab
            ke->setPage (KnokkinEditor::bank); ke->setBankTab (6);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("knokkin-favs.png"); f.deleteFile();
            juce::PNGImageFormat png; if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            ke->setBankTab (0);
        }
        if (ke != nullptr) ke->setPage (KnokkinEditor::front);
        // how long a frame takes to draw while the line plays (the car knocks, the weather moves)
        juce::Image frame (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        { juce::Graphics g0 (frame); ed->paintEntireComponent (g0, true); }   // warm the caches
        auto f0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 30; ++i) { juce::Graphics g1 (frame); ed->paintEntireComponent (g1, true); }
        frameMs = (juce::Time::getMillisecondCounterHiRes() - f0) / 30;
    }

    juce::String report;
    report << "bank: " << (int) KnokkinProcessor::bank().size() << " sounds in " << juce::String (bankMs, 0) << " ms\n"
           << "line: " << line->ticks / knokk::TPB << " bars, " << stops << " stops\n"
           << "played " << juce::String (seconds, 1) << " s: peak " << juce::String (peak, 3) << ", rms " << juce::String (rms, 4) << "\n"
           << "midi out: " << midiOn << " note-ons, " << midiOff << " note-offs\n"
           << "midi in (DAW stopped): peak " << juce::String (midiPeak, 3) << "\n"
           << "state round trip: " << stops2 << " stops (expected " << stops << ")\n"
           << "midi file: " << mid.getFileName() << " (" << (int) mid.getSize() << " bytes)\n"
           << "wav file: " << wavOut.getFileName() << " (" << (int) wavOut.getSize() << " bytes), sound: " << sndOut.getFileName() << " (" << (int) sndOut.getSize() << " bytes)\n"
           << "knob lock kept: " << (knobLockOk ? "yes" : "NO") << ", bar lock kept: " << (barLockOk ? "yes" : "NO") << "\n"
           << "frame while playing: " << juce::String (frameMs, 1) << " ms at 1140 x 705\n"
           << capReport << typeReport << quakeReport << batonReport << r51 << rollReport << followReport << styleReport << drillReport << dawReport << "deck random rolled: " << (deckRolled ? "yes" : "NO") << ", deck lock kept: " << (deckKept ? "yes" : "NO") << "\n"
           << "neural note: " << (nnAvail ? juce::String (nnAll) + " notes, " + juce::String (nnBass) + " in the bass voice, " + juce::String (nnMs, 0) + " ms" : "OFF - " + knokk::Neural::get().problem()) << "\n";
    outDir.getChildFile ("knokkin-test.txt").replaceWithText (report);
    std::cout << report;
    bool ok = KnokkinProcessor::bank().size() >= 275 && stops > 0 && peak > 0.05f && midiOn > 0 && midiPeak > 0.05f && stops2 == stops
              && wavOut.getSize() > 10000 && sndOut.getSize() > 1000 && nnAvail && nnBass > 0 && knobLockOk && barLockOk && deckRolled && deckKept && rollOk && drillOk && dawOk && r51ok && capOk && batonOk && quakeOk && typeOk;
    std::cout << (ok ? "PASS" : "FAIL") << std::endl;
    return ok ? 0 : 1;
}
