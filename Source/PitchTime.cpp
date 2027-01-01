#include "PitchTime.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>

namespace pitchtime
{
namespace
{
    struct Track { int hop = 256; std::vector<float> period; double voiced = 0; };     // periodo por cuadro, 0 = sin tono

    Track analyse (const std::vector<float>& x, double sr)
    {
        Track t; const int n = (int) x.size();
        t.hop = juce::jmax (32, (int) (0.006 * sr));
        const int dec = juce::jmax (1, (int) (sr / 11000.0)), m = n / dec;
        std::vector<float> y ((size_t) juce::jmax (1, m), 0.0f);
        for (int i = 0; i < m; ++i) { float s = 0; for (int k = 0; k < dec; ++k) s += x[(size_t) (i * dec + k)]; y[(size_t) i] = s / (float) dec; }
        const double dsr = sr / dec;
        const int lo = juce::jmax (2, (int) (dsr / 700.0)), hi = (int) (dsr / 65.0), win = (int) (0.024 * dsr);
        std::vector<float> nc ((size_t) hi + 2, 0.0f);
        double peakE = 0; std::vector<double> en; std::vector<float> conf;
        float prev = 0;
        for (int f = 0; f * t.hop < n; ++f)
        {
            const int c = f * t.hop / dec; double e0 = 0;
            for (int i = 0; i < win; ++i) { const int a = c - win / 2 + i; if (a >= 0 && a < m) e0 += y[(size_t) a] * y[(size_t) a]; }
            en.push_back (e0); peakE = juce::jmax (peakE, e0);
            float best = 0;
            if (e0 > 1.0e-7)
            {
                for (int lag = lo; lag <= hi; ++lag)
                {
                    // ventana centrada: mitad antes, mitad despues
                    double num = 0, a2 = 0, b2 = 0; const int s0 = c - (win + lag) / 2;
                    for (int i = 0; i < win; ++i)
                    {
                        const int a = s0 + i, b = a + lag;
                        if (a < 0 || b >= m) continue;
                        num += y[(size_t) a] * y[(size_t) b]; a2 += y[(size_t) a] * y[(size_t) a]; b2 += y[(size_t) b] * y[(size_t) b];
                    }
                    nc[(size_t) lag] = (float) (num / (std::sqrt (a2 * b2) + 1e-9));
                    if (prev > 0 && std::abs ((float) lag - prev) < prev * 0.12f) nc[(size_t) lag] += 0.06f;     // continuidad: evita saltos de octava
                    best = juce::jmax (best, nc[(size_t) lag]);
                }
            }
            float per = 0;
            if (best > 0.62f)
                for (int lag = lo + 1; lag < hi; ++lag)
                {
                    const float v = nc[(size_t) lag], l = nc[(size_t) lag - 1], r = nc[(size_t) lag + 1];
                    if (v >= 0.92f * best && v >= l && v >= r) { const float d = l - 2 * v + r; per = (float) lag + (std::abs (d) > 1e-9f ? 0.5f * (l - r) / d : 0.0f); break; }
                }
            conf.push_back (best); prev = per;
            t.period.push_back (per * (float) dec);
        }
        double ve = 0, te = 0;
        for (size_t i = 0; i < en.size(); ++i) { if (en[i] < peakE * 0.003) t.period[i] = 0; te += en[i]; if (t.period[i] > 0 && conf[i] > 0.75f) ve += en[i]; }
        t.voiced = te > 0 ? ve / te : 0;
        // quita cuadros sueltos (un cuadro con tono entre dos sin tono y al reves)
        for (size_t i = 1; i + 1 < t.period.size(); ++i)
        {
            if (t.period[i] > 0 && t.period[i - 1] <= 0 && t.period[i + 1] <= 0) t.period[i] = 0;
            else if (t.period[i] <= 0 && t.period[i - 1] > 0 && t.period[i + 1] > 0 && en[i] >= peakE * 0.003) t.period[i] = 0.5f * (t.period[i - 1] + t.period[i + 1]);
        }
        return t;
    }

