#pragma once
#include <juce_graphics/juce_graphics.h>

//==============================================================================
// Identidad LUDDY
//
// SIMBOLO "L-ECO": una L geometrica cuyo pie se convierte en dos ecos que se acortan
// (la voz + su cola: lo que hace el plugin). El corte en diagonal arriba del trazo
// es la "edicion" sobre la voz. Construido en una reticula de 100 x 100.
//
// LOGOTIPO: letras dibujadas a mano (no es una fuente): trazo unico de grosor constante,
// esquinas rectas, curvas de radio fijo. La L repite el corte diagonal del simbolo y
// las dos D comparten curva, como un eco una de la otra.
//==============================================================================
namespace luddy::logo
{
    // Simbolo en un cuadro de 100 x 100
    inline juce::Path symbolBody()      // la L (con corte diagonal)
    {
        juce::Path p;
        p.startNewSubPath (16, 24);     // corte diagonal arriba
        p.lineTo (36, 10);
        p.lineTo (36, 70);
        p.lineTo (62, 70);
        p.lineTo (62, 90);
        p.lineTo (16, 90);
        p.closeSubPath();
        return p;
    }
    inline juce::Path symbolEchoes()    // los dos ecos
    {
        juce::Path p;
        p.addRectangle (68, 70, 14, 20);
        p.addRectangle (88, 76, 7, 14);
        return p;
    }
    inline juce::Path symbol() { auto p = symbolBody(); p.addPath (symbolEchoes()); return p; }

    // Logotipo: altura de mayuscula 100, trazo 17. Devuelve el ancho total en w.
    inline juce::Path wordmark (float& totalW)
    {
        constexpr float H = 100, s = 17, gap = 13;
        juce::Path out;
        float x = 0;
        juce::PathStrokeType st (s, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);

        // L: mismo corte diagonal que el simbolo
        {
            juce::Path l;
            l.startNewSubPath (x, 12); l.lineTo (x + s, 0); l.lineTo (x + s, H - s); l.lineTo (x + 58, H - s);
            l.lineTo (x + 58, H); l.lineTo (x, H); l.closeSubPath();
            out.addPath (l);
            x += 58 + gap;
        }
        // U
        {
            const float w = 66, r = (w - s) * 0.5f;
            juce::Path c;
            c.startNewSubPath (x + s * 0.5f, 0);
            c.lineTo (x + s * 0.5f, H - s * 0.5f - r);
            c.addCentredArc (x + w * 0.5f, H - s * 0.5f - r, r, r, 0, juce::MathConstants<float>::pi * 1.5f, juce::MathConstants<float>::halfPi, false);
            c.lineTo (x + w - s * 0.5f, 0);
            juce::Path u; st.createStrokedPath (u, c);
            out.addPath (u);
            x += w + gap;
        }
        // D D: dos D gemelas
        for (int k = 0; k < 2; ++k)
        {
            const float w = 64, r = 30;
            juce::Path c;
            c.addRoundedRectangle (x + s * 0.5f, s * 0.5f, w - s, H - s, r, r, false, true, false, true);
            juce::Path d; st.createStrokedPath (d, c);
            out.addPath (d);
            x += w + gap;
        }
        // Y
        {
            const float w = 70, joinY = 50;
            juce::Path c;
            c.startNewSubPath (x + 4, 0);
            c.lineTo (x + w * 0.5f, joinY);
            c.lineTo (x + w - 4, 0);
            c.startNewSubPath (x + w * 0.5f, joinY - 4);
            c.lineTo (x + w * 0.5f, H);
            juce::Path y; st.createStrokedPath (y, c);
            out.addPath (y);
            juce::Path clip; clip.addRectangle (x - 10, 0, w + 20, H);
            x += w;
        }
        totalW = x;
        return out;
    }



