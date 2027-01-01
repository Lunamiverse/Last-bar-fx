#include "Panels.h"
#include "LayerMeta.h"
#include "KeyMap.h"

namespace insane
{
using R = juce::Rectangle<float>; using P = juce::Point<float>;
static juce::Font F (float h, bool b = true, float k = 0.03f) { return art::font (h * 1.08f, b, k * 0.5f).withHorizontalScale (0.91f); }      // la letra estrecha y alta de la maqueta
static constexpr auto centred = juce::Justification::centred; static constexpr auto left = juce::Justification::centredLeft;

static void drawPill (juce::Graphics& g, R r, const juce::String& s, juce::Colour c, bool on, bool over, float h = 15.0f)
{
    g.setColour (on ? c.withAlpha (c == art::cyan ? 0.38f : 0.10f) : juce::Colour (0xff070709)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (on) art::neonRect (g, r, r.getHeight() * 0.5f, c, c, 1.5f, 0.45f); else { g.setColour (over ? c.withAlpha (0.8f) : art::rimC); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.1f); }
    g.setFont (F (h)); g.setColour (on ? c.brighter (0.55f) : art::text.withAlpha (over ? 1.0f : 0.8f)); g.drawText (s, r, centred);
}

// casilla para escribir un valor exacto: aparece encima del numero y se va con Enter, Esc o al tocar otra cosa
static void styleBox (juce::TextEditor& b, float h) { b.setJustification (centred); b.setInputRestrictions (12); b.setFont (F (h)); b.setBorder ({}); b.setIndents (2, 1); b.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0a0810)); b.setColour (juce::TextEditor::textColourId, art::lime); b.setColour (juce::TextEditor::outlineColourId, art::green); b.setColour (juce::TextEditor::focusedOutlineColourId, art::green); }
static void openBox (juce::TextEditor& b, R r, const juce::String& s) { b.setBounds (r.toNearestInt()); b.setText (s, false); b.setVisible (true); b.grabKeyboardFocus(); b.selectAll(); }

static void exportAndDrag (PanelHost& h, std::vector<exporter::Options> os, juce::Component* src)
{
    juce::StringArray files; juce::MouseCursor::showWaitCursor();
    for (auto& o : os) { o.bits = h.processor().exportBits; const auto f = h.processor().exportTo (o, exporter::folder()); if (f.existsAsFile()) files.add (f.getFullPathName()); }
    juce::MouseCursor::hideWaitCursor();
    if (files.isEmpty()) { h.hostSay ("NOTHING TO EXPORT"); return; }
    h.hostSay ("DROP IT ON A BAR LINE"); juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, src);
}

//==============================================================================
//  FX CURVE / KNOBS / STEPS / RECORDER
//==============================================================================
FxPanel::FxPanel (PanelHost& h) : host (h) { setRepaintsOnMouseActivity (false); styleBox (box, 16.0f); box.addListener (this); addChildComponent (box); }

void FxPanel::setView (View v) { endEdit (false); if (v == View::steps && spec.gridCols == 0) v = View::knobs; view = v; page = 0; confirmDel = 0; repaint(); }

void FxPanel::refresh()
{
    shown = host.hostShown(); const auto id = shown.presetKey.startsWith ("fx:") ? shown.presetKey.substring (3) : juce::String ("preset");
    spec = fx::spec (shown); if (id != fxId) { endEdit (false); page = 0; fxId = id; } col = art::fxColours (id);
    if (dragPoint < 0 && ! dirty) edit = shown.curve;
    if (view == View::steps && spec.gridCols == 0) view = View::knobs;
    page = juce::jmin (page, juce::jmax (0, ((int) spec.knobs.size() - 1) / 6)); repaint();
}

R FxPanel::tabRect (int i) const { return i == 0 ? R (566, 20, 76, 29) : i == 1 ? R (657, 20, 67, 29) : R (691, 204, 71, 31); }
R FxPanel::shapeRect (int i) const { return { 149.0f + (float) i * 39.0f, 16, i < Curve::numShapes ? 38.0f : 52.0f, 37 }; }
R FxPanel::sideRect (int i) const { return { 691, 73.0f + (float) i * 46.0f, 71, 31 }; }
R FxPanel::gridArea() const { return spec.gridRows > 1 ? R (110, 62, 566, 152) : R (86, 72, 590, 128); }
P FxPanel::knobAt (int s) const { return { 84.0f + (float) s * 108.0f, 142 }; }
P FxPanel::pt (const Curve::Point& p) const { const auto b = plot(); return { b.getX() + p.x * b.getWidth(), b.getBottom() - p.y * b.getHeight() }; }
// botones de modo: uno por modo, o dos grupos (donde suena | cuanto dura) cuando el efecto los combina
static int modeOf (const FxLayer& l) { auto it = l.values.find ("size"); return it != l.values.end() ? juce::roundToInt (it->second) : 0; }
int FxPanel::pillCount() const { return spec.placed ? 5 : spec.modes.size(); }
juce::String FxPanel::pillText (int i) const { static const char* t[] = { "BEFORE", "AFTER", "SHORT", "MEDIUM", "LONG" }; return spec.placed ? juce::String (t[i]) : spec.modes[i]; }
bool FxPanel::pillOn (int i) const { const int m = modeOf (shown); return ! spec.placed ? i == m : i < 2 ? (m >= 3) == (i == 0) : m % 3 == i - 2; }
int FxPanel::pillMode (int i) const { const int m = modeOf (shown); return ! spec.placed ? i : i == 0 ? 3 + m % 3 : i == 1 ? m % 3 : (m >= 3 ? 3 : 0) + i - 2; }
juce::String FxPanel::swellNote() const
{
    if (! spec.placed) return {}; const auto& p = host.processor(); const int fit = fx::swellFit (shown, host.hostRange().getStart(), p.timeline.getSampleRate(), p.effectiveBpm());
    return fit == 2 ? "No room before this part: the swell can't play. Use AFTER" : fit == 1 ? "Close to the start of the song: shorter swell" : juce::String();
}
void FxPanel::paintNote (juce::Graphics& g)
{
    const auto t = swellNote(); if (t.isEmpty()) return; const auto r = view == View::curve ? R (360, 22).withCentre ({ plot().getCentreX(), plot().getY() + 17 }) : R (360, 22).withCentre ({ 388, 234 });
    const juce::Colour amber (0xffffb52e); g.setColour (juce::Colour (0xf0100b04)); g.fillRoundedRectangle (r, 7); g.setColour (amber.withAlpha (0.7f)); g.drawRoundedRectangle (r, 7, 1); g.setColour (amber); g.setFont (F (14.0f, false)); g.drawText (t, r, centred);
}
R FxPanel::modeRect (int i) const
{
    float x = 200; const auto f = F (14.5f); for (int k = 0; k <= i; ++k) { const float w = (float) juce::GlyphArrangement::getStringWidthInt (f, pillText (k)) + 24.0f; if (spec.placed && k == 2) x += 12; if (k == i) return { x, 18, w, 28 }; x += w + 5; } return {};
}
R FxPanel::takeRect (int i) const { return { 468, 64.0f + (float) i * 31.0f, 294, 28 }; }

FxPanel::Hit FxPanel::hitAt (P p) const
{
    for (int i = 0; i < 3; ++i) if (tabRect (i).contains (p)) return { Hit::tab, i };
    if (view == View::curve)
    {
        for (int i = 0; i <= Curve::numShapes; ++i) if (shapeRect (i).contains (p)) return { Hit::shape, i };
        int best = -1; float bd = 15; for (int i = 0; i < (int) edit.pts.size(); ++i) if (const float d = pt (edit.pts[(size_t) i]).getDistanceFrom (p); d < bd) { bd = d; best = i; }
        if (best >= 0) return { Hit::point, best };
        if (plot().expanded (4).contains (p)) return { Hit::plot };
        for (int i = 0; i < 3; ++i) if (sideRect (i).contains (p)) return { i == 0 ? Hit::smooth : i == 1 ? Hit::random : Hit::reset };
    }
    if (view == View::knobs || view == View::steps) for (int i = 0; i < pillCount(); ++i) if (modeRect (i).contains (p)) return { Hit::mode, i };
    if (view == View::knobs)
    {
        for (int i = 0; i < 6; ++i) if (page * 6 + i < (int) spec.knobs.size()) if (R (88, 24).withCentre (knobAt (i).translated (0, 65)).contains (p)) return { Hit::value, page * 6 + i }; else if (R (106, 150).withCentre (knobAt (i)).contains (p)) return { Hit::knob, page * 6 + i };
        if (spec.knobs.size() > 6 && R (691, 165, 71, 31).contains (p)) return { Hit::page };
    }
    if (view == View::steps)
    {
        const auto a = gridArea(); if (a.contains (p) && spec.gridCols > 0) return { Hit::cell, juce::jlimit (0, spec.gridCols - 1, (int) ((p.x - a.getX()) / a.getWidth() * (float) spec.gridCols)), juce::jlimit (0, juce::jmax (0, spec.gridRows - 1), (int) ((p.y - a.getY()) / a.getHeight() * (float) spec.gridRows)) };
        for (int i = 1; i < 3; ++i) if (sideRect (i).contains (p)) return { i == 1 ? Hit::random : Hit::reset };
    }
    if (view == View::recorder)
    {
        if (P (82, 118).getDistanceFrom (p) < 46) return { Hit::rec };
        if (R (28, 194, 108, 29).contains (p)) return { Hit::monitor };
        auto& tk = host.processor().recorder.getTakes(); const int n = (int) tk.size();
        for (int i = 0; i < 4 && i + takeScroll < n; ++i) if (const auto r = takeRect (i); r.contains (p))
        {
            const int id = tk[(size_t) (n - 1 - i - takeScroll)].id; const float x = p.x - r.getX();
            return { x < 24 ? Hit::takeDrag : x > 268 ? Hit::takeDel : x > 240 ? Hit::takePlay : x > 196 ? Hit::takeNudge : Hit::take, id, x > 218 ? 1 : -1 };
        }
        if (host.processor().recorder.canUndoRemove() && R (468, 194, 150, 26).contains (p)) return { Hit::recUndo };
    }
    return {};
}

float FxPanel::playhead() const
{
    auto& tl = host.processor().timeline; const auto p = tl.uiPlaying.load() ? tl.uiPlayPos.load() : tl.getAuditionPos(); const auto r = host.hostRange();
    return p < 0 || r.getLength() <= 0 || (double) p < r.getStart() || (double) p >= r.getEnd() ? -1.0f : (float) (((double) p - r.getStart()) / r.getLength());
}

void FxPanel::push (bool now)
{
    if (! dirty || (! now && sincePush < 0.07)) return;
    dirty = false; sincePush = 0; const auto c = edit; host.hostChange ([&c] (FxLayer& l) { l.curve = c; });
}

