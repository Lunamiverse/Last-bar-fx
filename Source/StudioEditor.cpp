#include "StudioEditor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace luddy;

namespace
{
    // Paleta: azul profundo con luz azul (vidrio + neon suave)
    const juce::Colour bg0 (0xff03070f), bg1 (0xff071121), panel (0xff0a1628), panel2 (0xff0d1c33),
                       line (0xff1d3556), lineHi (0xff2f5c92), accent (0xff4fb3ff), accent2 (0xff8fd6ff),
                       text (0xffe8f2ff), dim (0xff8ba3c4), faint (0xff4d6587);

    juce::Typeface::Ptr inter (int weight)
    {
        static juce::Typeface::Ptr f[3] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf,   BinaryData::InterMedium_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize) };
        return f[juce::jlimit (0, 2, weight)];
    }
    juce::Font F (float h, int weight = 0, float kern = 0.0f)
    {
        return juce::Font (juce::FontOptions (inter (weight)).withHeight (h)).withExtraKerningFactor (kern);
    }

    void glass (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top = panel2, juce::Colour bottom = panel, juce::Colour edge = line)
    {
        g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
    }

    void glow (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c, float strength = 1.0f)
    {
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.05f * strength * (float) (5 - i)));
            g.drawRoundedRectangle (r.expanded ((float) i * 1.6f), radius + (float) i * 1.6f, 2.0f);
        }
    }

    // Logo: luna creciente con brillo y dos estrellitas
    void drawMoon (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto c = r.getCentre();
        const float R = r.getWidth() * 0.40f;
        juce::Path moon; moon.addEllipse (c.x - R, c.y - R, R * 2, R * 2);
        for (int i = 6; i >= 1; --i)
        {
            const float e = (float) i * 2.0f;
            g.setColour (accent.withAlpha (0.035f * (float) (7 - i)));
            g.fillEllipse (c.x - R - e, c.y - R - e, (R + e) * 2, (R + e) * 2);
        }
        // creciente = dentro de la luna y fuera del circulo desplazado (par-impar dentro del clip)
        juce::Path cres;
        cres.addEllipse (c.x - R, c.y - R, R * 2, R * 2);
        cres.addEllipse (c.x - R * 0.28f, c.y - R * 1.22f, R * 2.0f, R * 2.0f);
        cres.setUsingNonZeroWinding (false);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (moon);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f9ff), c.x - R, c.y - R * 0.2f, accent, c.x + R * 0.3f, c.y + R, false));
            g.fillPath (cres);
        }
        auto star = [&] (float x, float y, float s)
        {
            juce::Path p;
            p.startNewSubPath (x, y - s); p.quadraticTo (x, y, x + s, y); p.quadraticTo (x, y, x, y + s);
            p.quadraticTo (x, y, x - s, y); p.quadraticTo (x, y, x, y - s); p.closeSubPath();
            g.setColour (juce::Colour (0xffd9efff));
            g.fillPath (p);
        };
        star (c.x + R * 0.62f, c.y - R * 0.38f, R * 0.26f);
        star (c.x + R * 1.02f, c.y + R * 0.22f, R * 0.13f);
    }

    juce::String fmtTime (double sec)
    {
        const int m = (int) (sec / 60.0);
        return juce::String (m) + ":" + juce::String (sec - m * 60.0, 1).paddedLeft ('0', 4);
    }
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lineHi);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, panel2);
    setColour (juce::TooltipWindow::textColourId, text);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (d, d);
    const auto c = r.getCentre();
    const float R = d * 0.5f, ang = a0 + pos * (a1 - a0);

    // puntos alrededor (como en un equipo de estudio)
    for (int i = 0; i <= 20; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 20.0f;
        const bool lit = (float) i / 20.0f <= pos + 1e-4f;
        const float rr = R - 1.5f;
        g.setColour (lit ? col : faint.withAlpha (0.55f));
        const float dot = lit ? 2.6f : 2.0f;
        g.fillEllipse (c.x + std::sin (a) * rr - dot * 0.5f, c.y - std::cos (a) * rr - dot * 0.5f, dot, dot);
    }
    // arco de luz
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, R - 7.0f, R - 7.0f, 0, a0, ang, true);
    for (int i = 3; i >= 1; --i) { g.setColour (col.withAlpha (0.10f * (float) (4 - i))); g.strokePath (arc, juce::PathStrokeType (2.0f + (float) i * 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    g.setColour (col);
    g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // cuerpo metalico
    const float body = R - 12.0f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - body, c.y - body + 3.0f, body * 2, body * 2);
    juce::ColourGradient mg (juce::Colour (0xffe9eef6), c.x - body * 0.6f, c.y - body * 0.8f, juce::Colour (0xff3b4351), c.x + body * 0.7f, c.y + body, true);
    mg.addColour (0.45, juce::Colour (0xff9aa4b3));
    g.setGradientFill (mg);
    g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
    g.setColour (juce::Colour (0xff1b222d));
    g.drawEllipse (c.x - body, c.y - body, body * 2, body * 2, 1.2f);
    // marca
    juce::Path p;
    p.addRoundedRectangle (-1.6f, -body + 3.0f, 3.2f, body * 0.55f, 1.6f);
    g.setColour (juce::Colour (0xff0b0f16));
    g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c));
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = (float) b.getProperties().getWithDefault ("radius", 8.0);
    const bool on = b.getToggleState();
    const auto col = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("colour", (juce::int64) accent.getARGB()));
    const auto style = b.getProperties().getWithDefault ("style", "").toString();

    if (style == "tab")
    {
        glass (g, r, rad, on ? panel2.brighter (0.08f) : panel2.withAlpha (0.7f), on ? panel : panel.withAlpha (0.6f), on ? col : line.withAlpha (over ? 1.0f : 0.6f));
        if (on) glow (g, r, rad, col, 1.2f);
        return;
    }
    if (style == "primary" || (style == "toggle" && on))
    {
        g.setGradientFill (juce::ColourGradient (accent2, r.getX(), r.getY(), accent.darker (0.15f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        glow (g, r, rad, accent, down ? 0.6f : 1.4f);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.35f : 0.2f));
        g.drawRoundedRectangle (r, rad, 1.0f);
        return;
    }
    if (style == "mode" && on)
    {
        g.setColour (col.withAlpha (0.95f));
        g.fillRoundedRectangle (r, rad);
        glow (g, r, rad, col, 1.0f);
        return;
    }
    if (style == "step")
    {
        g.setColour (on ? col : panel2.brighter (0.05f));
        g.fillRoundedRectangle (r, rad);
        if (on) glow (g, r, rad, col, 0.8f);
        g.setColour (on ? col.brighter (0.4f) : line);
        g.drawRoundedRectangle (r, rad, 1.0f);
        return;
    }
    glass (g, r, rad, panel2.brighter (over ? 0.12f : 0.04f), panel.brighter (down ? 0.1f : 0.0f), over ? lineHi : line);
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const auto style = b.getProperties().getWithDefault ("style", "").toString();
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    const auto col = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("colour", (juce::int64) accent.getARGB()));

    if (style == "tab")
    {
        const auto sub = b.getProperties().getWithDefault ("sub", "OFF").toString();
        const bool active = sub != "OFF";
        auto t = r.reduced (8.0f, 6.0f);
        g.setColour (on ? text : (over ? text : text.withAlpha (0.82f)));
        g.setFont (F (10.5f, 2, 0.02f));
        g.drawFittedText (b.getButtonText(), t.removeFromTop (t.getHeight() * 0.55f).withTrimmedRight (6.0f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.7f);
        g.setColour (active ? col : faint);
        g.setFont (F (9.0f, 1, 0.08f));
        g.drawText (sub, t, juce::Justification::topLeft, false);
        // punto de color
        const float d = 6.0f;
        g.setColour (active ? col : col.withAlpha (0.35f));
        g.fillEllipse (r.getRight() - 12.0f, r.getY() + 10.0f, d, d);
        if (active) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (r.getRight() - 15.0f, r.getY() + 7.0f, d + 6.0f, d + 6.0f); }
        return;
    }
    const auto icon = b.getProperties().getWithDefault ("icon", "").toString();
    juce::Colour tc = style == "primary" || (style == "toggle" && on) ? juce::Colour (0xff04101f)
                    : style == "mode" && on ? juce::Colour (0xff04101f)
                    : (b.isEnabled() ? (over ? juce::Colours::white : text) : faint);
    g.setColour (tc);
    if (icon.isNotEmpty())
    {
        auto ir = r.withSizeKeepingCentre (16.0f, 16.0f);
        if (b.getButtonText().isNotEmpty()) ir = juce::Rectangle<float> (r.getX() + 12.0f, r.getCentreY() - 7.0f, 14.0f, 14.0f);
        juce::Path p;
        const auto x = ir.getX(), y = ir.getY(), w = ir.getWidth(), h = ir.getHeight();
        juce::PathStrokeType st (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (icon == "pencil")  { p.startNewSubPath (x + 2, y + h - 2); p.lineTo (x + 3, y + h - 6); p.lineTo (x + w - 5, y + 2); p.lineTo (x + w - 2, y + 5); p.lineTo (x + 6, y + h - 3); p.closeSubPath(); g.strokePath (p, st); }
        else if (icon == "eraser") { p.addRoundedRectangle (x + 1, y + 5, w - 2, h - 9, 2.0f); g.strokePath (p, st, juce::AffineTransform::rotation (-0.6f, ir.getCentreX(), ir.getCentreY())); }
        else if (icon == "scissors") { g.drawEllipse (x + 1, y + h - 6, 5, 5, 1.5f); g.drawEllipse (x + w - 6, y + h - 6, 5, 5, 1.5f); p.startNewSubPath (x + 5, y + h - 6); p.lineTo (x + w - 3, y + 1); p.startNewSubPath (x + w - 5, y + h - 6); p.lineTo (x + 3, y + 1); g.strokePath (p, st); }
        else if (icon == "hand") { p.startNewSubPath (x + w * 0.5f, y + 1); p.lineTo (x + w * 0.5f, y + h - 1); p.startNewSubPath (x + 1, y + h * 0.5f); p.lineTo (x + w - 1, y + h * 0.5f);
                                   p.startNewSubPath (x + w * 0.5f - 3, y + 4); p.lineTo (x + w * 0.5f, y + 1); p.lineTo (x + w * 0.5f + 3, y + 4);
                                   p.startNewSubPath (x + w * 0.5f - 3, y + h - 4); p.lineTo (x + w * 0.5f, y + h - 1); p.lineTo (x + w * 0.5f + 3, y + h - 4);
                                   p.startNewSubPath (x + 4, y + h * 0.5f - 3); p.lineTo (x + 1, y + h * 0.5f); p.lineTo (x + 4, y + h * 0.5f + 3);
                                   p.startNewSubPath (x + w - 4, y + h * 0.5f - 3); p.lineTo (x + w - 1, y + h * 0.5f); p.lineTo (x + w - 4, y + h * 0.5f + 3); g.strokePath (p, st); }
        else if (icon == "undo" || icon == "redo")
        {
            p.addCentredArc (ir.getCentreX(), ir.getCentreY() + 2, 5.5f, 5.0f, 0, -2.2f, 1.6f, true);
            p.startNewSubPath (x + 1, y + 5); p.lineTo (x + 3, y + 9); p.lineTo (x + 7, y + 7);
            g.strokePath (p, st, icon == "redo" ? juce::AffineTransform::scale (-1.0f, 1.0f, ir.getCentreX(), ir.getCentreY()) : juce::AffineTransform());
        }
        else if (icon == "play") { p.addTriangle (x + 3, y + 2, x + 3, y + h - 2, x + w - 2, y + h * 0.5f); g.fillPath (p); }
        else if (icon == "stop") { g.fillRoundedRectangle (ir.reduced (3.0f), 1.5f); }
        else if (icon == "loop") { p.addRoundedRectangle (x + 1, y + 4, w - 2, h - 8, 4.0f); g.strokePath (p, st); p.clear(); p.addTriangle (x + w - 6, y + 1, x + w - 6, y + 7, x + w - 2, y + 4); g.fillPath (p); }
        else if (icon == "clear") { p.addCentredArc (ir.getCentreX(), ir.getCentreY(), 5.5f, 5.5f, 0, 0.6f, 5.6f, true); g.strokePath (p, st); p.clear(); p.addTriangle (x + w - 3, y + 2, x + w - 3, y + 7, x + w - 7, y + 4); g.fillPath (p); }
        else if (icon == "down") { p.startNewSubPath (ir.getCentreX(), y + 1); p.lineTo (ir.getCentreX(), y + h - 4); p.startNewSubPath (x + 3, y + h - 8); p.lineTo (ir.getCentreX(), y + h - 4); p.lineTo (x + w - 3, y + h - 8); p.startNewSubPath (x + 1, y + h - 1); p.lineTo (x + w - 1, y + h - 1); g.strokePath (p, st); }
        else if (icon == "menu") { for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (x + 1, y + 3 + (float) i * 5, w - 2, 1.8f, 0.9f); }
        else if (icon == "dot") { g.setColour (on ? juce::Colour (0xff04101f) : juce::Colour (0xff4dff9a)); g.fillEllipse (x + 3, y + 4, 7, 7); g.setColour (tc); }
        else if (icon == "left" || icon == "right")
        {
            if (icon == "left") p.addTriangle (x + w - 5, y + 3, x + w - 5, y + h - 3, x + 4, y + h * 0.5f);
            else p.addTriangle (x + 5, y + 3, x + 5, y + h - 3, x + w - 4, y + h * 0.5f);
            g.fillPath (p);
        }
        if (b.getButtonText().isNotEmpty())
        {
            g.setFont (F (11.0f, 2, 0.1f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (30.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, false);
        }
        return;
    }
    const float fh = (float) b.getProperties().getWithDefault ("fontSize", 11.0);
    g.setFont (F (fh, 2, 0.1f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.8f);
}

juce::Font Look::getPopupMenuFont() { return F (13.5f, 1); }

void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (panel);
    g.setColour (lineHi);
    g.drawRect (0, 0, w, h, 1);
}

void Look::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                              bool isTicked, bool hasSubMenu, const juce::String& t, const juce::String& shortcut,
                              const juce::Drawable* icon, const juce::Colour* tc)
{
    LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu, t, shortcut, icon, tc);
}

