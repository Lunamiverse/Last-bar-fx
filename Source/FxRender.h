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

    // Cada capa: presetKey "fx:<id>" con valores a,b,c (0..1) y size (0,1,2); o un preset de la libreria
    void render (const juce::AudioBuffer<float>& mono, const std::vector<FxLayer>& layers,
                 double sr, double bpm, Result& out);
}
