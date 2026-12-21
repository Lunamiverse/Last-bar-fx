#include "PluginEditor.h"

namespace
{
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    const juce::Colour bgC    { 0xff0d0c12 };
    const juce::Colour cardC  { 0xff16151d };
    const juce::Colour lineC  { 0xff2a2834 };
    const juce::Colour textC  { 0xfff2f0f7 };
    const juce::Colour dimC   { 0xff7d7a8c };
    const juce::Colour faintC { 0xff4a4757 };

    juce::Font F (float h, bool bold = false, float kerning = 0.0f)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor (kerning);
    }
    void caps (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Colour c, float h = 10.5f,
               juce::Justification j = juce::Justification::centred)
    {
        g.setColour (c);
        g.setFont (F (h, true, 0.18f));
        g.drawText (t.toUpperCase(), r, j, false);
    }
}

//==============================================================================
MinimalLookAndFeel::MinimalLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, cardC);
    setColour (juce::PopupMenu::textColourId, textC);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lineC);
    setColour (juce::PopupMenu::highlightedTextColourId, textC);
    setColour (juce::ComboBox::textColourId, textC);
    setColour (juce::Label::textColourId, textC);
    setColour (juce::TooltipWindow::backgroundColourId, cardC);
    setColour (juce::ScrollBar::thumbColourId, lineC);
}

void MinimalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const bool big = w > 140;
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (big ? 14.0f : 8.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const float thick = big ? 3.5f : 2.5f;

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
    g.setColour (lineC);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0, a0, ang, true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.06f * (float) (4 - i)));
            g.strokePath (arc, juce::PathStrokeType (thick + i * 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (accent);
        g.strokePath (arc, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (big)
    {
        for (int i = 0; i <= 40; ++i)
        {
            const float a = a0 + (a1 - a0) * i / 40.0f;
            const float r0 = r - 12.0f, r1 = r - (i % 10 == 0 ? 18.0f : 15.0f);
            g.setColour ((float) i / 40.0f <= pos ? accent.withAlpha (0.55f) : faintC.withAlpha (0.6f));
            g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), 1.0f);
        }
    }

    g.setColour (textC);
    g.fillEllipse (c.x + r * std::sin (ang) - thick, c.y - r * std::cos (ang) - thick, thick * 2, thick * 2);

    const int pct = juce::roundToInt (s.valueToProportionOfLength (s.getValue()) * 100.0);
    const juce::String txt = s.getProperties()["showValue"] ? s.getTextFromValue (s.getValue()) : juce::String (pct);
    g.setColour (textC);
    g.setFont (F (big ? 44.0f : 15.0f, ! big));
    g.drawText (txt, b.withSizeKeepingCentre (b.getWidth(), big ? 50.0f : 20.0f), juce::Justification::centred);
    if (big)
    {
        g.setColour (dimC);
        g.setFont (F (11.0f, true, 0.2f));
        g.drawText ("%", b.withSizeKeepingCentre (b.getWidth(), 20).translated (0, 34), juce::Justification::centred);
    }
}

juce::Label* MinimalLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}

void MinimalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float rad = r.getHeight() * 0.5f;
    if (b.getProperties()["primary"])
    {
        juce::ColourGradient grad (accent.brighter (0.15f), r.getX(), r.getY(), accent.darker (0.25f), r.getRight(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, rad);
        if (over) { g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (r, rad); }
        if (down) { g.setColour (juce::Colours::black.withAlpha (0.15f)); g.fillRoundedRectangle (r, rad); }
        return;
    }
    if (b.getToggleState()) { g.setColour (accent.withAlpha (0.16f)); g.fillRoundedRectangle (r, rad); }
    g.setColour (b.getToggleState() ? accent.withAlpha (0.8f) : (over ? lineC.brighter (0.15f) : lineC));
    g.drawRoundedRectangle (r, rad, 1.0f);
    if (down) { g.setColour (lineC); g.fillRoundedRectangle (r, rad); }
}

void MinimalLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool primary = b.getProperties()["primary"];
    caps (g, b.getButtonText(), b.getLocalBounds(), primary ? juce::Colour (0xff0d0c12) : (b.isEnabled() ? textC : faintC), primary ? 12.5f : 10.5f);
}

void MinimalLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float rad = r.getHeight() * 0.5f;
    g.setColour (on ? accent.withAlpha (0.14f) : juce::Colours::transparentBlack);
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? accent.withAlpha (0.7f) : (over ? lineC.brighter (0.15f) : lineC));
    g.drawRoundedRectangle (r, rad, 1.0f);
    const float d = 6.0f;
    g.setColour (on ? accent : faintC);
    g.fillEllipse (r.getX() + 14.0f, r.getCentreY() - d / 2, d, d);
    caps (g, b.getButtonText(), b.getLocalBounds().withTrimmedLeft (18), on ? textC : dimC, 10.5f);
}

void MinimalLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (box.isMouseOver (true) ? lineC.brighter (0.15f) : lineC);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    juce::Path chev;
    const float cx = (float) w - 20.0f, cy = h * 0.5f;
    chev.startNewSubPath (cx - 4, cy - 2); chev.lineTo (cx, cy + 2); chev.lineTo (cx + 4, cy - 2);
    g.setColour (dimC);
    g.strokePath (chev, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font MinimalLookAndFeel::getComboBoxFont (juce::ComboBox&) { return F (13.0f); }
juce::Font MinimalLookAndFeel::getPopupMenuFont() { return F (14.0f); }
void MinimalLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (16, 0, box.getWidth() - 40, box.getHeight());
    l.setFont (getComboBoxFont (box));
}

