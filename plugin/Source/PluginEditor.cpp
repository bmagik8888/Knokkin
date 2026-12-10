#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour kBg (0xff050506), kInk (0xff0e0f12), kPanel (0xff121318), kEdge (0xff2f323b), kText (0xffdbdcde),
                   kDim (0xff94959f), kTrack (0xff32343b);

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

const char* kNoteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
juce::String noteLabel (int n) { return juce::String (kNoteNames[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1); }
bool isBlack (int n) { int m = ((n % 12) + 12) % 12; return m == 1 || m == 3 || m == 6 || m == 8 || m == 10; }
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
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5);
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
    auto unit = s.getProperties()["unit"].toString();
    double v = s.getValue();
    juce::String txt = unit == "dB" ? juce::String (v, 1) + " dB" : unit == "x" ? juce::String ((int) std::round (v)) + "x" : juce::String ((int) std::round (v)) + unit;
    g.setColour (kAccent); g.setFont (font (std::min (rad * .40f, 13.0f), true));
    g.drawText (txt, juce::Rectangle<float> (cx - body, cy - body * .5f, body * 2, body).toNearestInt(), juce::Justification::centred);
}

void KnokkLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y + h * .5f - 3, (float) w, 6);
    g.setColour (kTrack); g.fillRoundedRectangle (r, 3);
    g.setColour (s.isEnabled() ? accent : kDim); g.fillRoundedRectangle (r.withWidth (std::max (6.0f, pos - (float) x)), 3);
    g.setColour (juce::Colours::white); g.fillEllipse (pos - 5, r.getCentreY() - 5, 10, 10);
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
    g.setColour (on ? kAccent.withAlpha (0.28f) : over ? kAccent.withAlpha (0.12f) : juce::Colours::black.withAlpha (0.6f));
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

// ---------------------------------------------------------------------------------------------- line and roll

juce::Rectangle<float> LineView::grid() const
{
    auto r = getLocalBounds().toFloat().reduced (10).withTrimmedTop (18).withTrimmedBottom (14);
    return big ? r.withTrimmedLeft (34) : r;
}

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
    return juce::jlimit (0, ln->ticks - 6, (int) std::floor (tickAtX (x) / 6.0) * 6);   // the 16th grid
}

int LineView::noteAt (float y) const
{
    auto a = grid();
    if (big) return juce::jlimit (lo(), hi() - 1, lo() + (int) std::floor ((a.getBottom() - y) / a.getHeight() * (hi() - lo())));
    return juce::jlimit (lo() + 1, hi() - 1, (int) std::round (lo() + (a.getBottom() - y) / a.getHeight() * (hi() - lo())));
}

/// Where a note sits vertically: the centre of its row in the roll, its line in the small view.
static float rowY (const LineView& v, int n)
{
    auto a = v.grid(); float rowH = a.getHeight() / (float) (v.hi() - v.lo());
    return v.big ? a.getBottom() - (n - v.lo() + .5f) * rowH : a.getBottom() - (n - v.lo()) * rowH;
}