juce::Label* Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (F (12.0f, 2));
    return l;
}

//==============================================================================
//  FORMA DE ONDA
//==============================================================================
WaveView::WaveView (LastBarFXProcessor& p, Editor& e) : proc (p), ed (e)
{
    setRepaintsOnMouseActivity (false);
}

void WaveView::showAll()
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    v0 = 0;
    v1 = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03, 8.0 * sr);
    hasView = true;
}

void WaveView::ensureView()
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    if (! hasView || v1 <= v0) { v0 = 0; v1 = juce::jmax (12.0 * sr, (double) proc.timeline.getMaxPos()); hasView = true; }
}

double WaveView::xToS (float x) const
{
    const auto w = waveArea();
    return v0 + (double) (x - w.getX()) / (double) w.getWidth() * (v1 - v0);
}

float WaveView::sToX (double s) const
{
    const auto w = waveArea();
    return w.getX() + (float) ((s - v0) / (v1 - v0) * (double) w.getWidth());
}

juce::int64 WaveView::snap (juce::int64 s) const
{
    const double beat = ed.beatSamples();
    double q = 0;
    switch (ed.gridIndex)
    {
        case 1: q = beat / 4; break;
        case 2: q = beat / 2; break;
        case 3: q = beat; break;
        case 4: q = ed.barSamples(); break;
        default: return s;
    }
    if (q <= 1) return s;
    return (juce::int64) std::llround (std::round ((double) s / q) * q);
}

int WaveView::zoneAt (juce::Point<float> p) const
{
    const auto& regs = proc.timeline.getRegions();
    // la seleccionada tiene prioridad, luego la mas corta (la de arriba)
    int best = 0; juce::int64 bestLen = std::numeric_limits<juce::int64>::max();
    for (auto& r : regs)
    {
        const float x0 = sToX ((double) r.start), x1 = sToX ((double) r.end);
        if (p.x >= x0 - 3 && p.x <= x1 + 3)
        {
            if (r.id == ed.selected) return r.id;
            if (r.end - r.start < bestLen) { best = r.id; bestLen = r.end - r.start; }
        }
    }
    return best;
}

int WaveView::endingAt (juce::Point<float> p) const
{
    const auto w = waveArea();
    if (p.y < w.getBottom() - 16) return -1;
    const auto& e = proc.timeline.getEndings();
    for (int i = 0; i < (int) e.size(); ++i)
        if (p.x >= sToX ((double) e[(size_t) i].start) && p.x <= sToX ((double) e[(size_t) i].end)) return i;
    return -1;
}

void WaveView::tick()
{
    ensureView();
    auto& tl = proc.timeline;
    const double maxP = (double) tl.getMaxPos();
    const double sr = juce::jmax (1.0, tl.getSampleRate());
    // la vista crece con la captura mientras no hayas hecho zoom
    if (maxP > v1 * 0.97 && v0 == 0 && (v1 - v0) < 40.0 * sr) v1 = maxP * 1.1;
    // seguir al cabezal de FL cuando sale de la pantalla
    juce::int64 ph = tl.uiPlaying.load() ? tl.uiPlayPos.load() : tl.getAuditionPos();
    if (ph >= 0 && drag == Drag::none)
    {
        const double span = v1 - v0;
        if ((double) ph > v1 || (double) ph < v0) { v0 = juce::jmax (0.0, (double) ph - span * 0.1); v1 = v0 + span; }
    }
    repaint();
}

