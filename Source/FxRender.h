#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>
#include <vector>
#include "Timeline.h"

//==============================================================================
// Efectos de la LINEA DE TIEMPO: se calculan de antemano (fuera del hilo de audio), sobre la
// voz capturada de la parte elegida. Por eso pueden hacer cosas imposibles en vivo:
// la Backverb crece ANTES de la palabra, todo cae exacto en el compas, y nada tiene latencia.
//
// Cada parte tiene la seccion STUTTER (repeticiones, rate, fade in, pan, output) y
// tarjetas de efecto con interruptor que se apilan como capas.
//==============================================================================
namespace fx
{
    struct CardInfo
    {
        const char* id; const char* name; const char* desc;
        const char* knob[3]; float def[3];
        const char* mode[3];                      // botones de modo (vacio = sin modos)
        juce::uint32 colour;
        bool usesSteps;                           // STUTTER: patron de PASOS
    };
    const std::vector<CardInfo>& cards();
    const CardInfo* findCard (const juce::String& id);
    FxLayer makeCard (const juce::String& id);                    // capa con los valores por defecto
    juce::String knobText (const juce::String& id, int knob, float v01, double bpm);

    // Rates del stutter, en fracciones de negra
    const juce::StringArray& rateNames();
    double rateBeats (int index);
    juce::String syncName (float a01);
    double syncBeats (float a01);

    struct Result
    {
        juce::AudioBuffer<float> wet;   // estereo; se SUMA a la mezcla
        juce::int64 wetOffset = 0;      // muestras respecto al inicio de la parte (negativo = antes)
        std::vector<float> dryGain;     // ganancia del seco dentro de la parte (1 = intacto)
    };

    // Lo que entra: la voz (canal 0 = centro; canal 1, si hay = lados) y el reloj comun
    constexpr float swellMin = 0.08f;          // segundos: con menos sitio antes de la zona no hay subida
    struct Source
    {
        const juce::AudioBuffer<float>& audio;
        double sr = 48000, bpm = 120;
        juce::int64 start = 0;          // posicion de la parte en el proyecto
        juce::int64 gridOffset = 0;     // desfase de la rejilla (donde cae el tiempo 1)
    };
    void render (const Source&, const std::vector<FxLayer>& layers, Result& out);

    // Camino de las versiones anteriores (y motor de los efectos clasicos dentro de la cadena).
    // amount: intensidad muestra a muestra (la curva), o nullptr
    void renderClassic (const juce::AudioBuffer<float>& mono, const std::vector<FxLayer>& layers,
                        double sr, double bpm, Result& out, const float* amount = nullptr);

    // Cada capa: presetKey "fx:<id>" con valores a,b,c (0..1) y size (0,1,2); o un preset de la libreria
    void render (const juce::AudioBuffer<float>& mono, const std::vector<FxLayer>& layers,
                 double sr, double bpm, Result& out);
}
