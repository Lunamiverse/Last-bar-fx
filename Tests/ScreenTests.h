#pragma once
#include "../Source/LayerMeta.h"
// La pantalla de verdad, con raton y teclado: varios tramos a la vez, panel FLEX, atajos y diseno de la ventana.
namespace screentests
{
    template <typename Ok, typename Pump> void layouts (insane::Editor& e, Ok ok, Pump pump)
    {
        using L = insane::Layout; auto& w = e.waveForTests(); auto& fx = e.getPanelForTests(); auto& sh = e.getShelfForTests(); auto* c = w.getParentComponent(); const auto w0 = w.getBounds(), s0 = sh.getBounds(), f0 = fx.getBoundsInParent();
        auto area = [] (juce::Component& x) { return x.getLocalBounds().toFloat().transformedBy (x.getTransform().translated (0, 0)) + (x.isTransformed() ? juce::Point<float>() : x.getPosition().toFloat()); };
        auto drag = [&] (int i, float dy) { auto& sp = e.splitterForTests (i); const auto a = sp.getLocalBounds().getCentre().toFloat(); const auto now = juce::Time::getCurrentTime(); auto ev = [&] (juce::Point<float> q) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &sp, &sp, now, a, now, 1, true); };
            const auto start = c->getLocalPoint (&sp, a); sp.mouseDown (ev (a)); for (int k = 1; k <= 4; ++k) sp.mouseDrag (ev (sp.getLocalPoint (c, start + juce::Point<float> (0, dy * (float) k / 4)))); sp.mouseUp (ev (a)); pump(); };
        {   // REVERSE REVERB a la vista al abrir, junto a REVERB; la flecha dice la verdad sobre lo que falta
            auto at = [&] (const char* id) { for (auto& t : sh.tiles) if (t->id == id) return sh.getLocalArea (t.get(), t->getLocalBounds()); return juce::Rectangle<int>(); }; sh.jumpForTests (0); const auto a = at ("reverb"), b = at ("revverb");
            ok (! b.isEmpty() && b.getY() == a.getY() && b.getX() > a.getX() && b.getX() - a.getX() < 90 && sh.getLocalBounds().contains (b.reduced (insane::FxTile::margin)), "REVERSE REVERB se ve al abrir, al lado de REVERB");
            const int all = (int) sh.tiles.size(); const bool start = sh.hiddenForTests (1) == all - 32 && sh.hiddenForTests (0) == 0; sh.jumpForTests (9999); ok (start && sh.hiddenForTests (1) == 0 && sh.hiddenForTests (0) > 0, "la flecha avisa: +" + juce::String (all - 32) + " efectos mas"); sh.jumpForTests (0);
        }
        ok (e.getLayout() == L() && w0 == juce::Rectangle<int> (146, 110, 1202, 190) && s0.getHeight() == 192, "el diseno normal es el de siempre, al pixel");
        auto glow = [&] { for (int i = 0; i < 20; ++i) e.tickForTests(); const auto im = w.createComponentSnapshot (w.getLocalBounds()); float m = 0; int n = 0; for (int x = 40; x < im.getWidth() - 40; x += 7) { m += im.getPixelAt (x, im.getHeight() / 2).getBrightness(); ++n; } return m / (float) n; }; const float g0 = glow();
        drag (0, 96); ok (glow() > g0 * 0.6f && g0 > 0.1f, "la onda sigue encendida con el tamano nuevo"); ok (e.getLayout().rows == 1 && w.getHeight() == w0.getHeight() + 96 && sh.getHeight() == 96, "arrastrar el borde de la onda: una fila de efectos y la onda crece"); { bool all = true; for (auto& t : sh.tiles) all = all && t->getY() >= -insane::FxTile::margin && t->getBottom() - insane::FxTile::margin <= 96; ok (all && sh.maxScroll() > 0, "en una fila siguen estando todos los efectos"); }
        drag (0, 96); ok (e.getLayout().rows == 0 && ! sh.isVisible(), "otra vez: solo onda"); drag (1, -400); ok (std::abs (e.getLayout().curve - L::maxCurve) < 0.001f && area (fx).getWidth() > 1260 && ! e.getChainForTests().isVisible() && w.getHeight() > 120, "arrastrar el borde de la curva: llega a todo el ancho"); ok (area (fx).getBottom() <= 802 && area (fx).getY() >= e.splitterForTests (0).getBottom() - 4, "nada se encima");
        e.saveLayout ("Mezcla"); e.openFlex (true, 0); ok (area (e.getFlexForTests()) == area (fx), "FLEX tambien crece"); e.openFlex (false); e.openLibraryForTests (true); ok (w.getBounds() == w0, "la biblioteca abre sobre el diseno normal"); e.openLibraryForTests (false); ok (w.getBounds() != w0, "y al cerrarla vuelve el tuyo");
        drag (0, -192); ok (e.getLayout().rows == 2 && e.getLayout().curve < 1.29f && e.getLayout().curve > 1.2f && w.getHeight() > 120, "pedir las dos filas: la curva cede lo justo");
        e.setLayout ({}); ok (w.getBounds() == w0 && sh.getBounds() == s0 && fx.getBoundsInParent() == f0 && e.getBpmForTests().isVisible() && e.getChainForTests().isVisible(), "volver al normal deja todo como estaba"); const auto m = e.savedLayouts(); e.setLayout (L::fromString (m["Mezcla"])); ok (m.size() == 1 && e.getLayout().rows == 0 && e.getLayout().curve > 1.6f, "un diseno guardado se recupera"); e.removeLayout ("Mezcla"); ok (e.savedLayouts().size() == 0, "y se puede borrar");
        ok (L::fromString ("99,nan") == L::fit (2, 1) && L::fromString ("basura").curve >= 1, "un ajuste danado no rompe la pantalla"); e.setLayout ({});
    }
    template <typename Line, typename Check> void run (Line line, Check check, const juce::AudioBuffer<float>& voice)
    {
        const double sr = 48000; line (""); line ("## Pantalla flexible: varios tramos, atajos, panel y diseno");
        auto ok = [&] (bool b, const juce::String& s) { line ("- " + s + (b ? " ✅" : " ❌")); check (b, s); };
        {   // el parpadeo del letrero: a veces, suave y sin destellos seguidos
            insane::LogoFlicker f; const float dt = 1.0f / 30; int lit = 0, n = 30 * 600, events = 0, worst = 0; float gap = 0, maxGap = 0, was = 0, rise = 0; std::vector<int> dips; bool down = false;
            for (int i = 0; i < n; ++i) { f.tick (dt); const float d = f.dim; if (d <= 0) { ++lit; gap += dt; } else { if (was <= 0 && gap > 2) { ++events; maxGap = juce::jmax (maxGap, gap); } gap = 0; } rise = juce::jmax (rise, was - d); if (! down && d > 0.3f) { down = true; dips.push_back (i); } if (d < 0.15f) down = false; was = d; }
            for (size_t a = 0; a < dips.size(); ++a) { int c = 0; for (size_t b = a; b < dips.size() && dips[b] - dips[a] < 30; ++b) ++c; worst = juce::jmax (worst, c); }
            ok (events >= 20 && events <= 65 && maxGap < 26, "INSANE parpadea a veces: " + juce::String (events) + " en 10 minutos, a ratos distintos"); ok (worst <= 2 && rise < 0.3f && lit > n * 9 / 10, "nunca mas de 2 bajones por segundo, vuelve suave y casi siempre esta quieto");
        }
        LastBarFXProcessor p; MockHead h; h.bpm = 120; juce::AudioBuffer<float> in (2, (int) (sr * 16)); for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, voice.getSample (c, i % voice.getNumSamples()));
        playTimeline (p, h, in, sr, 512); h.playing = false; { juce::AudioBuffer<float> one (2, 512); one.clear(); juce::MidiBuffer m; p.processBlock (one, m); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = *dynamic_cast<insane::Editor*> (ed.get()); e.skipIntroForTests(); auto& tl = p.timeline; e.keysForTests().reset(); e.setLayout ({}); e.showAllForTests();
        auto pump = [&] { juce::MessageManager::getInstance()->runDispatchLoopUntil (60); waitRendered (p); };
        auto mix = [&] { pump(); juce::AudioBuffer<float> b; tl.renderMixdown (0, tl.getMaxPos(), b); return b; };
        auto dif = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double from, double to) { float m = 0; for (int i = (int) from; i < juce::jmin ((int) to, a.getNumSamples(), b.getNumSamples()); ++i) m = juce::jmax (m, std::abs (a.getSample (0, i) - b.getSample (0, i))); return m; };
        auto key = [&] (const char* k) { return e.keyPressed (juce::KeyPress::createFromDescription (k)); };
        const int cmd = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier; const double s = sr; const auto N = (double) tl.getMaxPos();
        const auto dry = mix();

        // FREE: los tramos caen justo donde cae el raton
        const auto r1 = e.dragForTests (true, 1.13 * s, 2.41 * s, cmd), r2 = e.dragForTests (true, 5.07 * s, 6.3 * s, cmd), r3 = e.dragForTests (false, 9.2 * s, 10.9 * s, cmd);
        ok (e.parts().size() == 3 && e.parts()[0].a == r1.getStart() && e.parts()[0].b == r1.getEnd() && e.parts()[1].a == r2.getStart() && e.parts()[2].a == r3.getStart() && e.selA == r1.getStart() && e.selB == r3.getEnd(), "Cmd + arrastrar tres veces (dos en la onda, una en la franja): tres tramos sueltos, sin rejilla");
        e.setFxForTests ("tremolo"); e.applyFx(); const auto wet = mix(); const auto& z = tl.getRegions();
        ok (z.size() == 3 && z[0].start == r1.getStart() && z[0].end == r1.getEnd() && e.parts().size() == 3, "APPLY FX pone el efecto en los tres, cada uno con su zona");
        ok (dif (dry, wet, r1.getStart(), r1.getEnd()) > 0.01f && dif (dry, wet, r2.getStart(), r2.getEnd()) > 0.01f && dif (dry, wet, r3.getStart(), r3.getEnd()) > 0.01f && dif (dry, wet, r1.getEnd() + 2400, r2.getStart() - 2400) < 1e-6f && dif (dry, wet, r2.getEnd() + 2400, r3.getStart() - 2400) < 1e-6f, "suena en los tres y lo de en medio queda identico");
        const int other = tl.addRegion ((juce::int64) (12 * s), (juce::int64) (13 * s), enginetests::with ("tremolo")); const float was = meta::get (tl.findRegion (other)->layers[0], "depth", -1);
        e.hostBegin(); e.hostChange ([] (FxLayer& l) { l.values["depth"] = 0.25f; }); ok (std::abs (meta::get (z[0].layers[0], "depth", 0) - 0.25f) < 1e-6f && std::abs (meta::get (z[2].layers[0], "depth", 0) - 0.25f) < 1e-6f && juce::approximatelyEqual (meta::get (tl.findRegion (other)->layers[0], "depth", -1), was), "una perilla ajusta los tres a la vez y no toca otra zona igual"); tl.undo(); ok (meta::get (z[1].layers[0], "depth", 0) > 0.5f, "un solo deshacer para los tres");
        tl.removeRegion (other); e.dragForTests (true, 5.6 * s, 5.6 * s, cmd); ok (e.parts().size() == 2 && e.parts()[1].a == r3.getStart(), "Cmd + clic dentro de un tramo lo quita"); e.setFxForTests ("pitch"); e.applyFx();
        ok (tl.findRegion (z[0].id)->layers.size() == 2 && z[1].layers.size() == 1 && z[2].layers.size() == 2, "otra seleccion, otra cadena: PITCH solo en dos de los tres");
        ok (key ("command + I") && e.parts().size() == 3 && e.parts()[0].a == 0 && e.parts()[1].a == r1.getEnd(), "invertir la seleccion"); key ("command + I"); ok (e.parts().size() == 2 && e.parts()[0].b == r1.getEnd(), "invertir otra vez vuelve a la misma");
        const auto edge = e.dragForTests (true, (double) r1.getEnd(), 2.9 * s); ok (e.parts().size() == 2 && std::abs (e.parts()[0].b - edge.getEnd()) <= 1 && e.parts()[1].a == r3.getStart(), "arrastrar el borde cambia solo ese tramo"); tl.selection.set (std::vector<SelRange> { { r1.getStart(), r1.getEnd() }, { r3.getStart(), r3.getEnd() } }); e.syncSelection();
        ok (key ("M") && tl.markers.size() == 1, "M guarda la seleccion"); key ("escape"); ok (! e.hasBars() && tl.selection.empty(), "Esc suelta todo"); tl.recallMarker (0); e.syncSelection(); ok (e.parts().size() == 2, "el marcador la recupera");

        // copiar, pegar, duplicar, borrar con el teclado
        const auto before = (int) z.size(); ok (key ("command + C"), "copiar efectos"); tl.selection.set (std::vector<SelRange> { { (juce::int64) (3 * s), (juce::int64) (4 * s) } }); e.syncSelection(); ok (key ("command + V") && (int) z.size() == before + 2, "pegar en otro sitio crea los dos, con su distancia");
        { const auto a = mix(); key ("command + Z"); ok ((int) z.size() == before && dif (wet, a, 3 * s, 4 * s) > 0.001f, "deshacer los quita"); }
        e.clearBarsForTests(); e.selectZone (z[0].id); { const auto len = z[0].end - z[0].start, st = z[0].start; key ("command + D"); ok ((int) z.size() == before + 1 && tl.findRegion (e.getSelectedForTests())->start == st + len, "duplicar deja la copia justo despues"); key ("delete"); ok ((int) z.size() == before, "borrar quita la zona elegida"); }
        e.selectZone (z[0].id); { const auto a = mix(); key ("0"); ok (dif (a, mix(), r1.getStart(), r1.getEnd()) > 0.005f, "0 apaga el efecto"); key ("0"); ok (dif (a, mix(), 0, N) < 1e-6f, "0 otra vez, identico"); }
        { const auto a = mix(); ok (key ("R") && dif (a, mix(), r1.getStart(), r1.getEnd()) > 0.001f, "R cambia la zona al azar"); key ("command + Z"); ok (dif (a, mix(), 0, N) < 1e-6f, "y se deshace identico"); }
        key ("D"); ok (tl.listenDry.load(), "D: voz limpia"); key ("D"); ok (! tl.listenDry.load(), "D otra vez: con efectos");

        // con rejilla
        e.setGrid (1); key ("escape"); e.selectZone (0); e.clearBarsForTests(); const auto bar = (juce::int64) std::llround (e.barSamples()); e.dragForTests (true, 3.5 * s, 3.5 * s, cmd); e.dragForTests (true, 8.5 * s, 8.5 * s, cmd);
        ok (e.parts().size() == 2 && e.parts()[0].a == bar && e.parts()[0].b == 2 * bar && e.parts()[1].a == 4 * bar, "con rejilla 1/1, Cmd + clic elige compases no seguidos"); e.setGrid (0); e.clearBarsForTests();

        // panel FLEX en el sitio de la curva
        key ("V"); ok (e.flexOpenForTests() && e.getFlexForTests().isVisible() && ! e.getPanelForTests().isVisible() && e.getFlexForTests().getBounds() == e.getPanelForTests().getBounds(), "V abre VARIATIONS donde estaba la curva"); key ("V"); ok (! e.flexOpenForTests() && e.getPanelForTests().isVisible() && ! e.getFlexForTests().isVisible(), "y V la devuelve");
        // atajos
        auto& f = e.getFlexForTests(); e.openFlex (true, insane::FlexPanel::keysTab); ok (f.press ("key-dry") && f.keyPressed (juce::KeyPress ('g', {}, 'g')), "KEYS: pulsar una tecla nueva"); key ("G"); ok (tl.listenDry.load() && e.gridIndex == 0, "G ahora es DRY"); key ("G"); f.press ("key-grid"); f.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)); ok (! e.keysForTests().get ("grid").isValid(), "GRID se quedo sin tecla y Esc no le pone ninguna"); f.press ("keysReset"); ok (key ("G") && e.gridIndex > 0, "RESET: G vuelve a ser la rejilla"); e.setGrid (0); e.openFlex (false);

        // los macros viajan con la cadena
        {
            const int id = z[0].id; e.selectZone (id); MacroList ms (1); ms[0].name = "FUERZA"; macros::assign (ms[0], meta::uid (tl.findRegion (id)->layers[0]), "depth", 0.1f, 0.9f); tl.setMacros (id, ms); const auto k = p.chains.save (p.chainFromZone (id, "PRUEBA MACRO", "TRAP", ""), true);
            const int to = tl.addRegion ((juce::int64) (13.5 * s), (juce::int64) (15 * s), enginetests::with ("reverb")); p.loadChain (k, to); tl.setMacroValue (to, 0, 1.0f); ok (tl.findRegion (to)->macros.size() == 1 && tl.findRegion (to)->macros[0].name == "FUERZA" && std::abs (meta::get (tl.findRegion (to)->layers[0], "depth", 0) - 0.9f) < 1e-4f, "una cadena guardada trae sus macros, y mueven las perillas de la zona nueva"); p.chains.remove (k);
        }
#ifdef INSANE_LAYOUTS
        layouts (e, ok, pump);
#endif
    }
}