void WaveView::paint (juce::Graphics& g)
{
    ensureView();
    auto& tl = proc.timeline;
    const double sr = juce::jmax (1.0, tl.getSampleRate());
    const auto W = waveArea(), R = ruler(), M = minimap();

    // fondo de la pantalla
    glass (g, getLocalBounds().toFloat(), 14.0f, juce::Colour (0xff081426), juce::Colour (0xff050d1a), lineHi.withAlpha (0.7f));
    glow (g, getLocalBounds().toFloat(), 14.0f, accent, 0.7f);

    // regla: compases y tiempos
    const double bar = ed.barSamples(), beat = ed.beatSamples();
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (W.withTop (R.getY()).toNearestInt().withHeight ((int) (W.getBottom() - R.getY())));
        const double pxPerBar = bar / (v1 - v0) * W.getWidth();
        const int every = pxPerBar < 18 ? 8 : pxPerBar < 36 ? 4 : pxPerBar < 70 ? 2 : 1;
        const long long b0 = (long long) std::floor (v0 / bar), b1 = (long long) std::ceil (v1 / bar);
        for (long long b = juce::jmax (0LL, b0); b <= b1; ++b)
        {
            const float x = sToX ((double) b * bar);
            const bool major = b % every == 0;
            g.setColour (lineHi.withAlpha (major ? 0.55f : 0.25f));
            g.drawVerticalLine ((int) x, W.getY(), W.getBottom());
            if (major)
            {
                g.setColour (dim);
                g.setFont (F (10.0f, 1));
                g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 3, R.getY() + 3, 40, 16), juce::Justification::centredLeft);
            }
            if (pxPerBar > 60)
                for (int k = 1; k < proc.sigNum.load(); ++k)
                {
                    const float bx = sToX ((double) b * bar + k * beat * 4.0 / juce::jmax (1, proc.sigDen.load()));
                    g.setColour (lineHi.withAlpha (0.12f));
                    g.drawVerticalLine ((int) bx, W.getY(), W.getBottom());
                    g.setColour (faint);
                    g.fillRect (bx - 0.5f, R.getBottom() - 5, 1.0f, 4.0f);
                }
        }
        g.setColour (line);
        g.drawHorizontalLine ((int) R.getBottom(), R.getX(), R.getRight());
    }

    // forma de onda
    const float mid = W.getCentreY(), half = W.getHeight() * 0.42f;
    if (tl.getMaxPos() <= 0)
    {
        drawMoon (g, juce::Rectangle<float> (W.getCentreX() - 26, mid - 56, 52, 52));
        g.setColour (text);
        g.setFont (F (16.0f, 2, 0.04f));
        g.drawText ("Dale PLAY en FL Studio", W.withTop (mid + 4).withHeight (22), juce::Justification::centred);
        g.setColour (dim);
        g.setFont (F (12.5f));
        g.drawText ("LUDDY escucha tu voz, la dibuja aqui con los compases de tu beat y la guarda con el proyecto.", W.withTop (mid + 28).withHeight (18), juce::Justification::centred);
    }
    else
    {
        const int x0 = (int) W.getX(), x1 = (int) W.getRight();
        const double spp = (v1 - v0) / W.getWidth();
        juce::ColourGradient wg (juce::Colour (0xffd8ecff), 0, mid - half, juce::Colour (0xff7fbfff), 0, mid, true);
        for (int x = x0; x < x1; ++x)
        {
            const double s0 = v0 + (x - W.getX()) * spp, s1 = s0 + spp;
            const int b0 = (int) ((juce::int64) s0 >> Timeline::peakShift), b1 = juce::jmax (b0, (int) ((juce::int64) s1 >> Timeline::peakShift));
            float pk = 0; bool heard = false;
            for (int b = b0; b <= b1; ++b) { pk = juce::jmax (pk, tl.getPeak (b)); heard = heard || tl.isHeard (b); }
            if (! heard) { if ((x & 3) == 0) { g.setColour (faint.withAlpha (0.4f)); g.fillRect ((float) x, mid, 1.0f, 1.0f); } continue; }
            const float hgt = juce::jmax (0.8f, pk * pk * half * 1.05f);       // pico guardado como sqrt
            g.setColour (juce::Colour (0xffcfe6ff).interpolatedWith (accent, 0.35f).withAlpha (0.9f));
            g.fillRect ((float) x, mid - hgt, 1.0f, hgt * 2.0f);
        }
    }

    // finales de frase detectados (se tocan con el lapiz para poner el efecto)
    for (auto& e : tl.getEndings())
    {
        const float a = sToX ((double) e.start), b = sToX ((double) e.end);
        if (b < W.getX() || a > W.getRight()) continue;
        const bool over = hover.y >= W.getBottom() - 16 && hover.x >= a && hover.x <= b;
        g.setColour (accent.withAlpha (over ? 0.9f : 0.45f));
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (a, W.getBottom() - 7, b, W.getBottom() - 7), dash, 2, over ? 2.5f : 1.5f);
        if (over) { g.setFont (F (9.5f, 2, 0.08f)); g.drawText ("FINAL DE FRASE", juce::Rectangle<float> (a, W.getBottom() - 24, 120, 14), juce::Justification::centredLeft); }
    }

    // zonas de efecto (colores por efecto, etiquetas apiladas si se pisan)
    {
        const auto& regs = tl.getRegions();
        std::vector<float> laneEnd;
        for (auto& r : regs)
        {
            if (r.layers.empty()) continue;
            const float a = sToX ((double) r.start), b = juce::jmax (a + 2.0f, sToX ((double) r.end));
            if (b < W.getX() - 200 || a > W.getRight()) continue;
            int lane = 0;
            while (lane < (int) laneEnd.size() && laneEnd[(size_t) lane] > a - 4) ++lane;
            if (lane == (int) laneEnd.size()) laneEnd.push_back (0);
            laneEnd[(size_t) lane] = b + 70;
            const auto key = r.layers[0].presetKey;
            const auto col = ed.fxColour (key);
            const bool sel = r.id == ed.selected;
            const bool ready = tl.isRendered (r.id);
            const float top = W.getY() + 8 + (float) (lane % 3) * 4, bot = W.getBottom() - 12;
            auto zr = juce::Rectangle<float> (a, top, b - a, bot - top);

            if (key == "fx:reverse")       // la reverb al reves entra ANTES: triangulo de luz
            {
                const double T = ed.beatSamples() * (r.layers[0].values.count ("size") ? (r.layers[0].values.at ("size") >= 1.5f ? 2.0 : r.layers[0].values.at ("size") >= 0.5f ? 1.0 : 0.5) : 1.0);
                const float pa = sToX ((double) r.start - T);
                juce::Path tri; tri.addTriangle (pa, mid, a, mid - half * 0.55f, a, mid + half * 0.55f);
                g.setGradientFill (juce::ColourGradient (col.withAlpha (0.0f), pa, mid, col.withAlpha (0.35f), a, mid, false));
                g.fillPath (tri);
            }
            if (key == "fx:revverb" || key == "fx:throw" || key == "fx:delay" || ! key.startsWith ("fx:"))
            {
                const float ta = b, tb = juce::jmin (W.getRight(), b + juce::jmax (30.0f, (b - a) * 1.5f));
                juce::Path tri; tri.addTriangle (ta, mid - half * 0.45f, ta, mid + half * 0.45f, tb, mid);
                g.setGradientFill (juce::ColourGradient (col.withAlpha (0.28f), ta, mid, col.withAlpha (0.0f), tb, mid, false));
                g.fillPath (tri);
            }
            g.setColour (col.withAlpha (sel ? 0.30f : 0.18f));
            g.fillRoundedRectangle (zr, 3.0f);
            if (key == "fx:stutter")          // los PASOS dentro de la zona
            {
                static const double beatsFor[] = { 0.125, 0.25, 0.5 };
                const auto& v = r.layers[0].values;
                const int sz = juce::jlimit (0, 2, v.count ("size") ? juce::roundToInt (v.at ("size")) : 1);
                const int mask = v.count ("steps") ? (int) v.at ("steps") : 255;
                const double slice = beatsFor[sz] * ed.beatSamples();
                for (int k = 0; k < 8 && (double) r.start + (k + 1) * slice <= (double) r.end + 1; ++k)
                {
                    const float sa = sToX ((double) r.start + k * slice), sb = sToX ((double) r.start + (k + 1) * slice);
                    g.setColour (col.withAlpha (((mask >> k) & 1) ? 0.55f : 0.08f));
                    g.fillRect (juce::Rectangle<float> (sa + 1, mid - half * 0.35f, juce::jmax (1.0f, sb - sa - 2), half * 0.7f));
                }
            }
            g.setColour (col.withAlpha (sel ? 1.0f : 0.75f));
            g.drawRoundedRectangle (zr, 3.0f, sel ? 2.0f : 1.2f);
            g.fillRoundedRectangle (juce::Rectangle<float> (a, bot + 3, b - a, 3.0f), 1.5f);
            // asas para estirar
            for (float hx : { a, b })
            {
                g.setColour (col);
                g.fillEllipse (hx - 4.5f, top - 4.5f, 9.0f, 9.0f);
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                g.fillEllipse (hx - 2.0f, top - 2.0f, 4.0f, 4.0f);
            }
            // etiqueta
            auto name = ed.fxName (key);
            if (r.layers.size() > 1) name << " +" << (int) r.layers.size() - 1;
            g.setFont (F (9.5f, 2, 0.08f));
            const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 14.0f;
            auto chip = juce::Rectangle<float> (a + 2, top + 6 + (float) lane * 18.0f, tw, 15.0f);
            g.setColour (col.withAlpha (0.92f));
            g.fillRoundedRectangle (chip, 7.5f);
            g.setColour (juce::Colour (0xff04101f));
            g.drawText (name, chip, juce::Justification::centred);
            if (! ready)
            {
                g.setColour (text.withAlpha (0.8f));
                g.setFont (F (9.0f, 1));
                g.drawText ("preparando...", juce::Rectangle<float> (a + 2, chip.getBottom() + 2, 90, 12), juce::Justification::centredLeft);
            }
        }
    }

    // seleccion en curso (lapiz / borrador)
    if (drag == Drag::create || drag == Drag::erase)
    {
        const float a = sToX ((double) juce::jmin (dragA, dragB)), b = sToX ((double) juce::jmax (dragA, dragB));
        const auto col = drag == Drag::erase ? juce::Colour (0xffff5d73) : ed.fxColour ("fx:" + ed.currentFx);
        g.setColour (col.withAlpha (0.22f));
        g.fillRect (juce::Rectangle<float> (a, W.getY() + 6, b - a, W.getHeight() - 16));
        g.setColour (col);
        g.drawRect (juce::Rectangle<float> (a, W.getY() + 6, b - a, W.getHeight() - 16), 1.5f);
    }

    // cursor de PLAY (triangulo en la regla) y cabezales
    {
        const float cx = sToX ((double) cursor);
        if (cx >= W.getX() && cx <= W.getRight())
        {
            juce::Path tri; tri.addTriangle (cx - 5, R.getY() + 4, cx + 5, R.getY() + 4, cx, R.getBottom() - 2);
            g.setColour (text); g.fillPath (tri);
            g.setColour (text.withAlpha (0.35f)); g.drawVerticalLine ((int) cx, R.getBottom(), W.getBottom());
        }
        auto head = [&] (juce::int64 pos, juce::Colour c)
        {
            const float x = sToX ((double) pos);
            if (x < W.getX() || x > W.getRight()) return;
            for (int i = 3; i >= 1; --i) { g.setColour (c.withAlpha (0.08f * (float) (4 - i))); g.fillRect (x - (float) i * 1.5f, R.getBottom(), (float) i * 3.0f, W.getBottom() - R.getBottom()); }
            g.setColour (c); g.fillRect (x - 0.75f, R.getY(), 1.5f, W.getBottom() - R.getY());
        };
        if (tl.uiPlaying.load()) head (tl.uiPlayPos.load(), juce::Colours::white);
        const auto ap = tl.getAuditionPos();
        if (ap >= 0) head (ap, accent2);
    }

    // EN VIVO
    {
        const bool capturing = tl.captureOn.load() && tl.uiPlaying.load();
        auto pill = juce::Rectangle<float> (W.getX() + 10, W.getY() + 8, 70, 18);
        g.setColour (juce::Colour (0xff04101f).withAlpha (0.75f));
        g.fillRoundedRectangle (pill, 9.0f);
        const auto c = capturing ? juce::Colour (0xff4dff9a) : (tl.captureOn.load() ? dim : juce::Colour (0xffff5d73));
        g.setColour (c);
        g.fillEllipse (pill.getX() + 8, pill.getCentreY() - 3, 6, 6);
        g.setFont (F (9.5f, 2, 0.1f));
        g.drawText (tl.captureOn.load() ? "EN VIVO" : "PAUSA", pill.withTrimmedLeft (18), juce::Justification::centredLeft);
    }

    // mini-mapa: toda la voz y la ventana que ves
    {
        g.setColour (juce::Colour (0xff040a14));
        g.fillRoundedRectangle (M.reduced (6, 2), 5.0f);
        const double total = juce::jmax ((double) tl.getMaxPos() * 1.03, v1);
        const int n = (int) M.getWidth() - 12;
        for (int i = 0; i < n; ++i)
        {
            const double s0 = total * i / n, s1 = total * (i + 1) / n;
            float pk = 0;
            for (auto b = (juce::int64) s0 >> Timeline::peakShift; b <= ((juce::int64) s1 >> Timeline::peakShift); b += 4) pk = juce::jmax (pk, tl.getPeak ((int) b));
            const float hh = pk * pk * (M.getHeight() * 0.36f);
            g.setColour (dim.withAlpha (0.55f));
            g.fillRect (M.getX() + 6 + (float) i, M.getCentreY() - hh, 1.0f, hh * 2);
        }
        for (auto& r : tl.getRegions())
        {
            if (r.layers.empty()) continue;
            g.setColour (ed.fxColour (r.layers[0].presetKey).withAlpha (0.9f));
            const float a = M.getX() + 6 + (float) (r.start / total) * n, b = M.getX() + 6 + (float) (r.end / total) * n;
            g.fillRect (a, M.getBottom() - 5, juce::jmax (2.0f, b - a), 2.0f);
        }
        const float va = M.getX() + 6 + (float) (v0 / total) * n, vb = M.getX() + 6 + (float) (v1 / total) * n;
        g.setColour (accent.withAlpha (0.12f));
        g.fillRoundedRectangle (juce::Rectangle<float> (va, M.getY() + 3, juce::jmax (6.0f, vb - va), M.getHeight() - 6), 3.0f);
        g.setColour (accent2.withAlpha (0.8f));
        g.drawRoundedRectangle (juce::Rectangle<float> (va, M.getY() + 3, juce::jmax (6.0f, vb - va), M.getHeight() - 6), 3.0f, 1.2f);
    }
    juce::ignoreUnused (sr);
}

