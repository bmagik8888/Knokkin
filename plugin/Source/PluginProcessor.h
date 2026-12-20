#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Dsp.h"
#include "Writer.h"
#include "PluginThemes.h"
#include "NeuralNet.h"
#include "KitLibrary.h"
#include "UserSounds.h"
#include "Beat.h"
#include "Types808.h"
#include "Favorites.h"
#include "Knobs.h"
#include "Loopback.h"
#include <array>

/// KNOKKIN' as a plug-in: an 808 instrument for any DAW. It plays MIDI from the DAW through the KNOKK BANK and the
/// desktop engine (unison, envelope, FM, filter, growl, sub, nine effects); it writes its own 808 line (KNOKK) which
/// plays locked to the DAW's tempo and bar position and goes out as MIDI; it can CAPTURE audio coming into it (or take
/// a dropped WAV) and turn it into notes with NEURAL NOTE; and the line, its audio and the sound can be dragged into
/// the DAW as MIDI or WAV.
class KnokkinProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    KnokkinProcessor();
    ~KnokkinProcessor() override;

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

    // ---- the line
    void knokk (bool newSeed = true);
    void clearLine();
    void setLine (std::shared_ptr<knokk::Line> l) { if (! keepKnobBase) knobBase.reset(); knokk::relink (*l); const juce::SpinLock::ScopedLockType lk (lineLock); line = std::move (l); }
    void knobsMoved();                 // ROLLS, SLIDE, DENSITY moved: the line follows at once (round 64)
    std::shared_ptr<knokk::Line> knobBase;   // the person's own line before the knobs worked on it
    std::array<float, 3> knobSeen { -1, -1, -1 }; bool keepKnobBase = false;
    std::shared_ptr<const knokk::Line> currentLine() const { const juce::SpinLock::ScopedLockType l (lineLock); return line; }
    int theme() const { return juce::jlimit (0, (int) pluginThemes().size() - 1, (int) params.getRawParameterValue ("theme")->load()); }
    int genre() const;
    double playTick() const { return playTickNow.load(); }
    bool isRunning() const { return running.load(); }
    double tempo() const { return lastBpm.load(); }
    float meter() const { return meterNow.load(); }
    void audition (int note) { auditionNote.store (note); }
    std::atomic<bool> internalPlay { false };
    std::atomic<double> playFromPpq { -1 };
    std::atomic<double> nowPpq { 0 }, resumePpq { 0 };   // round 58: FL's Ctrl+Space pause and continue (standalone)
    void playFrom (double ppq) { playFromPpq.store (std::max (0.0, ppq)); internalPlay.store (true); }   // the roll's ruler (standalone)
    juce::String statusText;
    int soundCount() const { return (int) bank().size(); }

    // ---- the front, as on the desktop: knob locks, bar locks, the car's body and paint, reset
    std::array<bool, 4> knobLock { { false, false, false, false } };   // ROLLS, SLIDE, DRIVE, DENSITY
    std::vector<bool> barLock;
    static juce::File carPickFile(); static void saveCarPick (int body); static int loadCarPick();
    int body = -1, paint = 0;          // -1: the theme's own car; paint in degrees (-60..60)
    bool generated = false;            // the line came from KNOKK, so moving a knob writes it again
    std::atomic<double> internalBpm { 140 };
    bool barLocked (int b) const { return b >= 0 && b < (int) barLock.size() && barLock[(size_t) b]; }
    void toggleBarLock (int b);
    void randomizeKnobs();
    void rewrite();                    // the same line written again (knob moves, pattern changes)
    void resetFront();
    void setBars (int choice);         // the line repeats to fill a longer loop, or keeps its first bars
    void pickGenre (int g, const juce::String& how);
    double shownBpm() const { return running.load() ? lastBpm.load() : internalBpm.load(); }
    int bars() const { return barChoices[std::clamp ((int) params.getRawParameterValue ("bars")->load(), 0, 6)]; }
    int key() const { return (int) params.getRawParameterValue ("key")->load(); }
    void setParam (const juce::String& id, float value);
    // ---- how lines are written: the deck's PATTERN and GRID rows
    int patMode = 3, subStyle = 0, quantIndex = 1, octShift = 0, rangeLow = 22, rangeHigh = 46, nameStyle = 1;
    juce::String patternStatus() const;
    /// The front's PATTERN lock: locked (the default), the pattern mode stays as chosen; unlocked, every KNOKK picks
    /// CREATIVE, COMPLEX or KITS for you (like an unlocked knob rolls).
    bool patLock = true;
    int type808 = 0;
    knokk::KnobReport lastKnobs;   // what ROLLS, SLIDE and DENSITY did to the last line (Knobs.h)   // the deck's 808 TYPE (Types808.h): 0 the genre's own, else one of WavGrind's patterns or Splice's types
    static juce::String patName (int m) { return m == 0 ? "CREATIVE" : m == 1 ? "COMPLEX" : m == 2 ? "SUB" : "KITS"; }
    // ---- the key's scale and how notes are spelled (# or b)
    int scaleMode = 0;   // 0 the key's own (natural minor or major), then the modes, pentatonics and blues
    int spelling = 0;    // 0 as the key is written, 1 sharps, 2 flats
    static const juce::StringArray& scaleNames();
    std::vector<int> scaleSteps() const;
    juce::String noteSpelled (int pc) const;
    juce::String keyLabel (int k) const;
    std::shared_ptr<knokk::Line> heardLine;
    // ---- MIDI KITS (patMode 3): a pattern from the person's own MIDI packs, fitted to the genre, sound and key
    juce::String lastKit;
    bool writeKit (knokk::Line& l);
    // ---- the stereo deck's RANDOM and LOCK
    bool deckLock = false;
    void randomDeck();
    // the deck's own UNDO / REDO / RESET (round 63): every knob, button and effect of the stereo deck. A change is
    // kept as one step once it has settled (a knob turn is one step, not every value it passed)
    void deckUndo();
    void deckRedo();
    void deckReset();
    int deckUndoCount() const { return (int) deckUndoS.size(); }
    int deckRedoCount() const { return (int) deckRedoS.size(); }
    // ---- each genre's own sound
    int soundForGenre (int g) const;
    // ---- YOUR SOUNDS: the person's own 808s, basses, donks, subs and Reese basses (UserSounds.h)
    std::atomic<int> userSound { -1 };   // -1: the bank's sound plays; otherwise one of YOUR SOUNDS
    const knokk::Sound& currentSound() const;
    juce::String currentSoundName() const { auto& s = currentSound(); return juce::String (s.name); }
    void chooseUserSound (int i);
    void chooseBankSound (int i);
    std::shared_ptr<const std::vector<knokk::Sound>> userList() const { const juce::SpinLock::ScopedLockType l (userLock); return userShared; }
    void refreshUserSounds();            // after adding or removing: take the library's list now
    // ---- every MIDI dragged or saved goes into Documents/KNOKKIN/MIDI/<date>/ too, named by genre, key, BPM and sound
    juce::File autoSaveMidi (const std::vector<uint8_t>& bytes, const juce::String& what);
    juce::File lastAutoSave; bool autoSave = true;
    // ---- what CAPTURE and LOAD hear: the bass engine finds the bass line, its key and its chords, and the patterns
    // follow them; everything lands on the bar grid at the loop's own tempo
    std::atomic<bool> followPending { false };
    bool autoFollow = false, following = false, hasHeard = false;
    knokk::Loop heardLoop;
    void followHeard();                 // the heard bass line becomes the line (message thread)
    void followNotes (std::vector<knokk::NeuralNote> notes, bool fromNetwork);
    void findFromMidi (std::vector<knokk::NeuralNote> notes, double bpm, const juce::String& name);
    void setFollowing (bool on);
    double loopBpm = 0; int loopBars = 0;
    // ---- the captured beat's kick: while it's followed, every KNOKK (COMPLEX, CREATIVE, KITS) lands on it
    knokk::Rhythm beatRhythm; bool followBeat = false;
    juce::String captureSource;          // where CAPTURE heard the beat: the side-chain or the computer's own sound
    int liveBarsDone = 0; double capDelayMs = 0;
    void liveListen();
    void finishCapture (std::vector<float> a, double bpm, int nb, float peak);                   // while capturing: each finished bar updates the 808 to the kicks heard so far
    // ---- the KNOKK history: every pattern KNOKK (or CAPTURE) wrote, to step back to from the front's UNDO / REDO
    std::vector<std::shared_ptr<const knokk::Line>> history; int historyPos = -1;
    void remember();
    bool historyStep (int dir);
    juce::String historyLabel() const { return history.empty() ? juce::String ("0/0") : juce::String (historyPos + 1) + "/" + juce::String ((int) history.size()); }
    // ---- MIDI from the DAW: notes from C3 (48) up are the exported octave (kMidiShift), lower ones the 808 register
    static int midiIn (int n) { return n >= 48 ? n - knokk::kMidiShift : n; }
    juce::String lastRhythm;             // the kit a COMPLEX or CREATIVE rhythm came from
    std::atomic<bool> loopOn { false };
    bool hasLoop() const { const juce::SpinLock::ScopedLockType l (loopLock); return ! loopAudio.empty(); }
    bool captureWaiting() const { return capArmed.load(); }

    // ---- drag-out files (written to the temp folder)
    juce::File writeMidiFile();
    juce::File writeWavFile();     // the line played by the engine, one loop, with the deck and effects
    juce::File writeSoundFile();   // the sound that is loaded, as a one-shot at C

    // ---- capture: what comes into the plug-in's input while CAPTURE is on
    bool hasInput() const { return getTotalNumInputChannels() > 0; }
    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    double captureSeconds() const { return capWrite.load() / juce::jmax (1.0, sr); }
    float inputLevel() const { return inLevel.load(); }

    // ---- NEURAL NOTE
    bool loadAudioFile (const juce::File& f);
    void transcribe();
    void cancelTranscribe() { nnCancel.store (true); }
    void renote();   // settings changed: notes again from the network's output, no network run
    std::vector<knokk::NeuralNote> neuralNotes (bool bassOnly) const;
    void neuralToLine (bool bassOnly);
    /// Notes in seconds become the line: the 1/32 grid at the DAW's tempo, folded into the 808 register, the loop as long as them.
    void notesToLine (const std::vector<knokk::NeuralNote>& notes, const juce::String& what, double atBpm = -1);
    juce::File writeNeuralMidi (bool bassOnly);
    knokk::NeuralSettings nnSettings;
    std::atomic<bool> nnBusy { false };
    /// A message the transcription left for the screen (it runs on its own thread), taken once.
    juce::String takeNeuralStatus() { const juce::ScopedLock sl (nnLock); auto s = nnStatus; nnStatus = {}; return s; }
    std::atomic<float> nnProgress { 0 };
    juce::String nnSourceName;
    double nnSourceSeconds() const { const juce::ScopedLock sl (nnLock); return nnRate > 0 ? nnAudio.size() / nnRate : 0; }
    bool nnHasSource() const { const juce::ScopedLock sl (nnLock); return ! nnAudio.empty(); }
    bool nnHasResult() const { const juce::ScopedLock sl (nnLock); return nnFrames > 0; }

