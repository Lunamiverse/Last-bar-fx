#include <set>
#include "Timeline.h"
#include "History.h"
#include "LayerMeta.h"

namespace
{
    constexpr double maxSeconds = 8.0 * 60.0;              // 8 minutos de proyecto
    constexpr juce::int64 maxSamplesCap = 48000LL * 60 * 8 * 2;
}

Timeline::Timeline() { startTimerHz (10); }

Timeline::~Timeline()
{
    stopTimer();
    alive->store (false);
    pool.removeAllJobs (true, 5000);
    live.store (nullptr);
}

void Timeline::prepare (double sampleRate)
{
    if (sampleRate <= 0) return;
    if (std::abs (sampleRate - sr) < 1.0 && ! data.empty()) return;
    // cambio de frecuencia: la voz capturada ya no coincide con las posiciones
    live.store (nullptr);
    sr = sampleRate;
    const auto n = (size_t) juce::jmin<juce::int64> ((juce::int64) (sr * maxSeconds), maxSamplesCap);
    data.assign (n, 0);
    sideData.assign (n, 0); sideUsed.store (false);
    heardSet = fadeSet = nullptr; fadeLeft = 0;
    peaks.assign ((n >> peakShift) + 1, 0);
    heard.assign ((n >> peakShift) + 1, 0);
    restored.assign ((n >> peakShift) + 1, 0);
    maxPos.store (0);
    captureVersion.fetch_add (1);
    juce::MessageManager::callAsync ([a = alive, this, rate = sampleRate]
    {
        if (! a->load()) return;
        if (regionsSr > 0 && std::abs (regionsSr - rate) > 1.0) rescaleRegions (regionsSr, rate);
        regionsSr = rate;
        restoreCaptureFromRegions();
        if (onPrepared) onPrepared();
        rerenderAll();
    });
}

// Al abrir un proyecto la voz capturada en memoria esta vacia, pero cada zona guardo su audio.
// Se devuelve ese audio a la linea de tiempo: la voz se ve, y mover/estirar la zona no la deja muda.
// Solo se llenan huecos que no se han escuchado (nunca se pisa una captura nueva).
void Timeline::restoreCaptureFromRegions()
{
    const auto cap = (juce::int64) data.size();
    if (cap == 0) return;
    for (auto& r : regions)
    {
        const int n = r.source.getNumSamples();
        if (n == 0) continue;
        const auto* d = r.source.getReadPointer (0);
        for (int i = 0; i < n; ++i)
        {
            const auto idx = r.start + i;
            if (idx < 0 || idx >= cap) continue;
            const auto b = (size_t) (idx >> peakShift);
            if (heard[b] != 0 && heardFromCapture (b)) continue;
            const float x = juce::jlimit (-1.0f, 1.0f, d[i]);
            data[(size_t) idx] = (juce::int16) juce::roundToInt (x * 32767.0f);
            if (r.source.getNumChannels() > 1) { sideData[(size_t) idx] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, r.source.getSample (1, i)) * 32767.0f); sideUsed.store (true); }
            const auto a = (juce::uint8) juce::jmin (255, (int) (std::sqrt (std::abs (x)) * 255.0f));
            restored[b] = 1;
            if (heard[b] == 0) { heard[b] = 1; peaks[b] = a; } else if (a > peaks[b]) peaks[b] = a;
        }
        if (r.end > maxPos.load()) maxPos.store (juce::jmin (r.end, cap));
    }
    captureVersion.fetch_add (1);
}

void Timeline::rescaleRegions (double from, double to)
{
    const double scale = to / from;
    for (auto& m : markers) Selection::rescale (m.ranges, scale);
    { auto sel = selection.ranges(); Selection::rescale (sel, scale); selection.set (sel); }
    undoStack.clear(); redoStack.clear();      // esas fotos estaban en la frecuencia de antes
    for (auto& r : regions)
    {
        r.start = (juce::int64) std::llround ((double) r.start * scale);
        r.end   = (juce::int64) std::llround ((double) r.end * scale);
        const int n = r.source.getNumSamples();
        const int outN = juce::jmax (1, (int) std::llround (n * scale));
        juce::AudioBuffer<float> o (r.source.getNumChannels(), outN);
        for (int ch = 0; ch < o.getNumChannels(); ++ch) for (int i = 0; i < outN; ++i)
        {
            const double x = i / scale; const int a = (int) x; const float f = (float) (x - a);
            const float s0 = a < n ? r.source.getSample (ch, a) : 0.0f, s1 = a + 1 < n ? r.source.getSample (ch, a + 1) : s0;
            o.setSample (ch, i, s0 + (s1 - s0) * f);
        }
        r.source = std::move (o);
    }
    rendered.clear();
    publish();
}

void Timeline::capture (juce::int64 pos, const float* l, const float* r, int n) noexcept
{
    const auto cap = (juce::int64) data.size();
    if (! captureOn.load (std::memory_order_relaxed)) return;
    if (pos < 0 || cap == 0 || n <= 0) return;
    if (pos >= cap) return;
    const int m = (int) juce::jmin<juce::int64> (n, cap - pos);
    for (int i = 0; i < m; ++i)
    {
        float x = r != nullptr ? 0.5f * (l[i] + r[i]) : l[i];
        if (! (x == x)) x = 0.0f;
        x = juce::jlimit (-1.0f, 1.0f, x);
        const auto idx = (size_t) (pos + i);
        data[idx] = (juce::int16) juce::roundToInt (x * 32767.0f);
        if (r != nullptr)
        {
            const auto sd = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, 0.5f * (l[i] - r[i])) * 32767.0f);
            if (sd > 3 || sd < -3) sideUsed.store (true, std::memory_order_relaxed);
            sideData[idx] = sd;
        }
        const auto b = idx >> peakShift;
        const auto a = (juce::uint8) juce::jmin (255, (int) (std::sqrt (std::abs (x)) * 255.0f));
        if (heard[b] == 0 || restored[b] != 0) { heard[b] = 1; restored[b] = 0; peaks[b] = a; }
        else if (a > peaks[b]) peaks[b] = a;
    }
    const auto end = pos + m;
    if (end > maxPos.load (std::memory_order_relaxed)) maxPos.store (end);
    captureVersion.fetch_add (1, std::memory_order_relaxed);
}

