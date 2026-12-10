#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Dsp.h"
#include "Writer.h"
#include "PluginThemes.h"
#include "NeuralNet.h"

/// KNOKKIN' as a plug-in: an 808 instrument for any DAW. It plays MIDI from the DAW through the KNOKK BANK and the
/// desktop engine (unison, envelope, FM, filter, growl, sub, nine effects); it writes its own 808 line (KNOKK) which
/// plays locked to the DAW's tempo and bar position and goes out as MIDI; it can CAPTURE audio coming into it (or take
/// a dropped WAV) and turn it into notes with NEURAL NOTE; and the line, its audio and the sound can be dragged into
/// the DAW as MIDI or WAV.
class KnokkinProcessor : public juce::AudioProcessor
{
public:
    KnokkinProcessor();
    ~KnokkinProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "KNOKKIN'"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static const std::vector<knokk::Sound>& bank();
    static juce::StringArray keyNames();
    static const int barChoices[7];

    juce::AudioProcessorValueTreeState params;

    // ---- the line
    void knokk (bool newSeed = true);
    void clearLine();
    void setLine (std::shared_ptr<knokk::Line> l) { knokk::relink (*l); const juce::SpinLock::ScopedLockType lk (lineLock); line = std::move (l); }
    std::shared_ptr<const knokk::Line> currentLine() const { const juce::SpinLock::ScopedLockType l (lineLock); return line; }
    int theme() const { return juce::jlimit (0, (int) pluginThemes().size() - 1, (int) params.getRawParameterValue ("theme")->load()); }
    int genre() const;
    double playTick() const { return playTickNow.load(); }
    bool isRunning() const { return running.load(); }
    double tempo() const { return lastBpm.load(); }
    float meter() const { return meterNow.load(); }
    void audition (int note) { auditionNote.store (note); }
    std::atomic<bool> internalPlay { false };
    juce::String statusText;
    int soundCount() const { return (int) bank().size(); }

    // ---- drag-out files (written to the temp folder)
    juce::File writeMidiFile();
    juce::File writeWavFile();     // the line played by the engine, one loop, with the deck and effects
    juce::File writeSoundFile();   // the sound that is loaded, as a one-shot at C

    // ---- capture: what comes into the plug-in's input while CAPTURE is on
    bool hasInput() const { return getTotalNumInputChannels() > 0; }
    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    double captureSeconds() const { return capWrite.load() / juce::jmax (1.0, sr); }
    float inputLevel() const { return inLevel.load(); }

    // ---- NEURAL NOTE
    bool loadAudioFile (const juce::File& f);
    void transcribe();
    void cancelTranscribe() { nnCancel.store (true); }
    void renote();   // settings changed: notes again from the network's output, no network run
    std::vector<knokk::NeuralNote> neuralNotes (bool bassOnly) const;
    void neuralToLine (bool bassOnly);
    /// Notes in seconds become the line: the 1/32 grid at the DAW's tempo, folded into the 808 register, the loop as long as them.
    void notesToLine (const std::vector<knokk::NeuralNote>& notes, const juce::String& what);
    juce::File writeNeuralMidi (bool bassOnly);
    knokk::NeuralSettings nnSettings;
    std::atomic<bool> nnBusy { false };
    /// A message the transcription left for the screen (it runs on its own thread), taken once.
    juce::String takeNeuralStatus() { const juce::ScopedLock sl (nnLock); auto s = nnStatus; nnStatus = {}; return s; }
    std::atomic<float> nnProgress { 0 };
    juce::String nnSourceName;
    double nnSourceSeconds() const { const juce::ScopedLock sl (nnLock); return nnRate > 0 ? nnAudio.size() / nnRate : 0; }
    bool nnHasSource() const { const juce::ScopedLock sl (nnLock); return ! nnAudio.empty(); }
    bool nnHasResult() const { const juce::ScopedLock sl (nnLock); return nnFrames > 0; }

private:
    knokk::Engine engine;
    std::shared_ptr<const knokk::Line> line;
    juce::SpinLock lineLock;
    uint32_t seed = 0x5EED0001;
    std::atomic<double> playTickNow { 0 }, lastBpm { 120 };
    std::atomic<bool> running { false };
    std::atomic<float> meterNow { 0 }, inLevel { 0 };
    std::atomic<int> auditionNote { -1 };
    double internalPpq = 0, lastTickEnd = -1;
    long long releaseAt = -1; int patNote = -1;
    double sr = 44100;
    float meterEnv = 0;
    int auditionLeft = 0, auditionPlaying = -1;

    std::vector<float> capBuf; std::atomic<int> capWrite { 0 }; std::atomic<bool> capturing { false };

    mutable juce::CriticalSection nnLock;
    std::vector<float> nnAudio; double nnRate = 0;
    std::vector<float> nnNote, nnOnset; int nnFrames = 0;
    std::vector<knokk::NeuralNote> nnNotes;
    juce::String nnStatus;
    std::atomic<bool> nnCancel { false };
    std::unique_ptr<std::thread> nnThread;

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties buses();
    void syncEngine (knokk::Engine& e) const;
    juce::File tempFile (const juce::String& kind, const juce::String& ext) const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinProcessor)
};
