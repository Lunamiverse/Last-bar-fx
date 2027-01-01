#include "Recorder.h"

namespace
{
    std::shared_ptr<juce::AudioBuffer<float>> resample (const juce::AudioBuffer<float>& in, double from, double to)
    {
        const int n = juce::jmax (1, (int) std::llround (in.getNumSamples() * to / from)); auto o = std::make_shared<juce::AudioBuffer<float>> (in.getNumChannels(), n); o->clear();
        juce::AudioBuffer<float> pad (in.getNumChannels(), in.getNumSamples() + 64); pad.clear();
        for (int c = 0; c < in.getNumChannels(); ++c) { pad.copyFrom (c, 0, in, c, 0, in.getNumSamples()); juce::LagrangeInterpolator k; k.process (from / to, pad.getReadPointer (c), o->getWritePointer (c), juce::jmin (n, (int) ((in.getNumSamples() + 40) * to / from))); }
        return o;
    }
    juce::MemoryBlock pack (const juce::AudioBuffer<float>& b, double sr)
    {
        juce::MemoryBlock mb; juce::FlacAudioFormat f;
        auto os = std::make_unique<juce::MemoryOutputStream> (mb, false);
        if (auto* w = f.createWriterFor (os.get(), sr, (unsigned) b.getNumChannels(), 24, {}, 5)) { os.release(); std::unique_ptr<juce::AudioFormatWriter> own (w); own->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        return mb;
    }
}

void Recorder::prepare (double rate)
{
    if (rate <= 0 || std::abs (rate - sr) < 1) return;
    sr = rate; state.store (0); written.store (0); buf.setSize (0, 0);
    for (auto& t : takes) if (t.audio != nullptr && std::abs (t.sr - rate) > 1) { t.audio = resample (*t.audio, t.sr, rate); t.pos = (juce::int64) std::llround ((double) t.pos * rate / t.sr); t.sr = rate; }
    publish();
}

bool Recorder::start (juce::int64 cursorPos)
{
    if (sr <= 0 || isRecording()) return false;
    const int n = (int) (maxSeconds * sr); if (buf.getNumSamples() != n) { buf.setSize (2, n, false, false, false); }
    cursor = juce::jmax<juce::int64> (0, cursorPos); written.store (0); startPos.store (-1); wasPlaying.store (false); level.store (0);
    state.store ((int) State::recording, std::memory_order_release);
    return true;
}

void Recorder::process (const float* l, const float* r, int n, juce::int64 pos, bool playing) noexcept
{
    inside.store (1);
    if (state.load() == (int) State::recording)
    {
        int w = written.load (std::memory_order_relaxed); const int room = buf.getNumSamples() - w, m = juce::jmin (n, room);
        if (w == 0 && m > 0) { startPos.store (playing ? pos : -1); wasPlaying.store (playing); }
        if (m > 0)
        {
            buf.copyFrom (0, w, l, m); buf.copyFrom (1, w, r != nullptr ? r : l, m);
            float pk = 0; for (int i = 0; i < m; ++i) pk = juce::jmax (pk, std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
            level.store (juce::jmax (pk, level.load (std::memory_order_relaxed) * 0.9f)); written.store (w + m, std::memory_order_release);
        }
        if (m < n) state.store ((int) State::full);
    }
    inside.store (0);
}

float Recorder::livePeak (double a, double b) const
{
    const int w = written.load (std::memory_order_acquire); const int s = (int) (a * w), e = juce::jmin (w, juce::jmax (s + 1, (int) (b * w))); float p = 0;
    for (int i = s; i < e; i += juce::jmax (1, (e - s) / 200)) p = juce::jmax (p, std::abs (buf.getSample (0, i)), std::abs (buf.getSample (1, i)));
    return p;
}

int Recorder::stop()
{
    if (! isRecording()) return 0;
    state.store (0); for (int i = 0; i < 200 && inside.load() != 0; ++i) juce::Thread::sleep (1);
    const int n = written.load(); level.store (0);
    if (n < (int) (0.05 * sr)) return 0;
    bool stereo = false; for (int i = 0; i < n && ! stereo; ++i) stereo = std::abs (buf.getSample (0, i) - buf.getSample (1, i)) > 1.0e-6f;
    Take t; t.id = nextId++; t.name = "TAKE " + juce::String (t.id); t.sr = sr; t.pos = startPos.load() >= 0 ? startPos.load() : cursor;
    t.audio = std::make_shared<juce::AudioBuffer<float>> (stereo ? 2 : 1, n);
    for (int c = 0; c < t.audio->getNumChannels(); ++c) t.audio->copyFrom (c, 0, buf, c, 0, n);
    for (int c = 0; c < t.audio->getNumChannels(); ++c) { const int f = juce::jmin (n / 2, (int) (0.004 * sr)); t.audio->applyGainRamp (c, 0, f, 0, 1); t.audio->applyGainRamp (c, n - f, f, 1, 0); }
    buf.setSize (0, 0);                                        // la memoria grande solo existe mientras grabas
    overlapOff (t); place (t, true, wasPlaying.load()); takes.push_back (t); publish();
    if (onChange) onChange();
    return t.id;
}

// escribe la toma en la voz de la linea de tiempo (o la quita), para verla y ponerle efectos sin esperar a otro PLAY
void Recorder::place (const Take& t, bool on, bool replace) { if (t.audio != nullptr) tl.addAudio (t.pos, *t.audio, on ? 1.0f : -1.0f, replace ? Timeline::Write::replace : Timeline::Write::add); }

void Recorder::placeAll() { for (auto& t : takes) if (t.active && t.audio != nullptr) tl.addAudio (t.pos, *t.audio, 1.0f, Timeline::Write::fillEmpty); }

void Recorder::overlapOff (const Take& k) { for (auto& t : takes) if (t.id != k.id && t.active && t.pos < k.end() && t.end() > k.pos) { place (t, false, false); t.active = false; } }

void Recorder::setActive (int id, bool on)
{
    for (auto& t : takes) if (t.id == id && t.active != on) { if (on) overlapOff (t); t.active = on; place (t, on, false); }
    publish(); if (onChange) onChange();
}

void Recorder::moveTake (int id, juce::int64 pos)
{
    for (auto& t : takes) if (t.id == id) { pos = juce::jmax<juce::int64> (0, pos); if (t.active) place (t, false, false); t.pos = pos; if (t.active) { overlapOff (t); place (t, true, false); } }
    publish(); if (onChange) onChange();
}

void Recorder::renameTake (int id, const juce::String& n) { for (auto& t : takes) if (t.id == id && n.trim().isNotEmpty()) t.name = n.trim().substring (0, 40); if (onChange) onChange(); }

void Recorder::removeTake (int id)
{
    for (size_t i = 0; i < takes.size(); ++i) if (takes[i].id == id) { removed = takes[i]; if (removed.active) place (removed, false, false); takes.erase (takes.begin() + (int) i); break; }
    publish(); if (onChange) onChange();
}

bool Recorder::undoRemove()
{
    if (removed.audio == nullptr) return false;
    const bool on = removed.active; removed.active = false; const int id = removed.id; takes.push_back (removed); removed = {};
    std::sort (takes.begin(), takes.end(), [] (auto& a, auto& b) { return a.id < b.id; });
    if (on) setActive (id, true); else { publish(); if (onChange) onChange(); }
    return true;
}

void Recorder::publish()
{
    PlaySet::Ptr next = new PlaySet(); for (auto& t : takes) if (t.active && t.audio != nullptr) next->items.push_back (t);
    const auto now = juce::Time::currentTimeMillis();
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [now] (auto& g) { return now - g.second > 2000; }), graveyard.end());
    if (current != nullptr) graveyard.push_back ({ current, now });
    current = next; live.store (next->items.empty() ? nullptr : next.get(), std::memory_order_release);
}