void Timeline::mixSet (const PlaySet* set, juce::int64 pos, int n, float* g, float* wl, float* wr) noexcept
{
    for (int i = 0; i < n; ++i) { g[i] = 1.0f; wl[i] = wr[i] = 0.0f; }
    if (set == nullptr) return;
    for (auto& it : set->items)
    {
        const auto len = (juce::int64) it->wet.getNumSamples();
        auto a = juce::jmax (pos, it->wetStart), b = juce::jmin (pos + n, it->wetStart + len);
        if (b > a)
        {
            const int off = (int) (a - pos), src = (int) (a - it->wetStart), cnt = (int) (b - a);
            juce::FloatVectorOperations::add (wl + off, it->wet.getReadPointer (0, src), cnt);
            juce::FloatVectorOperations::add (wr + off, it->wet.getReadPointer (1, src), cnt);
        }
        if (! it->replacesDry) continue;
        a = juce::jmax (pos, it->dryStart); b = juce::jmin (pos + n, it->dryStart + (juce::int64) it->dryGain.size());
        for (auto t = a; t < b; ++t) g[t - pos] *= it->dryGain[(size_t) (t - it->dryStart)];
    }
}

void Timeline::play (juce::int64 pos, float* ioL, float* ioR, float* wetL, float* wetR, int n, bool affectDry) noexcept
{
    auto* set = listenDry.load (std::memory_order_relaxed) ? nullptr : live.load (std::memory_order_acquire);      // A/B: cruza igual que un cambio de sonido
    const auto nowMs = juce::Time::getMillisecondCounter();
    const int fadeLen = juce::jmax (64, (int) (0.015 * sr));
    if (nowMs - lastPlayMs > 400) { heardSet = set; fadeSet = nullptr; fadeLeft = 0; }      // venia de parado: nada que cruzar
    lastPlayMs = nowMs;
    if (set != heardSet && fadeLeft == 0) { fadeSet = heardSet; heardSet = set; fadeLeft = fadeLen; }
    if (heardSet == nullptr && fadeLeft == 0) return;
    float g[256], wl[256], wr[256], g2[256], wl2[256], wr2[256];
    for (int off = 0; off < n;)
    {
        const int m = juce::jmin (256, n - off);
        mixSet (heardSet, pos + off, m, g, wl, wr);
        if (fadeLeft > 0)
        {
            mixSet (fadeSet, pos + off, m, g2, wl2, wr2);
            for (int i = 0; i < m; ++i)
            {
                const float o = fadeLeft > 0 ? (float) fadeLeft-- / (float) fadeLen : 0.0f;
                g[i] += (g2[i] - g[i]) * o; wl[i] += (wl2[i] - wl[i]) * o; wr[i] += (wr2[i] - wr[i]) * o;
            }
            if (fadeLeft <= 0) { fadeLeft = 0; fadeSet = nullptr; }
        }
        juce::FloatVectorOperations::add (wetL + off, wl, m); juce::FloatVectorOperations::add (wetR + off, wr, m);
        if (affectDry)
        {
            juce::FloatVectorOperations::multiply (ioL + off, g, m);
            if (ioR != nullptr && ioR != ioL) juce::FloatVectorOperations::multiply (ioR + off, g, m);
        }
        off += m;
    }
}

void Timeline::renderAudition (float* l, float* r, int n) noexcept
{
    auto* a = audition.load (std::memory_order_acquire);
    const int fadeLen = juce::jmax (64, (int) (0.01 * sr));
    if (a != heardAud)
    {
        // relevo mientras suena (cambio un efecto o una variacion): sigue donde iba y se cruza, sin click
        const bool relay = a != nullptr && a->follow && heardAud != nullptr;
        if (relay) { a->pos.store (heardAud->pos.load()); fadeAud = heardAud; audFade = fadeLen; }
        else { fadeAud = nullptr; audFade = 0; audDry = listenDry.load() ? 1.0f : 0.0f; }
        heardAud = a;
    }
    if (a == nullptr) return;
    const float dryTo = listenDry.load (std::memory_order_relaxed) ? 1.0f : 0.0f, dryStep = 1.0f / (float) fadeLen;
    const int len = a->audio.getNumSamples(); const bool ab = a->dry.getNumSamples() == len;
    int p = a->pos.load();
    for (int i = 0; i < n; ++i)
    {
        if (p >= len) { if (a->loop && len > 0) p = 0; else break; }
        if (audDry != dryTo) audDry = audDry < dryTo ? juce::jmin (dryTo, audDry + dryStep) : juce::jmax (dryTo, audDry - dryStep);
        const float d = ab ? audDry : 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            float v = a->audio.getSample (c, p);
            if (d > 0) v += (a->dry.getSample (c, p) - v) * d;
            if (audFade > 0 && p < fadeAud->audio.getNumSamples())
            {
                float o = fadeAud->audio.getSample (c, p);
                if (d > 0 && p < fadeAud->dry.getNumSamples()) o += (fadeAud->dry.getSample (c, p) - o) * d;
                v += (o - v) * (float) audFade / (float) fadeLen;
            }
            (c == 0 ? l : r)[i] += v;
        }
        if (audFade > 0 && --audFade == 0) fadeAud = nullptr;
        ++p;
    }
    a->pos.store (p);
}

