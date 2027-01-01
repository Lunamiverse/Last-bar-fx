#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <vector>
#include "Curve.h"

struct FxLayer;

//==============================================================================
// MACROS: una perilla que mueve varios parametros de varios efectos de la misma zona.
// Cada destino tiene su rango (se puede invertir) y su curva. Un macro ESCRIBE en los valores reales de
// las capas: lo que muestra cada perilla es siempre lo que suena, y quitar el macro deja todo donde estaba.
//==============================================================================
struct MacroTarget
{
    int uid = 0; juce::String param;         // capa (meta::uid) y perilla; tambien "wet" y "lanegain"
    float lo = 0, hi = 1;                    // valor de la perilla (0..1) con el macro en 0 y en 1
    Curve shape;                             // como llega de lo a hi; vacia = recta
    float at (float macro) const;
    bool operator== (const MacroTarget& o) const { return uid == o.uid && param == o.param && lo == o.lo && hi == o.hi && shape == o.shape; }
};
struct MacroKnob
{
    juce::String name; float value = 0;
    std::vector<MacroTarget> targets;
    bool operator== (const MacroKnob& o) const { return name == o.name && value == o.value && targets == o.targets; }
};
using MacroList = std::vector<MacroKnob>;

namespace macros
{
    constexpr int maxMacros = 8, maxTargets = 32;
    void apply (const MacroKnob&, std::vector<FxLayer>& layers);                         // escribe sus destinos
    bool assign (MacroKnob&, int uid, const juce::String& param, float lo, float hi);    // agrega o cambia el rango
    void unassign (MacroKnob&, int uid, const juce::String& param);
    void prune (MacroList&, const std::vector<FxLayer>& layers);                     // quita destinos de capas que ya no estan
    juce::ValueTree toValueTree (const MacroList&);                                  // nodo "Macros": proyecto y presets de cadena
    MacroList fromValueTree (const juce::ValueTree&);
}
