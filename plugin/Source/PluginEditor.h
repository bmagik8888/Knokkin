#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

/// The KNOKKIN' look: knobs with a lit arc in the theme's colour, dark pill buttons with a coloured rim.
struct KnokkLook : juce::LookAndFeel_V4
{
    KnokkLook();
    juce::Colour accent { 0xffff3030 };   // the worn theme's colour
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

/// The line: bars, stops, slides and the playhead. Editing, like the desktop's piano roll: click an empty step to
/// add a stop, click a stop to remove it, drag it up or down to change its note, drag its end to shorten it,
/// right-click to make it slide in. The big one (ROLL page) has a keyboard, note names and zoom (wheel).
struct LineView : juce::Component
{
    LineView (KnokkinProcessor& p, bool bigRoll) : proc (p), big (bigRoll) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Rectangle<float> grid() const;
    double tickAtX (float x) const;
    float xOf (double t) const;
    int tickAt (float x) const;
    int noteAt (float y) const;
    int lo() const { return big ? 18 : 20; }
    int hi() const { return big ? 52 : 46; }
    KnokkinProcessor& proc;
    bool big;
    double viewT0 = 0, viewLen = 0;   // the visible ticks (0 = the whole line)
    int dragTick = -1, dragStartNote = 0, mode = 0; float dragY0 = 0; bool moved = false, addedNow = false;
};

/// A box to drag into the DAW: the line as MIDI, the line as audio, the sound, or Neural Note's notes.
struct DragOut : juce::Component
{
    enum Kind { midi, wav, sound, neural };
    DragOut (KnokkinProcessor& p, Kind k) : proc (p), kind (k) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    KnokkinProcessor& proc; Kind kind; bool dragging = false; bool bassOnly = true;
};

/// The notes Neural Note found: every note grey, the kept ones in the theme's colour.
struct NeuralView : juce::Component
{
    explicit NeuralView (KnokkinProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    KnokkinProcessor& proc; bool bassOnly = true;
};

class KnokkinEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit KnokkinEditor (KnokkinProcessor&);
    ~KnokkinEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    enum Page { front, deck, roll, neural };
    void setPage (Page p);

private:
    void timerCallback() override;
    void fillSounds();
    void pickSection (int s);
    void stepSound (int dir);
    void randomSound();
    void randomGenre();
    void setTheme (int i, bool remember = true);
    void stepTheme (int dir);
    void importMidi (const juce::File& f);
    juce::Colour accent() const;
    juce::Slider* addKnob (const juce::String& id, const juce::String& name, const juce::String& unit, juce::OwnedArray<juce::Slider>& into);

    KnokkinProcessor& proc;
    KnokkLook look;
    juce::Image stage;
    Page page = front;
    juce::OwnedArray<juce::TextButton> pageBtns;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    // front
    juce::OwnedArray<juce::Slider> knobs;
    juce::ComboBox genreBox, keyBox, barsBox, soundBox, themeBox;
    juce::TextButton themeBack { "<" }, themeFwd { ">" }, themeDice { "RANDOM" };
    std::vector<int> themeHistory; int themeHistPos = -1, shownTheme = -1;
    juce::TextButton knokkBtn { "KNOKK" }, playBtn { "PLAY" }, clearBtn { "CLEAR" }, genreDice { "RND" }, soundDice { "RND" },
        prevBtn { "<" }, nextBtn { ">" };
    juce::ToggleButton patternBtn { "PLAY LINE WITH DAW" }, lockBtn { "LOCK" };
    juce::OwnedArray<juce::TextButton> sectionBtns;
    LineView lineView, rollView;
    DragOut dragMidi, dragWav, dragSound, dragNeural;
    // deck
    juce::OwnedArray<juce::Slider> deckKnobs, fxSliders;
    juce::OwnedArray<juce::ToggleButton> fxBtns;
    juce::ComboBox filterBox, legatoBox;
    // neural
    NeuralView neuralView;
    juce::TextButton captureBtn { "CAPTURE" }, loadBtn { "LOAD AUDIO" }, transcribeBtn { "TRANSCRIBE" }, useLineBtn { "USE AS 808 LINE" };
    juce::ToggleButton keepBass { "KEEP ONLY THE BASS LINE" };
    juce::Slider nnSens, nnSplit, nnMin;
    juce::ComboBox nnRange;
    std::unique_ptr<juce::FileChooser> chooser;

    int section = 0, lastSound = -1;
    std::vector<int> sectionItems;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinEditor)
};
