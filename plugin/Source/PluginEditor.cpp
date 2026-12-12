#include "PluginEditor.h"
#include "StageArt.h"
#include "BinaryData.h"
#include <iostream>

using namespace face;

namespace
{
// the desktop's fixed places (Hero.cs, MainForm.cs)
const R HeroR (7, 61, 746, 300), PanelR (24, 314, 712, 110), MapR (286, 320, 298, 98), NewLineR (594, 320, 136, 34),
        EditBtnR (594, 358, 136, 18), ScopeR (470, 430, 170, 28), StripR (24, 20, 168, 26), PrevR (24, 20, 29, 26),
        NextR (163, 20, 29, 26), LabelR (53, 20, 110, 26), TrainsR (24, 66, 712, 390), DeckR (22, 68, 716, 382), LcdR (38, 104, 252, 104);
const char* kKnobIds[] = { "rolls", "slide", "drive", "density" };
const char* kKnobNames[] = { "ROLLS", "SLIDE", "DRIVE", "DENSITY" };
const float kKnobDef[] = { 30, 0, 0, 40 };
const char* kTabNames[] = { "808s", "BASS", "DONK", "REESE", "SUBS" };
const char* kFlats[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
const char* kSharps[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const int kSizeSteps[] = { 60, 75, 90, 100, 115, 130, 150, 175, 200, 250 };
const char* kNameStyles[] = { "FL C5", "STD C4", "ABL C3" };
const int kNameShift[] = { 1, 0, -1 };
struct NnRangeDef { const char* name; int lo, hi; };
const NnRangeDef kNnRanges[] = { { "ALL KEYS", 21, 108 }, { "BASS - TO C3", 21, 48 }, { "LOW - TO C2", 21, 36 }, { "ABOVE C2", 36, 108 } };
struct MiniDef { const char* id; const char* label; float lo, hi; const char* unit; };
const MiniDef kMinis[] = { { "unison", "UNISON", 1, 8, "" }, { "detune", "DETUNE", 0, 50, "\xc2\xa2" }, { "spread", "SPREAD", 0, 100, "%" }, { "unilevel", "LEVEL", 0, 100, "%" },
                           { "growl", "GROWL", 0, 100, "%" }, { "sub", "SUB", 0, 100, "%" }, { "fm", "FM", 0, 100, "%" }, { "swing", "SWING", 0, 100, "%" },
                           { "cutoff", "CUTOFF", 0, 100, "%" }, { "reso", "RESO", 0, 100, "%" }, { "attack", "ATTACK", 0, 200, " ms" }, { "decay", "DECAY", 1, 2000, " ms" },
                           { "sustain", "SUSTAIN", 0, 100, "%" }, { "release", "RELEASE", 1, 400, " ms" } };
bool isBlack (int n) { int m = ((n % 12) + 12) % 12; return m == 1 || m == 3 || m == 6 || m == 8 || m == 10; }
double frames() { return juce::Time::getMillisecondCounterHiRes() / 1000.0 * 60.0; }
}

// ---------------------------------------------------------------------------------------------- the piano roll

juce::Rectangle<float> LineView::grid() const { return area().reduced (10).withTrimmedTop (18).withTrimmedBottom (14).withTrimmedLeft (34); }

float LineView::xOf (double t) const
{
    auto a = grid(); double len = viewLen > 0 ? viewLen : proc.currentLine()->ticks;
    return a.getX() + (float) ((t - viewT0) / len) * a.getWidth();
}

double LineView::tickAtX (float x) const
{
    auto a = grid(); double len = viewLen > 0 ? viewLen : proc.currentLine()->ticks;
    return viewT0 + (x - a.getX()) / a.getWidth() * len;
}

int LineView::tickAt (float x) const
{
    auto ln = proc.currentLine();
    return juce::jlimit (0, ln->ticks - 6, (int) std::floor (tickAtX (x) / 6.0) * 6);
}

int LineView::noteAt (float y) const
{
    auto a = grid();
    return juce::jlimit (lo(), hi() - 1, lo() + (int) std::floor ((a.getBottom() - y) / a.getHeight() * (hi() - lo())));
}

float LineView::rowY (int n) const
{
    auto a = grid(); float rowH = a.getHeight() / (float) (hi() - lo());
    return a.getBottom() - (n - lo() + .5f) * rowH;
}

void LineView::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (k));
    auto r = area();
    fillRound (g, r, 6, A (mix (pal.ink, juce::Colours::black, .45), .95)); strokeRound (g, r.reduced (.5f), 6, pal.edge);
    auto ln = proc.currentLine();
    if (viewLen <= 0 || viewLen > ln->ticks) { viewLen = 0; viewT0 = 0; }
    int bars = std::max (1, ln->ticks / knokk::TPB);
    spaced (g, "PIANO ROLL", 7, true, pal.accent, r.getX() + 10, r.getY() + 6, .16f, 1);
    spaced (g, U ("CLICK ADD/REMOVE \xc2\xb7 DRAG UP/DOWN: NOTE \xc2\xb7 DRAG THE END: LENGTH \xc2\xb7 RIGHT-CLICK: SLIDE \xc2\xb7 WHEEL: ZOOM \xc2\xb7 SHIFT+WHEEL: SCROLL"),
            6.2f, false, pal.soft (.75), r.getRight() - 10, r.getY() + 6, .08f, -1);
    auto a = grid();
    float rowH = a.getHeight() / (float) (hi() - lo());
    auto Y = [&] (int n) { return a.getBottom() - (n - lo()) * rowH; };
    int key = proc.key();
    for (int n = lo(); n < hi(); ++n)
    {
        bool black = isBlack (n);
        auto row = R (a.getX() - 34, Y (n + 1), 32, rowH);
        g.setColour (black ? hex (0x17181c) : hex (0xcfd0d4)); g.fillRect (row.reduced (0, .5f));
        g.setColour (black ? hex (0x0b0c0f) : hex (0x111216)); g.fillRect (a.getX(), Y (n + 1), a.getWidth(), rowH - .5f);
        if (n % 12 == 0 || n % 12 == key % 12)
            spaced (g, juce::String (kFlats[n % 12]) + juce::String (n / 12 - 1 + kNameShift[proc.nameStyle]), std::min (8.f, rowH), true,
                    black ? pal.text : hex (0x222228), row.getX() + 2, row.getY() + (rowH - std::min (8.f, rowH)) / 2 - 1, 0, 1);
    }
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (a.toNearestInt().expanded (0, 14));
    double len = viewLen > 0 ? viewLen : ln->ticks;
    if (a.getWidth() / len * 6 > 4)
        for (int t = (int) (viewT0 / 6) * 6; t <= viewT0 + len; t += 6) { g.setColour (A (pal.text, t % 24 == 0 ? .06 : .025)); g.drawVerticalLine ((int) xOf (t), a.getY(), a.getBottom()); }
    int every = 1; while (a.getWidth() / (len / knokk::TPB) * every < 26) every *= 2;
    for (int b = 0; b <= bars; ++b)
    {
        float x = xOf (b * (double) knokk::TPB);
        if (x < a.getX() - 1 || x > a.getRight() + 1) continue;
        g.setColour (A (pal.text, b % every == 0 ? .12 : .05)); g.fillRect (x, a.getY(), .8f, a.getHeight() + 4);
        if (b < bars && b % every == 0) spaced (g, juce::String (b + 1), 7, false, proc.barLocked (b) ? pal.accent : pal.soft (.75), x + 3, a.getBottom() + 2, 0, 1);
    }
    if (ln->empty())
    {
        spaced (g, U ("EMPTY \xc2\xb7 PRESS KNOKK, CLICK HERE TO DRAW STOPS, OR PLAY YOUR DAW"), 7.5f, false, pal.soft (.6), a.getCentreX(), a.getCentreY() - 5, .12f);
        return;
    }
    juce::Path slides;
    int prev = -1;
    for (int t = 0; t < ln->ticks; ++t)
    {
        int n = ln->notes[(size_t) t]; if (n == 0) continue;
        float x0 = xOf (t), x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t]))) - 1;
        auto box = R (x0, Y (n + 1) + 1, std::max (3.0f, x1 - x0), rowH - 2);
        g.setColour (A (pal.accent, .85)); g.fillRoundedRectangle (box, 3);
        g.setColour (mix (pal.accent, juce::Colours::white, .35)); g.drawRoundedRectangle (box, 3, 1);
        if (box.getWidth() > 26 && rowH > 8)
            spaced (g, juce::String (kFlats[n % 12]) + juce::String (n / 12 - 1 + kNameShift[proc.nameStyle]), std::min (8.f, rowH - 2), true, A (juce::Colours::black, .75), box.getX() + 3, box.getY() + (box.getHeight() - std::min (8.f, rowH - 2)) / 2 - 1, 0, 1);
        if (prev >= 0 && (ln->flags[(size_t) t] & 1)) { slides.startNewSubPath (xOf (prev), rowY (ln->notes[(size_t) prev])); slides.lineTo (x0, rowY (n)); }
        prev = t;
    }
    float dl[] = { 2, 3 }; juce::Path dashed; juce::PathStrokeType (1.4f).createDashedStroke (dashed, slides, dl, 2);
    g.setColour (A (juce::Colours::white, .8)); g.fillPath (dashed);
    if (proc.isRunning() && proc.params.getRawParameterValue ("pattern")->load() > 0.5f)
    {
        float px = xOf (proc.playTick());
        g.setColour (A (pal.text, .7)); g.fillRect (px, a.getY() - 4, 1.f, a.getHeight() + 6);
    }
}

void LineView::mouseMove (const juce::MouseEvent& e)
{
    auto pos = e.position / k;
    auto ln = proc.currentLine(); bool nearEnd = false;
    for (int t = 0; t < ln->ticks && ! nearEnd; ++t)
        if (int n = ln->notes[(size_t) t])
        {
            float x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t])));
            nearEnd = std::abs (pos.x - x1) < 4 && std::abs (pos.y - rowY (n)) < 5;
        }
    setMouseCursor (nearEnd ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void LineView::mouseDown (const juce::MouseEvent& e)
{
    auto pos = e.position / k;
    auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
    moved = addedNow = false; dragTick = -1; mode = 0;
    for (int t = 0; t < ln->ticks; ++t)
        if (int n = ln->notes[(size_t) t])
        {
            float x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t])));
            if (std::abs (pos.x - x1) < 4 && std::abs (pos.y - rowY (n)) < 5) { dragTick = t; mode = 1; return; }
        }
    if (! grid().contains (pos)) return;
    int t = tickAt (pos.x);
    int hitT = -1; for (int q = t; q < t + 6 && q < ln->ticks; ++q) if (ln->notes[(size_t) q]) { hitT = q; break; }
    if (e.mods.isPopupMenu())
    {
        if (hitT >= 0) { ln->flags[(size_t) hitT] ^= 1; proc.setLine (ln); proc.statusText = (ln->flags[(size_t) hitT] & 1) ? "That stop slides in now" : "That stop no longer slides"; }
        repaint(); return;
    }
    if (hitT < 0)
    {
        int n = noteAt (pos.y);
        ln->notes[(size_t) t] = (uint8_t) n; ln->flags[(size_t) t] = 0;
        proc.setLine (ln); proc.audition (n);
        hitT = t; addedNow = true; proc.generated = false;
        proc.statusText = "Added a stop at bar " + juce::String (t / knokk::TPB + 1);
    }
    dragTick = hitT; dragStartNote = ln->notes[(size_t) hitT]; dragY0 = pos.y;
    repaint();
}

void LineView::mouseDrag (const juce::MouseEvent& e)
{
    auto pos = e.position / k;
    if (dragTick < 0) return;
    auto cur = proc.currentLine();
    if (dragTick >= cur->ticks) return;
    if (mode == 1)
    {
        int len = juce::jlimit (3, 255, (int) std::round ((tickAtX (pos.x) - dragTick) / 3) * 3);
        auto ln = std::make_shared<knokk::Line> (*cur);
        ln->flags[(size_t) dragTick] |= 2; ln->holds[(size_t) dragTick] = (uint8_t) len; proc.setLine (ln); moved = true; proc.generated = false;
        proc.statusText = "Length " + juce::String (len / 6.0, 1) + " sixteenths";
        repaint(); return;
    }
    int n = juce::jlimit (lo(), hi() - 1, dragStartNote + (int) std::round ((dragY0 - pos.y) / grid().getHeight() * (hi() - lo())));
    if (cur->notes[(size_t) dragTick] == n) return;
    auto ln = std::make_shared<knokk::Line> (*cur);
    ln->notes[(size_t) dragTick] = (uint8_t) n; proc.setLine (ln); moved = true; proc.generated = false;
    repaint();
}

void LineView::mouseUp (const juce::MouseEvent&)
{
    if (dragTick >= 0 && mode == 0 && ! moved && ! addedNow)
    {
        auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
        if (dragTick < ln->ticks) { ln->notes[(size_t) dragTick] = 0; ln->flags[(size_t) dragTick] = 0; proc.setLine (ln); proc.generated = false; proc.statusText = "Removed a stop"; }
    }
    else if (moved && mode == 0) proc.audition (proc.currentLine()->notes[(size_t) dragTick]);
    dragTick = -1; mode = 0; repaint();
}

void LineView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto pos = e.position / k;
    auto ln = proc.currentLine();
    double len = viewLen > 0 ? viewLen : ln->ticks;
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        double d = (std::abs (w.deltaX) > 0 ? -w.deltaX : -w.deltaY) * len * 0.5;
        viewT0 = juce::jlimit (0.0, std::max (0.0, ln->ticks - len), viewT0 + d);
    }
    else
    {
        double at = tickAtX (pos.x), nl = juce::jlimit (24.0, (double) ln->ticks, len * (w.deltaY > 0 ? 0.8 : 1.25));
        viewT0 = juce::jlimit (0.0, std::max (0.0, ln->ticks - nl), at - (at - viewT0) * nl / len);
        viewLen = nl >= ln->ticks ? 0 : nl;
    }
    repaint();
}

// ---------------------------------------------------------------------------------------------- the editor

KnokkinEditor::KnokkinEditor (KnokkinProcessor& p) : AudioProcessorEditor (&p), proc (p), rollView (p)
{
    addChildComponent (rollView);
    setWantsKeyboardFocus (true);
    shownTheme = proc.theme();
    T = paletteFor (pluginThemes()[(size_t) shownTheme]);
    rollView.pal = T;
    themeHistory.push_back (shownTheme); themeHistPos = 0;
    bankTab = sectionOf (sound());
    setResizable (true, true);
    setResizeLimits ((int) (W * .6f), (int) (H * .6f), (int) (W * 2.5f), (int) (H * 2.5f));
    getConstrainer()->setFixedAspectRatio (W / H);
    setSize ((int) (W * 1.5f), (int) (H * 1.5f));
    startTimerHz (30);
}

KnokkinEditor::~KnokkinEditor()
{
    stopTimer();
    chooser.reset();   // a file dialog still open closes with the window, so its answer never reaches a closed editor
}

int KnokkinEditor::sectionOf (int s) const
{
    const auto& cat = KnokkinProcessor::bank()[(size_t) s].category;
    for (int i = 0; i < 5; ++i) if (knokk::sectionNames()[(size_t) i] == cat) return i;
    return 0;
}

std::vector<int> KnokkinEditor::sectionItems (int section) const
{
    std::vector<int> v; const auto& b = KnokkinProcessor::bank();
    for (int i = 0; i < (int) b.size(); ++i) if (b[(size_t) i].category == knokk::sectionNames()[(size_t) section]) v.push_back (i);
    return v;
}

int KnokkinEditor::bodyIndex() const
{
    int n = (int) carBodies().size();
    if (proc.body >= 0 && proc.body < n) return proc.body;
    return juce::jlimit (0, std::max (0, n - 1), pluginThemes()[(size_t) proc.theme()].body);
}

juce::String KnokkinEditor::noteName (int n) const
{
    return proc.noteSpelled (n % 12) + juce::String (n / 12 - 1 + kNameShift[juce::jlimit (0, 2, proc.nameStyle)]);
}

juce::String KnokkinEditor::keyName (int k) const { return proc.keyLabel (k); }

void KnokkinEditor::setPage (Page p)
{
    page = p;
    rollView.setVisible (p == roll);
    if (p == bank) bankTab = sectionOf (sound());
    if (p == themes) { themeFamily = 0; themePage = proc.theme() / 24; }
    resized();
    repaint();
}

void KnokkinEditor::resized()
{
    sc = std::min (getWidth() / W, getHeight() / H);
    ox = (getWidth() - W * sc) / 2; oy = (getHeight() - H * sc) / 2;
    R rr (34, 100, 692, 318);
    rollView.k = sc;
    rollView.setBounds (juce::Rectangle<float> (ox + rr.getX() * sc, oy + rr.getY() * sc, rr.getWidth() * sc, rr.getHeight() * sc).toNearestInt());
    heroKey = {};
}

