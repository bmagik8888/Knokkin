#include "PluginEditor.h"
#include "StageArt.h"
#include "BinaryData.h"
#include <iostream>

using namespace face;

namespace
{
// the desktop's fixed places (Hero.cs, MainForm.cs)
const R HeroR (7, 61, 746, 300), PanelR (24, 314, 712, 110), MapR (286, 320, 298, 98), NewLineR (594, 320, 90, 34),
        UndoR (688, 320, 42, 16), RedoR (688, 338, 42, 16),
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
/// A five-pointed star (the favourites' mark), filled or as an outline.
void star (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool filled)
{
    juce::Path p;
    for (int i = 0; i < 10; ++i)
    {
        float a = juce::MathConstants<float>::pi * (-.5f + i * .2f), rr = i % 2 == 0 ? r : r * .45f;
        if (i == 0) p.startNewSubPath (cx + rr * std::cos (a), cy + rr * std::sin (a)); else p.lineTo (cx + rr * std::cos (a), cy + rr * std::sin (a));
    }
    p.closeSubPath();
    g.setColour (c);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (.9f));
}
double frames() { return juce::Time::getMillisecondCounterHiRes() / 1000.0 * 60.0; }
}

// ---------------------------------------------------------------------------------------------- the piano roll

namespace
{
struct SnapDef { const char* name; int ticks; };
const SnapDef kSnaps[] = { { "NONE", 1 }, { "1/32", 3 }, { "1/6 BEAT", 4 }, { "1/16", 6 }, { "1/3 BEAT", 8 }, { "1/8", 12 }, { "1/4", 24 }, { "1/2", 48 }, { "BAR", 96 } };
const int kPMin = 12, kPMax = 72;
}

const char* LineView::toolName (int t) { static const char* n[] = { "DRAW", "PAINT", "SELECT", "SLICE", "ERASE", "MUTE", "ZOOM", "PLAY" }; return n[juce::jlimit (0, 7, t)]; }
const char* LineView::snapName (int i) { return kSnaps[juce::jlimit (0, 8, i)].name; }
int LineView::snapTicks() const { return kSnaps[juce::jlimit (0, 8, snapIndex)].ticks; }
int LineView::snapFloor (double t, bool free) const { int s = free ? 1 : snapTicks(); return std::max (0, (int) std::floor (t / s) * s); }
int LineView::snapRound (double t, bool free) const { int s = free ? 1 : snapTicks(); return std::max (0, (int) std::round (t / s) * s); }

bool LineView::inKey (int p) const
{
    auto st = proc.scaleSteps(); int d = ((p - proc.key() % 12) % 12 + 12) % 12;
    return std::find (st.begin(), st.end(), d) != st.end();
}

int LineView::fitPitch (int p) const
{
    p = juce::jlimit (kPMin, kPMax, p);
    if (! inScale || inKey (p)) return p;
    for (int d = 1; d < 6; ++d) { if (inKey (p - d)) return p - d; if (inKey (p + d)) return p + d; }
    return p;
}

std::vector<PNote> LineView::notes() const
{
    auto ln = proc.currentLine(); std::vector<PNote> v;
    for (int t = 0; t < ln->ticks; ++t)
        if (int n = ln->notes[(size_t) t])
            v.push_back ({ t, juce::jlimit (1, ln->ticks - t, std::max (1, (int) ln->holds[(size_t) t])), n, ln->vel (t), (ln->flags[(size_t) t] & 1) != 0, ln->muted (t), ln->swoop (t), ln->pan (t), ln->slideStart (t), ln->slideLen (t) });
    return v;
}

/// Notes back into the line: one at a time (a later note cuts the one before it), each with its length, slide,
/// mute and velocity. The old line goes on the undo stack first (snapshot()).
void LineView::commit (std::vector<PNote> ns, const juce::String& message)
{
    auto cur = proc.currentLine();
    int ticks = cur->ticks;
    std::stable_sort (ns.begin(), ns.end(), [] (const PNote& a, const PNote& b) { return a.start < b.start; });
    std::vector<PNote> mono;
    for (auto& n : ns)
    {
        if (n.start < 0 || n.start >= ticks) continue;
        if (! mono.empty() && mono.back().start == n.start) { mono.back() = n; continue; }
        mono.push_back (n);
    }
    auto l = std::make_shared<knokk::Line> (ticks);
    for (size_t i = 0; i < mono.size(); ++i)
    {
        auto& n = mono[i];
        int next = i + 1 < mono.size() ? mono[i + 1].start : ticks;
        int len = juce::jlimit (1, std::max (1, next - n.start), n.len);
        bool early = len < next - n.start || i + 1 == mono.size();
        l->notes[(size_t) n.start] = (uint8_t) juce::jlimit (1, 127, n.pitch);
        l->flags[(size_t) n.start] = (uint8_t) ((n.slide ? 1 : 0) | (early && len <= 255 ? 2 : 0) | (n.mute ? 4 : 0));
        l->holds[(size_t) n.start] = (uint8_t) juce::jlimit (1, 255, len);
        l->vels[(size_t) n.start] = (uint8_t) juce::jlimit (1, 127, n.vel);
        l->swoops[(size_t) n.start] = (int8_t) (n.pitch + n.swoop <= 127 && n.pitch + n.swoop >= 0 ? juce::jlimit (-24, 36, n.swoop) : 0);
        l->pans[(size_t) n.start] = (int8_t) juce::jlimit (-64, 63, n.pan);
        if (l->swoops[(size_t) n.start] != 0)
        {
            // the slide note starts inside its note (FL Studio: a slide note glides whatever plays under it)
            l->swoopAt[(size_t) n.start] = (uint8_t) juce::jlimit (0, std::max (0, std::min (254, len - 1)), n.swAt);
            l->swoopLen[(size_t) n.start] = (uint8_t) juce::jlimit (1, 255, n.swLen);
        }
    }
    proc.setLine (l);
    proc.generated = false;
    std::set<int> keep; for (int s : sel) if (s >= 0 && s < ticks && l->notes[(size_t) s]) keep.insert (s);
    sel = keep;
    if (message.isNotEmpty()) proc.statusText = message;
    repaint();
    if (auto* p = getParentComponent()) p->repaint();
}

void LineView::snapshot()
{
    undoS.push_back (std::make_shared<knokk::Line> (*proc.currentLine()));
    if (undoS.size() > 100) undoS.erase (undoS.begin());
    redoS.clear();
}

void LineView::undo()
{
    if (undoS.empty()) { proc.statusText = "Nothing to undo"; return; }
    redoS.push_back (std::make_shared<knokk::Line> (*proc.currentLine()));
    proc.setLine (undoS.back()); undoS.pop_back(); proc.generated = false; sel.clear();
    proc.statusText = "Undone (" + juce::String ((int) undoS.size()) + " more)"; repaint();
}

void LineView::redo()
{
    if (redoS.empty()) { proc.statusText = "Nothing to redo"; return; }
    undoS.push_back (std::make_shared<knokk::Line> (*proc.currentLine()));
    proc.setLine (redoS.back()); redoS.pop_back(); proc.generated = false; sel.clear();
    proc.statusText = "Redone"; repaint();
}

void LineView::clamp()
{
    int ticks = proc.currentLine()->ticks;
    if (viewLen >= ticks) viewLen = 0;
    viewT0 = juce::jlimit (0.0, std::max (0.0, ticks - vt()), viewT0);
    int rows = (int) (grid().getHeight() / rowH);
    topPitch = juce::jlimit (kPMin + rows - 1, kPMax, topPitch);
}

void LineView::fit()
{
    viewLen = 0; viewT0 = 0;
    auto ns = notes();
    if (! ns.empty())
    {
        int lo = 127, hi = 0; for (auto& n : ns) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        int rows = (int) (grid().getHeight() / rowH);
        topPitch = std::max (hi + 3, lo + rows - 3);
    }
    clamp(); repaint();
}

void LineView::zoom (double factor, float aroundX)
{
    int ticks = proc.currentLine()->ticks;
    double at = tickAtX (aroundX), len = vt(), nl = juce::jlimit (24.0, (double) ticks, len * factor);
    viewT0 = at - (at - viewT0) * nl / len;
    viewLen = nl >= ticks ? 0 : nl;
    clamp(); repaint();
}

juce::Rectangle<float> LineView::slideRect (const PNote& n) const
{
    float x = tx (n.start + n.swAt), w = std::max (5.f, tx (n.start + n.swAt + n.swLen) - x - .8f);
    return { x, py (n.pitch + n.swoop) + .6f, w, rowH - 1.6f };
}

/// A slide note under the mouse: the index of the note it belongs to, `edge` when on its right end (its length).
int LineView::slideAt (const std::vector<PNote>& ns, juce::Point<float> p, bool& edge) const
{
    edge = false;
    if (! grid().contains (p)) return -1;
    for (int i = (int) ns.size() - 1; i >= 0; --i)
    {
        auto& n = ns[(size_t) i]; if (n.swoop == 0) continue;
        auto r = slideRect (n).expanded (0, .5f);
        if (r.contains (p)) { edge = r.getWidth() > 7 && p.x >= r.getRight() - 3; return i; }
    }
    return -1;
}

int LineView::noteAt (const std::vector<PNote>& ns, juce::Point<float> p, bool& edge) const
{
    edge = false;
    if (! grid().contains (p)) return -1;
    int pitch = pitchAt (p.y);
    for (int i = (int) ns.size() - 1; i >= 0; --i)
    {
        auto& n = ns[(size_t) i];
        if (n.pitch != pitch) continue;
        float x0 = tx (n.start), x1 = tx (n.start + n.len);
        if (p.x >= x0 && p.x <= std::max (x0 + 3, x1)) { edge = p.x >= std::max (x0 + 2, x1 - 4); return i; }
    }
    return -1;
}

juce::String LineView::toolHint() const
{
    switch (tool)
    {
        case Draw:   return slideDraw ? "SLIDE NOTE ON: DRAW OVER A NOTE - THE 808 GLIDES TO THAT PITCH THERE - DRAG ITS END FOR THE GLIDE"
                            : "CLICK DRAWS - DRAG ON EMPTY HIGHLIGHTS - RIGHT-DRAG DELETES - SHIFT+DRAG COPIES - DOUBLE-CLICK PROPERTIES";
        case Paint:  return "DRAG TO PAINT - RIGHT-DRAG DELETES";
        case Select: return "DRAG A BOX - CTRL ADDS - DRAG THE SELECTION TO MOVE IT";
        case Slice:  return "DRAG DOWN THROUGH NOTES TO CUT THEM";
        case Erase:  return "CLICK OR DRAG TO DELETE";
        case ZoomT:  return "DRAG A BOX TO ZOOM IN - CLICK TO ZOOM OUT - PGUP / PGDN";
        case PlayT:  return "CLICK OR DRAG OVER NOTES TO HEAR THEM";
        default:     return "CLICK OR DRAG TO MUTE";
    }
}

juce::String LineView::nameOf (int n) const
{
    static const int shift[] = { 1, 0, -1 };
    int m = n + knokk::kMidiShift;
    return proc.noteSpelled (m) + juce::String (m / 12 - 1 + shift[juce::jlimit (0, 2, proc.nameStyle)]);
}

juce::String LineView::info() const
{
    auto ns = notes(); bool edge;
    if (int s = slideAt (ns, hoverPos, edge); s >= 0)
    {
        auto& n = ns[(size_t) s];
        return "SLIDE NOTE" + face::DOT() + nameOf (n.pitch) + U (" \xe2\x86\x92 ") + nameOf (n.pitch + n.swoop) + face::DOT() + "STARTS " + juce::String (n.swAt) + " TICKS IN" + face::DOT() + "GLIDE " + juce::String (n.swLen) + " TICKS"
               + face::DOT() + "DRAG TO MOVE - DRAG THE END - RIGHT-CLICK DELETES";
    }
    int i = noteAt (ns, hoverPos, edge);
    if (i >= 0)
    {
        auto& n = ns[(size_t) i];
        return nameOf (n.pitch) + face::DOT() + "BAR " + juce::String (n.start / knokk::TPB + 1) + "." + juce::String (n.start % knokk::TPB / knokk::BEAT + 1)
               + face::DOT() + "LEN " + juce::String (n.len) + face::DOT() + "VEL " + juce::String (n.vel) + (n.slide ? face::DOT() + "SLIDE" : juce::String()) + (n.swoop != 0 ? face::DOT() + "SLIDE NOTE " + (n.swoop > 0 ? "+" : "") + juce::String (n.swoop) : juce::String()) + (n.pan != 0 ? face::DOT() + "PAN " + (n.pan < 0 ? juce::String (-n.pan) + "L" : juce::String (n.pan) + "R") : juce::String()) + (n.mute ? face::DOT() + "MUTED" : juce::String());
    }
    return juce::String ((int) ns.size()) + " NOTES" + (sel.empty() ? juce::String() : face::DOT() + juce::String ((int) sel.size()) + " SELECTED") + face::DOT() + toolHint();
}