juce::int64 Timeline::getAuditionPos() const
{
    auto* a = audition.load();
    if (a == nullptr || a->origin < 0) return -1;
    return a->origin + a->pos.load();
}

void Timeline::renderMixdown (juce::int64 a, juce::int64 b, juce::AudioBuffer<float>& out, bool withDry, bool withWet) const
{
    const int n = (int) juce::jmax<juce::int64> (0, b - a);
    out.setSize (2, n);
    out.clear();
    if (n == 0) return;
    std::vector<float> dryG ((size_t) n, 1.0f);
    std::vector<Rendered::Ptr> items;
    for (auto& r : regions) if (auto rd = sounding (r.id, mixPreview)) items.push_back (rd);
    for (auto& rd : items)
    {
        if (! rd->replacesDry || ! withWet) continue;
        for (size_t k = 0; k < rd->dryGain.size(); ++k)
        {
            const auto t = rd->dryStart + (juce::int64) k;
            if (t >= a && t < b) dryG[(size_t) (t - a)] *= rd->dryGain[k];
        }
    }
    if (withDry) for (int i = 0; i < n; ++i)
    {
        const auto idx = (size_t) (a + i);
        const float v = idx < data.size() ? data[idx] / 32767.0f * dryG[(size_t) i] : 0.0f;
        const float sd = idx < sideData.size() ? sideData[idx] / 32767.0f * dryG[(size_t) i] : 0.0f;
        out.setSample (0, i, v + sd); out.setSample (1, i, v - sd);
    }
    if (withWet) for (auto& rd : items)
    {
        const auto s0 = juce::jmax (a, rd->wetStart), s1 = juce::jmin (b, rd->wetStart + rd->wet.getNumSamples());
        if (s1 <= s0) continue;
        for (int c = 0; c < 2; ++c) out.addFrom (c, (int) (s0 - a), rd->wet, c, (int) (s0 - rd->wetStart), (int) (s1 - s0));
    }
}

void Timeline::fillPlayback (Audition& au, juce::int64 a, juce::int64 b)
{
    mixPreview = true; renderMixdown (a, b, au.audio); mixPreview = false;
    const int n = au.audio.getNumSamples(), f = juce::jmin (n / 2, (int) (0.005 * sr));
    au.dry.setSize (2, n);
    for (int i = 0; i < n; ++i)
    {
        const auto q = (size_t) (a + i); const float v = q < data.size() ? data[q] / 32767.0f : 0.0f, sd = q < sideData.size() ? sideData[q] / 32767.0f : 0.0f;
        au.dry.setSample (0, i, v + sd); au.dry.setSample (1, i, v - sd);
    }
    for (auto* m : { &au.audio, &au.dry }) for (int c = 0; c < 2; ++c) for (int i = 0; i < f; ++i) { const float g = (float) i / (float) f; m->getWritePointer (c)[i] *= g; m->getWritePointer (c)[n - 1 - i] *= g; }
}

juce::Range<juce::int64> Timeline::soundingRange (juce::int64 a, juce::int64 b) const
{
    juce::Range<juce::int64> r (a, b);
    for (auto& z : regions)
    {
        auto it = rendered.find (z.id); if (it == rendered.end() || z.start < a || z.start >= b) continue;
        r = r.getUnionWith ({ juce::jmax<juce::int64> (0, it->second->wetStart), it->second->wetStart + it->second->wet.getNumSamples() });
    }
    return r;
}

void Timeline::addAudio (juce::int64 pos, const juce::AudioBuffer<float>& in, float gain, Write mode)
{
    const auto cap = (juce::int64) data.size(); const int n = (int) juce::jmin<juce::int64> (in.getNumSamples(), cap - pos); if (pos < 0 || n <= 0) return;
    const auto* l = in.getReadPointer (0); const auto* r = in.getReadPointer (in.getNumChannels() > 1 ? 1 : 0);
    auto q = [] (float v) { return (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, v) * 32767.0f); };
    const auto firstB = (size_t) (pos >> peakShift), lastB = (size_t) ((pos + n - 1) >> peakShift);
    std::vector<juce::uint8> skip; if (mode == Write::fillEmpty) skip.assign (heard.begin() + (long) firstB, heard.begin() + (long) lastB + 1);
    for (int i = 0; i < n; ++i)
    {
        const auto idx = (size_t) (pos + i); if (! skip.empty() && skip[(idx >> peakShift) - firstB] != 0 && data[idx] != 0) continue;
        const float m = 0.5f * (l[i] + r[i]) * gain, sd = 0.5f * (l[i] - r[i]) * gain; const bool keep = mode == Write::add;
        data[idx] = q (m + (keep ? data[idx] / 32767.0f : 0.0f)); sideData[idx] = q (sd + (keep ? sideData[idx] / 32767.0f : 0.0f));
        if (std::abs ((int) sideData[idx]) > 3) sideUsed.store (true);
    }
    for (auto b = firstB; b <= lastB; ++b)
    {
        int pk = 0; for (size_t i = b << peakShift; i < juce::jmin (data.size(), (b + 1) << peakShift); ++i) pk = juce::jmax (pk, std::abs ((int) data[i]));
        peaks[b] = (juce::uint8) juce::jmin (255, (int) (std::sqrt ((float) pk / 32767.0f) * 255.0f));
        if (heard[b] == 0) { heard[b] = 1; restored[b] = 1; }
    }
    if (pos + n > maxPos.load()) maxPos.store (pos + n);
    captureVersion.fetch_add (1);
    if (mode != Write::fillEmpty) for (auto& z : regions) if (z.start < pos + n && z.end > pos) { copySource (z); requestRender (z.id); }
    if (onChange) onChange();
}

