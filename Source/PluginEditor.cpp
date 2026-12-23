#include "PluginEditor.h"
#include "BinaryData.h"

// LAST BAR FX: diseno "dark luxury". Superficies carbon, un solo acento violeta,
// tipografia Inter embebida, jerarquia clara (INTENSIDAD domina), nada de brillos gratuitos.
namespace
{
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    // ---- paleta ----
    const juce::Colour bgC      { 0xff111116 };   // fondo
    const juce::Colour surfaceC { 0xff191921 };   // superficie secundaria
    const juce::Colour raisedC  { 0xff22222c };   // superficie elevada
    const juce::Colour violetC  { 0xffa879ff };   // violeta principal
    const juce::Colour violet2C { 0xff7650b8 };   // violeta secundario
    const juce::Colour textC    { 0xfff4f1fa };   // texto principal
    const juce::Colour dimC     { 0xff92909e };   // texto secundario
    const juce::Colour lineC    { 0xff30303b };   // bordes
    const juce::Colour faintC   { 0xff5c5a68 };
    const juce::Colour cardC    = surfaceC;
    const juce::Colour okC      { 0xff63d9a0 };
    const juce::Colour warnC    { 0xffffc861 };
    const juce::Colour redC     { 0xffff5c6c };

    juce::Typeface::Ptr interFace (int weight)   // 0 regular, 1 medium, 2 semibold
    {
        static juce::Typeface::Ptr faces[3] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf,   BinaryData::InterMedium_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize) };
        return faces[juce::jlimit (0, 2, weight)];
    }
    juce::Font F (float h, bool bold = false, float kerning = 0.0f)
    {
        return juce::Font (juce::FontOptions (interFace (bold ? 2 : 0)).withHeight (h)).withExtraKerningFactor (kerning);
    }
    juce::Font FM (float h, float kerning = 0.0f)
    {
        return juce::Font (juce::FontOptions (interFace (1)).withHeight (h)).withExtraKerningFactor (kerning);
    }
    void caps (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Colour c, float h = 10.5f,
               juce::Justification j = juce::Justification::centred)
    {
        g.setColour (c);
        g.setFont (F (h, true, 0.12f));
        g.drawText (t.toUpperCase(), r, j, false);
    }
    void text (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Colour c, juce::Font f,
               juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (f); g.drawText (t, r, j, true);
    }
    // panel con borde fino y una luz muy suave arriba
    void panel (juce::Graphics& g, juce::Rectangle<float> r, float rad, juce::Colour fill)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), 0, r.getY(), juce::Colours::transparentWhite, 0, r.getY() + 60.0f, false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (lineC);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    }
    float dbTo01 (float db, float floor = -60.0f) { return juce::jlimit (0.0f, 1.0f, (db - floor) / -floor); }
}

//==============================================================================
MinimalLookAndFeel::MinimalLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, raisedC);
    setColour (juce::PopupMenu::textColourId, textC);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lineC);
    setColour (juce::PopupMenu::highlightedTextColourId, textC);
    setColour (juce::ComboBox::textColourId, textC);
    setColour (juce::Label::textColourId, textC);
    setColour (juce::TooltipWindow::backgroundColourId, raisedC);
    setColour (juce::TooltipWindow::textColourId, textC);
    setColour (juce::TooltipWindow::outlineColourId, lineC);
    setColour (juce::ScrollBar::thumbColourId, lineC);
    setColour (juce::AlertWindow::backgroundColourId, surfaceC);
    setColour (juce::AlertWindow::textColourId, textC);
    setColour (juce::AlertWindow::outlineColourId, lineC);
    setColour (juce::TextEditor::backgroundColourId, bgC);
    setColour (juce::TextEditor::textColourId, textC);
    setColour (juce::TextEditor::highlightColourId, violetC.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, violetC);
    accent = violetC;
}

void MinimalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto full = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const bool big = w > 140;
    const bool hot = s.isMouseOverOrDragging() && s.isEnabled();
    juce::Rectangle<float> valueArea;
    if (! big) valueArea = full.removeFromBottom (24.0f);
    const float side = juce::jmin (full.getWidth(), full.getHeight());
    const auto c = full.getCentre();
    const float R = side * 0.5f - (big ? 12.0f : 4.0f);
    const float ang = a0 + pos * (a1 - a0);
    auto polar = [c] (float r, float a) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

    // escala fina (solo el knob principal)
    if (big)
    {
        for (int i = 0; i <= 50; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 50.0f;
            const bool major = i % 10 == 0;
            g.setColour ((float) i / 50.0f <= pos + 0.0001f ? violetC.withAlpha (major ? 0.9f : 0.55f) : (major ? dimC.withAlpha (0.6f) : lineC));
            g.drawLine (juce::Line<float> (polar (R + 5.0f, a), polar (R + (major ? 11.0f : 8.0f), a)), major ? 1.4f : 1.0f);
        }
    }

    // pista + arco de valor
    const float T = big ? 4.0f : 3.0f;
    const float tr = R - T * 0.5f;
    juce::Path track; track.addCentredArc (c.x, c.y, tr, tr, 0, a0, a1, true);
    g.setColour (hot ? lineC.brighter (0.3f) : lineC);
    g.strokePath (track, juce::PathStrokeType (T, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (pos > 0.002f)
    {
        juce::Path arc; arc.addCentredArc (c.x, c.y, tr, tr, 0, a0, ang, true);
        g.setColour (violetC.withAlpha (hot ? 0.20f : 0.12f));
        g.strokePath (arc, juce::PathStrokeType (T + 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (violet2C, polar (tr, a0).x, polar (tr, a0).y, violetC, polar (tr, ang).x, polar (tr, ang).y, false));
        g.strokePath (arc, juce::PathStrokeType (T, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // cuerpo mecanizado
    const float br = tr - (big ? 18.0f : 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - br - 3.0f, c.y - br + 2.0f, (br + 3.0f) * 2.0f, (br + 3.0f) * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2e3a), c.x, c.y - br, juce::Colour (0xff15151b), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    const float fr = br * 0.88f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23232c), c.x, c.y - fr, juce::Colour (0xff1b1b22), c.x, c.y + fr, false));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);
    juce::Path rim; rim.addCentredArc (c.x, c.y, br - 0.8f, br - 0.8f, 0, -1.3f, 1.3f, true);
    g.setColour (juce::Colours::white.withAlpha (hot ? 0.20f : 0.12f));
    g.strokePath (rim, juce::PathStrokeType (1.0f));

    // indicador
    const float p0 = big ? fr * 0.70f : fr * 0.42f, p1 = fr * 0.92f;
    g.setColour (textC);
    g.drawLine (juce::Line<float> (polar (p0, ang), polar (p1, ang)), big ? 3.0f : 2.4f);

    const int pct = juce::roundToInt (s.valueToProportionOfLength (s.getValue()) * 100.0);
    const juce::String txt = s.getProperties()["showValue"] ? s.getTextFromValue (s.getValue()) : juce::String (pct) + "%";
    if (big)
    {
        g.setColour (textC);
        g.setFont (F (34.0f, true, -0.02f));
        g.drawText (juce::String (pct), juce::Rectangle<float> (c.x - 60, c.y - 24, 120, 40), juce::Justification::centred);
        g.setColour (dimC);
        g.setFont (FM (11.0f, 0.1f));
        g.drawText ("%", juce::Rectangle<float> (c.x - 30, c.y + 14, 60, 14), juce::Justification::centred);
    }
    else
    {
        g.setColour (hot ? textC : textC.withAlpha (0.85f));
        g.setFont (FM (13.0f));
        g.drawText (txt, valueArea, juce::Justification::centred);
    }
}

juce::Label* MinimalLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setFont (FM (12.5f));
    return l;
}

juce::Font MinimalLookAndFeel::getLabelFont (juce::Label& l) { return l.getFont().getTypefacePtr() == interFace (0) ? l.getFont() : FM (12.5f); }
juce::Font MinimalLookAndFeel::getAlertWindowMessageFont() { return F (14.0f); }
juce::Font MinimalLookAndFeel::getAlertWindowTitleFont() { return F (16.0f, true); }
juce::Font MinimalLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return F (12.0f, true); }

void MinimalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    if (b.getProperties()["primary"])
    {
        const float rad = 8.0f;
        const float flash = (float) b.getProperties()["flash"];
        if (flash > 0.0f)
        {
            g.setColour (violetC.withAlpha (0.25f * flash));
            g.drawRoundedRectangle (r.expanded (3.0f * flash), rad + 2.0f, 2.0f);
        }
        auto base = down ? violet2C : (over ? violetC.brighter (0.08f) : violetC);
        g.setGradientFill (juce::ColourGradient (base, 0, r.getY(), base.interpolatedWith (violet2C, down ? 0.4f : 0.55f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (down ? 0.05f : 0.22f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + rad, r.getRight() - rad);
        return;
    }
    const float rad = 6.0f;
    const bool on = b.getToggleState();
    g.setColour (on ? raisedC : (over ? raisedC.withAlpha (0.7f) : surfaceC));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? violetC.withAlpha (0.75f) : (over ? lineC.brighter (0.25f) : lineC));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.2f)); g.fillRoundedRectangle (r, rad); }
}

void MinimalLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    if (b.getProperties()["primary"])
    {
        caps (g, b.getButtonText(), b.getLocalBounds(), juce::Colour (0xff140f20), 12.5f);
        return;
    }
    const bool on = b.getToggleState();
    caps (g, b.getButtonText(), b.getLocalBounds(), ! b.isEnabled() ? faintC : (on || over ? textC : textC.withAlpha (0.78f)), 10.5f);
}

void MinimalLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float rad = 6.0f;
    g.setColour (on ? raisedC : (over ? raisedC.withAlpha (0.7f) : surfaceC));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? violetC.withAlpha (0.55f) : (over ? lineC.brighter (0.25f) : lineC));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.2f)); g.fillRoundedRectangle (r, rad); }
    const float d = 6.0f;
    const juce::Point<float> lc (r.getX() + 15.0f, r.getCentreY());
    if (on) { g.setColour (violetC.withAlpha (0.25f)); g.fillEllipse (lc.x - d, lc.y - d, d * 2, d * 2); }
    g.setColour (on ? violetC : faintC);
    g.fillEllipse (lc.x - d / 2, lc.y - d / 2, d, d);
    caps (g, b.getButtonText(), b.getLocalBounds().withTrimmedLeft (22).withTrimmedRight (6), on ? textC : dimC, 10.5f);
}

void MinimalLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    const bool over = box.isMouseOver (true);
    g.setColour (over ? raisedC.withAlpha (0.7f) : surfaceC);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (over ? lineC.brighter (0.25f) : lineC);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    juce::Path chev;
    const float cx = (float) w - 18.0f, cy = h * 0.5f;
    chev.startNewSubPath (cx - 4, cy - 2); chev.lineTo (cx, cy + 2); chev.lineTo (cx + 4, cy - 2);
    g.setColour (dimC);
    g.strokePath (chev, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (box.getProperties()["caption"].toString().isNotEmpty())
        caps (g, box.getProperties()["caption"].toString(), { 14, 0, 60, h }, dimC, 9.5f, juce::Justification::centredLeft);
}

juce::Font MinimalLookAndFeel::getComboBoxFont (juce::ComboBox&) { return FM (13.0f); }
juce::Font MinimalLookAndFeel::getPopupMenuFont() { return F (14.0f); }
void MinimalLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    const int left = box.getProperties()["caption"].toString().isNotEmpty() ? 66 : 14;
    l.setBounds (left, 0, box.getWidth() - left - 26, box.getHeight());
    l.setFont (getComboBoxFont (box));
}

void MinimalLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (raisedC);
    g.setColour (lineC);
    g.drawRect (0, 0, w, h, 1);
}

//==============================================================================
void MinimalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto bar = r.withSizeKeepingCentre (r.getWidth(), 3.0f);
    g.setColour (lineC);
    g.fillRoundedRectangle (bar, 1.5f);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float zero = bipolar ? (float) s.valueToProportionOfLength (0.0) * r.getWidth() + r.getX() : r.getX();
    const float a = juce::jmin (zero, pos), b = juce::jmax (zero, pos);
    g.setColour (violetC);
    g.fillRoundedRectangle (juce::Rectangle<float> (a, bar.getY(), juce::jmax (2.0f, b - a), bar.getHeight()), 1.5f);
    const bool hot = s.isMouseOverOrDragging();
    const float d = hot ? 12.0f : 10.0f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (pos - d / 2, r.getCentreY() - d / 2 + 1.0f, d, d);
    g.setColour (textC);
    g.fillEllipse (pos - d / 2, r.getCentreY() - d / 2, d, d);
}

void MinimalLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (bgC);
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 6.0f);
}

void MinimalLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? violetC.withAlpha (0.7f) : lineC);
    g.drawRoundedRectangle (0.5f, 0.5f, w - 1.0f, h - 1.0f, 6.0f, 1.0f);
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    auto c = on ? (kind == star ? juce::Colour (0xffffd36b) : (kind == power ? redC : textC)) : (over ? textC : dimC);
    if (! isEnabled()) c = faintC.withAlpha (0.6f);
    if ((over || down) && isEnabled())
    {
        g.setColour (down ? lineC : raisedC);
        g.fillRoundedRectangle (r, 6.0f);
    }
    auto ic = r.withSizeKeepingCentre (16.0f, 16.0f);
    g.setColour (c);
    juce::PathStrokeType st (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    const float cx = ic.getCentreX(), cy = ic.getCentreY(), rr = ic.getWidth() * 0.42f;
    switch (kind)
    {
        case left:  p.startNewSubPath (cx + 2.5f, cy - 5); p.lineTo (cx - 2.5f, cy); p.lineTo (cx + 2.5f, cy + 5); g.strokePath (p, st); break;
        case right: p.startNewSubPath (cx - 2.5f, cy - 5); p.lineTo (cx + 2.5f, cy); p.lineTo (cx - 2.5f, cy + 5); g.strokePath (p, st); break;
        case close: { auto q = ic.reduced (2.0f); p.startNewSubPath (q.getTopLeft()); p.lineTo (q.getBottomRight()); p.startNewSubPath (q.getTopRight()); p.lineTo (q.getBottomLeft()); g.strokePath (p, st); break; }
        case star:
            p.addStar (ic.getCentre(), 5, 3.4f, 7.6f, 0.0f);
            if (on) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved));
            break;
        case dice:
        {
            auto d = ic.reduced (0.5f);
            g.drawRoundedRectangle (d, 3.0f, 1.3f);
            const float pd = 2.4f;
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
            juce::Path a; a.addTriangle (ax - 3.2f, ay - 1, ax + 3.2f, ay - 1, ax, ay + 3.6f); g.fillPath (a);
            break;
        }
        case power:
            p.addCentredArc (cx, cy + 1, rr, rr, 0, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (cx, cy - rr - 1); p.lineTo (cx, cy);
            g.strokePath (p, st);
            break;
        case more:
            for (int i = -1; i <= 1; ++i) g.fillEllipse (cx + i * 5.0f - 1.5f, cy - 1.5f, 3.0f, 3.0f);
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
// Visualizador central: la voz entrando (blanco), la salida con la cola (violeta),
// el umbral adaptativo y cada final de frase detectado con su "expansion" espacial.
void ActivityDisplay::tick()
{
    voiced[(size_t) head] = proc.uiVoiced.load();
    const int t = proc.uiTriggerCount.load();
    fired[(size_t) head] = t != lastTrig;
    if (t != lastTrig) { flash = 30; lastTrig = t; age = 0; }
    else if (age < 1000) ++age;

    auto meter = [] (float& lv, float pk) { const float v = dbTo01 (juce::Decibels::gainToDecibels (pk, -60.0f)); lv = juce::jmax (v, lv - 0.025f); };
    const float ip = proc.inPeak.exchange (0.0f), op = proc.outPeak.exchange (0.0f);
    meter (inLv, ip);
    meter (outLv, op);
    // curva de visualizacion: -60..0 dB comprimida, para que se vea la forma de las palabras
    level[(size_t) head]   = std::pow (dbTo01 (juce::Decibels::gainToDecibels (ip, -60.0f)), 1.7f);
    outHist[(size_t) head] = std::pow (dbTo01 (juce::Decibels::gainToDecibels (op, -60.0f)), 1.7f);
    head = (head + 1) % hist;
    if (flash > 0) --flash;
    repaint();
}

void ActivityDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (clipLed.expanded (6).contains (e.position)) { proc.clipFlag.store (false); return; }
    if (nameArea.contains (e.position) && onNameClick) onNameClick();
}

void ActivityDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const bool bypassed = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17171e), 0, b.getY(), juce::Colour (0xff121217), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (lineC);
    g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

    auto inner = b.reduced (22.0f, 18.0f);
    auto header = inner.removeFromTop (24.0f);
    inner.removeFromTop (10.0f);
    auto footer = inner.removeFromBottom (18.0f);
    inner.removeFromBottom (8.0f);
    auto meters = inner.removeFromRight (40.0f);
    inner.removeFromRight (18.0f);
    auto card = inner.removeFromRight (232.0f);
    inner.removeFromRight (22.0f);
    auto stage = inner;

    // ---- estado ----
    juce::String status; juce::Colour sc = dimC;
    if (bypassed)                     { status = "Bypass"; sc = redC; }
    else if (flash > 0)               { status = U ("Final detectado"); sc = violetC; }
    else if (proc.uiArmed.load())     { status = U ("Armado · dispara al terminar la palabra"); sc = warnC; }
    else if (proc.uiVoiced.load())    { status = "Voz"; sc = okC; }
    else if (age < 90)                { status = "Cola"; sc = violetC; }
    else                              { status = "Escuchando"; }
    {
        g.setFont (FM (12.0f));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), status) + 34.0f;
        auto chip = header.withWidth (tw);
        g.setColour (raisedC); g.fillRoundedRectangle (chip, 12.0f);
        g.setColour (lineC); g.drawRoundedRectangle (chip.reduced (0.5f), 12.0f, 1.0f);
        g.setColour (sc.withAlpha (0.25f)); g.fillEllipse (chip.getX() + 8.0f, chip.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.setColour (sc); g.fillEllipse (chip.getX() + 11.0f, chip.getCentreY() - 3.0f, 6.0f, 6.0f);
        text (g, status, chip.withTrimmedLeft (24).toNearestInt(), textC, FM (12.0f));
    }
    if (proc.apvts.getRawParameterValue ("smart")->load() > 0.5f)
    {
        const float c = proc.loudCompDb.load();
        text (g, "Smart Mix  " + juce::String (c >= 0 ? "+" : "") + juce::String (c, 1) + " dB", header.toNearestInt(), dimC, FM (12.0f), juce::Justification::centredRight);
    }
    text (g, tip, footer.toNearestInt(), faintC.brighter (0.3f), F (12.0f));

    // ---- escenario ----
    const float mid = stage.getCentreY(), amp = stage.getHeight() * 0.5f;
    const float dx = stage.getWidth() / (float) (hist - 1);
    g.setColour (lineC.withAlpha (0.35f));
    for (int k = hist - 1; k >= 0; k -= 30)
        g.drawVerticalLine ((int) (stage.getX() + k * dx), stage.getY(), stage.getBottom());
    g.setColour (lineC);
    g.drawHorizontalLine ((int) mid, stage.getX(), stage.getRight());

    auto mirrored = [&] (const std::array<float, hist>& src, float gain)
    {
        juce::Path p;
        p.startNewSubPath (stage.getX(), mid);
        for (int k = 0; k < hist; ++k)
            p.lineTo (stage.getX() + k * dx, mid - src[(size_t) ((head + k) % hist)] * amp * gain);
        for (int k = hist - 1; k >= 0; --k)
            p.lineTo (stage.getX() + k * dx, mid + src[(size_t) ((head + k) % hist)] * amp * gain);
        p.closeSubPath();
        return p;
    };
    // salida (la cola) detras, como una nube violeta
    {
        auto cloud = mirrored (outHist, 1.0f);
        juce::ColourGradient cg (violetC.withAlpha (0.42f), 0, mid, violetC.withAlpha (0.0f), 0, stage.getY(), false);
        g.setGradientFill (cg); g.fillPath (cloud);
        g.setColour (violetC.withAlpha (0.10f));
        g.fillPath (mirrored (outHist, 1.12f));
    }
    // voz de entrada encima
    {
        auto wave = mirrored (level, 0.92f);
        g.setGradientFill (juce::ColourGradient (textC.withAlpha (0.30f), 0, mid, textC.withAlpha (0.06f), 0, stage.getY(), false));
        g.fillPath (wave);
        g.setColour (textC.withAlpha (0.8f));
        g.strokePath (wave, juce::PathStrokeType (1.0f));
    }
    // tramos con voz detectada
    for (int k = 0; k < hist; ++k)
        if (voiced[(size_t) ((head + k) % hist)])
        {
            g.setColour (okC.withAlpha (0.5f));
            g.fillRect (stage.getX() + k * dx, stage.getBottom() - 2.0f, dx + 0.5f, 2.0f);
        }
    // umbral adaptativo
    {
        const float thr = std::pow (dbTo01 (proc.uiThresholdDb.load()), 1.7f) * 0.92f;
        float dash[] = { 3.0f, 5.0f };
        for (float sgn : { -1.0f, 1.0f })
        {
            juce::Path tl; tl.startNewSubPath (stage.getX(), mid + sgn * thr * amp); tl.lineTo (stage.getRight(), mid + sgn * thr * amp);
            juce::Path dashed; juce::PathStrokeType (1.0f).createDashedStroke (dashed, tl, dash, 2);
            g.setColour (dimC.withAlpha (0.55f)); g.fillPath (dashed);
        }
        text (g, "umbral", juce::Rectangle<float> (stage.getRight() - 60, mid - thr * amp - 16, 60, 14).toNearestInt(), dimC, F (11.0f), juce::Justification::centredRight);
    }
    // finales detectados
    int newest = -1;
    for (int k = 0; k < hist; ++k)
        if (fired[(size_t) ((head + k) % hist)])
        {
            newest = k;
            const float px = stage.getX() + k * dx;
            g.setColour (violetC.withAlpha (0.12f)); g.fillRect (px - 5.0f, stage.getY(), 10.0f, stage.getHeight());
            g.setColour (violetC); g.fillRect (px - 0.75f, stage.getY() + 10.0f, 1.5f, stage.getHeight() - 10.0f);
            juce::Path dmd; dmd.addTriangle (px - 5.0f, stage.getY() + 2.0f, px + 5.0f, stage.getY() + 2.0f, px, stage.getY() + 9.0f);
            g.fillPath (dmd);
        }
    if (newest >= 0 && age < 75 && ! bypassed)
    {
        const float px = stage.getX() + newest * dx;
        for (int i = 0; i < 3; ++i)
        {
            const float t = juce::jlimit (0.0f, 1.0f, ((float) age - (float) i * 9.0f) / 60.0f);
            if (t <= 0.0f) continue;
            const float rr = 6.0f + t * amp * 1.1f;
            g.setColour (violetC.withAlpha ((1.0f - t) * 0.55f));
            g.drawEllipse (px - rr, mid - rr * 0.62f, rr * 2.0f, rr * 1.24f, 1.2f);
        }
    }
    g.setColour (textC.withAlpha (0.25f));
    g.drawVerticalLine ((int) stage.getRight(), stage.getY(), stage.getBottom());

    // ---- tarjeta: ultima palabra ----
    nameArea = card;
    panel (g, card, 10.0f, raisedC.withAlpha (0.45f));
    {
        auto cr = card.reduced (16.0f, 14.0f);
        caps (g, U ("Última palabra"), cr.removeFromTop (14.0f).toNearestInt(), dimC, 9.5f, juce::Justification::centredLeft);
        cr.removeFromTop (8.0f);
        auto tagR = cr.removeFromTop (16.0f);
        g.setColour (genreColour); g.fillEllipse (tagR.getX(), tagR.getCentreY() - 3.0f, 6.0f, 6.0f);
        text (g, presetTag, tagR.withTrimmedLeft (12).toNearestInt(), dimC, F (11.5f));
        text (g, presetName, cr.removeFromTop (26.0f).toNearestInt(), textC, F (19.0f, true, -0.01f));
        if (modified) text (g, "editado", cr.removeFromTop (16.0f).toNearestInt(), violetC, FM (11.5f));
        else
        {
            g.setColour (dimC); g.setFont (F (11.5f));
            g.drawFittedText (presetDesc, cr.removeFromTop (32.0f).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
        }
        auto wv = card.reduced (16.0f, 14.0f).removeFromBottom (44.0f);
        float mx = 0.0001f;
        for (auto& p : proc.engine.peaks) mx = juce::jmax (mx, p.load());
        const float pw = wv.getWidth() / (float) TailEngine::numPeaks;
        g.setColour (flash > 0 ? violetC : textC.withAlpha (0.45f));
        for (int k = 0; k < TailEngine::numPeaks; ++k)
        {
            const float v = juce::jmax (0.75f, proc.engine.peaks[(size_t) k].load() / mx * wv.getHeight() * 0.5f);
            g.fillRoundedRectangle (wv.getX() + k * pw, wv.getCentreY() - v, juce::jmax (1.0f, pw - 1.2f), v * 2, 1.0f);
        }
    }

    // ---- medidores ----
    clipLed = { meters.getCentreX() - 3.5f, meters.getY() + 2.0f, 7.0f, 7.0f };
    const bool clip = proc.clipFlag.load();
    if (clip) { g.setColour (redC.withAlpha (0.3f)); g.fillEllipse (clipLed.expanded (3)); }
    g.setColour (clip ? redC : lineC);
    g.fillEllipse (clipLed);
    auto bars = meters.withTrimmedTop (18.0f).withTrimmedBottom (16.0f);
    auto drawBar = [&] (juce::Rectangle<float> r, float lv, const char* name)
    {
        g.setColour (raisedC); g.fillRoundedRectangle (r, 2.0f);
        auto f = r.withTop (r.getBottom() - lv * r.getHeight());
        g.setGradientFill (juce::ColourGradient (violet2C, 0, r.getBottom(), violetC, 0, r.getY(), false));
        g.fillRoundedRectangle (f, 2.0f);
        if (lv > 0.95f) { g.setColour (redC); g.fillRoundedRectangle (r.withHeight (4.0f), 2.0f); }
        caps (g, name, juce::Rectangle<float> (r.getCentreX() - 12, r.getBottom() + 4, 24, 12).toNearestInt(), dimC, 8.0f);
    };
    bars = bars.withSizeKeepingCentre (30.0f, bars.getHeight());
    drawBar (bars.removeFromLeft (8.0f), inLv, "In");
    bars.removeFromLeft (14.0f);
    drawBar (bars.removeFromLeft (8.0f), outLv, "Out");

    if (bypassed)
    {
        g.setColour (bgC.withAlpha (0.55f)); g.fillRoundedRectangle (stage.expanded (4.0f), 6.0f);
        caps (g, "Bypass", stage.toNearestInt(), redC.withAlpha (0.9f), 13.0f);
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
    g.fillRoundedRectangle (r, tag.isEmpty() && desc.isEmpty() ? 6.0f : 8.0f);
    g.setColour (selected ? colour : (hover ? lineC.brighter (0.2f) : lineC.withAlpha (0.7f)));
    g.drawRoundedRectangle (r, tag.isEmpty() && desc.isEmpty() ? 6.0f : 8.0f, 1.0f);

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
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    auto c = card.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (c.translated (0, 6.0f).expanded (4.0f), 18.0f);
    panel (g, c, 14.0f, surfaceC);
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
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    auto c = card.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (c.translated (0, 6.0f).expanded (4.0f), 18.0f);
    panel (g, c, 14.0f, surfaceC);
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
namespace { constexpr int baseW = 1040, baseH = 680; }

LastBarFXEditor::LastBarFXEditor (LastBarFXProcessor& p)
    : AudioProcessorEditor (&p), proc (p), activity (p), browser (p), editor (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);
    content.painter = [this] (juce::Graphics& g) { paintContent (g); };
    content.onClick = [this] (juce::Point<int> pt) { if (presetArea.contains (pt)) openBrowser(); };

    for (auto* b : { &prevBtn, &nextBtn, &dice, &star, &undoBtn, &redoBtn, &moreBtn, &powerBtn, &abMenu })
        content.addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    prevBtn.setTooltip ("Preset anterior");
    nextBtn.setTooltip ("Preset siguiente");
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
        content.addAndMakeVisible (b);
    }
    slotA.onClick = [this] { proc.selectSlot (0); };
    slotB.onClick = [this] { proc.selectSlot (1); };
    slotA.setTooltip ("Slot A"); slotB.setTooltip ("Slot B");

    content.addAndMakeVisible (activity);
    activity.onNameClick = [this] { openBrowser(); };

    auto knob = [this] (juce::Slider& s, juce::Label& l, const juce::String& t)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        s.setMouseDragSensitivity (220);
        s.setVelocityBasedMode (false);
        s.onDragEnd = [this] { proc.commitUndo(); };
        content.addAndMakeVisible (s);
        l.setText (t, juce::dontSendNotification);   // se dibuja en paintContent
    };
    knob (amount, amountL, "Intensidad");
    knob (mix, mixL, "Mix");
    knob (tail, tailL, "Cola");
    knob (sens, sensL, "Sensibilidad");
    knob (gap, gapL, "Espera");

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
    tail.setDoubleClickReturnValue (true, 3.0);
    gap.textFromValueFunction  = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    tail.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " s"; };
    gap.getProperties().set ("showValue", true);
    tail.getProperties().set ("showValue", true);
    amount.setTooltip (U ("Cuánto efecto. El único knob que necesitas"));
    mix.setTooltip ("Volumen del efecto frente a la voz");
    sens.setTooltip (U ("Súbelo si no detecta tu voz; bájalo si dispara con ruido"));
    gap.setTooltip (U ("Silencio que cuenta como fin de frase. Súbelo si dispara a mitad de frase"));
    tail.setTooltip ("Largo de la cola del efecto");

    detect.addItemList ({ "Cada frase", "Cada 2 frases", "Cada 4 frases", "Final de verso", U ("Solo MIDI / botón") }, 1);
    detect.getProperties().set ("caption", "Modo");
    detect.setTooltip (U ("Cuándo dispara el efecto"));
    content.addAndMakeVisible (detect);
    detectA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (vts, "detect", detect);

    duck.setButtonText ("Duck");
    duck.setTooltip ("Baja la cola cuando vuelve la voz");
    smart.setButtonText ("Smart");
    smart.setTooltip (U ("Smart Mix: iguala el volumen entre presets y protege contra clipping"));
    for (auto* t : { &duck, &smart }) { content.addAndMakeVisible (t); t->onClick = [this] { proc.commitUndo(); }; }
    detect.onChange = [this] { proc.commitUndo(); };
    duckA  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, "duck", duck);
    smartA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (vts, "smart", smart);

    editBtn.setTooltip (U ("Todos los parámetros del preset"));
    editBtn.onClick = [this] { editor.setBounds (content.getLocalBounds()); editor.setVisible (true); editor.toFront (false); };
    content.addAndMakeVisible (editBtn);

    fireBtn.setButtonText ("Disparar");
    fireBtn.getProperties().set ("primary", true);
    fireBtn.setTooltip (U ("Dispara en la palabra que suena ahora (también con cualquier nota MIDI)"));
    fireBtn.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("fire")) prm->setValueNotifyingHost (1.0f);
        fireRelease = 4;
    };
    content.addAndMakeVisible (fireBtn);

    browser.onPreset = [this] (const juce::String& k) { proc.applyPreset (k); browser.refresh(); };
    browser.onClose  = [this] { browser.setVisible (false); };
    content.addChildComponent (browser);
    editor.onClose = [this] { editor.setVisible (false); };
    content.addChildComponent (editor);

    layout();
    // ventana escalable (mantiene proporcion): 70 % a 160 %
    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.7), (int) (baseH * 0.7), (int) (baseW * 1.6), (int) (baseH * 1.6));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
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