void LineView::paint (juce::Graphics& g)
{
    const auto kAccent = themeAccent (proc);
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
    g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
    auto ln = proc.currentLine();
    if (viewLen <= 0 || viewLen > ln->ticks) { viewLen = 0; viewT0 = 0; }
    int key = (int) proc.params.getRawParameterValue ("key")->load();
    int bars = std::max (1, ln->ticks / knokk::TPB);
    spaced (g, big ? "PIANO ROLL" : "KNOKKIN' LINE", { r.getX() + 10, r.getY() + 6, 200, 14 }, 10, true, kAccent, juce::Justification::left);
    spaced (g, KnokkinProcessor::keyNames()[key].toUpperCase() + "  -  " + juce::String (bars) + " BARS", { r.getRight() - 140, r.getY() + 6, 130, 14 }, 9, false, kDim, juce::Justification::right);
    spaced (g, big ? "CLICK ADD/REMOVE   DRAG UP/DOWN: NOTE   DRAG THE END: LENGTH   RIGHT-CLICK: SLIDE   WHEEL: ZOOM   SHIFT+WHEEL: SCROLL"
                   : "CLICK ADD/REMOVE  DRAG MOVE  RIGHT SLIDE",
            { r.getX() + (big ? 100.0f : 104.0f), r.getY() + 6, big ? 620.0f : 200.0f, 14 }, 7.5f, false, kDim.withAlpha (0.8f), juce::Justification::left);
    auto area = grid();
    float rowH = area.getHeight() / (float) (hi() - lo());
    auto Y = [&] (int n) { return area.getBottom() - (n - lo()) * rowH; };
    juce::Graphics::ScopedSaveState ss (g);
    if (big)
    {
        for (int n = lo(); n < hi(); ++n)
        {
            bool black = isBlack (n);
            auto row = juce::Rectangle<float> (area.getX() - 34, Y (n + 1), 32, rowH);
            g.setColour (black ? juce::Colour (0xff17181c) : juce::Colour (0xffcfd0d4)); g.fillRect (row.reduced (0, 0.5f));
            g.setColour (black ? juce::Colour (0xff0b0c0f) : juce::Colour (0xff111216)); g.fillRect (area.getX(), Y (n + 1), area.getWidth(), rowH - 0.5f);
            if (n % 12 == 0 || n % 12 == key % 12)
            { g.setColour (black ? kText : juce::Colour (0xff222228)); g.setFont (font (std::min (9.0f, rowH), true)); g.drawText (noteLabel (n), row.reduced (2, 0).toNearestInt(), juce::Justification::centredLeft); }
        }
    }
    else
    {
        g.setColour (kText.withAlpha (0.03f));
        for (int n = lo(); n <= hi(); ++n) if (n % 12 == key % 12) g.drawHorizontalLine ((int) Y (n), area.getX(), area.getRight());
    }
    g.reduceClipRegion (area.toNearestInt().expanded (0, 14));
    double len = viewLen > 0 ? viewLen : ln->ticks;
    if (area.getWidth() / len * 6 > 6)
        for (int t = (int) (viewT0 / 6) * 6; t <= viewT0 + len; t += 6) { g.setColour (kText.withAlpha (t % 24 == 0 ? 0.06f : 0.025f)); g.drawVerticalLine ((int) xOf (t), area.getY(), area.getBottom()); }
    int every = 1; while (area.getWidth() / (len / knokk::TPB) * every < 26) every *= 2;
    for (int b = 0; b <= bars; ++b)
    {
        float x = xOf (b * (double) knokk::TPB);
        if (x < area.getX() - 1 || x > area.getRight() + 1) continue;
        g.setColour (kText.withAlpha (b % every == 0 ? 0.12f : 0.05f)); g.drawVerticalLine ((int) x, area.getY(), area.getBottom() + 4);
        if (b < bars && b % every == 0) { g.setColour (kDim); g.setFont (font (10)); g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 3, area.getBottom() + 1, 24, 13).toNearestInt(), juce::Justification::left); }
    }
    if (ln->empty())
    {
        spaced (g, "EMPTY - PRESS KNOKK, CLICK HERE TO DRAW STOPS, OR PLAY YOUR DAW", area, 11, false, kDim, juce::Justification::centred);
        return;
    }
    juce::Path rail, slides;
    int prev = -1;
    for (int t = 0; t < ln->ticks; ++t)
    {
        int n = ln->notes[(size_t) t]; if (n == 0) continue;
        float x0 = xOf (t), x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t]))) - 1;
        if (big)
        {
            auto box = juce::Rectangle<float> (x0, Y (n + 1) + 1, std::max (3.0f, x1 - x0), rowH - 2);
            g.setColour (kAccent.withAlpha (0.85f)); g.fillRoundedRectangle (box, 3);
            g.setColour (kAccent.brighter (0.5f)); g.drawRoundedRectangle (box, 3, 1);
            if (box.getWidth() > 26 && rowH > 9) { g.setColour (juce::Colours::black.withAlpha (0.75f)); g.setFont (font (std::min (10.0f, rowH - 2), true)); g.drawText (noteLabel (n), box.reduced (3, 0).toNearestInt(), juce::Justification::centredLeft); }
        }
        else { rail.startNewSubPath (x0, Y (n)); rail.lineTo (std::max (x0 + 1, x1), Y (n)); }
        if (prev >= 0 && (ln->flags[(size_t) t] & 1)) { slides.startNewSubPath (xOf (prev), rowY (*this, ln->notes[(size_t) prev])); slides.lineTo (x0, rowY (*this, n)); }
        prev = t;
    }
    if (! big)
    {
        g.setColour (kAccent.withAlpha (0.18f)); g.strokePath (rail, juce::PathStrokeType (7, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (kAccent.brighter (0.25f)); g.strokePath (rail, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    float dl[] = { 2, 3 }; juce::Path dashed; juce::PathStrokeType (1.4f).createDashedStroke (dashed, slides, dl, 2);
    g.setColour (big ? juce::Colours::white.withAlpha (0.8f) : kAccent.withAlpha (0.85f)); g.fillPath (dashed);
    if (proc.isRunning() && proc.params.getRawParameterValue ("pattern")->load() > 0.5f)
    {
        float px = xOf (proc.playTick());
        g.setColour (kText.withAlpha (0.7f)); g.drawVerticalLine ((int) px, area.getY() - 4, area.getBottom() + 2);
    }
}

void LineView::mouseMove (const juce::MouseEvent& e)
{
    auto ln = proc.currentLine(); bool nearEnd = false;
    for (int t = 0; t < ln->ticks && ! nearEnd; ++t)
        if (int n = ln->notes[(size_t) t])
        {
            float x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t])));
            nearEnd = std::abs (e.x - x1) < 5 && std::abs (e.y - rowY (*this, n)) < 7;
        }
    setMouseCursor (nearEnd ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void LineView::mouseDown (const juce::MouseEvent& e)
{
    auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
    moved = addedNow = false; dragTick = -1; mode = 0;
    for (int t = 0; t < ln->ticks; ++t)
        if (int n = ln->notes[(size_t) t])
        {
            float x1 = xOf (std::min (ln->ticks, t + std::max (1, (int) ln->holds[(size_t) t])));
            if (std::abs (e.x - x1) < 5 && std::abs (e.y - rowY (*this, n)) < 7) { dragTick = t; mode = 1; return; }   // the end: length
        }
    int t = tickAt ((float) e.x);
    int hitT = -1; for (int k = t; k < t + 6 && k < ln->ticks; ++k) if (ln->notes[(size_t) k]) { hitT = k; break; }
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
        proc.statusText = "Added " + noteLabel (n) + " at bar " + juce::String (t / knokk::TPB + 1);
    }
    dragTick = hitT; dragStartNote = ln->notes[(size_t) hitT]; dragY0 = (float) e.y;
    repaint();
}

