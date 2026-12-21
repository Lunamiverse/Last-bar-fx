#include "PhraseDetector.h"

//==============================================================================
// PhraseDetector
//==============================================================================
void PhraseDetector::prepare (double sampleRate)
{
    sr = sampleRate;
    attackCoef  = (float) std::exp (-1.0 / (0.002 * sr));
    releaseCoef = (float) std::exp (-1.0 / (0.060 * sr));
    wordGap   = (juce::int64) (0.060 * sr);   // pausa minima entre palabras
    minVoiced = (juce::int64) (0.150 * sr);   // frases mas cortas que esto = ruido / respiracion
    preroll   = (juce::int64) (0.015 * sr);   // un poquito antes del ataque de la palabra
    postroll  = (juce::int64) (0.020 * sr);   // y un poquito despues del final
    reset();
}

void PhraseDetector::reset()
{
    env = 0.0f; envDb = -100.0f; voiced = false; phraseActive = false; armed = false;
    lastBelow = 0; wordStart = 0; voicedSamples = 0; lastFired = -1;
}

int PhraseDetector::process (float x, juce::int64 now, Event& out)
{
    env = x > env ? attackCoef * env + (1.0f - attackCoef) * x
                  : releaseCoef * env + (1.0f - releaseCoef) * x;
    envDb = juce::Decibels::gainToDecibels (env, -100.0f);

    const float onDb = thresholdDb, offDb = thresholdDb - 6.0f;   // histeresis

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

