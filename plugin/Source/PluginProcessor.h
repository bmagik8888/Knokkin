#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/* KNOKKIN' — the 808 engine as an audio plugin.

   The desktop program in ../../app is the reference for the sound and the face. This plugin starts with the core of
   that engine: one 808 voice with the boom, the fall, the drive and the decay, driven by MIDI so any DAW can play
   it. The face, the themes and the sequencer come next. */
class KnokkinAudioProcessor : public juce::AudioProcessor
{
public:
    KnokkinAudioProcessor();
    ~KnokkinAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Knokkin"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /* One place for every value the DAW saves and automates. The voice reads these four. */
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();

    juce::Synthesiser synth;
    juce::LinearSmoothedValue<float> outputGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinAudioProcessor)
};