void LineView::paint (juce::Graphics& g)
{
    using namespace face;
    g.addTransform (juce::AffineTransform::scale (k));
    clamp();
    auto ln = proc.currentLine();
    auto ns = notes();
    auto P = panel(), G = grid();
    fillRound (g, P, 6, pal.ink); strokeRound (g, P.reduced (.5f), 6, pal.edge);
    int rows = (int) (G.getHeight() / rowH) + 1, root = proc.key() % 12;
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (G.toNearestInt());
        // rows: black keys darker, the scale's notes lit, the home note marked
        for (int n = topPitch; n > topPitch - rows && n >= kPMin; --n)
        {
            float y = py (n); bool black = isBlack (n);
            double a = black ? .012 : .035;
            if (keyRows) a = inKey (n) ? a + .035 : a * .35;
            g.setColour (A (pal.text, a)); g.fillRect (G.getX(), y, G.getWidth(), rowH - .6f);
            if (keyRows && inKey (n)) { g.setColour (A (pal.accent, ((n - root) % 12 + 12) % 12 == 0 ? .10 : .035)); g.fillRect (G.getX(), y, G.getWidth(), rowH - .6f); }
            if (n % 12 == 0) { g.setColour (A (pal.text, .10)); g.fillRect (G.getX(), y + rowH - 1, G.getWidth(), .8f); }
        }
        // ghost chords: the chords the line is written over, beat by beat
        if (ghost)
        {
            int kk = proc.key();
            auto loop = proc.following && proc.hasHeard ? proc.heardLoop : knokk::stock (kk % 12, kk < 12, std::max (1, ln->ticks / knokk::TPB), (int) proc.params.getRawParameterValue ("genre")->load(), proc.shownBpm());
            for (int h = 0; h < (int) loop.chords.size() && h * knokk::BEAT < ln->ticks; ++h)
            {
                auto& c = loop.chords[(size_t) h]; float x0 = tx (h * knokk::BEAT), x1 = tx ((h + 1) * knokk::BEAT);
                if (x1 < G.getX() || x0 > G.getRight()) continue;
                int third = (c.pc + (c.minor ? 3 : 4)) % 12, fifth = (c.pc + 7) % 12;
                g.setColour (A (pal.accent2, .07));
                for (int n = topPitch; n > topPitch - rows && n >= kPMin; --n) { int pc = n % 12; if (pc == c.pc || pc == third || pc == fifth) g.fillRect (x0, py (n) + 1, x1 - x0, rowH - 2.5f); }
            }
        }
        // grid lines: the snap, beats, bars
        int step = snapTicks(); while (tx (step) - tx (0) < 5) step *= 2;
        for (int t = (int) (viewT0 / step) * step; t <= viewT0 + vt() + step; t += step)
        { g.setColour (t % knokk::TPB == 0 ? A (pal.text, .20) : t % knokk::BEAT == 0 ? A (pal.text, .09) : A (pal.text, .04)); g.fillRect (tx (t), G.getY(), .8f, G.getHeight()); }
        if (tx (ln->ticks) < G.getRight()) { g.setColour (A (juce::Colours::black, .35)); g.fillRect (tx (ln->ticks), G.getY(), G.getRight() - tx (ln->ticks), G.getHeight()); }
        // slides: a dotted ramp into a sliding note from the one before
        for (size_t i = 1; i < ns.size(); ++i)
            if (ns[i].slide && ! ns[i].mute)
            {
                juce::Path sp; float x = tx (ns[i].start);
                sp.startNewSubPath (std::max (tx (ns[i - 1].start), x - 14), py (ns[i - 1].pitch) + rowH / 2); sp.lineTo (x, py (ns[i].pitch) + rowH / 2);
                float dl[] = { 1.5f, 2 }; juce::Path d; juce::PathStrokeType (1.4f).createDashedStroke (d, sp, dl, 2);
                g.setColour (A (pal.accent, .7)); g.fillPath (d);
            }
        bool edge = false; int hover = drag == None ? noteAt (ns, hoverPos, edge) : -1;
        for (size_t i = 0; i < ns.size(); ++i)
        {
            auto& n = ns[i];
            float x = tx (n.start), w = std::max (2.5f, tx (n.start + n.len) - x - .8f), y = py (n.pitch) + .6f, h = rowH - 1.6f;
            if (x > G.getRight() || x + w < G.getX() || y > G.getBottom() || y + h < G.getY()) continue;
            R r (x, y, w, h); bool on = sel.count (n.start) > 0; float rad = std::min (2.5f, h / 3);
            if (n.mute)
            {
                fillRound (g, r, rad, A (pal.dim, .18));
                juce::Path rp; rp.addRoundedRectangle (r, rad); float dl[] = { 3, 2 }; juce::Path d; juce::PathStrokeType (1).createDashedStroke (d, rp, dl, 2);
                g.setColour (A (pal.dim, .6)); g.fillPath (d);
            }
            else
            {
                fillRoundV (g, r, rad, mix (pal.accent, juce::Colours::white, on ? .38 : .14), mix (pal.accent, juce::Colours::black, .25));
                fillRound (g, r, rad, A (juce::Colours::black, .45 * (1 - juce::jlimit (.05, 1.0, n.vel / 127.0))));   // velocity: how lit the note is
                strokeRound (g, r, rad, on ? juce::Colours::white : (int) i == hover ? A (juce::Colours::white, .8) : mix (pal.accent, juce::Colours::black, .55), on ? 1.3f : 1.f);
            }
            if (n.swoop != 0 && ! n.mute)
            {
                // the slide note, as FL Studio draws it: its own note at the pitch the 808 glides to, where the glide
                // starts and as long as it lasts, with the slide triangle, and a faint bend from the note into it
                auto sr = slideRect (n); float sx = sr.getX(), sy = sr.getY(), sw = sr.getWidth();
                if (sy + h > G.getY() && sy < G.getBottom())
                {
                    juce::Path bend; bend.startNewSubPath (sx, y + h / 2); bend.quadraticTo (sx + sw * .35f, y + h / 2, sx + sw, sy + h / 2);
                    g.setColour (A (juce::Colours::white, .45)); g.strokePath (bend, juce::PathStrokeType (1.f));
                    bool hvS = sr.contains (hoverPos);
                    fillRoundV (g, sr, rad, mix (pal.accent2, juce::Colours::white, hvS ? .45 : .25), mix (pal.accent2, juce::Colours::black, .2));
                    strokeRound (g, sr, rad, A (juce::Colours::white, hvS ? 1. : .75), on ? 1.3f : .8f);
                    if (h >= 5) { juce::Path tri; float tw = std::min (sw - 1, h * .75f); tri.addTriangle (sx + sw - tw, sy + h - 1, sx + sw - 1, sy + h - 1, sx + sw - 1, sy + 1.5f); g.setColour (A (juce::Colours::black, .75)); g.fillPath (tri); }
                }
            }
            if (n.slide && ! n.mute) { juce::Path tri; tri.addTriangle (x + 2, y + 1.5f, x + 2 + h * .55f, y + h / 2, x + 2, y + h - 1.5f); g.setColour (A (juce::Colours::white, .85)); g.fillPath (tri); }
            float fs = std::min (8.f, rowH - 2.5f);
            if (w > 22 && rowH >= 8)
                spaced (g, nameOf (n.pitch), fs, true, n.mute ? pal.dim : A (juce::Colours::black, .78), x + (n.slide ? h * .6f + 3 : 3), y + (h - fs) / 2 - 1, 0, 1);
            if ((int) i == hover && edge) line (g, x + w - 2, y + 2, x + w - 2, y + h - 2, A (juce::Colours::white, .9), 1.5f);
        }
        if (drag == Rubber)
        {
            R rr (std::min (down.x, hoverPos.x), std::min (down.y, hoverPos.y), std::abs (hoverPos.x - down.x), std::abs (hoverPos.y - down.y));
            g.setColour (A (pal.accent, .10)); g.fillRect (rr); g.setColour (A (pal.accent, .8)); g.drawRect (rr, 1);
        }
        if (drag == SliceD) { float sx = tx (snapRound (tickAtX (down.x), freeSnap)); line (g, sx, std::min (down.y, hoverPos.y) - 4, sx, std::max (down.y, hoverPos.y) + 4, juce::Colours::white, 1.4f); }
        if (proc.isRunning() || proc.internalPlay.load()) { float px = tx (proc.playTick()); g.setColour (A (pal.text, .75)); g.fillRect (px, G.getY(), 1.2f, G.getHeight()); }
    }
    // the keyboard
    {
        auto K = keysR();
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (K.toNearestInt());
        for (int n = topPitch; n > topPitch - rows && n >= kPMin; --n)
        {
            float y = py (n); bool black = isBlack (n), hv = keysR().contains (hoverPos) && pitchAt (hoverPos.y) == n;
            g.setColour (hv ? pal.accent : black ? hex (0x17181c) : hex (0xcfd0d4)); g.fillRect (K.getX(), y + .3f, black ? K.getWidth() * .7f : K.getWidth(), rowH - .6f);
            float fs = std::min (7.f, rowH - 1.5f);
            if (n % 12 == 0 || n % 12 == root) spaced (g, nameOf (n), fs, true, black ? pal.text : hex (0x222228), K.getX() + 2, y + (rowH - fs) / 2 - 1, 0, 1);
        }
    }
    // the ruler with the bars
    {
        auto Ru = ruler();
        fillRound (g, Ru, 3, A (juce::Colours::black, .3));
        int bars = std::max (1, ln->ticks / knokk::TPB), every = 1; while (tx (knokk::TPB * every) - tx (0) < 22) every *= 2;
        for (int b = 0; b < bars; b += every)
        {
            float x = tx (b * knokk::TPB); if (x < Ru.getX() - 1 || x > Ru.getRight()) continue;
            g.setColour (A (pal.text, .3)); g.fillRect (x, Ru.getY() + 6, .8f, Ru.getHeight() - 6);
            spaced (g, juce::String (b + 1), 6.5f, true, proc.barLocked (b) ? pal.accent : pal.soft (.8), x + 2, Ru.getY() + 2, 0, 1);
        }
        if (proc.isRunning() || proc.internalPlay.load())
        { float px = tx (proc.playTick()); juce::Path tri; tri.addTriangle (px - 4, Ru.getY(), px + 4, Ru.getY(), px, Ru.getY() + 6); g.setColour (pal.accent); g.fillPath (tri); }
    }
    // the control lane: VELOCITY or PAN (click its tab to switch, as FL's control target); Ctrl+drag selects notes by
    // time, left-drag sets the values under the mouse, right-drag draws a straight ramp
    {
        auto L = lane(), Tb = laneTab();
        fillRound (g, L, 4, A (juce::Colours::black, .3)); strokeRound (g, L, 4, pal.edge);
        bool tabHv = Tb.contains (hoverPos);
        fillRound (g, Tb.reduced (1), 4, A (tabHv ? pal.accent : juce::Colours::black, tabHv ? .22 : .3)); strokeRound (g, Tb.reduced (1), 4, A (pal.accent, tabHv ? .9 : .4));
        spaced (g, laneMode == 0 ? "VEL" : "PAN", 7, true, laneMode == 0 ? pal.text : pal.accent, Tb.getCentreX(), Tb.getY() + 8, .08f);
        spaced (g, laneMode == 0 ? "PAN" : "VEL", 5.2f, false, pal.soft (.55), Tb.getCentreX(), Tb.getY() + 22, .06f);
        spaced (g, U ("\xe2\x87\x84"), 7, false, pal.soft (.55), Tb.getCentreX(), Tb.getY() + 33, 0);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (L.toNearestInt());
        float base = L.getBottom() - 3, span = L.getHeight() - 6;
        if (laneMode == 1) { g.setColour (A (pal.text, .18)); g.fillRect (L.getX(), base - span * 64 / 127.f, L.getWidth(), .8f); }
        // the selection, shaded across the lane too
        if (! sel.empty())
            for (auto& n : ns) if (sel.count (n.start)) { g.setColour (A (pal.accent, .10)); g.fillRect (tx (n.start), L.getY(), std::max (2.f, tx (n.start + n.len) - tx (n.start)), L.getHeight()); }
        for (auto& n : ns)
        {
            float x = tx (n.start); if (x < L.getX() - 4 || x > L.getRight()) continue;
            int v = laneValue (n);
            float y = base - span * v / 127.f, from = laneMode == 0 ? base : base - span * 64 / 127.f;
            auto c = n.mute ? A (pal.dim, .5) : sel.count (n.start) ? juce::Colours::white : pal.accent;
            g.setColour (A (c, .5)); g.fillRect (x, std::min (y, from), 1.6f, std::abs (from - y));
            g.setColour (c); g.fillEllipse (x - 2.5f, y - 2.5f, 5, 5);
        }
        if (drag == LaneRubber)
        {
            // a box, as in the notes above (round 64): the values inside it are highlighted; a flat one takes the time
            float x0 = std::min (down.x, hoverPos.x), x1 = std::max (down.x, hoverPos.x);
            float y0 = juce::jlimit (L.getY(), L.getBottom(), std::min (down.y, hoverPos.y)), y1 = juce::jlimit (L.getY(), L.getBottom(), std::max (down.y, hoverPos.y));
            if (y1 - y0 < 4) { y0 = L.getY(); y1 = L.getBottom(); }
            g.setColour (A (pal.accent, .14)); g.fillRect (x0, y0, x1 - x0, y1 - y0);
            g.setColour (A (pal.accent, .9)); g.drawRect (R (x0, y0, x1 - x0, y1 - y0), 1);
        }
        if (drag == LaneLine) line (g, down.x, down.y, hoverPos.x, hoverPos.y, juce::Colours::white, 1.4f);
    }
    // a time range picked on the ruler, a zoom box, and the note properties box
    if (drag == RulerSel || drag == ZoomBox)
    {
        float x0 = std::min (down.x, hoverPos.x), x1 = std::max (down.x, hoverPos.x);
        auto G = grid();
        R zr = drag == ZoomBox ? R (x0, std::min (down.y, hoverPos.y), x1 - x0, std::abs (hoverPos.y - down.y)) : R (x0, G.getY(), x1 - x0, G.getHeight());
        g.setColour (A (pal.accent, .12)); g.fillRect (zr); g.setColour (A (pal.accent, .9)); g.drawRect (zr, 1);
    }
    if (propsAt >= 0)
    {
        auto ns2 = notes(); const PNote* pn = nullptr; for (auto& n : ns2) if (n.start == propsAt) pn = &n;
        if (pn == nullptr) propsAt = -1;
        else
        {
            auto B = propsBox();
            fillRound (g, B.translated (2, 3), 6, A (juce::Colours::black, .5));
            fillRound (g, B, 6, mix (pal.ink, juce::Colours::black, .2)); strokeRound (g, B, 6, A (pal.accent, .9), 1.2f);
            int nsel = sel.count (propsAt) && sel.size() > 1 ? (int) sel.size() : 1;
            spaced (g, "NOTE PROPERTIES" + (nsel > 1 ? face::DOT() + juce::String (nsel) + " NOTES" : face::DOT() + nameOf (pn->pitch)), 6.8f, true, pal.accent, B.getX() + 10, B.getY() + 6, .1f, 1);
            juce::String panTxt = pn->pan == 0 ? juce::String ("CENTRE") : pn->pan < 0 ? juce::String (-pn->pan) + " L" : juce::String (pn->pan) + " R";
            juce::String rows[7][2] = { { "VELOCITY", juce::String (pn->vel) }, { "PAN", panTxt }, { "SLIDE NOTE", pn->swoop == 0 ? juce::String ("OFF") : (pn->swoop > 0 ? "+" : "") + juce::String (pn->swoop) },
                                        { "PORTA (SLIDE IN)", pn->slide ? "ON" : "OFF" }, { "MUTE", pn->mute ? "ON" : "OFF" },
                                        { "START", juce::String (pn->start / knokk::TPB + 1) + ":" + juce::String (pn->start % knokk::TPB / 6 + 1) + ":" + juce::String (pn->start % 6) },
                                        { "LENGTH", juce::String (pn->len) + " TICKS" } };
            for (int r = 0; r < 7; ++r)
            {
                float y = B.getY() + 20 + r * 14.f;
                spaced (g, rows[r][0], 6, true, pal.soft (.75), B.getX() + 10, y + 2, .06f, 1);
                spaced (g, rows[r][1], 6.6f, true, pal.text, B.getX() + 130, y + 1.5f, .04f);
                for (int k = 0; k < 2; ++k)
                {
                    R b (B.getX() + 160 + k * 26, y, 22, 11.5f); bool hv = b.contains (hoverPos);
                    fillRound (g, b, 3, A (hv ? pal.accent : juce::Colours::white, hv ? .35 : .08)); strokeRound (g, b, 3, A (pal.accent, .6), .7f);
                    spaced (g, k == 0 ? U ("\xe2\x88\x92") : juce::String ("+"), 7.5f, true, pal.text, b.getCentreX(), b.getY() + 1, 0);
                }
            }
            for (int k = 0; k < 2; ++k)
            {
                R b (B.getX() + 10 + k * 104, B.getBottom() - 18, 96, 13); bool hv = b.contains (hoverPos);
                fillRound (g, b, 4, A (k == 0 ? pal.accent : juce::Colours::white, hv ? .55 : .2)); strokeRound (g, b, 4, A (pal.accent, .8), .8f);
                spaced (g, k == 0 ? "ACCEPT" : "RESET", 6.4f, true, pal.text, b.getCentreX(), b.getY() + 3, .1f);
            }
        }
    }
    if (showKeys)
    {
        // the shortcut sheet: FL Studio's piano-roll keys and mouse, as this roll answers them
        auto B = grid().reduced (6, 4);
        fillRound (g, B, 6, A (mix (pal.ink, juce::Colours::black, .3), .96)); strokeRound (g, B, 6, A (pal.accent, .9), 1.2f);
        const char* keysL[] = { "P B E C D T Z Y  TOOLS (N PAINT)", "CLICK  DRAW  -  RIGHT-DRAG  DELETE", "SHIFT+CLICK DRAG  DRAW TO LENGTH", "SHIFT+DRAG NOTE  COPY", "DRAG THEN SHIFT / CTRL  KEEP PITCH / TIME",
                                "EDGES  RESIZE END / START", "CTRL+DRAG  SELECT  (+SHIFT ADDS)", "CTRL+CLICK  NOTE IN / EMPTY: NONE", "RULER DRAG  SELECT A TIME", "CTRL+CLICK KEY  ALL OF A PITCH",
                                "DOUBLE-CLICK NOTE  PROPERTIES", "MIDDLE-DRAG  MOVE VIEW / KEYS: ZOOM", "ALT  NO SNAP  -  BACKSPACE SNAP OFF/ON" };
        const char* keysR[] = { "CTRL+A C X V B D  ALL COPY CUT PASTE DUP NONE", "CTRL+Z / CTRL+Y  UNDO / REDO", "CTRL+Q L U G  QUANTIZE LEGATO CHOP GLUE", "SHIFT+Q  QUANTIZE STARTS  -  SHIFT+I INVERT",
                                "ARROWS  TRANSPOSE / NUDGE  -  CTRL+UP/DN OCTAVE", "ALT+ARROWS  NUDGE 1 TICK  -  CTRL+SHIFT+L/R  LENGTH", "CTRL+INS / DEL  INSERT / REMOVE SPACE", "ALT+A R Q L U G Y  ARP RANDOM ... FLIP",
                                "ALT+K X W O  LIMIT LEVELS CLAW LFO  -  ALT+E RIFF", "ALT+M / ALT+SHIFT+M  MUTE / UNMUTE", "S SLIDE NOTE  O PORTA  M MUTE  F LANE", "ALT+WHEEL  VEL/PAN  -  CTRL+WHEEL ZOOM", "PGUP / PGDN ZOOM  -  SPACE PLAY  -  F1 THIS" };
        spaced (g, "KEYS AND MOUSE" + face::DOT() + "AS IN FL STUDIO'S PIANO ROLL", 7, true, pal.accent, B.getX() + 10, B.getY() + 6, .1f, 1);
        for (int i = 0; i < 13; ++i)
        {
            spaced (g, keysL[i], 5.6f, false, pal.text, B.getX() + 10, B.getY() + 20 + i * 14.5f, .03f, 1);
            spaced (g, keysR[i], 5.6f, false, pal.text, B.getCentreX() + 4, B.getY() + 20 + i * 14.5f, .03f, 1);
        }
    }
    // the scroll bar
    {
        auto S = scrollR(); fillRound (g, S, 3, A (pal.text, .06));
        float a = (float) (viewT0 / ln->ticks), b = (float) ((viewT0 + vt()) / ln->ticks);
        fillRound (g, R (S.getX() + a * S.getWidth(), S.getY(), std::max (12.f, (b - a) * S.getWidth()), S.getHeight()), 3, A (pal.accent, .55));
    }
}

juce::Rectangle<float> LineView::propsBox() const
{
    auto G = grid();
    float x = propsAt >= 0 ? tx (propsAt) + 12 : G.getX() + 20;
    if (x + 222 > G.getRight()) x = std::max (G.getX(), x - 246);
    return { x, G.getY() + 8, 222, 140 };
}

/// One field of the note properties box: -1 / +1 (FL's note properties: VEL, PAN, slide, porta, mute, time, length).
/// When the note is part of a selection, every selected note takes the change, as in FL.
void LineView::propsChange (int field, int dir)
{
    auto ns = notes(); int ticks = proc.currentLine()->ticks, snap = std::max (1, snapTicks());
    bool all = sel.count (propsAt) && sel.size() > 1;
    static const int swoops[] = { -12, 0, 3, 5, 7, 12, 19, 24 };
    int newAt = propsAt; std::set<int> newSel;
    for (auto& n : ns)
    {
        if (! (all ? sel.count (n.start) > 0 : n.start == propsAt)) continue;
        switch (field)
        {
            case 0: n.vel = juce::jlimit (1, 127, n.vel + dir * 5); break;
            case 1: n.pan = juce::jlimit (-64, 63, n.pan + dir * 8); break;
            case 2: { int k = 1; for (int i = 0; i < 8; ++i) if (swoops[i] == n.swoop) k = i; n.swoop = swoops[juce::jlimit (0, 7, k + dir)]; break; }
            case 3: n.slide = ! n.slide; break;
            case 4: n.mute = ! n.mute; break;
            case 5: { int to = juce::jlimit (0, ticks - 1, n.start + dir * snap); if (n.start == propsAt) newAt = to; n.start = to; break; }
            default: n.len = juce::jlimit (1, ticks - n.start, n.len + dir * snap); break;
        }
        if (all) newSel.insert (n.start);
    }
    if (all) sel = newSel;
    commit (ns, "Note properties");
    if (all) sel = newSel;
    propsAt = newAt;
    if (field == 0 || field == 2) for (auto& n : ns) if (n.start == propsAt) audition (n.pitch + (field == 2 ? n.swoop : 0));
}

