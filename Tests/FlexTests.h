#pragma once
// Sistema de flexibilidad: ramas en paralelo, seleccion multiple, historial, macros, azar, variaciones. Todo medido sobre audio.
#include "EngineTests.h"
#include "../Source/FlexPanel.h"
#include "../Source/History.h"
#include "../Source/KeyMap.h"
#include "../Source/PluginProcessor.h"
#include "../Source/Randomizer.h"

namespace flextests
{
    using namespace enginetests;

    inline double diffDb (const Buf& a, const Buf& b) { double e = 0, r = 0; const int n = juce::jmax (a.getNumSamples(), b.getNumSamples()); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { const double x = i < a.getNumSamples() ? a.getSample (c, i) : 0, y = i < b.getNumSamples() ? b.getSample (c, i) : 0; e += (x - y) * (x - y); r += x * x; } return 10 * std::log10 ((e + 1e-18) / (r + 1e-18)); }
    inline FxLayer lane (FxLayer l, int n, float g = 1.0f) { l.values["lane"] = (float) n; if (g != 1.0f) l.values["lanegain"] = g; return l; }
    inline void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    template <typename F> bool waitFor (F f, int ms = 8000) { for (int t = 0; t < ms; t += 10) { if (f()) return true; pump (10); } return f(); }