void KnokkinEditor::timerCallback()
{
    if (proc.theme() != shownTheme)
    {
        shownTheme = proc.theme();
        T = paletteFor (pluginThemes()[(size_t) shownTheme]); rollView.pal = T;
        heroKey = {};
        repaint();
    }
    auto msg = proc.takeNeuralStatus(); if (msg.isNotEmpty()) proc.statusText = msg;
    if (proc.followPending.exchange (false)) { proc.autoFollow = false; proc.followHeard(); repaint(); }
    auto ln = proc.currentLine();
    juce::String sig;
    sig << proc.theme() << "|" << sound() << "|" << pv ("genre") << "|" << proc.key() << "|" << proc.bars() << "|" << pv ("rolls") << pv ("slide") << pv ("drive") << pv ("density")
        << pv ("tail") << pv ("volume") << "|" << proc.statusText << "|" << (juce::pointer_sized_int) ln.get() << "|" << (int) proc.shownBpm() << "|" << (int) pv ("genrelock")
        << "|" << (proc.nnHasResult() ? 1 : 0) << (proc.nnHasSource() ? 1 : 0) << "|" << proc.body << "|" << proc.paint;
    bool live = proc.isRunning() || proc.isCapturing() || proc.nnBusy.load() || proc.internalPlay.load();
    auto px = [this] (R r) { return juce::Rectangle<float> (ox + r.getX() * sc, oy + r.getY() * sc, r.getWidth() * sc, r.getHeight() * sc).toNearestInt().expanded (2); };
    if (sig != lastSig) { lastSig = sig; repaint(); if (page == roll) rollView.repaint(); }
    else if (live)
    {
        // only what moves while it plays: the car scene, the line, the notes and the scope, the capture light
        if (page == front)
        {
            repaint (px (R (HeroR.getX(), HeroR.getY(), HeroR.getWidth(), PanelR.getY() - HeroR.getY())));
            repaint (px (MapR)); repaint (px (R (24, 428, 712, 34)));
            repaint (px (R (560, 28, 190, 26)));
        }
        else if (page == roll) rollView.repaint();
        else if (page == deck) repaint (px (LcdR));
        else repaint (px (R (560, 28, 190, 26)));
    }
    else if (page == front && pluginThemes()[(size_t) proc.theme()].weather != "NONE")
        repaint (juce::Rectangle<float> (ox + HeroR.getX() * sc, oy + HeroR.getY() * sc, HeroR.getWidth() * sc, (PanelR.getY() - HeroR.getY()) * sc).toNearestInt());   // the weather moves
}

juce::String KnokkinEditor::hitAt (P p) const
{
    for (auto& b : buttons) if (b.second.contains (p)) return b.first;
    return {};
}

face::R KnokkinEditor::btnRect (const juce::String& id) const
{
    for (auto& b : buttons) if (b.first == id) return b.second;
    return {};
}

void KnokkinEditor::paint (juce::Graphics& g)
{
    g.fillAll (T.bg);
    // the pictures first, copied pixel for pixel
    if (page == front) g.drawImageAt (stageComposite(), (int) std::round (ox + HeroR.getX() * sc), (int) std::round (oy + HeroR.getY() * sc));
    else g.drawImageAt (backdropImage(), (int) std::round (ox + 7 * sc), (int) std::round (oy + 61 * sc));
    g.addTransform (juce::AffineTransform::scale (sc).translated (ox, oy));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    buttons.clear();
    strokeRound (g, R (6.5f, 6.5f, W - 13, H - 13), 8, T.outline);
    drawHeader (g);
    if (page == front) { drawHero (g); drawStrip (g); }
    else if (page == bank) drawBank (g);   // the bank covers the front: only its frosted backdrop shows
    else if (page == roll) drawRollPage (g);
    else
    {
        drawBackdrop (g);
        if (page == themes) drawThemeBank (g);
        else if (page == genres) drawGenrePicker (g);
        else if (page == keys) drawKeyPicker (g);
        else if (page == neural) drawNeural (g);
        else drawDeck (g);
    }
}

// ---------------------------------------------------------------------------------------------- header

void KnokkinEditor::drawHeader (juce::Graphics& g)
{
    g.setColour (A (T.accent, .15)); g.fillRect (7.f, 59.f, 746.f, 1.f);
    // the 808 picker
    fillRound (g, StripR, 4, A (T.ink, .5)); strokeRound (g, StripR, 4, A (T.accent, .4));
    for (auto [r, left] : { std::pair { PrevR, true }, { NextR, false } })
    {
        bool hv = over (r);
        if (hv) { g.setColour (A (T.accent, .12)); g.fillRect (r.reduced (1)); }
        float cx = r.getCentreX(), cy = r.getCentreY();
        if (left) polyline (g, { { cx + 2.5f, cy - 5 }, { cx - 2.5f, cy }, { cx + 2.5f, cy + 5 } }, hv ? T.text : T.dim, 1.5f);
        else polyline (g, { { cx - 2.5f, cy - 5 }, { cx + 2.5f, cy }, { cx - 2.5f, cy + 5 } }, hv ? T.text : T.dim, 1.5f);
    }
    btn ("prev808", PrevR); btn ("next808", NextR); btn ("soundlabel", LabelR);
    const auto& snd = KnokkinProcessor::bank()[(size_t) sound()];
    {
        juce::String name (snd.name);
        if (name.length() > 14) name = name.substring (0, 13).trimEnd() + U ("\xe2\x80\xa6");
        float w = spaced (g, name, 11, true, T.text, LabelR.getCentreX() - 5, 26.5f, .03f);
        float tx = LabelR.getCentreX() - 5 + w / 2 + 7;
        juce::Path tri; tri.addTriangle (tx - 3, 31, tx + 3, 31, tx, 35); g.setColour (T.dim); g.fillPath (tri);
    }
    {
        int sec = sectionOf (sound()); auto items = sectionItems (sec);
        int at = (int) (std::find (items.begin(), items.end(), sound()) - items.begin());
        spaced (g, juce::String (kTabNames[sec]) + DOT() + juce::String (at + 1) + " OF " + juce::String ((int) items.size()), 6.5f, true, A (T.accent, .85), StripR.getX() + 2, 9.5f, .14f, 1);
    }
    // what the line is
    auto ln = proc.currentLine();
    int bpm = (int) std::round (proc.shownBpm());
    juce::String info = ln->empty() ? "Empty line" + DOT() + "ready to capture" + DOT() + juce::String (bpm) + " BPM"
                                    : keyName (proc.key()) + DOT() + juce::String (proc.bars()) + (proc.bars() > 1 ? " bars" : " bar") + DOT() + juce::String (bpm) + " BPM";
    float iw = spacedWidth (info, 9, false, 0);
    spaced (g, info, 9, false, T.dim, 736 - iw, 9.5f, 0, 1);
    drawSizeChip (g, 736 - iw - 8);
    // commands, right to left
    float right = 736;
    bool rec = proc.isCapturing();
    juce::String capLabel = rec ? "STOP " + juce::String ((int) proc.captureSeconds() / 60) + ":" + juce::String ((int) proc.captureSeconds() % 60).paddedLeft ('0', 2)
                          : proc.captureWaiting() ? juce::String ("ON THE BAR") : proc.nnBusy.load() ? juce::String ("LISTENING") : juce::String ("CAPTURE");
    rec = rec || proc.captureWaiting() || proc.nnBusy.load();
    bool playing = proc.internalPlay.load() || proc.isRunning();
    std::pair<const char*, juce::String> cmds[] = { { "dragon", "DECK" }, { "themes", "THEMES" }, { "save", "MIDI" }, { "audio", "WAV" }, { "play", playing ? "STOP" : "PLAY" }, { "load", "LOAD" }, { "capture", capLabel } };
    for (auto& [id, label] : cmds)
    {
        float tw = 0; for (int i = 0; i < label.length(); ++i) tw += label[i] == ' ' ? 2.6f : advance (F (8.5f, true), 8.5f, true, label[i]) + 0.6f;
        bool dot = juce::String (id) == "capture";
        float pad = 10 + (dot ? 11 : 0);
        R r (right - tw - pad, 31, tw + pad, 20);
        btn (id, r); right = r.getX() - 4;
        juce::String sid (id);
        bool hv = over (r), on = (sid == "play" && playing) || (dot && rec) || (sid == "dragon" && page == deck) || (sid == "themes" && page == themes);
        fillRound (g, r, 4, on ? A (T.accent, dot ? .12 : .10) : A (T.ink, .6));
        strokeRound (g, r, 4, hv || on ? A (T.accent, .55) : T.edge);
        spaced (g, label, 8.5f, true, on ? T.accent : T.text, r.getCentreX() + (dot ? 6 : 0), 35.5f, .06f);
        if (dot)
        {
            double glow = rec ? .35 + .65 * std::min (1.0, proc.inputLevel() * 3.0) : .85;
            float dx = r.getX() + 11, dy = r.getCentreY();
            radial (g, dx, dy, 7, 7, A (T.accent, .55 * glow), A (T.accent, 0));
            g.setColour (A (rec ? hex (0xff5a4a) : T.accent, std::max (.5, glow))); g.fillEllipse (dx - 3, dy - 3, 6, 6);
        }
    }
    // the die beside the 808 picker, then the badge and the name centred in the free space
    R rnd8 (StripR.getRight() + 7, StripR.getY() + 3, 20, 20);
    btn ("rnd808", rnd8);
    die (g, T, rnd8, over (rnd8));
    float bcx = (rnd8.getRight() + 4 + right) / 2;
    g.setGradientFill (juce::ColourGradient::vertical (A (T.accent, .10), 10, juce::Colours::transparentBlack, 54)); g.fillRect (bcx - 100, 10.f, 200.f, 44.f);
    float ww = spacedWidth ("KNOKKIN'", 18, true, .2f), bw = 40, gap = 7, gx = bcx - (bw + gap + ww) / 2;
    badge (g, R (gx, 9, bw, bw), T.accent, T.accent2, T.light ? hex (0x1a1b20) : T.ink, T.light ? hex (0xf4f5f7) : T.text);
    btn ("logo", R (gx, 9, bw, bw));
    float tcx = gx + bw + gap + ww / 2;
    spaced (g, "EIGHTFOLD AUDIO" + DOT() + "8FA", 5.5f, false, T.soft (.9), tcx, 12, .26f);
    spaced (g, "KNOKKIN'", 18, true, T.text, tcx, 20, .2f);
    spaced (g, pluginThemes()[(size_t) proc.theme()].name.toUpperCase(), 5.5f, false, T.accent, tcx, 43, .14f);
}

void KnokkinEditor::drawSizeChip (juce::Graphics& g, float rightEdge)
{
    int pct = (int) std::round (sc * 100);
    juce::String label = "SIZE " + juce::String (pct) + "%";
    float tw = spacedWidth (label, 7.5f, true, .08f);
    R r (rightEdge - tw - 34, 7, tw + 34, 15), minus (r.getX(), r.getY(), 13, r.getHeight()), plus (r.getRight() - 13, r.getY(), 13, r.getHeight());
    btn ("size:-", minus); btn ("size:+", plus); btn ("size:name", R (minus.getRight(), r.getY(), plus.getX() - minus.getRight(), r.getHeight()));
    bool hv = over (r);
    fillRound (g, r, 3, A (T.ink, .6)); strokeRound (g, r, 3, hv ? A (T.accent, .55) : T.edge);
    g.setColour (T.edge); g.fillRect (minus.getRight(), r.getY() + 3, 1.f, r.getHeight() - 6); g.fillRect (plus.getX(), r.getY() + 3, 1.f, r.getHeight() - 6);
    for (auto [b, sign] : { std::pair { minus, -1 }, { plus, 1 } })
    {
        auto c = over (b) ? T.accent : T.text; float cx = b.getCentreX(), cy = b.getCentreY();
        line (g, cx - 3, cy, cx + 3, cy, c, 1.3f);
        if (sign > 0) line (g, cx, cy - 3, cx, cy + 3, c, 1.3f);
    }
    spaced (g, label, 7.5f, true, hv ? T.text : T.dim, minus.getRight() + (plus.getX() - minus.getRight()) / 2, r.getY() + 3, .08f);
}

// ---------------------------------------------------------------------------------------------- the car on its street

/// Hero.PhotoFit: the whole car (its solid pixels) fitted between the title row and the glass panel, centred.
face::R KnokkinEditor::photoFit (int body) const
{
    auto box = stage::carBox (body);
    const float ratio = 1568.f / 672.f;
    R target (HeroR.getX() + 18, HeroR.getY() + 46, HeroR.getWidth() - 36, PanelR.getY() - 8 - (HeroR.getY() + 46));
    float wp = std::min (target.getWidth() / std::max (.05f, box.getWidth()), target.getHeight() * ratio / std::max (.05f, box.getHeight()));
    float hp = wp / ratio;
    float x = target.getX() + (target.getWidth() - box.getWidth() * wp) / 2 - box.getX() * wp;
    float y = target.getBottom() - (box.getY() + box.getHeight()) * hp;
    return { x, y, wp, hp };
}

/// The street, the back light, the car and its shadow, the vignette and the fade into the panel: drawn once per theme,
/// car, paint and window size at the window's own pixels, then copied every frame.
juce::Image KnokkinEditor::heroImage()
{
    int pw = std::max (2, (int) std::round (HeroR.getWidth() * sc)), ph = std::max (2, (int) std::round (HeroR.getHeight() * sc));
    int body = bodyIndex();
    juce::String key = juce::String (proc.theme()) + "|" + juce::String (body) + "|" + juce::String (proc.paint) + "|" + juce::String (pw) + "x" + juce::String (ph);
    if (key == heroKey && hero.isValid()) return hero;
    const auto& th = pluginThemes()[(size_t) proc.theme()];
    juce::Image img (juce::Image::RGB, pw, ph, true);
    {
        juce::Graphics g (img);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.addTransform (juce::AffineTransform::translation (-HeroR.getX(), -HeroR.getY()).scaled ((float) pw / HeroR.getWidth(), (float) ph / HeroR.getHeight()));
        g.setGradientFill (juce::ColourGradient::vertical (hex (0x0a1417), HeroR.getY(), hex (0x050709), HeroR.getBottom())); g.fillRect (HeroR);
        auto street = themeStreet (proc.theme());
        g.setOpacity (1.0f); if (street.isValid()) g.drawImage (street, HeroR);
        auto sr = photoFit (body); auto box = stage::carBox (body);
        R cr (sr.getX() + box.getX() * sr.getWidth(), sr.getY() + box.getY() * sr.getHeight(), box.getWidth() * sr.getWidth(), box.getHeight() * sr.getHeight());
        float cx = cr.getCentreX(), cy = cr.getY() + cr.getHeight() * .55f;
        radial (g, cx, cy, cr.getWidth() * .72f, cr.getHeight() * .85f, juce::Colour ((juce::uint8) 0, 0, 0, (juce::uint8) 120), juce::Colours::transparentBlack, .5f);
        auto lightC = mix (juce::Colours::white, th.accent2, .25);
        radial (g, cx, cr.getY() - cr.getHeight() * .12f + cr.getHeight() * .475f, cr.getWidth() * .58f, cr.getHeight() * .475f, lightC.withAlpha ((juce::uint8) 70), lightC.withAlpha ((juce::uint8) 0), .3f);
        float groundY = cr.getBottom();
        radial (g, cx, groundY - sr.getHeight() * .045f * .9f + sr.getHeight() * .045f, cr.getWidth() * .56f, sr.getHeight() * .045f, juce::Colour ((juce::uint8) 0, 0, 0, (juce::uint8) 150), juce::Colours::transparentBlack);
        radial (g, cx, groundY - 1, cr.getWidth() * .40f, sr.getHeight() * .02f, juce::Colour ((juce::uint8) 0, 0, 0, (juce::uint8) 120), juce::Colours::transparentBlack);
    }
    hero = img; heroKey = key;
    return hero;
}

/// The painted car at the window's pixel size of its place on the stage, made once per car, paint and size.
juce::Image KnokkinEditor::carImage()
{
    int body = bodyIndex(); auto sr = photoFit (body);
    int pw = std::max (8, (int) std::round (sr.getWidth() * sc)), ph = std::max (8, (int) std::round (sr.getHeight() * sc));
    juce::String key = juce::String (proc.theme()) + "|" + juce::String (body) + "|" + juce::String (proc.paint) + "|" + juce::String (pw);
    if (key == carKey && carImg.isValid()) return carImg;
    auto car = stage::paintedCar (body, pluginThemes()[(size_t) proc.theme()], proc.paint);
    carImg = car.isValid() ? car.rescaled (pw, ph, juce::Graphics::highResamplingQuality) : juce::Image();
    carKey = key;
    return carImg;
}

/// The dark edges and the fade into the panel, over the car, made once per window size.
juce::Image KnokkinEditor::shadeImage()
{
    int pw = std::max (2, (int) std::round (HeroR.getWidth() * sc)), ph = std::max (2, (int) std::round (HeroR.getHeight() * sc));
    juce::String key = juce::String (pw) + "x" + juce::String (ph) + "|" + T.bg.toString();
    if (key == shadeKey && shadeImg.isValid()) return shadeImg;
    juce::Image img (juce::Image::ARGB, pw, ph, true);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::translation (-HeroR.getX(), -HeroR.getY()).scaled ((float) pw / HeroR.getWidth(), (float) ph / HeroR.getHeight()));
        radial (g, HeroR.getCentreX(), HeroR.getCentreY(), HeroR.getWidth() * .7f, HeroR.getHeight() * .95f, juce::Colours::transparentBlack, A (juce::Colours::black, .40), .6f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::transparentBlack, PanelR.getY() - 4, A (T.bg, .9), HeroR.getBottom()));
        g.fillRect (R (HeroR.getX(), PanelR.getY() - 4, HeroR.getWidth(), HeroR.getBottom() - PanelR.getY() + 4));
    }
    shadeImg = img; shadeKey = key;
    return shadeImg;
}

