#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

namespace lbfx
{
//==============================================================================
// Filtro de un polo (para damping, tono del eco, HP de claridad)
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void setLowpass (double fc, double sr) { a = (float) std::exp (-juce::MathConstants<double>::twoPi * fc / sr); }
    float lp (float x) { z = x + a * (z - x); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

//==============================================================================
// Reverb FDN de 8 lineas (matriz Householder), difusion de entrada con allpass,
// damping por linea, modulacion lenta (evita el sonido metalico) y freeze real.
class FdnReverb
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : lines) d.assign ((size_t) (0.25 * sr) + 4, 0.0f);
        for (auto& d : pre)   d.assign ((size_t) (0.25 * sr) + 4, 0.0f);
        static const double apMs[4] = { 4.7, 3.6, 12.7, 9.3 };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                diff[c][i].buf.assign ((size_t) (apMs[i] * (c ? 1.07 : 1.0) * 0.001 * sr) + 1, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& d : lines) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& d : pre)   std::fill (d.begin(), d.end(), 0.0f);
        for (auto& c : diff) for (auto& a : c) { std::fill (a.buf.begin(), a.buf.end(), 0.0f); a.pos = 0; }
        for (auto& f : damp) f.reset();
        writePos = prePos = 0; lfo = lfo2 = 0.0;
    }

    // size 0..1, damping 0..1, preMs, mix 0..1. Procesa el buffer estereo in-place.
    void process (float* L, float* R, int n, float size, float damping, float preMs, float mix, bool freeze)
    {
        static const double baseMs[8] = { 29.7, 37.1, 41.1, 43.7, 53.0, 59.9, 67.1, 73.3 };
        const double scale = 0.55 + 1.45 * size;
        const double rt60 = 0.35 + 7.5 * size * size;
        const int len = (int) lines[0].size();
        int dl[8]; float g[8];
        for (int i = 0; i < 8; ++i)
        {
            dl[i] = juce::jlimit (8, len - 4, (int) (baseMs[i] * scale * 0.001 * sr));
            g[i] = freeze ? 1.0f : (float) std::pow (10.0, -3.0 * dl[i] / (rt60 * sr));
            damp[i].setLowpass (freeze ? 20000.0 : juce::jmap ((double) damping, 14000.0, 1800.0), sr);
        }
        const int preS = juce::jlimit (0, (int) pre[0].size() - 2, (int) (preMs * 0.001 * sr));
        const float inGain = freeze ? 0.0f : 0.35f;
        const float wet = mix, dry = 1.0f - 0.65f * mix;
        const double lfoInc = juce::MathConstants<double>::twoPi * 0.31 / sr;
        const float modDepth = (float) (0.0006 * sr);

        for (int s = 0; s < n; ++s)
        {
            // pre-delay + difusion
            float in[2] = { L[s], R[s] };
            for (int c = 0; c < 2; ++c)
            {
                auto& pb = pre[(size_t) c];
                pb[(size_t) prePos] = in[c];
                int rp = prePos - preS; if (rp < 0) rp += (int) pb.size();
                float x = pb[(size_t) rp];
                for (auto& a : diff[c]) x = a.process (x, 0.62f);
                in[c] = x * inGain;
            }
            if (++prePos >= (int) pre[0].size()) prePos = 0;

            // leer las 8 lineas (2 de ellas moduladas)
            lfo += lfoInc; if (lfo > juce::MathConstants<double>::twoPi) lfo -= juce::MathConstants<double>::twoPi;
            lfo2 += lfoInc * 1.3; if (lfo2 > juce::MathConstants<double>::twoPi) lfo2 -= juce::MathConstants<double>::twoPi;      // fase propia: con cos (lfo * 1.3) habia un salto (click) cada 3.2 s
            float y[8];
            for (int i = 0; i < 8; ++i)
            {
                float d = (float) dl[i];
                if (i == 0) d += modDepth * (float) std::sin (lfo);
                if (i == 5) d += modDepth * (float) std::cos (lfo2);
                float rp = (float) writePos - d;
                if (rp < 0) rp += (float) len;
                const int i0 = (int) rp, i1 = (i0 + 1) % len;
                const float fr = rp - (float) i0;
                const auto& b = lines[(size_t) i];
                y[i] = damp[i].lp (b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0])) * g[i];
            }
            // Householder: x - 2/N * sum
            float sum = 0; for (float v : y) sum += v;
            const float h = sum * 0.25f;
            for (int i = 0; i < 8; ++i)
                lines[(size_t) i][(size_t) writePos] = (y[i] - h) + ((i & 1) ? in[1] : in[0]) * ((i & 2) ? -1.0f : 1.0f);
            if (++writePos >= len) writePos = 0;

            const float outL = 0.6f * (y[0] - y[2] + y[4] - y[6]);
            const float outR = 0.6f * (y[1] - y[3] + y[5] - y[7]);
            L[s] = L[s] * dry + outL * wet;
            R[s] = R[s] * dry + outR * wet;
        }
    }

private:
    struct Allpass
    {
        std::vector<float> buf; int pos = 0;
        float process (float x, float g)
        {
            const float d = buf[(size_t) pos];
            const float v = x + g * d;
            buf[(size_t) pos] = v;
            if (++pos >= (int) buf.size()) pos = 0;
            return d - g * v;
        }
    };
    double sr = 44100.0, lfo = 0.0, lfo2 = 0.0;
    std::array<std::vector<float>, 8> lines;
    std::array<std::vector<float>, 2> pre;
    std::array<std::array<Allpass, 4>, 2> diff;
    std::array<OnePole, 8> damp;
    int writePos = 0, prePos = 0;
};

//==============================================================================
// Detecta el periodo fundamental de la palabra (autocorrelacion normalizada).
// Se llama una vez por disparo sobre ~2048 muestras: barato y sin asignar memoria.
inline double estimatePeriod (const float* x, int len, double sr)
{
    if (len < 1024) return 0.0;
    // ventana de mas energia
    const int win = juce::jmin (2048, len);
    int best = 0; double bestE = 0;
    for (int s = 0; s + win <= len; s += 256)
    {
        double e = 0; for (int i = 0; i < win; i += 4) e += x[s + i] * x[s + i];
        if (e > bestE) { bestE = e; best = s; }
    }
    const float* w = x + best;
    const int minLag = (int) (sr / 600.0), maxLag = juce::jmin (win / 2, (int) (sr / 70.0));
    std::array<double, 2400> r {};
    double maxR = 0;
    const int hiLag = juce::jmin (maxLag, (int) r.size() - 1);
    for (int lag = minLag; lag <= hiLag; ++lag)
    {
        double num = 0, e1 = 0, e2 = 0;
        for (int i = 0; i + lag < win; i += 2)
        {
            num += w[i] * w[i + lag];
            e1 += w[i] * w[i];
            e2 += w[i + lag] * w[i + lag];
        }
        r[(size_t) lag] = num / (std::sqrt (e1 * e2) + 1e-12);
        maxR = juce::jmax (maxR, r[(size_t) lag]);
    }
    if (maxR < 0.5) return 0.0;               // no es voz con tono claro
    // el primer pico local que llegue al 88% del maximo (evita errores de octava)
    for (int lag = minLag + 1; lag < hiLag; ++lag)
        if (r[(size_t) lag] >= 0.88 * maxR && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
            return (double) lag;
    return 0.0;
}

} // namespace lbfx
