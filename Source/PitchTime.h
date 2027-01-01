#pragma once
#include <functional>
#include <vector>

//==============================================================================
// Tono y tiempo por separado, los dos variables en el tiempo (fuera del hilo de audio).
//  - Voz: PSOLA con marcas de periodo que siguen la melodia; conserva el timbre (formantes).
//  - Musica / bateria (no hay un solo tono claro): WSOLA, trozos alineados por correlacion.
// Elige solo segun el material. Con velocidad 1 y tono 0 devuelve el original.
//==============================================================================
namespace pitchtime
{
    struct Stereo { std::vector<float> L, R; int size() const { return (int) L.size(); } void resize (int n) { L.resize ((size_t) n, 0.0f); R.resize ((size_t) n, 0.0f); } };
    enum class Mode { automatic, voice, music };

    // src(t): que punto del original suena en la muestra de salida t.   semis(t): semitonos.
    Stereo warp (const Stereo& in, int outN, double sr, const std::function<double (int)>& src,
                 const std::function<double (int)>& semis, double formantSemis = 0.0, Mode = Mode::automatic);

    // Parte de la energia con un tono claro (1 = voz cantada, 0 = bateria / mezcla)
    double voicedness (const Stereo& in, double sr);
}