void LineView::mouseMove (const juce::MouseEvent& e)
{
    hoverPos = pos (e);
    bool edge = false; auto ns = notes(); int i = noteAt (ns, hoverPos, edge);
    bool leftEdge = i >= 0 && ! edge && tx (ns[(size_t) i].start + ns[(size_t) i].len) - tx (ns[(size_t) i].start) > 12 && hoverPos.x - tx (ns[(size_t) i].start) < 3;
    setMouseCursor ((i >= 0 && (edge || leftEdge) && (tool == Draw || tool == Paint)) ? juce::MouseCursor::LeftRightResizeCursor
                  : tool == Erase || tool == Slice ? juce::MouseCursor::CrosshairCursor
                  : tool == PlayT ? juce::MouseCursor::PointingHandCursor
                  : tool == ZoomT ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
    repaint();
    if (onHover) onHover();   // the info line under the roll
}

void LineView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    down = hoverPos = pos (e); drag = None; changed = false; freeSnap = e.mods.isAltDown();
    auto ns = notes(); before = ns;
    bool right = e.mods.isPopupMenu(), ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown(), shift = e.mods.isShiftDown();
    // the note properties box answers first; a click outside it closes it
    if (propsAt >= 0)
    {
        auto B = propsBox();
        if (B.contains (down))
        {
            for (int r = 0; r < 7; ++r)
                for (int k = 0; k < 2; ++k)
                    if (R (B.getX() + 160 + k * 26, B.getY() + 20 + r * 14.f, 22, 11.5f).contains (down)) { if (r < 7) propsChange (r, k == 0 ? -1 : 1); return; }
            if (R (B.getX() + 10, B.getBottom() - 18, 96, 13).contains (down)) { propsAt = -1; proc.statusText = "Note properties set"; repaint(); return; }
            if (R (B.getX() + 114, B.getBottom() - 18, 96, 13).contains (down)) { commit (propsBefore, "Note properties put back"); return; }
            return;
        }
        propsAt = -1; repaint();
    }
    if (e.mods.isMiddleButtonDown())
    {
        if (keysR().contains (down)) { drag = KeyZoom; handTop = topPitch; handT0 = rowH; return; }   // FL: middle-drag the keyboard zooms vertically
        if (grid().contains (down) || lane().contains (down))
        { drag = Hand; handT0 = viewT0; handTop = topPitch; setMouseCursor (juce::MouseCursor::DraggingHandCursor); return; }   // FL: middle-drag moves the view
    }
    if (keysR().contains (down))
    {
        int p = juce::jlimit (kPMin, kPMax, pitchAt (down.y));
        if (ctrl || shift)   // FL: Ctrl+click a key selects every note of that pitch (Shift adds)
        {
            if (! shift) sel.clear();
            for (auto& n : ns) if (n.pitch == p) sel.insert (n.start);
            proc.statusText = juce::String ((int) sel.size()) + " notes selected"; repaint(); return;
        }
        audition (p); return;
    }
    if (scrollR().contains (down)) { drag = Scroll; mouseDrag (e); return; }
    if (laneTab().contains (down)) { laneMode = 1 - laneMode; proc.statusText = laneMode == 0 ? "Control lane: VELOCITY (F switches)" : "Control lane: PAN - up is right, down is left, the line is centre (F switches)"; repaint(); return; }
    if (lane().contains (down))
    {
        auto L = lane();
        if (ctrl || tool == Select) { if (! shift) sel.clear(); drag = LaneRubber; repaint(); return; }
        if (e.mods.isAltDown() && ! right)
        {
            // FL: Alt+click resets the property (velocity 100, pan centre) of the note there
            int t = (int) tickAtX (down.x), best = -1; double bd = 1e9;
            for (size_t i = 0; i < ns.size(); ++i) { double d = std::abs (ns[i].start - t); if (d < bd) { bd = d; best = (int) i; } }
            if (best >= 0) { snapshot(); if (laneMode == 0) ns[(size_t) best].vel = 100; else ns[(size_t) best].pan = 0; commit (ns, laneMode == 0 ? "Velocity reset to 100" : "Pan reset to centre"); }
            return;
        }
        // FL / MPC: the bars can be highlighted and moved together (round 58). A plain drag where no note is starts a
        // highlight across the lane; a drag on a highlighted bar moves every highlighted value by the same amount.
        // round 64: like the notes above, a drag that doesn't start on a bar's value dot highlights (VEL and PAN alike);
        // a drag on a dot sets the values, and on a highlighted dot moves all the highlighted ones together
        if (! right)
        {
            float base = L.getBottom() - 3, span = L.getHeight() - 6;
            int best = -1; float bd = 1e9f;
            for (size_t i = 0; i < ns.size(); ++i)
            {
                float dx = std::abs (tx (ns[i].start) - down.x), dy = std::abs (base - span * laneValue (ns[i]) / 127.f - down.y);
                if (dx <= 5 && dy <= 8 && dx + dy < bd) { bd = dx + dy; best = (int) i; }
            }
            if (best < 0) { if (! shift) sel.clear(); drag = LaneRubber; repaint(); return; }
            if (sel.size() > 1 && sel.count (ns[(size_t) best].start)) { snapshot(); drag = LaneGroup; return; }
        }
        snapshot();
        drag = right ? LaneLine : Lane;
        if (drag == Lane) mouseDrag (e);
        return;
    }
    if (ruler().contains (down))
    {
        // FL: Ctrl+drag (or a double-click and drag) on the ruler picks a time range; a plain click moves the play
        // position (KNOKKIN's own clock in the standalone app; in a DAW its transport sets the position)
        if (ctrl || e.getNumberOfClicks() > 1) { drag = RulerSel; if (! shift) sel.clear(); repaint(); return; }
        // round 63: a plain drag along the ruler highlights every note in that time (fast, like the lane below);
        // a click without moving sets the play position (mouseUp)
        drag = RulerPick; anchor = shift ? 1 : 0; return;
    }
    if (! grid().contains (down)) return;
    downTick = (int) tickAtX (down.x); downPitch = pitchAt (down.y); pasteAt = snapFloor (downTick, freeSnap);
    bool edge = false; int hit = noteAt (ns, down, edge);
    bool leftEdge = hit >= 0 && ! edge && tx (ns[(size_t) hit].start + ns[(size_t) hit].len) - tx (ns[(size_t) hit].start) > 12 && down.x - tx (ns[(size_t) hit].start) < 3;
    // a slide note answers first: FL Studio keeps it a note of its own (drag it to move it in time and pitch, drag its
    // end to set how long the glide takes, right-click deletes it)
    {
        bool sEdge = false; int sHit = (tool == Draw || tool == Paint || tool == Select) && ! ctrl ? slideAt (ns, down, sEdge) : -1;
        if (sHit >= 0)
        {
            auto n = ns[(size_t) sHit];
            snapshot();
            if (right) { ns[(size_t) sHit].swoop = 0; commit (ns, "Slide note deleted"); drag = EraseD; changed = true; return; }
            anchor = n.start; drag = sEdge ? SlideLen : SlideMove; lastPaint = n.pitch + n.swoop; changed = false;
            if (! sel.count (n.start)) { sel.clear(); sel.insert (n.start); }
            audition (n.pitch + n.swoop); repaint(); return;
        }
    }
    if (tool == ZoomT)
    {
        if (right) { fit(); return; }
        drag = ZoomBox; repaint(); return;
    }
    if (tool == PlayT) { drag = Scrub; lastPaint = -1; mouseDrag (e); return; }
    if (ctrl && e.mods.isRightButtonDown()) { drag = ZoomBox; repaint(); return; }   // FL: Ctrl+right-drag zooms to a box
    if (ctrl && hit >= 0 && ! right)
    {
        // FL: Ctrl+click a note adds it to (Ctrl+Shift: takes it out of) the selection
        int st = ns[(size_t) hit].start;
        if (shift && sel.count (st)) sel.erase (st); else sel.insert (st);
        proc.statusText = juce::String ((int) sel.size()) + " notes selected"; repaint(); return;
    }
    if (ctrl || tool == Select)
    {
        if (tool == Select && hit >= 0 && ! ctrl)
        {
            int st = ns[(size_t) hit].start;
            if (shift) { if (sel.count (st)) sel.erase (st); else sel.insert (st); repaint(); return; }   // FL: Shift in select mode adds/removes
            if (! sel.count (st)) { sel.clear(); sel.insert (st); }
            snapshot(); drag = Move; anchor = st; copyDrag = false; return;
        }
        if (! shift) sel.clear();   // FL: Ctrl+drag makes a new selection, Ctrl+Shift adds to it
        drag = Rubber; repaint(); return;
    }
    switch (tool)
    {
        case Draw:
        case Paint:
            if (hit >= 0)
            {
                auto n = ns[(size_t) hit];
                if (right)
                {
                    snapshot();
                    if (sel.count (n.start)) { std::vector<PNote> keep; for (auto& m : ns) if (! sel.count (m.start)) keep.push_back (m); sel.clear(); commit (keep, "Deleted the selected notes"); }
                    else { ns.erase (ns.begin() + hit); commit (ns, "Deleted a note"); }
                    drag = EraseD; changed = true;   // keep the right button down to delete more
                    return;
                }
                if (! sel.count (n.start)) { sel.clear(); sel.insert (n.start); }
                snapshot();
                lastLen = n.len;   // FL: clicking a note makes its length the one new notes get
                if (edge) { drag = Resize; anchor = n.start; return; }
                if (leftEdge) { drag = ResizeL; anchor = n.start; return; }   // FL's "allow resizing from left"
                drag = Move; anchor = n.start; copyDrag = shift; audition (n.pitch); return;
            }
            if (right) { snapshot(); drag = EraseD; return; }   // FL: right-drag over empty space deletes what it crosses
            if (tool == Paint) { snapshot(); drag = PaintD; lastPaint = -1; muteTo = false; mouseDrag (e); return; }
            if (slideDraw && ! shift)
            {
                // FL Studio's slide toggle: a note drawn over a note that plays there becomes its slide note; the 808
                // glides from that note to this pitch where it starts, over its length
                int t = snapFloor (downTick, freeSnap), at = -1;
                for (size_t i = 0; i < ns.size(); ++i) if (t >= ns[i].start && t < ns[i].start + ns[i].len) at = (int) i;
                if (at < 0) { proc.statusText = "A slide note glides the note playing under it: draw it over a note (SLIDE NOTE is on)"; repaint(); return; }
                auto& m = ns[(size_t) at];
                int p = fitPitch (downPitch);
                if (p == m.pitch) { proc.statusText = "Draw the slide note above or below its note: the 808 glides to that pitch"; repaint(); return; }
                snapshot();
                m.swoop = juce::jlimit (-24, 36, p - m.pitch); m.swAt = juce::jlimit (0, std::max (0, m.len - 1), t - m.start);
                m.swLen = juce::jlimit (1, 255, std::min (std::max (2, snapTicks()), m.start + m.len - t));
                commit (ns, "Slide note: " + nameOf (m.pitch) + " glides to " + nameOf (m.pitch + m.swoop) + " - drag it to move, drag its end for the glide length");
                before = notes(); anchor = m.start; drag = SlideMove; changed = true; lastPaint = p; audition (p);
                return;
            }
            if (! shift) { snapshot(); drag = PendingDraw; return; }   // round 63: a click draws (mouseUp), a drag highlights
            {
                snapshot();
                PNote n; n.start = snapFloor (downTick, freeSnap); n.len = shift ? std::max (1, snapTicks()) : lastLen; n.pitch = fitPitch (downPitch); n.vel = 100;
                ns.push_back (n); sel.clear(); sel.insert (n.start);
                commit (ns, "Added " + nameOf (n.pitch));
                before = notes(); anchor = n.start; changed = true; audition (n.pitch);
                drag = shift ? DrawLen : Move; copyDrag = false;   // FL: Shift+click and drag draws the note to its length
            }
            return;
        case Slice: snapshot(); drag = SliceD; return;
        case Erase: snapshot(); drag = EraseD; mouseDrag (e); return;
        case Mute: if (right && hit >= 0) { snapshot(); ns.erase (ns.begin() + hit); commit (ns, "Deleted a note"); return; }
                   snapshot(); drag = MuteD; muteTo = hit >= 0 ? ! ns[(size_t) hit].mute : true; mouseDrag (e); return;
        default: return;
    }
}

void LineView::mouseDrag (const juce::MouseEvent& e)
{
    hoverPos = pos (e);
    int ticks = proc.currentLine()->ticks;
    switch (drag)
    {
        case Move:
        {
            // FL: Shift held at the click copies; pressed after the click, Shift keeps the pitch and Ctrl keeps the time
            bool lockPitch = e.mods.isShiftDown() && ! copyDrag, lockTime = e.mods.isCtrlDown();
            int dt = lockTime ? 0 : snapRound (tickAtX (hoverPos.x), freeSnap || e.mods.isAltDown()) - snapRound (downTick, freeSnap || e.mods.isAltDown());
            int dp = lockPitch ? 0 : pitchAt (hoverPos.y) - downPitch;
            std::vector<PNote> out; std::set<int> moved;
            for (auto& n : before)
            {
                if (! sel.count (n.start) && n.start != anchor) { out.push_back (n); continue; }
                if (copyDrag) out.push_back (n);
                PNote m = n; m.start = juce::jlimit (0, ticks - 1, n.start + dt); m.pitch = fitPitch (n.pitch + dp);
                out.push_back (m); moved.insert (m.start);
            }
            sel = moved; commit (out, {});
            sel = moved; changed = true;
            for (auto& n : before) if (n.start == anchor) { int p = fitPitch (n.pitch + dp); if (p != lastPaint) { audition (p); lastPaint = p; } }
            proc.statusText = (copyDrag ? "Copy " : "Move ") + juce::String (dt >= 0 ? "+" : "") + juce::String (dt) + " ticks, " + (dp >= 0 ? "+" : "") + juce::String (dp) + " semitones"
                            + (lockPitch ? " (pitch kept)" : lockTime ? " (time kept)" : "");
            return;
        }
        case PendingDraw:
            if (hoverPos.getDistanceFrom (down) > 4) { if (! undoS.empty()) undoS.pop_back(); sel.clear(); drag = Rubber; }
            repaint(); return;
        case RulerPick:
            if (std::abs (hoverPos.x - down.x) > 4) { if (anchor == 0) sel.clear(); drag = RulerSel; }
            repaint(); return;
        case SlideMove:
        case SlideLen:
        {
            std::vector<PNote> out = before; PNote* m = nullptr; int orig = 0;
            for (auto& n : out) if (n.start == anchor) { m = &n; orig = n.swAt; }
            if (m == nullptr) return;
            bool free = freeSnap || e.mods.isAltDown();
            if (drag == SlideMove)
            {
                int dt = snapRound (tickAtX (hoverPos.x), free) - snapRound (tickAtX (down.x), free);
                m->swAt = juce::jlimit (0, std::max (0, m->len - 1), orig + dt);
                int p = fitPitch (pitchAt (hoverPos.y));
                if (p != m->pitch) m->swoop = juce::jlimit (-24, 36, p - m->pitch);
            }
            else m->swLen = juce::jlimit (1, 255, snapRound (tickAtX (hoverPos.x), free) - (m->start + m->swAt));
            juce::String msg = "Slide note: " + nameOf (m->pitch) + " glides to " + nameOf (m->pitch + m->swoop) + ", " + juce::String (m->swAt) + " ticks in, over " + juce::String (m->swLen) + " ticks";
            int target = m->pitch + m->swoop;
            commit (out, msg); changed = true;
            if (drag == SlideMove && target != lastPaint) { lastPaint = target; audition (target); }
            return;
        }
        case DrawLen:
        {
            int end = std::max (anchor + 1, snapRound (tickAtX (hoverPos.x), freeSnap || e.mods.isAltDown()));
            std::vector<PNote> out;
            for (auto& n : before) { PNote m = n; if (n.start == anchor) { m.len = juce::jlimit (1, ticks - n.start, end - n.start); lastLen = m.len; } out.push_back (m); }
            commit (out, "Length " + juce::String (lastLen) + " ticks"); changed = true; return;
        }
        case Resize:
        {
            int end = std::max (1, snapRound (tickAtX (hoverPos.x), freeSnap || e.mods.isAltDown()));
            int ref = 0; for (auto& n : before) if (n.start == anchor) ref = end - n.start - n.len;
            std::vector<PNote> out;
            for (auto& n : before) { PNote m = n; if (sel.count (n.start)) m.len = juce::jlimit (1, ticks - n.start, n.len + ref); out.push_back (m); if (n.start == anchor) lastLen = m.len; }
            commit (out, "Length " + juce::String (lastLen) + " ticks"); changed = true; return;
        }
        case ResizeL:
        {
            // the start moves and the end stays (every selected note by the same amount)
            int st = snapRound (tickAtX (hoverPos.x), freeSnap || e.mods.isAltDown());
            int d = 0; for (auto& n : before) if (n.start == anchor) d = juce::jlimit (-n.start, n.len - 1, st - n.start);
            std::vector<PNote> out; std::set<int> ns2;
            for (auto& n : before)
            {
                PNote m = n;
                if (sel.count (n.start)) { int dd = juce::jlimit (-n.start, n.len - 1, d); m.start += dd; m.len -= dd; ns2.insert (m.start); }
                out.push_back (m);
            }
            sel = ns2; commit (out, "Start moved " + juce::String (d >= 0 ? "+" : "") + juce::String (d) + " ticks"); sel = ns2; changed = true; return;
        }
        case PaintD:
        {
            int t = snapFloor (tickAtX (hoverPos.x), freeSnap); if (t == lastPaint || t < 0 || t >= ticks) return;
            lastPaint = t; auto ns = notes();
            if (muteTo) ns.erase (std::remove_if (ns.begin(), ns.end(), [&] (const PNote& n) { return t >= n.start && t < n.start + n.len; }), ns.end());
            else
            {
                bool taken = false; for (auto& n : ns) if (t >= n.start && t < n.start + n.len) taken = true;
                if (! taken) { PNote n; n.start = t; n.len = std::max (1, std::min (lastLen, snapTicks())); n.pitch = fitPitch (pitchAt (hoverPos.y)); ns.push_back (n); audition (n.pitch); }
            }
            commit (ns, muteTo ? "Painting notes out" : "Painting notes"); changed = true; return;
        }
        case EraseD:
        {
            auto ns = notes(); bool edge; int hit = noteAt (ns, hoverPos, edge);
            if (hit >= 0) { ns.erase (ns.begin() + hit); commit (ns, "Erased a note"); changed = true; }
            return;
        }
        case MuteD:
        {
            auto ns = notes(); bool edge; int hit = noteAt (ns, hoverPos, edge);
            if (hit >= 0 && ns[(size_t) hit].mute != muteTo) { ns[(size_t) hit].mute = muteTo; commit (ns, muteTo ? "Muted a note" : "Unmuted a note"); changed = true; }
            return;
        }
        case Scrub:
        {
            // the play tool: the note under the mouse sounds (FL's playback / scrub)
            auto ns = notes(); int t = (int) tickAtX (hoverPos.x);
            for (auto& n : ns) if (t >= n.start && t < n.start + n.len && n.start != lastPaint) { lastPaint = n.start; audition (n.pitch + n.swoop); proc.statusText = "Playing " + nameOf (n.pitch); }
            return;
        }
        case Lane:
        {
            // the value under the mouse goes to the note there (only selected notes take it when some are selected)
            auto L = lane(); int t = (int) tickAtX (hoverPos.x); auto ns = notes();
            int v = juce::jlimit (0, 127, (int) std::round ((L.getBottom() - 3 - hoverPos.y) / (L.getHeight() - 6) * 127));
            int best = -1; double bd = 1e9;
            for (size_t i = 0; i < ns.size(); ++i)
            {
                if (! sel.empty() && ! sel.count (ns[i].start)) continue;
                double d = std::abs (ns[i].start - t); if (t >= ns[i].start && t < ns[i].start + ns[i].len) d = 0; if (d < bd) { bd = d; best = (int) i; }
            }
            if (best >= 0 && bd < snapTicks() * 2 + 6)
            {
                setLaneValue (ns[(size_t) best], v);
                commit (ns, laneMode == 0 ? "Velocity " + juce::String (ns[(size_t) best].vel)
                                          : "Pan " + juce::String (ns[(size_t) best].pan == 0 ? juce::String ("centre") : ns[(size_t) best].pan < 0 ? juce::String (-ns[(size_t) best].pan) + " left" : juce::String (ns[(size_t) best].pan) + " right"));
                changed = true;
            }
            return;
        }
        case LaneGroup:
        {
            // every highlighted bar moves by the same amount (each stays within 0..127)
            auto L = lane(); int d = (int) std::round ((down.y - hoverPos.y) / (L.getHeight() - 6) * 127);
            auto ns = before; int moved = 0;
            for (auto& n : ns) if (sel.count (n.start)) { setLaneValue (n, juce::jlimit (0, 127, laneValue (n) + d)); ++moved; }
            commit (ns, juce::String (laneMode == 0 ? "Velocity " : "Pan ") + (d >= 0 ? "+" : "") + juce::String (d) + " on " + juce::String (moved) + " highlighted notes");
            changed = true; return;
        }
        case LaneRubber: case LaneLine: case RulerSel: case ZoomBox: repaint(); return;
        case Hand:
        {
            auto G = grid();
            viewT0 = handT0 - (hoverPos.x - down.x) / G.getWidth() * vt();
            topPitch = handTop + (int) std::round ((hoverPos.y - down.y) / rowH);
            clamp(); repaint(); return;
        }
        case KeyZoom:
        {
            rowH = juce::jlimit (5.f, 20.f, (float) handT0 + (down.y - hoverPos.y) / 12.f);
            clamp(); repaint(); return;
        }
        case Scroll: { auto S = scrollR(); viewT0 = (hoverPos.x - S.getX()) / S.getWidth() * ticks - vt() / 2; clamp(); repaint(); return; }
        case Rubber: case SliceD: repaint(); return;
        default: return;
    }
}