/// Hero.DrawCar: the body stays still; while the bass plays only the trunk (lid, sub box, bumper) knocks and rattles,
/// redrawn as a grid of tiles pushed by a field that is zero at the trunk's edges and strongest at the lid; every
/// bass hit kicks it, with a fast rattle on top, and dust and rattle marks shake off the trunk seal.
void KnokkinEditor::drawCar (juce::Graphics& g, double lv, double t, bool still)
{
    auto img = carImage();
    auto dst = photoFit (bodyIndex());
    if (! img.isValid()) return;
    if (still)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::scale (dst.getWidth() / img.getWidth(), dst.getHeight() / img.getHeight()).translated (dst.getX(), dst.getY()));
        g.setOpacity (1.0f); g.drawImageAt (img, 0, 0);
    }
    if (lv < .03) return;
    const auto& b = carBodies()[(size_t) bodyIndex()]; auto tr = b.trunk;
    float amp = (float) (dst.getWidth() * .0055 * (.25 + lv));
    double knock = std::pow (juce::jlimit (0.0, 1.0, lv), 1.5);
    const int cols = 10, rows = 8;
    float kx = img.getWidth() / dst.getWidth(), ky = img.getHeight() / dst.getHeight();
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < cols; ++i)
        {
            float u0 = i / (float) cols, u1 = (i + 1) / (float) cols, v0 = j / (float) rows, v1 = (j + 1) / (float) rows, u = (u0 + u1) / 2, v = (v0 + v1) / 2;
            float wx = (float) std::sin (juce::MathConstants<double>::pi * u), wy = (float) std::sin (juce::MathConstants<double>::pi * std::pow (v, .75));
            float w8 = wx * wy * (v < .45f ? 1.6f : 1.f);
            float dx = (float) ((std::sin (t * 57 + u * 9) * .6 + std::sin (t * 113 + v * 13) * .4) * amp * w8 * .55);
            float dy = (float) ((std::cos (t * 43 + v * 7) * .5 + knock * std::sin (t * 19)) * amp * w8);
            R d (dst.getX() + (tr.getX() + u0 * tr.getWidth()) * dst.getWidth() + dx, dst.getY() + (tr.getY() + v0 * tr.getHeight()) * dst.getHeight() + dy,
                 (u1 - u0) * tr.getWidth() * dst.getWidth() + 1.2f, (v1 - v0) * tr.getHeight() * dst.getHeight() + 1.2f);
            juce::Rectangle<int> src ((int) ((d.getX() - dx - dst.getX()) * kx), (int) ((d.getY() - dy - dst.getY()) * ky), (int) std::ceil (d.getWidth() * kx), (int) std::ceil (d.getHeight() * ky));
            src = src.getIntersection (img.getBounds());
            if (src.isEmpty()) continue;
            g.setOpacity (1.0f); g.drawImageTransformed (img.getClippedImage (src), juce::AffineTransform::scale (1 / kx, 1 / ky).translated (d.getX(), d.getY()));
        }
    double rl = juce::jlimit (0.0, 1.0, lv);
    float tx = dst.getX() + tr.getX() * dst.getWidth(), ty = dst.getY() + tr.getY() * dst.getHeight(), tw = tr.getWidth() * dst.getWidth(), th = tr.getHeight() * dst.getHeight();
    for (int i = 0; i < 4; ++i)
    {
        float fx = tx + tw * (.22f + i * .15f) + (float) std::sin (t * 9 + i) * 2, fy = ty + th * (.36f + (i % 2) * .02f);
        g.setColour (A (hex (0xe8e2d2), .10 + .28 * rl));
        g.strokePath (arc (fx + dst.getWidth() * .0175f, fy + dst.getHeight() * .0175f, dst.getWidth() * .0175f, dst.getHeight() * .0175f, 200, 120), juce::PathStrokeType (.9f));
    }
    juce::Random rnd (77);
    for (int i = 0; i < 9; ++i)
    {
        float fx = tx + tw * (.2f + rnd.nextFloat() * .6f), fy = ty + th * (.38f + rnd.nextFloat() * .08f) + (float) std::fmod (t * 26 + i * 13, 9.0) * .4f;
        g.setColour (A (hex (0xefe7d4), .06 + .20 * rl)); g.fillEllipse (fx, fy, 1.4f, 1.4f);
    }
}

void KnokkinEditor::drawHero (juce::Graphics& g)
{
    auto r = HeroR;
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        bool live = proc.isRunning() || proc.internalPlay.load();
        double lvl = live ? std::min (1.0, proc.meter() * 2.2) : 0.0, tnow = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        if (lvl >= .03)
        {
            // bass rings leaving the trunk, behind the car (Hero.DrawBassWaves)
            int bi = bodyIndex(); auto tb = carBodies()[(size_t) bi].trunk; auto sr0 = photoFit (bi);
            float cx = sr0.getX() + (tb.getX() + tb.getWidth() * .55f) * sr0.getWidth(), cy = sr0.getY() + (tb.getY() + tb.getHeight() * .6f) * sr0.getHeight();
            for (int k = 0; k < 3; ++k)
            {
                float ph = (float) std::fmod (tnow * .55 + k / 3.0, 1.0), rad = sr0.getWidth() * (.05f + ph * .13f);
                g.setColour (A (T.accent2, .20 * lvl * (1 - ph))); g.drawEllipse (cx - rad, cy - rad * .62f, rad * 2, rad * 1.24f, 1.1f);
            }
        }
        drawCar (g, lvl, tnow, false);   // the still car is in the stage picture; only the trunk tiles move
        {
            // the street's weather, moving (desktop SceneLife); the 808 level drives the gust and the haze
            weather::draw (g, r, pluginThemes()[(size_t) proc.theme()].accent2, pluginThemes()[(size_t) proc.theme()].weather,
                           live ? proc.meter() : 0.0, juce::Time::getMillisecondCounterHiRes() / 1000.0);
        }
        int body = bodyIndex(); const auto& b = carBodies()[(size_t) body];
        auto sr = photoFit (body);
        // the subs breathe and the tail lamps catch the beat while it plays
        if (live)
        {
            double lv = lvl, t = tnow;
            auto tb = b.trunk; bool rt = b.trunkRight();
            auto Tx = [&] (float f) { return tb.getX() + tb.getWidth() * (rt ? 1 - f : f); };
            for (auto [fx, fy, rad] : { std::tuple { Tx (.55f), tb.getY() + tb.getHeight() * .62f, .031f }, { Tx (.72f), tb.getY() + tb.getHeight() * .60f, .026f } })
            {
                float rr = (float) (rad * sr.getWidth() * (1 + .05 * std::sin (t * 6)));
                radial (g, sr.getX() + fx * sr.getWidth(), sr.getY() + fy * sr.getHeight(), rr, rr, A (T.accent2, .05 + .17 * lv), A (T.accent2, 0));
            }
            float tr = .05f * sr.getWidth();
            radial (g, sr.getX() + Tx (.95f) * sr.getWidth(), sr.getY() + (tb.getY() + tb.getHeight() * .68f) * sr.getHeight(), tr, tr * .55f,
                    A (juce::Colour (255, 60, 40), .10 + .32 * lv), A (juce::Colours::red, 0));
        }
        spaced (g, b.name, 14, true, hex (0xf2f3f5), r.getX() + 20, r.getY() + 10, .14f, 1);
        spaced (g, b.about.toUpperCase(), 6.8f, false, hex (0xb9bcc4), r.getX() + 21, r.getY() + 29, .1f, 1);
        spaced (g, "PARKED" + DOT() + pluginThemes()[(size_t) proc.theme()].place, 6.8f, false, A (T.accent, .9), r.getX() + 21, r.getY() + 41, .12f, 1);
        drawFrontPicks (g);
        if (proc.statusText.isNotEmpty())
        {
            juce::AttributedString as; as.append (proc.statusText, F (7.5f), hex (0xd4d6db)); as.setWordWrap (juce::AttributedString::byWord);
            juce::TextLayout tl; tl.createLayout (as, 300);
            float tw = 0; for (int i = 0; i < tl.getNumLines(); ++i) tw = std::max (tw, tl.getLine (i).getLineBoundsX().getLength());
            R sb (r.getX() + 14, r.getY() + 54, std::min (300.f, tw) + 14, tl.getHeight() + 4);
            fillRound (g, sb, 7, A (juce::Colours::black, .45));
            tl.draw (g, R (sb.getX() + 7, sb.getY() + 2, 300, tl.getHeight()));
        }
    }
    drawHotspots (g);
}

/// Hero.DrawFrontPicks: RESET, the theme's back arrow, die and forward arrow, then the genre, its die and its lock.
void KnokkinEditor::drawFrontPicks (juce::Graphics& g)
{
    auto r = HeroR;
    int gi = juce::jlimit (0, kNumGenres - 1, (int) pv ("genre"));
    const auto& gr = kGenres[gi];
    bool genreLock = pv ("genrelock") > .5f;
    R lockR (r.getRight() - 14 - 24, r.getY() + 10, 24, 24), dieR (lockR.getX() - 28, r.getY() + 10, 24, 24), gen (dieR.getX() - 176, r.getY() + 10, 172, 24);
    bool gh = over (gen);
    fillRound (g, gen, 8, gh ? A (T.accent, .30) : A (juce::Colours::black, .58)); strokeRound (g, gen, 8, A (T.accent, gh ? .95 : .55));
    spaced (g, "GENRE", 6, true, A (hex (0xd9dbe0), .7), gen.getX() + 9, gen.getY() + 3.5f, .16f, 1);
    spaced (g, fit (juce::String (gr.name).toUpperCase(), 8.5f, true, 92), 8.5f, true, hex (0xf2f3f5), gen.getX() + 8, gen.getY() + 10.5f, 0, 1);
    spaced (g, juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM", 6.6f, true, A (T.accent, .95), gen.getRight() - 20, gen.getY() + 12.5f, .08f, -1);
    polyline (g, { { gen.getRight() - 14, gen.getY() + 10 }, { gen.getRight() - 10.5f, gen.getY() + 13.5f }, { gen.getRight() - 7, gen.getY() + 10 } }, A (hex (0xd9dbe0), .85), 1.3f);
    btn ("fgenre", gen);
    bool dh = over (dieR);
    fillRound (g, dieR, 7, dh && ! genreLock ? A (T.accent, .35) : A (juce::Colours::black, .58)); strokeRound (g, dieR, 7, A (T.accent, genreLock ? .25 : dh ? .95 : .55));
    die (g, T, dieR.reduced (4), dh && ! genreLock);
    if (genreLock) fillRound (g, dieR, 7, A (juce::Colours::black, .55));
    btn ("rndgenre", dieR);
    bool lh = over (lockR);
    fillRound (g, lockR, 7, genreLock ? A (T.accent, .32) : lh ? A (T.accent, .18) : A (juce::Colours::black, .58)); strokeRound (g, lockR, 7, A (T.accent, genreLock || lh ? .95 : .55));
    padlock (g, T, lockR.getX() + 8, lockR.getY() + 7, genreLock);
    btn ("genrelock", lockR);
    R fwd (gen.getX() - 28, r.getY() + 10, 24, 24), rt (fwd.getX() - 68, r.getY() + 10, 64, 24);
    bool rh = over (rt);
    fillRound (g, rt, 8, rh ? A (T.accent, .35) : A (juce::Colours::black, .58)); strokeRound (g, rt, 8, A (T.accent, rh ? .9 : .55));
    die (g, T, R (rt.getX() + 4, rt.getY() + 4, 16, 16), rh);
    spaced (g, "THEME", 7, true, hex (0xf2f3f5), rt.getX() + 24, rt.getY() + 8, .12f, 1);
    btn ("rndtheme", rt);
    auto arrow = [&] (const juce::String& id, R ar, int dir)
    {
        bool ah = over (ar);
        fillRound (g, ar, 7, ah ? A (T.accent, .35) : A (juce::Colours::black, .58)); strokeRound (g, ar, 7, A (T.accent, ah ? .95 : .55));
        float cx = ar.getCentreX(), cy = ar.getCentreY();
        polyline (g, { { cx - dir * 2.5f, cy - 5 }, { cx + dir * 2.5f, cy }, { cx - dir * 2.5f, cy + 5 } }, ah ? juce::Colours::white : hex (0xe6e7ea), 1.6f);
        btn (id, ar);
    };
    R back (rt.getX() - 28, rt.getY(), 24, 24);
    arrow ("themeback", back, -1);
    arrow ("themefwd", fwd, 1);
    R reset (back.getX() - 58, rt.getY(), 54, 24);
    bool zh = over (reset);
    fillRound (g, reset, 8, zh ? A (T.accent, .35) : A (juce::Colours::black, .58)); strokeRound (g, reset, 8, A (T.accent, zh ? .95 : .55));
    spaced (g, "RESET", 7, true, hex (0xf2f3f5), reset.getCentreX(), reset.getY() + 8, .12f);
    btn ("reset", reset);
    // under the genre: a one-line tempo lesson
    double bpm = proc.shownBpm();
    juce::String tip = juce::String (gr.name).toUpperCase() + " USUALLY RUNS " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM" + DOT() + "NOW " + juce::String ((int) std::round (bpm));
    float tw = spacedWidth (tip, 6.2f, false, .08f) + 14;
    R tr (lockR.getRight() - tw, gen.getBottom() + 4, tw, 14);
    fillRound (g, tr, 6, A (juce::Colours::black, .45));
    bool inRange = bpm >= gr.lo && bpm <= gr.hi;
    spaced (g, tip, 6.2f, false, inRange ? hex (0xcfd1d6) : hex (0xffb070), tr.getRight() - 7, tr.getY() + 3, .08f, -1);
}

/// Hero.DrawHotspots: the car's parts as controls, each with a ring on the part, a thin leader and a label.
void KnokkinEditor::drawHotspots (juce::Graphics& g)
{
    int body = bodyIndex(); const auto& b = carBodies()[(size_t) body];
    auto sr = photoFit (body);
    auto tr = b.trunk; bool right = b.trunkRight();
    auto Tx = [&] (float f) { return tr.getX() + tr.getWidth() * (right ? 1 - f : f); };
    bool playing = proc.internalPlay.load();
    juce::String paintLabel = "PAINT" + DOT() + (proc.paint > 0 ? "+" : "") + juce::String (proc.paint) + U ("\xc2\xb0");
    struct Hs { const char* id; juce::String label; float fx, fy, dx, dy; };
    Hs spots[] = {
        { "hs:bank", "KNOKK BANK", Tx (.62f), tr.getY() + tr.getHeight() * .62f, 4, -26 },
        { "hs:themes", "THEMES", Tx (.28f), tr.getY() + tr.getHeight() * .22f, right ? 14.f : -14.f, 26 },
        { "hs:designer", "STEREO DECK", b.door.x, b.door.y, 0, -30 },
        { "hs:paint", paintLabel, .600f, .800f, 0, -6 },
        { "hs:body", "BODY" + DOT() + b.name, .500f, .330f, 0, -20 },
        { "hs:play", playing ? "STOP" : "PLAY", Tx (.88f), tr.getY() + tr.getHeight() * .70f, right ? 30.f : -30.f, 20 },
        { "hs:newline", "KNOKK", right ? .120f : .930f, right ? .700f : .600f, right ? 30.f : -40.f, right ? 26.f : 6.f },
    };
    double fr = frames();
    for (auto& s : spots)
    {
        P p (sr.getX() + s.fx * sr.getWidth(), sr.getY() + s.fy * sr.getHeight());
        if (! HeroR.contains (p)) continue;
        float tw = spacedWidth (s.label, 7, true, .12f) + 16;
        R pill (p.x + s.dx - tw / 2, p.y + s.dy - 8, tw, 16);
        if (pill.getBottom() > PanelR.getY() - 2) pill.setY (PanelR.getY() - 18);
        pill.setX (juce::jlimit (HeroR.getX() + 3, HeroR.getRight() - pill.getWidth() - 3, pill.getX()));
        pill.setY (juce::jlimit (HeroR.getY() + 3, HeroR.getBottom() - pill.getHeight() - 3, pill.getY()));
        auto hit = pill.getUnion (R (p.x - 12, p.y - 12, 24, 24));
        bool hv = over (hit);
        btn (s.id, hit);
        double pulse = .5 + .5 * std::sin (fr / 14.0 + s.label.length());
        g.setColour (A (T.accent, hv ? .95 : .55 + .25 * pulse)); g.drawEllipse (p.x - 5, p.y - 5, 10, 10, 1.2f);
        g.setColour (hv ? juce::Colours::white : A (T.accent, .9)); g.fillEllipse (p.x - 2, p.y - 2, 4, 4);
        line (g, p.x, p.y, pill.getCentreX(), pill.getCentreY(), A (juce::Colours::white, hv ? .6 : .28), .8f, false);
        fillRound (g, pill, 8, hv ? A (T.accent, .85) : A (juce::Colours::black, .62)); strokeRound (g, pill, 8, A (T.accent, hv ? 1 : .6));
        spaced (g, s.label, 7, true, hv ? (T.light ? hex (0x111111) : juce::Colours::white) : hex (0xe6e7ea), pill.getCentreX(), pill.getY() + 3.6f, .12f);
    }
}

// ---------------------------------------------------------------------------------------------- the glass panel

void KnokkinEditor::drawMini (juce::Graphics& g, const juce::String& id, const juce::String& text, float x, float y, int align)
{
    float w = spacedWidth (text, 7.5f, false, .12f);
    R r (align == 1 ? x - 2 : x - w - 2, y - 2, w + 4, 15);
    bool hv = over (r) || dragId == id;
    spaced (g, text, 7.5f, false, hv ? T.deckText() : A (T.deckDim(), .8), x, y, .12f, align);
    btn (id, r);
}

void KnokkinEditor::drawStrip (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient::vertical (A (mix (hex (0x15171b), T.ink, .4), .9), PanelR.getY(), A (mix (hex (0x0b0c0f), T.ink, .4), .95), PanelR.getBottom()));
    g.fillRoundedRectangle (PanelR, 10);
    strokeRound (g, PanelR, 10, A (T.text, .14));
    g.setColour (A (juce::Colours::white, .06)); g.fillRect (PanelR.getX() + 10, PanelR.getY() + .5f, PanelR.getWidth() - 20, 1.f);
    for (int ki = 0; ki < 4; ++ki)
    {
        P c (62.f + ki * 60, 356); const float s = .6f;
        float v = pv (kKnobIds[ki]);
        R lr (c.x + 18 * s, c.y - 38 * s, 12, 12);
        btn ("klock:" + juce::String (ki), lr.expanded (2));
        btn ("knob:" + juce::String (kKnobIds[ki]), R (c.x - 26, c.y - 26, 52, 56));
        bool hv = mouse.getDistanceFrom (c) < 46 * .8f * s || dragId == "knob:" + juce::String (kKnobIds[ki]);
        knob (g, T, c, s, v / 100.0, juce::String ((int) std::round (v)) + "%", kKnobNames[ki], hv);
        bool lhv = over (lr), lon = proc.knobLock[(size_t) ki];
        g.setColour (A (lon ? T.accent : juce::Colours::black, lon ? .18 : .35)); g.fillEllipse (lr.getX() - 1.5f, lr.getY() - 1.5f, 15, 15);
        g.setColour (A (lon ? T.accent : T.dim, lhv ? .95 : .5)); g.drawEllipse (lr.getX() - 1.5f, lr.getY() - 1.5f, 15, 15, .9f);
        padlock (g, T, lr.getX() + 3, lr.getY() + 2.5f, lon);
    }
    float vol = pv ("volume");
    drawMini (g, "tail", "TAIL " + juce::String ((int) std::round (pv ("tail"))) + "%", 38, 406, 1);
    drawMini (g, "volume", "VOLUME " + juce::String (vol > 0.04f ? "+" : vol < -0.04f ? "-" : "") + juce::String (std::abs (vol), 1) + " dB", 112, 406, 1);
    drawMini (g, "bpm", "BPM " + juce::String ((int) std::round (proc.shownBpm())), 596, 384, 1);
    drawMini (g, "bars", juce::String (proc.bars()) + " BARS", 648, 384, 1);
    drawMini (g, "loopaudio", proc.hasLoop() ? (proc.loopOn.load() ? "LOOP ON" : "LOOP OFF") : U ("LOOP \xe2\x80\x94"), 730, 384, -1);
    drawMini (g, "soundname", "808" + DOT() + juce::String (KnokkinProcessor::bank()[(size_t) sound()].name).toUpperCase(), 596, 402, 1);
    drawLineMap (g, MapR);
    bool hv = over (NewLineR);
    g.setGradientFill (juce::ColourGradient::vertical (mix (T.accent2, juce::Colours::white, hv ? .18 : .05), NewLineR.getY(), mix (T.accent2, juce::Colours::black, .28), NewLineR.getBottom()));
    g.fillRoundedRectangle (NewLineR, 6);
    strokeRound (g, NewLineR, 6, A (mix (T.accent2, juce::Colours::white, .35), hv ? 1 : .65), 1.2f);
    btn ("newline", NewLineR);
    spaced (g, "KNOKK", 9.5f, true, inkOn (T.accent2), NewLineR.getCentreX(), NewLineR.getY() + 7, .16f);
    spaced (g, "GENERATE" + DOT() + "N", 6.2f, false, A (inkOn (T.accent2), .78), NewLineR.getCentreX(), NewLineR.getY() + 22, .12f);
    chip (g, "editroll", R (EditBtnR.getX(), EditBtnR.getY(), 64, EditBtnR.getHeight()), "EDIT ROLL", false, false, 6.6f);
    chip (g, "follow", R (EditBtnR.getX() + 68, EditBtnR.getY(), EditBtnR.getWidth() - 68, EditBtnR.getHeight()), proc.nnBusy.load() ? "FINDING " + juce::String ((int) (proc.nnProgress.load() * 100)) + "%" : juce::String ("KNOKK FINDER"),
          proc.following && proc.hasHeard, false, 6.6f);
    drawNoteRow (g);
    drawScope (g, ScopeR, sound());
    spaced (g, "NOW WEARING", 6, false, T.soft (.7), 736, 432, .14f, -1);
    spaced (g, pluginThemes()[(size_t) proc.theme()].name.toUpperCase(), 9, true, T.text, 736, 442, .08f, -1);
}

