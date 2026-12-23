#include "StudioEditor.h"
#ifndef LUDDY_VERSION
 #define LUDDY_VERSION "0.2"
#endif
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Logo.h"

using namespace luddy;

namespace
{
    // Paleta: negro mate + verde neon (el neon solo donde hay accion)
    const juce::Colour bg0 (0xff080a09), bg1 (0xff0b0e0c), panel (0xff111713), panel2 (0xff141b16),
                       line (0xff1f2721), lineHi (0xff2e3a31), accent (0xff39ff14), accent2 (0xffb6ff00),
                       text (0xfff1f5f1), dim (0xff858d87), faint (0xff626b65), ink (0xff050605);


    juce::Typeface::Ptr inter (int weight)
    {
        static juce::Typeface::Ptr f[3] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf,   BinaryData::InterMedium_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize) };
        return f[juce::jlimit (0, 2, weight)];
    }
    juce::Typeface::Ptr mono (int weight)
    {
        static juce::Typeface::Ptr f[2] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoMedium_ttf,  BinaryData::JetBrainsMonoMedium_ttfSize) };
        return f[weight > 0 ? 1 : 0];
    }
    // Fuente de mono: rotulos tecnicos (estilos TERMINAL y SIGNAL LAB)
    juce::Font M (float h, int weight = 0, float kern = 0.0f)
    {
        return juce::Font (juce::FontOptions (mono (weight)).withHeight (h)).withExtraKerningFactor (kern);
    }
    // Texto: en TERMINAL / SIGNAL LAB la microtipografia (<= 13 px) es monoespaciada
    juce::Font F (float h, int weight = 0, float kern = 0.0f)
    {
        h = juce::jmax (h, 9.5f);                         // nada por debajo de 9.5 px: se tiene que leer
        if (style != Style::anodized && h <= 13.0f) return M (h * 0.94f, weight >= 2 ? 1 : 0, kern * 0.25f);
        return juce::Font (juce::FontOptions (inter (weight)).withHeight (h)).withExtraKerningFactor (kern);
    }

    // Superficie plana: relleno mate y un borde fino (sin degradados ni reflejos)
    void glass (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top = panel, juce::Colour = panel, juce::Colour edge = line)
    {
        radius = juce::jmin (radius, 5.0f);
        g.setColour (top);
        g.fillRoundedRectangle (r, radius);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    // Luz muy contenida: un solo halo de 1 px (el neon no se derrama)
    void glow (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c, float strength = 1.0f)
    {
        g.setColour (c.withAlpha (0.10f * strength));
        g.drawRoundedRectangle (r.expanded (1.5f), juce::jmin (radius, 5.0f) + 1.5f, 1.0f);
    }


    //==========================================================================
    // Materiales fisicos: placa de grafito/aluminio cepillado, pozos empotrados, tornillos.
    // La textura se genera UNA vez (semilla fija) y se guarda; pintar es solo copiar la imagen.
    const juce::Image& brushedPlate()
    {
        static juce::Image img = []
        {
            const int w = 1000, h = 772;
            juce::Image im (juce::Image::RGB, w, h, false);
            juce::Random rnd (1999);
            std::vector<float> rowTone ((size_t) h), streak ((size_t) w);
            float lp = 0;
            for (int y = 0; y < h; ++y) { lp = lp * 0.82f + (rnd.nextFloat() - 0.5f) * 0.18f; rowTone[(size_t) y] = lp; }
            juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
            {
                // vetas horizontales del cepillado: cambian lento a lo largo de la fila
                float v = 0, target = 0;
                for (int x = 0; x < w; ++x)
                {
                    if ((x & 31) == 0) target = (rnd.nextFloat() - 0.5f) * 0.6f;
                    v += (target - v) * 0.06f;
                    streak[(size_t) x] = v;
                }
                const float fy = (float) y / h;
                for (int x = 0; x < w; ++x)
                {
                    const float fx = (float) x / w;
                    // luz de estudio: caja de luz arriba a la izquierda, esquinas mas oscuras
                    const float key = 1.0f + 0.22f * std::exp (-((fx - 0.3f) * (fx - 0.3f) * 3.0f + (fy - 0.02f) * (fy - 0.02f) * 6.0f));
                    const float vig = 1.0f - 0.28f * (std::pow (std::abs (fx - 0.5f) * 2, 3.0f) + std::pow (std::abs (fy - 0.45f) * 1.8f, 3.0f));
                    const float grain = (rnd.nextFloat() - 0.5f) * 2.2f;
                    const float base = 19.0f + rowTone[(size_t) y] * 5.0f + streak[(size_t) x] * 3.2f + grain;
                    const float l = juce::jlimit (0.0f, 255.0f, base * key * vig);
                    bd.setPixelColour (x, y, juce::Colour::fromRGB ((juce::uint8) (l * 0.97f), (juce::uint8) l, (juce::uint8) (l * 0.985f)));
                }
            }
            return im;
        }();
        return img;
    }

    void innerShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius);

    // Pozo empotrado: la superficie baja, sombra interior arriba, labio de luz abajo, oclusion en el borde
    void recess (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour fill)
    {
        if (style == Style::terminal)
        {   // TERMINAL: sin volumen, solo el negro y una linea fina
            g.setColour (ink.withAlpha (0.6f)); g.fillRect (r);
            g.setColour (line); g.drawRect (r, 1.0f);
            return;
        }
        // labio exterior: el borde de la placa atrapa la luz abajo y se oscurece arriba
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r.expanded (1.0f).translated (0, 1.0f), radius + 1, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (r.expanded (1.0f).translated (0, -0.5f), radius + 1, 1.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, radius);
        innerShadow (g, r, radius);
    }

    void innerShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0, r.getY(), juce::Colours::black.withAlpha (0.0f), 0, r.getY() + 9, false));
        g.fillRect (r.withHeight (9));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getX(), 0, juce::Colours::black.withAlpha (0.0f), r.getX() + 6, 0, false));
        g.fillRect (r.withWidth (6));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getRight(), 0, juce::Colours::black.withAlpha (0.0f), r.getRight() - 6, 0, false));
        g.fillRect (r.withLeft (r.getRight() - 6));
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX() + radius, r.getRight() - radius);
    }

    // Tornillo de cabeza hexagonal empotrado (acero negro)
    void screw (juce::Graphics& g, juce::Point<float> c, float rot)
    {
        const float R = 5.0f;
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (c.x - R - 1, c.y - R - 0.5f, (R + 1) * 2, (R + 1) * 2);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a605c), c.x - R, c.y - R, juce::Colour (0xff141715), c.x + R, c.y + R, false));
        g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
        juce::Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = rot + juce::MathConstants<float>::pi / 3.0f * (float) i;
            const juce::Point<float> p (c.x + std::cos (a) * 2.4f, c.y + std::sin (a) * 2.4f);
            if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
        }
        hex.closeSubPath();
        g.setColour (juce::Colour (0xff070807));
        g.fillPath (hex);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (c.x - R + 0.5f, c.y - R + 0.5f, R * 2 - 1, R * 2 - 1, 0.6f);
    }

    // Ranura grabada en el metal (linea oscura + linea de luz debajo)
    void engrave (juce::Graphics& g, float x0, float x1, float y)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawHorizontalLine ((int) y, x0, x1);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) y + 1, x0, x1);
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
    // Perilla de hardware: cilindro de metal negro mate visto desde arriba, anillo de LEDs
    // alrededor (como los controladores de estudio) y un indicador neon fino.
    const bool enabled = s.isEnabled();
    const bool hot = enabled && s.isMouseButtonDown();
    const bool over = enabled && s.isMouseOverOrDragging();
    const auto col = enabled ? s.findColour (juce::Slider::rotarySliderFillColourId) : faint;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (d, d);
    const auto c = r.getCentre();
    const float R = d * 0.5f, ang = a0 + pos * (a1 - a0);
    auto pt = [&] (float a, float rad) { return juce::Point<float> (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad); };

    // 1) anillo de LEDs: 21 puntos; encendidos hasta el valor
    constexpr int N = 21;
    const float ledR = R - 3.0f, dot = juce::jmax (2.2f, d * 0.028f);
    for (int i = 0; i < N; ++i)
    {
        const float t = (float) i / (N - 1), a = a0 + (a1 - a0) * t;
        const bool lit = t <= pos + 1.0e-4f && pos > 0.0005f;
        const auto p = pt (a, ledR);
        if (lit && over) { g.setColour (col.withAlpha (0.16f)); g.fillEllipse (p.x - dot * 1.6f, p.y - dot * 1.6f, dot * 3.2f, dot * 3.2f); }
        g.setColour (lit ? col.withAlpha (enabled ? (over ? 1.0f : 0.85f) : 0.4f) : juce::Colour (0xff1d231f));
        g.fillEllipse (p.x - dot * 0.5f, p.y - dot * 0.5f, dot, dot);
    }

    // 2) pista circular fina entre los LEDs y el cuerpo
    const float tr = R - 9.0f;
    juce::Path track; track.addCentredArc (c.x, c.y, tr, tr, 0, a0, a1, true);
    g.setColour (juce::Colour (0xff181d1a));
    g.strokePath (track, juce::PathStrokeType (1.0f));
    juce::Path arc; arc.addCentredArc (c.x, c.y, tr, tr, 0, a0, ang, true);
    g.setColour (col.withAlpha (enabled ? 0.55f : 0.25f));
    g.strokePath (arc, juce::PathStrokeType (1.0f));

    // 3) cuerpo: sombra proyectada, falda biselada y tapa mate
    const float body = R - 14.0f;
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        const float e = (float) i * 1.4f;
        g.fillEllipse (c.x - body - e * 0.5f, c.y - body + e * 0.9f, body * 2 + e, body * 2 + e);
    }
    // falda (lateral del cilindro): luz arriba-izquierda, sombra abajo
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a403c), c.x - body * 0.7f, c.y - body,
                                             juce::Colour (0xff050605), c.x + body * 0.5f, c.y + body, false));
    g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
    // tapa mate, apenas mas clara en el centro
    const float cap = body * 0.84f;
    juce::ColourGradient cg (juce::Colour (over ? 0xff1f2421 : 0xff1a1e1b), c.x, c.y - cap * 0.25f,
                             juce::Colour (0xff0e110f), c.x, c.y + cap, true);
    g.setGradientFill (cg);
    g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
    // fino bisel mecanizado: borde de luz arriba, borde oscuro abajo
    juce::Path topEdge; topEdge.addCentredArc (c.x, c.y, cap, cap, 0, -2.2f, 2.2f, true);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.strokePath (topEdge, juce::PathStrokeType (1.0f));
    juce::Path botEdge; botEdge.addCentredArc (c.x, c.y, cap, cap, 0, 2.3f, 3.98f, true);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.strokePath (botEdge, juce::PathStrokeType (1.0f));
    // textura de mecanizado: anillos concentricos muy tenues
    for (float k = 0.25f; k < 0.95f; k += 0.14f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        g.drawEllipse (c.x - cap * k, c.y - cap * k, cap * 2 * k, cap * 2 * k, 0.8f);
    }

    // 4) indicador: linea neon fina del borde hacia el centro
    const auto p0 = pt (ang, cap - 2.0f), p1 = pt (ang, cap * 0.45f);
    if (hot) { g.setColour (col.withAlpha (0.25f)); g.drawLine ({ p0, p1 }, 4.0f); }
    g.setColour (enabled ? col : faint);
    g.drawLine ({ p0, p1 }, 1.6f);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = juce::jmin (3.0f, (float) b.getProperties().getWithDefault ("radius", 3.0));
    const bool on = b.getToggleState();
    const auto col = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("colour", (juce::int64) accent.getARGB()));
    const auto style = b.getProperties().getWithDefault ("style", "").toString();

    if (style == "tab")
    {
        g.setColour (on ? panel2 : (over ? panel2.withAlpha (0.6f) : bg1));
        g.fillRect (r);
        g.setColour (line);
        g.drawRect (r, 1.0f);
        if (on) { g.setColour (col); g.fillRect (r.getX(), r.getY(), r.getWidth(), 2.0f); }
        return;
    }
    if (luddy::style == Style::terminal && (style == "primary" || (style == "toggle" && on)))
    {
        g.setColour (over ? panel : bg0); g.fillRect (r);
        g.setColour (line.brighter (0.15f)); g.drawRect (r, 1.0f);
        if (style == "toggle") { g.setColour (accent); g.fillRect (r.getX() + 1, r.getBottom() - 2, r.getWidth() - 2, 1.0f); }
        return;
    }
    if (style == "primary")
    {
        g.setColour (accent.withAlpha (down ? 0.22f : (over ? 0.14f : 0.08f)));
        g.fillRoundedRectangle (r, rad);
        g.setColour (accent.withAlpha (over ? 1.0f : 0.75f));
        g.drawRoundedRectangle (r, rad, 1.0f);
        return;
    }
    if ((style == "toggle" || style == "mode") && on)
    {
        const auto c = style == "mode" ? col : accent;
        g.setColour (c.withAlpha (0.12f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (c.withAlpha (0.9f));
        g.drawRoundedRectangle (r, rad, 1.0f);
        return;
    }
    if (style == "step")
    {
        g.setColour (on ? col.withAlpha (0.55f) : bg1);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (on ? col : lineHi);
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
        return;
    }
    if (luddy::style == Style::terminal)
    {
        g.setColour (down ? panel2 : (over ? panel : bg0));
        g.fillRect (r);
        g.setColour (over ? lineHi.brighter (0.3f) : line.brighter (0.15f));
        g.drawRect (r, 1.0f);
        return;
    }
    g.setColour (down ? panel2.brighter (0.06f) : (over ? panel2 : panel));
    g.fillRoundedRectangle (r, rad);
    g.setColour (over ? lineHi.brighter (0.2f) : lineHi);
    g.drawRoundedRectangle (r, rad, 1.0f);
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
        g.setColour (on ? text : (over ? text.withAlpha (0.9f) : dim));
        g.setFont (F (10.5f, 2, 0.06f));
        g.drawFittedText (b.getButtonText(), t.removeFromTop (t.getHeight() * 0.55f).withTrimmedRight (6.0f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.7f);
        g.setColour (active ? col.withAlpha (0.95f) : faint);
        g.setFont (F (8.5f, 2, 0.12f));
        g.drawText (sub, t, juce::Justification::topLeft, false);
        // marca de color: un cuadradito (apagado si no hay zonas)
        g.setColour (active ? col : col.withAlpha (0.22f));
        g.fillRect (r.getRight() - 11.0f, r.getY() + 10.0f, 4.0f, 4.0f);
        return;
    }
    const auto icon = b.getProperties().getWithDefault ("icon", "").toString();
    juce::Colour tc = style == "primary" || (style == "toggle" && on) ? accent
                    : style == "mode" && on ? col
                    : (b.isEnabled() ? (over ? text : text.withAlpha (0.82f)) : faint);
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
        else if (icon == "dot") { g.setColour (on ? accent : juce::Colour (0xffff4d4d)); g.fillEllipse (x + 4, y + 5, 6, 6); g.setColour (tc); }
        else if (icon == "left" || icon == "right")
        {
            if (icon == "left") p.addTriangle (x + w - 5, y + 3, x + w - 5, y + h - 3, x + 4, y + h * 0.5f);
            else p.addTriangle (x + 5, y + 3, x + 5, y + h - 3, x + w - 4, y + h * 0.5f);
            g.fillPath (p);
        }
        if (b.getButtonText().isNotEmpty())
        {
            g.setFont (F (10.5f, 2, 0.12f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (30.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, false);
        }
        return;
    }
    const float fh = (float) b.getProperties().getWithDefault ("fontSize", 10.5);
    g.setFont (F (fh, 2, 0.12f));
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
    v1 = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03 + 30.0 * sr, 8.0 * sr);
    hasView = true;
    userZoomed = false;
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
    if (! userZoomed && maxP > v1 * 0.97 && v0 == 0 && (v1 - v0) < 40.0 * sr) v1 = maxP * 1.1;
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
    glass (g, getLocalBounds().toFloat(), 4.0f, ink, ink, line);
    g.setColour (bg1);
    g.fillRect (R);                                         // regla en carbon
    g.fillRect (M.reduced (1, 0));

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
            g.setColour (major ? lineHi.withAlpha (0.9f) : line);
            g.drawVerticalLine ((int) x, W.getY(), W.getBottom());
            g.setColour (major ? dim : faint);
            g.fillRect (x - 0.5f, R.getY() + (major ? 2.0f : 10.0f), 1.0f, R.getHeight() - (major ? 2.0f : 10.0f));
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
                    g.setColour (line.withAlpha (0.55f));
                    g.drawVerticalLine ((int) bx, W.getY(), W.getBottom());
                    g.setColour (faint);
                    g.fillRect (bx - 0.5f, R.getBottom() - 5, 1.0f, 4.0f);
                }
        }
        g.setColour (line);
        g.drawHorizontalLine ((int) R.getBottom(), R.getX(), R.getRight());
    }
    // linea central (0)
    g.setColour (line.withAlpha (0.8f));
    g.drawHorizontalLine ((int) W.getCentreY(), W.getX(), W.getRight());
    if (style == Style::lab)
    {   // reticula de medicion: niveles a -6 / -12 dB y puntos de 1/16 (luz verde muy tenue)
        const float half0 = W.getHeight() * 0.42f;
        for (float db : { -6.0f, -12.0f })
        {
            const float a = std::sqrt (juce::Decibels::decibelsToGain (db));     // misma escala que la onda
            const float dy = a * a * half0 * 1.05f * displayGain;
            if (dy > half0) continue;
            for (float sgn : { -1.0f, 1.0f })
            {
                const float yy = W.getCentreY() + sgn * dy;
                for (float x = W.getX(); x < W.getRight(); x += 6.0f) { g.setColour (accent.withAlpha (0.06f)); g.fillRect (x, yy, 2.0f, 1.0f); }
            }
            g.setColour (faint);
            g.setFont (::M (8.0f));
            g.drawText (juce::String ((int) db) + "dB", juce::Rectangle<float> (W.getRight() - 40, W.getCentreY() - dy - 11, 36, 10), juce::Justification::centredRight);
        }
        const double s16 = ed.beatSamples() * 0.25;
        if (s16 / (v1 - v0) * W.getWidth() > 9)
            for (double t = std::ceil (v0 / s16) * s16; t < v1; t += s16)
            {
                const float x = sToX (t);
                g.setColour (accent.withAlpha (0.08f));
                g.fillRect (x - 0.5f, W.getCentreY() - 1.5f, 1.0f, 3.0f);
            }
    }

    // forma de onda
    const float mid = W.getCentreY(), half = W.getHeight() * 0.42f;
    if (tl.getMaxPos() <= 0)
    {
        logo::drawMark (g, logo::brand, juce::Rectangle<float> (W.getCentreX() - 26, mid - 60, 52, 52), 0, ink);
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
        // ganancia de PANTALLA (no toca el audio): la voz mas fuerte llega al 85 % del alto,
        // asi una voz grabada bajita se ve grande. Se recalcula solo cuando cambia la captura.
        if (displayGainVersion != tl.captureVersionNow())
        {
            displayGainVersion = tl.captureVersionNow();
            float mx = 0.0f;
            const int nb = (int) (tl.getMaxPos() >> Timeline::peakShift) + 1;
            for (int b = 0; b < nb; ++b) mx = juce::jmax (mx, tl.getPeak (b));
            const float mxSq = mx * mx * 1.05f;
            displayGain = mxSq > 0.02f ? juce::jlimit (1.0f, 12.0f, 0.85f / mxSq) : 1.0f;
        }
        std::vector<float> hs ((size_t) juce::jmax (0, x1 - x0), -1.0f);
        for (int x = x0; x < x1; ++x)
        {
            const double s0 = v0 + (x - W.getX()) * spp, s1 = s0 + spp;
            const int b0 = (int) ((juce::int64) s0 >> Timeline::peakShift), b1 = juce::jmax (b0, (int) ((juce::int64) s1 >> Timeline::peakShift));
            float pk = 0; bool heard = false;
            for (int b = b0; b <= b1; ++b) { pk = juce::jmax (pk, tl.getPeak (b)); heard = heard || tl.isHeard (b); }
            if (heard) hs[(size_t) (x - x0)] = juce::jmin (half, juce::jmax (0.8f, pk * pk * half * 1.05f * displayGain));   // pico guardado como sqrt
        }
        if (spp < 48.0)
        {   // zoom profundo: se dibuja la onda real muestra por muestra (como FL al acercarse)
            juce::Path wv;
            const double s0 = std::floor (v0), s1 = std::ceil (v1);
            const float amp = half * juce::jmin (displayGain, 6.0f) * 0.9f;
            bool started = false;
            for (double sIdx = s0; sIdx <= s1; sIdx += 1.0)
            {
                const auto i = (juce::int64) sIdx;
                const float y = mid - juce::jlimit (-half, half, tl.getSampleAt (i) * amp);
                const float x = sToX (sIdx);
                if (! started) { wv.startNewSubPath (x, y); started = true; } else wv.lineTo (x, y);
            }
            g.setColour (accent.withAlpha (0.18f)); g.strokePath (wv, juce::PathStrokeType (3.0f));
            g.setColour (accent);                   g.strokePath (wv, juce::PathStrokeType (1.3f));
            if (spp < 6.0)
                for (double sIdx = s0; sIdx <= s1; sIdx += 1.0)
                {
                    const float y = mid - juce::jlimit (-half, half, tl.getSampleAt ((juce::int64) sIdx) * amp);
                    g.fillEllipse (sToX (sIdx) - 1.5f, y - 1.5f, 3.0f, 3.0f);
                }
            std::fill (hs.begin(), hs.end(), -2.0f);   // no dibujar las barras de picos encima
        }
        // halo suave (una pasada, 3 px, muy baja opacidad) y luego el trazo neon
        g.setColour (accent.withAlpha (0.07f));
        for (int x = x0; x < x1; ++x)
            if (const float hgt = hs[(size_t) (x - x0)]; hgt > 0) g.fillRect ((float) x - 1.0f, mid - hgt - 1.5f, 3.0f, hgt * 2.0f + 3.0f);
        for (int x = x0; x < x1; ++x)
        {
            const float hgt = hs[(size_t) (x - x0)];
            if (hgt <= -2.0f) continue;
            if (hgt < 0) { if ((x & 3) == 0) { g.setColour (faint.withAlpha (0.5f)); g.fillRect ((float) x, mid, 1.0f, 1.0f); } continue; }
            g.setColour (accent.withAlpha (0.88f));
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
            const float top = W.getY() + 8 + (float) (lane % 3) * 4, bot = W.getBottom() - 12;
            auto zr = juce::Rectangle<float> (a, top, b - a, bot - top);

            if (key == "fx:reverse")       // la reverb al reves entra ANTES: triangulo de luz
            {
                const double T = ed.beatSamples() * (r.layers[0].values.count ("size") ? (r.layers[0].values.at ("size") >= 1.5f ? 2.0 : r.layers[0].values.at ("size") >= 0.5f ? 1.0 : 0.5) : 1.0);
                const float pa = sToX ((double) r.start - T);
                juce::Path tri; tri.addTriangle (pa, mid, a, mid - half * 0.55f, a, mid + half * 0.55f);
                g.setGradientFill (juce::ColourGradient (col.withAlpha (0.0f), pa, mid, col.withAlpha (luddy::style != Style::anodized ? 0.06f : 0.16f), a, mid, false));
                g.fillPath (tri);
            }
            if (key == "fx:revverb" || key == "fx:throw" || key == "fx:delay" || ! key.startsWith ("fx:"))
            {
                const float ta = b, tb = juce::jmin (W.getRight(), b + juce::jmax (30.0f, (b - a) * 1.5f));
                juce::Path tri; tri.addTriangle (ta, mid - half * 0.45f, ta, mid + half * 0.45f, tb, mid);
                g.setGradientFill (juce::ColourGradient (col.withAlpha (luddy::style != Style::anodized ? 0.05f : 0.14f), ta, mid, col.withAlpha (0.0f), tb, mid, false));
                g.fillPath (tri);
            }
            const bool quiet = luddy::style != Style::anodized;   // zonas calladas (B) tambien en Signal Lab
            g.setColour (col.withAlpha (quiet ? (sel ? 0.10f : 0.04f) : (sel ? 0.20f : 0.11f)));
            g.fillRect (zr);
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
                    g.setColour (col.withAlpha (((mask >> k) & 1) ? 0.32f : 0.05f));
                    g.fillRect (juce::Rectangle<float> (sa + 1, mid - half * 0.35f, juce::jmax (1.0f, sb - sa - 2), half * 0.7f));
                }
            }
            g.setColour (col.withAlpha (sel ? 0.95f : (quiet ? 0.0f : 0.55f)));
            g.drawRect (zr, sel ? 1.5f : 1.0f);
            if (quiet) { g.setColour (col.withAlpha (0.8f)); g.fillRect (zr.getX(), zr.getY(), zr.getWidth(), 1.0f); }
            g.fillRect (juce::Rectangle<float> (a, bot + 3, b - a, 2.0f));
            // asas para estirar: barras finas en los bordes
            for (float hx : { a, b })
            {
                g.setColour (col);
                g.fillRect (hx - 1.5f, top - 3.0f, 3.0f, 12.0f);
            }
            // etiqueta
            auto name = ed.fxName (key);
            if (r.layers.size() > 1) name << " +" << (int) r.layers.size() - 1;
            if (style == Style::lab) name = "0x" + juce::String::toHexString (r.id).paddedLeft ('0', 2).toUpperCase() + "  " + name;
            g.setFont (F (9.5f, 2, 0.08f));
            const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 14.0f;
            auto chip = juce::Rectangle<float> (a + 2, top + 6 + (float) lane * 18.0f, tw, 15.0f);
            g.setColour (ink.withAlpha (0.9f));
            g.fillRect (chip);
            g.setColour (col.withAlpha (sel ? 1.0f : 0.7f));
            g.drawRect (chip, 1.0f);
            g.fillRect (chip.getX(), chip.getY(), 2.0f, chip.getHeight());
            g.drawText (name, chip, juce::Justification::centred);
            // estado de la zona: CARGANDO / ERROR (LISTA no necesita aviso); la elegida dice SELECCIONADA
            {
                const auto st = tl.zoneState (r.id);
                juce::String msg; juce::Colour mc = dim;
                if (st == Timeline::ZoneState::error) { msg = "ERROR: " + tl.zoneError (r.id).toUpperCase(); mc = juce::Colour (0xffff4d4d); }
                else if (st == Timeline::ZoneState::loading) msg = "CARGANDO";
                else if (sel) { msg = "SELECCIONADA"; mc = col; }
                if (msg.isNotEmpty())
                {
                    g.setFont (F (8.5f, 2, 0.12f));
                    auto mr = juce::Rectangle<float> (a + 2, chip.getBottom() + 3, 220, 12);
                    if (st == Timeline::ZoneState::loading)
                    {   // tres puntos que laten mientras se prepara
                        const int ph = (int) (juce::Time::getMillisecondCounter() / 250) % 4;
                        for (int k = 0; k < 3; ++k) { g.setColour (dim.withAlpha (k < ph ? 0.9f : 0.25f)); g.fillRect (mr.getX() + 58 + k * 5.0f, mr.getCentreY() - 1, 2.0f, 2.0f); }
                    }
                    g.setColour (mc);
                    g.drawText (msg, mr, juce::Justification::centredLeft);
                }
                if (st == Timeline::ZoneState::error) { g.setColour (juce::Colour (0xffff4d4d)); g.drawRect (zr, 1.0f); }
            }
        }
    }

    // seleccion en curso (lapiz / borrador)
    if (drag == Drag::create || drag == Drag::erase)
    {
        const float a = sToX ((double) juce::jmin (dragA, dragB)), b = sToX ((double) juce::jmax (dragA, dragB));
        const auto col = drag == Drag::erase ? juce::Colour (0xffff4d4d) : ed.fxColour ("fx:" + ed.currentFx);
        g.setColour (col.withAlpha (0.14f));
        g.fillRect (juce::Rectangle<float> (a, W.getY() + 6, b - a, W.getHeight() - 16));
        g.setColour (col);
        g.drawRect (juce::Rectangle<float> (a, W.getY() + 6, b - a, W.getHeight() - 16), 1.0f);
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
            g.setColour (c.withAlpha (0.12f)); g.fillRect (x - 2.0f, R.getBottom(), 4.0f, W.getBottom() - R.getBottom());
            g.setColour (c); g.fillRect (x - 0.5f, R.getY(), 1.0f, W.getBottom() - R.getY());
        };
        if (tl.uiPlaying.load()) head (tl.uiPlayPos.load(), juce::Colours::white);
        const auto ap = tl.getAuditionPos();
        if (ap >= 0) head (ap, accent2);
    }

    // EN VIVO
    {
        const bool capturing = tl.captureOn.load() && tl.uiPlaying.load();
        auto pill = juce::Rectangle<float> (W.getX() + 10, W.getY() + 8, 70, 18);
        g.setColour (ink.withAlpha (0.85f));
        g.fillRect (pill);
        g.setColour (line);
        g.drawRect (pill, 1.0f);
        const auto c = capturing ? accent : (tl.captureOn.load() ? dim : juce::Colour (0xffff4d4d));
        g.setColour (c);
        g.fillEllipse (pill.getX() + 8, pill.getCentreY() - 3, 6, 6);
        g.setFont (F (9.5f, 2, 0.1f));
        g.drawText (tl.captureOn.load() ? "EN VIVO" : "PAUSA", pill.withTrimmedLeft (18), juce::Justification::centredLeft);
    }

    // mini-mapa: toda la voz y la ventana que ves
    {
        g.setColour (ink);
        g.fillRect (M.reduced (6, 3));
        const double total = juce::jmax ((double) tl.getMaxPos() * 1.03 + 30.0 * juce::jmax (1.0, tl.getSampleRate()), v1);
        const int n = (int) M.getWidth() - 12;
        for (int i = 0; i < n; ++i)
        {
            const double s0 = total * i / n, s1 = total * (i + 1) / n;
            float pk = 0;
            for (auto b = (juce::int64) s0 >> Timeline::peakShift; b <= ((juce::int64) s1 >> Timeline::peakShift); b += 4) pk = juce::jmax (pk, tl.getPeak ((int) b));
            const float hh = juce::jmin (M.getHeight() * 0.4f, pk * pk * (M.getHeight() * 0.36f) * displayGain);
            g.setColour (accent.withAlpha (0.35f));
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
        g.setColour (text.withAlpha (0.06f));
        g.fillRect (juce::Rectangle<float> (va, M.getY() + 3, juce::jmax (6.0f, vb - va), M.getHeight() - 6));
        g.setColour (text.withAlpha (0.45f));
        g.drawRect (juce::Rectangle<float> (va, M.getY() + 3, juce::jmax (6.0f, vb - va), M.getHeight() - 6), 1.0f);
    }
    // lo que FL todavia no le ha tocado a LUDDY: se ve claro y dice que hacer
    {
        const double cap = (double) tl.getMaxPos();
        const float xc = cap > 0 ? juce::jmax (W.getX(), sToX (cap)) : W.getX();
        if (xc < W.getRight() - 4)
        {
            auto un = juce::Rectangle<float> (xc, W.getY(), W.getRight() - xc, W.getHeight());
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (un.toNearestInt());
            g.setColour (text.withAlpha (0.035f));
            for (float d = -un.getHeight(); d < un.getWidth(); d += 14.0f)
                g.drawLine (un.getX() + d, un.getBottom(), un.getX() + d + un.getHeight(), un.getY(), 1.0f);
            g.setColour (line); g.drawVerticalLine ((int) xc, W.getY(), W.getBottom());
            if (un.getWidth() > 190 && cap > 0)
            {
                g.setColour (dim);
                g.setFont (F (11.0f, 2, 0.08f));
                g.drawFittedText (cap > 0 ? "AQUI LUDDY TODAVIA NO ESCUCHO LA VOZ\nDale play en FL hasta el final de la cancion (una vez) y toda la voz aparece aqui."
                                          : "TODAVIA NO HAY VOZ\nDale play en FL a la cancion entera (una vez) y toda la voz aparece aqui.",
                                  un.reduced (16, 0).toNearestInt(), juce::Justification::centred, 3);
            }
        }
    }
    // pantalla empotrada: sombra interior y labio de luz
    if (style != Style::terminal) innerShadow (g, getLocalBounds().toFloat(), 4.0f);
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
            const double total = juce::jmax ((double) tl.getMaxPos() * 1.03 + 30.0 * juce::jmax (1.0, tl.getSampleRate()), v1);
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
    const double total = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03 + 30.0 * sr, 8.0 * sr);
    const double span = v1 - v0;
    // trackpad: dos dedos arriba / abajo = zoom donde esta el puntero; dos dedos de lado = moverte.
    // (la onda no tiene nada que desplazar en vertical, asi que el gesto vertical siempre es zoom;
    //  esto llega siempre al plugin, aunque el host no le pase el pellizco)
    const bool vertical = std::abs (w.deltaY) > std::abs (w.deltaX) * 1.2f;
    if (vertical || e.mods.isCommandDown() || e.mods.isCtrlDown() || e.mods.isAltDown())
    {
        const float d = w.deltaY != 0 ? w.deltaY : w.deltaX;
        zoomAt (xToS (e.position.x), std::pow (0.82, (double) d * (w.isInertial ? 2.0 : 4.0)));
        return;
    }
    const double d = -w.deltaX * span * 0.35;
    v0 = juce::jlimit (0.0, juce::jmax (0.0, total - span), v0 + d); v1 = v0 + span;
    repaint();
}

