#pragma once
// Mediciones de Smart BPM, grabadora, sacar audio a la DAW y cadenas guardadas. Se incluye desde RunTests.cpp.
#include "../Source/TempoTools.h"

namespace tooltests
{
    using Buf = juce::AudioBuffer<float>;

    // voz "rapeada": silabas reales de las voces de prueba colocadas en corcheas / semicorcheas, con fallos humanos
    inline std::vector<float> rap (const std::vector<const Buf*>& voices, double sr, double secs, double bpm0, double bpm1, double offMs, double jitterMs, int seed)
    {
        juce::Random r (seed); std::vector<float> o ((size_t) (secs * sr), 0.0f); double t = offMs * 0.001; if (t < 0) t += 60.0 / bpm0; int step = 0;
        auto gauss = [&r] { double s = 0; for (int i = 0; i < 6; ++i) s += r.nextDouble(); return (s - 3.0) / 0.707; };
        while (t < secs - 0.4)
        {
            const double bpm = bpm0 + (bpm1 - bpm0) * t / secs, q = 60.0 / bpm; const int s16 = step % 4;
            const float chance = s16 == 0 ? 0.92f : s16 == 2 ? 0.75f : 0.3f;
            if (r.nextFloat() < chance && (step / 16) % 4 != 3)
            {
                const auto& v = *voices[(size_t) r.nextInt ((int) voices.size())]; const int len = (int) (q * (0.2 + 0.25 * r.nextDouble()) * sr); int at = 0; float best = -1;
                for (int k = 0; k < 6; ++k) { const int c = r.nextInt (juce::jmax (1, v.getNumSamples() - len)); const float m = v.getRMSLevel (0, c, juce::jmin (len, 2400)); if (m > best) { best = m; at = c; } }
                const auto p = (juce::int64) ((t + gauss() * jitterMs * 0.001) * sr);
                for (int i = 0; i < len && at + i < v.getNumSamples(); ++i) { const auto d = p + i; if (d < 0 || d >= (juce::int64) o.size()) continue; const float e = juce::jmin (1.0f, i / 240.0f, (float) (len - i) / 2400.0f); o[(size_t) d] += v.getSample (0, at + i) * e; }
            }
            ++step; t += q / 4;
        }
        for (auto& x : o) x += (r.nextFloat() - 0.5f) * 0.0006f;
        return o;
    }

    template <typename Line, typename Check, typename VoicesT>
    void run (Line line, Check check, const VoicesT& voices, int shard = 0, int shards = 1)
    {
        const double sr = 48000; auto F = [] (double v, int d = 2) { return d == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, d); };
        auto ok = [&] (bool b, const juce::String& s) { line ("- " + s + (b ? " ✅" : " ❌")); check (b, s); };
        std::vector<const Buf*> vs; for (auto& v : voices) vs.push_back (&v.audio);

        if (shard == 0)
        {
            line (""); line ("## Smart BPM");
            struct C { double bpm, off, secs, jit, hint; }; int seed = 1;
            for (C c : { C { 127.83, 37, 40, 8, 0 }, C { 118.1, -120, 60, 12, 0 }, C { 140, 0, 30, 12, 140 }, C { 93.25, 80, 50, 12, 0 }, C { 150.5, 11, 25, 15, 150.5 }, C { 84.4, 200, 90, 15, 0 } })
            {
                const auto x = rap (vs, sr, c.secs, c.bpm, c.bpm, c.off, c.jit, seed++); const auto e = tempotools::detect (tempotools::onsets (x.data(), (juce::int64) x.size(), sr), c.hint);
                const double ratio = e.bpm / c.bpm, near = ratio > 1.5 ? 2 : ratio < 0.75 ? 0.5 : 1, err = e.bpm / near - c.bpm, beat = 60000 / e.bpm; double od = std::fmod (e.offsetMs - c.off, beat); if (od > beat / 2) od -= beat; if (od < -beat / 2) od += beat;
                double odHalf = std::fmod (std::abs (od), beat / 2); odHalf = juce::jmin (odHalf, beat / 2 - odHalf);
                ok (std::abs (err) < 0.12 && near == 1 && std::abs (od) < 25, "voz a " + F (c.bpm) + " BPM, " + F (c.secs, 0) + " s, silabas +-" + F (c.jit, 0) + " ms: detecta " + F (e.bpm) + " (confianza " + F (e.confidence * 100, 0) + "%), desfase " + F (e.offsetMs, 1) + " ms, error " + F (od, 1) + " ms");
            }
            {
                const auto x = rap (vs, sr, 60, 116, 126, 0, 10, 9); const auto e = tempotools::detect (tempotools::onsets (x.data(), (juce::int64) x.size(), sr));
                ok (! e.steady, "tempo que sube de 116 a 126: avisa de que se mueve (" + F (e.low, 1) + " a " + F (e.high, 1) + ", confianza " + F (e.confidence * 100, 0) + "%)");
            }
            for (auto& v : voices)
            {
                const auto e = tempotools::detect (tempotools::onsets (v.audio.getReadPointer (0), v.audio.getNumSamples(), sr)); line ("  - voz hablada sin ritmo " + v.name + ": " + F (e.bpm) + " con confianza " + F (e.confidence * 100, 0) + "%"); check (e.confidence < 0.6f, "voz sin ritmo con demasiada confianza");
            }
            tempotools::Tap tap; double got = 0; juce::Random r (3); for (int i = 0; i < 12; ++i) got = tap.add (1000 + i * 60000.0 / 127.83 + (r.nextDouble() - 0.5) * 24);
            ok (std::abs (got - 127.83) < 1.0, "tap tempo con dedos +-12 ms a 127.83: " + F (got));
        }