void LineView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTick < 0) return;
    auto cur = proc.currentLine();
    if (dragTick >= cur->ticks) return;
    if (mode == 1)
    {
        int len = juce::jlimit (3, 255, (int) std::round ((tickAtX ((float) e.x) - dragTick) / 3) * 3);
        auto ln = std::make_shared<knokk::Line> (*cur);
        ln->flags[(size_t) dragTick] |= 2; ln->holds[(size_t) dragTick] = (uint8_t) len; proc.setLine (ln); moved = true;
        proc.statusText = "Length " + juce::String (len / 6.0, 1) + " sixteenths";
        repaint(); return;
    }
    int n = juce::jlimit (lo() + 1, hi() - 1, dragStartNote + (int) std::round ((dragY0 - e.y) / grid().getHeight() * (hi() - lo())));
    if (cur->notes[(size_t) dragTick] == n) return;
    auto ln = std::make_shared<knokk::Line> (*cur);
    ln->notes[(size_t) dragTick] = (uint8_t) n; proc.setLine (ln); moved = true;
    proc.statusText = "Moved to " + noteLabel (n);
    repaint();
}

void LineView::mouseUp (const juce::MouseEvent&)
{
    if (dragTick >= 0 && mode == 0 && ! moved && ! addedNow)
    {
        auto ln = std::make_shared<knokk::Line> (*proc.currentLine());
        if (dragTick < ln->ticks) { ln->notes[(size_t) dragTick] = 0; ln->flags[(size_t) dragTick] = 0; proc.setLine (ln); proc.statusText = "Removed a stop"; }
    }
    else if (moved && mode == 0) proc.audition (proc.currentLine()->notes[(size_t) dragTick]);
    dragTick = -1; mode = 0; repaint();
}

void LineView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! big) return;
    auto ln = proc.currentLine();
    double len = viewLen > 0 ? viewLen : ln->ticks;
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        double d = (std::abs (w.deltaX) > 0 ? -w.deltaX : -w.deltaY) * len * 0.5;
        viewT0 = juce::jlimit (0.0, std::max (0.0, ln->ticks - len), viewT0 + d);
    }
    else
    {
        double at = tickAtX ((float) e.x), nl = juce::jlimit (24.0, (double) ln->ticks, len * (w.deltaY > 0 ? 0.8 : 1.25));
        viewT0 = juce::jlimit (0.0, std::max (0.0, ln->ticks - nl), at - (at - viewT0) * nl / len);
        viewLen = nl >= ln->ticks ? 0 : nl;
    }
    repaint();
}

// ---------------------------------------------------------------------------------------------- drag out

void DragOut::paint (juce::Graphics& g)
{
    const auto kAccent = themeAccent (proc);
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    bool hv = isMouseOver();
    g.setColour (hv ? kAccent.withAlpha (0.2f) : juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 7);
    float dl[] = { 4, 3 }; juce::Path p; p.addRoundedRectangle (r.reduced (1), 7);
    juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, p, dl, 2);
    g.setColour (kAccent.withAlpha (hv ? 1.0f : 0.6f)); g.fillPath (d);
    if (kind == neural)
    {
        spaced (g, "DRAG MIDI", r, 11, true, kText, juce::Justification::centred);
        return;
    }
    const char* top = kind == midi ? "MIDI" : kind == wav ? "WAV" : "SOUND";
    const char* sub = kind == midi ? "THE LINE" : kind == wav ? "LINE AUDIO" : "808 ONE-SHOT";
    spaced (g, "DRAG", r.withHeight (r.getHeight() * .38f), 8, false, kDim, juce::Justification::centredBottom);
    spaced (g, top, r.withTrimmedTop (r.getHeight() * .36f).withHeight (r.getHeight() * .3f), 13, true, kText, juce::Justification::centred);
    spaced (g, sub, r.withTrimmedTop (r.getHeight() * .66f), 7, false, kDim, juce::Justification::centredTop);
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    if ((kind == midi || kind == wav) && proc.currentLine()->empty()) { proc.statusText = "Nothing to drag yet: press KNOKK first"; return; }
    if (kind == neural && proc.neuralNotes (bassOnly).empty()) { proc.statusText = "Nothing transcribed yet"; return; }
    dragging = true;
    auto f = kind == midi ? proc.writeMidiFile() : kind == wav ? proc.writeWavFile() : kind == sound ? proc.writeSoundFile() : proc.writeNeuralMidi (bassOnly);
    proc.statusText = "Dragging " + f.getFileName() + " - drop it on a track";
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

// ---------------------------------------------------------------------------------------------- neural notes

