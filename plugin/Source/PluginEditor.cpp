#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
    const juce::Colour bg      { 0xff0b0d10 };
    const juce::Colour panel   { 0xff12151a };
    const juce::Colour accent  { 0xffe23b2e };
    const juce::Colour accent2 { 0xff59e0d4 };
    const juce::Colour ink     { 0xfff2f3f5 };
    const juce::Colour dim     { 0xff8d9099 };
}

KnokkinAudioProcessorEditor::KnokkinAudioProcessorEditor (KnokkinAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      aTune  (p.apvts, "tune",  tune),
      aDecay (p.apvts, "decay", decay),
      aDrive (p.apvts, "drive", drive),
      aLevel (p.apvts, "level", level)
{
    dress (tune,  tuneName,  "TUNE");
    dress (decay, decayName, "DECAY");
    dress (drive, driveName, "DRIVE");
    dress (level, levelName, "LEVEL");

    setSize (560, 320);
    setResizable (false, false);
}

void KnokkinAudioProcessorEditor::dress (juce::Slider& s, juce::Label& caption, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    s.setColour (juce::Slider::rotarySliderFillColourId, accent);
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff262b33));
    s.setColour (juce::Slider::thumbColourId, ink);
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffc9ced6));
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    caption.setText (text, juce::dontSendNotification);
    caption.setJustificationType (juce::Justification::centred);
    caption.setColour (juce::Label::textColourId, dim);
    caption.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    addAndMakeVisible (caption);
}

void KnokkinAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (10.0f), 10.0f);

    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (30.0f).withStyle ("Bold")));
    g.drawText ("KNOKKIN'", 26, 18, getWidth() - 52, 36, juce::Justification::centredLeft);

    g.setColour (accent);
    g.fillRect (27, 58, 46, 3);

    g.setColour (dim);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    g.drawText ("808 BASS ENGINE  -  EIGHTFOLD AUDIO", 84, 50, getWidth() - 120, 18,
                juce::Justification::centredLeft);

    g.setColour (accent2);
    g.setFont (juce::Font (juce::FontOptions (9.0f)));
    g.drawText ("V0.1  -  MIDI IN  -  MONO 808", 27, getHeight() - 26, getWidth() - 54, 14,
                juce::Justification::centredLeft);
}

void KnokkinAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (26, 0);
    area.removeFromTop (86);
    area.removeFromBottom (30);

    const int gap = 12;
    const int w = (area.getWidth() - 3 * gap) / 4;

    juce::Slider* sliders[]  = { &tune, &decay, &drive, &level };
    juce::Label*  captions[] = { &tuneName, &decayName, &driveName, &levelName };

    for (int i = 0; i < 4; ++i)
    {
        auto col = area.removeFromLeft (w);
        captions[i]->setBounds (col.removeFromTop (16));
        sliders[i]->setBounds (col.withTrimmedTop (6).withTrimmedBottom (4));
        area.removeFromLeft (gap);
    }
}