juce::uint32 Timeline::mixVersion() const
{
    juce::uint32 h = (juce::uint32) rendered.size();
    for (auto& [id, rd] : rendered) h = (((h * 31u + (juce::uint32) id) * 31u + (juce::uint32) rd->version) * 31u + (juce::uint32) rd->wetStart) * 31u + (juce::uint32) rd->wet.getNumSamples();
    return h;
}
bool Timeline::anyEffectIn (juce::int64 a, juce::int64 b) const
{
    for (auto& [id, rd] : rendered)
        if ((rd->wetStart < b && rd->wetStart + rd->wet.getNumSamples() > a) || (rd->dryStart < b && rd->dryStart + (juce::int64) rd->dryGain.size() > a)) return true;
    return false;
}
void Timeline::mixPeaks (std::vector<float>& out) const
{
    const int nb = getNumPeakBlocks(); out.assign ((size_t) nb, -1.0f);
    std::vector<std::pair<juce::int64, juce::int64>> spans;
    for (auto& [id, rd] : rendered)
        spans.push_back ({ juce::jmin (rd->wetStart, rd->dryStart) >> peakShift, juce::jmax (rd->wetStart + rd->wet.getNumSamples(), rd->dryStart + (juce::int64) rd->dryGain.size()) >> peakShift });
    std::sort (spans.begin(), spans.end());
    juce::AudioBuffer<float> buf; juce::int64 done = 0;
    for (auto [a, b] : spans)
    {
        a = juce::jmax (a, done, (juce::int64) 0); b = juce::jmin (b + 1, (juce::int64) nb); if (b <= a) continue;
        renderMixdown (a << peakShift, b << peakShift, buf); done = b;
        for (auto k = a; k < b; ++k) out[(size_t) k] = std::sqrt (juce::jmin (1.0f, buf.getMagnitude ((int) ((k - a) << peakShift), 1 << peakShift)));
    }
}

void Timeline::playRange (juce::int64 a, juce::int64 b, bool loop)
{
    const auto total = juce::jmin<juce::int64> (maxPos.load(), (juce::int64) data.size());
    a = juce::jlimit<juce::int64> (0, total, a); b = juce::jlimit<juce::int64> (a, total, b);
    if (b - a < (juce::int64) (0.05 * sr)) return;
    Audition::Ptr au = new Audition();
    au->origin = a; au->loop = loop;
    fillPlayback (*au, a, b);
    if (auditionHold != nullptr) graveyardAud.push_back ({ auditionHold, juce::Time::currentTimeMillis() });
    auditionHold = au;
    audition.store (au.get());
}

void Timeline::clearCapture()
{
    std::fill (data.begin(), data.end(), (juce::int16) 0);
    std::fill (sideData.begin(), sideData.end(), (juce::int16) 0); sideUsed.store (false);
    std::fill (peaks.begin(), peaks.end(), (juce::uint8) 0);
    std::fill (heard.begin(), heard.end(), (juce::uint8) 0);
    std::fill (restored.begin(), restored.end(), (juce::uint8) 0);
    maxPos.store (0);
    endings.clear();
    clearRegions();
}

void Timeline::splitRegion (int regionId, juce::int64 at)
{
    auto* r = findRegion (regionId);
    if (r == nullptr || at <= r->start + (juce::int64) (0.04 * sr) || at >= r->end - (juce::int64) (0.04 * sr)) return;
    // cada mitad se queda con su parte de la curva y con los macros: cortar no cambia como suena el efecto
    const auto whole = *r; const double cut = (double) (at - whole.start) / (double) (whole.end - whole.start);
    setRegionBounds (regionId, whole.start, at);
    setLayers (regionId, slicedLayers (whole.layers, 0.0, cut));
    addZone (at, whole.end, slicedLayers (whole.layers, cut, 1.0), whole.macros);
}

void Timeline::eraseRange (juce::int64 a, juce::int64 b, const juce::String& onlyKey)
{
    if (b < a) std::swap (a, b);
    std::vector<int> ids;
    for (auto& r : regions)
        if (r.end > a && r.start < b && (onlyKey.isEmpty() || (! r.layers.empty() && r.layers[0].presetKey == onlyKey)))
            ids.push_back (r.id);
    const auto minLen = (juce::int64) (0.04 * sr);
    for (int id : ids)
    {
        auto* r = findRegion (id);
        if (r == nullptr) continue;
        const auto s0 = r->start, s1 = r->end;
        if (a <= s0 && b >= s1) { removeRegion (id); continue; }
        const auto whole = *r; const double len = (double) (s1 - s0);
        const auto keep = [&] (juce::int64 x, juce::int64 y) { setRegionBounds (id, x, y); setLayers (id, slicedLayers (whole.layers, (double) (x - s0) / len, (double) (y - s0) / len)); };
        if (a > s0 && b < s1)
        {
            if (a - s0 >= minLen) keep (s0, a); else removeRegion (id);
            if (s1 - b >= minLen) addZone (b, s1, slicedLayers (whole.layers, (double) (b - s0) / len, 1.0), whole.macros);
            continue;
        }
        if (a <= s0) { if (s1 - b >= minLen) keep (b, s1); else removeRegion (id); }
        else         { if (a - s0 >= minLen) keep (s0, a); else removeRegion (id); }
    }
}