void LineView::mouseUp (const juce::MouseEvent&)
{
    auto ns = notes();
    if (drag == Rubber)
    {
        float x0 = std::min (down.x, hoverPos.x), x1 = std::max (down.x, hoverPos.x), y0 = std::min (down.y, hoverPos.y), y1 = std::max (down.y, hoverPos.y);
        if (x1 - x0 < 3 && y1 - y0 < 3) { sel.clear(); proc.statusText = "Nothing selected"; }   // FL: Ctrl+click on empty space deselects
        else
        {
            for (auto& n : ns)
            {
                float nx0 = tx (n.start), nx1 = tx (n.start + n.len), ny = py (n.pitch) + rowH / 2;
                if (nx1 >= x0 && nx0 <= x1 && ny >= y0 && ny <= y1) sel.insert (n.start);
            }
            proc.statusText = juce::String ((int) sel.size()) + " notes selected";
        }
    }
    else if (drag == RulerSel || drag == LaneRubber)
    {
        double t0 = tickAtX (std::min (down.x, hoverPos.x)), t1 = tickAtX (std::max (down.x, hoverPos.x));
        auto L = lane(); float base = L.getBottom() - 3, span = L.getHeight() - 6;
        float y0 = std::min (down.y, hoverPos.y), y1 = std::max (down.y, hoverPos.y);
        bool box = drag == LaneRubber && y1 - y0 >= 4;
        for (auto& n : ns)
        {
            float vy = base - span * laneValue (n) / 127.f;
            if (box ? (n.start >= t0 - 1 && n.start <= t1 && vy >= y0 - 3 && vy <= y1 + 3) : (n.start + n.len > t0 && n.start <= t1)) sel.insert (n.start);
        }
        proc.statusText = juce::String ((int) sel.size()) + " notes selected" + (drag == LaneRubber ? " - drag a highlighted bar to move them all, right-drag for a ramp" : " in that time");
    }
    else if (drag == ZoomBox)
    {
        float x0 = std::min (down.x, hoverPos.x), x1 = std::max (down.x, hoverPos.x);
        if (x1 - x0 < 4) zoom (1.6, down.x);   // a click zooms out
        else
        {
            int ticks = proc.currentLine()->ticks;
            double a = tickAtX (x0), b = tickAtX (x1);
            viewLen = std::max (24.0, b - a); viewT0 = a; if (viewLen >= ticks) viewLen = 0;
            int pTop = pitchAt (std::min (down.y, hoverPos.y)); if (std::abs (hoverPos.y - down.y) > 8) topPitch = pTop + 1;
            clamp();
        }
    }
    else if (drag == SliceD)
    {
        int cut = snapRound (tickAtX (down.x), freeSnap); int p0 = pitchAt (std::min (down.y, hoverPos.y)), p1 = pitchAt (std::max (down.y, hoverPos.y));
        std::vector<PNote> out; int cuts = 0;
        for (auto& n : ns)
        {
            if (cut > n.start && cut < n.start + n.len && n.pitch <= p0 && n.pitch >= p1)
            { PNote a = n, b = n; a.len = cut - n.start; b.start = cut; b.len = n.start + n.len - cut; b.slide = false; b.swoop = 0; out.push_back (a); out.push_back (b); ++cuts; }
            else out.push_back (n);
        }
        if (cuts > 0) commit (out, "Sliced " + juce::String (cuts) + (cuts == 1 ? " note" : " notes"));
        else if (! undoS.empty()) undoS.pop_back();
    }
    else if (drag == LaneLine)
    {
        // a straight line from where the right button went down to where it came up, across the notes between
        auto L = lane();
        auto val = [&] (float y) { return juce::jlimit (0, 127, (int) std::round ((L.getBottom() - 3 - y) / (L.getHeight() - 6) * 127)); };
        float xa = down.x, xb = hoverPos.x; int va = val (down.y), vb = val (hoverPos.y);
        if (xb < xa) { std::swap (xa, xb); std::swap (va, vb); }
        double ta = tickAtX (xa), tb = tickAtX (xb); int set = 0;
        for (auto& n : ns)
            if (n.start >= ta && n.start <= tb && (sel.empty() || sel.count (n.start)))
            { double f = tb > ta ? (n.start - ta) / (tb - ta) : 0; setLaneValue (n, (int) std::round (va + (vb - va) * f)); ++set; }
        if (set > 0) commit (ns, juce::String (laneMode == 0 ? "Velocity" : "Pan") + " ramp over " + juce::String (set) + " notes");
        else if (! undoS.empty()) undoS.pop_back();
    }
    else if (drag == PendingDraw)
    {
        // a click on empty space draws a note there (a drag would have highlighted)
        PNote n; n.start = snapFloor (downTick, freeSnap); n.len = lastLen; n.pitch = fitPitch (downPitch); n.vel = 100;
        ns.push_back (n); sel.clear(); sel.insert (n.start);
        commit (ns, "Added " + nameOf (n.pitch)); audition (n.pitch);
    }
    else if (drag == RulerPick)
    {
        if (juce::JUCEApplicationBase::isStandaloneApp())
        { proc.playFrom (snapFloor (tickAtX (down.x), freeSnap) / (double) knokk::BEAT); proc.statusText = "Playing from bar " + juce::String (snapFloor (tickAtX (down.x), freeSnap) / knokk::TPB + 1) + " - drag along the ruler to highlight a time"; }
        else proc.statusText = "Your DAW sets the play position: click its own timeline (drag along this ruler to highlight a time)";
    }
    else if (drag == Hand || drag == KeyZoom) setMouseCursor (juce::MouseCursor::NormalCursor);
    else if (drag != None && drag != Scroll && drag != Scrub && ! changed && ! undoS.empty()) undoS.pop_back();   // nothing changed: no undo step    drag = None; lastPaint = -1; copyDrag = false; repaint();
    if (auto* p = getParentComponent()) p->repaint();
}

/// FL: double-click a note opens its properties (velocity, pan, slide note, porta, mute, start, length); for a note
/// in a selection, the changes go to the whole selection. Double-click the ruler fits the view.
void LineView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto p = pos (e); auto ns = notes(); bool edge;
    if (ruler().contains (p)) { fit(); return; }
    if (propsAt >= 0 && propsBox().contains (p)) return;
    int i = noteAt (ns, p, edge);
    if (i < 0) return;
    if (! sel.count (ns[(size_t) i].start)) { sel.clear(); sel.insert (ns[(size_t) i].start); }
    snapshot();
    propsBefore = ns; propsAt = ns[(size_t) i].start; drag = None;
    proc.statusText = "Note properties: click - and + (ACCEPT closes, RESET puts it back)";
    repaint();
}

void LineView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto p = pos (e); float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
    if (d == 0) return;
    int dir = d > 0 ? 1 : -1;
    if (propsAt >= 0 && propsBox().contains (p))
    {
        auto B = propsBox(); int r = (int) ((p.y - B.getY() - 20) / 14); if (r >= 0 && r < 7) propsChange (r, dir);
        return;
    }
    bool ctrl = e.mods.isCtrlDown() || e.mods.isCommandDown();
    if (e.mods.isAltDown())
    {
        // FL: Alt+wheel changes the lane's property (velocity or pan) of the note under the mouse (or of the selection when it
        // is in it); Ctrl+Alt fine-tunes; Shift+Alt nudges the note in time
        auto ns = notes(); bool edge; int i = noteAt (ns, p, edge);
        if (i < 0) return;
        snapshot();
        bool all = sel.count (ns[(size_t) i].start) > 0;
        if (e.mods.isShiftDown())
        {
            int ticks = proc.currentLine()->ticks, step = ctrl ? 1 : std::max (1, snapTicks());
            std::set<int> ns2;
            for (auto& n : ns) if (all ? sel.count (n.start) > 0 : &n == &ns[(size_t) i]) { n.start = juce::jlimit (0, ticks - 1, n.start + dir * step); ns2.insert (n.start); }
            if (all) sel = ns2;
            commit (ns, "Nudged " + juce::String (dir * step) + " ticks"); if (all) sel = ns2;
            return;
        }
        int step = ctrl ? 1 : 5;
        for (auto& n : ns) if (all ? sel.count (n.start) > 0 : &n == &ns[(size_t) i]) setLaneValue (n, laneValue (n) + dir * step);
        commit (ns, juce::String (laneMode == 0 ? "Velocity " : "Pan ") + juce::String (laneValue (ns[(size_t) i]) - (laneMode == 0 ? 0 : 64)));
        return;
    }
    if (ctrl && e.mods.isShiftDown()) { rowH = juce::jlimit (5.f, 20.f, rowH + dir); clamp(); repaint(); return; }   // vertical zoom
    if (ctrl) { zoom (d > 0 ? .8 : 1.25, p.x); return; }                                       // FL: Ctrl+wheel zooms
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY)) { viewT0 -= d * vt() * .5; clamp(); repaint(); return; }
    topPitch += dir * 2; clamp(); repaint();
}

bool LineView::keyPressed (const juce::KeyPress& kp)
{
    auto m = kp.getModifiers(); int code = kp.getKeyCode();
    auto ch = juce::CharacterFunctions::toUpperCase (kp.getTextCharacter());
    bool ctrl = m.isCommandDown() || m.isCtrlDown();
    auto is = [&] (char c) { return code == c || code == c + 32 || ch == (juce::juce_wchar) c; };
    auto done = [&] { if (auto* p = getParentComponent()) p->repaint(); repaint(); return true; };
    if (code == juce::KeyPress::F1Key || (showKeys && code == juce::KeyPress::escapeKey)) { showKeys = ! showKeys && code == juce::KeyPress::F1Key; return done(); }
    if (propsAt >= 0 && (code == juce::KeyPress::escapeKey || code == juce::KeyPress::returnKey)) { propsAt = -1; return done(); }
    if (ctrl)
    {
        if (is ('Z')) { if (m.isShiftDown()) redo(); else undo(); return done(); }
        if (is ('Y')) { redo(); return done(); }
        if (is ('A')) { op ("selall"); return true; }
        if (is ('C')) { op ("copy"); return true; }
        if (is ('X')) { op ("cut"); return true; }
        if (is ('V')) { op ("paste"); return true; }
        if (is ('B')) { op ("dup"); return true; }
        if (is ('Q')) { op ("quantize"); return true; }
        if (is ('L')) { op ("legato"); return true; }
        if (is ('G')) { op ("glue"); return true; }
        if (is ('U')) { op ("chop"); return true; }
        if (is ('D')) { op ("deselect"); return true; }
        if (is ('I')) { op ("invert"); return true; }
        if (code == juce::KeyPress::upKey) { op ("octup"); return true; }                // FL: Ctrl+Up/Down a whole octave
        if (code == juce::KeyPress::downKey) { op ("octdown"); return true; }
        if (code == juce::KeyPress::leftKey) { op (m.isShiftDown() ? "shorter" : "selprev"); return true; }   // the note before / after; Ctrl+Shift: shorter / longer
        if (code == juce::KeyPress::rightKey) { op (m.isShiftDown() ? "longer" : "selnext"); return true; }
        if (code == juce::KeyPress::insertKey) { op ("inserttime"); return true; }      // FL: Ctrl+Ins / Ctrl+Del insert or remove space
        if (code == juce::KeyPress::deleteKey) { op ("deletetime"); return true; }
        return false;
    }
    if (m.isAltDown())
    {
        // FL's Alt tools, run straight away on the selection (or every note)
        if (code == juce::KeyPress::leftKey) { op ("nudgel"); return true; }             // FL: Alt+arrows nudge by the smallest step
        if (code == juce::KeyPress::rightKey) { op ("nudger"); return true; }
        if (code == juce::KeyPress::upKey) { op ("up"); return true; }
        if (code == juce::KeyPress::downKey) { op ("down"); return true; }
        if (is ('M')) { op (m.isShiftDown() ? "unmutesel" : "mutesel"); return true; }   // FL: Alt+M mute, Alt+Shift+M unmute
        if (is ('A')) { op ("arp"); return true; }
        if (is ('R')) { op ("random"); return true; }
        if (is ('Q')) { op ("quantize"); return true; }
        if (is ('L')) { op ("legato"); return true; }
        if (is ('U')) { op ("chop"); return true; }
        if (is ('G')) { op ("glue"); return true; }
        if (is ('Y')) { op ("fliph"); return true; }
        if (is ('K')) { op ("limit"); return true; }                                    // FL: Limit - into the 808's range
        if (is ('X')) { op ("levels"); return true; }                                   // FL: Scale levels - velocities rise across
        if (is ('W')) { op ("claw"); return true; }                                     // FL: Claw machine - every other note out
        if (is ('O')) { op ("lfo"); return true; }                                      // FL: LFO - velocities in a wave
        if (is ('E')) { proc.knokk (true); fit(); proc.statusText = "Riff: a new KNOKK pattern - Ctrl+Z on the front brings the last one back"; return done(); }
        if (is ('H')) { op ("humanize"); return true; }
        if (is ('S')) { op ("toscale"); return true; }
    }
    if (m.isShiftDown() && is ('Q')) { op ("qstart"); return true; }                     // FL: Shift+Q quantizes start times only
    if (m.isShiftDown() && is ('I')) { op ("invert"); return true; }                     // FL: Shift+I inverts the selection
    if (code == juce::KeyPress::spaceKey)
    {
        // in a DAW the Space bar is the DAW's: it goes on to FL Studio's play/stop and KNOKKIN follows the transport;
        // the standalone app has no DAW, so there it plays and stops KNOKKIN
        if (! juce::JUCEApplicationBase::isStandaloneApp()) return false;
        proc.internalPlay.store (! proc.internalPlay.load()); proc.statusText = proc.internalPlay.load() ? "Playing (Space stops)" : "Stopped"; return true;
    }
    if (code == juce::KeyPress::deleteKey) { op ("delete"); return true; }
    if (code == juce::KeyPress::backspaceKey)                                            // FL: Backspace switches snap off and back
    {
        if (snapIndex != 0) { lastSnapIndex = snapIndex; snapIndex = 0; } else snapIndex = lastSnapIndex;
        proc.statusText = juce::String ("Snap ") + snapName (snapIndex); return done();
    }
    if (code == juce::KeyPress::pageUpKey) { zoom (.75, grid().getCentreX()); return true; }   // FL: PgUp / PgDn zoom
    if (code == juce::KeyPress::pageDownKey) { zoom (1.33, grid().getCentreX()); return true; }
    if (code == juce::KeyPress::upKey) { op (m.isShiftDown() ? "octup" : "up"); return true; }
    if (code == juce::KeyPress::downKey) { op (m.isShiftDown() ? "octdown" : "down"); return true; }
    if (code == juce::KeyPress::leftKey) { op ("left"); return true; }                    // arrows (and Shift+arrows) nudge by the snap
    if (code == juce::KeyPress::rightKey) { op ("right"); return true; }
    if (ch == 'F' || ch == 'V') { laneMode = 1 - laneMode; proc.statusText = laneMode == 0 ? "Control lane: VELOCITY" : "Control lane: PAN"; return done(); }   // FL: F, the next property
    const char keys[] = { 'P', 'B', 'E', 'C', 'D', 'T', 'Z', 'Y' };   // FL: P draw, B paint, E select, C slice, D delete, T mute, Z zoom, Y play
    for (int i = 0; i < 8; ++i)
        if (ch == (juce::juce_wchar) keys[i])
        { tool = (Tool) i; proc.statusText = juce::String (toolName (i)) + ": " + toolHint(); return done(); }
    if (ch == 'N') { tool = Paint; proc.statusText = "PAINT (drum mode): " + toolHint(); return done(); }
    if (ch == 'S') { op ("swoop"); return true; }    // FL: S, slide notes (the 808 glides to the slide note's pitch)
    if (ch == 'O') { op ("slide"); return true; }    // FL: O, portamento (glides in from the note before)
    if (ch == 'W') { op ("swoop"); return true; }
    if (ch == 'M') { op ("mute"); return true; }
    return false;
}