void FxPanel::tick (float dt)
{
    t += dt; sincePush += dt; push (false); if (confirmDel != 0 && t > confirmT) { confirmDel = 0; repaint(); }
    auto& rec = host.processor().recorder; if (rec.getState() == Recorder::State::full) { rec.stop(); host.hostSay ("TAKE IS FULL: 3 MINUTES"); }
    if (view == View::recorder) { level += (rec.level.load() - level) * 0.4f; if (rec.isRecording()) { rec.level.store (rec.level.load() * 0.9f); repaint(); } }
    const float ph = playhead(); if (std::abs (ph - lastPh) > 1.0e-5f) { lastPh = ph; if (view != View::recorder && view != View::knobs) repaint(); }
}

void FxPanel::pill (juce::Graphics& g, R r, const juce::String& s, juce::Colour c, bool on, bool over) const { drawPill (g, r, s, c, on, over); }

// lineas y numeros de compas: caen donde estan de verdad, aunque el tramo empiece a mitad de compas
void FxPanel::bars (juce::Graphics& g, R b)
{
    const auto r = host.hostRange(); const double bar = host.hostBar(); if (r.getLength() <= 0 || bar <= 0) return;
    const double off = (double) host.processor().tempo().offset; int every = 1; while (r.getLength() / (bar * every) > 9) every *= 2;
    const bool fine = r.getLength() / bar < 5; g.setFont (F (15.5f, false));
    for (double k = std::ceil ((r.getStart() - off) / (bar / 4) - 1e-6); ; ++k)
    {
        const double s = off + k * bar / 4; if (s > r.getEnd() + 1) break; const auto q = (juce::int64) std::llround (k); const bool on = q % 4 == 0; if (! on && ! fine) { if (r.getLength() / bar > 12) continue; }
        const float x = b.getX() + (float) ((s - r.getStart()) / r.getLength()) * b.getWidth(); g.setColour (juce::Colour (0xffb8d8cc).withAlpha (on ? 0.30f : 0.10f)); g.fillRect (x, b.getY(), 1.0f, b.getHeight());
        if (on && (q / 4) % every == 0) { g.setColour (art::text.withAlpha (0.9f)); g.drawText (juce::String (q / 4 + 1), R (x - 24, b.getBottom() + 5, 48, 18), centred); }
        else if (fine && ! on && r.getLength() / bar < 2.2) { g.setColour (art::dim); g.setFont (F (12.5f, false)); g.drawText (juce::String (q / 4 + 1) + "." + juce::String (q % 4 + 1), R (x - 24, b.getBottom() + 5, 48, 18), centred); g.setFont (F (15.5f, false)); }
    }
}

void FxPanel::header (juce::Graphics& g)
{
    static const char* names[] = { "CURVE", "KNOBS", "STEPS" };
    for (int i = 0; i < 3; ++i) { const bool on = (int) view == i, ok = i < 2 || spec.gridCols > 0; if (! ok && view != View::steps) { g.setColour (art::faint.withAlpha (0.5f)); g.setFont (F (15.0f)); g.drawText (names[i], tabRect (i), centred); continue; } pill (g, tabRect (i), names[i], art::green, on, hover == Hit { Hit::tab, i }); }
}

void FxPanel::paint (juce::Graphics& g)
{
    header (g);
    if (view == View::curve) { paintCurve (g); paintNote (g); } else if (view == View::knobs) { paintKnobs (g); paintNote (g); } else if (view == View::steps) paintSteps (g); else paintRecorder (g);
}

void FxPanel::paintCurve (juce::Graphics& g)
{
    art::drawTitle (g, "FX", { 20, 16, 43, 38 }, art::lime, 0.45f); g.setFont (F (20.0f)); art::neonText (g, "CURVE", { 71, 16, 76, 38 }, art::lime, left, 0.3f);
    
    const int now = edit.empty() ? 0 : edit.shape;
    for (int i = 0; i <= Curve::numShapes; ++i)
    {
        const auto r = shapeRect (i).reduced (2); const bool on = i == Curve::numShapes ? now < 0 : now == i, over = hover == Hit { Hit::shape, i }; const auto c = on ? art::lime : over ? art::text : juce::Colour (0xffb9bcb4).withAlpha (0.85f);
        if (on) { g.setColour (art::green.withAlpha (0.2f)); g.fillRoundedRectangle (r, 10); art::neonRect (g, r, 10, art::green, art::green, 1.3f, 0.4f); }
        if (i == Curve::numShapes) { g.setColour (c); g.setFont (F (12.5f, true, 0.01f)); g.drawText ("CUSTOM", r, centred); continue; }
        const auto cv = Curve::make (i, i == Curve::pulse ? 1.6 : 8); juce::Path p; const auto q = r.reduced (7, 10);
        for (int k = 0; k <= 40; ++k) { const float x = (float) k / 40.0f, y = i == Curve::flat ? 0.5f : cv.eval (x); const P a (q.getX() + x * q.getWidth(), q.getBottom() - y * q.getHeight()); if (k == 0) p.startNewSubPath (a); else p.lineTo (a); }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto b = plot(); g.setColour (juce::Colour (0xff050308).withAlpha (0.72f)); g.fillRect (b);
    g.setColour (art::violet.withAlpha (0.16f)); for (int i = 1; i < 4; ++i) g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) i / 4.0f, b.getWidth(), 1.0f);
    bars (g, b);
    g.setColour (art::text.withAlpha (0.92f)); g.setFont (F (16.5f)); for (int i = 0; i < 3; ++i) g.drawText (juce::String (100 - i * 50) + "%", R (6, b.getY() + b.getHeight() * (float) i * 0.5f - 7 - 2 * (float) i, 66, 20), juce::Justification::centredRight);
    // la curva: exactamente lo que recibe el motor
    juce::Path line; const int N = 309;
    for (int k = 0; k <= N; ++k) { const float x = (float) k / (float) N; const P a = pt ({ x, edit.eval (x) }); if (k == 0) line.startNewSubPath (a); else line.lineTo (a); }
    juce::Path fill (line); fill.lineTo (b.getBottomRight()); fill.lineTo (b.getBottomLeft()); fill.closeSubPath();
    const auto c1 = col.a; const auto tint = c1.interpolatedWith (juce::Colour (0xff3fb878), 0.62f);
    { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (fill);
      juce::ColourGradient v (tint.withMultipliedBrightness (0.56f), 0, b.getY(), tint.withMultipliedSaturation (0.7f).withMultipliedBrightness (0.13f), 0, b.getBottom(), false); v.addColour (0.45, tint.withMultipliedSaturation (0.8f).withMultipliedBrightness (0.28f)); g.setGradientFill (v); g.fillRect (b);
      g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), b.getX() + b.getWidth() * 0.35f, 0, juce::Colour (0xff060a12).withAlpha (0.55f), b.getRight(), 0, false)); g.fillRect (b);
      g.setColour (tint.brighter (0.5f).withAlpha (0.16f)); for (int i = 1; i < 4; ++i) g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) i / 4.0f, b.getWidth(), 1.0f); bars (g, b); }
    const auto core = c1.interpolatedWith (juce::Colours::white, 0.45f); { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (b.expanded (10, 8).toNearestInt()); art::neonPath (g, line, core.interpolatedWith (tint, 0.5f), tint, 1.8f, 0.4f); }
    g.setColour (tint.withAlpha (0.55f)); g.drawRect (b, 1.0f);
    if (hover.kind == Hit::plot || hover.kind == Hit::point) { g.setFont (F (14.0f)); g.setColour (c1.brighter (0.5f).withAlpha (0.95f)); g.drawText (host.hostName (shown.presetKey), b.reduced (8, 5), juce::Justification::topRight); }
    if (edit.empty() && hover.kind == Hit::plot) { g.setColour (art::text.withAlpha (0.7f)); g.setFont (F (15.0f, false)); g.drawText ("Full effect. Click to add a point, or pick a shape", b.reduced (14, 8), juce::Justification::centredBottom); }
    if (const float ph = playhead(); ph >= 0)
    {
        const P a = pt ({ ph, edit.eval (ph) }); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRect (a.x, b.getY(), 1.2f, b.getHeight()); g.setColour (c1.withAlpha (0.35f)); g.fillEllipse (R (30, 30).withCentre (a)); g.setColour (juce::Colours::white); g.fillEllipse (R (9, 9).withCentre (a));
    }
    for (int i = 0; i < (int) edit.pts.size(); ++i)
    {
        const P a = pt (edit.pts[(size_t) i]); const bool hot = hover == Hit { Hit::point, i } || dragPoint == i; const float r = hot ? 9.0f : 7.0f;
        g.setColour (c1.withAlpha (hot ? 0.5f : 0.28f)); g.fillEllipse (R (r * 3.4f, r * 3.4f).withCentre (a)); g.setColour (c1.interpolatedWith (juce::Colours::white, 0.35f)); g.fillEllipse (R (r * 2, r * 2).withCentre (a)); g.setColour (juce::Colours::white); g.drawEllipse (R (r * 2, r * 2).withCentre (a), 2.0f);
        if (dragPoint == i) { g.setFont (F (15.0f)); g.drawText (juce::String (juce::roundToInt (edit.pts[(size_t) i].y * 100)) + "%", R (60, 18).withCentre ({ juce::jlimit (b.getX() + 30, b.getRight() - 30, a.x), a.y < b.getY() + 30 ? a.y + 24 : a.y - 22 }), centred); }
    }
    pill (g, sideRect (0), "SMOOTH", art::green, edit.smooth && ! edit.empty(), hover.kind == Hit::smooth); pill (g, sideRect (1), "RANDOM", art::pink, false, hover.kind == Hit::random); pill (g, sideRect (2), "RESET", art::violet, false, hover.kind == Hit::reset);
}

