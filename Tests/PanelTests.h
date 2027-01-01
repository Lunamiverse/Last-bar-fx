#pragma once
// Raton de verdad sobre los paneles de abajo: cada gesto tiene que cambiar los datos que usa el motor.
#include "../Source/Randomizer.h"
namespace paneltests
{
    template <typename Line, typename Check> void run (Line line, Check check, const juce::AudioBuffer<float>& voice)
    {
        const double sr = 48000; line (""); line ("## Paneles: cada control cambia el sonido de verdad");
        auto ok = [&] (bool b, const juce::String& s) { line ("- " + s + (b ? " ✅" : " ❌")); check (b, s); };
        LastBarFXProcessor p; MockHead h; h.bpm = 140; juce::AudioBuffer<float> in (2, (int) (sr * 16)); for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, voice.getSample (c, i % voice.getNumSamples()));
        playTimeline (p, h, in, sr, 512); h.playing = false; { juce::AudioBuffer<float> one (2, 512); one.clear(); juce::MidiBuffer m; p.processBlock (one, m); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& e = *dynamic_cast<insane::Editor*> (ed.get()); e.skipIntroForTests(); auto& tl = p.timeline;
        auto pump = [&] { for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (100); waitRendered (p); };
        auto gesture = [&] (juce::Component& c, std::vector<juce::Point<float>> pts, int clicks = 1, int mods = juce::ModifierKeys::leftButtonModifier)
        {
            const auto now = juce::Time::getCurrentTime(); auto ev = [&] (juce::Point<float> q, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys (mods), 1.0f, 0, 0, 0, 0, &c, &c, now, pts[0], now, clicks, moved); };
            c.mouseMove (ev (pts[0], false)); c.mouseDown (ev (pts[0], false)); for (size_t i = 1; i < pts.size(); ++i) c.mouseDrag (ev (pts[i], true)); if (clicks == 2) c.mouseDoubleClick (ev (pts[0], false)); c.mouseUp (ev (pts.back(), pts.size() > 1)); for (int i = 0; i < 4; ++i) e.tickForTests();
        };
        auto wet = [&] { juce::AudioBuffer<float> b; double r = 0; tl.bounce (1, b, r); return b; };
        auto dif = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) { if (a.getNumSamples() != b.getNumSamples()) return 1.0f; float m = 0; for (int i = 0; i < a.getNumSamples(); ++i) m = juce::jmax (m, std::abs (a.getSample (0, i) - b.getSample (0, i))); return m; };
        auto& fx = e.getPanelForTests(); auto& ch = e.getChainForTests(); auto& bp = e.getBpmForTests(); using V = insane::FxPanel::View; const auto pl = insane::FxPanel::plot();
        const double beat = 60.0 / 140 * sr; const int z = tl.addRegion ((juce::int64) (beat * 1.37), (juce::int64) (beat * 13.2), enginetests::with ("tremolo")); e.selectZone (z); pump();
        auto L = [&] () -> const std::vector<FxLayer>& { return tl.findRegion (z)->layers; }; auto at = [&] (float x, float y) { return juce::Point<float> (pl.getX() + x * pl.getWidth(), pl.getBottom() - y * pl.getHeight()); };

        auto before = wet(); gesture (fx, { at (0.3f, 0.5f), at (0.31f, 0.3f), at (0.33f, 0.2f) }); pump(); auto after = wet();
        ok (L()[0].curve.pts.size() == 3 && std::abs (L()[0].curve.eval (0.33f) - 0.2f) < 0.01f && std::abs (L()[0].curve.pts[1].x - 0.33f) < 0.01f && dif (before, after) > 0.01f, "curva: clic y arrastrar crea un punto libre al 33% y cambia el audio");
        e.setGrid (3); gesture (fx, { at (0.6f, 0.8f), at (0.7f, 0.8f) }); { const auto& c = L()[0].curve; const double s = tl.findRegion (z)->start + c.pts[2].x * (double) (tl.findRegion (z)->end - tl.findRegion (z)->start); ok (c.pts.size() == 4 && std::abs (std::remainder (s, beat)) < 40, "curva con rejilla 1/4: el punto cae en la negra"); } e.setGrid (0);
        gesture (fx, { at (L()[0].curve.pts[1].x, L()[0].curve.pts[1].y) }, 2); ok (L()[0].curve.pts.size() == 3, "doble clic borra un punto"); pump();
        gesture (fx, { { 158 + 41 * 7 + 20, 32 } }); ok (L()[0].curve.shape == Curve::buildUp, "BUILD UP"); gesture (fx, { { 760, 92 } }); ok (! L()[0].curve.smooth, "SMOOTH alterna curva y lineas rectas"); gesture (fx, { { 760, 140 } }); ok (L()[0].curve.shape == -1 && L()[0].curve.pts.size() > 2, "RANDOM"); gesture (fx, { { 760, 187 } }); ok (L()[0].curve.empty(), "RESET vuelve a efecto completo"); pump(); ok (dif (wet(), before) < 1e-6f, "y el audio vuelve a ser identico");
        fx.setView (V::knobs); gesture (fx, { { 92 + 127, 148 }, { 92 + 127, 230 } }); ok (L()[0].values.at ("depth") < 0.45f, "perilla DEPTH baja"); pump(); ok (dif (wet(), before) > 0.01f, "y cambia el audio"); gesture (fx, { { 92 + 127, 148 } }, 2); ok (std::abs (L()[0].values.at ("depth") - 0.8f) < 1e-5f, "doble clic: valor de fabrica");

        for (auto* id : { "hall", "delay", "seq" }) { e.setFxForTests (id); e.applyFx(); } pump(); ok (L().size() == 4 && L()[3].presetKey == "fx:seq" && e.getSelectedForTests() == z, "APPLY FX agrega efectos a la cadena de la zona");
        fx.setView (V::steps); const int g0 = L()[3].grid[0]; gesture (fx, { { 118 + 5, 62 + 5 }, { 118 + 60, 62 + 5 } }); ok ((g0 & 1) == 0 && (L()[3].grid[0] & 1) && (L()[3].grid[2] & 1), "pasos: pintar LOOP arrastrando");
        pump(); auto o1 = wet(); gesture (ch, { { 20, 46 + 19 }, { 20, 46 + 19 + 60 }, { 20, 46 + 19 + 78 } }); ok (L()[2].presetKey == "fx:tremolo" && L()[0].presetKey == "fx:hall", "cadena: arrastrar la fila cambia el orden"); pump(); auto o2 = wet(); ok (dif (o1, o2) > 0.01f, "y el orden nuevo suena distinto");
        gesture (ch, { { 151, 222 } }); ok (L()[1].presetKey == "fx:tremolo", "flecha arriba"); gesture (ch, { { 185, 222 } }); ok (L()[2].presetKey == "fx:tremolo", "flecha abajo"); pump(); ok (dif (wet(), o2) < 1e-6f, "volver al mismo orden suena identico");
        gesture (ch, { { 48, 46 + 19 } }); ok (L()[0].values.count ("off") == 1, "punto: apagar un efecto"); pump(); ok (dif (wet(), o2) > 0.005f, "apagado, ya no suena"); gesture (ch, { { 48, 46 + 19 } }); pump(); ok (dif (wet(), o2) < 1e-6f, "encendido otra vez, identico"); gesture (ch, { { 186, 46 + 19 } }); ok (L().size() == 3 && L()[0].presetKey == "fx:delay", "X quita el efecto"); tl.undo(); ok (L().size() == 4 && L()[0].presetKey == "fx:hall", "deshacer lo devuelve");

        // dry/wet, rama y duplicar en la fila; candado y valor escrito en las perillas
        {
            const int right = juce::ModifierKeys::rightButtonModifier; pump(); const auto base = wet(); const size_t steps = L().size();
            gesture (ch, { { 133, 74 }, { 120, 74 }, { 81, 74 } }); ok (std::abs (L()[0].values.at ("wet") - 0.6f) < 0.011f, "fila: arrastrar WET baja a 60%"); pump(); ok (dif (wet(), base) > 0.005f, "y cambia el audio");
            tl.undo(); ok (L()[0].values.count ("wet") == 0, "un solo paso de deshacer"); pump(); ok (dif (wet(), base) < 1e-6f, "y el audio vuelve identico");
            gesture (ch, { { 133, 74 } }); ok (ch.isTyping(), "clic en WET abre la casilla"); ch.typeForTests ("33,5 %"); ok (std::abs (L()[0].values.at ("wet") - 0.335f) < 1e-4f, "escribir 33,5 % deja 33.5%"); gesture (ch, { { 133, 74 } }); ch.typeForTests ("abc"); ok (std::abs (L()[0].values.at ("wet") - 0.335f) < 1e-4f, "escribir letras no cambia nada"); gesture (ch, { { 133, 74 } }); ch.typeForTests ("100"); pump(); ok (dif (wet(), base) < 1e-6f, "100 vuelve al sonido de antes");
            gesture (ch, { { 79, 74 } }); gesture (ch, { { 79, 74 + 38 } }); gesture (ch, { { 79, 74 + 38 } }); ok ((int) L()[0].values.at ("lane") == 1 && (int) L()[1].values.at ("lane") == 2, "letra: HALL en la rama A y DELAY en la B"); pump(); const auto par = wet(); ok (dif (par, base) > 0.005f, "en paralelo suena distinto que en serie");
            gesture (ch, { { 79, 74 }, { 85, 74 }, { 79 + 65, 74 } }); ok (std::abs (L()[0].values.at ("lanegain") - 1.5f) < 0.011f && (int) L()[0].values.at ("lane") == 1, "arrastrar la letra: nivel de la rama 150%"); pump(); ok (dif (wet(), par) > 0.002f, "y cambia la mezcla");
            for (int i = 0; i < 4; ++i) gesture (ch, { { 79, 74 } }); for (int i = 0; i < 3; ++i) gesture (ch, { { 79, 74 + 38 } }); ok (L()[0].values.count ("lane") == 0 && L()[1].values.count ("lane") == 0, "seguir tocando vuelve a la serie"); pump(); ok (dif (wet(), base) < 1e-6f, "y suena identico al principio");
            gesture (ch, { { 130, 46 + 8 } }); gesture (ch, { { 115, 222 } }); ok (L().size() == steps + 1 && L()[0].presetKey == L()[1].presetKey && L()[0].values.at ("uid") != L()[1].values.at ("uid") && e.hostLayer() == 1, "duplicar: copia exacta al lado, independiente"); tl.undo(); ok (L().size() == steps, "deshacer quita la copia");

            gesture (ch, { { 130, 46 + 2 * 38 + 8 } }); fx.setView (V::knobs); pump(); const juce::Point<float> depth { 92 + 127, 148 }, val { 92 + 127, 214 };
            gesture (fx, { depth }, 1, right); ok (meta::locked (L()[2], "depth"), "clic derecho: candado en DEPTH"); { auto l = L()[2]; const float d = l.values.at ("depth"); rnd::layer (l, 7, 1.0f, 12); ok (l.values.at ("depth") == d && l.values != L()[2].values, "el azar al 100% respeta el candado y mueve lo demas"); } gesture (fx, { depth }, 1, right); ok (! meta::locked (L()[2], "depth"), "otra vez: sin candado");
            gesture (fx, { val }); ok (fx.isTyping(), "clic en el numero abre la casilla"); fx.typeForTests ("42%"); ok (std::abs (L()[2].values.at ("depth") - 0.42f) < 0.002f, "escribir 42% deja DEPTH en 42%"); gesture (fx, { val }); fx.typeForTests ("hola"); ok (std::abs (L()[2].values.at ("depth") - 0.42f) < 0.002f, "un texto sin sentido no cambia nada"); gesture (fx, { depth }, 2); ok (std::abs (L()[2].values.at ("depth") - 0.8f) < 1e-5f, "doble clic en la perilla sigue siendo el valor de fabrica");
            gesture (ch, { { 79, 74 } }); gesture (ch, { { 79, 74 + 38 } }); gesture (ch, { { 79, 74 + 38 } }); gesture (ch, { { 133, 74 + 38 }, { 120, 112 }, { 94, 112 } }); gesture (fx, { depth }, 1, right);
            juce::File ("/tmp/fila.png").deleteFile(); { juce::FileOutputStream o (juce::File ("/tmp/fila.png")); juce::PNGImageFormat().writeImageToStream (e.createComponentSnapshot (e.getLocalBounds().withTop (e.getHeight() * 58 / 100).withHeight (e.getHeight() * 28 / 100), true, 2.0f), o); } pump();
        }

        gesture (bp, { { 110, 70 }, { 110, 60 } }, 1, juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier); ok (std::abs (p.effectiveBpm() - 140.10) < 0.001 && p.ignoresHost(), "BPM fino: 10 pixeles con Shift = 0.10, y avisa que FL va a 140"); juce::Colour c; line ("  \"" + bp.statusText (c) + "\""); gesture (bp, { { 225, 30 } }); ok (! p.bpmManual.load() && std::abs (p.effectiveBpm() - 140) < 1e-9, "SYNC ON vuelve a FL");
        gesture (bp, { { 32, 137 } }); ok (p.effectiveBpm() == 70, "1/2"); gesture (bp, { { 71, 137 } }); gesture (bp, { { 180, 137 }, { 200, 137 } }); ok (p.effectiveBpm() == 140 && std::abs (p.beatOffsetMs.load() - 20) < 0.01, "desfase +20 ms"); pump(); ok (tl.gridOffset == 960, "la rejilla y los efectos usan ese desfase");
        gesture (bp, { { 70, 190 } }); for (int i = 0; i < 40 && p.detection().running; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50); ok (p.detection().done, "AUTO DETECT termina: \"" + bp.statusText (c) + "\"");
        fx.setView (V::recorder); gesture (fx, { { 88, 122 } }); ok (p.recorder.isRecording(), "REC graba"); { juce::MidiBuffer m; for (int i = 0; i < 100; ++i) { juce::AudioBuffer<float> q (2, 512); for (int k = 0; k < 2; ++k) q.copyFrom (k, 0, in, k, 24000 + i * 512, 512); p.processBlock (q, m); } } gesture (fx, { { 88, 122 } }); ok (p.recorder.getTakes().size() == 1, "y deja la toma"); gesture (fx, { { 516 + 281, 78 } }); ok (p.recorder.getTakes().size() == 1, "borrar pide confirmar"); gesture (fx, { { 516 + 281, 78 } }); ok (p.recorder.getTakes().empty(), "segundo clic borra"); gesture (fx, { { 735, 234 } }); ok (p.recorder.getTakes().size() == 1, "RECOVER TAKE la recupera");
    }
}