bool Timeline::getRegionMix (int regionId, bool withFx, juce::AudioBuffer<float>& out) const
{
    auto* r = findRegion (regionId);
    if (r == nullptr) return false;
    const int n = r->source.getNumSamples();
    auto it = rendered.find (regionId);
    const bool fx = withFx && it != rendered.end();
    juce::int64 from = 0, to = n;
    if (fx) { from = juce::jmin<juce::int64> (0, it->second->wetStart - r->start); to = juce::jmax<juce::int64> (n, it->second->wetStart - r->start + it->second->wet.getNumSamples()); }
    out.setSize (2, (int) (to - from));
    out.clear();
    for (int i = 0; i < n; ++i)
    {
        float g = 1.0f;
        if (fx && it->second->replacesDry && i < (int) it->second->dryGain.size()) g = it->second->dryGain[(size_t) i];
        const float v = r->source.getSample (0, i) * g;
        const float sd = r->source.getNumChannels() > 1 ? r->source.getSample (1, i) * g : 0.0f;
        out.addSample (0, (int) (i - from), v + sd); out.addSample (1, (int) (i - from), v - sd);
    }
    if (fx)
    {
        const int off = (int) (it->second->wetStart - r->start - from);
        for (int c = 0; c < 2; ++c) out.addFrom (c, off, it->second->wet, c, 0, it->second->wet.getNumSamples());
    }
    // 5 ms de fade en los bordes de la audicion
    const int f = juce::jmin (out.getNumSamples() / 2, (int) (0.005 * sr));
    for (int c = 0; c < 2; ++c) for (int i = 0; i < f; ++i) { const float g = (float) i / (float) f; out.getWritePointer (c)[i] *= g; out.getWritePointer (c)[out.getNumSamples() - 1 - i] *= g; }
    return true;
}

void Timeline::startAudition (int regionId, bool withFx)
{
    Audition::Ptr a = new Audition();
    if (! getRegionMix (regionId, withFx, a->audio)) return;
    if (auditionHold != nullptr) graveyardAud.push_back ({ auditionHold, juce::Time::currentTimeMillis() });
    auditionHold = a;
    audition.store (a.get());
}

void Timeline::stopAudition()
{
    if (auditionHold != nullptr) graveyardAud.push_back ({ auditionHold, juce::Time::currentTimeMillis() });
    audition.store (nullptr);
    auditionHold = nullptr;
}

bool Timeline::bounce (int regionId, juce::AudioBuffer<float>& out, double& rate) const
{
    rate = sr;
    return getRegionMix (regionId, true, out);
}

//==============================================================================
const TimelineRegion* Timeline::findRegion (int id) const
{
    for (auto& r : regions) if (r.id == id) return &r;
    return nullptr;
}

// copia la voz capturada a la zona; los lados solo si esa parte es estereo de verdad
void Timeline::copySource (TimelineRegion& r) const
{
    const int n = (int) (r.end - r.start); bool st = false;
    if (sideUsed.load()) for (auto i = r.start; i < r.end && ! st; ++i) st = std::abs ((int) sideData[(size_t) i]) > 3;
    r.source.setSize (st ? 2 : 1, n);
    for (int c = 0; c < r.source.getNumChannels(); ++c)
    {
        auto* d = r.source.getWritePointer (c); const auto& from = c == 0 ? data : sideData;
        for (int i = 0; i < n; ++i) d[i] = from[(size_t) (r.start + i)] / 32767.0f;
    }
}

void Timeline::moveLayer (int regionId, int from, int to)
{
    for (auto& r : regions)
    {
        const int n = (int) r.layers.size();
        if (r.id != regionId || ! juce::isPositiveAndBelow (from, n)) continue;
        to = juce::jlimit (0, n - 1, to);
        if (from == to) return;
        auto l = std::move (r.layers[(size_t) from]);
        r.layers.erase (r.layers.begin() + from); r.layers.insert (r.layers.begin() + to, std::move (l));
        requestRender (regionId);
    }
    if (onChange) onChange();
}

int Timeline::addRegion (juce::int64 start, juce::int64 end, const FxLayer& firstLayer)
{
    if (sr <= 0 || end <= start) return 0;
    regionsSr = sr;
    start = juce::jmax<juce::int64> (0, start);
    end = juce::jmin<juce::int64> (end, (juce::int64) data.size());
    if (end - start < (juce::int64) (0.04 * sr)) return 0;
    TimelineRegion r;
    r.id = nextId++;
    r.start = start; r.end = end;
    r.layers.push_back (firstLayer);
    copySource (r);
    regions.push_back (std::move (r));
    requestRender (regions.back().id);
    if (onChange) onChange();
    return regions.back().id;
}

void Timeline::removeRegion (int id)
{
    regions.erase (std::remove_if (regions.begin(), regions.end(), [id] (auto& r) { return r.id == id; }), regions.end());
    rendered.erase (id);
    if (previewId == id) { previewId = 0; previewOut = nullptr; ++previewVersion; }
    publish(); refreshPlayback();
    if (onChange) onChange();
}

void Timeline::clearRegions()
{
    regions.clear(); rendered.clear(); previewId = 0; previewOut = nullptr; ++previewVersion; publish(); refreshPlayback();
    if (onChange) onChange();
}

void Timeline::addLayer (int regionId, const FxLayer& layer)
{
    for (auto& r : regions) if (r.id == regionId) { r.layers.push_back (layer); requestRender (regionId); }
    if (onChange) onChange();
}

void Timeline::removeLayer (int regionId, int layerIndex)
{
    for (auto& r : regions)
        if (r.id == regionId && juce::isPositiveAndBelow (layerIndex, (int) r.layers.size()))
        {
            r.layers.erase (r.layers.begin() + layerIndex);
            if (r.layers.empty()) { removeRegion (regionId); return; }
            requestRender (regionId);
        }
    if (onChange) onChange();
}

void Timeline::setLayer (int regionId, int layerIndex, const FxLayer& layer)
{
    for (auto& r : regions)
        if (r.id == regionId && juce::isPositiveAndBelow (layerIndex, (int) r.layers.size()))
        { r.layers[(size_t) layerIndex] = layer; requestRender (regionId); }
    if (onChange) onChange();
}

