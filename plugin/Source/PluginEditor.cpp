#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour kBg (0xff050506), kInk (0xff0e0f12), kPanel (0xff121318), kEdge (0xff2f323b), kText (0xffdbdcde),
                   kDim (0xff94959f), kAccent (0xffff3030), kDeep (0xffa3081c), kBrass (0xfff5b53d), kTrack (0xff32343b);

juce::Colour themeAccent (const KnokkinProcessor& p) { return pluginThemes()[(size_t) p.theme()].accent; }

juce::Font font (float size, bool bold = false)
{
   #if JUCE_MAC
    // macOS has no Segoe UI; Helvetica Neue runs wider, so it is set a little smaller to keep every label on one line
    return juce::Font (juce::FontOptions ("Helvetica Neue", size * 0.9f, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions ("Segoe UI", size, bold ? juce::Font::bold : juce::Font::plain));
   #endif
}

void spaced (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, bool bold, juce::Colour c, juce::Justification j)
{
    g.setColour (c);
    juce::AttributedString a; a.setJustification (j);
       #if JUCE_MAC
    a.append (s, font (size, bold).withExtraKerningFactor (0.06f), c);
   #else
    a.append (s, font (size, bold).withExtraKerningFactor (0.12f), c);
   #endif
    a.draw (g, r);
}
}

// ---------------------------------------------------------------------------------------------- look

KnokkLook::KnokkLook()
{
    setColour (juce::ComboBox::backgroundColourId, kInk);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::outlineColourId, kEdge);
    setColour (juce::ComboBox::arrowColourId, kDim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff121318));
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffff3030).withAlpha (0.35f));
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, kText);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffff3030));
    setColour (juce::ToggleButton::tickDisabledColourId, kDim);
}

void KnokkLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto kAccent = accent;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    float rad = std::min (r.getWidth(), r.getHeight()) / 2, cx = r.getCentreX(), cy = r.getCentreY();
    juce::Path track; track.addCentredArc (cx, cy, rad, rad, 0, start, end, true);
    g.setColour (kTrack); g.strokePath (track, juce::PathStrokeType (rad * .16f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    float a = start + pos * (end - start);
    if (pos > 0.002f)
    {
        juce::Path lit; lit.addCentredArc (cx, cy, rad, rad, 0, start, a, true);
        g.setColour (kAccent.withAlpha (0.22f)); g.strokePath (lit, juce::PathStrokeType (rad * .42f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (kAccent); g.strokePath (lit, juce::PathStrokeType (rad * .14f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    float body = rad * .72f;
    juce::ColourGradient cg (juce::Colour (0xff3a3c44), cx - body * .4f, cy - body * .5f, juce::Colour (0xff0b0c0f), cx + body, cy + body, true);
    g.setGradientFill (cg); g.fillEllipse (cx - body, cy - body, body * 2, body * 2);
    g.setColour (juce::Colour (0xff484a54)); g.drawEllipse (cx - body, cy - body, body * 2, body * 2, 1);
    juce::String txt = s.getName() == "Volume" ? juce::String (s.getValue(), 1) + " dB" : juce::String ((int) std::round (s.getValue())) + "%";
    g.setColour (kAccent); g.setFont (font (rad * .42f, true));
    g.drawText (txt, juce::Rectangle<float> (cx - body, cy - body * .5f, body * 2, body).toNearestInt(), juce::Justification::centred);
}

void KnokkLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto kAccent = accent;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    bool on = b.getToggleState();
    if (b.getProperties().contains ("gold"))
    {
        juce::ColourGradient cg (juce::Colour (0xffe9d2a4).brighter (over ? .08f : 0), r.getX(), r.getY(), juce::Colour (0xffa98a54), r.getX(), r.getBottom(), false);
        g.setGradientFill (cg); g.fillRoundedRectangle (r, 7);
        g.setColour (juce::Colour (0xfff3e2bd).withAlpha (down ? 1.0f : .75f)); g.drawRoundedRectangle (r, 7, 1.2f);
        return;
    }
    g.setColour (on ? kAccent.withAlpha (0.22f) : over ? kAccent.withAlpha (0.12f) : juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 7);
    g.setColour (on || over ? kAccent : kAccent.withAlpha (0.45f)); g.drawRoundedRectangle (r, 7, 1.1f);
}

void KnokkLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto kAccent = accent;
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.62f)); g.fillRoundedRectangle (r, 7);
    g.setColour (c.isMouseOver (true) ? kAccent : kAccent.withAlpha (0.5f)); g.drawRoundedRectangle (r, 7, 1.1f);
    juce::Path arrow; float ax = (float) w - 14, ay = (float) h * .5f;
    arrow.startNewSubPath (ax - 4, ay - 2); arrow.lineTo (ax, ay + 2); arrow.lineTo (ax + 4, ay - 2);
    g.setColour (kText.withAlpha (0.8f)); g.strokePath (arrow, juce::PathStrokeType (1.4f));
}

juce::Font KnokkLook::getComboBoxFont (juce::ComboBox&) { return font (13, true); }
juce::Font KnokkLook::getTextButtonFont (juce::TextButton& b, int) { return font (b.getProperties().contains ("big") ? 19.0f : 12.0f, true); }

// ---------------------------------------------------------------------------------------------- line

void LineView::paint (juce::Graphics& g)
{
    const auto kAccent = themeAccent (proc);
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
    g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
    spaced (g, "KNOKKIN' LINE", { r.getX() + 10, r.getY() + 6, 200, 14 }, 10, true, kAccent, juce::Justification::left);
    auto ln = proc.currentLine();
    int key = (int) proc.params.getRawParameterValue ("key")->load();
    int bars = std::max (1, ln->ticks / knokk::TPB);
    spaced (g, KnokkinProcessor::keyNames()[key].toUpperCase() + "  -  " + juce::String (bars) + " BARS", { r.getRight() - 128, r.getY() + 6, 118, 14 }, 9, false, kDim, juce::Justification::right);
    auto area = grid();
    int lo = LineView::lo, hi = LineView::hi;
    // the 16th-note steps and the notes C and the key's root, faintly
    g.setColour (kText.withAlpha (0.03f));
    for (int n = lo; n <= hi; ++n) if (n % 12 == key % 12) g.drawHorizontalLine ((int) (area.getBottom() - (n - lo) * area.getHeight() / (float) (hi - lo)), area.getX(), area.getRight());
    auto X = [&] (double t) { return area.getX() + (float) (t / ln->ticks) * area.getWidth(); };
    auto Y = [&] (int n) { return area.getBottom() - (n - lo) * area.getHeight() / (float) (hi - lo); };
    int every = 1; while (area.getWidth() / bars * every < 26) every *= 2;
    for (int b = 0; b <= bars; ++b)
    {
        float x = X (b * (double) knokk::TPB);
        g.setColour (kText.withAlpha (b % every == 0 ? 0.10f : 0.04f)); g.drawVerticalLine ((int) x, area.getY(), area.getBottom() + 4);
        if (b < bars && b % every == 0) { g.setColour (kDim); g.setFont (font (10)); g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 3, area.getBottom() + 1, 24, 13).toNearestInt(), juce::Justification::left); }
    }
    if (ln->empty())
    {
        spaced (g, "EMPTY - PRESS KNOKK, CLICK HERE TO DRAW STOPS, OR PLAY YOUR DAW", area, 11, false, kDim, juce::Justification::centred);
        return;
    }
    spaced (g, "CLICK ADD/REMOVE  DRAG MOVE  RIGHT SLIDE", { r.getX() + 104, r.getY() + 6, 200, 14 }, 7.5f, false, kDim.withAlpha (0.8f), juce::Justification::left);
    juce::Path rail, slides;
    int prev = -1;
    for (int t = 0; t < ln->ticks; ++t)
    {
        int n = ln->notes[(size_t) t]; if (n == 0) continue;
        float x0 = X (t), x1 = X (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t]))) - 1;
        rail.startNewSubPath (x0, Y (n)); rail.lineTo (std::max (x0 + 1, x1), Y (n));
        if (prev >= 0 && (ln->flags[(size_t) t] & 1)) { slides.startNewSubPath (X (prev), Y (ln->notes[(size_t) prev])); slides.lineTo (x0, Y (n)); }
        prev = t;
    }
    g.setColour (kAccent.withAlpha (0.18f)); g.strokePath (rail, juce::PathStrokeType (7, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kAccent.brighter (0.25f)); g.strokePath (rail, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    float dl[] = { 2, 3 }; juce::Path dashed; juce::PathStrokeType (1.4f).createDashedStroke (dashed, slides, dl, 2);
    g.setColour (kAccent.withAlpha (0.85f)); g.fillPath (dashed);
    if (proc.isRunning() && proc.params.getRawParameterValue ("pattern")->load() > 0.5f)
    {
        float px = X (proc.playTick());
        g.setColour (kText.withAlpha (0.7f)); g.drawVerticalLine ((int) px, area.getY() - 4, area.getBottom() + 2);
    }
}

juce::Rectangle<float> LineView::grid() const { return getLocalBounds().toFloat().reduced (10).withTrimmedTop (18).withTrimmedBottom (14); }

int LineView::tickAt (float x) const
{
    auto ln = proc.currentLine(); auto a = grid();
    int t = (int) std::floor ((x - a.getX()) / a.getWidth() * ln->ticks / 6.0) * 6;   // the 16th grid
    return juce::jlimit (0, ln->ticks - 6, t);
}

int LineView::noteAt (float y) const
{
    auto a = grid();
    return juce::jlimit (lo + 1, hi - 1, (int) std::round (lo + (a.getBottom() - y) / a.getHeight() * (hi - lo)));
}

void LineView::mouseDown (const juce::MouseEvent& e)
{
    auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
    int t = tickAt ((float) e.x);
    // the stop under the mouse: one starting in this step
    int hitT = -1; for (int k = t; k < t + 6 && k < ln->ticks; ++k) if (ln->notes[(size_t) k]) { hitT = k; break; }
    moved = addedNow = false; dragTick = -1;
    if (e.mods.isPopupMenu())
    {
        if (hitT >= 0) { ln->flags[(size_t) hitT] ^= 1; proc.setLine (ln); proc.statusText = (ln->flags[(size_t) hitT] & 1) ? "That stop slides in now" : "That stop no longer slides"; }
        repaint(); return;
    }
    if (hitT < 0)
    {
        int n = noteAt ((float) e.y);
        ln->notes[(size_t) t] = (uint8_t) n; ln->flags[(size_t) t] = 0;
        proc.setLine (ln); proc.audition (n);
        hitT = t; addedNow = true;
        proc.statusText = juce::String ("Added ") + knokk::noteName (n) + juce::String (n / 12 - 1) + " at bar " + juce::String (t / knokk::TPB + 1);
    }
    dragTick = hitT; dragStartNote = ln->notes[(size_t) hitT]; dragY0 = (float) e.y;
    repaint();
}

void LineView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTick < 0) return;
    int n = juce::jlimit (lo + 1, hi - 1, dragStartNote + (int) std::round ((dragY0 - e.y) / grid().getHeight() * (hi - lo)));
    auto cur = proc.currentLine();
    if (dragTick >= cur->ticks || cur->notes[(size_t) dragTick] == n) return;
    auto ln = std::make_shared<knokk::Line> (*cur);
    ln->notes[(size_t) dragTick] = (uint8_t) n; proc.setLine (ln); moved = true;
    proc.statusText = juce::String ("Moved to ") + knokk::noteName (n) + juce::String (n / 12 - 1);
    repaint();
}