void LastBarFXEditor::mouseUp (const juce::MouseEvent&) {}

void LastBarFXEditor::openBrowser()
{
    browser.setBounds (content.getLocalBounds());
    browser.showFor (proc.getCurrentPreset());
    browser.setVisible (true);
    browser.toFront (false);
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
        activity.presetName = pr != nullptr ? pr->name : juce::String();
        activity.presetTag  = pr == nullptr ? juce::String()
                            : (pr->genres.isEmpty() ? juce::String ("Mis presets") : pr->genres[0]) + U (" · ") + positionName (pr->position);
        activity.presetDesc = pr != nullptr ? pr->autoDescription() : juce::String();
        activity.modified   = modified;
        activity.genreColour = getGenreColour (pr != nullptr && pr->genres.size() > 0 ? pr->genres[0] : juce::String());
        content.repaint();
    }
    star.on = proc.presets.isFavourite (key);
    undoBtn.setEnabled (proc.undo.canUndo());
    redoBtn.setEnabled (proc.undo.canRedo());
    powerBtn.on = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    slotA.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
    powerBtn.repaint(); star.repaint();

    // el boton DISPARAR respira un instante cuando se detecta un final
    const int trig = proc.uiTriggerCount.load();
    if (trig != lastTrigSeen) { lastTrigSeen = trig; fireFlash = 1.0f; }
    if (fireFlash > 0.0f)
    {
        fireFlash = juce::jmax (0.0f, fireFlash - 0.06f);
        fireBtn.getProperties().set ("flash", fireFlash);
        fireBtn.repaint();
    }

    static const juce::StringArray tipList {
        U ("Pon el plugin en la pista del mixer que tiene solo la voz"),
        U ("Intensidad es el único knob que necesitas"),
        U ("Toca el nombre del preset para abrir Genre DNA"),
        U ("El dado es Random Magic"),
        U ("Si no detecta tu voz, sube Sensibilidad"),
        U ("Si dispara a mitad de frase, sube Espera"),
        U ("A / B guarda dos versiones para comparar"),
        U ("En modo MIDI, pon una nota sobre la última palabra"),
    };
    if (++tipTicks > 30 * 9) { tipTicks = 0; tipIndex = (tipIndex + 1) % tipList.size(); }
    activity.tip = tipList[tipIndex];
    activity.tick();
}

void LastBarFXEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgC);
}

void LastBarFXEditor::paintContent (juce::Graphics& g)
{
    g.fillAll (bgC);
    // luz ambiente muy suave detras del visualizador
    g.setGradientFill (juce::ColourGradient (violetC.withAlpha (0.06f), baseW * 0.5f, 220.0f, violetC.withAlpha (0.0f), baseW * 0.5f + 520.0f, 220.0f, true));
    g.fillRect (0, 0, baseW, baseH);

    // marca
    {
        g.setFont (F (15.0f, true, 0.16f));
        g.setColour (textC);
        g.drawText ("LUDDY", 24, 18, 120, 18, juce::Justification::centredLeft);
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "LUDDY");
        g.setColour (violetC);
        g.drawText ("EN VIVO", 24 + (int) w + 7, 18, 90, 18, juce::Justification::centredLeft);
        text (g, "Deteccion automatica de finales", { 24, 37, 200, 14 }, dimC, F (11.0f));
    }

    // navegador de presets
    {
        auto pa = presetArea.toFloat();
        panel (g, pa, 8.0f, surfaceC);
        auto inner = presetArea.reduced (44, 0);
        if (auto* pr = proc.getCurrentPreset())
        {
            g.setFont (F (15.0f, true));
            const juce::String name = pr->name;
            const float nw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name);
            const juce::String tag = activity.presetTag;
            g.setFont (F (12.0f));
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag);
            const float total = nw + 14.0f + tw + 18.0f;
            float x = inner.getCentreX() - total * 0.5f;
            g.setColour (activity.genreColour);
            g.fillEllipse (x, inner.getCentreY() - 3.0f, 6.0f, 6.0f);
            x += 14.0f;
            text (g, name, juce::Rectangle<float> (x, (float) inner.getY(), nw + 4, (float) inner.getHeight()).toNearestInt(), textC, F (15.0f, true));
            x += nw + 12.0f;
            text (g, tag, juce::Rectangle<float> (x, (float) inner.getY(), tw + 4, (float) inner.getHeight()).toNearestInt(), dimC, F (12.0f));
            x += tw + 8.0f;
            if (shownModified) { g.setColour (violetC); g.fillEllipse (x, inner.getCentreY() - 2.5f, 5.0f, 5.0f); }
        }
    }

    // grupos de controles
    for (auto* grp : { &detectGroup, &outputGroup })
        panel (g, grp->toFloat(), 12.0f, surfaceC);
    caps (g, U ("DETECCIÓN"), { detectGroup.getX() + 20, detectGroup.getY() + 16, 200, 14 }, dimC, 10.0f, juce::Justification::centredLeft);
    caps (g, "Salida", { outputGroup.getX() + 20, outputGroup.getY() + 16, 200, 14 }, dimC, 10.0f, juce::Justification::centredLeft);
    for (auto* l : { &sensL, &gapL, &mixL, &tailL })
        text (g, l->getText(), l->getBounds(), textC.withAlpha (0.82f), FM (13.0f), juce::Justification::centred);
    caps (g, amountL.getText(), amountL.getBounds(), textC, 12.0f);

    // barra inferior
    g.setColour (lineC);
    g.drawHorizontalLine (footerY, 24.0f, (float) baseW - 24.0f);
}

