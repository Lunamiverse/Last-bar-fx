#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <vector>

//==============================================================================
// SMART BPM: saca el tempo (con decimales) y donde cae el tiempo 1, a partir de los ataques del audio.
// Todo fuera del hilo de audio. Supone un tempo fijo: si las partes no coinciden entre si, lo dice (steady = false).
//==============================================================================
namespace tempotools
{
    struct Onsets { std::vector<float> o; double rate = 200.0; };                     // fuerza de ataque, 200 por segundo
    Onsets onsets (const float* mono, juce::int64 n, double sr);

    struct Estimate
    {
        double bpm = 0;                 // 0 = no hay pulso que medir
        double offsetMs = 0;            // primer tiempo respecto al inicio del audio, en +-medio beat
        float confidence = 0;           // 0..1
        bool steady = true;             // false = el tempo se mueve dentro de la grabacion
        double low = 0, high = 0;       // entre que valores se mueve
        bool usedHint = false;          // desempate con el tempo de FL (mitad / doble / 3:2)
    };
    Estimate detect (const Onsets&, double hintBpm = 0);
    // solo el desfase: donde caen los ataques respecto a una rejilla de ese tempo
    double alignOffsetMs (const Onsets&, double bpm, float* strength = nullptr);

    // TAP TEMPO: media robusta de los ultimos golpes; se reinicia tras 2.5 s sin tocar
    struct Tap
    {
        std::vector<double> t;
        double add (double ms)          // devuelve el tempo, o 0 si aun no hay bastantes
        {
            if (! t.empty() && ms - t.back() > 2500) t.clear();
            t.push_back (ms); if (t.size() > 16) t.erase (t.begin());
            if (t.size() < 3) return 0;
            const double n = (double) t.size(); double sx = 0, sy = 0, xx = 0, xy = 0;       // recta por todos los golpes
            for (size_t i = 0; i < t.size(); ++i) { const double x = (double) i, y = t[i] - t[0]; sx += x; sy += y; xx += x * x; xy += x * y; }
            const double slope = (n * xy - sx * sy) / (n * xx - sx * sx);
            return slope > 0 ? juce::jlimit (40.0, 240.0, 60000.0 / slope) : 0;
        }
    };
}
