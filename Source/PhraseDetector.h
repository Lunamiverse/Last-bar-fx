#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

//==============================================================================
// Detecta el final de cada frase y recuerda donde empezo la ultima palabra.
//
//  voz ---> [envolvente] ---> por encima del umbral = "hablando"
//  pausa corta (> wordGap)  = cambio de palabra  -> guarda el inicio de la nueva
//  pausa larga (> phraseGap) = FIN DE FRASE       -> dispara con esa ultima palabra
//==============================================================================
struct PhraseDetector
{
    struct Event { juce::int64 wordStart = 0, wordEnd = 0; };

    void prepare (double sampleRate);
    void reset();
    // 0 = nada, 1 = termino una frase, 2 = termino la palabra (modo armado: MIDI/boton)
    int process (float rectifiedInput, juce::int64 now, Event& out);

    float thresholdDb = -42.0f, phraseGapMs = 300.0f;
    bool  armed = false;           // MIDI / boton: dispara al terminar la palabra actual
    juce::int64 lastFired = -1;    // evita disparar dos veces la misma palabra

    // Lectura para la UI
    float envDb = -100.0f;
    bool  voiced = false;

private:
    double sr = 44100.0;
    float env = 0.0f, attackCoef = 0.0f, releaseCoef = 0.0f;
    bool  phraseActive = false;
    juce::int64 lastBelow = 0, wordStart = 0, voicedSamples = 0;
    juce::int64 wordGap = 0, minVoiced = 0, preroll = 0, postroll = 0;
};

