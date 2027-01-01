#pragma once
#include "LayerMeta.h"

//==============================================================================
// AZAR CON CONTROL: la misma semilla, la misma intensidad y el mismo punto de partida dan siempre lo mismo.
// Cada perilla tiene su propio dado: poner un candado en una no cambia lo que les sale a las demas.
//==============================================================================
namespace rnd
{
    struct What { bool knobs = true, modes = true, curve = true, grid = true, order = false; };

    // amount: 0 = no cambia nada; 1 = completamente al azar
    void layer (FxLayer&, juce::uint32 seed, float amount, double beats, const What& = {}, int index = 0);
    void chain (std::vector<FxLayer>&, juce::uint32 seed, float amount, double beats, const What& = {});
    void curve (Curve&, juce::uint32 seed, float amount, double beats);

    juce::uint32 mix (juce::uint32 seed, const juce::String& key, int index = 0);      // semilla derivada, estable
    juce::uint32 fresh();                                                              // una semilla nueva (1..999999: facil de leer y escribir)

    struct Variation
    {
        juce::uint32 seed = 0; float amount = 0; juce::String name;
        std::vector<FxLayer> layers;
    };
    // versiones alternativas de una cadena; onlyLayer >= 0 = solo ese efecto. Nunca cambia el original.
    std::vector<Variation> variations (const std::vector<FxLayer>& original, int count, juce::uint32 seed, float amount, double beats, const What& = {}, int onlyLayer = -1);
}