// zoom con pellizco del trackpad (Mac)
void WaveView::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    if (scale > 0) zoomAt (xToS (e.position.x), std::pow (1.0 / scale, 1.6));   // pellizco: zoom donde esta el puntero
}

// factor < 1 acerca, > 1 aleja. Hasta 50 ms en pantalla para elegir silabas con precision.
void WaveView::zoomAt (double at, double factor)
{
    ensureView();
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    const double total = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03 + 30.0 * sr, 8.0 * sr);
    const double span = v1 - v0;
    const double ns = juce::jlimit (0.004 * sr, juce::jmax (total, 8.0 * sr), span * factor);   // hasta 4 ms: muestra por muestra
    const double rel = juce::jlimit (0.0, 1.0, (at - v0) / span);
    v0 = juce::jmax (0.0, at - rel * ns); v1 = v0 + ns;
    userZoomed = true;
    repaint();
}

void WaveView::zoomStep (int dir)
{
    // botones + / - : alrededor de la zona elegida, o del centro de la vista
    double at = (v0 + v1) * 0.5;
    if (auto* r = proc.timeline.findRegion (ed.selected)) at = (double) (r->start + r->end) * 0.5;
    zoomAt (at, dir > 0 ? 0.5 : 2.0);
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
    prep (zoomOut); zoomOut.setButtonText ("-"); zoomOut.setTooltip ("Alejar (o dos dedos hacia abajo, o pellizco)");
    zoomOut.onClick = [this] { wave.zoomStep (-1); };
    prep (zoomIn); zoomIn.setButtonText ("+"); zoomIn.setTooltip ("Acercar a la zona elegida (o dos dedos hacia arriba, o pellizco)");
    zoomIn.onClick = [this] { wave.zoomStep (1); };
    prep (zoomFit); zoomFit.setButtonText ("TODO"); zoomFit.getProperties().set ("fontSize", 9.5); zoomFit.setTooltip ("Ver toda la voz");
    zoomFit.onClick = [this] { wave.showAll(); wave.repaint(); };
    prep (undoB, {}, "undo"); undoB.setTooltip ("Deshacer (Ctrl+Z)");
    undoB.onClick = [this] { proc.timeline.undo(); zonesChanged(); selectZone (selected); };
    prep (redoB, {}, "redo"); redoB.setTooltip ("Rehacer (Ctrl+Shift+Z)");
    redoB.onClick = [this] { proc.timeline.redo(); zonesChanged(); selectZone (selected); };
    prep (play, {}, "play");
    play.onClick = [this]
    {
        auto& tl = proc.timeline;
        if (tl.isAuditioning()) { tl.stopAudition(); return; }
        // si el host deja que un plugin le de play (no todos lo permiten), PLAY arranca el proyecto
        // y LUDDY sigue al cabezal; si no, se escucha la voz capturada con los efectos
        if (proc.hostCanTransport.load())
        {
            proc.hostTransportRequest.store (tl.uiPlaying.load() ? 2 : 1);
            return;
        }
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
    toDaw.setTooltip ("Opcional. No hace falta: los efectos ya suenan en la voz cuando FL hace play y salen en el export. Esto es solo si quieres el audio como WAV (arrastra a FL o haz clic para guardarlo).");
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
    bpmEdit.setJustification (juce::Justification::centred);
    bpmEdit.setInputRestrictions (5, "0123456789.");
    bpmEdit.setFont (F (15.0f, 2));
    bpmEdit.setColour (juce::TextEditor::backgroundColourId, ink);
    bpmEdit.setColour (juce::TextEditor::textColourId, accent);
    bpmEdit.setColour (juce::TextEditor::outlineColourId, line);
    bpmEdit.setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.6f));
    bpmEdit.onReturnKey = [this] { const double v = bpmEdit.getText().getDoubleValue(); if (v >= 40 && v <= 240) setManualBpmValue (v); bpmEdit.setVisible (false); grabKeyboardFocus(); };
    bpmEdit.onEscapeKey = [this] { bpmEdit.setVisible (false); grabKeyboardFocus(); };
    bpmEdit.onFocusLost = [this] { bpmEdit.setVisible (false); };
    content.addChildComponent (bpmEdit);

    // navegador de la libreria (para la pestana PRESET)
    prep (presetPrev, {}, "left");  presetPrev.onClick = [this] { presetStep (-1); };
    prep (presetNext, {}, "right"); presetNext.onClick = [this] { presetStep (1); };
    prep (presetName);
    presetName.getProperties().set ("fontSize", 13.0);
    presetName.onClick = [this]
    {
        // libreria completa: favoritos, recientes, tus presets y todas las familias
        auto& pm = proc.presets;
        auto keys = pm.allKeys();
        auto item = [&] (juce::PopupMenu& menu, const juce::String& key)
        {
            const int idx = keys.indexOf (key);
            if (idx < 0) return;
            const auto* pr = pm.find (key);
            menu.addItem (idx + 1, (pm.isFavourite (key) ? juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85 ")) : juce::String())
                                    + (pr != nullptr ? pr->name : key), true, key == libraryKey);
        };
        juce::PopupMenu m;
        m.addItem (-10, pm.isFavourite (libraryKey) ? "Quitar este preset de My Favorites" : "Agregar este preset a My Favorites");
        m.addSeparator();
        juce::PopupMenu favs, rec, mine;
        for (auto& k : pm.getFavourites()) item (favs, k);
        for (auto& k : pm.getRecent())     item (rec, k);
        for (auto& k : keys) if (k.startsWith ("u:")) item (mine, k);
        m.addSubMenu (juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85 My Favorites")) + " (" + juce::String (favs.getNumItems()) + ")", favs, favs.getNumItems() > 0);
        m.addSubMenu ("Recientes", rec, rec.getNumItems() > 0);
        m.addSubMenu ("Mis presets", mine, mine.getNumItems() > 0);
        m.addSectionHeader ("GENEROS");
        for (auto& gname : allGenres())
        {
            juce::PopupMenu gm;
            for (auto& k : keys) if (auto* pr = pm.find (k); pr != nullptr && pr->genres.contains (gname)) item (gm, k);
            if (gm.getNumItems() > 0) m.addSubMenu (gname + " (" + juce::String (gm.getNumItems()) + ")", gm);
        }
        m.addSectionHeader ("TIPOS DE EFECTO");
        std::map<juce::String, juce::PopupMenu> fam;
        for (auto& p : getFactoryPresets()) item (fam[p.family], PresetManager::keyFor (p));
        for (auto& [f, sub] : fam) m.addSubMenu (f, sub);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetName), [this, keys] (int r)
        {
            if (r == -10) { proc.presets.toggleFavourite (libraryKey); refreshFavStar(); return; }
            if (r <= 0 || r > keys.size()) return;
            choosePreset (keys[r - 1]);
        });
    };
    prep (presetFav);
    presetFav.getProperties().set ("fontSize", 15.0);
    presetFav.setTooltip ("Agregar / quitar de My Favorites");
    presetFav.onClick = [this] { proc.presets.toggleFavourite (libraryKey); refreshFavStar(); };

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
        b->getProperties().set ("colour", (juce::int64) 0xffc9d1cb);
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
        k.setVelocityBasedMode (false);
        k.setRepaintsOnMouseActivity (true);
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
    // la zona que tenias elegida sigue elegida al volver a abrir la ventana o el proyecto
    if (proc.timeline.findRegion (proc.timeline.selectedId) != nullptr) selectZone (proc.timeline.selectedId);
    if (proc.liveMode.load()) setLive (true);
    startTimerHz (30);

    // intro de marca: la primera vez siempre; luego segun el ajuste (por defecto, una vez por sesion)
    juce::PropertiesFile::Options o;
    o.applicationName = "LUDDY"; o.folderName = "LUDDY"; o.filenameSuffix = "settings";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (o);
    static bool shownThisSession = false;
    const bool firstEver = ! settings->getBoolValue ("introSeen", false);
    const int mode = introMode();
    addChildComponent (intro);
    intro.onFinished = [this] { intro.setVisible (false); grabKeyboardFocus(); };
    intro.setBounds (getLocalBounds());
    if (firstEver || mode == 0 || (mode == 1 && ! shownThisSession))
    {
        shownThisSession = true;
        settings->setValue ("introSeen", true);
        settings->saveIfNeeded();
        intro.start();
    }
}