    // Creciente exacta: circulo 1 menos circulo 2 (dos arcos entre sus cruces)
    inline juce::Path crescent (float x1, float y1, float r1, float x2, float y2, float r2)
    {
        const float dx = x2 - x1, dy = y2 - y1, d = std::sqrt (dx * dx + dy * dy);
        const float a = (r1 * r1 - r2 * r2 + d * d) / (2 * d), h = std::sqrt (juce::jmax (0.0f, r1 * r1 - a * a));
        const float mx = x1 + a * dx / d, my = y1 + a * dy / d;
        const juce::Point<float> P (mx + h * dy / d, my - h * dx / d), Q (mx - h * dy / d, my + h * dx / d);
        auto ang = [] (float cx, float cy, juce::Point<float> p) { return std::atan2 (p.x - cx, -(p.y - cy)); };
        auto pick = [] (float cx, float cy, float r, float s, float e, auto test)
        {   // elige el sentido del arco cuyo punto medio cumple test
            const float tp = juce::MathConstants<float>::twoPi;
            float e1 = e; while (e1 <= s) e1 += tp;           // sentido horario
            const float m = (s + e1) * 0.5f;
            if (test (cx + r * std::sin (m), cy - r * std::cos (m))) return e1;
            return e1 - tp;
        };
        auto in2 = [&] (float x, float y) { return (x - x2) * (x - x2) + (y - y2) * (y - y2) < r2 * r2; };
        auto in1 = [&] (float x, float y) { return (x - x1) * (x - x1) + (y - y1) * (y - y1) < r1 * r1; };
        const float s1 = ang (x1, y1, P), e1 = pick (x1, y1, r1, s1, ang (x1, y1, Q), [&] (float x, float y) { return ! in2 (x, y); });
        const float s2 = ang (x2, y2, Q), e2 = pick (x2, y2, r2, s2, ang (x2, y2, P), [&] (float x, float y) { return in1 (x, y); });
        juce::Path c;
        c.addCentredArc (x1, y1, r1, r1, 0, s1, e1, true);
        c.addCentredArc (x2, y2, r2, r2, 0, s2, e2, false);
        c.closeSubPath();
        return c;
    }

    //==========================================================================
    // Concepto activo de la marca: 0 Deck Moon, 1 Wheel Eclipse, 2 Moon Ollie
    inline constexpr int brand = 2;

    // Conceptos luna + skate (caja 100 x 100). main = forma principal, accent = detalle neon
    struct Mark { juce::Path main, accent; };

    // A) "DECK MOON": una luna creciente acostada que ES la tabla vista de lado
    //    (las puntas son el nose y el tail), con dos ruedas neon debajo.
    inline Mark conceptDeckMoon()
    {
        Mark m;
        m.main = crescent (50, 20, 44, 50, 7, 44);           // luna acostada = tabla (nose y tail arriba)
        m.accent.addEllipse (28 - 6.5f, 72 - 6.5f, 13, 13);
        m.accent.addEllipse (72 - 6.5f, 72 - 6.5f, 13, 13);
        return m;
    }

    // B) "WHEEL ECLIPSE": una rueda de skate eclipsada: el aro se vuelve luna creciente,
    //    el rodamiento queda en el centro y tres barras de frecuencia marcan el movimiento.
    inline Mark conceptWheelEclipse()
    {
        Mark m;
        m.main = crescent (58, 50, 34, 68, 44, 29);         // aro creciente
        m.accent.setUsingNonZeroWinding (false);
        m.accent.addEllipse (58 - 9, 50 - 9, 18, 18);       // rodamiento
        m.accent.addEllipse (58 - 3.5f, 50 - 3.5f, 7, 7);
        m.accent.addRoundedRectangle (4, 34, 14, 4, 2);     // barras de frecuencia / velocidad
        m.accent.addRoundedRectangle (0, 48, 18, 4, 2);
        m.accent.addRoundedRectangle (8, 62, 10, 4, 2);
        return m;
    }