//==============================================================================
void MinimalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto bar = r.withSizeKeepingCentre (r.getWidth(), 4.0f);
    g.setColour (lineC);
    g.fillRoundedRectangle (bar, 2.0f);
    // bipolar (pitch, formante...) se llena desde el centro
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float zero = bipolar ? (float) s.valueToProportionOfLength (0.0) * r.getWidth() + r.getX() : r.getX();
    const float a = juce::jmin (zero, pos), b = juce::jmax (zero, pos);
    g.setColour (accent);
    g.fillRoundedRectangle (juce::Rectangle<float> (a, bar.getY(), juce::jmax (2.0f, b - a), bar.getHeight()), 2.0f);
    g.setColour (textC);
    g.fillEllipse (pos - 5.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f);
}

void MinimalLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (cardC);
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, h * 0.5f);
}

void MinimalLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? accent.withAlpha (0.7f) : lineC);
    g.drawRoundedRectangle (0.5f, 0.5f, w - 1.0f, h - 1.0f, h * 0.5f, 1.0f);
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    auto c = on ? (kind == star ? juce::Colour (0xffffd75e) : textC) : (over ? textC : dimC);
    if (! isEnabled()) c = faintC;
    if ((over || down) && isEnabled())
    {
        g.setColour (lineC.withAlpha (down ? 1.0f : 0.6f));
        g.fillEllipse (r);
    }
    auto ic = r.reduced (r.getWidth() * 0.28f);
    g.setColour (c);
    juce::PathStrokeType st (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    const float cx = ic.getCentreX(), cy = ic.getCentreY(), rr = ic.getWidth() * 0.42f;
    switch (kind)
    {
        case left:  p.startNewSubPath (ic.getRight() - ic.getWidth() * 0.3f, ic.getY()); p.lineTo (ic.getX() + ic.getWidth() * 0.3f, cy); p.lineTo (ic.getRight() - ic.getWidth() * 0.3f, ic.getBottom()); g.strokePath (p, st); break;
        case right: p.startNewSubPath (ic.getX() + ic.getWidth() * 0.3f, ic.getY()); p.lineTo (ic.getRight() - ic.getWidth() * 0.3f, cy); p.lineTo (ic.getX() + ic.getWidth() * 0.3f, ic.getBottom()); g.strokePath (p, st); break;
        case close: p.startNewSubPath (ic.getTopLeft()); p.lineTo (ic.getBottomRight()); p.startNewSubPath (ic.getTopRight()); p.lineTo (ic.getBottomLeft()); g.strokePath (p, st); break;
        case star:
            p.addStar (ic.getCentre(), 5, ic.getWidth() * 0.26f, ic.getWidth() * 0.58f, 0.0f);
            if (on) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
            break;
        case dice:
        {
            auto d = ic.expanded (1.0f);
            g.drawRoundedRectangle (d, 3.5f, 1.4f);
            const float pd = d.getWidth() * 0.16f;
            auto pip = [&] (float fx, float fy) { g.fillEllipse (d.getX() + d.getWidth() * fx - pd / 2, d.getY() + d.getHeight() * fy - pd / 2, pd, pd); };
            pip (0.3f, 0.3f); pip (0.7f, 0.7f); pip (0.5f, 0.5f); pip (0.7f, 0.3f); pip (0.3f, 0.7f);
            break;
        }
        case undoI:
        case redoI:
        {
            const bool u = kind == undoI;
            p.addCentredArc (cx, cy + 1, rr, rr, 0, u ? -2.2f : 2.2f, u ? 1.2f : -1.2f, true);
            g.strokePath (p, st);
            const float ax = cx + (u ? -1.f : 1.f) * rr * std::sin (2.2f), ay = cy + 1 - rr * std::cos (2.2f);
            juce::Path a; a.addTriangle (ax - 3.5f, ay - 1, ax + 3.5f, ay - 1, ax, ay + 4); g.fillPath (a);
            break;
        }
        case power:
            p.addCentredArc (cx, cy + 1, rr, rr, 0, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (cx, cy - rr - 1); p.lineTo (cx, cy);
            g.strokePath (p, st);
            break;
        case more:
            for (int i = -1; i <= 1; ++i) g.fillEllipse (cx + i * 5.0f - 1.6f, cy - 1.6f, 3.2f, 3.2f);
            break;
        case edit:
            p.startNewSubPath (ic.getX(), cy - 4); p.lineTo (ic.getRight(), cy - 4);
            p.startNewSubPath (ic.getX(), cy + 4); p.lineTo (ic.getRight(), cy + 4);
            g.strokePath (p, st);
            g.fillEllipse (ic.getX() + 3, cy - 6.5f, 5, 5); g.fillEllipse (ic.getRight() - 8, cy + 1.5f, 5, 5);
            break;
        case swap:
            p.startNewSubPath (ic.getX(), cy - 3); p.lineTo (ic.getRight(), cy - 3); p.lineTo (ic.getRight() - 4, cy - 7);
            p.startNewSubPath (ic.getRight(), cy + 3); p.lineTo (ic.getX(), cy + 3); p.lineTo (ic.getX() + 4, cy + 7);
            g.strokePath (p, st);
            break;
    }
}

//==============================================================================
void ActivityDisplay::tick()
{
    const float db = proc.uiEnvDb.load();
    level[(size_t) head] = juce::jlimit (0.0f, 1.0f, (db + 70.0f) / 70.0f);
    voiced[(size_t) head] = proc.uiVoiced.load();
    const int t = proc.uiTriggerCount.load();
    fired[(size_t) head] = t != lastTrig;
    if (t != lastTrig) { flash = 30; lastTrig = t; }
    head = (head + 1) % hist;
    if (flash > 0) --flash;

    auto meter = [] (float& lv, float pk) { const float v = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk, -60.0f) + 60.0f) / 60.0f); lv = juce::jmax (v, lv - 0.025f); };
    meter (inLv, proc.inPeak.exchange (0.0f));
    meter (outLv, proc.outPeak.exchange (0.0f));
    repaint();
}

void ActivityDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (clipLed.expanded (6).contains (e.position)) proc.clipFlag.store (false);
}

void ActivityDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (cardC);
    g.fillRoundedRectangle (b, 18.0f);
    g.setColour (lineC.withAlpha (0.6f));
    g.drawRoundedRectangle (b.reduced (0.5f), 18.0f, 1.0f);

    auto area = b.reduced (24.0f, 18.0f);
    auto meters = area.removeFromRight (34.0f);
    area.removeFromRight (16.0f);
    auto header = area.removeFromTop (16.0f);
    auto footer = area.removeFromBottom (30.0f);
    area.removeFromBottom (12.0f);
    auto graph = area;

    // estado
    juce::String status; juce::Colour sc = dimC;
    if (proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f) { status = "Bypass"; sc = juce::Colour (0xffff5a5a); }
    else if (flash > 0)               { status = U ("Última palabra  ·  ") + presetName; sc = accent; }
    else if (proc.uiArmed.load())     { status = U ("Armado  ·  dispara al terminar la palabra"); sc = textC; }
    else if (proc.uiVoiced.load())    { status = "Voz detectada"; sc = textC; }
    else                              { status = "Escuchando"; }
    g.setColour (sc);
    g.fillEllipse (header.getX(), header.getCentreY() - 3, 6, 6);
    caps (g, status, header.withTrimmedLeft (14).toNearestInt(), sc, 10.5f, juce::Justification::centredLeft);
    g.setColour (faintC);
    g.setFont (F (11.5f));
    g.drawText (tip, header.toNearestInt(), juce::Justification::centredRight);

    g.setColour (lineC.withAlpha (0.45f));
    for (int k = 1; k < 4; ++k)
        g.drawHorizontalLine ((int) (graph.getY() + graph.getHeight() * k / 4.0f), graph.getX(), graph.getRight());

    const float dx = graph.getWidth() / (float) (hist - 1);
    juce::Path area1, line1;
    area1.startNewSubPath (graph.getX(), graph.getBottom());
    for (int k = 0; k < hist; ++k)
    {
        const float lv = level[(size_t) ((head + k) % hist)];
        const float px = graph.getX() + k * dx, py = graph.getBottom() - lv * graph.getHeight();
        area1.lineTo (px, py);
        if (k == 0) line1.startNewSubPath (px, py); else line1.lineTo (px, py);
    }
    area1.lineTo (graph.getRight(), graph.getBottom());
    area1.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), 0, graph.getY(), accent.withAlpha (0.0f), 0, graph.getBottom(), false));
    g.fillPath (area1);
    g.setColour (accent.withAlpha (0.9f));
    g.strokePath (line1, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

    for (int k = 0; k < hist; ++k)
        if (fired[(size_t) ((head + k) % hist)])
        {
            const float px = graph.getX() + k * dx;
            g.setColour (accent.withAlpha (0.25f));
            g.fillRect (px - 5.0f, graph.getY(), 10.0f, graph.getHeight());
            g.setColour (accent);
            g.fillRect (px - 0.75f, graph.getY(), 1.5f, graph.getHeight());
            g.fillEllipse (px - 4.0f, graph.getY() - 4.0f, 8.0f, 8.0f);
        }

    const float thr = juce::jlimit (0.0f, 1.0f, (proc.uiThresholdDb.load() + 70.0f) / 70.0f);
    const float ty = graph.getBottom() - thr * graph.getHeight();
    float dash[] = { 4.0f, 5.0f };
    juce::Path tl; tl.startNewSubPath (graph.getX(), ty); tl.lineTo (graph.getRight(), ty);
    juce::Path dashed; juce::PathStrokeType (1.0f).createDashedStroke (dashed, tl, dash, 2);
    g.setColour (textC.withAlpha (0.45f));
    g.fillPath (dashed);
    caps (g, U ("DETECCIÓN"), juce::Rectangle<float> (graph.getRight() - 90, ty - 16, 90, 12).toNearestInt(), textC.withAlpha (0.5f), 9.0f, juce::Justification::right);

    // palabra capturada + estado del smart mix
    auto smartTxt = footer.removeFromRight (150.0f);
    if (proc.apvts.getRawParameterValue ("smart")->load() > 0.5f)
    {
        const float c = proc.loudCompDb.load();
        caps (g, "Smart mix  " + juce::String (c >= 0 ? "+" : "") + juce::String (c, 1) + " dB", smartTxt.toNearestInt(), dimC, 9.0f, juce::Justification::centredRight);
    }
    caps (g, U ("ÚLTIMA PALABRA"), footer.removeFromLeft (120.0f).toNearestInt(), dimC, 9.5f, juce::Justification::centredLeft);
    float mx = 0.0001f;
    for (auto& p : proc.engine.peaks) mx = juce::jmax (mx, p.load());
    const float pw = footer.getWidth() / (float) TailEngine::numPeaks;
    g.setColour (flash > 0 ? accent : textC.withAlpha (0.35f));
    for (int k = 0; k < TailEngine::numPeaks; ++k)
    {
        const float v = juce::jmax (0.75f, proc.engine.peaks[(size_t) k].load() / mx * footer.getHeight() * 0.5f);
        g.fillRoundedRectangle (footer.getX() + k * pw, footer.getCentreY() - v, juce::jmax (1.0f, pw - 1.5f), v * 2, 1.0f);
    }

    // medidores IN / OUT + clip
    clipLed = { meters.getCentreX() - 4.0f, meters.getY(), 8.0f, 8.0f };
    const bool clip = proc.clipFlag.load();
    g.setColour (clip ? juce::Colour (0xffff4d4d) : lineC);
    g.fillEllipse (clipLed);
    auto bars = meters.withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto drawBar = [&] (juce::Rectangle<float> r, float lv, const char* name)
    {
        g.setColour (lineC);
        g.fillRoundedRectangle (r, 2.0f);
        const float hh = lv * r.getHeight();
        g.setColour (lv > 0.95f ? juce::Colour (0xffff4d4d) : accent.withAlpha (0.85f));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - hh), 2.0f);
        caps (g, name, juce::Rectangle<float> (r.getCentreX() - 14, r.getBottom() + 2, 28, 12).toNearestInt(), faintC, 8.0f);
    };
    drawBar (bars.removeFromLeft (12.0f), inLv, "In");
    bars.removeFromLeft (10.0f);
    drawBar (bars.removeFromLeft (12.0f), outLv, "Out");

    if (flash > 0)
    {
        g.setColour (accent.withAlpha (flash / 30.0f * 0.6f));
        g.drawRoundedRectangle (b.reduced (1.0f), 18.0f, 1.5f);
    }
}

