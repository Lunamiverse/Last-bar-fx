#pragma once
// La rejilla: FREE deja la muestra exacta; con iman todo cae en la division elegida, al tempo de FL y con su desfase.
#include "../Source/StudioEditor.h"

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
        if (keepZone != 0) ed.selectZone (keepZone);
        return bad;
    }
}