int Editor::introMode() const { return settings != nullptr ? juce::jlimit (0, 2, settings->getIntValue ("introMode", 1)) : 1; }
void Editor::setIntroMode (int m) { if (settings != nullptr) { settings->setValue ("introMode", m); settings->saveIfNeeded(); } }

//==============================================================================
Intro::Intro() { setOpaque (false); setWantsKeyboardFocus (true); setInterceptsMouseClicks (true, false); }

double Intro::now() const { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

void Intro::start()
{
    t0 = now(); skipAt = -1; fixedT = -1; running = true;
    setVisible (true); toFront (true);
    vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { frame(); });
}

void Intro::skip()
{
    if (! running) return;
    if (skipAt < 0) skipAt = now() - t0;
}

void Intro::frame()
{
    const double t = now() - t0;
    const bool done = skipAt >= 0 ? t > skipAt + 0.28 : t > length;
    if (done)
    {
        running = false;
        vblank.reset();
        if (onFinished) onFinished();
        return;
    }
    repaint();
}

namespace
{
    float clamp01 (double v) { return (float) juce::jlimit (0.0, 1.0, v); }
    float easeOut (float x) { return 1.0f - std::pow (1.0f - x, 3.0f); }
    float easeInOut (float x) { return x < 0.5f ? 4 * x * x * x : 1 - std::pow (-2 * x + 2, 3.0f) / 2; }
}

