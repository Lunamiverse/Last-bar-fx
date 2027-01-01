#include "TempoTools.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace tempotools
{
static constexpr double twoPi = juce::MathConstants<double>::twoPi;

Onsets onsets (const float* x, juce::int64 n, double sr)
{
    Onsets r;
    const int hop = juce::jmax (1, (int) std::lround (sr / r.rate)); r.rate = sr / hop;
    const int frames = (int) (n / hop); if (frames < 8) return r;
    constexpr int nb = 5; const double edge[nb] = { 150, 500, 1500, 4000, 9000 };
    std::vector<float> e[nb]; for (auto& v : e) v.resize ((size_t) frames);
    double lp[nb] = {}, c[nb]; for (int b = 0; b < nb; ++b) c[b] = 1.0 - std::exp (-twoPi * juce::jmin (edge[b], sr * 0.45) / sr);
    double peak = 1e-9;
    for (int f = 0; f < frames; ++f)
    {
        double s[nb] = {};
        for (int i = 0; i < hop; ++i)
        {
            const double v = x[(juce::int64) f * hop + i]; double prev = 0;
            for (int b = 0; b < nb; ++b) { lp[b] += c[b] * (v - lp[b]); const double band = lp[b] - prev; prev = lp[b]; s[b] += band * band; }
        }
        for (int b = 0; b < nb; ++b) { e[b][(size_t) f] = (float) (s[b] / hop); peak = juce::jmax (peak, s[b] / hop); }
    }
    r.o.assign ((size_t) frames, 0.0f);
    for (int b = 0; b < nb; ++b)
    {
        // log con suelo 50 dB bajo el pico: el ruido de fondo no cuenta como ataque
        double a = 0; std::vector<float> g ((size_t) frames);
        for (int f = 0; f < frames; ++f) { const double v = std::log10 (e[b][(size_t) f] / peak + 1e-5) + 5; a += 0.5 * (v - a); g[(size_t) f] = (float) a; }
        for (int f = 2; f < frames; ++f) r.o[(size_t) f] += juce::jmax (0.0f, g[(size_t) f] - g[(size_t) f - 2]);
    }
    // se quita el nivel medio local: una parte fuerte no pesa mas que una suave
    std::vector<double> acc ((size_t) frames + 1, 0); for (int f = 0; f < frames; ++f) acc[(size_t) f + 1] = acc[(size_t) f] + r.o[(size_t) f];
    const int w = (int) (0.4 * r.rate); auto o = r.o;
    for (int f = 0; f < frames; ++f) { const int a = juce::jmax (0, f - w), b = juce::jmin (frames, f + w); o[(size_t) f] = (float) juce::jmax (0.0, r.o[(size_t) f] - 1.1 * (acc[(size_t) b] - acc[(size_t) a]) / (b - a)); }
    r.o = std::move (o); return r;
}

// los ataques son pocos: se guardan como lista y cada tempo cuesta muy poco
namespace
{
    struct Pt { double t; float w; };
    std::vector<Pt> peaks (const Onsets& on, double* total = nullptr)
    {
        std::vector<Pt> p; double tot = 0; const auto& o = on.o; float mx = 0; for (float v : o) mx = juce::jmax (mx, v);
        for (size_t i = 2; i + 2 < o.size(); ++i)
            if (o[i] > 0.06f * mx && o[i] >= o[i - 1] && o[i] > o[i + 1] && o[i] >= o[i - 2] && o[i] >= o[i + 2])
            {
                const double a = o[i - 1], b = o[i], c = o[i + 1], d = a - 2 * b + c, sh = d < -1e-9 ? 0.5 * (a - c) / d : 0;
                p.push_back ({ ((double) i - 1.0 + juce::jlimit (-0.5, 0.5, sh)) / on.rate, std::sqrt (o[i]) }); tot += std::sqrt (o[i]);      // -1: la derivada mira 2 cuadros atras
            }
        if (total != nullptr) *total = tot; return p;
    }
    // cuanto se juntan los ataques en la rejilla de ese tempo: negra, corchea y semicorchea (0..1)
    double fit (const Pt* p, size_t n, double bpm)
    {
        std::complex<double> s1, s2, s4; double w = 0; const double f = twoPi * bpm / 60.0;
        for (size_t i = 0; i < n; ++i) { const double a = f * p[i].t; w += p[i].w; s1 += std::polar ((double) p[i].w, a); s2 += std::polar ((double) p[i].w, 2 * a); s4 += std::polar ((double) p[i].w, 4 * a); }
        return w <= 0 ? 0 : (0.9 * std::abs (s1) + 1.0 * std::abs (s2) + 0.8 * std::abs (s4)) / (2.7 * w);
    }
    double prior (double bpm) { const double z = std::log2 (bpm / 118.0) / 0.75; return std::exp (-0.5 * z * z); }
}

Estimate detect (const Onsets& on, double hint)
{
    Estimate r; const auto p = peaks (on); if (p.size() < 8) return r;
    const double T = p.back().t - p.front().t; if (T < 3.0) return r;
    // 1) ventanas de 16 s: cada una vota por todos los tempos
    const double win = juce::jmin (16.0, T), step = 0.1; const int nc = (int) ((200.0 - 60.0) / step) + 1;
    struct Win { size_t a, b; double w; }; std::vector<Win> wins;
    for (double s = p.front().t; s + win <= p.back().t + 0.01; s += win * 0.5)
    {
        size_t a = 0; while (a < p.size() && p[a].t < s) ++a; size_t b = a; double w = 0; while (b < p.size() && p[b].t < s + win) w += p[b++].w;
        if (b - a >= 8) wins.push_back ({ a, b, w });
    }
    if (wins.empty()) wins.push_back ({ 0, p.size(), 1.0 });
    std::vector<double> sc ((size_t) nc, 0.0); std::vector<std::vector<double>> each (wins.size(), std::vector<double> ((size_t) nc)); double ws = 0;
    for (size_t k = 0; k < wins.size(); ++k) { ws += wins[k].w; for (int i = 0; i < nc; ++i) { each[k][(size_t) i] = fit (p.data() + wins[k].a, wins[k].b - wins[k].a, 60 + i * step); sc[(size_t) i] += wins[k].w * each[k][(size_t) i]; } }
    for (auto& v : sc) v /= ws;
    int best = 0; double bestS = -1, mean = 0;
    for (int i = 0; i < nc; ++i) { mean += sc[(size_t) i] / nc; const double v = sc[(size_t) i] * (0.3 + 0.7 * prior (60 + i * step)); if (v > bestS) { bestS = v; best = i; } }
    double bpm = 60 + best * step;
    // la voz sola no distingue 93 de 186: se elige la lectura de 78 a 156, que es como se escribe casi todo (1/2 y 2x lo corrigen)
    if (bpm >= 156) { const int c = (int) std::lround ((bpm / 2 - 60) / step); int bi = c; for (int i = juce::jmax (0, c - 4); i <= juce::jmin (nc - 1, c + 4); ++i) if (sc[(size_t) i] > sc[(size_t) bi]) bi = i; if (sc[(size_t) bi] > 0.5 * sc[(size_t) best]) { best = bi; bpm = 60 + bi * step; } }
    // 2) desempate con el tempo de FL: solo si ese tempo (o su mitad / doble) explica los ataques casi igual de bien
    if (hint >= 40)
        for (double m : { 1.0, 0.5, 2.0 })
        {
            const double h = hint * m; if (h < 61 || h > 199) continue;
            const int c = (int) std::lround ((h - 60) / step); int bi = c; for (int i = juce::jmax (0, c - 8); i <= juce::jmin (nc - 1, c + 8); ++i) if (sc[(size_t) i] > sc[(size_t) bi]) bi = i;
            if (sc[(size_t) bi] >= 0.82 * sc[(size_t) best]) { r.usedHint = std::abs (60 + bi * step - bpm) > 1.0; best = bi; bpm = 60 + bi * step; break; }
        }
    // 3) cada ventana por su cuenta: se mueve el tempo?
    std::vector<double> loc;
    for (size_t k = 0; k < wins.size(); ++k)
    {
        int bi = best; const int rad = (int) (bpm * 0.06 / step); for (int i = juce::jmax (0, best - rad); i <= juce::jmin (nc - 1, best + rad); ++i) if (each[k][(size_t) i] > each[k][(size_t) bi]) bi = i;
        if (each[k][(size_t) bi] > 0.3) loc.push_back (60 + bi * step);
    }
    // 4) afinar: cada paso mira el doble de tiempo, con un margen cada vez mas estrecho
    double span = 1.2;
    for (double len = win; ; len = juce::jmin (T + 0.01, len * 2))
    {
        double bs = -1, bb = bpm; const double st = juce::jmin (0.05, 6.0 / len);
        for (double b = bpm - span; b <= bpm + span; b += st)
        {
            double s = 0, w = 0;
            for (double a = p.front().t; a < p.back().t; a += len) { size_t i = 0; while (i < p.size() && p[i].t < a) ++i; size_t j = i; while (j < p.size() && p[j].t < a + len) ++j; if (j > i + 3) { s += fit (p.data() + i, j - i, b) * (double) (j - i); w += (double) (j - i); } }
            if (w > 0 && s / w > bs) { bs = s / w; bb = b; }
        }
        if (len > win && bs < 0.55 * fit (p.data() + wins[0].a, wins[0].b - wins[0].a, bpm)) break;      // ya no es una rejilla fija: quedarse con lo anterior
        bpm = bb; span = juce::jmax (0.02, 30.0 / len);
        if (len >= T) break;
    }
    for (double st : { 0.01, 0.002 }) { double bs = -1, bb = bpm; for (int i = -10; i <= 10; ++i) { const double s = fit (p.data(), p.size(), bpm + i * st); if (s > bs) { bs = s; bb = bpm + i * st; } } bpm = bb; }
    r.bpm = bpm;
    if (loc.size() >= 3)
    {
        std::sort (loc.begin(), loc.end()); r.low = loc[loc.size() / 8]; r.high = loc[loc.size() - 1 - loc.size() / 8];
        const double whole = fit (p.data(), p.size(), bpm); double part = 0; for (size_t k = 0; k < wins.size(); ++k) part += each[k][(size_t) best] * wins[k].w / ws;
        r.steady = r.high - r.low < juce::jmax (1.2, bpm * 0.012) || whole > 0.7 * part;
    }
    else { r.low = r.high = bpm; }
    float str = 0; r.offsetMs = alignOffsetMs (on, r.bpm, &str);
    // confianza: cuanto destaca sobre los demas tempos y cuanto se juntan los ataques
    const double own = sc[(size_t) best]; double sd = 0; for (double v : sc) sd += (v - mean) * (v - mean) / nc; sd = std::sqrt (sd);
    const double z = (own - mean) / juce::jmax (1e-6, sd);
    r.confidence = (float) juce::jlimit (0.0, 1.0, juce::jlimit (0.0, 1.0, (own - 0.16) / 0.34) * 0.7 + juce::jlimit (0.0, 1.0, (z - 2.0) / 4.0) * 0.3);
    if (! r.steady) r.confidence *= 0.5f;
    return r;
}

double alignOffsetMs (const Onsets& on, double bpm, float* strength)
{
    const auto p = peaks (on); if (p.empty() || bpm <= 0) return 0;
    const double beat = 60.0 / bpm; double best = -1, at = 0, tot = 0; for (auto& q : p) tot += q.w;
    const int steps = juce::jmax (40, (int) (beat / 0.002));
    for (int i = 0; i < steps; ++i)
    {
        const double off = beat * i / steps; double s = 0;
        for (auto& q : p)
        {
            double d = std::fmod (q.t - off, beat); if (d < 0) d += beat; if (d > beat / 2) d -= beat; const double a = std::abs (d);
            s += q.w * (std::exp (-0.5 * a * a / (0.016 * 0.016)) + 0.5 * std::exp (-0.5 * (a - beat / 2) * (a - beat / 2) / (0.016 * 0.016)) + 0.25 * std::exp (-0.5 * (a - beat / 4) * (a - beat / 4) / (0.016 * 0.016)));
        }
        if (s > best) { best = s; at = off; }
    }
    if (strength != nullptr) *strength = (float) (best / juce::jmax (1e-9, tot));
    // media local de los ataques que caen en la rejilla: precision por debajo del paso
    double sw = 0, sd = 0; for (auto& q : p) { double d = std::fmod (q.t - at, beat); if (d < 0) d += beat; if (d > beat / 2) d -= beat; if (std::abs (d) < 0.02) { sw += q.w; sd += q.w * d; } }
    if (sw > 0) at += sd / sw;
    if (at > beat / 2) at -= beat;
    return at * 1000.0;
}
}