void NeuralView::paint (juce::Graphics& g)
{
    const auto kAccent = themeAccent (proc);
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
    g.setColour (kEdge); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
    auto all = proc.neuralNotes (false), kept = proc.neuralNotes (bassOnly);
    spaced (g, juce::String ((int) all.size()) + " NOTES FOUND  -  " + juce::String ((int) kept.size()) + (bassOnly ? " IN THE BASS LINE" : " KEPT"), { r.getX() + 10, r.getY() + 6, 400, 14 }, 9, true, kAccent, juce::Justification::left);
    auto area = r.reduced (10).withTrimmedTop (18).withTrimmedBottom (12);
    if (proc.nnBusy.load())
    {
        auto bar = area.withSizeKeepingCentre (area.getWidth() * .6f, 8);
        g.setColour (kTrack); g.fillRoundedRectangle (bar, 4);
        g.setColour (kAccent); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * proc.nnProgress.load()), 4);
        spaced (g, "LISTENING WITH THE NETWORK...", area.withTrimmedTop (area.getHeight() * .5f + 10), 10, false, kDim, juce::Justification::centredTop);
        return;
    }
    if (all.empty())
    {
        spaced (g, proc.nnHasSource() ? "PRESS TRANSCRIBE" : "CAPTURE AUDIO, LOAD A FILE, OR DROP A WAV ON THE PLUG-IN", area, 10, false, kDim, juce::Justification::centred);
        return;
    }
    double total = std::max (1.0, proc.nnSourceSeconds());
    int lo = 127, hi = 0; for (auto& n : all) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    lo -= 2; hi += 2; if (hi - lo < 24) { int ex = 24 - (hi - lo); lo -= ex / 2; hi += ex - ex / 2; }
    auto X = [&] (double s) { return area.getX() + (float) (s / total) * area.getWidth(); };
    auto Y = [&] (int p) { return area.getBottom() - (p - lo) * area.getHeight() / (float) (hi - lo); };
    for (int p = lo; p <= hi; ++p) if (p % 12 == 0) { g.setColour (kText.withAlpha (0.06f)); g.drawHorizontalLine ((int) Y (p), area.getX(), area.getRight()); g.setColour (kDim); g.setFont (font (9)); g.drawText (noteLabel (p), juce::Rectangle<float> (area.getX() + 2, Y (p) - 11, 30, 10).toNearestInt(), juce::Justification::left); }
    for (auto& n : all) { g.setColour (kText.withAlpha (0.22f)); g.fillRect (X (n.start), Y (n.pitch) - 1.5f, std::max (1.5f, X (n.end) - X (n.start)), 3.0f); }
    for (auto& n : kept) { g.setColour (kAccent.withAlpha ((float) juce::jlimit (0.5, 1.0, 0.5 + n.amp))); g.fillRect (X (n.start), Y (n.pitch) - 2.0f, std::max (2.0f, X (n.end) - X (n.start)), 4.0f); }
}

// ---------------------------------------------------------------------------------------------- editor

juce::Slider* KnokkinEditor::addKnob (const juce::String& id, const juce::String& name, const juce::String& unit, juce::OwnedArray<juce::Slider>& into)
{
    auto* s = into.add (new juce::Slider (name));
    s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s->getProperties().set ("unit", unit);
    addChildComponent (s);
    sliderAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.params, id, *s));
    return s;
}