void Intro::paint (juce::Graphics& g)
{
    const double t = fixedT >= 0 ? fixedT : now() - t0;
    // salida: el negro se desvanece y deja ver la pantalla real
    float out = clamp01 ((t - (length - 0.6)) / 0.6);
    if (skipAt >= 0 && fixedT < 0) out = juce::jmax (out, clamp01 ((t - skipAt) / 0.28));
    const float alpha = 1.0f - easeInOut (out);
    if (alpha <= 0.001f) return;
    g.beginTransparencyLayer (alpha);

    const float sc = (float) getWidth() / (float) Editor::baseW;
    g.addTransform (juce::AffineTransform::scale (sc));
    const float W = (float) Editor::baseW, H = (float) Editor::baseH;
    const float cx = W * 0.5f, cy = H * 0.44f;

    // 1) obsidiana
    g.fillAll (juce::Colour (0xff040504));
    g.setColour (juce::Colour (0xff040504));
    g.fillRect (0.0f, 0.0f, W, H);

    // 2) la luz verde nace en el centro
    const float L = easeOut (clamp01 ((t - 0.15) / 1.2));
    {
        juce::ColourGradient rg (accent.withAlpha (0.11f * L), cx, cy, accent.withAlpha (0.0f), cx, cy + 80 + 330 * L, true);
        rg.addColour (0.35, accent.withAlpha (0.05f * L));
        rg.addColour (0.7, accent.withAlpha (0.012f * L));
        g.setGradientFill (rg);
        g.fillRect (0.0f, 0.0f, W, H);
    }

    // 3) el simbolo se construye: las tres barras se trazan una por una (blanco plano)
    //    y despues el punto final se enciende como luz neon real, con un halo contenido
    {
        const float sz = 150.0f;
        const auto box = juce::Rectangle<float> (cx - sz * 0.5f, cy - sz * 0.5f, sz, sz);
        const auto T = juce::AffineTransform::scale (sz / 100.0f).translated (box.getX(), box.getY());
        const float xs[] = { 18.0f, 34.0f, 50.0f };
        for (int k = 0; k < 3; ++k)
        {
            const float gk = easeOut (clamp01 ((t - 0.45 - k * 0.16) / 0.45));
            if (gk <= 0) continue;
            juce::Path bar; bar.addRectangle (xs[k] - 3.5f, 50.0f - 28.0f * gk, 7.0f, 56.0f * gk);
            g.setColour (text.withAlpha (0.35f + 0.65f * gk));
            g.fillPath (bar, T);
        }
        const float n = easeOut (clamp01 ((t - 1.15) / 0.5));
        if (n > 0)
        {
            juce::Path dot; dot.addEllipse (73 - 10, 50 - 10, 20, 20); dot.applyTransform (T);
            juce::DropShadow (accent.withAlpha (0.30f * n), 26, {}).drawForPath (g, dot);
            juce::DropShadow (accent.withAlpha (0.45f * n), 8, {}).drawForPath (g, dot);
            g.setColour (accent.withAlpha (n)); g.fillPath (dot);
        }
    }

    // 4) onda de frecuencia bajo el emblema: nace del centro hacia los lados
    const float wv = easeOut (clamp01 ((t - 1.1) / 1.0));
    if (wv > 0)
    {
        const float y0 = cy + 130, halfW = 230.0f * wv;
        for (float x = -halfW; x <= halfW; x += 4.0f)
        {
            const float u = std::abs (x) / 230.0f;
            const float env = (1.0f - u) * (1.0f - u);
            const float a = 2.0f + 16.0f * env * (0.55f + 0.45f * std::sin ((float) t * 7.0f + x * 0.09f) * std::sin (x * 0.031f + (float) t * 2.3f));
            g.setColour (accent.withAlpha ((0.25f + 0.55f * env) * wv));
            g.fillRect (cx + x - 0.75f, y0 - a, 1.5f, a * 2);
        }
    }

    // 5) logotipo y linea de producto
    const float w = easeOut (clamp01 ((t - 1.5) / 0.8));
    if (w > 0)
    {
        g.setColour (text.withAlpha (w));
        g.setFont (juce::Font (juce::FontOptions (inter (2)).withHeight (30.0f)).withExtraKerningFactor (0.42f));
        g.drawText ("LUDDY", juce::Rectangle<float> (cx - 200, cy + 196 + 8.0f * (1 - w), 400, 40), juce::Justification::centred);
        const float tg = easeOut (clamp01 ((t - 1.9) / 0.7));
        g.setColour (dim.withAlpha (tg));
        g.setFont (F (10.5f, 2, 0.42f));
        g.drawText ("VOCAL SIGNAL SYSTEM", juce::Rectangle<float> (cx - 200, cy + 246, 400, 16), juce::Justification::centred);
    }

    // saltar
    g.setColour (faint.withAlpha (clamp01 ((t - 0.3) / 0.5)));
    g.setFont (F (9.5f, 2, 0.2f));
    g.drawText ("CLIC PARA SALTAR", juce::Rectangle<float> (W - 220, H - 34, 196, 14), juce::Justification::centredRight);
    g.endTransparencyLayer();
}