void WaveView::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
    const auto W = waveArea();
    if (ruler().contains (e.position)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); hint = "Clic en la regla = PLAY empieza desde ahi."; return; }
    if (minimap().contains (e.position)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); hint = "Arrastra para moverte por toda la cancion."; return; }
    if (! W.contains (e.position)) { hint = {}; return; }
    if (endingAt (e.position) >= 0 && ed.tool == Tool::draw) { setMouseCursor (juce::MouseCursor::PointingHandCursor); hint = "Final de frase: clic para ponerle " + ed.fxName ("fx:" + ed.currentFx) + "."; return; }
    const int z = zoneAt (e.position);
    if (z != 0)
    {
        auto* r = proc.timeline.findRegion (z);
        const float a = sToX ((double) r->start), b = sToX ((double) r->end);
        if (std::abs (e.position.x - a) < 6 || std::abs (e.position.x - b) < 6) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); hint = "Arrastra el borde para estirar la zona."; return; }
    }
    switch (ed.tool)
    {
        case Tool::draw:  setMouseCursor (juce::MouseCursor::CrosshairCursor); hint = z ? "Clic = elegir esta zona. Arrastra en otro sitio para dibujar " + ed.fxName ("fx:" + ed.currentFx) + "." : "Dibuja con el lapiz: arrastra sobre la palabra para ponerle " + ed.fxName ("fx:" + ed.currentFx) + "."; break;
        case Tool::erase: setMouseCursor (juce::MouseCursor::CrosshairCursor); hint = "Borrador: clic en una zona o arrastra para borrar ese trozo."; break;
        case Tool::split: setMouseCursor (juce::MouseCursor::IBeamCursor); hint = "Tijera: clic dentro de una zona para cortarla en dos."; break;
        case Tool::hand:  setMouseCursor (z ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); hint = "Mano: arrastra una zona para moverla."; break;
    }
}

void WaveView::mouseExit (const juce::MouseEvent&) { hover = { -1, -1 }; hint = {}; }

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    auto& tl = proc.timeline;
    const auto W = waveArea();
    undoPushed = false;
    drag = Drag::none;
    if (minimap().contains (e.position)) { drag = Drag::minimap; mouseDrag (e); return; }
    if (ruler().contains (e.position)) { cursor = std::max<juce::int64> (0, snap ((juce::int64) xToS (e.position.x))); drag = Drag::ruler; repaint(); return; }
    if (! W.contains (e.position) || tl.getMaxPos() <= 0) return;

    const auto s = (juce::int64) xToS (e.position.x);
    const int z = zoneAt (e.position);
    if (e.mods.isPopupMenu() && z != 0)
    {
        ed.selectZone (z);
        juce::PopupMenu m;
        m.addItem (1, "Borrar zona");
        m.addItem (2, "Cortar aqui");
        m.addItem (3, "Escuchar esta zona");
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, z, s] (int r)
        {
            if (r == 1) { proc.timeline.pushUndo(); proc.timeline.removeRegion (z); ed.selectZone (0); }
            if (r == 2) { proc.timeline.pushUndo(); proc.timeline.splitRegion (z, snap (s)); }
            if (r == 3) proc.timeline.startAudition (z, true);
            ed.zonesChanged();
        });
        return;
    }
    // bordes de la zona: estirar (con cualquier herramienta menos tijera)
    if (z != 0 && ed.tool != Tool::split)
    {
        auto* r = tl.findRegion (z);
        const float a = sToX ((double) r->start), b = sToX ((double) r->end);
        if (std::abs (e.position.x - a) < 6) { drag = Drag::startEdge; dragZone = z; ed.selectZone (z); return; }
        if (std::abs (e.position.x - b) < 6) { drag = Drag::endEdge; dragZone = z; ed.selectZone (z); return; }
    }
    switch (ed.tool)
    {
        case Tool::draw:
        {
            const int en = endingAt (e.position);
            if (en >= 0)
            {
                const auto& end = tl.getEndings()[(size_t) en];
                tl.pushUndo();
                const int id = tl.addRegion (end.start, end.end, ed.layerForNewZone());
                ed.selectZone (id); ed.zonesChanged();
                return;
            }
            if (z != 0 && ! e.mods.isShiftDown()) { ed.selectZone (z); drag = Drag::moveZone; dragZone = z; auto* r = tl.findRegion (z); moveOrigS = r->start; moveOrigE = r->end; dragA = s; return; }
            drag = Drag::create; dragA = dragB = snap (s);
            break;
        }
        case Tool::erase:
            if (z != 0) { tl.pushUndo(); tl.removeRegion (z); if (ed.selected == z) ed.selectZone (0); ed.zonesChanged(); return; }
            drag = Drag::erase; dragA = dragB = s;
            break;
        case Tool::split:
            if (z != 0) { tl.pushUndo(); tl.splitRegion (z, snap (s)); ed.zonesChanged(); }
            return;
        case Tool::hand:
            if (z != 0) { ed.selectZone (z); drag = Drag::moveZone; dragZone = z; auto* r = tl.findRegion (z); moveOrigS = r->start; moveOrigE = r->end; dragA = s; }
            else ed.selectZone (0);
            return;
    }
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    auto& tl = proc.timeline;
    const auto s = (juce::int64) xToS (e.position.x);
    switch (drag)
    {
        case Drag::minimap:
        {
            const auto M = minimap();
            const double total = juce::jmax ((double) tl.getMaxPos() * 1.03, v1);
            const double span = v1 - v0;
            const double c = (e.position.x - M.getX() - 6) / (M.getWidth() - 12) * total;
            v0 = juce::jlimit (0.0, juce::jmax (0.0, total - span), c - span * 0.5); v1 = v0 + span;
            break;
        }
        case Drag::ruler: cursor = std::max<juce::int64> (0, snap (s)); break;
        case Drag::create: dragB = snap (s); break;
        case Drag::erase: dragB = s; break;
        case Drag::startEdge: case Drag::endEdge: case Drag::moveZone:
        {
            auto* r = tl.findRegion (dragZone);
            if (r == nullptr) break;
            if (! undoPushed) { tl.pushUndo(); undoPushed = true; }
            juce::int64 a = r->start, b = r->end;
            if (drag == Drag::startEdge) a = juce::jmin (snap (s), b - (juce::int64) (0.05 * tl.getSampleRate()));
            else if (drag == Drag::endEdge) b = juce::jmax (snap (s), a + (juce::int64) (0.05 * tl.getSampleRate()));
            else { const auto d = snap (moveOrigS + (s - dragA)) - moveOrigS; a = std::max<juce::int64> (0, moveOrigS + d); b = a + (moveOrigE - moveOrigS); }
            if (a != r->start || b != r->end) tl.setRegionBounds (dragZone, a, b);
            break;
        }
        default: break;
    }
    repaint();
}

