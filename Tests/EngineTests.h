#pragma once
// Mediciones del motor nuevo: reloj, curvas, orden real de la cadena y cada efecto.
#include "../Source/FxEngines.h"
#include "../Source/FxRender.h"
#include "../Source/TestSignals.h"
#include <chrono>

namespace enginetests
{
    using Buf = juce::AudioBuffer<float>;
    struct Mixed { Buf out; int zone = 0; };                       // voz + efectos; zone = donde empieza la zona

    // lo que se oye: la voz sigue sonando antes y despues de la zona
    inline Mixed hear (const Buf& song, int a, int b, const std::vector<FxLayer>& layers, double sr, double bpm, juce::int64 offset = 0)
    {
        Buf z (song.getNumChannels(), b - a); for (int c = 0; c < z.getNumChannels(); ++c) z.copyFrom (c, 0, song, c, a, b - a);
        fx::Result r; fx::render (fx::Source { z, sr, bpm, a, offset }, layers, r);
        Mixed m; const int len = juce::jmax (song.getNumSamples(), a + (int) r.wetOffset + r.wet.getNumSamples()); m.zone = a; m.out.setSize (2, len); m.out.clear();
        for (int i = 0; i < song.getNumSamples(); ++i)
        {
            const float g = i >= a && i < b ? r.dryGain[(size_t) (i - a)] : 1.0f, mid = song.getSample (0, i) * g, sd = song.getNumChannels() > 1 ? song.getSample (1, i) * g : 0;
            m.out.setSample (0, i, mid + sd); m.out.setSample (1, i, mid - sd);
        }
        for (int c = 0; c < 2; ++c) for (int i = 0; i < r.wet.getNumSamples(); ++i) { const int t = a + (int) r.wetOffset + i; if (t >= 0 && t < len) m.out.addSample (c, t, r.wet.getSample (c, i)); }
        return m;
    }
    inline double rms (const Buf& b, int c, int s, int e) { double q = 0; s = juce::jmax (0, s); e = juce::jmin (b.getNumSamples(), e); for (int i = s; i < e; ++i) q += b.getSample (c, i) * b.getSample (c, i); return std::sqrt (q / juce::jmax (1, e - s)); }
    inline double db (double v) { return 20.0 * std::log10 (v + 1e-9); }