void FxPanel::paintKnobs (juce::Graphics& g)
{
    art::drawTitle (g, host.hostName (shown.presetKey), { 20, 14, 168, 40 }, col.a);
    const int md = modeOf (shown); juce::ignoreUnused (md);
    for (int i = 0; i < pillCount(); ++i) drawPill (g, modeRect (i), pillText (i), col.a, pillOn (i), hover == Hit { Hit::mode, i }, 14.5f);
    for (int s = 0; s < 6; ++s)
    {
        const int i = page * 6 + s; if (i >= (int) spec.knobs.size()) break; const auto& k = spec.knobs[(size_t) i]; auto it = shown.values.find (k.id); const float v = it != shown.values.end() ? it->second : k.def; const P c = knobAt (s); const bool hot = hover == Hit { Hit::knob, i } || down == Hit { Hit::knob, i } || down == Hit { Hit::value, i }, lock = meta::locked (shown, k.id);
        const auto cl = s % 2 == 0 ? col.a : col.b; g.setColour (art::text.withAlpha (0.95f)); g.setFont (F (15.5f)); g.drawText (k.label.toUpperCase(), R (106, 20).withCentre ({ c.x, 76 }), centred);
        if (lock || hover == Hit { Hit::knob, i })       // candado: el azar y las variaciones no tocan esta perilla
        { const float x = c.x + 50, y = 97; g.setColour (lock ? art::lime : art::text.withAlpha (0.35f)); juce::Path u; u.addCentredArc (x, y - 3, 3.6f, 4.6f, 0, -1.57f, 1.57f, true); g.strokePath (u, juce::PathStrokeType (1.6f)); if (lock) g.fillRoundedRectangle (R (11, 8.5f).withCentre ({ x, y + 2 }), 1.6f); else g.drawRoundedRectangle (R (11, 8.5f).withCentre ({ x, y + 2 }), 1.6f, 1.2f); }
        const float rr = 47, a0 = -2.05f, a1 = 2.05f, an = a0 + v * (a1 - a0); art::drawKnob (g, c, 41); juce::Path tr; tr.addCentredArc (c.x, c.y, rr, rr, 0, a0, a1, true); g.setColour (juce::Colour (0xff5a5068).withAlpha (0.7f)); g.strokePath (tr, juce::PathStrokeType (1.6f));
        if (v > 0.004f) { juce::Path p; p.addCentredArc (c.x, c.y, rr, rr, 0, a0, an, true); art::neonPath (g, p, cl.interpolatedWith (juce::Colours::white, hot ? 0.45f : 0.25f), cl, 3.4f, hot ? 1.1f : 0.75f); }
        auto at = [&] (float q) { return P (c.x + std::sin (an) * q, c.y - std::cos (an) * q); }; juce::Path m; m.startNewSubPath (at (15)); m.lineTo (at (27)); g.setColour (juce::Colours::white); g.strokePath (m, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setFont (F (16.5f, false)); g.setColour (hover == Hit { Hit::value, i } ? art::lime : art::text); g.drawText (k.text (v), R (110, 20).withCentre ({ c.x, 207 }), centred);
        if (! k.choices.isEmpty()) { g.setColour (cl); juce::Path q; for (float sg : { -1.0f, 1.0f }) { const float x = c.x + sg * 46; q.startNewSubPath (x - sg * 3, 202); q.lineTo (x + sg * 2, 207); q.lineTo (x - sg * 3, 212); } g.strokePath (q, juce::PathStrokeType (1.8f)); }
    }
    if (spec.knobs.size() > 6) pill (g, { 691, 165, 71, 31 }, juce::String (page + 1) + "/" + juce::String (((int) spec.knobs.size() + 5) / 6), col.a, false, hover.kind == Hit::page);
}

void FxPanel::paintSteps (juce::Graphics& g)
{
    art::drawTitle (g, host.hostName (shown.presetKey), { 20, 14, 168, 40 }, col.a);
    const int md = modeOf (shown); juce::ignoreUnused (md);
    for (int i = 0; i < pillCount(); ++i) drawPill (g, modeRect (i), pillText (i), col.a, pillOn (i), hover == Hit { Hit::mode, i }, 14.5f);
    const auto a = gridArea(); const int C = spec.gridCols, Rr = juce::jmax (1, spec.gridRows); const float cw = a.getWidth() / (float) C, ch = a.getHeight() / (float) Rr;
    // que columna suena ahora (mismo reloj que el motor: semicorcheas desde el compas 1)
    int play = -1; if (const float ph = playhead(); ph >= 0 && (fxId == "seq" || fxId == "stutter")) { const auto r = host.hostRange(); const double b16 = host.hostBar() / 16.0 * (fxId != "seq" ? 1.0 : md == 1 ? 2.0 : md == 2 ? 0.5 : 1.0); play = (int) std::fmod (std::floor ((r.getStart() + ph * r.getLength() - (double) host.processor().tempo().offset) / b16) + 64.0 * C, (double) C); }
    for (int c = 0; c < C; ++c)
    {
        const int val = c < (int) shown.grid.size() ? shown.grid[(size_t) c] : 0; const bool beat = (c / 4) % 2 == 0;
        for (int r = 0; r < Rr; ++r)
        {
            const R q = R (a.getX() + (float) c * cw, a.getY() + (float) r * ch, cw, ch).reduced (Rr > 1 ? 1.2f : 2.5f); const bool hot = hover == Hit { Hit::cell, c, r }; const auto cl = Rr > 1 ? col.a.interpolatedWith (col.b, (float) r / (float) Rr).withRotatedHue (col.a == col.b ? (float) r * 0.035f : 0.0f) : col.a;
            g.setColour (juce::Colour (beat ? 0xff17111f : 0xff0e0a14)); g.fillRoundedRectangle (q, 3); if (hot) { g.setColour (cl.withAlpha (0.35f)); g.drawRoundedRectangle (q, 3, 1.2f); }
            if (Rr > 1) { if ((val >> r) & 1) { g.setColour (cl.withAlpha (c == play ? 1.0f : 0.78f)); g.fillRoundedRectangle (q, 3); g.setColour (juce::Colours::white.withAlpha (c == play ? 0.55f : 0.16f)); g.fillRoundedRectangle (q.withHeight (q.getHeight() * 0.35f), 3); } continue; }
            if (spec.gridLevels) { const float h = juce::jmax (2.0f, q.getHeight() * (float) val * 0.01f); g.setColour (cl.withAlpha (0.8f)); g.fillRoundedRectangle (q.withTop (q.getBottom() - h), 3); if (hot) { g.setColour (art::text); g.setFont (F (13.0f)); g.drawText (juce::String (val), q.withHeight (18), centred); } continue; }
            if (val > 0) { g.setColour (cl.withAlpha (c == play ? 1.0f : 0.72f)); g.fillRoundedRectangle (q, 4); static const char* tx[] = { "", "", "REV", "x2", "+12" }; g.setColour (juce::Colours::black.withAlpha (0.85f)); g.setFont (F (14.0f)); if (val < 5) g.drawText (tx[val], q, centred); }
        }
    }
    if (Rr > 1) { g.setFont (F (13.5f)); for (int r = 0; r < Rr; ++r) { g.setColour (art::text.withAlpha (hover.kind == Hit::cell && hover.j == r ? 1.0f : 0.75f)); g.drawText (spec.rowNames[r], R (14, a.getY() + (float) r * ch, 90, ch), juce::Justification::centredRight); } }
    g.setFont (F (13.5f, false)); g.setColour (art::dim); for (int c = 0; c < C; c += 4) g.drawText (juce::String (C > 16 ? c / 16 + 1 : 1) + "." + juce::String ((c / 4) % 4 + 1), R (a.getX() + (float) c * cw, a.getBottom() + 3, 40, 16), left);
    if (fxId == "stutter") g.drawText ("Click a step: normal, REV, x2, +12, off", R (262, a.getBottom() + 18, 414, 16), juce::Justification::centredRight);
    pill (g, sideRect (1), "RANDOM", art::pink, false, hover.kind == Hit::random); pill (g, sideRect (2), "RESET", art::violet, false, hover.kind == Hit::reset);
}

void FxPanel::paintRecorder (juce::Graphics& g)
{
    auto& rec = host.processor().recorder; const bool on = rec.isRecording(); art::drawTitle (g, "INSTANT REC", { 20, 14, 300, 40 }, art::red);
    const P c (82, 118); const float pulse = on ? 0.5f + 0.5f * (float) std::sin (t * 6.0) : 0.0f;
    g.setColour (art::red.withAlpha (0.10f + 0.5f * level + 0.1f * pulse)); g.fillEllipse (R (96 + 34 * level, 96 + 34 * level).withCentre (c)); juce::Path ring; ring.addEllipse (R (76, 76).withCentre (c)); art::neonPath (g, ring, art::red.brighter (0.5f), art::red, 2.6f, hover.kind == Hit::rec || on ? 1.2f : 0.7f);
    g.setColour (on ? art::red.brighter (0.3f) : art::red); if (on) g.fillRoundedRectangle (R (28, 28).withCentre (c), 5); else g.fillEllipse (R (40, 40).withCentre (c));
    g.setFont (F (17.0f)); g.setColour (art::text); g.drawText (on ? juce::String::formatted ("%d:%04.1f", (int) rec.seconds() / 60, std::fmod (rec.seconds(), 60.0)) : juce::String ("REC"), R (32, 167, 100, 22), centred);
    pill (g, { 28, 194, 108, 29 }, rec.monitor.load() ? "MONITOR ON" : "MONITOR OFF", art::green, rec.monitor.load(), hover.kind == Hit::monitor);
    const R w (152, 64, 304, 150); g.setColour (juce::Colour (0xff050308).withAlpha (0.75f)); g.fillRoundedRectangle (w, 8); g.setColour (art::red.withAlpha (0.4f)); g.drawRoundedRectangle (w, 8, 1);
    auto& takes = rec.getTakes(); const Recorder::Take* show = nullptr; for (auto& k : takes) if (k.active) show = &k;
    const int N = 110; const float step = (w.getWidth() - 16) / (float) N; g.setColour (on ? art::red.brighter (0.2f) : art::pink);
    if (on || show != nullptr) for (int i = 0; i < N; ++i)
    {
        const double a = (double) i / N, b = (i + 1.0) / N; float p = 0; if (on) p = rec.livePeak (a, b); else { const int n = show->audio->getNumSamples(), s = (int) (a * n), e = (int) (b * n); for (int q = s; q < e; q += juce::jmax (1, (e - s) / 60)) p = juce::jmax (p, std::abs (show->audio->getSample (0, q))); }
        const float h = juce::jmax (1.5f, std::sqrt (p) * (w.getHeight() - 30)); g.fillRoundedRectangle (R (step * 0.62f, h).withCentre ({ w.getX() + 8 + ((float) i + 0.5f) * step, w.getCentreY() }), 1);
    }
    g.setFont (F (14.5f, false)); g.setColour (art::text.withAlpha (0.7f)); const double bar = host.hostBar(), off = (double) host.processor().tempo().offset;
    auto barOf = [&] (juce::int64 s) { return "bar " + juce::String ((int) std::floor (((double) s - off) / juce::jmax (1.0, bar) + 1e-6) + 1); };
    if (on) g.drawText (rec.recordPos() >= 0 ? "Recording with FL, from " + barOf (rec.recordPos()) : juce::String ("Recording. It lands at ") + barOf (recordAt()), w.reduced (8, 4), juce::Justification::centredBottom);
    else if (show == nullptr) { g.drawFittedText ("Arm the mic on this mixer track in FL, then press REC. The take goes to " + barOf (recordAt()) + ", ready for effects.", w.reduced (24, 30).toNearestInt(), centred, 4, 1.0f); }
    else g.drawText (show->name + "  on " + barOf (show->pos), w.reduced (8, 4), juce::Justification::centredBottom);
    const int n = (int) takes.size(); takeScroll = juce::jlimit (0, juce::jmax (0, n - 4), takeScroll);
    for (int i = 0; i < 4 && i + takeScroll < n; ++i)
    {
        const auto& k = takes[(size_t) (n - 1 - i - takeScroll)]; const auto r = takeRect (i); const bool over = hover.i == k.id && hover.kind >= Hit::take; g.setColour (juce::Colour (k.active ? 0xff241018 : 0xff0c0911)); g.fillRoundedRectangle (r, 7); g.setColour ((k.active ? art::red : art::lineC).withAlpha (over ? 1.0f : 0.7f)); g.drawRoundedRectangle (r, 7, 1.1f);
        g.setColour (art::dim); for (int a = 0; a < 6; ++a) g.fillEllipse (r.getX() + 8 + (float) (a % 2) * 5, r.getY() + 8 + (float) (a / 2) * 5, 2.6f, 2.6f);
        g.setColour (k.active ? art::red.brighter (0.4f) : art::dim); if (k.active) g.fillEllipse (r.getX() + 27, r.getY() + 9, 10, 10); else g.drawEllipse (r.getX() + 27, r.getY() + 9, 10, 10, 1.3f);
        g.setColour (art::text.withAlpha (k.active ? 1.0f : 0.7f)); g.setFont (F (15.0f)); g.drawText (k.name, r.withTrimmedLeft (44).withWidth (96), left); g.setColour (art::dim); g.setFont (F (13.5f, false)); g.drawText (juce::String (k.audio->getNumSamples() / k.sr, 1) + " s", r.withTrimmedLeft (142).withWidth (50), left);
        g.setColour (art::cyan.withAlpha (over ? 1.0f : 0.6f)); g.setFont (F (16.0f)); g.drawText ("-", r.withTrimmedLeft (196).withWidth (20), centred); g.drawText ("+", r.withTrimmedLeft (218).withWidth (20), centred);
        juce::Path pl; const float px = r.getX() + 248, py = r.getCentreY(); pl.addTriangle (px, py - 6, px, py + 6, px + 10, py); g.setColour (art::green); g.fillPath (pl);
        g.setColour (confirmDel == k.id ? art::red : art::text.withAlpha (0.8f)); if (confirmDel == k.id) { g.setFont (F (12.5f)); g.drawText ("SURE?", r.withTrimmedLeft (256).expanded (4, 0), centred); } else { const float x = r.getX() + 281; g.drawLine (x - 5, py - 5, x + 5, py + 5, 1.7f); g.drawLine (x - 5, py + 5, x + 5, py - 5, 1.7f); }
    }
    if (n == 0) { g.setColour (art::faint); g.setFont (F (15.0f, false)); g.drawFittedText ("Your takes show up here. Each new one replaces the last in the song, and you can go back to any of them.", takeRect (0).withHeight (90).toNearestInt(), juce::Justification::centredLeft, 3, 1.0f); }
    if (rec.canUndoRemove()) pill (g, { 468, 194, 150, 26 }, "RECOVER TAKE", art::cyan, false, hover.kind == Hit::recUndo);
}

juce::int64 FxPanel::recordAt() const { const auto b = host.hostBars(); return b.getLength() > 0 ? (juce::int64) b.getStart() : host.hostCursor(); }
void FxPanel::toggleRecord()
{
    auto& rec = host.processor().recorder; if (rec.isRecording()) { const int id = rec.stop(); host.hostSay (id != 0 ? "TAKE READY" : "NO SOUND CAME IN"); } else { host.processor().timeline.stopAudition(); if (rec.start (recordAt())) host.hostSay ("RECORDING"); }
    repaint();
}

void FxPanel::paintCell (const juce::MouseEvent& e, bool first)
{
    const auto a = gridArea(); const int c = juce::jlimit (0, spec.gridCols - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * (float) spec.gridCols)), r = first ? juce::jlimit (0, juce::jmax (0, spec.gridRows - 1), (int) ((e.position.y - a.getY()) / a.getHeight() * (float) spec.gridRows)) : cellRow;
    auto g = shown.grid; g.resize ((size_t) spec.gridCols, 0); const auto old = g; if (first) lastCol = c;
    if (first) { cellRow = r; cellValue = spec.gridRows > 1 ? ((g[(size_t) c] >> r) & 1 ? 0 : 1) : fxId == "stutter" ? (g[(size_t) c] + 1) % 5 : g[(size_t) c] > 0 ? 0 : 1; }
    for (int q = juce::jmin (c, lastCol); q <= juce::jmax (c, lastCol); ++q)            // aunque el raton salte casillas, no queda ninguna sin pintar
    {
        auto& v = g[(size_t) q];
        if (spec.gridRows > 1) v = cellValue ? v | (1 << r) : v & ~(1 << r);
        else if (spec.gridLevels) v = juce::jlimit (0, 100, juce::roundToInt ((a.getBottom() - e.position.y) / a.getHeight() * 20.0f) * 5);
        else v = cellValue;
    }
    lastCol = c;
    if (g != old) { shown.grid = g; host.hostChange ([&g] (FxLayer& l) { l.grid = g; }); refresh(); }
}