void WaveView::mouseUp (const juce::MouseEvent&)
{
    auto& tl = proc.timeline;
    const double sr = juce::jmax (1.0, tl.getSampleRate());
    if (drag == Drag::create)
    {
        auto a = juce::jmin (dragA, dragB), b = juce::jmax (dragA, dragB);
        if (b - a < (juce::int64) (0.05 * sr))
        {
            // clic sin arrastrar: si hay un final cerca usa ese final; si no, una zona de 1 tiempo
            a = snap ((juce::int64) dragA);
            b = a + (juce::int64) ed.beatSamples();
        }
        if (tl.hasAudio (a, b))
        {
            tl.pushUndo();
            const int id = tl.addRegion (a, b, ed.layerForNewZone());
            ed.selectZone (id);
        }
        ed.zonesChanged();
    }
    else if (drag == Drag::erase)
    {
        tl.pushUndo();
        tl.eraseRange (juce::jmin (dragA, dragB), juce::jmax (dragA, dragB));
        ed.zonesChanged();
    }
    else if (drag == Drag::moveZone || drag == Drag::startEdge || drag == Drag::endEdge) ed.zonesChanged();
    drag = Drag::none;
    repaint();
}

void WaveView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    ensureView();
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    const double total = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03, 8.0 * sr);
    const double span = v1 - v0;
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        // Ctrl + rueda = zoom alrededor del raton
        const double at = xToS (e.position.x);
        const double f = std::pow (0.82, (double) (w.deltaY != 0 ? w.deltaY : w.deltaX) * 4.0);
        const double ns = juce::jlimit (0.4 * sr, juce::jmax (total, 8.0 * sr), span * f);
        const double rel = (at - v0) / span;
        v0 = juce::jmax (0.0, at - rel * ns); v1 = v0 + ns;
    }
    else
    {
        const double d = (w.deltaX != 0 ? -w.deltaX : -w.deltaY) * span * 0.35;
        v0 = juce::jlimit (0.0, juce::jmax (0.0, total - span), v0 + d); v1 = v0 + span;
    }
    repaint();
}

//==============================================================================
//  EDITOR
//==============================================================================
Editor::Editor (LastBarFXProcessor& p) : AudioProcessorEditor (&p), proc (p), wave (p, *this)
{
    setLookAndFeel (&look);
    content.painter = [this] (juce::Graphics& g) { paintContent (g); };
    content.setInterceptsMouseClicks (false, true);
    addAndMakeVisible (content);
    content.addAndMakeVisible (wave);

    auto prep = [this] (juce::Button& b, const juce::String& style = {}, const juce::String& icon = {})
    {
        if (style.isNotEmpty()) b.getProperties().set ("style", style);
        if (icon.isNotEmpty()) b.getProperties().set ("icon", icon);
        b.setWantsKeyboardFocus (false);
        content.addAndMakeVisible (b);
    };

    // herramientas
    const char* icons[] = { "pencil", "eraser", "scissors", "hand" };
    const char* tips[] = { "Lapiz: dibuja una zona de efecto", "Borrador: borra zonas", "Tijera: corta una zona en dos", "Mano: mueve zonas" };
    for (int i = 0; i < 4; ++i)
    {
        prep (tools[(size_t) i], "toggle", icons[i]);
        tools[(size_t) i].setTooltip (tips[i]);
        tools[(size_t) i].onClick = [this, i] { tool = (Tool) i; for (int k = 0; k < 4; ++k) tools[(size_t) k].setToggleState (k == i, juce::dontSendNotification); };
    }
    tools[0].setToggleState (true, juce::dontSendNotification);

    prep (capture, "toggle", "dot");
    capture.setButtonText ("EN VIVO");
    capture.setTooltip ("Mientras esta encendido, LUDDY escucha tu voz cada vez que le das play en FL");
    capture.setToggleState (proc.timeline.captureOn.load(), juce::dontSendNotification);
    capture.onClick = [this] { const bool on = ! proc.timeline.captureOn.load(); proc.timeline.captureOn.store (on); capture.setToggleState (on, juce::dontSendNotification); capture.setButtonText (on ? "EN VIVO" : "PAUSA"); };

    prep (clear, {}, "clear");
    clear.onClick = [this]
    {
        if (proc.timeline.getRegions().empty()) return;
        proc.timeline.pushUndo(); proc.timeline.clearRegions(); selectZone (0); zonesChanged();
    };
    prep (undoB, {}, "undo"); undoB.setTooltip ("Deshacer (Ctrl+Z)");
    undoB.onClick = [this] { proc.timeline.undo(); selectZone (0); zonesChanged(); };
    prep (redoB, {}, "redo"); redoB.setTooltip ("Rehacer (Ctrl+Shift+Z)");
    redoB.onClick = [this] { proc.timeline.redo(); selectZone (0); zonesChanged(); };
    prep (play, {}, "play");
    play.onClick = [this]
    {
        auto& tl = proc.timeline;
        if (tl.isAuditioning()) { tl.stopAudition(); return; }
        if (loop.getToggleState())
        {
            if (auto* r = tl.findRegion (selected)) tl.playRange (std::max<juce::int64> (0, r->start - (juce::int64) beatSamples()), r->end + (juce::int64) (beatSamples() * 2), true);
            else tl.playRange (wave.cursor, wave.cursor + (juce::int64) (barSamples() * 2), true);
        }
        else tl.playRange (wave.cursor, tl.getMaxPos(), false);
    };
    prep (loop, "toggle", "loop");
    loop.setClickingTogglesState (true);
    loop.setTooltip ("REPETIR: PLAY repite la zona elegida (o 2 compases desde el cursor)");
    prep (grid);
    grid.setTooltip ("Iman de la cuadricula para dibujar en tiempo");
    grid.onClick = [this] { gridIndex = (gridIndex + 1) % 5; };
    prep (toDaw, "primary", "down");
    toDaw.setTooltip ("Arrastra este boton a FL para soltar el audio con los efectos (o haz clic para guardarlo)");
    toDaw.onDragOut = [this] { exportDrag(); };
    toDaw.onClick = [this]
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LUDDY");
        auto f = exportAudio (dir);
        if (f.existsAsFile()) f.revealToUser();
    };
    prep (autoB, "primary");
    autoB.setTooltip ("AUTO: pone el efecto elegido en TODOS los finales de frase");
    autoB.onClick = [this] { autoEndings(); };
    prep (menuB, {}, "menu");
    menuB.onClick = [this] { showMenu(); };

    // navegador de la libreria (para la pestana PRESET)
    prep (presetPrev, {}, "left");  presetPrev.onClick = [this] { presetStep (-1); };
    prep (presetNext, {}, "right"); presetNext.onClick = [this] { presetStep (1); };
    prep (presetName);
    presetName.getProperties().set ("fontSize", 13.0);
    presetName.onClick = [this]
    {
        juce::PopupMenu m;
        std::map<juce::String, juce::PopupMenu> fam;
        const auto& ps = getFactoryPresets();
        for (int i = 0; i < (int) ps.size(); ++i) fam[ps[(size_t) i].family].addItem (i + 1, ps[(size_t) i].name, true, "f:" + ps[(size_t) i].name == libraryKey);
        for (auto& [f, sub] : fam) m.addSubMenu (f, sub);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetName), [this] (int r)
        {
            if (r <= 0) return;
            libraryKey = "f:" + getFactoryPresets()[(size_t) (r - 1)].name;
            proc.timeline.libraryKey = libraryKey;
            selectFx ("preset");
        });
    };

    // pestanas de efecto
    for (auto& c : fx::cards())
    {
        auto b = std::make_unique<juce::TextButton> (c.name);
        b->getProperties().set ("style", "tab");
        b->getProperties().set ("radius", 9.0);
        b->getProperties().set ("colour", (juce::int64) c.colour);
        const juce::String id (c.id);
        b->onClick = [this, id] { selectFx (id); };
        b->setTooltip (c.desc);
        content.addAndMakeVisible (*b);
        tabs.push_back (std::move (b));
    }
    {
        auto b = std::make_unique<juce::TextButton> ("PRESET");
        b->getProperties().set ("style", "tab");
        b->getProperties().set ("radius", 9.0);
        b->getProperties().set ("colour", (juce::int64) 0xffd8e6ff);
        b->onClick = [this] { selectFx ("preset"); };
        b->setTooltip ("Los presets de la libreria (Trap, Drill, Dembow...) dibujados como zona");
        content.addAndMakeVisible (*b);
        tabs.push_back (std::move (b));
    }

    for (int i = 0; i < 3; ++i)
    {
        prep (modes[(size_t) i], "mode");
        modes[(size_t) i].getProperties().set ("radius", 13.0);
        modes[(size_t) i].onClick = [this, i] { modeClicked (i); };
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRange (0.0, 1.0, 0.0);
        k.setDoubleClickReturnValue (true, 0.5);
        k.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        k.setMouseDragSensitivity (180);
        k.onValueChange = [this, i] { knobChanged (i); };
        content.addAndMakeVisible (k);
    }
    for (int i = 0; i < 8; ++i)
    {
        prep (steps[(size_t) i], "step");
        steps[(size_t) i].getProperties().set ("radius", 4.0);
        steps[(size_t) i].onClick = [this, i] { stepClicked (i); };
    }
    prep (allSteps, "mode");
    allSteps.getProperties().set ("radius", 11.0);
    allSteps.onClick = [this] { stepClicked (-1); };

    // modo en vivo (la pantalla anterior, completa)
    backFromLive.getProperties().set ("style", "primary");
    backFromLive.onClick = [this] { setLive (false); };
    addChildComponent (backFromLive);

    libraryKey = proc.timeline.libraryKey.isNotEmpty() ? proc.timeline.libraryKey : "f:" + getFactoryPresets().front().name;
    proc.timeline.onChange = [this] { zonesChanged(); };

    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.6), (int) (baseH * 0.6), (int) (baseW * 1.6), (int) (baseH * 1.6));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize ((int) (baseW * 0.9), (int) (baseH * 0.9));
    setWantsKeyboardFocus (true);

    selectFx (currentFx);
    if (proc.liveMode.load()) setLive (true);
    startTimerHz (30);
}