KnokkinEditor::KnokkinEditor (KnokkinProcessor& p)
    : AudioProcessorEditor (&p), proc (p), lineView (p, false), rollView (p, true),
      dragMidi (p, DragOut::midi), dragWav (p, DragOut::wav), dragSound (p, DragOut::sound), dragNeural (p, DragOut::neural), neuralView (p)
{
    setLookAndFeel (&look);
    const char* ids[] = { "rolls", "slide", "drive", "density", "tail", "volume" };
    const char* names[] = { "ROLLS", "SLIDE", "DRIVE", "DENSITY", "TAIL", "VOLUME" };
    for (int i = 0; i < 6; ++i) addKnob (ids[i], names[i], i == 5 ? "dB" : "%", knobs)->setVisible (true);
    // the deck: the desktop's Dragon page
    struct K { const char* id; const char* name; const char* unit; };
    const K deckDefs[] = { { "unison", "UNISON", "x" }, { "detune", "DETUNE", "c" }, { "spread", "SPREAD", "%" }, { "unilevel", "LEVEL", "%" },
                           { "growl", "GROWL", "%" }, { "sub", "SUB", "%" }, { "fm", "FM", "%" },
                           { "swing", "SWING", "%" }, { "cutoff", "CUTOFF", "%" }, { "reso", "RESO", "%" },
                           { "attack", "ATTACK", "ms" }, { "decay", "DECAY", "ms" }, { "sustain", "SUSTAIN", "%" }, { "release", "RELEASE", "ms" } };
    for (auto& d : deckDefs) addKnob (d.id, d.name, d.unit, deckKnobs);
    filterBox.addItemList ({ "FILTER OFF", "LOW-PASS 24", "LOW-PASS 12", "BAND-PASS", "HIGH-PASS" }, 1);
    legatoBox.addItemList ({ "LEGATO: SLIDES", "LEGATO: ALWAYS", "LEGATO: SCALED" }, 1);
    comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.params, "filter", filterBox));
    comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.params, "legato", legatoBox));
    addChildComponent (filterBox); addChildComponent (legatoBox);
    const auto& defs = knokk::FxRack::paramDefs();
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        auto* b = fxBtns.add (new juce::ToggleButton (knokk::FxRack::names()[i]));
        buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.params, "fx" + juce::String (i), *b));
        addChildComponent (b);
        for (size_t j = 0; j < 3; ++j)
        {
            auto* s = fxSliders.add (new juce::Slider (j < defs[(size_t) i].size() ? defs[(size_t) i][j].first : ""));
            s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            if (j < defs[(size_t) i].size()) sliderAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.params, "fx" + juce::String (i) + "p" + juce::String ((int) j), *s));
            addChildComponent (s);
        }
    }
    // front: genre, key, bars, theme
    for (int i = 0; i < kNumGenres; ++i) genreBox.addItem (juce::String (kGenres[i].name).toUpperCase(), i + 1);
    keyBox.addItemList (KnokkinProcessor::keyNames(), 1);
    for (int i = 0; i < 7; ++i) barsBox.addItem (juce::String (KnokkinProcessor::barChoices[i]) + (i == 0 ? " BAR" : " BARS"), i + 1);
    comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.params, "genre", genreBox));
    comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.params, "key", keyBox));
    comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.params, "bars", barsBox));
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.params, "pattern", patternBtn));
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.params, "genrelock", lockBtn));
    for (auto* c : { &genreBox, &keyBox, &barsBox, &soundBox, &themeBox }) addAndMakeVisible (c);
    for (auto* b : { &knokkBtn, &playBtn, &clearBtn, &genreDice, &soundDice, &prevBtn, &nextBtn, &themeBack, &themeFwd, &themeDice }) addAndMakeVisible (b);
    addAndMakeVisible (patternBtn); addAndMakeVisible (lockBtn);
    addAndMakeVisible (lineView); addChildComponent (rollView);
    for (auto* d : { &dragMidi, &dragWav, &dragSound }) addAndMakeVisible (d);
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
    for (int s = 0; s < 5; ++s)
    {
        auto* b = sectionBtns.add (new juce::TextButton (knokk::sectionNames()[(size_t) s] == "SUB" ? "SUBS" : knokk::sectionNames()[(size_t) s]));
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
    const char* pages[] = { "FRONT", "DECK", "ROLL", "NEURAL" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = pageBtns.add (new juce::TextButton (pages[i]));
        b->onClick = [this, i] { setPage ((Page) i); };
        addAndMakeVisible (b);
    }
    // neural
    for (auto* b : { &captureBtn, &loadBtn, &transcribeBtn, &useLineBtn }) addChildComponent (b);
    addChildComponent (keepBass); addChildComponent (neuralView); addChildComponent (dragNeural);
    keepBass.setToggleState (true, juce::dontSendNotification);
    keepBass.onClick = [this] { neuralView.bassOnly = dragNeural.bassOnly = keepBass.getToggleState(); repaint(); };
    for (auto* s : { &nnSens, &nnSplit, &nnMin })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addChildComponent (s);
        s->onDragEnd = [this] { proc.renote(); repaint(); };
    }
    nnSens.setRange (5, 95, 1); nnSens.setValue (proc.nnSettings.noteSens, juce::dontSendNotification);
    nnSplit.setRange (5, 95, 1); nnSplit.setValue (proc.nnSettings.splitSens, juce::dontSendNotification);
    nnMin.setRange (30, 400, 1); nnMin.setValue (proc.nnSettings.minNoteMs, juce::dontSendNotification);
    nnSens.onValueChange = [this] { proc.nnSettings.noteSens = nnSens.getValue(); repaint(); };
    nnSplit.onValueChange = [this] { proc.nnSettings.splitSens = nnSplit.getValue(); repaint(); };
    nnMin.onValueChange = [this] { proc.nnSettings.minNoteMs = nnMin.getValue(); repaint(); };
    nnRange.addItemList ({ "ALL KEYS", "BASS - UP TO C3", "LOW - UP TO C2", "ABOVE C2" }, 1);
    nnRange.setSelectedItemIndex (0, juce::dontSendNotification);
    nnRange.onChange = [this]
    {
        const int lo[] = { 21, 21, 21, 36 }, hi[] = { 108, 48, 36, 108 };
        int i = juce::jmax (0, nnRange.getSelectedItemIndex());
        proc.nnSettings.lowKey = lo[i]; proc.nnSettings.highKey = hi[i]; proc.renote(); repaint();
    };
    addChildComponent (nnRange);
    captureBtn.onClick = [this] { if (proc.isCapturing()) proc.stopCapture(); else proc.startCapture(); repaint(); };
    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Audio for Neural Note", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadAudioFile (fc.getResult()); repaint(); });
    };
    transcribeBtn.onClick = [this] { if (proc.nnBusy.load()) proc.cancelTranscribe(); else proc.transcribe(); repaint(); };
    useLineBtn.onClick = [this] { proc.neuralToLine (keepBass.getToggleState()); repaint(); };
    useLineBtn.getProperties().set ("gold", true);
    useLineBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff141008));

    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    auto& cat = KnokkinProcessor::bank()[(size_t) cur].category;
    for (int s = 0; s < 5; ++s) if (knokk::sectionNames()[(size_t) s] == cat) section = s;
    fillSounds();
    setTheme (proc.theme(), true);
    setPage (front);
    setResizable (true, true);
    setResizeLimits (800, 512, 1500, 960);
    getConstrainer()->setFixedAspectRatio (1000.0 / 640.0);
    setSize (1000, 640);
    startTimerHz (30);
}

