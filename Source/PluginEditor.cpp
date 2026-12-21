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
    // ---------- estilo hardware (metal cepillado + pantalla de vidrio) ----------
    const juce::Colour inkC      { 0xff22103d };   // tinta de la pantalla
    const juce::Colour lcdBgC    { 0xff17131f };   // ventanitas LCD
    const juce::Colour lcdTextC  { 0xffdcc6ff };
    const juce::Colour engraveC  { 0xff3a3d45 };   // texto grabado en el metal
    const juce::Colour purpleC   { 0xffa35cff };

    juce::Image makeBrushedMetal (int w, int h)
    {
        juce::Image img (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), false);
        juce::Random rnd (1234);
        juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
        float rowDrift = 0.0f;
        for (int y = 0; y < h; ++y)
        {
            rowDrift = rowDrift * 0.82f + (rnd.nextFloat() - 0.5f) * 0.045f;
            const float t = (float) y / (float) juce::jmax (1, h - 1);
            const float shade = 0.86f - 0.16f * t;            // mas claro arriba
            float streak = 0.0f;
            for (int x = 0; x < w; ++x)
            {
                streak = streak * 0.985f + (rnd.nextFloat() - 0.5f) * 0.012f;   // vetas horizontales largas
                const float v = juce::jlimit (0.0f, 1.0f, shade + rowDrift + streak + (rnd.nextFloat() - 0.5f) * 0.035f);
                d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (v * 0.965f, v * 0.975f, v, 1.0f));
            }
        }
        return img;
    }

    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r - 1.0f, c.y - r + 0.5f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
        juce::ColourGradient gr (juce::Colour (0xfff2f3f6), c.x - r * 0.45f, c.y - r * 0.5f,
                                 juce::Colour (0xff6f747c), c.x + r, c.y + r, true);
        g.setGradientFill (gr);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff4d5058));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
        const float dx = std::cos (angle) * r * 0.72f, dy = std::sin (angle) * r * 0.72f;
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawLine (c.x - dx, c.y - dy + 0.8f, c.x + dx, c.y + dy + 0.8f, 1.0f);
        g.setColour (juce::Colour (0xff2c2e33));
        g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, 1.7f);
    }

    void engraved (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, float h,
                   juce::Justification j = juce::Justification::centred, float kern = 0.2f)
    {
        g.setFont (F (h, true, kern));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (t, r.translated (0, 1), j, false);
        g.setColour (engraveC);
        g.drawText (t, r, j, false);
    }

    // marco metalico biselado con hueco para un vidrio (o un panel)
    void drawBezel (juce::Graphics& g, juce::Rectangle<float> r, float rad, float lip)
    {
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.07f));
            g.fillRoundedRectangle (r.translated (0, (float) i * 1.2f).expanded ((float) i), rad + (float) i);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e6ea), 0, r.getY(), juce::Colour (0xff8a8f97), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colour (0xff5b5f67));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.drawRoundedRectangle (r.reduced (1.5f), rad - 1.0f, 0.8f);
        // hueco (sombra interior)
        auto hole = r.reduced (lip);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d4047), 0, hole.getY(), juce::Colour (0xffc9ccd2), 0, hole.getBottom(), false));
        g.fillRoundedRectangle (hole.expanded (2.0f), rad - lip * 0.5f + 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.fillRoundedRectangle (hole, rad - lip * 0.5f);
    }

    void drawMetalCap (juce::Graphics& g, juce::Rectangle<float> r, float rad, bool over, bool down)
    {
        g.setColour (juce::Colours::black.withAlpha (down ? 0.2f : 0.35f));
        g.fillRoundedRectangle (r.translated (0, down ? 0.6f : 1.6f), rad);
        juce::ColourGradient gr (juce::Colour (down ? 0xffb9bdc4 : 0xfff1f2f5), 0, r.getY(),
                                 juce::Colour (down ? 0xffdfe1e5 : 0xffa8adb5), 0, r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, rad);
        if (over && ! down) { g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (r, rad); }
        g.setColour (juce::Colour (0xff5c6068));
        g.drawRoundedRectangle (r, rad, 0.9f);
        if (! down)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
            g.drawRoundedRectangle (r.reduced (1.3f), rad - 1.3f, 0.9f);
        }
    }

    void drawPurpleGlass (juce::Graphics& g, juce::Rectangle<float> r, float rad, bool over, bool down)
    {
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (purpleC.withAlpha (0.07f * (over ? 1.6f : 1.0f)));
            g.fillRoundedRectangle (r.expanded ((float) i * 2.0f), rad + (float) i * 2.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (down ? 0xffa56df0 : 0xffd0a6ff), 0, r.getY(),
                                                 juce::Colour (down ? 0xff6a2bd0 : 0xff7a35e8), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        auto gloss = r.reduced (3.0f).withHeight (r.getHeight() * 0.45f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (down ? 0.15f : 0.42f), 0, gloss.getY(),
                                                 juce::Colours::white.withAlpha (0.04f), 0, gloss.getBottom(), false));
        g.fillRoundedRectangle (gloss, rad - 3.0f);
        g.setColour (juce::Colour (0xff3f1680));
        g.drawRoundedRectangle (r, rad, 1.0f);
    }

    void drawLcdBox (juce::Graphics& g, juce::Rectangle<float> r, float rad)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0, 1.0f), rad);
        g.setColour (lcdBgC);
        g.fillRoundedRectangle (r, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 6.0f, false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (r, rad, 0.8f);
    }

    bool isMetal (const juce::Component& c) { return (bool) c.getProperties()["metal"]; }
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
    auto full = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const bool big = w > 140;
    auto valueBox = full.removeFromBottom (26.0f).withSizeKeepingCentre (big ? 96.0f : 70.0f, 22.0f).translated (0, 2.0f);
    const float side = juce::jmin (full.getWidth(), full.getHeight());
    const auto c = full.getCentre();
    const float R = side * 0.5f - 3.0f;
    const float ang = a0 + pos * (a1 - a0);

    // anillo de luz (ranura + arco morado)
    const float ringR = R - 3.0f, ringT = big ? 6.0f : 5.0f;
    juce::Path groove; groove.addCentredArc (c.x, c.y, ringR, ringR, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.strokePath (groove, juce::PathStrokeType (ringT + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0, 1.0f));
    g.setColour (juce::Colour (0xff24252b));
    g.strokePath (groove, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (pos > 0.002f)
    {
        juce::Path arc; arc.addCentredArc (c.x, c.y, ringR, ringR, 0, a0, ang, true);
        g.setColour (purpleC.withAlpha (0.22f));
        g.strokePath (arc, juce::PathStrokeType (ringT + 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (purpleC.withAlpha (0.55f));
        g.strokePath (arc, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffe2ccff));
        g.strokePath (arc, juce::PathStrokeType (ringT * 0.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // cuerpo del knob
    const float kr = R * (big ? 0.80f : 0.76f);
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        const float e = kr + (float) i * 1.4f;
        g.fillEllipse (c.x - e, c.y - e + 2.0f + (float) i, e * 2.0f, e * 2.0f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d55), c.x, c.y - kr, juce::Colour (0xff121317), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    const int knurls = big ? 96 : 64;
    for (int i = 0; i < knurls; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) knurls + ang;
        const float lit = 0.5f + 0.5f * std::cos (a + 0.8f);      // luz arriba-izquierda
        g.setColour (i % 2 == 0 ? juce::Colours::white.withAlpha (0.05f + 0.22f * lit) : juce::Colours::black.withAlpha (0.35f));
        g.drawLine (c.x + std::sin (a) * kr * 0.87f, c.y - std::cos (a) * kr * 0.87f,
                    c.x + std::sin (a) * kr * 0.99f, c.y - std::cos (a) * kr * 0.99f, 1.1f);
    }

    // tapa de aluminio torneado
    const float cr = kr * 0.84f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), c.x - cr * 0.35f, c.y - cr * 0.45f,
                                             juce::Colour (0xff8b9098), c.x + cr * 0.7f, c.y + cr * 0.9f, true));
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    {   // brillo conico (anisotropico) fijo respecto a la luz
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path disc; disc.addEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
        g.reduceClipRegion (disc);
        for (int k = 0; k < 4; ++k)
        {
            const float mid = -0.9f + (float) k * juce::MathConstants<float>::halfPi;
            juce::Path wedge; wedge.addPieSegment (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, mid - 0.32f, mid + 0.32f, 0.0f);
            g.setColour (k % 2 == 0 ? juce::Colours::white.withAlpha (0.24f) : juce::Colours::black.withAlpha (0.06f));
            g.fillPath (wedge);
        }
        for (float rr = 3.0f; rr < cr; rr += 2.2f)
        {
            g.setColour (((int) rr) % 2 == 0 ? juce::Colours::white.withAlpha (0.05f) : juce::Colours::black.withAlpha (0.035f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        }
    }
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);
    juce::Path rim; rim.addCentredArc (c.x, c.y, cr - 1.0f, cr - 1.0f, 0, -1.9f, 0.9f, true);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.strokePath (rim, juce::PathStrokeType (1.0f));

    // indicador morado
    const float i0 = cr * 0.28f, i1 = cr * 0.88f;
    juce::Line<float> ind (c.x + std::sin (ang) * i0, c.y - std::cos (ang) * i0, c.x + std::sin (ang) * i1, c.y - std::cos (ang) * i1);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine (ind.withShortenedStart (0).getStart().x, ind.getStart().y + 1.0f, ind.getEnd().x, ind.getEnd().y + 1.0f, big ? 4.0f : 3.2f);
    g.setColour (purpleC.withAlpha (0.35f));
    g.drawLine (ind, big ? 7.0f : 5.5f);
    g.setColour (juce::Colour (0xff9b4cff));
    g.drawLine (ind, big ? 3.6f : 2.8f);
    g.setColour (juce::Colour (0xffe7d6ff));
    g.drawLine (ind, 1.0f);

    // valor en una ventanita LCD
    drawLcdBox (g, valueBox, 5.0f);
    const int pct = juce::roundToInt (s.valueToProportionOfLength (s.getValue()) * 100.0);
    const juce::String txt = s.getProperties()["showValue"] ? s.getTextFromValue (s.getValue()) : juce::String (pct) + " %";
    g.setColour (lcdTextC);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), big ? 14.5f : 12.5f, juce::Font::bold)));
    g.drawText (txt, valueBox, juce::Justification::centred);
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
        drawPurpleGlass (g, r.reduced (3.0f), (r.getHeight() - 6.0f) * 0.5f, over, down);
        return;
    }
    if (isMetal (b))
    {
        if (b.getToggleState()) { drawPurpleGlass (g, r.reduced (1.0f), rad - 1.0f, over, down); return; }
        drawMetalCap (g, r.reduced (0.5f, 1.0f), rad - 1.0f, over, down);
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
    if (primary)
    {
        caps (g, b.getButtonText(), b.getLocalBounds().translated (0, 1), juce::Colour (0xff3a1373).withAlpha (0.6f), 13.0f);
        caps (g, b.getButtonText(), b.getLocalBounds(), juce::Colours::white, 13.0f);
        return;
    }
    if (isMetal (b))
    {
        if (b.getToggleState()) { caps (g, b.getButtonText(), b.getLocalBounds(), juce::Colours::white, 10.5f); return; }
        caps (g, b.getButtonText(), b.getLocalBounds().translated (0, 1), juce::Colours::white.withAlpha (0.6f), 10.5f);
        caps (g, b.getButtonText(), b.getLocalBounds(), b.isEnabled() ? engraveC : engraveC.withAlpha (0.4f), 10.5f);
        return;
    }
    caps (g, b.getButtonText(), b.getLocalBounds(), b.isEnabled() ? textC : faintC, 10.5f);
}

void MinimalLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float rad = r.getHeight() * 0.5f;
    if (isMetal (b))
    {
        drawMetalCap (g, r.reduced (0.5f, 1.0f), rad - 1.0f, over, down);
        const float d = 8.0f;
        const juce::Point<float> lc (r.getX() + 18.0f, r.getCentreY());
        if (on)
        {
            g.setColour (purpleC.withAlpha (0.35f)); g.fillEllipse (lc.x - d, lc.y - d, d * 2, d * 2);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0e2ff), lc.x - 1, lc.y - 2, juce::Colour (0xff8a3cf5), lc.x + d / 2, lc.y + d / 2, true));
        }
        else
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6d75), lc.x - 1, lc.y - 2, juce::Colour (0xff2a2c31), lc.x + d / 2, lc.y + d / 2, true));
        g.fillEllipse (lc.x - d / 2, lc.y - d / 2, d, d);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (lc.x - d / 2, lc.y - d / 2, d, d, 0.7f);
        auto tr = b.getLocalBounds().withTrimmedLeft (22);
        caps (g, b.getButtonText(), tr.translated (0, 1), juce::Colours::white.withAlpha (0.6f), 10.5f);
        caps (g, b.getButtonText(), tr, engraveC, 10.5f);
        return;
    }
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
    juce::Colour chevC = dimC;
    if (isMetal (box))
    {
        drawLcdBox (g, r.reduced (0, 1.0f), 8.0f);
        chevC = lcdTextC;
    }
    else
    {
        g.setColour (box.isMouseOver (true) ? lineC.brighter (0.15f) : lineC);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    }
    juce::Path chev;
    const float cx = (float) w - 20.0f, cy = h * 0.5f;
    chev.startNewSubPath (cx - 4, cy - 2); chev.lineTo (cx, cy + 2); chev.lineTo (cx + 4, cy - 2);
    g.setColour (chevC);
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
    auto c = on ? (kind == star ? juce::Colour (0xffffd75e) : (kind == power ? juce::Colour (0xffff3b5c) : textC)) : (over ? textC : juce::Colour (0xffa9a6b8));
    if (! ink.isTransparent()) c = over ? ink : ink.withAlpha (0.7f);
    if (! isEnabled()) c = ink.isTransparent() ? faintC : ink.withAlpha (0.25f);
    if ((over || down) && isEnabled())
    {
        g.setColour (ink.isTransparent() ? lineC.withAlpha (down ? 1.0f : 0.6f) : ink.withAlpha (down ? 0.18f : 0.10f));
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
    if (clipLed.expanded (6).contains (e.position)) { proc.clipFlag.store (false); return; }
    if (nameArea.contains (e.position) && onNameClick) onNameClick();
}

void ActivityDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float rad = 14.0f;
    const bool bypassed = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;

    // ---- vidrio morado iluminado por detras ----
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfaeff), 0, b.getY(), juce::Colour (0xff7d42e2), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, rad);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), b.getCentreX(), b.getY() + b.getHeight() * 0.35f,
                                             juce::Colours::white.withAlpha (0.0f), b.getCentreX() + b.getWidth() * 0.55f, b.getY() + b.getHeight() * 0.35f, true));
    g.fillRoundedRectangle (b, rad);
    g.setColour (juce::Colours::black.withAlpha (0.035f));
    for (float yy = b.getY() + 1.0f; yy < b.getBottom(); yy += 3.0f) g.fillRect (b.getX(), yy, b.getWidth(), 1.0f);

    // ---- contenido ----
    const float w = b.getWidth(), h = b.getHeight();
    auto header = juce::Rectangle<float> (22.0f, 12.0f, w - 44.0f, 16.0f);
    juce::String status; juce::Colour led = inkC.withAlpha (0.35f);
    if (bypassed)                     { status = "Bypass"; led = juce::Colour (0xffff3b5c); }
    else if (flash > 0)               { status = U ("Última palabra  ·  ") + presetName; led = juce::Colours::white; }
    else if (proc.uiArmed.load())     { status = U ("Armado  ·  dispara al terminar la palabra"); led = juce::Colour (0xffffe066); }
    else if (proc.uiVoiced.load())    { status = "Voz detectada"; led = juce::Colour (0xff6dffb0); }
    else                              { status = "Escuchando"; }
    g.setColour (led.withAlpha (0.45f)); g.fillEllipse (header.getX() - 3, header.getCentreY() - 6, 12, 12);
    g.setColour (led); g.fillEllipse (header.getX(), header.getCentreY() - 3, 6, 6);
    caps (g, status, header.withTrimmedLeft (14).toNearestInt(), inkC, 10.5f, juce::Justification::centredLeft);
    g.setColour (inkC.withAlpha (0.55f));
    g.setFont (F (11.5f));
    g.drawText (tip, header.toNearestInt(), juce::Justification::centredRight);

    // nombre del preset
    nameArea = { w * 0.5f - 230.0f, 30.0f, 460.0f, 76.0f };
    {
        auto na = nameArea.toNearestInt();
        auto tagR = na.withHeight (14);
        g.setFont (F (10.0f, true, 0.18f));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), presetTag.toUpperCase()) + 26.0f;
        auto chip = tagR.toFloat().withSizeKeepingCentre (tw, 16.0f);
        g.setColour (inkC.withAlpha (0.12f)); g.fillRoundedRectangle (chip, 8.0f);
        g.setColour (genreColour); g.fillEllipse (chip.getX() + 8, chip.getCentreY() - 3, 6, 6);
        caps (g, presetTag, chip.withTrimmedLeft (10).toNearestInt(), inkC.withAlpha (0.8f), 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (F (34.0f, true));
        g.drawText (presetName, na.withTrimmedTop (16).withHeight (42).translated (0, 1), juce::Justification::centred);
        g.setColour (inkC);
        g.drawText (presetName, na.withTrimmedTop (16).withHeight (42), juce::Justification::centred);
        if (modified) caps (g, "editado", na.withTrimmedTop (59).withHeight (14), inkC.withAlpha (0.7f), 9.0f);
        else { g.setColour (inkC.withAlpha (0.62f)); g.setFont (F (11.5f)); g.drawText (presetDesc, na.withTrimmedTop (58).withHeight (16), juce::Justification::centred); }
    }

    auto lower = juce::Rectangle<float> (22.0f, 114.0f, w - 44.0f, h - 114.0f - 12.0f);
    auto meters = lower.removeFromRight (34.0f);
    lower.removeFromRight (16.0f);
    auto footer = lower.removeFromBottom (26.0f);
    lower.removeFromBottom (8.0f);
    auto graph = lower;

    g.setColour (inkC.withAlpha (0.10f));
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
    g.setGradientFill (juce::ColourGradient (inkC.withAlpha (0.38f), 0, graph.getY(), inkC.withAlpha (0.05f), 0, graph.getBottom(), false));
    g.fillPath (area1);
    g.setColour (inkC.withAlpha (0.85f));
    g.strokePath (line1, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

    for (int k = 0; k < hist; ++k)
        if (fired[(size_t) ((head + k) % hist)])
        {
            const float px = graph.getX() + k * dx;
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (px - 6.0f, graph.getY(), 12.0f, graph.getHeight());
            g.setColour (juce::Colours::white);
            g.fillRect (px - 1.0f, graph.getY(), 2.0f, graph.getHeight());
            g.fillEllipse (px - 4.5f, graph.getY() - 4.5f, 9.0f, 9.0f);
        }

    const float thr = juce::jlimit (0.0f, 1.0f, (proc.uiThresholdDb.load() + 70.0f) / 70.0f);
    const float ty = graph.getBottom() - thr * graph.getHeight();
    float dash[] = { 4.0f, 5.0f };
    juce::Path tl; tl.startNewSubPath (graph.getX(), ty); tl.lineTo (graph.getRight(), ty);
    juce::Path dashed; juce::PathStrokeType (1.0f).createDashedStroke (dashed, tl, dash, 2);
    g.setColour (inkC.withAlpha (0.6f));
    g.fillPath (dashed);
    caps (g, U ("DETECCIÓN"), juce::Rectangle<float> (graph.getRight() - 90, ty - 15, 90, 12).toNearestInt(), inkC.withAlpha (0.65f), 9.0f, juce::Justification::right);

    auto smartTxt = footer.removeFromRight (150.0f);
    if (proc.apvts.getRawParameterValue ("smart")->load() > 0.5f)
    {
        const float c = proc.loudCompDb.load();
        caps (g, "Smart mix  " + juce::String (c >= 0 ? "+" : "") + juce::String (c, 1) + " dB", smartTxt.toNearestInt(), inkC.withAlpha (0.7f), 9.0f, juce::Justification::centredRight);
    }
    caps (g, U ("ÚLTIMA PALABRA"), footer.removeFromLeft (120.0f).toNearestInt(), inkC.withAlpha (0.7f), 9.5f, juce::Justification::centredLeft);
    float mx = 0.0001f;
    for (auto& p : proc.engine.peaks) mx = juce::jmax (mx, p.load());
    const float pw = footer.getWidth() / (float) TailEngine::numPeaks;
    g.setColour (flash > 0 ? juce::Colours::white : inkC.withAlpha (0.55f));
    for (int k = 0; k < TailEngine::numPeaks; ++k)
    {
        const float v = juce::jmax (0.75f, proc.engine.peaks[(size_t) k].load() / mx * footer.getHeight() * 0.5f);
        g.fillRoundedRectangle (footer.getX() + k * pw, footer.getCentreY() - v, juce::jmax (1.0f, pw - 1.5f), v * 2, 1.0f);
    }

    clipLed = { meters.getCentreX() - 4.0f, meters.getY(), 8.0f, 8.0f };
    const bool clip = proc.clipFlag.load();
    if (clip) { g.setColour (juce::Colour (0xffff3b5c).withAlpha (0.4f)); g.fillEllipse (clipLed.expanded (4)); }
    g.setColour (clip ? juce::Colour (0xffff3b5c) : inkC.withAlpha (0.25f));
    g.fillEllipse (clipLed);
    auto bars = meters.withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto drawBar = [&] (juce::Rectangle<float> r, float lv, const char* name)
    {
        g.setColour (inkC.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 2.0f);
        const float hh = lv * r.getHeight();
        g.setColour (lv > 0.95f ? juce::Colour (0xffff3b5c) : inkC.withAlpha (0.8f));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - hh), 2.0f);
        caps (g, name, juce::Rectangle<float> (r.getCentreX() - 14, r.getBottom() + 2, 28, 12).toNearestInt(), inkC.withAlpha (0.6f), 8.0f);
    };
    drawBar (bars.removeFromLeft (12.0f), inLv, "In");
    bars.removeFromLeft (10.0f);
    drawBar (bars.removeFromLeft (12.0f), outLv, "Out");

    if (bypassed) { g.setColour (juce::Colours::black.withAlpha (0.38f)); g.fillRoundedRectangle (b, rad); }
    if (flash > 0) { g.setColour (juce::Colours::white.withAlpha (flash / 30.0f * 0.18f)); g.fillRoundedRectangle (b, rad); }

    // ---- reflejo del vidrio y sombra interior ----
    {
        juce::Path gloss;
        gloss.startNewSubPath (b.getX(), b.getY());
        gloss.lineTo (b.getX() + w * 0.62f, b.getY());
        gloss.quadraticTo (b.getX() + w * 0.38f, b.getY() + h * 0.30f, b.getX(), b.getY() + h * 0.42f);
        gloss.closeSubPath();
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clipP; clipP.addRoundedRectangle (b, rad);
        g.reduceClipRegion (clipP);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), b.getX(), b.getY(), juce::Colours::white.withAlpha (0.0f), b.getX() + w * 0.35f, b.getY() + h * 0.3f, false));
        g.fillPath (gloss);
    }
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colour (0xff1a0838).withAlpha (0.16f - i * 0.025f));
        g.drawRoundedRectangle (b.reduced ((float) i + 0.5f), rad - (float) i, 1.0f);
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
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    auto c = card.toFloat();
    drawBezel (g, c, 22.0f, 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1922), 0, c.getY(), juce::Colour (0xff0e0d13), 0, c.getBottom(), false));
    g.fillRoundedRectangle (c.reduced (8.0f), 16.0f);
    for (auto pt : { c.getTopLeft(), c.getTopRight(), c.getBottomLeft(), c.getBottomRight() })
        drawScrew (g, pt + juce::Point<float> (pt.x < c.getCentreX() ? 9.0f : -9.0f, pt.y < c.getCentreY() ? 9.0f : -9.0f), 3.0f, pt.x * 0.01f);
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
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    auto c = card.toFloat();
    drawBezel (g, c, 22.0f, 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1922), 0, c.getY(), juce::Colour (0xff0e0d13), 0, c.getBottom(), false));
    g.fillRoundedRectangle (c.reduced (8.0f), 16.0f);
    for (auto pt : { c.getTopLeft(), c.getTopRight(), c.getBottomLeft(), c.getBottomRight() })
        drawScrew (g, pt + juce::Point<float> (pt.x < c.getCentreX() ? 9.0f : -9.0f, pt.y < c.getCentreY() ? 9.0f : -9.0f), 3.0f, pt.x * 0.01f);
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
    activity.onNameClick = [this] { openBrowser(); };
    prevBtn.ink = nextBtn.ink = inkC;
    prevBtn.toFront (false); nextBtn.toFront (false);
    for (juce::Component* c : { (juce::Component*) &slotA, (juce::Component*) &slotB, (juce::Component*) &duck, (juce::Component*) &smart,
                                (juce::Component*) &editBtn, (juce::Component*) &detect })
        c->getProperties().set ("metal", true);
    detect.setColour (juce::ComboBox::textColourId, lcdTextC);

    auto knob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        s.setMouseDragSensitivity (220);
        s.onDragEnd = [this] { proc.commitUndo(); };
        addAndMakeVisible (s);
        l.setText (text, juce::dontSendNotification);   // se dibuja grabada en el metal (paint)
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

    setSize (1000, 690);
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
        activity.presetTag  = pr == nullptr ? juce::String()
                            : (pr->genres.isEmpty() ? juce::String ("Mis presets") : pr->genres.joinIntoString (" · ")) + "   " + positionName (pr->position) + " phrase";
        activity.presetDesc = pr != nullptr ? pr->autoDescription() : juce::String();
        activity.modified   = modified;
        activity.genreColour = getGenreColour (pr != nullptr && pr->genres.size() > 0 ? pr->genres[0] : juce::String());
        accent = purpleC;
        lnf.accent = accent;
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
    const auto W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (juce::Colour (0xff0b0a0f));
    g.setGradientFill (juce::ColourGradient (purpleC.withAlpha (0.25f), W * 0.5f, H * 0.35f, purpleC.withAlpha (0.0f), W * 0.5f + W * 0.7f, H * 0.35f, true));
    g.fillRect (getLocalBounds());

    // chasis de metal cepillado
    auto chassis = getLocalBounds().toFloat().reduced (10.0f);
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillRoundedRectangle (chassis.translated (0, (float) i * 1.5f).expanded ((float) i * 0.8f), 28.0f + (float) i);
    }
    if (metalImg.getWidth() != (int) chassis.getWidth() || metalImg.getHeight() != (int) chassis.getHeight())
        metalImg = makeBrushedMetal ((int) chassis.getWidth(), (int) chassis.getHeight());
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path cp; cp.addRoundedRectangle (chassis, 28.0f);
        g.reduceClipRegion (cp);
        g.setOpacity (1.0f);   // drawImage usa la opacidad del ultimo color
        g.drawImageAt (metalImg, (int) chassis.getX(), (int) chassis.getY());
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), chassis.getX() + 60, chassis.getY() + 20,
                                                 juce::Colours::white.withAlpha (0.0f), chassis.getX() + 520, chassis.getY() + 320, true));
        g.fillRect (chassis);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, W * 0.5f, H * 0.45f, juce::Colours::black.withAlpha (0.22f), 0, 0, true));
        g.fillRect (chassis);
    }
    g.setColour (juce::Colour (0xff3a3d44));
    g.drawRoundedRectangle (chassis, 28.0f, 1.4f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f), 0, chassis.getY(), juce::Colours::white.withAlpha (0.05f), 0, chassis.getBottom(), false));
    g.drawRoundedRectangle (chassis.reduced (1.5f), 26.5f, 1.0f);

    drawScrew (g, { 30.0f, 30.0f }, 6.0f, 0.6f);
    drawScrew (g, { W - 30.0f, 30.0f }, 6.0f, 2.1f);
    drawScrew (g, { 30.0f, H - 30.0f }, 6.0f, 1.2f);
    drawScrew (g, { W - 30.0f, H - 30.0f }, 6.0f, -0.4f);

    // barra superior de aluminio anodizado oscuro
    auto bar = topBar.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.fillRoundedRectangle (bar.translated (0, 1.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1d22), 0, bar.getY(), juce::Colour (0xff2e3037), 0, bar.getBottom(), false));
    g.fillRoundedRectangle (bar, 12.0f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (bar, 12.0f, 1.0f);
    g.setColour (juce::Colours::white);
    g.setFont (F (13.0f, true, 0.42f));
    g.drawText ("LAST BAR FX", topBar.withTrimmedLeft (20).withWidth (150), juce::Justification::centredLeft);
    g.setColour (purpleC.brighter (0.4f));
    g.fillEllipse (bar.getX() + 10.0f, bar.getCentreY() - 2.5f, 5.0f, 5.0f);

    // bisel de la pantalla
    drawBezel (g, screenBezel.toFloat(), 24.0f, 14.0f);
    auto sb = screenBezel.toFloat();
    drawScrew (g, { sb.getX() + 12.0f, sb.getY() + 12.0f }, 3.6f, 0.3f);
    drawScrew (g, { sb.getRight() - 12.0f, sb.getY() + 12.0f }, 3.6f, 1.7f);
    drawScrew (g, { sb.getX() + 12.0f, sb.getBottom() - 12.0f }, 3.6f, 2.5f);
    drawScrew (g, { sb.getRight() - 12.0f, sb.getBottom() - 12.0f }, 3.6f, 0.9f);

    // placa del logo
    auto plate = logoPlate.toFloat();
    for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.1f)); g.fillRoundedRectangle (plate.translated (0, (float) i).expanded ((float) i * 0.6f), 10.0f); }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ebee), 0, plate.getY(), juce::Colour (0xffaeb2b9), 0, plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 10.0f);
    g.setColour (juce::Colour (0xff60646c)); g.drawRoundedRectangle (plate, 10.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawRoundedRectangle (plate.reduced (1.5f), 9.0f, 0.8f);
    drawScrew (g, { plate.getX() + 12.0f, plate.getCentreY() }, 3.4f, 0.8f);
    drawScrew (g, { plate.getRight() - 12.0f, plate.getCentreY() }, 3.4f, 2.0f);
    {
        auto t = logoPlate.reduced (24, 14);
        juce::Font lf (juce::FontOptions (30.0f, juce::Font::bold | juce::Font::italic));
        lf = lf.withExtraKerningFactor (0.04f);
        g.setFont (lf);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText ("LAST BAR", t.withHeight (32).translated (0, 1), juce::Justification::centred);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5d616a), 0, (float) t.getY(), juce::Colour (0xff24262b), 0, (float) t.getY() + 32, false));
        g.drawText ("LAST BAR", t.withHeight (32), juce::Justification::centred);
        juce::Rectangle<int> fx (t.getX(), t.getY() + 32, t.getWidth(), 22);
        g.setFont (F (17.0f, true, 0.6f));
        g.setColour (purpleC.withAlpha (0.35f));
        g.drawText ("FX", fx.translated (0, 1), juce::Justification::centred);
        g.setColour (juce::Colour (0xff7a35e8));
        g.drawText ("FX", fx, juce::Justification::centred);
        engraved (g, "vocal ending engine", { t.getX(), t.getBottom() - 12, t.getWidth(), 12 }, 8.5f, juce::Justification::centred, 0.25f);
    }

    // rejilla de altavoz
    auto gr = grille.toFloat();
    for (float yy = gr.getY() + 5.0f; yy < gr.getBottom() - 3.0f; yy += 9.0f)
        for (float xx = gr.getX() + 6.0f + (((int) ((yy - gr.getY()) / 9.0f)) % 2) * 4.5f; xx < gr.getRight() - 4.0f; xx += 9.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.fillEllipse (xx - 2.4f, yy - 1.8f, 4.8f, 4.8f);
            g.setColour (juce::Colour (0xff1b1c20)); g.fillEllipse (xx - 2.4f, yy - 2.4f, 4.8f, 4.8f);
        }

    // etiquetas grabadas de los knobs
    for (auto* l : { &sensL, &gapL, &amountL, &mixL, &tailL })
        engraved (g, l->getText(), l->getBounds(), l == &amountL ? 12.0f : 10.5f);

    // separador de la fila inferior
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawHorizontalLine (bottomLineY, 44.0f, W - 44.0f);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawHorizontalLine (bottomLineY + 1, 44.0f, W - 44.0f);
}

