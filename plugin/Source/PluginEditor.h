#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class KnokkinAudioProcessor;

/* The first face of the plugin: the four values the engine needs, in the colours of the mock-up. The car, the
   street and the theme bank from the desktop program come next. */
class KnokkinAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit KnokkinAudioProcessorEditor (KnokkinAudioProcessor&);
    ~KnokkinAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void dress (juce::Slider&, juce::Label&, const juce::String& caption);

    KnokkinAudioProcessor& proc;

    juce::Slider tune, decay, drive, level;
    juce::Label  tuneName, decayName, driveName, levelName;

    juce::AudioProcessorValueTreeState::SliderAttachment aTune, aDecay, aDrive, aLevel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinAudioProcessorEditor)
};