//==============================================================================
juce::Rectangle<float> PresetTile::starArea() const
{
    auto r = getLocalBounds().toFloat().reduced (5.0f);
    return { r.getRight() - 32.0f, r.getY() + 4.0f, 28.0f, 28.0f };
}

void PresetTile::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked()) return;
    if (showStar && onStar && starArea().contains (e.position)) { onStar(); return; }
    if (onClick) onClick();
}

void PresetTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (5.0f);
    g.setColour (selected ? colour.withAlpha (0.16f) : (hover ? lineC.withAlpha (0.7f) : cardC));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (selected ? colour : (hover ? lineC.brighter (0.2f) : lineC.withAlpha (0.7f)));
    g.drawRoundedRectangle (r, 12.0f, 1.0f);

    auto inner = r.reduced (14.0f, 0.0f);
    if (showStar) inner.removeFromRight (24.0f);
    if (tag.isNotEmpty() || desc.isNotEmpty())
    {
        auto top = inner.withTrimmedTop (10.0f).removeFromTop (12.0f);
        g.setColour (colour);
        g.fillEllipse (top.getX(), top.getCentreY() - 3, 6, 6);
        caps (g, tag, top.withTrimmedLeft (12).toNearestInt(), dimC, 8.5f, juce::Justification::centredLeft);
        g.setColour (textC);
        g.setFont (F (14.5f, true));
        g.drawText (name, inner.withTrimmedTop (24).removeFromTop (18).toNearestInt(), juce::Justification::centredLeft);
        g.setColour (dimC);
        g.setFont (F (11.0f));
        g.drawFittedText (desc, inner.withTrimmedTop (43).withTrimmedBottom (4).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }
    else
    {
        g.setColour (colour);
        g.fillEllipse (inner.getX(), r.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (selected ? textC : textC.withAlpha (0.8f));
        g.setFont (F (13.0f, selected));
        g.drawText (name, inner.withTrimmedLeft (14).toNearestInt(), juce::Justification::centredLeft);
    }
    if (showStar)
    {
        auto s = starArea();
        juce::Path p; p.addStar (s.getCentre(), 5, 3.2f, 7.5f);
        g.setColour (fav ? juce::Colour (0xffffd75e) : (hover ? dimC : faintC));
        if (fav) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.2f));
    }
}