Editor::~Editor()
{
    stopTimer();
    proc.timeline.onChange = nullptr;
    liveEditor.reset();
    setLookAndFeel (nullptr);
}

double Editor::beatSamples() const
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate() > 0 ? proc.timeline.getSampleRate() : 48000.0);
    return 60.0 / proc.effectiveBpm() * sr * 4.0 / juce::jmax (1, proc.sigDen.load()) * (proc.sigDen.load() == 8 ? 1.0 : 1.0);
}

double Editor::barSamples() const { return beatSamples() * juce::jmax (1, proc.sigNum.load()); }

juce::Colour Editor::fxColour (const juce::String& key) const
{
    if (key.startsWith ("fx:")) if (auto* c = fx::findCard (key.substring (3))) return juce::Colour (c->colour);
    return juce::Colour (0xffd8e6ff);
}

juce::String Editor::fxName (const juce::String& key) const
{
    if (key.startsWith ("fx:")) { if (auto* c = fx::findCard (key.substring (3))) return c->name; return "PRESET"; }
    if (auto* p = proc.presets.find (key)) return p->name.toUpperCase();
    return key.fromFirstOccurrenceOf (":", false, false).toUpperCase();
}

FxLayer& Editor::defaults (const juce::String& id)
{
    auto key = id == "preset" ? libraryKey : "fx:" + id;
    auto& d = proc.timeline.defaults;
    auto it = d.find (key);
    if (it == d.end())
    {
        FxLayer l = id == "preset" ? proc.makeLayer (libraryKey) : fx::makeCard (id);
        if (id == "preset") l.values["mix"] = 1.0f;
        it = d.emplace (key, l).first;
    }
    return it->second;
}

FxLayer Editor::layerForNewZone() const
{
    return const_cast<Editor*> (this)->defaults (currentFx);
}

void Editor::selectZone (int id)
{
    selected = id;
    if (auto* r = proc.timeline.findRegion (id))
        if (! r->layers.empty())
        {
            const auto key = r->layers[0].presetKey;
            if (key.startsWith ("fx:")) currentFx = key.substring (3);
            else { currentFx = "preset"; libraryKey = key; }
        }
    loadPanel();
    wave.repaint();
}

void Editor::selectFx (const juce::String& id)
{
    currentFx = id;
    if (auto* r = proc.timeline.findRegion (selected))
        if (! r->layers.empty())
        {
            const auto key = r->layers[0].presetKey;
            const bool same = id == "preset" ? ! key.startsWith ("fx:") : key == "fx:" + id;
            if (! same) selected = 0;
        }
    loadPanel();
    repaint();
}

void Editor::loadPanel()
{
    juce::ScopedValueSetter<bool> sv (loading, true);
    const FxLayer* src = nullptr;
    if (auto* r = proc.timeline.findRegion (selected)) if (! r->layers.empty()) src = &r->layers[0];
    if (src == nullptr) src = &defaults (currentFx);

    const bool isPreset = currentFx == "preset";
    auto* c = fx::findCard (currentFx);
    const auto col = isPreset ? juce::Colour (0xffd8e6ff) : juce::Colour (c->colour);
    for (int i = 0; i < 3; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setColour (juce::Slider::rotarySliderFillColourId, col);
        if (isPreset)
        {
            const char* ids[] = { "amount", "mix", "" };
            k.setVisible (i < 2);
            if (i < 2) k.setValue (src->values.count (ids[i]) ? src->values.at (ids[i]) : 0.7f, juce::dontSendNotification);
        }
        else
        {
            static const char* ids[] = { "a", "b", "c" };
            k.setVisible (true);
            k.setValue (src->values.count (ids[i]) ? src->values.at (ids[i]) : c->def[i], juce::dontSendNotification);
        }
        const bool hasMode = ! isPreset && juce::String (c->mode[i]).isNotEmpty();
        modes[(size_t) i].setVisible (hasMode);
        if (hasMode)
        {
            modes[(size_t) i].setButtonText (c->mode[i]);
            modes[(size_t) i].getProperties().set ("colour", (juce::int64) col.getARGB());
            const int sz = src->values.count ("size") ? juce::roundToInt (src->values.at ("size")) : 1;
            modes[(size_t) i].setToggleState (sz == i, juce::dontSendNotification);
        }
    }
    const bool st = ! isPreset && c->usesSteps;
    const int mask = src->values.count ("steps") ? (int) src->values.at ("steps") : 255;
    for (int i = 0; i < 8; ++i)
    {
        steps[(size_t) i].setVisible (st);
        steps[(size_t) i].getProperties().set ("colour", (juce::int64) col.getARGB());
        steps[(size_t) i].setToggleState ((mask >> i) & 1, juce::dontSendNotification);
        steps[(size_t) i].repaint();
    }
    allSteps.setVisible (st);
    allSteps.getProperties().set ("colour", (juce::int64) col.getARGB());
    allSteps.setToggleState (mask == 255, juce::dontSendNotification);
    for (auto& t : tabs) t->setToggleState (false, juce::dontSendNotification);
    int idx = 0;
    for (auto& cc : fx::cards()) { if (currentFx == cc.id) tabs[(size_t) idx]->setToggleState (true, juce::dontSendNotification); ++idx; }
    if (isPreset) tabs.back()->setToggleState (true, juce::dontSendNotification);
    repaint();
}

// Cambia la zona seleccionada; sin seleccion: el valor por defecto Y todas las zonas de ese efecto
void Editor::applyToTargets (const std::function<void (FxLayer&)>& change)
{
    auto& tl = proc.timeline;
    if (auto* r = tl.findRegion (selected))
    {
        auto layers = r->layers;
        if (! layers.empty()) change (layers[0]);
        tl.setLayers (selected, layers);
        return;
    }
    auto& d = defaults (currentFx);
    change (d);
    const auto key = d.presetKey;
    std::vector<std::pair<int, std::vector<FxLayer>>> todo;
    for (auto& r : tl.getRegions())
        if (! r.layers.empty() && r.layers[0].presetKey == key) { auto l = r.layers; change (l[0]); todo.push_back ({ r.id, l }); }
    for (auto& [id, l] : todo) tl.setLayers (id, l);
}

void Editor::knobChanged (int k)
{
    if (loading) return;
    const float v = (float) knobs[(size_t) k].getValue();
    const bool isPreset = currentFx == "preset";
    static const char* ids[] = { "a", "b", "c" };
    static const char* pids[] = { "amount", "mix", "" };
    applyToTargets ([&] (FxLayer& l) { l.values[isPreset ? pids[k] : ids[k]] = v; });
    repaint();
}

void Editor::modeClicked (int m)
{
    applyToTargets ([&] (FxLayer& l) { l.values["size"] = (float) m; });
    loadPanel();
}

void Editor::stepClicked (int k)
{
    applyToTargets ([&] (FxLayer& l)
    {
        int mask = l.values.count ("steps") ? (int) l.values["steps"] : 255;
        if (k < 0) mask = 255;
        else { mask ^= (1 << k); if (mask == 0) mask = 1 << k; }
        l.values["steps"] = (float) mask;
    });
    loadPanel();
}

void Editor::presetStep (int delta)
{
    const auto& ps = getFactoryPresets();
    int i = 0;
    for (int k = 0; k < (int) ps.size(); ++k) if ("f:" + ps[(size_t) k].name == libraryKey) i = k;
    i = (i + delta + (int) ps.size()) % (int) ps.size();
    libraryKey = "f:" + ps[(size_t) i].name;
    proc.timeline.libraryKey = libraryKey;
    if (auto* r = proc.timeline.findRegion (selected); r != nullptr && ! r->layers.empty() && ! r->layers[0].presetKey.startsWith ("fx:"))
    {
        proc.timeline.pushUndo();
        auto l = r->layers; auto nl = defaults ("preset"); l[0] = nl;
        proc.timeline.setLayers (selected, l);
    }
    selectFx ("preset");
}

