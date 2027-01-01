#pragma once
#include "Timeline.h"

//==============================================================================
// Datos de una capa que no son perillas del efecto. Viven dentro de FxLayer::values, junto a "off" y "size":
// por eso viajan solos al guardar el proyecto, copiar, deshacer, reordenar y guardar presets de cadena.
//
//   uid        identidad estable dentro de su zona (permite el mismo efecto dos veces; los macros apuntan a ella)
//   lane       0 = en serie; 1..4 = rama en paralelo. Las capas vecinas con rama forman un bloque
//   lanegain   nivel de la rama (0..2, 1 = normal)
//   wet        dry/wet del efecto entero (0..1). Es aparte de la perilla MIX que tengan algunos
//   lk_<id>    esa perilla tiene candado: el azar no la toca
//==============================================================================
namespace meta
{
    constexpr int maxLanes = 4;
    inline float get (const FxLayer& l, const char* k, float d) { auto it = l.values.find (k); return it != l.values.end() && std::isfinite (it->second) ? it->second : d; }

    inline int   uid (const FxLayer& l)      { return juce::roundToInt (get (l, "uid", 0)); }
    inline int   lane (const FxLayer& l)     { return juce::jlimit (0, maxLanes, juce::roundToInt (get (l, "lane", 0))); }
    inline float laneGain (const FxLayer& l) { return juce::jlimit (0.0f, 2.0f, get (l, "lanegain", 1)); }
    inline float wet (const FxLayer& l)      { return juce::jlimit (0.0f, 1.0f, get (l, "wet", 1)); }
    inline bool  bypassed (const FxLayer& l) { return get (l, "off", 0) > 0.5f; }
    inline bool  locked (const FxLayer& l, const juce::String& knob) { auto it = l.values.find ("lk_" + knob); return it != l.values.end() && it->second > 0.5f; }

    inline void setWet (FxLayer& l, float v)     { if (v >= 0.9999f) l.values.erase ("wet"); else l.values["wet"] = juce::jmax (0.0f, v); }
    inline void setBypass (FxLayer& l, bool b)   { if (b) l.values["off"] = 1.0f; else l.values.erase ("off"); }
    inline void setLocked (FxLayer& l, const juce::String& knob, bool b) { if (b) l.values["lk_" + knob] = 1.0f; else l.values.erase ("lk_" + knob); }
    inline bool isMeta (const juce::String& k)   { return k == "uid" || k == "lane" || k == "lanegain" || k == "wet" || k == "off" || k == "v" || k.startsWith ("lk_"); }

    // cada capa de la zona con su uid propio (la primera que lo tiene lo conserva)
    inline void ensureUids (std::vector<FxLayer>& layers)
    {
        std::vector<int> used; int top = 0;
        for (auto& l : layers) top = juce::jmax (top, uid (l));
        if (top > 1000000) top = 0;
        for (auto& l : layers)
        {
            int u = uid (l);
            if (u <= 0 || std::find (used.begin(), used.end(), u) != used.end())
            {
                do ++top; while (std::find (used.begin(), used.end(), top) != used.end());
                u = top; l.values["uid"] = (float) u;
            }
            used.push_back (u);
        }
    }
    inline int indexOf (const std::vector<FxLayer>& layers, int u) { for (size_t i = 0; i < layers.size(); ++i) if (uid (layers[i]) == u) return (int) i; return -1; }

    // manda una capa a una rama. El nivel es de la rama entera: la capa toma el que ya tenga esa rama en su bloque
    inline void blockOf (const std::vector<FxLayer>& ls, int i, int& a, int& b) { a = b = i; while (a > 0 && lane (ls[(size_t) a - 1]) > 0) --a; while (b + 1 < (int) ls.size() && lane (ls[(size_t) b + 1]) > 0) ++b; }
    inline void setLaneGain (std::vector<FxLayer>& ls, int i, float g)
    {
        if (! juce::isPositiveAndBelow (i, (int) ls.size()) || lane (ls[(size_t) i]) == 0) return;
        int a, b; blockOf (ls, i, a, b); const int ln = lane (ls[(size_t) i]);
        for (int k = a; k <= b; ++k) if (lane (ls[(size_t) k]) == ln) ls[(size_t) k].values["lanegain"] = juce::jlimit (0.0f, 2.0f, g);
    }
    inline void setLane (std::vector<FxLayer>& ls, int i, int ln)
    {
        if (! juce::isPositiveAndBelow (i, (int) ls.size())) return;
        auto& l = ls[(size_t) i]; l.values.erase ("lanegain"); ln = juce::jlimit (0, maxLanes, ln);
        if (ln == 0) { l.values.erase ("lane"); return; }
        l.values["lane"] = (float) ln;
        int a, b; blockOf (ls, i, a, b);
        for (int k = a; k <= b; ++k) if (k != i && lane (ls[(size_t) k]) == ln) { const float g = laneGain (ls[(size_t) k]); if (g != 1.0f) l.values["lanegain"] = g; break; }
    }
}