void LineView::mouseUp (const juce::MouseEvent&)
{
    if (dragTick >= 0 && ! moved && ! addedNow)
    {
        auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
        if (dragTick < ln->ticks) { ln->notes[(size_t) dragTick] = 0; ln->flags[(size_t) dragTick] = 0; proc.setLine (ln); proc.statusText = "Removed a stop"; }
    }
    else if (moved) proc.audition (proc.currentLine()->notes[(size_t) dragTick]);
    dragTick = -1; repaint();
}

// ---------------------------------------------------------------------------------------------- drag

void DragMidi::paint (juce::Graphics& g)
{
    const auto kAccent = themeAccent (proc);
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    bool hv = isMouseOver();
    g.setColour (hv ? kAccent.withAlpha (0.2f) : juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 7);
    float dl[] = { 4, 3 }; juce::Path p; p.addRoundedRectangle (r.reduced (1), 7);
    juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, p, dl, 2);
    g.setColour (kAccent.withAlpha (hv ? 1.0f : 0.6f)); g.fillPath (d);
    spaced (g, "DRAG MIDI", r.withTrimmedBottom (r.getHeight() * .42f), 13, true, kText, juce::Justification::centredBottom);
    spaced (g, "INTO YOUR DAW", r.withTrimmedTop (r.getHeight() * .58f), 9, false, kDim, juce::Justification::centredTop);
}