//==============================================================================
BrowserPanel::BrowserPanel (LastBarFXProcessor& p) : proc (p)
{
    view.setViewedComponent (&holder, false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (6);
    addAndMakeVisible (view);
    addAndMakeVisible (closeBtn);
    closeBtn.onClick = [this] { if (onClose) onClose(); };

    const char* sections[] = { "Todos", "My Favorites", "Recientes", "Mis presets" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = sectionBtns.add (new juce::TextButton (sections[i]));
        b->onClick = [this, i] { query.section = (PresetManager::Section) i; refresh(); };
        addAndMakeVisible (b);
    }
    const char* pos[] = { "Todas", "First", "Middle", "Last" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = posBtns.add (new juce::TextButton (pos[i]));
        b->onClick = [this, i] { query.position = i - 1; refresh(); };
        addAndMakeVisible (b);
    }
    blendBtn.setClickingTogglesState (true);
    blendBtn.setTooltip (U ("Combina los bancos de 2 géneros (sin duplicados)"));
    blendBtn.onClick = [this]
    {
        blend = blendBtn.getToggleState();
        while (! blend && query.genres.size() > 1) query.genres.remove (1);
        refresh();
    };
    addAndMakeVisible (blendBtn);

    search.setTextToShowWhenEmpty (U ("Buscar por nombre, género o tipo…"), faintC);
    search.setFont (F (13.0f));
    search.setColour (juce::TextEditor::textColourId, textC);
    search.setIndents (14, 7);
    search.onTextChange = [this] { query.search = search.getText(); refresh(); };
    addAndMakeVisible (search);

    typeBox.addItem ("Todos los tipos", 1);
    int id = 2;
    for (auto& t : allEffectTypes()) typeBox.addItem (t, id++);
    typeBox.setSelectedId (1, juce::dontSendNotification);
    typeBox.onChange = [this] { query.type = typeBox.getSelectedId() > 1 ? typeBox.getText() : juce::String(); refresh(); };
    addAndMakeVisible (typeBox);

    auto names = allGenres();
    names.insert (0, "ALL GENRES");
    for (auto& gname : names)
    {
        auto* t = genreRows.add (new PresetTile());
        t->name = gname;
        t->colour = gname == "ALL GENRES" ? textC : getGenreColour (gname);
        t->onClick = [this, gname]
        {
            if (gname == "ALL GENRES") query.genres.clear();
            else if (blend)
            {
                if (query.genres.contains (gname)) query.genres.removeString (gname);
                else { query.genres.add (gname); while (query.genres.size() > 2) query.genres.remove (0); }
            }
            else query.genres = { gname };
            refresh();
        };
        addAndMakeVisible (t);
    }
    proc.presets.addChangeListener (this);
}

BrowserPanel::~BrowserPanel() { proc.presets.removeChangeListener (this); }

void BrowserPanel::showFor (const TailPreset* current)
{
    query = {};
    blend = false;
    blendBtn.setToggleState (false, juce::dontSendNotification);
    search.clear();
    typeBox.setSelectedId (1, juce::dontSendNotification);
    if (current != nullptr && ! current->isUser && current->genres.size() > 0)
        query.genres = { current->genres[0] };
    refresh();
}

void BrowserPanel::refresh()
{
    for (int i = 0; i < sectionBtns.size(); ++i) sectionBtns[i]->setToggleState ((int) query.section == i, juce::dontSendNotification);
    for (int i = 0; i < posBtns.size(); ++i)     posBtns[i]->setToggleState (query.position == i - 1, juce::dontSendNotification);
    for (auto* t : genreRows)
    {
        t->selected = t->name == "ALL GENRES" ? query.genres.isEmpty() : query.genres.contains (t->name);
        t->repaint();
    }

    tiles.clear();
    const auto keys = proc.presets.filter (query);
    resultCount = keys.size();
    for (auto& key : keys)
    {
        auto* pr = proc.presets.find (key);
        auto* t = tiles.add (new PresetTile());
        t->name = pr->name;
        const auto g0 = pr->genres.isEmpty() ? juce::String ("Mis presets") : pr->genres[0];
        t->colour = getGenreColour (g0);
        t->tag = g0 + (pr->genres.size() > 1 ? " +" + juce::String (pr->genres.size() - 1) : juce::String()) + "  ·  " + positionName (pr->position);
        t->desc = pr->autoDescription();
        t->selected = key == proc.getPresetKey();
        t->fav = proc.presets.isFavourite (key);
        t->showStar = true;
        t->onClick = [this, key] { if (onPreset) onPreset (key); };
        t->onStar = [this, key] { proc.presets.toggleFavourite (key); };   // refresca por ChangeListener
        holder.addAndMakeVisible (t);
    }
    resized();
    repaint();
}

void BrowserPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto c = card.toFloat();
    g.setColour (bgC);
    g.fillRoundedRectangle (c, 22.0f);
    g.setColour (lineC);
    g.drawRoundedRectangle (c.reduced (0.5f), 22.0f, 1.0f);
    caps (g, "Genre DNA", { card.getX() + 24, card.getY() + 20, 180, 18 }, textC, 11.5f, juce::Justification::centredLeft);
    juce::String sub = query.genres.isEmpty() ? juce::String ("Todos los géneros") : query.genres.joinIntoString (" + ");
    caps (g, U (sub.toRawUTF8()) + "  ·  " + juce::String (resultCount) + " presets", { view.getX(), card.getBottom() - 30, 400, 18 }, faintC, 9.5f, juce::Justification::centredLeft);
    g.setColour (lineC);
    g.drawVerticalLine (card.getX() + 214, (float) card.getY() + 56, (float) card.getBottom() - 16);
    if (tiles.isEmpty())
    {
        g.setColour (dimC);
        g.setFont (F (14.0f));
        g.drawFittedText (query.section == PresetManager::Section::Favourites ? U ("Toca la ★ de cualquier preset para guardarlo aquí.")
                                                                               : U ("No hay presets con estos filtros."),
                          view.getBounds().reduced (40), juce::Justification::centred, 2);
    }
}

void BrowserPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition()) && onClose) onClose();
}

void BrowserPanel::resized()
{
    card = getLocalBounds().reduced (28, 22);
    closeBtn.setBounds (card.getRight() - 50, card.getY() + 12, 36, 36);

    // generos a la izquierda
    const int top = card.getY() + 56;
    blendBtn.setBounds (card.getX() + 14, top, 186, 28);
    const int listTop = top + 36;
    const int rowH = juce::jmin (30, (card.getBottom() - 16 - listTop) / juce::jmax (1, genreRows.size()));
    for (int i = 0; i < genreRows.size(); ++i)
        genreRows[i]->setBounds (card.getX() + 8, listTop + i * rowH, 198, rowH + 2);

    // barra superior: secciones, busqueda, posicion, tipo
    const int x0 = card.getX() + 230, x1 = card.getRight() - 60;
    int x = x0;
    for (auto* b : sectionBtns) { const int w = b->getButtonText() == "My Favorites" ? 112 : 92; b->setBounds (x, card.getY() + 14, w, 28); x += w + 6; }
    search.setBounds (x + 6, card.getY() + 14, x1 - x - 6, 28);
    x = x0;
    for (auto* b : posBtns) { b->setBounds (x, top, 76, 26); x += 82; }
    typeBox.setBounds (x1 - 180, top, 180, 26);

    view.setBounds (x0 - 4, top + 36, card.getRight() - x0 - 12, card.getBottom() - (top + 36) - 36);
    const int cols = 3, tileH = 92, tileW = (view.getWidth() - 8) / cols;
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setBounds ((i % cols) * tileW, (i / cols) * tileH, tileW, tileH);
    holder.setSize (view.getWidth() - 8, juce::jmax (view.getHeight(), ((tiles.size() + cols - 1) / cols) * tileH));
}

