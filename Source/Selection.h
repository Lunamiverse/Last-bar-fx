#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <algorithm>
#include <vector>

//==============================================================================
// SELECCION MULTIPLE: tramos en muestras del proyecto, ordenados y sin solaparse. No tienen que tocarse ni
// caer en compases. Aqui nunca se ajusta nada a la rejilla: si hay snap, lo aplica la pantalla antes de llamar.
//==============================================================================
struct SelRange
{
    juce::int64 a = 0, b = 0;
    juce::int64 length() const { return b - a; }
    bool operator== (const SelRange& o) const { return a == o.a && b == o.b; }
};

struct SelectionMarker { juce::String name; std::vector<SelRange> ranges; };

class Selection
{
public:
    const std::vector<SelRange>& ranges() const { return list; }
    bool empty() const { return list.empty(); }
    juce::int64 start() const { return list.empty() ? 0 : list.front().a; }
    juce::int64 end() const { return list.empty() ? 0 : list.back().b; }
    bool contains (juce::int64 s) const { return indexAt (s) >= 0; }
    int indexAt (juce::int64 s) const { for (size_t i = 0; i < list.size(); ++i) if (s >= list[i].a && s < list[i].b) return (int) i; return -1; }

    void clear() { list.clear(); }
    void set (juce::int64 a, juce::int64 b) { list.clear(); add (a, b); }
    void set (std::vector<SelRange> r) { list = std::move (r); tidy(); }

    // Agrega un tramo. Los que se solapan se unen; los que solo se tocan quedan separados, para poder dar
    // efectos distintos a dos compases seguidos.
    void add (juce::int64 a, juce::int64 b) { if (b < a) std::swap (a, b); list.push_back ({ a, b }); tidy(); }

    void remove (juce::int64 a, juce::int64 b)
    {
        if (b < a) std::swap (a, b);
        std::vector<SelRange> out;
        for (auto& r : list)
        {
            if (r.b <= a || r.a >= b) { out.push_back (r); continue; }
            if (r.a < a) out.push_back ({ r.a, a });
            if (r.b > b) out.push_back ({ b, r.b });
        }
        list = std::move (out);
    }

    // clic con Cmd/Ctrl: si el tramo ya estaba entero elegido, lo quita; si no, lo agrega
    void toggle (juce::int64 a, juce::int64 b)
    {
        if (b < a) std::swap (a, b);
        juce::int64 covered = 0;
        for (auto& r : list) covered += std::max<juce::int64> (0, std::min (b, r.b) - std::max (a, r.a));
        if (covered == b - a) remove (a, b); else add (a, b);
    }

    void invert (juce::int64 from, juce::int64 to)
    {
        std::vector<SelRange> out; auto p = from;
        for (auto& r : list)
        {
            if (r.b <= from || r.a >= to) continue;
            if (r.a > p) out.push_back ({ p, r.a });
            p = std::max (p, r.b);
        }
        if (to > p) out.push_back ({ p, to });
        list = std::move (out);
    }

    // Mueve todos los tramos juntos. Conserva largos y distancias: si no cabe, se mueve lo que se pueda. Devuelve lo que se movio.
    juce::int64 move (juce::int64 delta, juce::int64 from, juce::int64 to)
    {
        if (list.empty()) return 0;
        const auto lo = from - start(), hi = to - end();
        if (lo > hi) return 0;
        delta = juce::jlimit (lo, hi, delta);
        for (auto& r : list) { r.a += delta; r.b += delta; }
        return delta;
    }

    bool resize (int index, juce::int64 a, juce::int64 b)
    {
        if (! juce::isPositiveAndBelow (index, (int) list.size()) || b <= a) return false;
        list[(size_t) index] = { a, b }; tidy(); return true;
    }

    // estira o encoge el conjunto entero (largos y distancias) desde su inicio
    void scale (double f)
    {
        if (f <= 0 || list.empty()) return;
        const auto o = start();
        for (auto& r : list) r = { o + std::llround ((double) (r.a - o) * f), o + std::llround ((double) (r.b - o) * f) };
        tidy();
    }

    // la misma seleccion repetida justo despues (el patron completo, con sus huecos)
    void duplicate (juce::int64 step)
    {
        const auto n = list.size();
        for (size_t i = 0; i < n; ++i) list.push_back ({ list[i].a + step, list[i].b + step });
        tidy();
    }

    static void rescale (std::vector<SelRange>& v, double f) { for (auto& r : v) r = { std::llround ((double) r.a * f), std::llround ((double) r.b * f) }; }

    static juce::String toString (const std::vector<SelRange>& v) { juce::String s; for (auto& r : v) s << (s.isEmpty() ? "" : ";") << r.a << "-" << r.b; return s; }
    static std::vector<SelRange> fromString (const juce::String& s)
    {
        Selection q;
        for (auto& p : juce::StringArray::fromTokens (s, ";", "")) q.list.push_back ({ p.upToFirstOccurrenceOf ("-", false, false).getLargeIntValue(), p.fromFirstOccurrenceOf ("-", false, false).getLargeIntValue() });
        q.tidy(); return q.list;
    }

private:
    void tidy()
    {
        list.erase (std::remove_if (list.begin(), list.end(), [] (auto& r) { return r.b <= r.a || r.b <= 0; }), list.end());
        for (auto& r : list) r.a = std::max<juce::int64> (0, r.a);
        std::sort (list.begin(), list.end(), [] (auto& x, auto& y) { return x.a < y.a || (x.a == y.a && x.b < y.b); });
        std::vector<SelRange> out;
        for (auto& r : list) { if (! out.empty() && r.a < out.back().b) out.back().b = std::max (out.back().b, r.b); else out.push_back (r); }
        list = std::move (out);
    }
    std::vector<SelRange> list;
};
