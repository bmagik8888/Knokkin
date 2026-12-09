/* An offline check of the 808 voice: no DAW, no window. It plays one note at 48 kHz, releases it at 2.5 s, and
   prints the peak level and the level after the release. The exit code is 1 if the voice is silent, if it clips, or
   if the note does not die away after the key is let go. */

#include "PluginProcessor.h"

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    KnokkinAudioProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    const int blocks  = (int) (48000.0 * 3.0 / 512.0);
    const int offBlock = (int) (48000.0 * 2.5 / 512.0);

    float peak = 0.0f, tail = 0.0f;

    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        if (b == 0)        midi.addEvent (juce::MidiMessage::noteOn (1, 33, 1.0f), 0);
        if (b == offBlock) midi.addEvent (juce::MidiMessage::noteOff (1, 33), 0);

        buffer.clear();
        proc.processBlock (buffer, midi);

        const auto* d = buffer.getReadPointer (0);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float v = std::abs (d[i]);
            peak = juce::jmax (peak, v);
            if (b > offBlock + 40) tail = juce::jmax (tail, v);
        }
    }

    std::cout << "peak " << peak << std::endl;
    std::cout << "tail " << tail << std::endl;

    const bool ok = peak > 0.05f && peak <= 1.0f && tail < peak * 0.2f;
    std::cout << (ok ? "PASS" : "FAIL") << std::endl;
    return ok ? 0 : 1;
}