Editor::~Editor()
{
    stopTimer();
    intro.onFinished = nullptr;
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
    return juce::Colour (0xffc9d1cb);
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

// La zona que editan las perillas: la elegida, si es del efecto de la pestana que estas viendo.
// Cambiar de pestana NO borra la eleccion: al volver a su pestana sigues editando esa zona.
int Editor::editTarget() const
{
    auto* r = proc.timeline.findRegion (selected);
    if (r == nullptr || r->layers.empty()) return 0;
    const auto key = r->layers[0].presetKey;
    const bool same = currentFx == "preset" ? ! key.startsWith ("fx:") : key == "fx:" + currentFx;
    return same ? selected : 0;
}

void Editor::selectZone (int id)
{
    selected = id;
    proc.timeline.selectedId = id;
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
            juce::ignoreUnused (key);
        }
    loadPanel();
    repaint();
}

void Editor::loadPanel()
{
    juce::ScopedValueSetter<bool> sv (loading, true);
    const FxLayer* src = nullptr;
    if (auto* r = proc.timeline.findRegion (editTarget())) if (! r->layers.empty()) src = &r->layers[0];
    if (src == nullptr) src = &defaults (currentFx);

    const bool isPreset = currentFx == "preset";
    auto* c = fx::findCard (currentFx);
    const auto col = isPreset ? juce::Colour (0xffc9d1cb) : juce::Colour (c->colour);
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
    if (const int target = editTarget(); target != 0)
        if (auto* r = tl.findRegion (target))
        {
            auto layers = r->layers;
            if (! layers.empty()) change (layers[0]);
            tl.setLayers (target, layers);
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
    // recorre toda la libreria (fabrica + tus presets)
    const auto keys = proc.presets.allKeys();
    if (keys.isEmpty()) return;
    int i = juce::jmax (0, keys.indexOf (libraryKey));
    i = (i + delta + keys.size()) % keys.size();
    choosePreset (keys[i]);
}

void Editor::choosePreset (const juce::String& key)
{
    if (proc.presets.find (key) == nullptr) return;
    libraryKey = key;
    proc.timeline.libraryKey = libraryKey;
    proc.presets.addRecent (key);
    if (auto* r = proc.timeline.findRegion (editTarget()); r != nullptr && ! r->layers.empty() && ! r->layers[0].presetKey.startsWith ("fx:"))
    {
        proc.timeline.pushUndo();
        auto l = r->layers; auto nl = defaults ("preset"); l[0] = nl;
        proc.timeline.setLayers (selected, l);
    }
    selectFx ("preset");
    refreshFavStar();
}

void Editor::refreshFavStar()
{
    const bool on = proc.presets.isFavourite (libraryKey);
    presetFav.setButtonText (juce::String (juce::CharPointer_UTF8 (on ? "\xe2\x98\x85" : "\xe2\x98\x86")));
    presetFav.setColour (juce::TextButton::textColourOffId, on ? juce::Colour (0xffffd75e) : dim);
    presetFav.repaint();
}

void Editor::zonesChanged()
{
    // la eleccion solo se suelta si esa zona ya no existe (la borraste)
    if (proc.timeline.findRegion (selected) == nullptr) { selected = 0; proc.timeline.selectedId = 0; }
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
    m.addItem (6, "BPM: seguir a FL Studio", true, ! proc.bpmManual.load());
    m.addItem (7, "BPM: manual (" + juce::String (proc.manualBpm > 0 ? proc.manualBpm : proc.effectiveBpm(), 1) + ")", true, proc.bpmManual.load());
    m.addSeparator();
    m.addItem (3, "Volver a buscar los finales de frase");
    m.addItem (4, "Ver toda la voz");
    m.addItem (5, "Borrar la voz capturada (empezar de nuevo)");
    m.addSeparator();
    for (int i = 0; i < 5; ++i) { const int pc[] = { 60, 75, 90, 110, 130 }; size.addItem (10 + i, juce::String (pc[i]) + "%"); }
    m.addSubMenu ("Tamano de la ventana", size);
    juce::PopupMenu im;
    const int cur = introMode();
    im.addItem (20, "Siempre", true, cur == 0);
    im.addItem (21, "Una vez por sesion", true, cur == 1);
    im.addItem (22, "Nunca", true, cur == 2);
    im.addSeparator();
    im.addItem (23, "Ver la intro ahora");
    m.addSubMenu ("Intro al abrir", im);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuB), [this] (int r)
    {
        if (r == 1) setLive (! proc.liveMode.load());
        if (r == 2) { auto* prm = proc.apvts.getParameter ("smart"); prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f); }
        if (r == 3) { proc.timeline.analyseNow(); wave.repaint(); }
        if (r == 6) setBpmManual (false);
        if (r == 7) setBpmManual (true);
        if (r == 4) { wave.showAll(); wave.repaint(); }
        if (r == 5) { proc.timeline.pushUndo(); proc.timeline.clearCapture(); zonesChanged(); }
        if (r >= 20 && r <= 22) setIntroMode (r - 20);
        if (r == 23) intro.start();
        if (r >= 10 && r < 20) { const int pc[] = { 60, 75, 90, 110, 130 }; setSize (baseW * pc[r - 10] / 100, baseH * pc[r - 10] / 100); }
    });
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    auto& tl = proc.timeline;
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { tl.undo(); zonesChanged(); selectZone (selected); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
        || k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)) { tl.redo(); zonesChanged(); selectZone (selected); return true; }
    if ((k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) && selected != 0)
    { tl.pushUndo(); tl.removeRegion (selected); selectZone (0); zonesChanged(); return true; }
    if (k.getTextCharacter() == '+' || k.getTextCharacter() == '=') { wave.zoomStep (1); return true; }
    if (k.getTextCharacter() == '-') { wave.zoomStep (-1); return true; }
    if (k.getTextCharacter() == 'b') { tools[0].triggerClick(); return true; }
    if (k.getTextCharacter() == 'e') { tools[1].triggerClick(); return true; }
    if (k.getTextCharacter() == 'c') { tools[2].triggerClick(); return true; }
    if (k.getTextCharacter() == 'h') { tools[3].triggerClick(); return true; }
    return false;
}