void FxPanel::dragTake (int id) { exporter::Options o; o.what = exporter::What::take; o.take = id; exportAndDrag (host, { o }, this); }

void FxPanel::mouseDown (const juce::MouseEvent& e)
{
    endEdit (true); down = hitAt (e.position); dragging = false;
    if (e.mods.isPopupMenu() && (down.kind == Hit::knob || down.kind == Hit::value))
    {
        const auto id = spec.knobs[(size_t) down.i].id; const bool on = ! meta::locked (shown, id); down = {};
        host.hostBegin(); host.hostChange ([&] (FxLayer& l) { meta::setLocked (l, id, on); }); host.hostSay (on ? "KNOB LOCKED" : "KNOB UNLOCKED"); refresh(); return;
    }
    auto& rec = host.processor().recorder; const auto r = host.hostRange(); const double beats = r.getLength() / juce::jmax (1.0, host.hostBar()) * 4.0;
    switch (down.kind)
    {
        case Hit::tab: if (down.i < 2 || spec.gridCols > 0) setView ((View) down.i); break;
        case Hit::shape: host.hostBegin(); if (down.i == Curve::numShapes) { if (edit.empty()) edit = Curve::make (Curve::flat, beats); edit.shape = -1; } else edit = down.i == Curve::flat ? Curve() : Curve::make (down.i, beats); dirty = true; push (true); break;
        case Hit::smooth: if (edit.empty()) break; host.hostBegin(); edit.smooth = ! edit.smooth; dirty = true; push (true); break;
        case Hit::random: host.hostBegin(); if (view == View::steps) { host.hostChange ([this] (FxLayer& l) { fx::randomGrid (l, rnd); }); refresh(); } else { edit.randomise (rnd, beats); dirty = true; push (true); } break;
        case Hit::reset: host.hostBegin(); if (view == View::steps) { host.hostChange ([this] (FxLayer& l) { int p = 0; for (auto& k : spec.knobs) if (k.id == "pattern" && l.values.count ("pattern")) p = k.index (l.values["pattern"]); fx::loadPattern (l, p); if (l.grid.empty()) l.grid.assign ((size_t) spec.gridCols, 1); }); refresh(); } else { edit = {}; dirty = true; push (true); } break;
        case Hit::point:
            host.hostBegin(); if (e.mods.isPopupMenu()) { edit.pts.erase (edit.pts.begin() + down.i); if (edit.pts.size() < 2) edit = {}; edit.shape = -1; dirty = true; push (true); hover = {}; } else dragPoint = down.i; break;
        case Hit::plot:
        {
            if (e.mods.isPopupMenu()) break; host.hostBegin(); if (edit.empty()) { edit = Curve::make (Curve::flat, beats); edit.smooth = true; } const auto b = plot(); double s = r.getStart() + juce::jlimit (0.0f, 1.0f, (e.position.x - b.getX()) / b.getWidth()) * r.getLength(); if (! e.mods.isAltDown()) s = host.hostSnap (s);
            Curve::Point p { (float) juce::jlimit (0.0, 1.0, (s - r.getStart()) / juce::jmax (1.0, r.getLength())), juce::jlimit (0.0f, 1.0f, (b.getBottom() - e.position.y) / b.getHeight()) };
            size_t at = 0; while (at < edit.pts.size() && edit.pts[at].x <= p.x) ++at; edit.pts.insert (edit.pts.begin() + (long) at, p); edit.shape = -1; dragPoint = (int) at; dirty = true; break;
        }
        case Hit::mode: host.hostBegin(); host.hostChange ([this] (FxLayer& l) { l.values["size"] = (float) pillMode (down.i); const auto sp = fx::spec (l); for (auto& k : sp.knobs) if (l.values.count (k.id) == 0) l.values[k.id] = k.def; if (sp.gridCols > 0 && l.grid.empty()) { fx::loadPattern (l, 0); if (l.grid.empty()) l.grid.assign ((size_t) sp.gridCols, 1); } }); refresh(); break;
        case Hit::knob: case Hit::value: { const auto& k = spec.knobs[(size_t) down.i]; auto it = shown.values.find (k.id); knobStart = knobLive = it != shown.values.end() ? it->second : k.def; if (down.kind == Hit::knob) host.hostBegin(); break; }
        case Hit::page: page = (page + 1) % (((int) spec.knobs.size() + 5) / 6); break;
        case Hit::cell: host.hostBegin(); paintCell (e, true); break;
        case Hit::rec: toggleRecord(); break;
        case Hit::monitor: rec.monitor.store (! rec.monitor.load()); break;
        case Hit::take: for (auto& k : rec.getTakes()) if (k.id == down.i) { rec.setActive (down.i, ! k.active); break; } break;
        case Hit::takeNudge: if (auto* k = rec.find (down.i)) { const auto ms = (e.mods.isShiftDown() ? 1.0 : 10.0) * down.j; rec.moveTake (down.i, k->pos + (juce::int64) std::llround (ms * 0.001 * k->sr)); host.hostSay (juce::String (down.j < 0 ? "EARLIER " : "LATER ") + (e.mods.isShiftDown() ? "1 MS" : "10 MS")); } break;
        case Hit::takePlay: if (auto* k = rec.find (down.i)) { auto& tl = host.processor().timeline; if (tl.isAuditioning()) tl.stopAudition(); else { const int id = down.i; const auto a = k->pos, b = k->end(); if (! k->active) rec.setActive (id, true); tl.playRange (a, b, false); } } break;
        case Hit::takeDel: if (confirmDel == down.i) { rec.removeTake (down.i); confirmDel = 0; } else { confirmDel = down.i; confirmT = t + 2.5; } break;
        case Hit::recUndo: rec.undoRemove(); break;
        default: break;
    }
    repaint();
}

void FxPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragPoint >= 0 && dragPoint < (int) edit.pts.size())
    {
        const auto b = plot(); const auto r = host.hostRange(); const int n = (int) edit.pts.size(); double s = r.getStart() + juce::jlimit (0.0f, 1.0f, (e.position.x - b.getX()) / b.getWidth()) * r.getLength(); if (! e.mods.isAltDown()) s = host.hostSnap (s);
        auto& p = edit.pts[(size_t) dragPoint]; float x = (float) juce::jlimit (0.0, 1.0, (s - r.getStart()) / juce::jmax (1.0, r.getLength())); if (dragPoint > 0) x = juce::jmax (x, edit.pts[(size_t) dragPoint - 1].x); if (dragPoint < n - 1) x = juce::jmin (x, edit.pts[(size_t) dragPoint + 1].x);
        p = { x, juce::jlimit (0.0f, 1.0f, (b.getBottom() - e.position.y) / b.getHeight()) }; edit.shape = -1; dirty = true; push (false); repaint(); return;
    }
    if (down.kind == Hit::value && ! dragging) { if (e.getDistanceFromDragStart() < 3) return; dragging = true; host.hostBegin(); }
    if (down.kind == Hit::knob || down.kind == Hit::value)
    {
        const auto& k = spec.knobs[(size_t) down.i]; float v = juce::jlimit (0.0f, 1.0f, knobStart + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1100.0f : 190.0f)); if (! k.choices.isEmpty()) v = fx::KnobSpec::forIndex (k.index (v), k.choices.size());
        if (std::abs (v - knobLive) < 1.0e-5f) return; knobLive = v; setKnob (down.i, v); return;
    }
    if (down.kind == Hit::cell) { paintCell (e, false); return; }
    if (down.kind == Hit::takeDrag && ! dragging && e.getDistanceFromDragStart() > 5) { dragging = true; dragTake (down.i); }
}

void FxPanel::mouseUp (const juce::MouseEvent&) { if (dirty) push (true); const int type = down.kind == Hit::value && ! dragging ? down.i : -1; dragPoint = -1; down = {}; refresh(); if (type >= 0) beginEdit (type); }
void FxPanel::setKnob (int i, float v)
{
    const auto k = spec.knobs[(size_t) i]; const bool pat = k.id == "pattern" && fxId == "seq"; host.hostChange ([&] (FxLayer& l) { l.values[k.id] = v; if (pat) fx::loadPattern (l, k.index (v)); }); refresh();
}
void FxPanel::beginEdit (int i)
{
    if (i >= (int) spec.knobs.size()) return; const auto& k = spec.knobs[(size_t) i]; auto it = shown.values.find (k.id); editing = i;
    openBox (box, R (100, 24).withCentre (knobAt (i - page * 6).translated (0, 65)), k.text (it != shown.values.end() ? it->second : k.def)); repaint();
}
void FxPanel::endEdit (bool apply)
{
    if (! box.isVisible()) return; const int i = editing; editing = -1; const auto s = box.getText(); box.setVisible (false); repaint();
    if (! apply || ! juce::isPositiveAndBelow (i, (int) spec.knobs.size())) return;
    const auto k = spec.knobs[(size_t) i]; auto it = shown.values.find (k.id); const float old = it != shown.values.end() ? it->second : k.def; float v = old;
    if (s.trim() == k.text (old).trim()) return;                          // sin cambios: el valor guardado puede ser mas fino que el texto
    if (! fx::parseKnob (k, s, v)) { host.hostSay ("TYPE A NUMBER LIKE " + k.text (old)); return; }
    if (std::abs (v - old) > 1.0e-6f) { host.hostBegin(); setKnob (i, v); }
}
void FxPanel::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.position); if (h == hover) return; hover = h;
    setMouseCursor (h.kind == Hit::none ? juce::MouseCursor::NormalCursor : h.kind == Hit::plot ? juce::MouseCursor::CrosshairCursor : h.kind == Hit::takeDrag ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor); repaint();
}
void FxPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.position);
    if (h.kind == Hit::point) { edit.pts.erase (edit.pts.begin() + h.i); if (edit.pts.size() < 2) edit = {}; edit.shape = -1; dragPoint = -1; dirty = true; push (true); hover = {}; repaint(); }
    if (h.kind == Hit::knob) { const auto& k = spec.knobs[(size_t) h.i]; const auto id = k.id; const float d = k.def; host.hostBegin(); host.hostChange ([&] (FxLayer& l) { l.values[id] = d; }); refresh(); }
}
void FxPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto h = hitAt (e.position); if (view == View::recorder) { takeScroll += w.deltaY > 0 ? -1 : 1; repaint(); return; }
    if (h.kind != Hit::knob || std::abs (w.deltaY) < 1.0e-4f) return;
    const auto& k = spec.knobs[(size_t) h.i]; auto it = shown.values.find (k.id); float v = it != shown.values.end() ? it->second : k.def;
    if (! k.choices.isEmpty()) { if (sincePush < 0.09) return; sincePush = 0; v = fx::KnobSpec::forIndex (juce::jlimit (0, k.choices.size() - 1, k.index (v) + (w.deltaY > 0 ? 1 : -1)), k.choices.size()); } else v = juce::jlimit (0.0f, 1.0f, v + w.deltaY * 0.12f);
    setKnob (h.i, v);
}
juce::String FxPanel::getTooltip()
{
    switch (hover.kind)
    {
        case Hit::tab: return hover.i == 0 ? "La curva: cuanto efecto hay en cada momento" : hover.i == 1 ? "Todas las perillas y modos de este efecto" : spec.gridCols > 0 ? "El patron de pasos de este efecto" : "Este efecto no usa pasos en este modo";
        case Hit::shape: return juce::String (hover.i == Curve::numShapes ? "CUSTOM: dibuja la tuya" : Curve::shapeName (hover.i));
        case Hit::point: return "Arrastra para mover. Doble clic o clic derecho: borrar. Alt: sin iman";
        case Hit::plot: return "Clic para poner un punto";
        case Hit::smooth: return "Curva suave, o lineas rectas con esquinas";
        case Hit::random: return view == View::steps ? "Patron al azar" : "Curva al azar, en tiempo";
        case Hit::reset: return view == View::steps ? "Vuelve al patron de fabrica" : "Vuelve a efecto completo";
        case Hit::knob: return "Arrastra para cambiar. Shift: fino. Doble clic: valor de fabrica. Clic derecho: candado (el azar no la toca)";
        case Hit::value: return "Clic: escribe el valor exacto";
        case Hit::mode: if (spec.placed && hover.i < 2) return hover.i == 0 ? "BEFORE: la cola crece antes de la palabra y entra en ella" : "AFTER: la cola crece despues de la parte y se corta en tiempo"; return {};
        case Hit::rec: return "Graba lo que entra a esta pista. Si FL esta sonando, la toma queda donde la cantaste";
        case Hit::monitor: return "ON: te oyes mientras grabas. OFF: INSANE calla tu voz en directo mientras grabas (evita el doble si ya te oyes por tu interfaz)";
        case Hit::take: return "Enciende o apaga esta toma en la cancion";
        case Hit::takeNudge: return "Mueve la toma 10 ms (Shift: 1 ms)"; case Hit::takePlay: return "Escuchar"; case Hit::takeDel: return "Borrar (se puede recuperar)"; case Hit::takeDrag: return "Arrastra la toma a FL";
        default: return {};
    }
}

//==============================================================================
//  SMART BPM
//==============================================================================
SmartBpm::SmartBpm (PanelHost& h) : host (h)
{
    box.setJustification (centred); box.setInputRestrictions (7, "0123456789.,"); box.setFont (F (34)); box.addListener (this); box.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0a0810)); box.setColour (juce::TextEditor::textColourId, art::lime); box.setColour (juce::TextEditor::outlineColourId, art::green); addChildComponent (box);
}
R SmartBpm::rect (Hit h) const
{
    switch (h)
    {
        case sync: return { 183, 18, 76, 28 }; case number: return { 14, 50, 244, 44 }; case status: return { 8, 96, 256, 18 };
        case half: return { 14, 117, 37, 21 }; case one: return { 59, 117, 36, 21 }; case twice: return { 102, 117, 36, 21 }; case offset: return { 145, 117, 69, 21 }; case align: return { 222, 117, 36, 21 };
        case detect: return { 13, 150, 118, 67 }; case tap: return { 145, 150, 115, 67 }; default: return {};
    }
}
SmartBpm::Hit SmartBpm::hitAt (P p) const { for (auto h : { sync, number, status, half, one, twice, offset, align, detect, tap }) if (rect (h).contains (p)) return h; return none; }

