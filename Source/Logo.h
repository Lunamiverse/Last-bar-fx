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
    //==========================================================================
    // Emblemas abstractos (caja 100 x 100). La luna y el skate solo inspiran:
    // orbita, curvatura, giro, impulso, equilibrio. Nada literal.
    //   main   = metal (cromo / blanco)
    //   cut    = espacio negativo (se pinta con el color de fondo, encima del metal)
    //   accent = detalle neon, restringido
    struct Mark { juce::Path main, cut, accent; };

    inline constexpr int numConcepts = 6;
    inline const char* conceptName (int c)
    {
        static const char* n[] = { "LAST BAR", "SELECT", "TAIL", "ORBIT GAP", "ECHO", "PULSE L" };
        return n[juce::jlimit (0, numConcepts - 1, c)];
    }
    inline const char* conceptIdea (int c)
    {
        static const char* n[] = {
            "Tres compases y el ultimo se vuelve un punto de luz: LUDDY trabaja el final de la frase.",
            "Dos esquinas de seleccion y el bloque elegido: marcas una parte y se queda.",
            "Una senal que termina en curva y se apaga en tres puntos: la cola de la ultima palabra.",
            "Una orbita abierta; el punto de luz cierra el hueco. Movimiento sin dibujar nada literal.",
            "Una linea y sus dos repeticiones, cada vez mas cortas: el eco, en sintaxis de codigo.",
            "Una sola linea forma la L y, al final, un unico pico de senal." };
        return n[juce::jlimit (0, numConcepts - 1, c)];
    }

    // Trazo comun para toda la familia: grosor fijo 7/100, puntas rectas, uniones en inglete
    inline void strokeInto (juce::Path& dst, const juce::Path& src, float w = 7.0f, bool round = false)
    {
        juce::Path o;
        juce::PathStrokeType (w, juce::PathStrokeType::mitered, round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt).createStrokedPath (o, src);
        dst.addPath (o);
    }

    inline Mark lastBar()
    {
        Mark m; juce::Path l;
        for (float x : { 18.0f, 34.0f, 50.0f }) { l.startNewSubPath (x, 22); l.lineTo (x, 78); }
        strokeInto (m.main, l);
        m.accent.addEllipse (73 - 10, 50 - 10, 20, 20);
        return m;
    }
    inline Mark select()
    {
        Mark m; juce::Path l;
        l.startNewSubPath (16, 44); l.lineTo (16, 16); l.lineTo (44, 16);
        l.startNewSubPath (84, 56); l.lineTo (84, 84); l.lineTo (56, 84);
        juce::Path o;
        juce::PathStrokeType (7.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square).createStrokedPath (o, l);
        m.main = o;
        m.accent.addRectangle (41, 41, 18, 18);
        return m;
    }
    inline Mark tail()
    {
        Mark m; juce::Path l;
        l.startNewSubPath (10, 30); l.lineTo (52, 30);
        l.addCentredArc (52, 52, 22, 22, 0, 0.0f, juce::MathConstants<float>::halfPi, false);
        strokeInto (m.main, l);
        const float r[] = { 4.0f, 3.2f, 2.4f };
        for (int k = 0; k < 3; ++k) m.accent.addEllipse (74 - r[k], 66 + k * 11.0f - r[k], r[k] * 2, r[k] * 2);
        return m;
    }
    inline Mark orbitGap()
    {
        Mark m; juce::Path l;
        const float gap = 0.62f, at = 0.78f;          // hueco centrado arriba a la derecha
        l.addCentredArc (50, 50, 32, 32, 0, at + gap * 0.5f, at - gap * 0.5f + juce::MathConstants<float>::twoPi, true);
        strokeInto (m.main, l);
        m.accent.addEllipse (50 + 32 * std::sin (at) - 7, 50 - 32 * std::cos (at) - 7, 14, 14);
        return m;
    }
    inline Mark echo()
    {
        Mark m;
        const float dx = 0.5f, dy = -0.866f;          // 60 grados
        const float lens[] = { 64, 46, 28 }, xs[] = { 18, 42, 66 };
        for (int k = 0; k < 3; ++k)
        {
            juce::Path l; l.startNewSubPath (xs[k], 84); l.lineTo (xs[k] + dx * lens[k], 84 + dy * lens[k]);
            strokeInto (k == 2 ? m.accent : m.main, l);
        }
        return m;
    }
    inline Mark pulseL()
    {
        Mark m; juce::Path l;
        l.startNewSubPath (22, 12); l.lineTo (22, 80); l.lineTo (48, 80); l.lineTo (56, 50); l.lineTo (64, 80); l.lineTo (80, 80);
        strokeInto (m.main, l);
        m.accent.addEllipse (88 - 4.5f, 80 - 4.5f, 9, 9);
        return m;
    }

    // Emblema activo de la marca
    inline constexpr int brand = 0;

    inline Mark markFor (int concept)
    {
        switch (concept)
        {
            case 0: return lastBar();
            case 1: return select();
            case 2: return tail();
            case 3: return orbitGap();
            case 4: return echo();
            default: return pulseL();
        }
    }

    // Pinta un emblema. style: 0 blanco + neon, 1 monocromo, 2 cromo + neon
    inline void drawMark (juce::Graphics& g, int concept, juce::Rectangle<float> r, int style, juce::Colour bgCol,
                          juce::Colour neon = juce::Colour (0xff39ff14))
    {
        const Mark m = markFor (concept);
        const float sz = juce::jmin (r.getWidth(), r.getHeight());
        const auto t = juce::AffineTransform::scale (sz / 100.0f).translated (r.getCentreX() - sz * 0.5f, r.getCentreY() - sz * 0.5f);
        const auto white = juce::Colour (0xfff1f5f1);
        auto mainP = m.main; mainP.applyTransform (t);
        if (style == 2)
        {
            const auto bb = mainP.getBounds();
            juce::ColourGradient cg (juce::Colour (0xfff7f9f8), bb.getX(), bb.getY(), juce::Colour (0xff59615c), bb.getX(), bb.getBottom(), false);
            cg.addColour (0.38, juce::Colour (0xffb9c1bc));
            cg.addColour (0.5, juce::Colour (0xff2f3531));
            cg.addColour (0.58, juce::Colour (0xffe6ebe8));
            cg.addColour (0.85, juce::Colour (0xff8a928c));
            g.setGradientFill (cg);
        }
        else g.setColour (white);
        g.fillPath (mainP);
        g.setColour (bgCol);
        g.fillPath (m.cut, t);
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
