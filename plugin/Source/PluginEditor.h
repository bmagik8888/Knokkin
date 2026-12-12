#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "FaceKit.h"

/// The piano roll (the ROLL page): click an empty step to add a stop, click a stop to remove it, drag it up or down to
/// change its note, drag its end to change its length, right-click to make it slide in, wheel to zoom. It paints in
/// the face's units (k = the face's scale), so it matches the rest of the screen at every size.
struct LineView : juce::Component
{
    explicit LineView (KnokkinProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat() / k; }
    juce::Rectangle<float> grid() const;
    double tickAtX (float x) const;
    float xOf (double t) const;
    int tickAt (float x) const;
    int noteAt (float y) const;
    float rowY (int n) const;
    int lo() const { return 18; }
    int hi() const { return 52; }
    KnokkinProcessor& proc;
    face::Palette pal;
    float k = 1;
    double viewT0 = 0, viewLen = 0;
    int dragTick = -1, dragStartNote = 0, mode = 0; float dragY0 = 0; bool moved = false, addedNow = false;
};

/// The plug-in's screen: the desktop app's face, drawn the same way in the same places (760 x 470 units scaled to the
/// window): the header with the 808 picker, its die, the badge and the commands; the car on its street with its parts
/// as controls; RESET, the theme arrows and die, the genre with its die and lock; the glass panel with the four knobs
/// and their locks, the line with its bar locks, KNOKK, EDIT ROLL and NEURAL NOTE; the notes and the scope. The other
/// pages (KNOKK BANK, STEREO DECK, THEME BANK, GENRE, KEY, NEURAL NOTE, the piano roll) are the desktop's too.
class KnokkinEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit KnokkinEditor (KnokkinProcessor&);
    ~KnokkinEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    enum Page { front, deck, roll, neural, themes, genres, keys, bank };
    void setPage (Page p);

private:
    using R = face::R; using P = face::P;
    void timerCallback() override;
    // the face
    P toFace (P p) const { return { (p.x - ox) / sc, (p.y - oy) / sc }; }
    void btn (const juce::String& id, R r) { buttons.push_back ({ id, r }); }
    bool over (R r) const { return r.contains (mouse); }
    juce::String hitAt (P p) const;
    R btnRect (const juce::String& id) const;
    void drawHeader (juce::Graphics&);
    void drawSizeChip (juce::Graphics&, float rightEdge);
    void drawHero (juce::Graphics&);
    void drawFrontPicks (juce::Graphics&);
    void drawHotspots (juce::Graphics&);
    void drawStrip (juce::Graphics&);
    void drawLineMap (juce::Graphics&, R r);
    void drawNoteRow (juce::Graphics&);
    void drawScope (juce::Graphics&, R r, int sound);
    void drawMini (juce::Graphics&, const juce::String& id, const juce::String& text, float x, float y, int align);
    void drawBank (juce::Graphics&);
    void drawBackdrop (juce::Graphics&);
    void drawPanel (juce::Graphics&, R r);
    void chip (juce::Graphics&, const juce::String& id, R r, const juce::String& label, bool on, bool hot = false, float font = 8.5f);
    void drawThemeBank (juce::Graphics&);
    void drawGenrePicker (juce::Graphics&);
    void drawKeyPicker (juce::Graphics&);
    void drawDeck (juce::Graphics&);
    void drawLcd (juce::Graphics&);
    void deckButton (juce::Graphics&, const juce::String& id, R r, const juce::String& label, bool on, float font, const juce::String& number = {});
    void drawNeural (juce::Graphics&);
    void nnRow (juce::Graphics&, const juce::String& id, float y, const juce::String& label, const juce::String& value);
    void drawRollPage (juce::Graphics&);
    juce::Image heroImage();
    R photoFit (int body) const;
    // actions
    void click (const juce::String& id, bool right);
    void setTheme (int i, bool remember = true);
    void stepTheme (int dir);
    void randomTheme (bool family = false);
    void randomGenre();
    void randomSound();
    void stepSound (int dir);
    void selectSound (int i);
    void generate();
    void togglePlay();
    void stepZoom (int dir);
    void saveMidi();
    void saveWav();
    void loadFile();
    void importMidi (const juce::File& f);
    void dragOut (const juce::String& id);
    void neuralCommand (const juce::String& id, bool back);
    void patternCommand (const juce::String& id, bool back);
    // the processor's values
    float pv (const char* id) const { return proc.params.getRawParameterValue (id)->load(); }
    int sound() const { return juce::jlimit (0, proc.soundCount() - 1, (int) pv ("sound")); }
    int sectionOf (int s) const;
    std::vector<int> sectionItems (int section) const;
    int bodyIndex() const;
    juce::String noteName (int n) const;
    juce::String keyName (int k) const;
    face::Palette T;
    int shownTheme = -1;

    KnokkinProcessor& proc;
    LineView rollView;
    Page page = front, genreBack = front, nnBack = front;
    float sc = 1.5f, ox = 0, oy = 0;
    P mouse { -100, -100 };
    std::vector<std::pair<juce::String, R>> buttons;
    int bankTab = 0, themeFamily = 0, themePage = 0;
    std::vector<int> themeHistory; int themeHistPos = -1;
    bool nnBassOnly = true; int nnRange = 1;   // Knokk Finder: the low end, up to C3
    // dragging a knob or a value, or a file out of the plug-in
    juce::String dragId, pressId; float dragY0 = 0, dragV0 = 0; bool dragStarted = false;
    juce::Image hero, carImg, shadeImg; juce::String heroKey, carKey, shadeKey;
    juce::Image carImage();
    juce::Image shadeImage();
    void drawCar (juce::Graphics&, double level, double t, bool still = true);
    // the stage (street, car, shade) and the frosted backdrop, made once at the window's pixels and copied 1:1 each
    // frame: a copy is cheap, a rescale every frame is what made the plug-in heavy
    juce::Image stageComposite(), backdropImage();
    juce::Image comp, back; juce::String compKey, backKey;
    juce::String lastSig;
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinEditor)
};