//==============================================================================
EditPanel::EditPanel (LastBarFXProcessor& p) : proc (p)
{
    addAndMakeVisible (closeBtn);
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    for (auto& s : paramSpecs())
    {
        if (! groups.contains (s.group)) continue;
        auto row = std::make_unique<Row>();
        row->spec = &s;
        row->label = std::make_unique<juce::Label> (juce::String(), U (s.name));
        row->label->setFont (F (11.5f));
        row->label->setColour (juce::Label::textColourId, dimC);
        addAndMakeVisible (*row->label);
        if (s.kind == ParamSpec::Bool)
        {
            auto t = std::make_unique<juce::ToggleButton> ("Off");
            row->ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, s.id, *t);
            t->onClick = [this] { proc.commitUndo(); };
            auto* tp = t.get();
            t->onStateChange = [tp] { tp->setButtonText (tp->getToggleState() ? "On" : "Off"); };
            t->setButtonText (t->getToggleState() ? "On" : "Off");
            row->control = std::move (t);
        }
        else if (s.kind == ParamSpec::Choice)
        {
            auto c = std::make_unique<juce::ComboBox>();
            c->addItemList (juce::StringArray::fromTokens (U (s.choices), "|", ""), 1);
            row->ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, s.id, *c);
            c->onChange = [this] { proc.commitUndo(); };
            row->control = std::move (c);
        }
        else
        {
            auto sl = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
            sl->setColour (juce::Slider::textBoxTextColourId, textC);
            row->sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, s.id, *sl);
            {
                const float range = s.hi - s.lo;
                const int dec = range > 50 ? 0 : (range > 5 ? 1 : 2);
                sl->textFromValueFunction = [dec] (double v) { return juce::String (v, dec); };
                sl->valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };
                sl->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                sl->updateText();
            }
            sl->setDoubleClickReturnValue (true, s.def);
            sl->onDragEnd = [this] { proc.commitUndo(); };
            row->control = std::move (sl);
        }
        addAndMakeVisible (*row->control);
        rows.push_back (std::move (row));
    }
}

void EditPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto c = card.toFloat();
    g.setColour (bgC);
    g.fillRoundedRectangle (c, 22.0f);
    g.setColour (lineC);
    g.drawRoundedRectangle (c.reduced (0.5f), 22.0f, 1.0f);
    caps (g, "Editar preset", { card.getX() + 24, card.getY() + 20, 200, 18 }, textC, 11.5f, juce::Justification::centredLeft);
    caps (g, U ("Todo se puede automatizar en FL · doble click = valor original"), { card.getX() + 200, card.getY() + 20, 460, 18 }, faintC, 9.0f, juce::Justification::centredLeft);
    const int colW = (card.getWidth() - 40) / groups.size();
    for (int i = 0; i < groups.size(); ++i)
        caps (g, groups[i], { card.getX() + 20 + i * colW + 6, card.getY() + 62, colW - 12, 16 }, (dynamic_cast<MinimalLookAndFeel*> (&getLookAndFeel()) ? dynamic_cast<MinimalLookAndFeel*> (&getLookAndFeel())->accent : textC), 10.0f, juce::Justification::centredLeft);
}

void EditPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition()) && onClose) onClose();
}

void EditPanel::resized()
{
    card = getLocalBounds().reduced (28, 22);
    closeBtn.setBounds (card.getRight() - 50, card.getY() + 12, 36, 36);
    const int colW = (card.getWidth() - 40) / groups.size();
    std::map<juce::String, int> count;
    for (auto& r : rows)
    {
        const int col = groups.indexOf (r->spec->group);
        const int k = count[r->spec->group]++;
        const int x = card.getX() + 20 + col * colW + 6, y = card.getY() + 86 + k * 50;
        r->label->setBounds (x - 4, y, colW - 12, 16);
        r->control->setBounds (x, y + 18, colW - 16, 24);
    }
}