void KnokkinEditor::drawNoteRow (juce::Graphics& g)
{
    auto ln = proc.currentLine();
    std::vector<int> ns;
    for (auto n : ln->notes) if (n && std::find (ns.begin(), ns.end(), (int) n) == ns.end()) ns.push_back (n);
    std::sort (ns.begin(), ns.end());
    if (ns.size() > 8) ns.resize (8);
    int playing = 0;
    if (proc.isRunning() || proc.internalPlay.load())
    {
        double pt = proc.playTick();
        for (int t = 0; t < ln->ticks && t <= pt; ++t) if (ln->notes[(size_t) t]) playing = ln->notes[(size_t) t];
    }
    float x = 24;
    for (int n : ns)
    {
        R r (x, 430, 52, 28);
        bool on = n == playing;
        fillRound (g, r, 5, on ? A (T.accent, .25) : A (T.ink, .9)); strokeRound (g, r, 5, on ? T.accent : T.edge);
        spaced (g, noteName (n), 9, true, on ? T.accent : T.text, r.getCentreX(), r.getY() + 3, .04f);
        double hz = 440 * std::pow (2.0, (n - 69) / 12.0);
        spaced (g, juce::String (hz, 1) + " HZ", 5.8f, false, T.soft (.7), r.getCentreX(), r.getY() + 17, .08f);
        x += 56;
    }
}