void LastBarFXEditor::layout()
{
    const int W = baseW;
    // cabecera
    presetArea = { 196, 14, 420, 40 };
    prevBtn.setBounds (presetArea.getX() + 4, presetArea.getY() + 4, 32, 32);
    nextBtn.setBounds (presetArea.getRight() - 36, presetArea.getY() + 4, 32, 32);
    int x = W - 24;
    auto placeR = [&x] (juce::Component& c, int w, int y = 16, int h = 36) { x -= w; c.setBounds (x, y, w, h); x -= 4; };
    placeR (powerBtn, 36); x -= 10;
    placeR (moreBtn, 36); placeR (dice, 36); placeR (star, 36); x -= 10;
    placeR (abMenu, 32);
    placeR (slotB, 32, 19, 30); x += 2; placeR (slotA, 32, 19, 30); x -= 10;
    placeR (redoBtn, 32); placeR (undoBtn, 32);

    // visualizador
    activity.setBounds (24, 70, W - 48, 300);

    // controles
    detectGroup = { 24, 386, 330, 204 };
    outputGroup = { W - 24 - 330, 386, 330, 204 };
    auto knobIn = [] (juce::Rectangle<int> grp, juce::Slider& s, juce::Label& l, int col)
    {
        const int cx = grp.getX() + (col == 0 ? 96 : 234);
        l.setBounds (cx - 70, grp.getY() + 44, 140, 18);
        s.setBounds (cx - 52, grp.getY() + 68, 104, 104 + 24);
    };
    knobIn (detectGroup, sens, sensL, 0);
    knobIn (detectGroup, gap,  gapL,  1);
    knobIn (outputGroup, mix,  mixL,  0);
    knobIn (outputGroup, tail, tailL, 1);
    amount.setBounds (W / 2 - 104, 382, 208, 196);
    amountL.setBounds (W / 2 - 100, 576, 200, 16);

    // barra inferior
    footerY = 604;
    detect.setBounds (24, 618, 232, 42);
    duck.setBounds (268, 618, 100, 42);
    smart.setBounds (376, 618, 104, 42);
    editBtn.setBounds (488, 618, 100, 42);
    fireBtn.setBounds (W - 24 - 196, 617, 196, 44);

    if (browser.isVisible()) browser.setBounds (content.getLocalBounds());
    if (editor.isVisible())  editor.setBounds (content.getLocalBounds());
}

void LastBarFXEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
}
