#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "FxRender.h"
#include "PitchTime.h"

//==============================================================================
// CADENA DE EFECTOS: cada efecto recibe lo que sale del anterior (colas incluidas), en el orden de
// las capas de la zona. La voz seca en vivo se lleva aparte: solo se reemplaza donde un efecto la cambia.
//
// Todos los efectos con ritmo leen el MISMO reloj: bpm + desfase de la rejilla (fx::Clock).
//==============================================================================
namespace fx
{
    using pitchtime::Stereo;

    // true si la zona usa el motor nuevo (curva, cadena, efectos nuevos). Las zonas guardadas por versiones
    // anteriores siguen por el camino viejo y suenan igual hasta que se editan.
    bool needsChain (const std::vector<FxLayer>& layers);
    void renderChain (const Source& src, const std::vector<FxLayer>& layers, Result& out);

    // REVERSE REVERB en BEFORE: cuanto cabe de la subida antes de la zona. 0 = entera, 1 = mas corta, 2 = no hay sitio
    int swellFit (const FxLayer&, double zoneStart, double sr, double bpm);

    // efectos que solo actuan dentro de la zona (las colas que les llegan pasan sin tocar)
    bool zoneOnly (const juce::String& id);

    //==== controles (lo que dibuja el panel) ====
    struct KnobSpec
    {
        juce::String id, label; float def = 0.5f;
        juce::StringArray choices;                 // opciones fijas (perilla con pasos)
        float lo = 0, hi = 100; const char* unit = "%"; int decimals = 0; bool expo = false;
        float value (float v01) const;             // valor real
        int index (float v01) const;               // opcion elegida
        juce::String text (float v01) const;
        static float forIndex (int i, int count)   { return ((float) i + 0.5f) / (float) count; }
    };
    struct Spec
    {
        juce::StringArray modes;
        std::vector<KnobSpec> knobs;               // de 3 en 3: paginas del panel
        int gridCols = 0, gridRows = 0;            // patron de pasos (0 = no tiene)
        bool placed = false;                       // los modos son BEFORE/AFTER x SHORT/MEDIUM/LONG (se muestran como dos grupos)
        bool gridLevels = false;                   // pasos con altura (onda CUSTOM)
        juce::StringArray rowNames;
    };
    Spec spec (const FxLayer&);
    int numPatterns (const juce::String& id);
    void loadPattern (FxLayer&, int index);        // llena la rejilla con un patron de fabrica
    void randomGrid (FxLayer&, juce::Random&);

    // pasa una capa de una version anterior al motor nuevo (se llama al editarla)
    void upgradeLayer (FxLayer&);
}