/// Hero.DrawLineMap: chords along the top, the rail with its stops and slides, the bar numbers with their locks.
void KnokkinEditor::drawLineMap (juce::Graphics& g, R r)
{
    auto ln = proc.currentLine();
    fillRound (g, r, 6, A (mix (T.ink, juce::Colours::black, .45), .95)); strokeRound (g, r, 6, T.edge);
    int bars = std::max (1, ln->ticks / knokk::TPB);
    spaced (g, "KNOKKIN' LINE", 6.2f, true, T.accent, r.getX() + 8, r.getY() + 5, .16f, 1);
    spaced (g, keyName (proc.key()).toUpperCase() + DOT() + juce::String (bars) + " BARS", 6.2f, false, T.soft (.8), r.getRight() - 8, r.getY() + 5, .12f, -1);
    float x0 = r.getX() + 8, x1 = r.getRight() - 8, top = r.getY() + 27, bottom = r.getBottom() - 20;
    auto Xt = [&] (double t) { return x0 + (float) (t * (x1 - x0) / ln->ticks); };
    int lo = 127, hi = 0; bool any = false;
    for (auto n : ln->notes) if (n) { lo = std::min (lo, (int) n); hi = std::max (hi, (int) n); any = true; }
    if (any) { lo -= 2; hi += 2; } else { lo = 22; hi = 34; }
    if (hi - lo < 8) { int ex = 8 - (hi - lo); lo -= ex / 2; hi += (ex + 1) / 2; }
    auto Y = [&] (int n) { return bottom - (n - lo) * (bottom - top) / (float) (hi - lo); };
    g.setColour (A (T.text, .045)); for (int n = lo; n <= hi; n += 2) g.fillRect (x0, Y (n), x1 - x0, 1.f);
    float seg = (x1 - x0) / bars; int every = 1; while (seg * every < 26) every *= 2;
    for (int b = 0; b <= bars; ++b)
    {
        float bx = x0 + b * (x1 - x0) / bars;
        g.setColour (A (T.text, .09)); g.fillRect (bx, top - 6, 1.f, bottom + 3 - (top - 6));
        if (b >= bars || b % every != 0) continue;
        bool on = proc.barLocked (b);
        spaced (g, juce::String (b + 1), 7, false, on ? T.accent : T.soft (.75), bx + 2, r.getBottom() - 15, 0, 1);
        if (every == 1) { padlock (g, T, bx + 13, r.getBottom() - 14, on); btn ("barlock:" + juce::String (b), R (bx, r.getBottom() - 17, 24, 15)); }
    }
    btn ("map", r);
    if (ln->empty()) spaced (g, "EMPTY" + DOT() + "CAPTURE A LOOP OR PRESS KNOKK", 7.5f, false, T.soft (.6), (x0 + x1) / 2, (top + bottom) / 2 - 5, .12f);
    else if (proc.generated)
    {
        int k = proc.key();
        auto loop = knokk::stock (k % 12, k < 12, bars, (int) pv ("genre"), proc.shownBpm());
        for (int h = 0; h < (int) loop.chords.size(); ++h)
        {
            auto& c = loop.chords[(size_t) h];
            if (h > 0 && c.pc == loop.chords[(size_t) h - 1].pc && c.minor == loop.chords[(size_t) h - 1].minor) continue;
            float cx = Xt (h * knokk::BEAT + (h > 0 ? c.at : 0));
            if (cx > x1 - 10) continue;
            spaced (g, juce::String (noteName (c.pc + 12).dropLastCharacters (1)) + (c.minor ? "m" : ""), 7, true, T.text, cx + 1, r.getY() + 14, 0, 1);
        }
    }
    juce::Path rail, tunnels;
    struct Stop { int t, n; bool slide; int hold; };
    std::vector<Stop> stops;
    for (int t = 0; t < ln->ticks; ++t) if (ln->notes[(size_t) t]) stops.push_back ({ t, ln->notes[(size_t) t], (ln->flags[(size_t) t] & 1) != 0, ln->holds[(size_t) t] });
    float s16 = 6 * (x1 - x0) / ln->ticks;
    for (size_t i = 0; i < stops.size(); ++i)
    {
        auto& e = stops[i]; float ys = Y (e.n), xs = Xt (e.t), xe = Xt (std::min (ln->ticks, e.t + e.hold));
        bool nextSlide = i + 1 < stops.size() && stops[i + 1].slide;
        float endX = nextSlide ? Xt (stops[i + 1].t) - s16 : xe;
        rail.startNewSubPath (xs, ys); rail.lineTo (std::max (xs + .1f, endX - 1), ys);
        if (i > 0 && e.slide) { auto& pvs = stops[i - 1]; tunnels.startNewSubPath (std::max (Xt (pvs.t), xs - s16), Y (pvs.n)); tunnels.lineTo (xs, ys); }
    }
    for (int k = 3; k >= 1; --k) { g.setColour (A (T.accent, .10)); g.strokePath (rail, juce::PathStrokeType (2.f + k * 2, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    float dl[] = { 1.5f, 1.5f }; juce::Path dashed; juce::PathStrokeType (1.5f).createDashedStroke (dashed, tunnels, dl, 2);
    g.setColour (A (T.accent, .8)); g.fillPath (dashed);
    g.setColour (mix (T.accent, juce::Colours::white, .25)); g.strokePath (rail, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (proc.isRunning() || proc.internalPlay.load()) { float px = Xt (proc.playTick()); g.setColour (A (T.text, .6)); g.fillRect (px, top - 6, 1.f, bottom + 9 - top); }
}

void KnokkinEditor::drawScope (juce::Graphics& g, R r, int snd)
{
    fillRound (g, r, 5, A (mix (T.ink, juce::Colours::black, .4), .95)); strokeRound (g, r, 5, T.edge);
    const auto& s = KnokkinProcessor::bank()[(size_t) snd];
    double hz = 440 * std::pow (2.0, (s.root - 69) / 12);
    spaced (g, "808 SCOPE" + DOT() + juce::String (hz, 1) + " HZ", 5.6f, false, T.soft (.75), r.getRight() - 5, r.getY() + 3, .1f, -1);
    int n = std::min ((int) s.data.size(), (int) (knokk::kBankRate * .12));
    if (n < 8) return;
    juce::Path p;
    float mid = r.getY() + r.getHeight() / 2 + 3, amp = r.getHeight() * .34f;
    double pulse = .75 + .25 * proc.meter();
    for (int i = 0; i < 120; ++i)
    {
        int idx = i * (n - 1) / 119;
        P q (r.getX() + 5 + i * (r.getWidth() - 10) / 119, mid - (float) (s.data[(size_t) idx] * amp * pulse));
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    g.setColour (A (T.accent, .22)); g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (T.accent); g.strokePath (p, juce::PathStrokeType (1.1f));
}

// ---------------------------------------------------------------------------------------------- the pages' frame

void KnokkinEditor::drawBackdrop (juce::Graphics&) {}   // copied 1:1 in paint() before everything else

juce::Image KnokkinEditor::stageComposite()
{
    auto hero = heroImage(); auto car = carImage(); auto shade = shadeImage();
    juce::String key = heroKey + "|" + carKey + "|" + shadeKey;
    if (key == compKey && comp.isValid()) return comp;
    juce::Image img (juce::Image::RGB, hero.getWidth(), hero.getHeight(), true);
    {
        juce::Graphics g (img);
        g.setOpacity (1.0f); g.drawImageAt (hero, 0, 0);
        auto sr = photoFit (bodyIndex());
        if (car.isValid()) g.drawImageAt (car, (int) std::round ((sr.getX() - HeroR.getX()) * sc), (int) std::round ((sr.getY() - HeroR.getY()) * sc));
        g.drawImageAt (shade, 0, 0);
    }
    comp = img; compKey = key;
    return comp;
}

juce::Image KnokkinEditor::backdropImage()
{
    R r (7, 61, 746, 402);
    auto stage = stageComposite();
    int pw = std::max (2, (int) std::round (r.getWidth() * sc)), ph = std::max (2, (int) std::round (r.getHeight() * sc));
    juce::String key = compKey + "|" + juce::String (pw) + "x" + juce::String (ph);
    if (key == backKey && back.isValid()) return back;
    juce::Image img (juce::Image::RGB, pw, ph, true);
    {
        // the car on its street behind the page, like a photo behind frosted glass
        juce::Graphics g (img);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.fillAll (A (T.bg, .92).withAlpha (1.0f).interpolatedWith (T.bg, .08f));
        float k = ph / (float) stage.getHeight(), iw = stage.getWidth() * k;
        g.setOpacity (1.0f); g.drawImage (stage, juce::Rectangle<float> ((pw - iw) / 2, 0, iw, (float) ph));
        g.setColour (A (T.bg, .78)); g.fillRect (0, 0, pw, ph);
    }
    back = img; backKey = key;
    return back;
}

void KnokkinEditor::drawPanel (juce::Graphics& g, R r) { fillRound (g, r, 8, A (T.ink, .94)); strokeRound (g, r, 8, T.edge); }

void KnokkinEditor::chip (juce::Graphics& g, const juce::String& id, R r, const juce::String& label, bool on, bool hot, float font)
{
    bool hv = over (r) || dragId == id;
    btn (id, r);
    fillRound (g, r, 4, on ? A (T.accent, hot ? .26 : .16) : A (T.bg, .55));
    strokeRound (g, r, 4, on ? T.accent : hv ? A (T.text, .5) : T.edge, on ? 1.4f : 1.f);
    spaced (g, label, font, true, on ? T.strong() : hv ? T.text : T.soft (.9), r.getCentreX(), r.getY() + (r.getHeight() - font) / 2 - .5f, .06f);
}

/// MainForm.DrawTrains: the KNOKK BANK: tabs, three columns of the open section's sounds, and the card with WEAR IT.
void KnokkinEditor::drawBank (juce::Graphics& g)
{
    auto tr = TrainsR;
    drawBackdrop (g);
    fillRound (g, tr, 8, A (hex (0x08090b), .86)); strokeRound (g, tr, 8, A (T.accent, .4));
    spaced (g, "KNOKK BANK", 15, true, hex (0xf2f3f5), tr.getX() + 16, tr.getY() + 9, .16f, 1);
    for (int k = 0; k < 5; ++k)
    {
        R r (tr.getX() + 150 + k * 84, tr.getY() + 10, 78, 18); bool on = bankTab == k, hv = over (r);
        fillRound (g, r, 9, on ? A (T.accent, .2) : hv ? A (T.accent, .08) : A (juce::Colours::white, .03));
        strokeRound (g, r, 9, on ? T.accent : A (juce::Colours::white, .16));
        spaced (g, juce::String (kTabNames[k]) + DOT() + juce::String ((int) sectionItems (k).size()), 7.5f, true, on ? T.accent : hv ? hex (0xdbdcde) : hex (0x94959f), r.getCentreX(), r.getY() + 4.5f, .08f);
        btn ("tab" + juce::String (k), r);
    }
    chip (g, "bankclose", R (tr.getRight() - 50, tr.getY() + 8, 40, 18), "ESC", false, false, 7);
    auto items = sectionItems (bankTab);
    int n = (int) items.size(), rows = std::max (16, (n + 2) / 3);
    float rowH = 312.f / rows;
    for (int j = 0; j < n; ++j)
    {
        R r (tr.getX() + 12 + (j / rows) * 158, tr.getY() + 38 + (j % rows) * rowH, 154, rowH);
        bool hv = over (r), on = items[(size_t) j] == sound();
        if (hv || on) fillRound (g, r, 3, A (T.accent, on ? .2 : .1));
        if (on) { g.setColour (T.accent); g.fillRect (r.getX(), r.getY() + 3, 2.f, r.getHeight() - 6); }
        spaced (g, fit (KnokkinProcessor::bank()[(size_t) items[(size_t) j]].name, 9.5f, false, r.getWidth() - 10), 9.5f, false,
                on ? juce::Colours::white : hv ? hex (0xdbdcde) : hex (0xb3b4bd), r.getX() + 8, r.getY() + (rowH - 12) / 2, 0, 1);
        btn ("item" + juce::String (j), r);
    }
    R card (tr.getRight() - 222, tr.getY() + 36, 212, 326);
    fillRound (g, card, 8, A (hex (0x111317), .92)); strokeRound (g, card, 8, A (T.text, .14));
    R pic (card.getX() + 8, card.getY() + 8, card.getWidth() - 16, 92);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (pic, 6); g.reduceClipRegion (clip);
        g.setOpacity (1.0f); g.drawImage (stage::scene (proc.theme(), bodyIndex(), proc.paint, (int) (pic.getWidth() * sc), (int) (pic.getHeight() * sc)), pic);
    }
    const auto& s = KnokkinProcessor::bank()[(size_t) sound()];
    spaced (g, fit (juce::String (s.name).toUpperCase(), 14, true, card.getWidth() - 20), 14, true, hex (0xf2f3f5), card.getX() + 10, pic.getBottom() + 8, .1f, 1);
    double hz = 440 * std::pow (2.0, (s.root - 69) / 12);
    spaced (g, juce::String (kTabNames[sectionOf (sound())]) + DOT() + "ROOT " + juce::String (kFlats[((int) std::round (s.root)) % 12]) + juce::String ((int) std::round (s.root) / 12 - 1)
               + DOT() + juce::String (hz, 1) + " HZ" + DOT() + juce::String (s.data.size() / (double) knokk::kBankRate, 1) + " S", 6.8f, false, T.soft (.85), card.getX() + 10, pic.getBottom() + 28, .1f, 1);
    Colour sw[] = { T.pale, T.accent, T.accent2 };
    for (int i = 0; i < 3; ++i) fillRound (g, R (card.getX() + 10 + i * 22, pic.getBottom() + 42, 18, 7), 3, sw[i]);
    drawScope (g, R (card.getX() + 8, pic.getBottom() + 56, card.getWidth() - 16, 56), sound());
    R wear (card.getX() + 8, card.getBottom() - 40, card.getWidth() - 16, 32);
    bool wh = over (wear);
    g.setGradientFill (juce::ColourGradient::vertical (mix (T.accent2, juce::Colours::white, wh ? .18 : .05), wear.getY(), mix (T.accent2, juce::Colours::black, .28), wear.getBottom()));
    g.fillRoundedRectangle (wear, 6);
    strokeRound (g, wear, 6, A (mix (T.accent2, juce::Colours::white, .35), .8));
    btn ("wearit", wear);
    spaced (g, "WEAR IT", 9.5f, true, inkOn (T.accent2), wear.getCentreX(), wear.getY() + 6, .18f);
    spaced (g, "LOAD THIS SOUND", 6, false, A (inkOn (T.accent2), .78), wear.getCentreX(), wear.getY() + 20, .12f);
    const char* foot[] = { "808s tuned to C1 with a pitch drop - click one to hear it - drag the sound name onto a track",
                           "Bass synths and plucks - click one to hear it", "Donk sounds - click one to hear it", "Reese basses - click one to hear it", "Clean subs - click one to hear it" };
    spaced (g, foot[bankTab], 7.5f, false, hex (0x7c7d86), tr.getX() + 14, tr.getBottom() - 18, 0, 1);
}

// ---------------------------------------------------------------------------------------------- theme bank, genre, key

void KnokkinEditor::drawThemeBank (juce::Graphics& g)
{
    drawPanel (g, R (24, 66, 712, 388));
    spaced (g, "THEME BANK", 17, true, T.text, 46, 76, .12f, 1);
    spaced (g, "CLICK A SKIN TO WEAR IT" + DOT() + "RANDOM PICKS ANY" + DOT() + "ESC BACK", 7.5f, false, T.soft (.8), 714, 84, .08f, -1);
    const auto& fams = themeFamilies();
    float x = 46;
    for (int i = 0; i < fams.size(); ++i)
    {
        auto label = fams[i].toUpperCase();
        float w = spacedWidth (label, 7.5f, true, 0) + label.length() * .45f + 9;
        chip (g, "fam" + juce::String (i), R (x, 106, w, 20), label, themeFamily == i, false, 7.5f);
        x += w + 2.5f;
    }
    std::vector<int> list;
    for (int i = 0; i < (int) pluginThemes().size(); ++i)
        if (themeFamily <= 0 || pluginThemes()[(size_t) i].family == fams[themeFamily]) list.push_back (i);
    int pages = std::max (1, ((int) list.size() + 23) / 24);
    themePage = juce::jlimit (0, pages - 1, themePage);
    int start = themePage * 24;
    for (int i = 0; i < 24 && start + i < (int) list.size(); ++i)
    {
        int gi = list[(size_t) (start + i)];
        const auto& th = pluginThemes()[(size_t) gi];
        auto tp = paletteFor (th);
        R r (46.f + (i % 6) * 117, 136.f + (i / 6) * 63, 110, 55);
        btn ("th" + juce::String (gi), r);
        bool on = gi == proc.theme(), hv = over (r);
        fillRound (g, r, 4, th.bg); strokeRound (g, r, 4, on ? th.accent : hv ? tp.text : tp.edge, on ? 2.f : 1.f);
        R pic (r.getX() + 1.5f, r.getY() + 1.5f, r.getWidth() - 3, 31);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (pic.toNearestInt());
            g.setOpacity (1.0f); g.drawImage (stage::scene (gi, juce::jlimit (0, (int) carBodies().size() - 1, th.body), 0, (int) (pic.getWidth() * sc), (int) (pic.getHeight() * sc)), pic);
        }
        if (on) { g.setColour (th.accent); g.fillEllipse (r.getRight() - 11, r.getY() + 5, 6, 6); }
        spaced (g, fit (th.name, 8.5f, true, r.getWidth() - 10), 8.5f, true, tp.text, r.getX() + 6, r.getY() + 33, 0, 1);
        spaced (g, th.family.toUpperCase(), 5.8f, false, tp.dim, r.getX() + 6, r.getY() + 44, 0, 1);
        g.setColour (th.accent2); g.fillRect (r.getX() + 1, r.getBottom() - 3, r.getWidth() - 2, 2.f);
    }
    spaced (g, juce::String ((int) list.size()) + " THEMES" + DOT() + "PAGE " + juce::String (themePage + 1) + "/" + juce::String (pages) + DOT() + "NOW WEARING "
               + pluginThemes()[(size_t) proc.theme()].name.toUpperCase(), 8, false, T.soft (.85), 46, 404, .08f, 1);
    R rr (384, 400, 106, 22);
    chip (g, "random", rr, "   RANDOM", true, over (rr));
    pip (g, T, rr.getX() + 16, rr.getY() + 11);
    chip (g, "shuffle", R (498, 400, 92, 22), "SHUFFLE", false);
    chip (g, "themeprev", R (598, 400, 50, 22), "PREV", false);
    chip (g, "themenext", R (654, 400, 54, 22), "NEXT", false);
}

void KnokkinEditor::drawGenrePicker (juce::Graphics& g)
{
    drawPanel (g, R (24, 66, 712, 388));
    bool genreLock = pv ("genrelock") > .5f;
    int cur = juce::jlimit (0, kNumGenres - 1, (int) pv ("genre"));
    spaced (g, "GENRE", 16, true, T.text, 46, 76, .14f, 1);
    spaced (g, juce::String (kNumGenres) + " GENRES" + DOT() + "EACH WITH ITS OWN TEMPO" + DOT() + "ESC BACK", 7.5f, false, T.soft (.8), 470, 84, .08f, -1);
    R rg (486, 76, 84, 22);
    chip (g, "rndgenre", rg, "   RANDOM", ! genreLock, ! genreLock && over (rg), 7.5f);
    pip (g, T, 500, 87);
    chip (g, "genrelock", R (576, 76, 70, 22), genreLock ? "   LOCKED" : "   LOCK", genreLock, false, 7.5f);
    padlock (g, T, 582, 81, genreLock);
    chip (g, "genreback", R (652, 76, 62, 22), "BACK", false, false, 7.5f);
    for (int i = 0; i < kNumGenres; ++i)
    {
        const auto& gr = kGenres[i];
        R r (44.f + (i % 6) * 112, 106.f + (i / 6) * 38, 104, 34);
        bool hv = over (r), on = i == cur;
        btn ("genre" + juce::String (i), r);
        fillRound (g, r, 4, on ? A (T.accent, .18) : A (T.bg, .5));
        strokeRound (g, r, 4, on ? T.accent : hv ? A (T.text, .45) : T.edge, on ? 1.4f : 1.f);
        spaced (g, fit (juce::String (gr.name).toUpperCase(), 8.5f, true, 92), 8.5f, true, on ? T.strong() : hv ? T.text : (T.light ? T.text : T.pale), r.getX() + 8, r.getY() + 6, .04f, 1);
        spaced (g, juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM", 6.8f, true, on ? T.text : T.soft (.85), r.getX() + 8, r.getY() + 19, .06f, 1);
        if (on && genreLock) padlock (g, T, r.getRight() - 16, r.getY() + 5, true);
    }
    const auto& gr = kGenres[cur];
    double bpm = proc.shownBpm();
    R lr (44, 374, 672, 72);
    fillRound (g, lr, 6, A (T.accent, .08)); strokeRound (g, lr, 6, A (T.accent, .45));
    spaced (g, juce::String (gr.name).toUpperCase(), 11, true, T.strong(), lr.getX() + 12, lr.getY() + 9, .08f, 1);
    spaced (g, "USUALLY " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM" + DOT() + "NEW LINES START AT " + juce::String (gr.typical) + DOT() + "NOW " + juce::String ((int) std::round (bpm)) + " BPM",
            8, true, T.text, lr.getRight() - 12, lr.getY() + 11, .06f, -1);
    R bar (lr.getX() + 12, lr.getY() + 30, lr.getWidth() - 24, 6);
    auto BX = [&] (double b) { return bar.getX() + (float) ((juce::jlimit (60.0, 180.0, b) - 60) / 120 * bar.getWidth()); };
    g.setColour (A (T.text, .10)); g.fillRect (bar);
    g.setColour (A (T.accent, .75)); g.fillRect (BX (gr.lo), bar.getY(), std::max (2.f, BX (gr.hi) - BX (gr.lo)), bar.getHeight());
    g.setColour (juce::Colours::white); g.fillEllipse (BX (bpm) - 3.5f, bar.getY() - 1, 7, 8);
    for (int b : { 60, 90, 120, 150, 180 }) spaced (g, juce::String (b), 5.6f, false, T.soft (.6), BX (b), bar.getBottom() + 1, 0);
    juce::AttributedString as; as.append (gr.lesson, F (8), T.soft (.95)); as.setWordWrap (juce::AttributedString::byWord);
    as.draw (g, R (lr.getX() + 12, lr.getY() + 48, lr.getWidth() - 24, 22));
}

void KnokkinEditor::drawKeyPicker (juce::Graphics& g)
{
    drawPanel (g, R (24, 66, 712, 388));
    spaced (g, "KEY", 16, true, T.text, 46, 76, .14f, 1);
    spaced (g, "EVERY KEY IN # AND b" + DOT() + "AND ITS SCALE" + DOT() + "ESC BACK", 7.5f, false, T.soft (.8), 492, 84, .08f, -1);
    const char* spell[] = { "AUTO", "# SHARPS", "b FLATS" };
    float sx[] = { 500, 564, 642 }, sw[] = { 60, 74, 72 };
    for (int i = 0; i < 3; ++i) chip (g, "spell" + juce::String (i), R (sx[i], 76, sw[i], 22), spell[i], proc.spelling == i, false, 7.5f);
    static const char* sh[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* fl[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    spaced (g, "MINOR", 7, true, T.soft (.8), 60, 104, .16f, 1);
    spaced (g, "MAJOR", 7, true, T.soft (.8), 60, 188, .16f, 1);
    int k = proc.key();
    for (int pc = 0; pc < 12; ++pc)
        for (int row = 0; row < 2; ++row)
        {
            bool minor = row == 0;
            R r (60.f + (pc % 6) * 108, (row == 0 ? 116.f : 200.f) + (pc / 6) * 34, 100, 30);
            int idx = minor ? pc : 12 + pc;
            bool on = k == idx, hv = over (r), black = juce::String (sh[pc]) != fl[pc];
            btn ("key" + juce::String (minor ? 1 : 0) + "_" + juce::String (pc), r);
            fillRound (g, r, 4, on ? A (T.accent, .2) : A (T.bg, .5));
            strokeRound (g, r, 4, on ? T.accent : hv ? A (T.text, .45) : T.edge, on ? 1.5f : 1.f);
            // the black keys show both names: the chosen spelling first
            juce::String a = black ? (proc.spelling == 2 ? juce::String (fl[pc]) + " / " + sh[pc] : juce::String (sh[pc]) + " / " + fl[pc]) : juce::String (sh[pc]);
            auto col = on ? T.strong() : hv ? T.text : (T.light ? T.text : T.pale);
            spaced (g, a, 10, true, col, r.getCentreX(), r.getY() + 4, .04f);
            spaced (g, minor ? "MINOR" : "MAJOR", 5.6f, false, T.soft (.7), r.getCentreX(), r.getY() + 19, .14f);
        }
    spaced (g, "SCALE", 7, true, T.soft (.8), 60, 272, .16f, 1);
    const auto& sn = KnokkinProcessor::scaleNames();
    for (int i = 0; i < sn.size(); ++i)
        chip (g, "scale" + juce::String (i), R (60.f + (i % 6) * 108, 284.f + (i / 6) * 28, 100, 22), sn[i], proc.scaleMode == i, false, 7);
    spaced (g, "PICKED: " + keyName (k).toUpperCase() + DOT() + "NOTES " + [this] { juce::String t; for (int st : proc.scaleSteps()) t << proc.noteSpelled (proc.key() % 12 + st) << " "; return t.trim(); }()
               + DOT() + "PRESS GENERATE ON THE STEREO DECK", 8, false, A (T.accent, .85), 60, 350, .06f, 1);
    spaced (g, "A MINOR KEY SUITS MOST 808 LINES; PHRYGIAN AND HARMONIC MINOR FOR DARK DRILL AND TRAP, DORIAN FOR R&B AND LO-FI.", 7, false, T.soft (.65), 60, 370, .04f, 1);
}

// ---------------------------------------------------------------------------------------------- the stereo deck

void KnokkinEditor::deckButton (juce::Graphics& g, const juce::String& id, R r, const juce::String& label, bool on, float font, const juce::String& number)
{
    if (id.isNotEmpty()) btn (id, r);
    bool hv = id.isNotEmpty() && over (r);
    fillRoundV (g, r, 4, hv ? hex (0x3a3e45) : hex (0x2a2d33), hex (0x0f1114));
    strokeRound (g, r, 4, juce::Colours::black);
    g.setColour (juce::Colours::white.withAlpha ((juce::uint8) (hv ? 60 : 34))); g.fillRect (r.getX() + 4, r.getY() + .5f, r.getWidth() - 8, .7f);
    if (on) strokeRound (g, r, 4, A (T.accent, .45));
    float lx = r.getX() + 6, ly = number.isNotEmpty() ? r.getY() + 6 : r.getCentreY();
    if (on) radial (g, lx, ly, 5, 5, A (T.accent, .7), A (T.accent, 0));
    g.setColour (on ? mix (T.accent, juce::Colours::white, .3) : hex (0x3a1416)); g.fillEllipse (lx - 1.8f, ly - 1.8f, 3.6f, 3.6f);
    auto txt = on ? juce::Colours::white : hex (0xc9ccd2);
    if (number.isNotEmpty())
    {
        spaced (g, number, 7, true, A (txt, .7), r.getCentreX() + 3, r.getY() + 3, .1f);
        spaced (g, label, font, true, txt, r.getCentreX(), r.getY() + 16, .06f);
    }
    else spaced (g, label, font, true, txt, r.getCentreX() + 3, r.getCentreY() - font * .62f, .10f);
}

void KnokkinEditor::drawLcd (juce::Graphics& g)
{
    auto r = LcdR;
    auto lcd = mix (T.accent2, juce::Colours::white, .25);
    fillRoundV (g, r, 6, hex (0x05070a), hex (0x0d1116));
    fillRound (g, r, 6, A (T.accent2, .06));
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, 6); g.reduceClipRegion (clip);
        g.setColour (juce::Colour ((juce::uint8) 0, 0, 0, (juce::uint8) 14)); for (float y = r.getY(); y < r.getBottom(); y += 2) g.fillRect (r.getX(), y, r.getWidth(), 1.f);
        juce::Path refl; refl.startNewSubPath (r.getX() + r.getWidth() * .55f, r.getY()); refl.lineTo (r.getRight(), r.getY()); refl.lineTo (r.getRight(), r.getY() + r.getHeight() * .35f);
        refl.lineTo (r.getX() + r.getWidth() * .35f, r.getBottom()); refl.lineTo (r.getX() + r.getWidth() * .2f, r.getBottom()); refl.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 18), r.getX(), r.getY(), juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 0), r.getRight(), r.getBottom(), false));
        g.fillPath (refl);
    }
    strokeRound (g, r, 6, juce::Colour ((juce::uint8) 0, 0, 0, (juce::uint8) 90), 2); strokeRound (g, r, 6, A (T.accent2, .30), .8f);
    bool playing = proc.isRunning() || proc.internalPlay.load();
    spaced (g, "SRC" + DOT() + "LINE WRITER", 6, true, A (lcd, .65), r.getX() + 8, r.getY() + 6, .18f, 1);
    spaced (g, playing ? U ("\xe2\x96\xb6 PLAY") : U ("\xe2\x96\xa0 STOP"), 6, true, A (lcd, .65), r.getRight() - 8, r.getY() + 6, .14f, -1);
    R gR (r.getX() + 4, r.getY() + 16, r.getWidth() - 8, 30);
    btn ("dgenre", gR);
    spaced (g, "GENRE", 6, true, A (lcd, .55), r.getX() + 8, r.getY() + 19, .18f, 1);
    spaced (g, juce::String (kGenres[juce::jlimit (0, kNumGenres - 1, (int) pv ("genre"))].name).toUpperCase(), 14, true, over (gR) ? juce::Colours::white : lcd, r.getX() + 8, r.getY() + 27, .10f, 1);
    R kR (r.getX() + 4, r.getY() + 48, r.getWidth() * .62f, 28);
    btn ("dkey", kR);
    spaced (g, "KEY", 6, true, A (lcd, .55), r.getX() + 8, r.getY() + 51, .18f, 1);
    spaced (g, keyName (proc.key()).toUpperCase(), 11, true, over (kR) ? juce::Colours::white : lcd, r.getX() + 8, r.getY() + 59, .08f, 1);
    spaced (g, "LENGTH", 6, true, A (lcd, .55), r.getRight() - 8, r.getY() + 51, .18f, -1);
    spaced (g, juce::String (proc.bars()) + " BARS", 11, true, lcd, r.getRight() - 8, r.getY() + 59, .08f, -1);
    double lv = juce::jlimit (0.0, 1.0, (double) proc.meter()), t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    int bars = 24; float bw = (r.getWidth() - 16) / bars;
    for (int i = 0; i < bars; ++i)
    {
        double shape = std::exp (-i / 9.0), v = .08 + (.15 + .85 * lv) * shape * (.55 + .45 * std::sin (t * 7 + i * .9));
        int segs = (int) std::round (juce::jlimit (0.0, 1.0, v) * 6);
        for (int s = 0; s < 6; ++s)
        {
            g.setColour (s < segs ? A (s >= 4 ? T.accent : lcd, .9) : A (lcd, .08));
            g.fillRect (r.getX() + 8 + i * bw, r.getBottom() - 7 - s * 3.4f, bw - 1.6f, 2.4f);
        }
    }
}