void Editor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (&content).position;
    if (bpmBox.toFloat().contains (p))
    {
        // franja de abajo del cuadro = interruptor SYNC FL / MANUAL (a proposito, no por accidente)
        if (p.y >= (float) bpmBox.getBottom() - 13.0f) { setBpmManual (! proc.bpmManual.load()); return; }
        if (proc.bpmManual.load() || proc.hostBpm.load() <= 0) { draggingBpm = true; bpmDragStart = proc.effectiveBpm(); }
    }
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
    setManualBpmValue (bpmDragStart - e.getDistanceFromDragStartY() * 0.25);
}

void Editor::setManualBpmValue (double v)
{
    proc.manualBpm = juce::jlimit (40.0, 240.0, std::round (v * 10.0) / 10.0);
    if (proc.hostBpm.load() > 0) proc.bpmManual.store (true);
    repaint();
}

void Editor::setBpmManual (bool on)
{
    if (on && proc.manualBpm <= 0) proc.manualBpm = proc.effectiveBpm();   // empieza desde el tempo actual
    proc.bpmManual.store (on);
    repaint();
}

void Editor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (bpmBox.toFloat().contains (e.getEventRelativeTo (&content).position) && (proc.bpmManual.load() || proc.hostBpm.load() <= 0))
        setManualBpmValue (std::round (proc.effectiveBpm()) + (w.deltaY > 0 ? 1.0 : -1.0));
}