/// The edit tools, on the selected notes (or every note when none is selected), as in FL Studio's piano roll.
void LineView::op (const juce::String& id)
{
    auto ln = proc.currentLine(); int ticks = ln->ticks, snap = std::max (1, snapTicks());
    auto ns = notes();
    bool any = ! sel.empty();
    auto tg = [&] (const PNote& n) { return ! any || sel.count (n.start) > 0; };
    auto& rnd = juce::Random::getSystemRandom();
    juce::String msg;
    if (id == "copy") { clip.clear(); for (auto& n : ns) if (tg (n)) clip.push_back (n); proc.statusText = "Copied " + juce::String ((int) clip.size()) + " notes"; return; }
    if (id == "selall") { selectAll(); proc.statusText = "All notes selected"; if (auto* p = getParentComponent()) p->repaint(); return; }
    if (id == "deselect") { sel.clear(); repaint(); return; }
    if (id == "invert") { std::set<int> inv; for (auto& n : ns) if (! sel.count (n.start)) inv.insert (n.start); sel = inv; proc.statusText = "Selection inverted: " + juce::String ((int) sel.size()) + " notes"; repaint(); return; }
    if (id == "selprev" || id == "selnext")
    {
        if (ns.empty()) return;
        int cur = sel.empty() ? (id == "selnext" ? -1 : ticks) : (id == "selnext" ? *sel.rbegin() : *sel.begin());
        int pick = -1;
        if (id == "selnext") { for (auto& n : ns) if (n.start > cur) { pick = n.start; break; } }
        else for (auto it = ns.rbegin(); it != ns.rend(); ++it) if (it->start < cur) { pick = it->start; break; }
        if (pick < 0) return;
        sel.clear(); sel.insert (pick); for (auto& n : ns) if (n.start == pick) audition (n.pitch);
        repaint(); return;
    }
    if (id == "paste" && clip.empty()) { proc.statusText = "Nothing copied yet: select notes and press Ctrl+C"; return; }
    snapshot();
    std::vector<PNote> out;
    std::set<int> newSel;
    if (id == "cut" || id == "delete")
    {
        if (id == "cut") { clip.clear(); for (auto& n : ns) if (tg (n)) clip.push_back (n); }
        if (! any && id == "delete") { undoS.pop_back(); proc.statusText = "Select notes first (Ctrl+A selects all)"; return; }
        for (auto& n : ns) if (! tg (n)) out.push_back (n);
        msg = id == "cut" ? "Cut " + juce::String ((int) clip.size()) + " notes" : "Deleted the selected notes";
    }
    else if (id == "paste")
    {
        int first = clip.front().start; for (auto& n : clip) first = std::min (first, n.start);
        int at = pasteAt;
        if (any) { int e2 = 0; for (auto& n : ns) if (sel.count (n.start)) e2 = std::max (e2, n.start + n.len); at = snapRound (e2, false); }
        out = ns;
        for (auto n : clip) { n.start = n.start - first + at; if (n.start < ticks) { out.push_back (n); newSel.insert (n.start); } }
        msg = "Pasted " + juce::String ((int) clip.size()) + " notes at bar " + juce::String (at / knokk::TPB + 1);
    }
    else if (id == "dup")
    {
        int s0 = ticks, e0 = 0; for (auto& n : ns) if (tg (n)) { s0 = std::min (s0, n.start); e0 = std::max (e0, n.start + n.len); }
        int span = std::max (snap, (int) std::ceil ((e0 - s0) / (double) knokk::BEAT) * knokk::BEAT);
        out = ns;
        for (auto& n : ns) if (tg (n)) { PNote m = n; m.start += span; if (m.start < ticks) { out.push_back (m); newSel.insert (m.start); } }
        msg = "Duplicated after itself (Ctrl+B again repeats it)";
    }
    else if (id == "inserttime" || id == "deletetime")
    {
        // space from the selection's start (or the bar the mouse last clicked), one snap step long
        int from = any ? *sel.begin() : pasteAt, step = snap;
        for (auto n : ns)
        {
            if (n.start < from) { out.push_back (n); continue; }
            if (id == "deletetime" && n.start < from + step) continue;
            n.start += id == "inserttime" ? step : -step;
            if (n.start >= 0 && n.start < ticks) out.push_back (n);
        }
        msg = id == "inserttime" ? "Inserted " + juce::String (snapName (snapIndex)) + " of space" : "Removed " + juce::String (snapName (snapIndex)) + " of space";
    }
    else if (id == "claw" || id == "levels" || id == "lfo")
    {
        // FL's Claw machine (every other note out), Scale levels (velocities rising across) and LFO (velocities in a wave)
        int s0 = ticks, e0 = 0, k = 0; for (auto& n : ns) if (tg (n)) { s0 = std::min (s0, n.start); e0 = std::max (e0, n.start); }
        for (auto n : ns)
        {
            if (! tg (n)) { out.push_back (n); continue; }
            if (id == "claw") { if (k++ % 2 == 1) continue; }
            else if (id == "levels") n.vel = juce::jlimit (1, 127, (int) std::round (60 + 67.0 * (e0 > s0 ? (n.start - s0) / (double) (e0 - s0) : 1)));
            else n.vel = juce::jlimit (1, 127, (int) std::round (95 + 30 * std::sin (2 * juce::MathConstants<double>::pi * (n.start - s0) / knokk::TPB)));
            out.push_back (n); if (any) newSel.insert (n.start);
        }
        msg = id == "claw" ? "Claw: every other note taken out" : id == "levels" ? "Levels: velocities rise across the notes" : "LFO: velocities move in a wave, one a bar";
    }
    else if (id == "glue" || id == "legato" || id == "fliph" || id == "flipv" || id == "clear")
    {
        out = ns;
        if (id == "glue")
        {
            std::vector<PNote> g2;
            for (auto& n : out) { if (! g2.empty() && tg (n) && tg (g2.back()) && g2.back().pitch == n.pitch && g2.back().start + g2.back().len >= n.start - 1) { g2.back().len = n.start + n.len - g2.back().start; continue; } g2.push_back (n); }
            out = g2; msg = "Glued touching notes of the same pitch";
        }
        else if (id == "legato") { for (size_t i = 0; i < out.size(); ++i) if (tg (out[i])) out[i].len = (i + 1 < out.size() ? out[i + 1].start : ticks) - out[i].start; msg = "Legato: every note held to the next"; }
        else if (id == "clear") { out.clear(); msg = "Cleared the roll (UNDO brings it back)"; }
        else
        {
            int s0 = ticks, e0 = 0, lo = 127, hi = 0;
            for (auto& n : out) if (tg (n)) { s0 = std::min (s0, n.start); e0 = std::max (e0, n.start + n.len); lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
            for (auto& n : out) if (tg (n)) { if (id == "fliph") n.start = s0 + (e0 - (n.start + n.len)); else n.pitch = fitPitch (lo + hi - n.pitch); if (any) newSel.insert (n.start); }
            msg = id == "fliph" ? "Flipped in time" : "Flipped upside down";
        }
    }
    else
    {
        for (auto& n0 : ns)
        {
            PNote n = n0;
            if (! tg (n)) { out.push_back (n); continue; }
            if (id == "chop" || id == "arp")
            {
                const int steps[] = { 0, 12, 7, 12 }; int k2 = 0;
                for (int t = n.start; t < n.start + n.len; t += snap, ++k2)
                {
                    PNote c = n; c.start = t; c.len = std::min (snap, n.start + n.len - t); c.slide = t == n.start && n.slide;
                    if (id == "arp") c.pitch = juce::jlimit (kPMin, kPMax, n.pitch + steps[k2 % 4]);
                    out.push_back (c); if (any) newSel.insert (c.start);
                }
                msg = id == "chop" ? "Chopped into " + juce::String (snapName (snapIndex)) + " notes" : juce::String ("Arpeggiated: root, octave, fifth, octave");
                continue;
            }
            if (id == "qstart") { n.start = std::min (ticks - 1, (int) std::round (n.start / (double) snap) * snap); msg = "Quantized the starts to " + juce::String (snapName (snapIndex)); }
            else if (id == "nudgel" || id == "nudger") { n.start = juce::jlimit (0, ticks - 1, n.start + (id == "nudgel" ? -1 : 1)); msg = "Nudged one tick"; }
            else if (id == "mutesel" || id == "unmutesel") { n.mute = id == "mutesel"; msg = n.mute ? "Muted" : "Unmuted"; }
            else if (id == "limit") { int lo = proc.rangeLow, hi = std::max (proc.rangeHigh, lo + 11); while (n.pitch > hi) n.pitch -= 12; while (n.pitch < lo) n.pitch += 12; msg = "Limited into the 808 range"; }
            else if (id == "shorter") { n.len = std::max (1, n.len - snap); msg = "Shorter by " + juce::String (snapName (snapIndex)); }
            else if (id == "longer") { n.len = std::min (ticks - n.start, n.len + snap); msg = "Longer by " + juce::String (snapName (snapIndex)); }
            else if (id == "quantize") { n.start = std::min (ticks - 1, (int) std::round (n.start / (double) snap) * snap); n.len = std::max (snap, (int) std::round (n.len / (double) snap) * snap); msg = "Quantized to " + juce::String (snapName (snapIndex)); }
            else if (id == "half") { n.len = std::max (1, n.len / 2); msg = "Halved the lengths"; }
            else if (id == "double") { n.len = std::min (ticks - n.start, n.len * 2); msg = "Doubled the lengths"; }
            else if (id == "up" || id == "down" || id == "octup" || id == "octdown") { n.pitch = juce::jlimit (kPMin, kPMax, n.pitch + (id == "up" ? 1 : id == "down" ? -1 : id == "octup" ? 12 : -12)); msg = "Transposed to " + nameOf (n.pitch); }
            else if (id == "left" || id == "right") { n.start = juce::jlimit (0, ticks - 1, n.start + (id == "left" ? -snap : snap)); msg = "Nudged by " + juce::String (snapName (snapIndex)); }
            else if (id == "slide") { n.slide = ! n.slide; msg = n.slide ? "Slides in" : "No slide"; }
            else if (id == "swoop")
            {
                // a slide note on the note's last quarter, an octave down to where it ends (the drill drop): drag it
                // anywhere over the note, up or down, and stretch it, as in FL Studio
                if (n.swoop != 0) { n.swoop = 0; msg = "No slide note"; }
                else { n.swoop = -12; n.swLen = std::max (2, std::min (12, n.len / 4)); n.swAt = std::max (0, n.len - n.swLen); msg = "Slide note: the 808 glides down an octave at the end of the note - drag it to move it, drag its end for the glide (FL Studio slide notes)"; }
            }
            else if (id == "mute") { n.mute = ! n.mute; msg = n.mute ? "Muted" : "Unmuted"; }
            else if (id == "humanize") { n.vel = juce::jlimit (30, 127, n.vel + rnd.nextInt (31) - 15); if (n.len > 3) n.len = std::max (1, n.len + rnd.nextInt (5) - 2); msg = "Humanized velocity and length"; }
            else if (id == "random") { n.pitch = fitPitch (n.pitch + rnd.nextInt (11) - 5); msg = "Randomized the notes (in the scale, same rhythm)"; }
            else if (id == "toscale") { bool was = inScale; inScale = true; n.pitch = fitPitch (n.pitch); inScale = was; msg = "Fitted to " + proc.keyLabel (proc.key()); }
            out.push_back (n);
            if (any) newSel.insert (n.start);
        }
    }
    sel = newSel;
    commit (out, msg);
    sel = newSel;
    if (id == "up" || id == "down" || id == "octup" || id == "octdown") for (auto& n : out) if (! any || newSel.count (n.start)) { audition (n.pitch); break; }
    repaint();
}

// ---------------------------------------------------------------------------------------------- the editor

static int openEditors = 0;   // message thread only

KnokkinEditor::KnokkinEditor (KnokkinProcessor& p) : AudioProcessorEditor (&p), proc (p), rollView (p)
{
    addChildComponent (rollView);
    rollView.onHover = [this] { repaint (juce::Rectangle<float> (ox + 200 * sc, oy + 434 * sc, 540 * sc, 24 * sc).toNearestInt()); };
    setWantsKeyboardFocus (true);
    shownTheme = proc.theme();
    T = paletteFor (pluginThemes()[(size_t) shownTheme]);
    rollView.pal = T;
    themeHistory.push_back (shownTheme); themeHistPos = 0;
    ++openEditors;
    bankTab = usingYours() ? 5 : sectionOf (sound());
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
    if (--openEditors == 0) { face::clearTextCache(); stage::clearImageCaches(); }   // the last window closing lets go of the laid-out labels and their fonts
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
    int m = n + knokk::kMidiShift;   // as it lands in the DAW
    return proc.noteSpelled (m % 12) + juce::String (m / 12 - 1 + kNameShift[juce::jlimit (0, 2, proc.nameStyle)]);
}

juce::String KnokkinEditor::keyName (int k) const { return proc.keyLabel (k); }

void KnokkinEditor::setPage (Page p)
{
    page = p;
    rollView.setVisible (p == roll);
    if (p == bank) { bankTab = usingYours() ? 5 : sectionOf (sound()); removeArmed = false; if (usingYours()) yourPack = std::max (0, knokk::UserSounds::get().packOf (proc.userSound.load())); }
    if (p == themes) { themeFamily = 0; themePage = proc.theme() / 24; }
    resized();
    repaint();
}

void KnokkinEditor::resized()
{
    sc = std::min (getWidth() / W, getHeight() / H);
    ox = (getWidth() - W * sc) / 2; oy = (getHeight() - H * sc) / 2;
    R rr (24, 112, 712, 320);   // the roll's panel, as on the desktop
    rollView.k = sc;
    rollView.setBounds (juce::Rectangle<float> (ox + rr.getX() * sc, oy + rr.getY() * sc, rr.getWidth() * sc, rr.getHeight() * sc).toNearestInt());
    heroKey = {};
}

void KnokkinEditor::timerCallback()
{
    if (dragId.isEmpty()) proc.knobsMoved();   // a DAW's automation of ROLLS, SLIDE or DENSITY moves the line at once too
    if (proc.theme() != shownTheme)
    {
        shownTheme = proc.theme();
        T = paletteFor (pluginThemes()[(size_t) shownTheme]); rollView.pal = T;
        heroKey = {};
        repaint();
    }
    auto msg = proc.takeNeuralStatus(); if (msg.isNotEmpty()) proc.statusText = msg;
    auto ym = knokk::UserSounds::get().takeMessage(); if (ym.isNotEmpty()) proc.statusText = ym;
    if (proc.followPending.exchange (false)) { proc.autoFollow = false; proc.followHeard(); repaint(); }
    auto ln = proc.currentLine();
    juce::String sig;
    sig << proc.theme() << "|" << sound() << "|" << pv ("genre") << "|" << proc.key() << "|" << proc.bars() << "|" << pv ("rolls") << pv ("slide") << pv ("drive") << pv ("density")
        << pv ("tail") << pv ("volume") << "|" << proc.statusText << "|" << (juce::pointer_sized_int) ln.get() << "|" << (int) proc.shownBpm() << "|" << (int) pv ("genrelock")
        << "|" << (proc.nnHasResult() ? 1 : 0) << (proc.nnHasSource() ? 1 : 0) << "|" << proc.body << "|" << proc.paint
        << "|" << proc.userSound.load() << "|" << knokk::UserSounds::get().version.load() << (knokk::UserSounds::get().loading() ? "~" : "");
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
    auto keepYours = proc.userList();   // YOUR SOUNDS stay in memory while they're drawn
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
    const auto& snd = cur();
    {
        juce::String name (snd.name);
        if (name.length() > 14) name = name.substring (0, 13).trimEnd() + U ("\xe2\x80\xa6");
        float w = spaced (g, name, 11, true, T.text, LabelR.getCentreX() - 5, 26.5f, .03f);
        float tx = LabelR.getCentreX() - 5 + w / 2 + 7;
        juce::Path tri; tri.addTriangle (tx - 3, 31, tx + 3, 31, tx, 35); g.setColour (T.dim); g.fillPath (tri);
    }
    {
        juce::String where;
        if (usingYours()) where = "YOURS" + DOT() + juce::String (snd.category) + DOT() + juce::String (proc.userSound.load() + 1) + " OF " + juce::String (knokk::UserSounds::get().count());
        else
        {
            int sec = sectionOf (sound()); auto items = sectionItems (sec);
            int at = (int) (std::find (items.begin(), items.end(), sound()) - items.begin());
            where = juce::String (kTabNames[sec]) + DOT() + juce::String (at + 1) + " OF " + juce::String ((int) items.size());
        }
        spaced (g, where, 6.5f, true, A (T.accent, .85), StripR.getX() + 2, 9.5f, .14f, 1);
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
    // the genre: arrows step through the genres, the die picks one, the lock keeps it (round 54)
    R lockR (r.getRight() - 14 - 24, r.getY() + 10, 24, 24), dieR (lockR.getX() - 28, r.getY() + 10, 24, 24), gfwd (dieR.getX() - 28, r.getY() + 10, 24, 24),
      gen (gfwd.getX() - 176, r.getY() + 10, 172, 24), gback (gen.getX() - 28, r.getY() + 10, 24, 24);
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
    R fwd (gback.getX() - 30, r.getY() + 10, 24, 24), rt (fwd.getX() - 68, r.getY() + 10, 64, 24);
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
    arrow ("genreback", gback, -1);
    arrow ("genrefwd", gfwd, 1);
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
    bool playing = proc.internalPlay.load() || proc.isRunning();
    P cabin (b.door.x + (right ? .15f : -.15f), b.door.y - .09f);   // the seats, a little in from the door (estimated per body)
    if (b.cabin.x >= 0) cabin = b.cabin;   // measured on the newer cars (round 58)
    const float playDx = b.cabin.x >= 0 ? (cabin.x < b.door.x ? -.05f : .05f) : (right ? .05f : -.05f);
    juce::String paintLabel = "PAINT" + DOT() + (proc.paint > 0 ? "+" : "") + juce::String (proc.paint) + U ("\xc2\xb0");
    struct Hs { const char* id; juce::String label; float fx, fy, dx, dy; };
    Hs spots[] = {
        { "hs:bank", "KNOKK BANK", Tx (.62f), tr.getY() + tr.getHeight() * .62f, 4, -26 },
        { "hs:themes", "THEMES", Tx (.28f), tr.getY() + tr.getHeight() * .22f, right ? 14.f : -14.f, 26 },
        // inside the vehicle (the cabin, between the door and the trunk): the stereo deck and PLAY; KNOKK on the door
        { "hs:designer", "STEREO DECK", cabin.x, cabin.y, 0, -34 },
        { "hs:paint", paintLabel, .600f, .800f, 0, -6 },
        { "hs:body", "BODY" + DOT() + b.name, .500f, .330f, 0, -20 },
        { "hs:play", playing ? "STOP" : "PLAY", cabin.x + playDx, cabin.y + .07f, playDx > 0 ? 26.f : -26.f, 22 },
        { "hs:newline", "KNOKK", b.door.x, b.door.y, right ? -34.f : 34.f, 18 },
    };
    double fr = frames();
    std::vector<R> placed;
    for (auto& s : spots)
    {
        P p (sr.getX() + s.fx * sr.getWidth(), sr.getY() + s.fy * sr.getHeight());
        if (! HeroR.contains (p)) continue;
        float tw = spacedWidth (s.label, 7, true, .12f) + 16;
        R pill (p.x + s.dx - tw / 2, p.y + s.dy - 8, tw, 16);
        if (pill.getBottom() > PanelR.getY() - 2) pill.setY (PanelR.getY() - 18);
        pill.setX (juce::jlimit (HeroR.getX() + 3, HeroR.getRight() - pill.getWidth() - 3, pill.getX()));
        pill.setY (juce::jlimit (HeroR.getY() + 3, HeroR.getBottom() - pill.getHeight() - 3, pill.getY()));
        // no label on top of another (round 58): step below the one it meets, or above it at the bottom edge
        for (int tries = 0; tries < 8; ++tries)
        {
            const R* hitPill = nullptr; for (auto& q : placed) if (q.expanded (3, 2).intersects (pill)) { hitPill = &q; break; }
            if (hitPill == nullptr) break;
            float down = hitPill->getBottom() + 3;
            pill.setY (down + pill.getHeight() <= HeroR.getBottom() - 3 && down + pill.getHeight() <= PanelR.getY() - 2 ? down : hitPill->getY() - pill.getHeight() - 3);
        }
        placed.push_back (pill);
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
    // the deck's PATTERN, on the front for fast access: click steps CREATIVE > COMPLEX > KITS > SUB (right-click back);
    // its lock keeps it (unlocked, every KNOKK picks CREATIVE, COMPLEX or KITS)
    {
        // arrows step the pattern, the die picks one (and KNOKKs), the lock keeps it
        R pb (178, 399, 10, 15), pr (189, 399, 50, 15), pf (240, 399, 10, 15), pd (252, 399, 14, 15), lk (268, 399, 15, 15);
        chip (g, "frontpat", pr, KnokkinProcessor::patName (proc.patMode), false, over (pr), 5.4f);
        for (auto [id, ar, dir] : { std::tuple { juce::String ("frontpatback"), pb, -1 }, { juce::String ("frontpat"), pf, 1 } })
        {
            bool ah = over (ar);
            fillRound (g, ar, 4, ah ? A (T.accent, .35) : A (juce::Colours::black, .5)); strokeRound (g, ar, 4, A (T.accent, ah ? .95 : .45), .8f);
            float cx = ar.getCentreX(), cy = ar.getCentreY();
            polyline (g, { { cx - dir * 1.6f, cy - 3 }, { cx + dir * 1.6f, cy }, { cx - dir * 1.6f, cy + 3 } }, ah ? juce::Colours::white : hex (0xe6e7ea), 1.1f);
            btn (id + (id == "frontpat" ? "fwd" : ""), ar);
        }
        bool pdh = over (pd);
        fillRound (g, pd, 4, pdh ? A (T.accent, .35) : A (juce::Colours::black, .5)); strokeRound (g, pd, 4, A (T.accent, pdh ? .95 : .45), .8f);
        die (g, T, pd.reduced (2), pdh);
        btn ("frontpatrnd", pd);
        btn ("frontpatlock", lk);
        bool lon = proc.patLock, lhv = over (lk);
        g.setColour (A (lon ? T.accent : juce::Colours::black, lon ? .18 : .35)); g.fillEllipse (lk.getX(), lk.getY(), 15, 15);
        g.setColour (A (lon ? T.accent : T.dim, lhv ? .95 : .5)); g.drawEllipse (lk.getX(), lk.getY(), 15, 15, .9f);
        padlock (g, T, lk.getX() + 4.5f, lk.getY() + 4, lon);
    }
    drawMini (g, "bpm", "BPM " + juce::String ((int) std::round (proc.shownBpm())), 596, 384, 1);
    drawMini (g, "bars", juce::String (proc.bars()) + " BARS", 648, 384, 1);
    drawMini (g, "loopaudio", proc.hasLoop() ? (proc.loopOn.load() ? "LOOP ON" : "LOOP OFF") : U ("LOOP \xe2\x80\x94"), 730, 384, -1);
    drawMini (g, "soundname", juce::String (usingYours() ? cur().category : std::string ("808")) + DOT() + juce::String (cur().name).toUpperCase(), 596, 402, 1);
    drawLineMap (g, MapR);
    bool hv = over (NewLineR);
    g.setGradientFill (juce::ColourGradient::vertical (mix (T.accent2, juce::Colours::white, hv ? .18 : .05), NewLineR.getY(), mix (T.accent2, juce::Colours::black, .28), NewLineR.getBottom()));
    g.fillRoundedRectangle (NewLineR, 6);
    strokeRound (g, NewLineR, 6, A (mix (T.accent2, juce::Colours::white, .35), hv ? 1 : .65), 1.2f);
    btn ("newline", NewLineR);
    spaced (g, "KNOKK", 9.5f, true, inkOn (T.accent2), NewLineR.getCentreX(), NewLineR.getY() + 7, .16f);
    spaced (g, "PATTERN " + proc.historyLabel(), 5.8f, false, A (inkOn (T.accent2), .78), NewLineR.getCentreX(), NewLineR.getY() + 22, .1f);
    // the KNOKK history: every pattern written this session, one step back or forward at a time (Ctrl+Z / Ctrl+Y)
    chip (g, "hist:back", UndoR, U ("\xe2\x97\x80 UNDO"), false, proc.historyPos > 0, 5.8f);
    chip (g, "hist:fwd", RedoR, U ("REDO \xe2\x96\xb6"), false, proc.historyPos + 1 < (int) proc.history.size(), 5.8f);
    chip (g, "editroll", R (EditBtnR.getX(), EditBtnR.getY(), 64, EditBtnR.getHeight()), "EDIT ROLL", false, false, 6.6f);
    chip (g, "follow", R (EditBtnR.getX() + 68, EditBtnR.getY(), EditBtnR.getWidth() - 68, EditBtnR.getHeight()), proc.nnBusy.load() ? "FINDING " + juce::String ((int) (proc.nnProgress.load() * 100)) + "%" : juce::String ("KNOKK FINDER"),
          proc.following && proc.hasHeard, false, 6.6f);
    drawNoteRow (g);
    drawScope (g, ScopeR, cur());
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

void KnokkinEditor::drawScope (juce::Graphics& g, R r, const knokk::Sound& s)
{
    fillRound (g, r, 5, A (mix (T.ink, juce::Colours::black, .4), .95)); strokeRound (g, r, 5, T.edge);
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

/// The bank's FAVS tab: three columns - go-to SOUNDS, THEMES and CARS. Click one to wear it; right-click takes it
/// off the list; "+ THIS ..." adds what's on now. The same list in every KNOKKIN and in the desktop app.
void KnokkinEditor::drawFavs (juce::Graphics& g, R tr)
{
    auto& favs = knokk::Favorites::get();
    const char* kinds[] = { "sound", "theme", "car" };
    const char* heads[] = { "SOUNDS", "THEMES", "CARS" };
    juce::String now[] = { proc.currentSoundName(), pluginThemes()[(size_t) proc.theme()].name, carBodies()[(size_t) bodyIndex()].name };
    for (int c = 0; c < 3; ++c)
    {
        float x = tr.getX() + 14 + c * 232;
        auto names = favs.list (kinds[c]);
        star (g, x + 6, tr.getY() + 47, 5, T.accent, true);
        spaced (g, juce::String (heads[c]) + DOT() + juce::String (names.size()), 8, true, hex (0xf2f3f5), x + 16, tr.getY() + 42, .12f, 1);
        for (int j = 0; j < names.size() && j < 17; ++j)
        {
            R r (x, tr.getY() + 58 + j * 16.f, 222, 15);
            bool on = names[j] == now[c], hv = over (r);
            if (hv || on) fillRound (g, r, 3, A (T.accent, on ? .22 : .1));
            if (on) { g.setColour (T.accent); g.fillRect (r.getX(), r.getY() + 3, 2.f, r.getHeight() - 6); }
            spaced (g, fit (names[j].toUpperCase(), 8, true, r.getWidth() - 14), 8, true, on ? juce::Colours::white : hv ? hex (0xdbdcde) : hex (0xb3b4bd), r.getX() + 8, r.getY() + 3.5f, .04f, 1);
            btn ("fav:" + juce::String (c) + ":" + juce::String (j), r);
        }
        if (names.isEmpty()) spaced (g, c == 0 ? "STAR A SOUND IN ITS TAB" : c == 1 ? "RIGHT-CLICK A THEME" : "ADD THE CAR YOU'RE IN", 6.5f, false, T.soft (.6), x + 8, tr.getY() + 62, .06f, 1);
        bool in = favs.has (kinds[c], now[c]);
        R add (x, tr.getBottom() - 30, 222, 20);
        chip (g, "fav+:" + juce::String (c), add, (in ? "- TAKE AWAY " : "+ ADD ") + juce::String (c == 0 ? "THIS SOUND" : c == 1 ? "THIS THEME" : "THIS CAR") + DOT() + fit (now[c].toUpperCase(), 6.6f, true, 110), in, over (add), 6.6f);
    }
    spaced (g, "CLICK TO WEAR" + DOT() + "RIGHT-CLICK TO TAKE OFF THE LIST" + DOT() + "SHARED WITH THE DESKTOP APP", 6.2f, false, T.soft (.6), tr.getCentreX(), tr.getBottom() - 44, .06f);
}

void KnokkinEditor::favCommand (const juce::String& id, bool right)
{
    auto& favs = knokk::Favorites::get();
    const char* kinds[] = { "sound", "theme", "car" };
    if (id.startsWith ("fav+:"))
    {
        int c = id.getLastCharacters (1).getIntValue();
        juce::String name = c == 0 ? proc.currentSoundName() : c == 1 ? pluginThemes()[(size_t) proc.theme()].name : carBodies()[(size_t) bodyIndex()].name;
        bool now = favs.toggle (kinds[c], name);
        proc.statusText = name + (now ? " is a favourite now" : " is off the favourites");
        return;
    }
    auto parts = juce::StringArray::fromTokens (id, ":", "");
    if (parts.size() < 3) return;
    int c = parts[1].getIntValue(), j = parts[2].getIntValue();
    auto names = favs.list (kinds[c]);
    if (j < 0 || j >= names.size()) return;
    if (right) { favs.toggle (kinds[c], names[j]); proc.statusText = names[j] + " is off the favourites"; return; }
    if (c == 0)
    {
        const auto& b = KnokkinProcessor::bank();
        for (int i = 0; i < (int) b.size(); ++i) if (juce::String (b[(size_t) i].name) == names[j]) { selectSound (i); proc.statusText = "Wearing " + names[j]; return; }
        proc.statusText = names[j] + " isn't in the bank";
    }
    else if (c == 1)
    {
        for (int i = 0; i < (int) pluginThemes().size(); ++i) if (pluginThemes()[(size_t) i].name == names[j]) { setTheme (i); proc.statusText = "Wearing " + names[j]; return; }
    }
    else
        for (int i = 0; i < (int) carBodies().size(); ++i) if (carBodies()[(size_t) i].name == names[j]) { proc.body = i; KnokkinProcessor::saveCarPick (i); heroKey = {}; carKey = {}; compKey = {}; proc.statusText = "In the " + names[j]; return; }
}

/// MainForm.DrawTrains: the KNOKK BANK: tabs, three columns of the open section's sounds, and the card with WEAR IT.
void KnokkinEditor::drawBank (juce::Graphics& g)
{
    auto tr = TrainsR;
    drawBackdrop (g);
    fillRound (g, tr, 8, A (hex (0x08090b), .86)); strokeRound (g, tr, 8, A (T.accent, .4));
    spaced (g, "KNOKK BANK", 15, true, hex (0xf2f3f5), tr.getX() + 16, tr.getY() + 9, .16f, 1);
    for (int k = 0; k < 7; ++k)
    {
        R r (tr.getX() + 150 + k * 72, tr.getY() + 10, 68, 18); bool on = bankTab == k, hv = over (r);
        Colour hue = k == 5 ? T.accent2 : T.accent;
        fillRound (g, r, 9, on ? A (hue, .2) : hv ? A (hue, .08) : A (juce::Colours::white, .03));
        strokeRound (g, r, 9, on ? hue : A (k == 5 ? hue : juce::Colours::white, k == 5 ? .45 : .16));
        auto& favs = knokk::Favorites::get();
        juce::String label = k == 6 ? "FAVS" + DOT() + juce::String (favs.list ("sound").size() + favs.list ("theme").size() + favs.list ("car").size())
                           : k == 5 ? "YOURS" + DOT() + juce::String (knokk::UserSounds::get().count()) : juce::String (kTabNames[k]) + DOT() + juce::String ((int) sectionItems (k).size());
        spaced (g, label, 7.5f, true, on ? hue : hv ? hex (0xdbdcde) : hex (0x94959f), r.getCentreX(), r.getY() + 4.5f, .08f);
        btn ("tab" + juce::String (k), r);
    }
    chip (g, "bankclose", R (tr.getRight() - 50, tr.getY() + 8, 40, 18), "ESC", false, false, 7);
    if (bankTab == 5) { drawYours (g, tr); return; }
    if (bankTab == 6) { drawFavs (g, tr); return; }
    auto items = sectionItems (bankTab);
    int n = (int) items.size(), rows = std::max (16, (n + 2) / 3);
    float rowH = 312.f / rows;
    for (int j = 0; j < n; ++j)
    {
        R r (tr.getX() + 12 + (j / rows) * 158, tr.getY() + 38 + (j % rows) * rowH, 154, rowH);
        bool hv = over (r), on = ! usingYours() && items[(size_t) j] == sound();
        if (hv || on) fillRound (g, r, 3, A (T.accent, on ? .2 : .1));
        if (on) { g.setColour (T.accent); g.fillRect (r.getX(), r.getY() + 3, 2.f, r.getHeight() - 6); }
        spaced (g, fit (KnokkinProcessor::bank()[(size_t) items[(size_t) j]].name, 9.5f, false, r.getWidth() - 10), 9.5f, false,
                on ? juce::Colours::white : hv ? hex (0xdbdcde) : hex (0xb3b4bd), r.getX() + 8, r.getY() + (rowH - 12) / 2, 0, 1);
        // the star: a favourite (click it, or right-click the sound, to add or take away)
        bool fav = knokk::Favorites::get().has ("sound", KnokkinProcessor::bank()[(size_t) items[(size_t) j]].name);
        R sr (r.getRight() - 16, r.getY(), 14, r.getHeight());
        star (g, sr.getCentreX(), sr.getCentreY(), std::min (5.f, rowH * .32f), fav ? T.accent : A (juce::Colours::white, over (sr) ? .6 : (hv ? .3 : .1)), fav);
        btn ("item" + juce::String (j), r);
        btn ("favstar" + juce::String (j), sr);
    }
    R card (tr.getRight() - 222, tr.getY() + 36, 212, 326);
    fillRound (g, card, 8, A (hex (0x111317), .92)); strokeRound (g, card, 8, A (T.text, .14));
    R pic (card.getX() + 8, card.getY() + 8, card.getWidth() - 16, 92);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (pic, 6); g.reduceClipRegion (clip);
        g.setOpacity (1.0f); g.drawImage (stage::scene (proc.theme(), bodyIndex(), proc.paint, (int) (pic.getWidth() * sc), (int) (pic.getHeight() * sc)), pic);
    }
    const auto& s = cur();
    spaced (g, fit (juce::String (s.name).toUpperCase(), 14, true, card.getWidth() - 20), 14, true, hex (0xf2f3f5), card.getX() + 10, pic.getBottom() + 8, .1f, 1);
    double hz = 440 * std::pow (2.0, (s.root - 69) / 12);
    spaced (g, (usingYours() ? "YOURS " + juce::String (s.category) : juce::String (kTabNames[sectionOf (sound())])) + DOT() + "ROOT " + juce::String (kFlats[((int) std::round (s.root)) % 12]) + juce::String ((int) std::round (s.root) / 12 - 1)
               + DOT() + juce::String (hz, 1) + " HZ" + DOT() + juce::String (s.data.size() / (double) knokk::kBankRate, 1) + " S", 6.8f, false, T.soft (.85), card.getX() + 10, pic.getBottom() + 28, .1f, 1);
    Colour sw[] = { T.pale, T.accent, T.accent2 };
    for (int i = 0; i < 3; ++i) fillRound (g, R (card.getX() + 10 + i * 22, pic.getBottom() + 42, 18, 7), 3, sw[i]);
    drawScope (g, R (card.getX() + 8, pic.getBottom() + 56, card.getWidth() - 16, 56), s);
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

/// YOURS: your own packs down the left with their artwork, the open pack's sounds beside them, and the card with the
/// pack's artwork. + FILES and + FOLDER copy sounds in (Documents/KNOKKIN/Sounds), ARTWORK picks the pack's picture,
/// TYPE says what they are (808, BASS, DONK, SUB, REESE), REMOVE takes the pack out again.
void KnokkinEditor::drawYours (juce::Graphics& g, R tr)
{
    auto& lib = knokk::UserSounds::get();
    auto packs = lib.packs();
    auto list = proc.userList();
    if (! packs.empty()) yourPack = juce::jlimit (0, (int) packs.size() - 1, yourPack);
    const Colour hue = T.accent2;
    R card (tr.getRight() - 222, tr.getY() + 36, 212, 326);
    // the packs
    R left (tr.getX() + 12, tr.getY() + 38, 160, 276);
    if (packs.empty())
    {
        R box (tr.getX() + 12, tr.getY() + 38, card.getX() - tr.getX() - 24, 276);
        fillRound (g, box, 8, A (juce::Colours::white, .025));
        float dl[] = { 4.f, 3.f }; juce::Path rr; rr.addRoundedRectangle (box.reduced (1), 8); juce::Path d; juce::PathStrokeType (1.f).createDashedStroke (d, rr, dl, 2);
        g.setColour (A (hue, .5)); g.fillPath (d);
        spaced (g, lib.loading() ? "READING YOUR SOUNDS..." : "YOUR OWN SOUNDS", 13, true, hex (0xf2f3f5), box.getCentreX(), box.getY() + 86, .14f);
        spaced (g, "Add your own 808s, basses, donks, subs and Reese basses", 8.5f, false, hex (0xb3b4bd), box.getCentreX(), box.getY() + 112, 0);
        spaced (g, "with + FILES or + FOLDER below, or drop them here.", 8.5f, false, hex (0xb3b4bd), box.getCentreX(), box.getY() + 126, 0);
        spaced (g, "A folder becomes a pack, and its cover picture becomes the pack's artwork.", 7.5f, false, hex (0x7c7d86), box.getCentreX(), box.getY() + 150, 0);
        spaced (g, "They're kept in Documents / KNOKKIN / Sounds, and every session remembers them.", 7.5f, false, hex (0x7c7d86), box.getCentreX(), box.getY() + 164, 0);
    }
    else
    {
        // the packs a page at a time (round 58: linked drum kits make dozens of packs)
        int n = (int) packs.size(), perPage = n <= 12 ? n : 12, packPages = std::max (1, (n + perPage - 1) / std::max (1, perPage));
        if (packPage * perPage > yourPack || (packPage + 1) * perPage <= yourPack) packPage = perPage > 0 ? yourPack / perPage : 0;
        packPage = juce::jlimit (0, packPages - 1, packPage);
        float rowH = n <= 12 ? std::min (42.f, left.getHeight() / (float) std::max (1, n)) : (left.getHeight() - 20) / 12.f;
        if (packPages > 1)
        {
            chip (g, "packprev", R (left.getX(), left.getBottom() - 16, 22, 16), U ("\xe2\x97\x80"), false, false, 6.5f);
            spaced (g, "PACKS " + juce::String (packPage + 1) + " / " + juce::String (packPages), 7, true, hex (0x94959f), left.getCentreX(), left.getBottom() - 12, .06f);
            chip (g, "packnext", R (left.getRight() - 22, left.getBottom() - 16, 22, 16), U ("\xe2\x96\xb6"), false, false, 6.5f);
        }
        for (int i = packPage * perPage; i < std::min (n, (packPage + 1) * perPage); ++i)
        {
            R r (left.getX(), left.getY() + (i - packPage * perPage) * rowH, left.getWidth(), rowH - 2);
            bool on = i == yourPack, hv = over (r);
            fillRound (g, r, 5, on ? A (hue, .2) : hv ? A (hue, .09) : A (juce::Colours::white, .03));
            if (on) strokeRound (g, r, 5, A (hue, .8));
            float th = std::max (8.f, r.getHeight() - 6);
            R thumb (r.getX() + 3, r.getY() + 3, th, th);
            auto img = lib.artwork (packs[(size_t) i].name);
            {
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (thumb, 3); g.reduceClipRegion (clip);
                if (img.isValid())
                {
                    float k = std::max (thumb.getWidth() / img.getWidth(), thumb.getHeight() / img.getHeight());
                    float iw = img.getWidth() * k, ih = img.getHeight() * k;
                    g.setOpacity (1.0f); g.drawImage (img, R (thumb.getCentreX() - iw / 2, thumb.getCentreY() - ih / 2, iw, ih));
                }
                else
                {
                    g.setGradientFill (juce::ColourGradient (mix (hue, juce::Colours::black, .2), thumb.getX(), thumb.getY(), mix (T.accent, juce::Colours::black, .55), thumb.getRight(), thumb.getBottom(), false));
                    g.fillRect (thumb);
                    if (th >= 16) spaced (g, packs[(size_t) i].type, std::min (8.f, th * .3f), true, inkOn (hue), thumb.getCentreX(), thumb.getCentreY() - std::min (8.f, th * .3f) / 2 - 1, .06f);
                }
            }
            float tx = thumb.getRight() + 6, tw = r.getRight() - tx - 4;
            float fs = rowH >= 30 ? 9.f : 7.5f;
            spaced (g, fit (packs[(size_t) i].display, fs, true, tw), fs, true, on ? juce::Colours::white : hex (0xdbdcde), tx, r.getY() + (rowH >= 30 ? r.getHeight() / 2 - fs - 1 : (r.getHeight() - fs) / 2 - 1), .04f, 1);
            if (rowH >= 30) spaced (g, packs[(size_t) i].type + DOT() + juce::String (packs[(size_t) i].count) + (packs[(size_t) i].count == 1 ? " SOUND" : " SOUNDS"), 6.5f, true, A (hue, .9), tx, r.getCentreY() + 2, .1f, 1);
            btn ("yourspack" + juce::String (i), r);
        }
        // the open pack's sounds, two columns
        const auto& pk = packs[(size_t) yourPack];
        R mid (left.getRight() + 10, tr.getY() + 38, card.getX() - left.getRight() - 20, 276);
        const int rows = 16, per = rows * 2, pages = std::max (1, (pk.count + per - 1) / per);
        yourPage = juce::jlimit (0, pages - 1, yourPage);
        float rowH2 = mid.getHeight() / rows, colW = mid.getWidth() / 2;
        for (int j = yourPage * per; j < std::min (pk.count, (yourPage + 1) * per); ++j)
        {
            int k = j - yourPage * per, idx = pk.first + j;
            R r (mid.getX() + (k / rows) * colW, mid.getY() + (k % rows) * rowH2, colW - 4, rowH2);
            bool on = proc.userSound.load() == idx, hv = over (r);
            if (hv || on) fillRound (g, r, 3, A (hue, on ? .2 : .1));
            if (on) { g.setColour (hue); g.fillRect (r.getX(), r.getY() + 3, 2.f, r.getHeight() - 6); }
            juce::String nm = list && idx < (int) list->size() ? juce::String ((*list)[(size_t) idx].name) : juce::String ("...");
            spaced (g, fit (nm, 9, false, r.getWidth() - 12), 9, false, on ? juce::Colours::white : hv ? hex (0xdbdcde) : hex (0xb3b4bd), r.getX() + 8, r.getY() + (rowH2 - 11) / 2, 0, 1);
            btn ("yourssound" + juce::String (idx), r);
        }
        if (pages > 1)
        {
            chip (g, "yoursprev", R (mid.getRight() - 96, tr.getY() + 318, 22, 16), U ("â"), false, false, 6.5f);
            spaced (g, juce::String (yourPage + 1) + " / " + juce::String (pages), 7, true, hex (0x94959f), mid.getRight() - 56, tr.getY() + 322, .06f);
            chip (g, "yoursnext", R (mid.getRight() - 30, tr.getY() + 318, 22, 16), U ("â¶"), false, false, 6.5f);
        }
    }
    // the buttons
    {
        float y = tr.getY() + 318, x = tr.getX() + 12;
        auto b = [&] (const juce::String& id, const juce::String& label, float w, bool hot)
        {
            R r (x, y, w, 18); x += w + 6;
            bool hv = over (r); btn (id, r);
            fillRound (g, r, 9, hot ? A (hue, hv ? .34 : .22) : hv ? A (hue, .1) : A (juce::Colours::white, .04));
            strokeRound (g, r, 9, hot ? hue : A (juce::Colours::white, hv ? .4 : .18));
            spaced (g, label, 7, true, hot ? juce::Colours::white : hv ? hex (0xdbdcde) : hex (0xa3a4ad), r.getCentreX(), r.getY() + 5, .08f);
        };
        b ("yoursfiles", "+ FILES", 62, true);
        b ("yoursfolder", "+ FOLDER", 68, true);
        if (! packs.empty())
        {
            b ("yoursart", "ARTWORK", 62, false);
            b ("yourstype", "TYPE" + DOT() + packs[(size_t) yourPack].type, 74, false);
            b ("yoursremove", removeArmed ? "SURE? REMOVE" : "REMOVE", removeArmed ? 84 : 60, removeArmed);
        }
    }
    // the card: the pack's artwork, the loaded sound
    fillRound (g, card, 8, A (hex (0x111317), .92)); strokeRound (g, card, 8, A (T.text, .14));
    R pic (card.getX() + 8, card.getY() + 8, card.getWidth() - 16, 92);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (pic, 6); g.reduceClipRegion (clip);
        juce::Image img = packs.empty() ? juce::Image() : lib.artwork (packs[(size_t) yourPack].name);
        if (img.isValid())
        {
            // the artwork, blurred-wide behind and whole in front
            float k = std::max (pic.getWidth() / img.getWidth(), pic.getHeight() / img.getHeight());
            g.setOpacity (.35f); g.drawImage (img, R (pic.getCentreX() - img.getWidth() * k / 2, pic.getCentreY() - img.getHeight() * k / 2, img.getWidth() * k, img.getHeight() * k));
            float k2 = std::min (pic.getWidth() / img.getWidth(), pic.getHeight() / img.getHeight());
            g.setOpacity (1.0f); g.drawImage (img, R (pic.getCentreX() - img.getWidth() * k2 / 2, pic.getCentreY() - img.getHeight() * k2 / 2, img.getWidth() * k2, img.getHeight() * k2));
        }
        else { g.setOpacity (1.0f); g.drawImage (stage::scene (proc.theme(), bodyIndex(), proc.paint, (int) (pic.getWidth() * sc), (int) (pic.getHeight() * sc)), pic); }
    }
    const auto& s = cur();
    spaced (g, fit (juce::String (s.name).toUpperCase(), 14, true, card.getWidth() - 20), 14, true, hex (0xf2f3f5), card.getX() + 10, pic.getBottom() + 8, .1f, 1);
    double hz = 440 * std::pow (2.0, (s.root - 69) / 12);
    int rt = std::max (0, (int) std::round (s.root));
    spaced (g, (usingYours() ? "YOURS " + juce::String (s.category) : juce::String ("BANK ") + juce::String (s.category)) + DOT() + "ROOT " + juce::String (kFlats[rt % 12]) + juce::String (rt / 12 - 1)
               + DOT() + juce::String (hz, 1) + " HZ", 6.8f, false, T.soft (.85), card.getX() + 10, pic.getBottom() + 28, .1f, 1);
    Colour sw[] = { T.pale, T.accent, T.accent2 };
    for (int i = 0; i < 3; ++i) fillRound (g, R (card.getX() + 10 + i * 22, pic.getBottom() + 42, 18, 7), 3, sw[i]);
    drawScope (g, R (card.getX() + 8, pic.getBottom() + 56, card.getWidth() - 16, 56), s);
    R wear (card.getX() + 8, card.getBottom() - 40, card.getWidth() - 16, 32);
    bool wh = over (wear);
    g.setGradientFill (juce::ColourGradient::vertical (mix (hue, juce::Colours::white, wh ? .18 : .05), wear.getY(), mix (hue, juce::Colours::black, .28), wear.getBottom()));
    g.fillRoundedRectangle (wear, 6);
    strokeRound (g, wear, 6, A (mix (hue, juce::Colours::white, .35), .8));
    btn ("wearit", wear);
    spaced (g, "WEAR IT", 9.5f, true, inkOn (hue), wear.getCentreX(), wear.getY() + 6, .18f);
    spaced (g, usingYours() ? "YOUR SOUND IS LOADED" : "PICK ONE OF YOUR SOUNDS", 6, false, A (inkOn (hue), .78), wear.getCentreX(), wear.getY() + 20, .12f);
    spaced (g, "Your own sounds play in tune: KNOKKIN finds each one's note - click one to hear it - drop files or folders here", 7.5f, false, hex (0x7c7d86), tr.getX() + 14, tr.getBottom() - 18, 0, 1);
}

void KnokkinEditor::yoursCommand (const juce::String& id)
{
    auto& lib = knokk::UserSounds::get();
    auto packs = lib.packs();
    if (id != "yoursremove") removeArmed = false;
    if (id.startsWith ("yourspack")) { yourPack = id.substring (9).getIntValue(); yourPage = 0; return; }
    if (id == "packprev" || id == "packnext") { int per = 12, pages = std::max (1, ((int) packs.size() + per - 1) / per); packPage = juce::jlimit (0, pages - 1, packPage + (id == "packnext" ? 1 : -1)); yourPack = juce::jlimit (0, std::max (0, (int) packs.size() - 1), packPage * per); yourPage = 0; return; }
    if (id.startsWith ("yourssound")) { selectUserSound (id.substring (10).getIntValue()); return; }
    if (id == "yoursprev") { yourPage = std::max (0, yourPage - 1); return; }
    if (id == "yoursnext") { ++yourPage; return; }
    if (id == "yoursfiles") { addYourSounds (false); return; }
    if (id == "yoursfolder") { addYourSounds (true); return; }
    if (packs.empty() || yourPack >= (int) packs.size()) return;
    auto pack = packs[(size_t) yourPack];
    if (id == "yourstype")
    {
        auto& t = knokk::UserSounds::types();
        auto next = t[(t.indexOf (pack.type) + 1) % t.size()];
        lib.setPackType (pack.name, next);
        proc.refreshUserSounds();
        proc.statusText = pack.display + " plays as " + next + (next == "DONK" || next == "REESE" ? " (an octave up, like the bank's)" : "");
    }
    else if (id == "yoursart")
    {
        chooser = std::make_unique<juce::FileChooser> ("Pick the artwork for " + pack.display, pack.folder, "*.png;*.jpg;*.jpeg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, name = pack.name] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            knokk::UserSounds::get().setArtwork (name, f);
            proc.statusText = "New artwork for " + name;
            repaint();
        });
    }
    else if (id == "yoursremove")
    {
        if (! removeArmed) { removeArmed = true; proc.statusText = "Press REMOVE again to take " + pack.display + " out of YOUR SOUNDS (your own files stay where they are)"; return; }
        removeArmed = false;
        if (usingYours() && lib.packOf (proc.userSound.load()) == yourPack) proc.chooseBankSound (sound());
        lib.removePack (pack.name);
        yourPack = 0; yourPage = 0;
        proc.statusText = "Removing " + pack.display + "...";
    }
}

void KnokkinEditor::addYourSounds (bool folder)
{
    const juce::String type = {};   // guessed from the names (808, bass, donk, sub, Reese); TYPE changes it
    if (folder)
    {
        chooser = std::make_unique<juce::FileChooser> ("Add a folder of your sounds (it becomes a pack)", juce::File(), "*");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this, type] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.isDirectory()) return;
            knokk::UserSounds::get().addFolder (f, type);
            proc.statusText = "Adding the sounds in " + f.getFileName() + "...";
            repaint();
        });
    }
    else
    {
        chooser = std::make_unique<juce::FileChooser> ("Add your sounds", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this, type] (const juce::FileChooser& fc)
        {
            auto fs = fc.getResults();
            if (fs.isEmpty()) return;
            knokk::UserSounds::get().addFiles (fs, {}, type);
            proc.statusText = "Adding " + juce::String (fs.size()) + (fs.size() == 1 ? " sound..." : " sounds...");
            repaint();
        });
    }
}