private:
    knokk::Engine engine;
    std::shared_ptr<const knokk::Line> line;
    juce::SpinLock lineLock;
    uint32_t seed = 0x5EED0001;
    std::atomic<double> playTickNow { 0 }, lastBpm { 120 };
    std::atomic<bool> running { false };
    std::atomic<float> meterNow { 0 }, inLevel { 0 };
    std::atomic<int> auditionNote { -1 };
    double internalPpq = 0, lastTickEnd = -1; bool wasDawPlaying = false;
    long long releaseAt = -1; int patNote = -1;
    double sr = 44100;
    float meterEnv = 0;
    int auditionLeft = 0, auditionPlaying = -1;

    std::vector<float> capBuf; std::atomic<int> capWrite { 0 }; std::atomic<bool> capturing { false }, capArmed { false };
    std::atomic<double> capBpm { 0 };
    std::vector<float> loopAudio; double loopRate = 44100; mutable juce::SpinLock loopLock;
    // the audio thread's working lists, made once so playing never allocates memory
    struct PEv { int at; int kind; int note; bool slide; int vel; int pan = 0; };   // kind 4: a slide note (the 808 glides to its pitch)
    struct PHit { double at; long long k; int idx; };
    std::vector<PEv> evBuf; std::vector<PHit> hitBuf; juce::MidiBuffer outBuf; std::vector<float> monoBuf;
    void setLoopAudio (const std::vector<float>& a, double rate, double bpm, int bars, bool playIt);

    mutable juce::CriticalSection nnLock;
    std::vector<float> nnAudio; double nnRate = 0;
    std::vector<float> nnNote, nnOnset; int nnFrames = 0;
    std::vector<knokk::NeuralNote> nnNotes;
    juce::String nnStatus;
    std::atomic<bool> nnCancel { false };
    std::unique_ptr<std::thread> nnThread;

    void writeLine();
    bool kitRhythm (knokk::Rhythm& out);
    std::vector<float> capturedSoFar (double& bpm, int& bars, bool whole);
    knokk::Loopback loopback; std::atomic<int> capLoopMark { -1 }; bool loopbackOn = false;
    void writeSimple (const knokk::Loop& a, knokk::Line& l) const;
    void finishLine (knokk::Line& l) const;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties buses();
    void syncEngine (knokk::Engine& e) const;
    void timerCallback() override;
    static const juce::StringArray& deckIds();
    std::vector<float> deckNow() const;
    void deckApply (const std::vector<float>& v);
    void deckWatch();
    std::vector<std::vector<float>> deckUndoS, deckRedoS;
    std::vector<float> deckSeen, deckFrom; bool deckMoving = false; int deckSettle = 0;
    std::shared_ptr<const std::vector<knokk::Sound>> userShared, userAudio;   // userAudio: the audio thread's own copy
    std::vector<std::shared_ptr<const std::vector<knokk::Sound>>> userRetired;   // let go on the screen's thread
    mutable juce::SpinLock userLock;
    int userSeen = -1; juce::String userPending;   // a saved choice waiting for the library to be read
    std::vector<uint8_t> lastSavedBytes;
    juce::File tempFile (const juce::String& kind, const juce::String& ext) const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnokkinProcessor)
};