juce::String SmartBpm::statusText (juce::Colour& c) const
{
    auto& p = host.processor(); const double hb = p.hostBpm.load(); const auto& d = p.detection(); c = art::green; auto two = [] (double v) { return juce::String (v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
    if (d.running) return "Listening to your voice...";
    if (d.done && d.e.bpm <= 0) { c = art::pink; return "Not enough rhythm yet: use TAP"; }
    if (d.done && std::abs (d.e.bpm - p.effectiveBpm()) > 0.02 && ! (hb > 0 && ! p.ignoresHost() && std::abs (d.e.bpm - hb) < 0.3))
    { const int pc = juce::roundToInt (d.e.confidence * 100); if (! d.e.steady) { c = juce::Colour (0xffffb52e); return "It moves " + juce::String (d.e.low, 1) + " to " + juce::String (d.e.high, 1) + ". Use " + two (d.e.bpm) + "?"; } c = d.e.confidence > 0.55f ? art::cyan : juce::Colour (0xffffb52e); return (d.e.confidence > 0.55f ? "Found " : d.e.confidence > 0.3f ? "Maybe " : "Guess: ") + two (d.e.bpm) + " (" + juce::String (pc) + "%). Click to use"; }
    if (p.ignoresHost()) { c = juce::Colour (0xffffb52e); return "FL is at " + two (hb) + ". Click to follow it"; }
    if (p.hostTempoMoves.load()) { c = juce::Colour (0xffffb52e); return "FL tempo is changing: using the last one"; }
    if (d.done && d.e.bpm > 0) return d.e.confidence > 0.55f ? "High Confidence" : d.e.confidence > 0.3f ? "Medium Confidence" : "Low Confidence: check it with TAP";
    if (hb > 0) return "Following FL Studio"; c = art::dim; return p.manualBpm > 0 ? "Your tempo" : "Press play in FL, or TAP";
}

void SmartBpm::tick (float dt)
{
    t += dt; auto& p = host.processor(); auto& tl = p.timeline; const auto pos = tl.uiPlaying.load() ? tl.uiPlayPos.load() : tl.getAuditionPos(); const auto tm = p.tempo(); const double sr = tl.getSampleRate(); int beat = -1;
    if (pos >= 0 && sr > 0) beat = (int) std::floor ((double) (pos - tm.offset) / (60.0 / tm.bpm * sr));
    if (beat != lastBeat) { lastBeat = beat; beatGlow = beat >= 0 ? 1.0f : 0.0f; repaint(); } else if (beatGlow > 0.02f) { beatGlow *= std::exp (-dt * 7.0f); repaint(); }
    if (tapGlow > 0.02f) { tapGlow *= std::exp (-dt * 8.0f); repaint(); }
    juce::Colour c; const auto s = statusText (c) + juce::String (p.effectiveBpm(), 3) + juce::String (p.beatOffsetMs.load(), 1) + juce::String ((int) p.bpmManual.load()); if (s != lastText || p.detection().running) { lastText = s; repaint(); }
}

void SmartBpm::paint (juce::Graphics& g)
{
    auto& p = host.processor(); const double bpm = p.effectiveBpm(); const bool hostOn = p.hostBpm.load() > 0, follow = ! p.bpmManual.load() && hostOn, off = p.ignoresHost();
    { juce::Path w; static const float h[] = { 5, 12, 20, 30, 17, 24, 10, 6 }; for (int i = 0; i < 8; ++i) { const float k = h[i] * (1 + 0.25f * beatGlow) * 0.5f; w.startNewSubPath (16.0f + (float) i * 4.2f, 32 - k); w.lineTo (16.0f + (float) i * 4.2f, 32 + k); } art::neonPath (g, w, art::lime, art::green, 2.3f, 0.5f + beatGlow * 0.6f); }
    g.setFont (F (19.0f)); art::neonText (g, "SMART BPM", R (58, 17, 122, 30), juce::Colour (0xffa8d8a0), left, 0.15f);
    drawPill (g, rect (sync), follow ? "SYNC ON" : hostOn ? "MANUAL" : "NO HOST", follow ? art::green : off ? juce::Colour (0xffffb52e) : art::pink, follow || off, hover == sync, 14.5f);
    juce::String n (bpm, 2); if (n.endsWith ("0")) n = n.dropLastCharacters (1); if (n.endsWith ("0")) n = n.dropLastCharacters (2);
    const auto big = F (41, true, 0.0f); const float nw = (float) juce::GlyphArrangement::getStringWidthInt (big, n), x = 133 - (nw + 46) * 0.5f;
    if (! box.isVisible()) { g.setFont (big); art::neonText (g, n, { x, 50, nw + 6, 44 }, off ? juce::Colour (0xffffc860) : art::lime, left, hover == number ? 0.8f : 0.5f); g.setFont (F (22)); art::neonText (g, "BPM", R (x + nw + 9, 57, 50, 34), art::lime, left, 0.2f); }
    const int num = juce::jlimit (1, 12, p.sigNum.load()); for (int i = 0; i < num && lastBeat >= 0; ++i) { const bool on = ((lastBeat % num) + num) % num == i; g.setColour ((i == 0 ? art::pink : art::green).withAlpha (on ? 0.35f + 0.65f * beatGlow : 0.18f)); g.fillRoundedRectangle (R (16, 3.5f).withCentre ({ 133 + ((float) i - (float) (num - 1) * 0.5f) * 21, 224 }), 1.7f); }
    juce::Colour sc; const auto st = statusText (sc); g.setFont (F (15.5f, false, 0.01f)); g.setColour (hover == status ? sc.brighter (0.5f) : sc); g.drawFittedText (st, rect (status).toNearestInt(), centred, 1, 0.8f);
    const double m = p.tempoMult.load(); drawPill (g, rect (half), "1/2", art::cyan, m == 0.5, hover == half, 14); drawPill (g, rect (one), "1x", art::cyan, m == 1.0, hover == one, 14); drawPill (g, rect (twice), "2x", art::cyan, m == 2.0, hover == twice, 14);
    const double o = p.beatOffsetMs.load(); drawPill (g, rect (offset), (o > 0.05 ? "+" : "") + juce::String (o, 1) + " ms", art::violet, std::abs (o) > 0.05, hover == offset, 14); drawPill (g, rect (align), "FIT", art::violet, false, hover == align, 13);
    for (auto h : { detect, tap })
    {
        const auto r = rect (h); const auto c = h == detect ? art::green : art::magenta; const float gl = h == tap ? tapGlow : p.detection().running ? 0.5f + 0.5f * (float) std::sin (t * 7) : 0; g.setColour (c.withAlpha (0.10f + 0.3f * gl + (hover == h ? 0.08f : 0))); g.fillRoundedRectangle (r, 13); art::neonRect (g, r.reduced (1), 13, c.brighter (0.2f), c, 1.8f, 0.55f + gl * 0.6f);
        juce::Path i; const float ix = r.getX() + 31, iy = r.getCentreY();
        if (h == detect) { i.startNewSubPath (ix - 17, iy); for (auto q : { P (-9, 0), P (-6, -9), P (-1, 13), P (4, -15), P (8, 6), P (11, 0), P (17, 0) }) i.lineTo (ix + q.x, iy + q.y); }
        else { for (float q : { 9.0f, 15.0f }) i.addCentredArc (ix, iy - 8, q, q, 0, -1.1f, 1.1f, true); i.startNewSubPath (ix, iy - 9); i.lineTo (ix, iy + 15); i.startNewSubPath (ix - 9, iy + 6); i.quadraticTo (ix - 4, iy + 16, ix, iy + 15); i.quadraticTo (ix + 12, iy + 17, ix + 10, iy + 3); i.lineTo (ix, iy + 1); }
        art::neonPath (g, i, c.brighter (0.5f), c, 2.1f, 0.5f); g.setFont (F (16.5f, true, 0.01f)); g.setColour (art::text); g.drawFittedText (h == detect ? "AUTO\nDETECT" : "TAP\nTEMPO", r.withTrimmedLeft (54).toNearestInt(), centred, 2, 1.0f);
    }
}

void SmartBpm::autoDetect()
{
    const auto b = host.hostBars(); auto& p = host.processor(); const double sr = p.timeline.getSampleRate();
    if (b.getLength() > 4 * sr) p.detectTempo ((juce::int64) b.getStart(), (juce::int64) b.getEnd()); else p.detectTempo(); repaint();
}

void SmartBpm::mouseDown (const juce::MouseEvent& e)
{
    down = hitAt (e.position); auto& p = host.processor();
    if (down == sync) { if (p.hostBpm.load() <= 0) host.hostSay ("PRESS PLAY IN FL FIRST"); else if (p.bpmManual.load()) { p.tempoMult.store (1.0); p.followHost(); host.hostSay ("FOLLOWING FL"); } else p.setManualTempo (p.manualBpm > 0 && ! p.detection().done ? p.manualBpm : p.baseBpm()); }
    if (down == number) start = p.baseBpm(); if (down == offset) start = p.beatOffsetMs.load();
    if (down == half) p.tempoMult.store (p.tempoMult.load() == 0.5 ? 1.0 : 0.5); if (down == one) p.tempoMult.store (1.0); if (down == twice) p.tempoMult.store (p.tempoMult.load() == 2.0 ? 1.0 : 2.0);
    if (down == align) { p.alignToTransients(); host.hostSay ("BEAT FITTED TO YOUR VOICE"); }
    if (down == detect) autoDetect();
    if (down == tap) { tapGlow = 1; if (const double b = p.tapper.add (juce::Time::getMillisecondCounterHiRes()); b > 0) { p.tempoMult.store (1.0); if (p.hostBpm.load() > 0 && std::abs (b - p.hostBpm.load()) < 1.0) p.followHost(); else p.setManualTempo (std::round (b * 10) / 10); } }
    if (down == status) { const auto& d = p.detection(); if (d.done && d.e.bpm > 0 && std::abs (d.e.bpm - p.effectiveBpm()) > 0.02 && ! (p.hostBpm.load() > 0 && ! p.ignoresHost() && std::abs (d.e.bpm - p.hostBpm.load()) < 0.3)) { p.useDetected(); host.hostSay ("TEMPO " + juce::String (p.effectiveBpm(), 2)); } else if (p.ignoresHost()) { p.tempoMult.store (1.0); p.followHost(); host.hostSay ("FOLLOWING FL"); } }
    repaint();
}
void SmartBpm::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 3) return; auto& p = host.processor(); const double d = (double) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    if (down == number) p.setManualTempo (start + d * (e.mods.isShiftDown() ? 0.01 : 0.1)); if (down == offset) { const double b = 60000.0 / p.effectiveBpm() * p.sigNum.load(); p.beatOffsetMs.store (juce::jlimit (-b, b, std::round ((start + d * (e.mods.isShiftDown() ? 0.1 : 1.0)) * 10) / 10)); } repaint();
}
void SmartBpm::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.position); auto& p = host.processor(); if (h == offset) { p.beatOffsetMs.store (0); repaint(); }
    if (h == number) { box.setBounds (rect (number).reduced (44, 2).toNearestInt()); box.setText (juce::String (p.baseBpm(), 2), false); box.setVisible (true); box.grabKeyboardFocus(); box.selectAll(); repaint(); }
}
void SmartBpm::endEdit (bool apply) { if (! box.isVisible()) return; box.setVisible (false); const double v = box.getText().replaceCharacter (',', '.').getDoubleValue(); if (apply && v >= 30 && v <= 300 && std::abs (v - host.processor().baseBpm()) > 0.004) host.processor().setManualTempo (v); repaint(); }
void SmartBpm::mouseMove (const juce::MouseEvent& e) { const auto h = hitAt (e.position); if (h != hover) { hover = h; setMouseCursor (h == none ? juce::MouseCursor::NormalCursor : h == number || h == offset ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor); repaint(); } }
void SmartBpm::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { auto& p = host.processor(); const auto h = hitAt (e.position); const double s = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0; if (h == number) p.setManualTempo (p.baseBpm() + s * (e.mods.isShiftDown() ? 0.01 : 0.1)); if (h == offset) p.beatOffsetMs.store (p.beatOffsetMs.load() + s); repaint(); }
juce::String SmartBpm::getTooltip()
{
    switch (hover)
    {
        case sync: return "SYNC ON: INSANE usa el tempo de FL. MANUAL: usa el tuyo"; case number: return "Arrastra para afinar (Shift: 0.01). Doble clic: escribelo";
        case status: return "El tempo supone que es fijo. Si tu grabacion sube y baja, elige unos compases y vuelve a detectar en esa parte";
        case half: case one: case twice: return "Lee el tempo a la mitad, normal o al doble"; case offset: return "Donde cae el tiempo 1. Arrastra (Shift: fino). Doble clic: cero"; case align: return "FIT: pone los tiempos sobre los ataques de tu voz";
        case detect: return "Busca el tempo en la voz que ya escucho INSANE (o solo en los compases elegidos)"; case tap: return "Toca al ritmo, 3 veces o mas"; default: return {};
    }
}

