#include "Exporter.h"
#include "FxRender.h"

namespace exporter
{
static juce::String nameOf (const FxLayer& l) { if (l.presetKey.startsWith ("fx:")) if (auto* c = fx::findCard (l.presetKey.substring (3))) return c->name; return l.name.isNotEmpty() ? l.name : juce::String ("FX"); }

bool render (const Timeline& tl, const Recorder* rec, const Options& o, const Clock& ck, Audio& out)
{
    const double sr = tl.getSampleRate(); if (sr <= 0) return false;
    juce::AudioBuffer<float> body; juce::int64 at = 0; out.sr = sr;
    if (o.what == What::take)
    {
        auto* t = rec != nullptr ? rec->find (o.take) : nullptr; if (t == nullptr || t->audio == nullptr) return false;
        body.setSize (2, t->audio->getNumSamples()); for (int c = 0; c < 2; ++c) body.copyFrom (c, 0, *t->audio, juce::jmin (c, t->audio->getNumChannels() - 1), 0, body.getNumSamples());
        at = t->pos; out.name = t->name;
    }
    else if (o.region > 0)
    {
        auto* z = tl.findRegion (o.region); if (z == nullptr || z->source.getNumSamples() == 0 || z->layers.empty()) return false;
        std::vector<FxLayer> use;
        if (o.what == What::layers) { for (int i : o.layers) if (juce::isPositiveAndBelow (i, (int) z->layers.size())) use.push_back (z->layers[(size_t) i]); if (use.empty()) return false; for (auto& l : use) l.values.erase ("off"); }
        else if (o.what != What::dry) use = z->layers;
        const int n = z->source.getNumSamples(); Timeline::RenderOut ro;
        if (! use.empty()) tl.renderFn (Timeline::RenderIn { z->source, use, sr, ck.tempo, z->start }, ro);
        const juce::int64 a = juce::jmax (-z->start, juce::jmin<juce::int64> (0, ro.wet.getNumSamples() > 0 ? ro.wetOffset : 0));
        const juce::int64 b = o.tails ? juce::jmax<juce::int64> (n, ro.wetOffset + ro.wet.getNumSamples()) : n;
        body.setSize (2, (int) (b - a)); body.clear(); at = z->start + a;
        if (o.what != What::wet && ! o.wetOnly)
        {
            const int f = juce::jmin (n / 2, (int) (0.003 * sr));                                            // la voz entra y sale sin click
            for (int i = 0; i < n; ++i)
            {
                const float g = (i < (int) ro.dryGain.size() ? ro.dryGain[(size_t) i] : 1.0f) * juce::jmin (1.0f, (float) (juce::jmin (i, n - 1 - i) + 1) / (float) f), m = z->source.getSample (0, i) * g, s = z->source.getNumChannels() > 1 ? z->source.getSample (1, i) * g : 0.0f;
                body.setSample (0, (int) (i - a), m + s); body.setSample (1, (int) (i - a), m - s);
            }
        }
        for (int c = 0; c < 2 && ro.wet.getNumSamples() > 0; ++c)
        {
            const auto s0 = juce::jmax (a, ro.wetOffset), s1 = juce::jmin (b, ro.wetOffset + ro.wet.getNumSamples());
            if (s1 > s0) body.addFrom (c, (int) (s0 - a), ro.wet, juce::jmin (c, ro.wet.getNumChannels() - 1), (int) (s0 - ro.wetOffset), (int) (s1 - s0));
        }
        if (! o.tails) { const int f = juce::jmin (n / 2, (int) (0.005 * sr)); body.applyGainRamp (body.getNumSamples() - f, f, 1, 0); }
        juce::StringArray names; for (auto& l : use) names.add (nameOf (l));
        out.name = o.what == What::dry ? juce::String ("DRY") : names.size() > 4 ? "CHAIN " + juce::String (names.size()) + " FX" : names.joinIntoString (" + ");
        if (o.what == What::wet || o.wetOnly) out.name << " WET";
    }
    else
    {
        auto a = o.from, b = o.to; if (b <= a) { a = 0; b = tl.getMaxPos(); } if (b <= a) return false;
        const bool dry = o.what != What::wet, wet = o.what != What::dry;
        if (o.tails && wet) b = tl.soundingRange (a, b).getEnd();
        tl.renderMixdown (a, b, body, dry, wet); at = a;
        const int n = body.getNumSamples(), f = juce::jmin (n / 2, (int) (0.003 * sr)); if (a > 0) body.applyGainRamp (0, f, 0, 1); body.applyGainRamp (n - f, f, 1, 0);
        out.name = o.what == What::wet ? "FX ONLY" : o.what == What::dry ? "DRY" : "FULL MIX";
    }
    // hasta la linea de compas anterior, con silencio
    const double bar = 60.0 / ck.tempo.bpm * sr * ck.beatsPerBar;
    juce::int64 line = at; int barNo = 0;
    if (o.toBar && bar > 64) { const auto k = (juce::int64) std::floor (((double) (at - ck.tempo.offset) + 1.0) / bar); line = juce::jmin (at, juce::jmax<juce::int64> (0, ck.tempo.offset + (juce::int64) std::llround ((double) k * bar))); barNo = (int) k + 1; }
    const int pad = (int) (at - line);
    out.buf.setSize (2, pad + body.getNumSamples()); out.buf.clear(); for (int c = 0; c < 2; ++c) out.buf.copyFrom (c, pad, body, c, 0, body.getNumSamples());
    out.start = line; out.bar = barNo; if (barNo > 0) out.name << " - bar " << barNo;
    return out.buf.getNumSamples() > 0;
}

juce::File write (const Audio& a, const juce::File& dir, int bits)
{
    if (a.buf.getNumSamples() == 0 || a.sr <= 0 || ! dir.createDirectory()) return {};
    bits = bits == 16 || bits == 32 ? bits : 24;
    auto f = dir.getNonexistentChildFile (juce::File::createLegalFileName ("INSANE " + a.name), ".wav", false);
    auto os = f.createOutputStream(); if (os == nullptr) return {};
    juce::WavAudioFormat wav; const auto meta = juce::WavAudioFormat::createBWAVMetadata ("INSANE", "INSANE", "", juce::Time::getCurrentTime(), a.start, "");
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), a.sr, 2, bits, meta, 0)); if (w == nullptr) { os.reset(); f.deleteFile(); return {}; }
    os.release();
    bool ok;
    if (bits == 16)
    {
        juce::AudioBuffer<float> d; d.makeCopyOf (a.buf); juce::Random r (1);                                // dither triangular: las colas no se cortan
        for (int c = 0; c < 2; ++c) { auto* p = d.getWritePointer (c); for (int i = 0; i < d.getNumSamples(); ++i) if (p[i] != 0.0f) p[i] += (r.nextFloat() - r.nextFloat()) / 32768.0f; }
        ok = w->writeFromAudioSampleBuffer (d, 0, d.getNumSamples());
    }
    else ok = w->writeFromAudioSampleBuffer (a.buf, 0, a.buf.getNumSamples());
    ok = w->flush() && ok; w.reset(); if (! ok) { f.deleteFile(); return {}; }
    return f;
}

juce::File folder() { return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("INSANE"); }
}