void Editor::mouseUp (const juce::MouseEvent&) { draggingBpm = false; }

void Editor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (&content).position;
    if (bpmBox.toFloat().contains (p) && p.y < (float) bpmBox.getBottom() - 13.0f)
    {
        // doble clic: escribir el BPM (pasa a MANUAL)
        bpmEdit.setText (juce::String (proc.effectiveBpm(), std::abs (proc.effectiveBpm() - std::round (proc.effectiveBpm())) < 0.01 ? 0 : 1), false);
        bpmEdit.setBounds (bpmBox.reduced (4, 12).translated (0, 1));
        bpmEdit.setVisible (true);
        bpmEdit.grabKeyboardFocus();
        bpmEdit.selectAll();
    }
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
    refreshFavStar();
    repaint (hintArea.transformedBy (content.getTransform()));
    repaint (bpmBox.transformedBy (content.getTransform()).expanded (4));
    if (style == Style::lab) repaint (juce::Rectangle<int> (70, 50, 230, 16).transformedBy (content.getTransform()));
}

void Editor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setBounds (0, 0, baseW, baseH);
    content.setTransform (juce::AffineTransform::scale (s));
    layout();
    intro.setBounds (getLocalBounds());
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
    presetName.setBounds (356, 28, 200, 34);
    presetFav.setBounds (560, 28, 34, 34);
    presetNext.setBounds (598, 28, 34, 34);
    autoB.setBounds (646, 28, 70, 34);
    bpmBox = { 728, 24, 78, 42 };
    sigBox = { 814, 24, 64, 42 };
    menuB.setBounds (888, 28, 40, 34);

    // barra de herramientas
    int x = 30;
    for (auto& t : tools) { t.setBounds (x, 92, 38, 32); x += 42; }
    capture.setBounds (206, 92, 100, 32);
    zoomOut.setBounds (312, 92, 26, 32);
    zoomIn.setBounds (340, 92, 26, 32);
    zoomFit.setBounds (368, 92, 32, 32);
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
    if (style == Style::terminal)
    {   // TERMINAL: negro plano; la estructura la dan lineas de 1 px
        g.setColour (bg0); g.fillRect (all);
        g.setColour (line); g.drawRect (all.reduced (6.0f), 1.0f);
        g.drawHorizontalLine (80, 24.0f, 976.0f);
    }
    else
    {
        // placa frontal: grafito cepillado con luz de estudio (textura fisica cacheada)
        g.drawImage (brushedPlate(), all, juce::RectanglePlacement::stretchToFit);
        if (style == Style::lab) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (all); }   // LAB: placa mas oscura
        auto frame = all.reduced (6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.drawRoundedRectangle (all.reduced (0.5f), 2.0f, 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), 0, frame.getY(), juce::Colours::white.withAlpha (0.02f), 0, frame.getBottom(), false));
        g.drawRoundedRectangle (frame, 3.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (frame.expanded (1.0f), 4.0f, 1.0f);
        if (style == Style::anodized)
            for (auto p : { juce::Point<float> (18, 18), { (float) baseW - 18, 18 }, { 18, (float) baseH - 18 }, { (float) baseW - 18, (float) baseH - 18 } })
                screw (g, p, p.x * 0.013f + p.y * 0.021f);
        engrave (g, 24.0f, 976.0f, 80.0f);
    }
    // marca: simbolo + LUDDY
    logo::drawMark (g, logo::brand, { 28, 30, 30, 30 }, 0, bg0);
    g.setColour (text);
    g.setFont (juce::Font (juce::FontOptions (inter (2)).withHeight (19.0f)).withExtraKerningFactor (0.32f));
    g.drawText ("LUDDY", juce::Rectangle<float> (72, 28, 200, 22), juce::Justification::centredLeft);
    if (style == Style::lab)
    {
        // estado del sistema en microtexto: datos reales, no decoracion
        const double srr = proc.getSampleRate();
        const bool cap = proc.timeline.captureOn.load() && proc.timeline.uiPlaying.load();
        juce::String st;
        st << "SR " << juce::String (srr / 1000.0, 1) << "K  BUF " << proc.getBlockSize() << "  ZN " << juce::String ((int) proc.timeline.getRegions().size()).paddedLeft ('0', 2);
        g.setColour (dim); g.setFont (M (8.5f, 0, 0.02f));
        g.drawText (st, juce::Rectangle<float> (73, 52, 190, 12), juce::Justification::centredLeft);
        g.setColour (cap ? accent : faint);
        g.fillRect (240.0f, 56.0f, 4.0f, 4.0f);
        g.setFont (M (8.5f, 0, 0.02f));
        g.drawText (cap ? "REC" : "IDLE", juce::Rectangle<float> (248, 52, 40, 12), juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (dim);
        g.setFont (F (8.5f, 2, 0.22f));
        g.drawText (style == Style::terminal ? "vocal_signal_system" : "VOCAL SIGNAL SYSTEM", juce::Rectangle<float> (73, 52, 240, 12), juce::Justification::centredLeft);
    }

    // BPM / compas
    auto box = [&] (juce::Rectangle<int> r, const juce::String& label, const juce::String& value, const juce::String& sub)
    {
        auto rf = r.toFloat();
        recess (g, rf, 3.0f, ink);
        g.setColour (dim); g.setFont (F (8.0f, 2, 0.18f));
        g.drawText (label, rf.withHeight (14).translated (0, 3), juce::Justification::centred);
        g.setColour (accent); g.setFont (F (16.0f, 2, 0.02f));
        g.drawText (value, rf.withTrimmedTop (13).withHeight (19), juce::Justification::centred);
        g.setColour (faint); g.setFont (F (7.5f, 1, 0.1f));
        g.drawText (sub, rf.withTrimmedTop (31).withHeight (10), juce::Justification::centred);
    };
    const double bpm = proc.effectiveBpm();
    const bool fromHost = proc.hostBpm.load() > 0;
    box (bpmBox, "BPM", std::abs (bpm - std::round (bpm)) < 0.01 ? juce::String ((int) std::round (bpm)) : juce::String (bpm, 1),
         "");
    {
        // interruptor de dos posiciones en la base del cuadro: FL (sigue al proyecto) | MAN (tu numero)
        const bool man = proc.bpmManual.load() || ! fromHost;
        auto strip = bpmBox.toFloat().withTop ((float) bpmBox.getBottom() - 12.0f).reduced (4.0f, 1.0f);
        auto lft = strip.withWidth (strip.getWidth() * 0.5f), rgt = strip.withTrimmedLeft (strip.getWidth() * 0.5f);
        g.setColour (line); g.drawVerticalLine ((int) lft.getRight(), strip.getY() + 1, strip.getBottom() - 1);
        g.setFont (F (9.5f, 2, 0.08f));
        g.setColour (! man ? accent : faint); g.drawText (fromHost ? "FL" : "FL --", lft, juce::Justification::centred);
        g.setColour (man ? accent2 : faint);  g.drawText ("MAN", rgt, juce::Justification::centred);
    }
    box (sigBox, "COMPAS", juce::String (proc.sigNum.load()) + "/" + juce::String (proc.sigDen.load()), "");

    // separadores de la barra (ranuras grabadas)
    for (int x : { 198, 404 })
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawVerticalLine (x, 96, 122);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawVerticalLine (x + 1, 96, 122);
    }
    // labio de la pantalla empotrada (la pantalla se pinta encima)
    {
        auto wr = juce::Rectangle<float> (24, 134, 952, 318);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (wr.expanded (1.5f).translated (0, 1.0f), 5.0f, 1.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 6, { 0, -1 }).drawForRectangle (g, wr.expanded (1).toNearestInt());
    }

    // panel del efecto
    recess (g, panelArea.toFloat(), 4.0f, panel.withAlpha (style == Style::lab ? 0.45f : 0.72f));
    if (style == Style::lab)
    {   // marcas de registro en las esquinas (como un panel de instrumento)
        auto pr = panelArea.toFloat().reduced (5.0f);
        g.setColour (accent.withAlpha (0.45f));
        for (auto c : { pr.getTopLeft(), pr.getTopRight(), pr.getBottomLeft(), pr.getBottomRight() })
        {
            const float sx = c.x < pr.getCentreX() ? 1.0f : -1.0f, sy = c.y < pr.getCentreY() ? 1.0f : -1.0f;
            g.fillRect (juce::Rectangle<float> (c.x, c.y, 8.0f * sx, 1.0f).withPosition (sx > 0 ? c.x : c.x - 8, c.y));
            g.fillRect (juce::Rectangle<float> (sx > 0 ? c.x : c.x - 1, sy > 0 ? c.y : c.y - 8, 1.0f, 8.0f));
        }
    }
    const bool isPreset = currentFx == "preset";
    auto* c = fx::findCard (currentFx);
    const auto col = isPreset ? juce::Colour (0xffc9d1cb) : juce::Colour (c->colour);
    g.setColour (col);
    g.fillRect (44, 534, 52, 2);
    g.setFont (F (21.0f, 2, 0.12f));
    g.drawText (isPreset ? "PRESET" : juce::String (c->name), juce::Rectangle<int> (44, 544, 290, 28), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (F (12.5f));
    const juce::String desc = isPreset ? (proc.presets.find (libraryKey) ? proc.presets.find (libraryKey)->description : juce::String())
                                       : juce::String::fromUTF8 (c->desc);
    g.drawFittedText (desc, juce::Rectangle<int> (44, 576, 290, 54), juce::Justification::topLeft, 3, 1.0f);
    const auto* sel = proc.timeline.findRegion (editTarget());
    if (auto* chosen = proc.timeline.findRegion (selected))
    {
        // estado de la zona elegida: SELECCIONADA + LISTA / CARGANDO / ERROR, sin ventanas emergentes
        const auto st = proc.timeline.zoneState (chosen->id);
        const juce::String stTxt = st == Timeline::ZoneState::ready ? "LISTA" : st == Timeline::ZoneState::loading ? "CARGANDO" : "ERROR";
        const auto stCol = st == Timeline::ZoneState::ready ? accent : st == Timeline::ZoneState::loading ? dim : juce::Colour (0xffff4d4d);
        auto pr = juce::Rectangle<float> (190, 528, 146, 16);
        g.setColour (ink); g.fillRoundedRectangle (pr, 2.0f);
        g.setColour (line); g.drawRoundedRectangle (pr.reduced (0.5f), 2.0f, 1.0f);
        g.setColour (stCol); g.fillEllipse (pr.getX() + 7, pr.getCentreY() - 2.5f, 5, 5);
        g.setFont (F (8.5f, 2, 0.12f));
        g.setColour (text.withAlpha (0.85f));
        g.drawText ("SELECCIONADA / " + stTxt, pr.withTrimmedLeft (17), juce::Justification::centredLeft);
    }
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
        g.setColour (dim);
        g.setFont (F (9.5f, 2, 0.16f));
        g.drawText (name, juce::Rectangle<int> (kb.getX() - 20, kb.getBottom() + 2, kb.getWidth() + 40, 14), juce::Justification::centred);
        // lectura numerica en una ventanita oscura
        const auto vr = juce::Rectangle<int> (kb.getCentreX() - 38, kb.getBottom() + 19, 76, 20);
        g.setColour (ink); g.fillRoundedRectangle (vr.toFloat(), 2.0f);
        g.setColour (line); g.drawRoundedRectangle (vr.toFloat().reduced (0.5f), 2.0f, 1.0f);
        g.setColour (col);
        g.setFont (F (12.0f, 2, 0.04f));
        const float v = (float) knobs[(size_t) i].getValue();
        g.drawText (isPreset ? juce::String (juce::roundToInt (v * 100)) + "%" : fx::knobText (currentFx, i, v, proc.effectiveBpm()),
                    vr, juce::Justification::centred);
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
    recess (g, hintArea.toFloat(), 3.0f, ink.withAlpha (0.85f));
    if (style == Style::anodized)
    {
        g.setColour (text);
        g.setFont (F (10.0f, 2, 0.16f));
        g.drawText ("PANTALLA", hintArea.withTrimmedLeft (16).withWidth (90), juce::Justification::centredLeft);
    }
    else
    {   // linea de comandos: el aviso es la "salida" del sistema
        g.setColour (accent);
        g.setFont (M (11.0f, 1));
        g.drawText ("luddy:~$", hintArea.withTrimmedLeft (16).withWidth (90), juce::Justification::centredLeft);
    }
    g.setColour (dim);
    g.setFont (F (12.0f));
    auto hint = wave.hint;
    if (hint.isEmpty())
    {
        if (proc.timeline.getMaxPos() <= 0) hint = "Dale play en FL con la voz sonando: LUDDY la escucha y la dibuja.";
        else hint = "Dibuja el efecto sobre la voz y dale play en FL: ya suena y sale en el export. Dos dedos arriba/abajo = zoom.";
    }
    const double sr = proc.timeline.getSampleRate();
    juce::String right;
    if (sr > 0 && proc.timeline.getMaxPos() > 0)
        right = fmtTime ((double) proc.timeline.getMaxPos() / sr) + " capturado  |  " + juce::String ((int) proc.timeline.getRegions().size()) + " zonas";
    g.drawText (hint, hintArea.withTrimmedLeft (style == Style::anodized ? 110 : 96).withTrimmedRight (220), juce::Justification::centredLeft);
    if (style != Style::anodized && (juce::Time::getMillisecondCounter() / 530) % 2 == 0)
    {   // cursor de bloque que parpadea al final del texto
        const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), hint);
        const float cx = (float) hintArea.getX() + 96 + juce::jmin (tw + 4.0f, (float) hintArea.getWidth() - 330);
        g.setColour (accent.withAlpha (0.85f));
        g.fillRect (cx, (float) hintArea.getCentreY() - 6, 6.0f, 12.0f);
    }
    g.setColour (faint);
    g.setFont (F (10.5f, 1));
    g.drawText (right, hintArea.withTrimmedRight (16), juce::Justification::centredRight);
    g.setColour (faint.withAlpha (0.6f));
    g.setFont (F (8.5f, 1, 0.2f));
    g.drawText (juce::String ("v") + LUDDY_VERSION, juce::Rectangle<int> (30, baseH - 12, 90, 10), juce::Justification::centredLeft);
}
