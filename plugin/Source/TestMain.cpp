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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String (argv[1]) == "--sounds") return soundsTest();
    if (argc > 1 && juce::String (argv[1]) == "--kits")
    {
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto& lib = knokk::KitLibrary::get(); lib.scanNow();
        std::cout << "kits: " << lib.summary() << " in " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000, 1) << " s" << std::endl;
        for (int i = 0; i < lib.count(); i += std::max (1, lib.count() / 8))
        {
            auto p = lib.at (i); juce::String h; for (auto& n : p.notes) { if (n.t >= 96) break; h << n.t << (n.slide ? "~" : "") << "(" << n.iv << ") "; }
            std::cout << "  " << p.name << " | " << p.genre << " " << p.type << " " << p.bpm << " BPM, " << p.bars << " bars, home " << p.tonic << (p.minor ? "m" : "") << " | bar 1: " << h << std::endl;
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
    KnokkinProcessor p;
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
        rollOk = nChop > n0 && nUndo == n0 && nRedo == nChop && allMuted && mid.size() < 40;
        rollReport << "roll: " << n0 << " notes, chop to 1/32 -> " << nChop << ", undo -> " << nUndo << ", redo -> " << nRedo << ", muted MIDI " << (int) mid.size() << " bytes, top " << top << "\n";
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
           << rollReport << followReport << styleReport << "deck random rolled: " << (deckRolled ? "yes" : "NO") << ", deck lock kept: " << (deckKept ? "yes" : "NO") << "\n"
           << "neural note: " << (nnAvail ? juce::String (nnAll) + " notes, " + juce::String (nnBass) + " in the bass voice, " + juce::String (nnMs, 0) + " ms" : "OFF - " + knokk::Neural::get().problem()) << "\n";
    outDir.getChildFile ("knokkin-test.txt").replaceWithText (report);
    std::cout << report;
    bool ok = KnokkinProcessor::bank().size() >= 275 && stops > 0 && peak > 0.05f && midiOn > 0 && midiPeak > 0.05f && stops2 == stops
              && wavOut.getSize() > 10000 && sndOut.getSize() > 1000 && nnAvail && nnBass > 0 && knobLockOk && barLockOk && deckRolled && deckKept && rollOk;
    std::cout << (ok ? "PASS" : "FAIL") << std::endl;
    return ok ? 0 : 1;
}