void Editor::zonesChanged()
{
    if (proc.timeline.findRegion (selected) == nullptr) selected = 0;
    // contador de zonas en cada pestana
    std::map<juce::String, int> count;
    for (auto& r : proc.timeline.getRegions())
        if (! r.layers.empty()) ++count[r.layers[0].presetKey.startsWith ("fx:") ? r.layers[0].presetKey.substring (3) : juce::String ("preset")];
    int idx = 0;
    for (auto& c : fx::cards())
    {
        const int n = count[c.id];
        tabs[(size_t) idx]->getProperties().set ("sub", n == 0 ? "OFF" : juce::String (n) + (n == 1 ? " ZONA" : " ZONAS"));
        tabs[(size_t) idx++]->repaint();
    }
    const int n = count["preset"];
    tabs.back()->getProperties().set ("sub", n == 0 ? "OFF" : juce::String (n) + (n == 1 ? " ZONA" : " ZONAS"));
    tabs.back()->repaint();
    wave.repaint();
    repaint();
}

void Editor::autoEndings()
{
    auto& tl = proc.timeline;
    tl.analyseNow();
    const auto& ends = tl.getEndings();
    if (ends.empty()) return;
    tl.pushUndo();
    const auto layer = layerForNewZone();
    int added = 0;
    for (auto& e : ends)
    {
        bool exists = false;
        for (auto& r : tl.getRegions())
            if (! r.layers.empty() && r.layers[0].presetKey == layer.presetKey && r.start < e.end && r.end > e.start) exists = true;
        if (! exists) { tl.addRegion (e.start, e.end, layer); ++added; }
    }
    zonesChanged();
}

juce::File Editor::exportAudio (const juce::File& dir)
{
    auto& tl = proc.timeline;
    juce::AudioBuffer<float> buf;
    double sr = tl.getSampleRate();
    juce::String name;
    if (tl.findRegion (selected) != nullptr) { tl.bounce (selected, buf, sr); name = "LUDDY " + fxName (tl.findRegion (selected)->layers[0].presetKey); }
    else
    {
        // toda la voz con todas las zonas, desde 0 (cae en su sitio si la sueltas al inicio del proyecto)
        tl.renderMixdown (0, tl.getMaxPos(), buf);
        name = "LUDDY voz completa";
    }
    if (buf.getNumSamples() == 0 || sr <= 0) return {};
    dir.createDirectory();
    auto f = dir.getNonexistentChildFile (name, ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
    return f;
}

void Editor::exportDrag()
{
    auto f = exportAudio (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LUDDY"));
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void Editor::setLive (bool on)
{
    proc.liveMode.store (on);
    if (on)
    {
        if (liveEditor == nullptr) { liveEditor = std::make_unique<LastBarFXEditor> (proc); addAndMakeVisible (*liveEditor); }
        liveEditor->setVisible (true);
        backFromLive.setVisible (true);
        backFromLive.toFront (false);
    }
    else
    {
        if (liveEditor) liveEditor->setVisible (false);
        backFromLive.setVisible (false);
    }
    resized();
}

void Editor::showMenu()
{
    juce::PopupMenu m, size;
    m.addSectionHeader ("LUDDY");
    m.addItem (1, "Modo en vivo (deteccion automatica, la pantalla anterior)", true, proc.liveMode.load());
    m.addItem (2, "Smart Mix (limitador de seguridad)", true, proc.apvts.getRawParameterValue ("smart")->load() > 0.5f);
    m.addSeparator();
    m.addItem (3, "Volver a buscar los finales de frase");
    m.addItem (4, "Ver toda la voz");
    m.addItem (5, "Borrar la voz capturada (empezar de nuevo)");
    m.addSeparator();
    for (int i = 0; i < 5; ++i) { const int pc[] = { 60, 75, 90, 110, 130 }; size.addItem (10 + i, juce::String (pc[i]) + "%"); }
    m.addSubMenu ("Tamano de la ventana", size);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuB), [this] (int r)
    {
        if (r == 1) setLive (! proc.liveMode.load());
        if (r == 2) { auto* prm = proc.apvts.getParameter ("smart"); prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f); }
        if (r == 3) { proc.timeline.analyseNow(); wave.repaint(); }
        if (r == 4) { wave.showAll(); wave.repaint(); }
        if (r == 5) { proc.timeline.pushUndo(); proc.timeline.clearCapture(); selectZone (0); zonesChanged(); }
        if (r >= 10) { const int pc[] = { 60, 75, 90, 110, 130 }; setSize (baseW * pc[r - 10] / 100, baseH * pc[r - 10] / 100); }
    });
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    auto& tl = proc.timeline;
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { tl.undo(); selectZone (0); zonesChanged(); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
        || k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)) { tl.redo(); selectZone (0); zonesChanged(); return true; }
    if ((k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) && selected != 0)
    { tl.pushUndo(); tl.removeRegion (selected); selectZone (0); zonesChanged(); return true; }
    if (k.getTextCharacter() == 'b') { tools[0].triggerClick(); return true; }
    if (k.getTextCharacter() == 'e') { tools[1].triggerClick(); return true; }
    if (k.getTextCharacter() == 'c') { tools[2].triggerClick(); return true; }
    if (k.getTextCharacter() == 'h') { tools[3].triggerClick(); return true; }
    return false;
}

void Editor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (&content).position;
    if (bpmBox.toFloat().contains (p)) { draggingBpm = true; bpmDragStart = proc.effectiveBpm(); }
    else if (sigBox.toFloat().contains (p))
    {
        // compas a mano (si FL no lo manda): 4/4 -> 3/4 -> 6/8
        const int n = proc.sigNum.load();
        if (n == 4) { proc.sigNum.store (3); proc.sigDen.store (4); }
        else if (n == 3) { proc.sigNum.store (6); proc.sigDen.store (8); }
        else { proc.sigNum.store (4); proc.sigDen.store (4); }
        proc.timeline.rerenderAll();
    }
}

void Editor::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingBpm) return;
    proc.manualBpm = juce::jlimit (40.0, 240.0, std::round (bpmDragStart - e.getDistanceFromDragStartY() * 0.25));
    repaint();
}

void Editor::mouseUp (const juce::MouseEvent&) { draggingBpm = false; }

void Editor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (bpmBox.toFloat().contains (e.getEventRelativeTo (&content).position)) { proc.manualBpm = 0; repaint(); }
}

void Editor::timerCallback()
{
    auto& tl = proc.timeline;
    // el tempo lo sincroniza el procesador; si lo cambias a mano aqui se aplica al momento
    const double bpm = proc.effectiveBpm();
    if (std::abs (bpm - tl.bpm) > 0.01) { tl.bpm = bpm; tl.rerenderAll(); }
    wave.tick();
    undoB.setEnabled (tl.canUndo());
    redoB.setEnabled (tl.canRedo());
    const bool aud = tl.isAuditioning();
    play.getProperties().set ("icon", aud ? "stop" : "play");
    play.setButtonText (aud ? "STOP" : "PLAY");
    static const char* gridNames[] = { "GRID LIBRE", "GRID 1/16", "GRID 1/8", "GRID 1/4", "GRID COMPAS" };
    grid.setButtonText (gridNames[gridIndex]);
    presetName.setButtonText (fxName (libraryKey));
    repaint (hintArea.transformedBy (content.getTransform()));
    repaint (bpmBox.transformedBy (content.getTransform()).expanded (4));
}

void Editor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setBounds (0, 0, baseW, baseH);
    content.setTransform (juce::AffineTransform::scale (s));
    layout();
    if (liveEditor != nullptr && liveEditor->isVisible())
    {
        // la pantalla anterior conserva su proporcion
        const double ar = 1040.0 / 680.0;
        auto r = getLocalBounds().withTrimmedTop (36);
        int w = r.getWidth(), h = (int) (w / ar);
        if (h > r.getHeight()) { h = r.getHeight(); w = (int) (h * ar); }
        liveEditor->setBounds (r.withSizeKeepingCentre (w, h));
        backFromLive.setBounds (getWidth() - 170, 6, 160, 26);
    }
}

void Editor::layout()
{
    // cabecera
    presetPrev.setBounds (318, 28, 34, 34);
    presetName.setBounds (356, 28, 238, 34);
    presetNext.setBounds (598, 28, 34, 34);
    autoB.setBounds (646, 28, 70, 34);
    bpmBox = { 728, 24, 78, 42 };
    sigBox = { 814, 24, 64, 42 };
    menuB.setBounds (888, 28, 40, 34);

    // barra de herramientas
    int x = 30;
    for (auto& t : tools) { t.setBounds (x, 92, 38, 32); x += 42; }
    capture.setBounds (206, 92, 100, 32);
    clear.setBounds (414, 92, 92, 32);
    undoB.setBounds (512, 92, 34, 32);
    redoB.setBounds (550, 92, 34, 32);
    play.setBounds (590, 92, 80, 32);
    loop.setBounds (676, 92, 94, 32);
    grid.setBounds (776, 92, 90, 32);
    toDaw.setBounds (872, 92, 104, 32);
    toDaw.setButtonText ("A TU DAW");

    wave.setBounds (24, 134, 952, 318);

    // pestanas
    const int nTabs = (int) tabs.size();
    const float tw = 952.0f / (float) nTabs;
    for (int i = 0; i < nTabs; ++i)
        tabs[(size_t) i]->setBounds (24 + juce::roundToInt (i * tw), 464, juce::roundToInt (tw) - 5, 46);

    // panel del efecto
    panelArea = { 24, 520, 952, 196 };
    for (int i = 0; i < 3; ++i) modes[(size_t) i].setBounds (44 + i * 96, 664, 90, 28);
    for (int i = 0; i < 3; ++i) knobs[(size_t) i].setBounds (352 + i * 132, 540, 104, 104);
    stepsArea = { 764, 540, 196, 160 };
    for (int i = 0; i < 8; ++i) steps[(size_t) i].setBounds (776 + i * 22, 580, 18, 56);
    allSteps.setBounds (790, 654, 140, 26);
    hintArea = { 24, 726, 952, 34 };
}