//==============================================================================
LastBarFXEditor::LastBarFXEditor (LastBarFXProcessor& p)
    : AudioProcessorEditor (&p), proc (p), activity (p), browser (p), editor (p)
{
    setLookAndFeel (&lnf);

    for (auto* b : { &prevBtn, &nextBtn, &dice, &star, &undoBtn, &redoBtn, &moreBtn, &powerBtn, &abMenu })
        addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    dice.setTooltip (U ("Random Magic: un preset al azar"));
    star.setTooltip ("Agregar / quitar de My Favorites");
    undoBtn.setTooltip ("Deshacer");
    redoBtn.setTooltip ("Rehacer");
    moreBtn.setTooltip ("Guardar, renombrar, duplicar, borrar...");
    powerBtn.setTooltip ("Bypass (sin clicks)");
    abMenu.setTooltip ("Copiar A > B, B > A, intercambiar");
    dice.onClick = [this]
    {
        auto keys = proc.presets.allKeys();
        auto k = keys[rng.nextInt (keys.size())];
        if (k == proc.getPresetKey()) k = keys[(keys.indexOf (k) + 1) % keys.size()];
        proc.applyPreset (k);
    };
    star.onClick = [this] { proc.presets.toggleFavourite (proc.getPresetKey()); shownKey = {}; };
    undoBtn.onClick = [this] { proc.undo.undo(); };
    redoBtn.onClick = [this] { proc.undo.redo(); };
    moreBtn.onClick = [this] { showPresetMenu(); };
    abMenu.onClick  = [this] { showABMenu(); };
    powerBtn.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("bypass")) prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
    };
    for (auto* b : { &slotA, &slotB })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    slotA.onClick = [this] { proc.selectSlot (0); };
    slotB.onClick = [this] { proc.selectSlot (1); };
    slotA.setTooltip ("Slot A"); slotB.setTooltip ("Slot B");

    addAndMakeVisible (activity);

    auto knob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        s.setMouseDragSensitivity (220);
        s.onDragEnd = [this] { proc.commitUndo(); };
        addAndMakeVisible (s);
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (F (10.5f, true, 0.2f));
        l.setColour (juce::Label::textColourId, dimC);
        addAndMakeVisible (l);
    };
    knob (amount, amountL, "INTENSIDAD");
    knob (mix, mixL, "MIX");
    knob (tail, tailL, "COLA");
    knob (sens, sensL, "SENSIBILIDAD");
    knob (gap, gapL, "ESPERA");

    auto& vts = proc.apvts;
    amountA = std::make_unique<SA> (vts, "amount", amount);
    mixA    = std::make_unique<SA> (vts, "mix", mix);
    tailA   = std::make_unique<SA> (vts, "tailSec", tail);
    sensA   = std::make_unique<SA> (vts, "sens", sens);
    gapA    = std::make_unique<SA> (vts, "gap", gap);
    amount.setDoubleClickReturnValue (true, 0.7);
    mix.setDoubleClickReturnValue (true, 0.8);
    sens.setDoubleClickReturnValue (true, 50.0);
    gap.setDoubleClickReturnValue (true, 300.0);
    gap.textFromValueFunction  = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    tail.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " s"; };
    gap.getProperties().set ("showValue", true);
    tail.getProperties().set ("showValue", true);
    amount.setTooltip (U ("Cuánto efecto. El único knob que necesitas"));
    sens.setTooltip (U ("Súbelo si no detecta tu voz"));
    gap.setTooltip (U ("Silencio que cuenta como fin de frase. Súbelo si dispara a mitad de frase"));
    tail.setTooltip ("Largo de la cola del efecto");

    detect.addItemList ({ "Cada frase", "Cada 2 frases", "Cada 4 frases", "Final de verso", U ("Solo MIDI / botón") }, 1);
    addAndMakeVisible (detect);
    detectA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (vts, "detect", detect);

    duck.setButtonText ("Duck");
    duck.setTooltip ("Baja la cola cuando vuelve la voz");
    smart.setButtonText ("Smart");
    smart.setTooltip (U ("Smart Mix: iguala el volumen entre presets y protege contra clipping"));
    for (auto* t : { &duck, &smart }) { addAndMakeVisible (t); t->onClick = [this] { proc.commitUndo(); }; }
    detect.onChange = [this] { proc.commitUndo(); };
    duckA  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, "duck", duck);
    smartA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, "smart", smart);

    editBtn.setTooltip (U ("Todos los parámetros del preset"));
    editBtn.onClick = [this] { editor.setBounds (getLocalBounds()); editor.setVisible (true); editor.toFront (false); };
    addAndMakeVisible (editBtn);

    fireBtn.setButtonText ("Disparar");
    fireBtn.getProperties().set ("primary", true);
    fireBtn.setTooltip (U ("Dispara en la palabra que suena ahora (también con cualquier nota MIDI)"));
    fireBtn.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("fire")) prm->setValueNotifyingHost (1.0f);
        fireRelease = 4;
    };
    addAndMakeVisible (fireBtn);

    browser.onPreset = [this] (const juce::String& k) { proc.applyPreset (k); browser.refresh(); };
    browser.onClose  = [this] { browser.setVisible (false); };
    addChildComponent (browser);
    editor.onClose = [this] { editor.setVisible (false); };
    addChildComponent (editor);

    setSize (980, 640);
    startTimerHz (30);
}

LastBarFXEditor::~LastBarFXEditor() { setLookAndFeel (nullptr); }

void LastBarFXEditor::stepPreset (int delta)
{
    auto keys = proc.presets.allKeys();
    const int i = keys.indexOf (proc.getPresetKey());
    proc.applyPreset (keys[(juce::jmax (0, i) + delta + keys.size()) % keys.size()]);
}

void LastBarFXEditor::askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
{
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
    {
        if (r == 1) done (w->getTextEditorContents ("name").trim());
    }), true);
}

void LastBarFXEditor::showPresetMenu()
{
    auto* cur = proc.getCurrentPreset();
    const bool isUser = cur != nullptr && cur->isUser;
    juce::PopupMenu m;
    m.addItem (1, "Guardar", isUser);
    m.addItem (2, U ("Guardar como…"));
    m.addItem (3, U ("Renombrar…"), isUser);
    m.addItem (4, "Duplicar");
    m.addItem (5, "Borrar", isUser);
    m.addSeparator();
    m.addItem (6, "Restaurar valores del preset", proc.isModified());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (moreBtn), [this, cur, isUser] (int r)
    {
        const auto baseName = cur != nullptr ? cur->name : juce::String ("Mi preset");
        switch (r)
        {
            case 1: if (isUser) { auto k = proc.presets.saveUserPreset (proc.snapshot (cur->name), true); proc.applyPreset (k); } break;
            case 2: askName (U ("Guardar como"), baseName, [this] (juce::String n)
                    { if (n.isNotEmpty()) { auto k = proc.presets.saveUserPreset (proc.snapshot (n), false); proc.applyPreset (k); } }); break;
            case 3: askName ("Renombrar", baseName, [this] (juce::String n)
                    {
                        const auto old = proc.getPresetKey();
                        if (proc.presets.renameUserPreset (old, n)) proc.applyPreset ("u:" + n);
                    }); break;
            case 4: { auto k = proc.presets.saveUserPreset (proc.snapshot (baseName + " copia"), false); proc.applyPreset (k); } break;
            case 5:
            {
                const auto key = proc.getPresetKey();
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, "Borrar preset", U ("¿Borrar \"") + baseName + "\"?", "Borrar", "Cancelar", this,
                    juce::ModalCallbackFunction::create ([this, key] (int ok)
                    {
                        if (ok == 1 && proc.presets.deleteUserPreset (key))
                            proc.applyPreset ("f:" + getFactoryPresets().front().name);
                    }));
                break;
            }
            case 6: proc.restorePreset(); break;
            default: break;
        }
    });
}

void LastBarFXEditor::showABMenu()
{
    juce::PopupMenu m;
    m.addItem (1, U ("Copiar A → B"));
    m.addItem (2, U ("Copiar B → A"));
    m.addItem (3, "Intercambiar A y B");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (abMenu), [this] (int r)
    {
        if (r == 1) proc.copySlot (0, 1);
        if (r == 2) proc.copySlot (1, 0);
        if (r == 3) proc.swapSlots();
    });
}