KnokkinEditor::~KnokkinEditor()
{
    // the links to the DAW's parameters go first: they still talk to the knobs, buttons and menus as they close
    stopTimer();
    sliderAtt.clear(); buttonAtt.clear(); comboAtt.clear();
    setLookAndFeel (nullptr);
}

juce::Colour KnokkinEditor::accent() const { return pluginThemes()[(size_t) proc.theme()].accent; }

void KnokkinEditor::setPage (Page p)
{
    page = p;
    for (int i = 0; i < pageBtns.size(); ++i) pageBtns[i]->setToggleState (i == (int) p, juce::dontSendNotification);
    bool f = p == front, d = p == deck, r = p == roll, n = p == neural;
    for (auto* c : std::initializer_list<juce::Component*> { &genreBox, &keyBox, &barsBox, &genreDice, &lockBtn, &themeBox, &themeBack, &themeFwd, &themeDice }) c->setVisible (f);
    for (auto* k : deckKnobs) k->setVisible (d);
    for (auto* b : fxBtns) b->setVisible (d);
    for (auto* s : fxSliders) s->setVisible (d && s->getName().isNotEmpty());
    filterBox.setVisible (d); legatoBox.setVisible (d);
    rollView.setVisible (r);
    for (auto* c : std::initializer_list<juce::Component*> { &captureBtn, &loadBtn, &transcribeBtn, &useLineBtn, &keepBass, &neuralView, &dragNeural, &nnSens, &nnSplit, &nnMin, &nnRange }) c->setVisible (n);
    repaint();
}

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

bool KnokkinEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;mid;midi")) return true;
    return false;
}

void KnokkinEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::File f (files[0]);
    if (f.hasFileExtension ("mid;midi")) importMidi (f);
    else { proc.loadAudioFile (f); setPage (neural); }
    repaint();
}

/// A MIDI file dropped on the plug-in: the whole file becomes the line (its lowest voice, in the 808 register).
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
    proc.notesToLine (notes, "Imported " + f.getFileName());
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
    if (proc.theme() != shownTheme) setTheme (proc.theme(), true);
    auto msg = proc.takeNeuralStatus(); if (msg.isNotEmpty()) proc.statusText = msg;
    captureBtn.setButtonText (proc.isCapturing() ? "STOP  " + juce::String (proc.captureSeconds(), 1) + " S" : "CAPTURE");
    captureBtn.setToggleState (proc.isCapturing(), juce::dontSendNotification);
    transcribeBtn.setButtonText (proc.nnBusy.load() ? "CANCEL  " + juce::String ((int) (proc.nnProgress.load() * 100)) + "%" : "TRANSCRIBE");
    lineView.repaint();
    if (page == roll) rollView.repaint();
    if (page == neural) neuralView.repaint();
    float k = getWidth() / 1000.0f;
    repaint (getLocalBounds().removeFromTop ((int) (64 * k)));
    repaint (juce::Rectangle<int> (0, (int) (150 * k), getWidth(), (int) (250 * k)));
}

