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
        static const char* n[] = { "ORBIT SHEAR", "PHASE STEP", "MOMENTUM", "GYRO", "SIGNAL SPLIT", "MONOLITH" };
        return n[juce::jlimit (0, numConcepts - 1, c)];
    }
    inline const char* conceptIdea (int c)
    {
        static const char* n[] = {
            "Una orbita cortada en diagonal: las dos mitades se deslizan (impulso). Nucleo neon.",
            "Dos medios discos escalonados giran sobre un eje neon: equilibrio y rotacion.",
            "Tres barras de velocidad mordidas por una curva celeste; la orbita queda en neon.",
            "Dos anillos orbitales cruzados que flotan; uno de metal, uno de luz.",
            "Un disco partido por una onda: el corte ES la senal, y se desplaza.",
            "Un bloque esculpido con un vacio orbital y tres ranuras de frecuencia." };
        return n[juce::jlimit (0, numConcepts - 1, c)];
    }

    inline juce::Path halfRing (float cx, float cy, float ro, float ri, float a0)
    {
        const float pi = juce::MathConstants<float>::pi;
        juce::Path p;
        p.addCentredArc (cx, cy, ro, ro, 0, a0, a0 + pi, true);
        p.addCentredArc (cx, cy, ri, ri, 0, a0 + pi, a0, false);
        p.closeSubPath();
        return p;
    }

    // 1) ORBIT SHEAR
    inline Mark orbitShear()
    {
        Mark m;
        const float ang = -0.62f;                                   // angulo del corte
        const juce::Point<float> along (std::cos (ang), std::sin (ang)), perp (-std::sin (ang), std::cos (ang));
        const float a0 = juce::MathConstants<float>::halfPi + ang;  // el corte coincide con el diametro
        // version refinada: aro mas grueso, deslizamiento de 7 y aire de 3 (se lee a 16 px)
        auto h1 = halfRing (50, 50, 40, 20.5f, a0);
        auto h2 = halfRing (50, 50, 40, 20.5f, a0 + juce::MathConstants<float>::pi);
        h1.applyTransform (juce::AffineTransform::translation (perp.x * 3.5f + along.x * 7, perp.y * 3.5f + along.y * 7));
        h2.applyTransform (juce::AffineTransform::translation (perp.x * -3.5f - along.x * 7, perp.y * -3.5f - along.y * 7));
        m.main.addPath (h1); m.main.addPath (h2);
        m.accent.addEllipse (50 - 6.5f, 50 - 6.5f, 13, 13);           // nucleo: la unica luz
        return m;
    }

    // 2) PHASE STEP
    inline Mark phaseStep()
    {
        Mark m;
        const float pi = juce::MathConstants<float>::pi;
        juce::Path l; l.addPieSegment (16, 14, 60, 60, pi, 2 * pi, 0);      // medio disco izquierdo (alto)
        juce::Path r; r.addPieSegment (24, 26, 60, 60, 0, pi, 0);           // medio disco derecho (bajo)
        l.applyTransform (juce::AffineTransform::translation (-4, 0));
        r.applyTransform (juce::AffineTransform::translation (4, 0));
        m.main.addPath (l); m.main.addPath (r);
        m.accent.addRoundedRectangle (48.6f, 8, 2.8f, 84, 1.4f);            // eje de giro
        return m;
    }

    // 3) MOMENTUM
    inline Mark momentum()
    {
        Mark m;
        const float cx = 112, cy = 50, R = 40;
        auto edge = [&] (float y) { return cx - std::sqrt (R * R - (y - cy) * (y - cy)); };
        const float ys[] = { 24, 43, 62 }, hgt = 13, lefts[] = { 8, 18, 28 };
        for (int k = 0; k < 3; ++k)
        {
            const float y0 = ys[k], y1 = y0 + hgt;
            juce::Path b;
            b.startNewSubPath (lefts[k] + 6, y0);
            for (float y = y0; y <= y1 + 0.01f; y += 1.0f) b.lineTo (edge (y), y);
            b.lineTo (lefts[k], y1);
            b.closeSubPath();
            m.main.addPath (b);
        }
        juce::Path orbit;
        const float Ra = R + 5, ya = std::asin (30.0f / Ra);
        orbit.addCentredArc (cx, cy, Ra, Ra, 0, -juce::MathConstants<float>::halfPi - ya, -juce::MathConstants<float>::halfPi + ya, true);
        juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (m.accent, orbit);
        return m;
    }

    // 4) GYRO
    inline Mark gyro()
    {
        Mark m;
        juce::Path a, b;
        a.addEllipse (8, 34, 84, 32); a.applyTransform (juce::AffineTransform::rotation (0.5f, 50, 50));
        b.addEllipse (8, 34, 84, 32); b.applyTransform (juce::AffineTransform::rotation (-0.5f, 50, 50));
        juce::PathStrokeType (7.0f).createStrokedPath (m.main, a);
        m.main.addEllipse (50 - 7, 50 - 7, 14, 14);
        juce::PathStrokeType (13.0f).createStrokedPath (m.cut, b);          // aire alrededor del anillo de luz
        juce::PathStrokeType (3.0f).createStrokedPath (m.accent, b);
        // el aire no debe comerse el nucleo
        juce::Path core; core.addEllipse (50 - 7, 50 - 7, 14, 14);
        m.accent.addPath (core);
        return m;
    }

    // 5) SIGNAL SPLIT
    inline juce::Path signalWave()
    {
        juce::Path w;
        for (int i = 0; i <= 84; ++i)
        {
            const float x = 8.0f + i, u = (float) i / 84.0f;
            const float y = 50.0f + 9.0f * std::sin (u * juce::MathConstants<float>::twoPi * 1.5f) * std::sin (u * juce::MathConstants<float>::pi);
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        return w;
    }
    inline Mark signalSplit()
    {
        Mark m;
        juce::Path top, bot;
        top.addEllipse (12, 12, 76, 76);
        bot.addEllipse (12, 12, 76, 76);
        m.main.addEllipse (12, 12, 76, 76);
        auto w = signalWave();
        juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt).createStrokedPath (m.cut, w);
        juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (m.accent, w);
        return m;
    }

    // 6) MONOLITH
    inline Mark monolith()
    {
        Mark m;
        juce::Path body;
        body.addRoundedRectangle (26, 8, 48, 84, 24, 24, true, true, false, false);   // cupula arriba, base recta
        // base biselada en diagonal (inclinacion = movimiento)
        juce::Path slant; slant.startNewSubPath (26, 92); slant.lineTo (74, 92); slant.lineTo (74, 84); slant.closeSubPath();
        m.main = body;
        m.cut = slant;
        m.cut.addEllipse (50 - 13, 32 - 13, 26, 26);                       // vacio orbital
        for (int k = 0; k < 3; ++k)
        {
            const float w = 30.0f - k * 9.0f;
            m.cut.addRectangle (50 - w * 0.5f, 56 + k * 8.0f, w, 3.0f);    // ranuras de frecuencia
        }
        juce::Path rim; rim.addCentredArc (50, 32, 13, 13, 0, 0.6f, 2.6f, true);
        juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (m.accent, rim);
        return m;
    }

    // Emblema activo de la marca (el elegido despues de evaluar los 6)
    inline constexpr int brand = 0;

    inline Mark markFor (int concept)
    {
        switch (concept)
        {
            case 0: return orbitShear();
            case 1: return phaseStep();
            case 2: return momentum();
            case 3: return gyro();
            case 4: return signalSplit();
            default: return monolith();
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