void DragMidi::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    if (proc.currentLine()->empty()) { proc.statusText = "Nothing to drag yet: press KNOKK first"; return; }
    dragging = true;
    auto f = proc.writeMidiFile();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

// ---------------------------------------------------------------------------------------------- editor

KnokkinEditor::KnokkinEditor (KnokkinProcessor& p) : AudioProcessorEditor (&p), proc (p), lineView (p), dragMidi (p)
{
    setLookAndFeel (&look);
    stage = juce::ImageCache::getFromMemory (BinaryData::stage_jpg, BinaryData::stage_jpgSize);
    const char* names[] = { "Rolls", "Slide", "Drive", "Density", "Tail", "Volume" };
    for (int i = 0; i < 6; ++i)
    {
        auto* s = knobs.add (new juce::Slider (names[i]));
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (s);
        knobAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.params, knobIds[i], *s));
    }
    for (int i = 0; i < kNumGenres; ++i) genreBox.addItem (juce::String (kGenres[i].name).toUpperCase(), i + 1);
    keyBox.addItemList (KnokkinProcessor::keyNames(), 1);
    for (int i = 0; i < 7; ++i) barsBox.addItem (juce::String (KnokkinProcessor::barChoices[i]) + (i == 0 ? " BAR" : " BARS"), i + 1);
    genreAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, "genre", genreBox);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, "key", keyBox);
    barsAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, "bars", barsBox);
    patternAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "pattern", patternBtn);
    lockAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "genrelock", lockBtn);
    for (auto* c : { &genreBox, &keyBox, &barsBox, &soundBox }) addAndMakeVisible (c);
    for (auto* b : { &knokkBtn, &playBtn, &clearBtn, &genreDice, &soundDice, &prevBtn, &nextBtn }) addAndMakeVisible (b);
    addAndMakeVisible (patternBtn); addAndMakeVisible (lockBtn);
    addAndMakeVisible (lineView); addAndMakeVisible (dragMidi);
    knokkBtn.getProperties().set ("gold", true); knokkBtn.getProperties().set ("big", true);
    knokkBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff141008));
    knokkBtn.onClick = [this] { proc.knokk(); repaint(); };
    clearBtn.onClick = [this] { proc.clearLine(); repaint(); };
    playBtn.setClickingTogglesState (true);
    playBtn.onClick = [this] { proc.internalPlay.store (playBtn.getToggleState()); playBtn.setButtonText (playBtn.getToggleState() ? "STOP" : "PLAY"); };
    genreDice.onClick = [this] { randomGenre(); };
    soundDice.onClick = [this] { randomSound(); };
    prevBtn.onClick = [this] { stepSound (-1); };
    nextBtn.onClick = [this] { stepSound (1); };
    genreBox.onChange = [this] { repaint(); };
    {
        juce::String fam; int id = 1;
        for (auto& t : pluginThemes())
        {
            if (t.family != fam) { fam = t.family; themeBox.addSectionHeading (fam.toUpperCase()); }
            themeBox.addItem (t.name.toUpperCase(), id++);
        }
    }
    themeBox.onChange = [this] { int i = themeBox.getSelectedItemIndex(); if (i >= 0 && i != proc.theme()) setTheme (i); };
    themeBack.onClick = [this] { stepTheme (-1); };
    themeFwd.onClick = [this] { stepTheme (1); };
    themeDice.onClick = [this]
    {
        int n = (int) pluginThemes().size(), pick = juce::Random::getSystemRandom().nextInt (n);
        if (n > 1 && pick == proc.theme()) pick = (pick + 1) % n;
        setTheme (pick);
    };
    for (auto* b : { &themeBack, &themeFwd, &themeDice }) addAndMakeVisible (b);
    addAndMakeVisible (themeBox);
    for (int s = 0; s < 5; ++s)
    {
        auto* b = sectionBtns.add (new juce::TextButton (knokk::sectionNames()[(size_t) s] == "SUB" ? "SUBS" : knokk::sectionNames()[(size_t) s]));
        b->setClickingTogglesState (false);
        b->onClick = [this, s] { pickSection (s); };
        addAndMakeVisible (b);
    }
    soundBox.onChange = [this]
    {
        int i = soundBox.getSelectedItemIndex();
        if (i < 0 || i >= (int) sectionItems.size()) return;
        int idx = sectionItems[(size_t) i];
        if (auto* prm = proc.params.getParameter ("sound")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) idx));
        proc.audition ((int) std::round (KnokkinProcessor::bank()[(size_t) idx].root) + 5);
    };
    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    auto& cat = KnokkinProcessor::bank()[(size_t) cur].category;
    for (int s = 0; s < 5; ++s) if (knokk::sectionNames()[(size_t) s] == cat) section = s;
    fillSounds();
    setTheme (proc.theme(), true);
    setResizable (true, true);
    setResizeLimits (800, 512, 1500, 960);
    getConstrainer()->setFixedAspectRatio (1000.0 / 640.0);
    setSize (1000, 640);
    startTimerHz (30);
}