    // C) "MOON OLLIE": luna creciente vertical y una tabla vista desde arriba que la cruza
    //    en diagonal (ollie), separada por un corte de espacio negativo; 4 tornillos huecos.
    inline juce::Path deckTop()
    {
        juce::Path d;
        d.addRoundedRectangle (-38, -9, 76, 18, 9);
        juce::Path holes;
        for (float x : { -24.0f, -18.0f, 18.0f, 24.0f })
            for (float y : { -3.5f, 3.5f })
                d.addEllipse (x - 1.3f, y - 1.3f, 2.6f, 2.6f);
        d.setUsingNonZeroWinding (false);
        return d;
    }
    inline Mark conceptMoonOllie()
    {
        Mark m;
        auto cres = crescent (46, 50, 40, 64, 42, 34);
        const auto t = juce::AffineTransform::rotation (-0.52f).translated (60, 52);
        // corte: restar una tabla un poco mas grande para dejar aire entre luna y tabla
        juce::Path gap; gap.addRoundedRectangle (-41, -12, 82, 24, 12);
        gap.applyTransform (t);
        // la luna recortada: rellenamos la creciente y luego pintamos el corte de fondo al dibujar
        m.main = cres;
        auto d = deckTop(); d.applyTransform (t);
        m.accent = d;
        return m;
    }
    inline juce::Path ollieGap()
    {
        juce::Path gap; gap.addRoundedRectangle (-41.5f, -12.5f, 83, 25, 12.5f);
        gap.applyTransform (juce::AffineTransform::rotation (-0.52f).translated (60, 52));
        return gap;
    }

    inline Mark markFor (int concept) { return concept == 0 ? conceptDeckMoon() : concept == 1 ? conceptWheelEclipse() : conceptMoonOllie(); }

    // Pinta un concepto. style: 0 neon sobre negro, 1 monocromo, 2 cromo + neon
    inline void drawMark (juce::Graphics& g, int concept, juce::Rectangle<float> r, int style, juce::Colour bgCol,
                          juce::Colour neon = juce::Colour (0xff39ff14))
    {
        const Mark m = concept == 0 ? conceptDeckMoon() : concept == 1 ? conceptWheelEclipse() : conceptMoonOllie();
        const float sz = juce::jmin (r.getWidth(), r.getHeight());
        const auto t = juce::AffineTransform::scale (sz / 100.0f).translated (r.getCentreX() - sz * 0.5f, r.getCentreY() - sz * 0.5f);
        const auto white = juce::Colour (0xfff1f5f1);
        auto mainP = m.main; mainP.applyTransform (t);
        if (style == 2)
        {
            const auto bb = mainP.getBounds();
            juce::ColourGradient cg (juce::Colour (0xfff7f9f8), bb.getX(), bb.getY(), juce::Colour (0xffd9dedb), bb.getRight(), bb.getBottom(), false);
            cg.addColour (0.42, juce::Colour (0xff6f7772));
            cg.addColour (0.55, juce::Colour (0xffeef2ef));
            cg.addColour (0.8, juce::Colour (0xff8d958f));
            g.setGradientFill (cg);
        }
        else g.setColour (style == 1 ? white : white);
        g.fillPath (mainP);
        if (concept == 2) { g.setColour (bgCol); g.fillPath (ollieGap(), t); }
        g.setColour (style == 1 ? white : neon);
        g.fillPath (m.accent, t);
    }

    // Dibuja el simbolo dentro de r. body/echo = colores (monocromo: los dos iguales)
    inline void drawSymbol (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour body, juce::Colour echo)
    {
        const float sz = juce::jmin (r.getWidth(), r.getHeight());
        const auto t = juce::AffineTransform::scale (sz / 100.0f).translated (r.getCentreX() - sz * 0.5f, r.getCentreY() - sz * 0.5f);
        g.setColour (body);
        g.fillPath (symbolBody(), t);
        auto e = symbolEchoes();
        g.setColour (echo);
        g.fillPath (e, t);
    }

    // Dibuja el logotipo con altura de mayuscula h, empezando en (x, y)
    inline float drawWordmark (juce::Graphics& g, float x, float y, float h, juce::Colour c)
    {
        float w = 0;
        auto p = wordmark (w);
        const float s = h / 100.0f;
        g.setColour (c);
        g.fillPath (p, juce::AffineTransform::scale (s).translated (x, y));
        return w * s;
    }
    inline float wordmarkWidth (float h) { float w = 0; wordmark (w); return w * h / 100.0f; }
}