    template <typename Line, typename Check>
    void run (Line line, Check check, const Buf& voice)
    {
        const double sr = 48000, bpm = 140, beat = 60 / bpm * sr;
        auto R = [] (double v, int d = 1) { return d == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, d); };
        auto ok = [&] (bool b, const juce::String& s) { line ("- " + s + (b ? " ✅" : " ❌")); check (b, s); };
        Buf song (1, juce::jmin (voice.getNumSamples(), (int) (6 * sr))); song.copyFrom (0, 0, voice, 0, 0, song.getNumSamples());
        Buf tone (1, (int) (5 * sr)); for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.25f * (float) std::sin (2 * juce::MathConstants<double>::pi * 220 * i / sr) * juce::jmin (1.0f, (float) i / 2400.0f, (float) (tone.getNumSamples() - 1 - i) / 2400.0f));
        const int a = (int) (1.03 * sr), b = a + (int) (4 * beat);
        auto H = [&] (const std::vector<FxLayer>& l, const Buf& s) { return hear (s, a, b, l, sr, bpm).out; };
        const auto rev = with ("reverb"), del = with ("delay"), pit = with ("pitch", { { "semi", 31.0f / 48.0f } }), st = with ("stutter"), dis = with ("distort");

        line (""); line ("## Flexibilidad: cadenas en paralelo y dry/wet");
        {
            auto off = [] (FxLayer l) { l.values["off"] = 1; return l; };
            const auto clean = H ({ off (rev) }, song);
            ok (diffDb (clean, H ({ lane (off (pit), 1), lane (off (st), 2), lane (off (dis), 3) }, song)) < -100, "Abrir 3 ramas sin efectos activos no cambia la voz");
            ok (diffDb (H ({ pit }, song), H ({ lane (pit, 1), lane (pit, 2) }, song)) < -90, "Dos ramas iguales suenan igual que una (no sube el volumen)");
            // pitch | voz limpia = promedio exacto de los dos
            const auto p = H ({ pit }, song), mix = H ({ lane (pit, 1), lane (off (rev), 2) }, song); Buf m (2, p.getNumSamples());
            for (int c = 0; c < 2; ++c) for (int i = 0; i < m.getNumSamples(); ++i) m.setSample (c, i, 0.5f * (p.getSample (c, i) + clean.getSample (c, juce::jmin (i, clean.getNumSamples() - 1))));
            ok (diffDb (m, mix) < -60, "PITCH en una rama y voz limpia en otra: suma exacta (" + R (diffDb (m, mix), 0) + " dB de diferencia)");
            const auto ser = H ({ rev, pit }, song), par = H ({ lane (rev, 1), lane (pit, 2) }, song);
            ok (diffDb (ser, par) > -20, "En paralelo suena distinto que en serie (" + R (diffDb (ser, par)) + " dB)");
            ok (diffDb (H ({ lane (rev, 1), lane (pit, 2), del }, song), H ({ lane (rev, 1), lane (pit, 2) }, song)) > -30, "Un efecto en serie despues del bloque procesa las dos ramas");
            ok (diffDb (H ({ lane (rev, 1), lane (pit, 2) }, song), H ({ lane (pit, 2), lane (rev, 1) }, song)) < -100, "El orden entre ramas distintas no cambia nada");
            const auto lo = H ({ lane (pit, 1, 0.0f), lane (off (rev), 2, 1.0f) }, song);
            ok (std::abs (db (rms (lo, 0, a + 4000, b - 4000)) - db (rms (clean, 0, a + 4000, b - 4000)) + 6.02) < 0.1, "El nivel de cada rama manda de verdad (rama a 0 = -6 dB con 2 ramas)");
            double worst = -200; juce::String who;
            for (auto& set : std::vector<std::vector<FxLayer>> { { lane (pit, 1), lane (rev, 2) }, { lane (pit, 1, 2.0f), lane (rev, 2, 0.2f) }, { lane (off (rev), 1, 2.0f), lane (del, 2, 2.0f) }, { lane (rev, 1), lane (with ("tremolo"), 2), del }, { rev, del }, { rev, pit }, { del, dis }, { rev, with ("trail") }, { rev, st }, { del, with ("hall") }, { with ("reverse"), dis }, { rev, with ("tremolo") } })
            { const double c = clickDb (H (set, tone), sr); if (c > worst) { worst = c; who = set[0].presetKey + " " + set[1].presetKey; } }
            ok (worst < -60, "Sin clicks en los bordes de los bloques ni entre efectos en serie (peor: " + R (worst, 0) + " dB, " + who + ")");
            auto wet = [] (FxLayer l, float w) { meta::setWet (l, w); return l; };
            ok (diffDb (clean, H ({ wet (dis, 0) }, song)) < -100, "DRY/WET en 0% = voz intacta");
            const auto d1 = H ({ dis }, song), d5 = H ({ wet (dis, 0.5f) }, song); Buf h (2, d1.getNumSamples());
            for (int c = 0; c < 2; ++c) for (int i = 0; i < h.getNumSamples(); ++i) h.setSample (c, i, 0.5f * (d1.getSample (c, i) + clean.getSample (c, juce::jmin (i, clean.getNumSamples() - 1))));
            ok (diffDb (h, d5) < -60, "DRY/WET en 50% = mitad y mitad exactas");
        }

        line (""); line ("## Flexibilidad: azar con semilla y variaciones");
        {
            const double beats = 4;
            std::vector<FxLayer> ch { rev, pit, st }; meta::ensureUids (ch);
            auto eq = [] (const std::vector<FxLayer>& x, const std::vector<FxLayer>& y) { if (x.size() != y.size()) return false; for (size_t i = 0; i < x.size(); ++i) if (! history::sameLayer (x[i], y[i])) return false; return true; };
            auto go = [&] (juce::uint32 s, float amt) { auto c = ch; rnd::chain (c, s, amt, beats); return c; };
            ok (eq (go (1234, 0.7f), go (1234, 0.7f)) && diffDb (H (go (1234, 0.7f), song), H (go (1234, 0.7f), song)) < -150, "La misma semilla da exactamente el mismo audio");
            ok (! eq (go (1234, 0.7f), go (1235, 0.7f)), "Otra semilla da otra cosa"); ok (eq (ch, go (9, 0)), "Intensidad 0% no cambia nada");
            auto dist = [&] (float amt) { double d = 0; int n = 0; for (juce::uint32 s = 1; s <= 60; ++s) { auto c = go (s, amt); for (size_t i = 0; i < c.size(); ++i) for (auto& k : fx::spec (ch[i]).knobs) { d += std::abs (meta::get (c[i], k.id.toRawUTF8(), k.def) - meta::get (ch[i], k.id.toRawUTF8(), k.def)); ++n; } } return d / n; };
            const double d1 = dist (0.1f), d5 = dist (0.5f), d9 = dist (1.0f);
            ok (d1 < d5 && d5 < d9 && d1 > 0, "Mas intensidad = mas cambio (10%: " + R (d1, 3) + ", 50%: " + R (d5, 3) + ", 100%: " + R (d9, 3) + ")");
            auto lk = ch; meta::setLocked (lk[1], "semi", true); meta::setLocked (lk[1], "size", true); meta::setLocked (lk[0], "curve", true); auto un = ch; meta::setLocked (un[1], "size", true);
            bool kept = true, others = true; for (juce::uint32 s = 1; s < 100; ++s) { auto c = lk, u = un; rnd::chain (c, s, 1, beats); rnd::chain (u, s, 1, beats); kept &= c[1].values["semi"] == lk[1].values["semi"] && c[0].curve == lk[0].curve; others &= c[1].values["form"] == u[1].values["form"]; }
            ok (kept, "Lo que tiene candado no se mueve nunca (99 semillas)"); ok (others, "Poner un candado no altera lo que les toca a las demas perillas");
            // ningun resultado al azar sale mudo, roto ni disparado de volumen: todos los efectos
            int n = 0, silent = 0, loud = 0, bad = 0, still = 0; juce::String names; const double ref = db (rms (song, 0, a, b));
            for (auto& card : fx::cards()) for (juce::uint32 s = 1; s <= 3; ++s)
            {
                FxLayer l = fx::makeCard (card.id); const auto base = H ({ l }, song); rnd::layer (l, s * 77, 1.0f, beats); const auto o = H ({ l }, song); ++n;
                double lv = -200; for (int c = 0; c < 2; ++c) lv = juce::jmax (lv, db (rms (o, c, a, b + (int) (2 * beat))));
                bool fin = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < o.getNumSamples(); ++i) fin &= std::isfinite (o.getSample (c, i));
                const bool q = lv < ref - 24, L = lv > ref + 9, S = diffDb (base, o) < -50; silent += q; loud += L; bad += ! fin; still += S; if (q || L || S || ! fin) names << " " << card.id << "(" << R (lv - ref, 0) << ")";
            }
            ok (silent == 0 && loud == 0 && bad == 0 && still == 0, juce::String (n) + " resultados al azar (todos los efectos, 100%): ninguno mudo, disparado, roto o sin cambio" + names);
            const auto before = ch; const auto vs = rnd::variations (ch, 6, 42, 0.6f, beats); bool distinct = vs.size() == 6;
            for (size_t i = 0; i < vs.size(); ++i) for (size_t j = 0; j < i; ++j) distinct &= ! eq (vs[i].layers, vs[j].layers);
            auto again = ch; rnd::chain (again, vs[3].seed, vs[3].amount, beats);
            ok (distinct && eq (ch, before) && eq (again, vs[3].layers), "6 variaciones distintas; el original queda igual, y cada una se repite con su semilla");
            const auto one = rnd::variations (ch, 4, 5, 0.8f, beats, {}, 1); bool only = true; for (auto& v : one) only &= history::sameLayer (v.layers[0], ch[0]) && history::sameLayer (v.layers[2], ch[2]) && ! history::sameLayer (v.layers[1], ch[1]);
            ok (only, "Variar un solo efecto deja los demas intactos");
            rnd::What cw; cw.knobs = cw.modes = cw.grid = false; const auto cv = rnd::variations (ch, 4, 5, 0.8f, beats, cw); bool curves = true; for (auto& v : cv) for (size_t i = 0; i < ch.size(); ++i) curves &= v.layers[i].values == ch[i].values && ! (v.layers[i].curve == ch[i].curve);
            ok (curves, "Variar solo las curvas no mueve ninguna perilla");
        }

        line (""); line ("## Flexibilidad: seleccion multiple");
        {
            Selection s; s.add (1000, 2000); s.add (5000, 7001); s.add (9000, 9500);
            ok (s.ranges().size() == 3 && s.contains (1500) && ! s.contains (3000), "Tramos sueltos a la vez, sin ajustarlos a nada");
            s.invert (0, 10000); ok (Selection::toString (s.ranges()) == "0-1000;2000-5000;7001-9000;9500-10000", "Invertir"); s.invert (0, 10000);
            ok (Selection::toString (s.ranges()) == "1000-2000;5000-7001;9000-9500", "Invertir dos veces vuelve al inicio, muestra por muestra");
            const auto mv = s.move (-3000, 0, 20000); ok (mv == -1000 && Selection::toString (s.ranges()) == "0-1000;4000-6001;8000-8500", "Mover todo junto conserva largos y huecos, aunque choque con el borde");
            s.toggle (4000, 6001); ok (s.ranges().size() == 2, "Quitar uno solo con otro clic"); s.toggle (1000, 2000); ok (s.ranges().size() == 3, "Dos tramos seguidos siguen siendo dos (cada uno puede llevar sus efectos)");
            s.resize (0, 0, 1500); ok (Selection::toString (s.ranges()) == "0-2000;8000-8500", "Estirar uno sobre otro los une"); ok (Selection::fromString (Selection::toString (s.ranges())) == s.ranges(), "Guardar y abrir");
        }

        line (""); line ("## Flexibilidad: zonas, historial, macros y escucha previa (plugin completo)");
        LastBarFXProcessor p; p.setRateAndBufferSizeDetails (sr, 512); p.prepareToPlay (sr, 512); p.manualBpm = bpm; p.bpmManual.store (true); pump (50);
        auto& tl = p.timeline; tl.tempoFn = [bpm] { return Tempo { bpm, 0 }; };
        { Buf v (voice); tl.capture (0, v.getReadPointer (0), v.getReadPointer (juce::jmin (1, v.getNumChannels() - 1)), v.getNumSamples()); }
        const Buf original = [&] { Buf o; tl.renderMixdown (0, tl.getMaxPos(), o); return o; }();
        auto allReady = [&] { return waitFor ([&] { for (auto& r : tl.getRegions()) if (! tl.isRendered (r.id)) return false; return true; }); };
        auto mixNow = [&] { allReady(); Buf o; tl.renderMixdown (0, tl.getMaxPos(), o); return o; };
        {
            tl.selection.add (20001, 50003); tl.selection.add (90007, 130011);
            tl.pushUndo(); auto ids = tl.applyToRanges (tl.selection.ranges(), { rev }); allReady();
            ok (ids.size() == 2 && tl.getRegions()[0].start == 20001 && tl.getRegions()[1].end == 130011, "Un efecto sobre 2 tramos sueltos, en su posicion exacta");
            tl.pushUndo(); tl.editLayers (ids[1], [&] (auto& l) { l = { pit, del }; });
            ok (tl.findRegion (ids[0])->layers.size() == 1 && tl.findRegion (ids[1])->layers.size() == 2, "Cada tramo con su propia cadena");
            tl.saveMarker ("Hook"); tl.selection.clear(); ok (tl.recallMarker (0) && tl.selection.ranges().size() == 2, "Guardar y recuperar una seleccion con nombre");
            const auto m0 = mixNow(); tl.pushUndo(); tl.moveZones (ids, 12345); ok (tl.findRegion (ids[0])->start == 32346 && tl.findRegion (ids[1])->start - tl.findRegion (ids[0])->start == 70006, "Mover varias zonas juntas, al valor exacto"); tl.undo(); ok (diffDb (m0, mixNow()) < -150, "Deshacer devuelve exactamente el mismo audio");
            const auto clip = tl.copyZones (tl.selection.ranges()); tl.pushUndo(); auto pasted = tl.pasteZones (clip, 200000); ok (pasted.size() == 2 && tl.findRegion (pasted[1])->start == 200000 + 70006 && tl.findRegion (pasted[1])->layers.size() == 2, "Copiar y pegar conserva cadenas y distancias");
            bool eqSrc = true; { auto* r = tl.findRegion (pasted[0]); for (int i = 0; i < r->source.getNumSamples(); ++i) eqSrc &= std::abs (r->source.getSample (0, i) - tl.getSampleAt (r->start + i)) < 1e-6f; } ok (eqSrc, "Lo pegado procesa la voz que hay en el sitio nuevo");
            tl.undo(); ok (tl.getRegions().size() == 2, "Un solo deshacer quita todo lo pegado");
            // cortar no cambia el sonido de la curva
            auto cz = with ("tremolo"); cz.curve = Curve::make (Curve::buildUp, 4); tl.pushUndo(); const int id = tl.addRegion (300000, 380000, cz); tl.pushUndo(); tl.splitRegion (id, 333333);
            double worst = 0; for (auto& r : tl.getRegions()) if (r.start >= 300000) for (int i = 0; i <= 200; ++i) { const double x = i / 200.0; const double g = (r.start + x * (r.end - r.start) - 300000.0) / 80000.0; if (std::abs (x - 1) > 1e-9) worst = juce::jmax (worst, (double) std::abs (r.layers[0].curve.eval ((float) x) - cz.curve.eval ((float) g))); }
            ok (tl.getRegions().size() == 4 && worst < 0.03, "Cortar una zona reparte su curva entre las dos mitades (error maximo " + R (worst * 100, 1) + "%)"); tl.undo(); tl.undo();
        }
        {
            const int id = tl.getRegions()[1].id; allReady();
            tl.pushUndo(); tl.editLayers (id, [] (auto& l) { l[0].values["semi"] = 36.0f / 48.0f; });                           // paso A
            tl.pushUndo(); tl.editLayers (id, [] (auto& l) { l[1].values["a"] = 0.9f; });                                       // paso B
            tl.pushUndo();                                                                                                      // clic sin cambio
            tl.pushUndo(); tl.editLayers (id, [] (auto& l) { meta::setBypass (l[1], true); });                                  // paso C
            auto h = tl.historySteps(); juce::String names; for (auto& s : h) names << " | " << s.text;
            ok (h.size() == 5 && h[2].text.contains ("PITCH") && h[2].text.contains ("+12") && h[4].text.contains ("bypassed"), "El historial dice lo que paso de verdad, sin pasos vacios:" + names);
            const auto now = mixNow(); tl.historyGoTo (2); const int left = (int) tl.historySteps().size(); tl.historyGoTo (5); ok (left == 5 && diffDb (now, mixNow()) < -150, "Saltar a cualquier paso y volver da el mismo audio");
            ok (tl.historyRemoveStep (2) && std::abs (tl.findRegion (id)->layers[0].values.at ("semi") - 31.0f / 48.0f) < 1e-6f && tl.findRegion (id)->layers[1].values.at ("a") == 0.9f && meta::bypassed (tl.findRegion (id)->layers[1]), "Quitar un cambio viejo conserva los de despues");
            ok (tl.undo() && std::abs (tl.findRegion (id)->layers[0].values.at ("semi") - 36.0f / 48.0f) < 1e-6f, "Y eso tambien se puede deshacer");
            while (tl.undo()) {} ok (tl.getRegions().empty() && diffDb (original, mixNow()) < -150, "Deshacer todo = la voz original, bit por bit"); while (tl.redo()) {} ok (tl.getRegions().size() == 2, "Rehacer todo");
        }
        {
            const int id = tl.getRegions()[1].id; auto* r = tl.findRegion (id); const int u0 = meta::uid (r->layers[0]), u1 = meta::uid (r->layers[1]);
            tl.pushUndo(); tl.editLayers (id, [] (auto& l) { meta::setBypass (l[1], false); });
            MacroKnob m; m.name = "MADNESS"; macros::assign (m, u0, "semi", 0.5f, 1.0f); macros::assign (m, u1, "a", 0.8f, 0.2f); macros::assign (m, u1, "wet", 0, 1); m.targets[0].shape = Curve::make (Curve::fadeIn, 4);
            tl.pushUndo(); tl.setMacros (id, { m }); tl.setMacroValue (id, 0, 0.0f); const auto lo = mixNow(); tl.pushUndo(); tl.setMacroValue (id, 0, 1.0f); const auto hi = mixNow();
            r = tl.findRegion (id); ok (std::abs (r->layers[0].values.at ("semi") - 1) < 1e-5f && std::abs (r->layers[1].values.at ("a") - 0.2f) < 1e-5f, "Un macro mueve 3 parametros de 2 efectos, uno de ellos al reves"); ok (diffDb (lo, hi) > -30, "Y cambia el audio (" + R (diffDb (lo, hi)) + " dB)");
            tl.setMacroValue (id, 0, 0.5f); ok (std::abs (tl.findRegion (id)->layers[0].values.at ("semi") - (0.5f + 0.5f * m.targets[0].shape.eval (0.5f))) < 1e-5f, "La curva del macro se respeta");
            tl.undo(); ok (diffDb (lo, mixNow()) < -150, "Deshacer un macro devuelve todo"); tl.pushUndo(); tl.moveLayer (id, 0, 1); tl.setMacroValue (id, 0, 1.0f); r = tl.findRegion (id);
            ok (r->layers[1].values.at ("semi") > 0.99f, "Al reordenar la cadena, el macro sigue a su efecto"); tl.editLayers (id, [] (auto& l) { l.pop_back(); }); ok (tl.findRegion (id)->macros[0].targets.size() == 2, "Al quitar un efecto, el macro suelta sus parametros"); tl.undo();
        }
        {
            const int id = tl.getRegions()[0].id; allReady(); const auto s0 = tl.findRegion (id)->start; const int n = 512;
            // lo que oye FL, bloque a bloque, sobre un tono puro para cazar clicks
            Buf playTone (1, 400000); for (int i = 0; i < playTone.getNumSamples(); ++i) playTone.setSample (0, i, 0.25f * (float) std::sin (2 * juce::MathConstants<double>::pi * 220 * i / sr));
            tl.capture (0, playTone.getReadPointer (0), nullptr, playTone.getNumSamples()); tl.pushUndo(); for (auto& rr : std::vector<TimelineRegion> (tl.getRegions())) tl.setRegionBounds (rr.id, rr.start, rr.end); allReady();
            auto play = [&] (const std::function<void (int)>& at) { Buf o (2, 60 * n); o.clear(); for (int k = 0; k < 60; ++k) { at (k); const auto pos = s0 + 4000 + k * n; float l[512], q[512], wl[512] {}, wr[512] {}; for (int i = 0; i < n; ++i) l[i] = q[i] = playTone.getSample (0, (int) pos + i); tl.play (pos, l, q, wl, wr, n, true); for (int i = 0; i < n; ++i) { o.setSample (0, k * n + i, l[i] + wl[i]); o.setSample (1, k * n + i, q[i] + wr[i]); } } return o; };
            const auto steps = tl.historySteps().size(); const auto plain = play ([] (int) {}), ab = play ([&] (int k) { tl.listenDry.store (k >= 20 && k < 40); }); double e = 0; for (int i = 25 * n; i < 38 * n; ++i) e = juce::jmax (e, (double) std::abs (ab.getSample (0, i) - playTone.getSample (0, (int) s0 + 4000 + i)));
            ok (e < 1e-6 && diffDb (plain, ab) > -60, "A/B: en DRY se oye la voz limpia exacta mientras FL sigue sonando"); ok (clickDb (ab, sr) < -60, "El cambio de A a B no hace click (" + R (clickDb (ab, sr), 0) + " dB)");
            tl.setPreview (id, { with ("tremolo") }); ok (waitFor ([&] { return tl.previewReady(); }) && diffDb (plain, play ([] (int) {})) > -40, "Escuchar una variacion sin aplicarla, con FL sonando"); Buf mm; tl.renderMixdown (0, tl.getMaxPos(), mm); tl.clearPreview(); Buf m2; tl.renderMixdown (0, tl.getMaxPos(), m2); ok (diffDb (mm, m2) < -150, "Lo que solo se esta escuchando nunca se exporta");
            play ([] (int) {}); ok (diffDb (plain, play ([] (int) {})) < -60, "Al cerrar la escucha vuelve lo aplicado"); ok (tl.historySteps().size() == steps && tl.findRegion (id)->layers[0].presetKey == "fx:reverb", "Escuchar no toca ni la zona ni el historial");
            // PLAY dentro del plugin: cambia el efecto sin parar ni saltar
            tl.playRange (s0, s0 + 96000, true); Buf o (2, 200 * n); o.clear(); for (int k = 0; k < 200; ++k) { if (k == 60) { tl.setPreview (id, { with ("pan") }); waitFor ([&] { return tl.previewReady(); }); } if (k == 100) tl.listenDry.store (true); if (k == 130) tl.listenDry.store (false); if (k == 150) tl.clearPreview(); tl.renderAudition (o.getWritePointer (0, k * n), o.getWritePointer (1, k * n), n); } tl.stopAudition();
            Buf inner (2, 180 * n); for (int c = 0; c < 2; ++c) inner.copyFrom (c, 0, o, c, 3 * n, 180 * n); for (int c = 0; c < 2; ++c) { inner.applyGainRamp (c, 0, 2400, 0, 1); inner.applyGainRamp (c, 180 * n - 2400, 2400, 1, 0); } ok (clickDb (inner, sr) < -55, "PLAY del plugin: cambiar de variacion y de A/B en marcha, sin click (" + R (clickDb (inner, sr), 0) + " dB)");
        }
        {
            tl.favouriteChains.push_back ({ "Mi favorita", 4321, 0.6f, tl.getRegions()[1].layers, tl.getRegions()[1].macros });
            tl.pushUndo(); tl.editLayers (tl.getRegions()[1].id, [] (auto& l) { meta::setLane (l, 0, 1); meta::setLane (l, 1, 2); meta::setLaneGain (l, 1, 1.4f); meta::setLocked (l[0], "semi", true); meta::setWet (l[0], 0.7f); });
            const auto want = mixNow(); juce::MemoryBlock mb; p.getStateInformation (mb); LastBarFXProcessor q; q.setRateAndBufferSizeDetails (sr, 512); q.prepareToPlay (sr, 512); pump (50); q.setStateInformation (mb.getData(), (int) mb.getSize()); pump (100);
            auto& t2 = q.timeline; bool same = t2.getRegions().size() == tl.getRegions().size(); for (size_t i = 0; same && i < tl.getRegions().size(); ++i) same = history::same (t2.getRegions()[i], tl.getRegions()[i]);
            ok (same, "Guardar y abrir el proyecto: ramas, dry/wet, candados y macros iguales"); ok (t2.markers.size() == 1 && t2.markers[0].name == "Hook" && t2.markers[0].ranges == tl.markers[0].ranges, "Selecciones guardadas iguales");
            ok (t2.favouriteChains.size() == 1 && t2.favouriteChains[0].seed == 4321 && history::sameLayer (t2.favouriteChains[0].layers[0], tl.favouriteChains[0].layers[0]), "Variaciones favoritas iguales");
        }
        {
            // memoria: 150 pasos sobre una zona larga comparten el audio
            const int id = tl.addRegion (0, 380000, rev); for (int i = 0; i < 150; ++i) { tl.pushUndo(); tl.editLayers (id, [i] (auto& l) { l[0].values["a"] = 0.2f + 0.004f * (float) i; }); }
            const auto t0 = juce::Time::getMillisecondCounterHiRes(); const auto s1 = history::take (tl.getRegions(), nullptr), s2 = history::take (tl.getRegions(), &s1); const auto t1 = juce::Time::getMillisecondCounterHiRes();
            ok (s1.regions.back().audio == s2.regions.back().audio && t1 - t0 < 50, "El historial no repite el audio en cada paso (guardar un paso: " + R ((t1 - t0) / 2, 2) + " ms)");
        }

        line (""); line ("## Flexibilidad: valores exactos y atajos");
        {
            auto K = [] (const FxLayer& l, const char* id) { for (auto& k : fx::spec (l).knobs) if (k.id == id) return k; return fx::KnobSpec(); }; float v = 0;
            ok (fx::parseKnob (K (pit, "semi"), "-7 st", v) && std::abs (K (pit, "semi").value (v) + 7) < 1e-4, "\"-7 st\""); ok (fx::parseKnob (K (with ("funky"), "freq"), "1.2k", v) && std::abs (K (with ("funky"), "freq").value (v) - 1200) < 0.1, "\"1.2k\" = 1200 Hz");
            ok (fx::parseKnob (K (st, "rate"), "1/16", v) && K (st, "rate").text (v) == "1/16", "\"1/16\""); ok (fx::parseKnob (K (pit, "out"), "-3,5 dB", v) && std::abs (K (pit, "out").value (v) + 3.5) < 1e-4, "\"-3,5 dB\" (coma)"); ok (! fx::parseKnob (K (pit, "semi"), "hola", v), "Texto sin sentido no cambia nada");
            int n = 0, badRound = 0; for (auto& c : fx::cards()) for (auto& k : fx::spec (fx::makeCard (c.id)).knobs) for (float x : { 0.0f, 0.31f, 0.77f, 1.0f }) { ++n; float y = -1; if (! fx::parseKnob (k, k.text (x), y) || k.text (y) != k.text (x)) { ++badRound; line ("  " + juce::String (c.id) + "." + k.id + " " + k.text (x) + " -> " + k.text (y)); } } ok (badRound == 0, "Todo lo que muestra una perilla se puede escribir de vuelta (" + juce::String (n) + " valores)");
            KeyMap km; const auto lost = km.set ("dry", juce::KeyPress::createFromDescription ("G")); KeyMap k2; k2.fromString (km.toString()); ok (lost == "grid" && k2.find (juce::KeyPress::createFromDescription ("G")) == "dry" && ! k2.get ("grid").isValid() && k2.find (juce::KeyPress::createFromDescription ("P")) == "play", "Cambiar un atajo, avisar del choque, guardar y abrir");
        }

        line (""); line ("## Flexibilidad: el panel (cada boton, contra el motor)");
        {
            LastBarFXProcessor q; q.setRateAndBufferSizeDetails (sr, 512); q.prepareToPlay (sr, 512); q.manualBpm = bpm; q.bpmManual.store (true); pump (50); auto& t = q.timeline; t.capture (0, voice.getReadPointer (0), nullptr, voice.getNumSamples());
            auto ready = [&] { return waitFor ([&] { for (auto& r : t.getRegions()) if (! t.isRendered (r.id)) return false; return true; }); }; auto heard = [&] { ready(); Buf o; t.renderMixdown (0, t.getMaxPos(), o); return o; };
            insane::FlexPanel f (q); const int id = t.addRegion (40000, 120000, rev); t.addLayer (id, pit); t.selection.set (40000, 120000); f.setZone (id); f.setFx ("pitch"); const auto before = heard();
            f.dragTo ("amount", 0.8f); f.press ("generate"); ok (f.getVariations().size() == 6 && diffDb (before, heard()) < -150, "GENERATE crea 6 y no toca la zona");
            f.press ("star2"); f.press ("var2"); ok (waitFor ([&] { return t.previewReady(); }), "Tocar una la pone a sonar"); ok (t.historySteps().empty() && diffDb (before, heard()) < -150, "Todavia no aplica nada");
            f.press ("use"); const auto used = heard(); ok (diffDb (before, used) > -40 && history::sameLayer (t.findRegion (id)->layers[1], f.getVariations()[2].layers[1]) && ! t.previewReady(), "USE THIS ONE la aplica"); t.undo(); ok (diffDb (before, heard()) < -150, "Deshacer la quita"); t.redo();
            f.press ("saved"); ok (f.press ("var0") && f.press ("back") && t.previewRegion() == 0 && t.favouriteChains.size() == 1, "La guardada con estrella se puede volver a escuchar"); f.press ("saved"); t.undo();
            f.press ("scope1"); f.type ("seed", "4242"); const auto v1 = f.getVariations()[0].layers; f.press ("generate"); f.type ("seed", "4242"); ok (history::sameLayer (v1[1], f.getVariations()[0].layers[1]) && history::sameLayer (v1[0], rev) == false ? history::sameLayer (v1[0], t.findRegion (id)->layers[0]) : false, "Escribir la misma semilla repite el resultado; EFFECT solo cambia el efecto encendido");
            f.press ("ab"); ok (t.listenDry.load(), "DRY / FX"); f.press ("close"); ok (! t.listenDry.load(), "Cerrar el panel siempre vuelve a FX");
            f.open (insane::FlexPanel::macroTab); f.press ("macroAdd"); f.type ("assign", juce::String (meta::uid (t.findRegion (id)->layers[1])) + "|semi"); f.type ("hi0", "+12 st"); f.type ("lo0", "-5 st"); f.type ("macro0", "100"); ok (std::abs (t.findRegion (id)->layers[1].values.at ("semi") * 48 - 24 - 12) < 0.01, "Macro: asignar, escribir el rango exacto y moverlo"); f.dragTo ("macro0", 0); ok (std::abs (t.findRegion (id)->layers[1].values.at ("semi") * 48 - 24 + 5) < 0.01, "Macro arrastrado a 0 = -5 st"); f.press ("shape0"); ok (! t.findRegion (id)->macros[0].targets[0].shape.empty(), "Cambiar su curva");
            f.open (insane::FlexPanel::historyTab); const int n = (int) t.historySteps().size(); f.scrollTo (99); ok (f.press ("step0") && t.getRegions().size() == 1 && t.findRegion (id)->macros.empty() && (f.scrollTo (0), true) && f.press ("step" + juce::String (n)) && ! t.findRegion (id)->macros.empty(), "Historial: ir al principio y volver al final"); const float semi = t.findRegion (id)->layers[1].values.at ("semi"); ok (n >= 4, "El historial tiene cada paso (" + juce::String (n) + ")"); juce::ignoreUnused (semi);
            f.open (insane::FlexPanel::selectionTab); f.type ("marker", "Coro"); f.press ("copy"); int at = 200000; f.pasteAt = [&] { return at; }; ok (f.press ("paste") && t.getRegions().size() == 2 && t.getRegions()[1].start == 200000 && t.getRegions()[1].macros.size() == 1, "Copiar y pegar en el cursor, con macros"); f.press ("invert"); ok (t.selection.ranges().size() == 2, "Invertir"); f.press ("mark0"); ok (t.selection.ranges().size() == 1 && t.selection.start() == 40000, "Recuperar el marcador"); f.press ("dup"); ok (t.getRegions().size() == 3 && t.getRegions()[2].start == 120000, "Duplicar justo despues"); f.press ("delete"); ok (t.getRegions().size() == 2, "Borrar los efectos elegidos");
        }
    }

    inline void shots (const Buf& voice, const juce::File& out)
    {
        const double sr = 48000; LastBarFXProcessor q; q.setRateAndBufferSizeDetails (sr, 512); q.prepareToPlay (sr, 512); q.manualBpm = 140; q.bpmManual.store (true); pump (50); auto& t = q.timeline; t.capture (0, voice.getReadPointer (0), nullptr, voice.getNumSamples());
        insane::FlexPanel f (q); f.setSize (1640, 512); auto r = with ("reverb"), d = with ("delay"), p = with ("pitch"); r.curve = Curve::make (Curve::buildUp, 4); d.curve = Curve::make (Curve::wave, 4);
        t.pushUndo(); const int id = t.addRegion (40000, 120000, r); t.pushUndo(); t.addLayer (id, d); t.pushUndo(); t.addLayer (id, p); t.selection.set (40000, 120000); t.selection.add (150000, 171000); f.setZone (id); f.setFx ("pitch");
        auto shot = [&] (const char* n) { juce::Image img (juce::Image::ARGB, 1640, 512, true); { juce::Graphics g (img); g.fillAll (juce::Colour (0xff0a080f)); } auto s = f.createComponentSnapshot (f.getLocalBounds()); { juce::Graphics g (img); g.drawImageAt (s, 0, 0); } juce::FileOutputStream os (out.getSiblingFile (out.getFileName() + n + ".png")); os.setPosition (0); os.truncate(); juce::PNGImageFormat().writeImageToStream (img, os); };
        f.type ("seed", "482913"); f.press ("star1"); f.press ("var1"); waitFor ([&] { return t.previewReady(); }); shot ("1"); f.press ("use");
        f.open (insane::FlexPanel::macroTab); for (const char* n : { "MADNESS", "SPACE", "TENSION" }) { f.press ("macroAdd"); f.type ("macroName", n); } f.press ("macro0"); { auto L = t.findRegion (id)->layers; for (auto x : { juce::String (meta::uid (L[2])) + "|semi", juce::String (meta::uid (L[0])) + "|wet", juce::String (meta::uid (L[1])) + "|b" }) f.type ("assign", x); } f.press ("shape1"); f.press ("shape2"); f.press ("shape2"); f.type ("macro0", "72"); f.type ("macro1", "35"); f.press ("macro0"); shot ("2");
        t.undo(); t.undo(); f.open (insane::FlexPanel::historyTab); shot ("3"); f.open (insane::FlexPanel::selectionTab); f.type ("marker", "Hook"); f.type ("marker", "Ad libs verso 2"); t.selection.invert (0, 200000); shot ("4");
    }
}