KnokkinEditor::~KnokkinEditor() { setLookAndFeel (nullptr); }

juce::Colour KnokkinEditor::accent() const { return pluginThemes()[(size_t) proc.theme()].accent; }

/// Wear theme i: its street and car on the stage, its colour on every knob and rim. BACK and FORWARD walk the themes
/// worn in this session, like the desktop's front.
void KnokkinEditor::setTheme (int i, bool remember)
{
    i = juce::jlimit (0, (int) pluginThemes().size() - 1, i);
    if (auto* prm = proc.params.getParameter ("theme")) if ((int) proc.params.getRawParameterValue ("theme")->load() != i) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
    if (remember && (themeHistPos < 0 || themeHistory[(size_t) themeHistPos] != i))
    {
        themeHistory.resize ((size_t) (themeHistPos + 1));
        themeHistory.push_back (i); themeHistPos = (int) themeHistory.size() - 1;
    }
    auto img = themeImage (i);
    stage = img.isValid() ? img : juce::ImageCache::getFromMemory (BinaryData::stage_jpg, BinaryData::stage_jpgSize);
    look.accent = pluginThemes()[(size_t) i].accent;
    themeBox.setSelectedItemIndex (i, juce::dontSendNotification);
    shownTheme = i;
    proc.statusText = "Wearing " + pluginThemes()[(size_t) i].name + " (" + pluginThemes()[(size_t) i].family + ")";
    repaint();
}

void KnokkinEditor::stepTheme (int dir)
{
    int hp = themeHistPos + dir, n = (int) pluginThemes().size();
    if (hp >= 0 && hp < (int) themeHistory.size()) { themeHistPos = hp; setTheme (themeHistory[(size_t) hp], false); return; }
    int next = ((proc.theme() + dir) % n + n) % n;
    if (dir < 0) { themeHistory.insert (themeHistory.begin(), next); themeHistPos = 0; setTheme (next, false); }
    else setTheme (next, true);
}

void KnokkinEditor::fillSounds()
{
    sectionItems.clear(); soundBox.clear (juce::dontSendNotification);
    const auto& b = KnokkinProcessor::bank();
    for (int i = 0; i < (int) b.size(); ++i) if (b[(size_t) i].category == knokk::sectionNames()[(size_t) section]) { sectionItems.push_back (i); soundBox.addItem (b[(size_t) i].name, (int) sectionItems.size()); }
    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    auto it = std::find (sectionItems.begin(), sectionItems.end(), cur);
    if (it != sectionItems.end()) soundBox.setSelectedItemIndex ((int) (it - sectionItems.begin()), juce::dontSendNotification);
    else soundBox.setText (juce::String (sectionItems.size()) + " SOUNDS - PICK ONE", juce::dontSendNotification);
    for (int s = 0; s < sectionBtns.size(); ++s) sectionBtns[s]->setToggleState (s == section, juce::dontSendNotification);
    lastSound = cur;
}

void KnokkinEditor::pickSection (int s) { section = s; fillSounds(); }

void KnokkinEditor::stepSound (int dir)
{
    if (sectionItems.empty()) return;
    int i = soundBox.getSelectedItemIndex();
    i = i < 0 ? 0 : (i + dir + (int) sectionItems.size()) % (int) sectionItems.size();
    soundBox.setSelectedItemIndex (i, juce::sendNotification);
}

void KnokkinEditor::randomSound()
{
    if (sectionItems.empty()) return;
    soundBox.setSelectedItemIndex (juce::Random::getSystemRandom().nextInt ((int) sectionItems.size()), juce::sendNotification);
}

