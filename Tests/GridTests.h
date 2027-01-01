#pragma once
// La rejilla: FREE deja la muestra exacta; con iman todo cae en la division elegida, al tempo de FL y con su desfase.
#include "../Source/StudioEditor.h"
#include "../Source/FxEngines.h"

namespace gridtests
{
    template <typename Line>
    int run (LastBarFXProcessor& p, insane::Editor& ed, Line line)
    {
        int bad = 0; auto& tl = p.timeline;
        auto expect = [&] (bool ok, const juce::String& what) { if (! ok) ++bad; line ("- rejilla: " + what + (ok ? " \xe2\x9c\x85" : " \xe2\x9d\x8c")); };
        const int keepZone = ed.selected; const auto keepOffset = tl.gridOffset;
        ed.selectZone (0); ed.clearBars();
        expect (ed.gridIndex == 0, "al abrir esta en FREE");
        const double len = (double) tl.getMaxPos(), sr = tl.getSampleRate();

        // FREE: las dos puntas quedan justo donde estaba el raton
        auto m = ed.dragForTests (false, len * 0.2137, len * 0.3391);
        expect (ed.selA == m.getStart() && ed.selB == m.getEnd(), "FREE, arrastrar en la franja deja las puntas donde cae el raton (" + juce::String (ed.selA) + " a " + juce::String (ed.selB) + ")");
        const auto oa = ed.selA, ob = ed.selB;
        ed.showAllForTests(); ed.setBarsMode (true); m = ed.dragForTests (true, len * 0.4113, len * 0.5219);
        expect (ed.selA == m.getStart() && ed.selB == m.getEnd(), "FREE, SELECT BARS sobre la onda deja las puntas donde cae el raton");
        ed.setBars (oa, ob);

        // cambiar de modo no mueve nada de lo que ya existe
        for (int i = 1; i <= 7; ++i) ed.setGrid (i);
        expect (ed.selA == oa && ed.selB == ob, "cambiar de rejilla no mueve lo elegido");

        // con iman: cada division, con el compas 1 corrido
        tl.gridOffset = (juce::int64) (0.0371 * sr);
        const double beat = 60.0 / p.effectiveBpm() * sr, bar = ed.barSamples();
        const double want[] = { 0, bar, beat * 2, beat, beat / 2, beat / 4, beat / 8, beat / 16 };
        for (int i = 1; i <= 7; ++i)
        {
            ed.setGrid (i); ed.clearBars(); ed.dragForTests (false, len * 0.2137, len * 0.6391);
            auto off = [&] (juce::int64 s) { const double k = ((double) (s - tl.gridOffset)) / want[i]; return std::abs (k - std::round (k)) * want[i]; };
            expect (ed.hasBars() && std::abs (ed.gridSamples() - want[i]) < 1e-6 && off (ed.selA) <= 1.0 && off (ed.selB) <= 1.0, juce::String (insane::Editor::gridName (i)) + " cae en la division (error max " + juce::String (juce::jmax (off (ed.selA), off (ed.selB)), 2) + " muestras)");
        }
        // y de vuelta a FREE se puede otra vez cualquier punto
        ed.setGrid (0); ed.clearBars(); m = ed.dragForTests (false, len * 0.2137, len * 0.3391);
        expect (ed.selA == m.getStart() && ed.selB == m.getEnd(), "de vuelta a FREE, otra vez el punto exacto");
        tl.gridOffset = keepOffset; ed.clearBars();

        // VOICE DNA: marcar la pista, marcar un trozo encima y que vuelva igual al abrir el proyecto
        using V = LastBarFXProcessor::Voice; const auto keepTags = p.voiceTags; const auto keepTrack = p.trackVoice;
        ed.setVoice (1); ed.setBars ((juce::int64) (2 * sr), (juce::int64) (4 * sr)); ed.setVoice (3);
        expect (p.voiceAt (1.0) == V::lead && p.voiceAt (3.0) == V::harmonies && p.voiceAt (5.0) == V::lead, "VOICE DNA: pista LEAD con un trozo HARMONIES");
        juce::MemoryBlock mb; p.getStateInformation (mb); LastBarFXProcessor q; q.prepareToPlay (sr, 512); q.setStateInformation (mb.getData(), (int) mb.getSize());
        expect (q.voiceAt (1.0) == V::lead && q.voiceAt (3.0) == V::harmonies && q.voiceAt (5.0) == V::lead, "VOICE DNA se guarda con el proyecto");
        p.voiceTags = keepTags; p.trackVoice = keepTrack; ed.clearBars();

        // la onda dibuja lo que suena: los picos de las zonas salen del audio procesado
        if (! tl.getRegions().empty())
        {
            std::vector<float> mix; tl.mixPeaks (mix); const auto& r = tl.getRegions()[0]; double worst = 0; int seen = 0;
            juce::AudioBuffer<float> out; const auto b0 = r.start >> Timeline::peakShift, b1 = r.end >> Timeline::peakShift; tl.renderMixdown (b0 << Timeline::peakShift, b1 << Timeline::peakShift, out);
            for (auto b = b0; b < b1; ++b) if (b < (juce::int64) mix.size() && mix[(size_t) b] >= 0) { ++seen; worst = juce::jmax (worst, (double) std::abs (mix[(size_t) b] * mix[(size_t) b] - juce::jmin (1.0f, out.getMagnitude ((int) ((b - b0) << Timeline::peakShift), 1 << Timeline::peakShift)))); }
            expect (seen > 0 && worst < 1e-4, "la onda sigue al audio procesado (" + juce::String (seen) + " bloques)");
        }

        // BIBLIOTECA: generos, y guardar / cargar una cadena entera
        {
            auto& lib = ed.getLibraryForTests(); ed.openLibraryForTests (true);
            juce::StringArray empty; for (int i = 0; i < (int) lib.getGenres().size(); ++i) if (lib.getGenres()[(size_t) i].special == 0) { lib.setGenre (i); if (lib.rowCount() == 0) empty.add (lib.getGenres()[(size_t) i].label); }
            expect (empty.isEmpty(), "todos los generos de la biblioteca tienen presets " + empty.joinIntoString (", "));
            lib.setGenre (0);
            if (! tl.getRegions().empty())
            {
                const int z = tl.getRegions()[0].id; const auto before = tl.getRegions()[0].layers; tl.pushUndo();
                auto a = fx::makeCard ("tremolo"), b = fx::makeCard ("hall"); a.values["depth"] = 0.37f; b.values["decay"] = 0.81f; a.curve = Curve::make (Curve::buildUp, 8); tl.setLayers (z, { a, b });
                ed.selectZone (z); lib.openSave(); lib.fillSaveForTests ("PRUEBA CADENA", "Electronic", "solo para la prueba"); const auto key = lib.selectedKey();
                expect (key.startsWith ("c:PRUEBA CADENA") && lib.shown().contains (key), "SAVE CHAIN la guarda y la ensena en la lista");
                tl.setLayers (z, { fx::makeCard ("reverb") }); lib.loadSelected(); const auto* r = tl.findRegion (z);
                expect (r != nullptr && r->layers.size() == 2 && r->layers[0].presetKey == "fx:tremolo" && r->layers[1].presetKey == "fx:hall" && std::abs (r->layers[0].values.at ("depth") - 0.37f) < 1e-5f && std::abs (r->layers[1].values.at ("decay") - 0.81f) < 1e-5f && r->layers[0].curve == a.curve, "LOAD devuelve efectos, orden, perillas y curva");
                const int shown = lib.rowCount(); lib.setSearch ("prueba cadena"); expect (lib.rowCount() == 1 && shown > 1, "la busqueda la encuentra"); lib.setSearch ({});
                expect (p.chains.remove (key), "la cadena propia se puede borrar"); tl.setLayers (z, before);
            }
            ed.openLibraryForTests (false);
        }
        ed.selectZone (keepZone);
        return bad;
    }
}
