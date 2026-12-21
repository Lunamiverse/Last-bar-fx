#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Senales de prueba deterministas (calibracion de loudness y pruebas automaticas).
namespace testsignals
{
    // Una "vocal" sintetica: armonicos de f0 con 3 formantes, vibrato leve, ataque y release suaves.
    inline void makeVowelWord (juce::AudioBuffer<float>& out, double sr, double seconds, double f0,
                               double f1 = 700, double f2 = 1220, double f3 = 2600, float peak = 0.25f)
    {
        const int n = (int) (seconds * sr);
        out.setSize (2, n);
        auto* l = out.getWritePointer (0);
        double phase = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double f = f0 * (1.0 + 0.006 * std::sin (2 * juce::MathConstants<double>::pi * 5.2 * t));
            phase += f / sr;
            double s = 0;
            for (int h = 1; h * f0 < 5000; ++h)
            {
                const double fh = h * f0;
                auto bump = [fh] (double fc, double bw) { return std::exp (-0.5 * std::pow ((fh - fc) / bw, 2)); };
                const double a = (0.15 + bump (f1, 120) + 0.7 * bump (f2, 160) + 0.35 * bump (f3, 220)) / h;
                s += a * std::sin (2 * juce::MathConstants<double>::pi * h * phase);
            }
            const double env = juce::jmin (1.0, t / 0.02) * juce::jmin (1.0, (seconds - t) / 0.08);
            l[i] = (float) (s * env);
        }
        const float mx = out.getMagnitude (0, 0, n);
        if (mx > 0) out.applyGain (0, 0, n, peak / mx);
        out.copyFrom (1, 0, out, 0, 0, n);
    }

    // Palabra de calibracion mas parecida al habla: 3 silabas con formantes distintos,
    // pequenas caidas entre silabas y un final que decae (como termina una palabra real).
    inline void makeSpeechWord (juce::AudioBuffer<float>& out, double sr)
    {
        struct Syl { double dur, f0, f1, f2, f3, gain; };
        const Syl syl[3] = { { 0.14, 175, 750, 1150, 2500, 0.9 }, { 0.12, 160, 400, 2000, 2700, 1.0 }, { 0.22, 150, 600, 1000, 2450, 0.85 } };
        int total = 0;
        for (auto& s : syl) total += (int) (s.dur * sr);
        out.setSize (2, total);
        out.clear();
        int pos = 0;
        for (int k = 0; k < 3; ++k)
        {
            juce::AudioBuffer<float> b;
            makeVowelWord (b, sr, syl[k].dur, syl[k].f0, syl[k].f1, syl[k].f2, syl[k].f3, 0.25f * (float) syl[k].gain);
            const int n = juce::jmin (b.getNumSamples(), total - pos);
            if (k == 2)   // ultima silaba: caida natural
                for (int i = 0; i < n; ++i) b.applyGain (i, 1, (float) std::pow (1.0 - (double) i / n, 1.5));
            for (int c = 0; c < 2; ++c) out.addFrom (c, pos, b, c, 0, n);
            pos += n;
        }
        // un poco de "aire" (consonantes) para que el filtro y el HP vean algo de agudos
        juce::Random r (7);
        for (int i = 0; i < total; ++i)
        {
            const float nz = (r.nextFloat() * 2 - 1) * 0.004f;
            out.addSample (0, i, nz); out.addSample (1, i, nz);
        }
    }

    inline double rms (const juce::AudioBuffer<float>& b)
    {
        double s = 0; const int n = b.getNumSamples();
        for (int c = 0; c < b.getNumChannels(); ++c) { auto* d = b.getReadPointer (c); for (int i = 0; i < n; ++i) s += d[i] * d[i]; }
        return std::sqrt (s / juce::jmax (1, n * b.getNumChannels()));
    }
}