//==============================================================================
//  FX CHAIN
//==============================================================================
FxChain::FxChain (PanelHost& h) : host (h) { styleBox (box, 14.0f); box.addListener (this); addChildComponent (box); }
const std::vector<FxLayer>* FxChain::layers() const { auto* r = host.processor().timeline.findRegion (host.hostZone()); return r != nullptr ? &r->layers : nullptr; }
R FxChain::rowRect (int i) const { return { 9, top + (float) i * rowH - scroll, 172, rowH }; }
R FxChain::laneRect (int i) const { const auto r = rowRect (i); return { r.getX() + 50, r.getY() + 18, 28, 15 }; }
R FxChain::wetRect (int i) const { const auto r = rowRect (i); return { r.getX() + 80, r.getY() + 18, 64, 15 }; }
bool FxChain::detailed (int i) const { if (i == hover.i || i == editing || (i == pressed.i && from < 0)) return true; const auto& l = (*layers())[(size_t) i]; return meta::lane (l) > 0 || meta::wet (l) < 0.9999f; }
FxChain::Hit FxChain::hitAt (P p) const
{
    if (p.y < top - 2) return p.x > 150 ? Hit { Hit::menu } : Hit { Hit::out };
    if (p.y > top + listH) { if (p.x > 148) return { Hit::down }; if (p.x > 114) return { Hit::up }; if (p.x > 82) return { Hit::copy }; return {}; }
    if (auto* l = layers()) for (int i = 0; i < (int) l->size(); ++i) if (rowRect (i).contains (p)) { if (laneRect (i).contains (p)) return { Hit::lane, i }; if (wetRect (i).contains (p)) return { Hit::wet, i }; const float x = p.x - 9; return { x < 24 ? Hit::grip : x < 50 ? Hit::dot : x > 144 ? Hit::del : Hit::row, i }; }
    return {};
}
static bool isOff (const FxLayer& l) { return meta::bypassed (l); }
static juce::Colour laneColour (int ln) { const juce::Colour c[] = { art::dim, art::lime, art::cyan, art::magenta, juce::Colour (0xffffb52e) }; return c[juce::jlimit (0, 4, ln)]; }
static juce::String laneName (int ln) { return ln == 0 ? juce::String() : juce::String::charToString ((juce::juce_wchar) ('A' + ln - 1)); }

void FxChain::tick (float dt, float live)
{
    t += dt; lv += (live - lv) * 0.3f; if (host.hostZone() != multiZone) { endEdit (false); multiZone = host.hostZone(); multi.clear(); scroll = 0; repaint(); }
    auto& tl = host.processor().timeline; if (layers() != nullptr && (tl.uiPlaying.load() || tl.isAuditioning())) repaint();
}