void KnokkinEditor::randomGenre()
{
    if (proc.params.getRawParameterValue ("genrelock")->load() > 0.5f) { proc.statusText = "The genre is locked: unlock it to roll"; repaint(); return; }
    int g = juce::Random::getSystemRandom().nextInt (kNumGenres);
    if (auto* prm = proc.params.getParameter ("genre")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) g));
    proc.statusText = juce::String ("Random genre: ") + kGenres[g].name;
    repaint();
}

void KnokkinEditor::timerCallback()
{
    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    if (cur != lastSound)
    {
        auto& cat = KnokkinProcessor::bank()[(size_t) cur].category;
        for (int s = 0; s < 5; ++s) if (knokk::sectionNames()[(size_t) s] == cat) section = s;
        fillSounds();
    }
    if (proc.theme() != shownTheme) setTheme (proc.theme(), true);   // the DAW changed it (automation, a preset)
    lineView.repaint();
    repaint (getLocalBounds().removeFromTop (64));
    repaint (juce::Rectangle<int> (10, 340, 600, 50));
}

void KnokkinEditor::paint (juce::Graphics& g)
{
    const auto kAccent = accent();
    float k = getWidth() / 1000.0f;
    g.addTransform (juce::AffineTransform::scale (k));
    g.fillAll (kBg);
    // header: the 8FA badge and the name, the sound picker on the right
    juce::Rectangle<float> badge (20, 10, 42, 42);
    juce::Path hex; for (int i = 0; i < 6; ++i) { float a = juce::MathConstants<float>::pi / 3 * i - juce::MathConstants<float>::pi / 2; auto pt = badge.getCentre() + juce::Point<float> (std::cos (a), std::sin (a)) * 20; i == 0 ? hex.startNewSubPath (pt) : hex.lineTo (pt); } hex.closeSubPath();
    g.setColour (kInk); g.fillPath (hex); g.setColour (kAccent); g.strokePath (hex, juce::PathStrokeType (2));
    spaced (g, "8FA", badge, 13, true, kText, juce::Justification::centred);
    spaced (g, "KNOKKIN'", { 72, 8, 260, 30 }, 26, true, kText, juce::Justification::left);
    spaced (g, "EIGHTFOLD AUDIO  -  808 BASS ENGINE", { 74, 38, 300, 14 }, 9.5f, false, kAccent.withAlpha (0.85f), juce::Justification::left);
    const auto& b = KnokkinProcessor::bank();
    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    spaced (g, juce::String (b[(size_t) cur].category) + "  -  " + juce::String (b.size()) + " SOUNDS IN THE KNOKK BANK", { 430, 4, 300, 12 }, 9, true, kAccent.withAlpha (0.85f), juce::Justification::left);
    // the meter: a thin bar that jumps with the 808
    float m = juce::jlimit (0.0f, 1.0f, proc.meter());
    g.setColour (kTrack); g.fillRoundedRectangle ({ 382, 14, 6, 38 }, 3);
    g.setColour (kAccent); g.fillRoundedRectangle ({ 382, 14 + 38 * (1 - m), 6, 38 * m }, 3);

    // the stage: the car on its street
    juce::Rectangle<float> st (10, 64, 980, 330);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (st, 10); g.reduceClipRegion (clip);
        if (stage.isValid())
        {
            float s = std::max (st.getWidth() / stage.getWidth(), st.getHeight() / stage.getHeight());
            float dw = stage.getWidth() * s, dh = stage.getHeight() * s;
            g.drawImage (stage, { st.getCentreX() - dw / 2, st.getY() + (st.getHeight() - dh) / 2, dw, dh });
        }
        juce::ColourGradient top (juce::Colours::black.withAlpha (0.65f), 0, st.getY(), juce::Colours::transparentBlack, 0, st.getY() + 120, false);
        g.setGradientFill (top); g.fillRect (st.withHeight (120));
        juce::ColourGradient bot (juce::Colours::transparentBlack, 0, st.getBottom() - 70, kBg.withAlpha (0.9f), 0, st.getBottom(), false);
        g.setGradientFill (bot); g.fillRect (st.withTrimmedTop (st.getHeight() - 70));
    }
    const auto& th = pluginThemes()[(size_t) proc.theme()];
    spaced (g, th.car, { 30, 74, 360, 26 }, 22, true, juce::Colour (0xfff2f3f5), juce::Justification::left);
    spaced (g, th.about.toUpperCase() + "  -  PARKED: " + th.place, { 31, 100, 520, 14 }, 10, false, juce::Colour (0xffb9bcc4), juce::Justification::left);
    spaced (g, "THEME", { 31, 118, 60, 14 }, 9, true, kAccent, juce::Justification::left);
    // the genre's tempo lesson under the genre controls
    int gi = juce::jlimit (0, kNumGenres - 1, proc.genre());
    const auto& gr = kGenres[gi];
    double bpm = proc.tempo();
    bool in = bpm >= gr.lo && bpm <= gr.hi;
    juce::Rectangle<float> tip (600, 136, 380, 18);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (tip, 7);
    spaced (g, juce::String (gr.name).toUpperCase() + " USUALLY RUNS " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM  -  NOW " + juce::String ((int) std::round (bpm)),
            tip.reduced (8, 0), 10, true, in ? kText : juce::Colour (0xffffb070), juce::Justification::right);
    juce::Rectangle<float> les (560, 158, 420, 34);
    g.setColour (juce::Colours::black.withAlpha (0.42f)); g.fillRoundedRectangle (les, 7);
    g.setColour (kText.withAlpha (0.85f)); g.setFont (font (11));
    g.drawFittedText (gr.lesson, les.reduced (8, 3).toNearestInt(), juce::Justification::centredRight, 2);
    // the status line
    if (proc.statusText.isNotEmpty())
    {
        juce::Rectangle<float> sr (20, 352, 560, 20);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (sr, 7);
        g.setColour (juce::Colour (0xffd4d6db)); g.setFont (font (12)); g.drawText (proc.statusText, sr.reduced (9, 0).toNearestInt(), juce::Justification::left);
    }

    // the panel under the car
    juce::Rectangle<float> pn (10, 404, 980, 226);
    juce::ColourGradient pg (kPanel, 0, pn.getY(), juce::Colour (0xff0b0c0f), 0, pn.getBottom(), false);
    g.setGradientFill (pg); g.fillRoundedRectangle (pn, 10);
    g.setColour (kText.withAlpha (0.14f)); g.drawRoundedRectangle (pn.reduced (0.5f), 10, 1);
    const char* labels[] = { "ROLLS", "SLIDE", "DRIVE", "DENSITY", "TAIL", "VOLUME" };
    for (int i = 0; i < 6; ++i)
    {
        int col = i % 3, row = i / 3;
        spaced (g, labels[i], { 24.0f + col * 86, 492.0f + row * 104, 80, 14 }, 10, true, kDim, juce::Justification::centred);
    }
    spaced (g, juce::String ("IN TIME WITH YOUR DAW  -  ") + (proc.isRunning() ? juce::String ((int) std::round (bpm)) + " BPM" : "STOPPED"),
            { 746, 606, 236, 14 }, 9, false, proc.isRunning() ? kAccent : kDim, juce::Justification::left);
}

