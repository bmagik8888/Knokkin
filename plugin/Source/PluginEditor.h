#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "FaceKit.h"
#include <set>

/// One note of the piano roll. The 808 plays one note at a time, so the roll keeps the line monophonic.
struct PNote { int start = 0, len = 6, pitch = 29, vel = 100; bool slide = false, mute = false; int swoop = 0, pan = 0, swAt = 0, swLen = 2; };   // swAt / swLen: where the slide note starts after the note and how long it glides (round 63)   // pan -64..63   // swoop: the slide note, semitones from the note (FL Studio slide notes)

/// EDIT ROLL: the FL Studio piano roll's way of working, on the 808 line. Tools: draw, paint, select, slice, erase,
/// mute; snap from none to a bar; a velocity lane; zoom and scroll both ways; copy, cut, paste, duplicate, delete,
/// transpose, nudge, undo and redo (FL's shortcuts); and the edit tools: quantize, chop, glue, legato, arpeggiate,
/// flip, humanize, randomize, fit to the scale, slide, mute, half and double length. It draws in the face's units
/// (k = the face's scale) so it matches the rest of the screen.
struct LineView : juce::Component
{
    enum Tool { Draw, Paint, Select, Slice, Erase, Mute, ZoomT, PlayT };   // FL: P B E C D T Z Y
    explicit LineView (KnokkinProcessor& p) : proc (p) { setWantsKeyboardFocus (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverPos = { -100, -100 }; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    /// A note's name as it lands in the DAW (the exported octave) in the deck's naming (FL C5, standard C4, Ableton C3).
    juce::String nameOf (int n) const;
    bool showKeys = false;                  // the shortcut sheet over the roll (F1 or KEYS)
    int laneMode = 0;                       // the control lane under the notes: 0 VELOCITY, 1 PAN (FL's control target)
    bool slideDraw = false;                 // FL's slide toggle: new notes drawn over a note become its slide note

    // the model: the processor's line as notes, and back
    std::vector<PNote> notes() const;
    void commit (std::vector<PNote> n, const juce::String& message);
    void snapshot();
    void undo();
    void redo();
    void op (const juce::String& id);
    void selectAll() { sel.clear(); for (auto& n : notes()) sel.insert (n.start); repaint(); }
    juce::String info() const;
    juce::String toolHint() const;
    static const char* toolName (int t);
    static const char* snapName (int i);
    int snapTicks() const;
    void fit();
    void zoom (double factor, float aroundX);

    KnokkinProcessor& proc;
    face::Palette pal;
    float k = 1;
    Tool tool = Draw;
    int snapIndex = 3, lastLen = 6, topPitch = 46;
    float rowH = 9;
    bool keyRows = true, ghost = true, inScale = true;
    double viewT0 = 0, viewLen = 0;
    std::set<int> sel;                      // selected notes, by start tick
    juce::Point<float> hoverPos { -100, -100 };
    std::function<void()> onHover;          // the editor repaints the info line under the roll

private:
    enum Drag { None, Move, Resize, PaintD, Rubber, SliceD, EraseD, MuteD, Lane, Scroll, LaneRubber, LaneLine, Hand, DrawLen, ResizeL, ZoomBox, Scrub, RulerSel, KeyZoom, LaneGroup, SlideMove, SlideLen, PendingDraw, RulerPick };
    // FL's note properties box (double-click a note): velocity, pan, slide note, porta, mute, start, length
    int propsAt = -1; std::vector<PNote> propsBefore;
    juce::Rectangle<float> propsBox() const;
    void propsChange (int field, int dir);
    int lastSnapIndex = 3; bool copyDrag = false;
    juce::Rectangle<float> panel() const { return { 0, 0, 712, 320 }; }
    juce::Rectangle<float> grid() const { return { 44, 20, 664, 222 }; }
    juce::Rectangle<float> keysR() const { return { 4, 20, 38, 222 }; }
    juce::Rectangle<float> ruler() const { return { 44, 4, 664, 15 }; }
    juce::Rectangle<float> lane() const { return { 44, 248, 664, 54 }; }
    juce::Rectangle<float> laneTab() const { return { 4, 248, 38, 54 }; }   // VEL / PAN: click to switch
    int laneValue (const PNote& n) const { return laneMode == 0 ? n.vel : n.pan + 64; }   // 0..127 shown
    void setLaneValue (PNote& n, int v) const { if (laneMode == 0) n.vel = juce::jlimit (1, 127, v); else n.pan = juce::jlimit (-64, 63, v - 64); }
    juce::Rectangle<float> scrollR() const { return { 44, 307, 664, 6 }; }
    double vt() const { int t = proc.currentLine()->ticks; return viewLen > 0 ? std::min (viewLen, (double) t) : t; }
    float tx (double t) const { auto g = grid(); return g.getX() + (float) ((t - viewT0) / vt()) * g.getWidth(); }
    double tickAtX (float x) const { auto g = grid(); return viewT0 + (x - g.getX()) / g.getWidth() * vt(); }
    float py (int n) const { return grid().getY() + (topPitch - n) * rowH; }
    int pitchAt (float y) const { return topPitch - (int) std::floor ((y - grid().getY()) / rowH); }
    int snapFloor (double t, bool free) const;
    int snapRound (double t, bool free) const;
    int fitPitch (int p) const;
    bool inKey (int p) const;
    int noteAt (const std::vector<PNote>& ns, juce::Point<float> p, bool& edge) const;
    int slideAt (const std::vector<PNote>& ns, juce::Point<float> p, bool& edge) const;   // a slide note under the mouse (by its note)
    juce::Rectangle<float> slideRect (const PNote& n) const;
    void audition (int pitch) { proc.audition (pitch); }
    juce::Point<float> pos (const juce::MouseEvent& e) const { return e.position / k; }
    void clamp();

    Drag drag = None;
    juce::Point<float> down;
    std::vector<PNote> before, clip;
    int downTick = 0, downPitch = 0, anchor = -1, lastPaint = -1, pasteAt = 0;
    double handT0 = 0; int handTop = 0;
    bool changed = false, muteTo = false, freeSnap = false;
    std::vector<std::shared_ptr<knokk::Line>> undoS, redoS;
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
    void setBankTab (int t) { bankTab = t; }   // the test's pictures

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
    void drawScope (juce::Graphics&, R r, const knokk::Sound& s);
    void drawMini (juce::Graphics&, const juce::String& id, const juce::String& text, float x, float y, int align);
    void drawBank (juce::Graphics&);
    void drawYours (juce::Graphics&, R tr);
    void drawFavs (juce::Graphics&, R tr);     // the bank's FAVS tab: go-to sounds, themes and cars (round 55)
    void favCommand (const juce::String& id, bool right);   // the bank's YOURS tab: your own packs, their artwork and sounds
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
    void selectUserSound (int i);
    void yoursCommand (const juce::String& id);
    void addYourSounds (bool folder);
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
    bool usingYours() const { return proc.userSound.load() >= 0; }
    const knokk::Sound& cur() const { return proc.currentSound(); }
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
    int yourPack = 0, yourPage = 0, packPage = 0; bool removeArmed = false;   // the YOURS tab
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