void KnokkinEditor::drawDeck (juce::Graphics& g)
{
    auto f0 = DeckR;
    juce::ColourGradient chrome (hex (0xd7dbe0), 0, f0.getY(), hex (0x3a3d42), 0, f0.getBottom(), false);
    chrome.addColour (.12, hex (0x6c7178)); chrome.addColour (.5, hex (0x2b2e33)); chrome.addColour (.88, hex (0x8d9299));
    g.setGradientFill (chrome); g.fillRoundedRectangle (f0, 16); strokeRound (g, f0, 16, juce::Colours::black, 1.2f);
    auto plate = f0.reduced (6);
    fillRoundV (g, plate, 11, hex (0x202328), hex (0x08090b));
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (plate, 11); g.reduceClipRegion (clip);
        g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 7)); for (float y = plate.getY() + 2; y < plate.getBottom(); y += 2.2f) g.fillRect (plate.getX(), y, plate.getWidth(), .6f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 26), plate.getY(), juce::Colours::transparentWhite, plate.getY() + 60));
        g.fillRect (plate.getX(), plate.getY(), plate.getWidth(), 60.f);
    }
    strokeRound (g, plate, 11, juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 40), .8f);
    for (auto [sx, sy] : { std::pair { plate.getX() + 10, plate.getY() + 10 }, { plate.getRight() - 10, plate.getY() + 10 }, { plate.getX() + 10, plate.getBottom() - 10 }, { plate.getRight() - 10, plate.getBottom() - 10 } })
    {
        g.setGradientFill (juce::ColourGradient (hex (0xc9cdd3), sx - 4, sy - 4, hex (0x4a4e55), sx + 4, sy + 4, false)); g.fillEllipse (sx - 4, sy - 4, 8, 8);
        line (g, sx - 2.6f, sy + 2.6f, sx + 2.6f, sy - 2.6f, hex (0x1a1c20), 1.1f);
    }
    spaced (g, "KNOKKIN'", 12, true, hex (0xe9ebee), 54, 77, .22f, 1);
    spaced (g, "STEREO DECK" + DOT() + "8FA" + DOT() + "808 DSP", 6, true, A (T.accent, .9), 55, 93, .18f, 1);
    R slot (304, 84, 236, 5);
    fillRound (g, slot, 2.5f, juce::Colours::black);
    g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 70)); g.fillRect (slot.getX() + 3, slot.getBottom() + .5f, slot.getWidth() - 6, .7f);
    spaced (g, "BASS BOOST" + DOT() + "LOUDNESS" + DOT() + "SUB OUT", 5.5f, true, A (juce::Colours::white, .35), slot.getCentreX(), 93, .2f);
    deckButton (g, {}, R (684, 78, 30, 16), "REL", false, 5.5f);
    // RANDOM rolls the whole deck (tone, filter, legato, the nine effects); LOCK keeps it as it is
    R dr (552, 76, 74, 20), dl (630, 76, 50, 20);
    deckButton (g, "deckrandom", dr, "   RANDOM", ! proc.deckLock && over (dr), 6.4f);
    die (g, T, R (dr.getX() + 9, dr.getY() + 4, 12, 12), over (dr) && ! proc.deckLock);
    if (proc.deckLock) fillRound (g, dr, 4, A (juce::Colours::black, .5));
    deckButton (g, "decklock", dl, proc.deckLock ? "   LOCKED" : "   LOCK", proc.deckLock, 6.4f);
    padlock (g, T, dl.getX() + 9, dl.getY() + 5.5f, proc.deckLock);
    drawLcd (g);
    deckButton (g, "len4", R (38, 216, 124, 22), U ("\xe2\x88\x92 SHORTER"), false, 8);
    deckButton (g, "len8", R (166, 216, 124, 22), "LONGER +", false, 8);
    R gen (38, 246, 252, 36);
    bool gh = over (gen);
    for (int k = 3; k >= 1; --k) strokeRound (g, gen, 7, A (T.accent2, (gh ? .16 : .08) * k / 3), 2.f + k * 3);
    g.setGradientFill (juce::ColourGradient::vertical (mix (T.accent2, juce::Colours::white, gh ? .22 : .08), gen.getY(), mix (T.accent2, juce::Colours::black, .35), gen.getBottom()));
    g.fillRoundedRectangle (gen, 7);
    strokeRound (g, gen, 7, A (mix (T.accent2, juce::Colours::white, .45), .9));
    btn ("generate", gen);
    spaced (g, "GENERATE LINE", 11, true, inkOn (T.accent2), gen.getCentreX(), gen.getY() + 11, .16f);
    const char* legato[] = { "SLIDES", "ALWAYS", "SCALED" }; const char* filters[] = { "OFF", "LP 24", "LP 12", "BP", "HP" };
    int lg = juce::jlimit (0, 2, (int) pv ("legato")), ft = juce::jlimit (0, 4, (int) pv ("filter"));
    deckButton (g, "legato", R (38, 290, 124, 22), "LEGATO" + DOT() + legato[lg], lg > 0, 6.8f);
    deckButton (g, "dfilter", R (166, 290, 124, 22), "FILTER" + DOT() + filters[ft], ft > 0, 6.8f);
    spaced (g, "KNOKK FINDER" + DOT() + "LOW END ONLY", 6.5f, true, A (juce::Colours::white, .62), 40, 320, .12f, 1);
    auto& nn = proc.nnSettings;
    deckButton (g, "det:range", R (38, 332, 48, 22), nnRange == 0 ? juce::String ("ALL") : nnRange == 1 ? juce::String ("TO C3") : nnRange == 2 ? juce::String ("TO C2") : juce::String ("ABV C2"), nnRange > 0, 5.8f);
    deckButton (g, "det:sens", R (88, 332, 48, 22), "SENS " + juce::String ((int) nn.noteSens), nn.noteSens >= 60, 5.8f);
    deckButton (g, "det:split", R (138, 332, 50, 22), "SPLIT " + juce::String ((int) nn.splitSens), nn.splitSens >= 50, 5.8f);
    deckButton (g, "det:min", R (190, 332, 50, 22), "MIN " + juce::String ((int) nn.minNoteMs), false, 5.8f);
    deckButton (g, "det:keep", R (242, 332, 48, 22), nnBassOnly ? "BASS" : "ALL", nnBassOnly, 5.8f);
    spaced (g, "NOTES LOCK TO " + keyName (proc.key()).toUpperCase() + DOT() + "RIGHT-CLICK STEPS BACK", 6.3f, false, A (juce::Colours::white, .42), 40, 360, .05f, 1);
    spaced (g, "TONE" + DOT() + "STACK" + DOT() + "GROWL" + DOT() + "SUB" + DOT() + "FM" + DOT() + "FILTER" + DOT() + "ADSR", 7.5f, true, A (juce::Colours::white, .82), 306, 104, .12f, 1);
    g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 30)); g.fillRect (306.f, 117.f, 412.f, .7f);
    for (int i = 0; i < 14; ++i)
    {
        auto& m = kMinis[i];
        P c (336.f + (i % 5) * 84, 146.f + (i / 5) * 66); const float rr = 18;
        float v = pv (m.id);
        juce::String id = "mini:" + juce::String (m.id);
        R hit (c.x - rr - 12, c.y - rr - 4, rr * 2 + 24, rr * 2 + 26);
        btn (id, hit);
        bool hv = mouse.getDistanceFrom (c) < rr + 6 || dragId == id;
        miniKnob (g, T, c, rr, (v - m.lo) / (m.hi - m.lo), juce::String ((int) std::round (v)) + U (m.unit), m.label, hv);
    }
    spaced (g, "PRESETS" + DOT() + "9 EFFECTS IN SIGNAL ORDER" + DOT() + "TAP TO SWITCH", 6.5f, true, A (juce::Colours::white, .55), 306, 318, .12f, 1);
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
        deckButton (g, "fx" + juce::String (i), R (306 + i * 46.2f, 330, 43, 30), knokk::FxRack::names()[i], pv (("fx" + juce::String (i)).toRawUTF8()) > .5f, 6.2f, juce::String (i + 1));
    int uni = (int) pv ("unison");
    spaced (g, juce::String (uni) + " VOICE" + (uni > 1 ? "S" : "") + DOT() + juce::String ((int) pv ("detune")) + U ("\xc2\xa2") + DOT() + "SPREAD " + juce::String ((int) pv ("spread")) + "%"
               + DOT() + "GROWL " + juce::String ((int) pv ("growl")) + "%" + DOT() + "SUB " + juce::String ((int) pv ("sub")) + "%", 7, false, A (T.accent, .9), 306, 372, .05f, 1);
    g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 26)); g.fillRect (plate.getX() + 16, 384.f, plate.getWidth() - 32, .7f);
    float y = 402;
    spaced (g, "PATTERN", 6.3f, true, A (juce::Colours::white, .55), 40, y - 11, .16f, 1);
    spaced (g, "GRID" + DOT() + "RANGE" + DOT() + "NAMES", 6.3f, true, A (juce::Colours::white, .55), 400, y - 11, .16f, 1);
    const char* subs[] = { "HOLD", "BARS", "HALF", "BEATS", "PUSH" }; const char* quant[] = { "OFF", "1/16", "1/8", "1/4", "BAR" };
    bool follow = proc.hasHeard && proc.heardLine != nullptr && ! proc.generated;
    deckButton (g, "pat:creative", R (38, y, 62, 22), "CREATIVE", proc.patMode == 0 && ! follow, 6.2f);
    deckButton (g, "pat:complex", R (102, y, 62, 22), "COMPLEX", proc.patMode == 1 && ! follow, 6.2f);
    {
        auto& lib = knokk::KitLibrary::get();
        deckButton (g, "pat:kits", R (166, y, 70, 22), lib.scanning() ? juce::String ("READING...") : "KITS" + DOT() + juce::String (lib.count()), proc.patMode == 3 && ! follow, 6.0f);
    }
    deckButton (g, "pat:sub", R (238, y, 70, 22), "SUB" + DOT() + subs[juce::jlimit (0, 4, proc.subStyle)], proc.patMode == 2 && ! follow, 6.0f);
    deckButton (g, "pat:follow", R (310, y, 84, 22), follow ? "FOLLOW" + DOT() + "BASS" : "FOLLOW" + DOT() + "ROOTS", follow, 6.0f);
    deckButton (g, "grid:quant", R (400, y, 64, 22), juce::String ("Q ") + quant[juce::jlimit (0, 4, proc.quantIndex)], proc.quantIndex > 0, 6.4f);
    deckButton (g, "grid:octdown", R (466, y, 22, 22), U ("\xe2\x88\x92"), false, 7.5f);
    spaced (g, "OCT " + juce::String (proc.octShift > 0 ? "+" : "") + juce::String (proc.octShift), 6.6f, true, hex (0xc9ccd2), 512, y + 7, .1f);
    deckButton (g, "grid:octup", R (536, y, 22, 22), "+", false, 7.5f);
    deckButton (g, "grid:low", R (562, y, 52, 22), "LO " + noteName (proc.rangeLow), false, 6.2f);
    deckButton (g, "grid:high", R (616, y, 52, 22), "HI " + noteName (proc.rangeHigh), false, 6.2f);
    deckButton (g, "grid:names", R (670, y, 52, 22), kNameStyles[juce::jlimit (0, 2, proc.nameStyle)], false, 6.2f);
    spaced (g, "PATTERN WRITES THE LINE" + DOT() + "GRID, RANGE AND SCALE APPLY TO WHAT YOU HEAR, SAVE AND IMPORT", 6, true, A (juce::Colours::white, .34), 56, 430, .06f, 1);
}

// ---------------------------------------------------------------------------------------------- neural note and the roll

void KnokkinEditor::nnRow (juce::Graphics& g, const juce::String& id, float y, const juce::String& label, const juce::String& value)
{
    spaced (g, label, 7, true, T.soft (.85), 48, y + 6, .12f, 1);
    R r (150, y, 106, 20);
    btn ("nn:" + id, r);
    bool hv = over (r);
    fillRound (g, r, 4, hv ? A (T.accent, .14) : A (T.bg, .55)); strokeRound (g, r, 4, hv ? T.accent : T.edge);
    spaced (g, value, 8, true, T.paleOrDeep(), r.getCentreX(), r.getY() + 5, .05f);
    polyline (g, { { r.getX() + 8, r.getY() + 6 }, { r.getX() + 5, r.getY() + 10 }, { r.getX() + 8, r.getY() + 14 } }, A (T.text, .5), 1.2f);
    polyline (g, { { r.getRight() - 8, r.getY() + 6 }, { r.getRight() - 5, r.getY() + 10 }, { r.getRight() - 8, r.getY() + 14 } }, A (T.text, .5), 1.2f);
}