    // tonos puros sostenidos: cualquier salto de la forma de onda se ve como energia aguda que no estaba (click)
    inline double clickDb (const Buf& out, double sr, int* where = nullptr)
    {
        double worst = 0, ref = 0; const int w = juce::jmax (8, (int) (0.001 * sr));
        for (int c = 0; c < 2; ++c)
        {
            juce::IIRFilter h[3]; for (auto& f : h) f.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 9000, 0.7)); double e = 0; int k = 0;
            for (int i = 0; i < out.getNumSamples(); ++i) { float v = out.getSample (c, i); for (auto& f : h) v = f.processSingleSampleRaw (v); e += v * v; if (++k >= w) { if (e / w > worst) { worst = e / w; if (where != nullptr) *where = i; } e = 0; k = 0; } }
            ref = juce::jmax (ref, rms (out, c, 0, out.getNumSamples()));
        }
        return 10.0 * std::log10 (worst + 1e-18) - db (ref);
    }

    inline double goertzel (const Buf& b, int c, int s, int n, double f, double sr)
    {
        double re = 0, im = 0; for (int i = 0; i < n && s + i < b.getNumSamples(); ++i) { const double w = 0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / n), p = 2 * juce::MathConstants<double>::pi * f * i / sr; re += w * b.getSample (c, s + i) * std::cos (p); im += w * b.getSample (c, s + i) * std::sin (p); }
        return 4.0 * std::sqrt (re * re + im * im) / n;
    }
    inline FxLayer with (const char* id, std::initializer_list<std::pair<const char*, float>> v = {}, int size = 0) { auto l = fx::makeCard (id); l.values["size"] = (float) size; for (auto& [k, x] : v) l.values[k] = x; return l; }
    inline float pick (int i, int n) { return fx::KnobSpec::forIndex (i, n); }

    template <typename Line, typename Check>
    void run (Line line, Check check, const juce::File& wavDir = {}, int shard = 0, int shards = 1)
    {
        const double sr = 48000, bpm = 140, beat = 60.0 / bpm * sr; auto at = [&] (double b) { return (int) std::lround (b * beat); };
        auto R = [] (double v, int d = 1) { return d == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, d); };
        auto ok = [&] (bool b, const juce::String& s) { line ("- " + s + (b ? " ✅" : " ❌")); check (b, s); };
        if (shard == 0) {
        line (""); line ("## Motor nuevo: reloj, curvas, cadena y efectos");

        // ---- clicks de prueba en cada 1/16: se ve exactamente donde cae cada repeticion ----
        Buf ticks (1, at (16)); ticks.clear();
        for (int k = 0; k < 64; ++k) { const int p = at (k * 0.25); const float h = 0.2f + 0.05f * (float) (k % 8); for (int i = 0; i < 240; ++i) ticks.setSample (0, p + i + 200, h * (float) std::sin (i * 0.25) * (float) std::exp (-i / 50.0)); }
        {
            // stutter 1/8 x4 sobre 2 compases: TODAS las repeticiones deben ser iguales a la primera de su grupo
            auto l = with ("stutter", { { "rate", pick (3, 9) }, { "rep", pick (2, 7) } });
            auto m = hear (ticks, at (4), at (12), { l }, sr, bpm); double worst = 0; int cells = 0;
            for (int g = 0; g < 4; ++g) for (int k = 1; k < 4; ++k)
            {
                const int s0 = at (4 + g * 2), s1 = at (4 + g * 2 + k * 0.5); double best = 9;
                for (int sh = -1; sh <= 1; ++sh) { double d = 0, e = 1e-9; for (int i = 200; i < at (0.5) - 400; ++i) { const double a = m.out.getSample (0, s0 + i), b = m.out.getSample (0, s1 + i + sh); d += (a - b) * (a - b); e += a * a; } best = juce::jmin (best, d / e); }      // 1 muestra = 0.02 ms de redondeo
                worst = juce::jmax (worst, best); ++cells;
            }
            ok (worst < 0.02, "STUTTER 1/8 x4 en 2 compases: " + juce::String (cells) + " repeticiones clavadas al tempo en toda la zona (diferencia maxima " + R (db (std::sqrt (worst))) + " dB)");
            // 1/2 .. 1/64: la distancia entre repeticiones
            juce::String txt; bool all = true; const double beats[] = { 2, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 0.0625 };
            Buf vow; testsignals::makeVowelWord (vow, sr, 16 * beat / sr + 0.2, 180); Buf noise (1, at (16)); juce::Random rn (3); for (int i = 0; i < noise.getNumSamples(); ++i) noise.setSample (0, i, rn.nextFloat() * 0.4f - 0.2f);
            for (int q = 0; q < 9; ++q)
            {
                auto s = with ("stutter", { { "rate", pick (q, 9) }, { "rep", pick (6, 7) } }); auto r = hear (noise, at (4), at (12), { s }, sr, bpm);
                const int lag = (int) std::lround (beats[q] * beat); double best = -1; int bl = 0; const int s0 = at (4) + lag + 300;
                for (int dl = -60; dl <= 60; ++dl) { double c = 0; for (int i = 0; i < juce::jmin (2000, lag - 600 > 200 ? lag - 600 : lag); ++i) c += r.out.getSample (0, s0 + i) * r.out.getSample (0, s0 + i + lag + dl); if (c > best) { best = c; bl = dl; } }
                all = all && std::abs (bl) <= 1; txt << (q ? " " : "") << bl;
            }
            ok (all, "STUTTER en 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/64: error en muestras " + txt);
        }
        {
            // reloj comun: mover la rejilla mueve el ritmo, sin tocar la zona ni los ajustes
            Buf flat (1, at (16)); juce::Random rn (4); for (int i = 0; i < flat.getNumSamples(); ++i) flat.setSample (0, i, rn.nextFloat() * 0.4f - 0.2f);
            const int off = (int) (0.05 * sr); juce::String txt; bool all = true;
            for (auto* id : { "slice", "tremolo" })
            {
                auto l = with (id, { { "rate", pick (id[0] == 's' ? 1 : 3, 9) } }, id[0] == 's' ? 0 : 2); auto a = hear (flat, at (4), at (12), { l }, sr, bpm), b = hear (flat, at (4), at (12), { l }, sr, bpm, off);
                auto edge = [&] (const Buf& o) { bool loud = false; for (int i = at (6) + 3000; i < at (9); i += 24) { const double q = rms (o, 0, i, i + 240); if (q > 0.08) loud = true; if (loud && q < 0.03) return i; } return 0; }; const int d = edge (b.out) - edge (a.out); all = all && std::abs (d - off) < 100; txt << " " << id << " +" << R (d / sr * 1000) << " ms";
            }
            ok (all, "Beat offset de 50 ms mueve el ritmo:" + txt);
        }
        {
            // curvas: el volumen mojado sigue a la curva
            Buf tone (1, at (20)); for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.2f * (float) std::sin (i * 2 * juce::MathConstants<double>::pi * 220 / sr));
            auto l = with ("slice", { { "gate", 0.0f } }); l.grid.assign (16, 0); l.curve = Curve::make (Curve::rise, 16);      // corte total x curva = la voz baja justo lo que dice la curva
            auto m = hear (tone, at (4), at (20), { l }, sr, bpm); double err = 0; for (int k = 1; k < 10; ++k) { const int p = at (4 + 1.6 * k); err = juce::jmax (err, std::abs (rms (m.out, 0, p - 1000, p + 1000) / (0.2 / std::sqrt (2.0)) - (1 - k / 10.0))); }
            ok (err < 0.02, "Curva RISE: el efecto sigue a la curva en los 9 puntos medidos (error maximo " + R (err * 100) + "%)");
            auto p = with ("pitch", { { "semi", (12.0f + 24) / 48 } }); p.curve = Curve::make (Curve::rise, 16); Buf v; testsignals::makeVowelWord (v, sr, 20 * beat / sr, 160); Buf vm (1, v.getNumSamples()); vm.copyFrom (0, 0, v, 0, 0, v.getNumSamples());
            auto q = hear (vm, at (4), at (20), { p }, sr, bpm); juce::String t; bool good = true;
            for (double x : { 0.25, 0.5, 0.75 }) { const int c = at (4 + 16 * x), n = 8192; const double f0 = 160 * std::exp2 (x); double bf = 0, bv = 0; for (double f = f0 * 0.9; f < f0 * 1.1; f += 0.5) { double g = 0; for (int h = 1; h < 6; ++h) g += goertzel (q.out, 0, c - n / 2, n, f * h, sr); if (g > bv) { bv = g; bf = f; } } const double ct = 1200 * std::log2 (bf / f0); good = good && std::abs (ct) < 40; t << " " << R (ct, 0); }
            ok (good, "PITCH +12 con curva RISE: desafinacion en centesimas a 25, 50 y 75% de la zona:" + t);
            auto rv = with ("reverb"); rv.curve = Curve::make (Curve::fadeIn, 16); auto rw = hear (tone, at (4), at (20), { rv }, sr, bpm); fx::Result res; Buf z (1, at (16)); z.copyFrom (0, 0, tone, 0, at (4), at (16)); fx::render (fx::Source { z, sr, bpm, at (4), 0 }, { rv }, res);
            const double e0 = rms (res.wet, 0, 0, at (3)), e1 = rms (res.wet, 0, at (13), at (16)); ok (e1 > e0 * 6, "REVERB con curva FADE IN: la reverb crece " + R (db (e1 / e0)) + " dB de principio a fin");
        }
        {
            // orden real
            Buf w; testsignals::makeSpeechWord (w, sr); Buf song (1, at (8)); song.clear(); song.copyFrom (0, at (1), w, 0, 0, w.getNumSamples());
            auto diff = [&] (const std::vector<FxLayer>& x, const std::vector<FxLayer>& y) { auto a = hear (song, at (1), at (2), x, sr, bpm), b = hear (song, at (1), at (2), y, sr, bpm); const int n = juce::jmin (a.out.getNumSamples(), b.out.getNumSamples()); double d = 0, e = 1e-9; for (int i = 0; i < n; ++i) { const double u = a.out.getSample (0, i), v = b.out.getSample (0, i); d += (u - v) * (u - v); e += u * u; } return db (std::sqrt (d / e)); };
            const auto rv = with ("reverb", {}, 1), dl = with ("delay", {}, 1), tr = with ("tremolo", { { "depth", 1.0f } }, 2), pt = with ("pitch"), st = with ("stutter");
            const double d1 = diff ({ rv, dl }, { dl, rv }), d2 = diff ({ rv, tr }, { tr, rv }), d3 = diff ({ pt, st, rv }, { rv, st, pt }), d0 = diff ({ rv, dl }, { rv, dl });
            ok (d1 > -30 && d2 > -20 && d3 > -20 && d0 < -80, "El orden cambia el sonido: REVERB/DELAY " + R (d1) + " dB de diferencia, REVERB/TREMOLO " + R (d2) + " dB, PITCH-STUTTER-REVERB al reves " + R (d3) + " dB; mismo orden " + R (d0) + " dB");
            auto off = tr; off.values["off"] = 1; ok (diff ({ rv, off }, { rv }) < -80, "Apagar un efecto de la cadena = como si no estuviera");
            auto cut = hear (song, at (1), at (2), { rv, tr }, sr, bpm); double lo = 1, hi = 0; for (int i = at (2.2); i < at (4); i += 480) { const double r = rms (cut.out, 0, i, i + 480); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); } ok (hi > lo * 10, "REVERB y despues TREMOLO: la cola de la reverb tambien late (" + R (db (hi / lo)) + " dB entre valle y pico)");
        }
        }
        // ---- cada efecto: voz hablada, 2 compases ----
        Buf voice; { juce::AudioFormatManager fm; fm.registerBasicFormats(); Buf word; testsignals::makeSpeechWord (word, sr); voice.setSize (1, at (20)); voice.clear(); juce::Random r (5); for (double b = 0.5; b < 15; b += 1.0 + 0.5 * r.nextInt (2)) { const int n = juce::jmin (word.getNumSamples(), voice.getNumSamples() - at (b)); voice.addFrom (0, at (b), word, 0, 0, n); } }
        Buf sus; { Buf v; testsignals::makeVowelWord (v, sr, 20 * beat / sr, 170, 700, 1200, 2400); sus.setSize (1, v.getNumSamples()); sus.copyFrom (0, 0, v, 0, 0, v.getNumSamples()); juce::IIRFilter f[2]; for (auto& q : f) { q.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 3500, 0.7)); q.processSamples (sus.getWritePointer (0), sus.getNumSamples()); } }
        if (shard == 0)
        {   // REVERSE REVERB: BEFORE entra en la palabra, AFTER queda como siempre
            auto song = [&] (double b0) { Buf s (1, at (20)); s.clear(); juce::AudioFormatManager fm; Buf word; testsignals::makeSpeechWord (word, sr); s.addFrom (0, at (b0), word, 0, 0, juce::jmin (word.getNumSamples(), at (2))); return s; };
            auto lay = [] (float md) { auto l = fx::makeCard ("revverb"); l.values["size"] = md; return l; };
            auto first = [] (const Mixed& m, const Buf& dry) { for (int i = 0; i < m.out.getNumSamples(); ++i) if (std::abs (m.out.getSample (0, i) - (i < dry.getNumSamples() ? dry.getSample (0, i) : 0.0f)) > 1e-5f) return i; return -1; };
            const auto s8 = song (8); const auto before = hear (s8, at (8), at (10), { fx::makeCard ("revverb") }, sr, bpm), after = hear (s8, at (8), at (10), { lay (1) }, sr, bpm); const int f0 = first (before, s8), f1 = first (after, s8);
            const double a = rms (before.out, 0, at (6), at (6.5)), b = rms (before.out, 0, at (7), at (7.5)), c = rms (before.out, 0, at (7.5), at (8));
            const bool ok1 = f0 >= at (5.95) && f0 < at (7) && b > a * 1.5 && c > b * 1.5; line ("- REVERSE REVERB BEFORE: crece de " + R (db (a / c)) + " a 0 dB en los 2 tiempos anteriores a la palabra" + (ok1 ? " ✅" : " ❌")); check (ok1, "revverb before");
            const bool ok2 = f1 >= at (10) - 2 && f1 < at (10.1); line (juce::String ("- REVERSE REVERB AFTER: empieza al terminar la parte") + (ok2 ? " ✅" : " ❌")); check (ok2, "revverb after");
            FxLayer old; old.presetKey = "fx:revverb"; old.name = "REV REVERB"; old.values["size"] = 1; const int f2 = first (hear (s8, at (8), at (10), { old }, sr, bpm), s8); const bool ok3 = f2 >= at (10) - 2; line (juce::String ("- Una zona guardada antes sigue sonando despues de la parte") + (ok3 ? " ✅" : " ❌")); check (ok3, "revverb guardado");
            const auto s1 = song (1); const auto near = hear (s1, at (1), at (3), { lay (5) }, sr, bpm); const double n0 = rms (near.out, 0, 0, at (0.1)), n1 = rms (near.out, 0, at (0.8), at (1)); const auto sz = song (0); const auto none = hear (sz, 0, at (2), { lay (5) }, sr, bpm);
            const bool ok4 = n1 > n0 * 4 && first (none, sz) < 0 && fx::swellFit (lay (5), at (1), sr, bpm) == 1 && fx::swellFit (lay (5), 0, sr, bpm) == 2 && fx::swellFit (lay (5), at (8), sr, bpm) == 0 && fx::swellFit (lay (2), 0, sr, bpm) == 0; line (juce::String ("- Cerca del inicio la subida se acorta y entra entera; en el segundo 0 no hay subida y se avisa") + (ok4 ? " ✅" : " ❌")); check (ok4, "revverb inicio");
        }
        line (""); line ("| Efecto (modo) | cambia la voz | nivel vs voz | pico | golpe agudo* | cola | render de 2 compases |"); line ("|---|---|---|---|---|---|---|");
        const double vr = rms (voice, 0, at (4), at (12)), base = clickDb (hear (sus, at (4), at (12), {}, sr, bpm).out, sr); double slow = 0; juce::String bad; int cardNo = 0;
        for (auto& card : fx::cards())
        {
            if (cardNo++ % shards != shard) continue;
            const auto sp = fx::spec (fx::makeCard (card.id));
            for (int md = 0; md < juce::jmax (1, sp.modes.size()); ++md)
            {
                auto l = fx::makeCard (card.id); l.values["size"] = (float) md;
                const auto t0 = std::chrono::steady_clock::now(); auto m = hear (voice, at (4), at (12), { l }, sr, bpm); const double msT = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); slow = juce::jmax (slow, msT);
                if (wavDir != juce::File()) { auto f = wavDir.getChildFile (juce::String (card.id) + "_" + juce::String (md) + ".wav"); f.deleteFile(); juce::WavAudioFormat wf; if (auto* os = f.createOutputStream().release()) if (std::unique_ptr<juce::AudioFormatWriter> wr { wf.createWriterFor (os, sr, 2, 16, {}, 0) }) wr->writeFromAudioSampleBuffer (m.out, 0, m.out.getNumSamples()); }
                double d = 0, e = 1e-9; bool nan = false; for (int c = 0; c < 2; ++c) for (int i = 0; i < m.out.getNumSamples(); ++i) { const float v = m.out.getSample (c, i), o = i < voice.getNumSamples() ? voice.getSample (0, i) : 0; if (! std::isfinite (v)) nan = true; d += (v - o) * (v - o); e += o * o; }
                const double lv = db (juce::jmax (rms (m.out, 0, at (4), at (12)), rms (m.out, 1, at (4), at (12))) / vr), pk = db (m.out.getMagnitude (0, m.out.getNumSamples())), diffDb = db (std::sqrt (d / e));
                int where = 0; const double ck = clickDb (hear (sus, at (4), at (12), { l }, sr, bpm).out, sr, &where); const double tail = (m.out.getNumSamples() - voice.getNumSamples()) / sr;
                // efectos que crean agudos a proposito no cuentan como click
                const bool bright = juce::StringArray { "distort", "glitch", "eq", "phone", "angel", "riser", "seq", "halo", "highvox", "demon", "lift", "shift", "chop" }.contains (card.id);
                const bool good = ! nan && (diffDb > -26 || (juce::String (card.id) == "gate" && md == 1)) && pk < 0.5 && lv > -24 && lv < 7 && (bright || ck < -39); if (! good) bad << " " << card.id << "/" << md;
                line ("| " + juce::String (card.name) + (sp.modes.size() > 0 ? " (" + sp.modes[md] + ")" : "") + " | " + R (diffDb) + " dB | " + R (lv) + " dB | " + R (pk) + " dBFS | " + R (ck) + " dB" + (ck > -48 ? " @" + R (where / beat - 4, 3) : juce::String()) + " | " + (tail > 0 ? "+" + R (tail) + " s" : juce::String ("-")) + " | " + R (msT, 0) + " ms " + (good ? "✅" : "❌") + " |");
            }
        }
        line (""); line ("*golpe agudo = lo mas fuerte que aparece por encima de 9 kHz en 1 ms con una vocal sostenida sin agudos (sin efecto: " + R (base) + " dB). Un click seco queda por encima de -40 dB.");
        check (bad.isEmpty(), "efectos fuera de rango:" + bad);
        line ("- Render mas lento: " + R (slow, 0) + " ms para 2 compases");
    }
}