void LastBarFXEditor::resized()
{
    const int W = getWidth();
    topBar = { 46, 24, W - 92, 46 };
    // izquierda: logo | undo redo | A B swap ; derecha: estrella dado menu | bypass
    int x = topBar.getX() + 176;
    const int by = topBar.getY() + 6;
    auto placeL = [&x, by] (juce::Component& c, int w) { c.setBounds (x, by, w, 34); x += w + 4; };
    placeL (undoBtn, 30); placeL (redoBtn, 30); x += 14;
    slotA.setBounds (x, by + 3, 34, 28); x += 38;
    slotB.setBounds (x, by + 3, 34, 28); x += 40;
    placeL (abMenu, 30);
    x = topBar.getRight() - 10;
    auto placeR = [&x, by] (juce::Component& c, int w) { x -= w; c.setBounds (x, by, w, 34); x -= 4; };
    placeR (powerBtn, 34); x -= 10;
    placeR (moreBtn, 34); placeR (dice, 34); placeR (star, 34);

    screenBezel = { 46, 84, W - 92, 300 };
    activity.setBounds (screenBezel.reduced (14));
    const int nameCy = activity.getY() + 30 + 38;
    prevBtn.setBounds (activity.getX() + activity.getWidth() / 2 - 230 - 40, nameCy - 17, 34, 34);
    nextBtn.setBounds (activity.getX() + activity.getWidth() / 2 + 230 + 6, nameCy - 17, 34, 34);

    logoPlate = { 50, 412, 196, 96 };
    grille = { 56, 522, 184, 62 };

    const int cy = 498;    // centro vertical de los knobs
    auto knobAt = [cy] (juce::Slider& s, juce::Label& l, int cx, int d)
    {
        s.setBounds (cx - d / 2, cy - d / 2, d, d + 26);
        l.setBounds (cx - 70, cy - d / 2 - 22, 140, 16);
    };
    knobAt (sens,   sensL,   330, 100);
    knobAt (gap,    gapL,    448, 100);
    knobAt (amount, amountL, 600, 172);
    knobAt (mix,    mixL,    752, 116);
    knobAt (tail,   tailL,   874, 100);

    bottomLineY = 612;
    detect.setBounds (46, 626, 200, 34);
    duck.setBounds (258, 626, 96, 34);
    smart.setBounds (362, 626, 100, 34);
    editBtn.setBounds (470, 626, 96, 34);
    fireBtn.setBounds (W - 46 - 210, 620, 210, 46);

    if (browser.isVisible()) browser.setBounds (getLocalBounds());
    if (editor.isVisible())  editor.setBounds (getLocalBounds());
}