void FxChain::paint (juce::Graphics& g)
{
    { const auto c = hover.kind == Hit::out ? art::lime.brighter (0.3f) : art::lime; juce::Path k; k.addRoundedRectangle (-8, -4, 16, 8, 4); for (float s : { -1.0f, 1.0f }) { auto q = k; q.applyTransform (juce::AffineTransform::rotation (-0.78f).translated (26 + s * 5.5f, 31 - s * 5.5f)); art::neonPath (g, q, c, art::green, 2.0f, 0.4f); } }
    g.setFont (F (19.0f)); art::neonText (g, "FX CHAIN", R (45, 16, 104, 30), art::green, left, 0.25f);
    { juce::Path v; v.startNewSubPath (161, 27); v.lineTo (168, 34); v.lineTo (175, 27); art::neonPath (g, v, juce::Colour (0xffb9b4bd), art::pink, 2.0f, hover.kind == Hit::menu ? 1.0f : 0.5f); }
    const R area (9, top, 172, listH); g.setColour (juce::Colour (0xff060608).withAlpha (0.6f)); g.fillRoundedRectangle (area, 8); g.setColour (art::rimC.withAlpha (0.55f)); g.drawRoundedRectangle (area, 8, 1);
    auto* ls = layers();
    if (ls == nullptr) { g.setFont (F (15.5f, false)); g.setColour (art::text.withAlpha (0.65f)); g.drawFittedText ("Select bars, pick an effect and press APPLY FX. Add more effects and they line up here.", area.reduced (9, 10).toNearestInt(), left, 6, 1.0f); }
    else
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (area.toNearestInt()); const int n = (int) ls->size(); auto& tl = host.processor().timeline; const bool run = tl.uiPlaying.load() || tl.isAuditioning();
        for (int i = 0; i < n; ++i)
        {
            auto r = rowRect (i); if (from >= 0 && i == from) r = r.translated (0, dragY); else if (from >= 0 && to >= 0) { if (i > from && i <= to) r = r.translated (0, -rowH); if (i < from && i >= to) r = r.translated (0, rowH); }
            const auto& l = (*ls)[(size_t) i]; const bool off = isOff (l), sel = i == host.hostLayer(), mul = multi.count (i) > 0; const auto fc = art::fxColours (l.presetKey.startsWith ("fx:") ? l.presetKey.substring (3) : juce::String ("preset")); const float al = off ? 0.38f : 1.0f;
            if (sel || mul || i == from) { g.setColour (fc.a.withAlpha (i == from ? 0.3f : mul ? 0.24f : 0.14f)); g.fillRoundedRectangle (r.reduced (3, 2), 7); if (mul) { g.setColour (fc.a); g.drawRoundedRectangle (r.reduced (3, 2), 7, 1); } }
            g.setColour (art::lineC.withAlpha (0.5f)); g.fillRect (r.getX() + 8, r.getBottom() - 0.5f, r.getWidth() - 16, 1.0f);
            g.setColour ((hover == Hit { Hit::grip, i } ? art::text : art::cyan).withAlpha (0.8f)); for (int a = 0; a < 6; ++a) g.fillRect (r.getX() + 9 + (float) (a % 2) * 6, r.getCentreY() - 8 + (float) (a / 2) * 6.5f, 3.0f, 3.0f);
            const P d (r.getX() + 37, r.getCentreY());
            if (i < n - 1 && from < 0) { g.setColour (fc.a.withAlpha (0.35f * al)); g.fillRect (d.x - 0.8f, d.y + 9, 1.6f, rowH - 18); if (run) { const float q = (float) std::fmod (t * 1.6 + 0.25 * i, 1.0); g.setColour (juce::Colours::white.withAlpha (0.25f + 0.75f * juce::jmin (1.0f, lv * 2))); g.fillEllipse (R (4.5f, 4.5f).withCentre ({ d.x, d.y + 9 + q * (rowH - 18) })); } }
            if (off) { g.setColour (fc.a.withAlpha (0.6f)); g.drawEllipse (R (14, 14).withCentre (d), 1.6f); } else { g.setColour (fc.a.withAlpha (0.3f + (run ? 0.3f * lv : 0))); g.fillEllipse (R (24, 24).withCentre (d)); juce::ColourGradient cg (fc.a.brighter (0.5f), d.x - 4, d.y - 5, fc.b.darker (0.2f), d.x + 6, d.y + 8, false); g.setGradientFill (cg); g.fillEllipse (R (15, 15).withCentre (d)); }
            g.setColour (art::text.withAlpha (al)); g.setFont (F (17.0f, false, 0.01f)); const bool det = detailed (i); g.drawFittedText (host.hostName (l.presetKey), (det ? r.withHeight (20) : r).withTrimmedLeft (54).withTrimmedRight (28).toNearestInt(), left, 1, 0.75f);
            if (det)
            {
                const float dy = r.getY() - rowRect (i).getY(); const int ln = meta::lane (l); const float w = meta::wet (l); const auto a = laneRect (i).translated (0, dy), b = wetRect (i).translated (0, dy); const bool ha = hover == Hit { Hit::lane, i }, hb = hover == Hit { Hit::wet, i }; const auto lc = laneColour (ln);
                // rama: letra y color; el fondo de la pastilla es su nivel
                const auto q = a.reduced (1, 1.5f); g.setColour (lc.withAlpha (ln > 0 ? 0.13f : 0.05f)); g.fillRoundedRectangle (q, 6); if (ln > 0) { g.setColour (lc.withAlpha (0.3f)); g.fillRoundedRectangle (q.withWidth (juce::jmax (6.0f, q.getWidth() * 0.5f * meta::laneGain (l))), 6); }
                g.setColour (lc.withAlpha ((ha ? 1.0f : 0.6f) * al)); g.drawRoundedRectangle (q, 6, 1); g.setFont (F (12.5f));
                if (ln > 0) { g.setColour (lc.brighter (0.5f).withAlpha (al)); g.drawText (laneName (ln), q, centred); } else { juce::Path k; const auto c = q.getCentre(); k.startNewSubPath (c.x - 7, c.y); k.lineTo (c.x - 3, c.y); k.lineTo (c.x + 1, c.y - 3.5f); k.lineTo (c.x + 7, c.y - 3.5f); k.startNewSubPath (c.x - 3, c.y); k.lineTo (c.x + 1, c.y + 3.5f); k.lineTo (c.x + 7, c.y + 3.5f); g.strokePath (k, juce::PathStrokeType (1.3f)); }
                if (i != editing) { g.setFont (F (12.5f, false)); g.setColour (art::text.withAlpha ((hb ? 1.0f : 0.72f) * al)); g.drawText ("WET", b.withWidth (28), left); g.drawText (juce::String (juce::roundToInt (w * 100)) + "%", b.withTrimmedLeft (28), juce::Justification::centredRight); g.setColour (art::text.withAlpha (0.15f)); g.fillRect (b.getX(), b.getBottom() - 1.5f, b.getWidth(), 1.5f); g.setColour (fc.a.withAlpha (0.9f * al)); g.fillRect (b.getX(), b.getBottom() - 1.5f, b.getWidth() * w, 1.5f); }
            }
            const float x = r.getRight() - 15, y = r.getCentreY(); g.setColour (hover == Hit { Hit::del, i } ? art::red : art::text.withAlpha (0.9f)); g.drawLine (x - 5.5f, y - 5.5f, x + 5.5f, y + 5.5f, 1.9f); g.drawLine (x - 5.5f, y + 5.5f, x + 5.5f, y - 5.5f, 1.9f);
        }
    }
    g.setFont (F (15.5f, false)); g.setColour (art::text.withAlpha (ls != nullptr && ls->size() > 1 ? 0.9f : 0.45f)); g.drawText ("Reorder", R (17, top + listH + 7, 62, 20), left);
    { const float x = 98, y = top + listH + 17; g.setColour (hover.kind == Hit::copy ? art::lime : art::text.withAlpha (host.hostLayer() >= 0 ? 0.85f : 0.4f)); g.drawRoundedRectangle (x - 7, y - 7, 10, 10, 2, 1.5f); juce::Path q; q.startNewSubPath (x + 3, y - 3); q.lineTo (x + 7, y - 3); q.lineTo (x + 7, y + 7); q.lineTo (x - 3, y + 7); q.lineTo (x - 3, y + 3); g.strokePath (q, juce::PathStrokeType (1.5f)); }
    for (int k = 0; k < 2; ++k) { const float x = k == 0 ? 131.0f : 165.0f, y = top + listH + 17, s = k == 0 ? -1.0f : 1.0f; juce::Path a; a.startNewSubPath (x, y - s * 7); a.lineTo (x, y + s * 7); a.startNewSubPath (x - 5, y + s * 2); a.lineTo (x, y + s * 7); a.lineTo (x + 5, y + s * 2); g.setColour (hover.kind == (k == 0 ? Hit::up : Hit::down) ? art::lime : art::text.withAlpha (ls != nullptr && ls->size() > 1 ? 0.85f : 0.4f)); g.strokePath (a, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
}

exporter::Options FxChain::optionsFor (int row) const
{
    exporter::Options o; o.region = host.hostZone(); const auto b = host.hostBars(); o.from = (juce::int64) b.getStart(); o.to = (juce::int64) b.getEnd();
    if (row >= 0) { o.what = exporter::What::layers; o.wetOnly = wetOnly; if (multi.count (row) > 0) o.layers.assign (multi.begin(), multi.end()); else o.layers = { row }; } else o.what = wetOnly ? exporter::What::wet : exporter::What::mix;
    return o;
}
void FxChain::dragOut (int row) { exportAndDrag (host, { optionsFor (row) }, this); }

void FxChain::mouseDown (const juce::MouseEvent& e)
{
    endEdit (true); changed = false; pressed = hitAt (e.position); outside = false; auto& tl = host.processor().timeline; const int z = host.hostZone(), sel = host.hostLayer();
    if (pressed.kind == Hit::menu || e.mods.isPopupMenu()) { host.hostChainMenu (*this); pressed = {}; return; }
    if (pressed.kind == Hit::row) { if (e.mods.isCommandDown() || e.mods.isShiftDown()) { if (multi.empty() && sel >= 0) multi.insert (sel); if (multi.count (pressed.i)) multi.erase (pressed.i); else multi.insert (pressed.i); } else { if (multi.count (pressed.i) == 0) multi.clear(); host.hostSelectLayer (pressed.i); } }
    if (pressed.kind == Hit::lane || pressed.kind == Hit::wet) { const auto& l = (*layers())[(size_t) pressed.i]; dragStart = pressed.kind == Hit::wet ? meta::wet (l) : meta::laneGain (l); host.hostSelectLayer (pressed.i); }
    if (pressed.kind == Hit::copy) { if (sel >= 0) duplicate (sel); else host.hostSay ("PICK AN EFFECT FIRST"); }
    if (pressed.kind == Hit::dot) { tl.pushUndo(); auto ls = *layers(); auto& l = ls[(size_t) pressed.i]; if (isOff (l)) l.values.erase ("off"); else l.values["off"] = 1; tl.setLayers (z, ls); host.hostSelectLayer (pressed.i); }
    if (pressed.kind == Hit::del) { tl.pushUndo(); multi.clear(); const bool last = layers()->size() == 1; const int i = pressed.i; tl.removeLayer (z, i); host.hostSelectLayer (last ? -1 : juce::jmax (0, i - 1)); pressed = {}; }
    if ((pressed.kind == Hit::up || pressed.kind == Hit::down) && layers() != nullptr && sel >= 0) { const int d = sel + (pressed.kind == Hit::up ? -1 : 1); if (d >= 0 && d < (int) layers()->size()) { tl.pushUndo(); multi.clear(); tl.moveLayer (z, sel, d); host.hostSelectLayer (d); } }
    repaint();
}
void FxChain::mouseDrag (const juce::MouseEvent& e)
{
    if (outside || e.getDistanceFromDragStart() < 5) return;
    if (pressed.i >= 0 && (layers() == nullptr || pressed.i >= (int) layers()->size())) return;      // la zona cambio mientras arrastraba
    if (pressed.kind == Hit::out) { outside = true; dragOut (-1); return; }
    if (pressed.kind == Hit::wet || (pressed.kind == Hit::lane && meta::lane ((*layers())[(size_t) pressed.i]) > 0))
    {
        auto& tl = host.processor().timeline; const bool w = pressed.kind == Hit::wet; const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 800.0f : 130.0f), v = std::round (juce::jlimit (0.0f, w ? 1.0f : 2.0f, dragStart + d) * 100) / 100; const int i = pressed.i;
        const auto& l = (*layers())[(size_t) i]; if (std::abs (v - (w ? meta::wet (l) : meta::laneGain (l))) < 0.004f) return;
        if (! changed) { changed = true; tl.pushUndo(); }
        tl.editLayers (host.hostZone(), [&] (std::vector<FxLayer>& ls) { if (w) meta::setWet (ls[(size_t) i], v); else meta::setLaneGain (ls, i, v); });
        if (! w) host.hostSay ("BRANCH " + laneName (meta::lane ((*layers())[(size_t) i])) + "  " + juce::String (juce::roundToInt (v * 100)) + "%"); repaint(); return;
    }
    if (pressed.kind != Hit::row && pressed.kind != Hit::grip) return;
    // dentro del panel: reordenar. Fuera: el efecto sale como archivo
    if (! getLocalBounds().expanded (10).contains (e.getPosition())) { outside = true; from = to = -1; const int r = pressed.i; repaint(); dragOut (r); return; }
    from = pressed.i; dragY = (float) e.getDistanceFromDragStartY(); to = juce::jlimit (0, (int) layers()->size() - 1, from + juce::roundToInt (dragY / rowH)); repaint();
}
void FxChain::duplicate (int i)
{
    auto& tl = host.processor().timeline; tl.pushUndo(); multi.clear(); tl.editLayers (host.hostZone(), [i] (std::vector<FxLayer>& ls) { auto l = ls[(size_t) i]; l.values.erase ("uid"); ls.insert (ls.begin() + i + 1, l); meta::ensureUids (ls); });
    host.hostSelectLayer (i + 1); host.hostSay ("EFFECT DUPLICATED");
}
void FxChain::endEdit (bool apply)
{
    if (! box.isVisible()) return; const int i = editing; editing = -1; const auto s = box.getText().replaceCharacter (',', '.').retainCharacters ("0123456789."); box.setVisible (false); repaint();
    auto* ls = layers(); if (! apply || s.isEmpty() || ls == nullptr || ! juce::isPositiveAndBelow (i, (int) ls->size())) return;
    const float v = juce::jlimit (0.0f, 1.0f, s.getFloatValue() * 0.01f); if (std::abs (v - meta::wet ((*ls)[(size_t) i])) < 0.0005f) return;
    auto& tl = host.processor().timeline; tl.pushUndo(); tl.editLayers (host.hostZone(), [&] (std::vector<FxLayer>& q) { meta::setWet (q[(size_t) i], v); });
}
void FxChain::mouseUp (const juce::MouseEvent&)
{
    if (pressed.kind == Hit::lane && ! changed && ! outside && layers() != nullptr && pressed.i < (int) layers()->size())      // clic: en linea > A > B > C > D > en linea
    {
        const int i = pressed.i, ln = (meta::lane ((*layers())[(size_t) i]) + 1) % (meta::maxLanes + 1); auto& tl = host.processor().timeline; tl.pushUndo(); tl.editLayers (host.hostZone(), [&] (std::vector<FxLayer>& ls) { meta::setLane (ls, i, ln); });
        host.hostSay (ln == 0 ? juce::String ("IN SERIES") : "PARALLEL BRANCH " + laneName (ln));
    }
    if (pressed.kind == Hit::wet && ! changed && ! outside) { const int i = pressed.i; pressed = {}; editing = i; openBox (box, wetRect (i).expanded (1, 1), juce::String (meta::wet ((*layers())[(size_t) i]) * 100, 1).replace (".0", "")); repaint(); return; }
    if (from >= 0 && to >= 0 && from != to) { auto& tl = host.processor().timeline; const int a = from, b = to; from = to = -1; multi.clear(); tl.pushUndo(); tl.moveLayer (host.hostZone(), a, b); host.hostSelectLayer (b); host.hostSay ("NEW ORDER"); }
    from = to = -1; pressed = {}; repaint();
}
void FxChain::mouseMove (const juce::MouseEvent& e) { const auto h = hitAt (e.position); if (h == hover) return; hover = h; setMouseCursor (h.kind == Hit::none ? juce::MouseCursor::NormalCursor : h.kind == Hit::grip || h.kind == Hit::out ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor); repaint(); }
void FxChain::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { endEdit (true); const int n = layers() != nullptr ? (int) layers()->size() : 0; scroll = juce::jlimit (0.0f, juce::jmax (0.0f, (float) n * rowH - listH), scroll - w.deltaY * 120.0f); repaint(); }
juce::String FxChain::getTooltip()
{
    switch (hover.kind)
    {
        case Hit::out: return "Arrastra este titulo a FL: sale la zona con toda su cadena (o los compases elegidos)";
        case Hit::row: case Hit::grip: return "Arrastra arriba o abajo: cambia el orden. Arrastra hacia afuera: saca SOLO este efecto a FL. Cmd/Ctrl + clic: elegir varios";
        case Hit::dot: return "Encender / apagar este efecto"; case Hit::del: return "Quitarlo de la cadena"; case Hit::lane: return "Rama en paralelo. Clic: en linea, A, B, C, D. Los efectos seguidos con letras distintas suenan a la vez y se mezclan. Arrastra la letra: nivel de la rama";
        case Hit::wet: return "Dry/wet de este efecto. Arrastra, o clic para escribirlo"; case Hit::copy: return "Duplicar el efecto elegido, con todos sus ajustes";
        case Hit::menu: return "Cadenas guardadas y archivos para tu DAW"; case Hit::up: return "Subir el efecto elegido"; case Hit::down: return "Bajar el efecto elegido"; default: return {};
    }
}
}