void Editor::paint (juce::Graphics& g)
{
    g.fillAll (bg0);
}

void Editor::paintContent (juce::Graphics& g)
{
    const auto all = juce::Rectangle<float> (0, 0, (float) baseW, (float) baseH);
    // fondo con luz azul
    g.setGradientFill (juce::ColourGradient (bg1, 0, 0, bg0, 0, (float) baseH, false));
    g.fillRect (all);
    {
        juce::ColourGradient rg (accent.withAlpha (0.16f), (float) baseW * 0.72f, -40.0f, accent.withAlpha (0.0f), (float) baseW * 0.72f, 360.0f, true);
        g.setGradientFill (rg); g.fillRect (all);
        juce::ColourGradient bgl (accent.withAlpha (0.12f), (float) baseW * 0.5f, (float) baseH + 40, accent.withAlpha (0.0f), (float) baseW * 0.5f, (float) baseH - 160, true);
        g.setGradientFill (bgl); g.fillRect (all);
    }
    auto frame = all.reduced (8.0f);
    g.setColour (juce::Colour (0xff060e1c).withAlpha (0.6f));
    g.fillRoundedRectangle (frame, 22.0f);
    glow (g, frame, 22.0f, accent, 0.8f);
    g.setColour (lineHi.withAlpha (0.8f));
    g.drawRoundedRectangle (frame, 22.0f, 1.2f);
    // logo + nombre
    drawMoon (g, { 28, 20, 50, 50 });
    g.setColour (text);
    g.setFont (F (30.0f, 2, 0.32f));
    g.drawText ("LUDDY", juce::Rectangle<float> (88, 20, 220, 34), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (F (9.5f, 1, 0.32f));
    g.drawText ("DRAW YOUR VOCAL FX. ON TIME.", juce::Rectangle<float> (90, 54, 240, 14), juce::Justification::centredLeft);

    // BPM / compas
    auto box = [&] (juce::Rectangle<int> r, const juce::String& label, const juce::String& value, const juce::String& sub)
    {
        auto rf = r.toFloat();
        glass (g, rf, 9.0f, panel2, panel, lineHi.withAlpha (0.8f));
        g.setColour (dim); g.setFont (F (8.5f, 2, 0.15f));
        g.drawText (label, rf.withHeight (14).translated (0, 3), juce::Justification::centred);
        g.setColour (text); g.setFont (F (16.0f, 2));
        g.drawText (value, rf.withTrimmedTop (13).withHeight (19), juce::Justification::centred);
        g.setColour (faint); g.setFont (F (7.5f, 1, 0.1f));
        g.drawText (sub, rf.withTrimmedTop (31).withHeight (10), juce::Justification::centred);
    };
    const double bpm = proc.effectiveBpm();
    const bool fromHost = proc.manualBpm <= 0 && proc.hostBpm.load() > 0;
    box (bpmBox, "BPM", std::abs (bpm - std::round (bpm)) < 0.01 ? juce::String ((int) std::round (bpm)) : juce::String (bpm, 1),
         proc.manualBpm > 0 ? "MANUAL" : (fromHost ? "DE FL STUDIO" : "ARRASTRA"));
    box (sigBox, "COMPAS", juce::String (proc.sigNum.load()) + "/" + juce::String (proc.sigDen.load()), "");

    // separadores de la barra
    g.setColour (line);
    g.drawVerticalLine (198, 96, 122);
    g.drawVerticalLine (404, 96, 122);

    // panel del efecto
    glass (g, panelArea.toFloat(), 14.0f, panel2.withAlpha (0.9f), panel.withAlpha (0.9f), line);
    const bool isPreset = currentFx == "preset";
    auto* c = fx::findCard (currentFx);
    const auto col = isPreset ? juce::Colour (0xffd8e6ff) : juce::Colour (c->colour);
    g.setColour (col);
    g.fillRect (44, 534, 52, 2);
    g.setFont (F (21.0f, 2, 0.12f));
    g.drawText (isPreset ? "PRESET" : juce::String (c->name), juce::Rectangle<int> (44, 544, 290, 28), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (F (12.5f));
    const juce::String desc = isPreset ? (proc.presets.find (libraryKey) ? proc.presets.find (libraryKey)->description : juce::String())
                                       : juce::String::fromUTF8 (c->desc);
    g.drawFittedText (desc, juce::Rectangle<int> (44, 576, 290, 54), juce::Justification::topLeft, 3, 1.0f);
    const auto* sel = proc.timeline.findRegion (selected);
    g.setColour (sel ? col : faint);
    g.setFont (F (10.0f, 2, 0.1f));
    int nSame = 0;
    for (auto& r : proc.timeline.getRegions()) if (! r.layers.empty() && r.layers[0].presetKey == (isPreset ? libraryKey : "fx:" + currentFx)) ++nSame;
    g.drawText (sel ? "EDITANDO LA ZONA ELEGIDA" : (nSame > 0 ? "EDITANDO LAS " + juce::String (nSame) + " ZONAS DE ESTE EFECTO" : "AJUSTES PARA LA PROXIMA ZONA"),
                juce::Rectangle<int> (44, 636, 300, 16), juce::Justification::centredLeft);
    if (isPreset) { g.setColour (dim); g.setFont (F (11.0f)); g.drawText ("Elige el preset arriba (< nombre >).", juce::Rectangle<int> (44, 666, 290, 20), juce::Justification::centredLeft); }

    // nombres y valores de las perillas
    for (int i = 0; i < 3; ++i)
    {
        if (! knobs[(size_t) i].isVisible()) continue;
        auto kb = knobs[(size_t) i].getBounds();
        const juce::String name = isPreset ? (i == 0 ? "INTENSIDAD" : "MIX") : juce::String (c->knob[i]);
        g.setColour (text.withAlpha (0.9f));
        g.setFont (F (11.0f, 2, 0.12f));
        g.drawText (name, juce::Rectangle<int> (kb.getX() - 20, kb.getBottom() + 4, kb.getWidth() + 40, 16), juce::Justification::centred);
        g.setColour (col);
        g.setFont (F (12.5f, 2));
        const float v = (float) knobs[(size_t) i].getValue();
        g.drawText (isPreset ? juce::String (juce::roundToInt (v * 100)) + "%" : fx::knobText (currentFx, i, v, proc.effectiveBpm()),
                    juce::Rectangle<int> (kb.getX() - 20, kb.getBottom() + 22, kb.getWidth() + 40, 18), juce::Justification::centred);
    }
    // PASOS
    g.setColour (line);
    g.drawVerticalLine (744, 540, 700);
    g.setColour (dim);
    g.setFont (F (10.0f, 2, 0.15f));
    g.drawText ("PASOS", juce::Rectangle<int> (776, 548, 160, 16), juce::Justification::centredLeft);
    if (isPreset || ! c->usesSteps)
    {
        g.setColour (faint);
        g.setFont (F (11.5f));
        g.drawText ("No usa pasos.", juce::Rectangle<int> (776, 600, 170, 20), juce::Justification::centredLeft);
    }

    // PANTALLA (ayuda)
    glass (g, hintArea.toFloat(), 10.0f, juce::Colour (0xff081426), juce::Colour (0xff061020), line);
    g.setColour (text);
    g.setFont (F (10.0f, 2, 0.16f));
    g.drawText ("PANTALLA", hintArea.withTrimmedLeft (16).withWidth (90), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (F (12.0f));
    auto hint = wave.hint;
    if (hint.isEmpty())
    {
        if (proc.timeline.getMaxPos() <= 0) hint = "Dale play en FL con la voz sonando: LUDDY la escucha y la dibuja.";
        else hint = "Tu voz. Elige un efecto abajo y dibujalo con el lapiz. Ctrl + rueda = zoom. Clic en la regla = PLAY desde ahi.";
    }
    const double sr = proc.timeline.getSampleRate();
    juce::String right;
    if (sr > 0 && proc.timeline.getMaxPos() > 0)
        right = fmtTime ((double) proc.timeline.getMaxPos() / sr) + " capturado  |  " + juce::String ((int) proc.timeline.getRegions().size()) + " zonas";
    g.drawText (hint, hintArea.withTrimmedLeft (110).withTrimmedRight (220), juce::Justification::centredLeft);
    g.setColour (faint);
    g.setFont (F (10.5f, 1));
    g.drawText (right, hintArea.withTrimmedRight (16), juce::Justification::centredRight);
    g.setColour (faint.withAlpha (0.6f));
    g.setFont (F (8.5f, 1, 0.2f));
    g.drawText ("v0.2", juce::Rectangle<int> (30, baseH - 12, 60, 10), juce::Justification::centredLeft);
}