// ---------------------------------------------------------------------------------------------- theme bank, genre, key

void KnokkinEditor::drawThemeBank (juce::Graphics& g)
{
    drawPanel (g, R (24, 66, 712, 388));
    spaced (g, "THEME BANK", 17, true, T.text, 46, 76, .12f, 1);
    spaced (g, "CLICK A SKIN TO WEAR IT" + DOT() + "RIGHT-CLICK: FAVOURITE" + DOT() + "RANDOM PICKS ANY" + DOT() + "ESC BACK", 7.5f, false, T.soft (.8), 714, 84, .08f, -1);
    const auto& fams = themeFamilies();
    // the family chips shrink together to fit one row (18 families since round 57)
    float x = 46, fs = 7.5f;
    for (int pass = 0; pass < 6; ++pass)
    {
        float total = 0;
        for (auto& fam : fams) { auto lb = fam.toUpperCase(); total += spacedWidth (lb, fs, true, 0) + lb.length() * .45f * fs / 7.5f + 9 * fs / 7.5f + 2.5f; }
        if (total <= 714 - 46 || fs <= 5.6f) break;
        fs = std::max (5.6f, fs * (714 - 46) / total - .05f);
    }
    for (int i = 0; i < fams.size(); ++i)
    {
        auto label = fams[i].toUpperCase();
        float w = spacedWidth (label, fs, true, 0) + label.length() * .45f * fs / 7.5f + 9 * fs / 7.5f;
        chip (g, "fam" + juce::String (i), R (x, 106, w, 20), label, themeFamily == i, false, fs);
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
        if (knokk::Favorites::get().has ("theme", th.name)) star (g, r.getX() + 9, r.getY() + 9, 5, th.accent, true);   // right-click a theme: favourite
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
    R slot (304, 84, 88, 5);
    fillRound (g, slot, 2.5f, juce::Colours::black);
    g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 70)); g.fillRect (slot.getX() + 3, slot.getBottom() + .5f, slot.getWidth() - 6, .7f);
    spaced (g, "SUB OUT", 5.5f, true, A (juce::Colours::white, .35), slot.getCentreX(), 93, .2f);
    // the deck's own UNDO / REDO / RESET (round 63): every knob, button and effect on this page
    deckButton (g, "deckundo", R (400, 76, 46, 20), "UNDO", false, 6.4f);
    deckButton (g, "deckredo", R (450, 76, 46, 20), "REDO", false, 6.4f);
    deckButton (g, "deckreset", R (500, 76, 48, 20), "RESET", false, 6.4f);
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
    // 808 TYPE (round 55): WavGrind's nine 808 patterns and Splice's eight types of 808, for CREATIVE and COMPLEX
    deckButton (g, "type808back", R (38, 352, 16, 20), U ("\xe2\x97\x80"), false, 6.5f);
    deckButton (g, "type808", R (56, 352, 216, 20), "808 TYPE" + DOT() + knokk::typeNames()[juce::jlimit (0, knokk::kNumTypes - 1, proc.type808)], proc.type808 > 0, 6.2f);
    deckButton (g, "type808fwd", R (274, 352, 16, 20), U ("\xe2\x96\xb6"), false, 6.5f);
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
    spaced (g, "PRESETS" + DOT() + "9 EFFECTS + THE QUAKE STAGE" + DOT() + "TAP TO SWITCH" + DOT() + "BARS: LEVEL", 6.5f, true, A (juce::Colours::white, .55), 306, 318, .12f, 1);
    for (int i = 0; i < knokk::FxRack::kSlots; ++i)
    {
        bool fxOn = pv (("fx" + juce::String (i)).toRawUTF8()) > .5f;
        // the nine effects on the first row, the QUAKE stage (shape, heat, metal, push, noise, width) on the second
        int col = i < knokk::FxRack::kQuake ? i : i - knokk::FxRack::kQuake;
        float bx = 306 + col * 46.2f, by = i < knokk::FxRack::kQuake ? 326.f : 355.f;
        deckButton (g, "fx" + juce::String (i), R (bx, by, 43, 20), knokk::FxRack::names()[i], fxOn, 6.0f);
        // the effect's LEVEL: drag up or down (or roll the wheel) to turn the effect up or down in the sound
        juce::String lid = "mini:fx" + juce::String (i) + "lvl";
        float lv = pv (("fx" + juce::String (i) + "lvl").toRawUTF8());
        R bar (bx, by + 22, 43, 5); btn (lid, bar.expanded (0, 2));
        bool lh = over (bar.expanded (0, 2)) || dragId == lid;
        fillRound (g, bar, 3, A (juce::Colours::black, .6)); strokeRound (g, bar, 3, A (juce::Colours::white, lh ? .5 : .18), .7f);
        fillRound (g, R (bar.getX() + 1, bar.getY() + 1, std::max (0.f, (bar.getWidth() - 2) * juce::jlimit (0.f, 1.f, lv / 150.f)), bar.getHeight() - 2), 2.5f, A (T.accent, fxOn ? (lh ? 1 : .85) : .35));
        g.setColour (A (juce::Colours::white, .5)); g.fillRect (bar.getX() + 1 + (bar.getWidth() - 2) * (100.f / 150.f), bar.getY(), .8f, bar.getHeight());   // 100%
        if (lh) spaced (g, juce::String ((int) std::round (lv)) + "%", 5.4f, true, juce::Colours::white, bar.getCentreX(), bar.getY() - 6.5f, .05f);
    }
    spaced (g, U ("\xe2\x97\x80 QUAKE STAGE"), 7, true, A (T.accent, .9), 306 + 6 * 46.2f + 6, 360, .14f, 1);
    spaced (g, "TONE" + DOT() + "COLOUR" + DOT() + "NOISE" + DOT() + "WIDTH", 5.6f, false, A (juce::Colours::white, .45), 306 + 6 * 46.2f + 6, 371, .08f, 1);
    g.setColour (juce::Colour ((juce::uint8) 255, 255, 255, (juce::uint8) 26)); g.fillRect (plate.getX() + 16, 386.f, plate.getWidth() - 32, .7f);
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