    std::vector<float> mid (const Stereo& s) { std::vector<float> m (s.L); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (m[i] + s.R[i]); return m; }

    inline float rd (const std::vector<float>& v, double p)
    {
        const int n = (int) v.size();
        // el borde de la zona se refleja unos ms: un trozo que asoma por fuera no se corta en seco
        if (p < 0 && p > -1500) p = -p; else if (p > n - 1 && p < n + 1500) p = 2.0 * (n - 1) - p;
        const int i = (int) std::floor (p);
        if (i < 1 || i + 2 >= n) return i >= 0 && i < n ? v[(size_t) i] : 0.0f;
        const float f = (float) (p - i), a = v[(size_t) i - 1], b = v[(size_t) i], c = v[(size_t) i + 1], d = v[(size_t) i + 2];
        return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));     // Hermite
    }

    struct Mark { int pos; float per; };       // per < 0: sin tono

    std::vector<Mark> findMarks (const std::vector<float>& x, const Track& t, double sr)
    {
        std::vector<Mark> out; const int n = (int) x.size(); const int uh = (int) (0.008 * sr);
        auto perAt = [&] (int p) { const int f = juce::jlimit (0, (int) t.period.size() - 1, (p + t.hop / 2) / t.hop); return t.period[(size_t) f]; };
        int p = 0; bool inVoice = false;
        while (p < n)
        {
            const float per = perAt (p);
            if (per <= 0) { out.push_back ({ p, (float) -uh }); inVoice = false; p += uh; continue; }
            if (! inVoice)
            {
                int best = p; float bv = -1;                                   // primera marca: el pico del periodo
                for (int i = p; i < juce::jmin (n, p + (int) per); ++i) if (std::abs (x[(size_t) i]) > bv) { bv = std::abs (x[(size_t) i]); best = i; }
                out.push_back ({ best, per }); inVoice = true; p = best; 
            }
            const float q = perAt (p) > 0 ? perAt (p) : per;
            const int a = p + (int) (0.82f * q), b = p + (int) (1.18f * q), h = (int) (0.5f * q);
            int next = p + juce::roundToInt (q); double bv = -1e30;
            for (int c = a; c <= b; ++c)
            {
                double s = 0;
                for (int i = -h; i < h; i += 2) { const int u = p + i, v = c + i; if (u >= 0 && v >= 0 && u < n && v < n) s += x[(size_t) u] * x[(size_t) v]; }
                if (s > bv) { bv = s; next = c; }
            }
            p = juce::jmax (p + 8, next);
            if (p >= n) break;
            const float np = perAt (p);
            if (np > 0) out.push_back ({ p, np }); else inVoice = false;
        }
        if (out.empty()) out.push_back ({ 0, (float) -uh });
        return out;
    }

    Stereo voiceWarp (const Stereo& in, const std::vector<float>& m, const Track& t, int outN, double sr,
                      const std::function<double (int)>& src, const std::function<double (int)>& semis, double formant)
    {
        Stereo out; out.resize (outN);
        const auto marks = findMarks (m, t, sr);
        const double fr = std::exp2 (formant / 12.0);
        juce::Random rnd (77); double ts = 0; size_t k = 0; int lastSrcMark = -1;
        while (ts < outN + 0.02 * sr)
        {
            const int oi = juce::jlimit (0, juce::jmax (0, outN - 1), (int) ts);
            const double sp = src (oi);
            k = juce::jmin (k, marks.size() - 1);
            while (k + 1 < marks.size() && std::abs (marks[k + 1].pos - sp) <= std::abs (marks[k].pos - sp)) ++k;
            while (k > 0 && std::abs (marks[k - 1].pos - sp) < std::abs (marks[k].pos - sp)) --k;
            const auto& mk = marks[k]; const bool v = mk.per > 0;
            const double P = std::abs (mk.per), r = v ? std::exp2 (semis (oi) / 12.0) : 1.0;
            double centre = mk.pos;
            if (! v)
            {
                centre = sp;                                                        // ruido: sigue el original tal cual
                if (lastSrcMark == (int) k) centre += (rnd.nextDouble() - 0.5) * 0.006 * sr;   // estirado: no repetir el mismo trozo
            }
            lastSrcMark = (int) k;
            if (sp > -P && sp < (double) m.size() + P)
            {
                const double rate = v ? fr : 1.0; const int half = (int) std::ceil (P);
                const float g = (float) (v ? 1.0 / std::sqrt (r) : 1.0);
                const int c0 = (int) std::floor (ts);
                for (int i = -half; i <= half; ++i)
                {
                    const int o = c0 + i; if (o < 0 || o >= outN) continue;
                    const double d = o - ts; if (std::abs (d) >= P) continue;
                    const float w = g * (0.5f + 0.5f * (float) std::cos (juce::MathConstants<double>::pi * d / P));
                    out.L[(size_t) o] += w * rd (in.L, centre + d * rate); out.R[(size_t) o] += w * rd (in.R, centre + d * rate);
                }
            }
            ts += juce::jmax (8.0, P / r);
        }
        const int f = juce::jmin (outN / 4, (int) (0.003 * sr));
        for (int i = 0; i < f; ++i) { const float g = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::pi * i / f); for (auto* c : { &out.L, &out.R }) { (*c)[(size_t) i] *= g; (*c)[(size_t) (outN - 1 - i)] *= g; } }
        return out;
    }

    Stereo musicWarp (const Stereo& in, const std::vector<float>& m, int outN, double sr,
                      const std::function<double (int)>& src, const std::function<double (int)>& semis)
    {
        Stereo out; out.resize (outN);
        const int H = (int) (0.021 * sr), seek = (int) (0.010 * sr), L = (int) (0.016 * sr), n = (int) m.size();
        double natural = -1;       // donde seguiria el trozo anterior sin corte
        for (int k = 0; k * H < outN + H; ++k)
        {
            const int ts = k * H, oi = juce::jlimit (0, juce::jmax (0, outN - 1), ts);
            const double c = src (oi), r = std::exp2 (semis (oi) / 12.0);
            double centre = c;
            if (natural >= 0 && std::abs (natural - c) > 0.5)
            {
                double bv = -1e30; int bd = 0;
                auto score = [&] (int d)
                {
                    double s = 0, e = 1e-9;
                    for (int i = -L; i < L; i += 4) { const int u = (int) natural + i, v = (int) c + d + i; if (u < 0 || v < 0 || u >= n || v >= n) continue; s += m[(size_t) u] * m[(size_t) v]; e += m[(size_t) v] * m[(size_t) v]; }
                    return s / std::sqrt (e);
                };
                for (int d = -seek; d <= seek; d += 3) { const double s = score (d); if (s > bv) { bv = s; bd = d; } }
                const int b0 = bd; for (int d = b0 - 2; d <= b0 + 2; ++d) { const double s = score (d); if (s > bv) { bv = s; bd = d; } }
                centre = c + bd;
            }
            for (int i = -H; i < H; ++i)
            {
                const int o = ts + i; if (o < 0 || o >= outN) continue;
                const float w = 0.5f + 0.5f * (float) std::cos (juce::MathConstants<double>::pi * i / H);
                out.L[(size_t) o] += w * rd (in.L, centre + i * r); out.R[(size_t) o] += w * rd (in.R, centre + i * r);
            }
            natural = centre + H * r;
        }
        return out;
    }
}

double voicedness (const Stereo& in, double sr) { return in.size() > 0 ? analyse (mid (in), sr).voiced : 0.0; }

Stereo warp (const Stereo& in, int outN, double sr, const std::function<double (int)>& src,
             const std::function<double (int)>& semis, double formant, Mode mode)
{
    if (in.size() < 64 || outN <= 0) { Stereo o; o.resize (juce::jmax (0, outN)); return o; }
    const auto m = mid (in);
    if (mode != Mode::music)
    {
        const auto t = analyse (m, sr);
        if (mode == Mode::voice || t.voiced > 0.45) return voiceWarp (in, m, t, outN, sr, src, semis, formant);
    }
    return musicWarp (in, m, outN, sr, src, semis);
}
}
