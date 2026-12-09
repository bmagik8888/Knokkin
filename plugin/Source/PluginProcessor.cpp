#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    /* The 808 boom: the note starts an octave above the key and falls to it in about 35 ms, the body decays with
       the DECAY knob, and DRIVE pushes it into soft clipping. These numbers come from the desktop engine. */
    constexpr int   kPitchDropSemis   = 12;
    constexpr float kPitchDropSeconds = 0.035f;
    constexpr float kAttackSeconds    = 0.004f;
    constexpr float kReleaseSeconds   = 0.030f;

    class KnokkinSound : public juce::SynthesiserSound
    {
    public:
        bool appliesToNote (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    class KnokkinVoice : public juce::SynthesiserVoice
    {
    public:
        explicit KnokkinVoice (juce::AudioProcessorValueTreeState& state)
            : decay (state.getRawParameterValue ("decay")),
              tune  (state.getRawParameterValue ("tune")),
              drive (state.getRawParameterValue ("drive"))
        {
        }

        bool canPlaySound (juce::SynthesiserSound* sound) override
        {
            return dynamic_cast<KnokkinSound*> (sound) != nullptr;
        }

        void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
        {
            noteFreq  = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
            noteLevel = juce::jlimit (0.05f, 1.0f, velocity);
            phase     = 0.0f;
            pitchEnv  = (float) kPitchDropSemis;
            envelope  = 0.0f;
            releasing = false;
            attacked  = false;
        }

        void stopNote (float, bool allowTailOff) override
        {
            if (allowTailOff) releasing = true;
            else              clearCurrentNote();
        }

        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}

        void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) override
        {
            if (! isVoiceActive()) return;

            const float sr           = juce::jmax (8000.0f, (float) getSampleRate());
            const float decaySeconds = juce::jmax (0.05f, decay->load());
            const float tuneSemis    = tune->load();
            const float driveAmount  = juce::jmax (1.0f, drive->load());

            const float pitchFall = std::exp (-1.0f / (kPitchDropSeconds * sr));
            const float ampFall   = std::exp (-1.0f / (decaySeconds * sr));
            const float relFall   = std::exp (-1.0f / (kReleaseSeconds * sr));
            const float attackAdd = 1.0f / juce::jmax (1.0f, kAttackSeconds * sr);
            const float driveNorm = 1.0f / std::tanh (driveAmount);
            const float twoPi     = juce::MathConstants<float>::twoPi;
            const int numChannels = out.getNumChannels();

            for (int i = 0; i < numSamples; ++i)
            {
                const float freq = noteFreq * std::pow (2.0f, (pitchEnv + tuneSemis) / 12.0f);

                phase += freq / sr;
                if (phase >= 1.0f) phase -= 1.0f;

                float s = std::sin (phase * twoPi) + 0.16f * std::sin (phase * twoPi * 2.0f);
                s = std::tanh (s * driveAmount) * driveNorm;

                /* The attack runs once. Without its own flag the attack would catch the envelope again after
                   every small decay step, clamp it back to 1 and hold the note at full level for ever. */
                if (! attacked)
                {
                    envelope += attackAdd;
                    if (envelope >= 1.0f) { envelope = 1.0f; attacked = true; }
                }
                else if (releasing) envelope *= relFall;
                else                envelope *= ampFall;

                pitchEnv = pitchEnv > 0.001f ? pitchEnv * pitchFall : 0.0f;

                const float sample = s * envelope * noteLevel;
                for (int ch = 0; ch < numChannels; ++ch)
                    out.addSample (ch, startSample + i, sample);

                if (releasing && envelope < 1.0e-4f)
                {
                    clearCurrentNote();
                    break;
                }
            }
        }

    private:
        std::atomic<float>* decay;
        std::atomic<float>* tune;
        std::atomic<float>* drive;

        float noteFreq = 55.0f, noteLevel = 1.0f;
        float phase = 0.0f, pitchEnv = 0.0f, envelope = 0.0f;
        bool releasing = false, attacked = false;
    };
}

KnokkinAudioProcessor::KnokkinAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KNOKKIN", makeLayout())
{
    synth.addSound (new KnokkinSound());
    synth.addVoice (new KnokkinVoice (apvts));
    synth.setNoteStealingEnabled (false);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (-3.0f, -60.0f));
}

juce::AudioProcessorValueTreeState::ParameterLayout KnokkinAudioProcessor::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    constexpr int version = 1;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "tune", version }, "Tune",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("st")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "decay", version }, "Decay",
        juce::NormalisableRange<float> (0.05f, 3.0f, 0.001f, 0.45f), 1.2f,
        juce::AudioParameterFloatAttributes().withLabel ("s")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drive", version }, "Drive",
        juce::NormalisableRange<float> (1.0f, 12.0f, 0.01f), 2.5f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "level", version }, "Level",
        juce::NormalisableRange<float> (-36.0f, 6.0f, 0.1f), -3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    return layout;
}

void KnokkinAudioProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    outputGain.reset ((double) sampleRate, 0.02);
}

void KnokkinAudioProcessor::releaseResources()
{
    synth.allNotesOff (0, false);
}

bool KnokkinAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void KnokkinAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const float target = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("level")->load(), -60.0f);
    outputGain.setTargetValue (target);

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float g = outputGain.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
}

juce::AudioProcessorEditor* KnokkinAudioProcessor::createEditor()
{
    return new KnokkinAudioProcessorEditor (*this);
}

void KnokkinAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KnokkinAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KnokkinAudioProcessor();
}