void Timeline::setLayers (int regionId, const std::vector<FxLayer>& layers)
{
    for (auto& r : regions) if (r.id == regionId) { r.layers = layers; requestRender (regionId); }
    if (onChange) onChange();
}

void Timeline::setRegionBounds (int regionId, juce::int64 start, juce::int64 end)
{
    start = juce::jmax<juce::int64> (0, start);
    end = juce::jmin<juce::int64> (end, (juce::int64) data.size());
    if (end - start < (juce::int64) (0.04 * sr)) return;
    for (auto& r : regions)
        if (r.id == regionId)
        {
            r.start = start; r.end = end;
            copySource (r);
            requestRender (regionId);
        }
    if (onChange) onChange();
}

bool Timeline::hasAudio (juce::int64 start, juce::int64 end) const
{
    for (auto b = start >> peakShift; b <= (end >> peakShift) && b < (juce::int64) heard.size(); ++b)
        if (b >= 0 && heard[(size_t) b]) return true;
    return false;
}

bool Timeline::isRendered (int regionId) const
{
    auto* r = findRegion (regionId);
    auto it = rendered.find (regionId);
    return r != nullptr && it != rendered.end() && it->second->version == r->renderVersion;
}

Timeline::ZoneState Timeline::zoneState (int regionId) const
{
    auto* r = findRegion (regionId);
    if (r == nullptr) return ZoneState::error;
    if (auto it = failed.find (regionId); it != failed.end() && it->second.first == r->renderVersion) return ZoneState::error;
    return isRendered (regionId) ? ZoneState::ready : ZoneState::loading;
}

juce::String Timeline::zoneError (int regionId) const
{
    auto it = failed.find (regionId);
    return it != failed.end() ? it->second.second : juce::String();
}

void Timeline::rerenderAll()
{
    for (auto& r : regions) requestRender (r.id);
}

void Timeline::requestRender (int regionId)
{
    auto* reg = const_cast<TimelineRegion*> (findRegion (regionId));
    if (reg == nullptr) return;
    meta::ensureUids (reg->layers); macros::prune (reg->macros, reg->layers);
    if (! renderFn || sr <= 0) return;
    const int version = ++reg->renderVersion;
    auto& lv = latestVersion[regionId];
    if (lv == nullptr) lv = std::make_shared<std::atomic<int>> (0);
    lv->store (version);
    if (reg->source.getNumSamples() == 0 || reg->layers.empty())
    {
        // audio que falta o danado: la zona se queda (no se borra en silencio) y se marca con error;
        // si tenia un resultado anterior que funcionaba, ese sigue sonando
        failed[regionId] = { version, reg->source.getNumSamples() == 0 ? "falta el audio de esta zona" : "zona sin efecto" };
        if (onChange) onChange();
        return;
    }
    auto src = std::make_shared<juce::AudioBuffer<float>> (reg->source);
    auto layers = reg->layers;
    const auto regStart = reg->start;
    Tempo tempo { bpm, gridOffset };
    if (tempoFn) { const auto t = tempoFn(); if (t.bpm > 0) tempo = t; }
    const double rate = sr;
    auto fn = renderFn; auto a = alive;
    auto latest = lv;
    pool.addJob ([=]
    {
        if (latest->load() != version) return;                         // ya pediste otro: no gastar CPU
        Rendered::Ptr out = new Rendered();
        RenderOut ro;
        juce::String err;
        try { fn (RenderIn { *src, layers, rate, tempo, regStart }, ro); }
        catch (...) { err = "no se pudo preparar el efecto"; }
        if (err.isEmpty())
            for (int c = 0; c < ro.wet.getNumChannels() && err.isEmpty(); ++c)
            {
                auto* d = ro.wet.getReadPointer (c);
                for (int i = 0; i < ro.wet.getNumSamples(); ++i) if (! std::isfinite (d[i])) { err = "el efecto dio un resultado invalido"; break; }
            }
        if (err.isEmpty())
        {
            out->wet = std::move (ro.wet);
            out->wetStart = regStart + ro.wetOffset;
            out->dryStart = regStart;
            out->dryGain = std::move (ro.dryGain);
            out->replacesDry = false;
            for (auto g : out->dryGain) if (g < 0.9999f) { out->replacesDry = true; break; }
            out->version = version;
        }
        juce::MessageManager::callAsync ([=]
        {
            if (! a->load()) return;
            auto* r = findRegion (regionId);
            if (r == nullptr || r->renderVersion != version) return;      // ya hay uno mas nuevo
            if (err.isNotEmpty()) { failed[regionId] = { version, err }; if (onChange) onChange(); return; }
            failed.erase (regionId);
            rendered[regionId] = out;
            publish(); refreshPlayback();
            if (onChange) onChange();
        });
    });
}

void Timeline::publish()
{
    PlaySet::Ptr next = new PlaySet();
    for (auto& r : regions)
    {
        if (auto rd = sounding (r.id, true)) next->items.push_back (rd);
    }
    if (current != nullptr) graveyard.push_back ({ current, juce::Time::currentTimeMillis() });
    current = next;
    live.store (current.get(), std::memory_order_release);
}

void Timeline::timerCallback()
{
    const auto t = juce::Time::currentTimeMillis();
    // el hilo de audio pudo estar leyendo un set viejo: se libera tras 2 s
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [t] (auto& g) { return t - g.second > 2000; }), graveyard.end());
    graveyardAud.erase (std::remove_if (graveyardAud.begin(), graveyardAud.end(), [t] (auto& g) { return t - g.second > 2000; }), graveyardAud.end());
    if (auto* au = audition.load()) if (au->pos.load() >= au->audio.getNumSamples()) { stopAudition(); if (onChange) onChange(); }

    const auto v = captureVersion.load();
    // se analiza cuando FL para (asi no se gasta CPU mientras suena)
    if (v != analysedVersion && ! uiPlaying.load() && t - lastAnalysisMs > 300) analyseNow();
}

