#include "PhraseDetector.h"

//==============================================================================
// PhraseDetector
//==============================================================================
void PhraseDetector::prepare (double sampleRate)
{
    sr = sampleRate;
    attackCoef  = (float) std::exp (-1.0 / (0.005 * sr));   // envolvente de potencia (RMS corto)
    releaseCoef = (float) std::exp (-1.0 / (0.040 * sr));
    speechDecay = (float) (4.0 / sr);                         // la referencia de voz baja 4 dB/s
    blockLen    = juce::jmax ((juce::int64) 1, (juce::int64) (0.1 * sr));
    wordGap   = (juce::int64) (0.060 * sr);   // pausa minima entre palabras
    minVoiced = (juce::int64) (0.150 * sr);   // frases mas cortas que esto = ruido / respiracion
    preroll   = (juce::int64) (0.015 * sr);   // un poquito antes del ataque de la palabra
    postroll  = (juce::int64) (0.020 * sr);   // y un poquito despues del final
    reset();
}

void PhraseDetector::reset()
{
    env = 0.0f; envDb = -100.0f; voiced = false; phraseActive = false; armed = false;
    speechDb = -100.0f; floorDb = -100.0f; blockMin.fill (-100.0f); blockIndex = 0; blockFill = 0; blockCount = 0; curBlockMin = 100.0f;
    lastBelow = 0; wordStart = 0; voicedSamples = 0; lastFired = -1;
}

int PhraseDetector::process (float x, juce::int64 now, Event& out)
{
    const float pw = x * x;
    env = pw > env ? attackCoef * env + (1.0f - attackCoef) * pw
                   : releaseCoef * env + (1.0f - releaseCoef) * pw;
    envDb = juce::jmax (-100.0f, 10.0f * std::log10 (env + 1.0e-12f) + 3.0f);   // ~ nivel de pico de la voz

    // ruido de fondo = minimo de la envolvente en los ultimos ~3 s (bloques de 100 ms)
    curBlockMin = juce::jmin (curBlockMin, envDb);
    if (++blockCount >= blockLen)
    {
        blockMin[(size_t) blockIndex] = curBlockMin;
        blockIndex = (blockIndex + 1) % floorBlocks;
        blockFill = juce::jmin (blockFill + 1, floorBlocks);
        blockCount = 0; curBlockMin = 100.0f;
        float m = 100.0f;
        for (int i = 0; i < blockFill; ++i) m = juce::jmin (m, blockMin[(size_t) i]);
        floorDb = m;
    }
    // nivel reciente de la voz (sube al instante, baja 4 dB/s)
    speechDb = envDb > speechDb ? envDb : juce::jmax (speechDb - speechDecay, floorDb);

    // Umbrales relativos: por encima del ruido de fondo y a "drop" dB por debajo de la voz reciente.
    // El final de palabra se detecta cuando la voz cae "drop" dB (aunque quede reverb o ruido debajo).
    const float s = juce::jlimit (0.0f, 100.0f, sensitivity);
    const float minDb  = -60.0f - s * 0.2f;                 // nunca por debajo de esto (-70 dB por defecto)
    const float margin = 6.0f + (100.0f - s) * 0.08f;       // cuanto por encima del ruido (10 dB por defecto)
    const float drop   = 12.0f + s * 0.16f;                 // caida que cuenta como fin de palabra (20 dB por defecto)
    const float onDb   = juce::jmax (minDb, floorDb + margin, speechDb - drop + 4.0f);
    const float offDb  = juce::jmax (minDb - 6.0f, floorDb + margin - 5.0f, speechDb - drop);   // siempre < onDb
    thresholdDb = onDb;

    if (voiced)
    {
        ++voicedSamples;
        if (envDb < offDb) { voiced = false; lastBelow = now; }
        return 0;
    }

    if (envDb > onDb)
    {
        voiced = true;
        if (! phraseActive)                       { phraseActive = true; voicedSamples = 0; wordStart = now - preroll; }
        else if (now - lastBelow >= wordGap)      { wordStart = now - preroll; }   // nueva palabra dentro de la frase
        return 0;
    }

    const auto silence = now - lastBelow;
    const bool wordEnded = lastBelow > wordStart && wordStart != lastFired;
    const auto phraseGap = (juce::int64) (phraseGapMs * 0.001 * sr);

    // Modo "armado" (MIDI o boton): dispara en cuanto termina la palabra actual.
    if (armed && wordEnded && silence >= wordGap && silence < (juce::int64) (2.0 * sr))
    {
        out = { wordStart, lastBelow + postroll };
        return 2;
    }

    if (phraseActive && silence >= phraseGap)
    {
        phraseActive = false;
        if (wordEnded && voicedSamples >= minVoiced)
        {
            out = { wordStart, lastBelow + postroll };
            return 1;
        }
    }
    return 0;
}