void KnokkinEditor::paint (juce::Graphics& g)
{
    const auto kAccent = accent();
    float k = getWidth() / 1000.0f;
    g.addTransform (juce::AffineTransform::scale (k));
    g.fillAll (kBg);
    juce::Rectangle<float> badge (20, 10, 42, 42);
    juce::Path hex; for (int i = 0; i < 6; ++i) { float a = juce::MathConstants<float>::pi / 3 * i - juce::MathConstants<float>::pi / 2; auto pt = badge.getCentre() + juce::Point<float> (std::cos (a), std::sin (a)) * 20; i == 0 ? hex.startNewSubPath (pt) : hex.lineTo (pt); } hex.closeSubPath();
    g.setColour (kInk); g.fillPath (hex); g.setColour (kAccent); g.strokePath (hex, juce::PathStrokeType (2));
    spaced (g, "8FA", badge, 13, true, kText, juce::Justification::centred);
    spaced (g, "KNOKKIN'", { 72, 8, 260, 30 }, 26, true, kText, juce::Justification::left);
    spaced (g, "EIGHTFOLD AUDIO  -  808 BASS ENGINE", { 74, 38, 300, 14 }, 9.5f, false, kAccent.withAlpha (0.85f), juce::Justification::left);
    const auto& b = KnokkinProcessor::bank();
    int cur = (int) proc.params.getRawParameterValue ("sound")->load();
    spaced (g, juce::String (b[(size_t) cur].category) + "  -  " + juce::String (b.size()) + " SOUNDS IN THE KNOKK BANK", { 430, 4, 300, 12 }, 9, true, kAccent.withAlpha (0.85f), juce::Justification::left);
    float m = juce::jlimit (0.0f, 1.0f, proc.meter());
    g.setColour (kTrack); g.fillRoundedRectangle ({ 382, 14, 6, 38 }, 3);
    g.setColour (kAccent); g.fillRoundedRectangle ({ 382, 14 + 38 * (1 - m), 6, 38 * m }, 3);

    juce::Rectangle<float> st (10, 64, 980, 330);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (st, 10); g.reduceClipRegion (clip);
        if (stage.isValid())
        {
            float s = std::max (st.getWidth() / stage.getWidth(), st.getHeight() / stage.getHeight());
            float dw = stage.getWidth() * s, dh = stage.getHeight() * s;
            g.setOpacity (page == front ? 1.0f : 0.16f);
            g.drawImage (stage, { st.getCentreX() - dw / 2, st.getY() + (st.getHeight() - dh) / 2, dw, dh });
            g.setOpacity (1.0f);
        }
        if (page == front)
        {
            juce::ColourGradient top (juce::Colours::black.withAlpha (0.65f), 0, st.getY(), juce::Colours::transparentBlack, 0, st.getY() + 120, false);
            g.setGradientFill (top); g.fillRect (st.withHeight (120));
            juce::ColourGradient bot (juce::Colours::transparentBlack, 0, st.getBottom() - 70, kBg.withAlpha (0.9f), 0, st.getBottom(), false);
            g.setGradientFill (bot); g.fillRect (st.withTrimmedTop (st.getHeight() - 70));
        }
        else { g.setColour (kPanel.withAlpha (0.6f)); g.fillRect (st); }
    }
    if (page == front)
    {
        const auto& th = pluginThemes()[(size_t) proc.theme()];
        spaced (g, th.car, { 30, 74, 360, 26 }, 22, true, juce::Colour (0xfff2f3f5), juce::Justification::left);
        spaced (g, th.about.toUpperCase() + "  -  PARKED: " + th.place, { 31, 100, 520, 14 }, 10, false, juce::Colour (0xffb9bcc4), juce::Justification::left);
        spaced (g, "THEME", { 31, 118, 60, 14 }, 9, true, kAccent, juce::Justification::left);
        int gi = juce::jlimit (0, kNumGenres - 1, proc.genre());
        const auto& gr = kGenres[gi];
        double bpm = proc.tempo(); bool in = bpm >= gr.lo && bpm <= gr.hi;
        juce::Rectangle<float> tip (600, 136, 380, 18);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (tip, 7);
        spaced (g, juce::String (gr.name).toUpperCase() + " USUALLY RUNS " + juce::String (gr.lo) + "-" + juce::String (gr.hi) + " BPM  -  NOW " + juce::String ((int) std::round (bpm)),
                tip.reduced (8, 0), 10, true, in ? kText : juce::Colour (0xffffb070), juce::Justification::right);
        juce::Rectangle<float> les (560, 158, 420, 34);
        g.setColour (juce::Colours::black.withAlpha (0.42f)); g.fillRoundedRectangle (les, 7);
        g.setColour (kText.withAlpha (0.85f)); g.setFont (font (11));
        g.drawFittedText (gr.lesson, les.reduced (8, 3).toNearestInt(), juce::Justification::centredRight, 2);
    }
    else if (page == deck)
    {
        spaced (g, "DECK  -  THE SOUND", { 24, 70, 300, 16 }, 11, true, kAccent, juce::Justification::left);
        for (int i = 0; i < deckKnobs.size(); ++i)
        {
            int col = i % 7, row = i / 7;
            spaced (g, deckKnobs[i]->getName(), { 22.0f + col * 70, 160.0f + row * 104, 66, 12 }, 8.5f, true, kDim, juce::Justification::centred);
        }
        spaced (g, "EFFECTS  -  IN SIGNAL ORDER", { 524, 70, 300, 16 }, 11, true, kAccent, juce::Justification::left);
        const auto& defs = knokk::FxRack::paramDefs();
        for (int i = 0; i < knokk::FxRack::kSlots; ++i)
            for (size_t j = 0; j < defs[(size_t) i].size(); ++j)
                spaced (g, defs[(size_t) i][j].first, { 626.0f + j * 118, 86.0f + i * 33, 110, 10 }, 7, false, kDim, juce::Justification::left);
    }
    else if (page == neural)
    {
        spaced (g, "NEURAL NOTE  -  AUDIO TO MIDI", { 24, 70, 400, 16 }, 11, true, kAccent, juce::Justification::left);
        juce::Rectangle<float> src (24, 90, 306, 38);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (src, 7);
        spaced (g, "SOURCE", src.reduced (8, 4).withHeight (12), 8, true, kDim, juce::Justification::left);
        spaced (g, proc.nnHasSource() ? proc.nnSourceName.toUpperCase() + "  -  " + juce::String (proc.nnSourceSeconds(), 1) + " S" : "NOTHING YET - CAPTURE, LOAD OR DROP A WAV",
                src.reduced (8, 4).withTrimmedTop (14), 10, true, proc.nnHasSource() ? kText : kDim, juce::Justification::left);
        float lvl = juce::jlimit (0.0f, 1.0f, proc.inputLevel() * 2);
        g.setColour (kTrack); g.fillRoundedRectangle ({ 24, 168, 306, 4 }, 2);
        g.setColour (kAccent); g.fillRoundedRectangle ({ 24, 168, 306 * lvl, 4 }, 2);
        spaced (g, proc.hasInput() ? "INPUT LEVEL" : "NO INPUT ROUTED: SEND AUDIO TO THE SIDE-CHAIN, OR DROP A WAV", { 24, 174, 306, 10 }, 7, false, kDim, juce::Justification::left);
        const char* lab[] = { "NOTE SENS", "SPLIT SENS", "MIN NOTE" };
        double val[] = { proc.nnSettings.noteSens, proc.nnSettings.splitSens, proc.nnSettings.minNoteMs };
        for (int i = 0; i < 3; ++i)
            spaced (g, juce::String (lab[i]) + "  " + juce::String ((int) val[i]) + (i == 2 ? " MS" : "%"), { 24.0f, 190.0f + i * 24, 110, 18 }, 8.5f, true, kDim, juce::Justification::centredLeft);
        spaced (g, "RANGE", { 24, 262, 90, 18 }, 8.5f, true, kDim, juce::Justification::centredLeft);
        spaced (g, "BASIC PITCH (SPOTIFY, APACHE-2.0), THE MODEL NEURALNOTE V1 RUNS - ON THIS COMPUTER", { 700, 374, 286, 12 }, 6.5f, false, kDim, juce::Justification::right);
    }
    if (proc.statusText.isNotEmpty())
    {
        if (page == neural) { g.setColour (juce::Colour (0xffd4d6db)); g.setFont (font (11)); g.drawFittedText (proc.statusText, juce::Rectangle<int> (700, 348, 280, 26), juce::Justification::centredRight, 2); }
        else if (page != roll)
        {
            juce::Rectangle<float> sr (20, 352, 560, 20);
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (sr, 7);
            g.setColour (juce::Colour (0xffd4d6db)); g.setFont (font (12)); g.drawText (proc.statusText, sr.reduced (9, 0).toNearestInt(), juce::Justification::left);
        }
    }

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
    double bpm = proc.tempo();
    spaced (g, juce::String ("IN TIME WITH YOUR DAW  -  ") + (proc.isRunning() ? juce::String ((int) std::round (bpm)) + " BPM" : "STOPPED"),
            { 746, 606, 236, 14 }, 9, false, proc.isRunning() ? kAccent : kDim, juce::Justification::left);
}