//==============================================================================
// Marca los finales de frase sobre la voz capturada (mismo detector que el modo en vivo).
void Timeline::analyseNow()
{
    analysedVersion = captureVersion.load();
    lastAnalysisMs = juce::Time::currentTimeMillis();
    endings.clear();
    const auto total = juce::jmin<juce::int64> (maxPos.load(), (juce::int64) data.size());
    if (sr <= 0 || total <= 0) { if (onChange) onChange(); return; }

    PhraseDetector det;
    det.prepare (sr);
    det.sensitivity = detSens;
    det.phraseGapMs = detGap;
    for (juce::int64 p = 0; p < total; ++p)
    {
        const bool chunkHeard = heard[(size_t) (p >> peakShift)] != 0;
        const float x = chunkHeard ? std::abs (data[(size_t) p] / 32767.0f) : 0.0f;
        PhraseDetector::Event ev;
        if (det.process (x, p, ev) == 1 && ev.wordEnd > ev.wordStart)
        {
            const auto e = juce::jmin (ev.wordEnd, total);
            const juce::int64 st = juce::jmax<juce::int64> (0, ev.wordStart, e - (juce::int64) (maxWordMs * 0.001 * sr));
            if (e - st > (juce::int64) (0.04 * sr)) { TimelineEnding te; te.start = st; te.end = e; endings.push_back (te); }
        }
    }
    if (onChange) onChange();
}

//==============================================================================
// curva y pasos de una capa
static bool isExtra (const juce::String& id) { return id == "curve" || id == "grid"; }
static void writeExtras (juce::ValueTree& t, const FxLayer& l)
{
    if (! l.curve.empty()) t.setProperty ("curve", l.curve.toString(), nullptr);
    if (! l.grid.empty()) { juce::StringArray a; for (int g : l.grid) a.add (juce::String (g)); t.setProperty ("grid", a.joinIntoString (","), nullptr); }
}
static void readExtras (const juce::ValueTree& t, FxLayer& l)
{
    l.curve = Curve::fromString (t.getProperty ("curve").toString());
    l.grid.clear();
    const auto a = juce::StringArray::fromTokens (t.getProperty ("grid").toString(), ",", "");
    for (int i = 0; i < juce::jmin (64, a.size()); ++i) if (a[i].isNotEmpty()) l.grid.push_back (juce::jlimit (0, 4095, a[i].getIntValue()));
}

juce::ValueTree Timeline::layerToTree (const FxLayer& l)
{
    juce::ValueTree lt ("Layer");
    lt.setProperty ("key", l.presetKey, nullptr);
    lt.setProperty ("name", l.name, nullptr);
    for (auto& [id, v] : l.values) lt.setProperty (juce::Identifier (id), v, nullptr);
    writeExtras (lt, l);
    return lt;
}

FxLayer Timeline::layerFromTree (const juce::ValueTree& lt)
{
    FxLayer l;
    l.presetKey = lt.getProperty ("key").toString();
    l.name = lt.getProperty ("name").toString();
    for (int i = 0; i < lt.getNumProperties(); ++i)
    {
        const auto id = lt.getPropertyName (i);
        if (id.toString() == "key" || id.toString() == "name" || isExtra (id.toString())) continue;
        l.values[id.toString()] = (float) lt.getProperty (id);
    }
    readExtras (lt, l);
    return l;
}

juce::ValueTree Timeline::toValueTree() const
{
    juce::ValueTree t ("Timeline");
    t.setProperty ("sr", regionsSr > 0 ? regionsSr : sr, nullptr);
    for (auto& r : regions)
    {
        juce::ValueTree rt ("Region");
        rt.setProperty ("id", r.id, nullptr);
        rt.setProperty ("start", (juce::int64) r.start, nullptr);
        rt.setProperty ("end", (juce::int64) r.end, nullptr);
        // audio de la parte (16 bits) para poder re-renderizar al abrir el proyecto
        juce::MemoryBlock mb ((size_t) r.source.getNumSamples() * 2);
        auto* d = static_cast<juce::int16*> (mb.getData());
        for (int i = 0; i < r.source.getNumSamples(); ++i)
            d[i] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, r.source.getSample (0, i)) * 32767.0f);
        rt.setProperty ("audio", mb, nullptr);
        if (r.source.getNumChannels() > 1)
        {
            juce::MemoryBlock sb ((size_t) r.source.getNumSamples() * 2); auto* q = static_cast<juce::int16*> (sb.getData());
            for (int i = 0; i < r.source.getNumSamples(); ++i) q[i] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, r.source.getSample (1, i)) * 32767.0f);
            rt.setProperty ("side", sb, nullptr);
        }
        for (auto& l : r.layers) rt.appendChild (layerToTree (l), nullptr);
        if (! r.macros.empty()) rt.appendChild (macros::toValueTree (r.macros), nullptr);
        t.appendChild (rt, nullptr);
    }
    for (auto& m : markers)
    {
        juce::ValueTree mt ("Marker"); mt.setProperty ("name", m.name, nullptr); mt.setProperty ("ranges", Selection::toString (m.ranges), nullptr);
        t.appendChild (mt, nullptr);
    }
    for (auto& f : favouriteChains)
    {
        juce::ValueTree ft ("Favourite");
        ft.setProperty ("name", f.name, nullptr); ft.setProperty ("seed", (juce::int64) f.seed, nullptr); ft.setProperty ("amount", f.amount, nullptr);
        for (auto& l : f.layers) ft.appendChild (layerToTree (l), nullptr);
        if (! f.macros.empty()) ft.appendChild (macros::toValueTree (f.macros), nullptr);
        t.appendChild (ft, nullptr);
    }
    t.setProperty ("libraryKey", libraryKey, nullptr);
    t.setProperty ("selected", selectedId, nullptr);
    for (auto& [k, l] : defaults)
    {
        juce::ValueTree dt ("Default");
        dt.setProperty ("key", l.presetKey, nullptr);
        for (auto& [id, v] : l.values) dt.setProperty (juce::Identifier (id), v, nullptr);
        writeExtras (dt, l);
        t.appendChild (dt, nullptr);
    }
    return t;
}