void KnokkinEditor::drawNeural (juce::Graphics& g)
{
    drawPanel (g, R (24, 66, 712, 388));
    spaced (g, "KNOKK FINDER", 16, true, T.text, 46, 76, .14f, 1);
    spaced (g, "FINDS THE LOW END" + DOT() + "BASIC PITCH NETWORK" + DOT() + "IN THE PLUG-IN" + DOT() + "ESC BACK", 7, false, T.soft (.75), 714, 82, .06f, -1);
    R src (46, 104, 210, 38);
    fillRound (g, src, 5, A (T.bg, .6)); strokeRound (g, src, 5, T.edge);
    spaced (g, "SOURCE", 6.3f, true, T.soft (.7), src.getX() + 8, src.getY() + 5, .14f, 1);
    bool has = proc.nnHasSource();
    juce::String nm = proc.nnSourceName.length() > 18 ? proc.nnSourceName.substring (0, 17) + U ("\xe2\x80\xa6") : proc.nnSourceName;
    spaced (g, has ? nm.toUpperCase() + DOT() + juce::String (proc.nnSourceSeconds(), 1) + " S" : "NOTHING YET" + DOT() + "CAPTURE OR LOAD", 8.5f, true, has ? T.text : T.soft (.6), src.getX() + 8, src.getY() + 19, .04f, 1);
    chip (g, "nn:load", R (46, 148, 102, 22), "LOAD AUDIO", false, false, 7.5f);
    chip (g, "nn:loop", R (154, 148, 102, 22), "USE MY LOOP", false, false, 7.5f);
    auto& nn = proc.nnSettings;
    nnRow (g, "sens", 182, "NOTE SENS", juce::String ((int) nn.noteSens) + "%");
    nnRow (g, "split", 208, "SPLIT SENS", juce::String ((int) nn.splitSens) + "%");
    nnRow (g, "min", 234, "MIN NOTE", juce::String ((int) nn.minNoteMs) + " MS");
    nnRow (g, "range", 260, "RANGE", kNnRanges[nnRange].name);
    nnRow (g, "keep", 286, "KEEP", nnBassOnly ? "BASS LINE" : "ALL NOTES");
    R go (46, 318, 210, 34);
    bool gh = over (go), busy = proc.nnBusy.load();
    g.setGradientFill (juce::ColourGradient::vertical (mix (T.accent2, juce::Colours::white, gh ? .18 : .05), go.getY(), mix (T.accent2, juce::Colours::black, .28), go.getBottom()));
    g.fillRoundedRectangle (go, 6);
    if (busy) { g.setColour (A (juce::Colours::white, .28)); g.fillRect (go.withWidth (go.getWidth() * proc.nnProgress.load())); }
    strokeRound (g, go, 6, A (mix (T.accent2, juce::Colours::white, .35), .8));
    btn ("nn:go", go);
    spaced (g, busy ? "TRANSCRIBING " + juce::String ((int) (proc.nnProgress.load() * 100)) + "%" : juce::String ("TRANSCRIBE"), 9.5f, true, inkOn (T.accent2), go.getCentreX(), go.getY() + 6, .16f);
    spaced (g, busy ? "CLICK TO CANCEL" : "RUNS THE NETWORK ON THE SOURCE", 6, false, A (inkOn (T.accent2), .78), go.getCentreX(), go.getY() + 21, .12f);
    juce::AttributedString as; as.append ("Settings re-make the notes at once. Basic Pitch by Spotify (Apache-2.0); NeuralNote by Damien Ronssin.", F (6.5f), T.soft (.6));
    as.setWordWrap (juce::AttributedString::byWord); as.draw (g, R (46, 360, 212, 30));
    R pr (272, 104, 442, 282);
    fillRound (g, pr, 6, A (mix (T.ink, juce::Colours::black, .45), .95)); strokeRound (g, pr, 6, T.edge);
    auto all = proc.neuralNotes (false), kept = proc.neuralNotes (nnBassOnly);
    double total = has ? std::max (1.0, proc.nnSourceSeconds()) : 4;
    int lo = 24, hi = 72;
    if (! all.empty()) { lo = 127; hi = 0; for (auto& n : all) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); } lo -= 2; hi += 2; if (hi - lo < 24) { int ex = 24 - (hi - lo); lo -= ex / 2; hi += ex - ex / 2; } }
    auto X = [&] (double s) { return pr.getX() + 6 + (float) (s / total) * (pr.getWidth() - 12); };
    auto Y = [&] (int p) { return pr.getBottom() - 16 - (p - lo) * (pr.getHeight() - 30) / (float) std::max (1, hi - lo); };
    for (int p = lo; p <= hi; ++p)
        if (p % 12 == 0) { g.setColour (A (T.text, .05)); g.fillRect (pr.getX() + 4, Y (p), pr.getWidth() - 8, 1.f); spaced (g, juce::String ("C") + juce::String (p / 12 - 1), 6, false, T.soft (.55), pr.getX() + 6, Y (p) - 9, 0, 1); }
    double barSec = 240.0 / std::max (30.0, proc.shownBpm());
    int every = 1; while (barSec * every / total * pr.getWidth() < 28) every *= 2;
    for (int b = 0; b * barSec <= total; b += every) { float x = X (b * barSec); g.setColour (A (T.text, .07)); g.fillRect (x, pr.getY() + 4, 1.f, pr.getHeight() - 18); spaced (g, juce::String (b + 1), 6, false, T.soft (.5), x + 2, pr.getBottom() - 12, 0, 1); }
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (pr.toNearestInt());
        for (auto& n : all)
        {
            bool on = std::any_of (kept.begin(), kept.end(), [&] (auto& k) { return k.pitch == n.pitch && std::abs (k.start - n.start) < 1e-3; });
            float x0 = X (n.start), x1 = std::max (x0 + 1.5f, X (n.end)), y = Y (n.pitch);
            g.setColour (on ? A (T.accent, .45 + .55 * juce::jlimit (0.0, 1.0, n.amp)) : A (T.text, .22)); g.fillRect (x0, y - 1.8f, x1 - x0, 3.6f);
        }
    }
    if (all.empty()) spaced (g, busy ? U ("LISTENING\xe2\x80\xa6") : has ? juce::String ("PRESS TRANSCRIBE") : juce::String ("DROP A WAV HERE, LOAD AUDIO OR CAPTURE"), 8, false, T.soft (.6), pr.getCentreX(), pr.getCentreY() - 5, .12f);
    spaced (g, juce::String ((int) all.size()) + " NOTES" + DOT() + juce::String ((int) kept.size()) + " KEPT (" + (nnBassOnly ? "BASS LINE" : "ALL") + ")", 7, true, T.accent, pr.getX() + 8, pr.getY() + 6, .1f, 1);
    chip (g, "nn:line", R (272, 396, 170, 24), "USE AS 808 LINE", ! kept.empty(), false, 8);
    chip (g, "nn:save", R (448, 396, 130, 24), "SAVE MIDI", false, false, 8);
    chip (g, "nn:back", R (584, 396, 130, 24), "BACK", false, false, 8);
    if (proc.statusText.isNotEmpty()) spaced (g, fit (proc.statusText, 7.5f, false, 668), 7.5f, false, T.soft (.85), 46, 428, 0, 1);
}

void KnokkinEditor::drawRollPage (juce::Graphics& g)
{
    drawBackdrop (g);
    drawPanel (g, R (24, 66, 712, 388));
    spaced (g, "EDIT ROLL", 16, true, T.text, 46, 76, .14f, 1);
    spaced (g, keyName (proc.key()).toUpperCase() + DOT() + juce::String (proc.bars()) + " BARS" + DOT() + juce::String ((int) std::round (proc.shownBpm())) + " BPM" + DOT() + "ESC BACK", 7.5f, false, T.soft (.8), 714, 84, .08f, -1);
    chip (g, "roll:knokk", R (34, 426, 90, 22), "KNOKK", false, false, 8);
    chip (g, "roll:clear", R (130, 426, 90, 22), "CLEAR", false, false, 8);
    chip (g, "roll:zoom", R (226, 426, 90, 22), "WHOLE LINE", false, false, 8);
    chip (g, "roll:midi", R (322, 426, 110, 22), "DRAG MIDI", false, false, 8);
    chip (g, "roll:back", R (636, 426, 90, 22), "BACK", false, false, 8);
    if (proc.statusText.isNotEmpty()) spaced (g, fit (proc.statusText, 7.5f, false, 190), 7.5f, false, T.soft (.85), 440, 432, 0, 1);
}

// ---------------------------------------------------------------------------------------------- mouse and keys

void KnokkinEditor::mouseMove (const juce::MouseEvent& e)
{
    mouse = toFace (e.position);
    auto id = hitAt (mouse);
    setMouseCursor (id.isNotEmpty() && id != "map" ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void KnokkinEditor::mouseExit (const juce::MouseEvent&) { mouse = { -100, -100 }; repaint(); }

static bool canDragOut (const juce::String& id) { return id == "save" || id == "audio" || id == "soundname" || id == "map" || id == "nn:save" || id == "roll:midi"; }

static const MiniDef* miniFor (const juce::String& param)
{
    for (auto& m : kMinis) if (param == m.id) return &m;
    return nullptr;
}

void KnokkinEditor::mouseDown (const juce::MouseEvent& e)
{
    mouse = toFace (e.position);
    bool right = e.mods.isPopupMenu();
    auto id = hitAt (mouse);
    dragId = {}; pressId = {}; dragStarted = false;
    if (page == bank)
    {
        // the bank stays open: only its tabs, its sounds, WEAR IT, ESC and the top bar answer
        if (id.startsWith ("tab")) { bankTab = id.substring (3).getIntValue(); repaint(); return; }
        if (id.startsWith ("item")) { auto items = sectionItems (bankTab); int j = id.substring (4).getIntValue(); if (j < (int) items.size()) selectSound (items[(size_t) j]); repaint(); return; }
        if (id == "wearit") { selectSound (sound()); proc.statusText = "Wearing " + juce::String (KnokkinProcessor::bank()[(size_t) sound()].name); repaint(); return; }
        if (id == "bankclose") { setPage (front); return; }
        if (mouse.y > 60) return;
    }
    if (id.isEmpty()) return;
    if (id.startsWith ("knob:") || id == "tail" || id == "volume" || id == "bpm" || id.startsWith ("mini:"))
    {
        juce::String param = id.startsWith ("knob:") ? id.substring (5) : id.startsWith ("mini:") ? id.substring (5) : id;
        dragId = id; dragY0 = mouse.y;
        dragV0 = param == "bpm" ? (float) proc.shownBpm() : pv (param.toRawUTF8());
        if (param != "bpm") if (auto* prm = proc.params.getParameter (param)) prm->beginChangeGesture();
        return;
    }
    if (canDragOut (id)) { pressId = id; return; }
    click (id, right);
}

void KnokkinEditor::mouseDrag (const juce::MouseEvent& e)
{
    mouse = toFace (e.position);
    if (dragId.isNotEmpty())
    {
        juce::String param = dragId.startsWith ("knob:") || dragId.startsWith ("mini:") ? dragId.substring (5) : dragId;
        float lo = 0, hi = 100;
        if (param == "volume") { lo = -24; hi = 6; }
        else if (param == "bpm") { lo = 60; hi = 200; }
        else if (auto* m = miniFor (param)) { lo = m->lo; hi = m->hi; }
        float v = juce::jlimit (lo, hi, dragV0 + (dragY0 - mouse.y) * (hi - lo) / 150.f);
        if (param == "bpm")
        {
            if (proc.isRunning()) proc.statusText = "Your DAW sets the tempo while it plays";
            else { proc.internalBpm.store (std::round (v)); proc.statusText = "Tempo " + juce::String ((int) std::round (v)) + " BPM"; }
        }
        else proc.setParam (param, param == "volume" ? std::round (v * 10) / 10 : std::round (v));
        repaint();
        return;
    }
    if (pressId.isNotEmpty() && ! dragStarted && e.getDistanceFromDragStart() > 6) { dragStarted = true; dragOut (pressId); }
}

void KnokkinEditor::mouseUp (const juce::MouseEvent& e)
{
    if (dragId.isNotEmpty())
    {
        juce::String param = dragId.startsWith ("knob:") || dragId.startsWith ("mini:") ? dragId.substring (5) : dragId;
        if (param != "bpm") if (auto* prm = proc.params.getParameter (param)) prm->endChangeGesture();
        if (param == "rolls" || param == "slide" || param == "density") proc.rewrite();
        if (param == "bpm" && proc.generated && ! proc.isRunning()) proc.rewrite();
        dragId = {};
        repaint();
        return;
    }
    if (pressId.isNotEmpty() && ! dragStarted) click (pressId, e.mods.isPopupMenu());
    pressId = {};
}

void KnokkinEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    mouse = toFace (e.position);
    int dir = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
    if (dir == 0) return;
    auto id = hitAt (mouse);
    if (id.startsWith ("knob:") || id.startsWith ("mini:"))
    {
        auto param = id.substring (5);
        auto* m = miniFor (param);
        float lo = m ? m->lo : 0, hi = m ? m->hi : 100;
        proc.setParam (param, juce::jlimit (lo, hi, pv (param.toRawUTF8()) + dir));
        if (param == "rolls" || param == "slide" || param == "density") proc.rewrite();
    }
    else if (id == "bars") proc.setBars ((int) pv ("bars") + dir);
    else if (page == themes) themePage = std::max (0, themePage - dir);
    else if (page == front && StripR.contains (mouse)) stepSound (-dir);
    repaint();
}

bool KnokkinEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (page == genres) setPage (genreBack == genres ? front : genreBack);
        else if (page == keys) setPage (deck);
        else if (page == neural) setPage (nnBack == neural ? front : nnBack);
        else setPage (front);
        return true;
    }
    if (page == front && (k.getTextCharacter() == 'n' || k.getTextCharacter() == 'N')) { click ("newline", false); return true; }
    if (page == themes && (k.getTextCharacter() == 'r' || k.getTextCharacter() == 'R')) { randomTheme(); return true; }
    return false;
}

// ---------------------------------------------------------------------------------------------- what the buttons do

void KnokkinEditor::click (const juce::String& id, bool right)
{
    int dir = right ? -1 : 1;
    if (id.startsWith ("klock:"))
    {
        int ki = id.substring (6).getIntValue();
        proc.knobLock[(size_t) ki] = ! proc.knobLock[(size_t) ki];
        proc.statusText = proc.knobLock[(size_t) ki] ? juce::String (kKnobNames[ki]) + " is locked: KNOKK keeps it at " + juce::String ((int) pv (kKnobIds[ki])) + "%"
                                                    : juce::String (kKnobNames[ki]) + " is unlocked: KNOKK will roll it";
    }
    else if (id.startsWith ("barlock:")) proc.toggleBarLock (id.substring (8).getIntValue());
    else if (id.startsWith ("fam")) { themeFamily = id.substring (3).getIntValue(); themePage = 0; }
    else if (id.startsWith ("th") && id.substring (2).containsOnly ("0123456789")) setTheme (id.substring (2).getIntValue());
    else if (id.startsWith ("genre") && id.substring (5).containsOnly ("0123456789") && id.length() > 5) proc.pickGenre (id.substring (5).getIntValue(), "");
    else if (id.startsWith ("spell") && id.length() == 6) { proc.spelling = id.getLastCharacters (1).getIntValue(); proc.statusText = "Notes spelled " + juce::String (proc.spelling == 1 ? "with sharps (#)" : proc.spelling == 2 ? "with flats (b)" : "as the key is written"); }
    else if (id.startsWith ("scale") && id.substring (5).containsOnly ("0123456789"))
    {
        proc.scaleMode = id.substring (5).getIntValue();
        if (proc.generated) proc.rewrite();
        proc.statusText = "Scale: " + keyName (proc.key()) + " - the line keeps to its notes";
    }
    else if (id.startsWith ("key") && id.contains ("_"))
    {
        bool minor = id[3] == '1'; int pc = id.fromFirstOccurrenceOf ("_", false, false).getIntValue();
        proc.setParam ("key", (float) (minor ? pc : 12 + pc));
        proc.rewrite();
        proc.statusText = "Key: " + keyName (proc.key());
        setPage (deck);
    }
    else if (id.startsWith ("fx") && id.substring (2).containsOnly ("0123456789"))
    {
        auto pid = "fx" + id.substring (2);
        proc.setParam (pid, pv (pid.toRawUTF8()) > .5f ? 0.f : 1.f);
    }
    else if (id.startsWith ("nn:")) neuralCommand (id.substring (3), right);
    else if (id.startsWith ("pat:") || id.startsWith ("grid:")) patternCommand (id, right);
    else if (id.startsWith ("det:"))
    {
        auto& nn = proc.nnSettings; auto what = id.substring (4);
        if (what == "range") { nnRange = (nnRange + dir + 4) % 4; nn.lowKey = kNnRanges[nnRange].lo; nn.highKey = kNnRanges[nnRange].hi; }
        else if (what == "sens") nn.noteSens = juce::jlimit (5.0, 95.0, nn.noteSens + 5 * dir);
        else if (what == "split") nn.splitSens = juce::jlimit (5.0, 95.0, nn.splitSens + 5 * dir);
        else if (what == "min") nn.minNoteMs = juce::jlimit (30.0, 400.0, std::round (nn.minNoteMs) + 10 * dir);
        else if (what == "keep") nnBassOnly = ! nnBassOnly;
        proc.renote();
        if (proc.hasHeard && proc.following) proc.followHeard();
        proc.statusText = "Knokk Finder: sens " + juce::String ((int) nn.noteSens) + ", split " + juce::String ((int) nn.splitSens) + ", shortest note " + juce::String ((int) nn.minNoteMs) + " ms";
    }
    else if (id == "prev808") stepSound (-1);
    else if (id == "next808") stepSound (1);
    else if (id == "soundlabel" || id == "soundname" || id == "hs:bank") setPage (bank);
    else if (id == "rnd808") randomSound();
    else if (id == "logo") proc.statusText = "KNOKKIN' by EightFold Audio" + DOT() + "8FA";
    else if (id == "size:+") stepZoom (1);
    else if (id == "size:-") stepZoom (-1);
    else if (id == "size:name") stepZoom (dir);
    else if (id == "dragon") setPage (page == deck ? front : deck);
    else if (id == "themes") setPage (page == themes ? front : themes);
    else if (id == "hs:themes") setPage (themes);
    else if (id == "hs:designer") setPage (deck);
    else if (id == "save" || id == "roll:midi" || id == "map") saveMidi();
    else if (id == "audio") saveWav();
    else if (id == "play" || id == "hs:play") togglePlay();
    else if (id == "load") loadFile();
    else if (id == "capture")
    {
        if (proc.isCapturing() || proc.captureWaiting()) proc.stopCapture();
        else proc.startCapture();
    }
    else if (id == "newline" || id == "hs:newline" || id == "pat:spin" || id == "roll:knokk") { proc.knokk (true); if (id == "roll:knokk") rollView.repaint(); }
    else if (id == "reset") { proc.resetFront(); heroKey = {}; }
    else if (id == "themeback") stepTheme (-1);
    else if (id == "themefwd") stepTheme (1);
    else if (id == "rndtheme" || id == "random") randomTheme();
    else if (id == "shuffle") randomTheme (true);
    else if (id == "themeprev") themePage = std::max (0, themePage - 1);
    else if (id == "themenext") ++themePage;
    else if (id == "fgenre" || id == "dgenre") { if (page != genres) genreBack = page; setPage (genres); }
    else if (id == "rndgenre") randomGenre();
    else if (id == "genrelock")
    {
        bool on = pv ("genrelock") < .5f;
        proc.setParam ("genrelock", on ? 1.f : 0.f);
        proc.statusText = on ? juce::String (kGenres[(int) pv ("genre")].name) + " is locked: the dice leave it alone" : juce::String ("Genre unlocked: the dice can roll it");
    }
    else if (id == "genreback") setPage (genreBack == genres ? front : genreBack);
    else if (id == "dkey") setPage (keys);
    else if (id == "len4") proc.setBars ((int) pv ("bars") - 1);
    else if (id == "len8") proc.setBars ((int) pv ("bars") + 1);
    else if (id == "bars") proc.setBars ((int) pv ("bars") + dir);
    else if (id == "generate") generate();
    else if (id == "legato") { proc.setParam ("legato", (float) (((int) pv ("legato") + dir + 3) % 3)); }
    else if (id == "dfilter") { proc.setParam ("filter", (float) (((int) pv ("filter") + dir + 5) % 5)); }
    else if (id == "loopaudio")
    {
        if (! proc.hasLoop()) proc.statusText = "No loop yet: CAPTURE or LOAD one";
        else { proc.loopOn.store (! proc.loopOn.load()); proc.statusText = proc.loopOn.load() ? "The loop plays with the line, locked to the bars" : "The loop is muted; the line keeps its bass line"; }
    }
    else if (id == "hs:paint")
    {
        proc.paint += right ? -10 : 10;
        if (proc.paint > 60) proc.paint = -60;
        if (proc.paint < -60) proc.paint = 60;
        proc.statusText = "Paint: " + juce::String (proc.paint > 0 ? "+" : "") + juce::String (proc.paint) + U ("\xc2\xb0 on ") + pluginThemes()[(size_t) proc.theme()].name;
    }
    else if (id == "hs:body")
    {
        int n = (int) carBodies().size();
        proc.body = ((proc.body < 0 ? bodyIndex() : proc.body) + (right ? n - 1 : 1)) % n;
        proc.statusText = "Body: " + carBodies()[(size_t) proc.body].name + DOT() + carBodies()[(size_t) proc.body].about;
    }
    else if (id == "editroll") { setPage (roll); proc.statusText = "Piano roll: click to add or remove, drag to move, drag the end to stretch, right-click to slide"; }
    else if (id == "follow")
    {
        if (proc.nnBusy.load()) proc.statusText = "Knokk Finder is still finding the bass line...";
        else if (! proc.hasHeard) proc.statusText = "KNOKK FINDER finds the low end of a loop: CAPTURE it or LOAD it, then KNOKK for ideas on it";
        else proc.setFollowing (! proc.following);
    }
    else if (id == "deckrandom") proc.randomDeck();
    else if (id == "decklock") { proc.deckLock = ! proc.deckLock; proc.statusText = proc.deckLock ? "Stereo deck locked: RANDOM leaves every knob and effect as it is" : "Stereo deck unlocked: RANDOM rolls it"; }
    else if (id == "roll:clear") { proc.clearLine(); rollView.repaint(); }
    else if (id == "roll:zoom") { rollView.viewLen = 0; rollView.viewT0 = 0; rollView.repaint(); }
    else if (id == "roll:back") setPage (front);
    repaint();
}

