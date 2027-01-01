#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Timeline.h"
#include "Recorder.h"

//==============================================================================
// SACAR AUDIO: crea un WAV con la frecuencia original, que empieza siempre en una linea de compas (el nombre
// dice cual): si lo sueltas en ese compas cae en su sitio exacto, aunque la zona empiece a mitad.
// Se llama desde el hilo de mensajes.
//==============================================================================
namespace exporter
{
    enum class What { mix, wet, dry, layers, take };
    struct Options
    {
        What what = What::mix;
        int region = 0;                         // una zona; 0 = el rango [from, to); si to <= from, todo
        juce::int64 from = 0, to = 0;
        std::vector<int> layers;                // What::layers: cuales (en su orden); uno solo = ese efecto sin los demas
        bool wetOnly = false;                   // con layers: solo el efecto, sin la voz
        int take = 0;
        int bits = 24;                          // 16 (con dither), 24 o 32 (coma flotante)
        bool tails = true, toBar = true;
    };
    struct Clock { Tempo tempo; double beatsPerBar = 4; };
    struct Audio { juce::AudioBuffer<float> buf; juce::int64 start = 0; juce::String name; double sr = 0; int bar = 0; };

    bool render (const Timeline&, const Recorder*, const Options&, const Clock&, Audio& out);
    juce::File write (const Audio&, const juce::File& folder, int bits);
    // Documentos propios y no la carpeta temporal: FL usa el archivo desde donde esta, asi el proyecto no lo pierde
    juce::File folder();
}
