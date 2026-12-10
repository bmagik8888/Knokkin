#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "Writer.h"
#include "PluginThemes.h"

/// KNOKKIN' as a plug-in: an 808 instrument for any DAW. It plays MIDI from the DAW's piano roll through the KNOKK
/// BANK, and it writes its own 808 line (KNOKK) for a genre, key and length, which plays locked to the DAW's tempo
/// and bar position (and goes out as MIDI too). The line can be dragged into the DAW as a MIDI clip.
class KnokkinProcessor : public juce::AudioProcessor
{
public:
    KnokkinProcessor();
    ~KnokkinProcessor() override = default;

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

    /// KNOKK: write a new line for the current genre, key and length (message thread).
    void knokk (bool newSeed = true);
    void clearLine();
    /// The line after an edit on the screen (message thread).
    void setLine (std::shared_ptr<knokk::Line> l) { knokk::relink (*l); const juce::SpinLock::ScopedLockType lk (lineLock); line = std::move (l); }
    int theme() const { return juce::jlimit (0, (int) pluginThemes().size() - 1, (int) params.getRawParameterValue ("theme")->load()); }
    std::shared_ptr<const knokk::Line> currentLine() const { const juce::SpinLock::ScopedLockType l (lineLock); return line; }
    double playTick() const { return playTickNow.load(); }
    bool isRunning() const { return running.load(); }
    double tempo() const { return lastBpm.load(); }
    float meter() const { return meterNow.load(); }
    /// The line as a .mid file in the temp folder, ready to drag into the DAW.
    juce::File writeMidiFile();
    void audition (int note) { auditionNote.store (note); }
    /// The standalone app (or a host that never plays) runs its own clock: PLAY starts and stops it.
    std::atomic<bool> internalPlay { false };
    juce::String statusText;
    int soundCount() const { return (int) bank().size(); }
    int genre() const;

private:
    knokk::Engine engine;
    std::shared_ptr<const knokk::Line> line;
    juce::SpinLock lineLock;
    uint32_t seed = 0x5EED0001;
    std::atomic<double> playTickNow { 0 }, lastBpm { 120 };
    std::atomic<bool> running { false };
    std::atomic<float> meterNow { 0 };
    std::atomic<int> auditionNote { -1 };
    double internalPpq = 0, lastTickEnd = -1;
    long long releaseAt = -1; int patNote = -1;
    double sr = 44100;
    float meterEnv = 0;
    int auditionLeft = 0, auditionPlaying = -1;

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void syncEngine();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinProcessor)
};