void KnokkinEditor::setTheme (int i, bool remember)
{
    i = juce::jlimit (0, (int) pluginThemes().size() - 1, i);
    proc.setParam ("theme", (float) i);
    proc.body = -1; proc.paint = 0;   // a new skin brings its own car and its own paint
    if (remember && (themeHistPos < 0 || themeHistory[(size_t) themeHistPos] != i))
    {
        themeHistory.resize ((size_t) (themeHistPos + 1));
        themeHistory.push_back (i); themeHistPos = (int) themeHistory.size() - 1;
    }
    shownTheme = i; T = paletteFor (pluginThemes()[(size_t) i]); rollView.pal = T; heroKey = {};
    proc.statusText = "Wearing " + pluginThemes()[(size_t) i].name + " (" + pluginThemes()[(size_t) i].family + ")";
    repaint();
}

void KnokkinEditor::stepTheme (int dir)
{
    int n = (int) pluginThemes().size(), hp = themeHistPos + dir;
    if (hp >= 0 && hp < (int) themeHistory.size()) { themeHistPos = hp; setTheme (themeHistory[(size_t) hp], false); }
    else
    {
        int next = ((proc.theme() + dir) % n + n) % n;
        if (dir < 0) { themeHistory.insert (themeHistory.begin(), next); themeHistPos = 0; setTheme (next, false); }
        else setTheme (next, true);
    }
    proc.statusText = juce::String (dir < 0 ? "Back" : "Forward") + " to " + pluginThemes()[(size_t) proc.theme()].name + " (" + pluginThemes()[(size_t) proc.theme()].family + ")";
}

void KnokkinEditor::randomTheme (bool family)
{
    std::vector<int> list;
    const auto& fams = themeFamilies();
    for (int i = 0; i < (int) pluginThemes().size(); ++i)
        if (! family || themeFamily <= 0 || pluginThemes()[(size_t) i].family == fams[themeFamily]) list.push_back (i);
    if (list.empty()) return;
    int pick = list[(size_t) juce::Random::getSystemRandom().nextInt ((int) list.size())];
    if (list.size() > 1 && pick == proc.theme()) pick = list[(size_t) ((std::find (list.begin(), list.end(), pick) - list.begin() + 1) % (int) list.size())];
    setTheme (pick);
    if (page == themes) themePage = (int) (std::find (list.begin(), list.end(), pick) - list.begin()) / 24;
}

void KnokkinEditor::randomGenre()
{
    if (pv ("genrelock") > .5f) { proc.statusText = juce::String (kGenres[(int) pv ("genre")].name) + " is locked: unlock the genre to roll it"; return; }
    int cur = (int) pv ("genre"), pick = juce::Random::getSystemRandom().nextInt (kNumGenres);
    if (pick == cur) pick = (pick + 1 + juce::Random::getSystemRandom().nextInt (kNumGenres - 1)) % kNumGenres;
    proc.pickGenre (pick, "Random genre - ");
}

void KnokkinEditor::selectSound (int i)
{
    proc.setParam ("sound", (float) i);
    if (! proc.isRunning()) proc.audition (24 + proc.key() % 12);
}

void KnokkinEditor::randomSound()
{
    int n = proc.soundCount(), pick = juce::Random::getSystemRandom().nextInt (n);
    if (n > 1 && pick == sound()) pick = (pick + 1 + juce::Random::getSystemRandom().nextInt (n - 1)) % n;
    selectSound (pick);
    proc.statusText = "Random 808: " + juce::String (KnokkinProcessor::bank()[(size_t) pick].name);
}

void KnokkinEditor::stepSound (int dir)
{
    auto items = sectionItems (sectionOf (sound()));
    if (items.empty()) return;
    int k = (int) (std::find (items.begin(), items.end(), sound()) - items.begin());
    selectSound (items[(size_t) (((k >= (int) items.size() ? 0 : k) + dir + (int) items.size()) % (int) items.size())]);
}

/// The deck's GENERATE (MainForm.Generate): the knobs set for the genre (unless locked), its swing, a new line, the front.
void KnokkinEditor::generate()
{
    const auto& gr = kGenres[juce::jlimit (0, kNumGenres - 1, (int) pv ("genre"))];
    if (! proc.knobLock[3]) proc.setParam ("density", (float) juce::jlimit (0.0, 100.0, std::round (gr.density * 40)));
    if (! proc.knobLock[0]) proc.setParam ("rolls", (float) juce::jlimit (0.0, 100.0, std::round (30 * gr.roll)));
    if (! proc.knobLock[1]) proc.setParam ("slide", (float) juce::jlimit (0.0, 100.0, std::round (20 * gr.slide)));
    proc.setParam ("swing", (float) gr.swing);
    proc.knokk (true);
    int rolled = 0; for (bool k : proc.knobLock) if (! k) ++rolled;
    proc.statusText = juce::String (gr.name) + " in " + keyName (proc.key()) + DOT() + juce::String (proc.bars()) + " bars" + (rolled > 0 ? ", " + juce::String (rolled) + " knob" + (rolled == 1 ? "" : "s") + " rolled" : juce::String (", knobs locked"));
    setPage (front);
}

void KnokkinEditor::togglePlay()
{
    if (proc.isRunning() && ! proc.internalPlay.load()) { proc.statusText = "Your DAW is playing: KNOKKIN' follows it"; return; }
    proc.internalPlay.store (! proc.internalPlay.load());
    proc.statusText = proc.internalPlay.load() ? "Playing the line at " + juce::String ((int) std::round (proc.shownBpm())) + " BPM" : juce::String ("Stopped");
}

void KnokkinEditor::stepZoom (int dir)
{
    int cur = (int) std::round (sc * 100), next = dir > 0 ? kSizeSteps[9] : kSizeSteps[0];
    if (dir > 0) { for (int p : kSizeSteps) if (p > cur + 1) { next = p; break; } }
    else { for (int p : kSizeSteps) if (p < cur - 1) next = p; }
    setSize ((int) std::round (W * next / 100.f), (int) std::round (H * next / 100.f));
    proc.statusText = "Size " + juce::String (next) + "%" + DOT() + juce::String (getWidth()) + " x " + juce::String (getHeight()) + DOT() + "drag the corner to fit your DAW";
}

void KnokkinEditor::saveMidi()
{
    if (proc.currentLine()->empty()) { proc.statusText = "Nothing to save yet: press KNOKK first"; return; }
    auto tmp = proc.writeMidiFile();
    chooser = std::make_unique<juce::FileChooser> ("Save the line as MIDI", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (tmp.getFileName()), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, tmp] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (tmp.copyFileTo (f.withFileExtension ("mid"))) proc.statusText = "Saved " + f.withFileExtension ("mid").getFileName() + " (or drag MIDI straight onto a track)";
        repaint();
    });
}

void KnokkinEditor::saveWav()
{
    if (proc.currentLine()->empty()) { proc.statusText = "Nothing to save yet: press KNOKK first"; return; }
    auto tmp = proc.writeWavFile();
    chooser = std::make_unique<juce::FileChooser> ("Save the line as WAV", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (tmp.getFileName()), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, tmp] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (tmp.copyFileTo (f.withFileExtension ("wav"))) proc.statusText = "Saved " + f.withFileExtension ("wav").getFileName() + " (or drag WAV straight onto a track)";
        repaint();
    });
}

void KnokkinEditor::loadFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a loop or a MIDI file", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        filesDropped ({ f.getFullPathName() }, 0, 0);
    });
}

void KnokkinEditor::dragOut (const juce::String& id)
{
    juce::File f;
    if (id == "save" || id == "map" || id == "roll:midi" || id == "audio")
    {
        if (proc.currentLine()->empty()) { proc.statusText = "Nothing to drag yet: press KNOKK first"; repaint(); return; }
        f = id == "audio" ? proc.writeWavFile() : proc.writeMidiFile();
    }
    else if (id == "soundname") f = proc.writeSoundFile();
    else if (id == "nn:save")
    {
        if (proc.neuralNotes (nnBassOnly).empty()) { proc.statusText = "Nothing transcribed yet"; repaint(); return; }
        f = proc.writeNeuralMidi (nnBassOnly);
    }
    if (! f.existsAsFile()) return;
    proc.statusText = "Dragging " + f.getFileName() + " - drop it on a track";
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragStarted = false; });
}

void KnokkinEditor::neuralCommand (const juce::String& id, bool back)
{
    int dir = back ? -1 : 1;
    auto& nn = proc.nnSettings;
    if (id == "load") { nnBack = nnBack == neural ? front : nnBack; loadFile(); }
    else if (id == "loop")
    {
        if (proc.currentLine()->empty()) { proc.statusText = "No loop yet: press KNOKK or LOAD a loop first"; return; }
        auto f = proc.writeWavFile();
        if (proc.loadAudioFile (f)) { proc.nnSourceName = "My loop"; proc.transcribe(); }
    }
    else if (id == "sens") nn.noteSens = juce::jlimit (5.0, 95.0, nn.noteSens + 5 * dir);
    else if (id == "split") nn.splitSens = juce::jlimit (5.0, 95.0, nn.splitSens + 5 * dir);
    else if (id == "min") nn.minNoteMs = juce::jlimit (30.0, 400.0, std::round (nn.minNoteMs) + 10 * dir);
    else if (id == "range") { nnRange = (nnRange + dir + 4) % 4; nn.lowKey = kNnRanges[nnRange].lo; nn.highKey = kNnRanges[nnRange].hi; }
    else if (id == "keep") nnBassOnly = ! nnBassOnly;
    else if (id == "go") { if (proc.nnBusy.load()) proc.cancelTranscribe(); else if (! proc.nnHasSource()) proc.statusText = "Nothing to transcribe: CAPTURE, LOAD AUDIO or drop a WAV here"; else proc.transcribe(); }
    else if (id == "line") { proc.neuralToLine (nnBassOnly); }
    else if (id == "save")
    {
        if (proc.neuralNotes (nnBassOnly).empty()) { proc.statusText = "Nothing transcribed yet"; return; }
        auto tmp = proc.writeNeuralMidi (nnBassOnly);
        chooser = std::make_unique<juce::FileChooser> ("Save the notes as MIDI", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (tmp.getFileName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, tmp] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f != juce::File() && tmp.copyFileTo (f.withFileExtension ("mid"))) proc.statusText = "Saved " + f.withFileExtension ("mid").getFileName();
            repaint();
        });
    }
    else if (id == "back") setPage (nnBack == neural ? front : nnBack);
    if (id == "sens" || id == "split" || id == "min" || id == "range" || id == "keep") proc.renote();
}

void KnokkinEditor::patternCommand (const juce::String& id, bool back)
{
    int dir = back ? -1 : 1;
    if (id == "pat:kits")
    {
        if (back)
        {
            // right-click: add a folder of MIDI packs
            chooser = std::make_unique<juce::FileChooser> ("Add a folder of 808 / bass MIDI patterns", juce::File(), "*");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.isDirectory()) { knokk::KitLibrary::get().addFolder (f); proc.statusText = "Reading the MIDI patterns in " + f.getFileName() + "..."; }
                repaint();
            });
            return;
        }
        knokk::KitLibrary::get().ensureLoaded();
        proc.patMode = 3;
        proc.generated = true; proc.knokk (true);
        if (proc.lastKit.isEmpty()) proc.statusText = proc.patternStatus();
        return;
    }
    if (id == "pat:creative") proc.patMode = 0;
    else if (id == "pat:complex") proc.patMode = 1;
    else if (id == "pat:sub") { if (proc.patMode == 2) proc.subStyle = (proc.subStyle + dir + 5) % 5; proc.patMode = 2; }
    else if (id == "pat:follow")
    {
        if (! proc.hasHeard || proc.heardLine == nullptr) { proc.statusText = "FOLLOW BASS needs a CAPTURE or a LOADed loop: Knokk Finder finds its bass line"; return; }
        proc.setLine (std::make_shared<knokk::Line> (*proc.heardLine)); proc.generated = false;
        proc.statusText = "The exact bass line Knokk Finder heard - KNOKK writes new ideas on it"; return;
    }
    else if (id == "grid:quant") proc.quantIndex = (proc.quantIndex + dir + 5) % 5;
    else if (id == "grid:octdown") proc.octShift = std::max (-2, proc.octShift - 1);
    else if (id == "grid:octup") proc.octShift = std::min (2, proc.octShift + 1);
    else if (id == "grid:low") proc.rangeLow = juce::jlimit (12, proc.rangeHigh - 11, proc.rangeLow + dir);
    else if (id == "grid:high") proc.rangeHigh = juce::jlimit (proc.rangeLow + 11, 60, proc.rangeHigh + dir);
    else if (id == "grid:names") { proc.nameStyle = (proc.nameStyle + dir + 3) % 3; repaint(); return; }
    if (proc.generated) proc.rewrite(); else if (! proc.currentLine()->empty() || true) { proc.generated = true; proc.rewrite(); }
    proc.statusText = proc.patternStatus();
}

bool KnokkinEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;mid;midi")) return true;
    return false;
}

void KnokkinEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::File f (files[0]);
    if (f.hasFileExtension ("mid;midi")) importMidi (f);
    else proc.loadAudioFile (f);   // the bass engine listens; the line follows when it's done
    repaint();
}

/// A MIDI file: the whole file becomes the line (its lowest voice, in the 808 register).
void KnokkinEditor::importMidi (const juce::File& f)
{
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    if (! in.openedOk() || ! mf.readFrom (in)) { proc.statusText = "Couldn't read " + f.getFileName(); return; }
    mf.convertTimestampTicksToSeconds();
    std::vector<knokk::NeuralNote> notes;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t)); seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* e = seq.getEventPointer (i);
            if (! e->message.isNoteOn()) continue;
            double end = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() : e->message.getTimeStamp() + 0.25;
            notes.push_back ({ e->message.getTimeStamp(), end, e->message.getNoteNumber(), e->message.getVelocity() / 127.0 });
        }
    }
    if (notes.empty()) { proc.statusText = f.getFileName() + " has no notes"; return; }
    double bpm = proc.shownBpm();
    { juce::MidiMessageSequence tempos; mf.findAllTempoEvents (tempos); if (tempos.getNumEvents() > 0) bpm = 60.0 / tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote(); }
    if (bpm < 40 || bpm > 240) bpm = proc.shownBpm();
    proc.findFromMidi (notes, bpm, f.getFileNameWithoutExtension());   // Knokk Finder reads its low end and builds ideas on it
}