/// EDIT ROLL's toolbars, as on the desktop's piano roll: the tools, SNAP, UNDO / REDO / DONE on top, the edit
/// tools under them, and zoom, view options, DRAG MIDI and what's under the mouse at the bottom.
void KnokkinEditor::drawRollPage (juce::Graphics& g)
{
    auto& rv = rollView;
    float x = 24;
    auto wd = [] (const juce::String& s, float em, float pad) { return spacedWidth (s, em, true, .06f) + pad; };
    for (int t = 0; t < 8; ++t)
    {
        juce::String label = LineView::toolName (t); float w = wd (label, 6.4f, 10);
        chip (g, "pr:tool:" + juce::String (t), R (x, 66, w, 20), label, (int) rv.tool == t, false, 6.4f); x += w + 2.5f;
    }
    x += 5;
    juce::String sn = "SNAP" + DOT() + LineView::snapName (rv.snapIndex); float sw = wd (sn, 7.2f, 14);
    chip (g, "pr:snap", R (x, 66, sw, 20), sn, false, false, 7.2f); x += sw + 3;
    juce::String sc2 = "SCALE" + DOT() + keyName (proc.key()).toUpperCase(); float scw = wd (sc2, 7.2f, 14);
    chip (g, "pr:scale", R (x, 66, scw, 20), sc2, rv.inScale, false, 7.2f); x += scw + 3;
    { juce::String sl = U ("SLIDE NOTE \xe2\x97\xa2"); float slw = wd (sl, 7.2f, 14); chip (g, "pr:slidedraw", R (x, 66, slw, 20), sl, rv.slideDraw, false, 7.2f); }   // FL's slide toggle
    float right = 736;
    for (auto [id, label] : { std::pair { "pr:done", "DONE" }, { "pr:redo", "REDO" }, { "pr:undo", "UNDO" } })
    { float w = wd (label, 7.2f, 14); right -= w; chip (g, id, R (right, 66, w, 20), label, juce::String (id) == "pr:done", true, 7.2f); right -= 3; }
    x = 24;
    std::pair<const char*, juce::String> ops[] = { { "quantize", "QUANTIZE" }, { "chop", "CHOP" }, { "glue", "GLUE" }, { "legato", "LEGATO" }, { "arp", "ARP" },
        { "fliph", U ("FLIP \xe2\x86\x94") }, { "flipv", U ("FLIP \xe2\x86\x95") }, { "humanize", "HUMANIZE" }, { "random", "RANDOM" }, { "toscale", "TO SCALE" },
        { "dup", "DUPLICATE" }, { "slide", "SLIDE" }, { "swoop", "SLIDE NOTE" }, { "half", U ("\xc2\xbd LEN") }, { "double", U ("2\xc3\x97 LEN") }, { "copy", "COPY" }, { "paste", "PASTE" },
        { "clear", "CLEAR" }, { "knokk", "KNOKK" } };
    for (auto& [id, label] : ops)
    {
        float w = wd (label, 6.2f, 9);
        if (x + w > 737) break;
        chip (g, "pr:op:" + juce::String (id), R (x, 90, w, 17), label, false, false, 6.2f); x += w + 2.5f;
    }
    x = 26;
    chip (g, "pr:zoomout", R (x, 437, 22, 18), U ("\xe2\x88\x92"), false, false, 9); x += 25;
    chip (g, "pr:zoomin", R (x, 437, 22, 18), "+", false, false, 9); x += 25;
    chip (g, "pr:fit", R (x, 437, 34, 18), "FIT", false, false, 6.8f); x += 37;
    chip (g, "pr:keys", R (x, 437, 40, 18), "KEYS ?", rv.showKeys, false, 6.8f); x += 43;
    chip (g, "pr:rows", R (x, 437, 60, 18), "KEY ROWS", rv.keyRows, false, 6.8f); x += 63;
    chip (g, "pr:ghost", R (x, 437, 58, 18), "CHORDS", rv.ghost, false, 6.8f); x += 61;
    chip (g, "pr:lock", R (x, 437, 64, 18), "IN SCALE", rv.inScale, false, 6.8f); x += 67;
    chip (g, "roll:midi", R (x, 437, 66, 18), "DRAG MIDI", false, false, 6.8f); x += 70;
    spaced (g, fit (rv.info(), 6.8f, false, 734 - x - 14), 6.8f, false, T.soft (.85), 734, 441.5f, .03f, -1);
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
        if (id.startsWith ("tab")) { bankTab = id.substring (3).getIntValue(); removeArmed = false; repaint(); return; }
        if (id.startsWith ("yours") || id == "packprev" || id == "packnext") { yoursCommand (id); repaint(); return; }
        if (id.startsWith ("fav:") || id.startsWith ("fav+:")) { favCommand (id, right); repaint(); return; }
        if (id.startsWith ("favstar") || (id.startsWith ("item") && right))
        {
            auto items = sectionItems (bankTab); int j = id.fromLastOccurrenceOf (id.startsWith ("item") ? "item" : "favstar", false, false).getIntValue();
            if (j < (int) items.size()) { juce::String nm (KnokkinProcessor::bank()[(size_t) items[(size_t) j]].name); bool now = knokk::Favorites::get().toggle ("sound", nm); proc.statusText = nm + (now ? " is a favourite now (FAVS tab)" : " is off the favourites"); }
            repaint(); return;
        }
        if (id.startsWith ("item")) { auto items = sectionItems (bankTab); int j = id.substring (4).getIntValue(); if (j < (int) items.size()) selectSound (items[(size_t) j]); repaint(); return; }
        if (id == "wearit") { if (usingYours()) selectUserSound (proc.userSound.load()); else selectSound (sound()); proc.statusText = "Wearing " + proc.currentSoundName(); repaint(); return; }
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
        else if (param.startsWith ("fx") && param.endsWith ("lvl")) { lo = 0; hi = 150; }
        float v = juce::jlimit (lo, hi, dragV0 + (dragY0 - mouse.y) * (hi - lo) / 150.f);
        if (param == "bpm")
        {
            if (proc.isRunning()) proc.statusText = "Your DAW sets the tempo while it plays";
            else { proc.internalBpm.store (std::round (v)); proc.statusText = "Tempo " + juce::String ((int) std::round (v)) + " BPM"; }
        }
        else proc.setParam (param, param == "volume" ? std::round (v * 10) / 10 : std::round (v));
        if (param == "rolls" || param == "slide" || param == "density") proc.knobsMoved();   // the line follows while the knob turns (round 64)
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
        if (param == "rolls" || param == "slide" || param == "density") proc.knobsMoved();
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
        float lo = m ? m->lo : 0, hi = m ? m->hi : param.endsWith ("lvl") ? 150 : 100;
        proc.setParam (param, juce::jlimit (lo, hi, pv (param.toRawUTF8()) + dir * (param.endsWith ("lvl") ? 5 : 1)));
        if (param.endsWith ("lvl")) proc.statusText = juce::String (knokk::FxRack::names()[param.substring (2, 3).getIntValue()]) + " level " + juce::String ((int) pv (param.toRawUTF8())) + "%";
        if (param == "rolls" || param == "slide" || param == "density") proc.knobsMoved();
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
    // FL Studio's transport keys (round 58). In a DAW they're the DAW's: returned unused, they go on to FL Studio
    // (Space play/stop, Ctrl+Space play/pause, R record, L pattern/song, Home, numpad +/-...), and KNOKKIN follows
    // its transport. The standalone app has no DAW, so there they work on KNOKKIN itself.
    {
        const auto m = k.getModifiers(); const int code = k.getKeyCode(); const auto ch = juce::CharacterFunctions::toUpperCase (k.getTextCharacter());
        const bool ctl = m.isCommandDown() || m.isCtrlDown(), standalone = juce::JUCEApplicationBase::isStandaloneApp();
        const bool transport = code == juce::KeyPress::spaceKey || code == juce::KeyPress::homeKey || code == juce::KeyPress::numberPadAdd || code == juce::KeyPress::numberPadSubtract
                               || (! ctl && ! m.isAltDown() && ch == 'R' && page != themes);
        if (transport && ! standalone) return false;
        if (code == juce::KeyPress::spaceKey && ctl)   // FL: Ctrl+Space plays / pauses (it carries on from where it paused)
        {
            if (proc.internalPlay.load()) { proc.resumePpq.store (proc.nowPpq.load()); proc.internalPlay.store (false); proc.statusText = "Paused (Ctrl+Space carries on, Space plays from the start)"; }
            else { proc.playFrom (proc.resumePpq.load()); proc.statusText = "Playing on from bar " + juce::String ((int) (proc.resumePpq.load() / 4) + 1); }
            repaint(); return true;
        }
        if (code == juce::KeyPress::spaceKey) { proc.resumePpq.store (0); togglePlay(); repaint(); return true; }
        if (code == juce::KeyPress::homeKey) { proc.resumePpq.store (0); if (proc.internalPlay.load()) proc.playFrom (0); proc.statusText = "Back to the start (Home)"; repaint(); return true; }
        if (code == juce::KeyPress::numberPadAdd || code == juce::KeyPress::numberPadSubtract) { click (code == juce::KeyPress::numberPadAdd ? "hist:fwd" : "hist:back", false); repaint(); return true; }   // FL: numpad +/- the next / previous pattern
        if (transport && ch == 'R') { click ("capture", false); repaint(); return true; }   // FL: R records - here CAPTURE
    }
    if (page == front && (k.getTextCharacter() == 'n' || k.getTextCharacter() == 'N')) { click ("newline", false); return true; }
    bool ctrl = k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown();
    if (page != roll && ctrl && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { click (k.getModifiers().isShiftDown() ? "hist:fwd" : "hist:back", false); return true; }
    if (page != roll && ctrl && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { click ("hist:fwd", false); return true; }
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
    else if (id.startsWith ("th") && id.substring (2).containsOnly ("0123456789"))
    {
        int ti = id.substring (2).getIntValue();
        if (right) { auto nm = pluginThemes()[(size_t) ti].name; bool now = knokk::Favorites::get().toggle ("theme", nm); proc.statusText = nm + (now ? " is a favourite now (KNOKK BANK, FAVS)" : " is off the favourites"); }
        else setTheme (ti);
    }
    else if (id == "type808" || id == "type808back" || id == "type808fwd")
    {
        int d = id == "type808back" || (id == "type808" && right) ? -1 : 1;
        proc.type808 = (proc.type808 + d + knokk::kNumTypes) % knokk::kNumTypes;
        if (proc.patMode != 0 && proc.patMode != 1 && proc.type808 > 0) proc.patMode = 1;   // the types write COMPLEX (or CREATIVE) lines
        proc.generated = true; proc.knokk (false);
        proc.statusText = juce::String ("808 TYPE ") + knokk::typeNames()[proc.type808] + ": " + knokk::typeLesson (proc.type808);
    }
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
    else if (id == "hist:back" || id == "hist:fwd") { proc.historyStep (id == "hist:back" ? -1 : 1); rollView.repaint(); }
    else if (id == "frontpat")
    {
        static const int order[] = { 0, 1, 3, 2 };   // CREATIVE, COMPLEX, KITS, SUB
        int at = 0; for (int i = 0; i < 4; ++i) if (order[i] == proc.patMode) at = i;
        int nm = order[(at + (right ? 3 : 1)) % 4];
        patternCommand (nm == 0 ? "pat:creative" : nm == 1 ? "pat:complex" : nm == 3 ? "pat:kits" : "pat:sub", false);
        if (nm != 3) proc.statusText = "Pattern: " + KnokkinProcessor::patName (nm) + " - " + proc.statusText;
    }
    else if (id == "frontpatback" || id == "frontpatfwd")
    {
        static const int order[] = { 0, 1, 3, 2 };
        int at = 0; for (int i = 0; i < 4; ++i) if (order[i] == proc.patMode) at = i;
        int nm = order[(at + (id == "frontpatback" ? 3 : 1)) % 4];
        patternCommand (nm == 0 ? "pat:creative" : nm == 1 ? "pat:complex" : nm == 3 ? "pat:kits" : "pat:sub", false);
    }
    else if (id == "frontpatrnd")
    {
        static const int modes[] = { 0, 1, 3 };
        int nm = modes[juce::Random::getSystemRandom().nextInt (3)];
        proc.patMode = nm; proc.generated = true; proc.knokk (true);
        proc.statusText = "Pattern: " + KnokkinProcessor::patName (nm) + " - " + proc.statusText;
    }
    else if (id == "genreback" || id == "genrefwd")
    {
        int gi = (int) pv ("genre"), n = kNumGenres;
        proc.pickGenre (((gi + (id == "genreback" ? -1 : 1)) % n + n) % n, "");
    }
    else if (id == "frontpatlock")
    {
        proc.patLock = ! proc.patLock;
        proc.statusText = proc.patLock ? "PATTERN is locked: it stays " + KnokkinProcessor::patName (proc.patMode)
                                       : "PATTERN is unlocked: every KNOKK picks CREATIVE, COMPLEX or KITS for you";
    }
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
        proc.statusText = "Body: " + carBodies()[(size_t) proc.body].name + DOT() + carBodies()[(size_t) proc.body].about + DOT() + "kept when you change theme (RESET: the theme's own car)";        KnokkinProcessor::saveCarPick (proc.body);
    }
    else if (id == "editroll")
    {
        // drill and Jersey club open on FL Studio's 1/3 beat (triplet 8ths), the rest on the 16ths (round 63)
        bool trip = knokk::tripletGenre (kGenres[juce::jlimit (0, kNumGenres - 1, (int) pv ("genre"))].name);
        if (trip && rollView.snapIndex == 3) rollView.snapIndex = 4; else if (! trip && rollView.snapIndex == 4) rollView.snapIndex = 3;
        setPage (roll); rollView.fit(); rollView.grabKeyboardFocus(); proc.statusText = "Piano roll - P draw, B paint, E select, C slice, D delete, T mute - Ctrl+Z undo"; }
    else if (id == "follow")
    {
        if (proc.nnBusy.load()) proc.statusText = "Knokk Finder is still finding the bass line...";
        else if (! proc.hasHeard) proc.statusText = "KNOKK FINDER finds the low end of a loop: CAPTURE it or LOAD it, then KNOKK for ideas on it";
        else proc.setFollowing (! proc.following);
    }
    else if (id == "deckrandom") proc.randomDeck();
    else if (id == "deckundo") proc.deckUndo();
    else if (id == "deckredo") proc.deckRedo();
    else if (id == "deckreset") proc.deckReset();
    else if (id == "decklock") { proc.deckLock = ! proc.deckLock; proc.statusText = proc.deckLock ? "Stereo deck locked: RANDOM leaves every knob and effect as it is" : "Stereo deck unlocked: RANDOM rolls it"; }
    else if (id.startsWith ("pr:"))
    {
        auto& rv = rollView; auto c = id.substring (3);
        if (c.startsWith ("tool:")) { rv.tool = (LineView::Tool) c.substring (5).getIntValue(); proc.statusText = juce::String (LineView::toolName ((int) rv.tool)) + ": " + rv.toolHint(); }
        else if (c.startsWith ("op:")) { auto o = c.substring (3); if (o == "knokk") { rv.snapshot(); proc.knokk (true); } else rv.op (o); }
        else if (c == "snap") { rv.snapIndex = (rv.snapIndex + (right ? 8 : 1)) % 9; proc.statusText = "Snap " + juce::String (LineView::snapName (rv.snapIndex)) + " - hold ALT to place freely"; }
        else if (c == "undo") rv.undo();
        else if (c == "redo") rv.redo();
        else if (c == "done") { setPage (front); proc.statusText = "Edited line ready"; }
        else if (c == "zoomin") rv.zoom (.5, 44 + 332);
        else if (c == "zoomout") rv.zoom (2, 44 + 332);
        else if (c == "fit") rv.fit();
        else if (c == "keys") { rv.showKeys = ! rv.showKeys; rv.repaint(); }
        else if (c == "rows") rv.keyRows = ! rv.keyRows;
        else if (c == "ghost") rv.ghost = ! rv.ghost;
        else if (c == "slidedraw") { rv.slideDraw = ! rv.slideDraw; if (rv.slideDraw) rv.tool = LineView::Draw; proc.statusText = rv.slideDraw ? "SLIDE NOTE on (FL Studio's slide toggle): draw over a note and the 808 glides to that pitch from there" : juce::String ("SLIDE NOTE off: new notes are normal notes"); }
        else if (c == "lock" || c == "scale") { rv.inScale = ! rv.inScale; proc.statusText = rv.inScale ? "IN SCALE: new and moved notes stay in " + keyName (proc.key()) : juce::String ("IN SCALE off: any note can be drawn"); }
        rv.repaint();
    }
    repaint();
}

void KnokkinEditor::setTheme (int i, bool remember)
{
    i = juce::jlimit (0, (int) pluginThemes().size() - 1, i);
    proc.setParam ("theme", (float) i);
    proc.paint = 0;   // a new skin brings its own paint; the car you picked stays (round 58: car over the theme)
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
    proc.chooseBankSound (i);
    if (! proc.isRunning()) proc.audition (24 + proc.key() % 12);
}

void KnokkinEditor::selectUserSound (int i)
{
    proc.chooseUserSound (i);
    yourPack = std::max (0, knokk::UserSounds::get().packOf (i));
    if (! proc.isRunning()) proc.audition (24 + proc.key() % 12);
}

void KnokkinEditor::randomSound()
{
    if (usingYours())
    {
        // the random 808 stays with YOUR SOUNDS while one of them is loaded
        int n = knokk::UserSounds::get().count(), cur0 = proc.userSound.load();
        if (n <= 0) return;
        int pick = juce::Random::getSystemRandom().nextInt (n);
        if (n > 1 && pick == cur0) pick = (pick + 1 + juce::Random::getSystemRandom().nextInt (n - 1)) % n;
        selectUserSound (pick);
        proc.statusText = "Random from YOUR SOUNDS: " + proc.currentSoundName();
        return;
    }
    int n = proc.soundCount(), pick = juce::Random::getSystemRandom().nextInt (n);
    if (n > 1 && pick == sound()) pick = (pick + 1 + juce::Random::getSystemRandom().nextInt (n - 1)) % n;
    selectSound (pick);
    proc.statusText = "Random 808: " + juce::String (KnokkinProcessor::bank()[(size_t) pick].name);
}

void KnokkinEditor::stepSound (int dir)
{
    if (usingYours())
    {
        int n = knokk::UserSounds::get().count();
        if (n > 0) selectUserSound ((proc.userSound.load() + dir + n) % n);
        return;
    }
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
    if (page == bank && bankTab == 5) for (auto& f : files) if (juce::File (f).isDirectory()) return true;
    return false;
}

void KnokkinEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::File f (files[0]);
    if (page == bank && bankTab == 5)
    {
        // dropped on YOURS: the sounds (or folders) join YOUR SOUNDS
        auto& lib = knokk::UserSounds::get();
        juce::Array<juce::File> audio;
        for (auto& p : files) { juce::File x (p); if (x.isDirectory()) lib.addFolder (x, {}); else if (x.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) audio.add (x); }
        if (! audio.isEmpty()) lib.addFiles (audio, {}, {});
        proc.statusText = "Adding to YOUR SOUNDS...";
        repaint();
        return;
    }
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