void LastBarFXEditor::mouseUp (const juce::MouseEvent& e)
{
    if (presetArea.contains (e.getPosition()))
    {
        browser.setBounds (getLocalBounds());
        browser.showFor (proc.getCurrentPreset());
        browser.setVisible (true);
        browser.toFront (false);
    }
}

void LastBarFXEditor::timerCallback()
{
    if (fireRelease > 0 && --fireRelease == 0)
        if (auto* prm = proc.apvts.getParameter ("fire")) prm->setValueNotifyingHost (0.0f);

    const auto key = proc.getPresetKey();
    const bool modified = proc.isModified();
    if (key != shownKey || modified != shownModified)
    {
        shownKey = key; shownModified = modified;
        auto* pr = proc.getCurrentPreset();
        star.on = proc.presets.isFavourite (key);
        activity.presetName = pr != nullptr ? pr->name : juce::String();
        accent = getGenreColour (pr != nullptr && pr->genres.size() > 0 ? pr->genres[0] : juce::String());
        lnf.accent = accent;
        activity.accent = accent;
        for (auto* c : getChildren()) c->repaint();
        repaint();
    }
    star.on = proc.presets.isFavourite (key);
    undoBtn.setEnabled (proc.undo.canUndo());
    redoBtn.setEnabled (proc.undo.canRedo());
    powerBtn.on = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    slotA.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
    powerBtn.repaint(); star.repaint();

    static const juce::StringArray tipList {
        U ("Tip: INTENSIDAD es el único knob que necesitas"),
        U ("Tip: toca el nombre del preset para abrir Genre DNA"),
        U ("Tip: el dado es Random Magic"),
        U ("Tip: si no detecta tu voz, sube SENSIBILIDAD"),
        U ("Tip: si dispara a mitad de frase, sube ESPERA"),
        U ("Tip: A / B guarda dos versiones para comparar"),
        U ("Tip: en modo MIDI, pon una nota sobre la última palabra"),
    };
    if (++tipTicks > 30 * 9) { tipTicks = 0; tipIndex = (tipIndex + 1) % tipList.size(); }
    activity.tip = tipList[tipIndex];
    activity.tick();
}

void LastBarFXEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgC);
    juce::ColourGradient halo (accent.withAlpha (0.13f), getWidth() * 0.5f, 40.0f,
                               accent.withAlpha (0.0f), getWidth() * 0.5f, 420.0f, true);
    g.setGradientFill (halo);
    g.fillRect (getLocalBounds());

    g.setColour (textC);
    g.setFont (F (14.0f, true, 0.42f));
    g.drawText ("LAST BAR FX", 36, 26, 220, 18, juce::Justification::centredLeft);
    caps (g, "vocal ending engine", { 36, 44, 200, 14 }, faintC, 9.0f, juce::Justification::centredLeft);

    if (auto* pr = proc.getCurrentPreset())
    {
        const auto tag = (pr->genres.isEmpty() ? juce::String ("Mis presets") : pr->genres.joinIntoString (" · ")) + "   " + positionName (pr->position) + " phrase";
        caps (g, tag, presetArea.withHeight (16), accent, 10.0f);
        g.setColour (textC);
        g.setFont (F (32.0f, true));
        g.drawText (pr->name, presetArea.withTrimmedTop (18).withHeight (42), juce::Justification::centred);
        if (shownModified)
        {
            caps (g, "editado", presetArea.withTrimmedTop (62).withHeight (14), accent.withAlpha (0.8f), 9.0f);
        }
        else
        {
            g.setColour (dimC);
            g.setFont (F (11.5f));
            g.drawText (pr->autoDescription(), presetArea.withTrimmedTop (60).withHeight (16), juce::Justification::centred);
        }
    }

    g.setColour (lineC.withAlpha (0.7f));
    g.drawHorizontalLine (582, 36.0f, (float) getWidth() - 36.0f);
}

void LastBarFXEditor::resized()
{
    // derecha: undo/redo | A B swap | estrella dado menu | bypass
    int x = getWidth() - 36;
    auto place = [&x] (juce::Component& c, int w) { x -= w; c.setBounds (x, 26, w, 34); x -= 4; };
    place (powerBtn, 34); x -= 8;
    place (moreBtn, 34); place (dice, 34); place (star, 34); x -= 8;
    place (abMenu, 30); place (slotB, 30); place (slotA, 30); x -= 8;
    place (redoBtn, 30); place (undoBtn, 30);

    presetArea = { 270, 22, 330, 80 };
    prevBtn.setBounds (presetArea.getX() - 38, 44, 34, 34);
    nextBtn.setBounds (presetArea.getRight() + 4, 44, 34, 34);

    activity.setBounds (36, 118, getWidth() - 72, 210);

    const int cx = getWidth() / 2;
    amount.setBounds (cx - 100, 344, 200, 200);
    amountL.setBounds (cx - 100, 540, 200, 16);
    sens.setBounds (cx - 330, 392, 96, 96);
    sensL.setBounds (cx - 342, 490, 120, 16);
    gap.setBounds (cx - 220, 392, 96, 96);
    gapL.setBounds (cx - 232, 490, 120, 16);
    mix.setBounds (cx + 130, 380, 118, 118);
    mixL.setBounds (cx + 130, 490, 118, 16);
    tail.setBounds (cx + 262, 392, 96, 96);
    tailL.setBounds (cx + 250, 490, 120, 16);

    detect.setBounds (36, 596, 200, 30);
    duck.setBounds (246, 596, 86, 30);
    smart.setBounds (340, 596, 92, 30);
    editBtn.setBounds (440, 596, 86, 30);
    fireBtn.setBounds (getWidth() - 36 - 190, 594, 190, 34);

    if (browser.isVisible()) browser.setBounds (getLocalBounds());
    if (editor.isVisible())  editor.setBounds (getLocalBounds());
}
