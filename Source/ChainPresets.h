#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Timeline.h"

//==============================================================================
// CADENAS: un preset guarda la cadena completa: efectos en su orden, perillas, curvas, patrones y el ajuste de
// tempo (1/2, 1x, 2x). Un XML por preset en la carpeta Chains, junto a los presets del usuario.
// Claves "c:<nombre>". Solo hilo de mensajes.
//==============================================================================
struct ChainPreset
{
    juce::String name, genre, description;
    std::vector<FxLayer> layers;
    double tempoMult = 1.0;              // se aplica al cargar
    double bpm = 0;                      // con que tempo se guardo (informativo: cargar no cambia el tempo de tu proyecto)
    juce::ValueTree macros;              // se guarda y devuelve tal cual
    bool factory = false;
    juce::StringArray effects() const;   // nombres, en orden
};

class ChainPresets
{
public:
    explicit ChainPresets (juce::File folder);
    juce::StringArray keys() const;
    const ChainPreset* find (const juce::String& key) const;
    juce::String save (ChainPreset, bool overwrite);             // devuelve la clave ("" si fallo). Los de fabrica no se pisan
    bool remove (const juce::String& key);                       // solo los propios
    void reload();
    static juce::ValueTree toTree (const ChainPreset&);
    static ChainPreset fromTree (const juce::ValueTree&);
    static bool isKey (const juce::String& k) { return k.startsWith ("c:"); }
private:
    juce::File dir; std::vector<ChainPreset> list;
};