void KnokkinEditor::resized()
{
    float k = getWidth() / 1000.0f;
    auto S = [k] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt(); };
    for (int s = 0; s < sectionBtns.size(); ++s) sectionBtns[s]->setBounds (S (430.0f + s * 70, 18, 66, 20));
    prevBtn.setBounds (S (430, 40, 26, 20)); soundBox.setBounds (S (460, 40, 226, 20)); nextBtn.setBounds (S (690, 40, 26, 20)); soundDice.setBounds (S (720, 40, 56, 20));
    for (int i = 0; i < pageBtns.size(); ++i) pageBtns[i]->setBounds (S (790.0f + (i % 2) * 102, 18.0f + (i / 2) * 22, 98, 20));
    genreBox.setBounds (S (600, 74, 236, 28)); genreDice.setBounds (S (840, 74, 50, 28)); lockBtn.setBounds (S (896, 74, 84, 28));
    keyBox.setBounds (S (720, 106, 140, 24)); barsBox.setBounds (S (864, 106, 116, 24));
    themeBack.setBounds (S (30, 134, 28, 26)); themeBox.setBounds (S (62, 134, 230, 26)); themeFwd.setBounds (S (296, 134, 28, 26)); themeDice.setBounds (S (328, 134, 76, 26));
    for (int i = 0; i < deckKnobs.size(); ++i) { int col = i % 7, row = i / 7; deckKnobs[i]->setBounds (S (24.0f + col * 70, 92.0f + row * 104, 62, 66)); }
    filterBox.setBounds (S (24, 308, 230, 26)); legatoBox.setBounds (S (262, 308, 230, 26));
    for (int i = 0; i < fxBtns.size(); ++i)
    {
        fxBtns[i]->setBounds (S (524, 86.0f + i * 33, 98, 28));
        for (int j = 0; j < 3; ++j) fxSliders[i * 3 + j]->setBounds (S (626.0f + j * 118, 96.0f + i * 33, 110, 18));
    }
    rollView.setBounds (S (10, 64, 980, 330));
    captureBtn.setBounds (S (24, 134, 150, 28)); loadBtn.setBounds (S (180, 134, 150, 28));
    nnSens.setBounds (S (136, 190, 194, 18)); nnSplit.setBounds (S (136, 214, 194, 18)); nnMin.setBounds (S (136, 238, 194, 18));
    nnRange.setBounds (S (136, 260, 194, 22)); keepBass.setBounds (S (24, 288, 306, 22));
    transcribeBtn.setBounds (S (24, 316, 306, 30));
    neuralView.setBounds (S (344, 76, 636, 268));
    useLineBtn.setBounds (S (344, 350, 200, 30)); dragNeural.setBounds (S (552, 350, 140, 30));
    for (int i = 0; i < 6; ++i) { int col = i % 3, row = i / 3; knobs[i]->setBounds (S (28.0f + col * 86, 414.0f + row * 104, 72, 76)); }
    lineView.setBounds (S (292, 414, 440, 176));
    patternBtn.setBounds (S (292, 598, 220, 24)); clearBtn.setBounds (S (652, 598, 80, 24));
    knokkBtn.setBounds (S (746, 414, 234, 56));
    playBtn.setBounds (S (746, 476, 234, 26));
    dragMidi.setBounds (S (746, 508, 74, 90)); dragWav.setBounds (S (826, 508, 74, 90)); dragSound.setBounds (S (906, 508, 74, 90));
}
