#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>

//==============================================================================
// CURVA DE EFECTO: cuanto efecto hay (0..1) a lo largo de la zona (x = 0..1).
// Es un dato de la capa: viaja con ella al copiar, deshacer, reordenar y guardar el proyecto.
// Sin puntos = plana al 100% (asi suenan todos los proyectos de antes).
//==============================================================================
struct Curve
{
    struct Point { float x = 0, y = 1; bool operator== (const Point& o) const { return x == o.x && y == o.y; } };
    std::vector<Point> pts;          // ordenados por x; dos puntos con la misma x = salto
    bool smooth = true;
    int shape = -1;                  // forma elegida (solo para la pantalla); -1 = CUSTOM

    bool empty() const { return pts.empty(); }
    bool isFull() const { for (auto& p : pts) if (p.y < 0.9999f) return false; return true; }
    bool operator== (const Curve& o) const { return pts == o.pts && smooth == o.smooth && shape == o.shape; }

    enum Shape { flat, fadeIn, fadeOut, rise, fall, pulse, wave, buildUp, impact, numShapes };
    static const char* shapeName (int s)
    {
        static const char* n[] = { "FLAT", "FADE IN", "FADE OUT", "RISE", "FALL", "PULSE", "WAVE", "BUILD UP", "SUDDEN IMPACT" };
        return s >= 0 && s < numShapes ? n[s] : "CUSTOM";
    }

    // beats = largo de la zona en negras: PULSE y WAVE caen en tiempo con el compas
    static Curve make (int s, double beats)
    {
        Curve c; c.shape = s;
        auto add = [&c] (double x, double y) { c.pts.push_back ({ (float) juce::jlimit (0.0, 1.0, x), (float) juce::jlimit (0.0, 1.0, y) }); };
        switch (s)
        {
            case fadeIn:  add (0, 0); add (0.35, 0.12); add (0.7, 0.55); add (1, 1); break;
            case fadeOut: add (0, 1); add (0.3, 0.55); add (0.65, 0.12); add (1, 0); break;
            case rise:    c.smooth = false; add (0, 0); add (1, 1); break;
            case fall:    c.smooth = false; add (0, 1); add (1, 0); break;
            case pulse:
            {
                c.smooth = false;
                const int k = juce::jlimit (2, 16, juce::roundToInt (beats <= 4.5 ? beats * 2.0 : beats <= 17 ? beats : beats / 4.0));
                for (int i = 0; i < k; ++i) { const double a = (double) i / k, w = 1.0 / k; add (a, 1); add (a + 0.45 * w, 1); add (a + 0.6 * w, 0.08); add (a + w, 0.08); }
                break;
            }
            case wave:
            {
                const int k = juce::jlimit (1, 8, juce::roundToInt (beats / 4.0));
                add (0, 0.15);
                for (int i = 0; i < k; ++i) { add ((i + 0.5) / k, 1); add ((i + 1.0) / k, 0.15); }
                break;
            }
            case buildUp: add (0, 0.05); add (0.25, 0.3); add (0.37, 0.18); add (0.6, 0.6); add (0.7, 0.42); add (0.95, 1); add (1, 1); break;
            case impact:  c.smooth = false; add (0, 0); add (0.5, 0); add (0.5, 1); add (0.62, 1); add (1, 0.15); break;
            default:      c.smooth = false; add (0, 1); add (1, 1); break;
        }
        return c;
    }

    void randomise (juce::Random& r, double beats)
    {
        // los puntos caen en tiempos del compas: al azar, pero musical
        const int k = juce::jlimit (3, 9, juce::roundToInt (beats <= 4.5 ? beats + 1 : beats <= 16.5 ? beats / 2.0 + 1 : beats / 4.0 + 1));
        pts.clear(); shape = -1;
        float last = r.nextFloat();
        for (int i = 0; i < k; ++i)
        {
            float y = r.nextFloat();
            if (std::abs (y - last) < 0.25f) y = y > 0.5f ? y - 0.4f : y + 0.4f;
            last = y;
            pts.push_back ({ (float) i / (float) (k - 1), juce::jlimit (0.0f, 1.0f, y) });
        }
    }

    void sortPoints() { std::stable_sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; }); }

    float eval (float x) const
    {
        const int n = (int) pts.size();
        if (n == 0) return 1.0f;
        if (x < pts.front().x) return pts.front().y;
        if (x >= pts.back().x) return pts.back().y;
        int i = (int) (std::upper_bound (pts.begin(), pts.end(), x, [] (float v, const Point& p) { return v < p.x; }) - pts.begin()) - 1;
        i = juce::jlimit (0, n - 2, i);
        const auto& a = pts[(size_t) i]; const auto& b = pts[(size_t) i + 1];
        const float h = b.x - a.x;
        if (h < 1.0e-6f) return b.y;
        const float t = (x - a.x) / h;
        if (! smooth) return a.y + (b.y - a.y) * t;
        // cubica monotona: pasa por los puntos y nunca se sale de ellos (ni por encima de 100%)
        auto slope = [this, n] (int k) -> float { if (k < 0 || k >= n - 1) return 0.0f; const float d = pts[(size_t) k + 1].x - pts[(size_t) k].x; return d < 1.0e-6f ? 0.0f : (pts[(size_t) k + 1].y - pts[(size_t) k].y) / d; };
        auto tangent = [&] (int k) -> float
        {
            const float l = slope (k - 1), r = slope (k);
            if (k == 0) return r; if (k == n - 1) return l;
            return l * r <= 0 ? 0.0f : 2.0f * l * r / (l + r);
        };
        const float m0 = tangent (i) * h, m1 = tangent (i + 1) * h, t2 = t * t, t3 = t2 * t;
        return juce::jlimit (0.0f, 1.0f, (2 * t3 - 3 * t2 + 1) * a.y + (t3 - 2 * t2 + t) * m0 + (3 * t2 - 2 * t3) * b.y + (t3 - t2) * m1);
    }

    juce::String toString() const
    {
        if (pts.empty()) return {};
        juce::String s (smooth ? "s" : "l"); s << shape;
        for (auto& p : pts) s << ";" << juce::String (p.x, 5) << "," << juce::String (p.y, 4);
        return s;
    }

    static Curve fromString (const juce::String& s)
    {
        Curve c;
        auto parts = juce::StringArray::fromTokens (s, ";", "");
        if (parts.size() < 2) return c;
        c.smooth = parts[0].startsWith ("s"); c.shape = parts[0].substring (1).getIntValue();
        for (int i = 1; i < parts.size() && i < 260; ++i)
        {
            const float x = parts[i].upToFirstOccurrenceOf (",", false, false).getFloatValue(), y = parts[i].fromFirstOccurrenceOf (",", false, false).getFloatValue();
            if (std::isfinite (x) && std::isfinite (y)) c.pts.push_back ({ juce::jlimit (0.0f, 1.0f, x), juce::jlimit (0.0f, 1.0f, y) });
        }
        c.sortPoints();
        return c;
    }
};