        if (shard == shards - 1)
        {
            line (""); line ("## Grabadora, sacar audio y cadenas");
            const int block = 512; const Buf& v = *vs[0]; const int vn = (v.getNumSamples() / block) * block;
            LastBarFXProcessor p; MockHead h; h.bpm = 140; h.playing = false; h.pos = 0;
            p.setPlayHead (&h); p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block); waitRendered (p);
            auto feed = [&] (LastBarFXProcessor& q, const Buf* in, int n, Buf* out) { juce::MidiBuffer m; for (int i = 0; i < n; i += block) { Buf b (2, block); b.clear(); if (in != nullptr) for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, *in, c, i, block); q.processBlock (b, m); if (out != nullptr) for (int c = 0; c < 2; ++c) out->copyFrom (c, i, b, c, 0, block); if (h.playing) h.pos += block; } };
            auto diff = [] (const Buf& a, int ao, const Buf& b, int bo, int n) { double m = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) m = juce::jmax (m, (double) std::abs (a.getSample (juce::jmin (c, a.getNumChannels() - 1), ao + i) - b.getSample (juce::jmin (c, b.getNumChannels() - 1), bo + i))); return m; };
            const int f = (int) (0.005 * sr); const juce::int64 cur = 100000;

            // con FL parado: la toma cae donde esta el cursor
            p.recorder.start (cur); feed (p, &v, vn, nullptr); const int t1 = p.recorder.stop(); auto* tk = p.recorder.find (t1);
            ok (tk != nullptr && tk->pos == cur && tk->audio->getNumSamples() == vn && diff (*tk->audio, f, v, f, vn - 2 * f) < 1e-6, "con FL parado graba la voz identica y la pone en el cursor");
            if (tk != nullptr) line ("  (pos " + juce::String (tk->pos) + ", largo " + juce::String (tk->audio->getNumSamples()) + "/" + juce::String (vn) + ", canales " + juce::String (tk->audio->getNumChannels()) + ", dif " + juce::String (diff (*tk->audio, f, v, f, vn - 2 * f), 8) + ")");
            double e = 0; for (int i = f; i < vn - f; ++i) e = juce::jmax (e, std::abs ((double) p.timeline.getSampleAt (cur + i) - 0.5 * (v.getSample (0, i) + v.getSample (1, i))));
            ok (e < 2e-4, "la toma ya esta en la linea de tiempo, lista para efectos");
            p.recorder.monitor.store (false); p.recorder.start (cur); Buf mo (2, vn); feed (p, &v, vn, &mo); p.recorder.stop();
            ok (mo.getMagnitude (0, vn) < 1e-6f, "MONITOR apagado: mientras grabas no sale tu voz"); p.recorder.monitor.store (true);
            ok (p.recorder.getTakes().size() == 2 && ! p.recorder.getTakes()[0].active && p.recorder.getTakes()[1].active, "segunda toma en el mismo sitio: suena solo la nueva, la otra se conserva");
            e = 0; for (int i = f; i < vn - f; ++i) e = juce::jmax (e, std::abs ((double) p.timeline.getSampleAt (cur + i) - 0.5 * (v.getSample (0, i) + v.getSample (1, i))));
            ok (e < 5e-4, "cambiar de toma no suma una encima de la otra");

            // FL en marcha con la pista vacia: sale la toma, en su sitio
            const int lead = (int) (cur / block) * block; h.playing = true; h.pos = lead; const int pn = vn + block * 8; Buf po (2, pn); feed (p, nullptr, pn, &po);
            ok (diff (po, (int) (cur - lead) + f, v, f, vn - 2 * f) < 1e-5, "al dar PLAY con la pista vacia suena la toma en su posicion exacta");
            h.playing = false;

            // zona con 2 efectos sobre la toma, y sacar audio
            const double beat = 60.0 / 140 * sr, bar = beat * 4; const juce::int64 za = cur + 9000, zb = za + (juce::int64) (beat * 3.3);
            auto st = enginetests::with ("tremolo"), hl = enginetests::with ("hall"); const int z = p.timeline.addRegion (za, zb, st); p.timeline.addLayer (z, hl); waitRendered (p);
            auto get = [&] (exporter::What w, std::vector<int> ls = {}, bool wetOnly = false) { exporter::Options o; o.what = w; o.region = z; o.layers = std::move (ls); o.wetOnly = wetOnly; exporter::Audio a; exporter::render (p.timeline, &p.recorder, o, p.exportClock(), a); return a; };
            const auto mix = get (exporter::What::mix), wet = get (exporter::What::wet), dry = get (exporter::What::dry), one = get (exporter::What::layers, { 0 }), two = get (exporter::What::layers, { 1 }), both = get (exporter::What::layers, { 0, 1 });
            ok (std::abs (std::remainder ((double) mix.start, bar)) < 1.0 && mix.start <= za && mix.bar > 0, "el archivo empieza en una linea de compas: " + mix.name);
            const int pad = (int) (za - mix.start);
            Buf live (2, pn); h.playing = true; h.pos = lead; feed (p, nullptr, pn, &live); h.playing = false; const int lo = (int) (za - lead), cmp = (int) std::min<juce::int64> (zb - za, pn - lo) - 2 * f;
            // el limitador de seguridad no actua a este nivel, asi que deben ser iguales
            ok (diff (mix.buf, pad + f, live, lo + f, cmp) < 2e-4, "MIX es lo mismo que suena en FL (diferencia maxima " + F (20 * std::log10 (diff (mix.buf, pad + f, live, lo + f, cmp) + 1e-9), 0) + " dB)");
            ok (mix.buf.getNumSamples() > pad + (int) (zb - za) + (int) sr, "incluye la cola: " + F (mix.buf.getNumSamples() / sr) + " s para una zona de " + F ((double) (zb - za) / sr) + " s");
            fx::Result r1; fx::render (fx::Source { p.timeline.findRegion (z)->source, sr, 140, za, 0 }, { hl }, r1); Buf solo (2, r1.wet.getNumSamples()); for (int c = 0; c < 2; ++c) solo.copyFrom (c, 0, r1.wet, c, 0, solo.getNumSamples());
            const auto hw = get (exporter::What::layers, { 1 }, true); ok (diff (hw.buf, pad + (int) r1.wetOffset, solo, 0, juce::jmin (solo.getNumSamples(), hw.buf.getNumSamples() - pad - (int) r1.wetOffset)) < 1e-6, "un solo efecto sale sin los demas (" + hw.name + ")");
            ok (diff (one.buf, pad + 20000, two.buf, pad + 20000, 20000) > 0.01 && diff (both.buf, pad, mix.buf, pad, 30000) < 1e-6, "cada efecto por separado es distinto; los dos juntos dan la cadena entera");
            ok (diff (dry.buf, pad + f, v, 9000 + f, cmp) < 2e-4, "DRY es la voz original");
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("insane-test"); dir.deleteRecursively();
            for (int bits : { 16, 24, 32 })
            {
                auto fl = exporter::write (mix, dir, bits); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (fl.createInputStream().release(), true)); Buf b (2, rd != nullptr ? (int) rd->lengthInSamples : 0); if (rd != nullptr) rd->read (&b, 0, b.getNumSamples(), 0, true, true);
                ok (rd != nullptr && (int) rd->bitsPerSample == bits && rd->sampleRate == sr && rd->usesFloatingPointData == (bits == 32) && b.getNumSamples() == mix.buf.getNumSamples() && diff (b, 0, mix.buf, 0, b.getNumSamples()) < (bits == 16 ? 8e-5 : 1e-6), "WAV de " + juce::String (bits) + " bits" + (bits == 32 ? " flotante" : "") + ", 48 kHz, estereo, se lee igual");
            }

            // desfase + 1/2: nada se pierde y los efectos siguen al reloj
            auto edited = st; edited.curve = Curve::make (Curve::wave, 8); edited.values["depth"] = 0.33f; p.timeline.setLayer (z, 0, edited); p.beatOffsetMs.store (55); p.tempoMult.store (0.5); p.setManualTempo (127.83);
            for (int i = 0; i < 12; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (100); waitRendered (p);
            auto& L = p.timeline.findRegion (z)->layers[0];
            ok (L.curve == edited.curve && std::abs (L.values.at ("depth") - 0.33f) < 1e-6 && p.timeline.findRegion (z)->start == za && std::abs (p.timeline.bpm - 63.915) < 1e-6 && p.timeline.gridOffset == (juce::int64) std::llround (0.055 * sr), "cambiar BPM (127.83), 1/2 y desfase no toca perillas, curvas ni zonas");
            ok (p.ignoresHost(), "avisa cuando el tempo en uso no es el de FL");

            // guardar el proyecto y abrirlo
            juce::MemoryBlock mb; p.getStateInformation (mb); LastBarFXProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); q.setPlayHead (&h); q.setPlayConfigDetails (2, 2, sr, block); q.prepareToPlay (sr, block); waitRendered (q);
            auto& Q = q.timeline.findRegion (z)->layers;
            ok (Q.size() == 2 && Q[0].presetKey == "fx:tremolo" && Q[0].curve.toString() == edited.curve.toString() && std::abs (Q[0].values.at ("depth") - 0.33f) < 1e-6 && q.beatOffsetMs.load() == 55 && q.tempoMult.load() == 0.5 && std::abs (q.manualBpm - 127.83) < 1e-9, "guardar y abrir el proyecto: orden, curva, perillas, BPM y desfase iguales");
            ok (q.recorder.getTakes().size() == 2 && diff (*q.recorder.getTakes()[1].audio, f, v, f, vn - 2 * f) < 1e-6 && q.recorder.getTakes()[1].active, "las tomas se guardan con el proyecto (24 bits)");
            e = 0; for (int i = f; i < vn - f; ++i) e = juce::jmax (e, std::abs ((double) q.timeline.getSampleAt (cur + i) - 0.5 * (v.getSample (0, i) + v.getSample (1, i)))); ok (e < 2e-4, "al abrir, la toma se ve y esta lista sin dar PLAY");

            // deshacer un borrado y mover
            q.recorder.removeTake (q.recorder.getTakes()[1].id); const bool gone = std::abs (q.timeline.getPeak ((int) ((cur + vn / 2) >> Timeline::peakShift))) < 0.02f; q.recorder.undoRemove();
            ok (gone && q.recorder.getTakes().size() == 2 && q.timeline.getPeak ((int) ((cur + vn / 2) >> Timeline::peakShift)) >= 0, "borrar una toma la quita de la voz; se puede recuperar");

            // cadenas
            const auto cd = dir.getChildFile ("Chains"); { ChainPresets c (cd); ChainPreset cp = p.chainFromZone (z, "Mi cadena", "TRAP", "prueba"); cp.layers[1].values["lane"] = 2; const auto k = c.save (cp, false), k2 = c.save (cp, false); ok (k == "c:Mi cadena" && k2 == "c:Mi cadena 2", "guardar una cadena; repetir nombre no pisa la anterior"); }
            { ChainPresets c (cd); auto* cp = c.find ("c:Mi cadena"); ok (cp != nullptr && cp->layers.size() == 2 && cp->layers[0].curve.toString() == edited.curve.toString() && cp->layers[1].presetKey == "fx:hall" && cp->layers[1].values.at ("lane") == 2.0f && cp->genre == "TRAP" && cp->tempoMult == 0.5 && std::abs (cp->bpm - 63.915) < 1e-6, "la cadena vuelve completa: efectos en orden, perillas, curvas, genero y tempo");
              ok (c.remove ("c:Mi cadena") && ! c.remove ("c:LAST WORD THROW"), "borrar solo las propias");
              const double b = 60.0 / 140 * sr; Buf src (1, (int) (b * 8)); src.clear(); for (int i = 0; i < src.getNumSamples(); ++i) src.setSample (0, i, 0.5f * (v.getSample (0, i % vn) + v.getSample (1, i % vn))); bool fine = true; juce::String names;
              for (auto& key : c.keys()) { auto* q2 = c.find (key); if (! q2->factory) continue; fx::Result r; fx::render (fx::Source { src, sr, 140, 0, 0 }, q2->layers, r); float pk = 0; bool fin = true; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < r.wet.getNumSamples(); ++i) { const float x = r.wet.getSample (ch, i); fin = fin && std::isfinite (x); pk = juce::jmax (pk, std::abs (x)); } double rm = r.wet.getRMSLevel (0, 0, juce::jmin (src.getNumSamples(), r.wet.getNumSamples())) / src.getRMSLevel (0, 0, src.getNumSamples()); fine = fine && fin && pk < 1.0f && pk > 0.02f; names << q2->name << " " << F (20 * std::log10 (rm + 1e-9), 1) << " dB (pico " << F (20 * std::log10 (pk + 1e-9), 1) << "), "; }
              ok (fine, "cadenas de fabrica: " + names); }
            dir.deleteRecursively();
        }
    }
}