void Recorder::addTakes (float* l, float* r, int n, juce::int64 pos) noexcept
{
    auto* s = live.load (std::memory_order_acquire); if (s == nullptr || pos < 0) return;
    if (state.load (std::memory_order_relaxed) == (int) State::recording) return;      // grabando encima: la toma nueva es solo lo que entra
    for (auto& t : s->items)
    {
        const auto a = juce::jmax (pos, t.pos), b = juce::jmin (pos + n, t.end()); if (b <= a) continue;
        const int off = (int) (a - pos), src = (int) (a - t.pos), m = (int) (b - a);
        juce::FloatVectorOperations::add (l + off, t.audio->getReadPointer (0, src), m);
        if (r != nullptr && r != l) juce::FloatVectorOperations::add (r + off, t.audio->getReadPointer (t.audio->getNumChannels() > 1 ? 1 : 0, src), m);
    }
}

juce::ValueTree Recorder::toValueTree() const
{
    juce::ValueTree v ("Takes"); v.setProperty ("monitor", monitor.load(), nullptr);
    for (auto& t : takes)
    {
        if (t.audio == nullptr) continue; juce::ValueTree k ("Take");
        k.setProperty ("id", t.id, nullptr); k.setProperty ("name", t.name, nullptr); k.setProperty ("pos", t.pos, nullptr); k.setProperty ("sr", t.sr, nullptr); k.setProperty ("active", t.active, nullptr);
        k.setProperty ("flac", pack (*t.audio, t.sr), nullptr); v.appendChild (k, nullptr);
    }
    return v;
}

void Recorder::fromValueTree (const juce::ValueTree& v)
{
    takes.clear(); removed = {}; monitor.store ((bool) v.getProperty ("monitor", true));
    for (auto k : v)
    {
        auto* mb = k.getProperty ("flac").getBinaryData(); if (mb == nullptr) continue;
        juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> rd (f.createReaderFor (new juce::MemoryInputStream (*mb, false), true));
        if (rd == nullptr || rd->lengthInSamples <= 0 || rd->lengthInSamples > (juce::int64) (maxSeconds * 200000)) continue;
        Take t; t.id = (int) k.getProperty ("id", nextId); t.name = k.getProperty ("name").toString(); t.pos = (juce::int64) k.getProperty ("pos"); t.sr = (double) k.getProperty ("sr", 48000.0); t.active = (bool) k.getProperty ("active", true);
        t.audio = std::make_shared<juce::AudioBuffer<float>> ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (t.audio.get(), 0, (int) rd->lengthInSamples, 0, true, true);
        if (sr > 0 && std::abs (t.sr - sr) > 1) { t.audio = resample (*t.audio, t.sr, sr); t.pos = (juce::int64) std::llround ((double) t.pos * sr / t.sr); t.sr = sr; }
        nextId = juce::jmax (nextId, t.id + 1); takes.push_back (t);
    }
    // se ven en la linea de tiempo aunque FL todavia no haya sonado (las zonas ya traen su propio audio)
    placeAll();
    publish(); if (onChange) onChange();
}
