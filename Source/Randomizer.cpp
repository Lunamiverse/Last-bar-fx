#include "Randomizer.h"
#include "FxEngines.h"

namespace rnd
{
juce::uint32 mix (juce::uint32 seed, const juce::String& key, int index)
{
    juce::uint32 h = 2166136261u ^ (seed * 0x9E3779B1u);
    auto eat = [&h] (juce::uint32 v) { h = (h ^ v) * 16777619u; };
    for (auto p = key.getCharPointer(); ! p.isEmpty();) eat ((juce::uint32) p.getAndAdvance());
    eat ((juce::uint32) index + 0x51u);
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return h;
}

juce::uint32 fresh() { return (juce::uint32) juce::Random::getSystemRandom().nextInt (999999) + 1; }

static juce::Random die (juce::uint32 seed, const juce::String& key, int index) { juce::Random r ((juce::int64) mix (seed, key, index)); r.nextInt(); r.nextInt(); return r; }

void curve (Curve& c, juce::uint32 seed, float amount, double beats)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.0001f) return;
    auto r = die (seed, "curve", 0);
    Curve n; n.randomise (r, beats);
    auto blend = [amount] (float a, float b) { return juce::jlimit (0.0f, 1.0f, a + (b - a) * amount); };
    if (! c.empty() && amount < 0.5f)       // poca intensidad: se conservan los puntos del usuario, solo se mueven
    {
        const Curve base = c;
        for (auto& p : c.pts) p.y = blend (p.y, n.eval (p.x));
        if (! (base == c)) c.shape = -1;
        return;
    }
    for (auto& p : n.pts) p.y = blend (c.eval (p.x), p.y);
    c = n;
}

void layer (FxLayer& l, juce::uint32 seed, float amount, double beats, const What& what, int index)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.0001f) return;
    if (what.modes && ! meta::locked (l, "size"))
    {
        const auto modes = fx::spec (l).modes.size();
        auto r = die (seed, "size", index); const bool go = r.nextFloat() < amount * 0.6f; const int m = modes > 1 ? r.nextInt (modes) : 0;
        if (modes > 1 && go) l.values["size"] = (float) m;
    }
    const auto sp = fx::spec (l);
    if (what.knobs)
        for (auto& k : sp.knobs)
        {
            if (k.id == "out" || meta::locked (l, k.id)) continue;         // el volumen de salida nunca es al azar: sin sustos
            auto r = die (seed, k.id, index);
            const float go = r.nextFloat(), to = r.nextFloat(), now = meta::get (l, k.id.toRawUTF8(), k.def);
            float v;
            if (! k.choices.isEmpty())                                     // opciones: con poca intensidad cambian pocas
            {
                const int n = k.choices.size();
                if (go >= amount) continue;
                v = fx::KnobSpec::forIndex (juce::jlimit (0, n - 1, (int) (to * (float) n)), n);
            }
            else
            {
                v = now + (to - now) * amount;
                if (juce::String (k.unit) == "st" && k.decimals == 0) v = (std::round (k.value (v)) - k.lo) / (k.hi - k.lo);      // notas enteras
            }
            // lo que dice "cuanto efecto hay" no baja hasta desaparecer (salvo que ya estuviera mas abajo)
            static const juce::StringArray presence { "amt", "mix", "depth", "rev", "c", "amount" };
            if (presence.contains (k.id)) v = juce::jmax (v, juce::jmin (now, 0.4f));
            l.values[k.id] = juce::jlimit (0.0f, 1.0f, v);
        }
    if (what.curve && ! meta::locked (l, "curve")) curve (l.curve, mix (seed, "curve", index), amount, beats);
    if (what.grid && sp.gridCols > 0 && ! meta::locked (l, "grid"))
    {
        auto r = die (seed, "grid", index); FxLayer t = l; fx::randomGrid (t, r);
        if ((int) l.grid.size() == sp.gridCols) { for (size_t i = 0; i < l.grid.size(); ++i) if (r.nextFloat() < amount) l.grid[i] = t.grid[i]; }
        else if (r.nextFloat() < amount) l.grid = t.grid;
    }
}

void chain (std::vector<FxLayer>& ls, juce::uint32 seed, float amount, double beats, const What& what)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    for (size_t i = 0; i < ls.size(); ++i) layer (ls[i], seed, amount, beats, what, (int) i);
    if (what.order)
    {
        auto r = die (seed, "order", 0);
        // solo dentro de la misma rama: el azar no rompe el ruteo
        for (size_t i = ls.size(); i > 1; --i)
        {
            const auto j = (size_t) r.nextInt ((int) i); const bool go = r.nextFloat() < amount;
            if (go && j != i - 1 && meta::lane (ls[j]) == meta::lane (ls[i - 1])) std::swap (ls[j], ls[i - 1]);
        }
    }
}

std::vector<Variation> variations (const std::vector<FxLayer>& original, int count, juce::uint32 seed, float amount, double beats, const What& what, int only)
{
    std::vector<Variation> out;
    for (int i = 0; i < juce::jlimit (0, 16, count); ++i)
    {
        Variation v; v.seed = mix (seed, "variation", i) % 999999u + 1; v.amount = amount; v.name = "V" + juce::String (i + 1); v.layers = original;
        if (juce::isPositiveAndBelow (only, (int) original.size())) layer (v.layers[(size_t) only], v.seed, amount, beats, what, only);
        else if (only < 0) chain (v.layers, v.seed, amount, beats, what);
        out.push_back (std::move (v));
    }
    return out;
}
}