void Timeline::fromValueTree (const juce::ValueTree& t)
{
    regions.clear(); rendered.clear(); failed.clear();
    undoStack.clear(); redoStack.clear(); markers.clear(); favouriteChains.clear(); selection.clear();      // son del proyecto anterior
    previewId = 0; previewOut = nullptr; ++previewVersion;
    if (! t.isValid()) { selectedId = 0; publish(); if (onChange) onChange(); return; }
    std::set<int> usedIds;
    const double savedSr = (double) t.getProperty ("sr", sr);
    const double scale = 1.0;
    libraryKey = t.getProperty ("libraryKey", libraryKey).toString();
    for (auto dt : t)
    {
        if (! dt.hasType ("Default")) continue;
        FxLayer l; l.presetKey = dt.getProperty ("key").toString();
        for (int i = 0; i < dt.getNumProperties(); ++i)
        {
            const auto id = dt.getPropertyName (i).toString();
            if (id != "key" && ! isExtra (id)) l.values[id] = (float) dt.getProperty (dt.getPropertyName (i));
        }
        readExtras (dt, l);
        // los ajustes por defecto de versiones viejas no sirven para los efectos rehechos: esos empiezan de cero
        if (l.presetKey.startsWith ("fx:") && l.values.count ("v") == 0) continue;
        if (l.presetKey.isNotEmpty()) defaults[l.presetKey] = l;
    }
    for (auto c : t)
    {
        if (c.hasType ("Marker")) markers.push_back ({ c.getProperty ("name").toString(), Selection::fromString (c.getProperty ("ranges").toString()) });
        if (! c.hasType ("Favourite")) continue;
        FavouriteChain f; f.name = c.getProperty ("name").toString(); f.seed = (juce::uint32) (juce::int64) c.getProperty ("seed"); f.amount = (float) c.getProperty ("amount");
        for (auto lt : c) if (lt.hasType ("Layer")) f.layers.push_back (layerFromTree (lt));
        f.macros = macros::fromValueTree (c.getChildWithName ("Macros"));
        if (! f.layers.empty()) favouriteChains.push_back (std::move (f));
    }
    for (auto rt : t)
    {
        if (! rt.hasType ("Region")) continue;
        TimelineRegion r;
        // id estable guardado con el proyecto (los proyectos viejos no lo tienen: se asigna uno nuevo)
        const int savedId = (int) rt.getProperty ("id", 0);
        r.id = savedId > 0 && usedIds.count (savedId) == 0 ? savedId : 0;
        r.start = (juce::int64) std::llround ((double) (juce::int64) rt.getProperty ("start") * scale);
        r.end   = (juce::int64) std::llround ((double) (juce::int64) rt.getProperty ("end") * scale);
        if (auto* mb = rt.getProperty ("audio").getBinaryData())
        {
            const int n = (int) (mb->getSize() / 2);
            auto* d = static_cast<const juce::int16*> (mb->getData());
            const int outN = juce::jmax (1, (int) std::llround (n * scale));
            r.source.setSize (1, outN);
            auto* o = r.source.getWritePointer (0);
            for (int i = 0; i < outN; ++i)
            {
                const double x = i / scale; const int a = (int) x; const float f = (float) (x - a);
                const float s0 = a < n ? d[a] / 32767.0f : 0.0f, s1 = a + 1 < n ? d[a + 1] / 32767.0f : s0;
                o[i] = s0 + (s1 - s0) * f;
            }
        }
        if (auto* sb = rt.getProperty ("side").getBinaryData(); sb != nullptr && r.source.getNumSamples() > 0)
        {
            const int n = r.source.getNumSamples(), m = juce::jmin (n, (int) (sb->getSize() / 2)); auto* q = static_cast<const juce::int16*> (sb->getData());
            r.source.setSize (2, n, true, true, false); for (int i = 0; i < m; ++i) r.source.setSample (1, i, q[i] / 32767.0f);
        }
        for (auto lt : rt) if (lt.hasType ("Layer")) r.layers.push_back (layerFromTree (lt));
        r.macros = macros::fromValueTree (rt.getChildWithName ("Macros"));
        // una zona con audio que falta o danado NO se tira en silencio: se queda y se marca con error
        if (r.end > r.start && ! r.layers.empty())
        {
            if (r.id != 0) usedIds.insert (r.id);
            regions.push_back (std::move (r));
        }
    }
    int maxId = 0;
    for (auto id : usedIds) maxId = juce::jmax (maxId, id);
    nextId = juce::jmax (nextId, maxId + 1);
    for (auto& r : regions) if (r.id == 0) r.id = nextId++;
    restoreCaptureFromRegions();
    const int savedSel = (int) t.getProperty ("selected", 0);
    selectedId = findRegion (savedSel) != nullptr ? savedSel : 0;
    regionsSr = savedSr > 0 ? savedSr : sr;
    if (sr > 0 && regionsSr > 0 && std::abs (regionsSr - sr) > 1.0) { rescaleRegions (regionsSr, sr); regionsSr = sr; }
    publish();
    rerenderAll();
    if (onChange) onChange();
}