void KnokkinEditor::resized()
{
    float k = getWidth() / 1000.0f;
    auto S = [k] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt(); };
    for (int s = 0; s < sectionBtns.size(); ++s) sectionBtns[s]->setBounds (S (430.0f + s * 70, 18, 66, 20));
    prevBtn.setBounds (S (430, 40, 26, 20)); soundBox.setBounds (S (460, 40, 236, 20)); nextBtn.setBounds (S (700, 40, 26, 20)); soundDice.setBounds (S (730, 40, 26, 20));
    themeBack.setBounds (S (30, 134, 28, 26)); themeBox.setBounds (S (62, 134, 230, 26)); themeFwd.setBounds (S (296, 134, 28, 26)); themeDice.setBounds (S (328, 134, 76, 26));
    genreBox.setBounds (S (600, 74, 250, 28)); genreDice.setBounds (S (856, 74, 30, 28)); lockBtn.setBounds (S (890, 74, 90, 28));
    keyBox.setBounds (S (720, 106, 140, 24)); barsBox.setBounds (S (864, 106, 116, 24));
    for (int i = 0; i < 6; ++i) { int col = i % 3, row = i / 3; knobs[i]->setBounds (S (28.0f + col * 86, 414.0f + row * 104, 72, 76)); }
    lineView.setBounds (S (292, 414, 440, 176));
    patternBtn.setBounds (S (292, 598, 220, 24)); clearBtn.setBounds (S (652, 598, 80, 24));
    knokkBtn.setBounds (S (746, 414, 234, 60));
    playBtn.setBounds (S (746, 482, 234, 32));
    dragMidi.setBounds (S (746, 522, 234, 76));
}
