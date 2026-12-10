#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

/// The dark red KNOKKIN' look: knobs with a lit arc, dark pill buttons with a red rim.
struct KnokkLook : juce::LookAndFeel_V4
{
    KnokkLook();
    juce::Colour accent { 0xffff3030 };   // the worn theme's colour
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

/// The line, like the desktop's KNOKKIN' LINE: bars, stops, slides and the playhead.
struct LineView : juce::Component
{
    explicit LineView (KnokkinProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    /// Editing, like a small piano roll: click an empty step to add a stop, click a stop to remove it, drag a stop up
    /// or down to change its note, right-click a stop to make it slide in.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Rectangle<float> grid() const;
    int tickAt (float x) const;
    int noteAt (float y) const;
    static constexpr int lo = 20, hi = 46;   // the 808's register, fixed so editing never rescales the view
    KnokkinProcessor& proc;
    int dragTick = -1, dragStartNote = 0; float dragY0 = 0; bool moved = false, addedNow = false;
};

/// Drag this into the DAW to drop the line as a MIDI clip.
struct DragMidi : juce::Component
{
    explicit DragMidi (KnokkinProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    KnokkinProcessor& proc; bool dragging = false;
};

class KnokkinEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KnokkinEditor (KnokkinProcessor&);
    ~KnokkinEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void fillSounds();
    void pickSection (int s);
    void stepSound (int dir);
    void randomSound();
    void randomGenre();
    void setTheme (int i, bool remember = true);
    void stepTheme (int dir);
    juce::Colour accent() const;

    KnokkinProcessor& proc;
    KnokkLook look;
    juce::Image stage;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    juce::StringArray knobIds { "rolls", "slide", "drive", "density", "tail", "volume" };
    juce::ComboBox genreBox, keyBox, barsBox, soundBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAtt, keyAtt, barsAtt;
    juce::ComboBox themeBox;
    juce::TextButton themeBack { "<" }, themeFwd { ">" }, themeDice { "RANDOM" };
    std::vector<int> themeHistory; int themeHistPos = -1, shownTheme = -1;
    juce::TextButton knokkBtn { "KNOKK" }, playBtn { "PLAY" }, clearBtn { "CLEAR" }, genreDice { "?" }, soundDice { "?" },
        prevBtn { "<" }, nextBtn { ">" };
    juce::ToggleButton patternBtn { "PLAY LINE WITH DAW" }, lockBtn { "LOCK" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> patternAtt, lockAtt;
    juce::OwnedArray<juce::TextButton> sectionBtns;
    LineView lineView;
    DragMidi dragMidi;
    int section = 0, lastSound = -1;
    std::vector<int> sectionItems;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinEditor)
};
