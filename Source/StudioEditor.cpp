#include "StudioEditor.h"
#include "FxEngines.h"
#include "PluginEditor.h"
#ifndef INSANE_VERSION
 #define INSANE_VERSION "0.2"
#endif

using namespace insane;

namespace
{
    juce::Font lab (float h, bool bold = true, float kern = 0.04f) { return art::font (h, bold, kern); }
    // donde va cada luz, en pixeles de la maqueta
    const juce::Rectangle<int> consoleArea { 262, 548, 982, 248 }, panelArea { 118, 550, 776, 250 }, bpmArea { 918, 554, 272, 236 }, chainArea { 1205, 554, 190, 232 }, tilesArea { 106, 350, 1283, 192 };
    // los de la maqueta, en su orden; los demas detras
    const juce::StringArray order { "seq", "stretch", "rec", "stutter", "rhythm", "pitch", "funky", "riser", "freeze", "angel", "slice", "abyss", "twin", "trail", "tremolo", "revtrem",
                                    "deepvox", "chop", "highvox", "hall", "gate", "pan", "warp", "demon", "aura", "shift", "bend", "lift", "halo", "space", "reverb", "delay",
                                    "eq", "filter", "distort", "glitch" };
    juce::String num (double v) { return std::abs (v - std::round (v)) < 0.01 ? juce::String ((int) std::round (v)) : juce::String (v, 1); }
}

Editor::Editor (LastBarFXProcessor& p) : AudioProcessorEditor (&p), proc (p), wave (p, *this), strip (p, *this, wave), library (p)
{
    setLookAndFeel (&look);
    setOpaque (false);                                  // fuera del aparato no se pinta nada
    content.setInterceptsMouseClicks (false, true);
    addAndMakeVisible (content);

    // luz de los cantos: respira y late con la salida real
    for (int i = 0; i < 2; ++i)
    {
        edges[i].setInterceptsMouseClicks (false, false);
        edges[i].painter = [this, i] (juce::Graphics& g) { g.setOrigin (-edges[i].getX(), -edges[i].getY()); art::drawLamp (g, i ? art::Lamp::edgePink : art::Lamp::edgeGreen, edgeAlpha[i]); };
        content.addAndMakeVisible (edges[i]);
    }
    content.addAndMakeVisible (wave);
    content.addAndMakeVisible (strip); content.addAndMakeVisible (gridSwitch); content.addAndMakeVisible (voiceChip);
    voiceChip.setTooltip ("VOICE DNA: di que voz es esta (Lead, Doubles, Harmonies, Adlibs) y la onda toma su color. Con compases elegidos, marca solo esos.");
    gridSwitch.setTooltip ("FREE: eliges y mueves en cualquier punto. Con rejilla, todo cae en la division elegida, al tempo de FL. Tecla G: cambia entre las dos. Alt al arrastrar: suelta la rejilla.");

    lamps = { &status, &libraryB, &gearB, &selectB, &applyB, &starB, &undoL, &redoL, &playL, &zoomInL, &zoomOutL };
    for (auto* l : lamps) { l->setMouseCursor (juce::MouseCursor::PointingHandCursor); content.addAndMakeVisible (l); }
    status.setTooltip ("Toca para pausar o reanudar la escucha. Encendido, INSANE escucha tu voz cada vez que le das play en FL");
    status.onClick = [this] { toggleCapture(); };
    libraryB.setTooltip ("LIBRARY: presets por genero, favoritos y busqueda");
    libraryB.onClick = [this] { setLibrary (! libraryOpen); };
    gearB.setTooltip ("Ajustes: consola del efecto, BPM, modo en vivo, tamano de la ventana...");
    gearB.onClick = [this] { showMenu(); };
    selectB.setTooltip ("Elige los compases: toca aqui y arrastra sobre la onda (o arrastra directamente en la linea de compases)");
    selectB.onClick = [this] { setBarsMode (! barsMode); };
    applyB.setTooltip ("Pone el efecto encendido en los compases elegidos. Si ya esta puesto, lo escuchas");
    applyB.onClick = [this] { applyFx(); };
    starB.setTooltip ("AUTO: pone el efecto encendido en TODOS los finales de frase");
    starB.onClick = [this] { autoEndings(); };
    undoL.setTooltip ("Deshacer (Ctrl+Z)"); redoL.setTooltip ("Rehacer (Ctrl+Shift+Z)");
    undoL.onClick = [this] { proc.timeline.undo(); zonesChanged(); selectZone (selected); };
    redoL.onClick = [this] { proc.timeline.redo(); zonesChanged(); selectZone (selected); };
    playL.setTooltip ("PLAY / STOP: escucha la voz con los efectos sin salir del plugin");
    playL.onClick = [this] { togglePlay(); };
    zoomInL.setTooltip ("Acercar (o dos dedos hacia arriba)"); zoomOutL.setTooltip ("Alejar (o dos dedos hacia abajo)");
    zoomInL.onClick = [this] { wave.zoomStep (1); }; zoomOutL.onClick = [this] { wave.zoomStep (-1); };

    // una casilla por efecto: los de la maqueta primero y luego todo lo que haya en fx::cards()
    content.addAndMakeVisible (shelf); shelf.setBackdrop (plate);
    {
        std::vector<const fx::CardInfo*> list;
        for (auto& id : order) if (auto* c = fx::findCard (id)) list.push_back (c);
        for (auto& c : fx::cards()) if (! order.contains (c.id)) list.push_back (&c);
        auto add = [this] (const juce::String& id, const juce::String& name, const juce::String& tip)
        {
            auto t = std::make_unique<FxTile> (id, name);
            t->setTooltip (tip); t->setMouseCursor (juce::MouseCursor::PointingHandCursor);
            auto* raw = t.get();
            t->onClick = [this, raw]
            {
                raw->pop = 1; if (raw->id == "rec") { setConsole (false); fxPanel.setView (FxPanel::View::recorder); loadPanel(); return; }
                selectFx (raw->id); if (fxPanel.getView() == FxPanel::View::recorder || (raw->id != "seq" && fxPanel.getView() == FxPanel::View::steps)) fxPanel.setView (FxPanel::View::curve);
                if (raw->id == "seq") fxPanel.setView (FxPanel::View::steps); if (raw->id == "preset") setLibrary (true); loadPanel();
            };
            t->onMenu = [this, raw] { if (raw->id == "rec") { raw->onClick(); return; } selectFx (raw->id); setConsole (false); fxPanel.setView (FxPanel::View::knobs); loadPanel(); };
            shelf.add (std::move (t));
        };
        for (auto* c : list)
        {
            if (shelf.tiles.size() == 2) add ("rec", "INSTANT REC", "Graba tu voz dentro de INSANE, guarda varias tomas y ponles efectos al momento");
            add (c->id, c->name, juce::String::fromUTF8 (c->desc) + " (Clic derecho: sus perillas)");
        }
        add ("preset", "PRESET", "Los presets de la biblioteca: Trap, Drill, Dembow, House...");
    }

    intensity.core = art::lime; intensity.halo = art::green; intensity.label = "INTENSITY"; intensity.onValueChange = [this] { intensityChanged(); }; intensity.onDragStart = [this] { hostBegin(); }; content.addChildComponent (intensity);
    for (auto* c : std::initializer_list<juce::Component*> { &fxPanel, &smartBpm, &fxChain }) content.addAndMakeVisible (c);
    content.addAndMakeVisible (scratches); scratches.setInterceptsMouseClicks (false, false);       // el cristal gastado de la maqueta: por encima de la onda y de la curva
    scratches.painter = [this] (juce::Graphics& g)
    {
        if (const juce::Rectangle<float> r (156, 112, 1184, 236); g.clipRegionIntersects (r.toNearestInt())) art::drawScratches (g, r, 0.9f);
        const auto r = FxPanel::plot() + panelArea.getPosition().toFloat(); if (fxPanel.isVisible() && fxPanel.getView() == FxPanel::View::curve && g.clipRegionIntersects (r.toNearestInt())) art::drawScratches (g, r, 0.75f);
    };
    proc.onTempo = [this] { smartBpm.repaint(); fxPanel.repaint(); wave.repaint(); strip.repaint(); console.repaint(); };
    proc.recorder.onChange = [this] { fxPanel.repaint(); zonesChanged(); };

    //==== consola ====
    content.addChildComponent (console);
    console.painter = [this] (juce::Graphics& g) { paintConsole (g); };
    console.down = [this] (const juce::MouseEvent& e) { bpmDown (e); };
    console.drag = [this] (const juce::MouseEvent& e) { if (draggingBpm) setManualBpmValue (bpmDragStart - e.getDistanceFromDragStartY() * 0.25); };
    console.up = [this] (const juce::MouseEvent&) { draggingBpm = false; };
    console.dbl = [this] (const juce::MouseEvent& e) { bpmDouble (e); };
    console.wheel = [this] (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    { if (bpmBox.contains (e.getPosition()) && (proc.bpmManual.load() || proc.hostBpm.load() <= 0)) setManualBpmValue (std::round (proc.effectiveBpm()) + (w.deltaY > 0 ? 1.0 : -1.0)); };
    auto prep = [this] (juce::Button& b, const juce::String& style = {}, const juce::String& icon = {}, const juce::String& tip = {})
    {
        if (style.isNotEmpty()) b.getProperties().set ("style", style);
        if (icon.isNotEmpty()) b.getProperties().set ("icon", icon);
        if (tip.isNotEmpty()) b.setTooltip (tip);
        b.setWantsKeyboardFocus (false); b.setMouseCursor (juce::MouseCursor::PointingHandCursor); console.addAndMakeVisible (b);
    };
    const char* icons[] = { "pencil", "eraser", "scissors", "hand" };
    const char* tt[] = { "Lapiz: dibuja una zona de efecto (B)", "Borrador: borra zonas (E)", "Tijera: corta una zona en dos (C)", "Mano: mueve zonas (H)" };
    for (int i = 0; i < 4; ++i) { prep (tools[(size_t) i], "toggle", icons[i], tt[i]); tools[(size_t) i].onClick = [this, i] { setTool ((Tool) i); }; }
    prep (undoB, {}, "undo", "Deshacer (Ctrl+Z)"); undoB.onClick = [this] { undoL.onClick(); };
    prep (redoB, {}, "redo", "Rehacer (Ctrl+Shift+Z)"); redoB.onClick = [this] { redoL.onClick(); };
    prep (clear, {}, "clear", "Quita todas las zonas (se puede deshacer)");
    clear.onClick = [this] { if (proc.timeline.getRegions().empty()) return; proc.timeline.pushUndo(); proc.timeline.clearRegions(); selectZone (0); zonesChanged(); };
    prep (grid, {}, {}, "Iman de la cuadricula para dibujar en tiempo"); grid.onClick = [this] { gridSwitch.showMenu(); };
    prep (play, {}, "play"); play.onClick = [this] { togglePlay(); };
    prep (loop, "toggle", "loop", "REPETIR: PLAY repite los compases o la zona elegida"); loop.setClickingTogglesState (true);
    prep (zoomOut, {}, "minus", "Alejar"); zoomOut.onClick = [this] { wave.zoomStep (-1); };
    prep (zoomIn, {}, "plus", "Acercar"); zoomIn.onClick = [this] { wave.zoomStep (1); };
    prep (zoomFit, {}, {}, "Ver toda la voz"); zoomFit.setButtonText ("TODO"); zoomFit.onClick = [this] { wave.showAll(); };
    prep (capture, "toggle", "dot", "Mientras esta encendido, INSANE escucha tu voz cada vez que le das play en FL"); capture.onClick = [this] { toggleCapture(); };
    prep (toDaw, "primary", "down", "Opcional: los efectos ya suenan en FL y salen en el export. Esto es solo si quieres el audio como WAV (arrastra a FL, o clic para guardarlo).");
    toDaw.onDragOut = [this] { exportDrag(); };
    toDaw.onClick = [this] { exportFiles (0); };
    prep (liveB, {}, {}, "Deteccion automatica de finales de frase en tiempo real"); liveB.onClick = [this] { setLive (true); };
    prep (presetPrev, {}, "left"); presetPrev.onClick = [this] { presetStep (-1); };
    prep (presetNext, {}, "right"); presetNext.onClick = [this] { presetStep (1); };
    prep (presetName, {}, {}, "Abrir la biblioteca"); presetName.onClick = [this] { setLibrary (true); };
    prep (presetFav, {}, "star", "Agregar / quitar de favoritos"); presetFav.onClick = [this] { proc.presets.toggleFavourite (libraryKey); refreshFavStar(); };
    for (int i = 0; i < 3; ++i)
    {
        prep (modes[(size_t) i], "mode"); modes[(size_t) i].onClick = [this, i] { modeClicked (i); };
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); k.setRange (0.0, 1.0, 0.0);
        k.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true); k.setMouseDragSensitivity (180); k.setRepaintsOnMouseActivity (true);
        k.onValueChange = [this, i] { knobChanged (i); };
        k.onDragStart = [this] { if (editTarget() != 0) proc.timeline.pushUndo(); };
        console.addAndMakeVisible (k);
    }
    for (int i = 0; i < 8; ++i) { prep (steps[(size_t) i], "step"); steps[(size_t) i].onClick = [this, i] { stepClicked (i); }; }
    prep (allSteps, "mode"); allSteps.onClick = [this] { stepClicked (-1); };
    bpmEdit.setJustification (juce::Justification::centred); bpmEdit.setInputRestrictions (5, "0123456789."); bpmEdit.setFont (lab (20.0f));
    bpmEdit.onReturnKey = [this] { const double v = bpmEdit.getText().getDoubleValue(); if (v >= 40 && v <= 240) setManualBpmValue (v); bpmEdit.setVisible (false); grabKeyboardFocus(); };
    bpmEdit.onEscapeKey = [this] { bpmEdit.setVisible (false); grabKeyboardFocus(); };
    bpmEdit.onFocusLost = [this] { bpmEdit.setVisible (false); };
    console.addChildComponent (bpmEdit);

    //==== biblioteca ====
    content.addChildComponent (library);
    library.onLoad = [this] (const juce::String& k) { if (ChainPresets::isKey (k)) loadChain (k); else { choosePreset (k); say ("PRESET LOADED"); } };
    library.onSaveChain = [this] (const juce::String& n, const juce::String& g, const juce::String& d)
    {
        if (proc.timeline.findRegion (selected) == nullptr) { say ("PICK A ZONE FIRST"); return juce::String(); }
        const auto k = proc.chains.save (proc.chainFromZone (selected, n, g, d), false); say (k.isEmpty() ? "COULD NOT SAVE" : "CHAIN SAVED"); return k;
    };
    library.onClose = [this] { setLibrary (false); };

    // modo en vivo (la pantalla de deteccion automatica, completa)
    livePanel.painter = [this] (juce::Graphics& g) { art::glass (g, livePanel.getLocalBounds().toFloat().reduced (2), 22, art::violet); };
    livePanel.setInterceptsMouseClicks (true, true);
    backFromLive.getProperties().set ("style", "primary"); backFromLive.onClick = [this] { setLive (false); };
    livePanel.addAndMakeVisible (backFromLive); content.addChildComponent (livePanel);

    libraryKey = proc.timeline.libraryKey.isNotEmpty() ? proc.timeline.libraryKey : "f:" + getFactoryPresets().front().name;
    proc.timeline.onChange = [this] { zonesChanged(); };

    setResizable (true, true);
    setResizeLimits (baseW * 45 / 100, baseH * 45 / 100, baseW * 130 / 100, baseH * 130 / 100);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    float s = 0.68f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = juce::jlimit (0.5f, s, (float) (d->userArea.getHeight() - 90) / (float) baseH);      // que quepa en la pantalla
    setSize (juce::roundToInt (baseW * s), juce::roundToInt (baseH * s));
    setWantsKeyboardFocus (true);

    setTool (Tool::draw);
    selectFx (currentFx);
    if (proc.timeline.findRegion (proc.timeline.selectedId) != nullptr) selectZone (proc.timeline.selectedId);      // la zona elegida sobrevive al cerrar la ventana
    zonesChanged(); updateStatus();
    if (proc.liveMode.load()) setLive (true);
    startTimerHz (30);

    juce::PropertiesFile::Options o;
    o.applicationName = "LUDDY"; o.folderName = "LUDDY"; o.filenameSuffix = "settings";        // carpeta de siempre: conserva tus ajustes
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (o);
    static bool shownThisSession = false;
    const bool first = ! settings->getBoolValue ("introSeen", false); const int mode = introMode();
    addChildComponent (intro); intro.onFinished = [this] { intro.setVisible (false); grabKeyboardFocus(); }; intro.setBounds (getLocalBounds());
    if (first || mode == 0 || (mode == 1 && ! shownThisSession)) { shownThisSession = true; settings->setValue ("introSeen", true); settings->saveIfNeeded(); intro.start(); }
}

Editor::~Editor()
{
    stopTimer(); intro.onFinished = nullptr; proc.timeline.onChange = nullptr; proc.onTempo = nullptr; proc.recorder.onChange = nullptr; liveEditor.reset(); setLookAndFeel (nullptr);
}
int Editor::introMode() const { return settings != nullptr ? juce::jlimit (0, 2, settings->getIntValue ("introMode", 1)) : 1; }
void Editor::setIntroMode (int m) { if (settings != nullptr) { settings->setValue ("introMode", m); settings->saveIfNeeded(); } }

//==============================================================================
double Editor::beatSamples() const
{
    const double sr = proc.timeline.getSampleRate() > 0 ? proc.timeline.getSampleRate() : 48000.0;
    return 60.0 / proc.effectiveBpm() * sr * 4.0 / juce::jmax (1, proc.sigDen.load());
}
double Editor::barSamples() const { return beatSamples() * juce::jmax (1, proc.sigNum.load()); }

juce::Colour Editor::fxColour (const juce::String& key) const { return art::fxColours (key.startsWith ("fx:") ? key.substring (3) : juce::String ("preset")).a; }
juce::String Editor::fxName (const juce::String& key) const
{
    if (key.startsWith ("fx:")) { if (auto* c = fx::findCard (key.substring (3))) return c->name; return "PRESET"; }
    if (auto* p = proc.presets.find (key)) return p->name.toUpperCase();
    return key.fromFirstOccurrenceOf (":", false, false).toUpperCase();
}
juce::String Editor::barsText (double a, double b) const
{
    const double bar = barSamples(), beat = beatSamples(), o = gridOffset(), tol = 0.002 * juce::jmax (1.0, proc.timeline.getSampleRate());
    a -= o; b -= o;
    auto onLine = [&] (double s) { return std::abs (s - std::round (s / bar) * bar) <= tol; };
    const int f = (int) std::floor ((a + tol) / bar) + 1, l = juce::jmax (f, (int) std::ceil ((b - tol) / bar));
    if (! onLine (a) || ! onLine (b))
    {   // empieza o termina a mitad de compas: se dice el tiempo (compas.tiempo) y cuanto dura
        auto at = [&] (double s) { const double in = s - std::floor (s / bar) * bar; return juce::String ((int) std::floor (s / bar) + 1) + "." + juce::String ((int) std::floor (in / beat) + 1); };
        const auto p = at (a + tol), q = at (juce::jmax (a + tol, b - tol));
        return (p == q ? "BAR " + p : "BARS " + p + " - " + q) + "  \xc2\xb7  " + juce::String ((b - a) / juce::jmax (1.0, proc.timeline.getSampleRate()), 2) + " s";
    }
    return f == l ? "BAR " + juce::String (f) : "BARS " + juce::String (f) + " - " + juce::String (l);
}

void Editor::setBars (juce::int64 a, juce::int64 b)
{
    if (selected != 0) { selected = 0; proc.timeline.selectedId = 0; loadPanel(); }
    selA = std::max<juce::int64> (0, a); selB = std::max (selA, b); strip.repaint();
}
const char* Editor::voiceName (int k) { static const char* n[] = { "VOICE", "LEAD", "DOUBLES", "HARMONIES", "ADLIBS" }; return n[juce::jlimit (0, 4, k)]; }
juce::Colour Editor::voiceColour (int k)
{
    switch (k) { case 1: return juce::Colour (0xffff4f86); case 2: return juce::Colour (0xff25c8ff); case 3: return juce::Colour (0xff9b6bff); case 4: return juce::Colour (0xffb4ff2e); default: return art::dim; }
}
int Editor::shownVoice() const
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    return (int) (hasBars() ? proc.voiceAt ((double) (selA + selB) * 0.5 / sr) : proc.trackVoice);
}
void Editor::setVoice (int k)
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate()); const auto kind = (LastBarFXProcessor::Voice) juce::jlimit (0, 4, k);
    if (hasBars()) proc.tagVoice ((double) selA / sr, (double) selB / sr, kind); else proc.tagVoice (0, 0, kind);
    say (k == 0 ? juce::String ("VOICE COLOR OFF") : juce::String (voiceName (k))); voiceChip.repaint(); wave.repaint();
}
void Editor::VoiceChip::paint (juce::Graphics& g)
{
    const int k = ed.shownVoice(); const auto col = voiceColour (k); auto r = getLocalBounds().toFloat().reduced (3);
    g.setColour (juce::Colour (0xff07060c)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (k > 0) art::neonRect (g, r, r.getHeight() * 0.5f, col.brighter (0.2f), col, 1.2f, 0.45f); else { g.setColour (art::rimC); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f); }
    g.setColour (k > 0 ? col.brighter (0.35f) : art::dim); g.setFont (lab (14.0f, true, 0.04f)); g.drawFittedText (voiceName (k), r.reduced (7, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}
void Editor::VoiceChip::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); const int k = ed.shownVoice();
    m.addSectionHeader (ed.hasBars() ? "VOZ DE LO ELEGIDO" : "VOZ DE TODA LA PISTA");
    for (int i = 1; i <= 4; ++i) m.addColouredItem (i + 1, voiceName (i), voiceColour (i), true, k == i);
    m.addSeparator(); m.addItem (1, "Sin marcar: onda de colores", true, k == 0);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<VoiceChip> (this)] (int r) { if (safe != nullptr && r > 0) safe->ed.setVoice (r - 1); });
}
double Editor::gridOffset() const { return (double) proc.timeline.gridOffset; }
double Editor::gridSamples() const
{   // 1/1 = un compas entero; las demas son figuras (1/4 = negra), siempre con el tempo de FL
    if (gridIndex <= 0) return 0.0;
    return gridIndex == 1 ? barSamples() : 4.0 * beatSamples() * juce::jmax (1, proc.sigDen.load()) / 4.0 / (double) (1 << (gridIndex - 1));
}
void Editor::setGrid (int i)
{
    gridIndex = juce::jlimit (0, 7, i); if (gridIndex > 0) lastGrid = gridIndex;
    say (gridIndex == 0 ? juce::String ("FREE GRID") : "SNAP " + juce::String (gridName (gridIndex)));
    gridSwitch.repaint(); wave.repaint(); console.repaint();
}
juce::String Editor::exactText (double a, double b) const
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    auto t = [sr] (double s) { const auto ms = (juce::int64) std::llround (s / sr * 1000.0); return juce::String (ms / 60000) + ":" + juce::String (ms / 1000 % 60).paddedLeft ('0', 2) + "." + juce::String (ms % 1000).paddedLeft ('0', 3); };
    return t (a) + " - " + t (b);
}
juce::Range<juce::int64> Editor::dragForTests (bool onWave, double from, double to)
{
    juce::Component& c = onWave ? (juce::Component&) wave : strip;
    auto toX = [&] (double s) { return onWave ? wave.sToX (s) : strip.sToX (s); };
    const juce::Point<float> a (toX (from), onWave ? 100.0f : 70.0f), b (toX (to), a.y); const auto now = juce::Time::getCurrentTime();
    auto ev = [&] (juce::Point<float> p) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, now, a, now, 1, std::abs (to - from) > 0); };
    const auto at = [&] (juce::Point<float> p) { return (juce::int64) (onWave ? wave.xToS (p.x) : strip.xToS (p.x)); };
    const juce::Range<juce::int64> r (at (a), at (b));       // antes de soltar: al soltar la franja acerca la onda
    c.mouseDown (ev (a)); c.mouseDrag (ev (a + (b - a) * 0.5f)); c.mouseDrag (ev (b)); c.mouseUp (ev (b));
    return r;
}
void Editor::GridSwitch::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3); const bool on = ed.gridIndex > 0;
    auto left = r.withWidth (58), right = r.withTrimmedLeft (76);                                  // dos pastillas sueltas, como en la maqueta
    for (auto q : { left, right }) { g.setColour (juce::Colour (0xff070709)); g.fillRoundedRectangle (q, q.getHeight() * 0.5f); g.setColour (art::rimC); g.drawRoundedRectangle (q.reduced (0.5f), q.getHeight() * 0.5f, 1.0f); }
    const auto lit = on ? right : left; const auto col = on ? art::cyan : art::lime;
    g.setColour (col.withAlpha (0.16f)); g.fillRoundedRectangle (lit, lit.getHeight() * 0.5f); art::neonRect (g, lit, lit.getHeight() * 0.5f, col, col, 1.2f, 0.45f);
    g.setFont (lab (14.5f, true, 0.05f));
    g.setColour (on ? art::dim : art::lime); g.drawText ("FREE", left, juce::Justification::centred);
    g.setColour (on ? art::cyan.brighter (0.4f) : art::dim); g.drawText (gridName (ed.lastGrid), right.withTrimmedRight (14), juce::Justification::centred);
    juce::Path v; const float x = right.getRight() - 17, y = right.getCentreY(); v.startNewSubPath (x - 4, y - 2); v.lineTo (x, y + 2); v.lineTo (x + 4, y - 2); g.strokePath (v, juce::PathStrokeType (1.5f));
}
void Editor::GridSwitch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMenu(); return; }
    if (e.position.x < 70) ed.setGrid (0);
    else if (ed.gridIndex == 0 && e.position.x < (float) getWidth() - 28) ed.setGrid (ed.lastGrid);
    else showMenu();
}
void Editor::GridSwitch::showMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "FREE: sin iman", true, ed.gridIndex == 0); m.addSeparator();
    static const char* what[] = { "", "compas", "medio compas", "negras", "corcheas", "semicorcheas", "fusas", "semifusas" };
    for (int i = 1; i <= 7; ++i) m.addItem (i + 1, juce::String (gridName (i)) + "  " + what[i], true, ed.gridIndex == i);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<GridSwitch> (this)] (int r) { if (safe != nullptr && r > 0) safe->ed.setGrid (r - 1); });
}
void Editor::clearBars() { selA = selB = 0; strip.repaint(); }
void Editor::setBarsMode (bool on) { barsMode = on; selectB.lit = on; if (on) say ("DRAG ON THE WAVE"); }

FxLayer& Editor::defaults (const juce::String& id)
{
    const auto key = id == "preset" ? libraryKey : "fx:" + id; auto& d = proc.timeline.defaults; auto it = d.find (key);
    if (it == d.end())
    {
        FxLayer l = id == "preset" ? proc.makeLayer (libraryKey) : fx::makeCard (id);
        if (id == "preset") l.values["mix"] = 1.0f;
        it = d.emplace (key, l).first;
    }
    return it->second;
}
FxLayer Editor::layerForNewZone() const { return const_cast<Editor*> (this)->defaults (currentFx); }

// La zona que editan las perillas: la elegida, si es del efecto encendido. Cambiar de efecto NO suelta la zona.
int Editor::hostLayer() const
{
    auto* r = proc.timeline.findRegion (selected); if (r == nullptr) return -1;
    auto is = [this] (const FxLayer& l) { return currentFx == "preset" ? ! l.presetKey.startsWith ("fx:") : l.presetKey == "fx:" + currentFx; };
    if (juce::isPositiveAndBelow (layerSel, (int) r->layers.size()) && is (r->layers[(size_t) layerSel])) return layerSel;
    for (int i = 0; i < (int) r->layers.size(); ++i) if (is (r->layers[(size_t) i])) return i;
    return -1;
}
int Editor::editTarget() const { return hostLayer() >= 0 ? selected : 0; }
const FxLayer* Editor::shownLayer() const
{
    if (const int i = hostLayer(); i >= 0) return &proc.timeline.findRegion (selected)->layers[(size_t) i];
    return &const_cast<Editor*> (this)->defaults (currentFx);
}
void Editor::hostSelectLayer (int i) { layerSel = juce::jmax (0, i); selectZone (selected); zonesChanged(); }
juce::Range<double> Editor::hostRange() const
{
    if (auto* r = proc.timeline.findRegion (selected)) return { (double) r->start, (double) r->end };
    if (hasBars()) return { (double) selA, (double) selB };
    return { gridOffset(), gridOffset() + 2 * barSamples() };
}

void Editor::selectZone (int id)
{
    if (id != selected) layerSel = 0;
    selected = id; proc.timeline.selectedId = id;
    if (id != 0) selA = selB = 0;
    if (auto* r = proc.timeline.findRegion (id)) if (! r->layers.empty())
    {
        layerSel = juce::jlimit (0, (int) r->layers.size() - 1, layerSel); const auto key = r->layers[(size_t) layerSel].presetKey;
        if (key.startsWith ("fx:")) currentFx = key.substring (3); else { currentFx = "preset"; libraryKey = key; }
    }
    loadPanel(); strip.repaint();
}
void Editor::selectFx (const juce::String& id) { currentFx = id; loadPanel(); }

FxLayer Editor::shownNew() const { auto l = *shownLayer(); if (currentFx != "preset") fx::upgradeLayer (l); return l; }
juce::String Editor::intensityId() const
{
    if (currentFx == "preset") return "amount"; const auto sp = fx::spec (shownNew());
    for (auto* want : { "amt", "mix", "depth", "a" }) for (auto& k : sp.knobs) if (k.id == want) return want;
    return sp.knobs.empty() ? juce::String() : sp.knobs[0].id;
}
void Editor::intensityChanged() { if (loading) return; const auto id = intensityId(); const float v = (float) intensity.getValue(); if (id.isNotEmpty()) applyToTargets ([&] (FxLayer& l) { l.values[id] = v; }); intensity.valueText = juce::String (juce::roundToInt (v * 100)) + "%"; intensity.repaint(); fxPanel.refresh(); }

void Editor::loadPanel()
{
    const juce::ScopedValueSetter<bool> sv (loading, true);
    const auto* src = shownLayer(); const bool isPreset = currentFx == "preset"; auto* c = fx::findCard (currentFx);
    if (! isPreset && c == nullptr) { currentFx = "reverb"; c = fx::findCard (currentFx); src = shownLayer(); }
    const auto col = art::fxColours (currentFx).a;
    for (auto& t : shelf.tiles) t->on = t->id == currentFx;
    shelf.reveal (currentFx);
    for (auto& t : shelf.tiles) if (t->id == "rec") t->on = fxPanel.getView() == FxPanel::View::recorder;
    { const auto fc = art::fxColours (currentFx); intensity.core = fc.a.brighter (0.25f); intensity.halo = fc.a; const auto l = shownNew(); auto it = l.values.find (intensityId()); const float v = it != l.values.end() ? it->second : 0.7f; intensity.valueText = juce::String (juce::roundToInt (v * 100)) + "%"; if (! intensity.isMouseButtonDown()) intensity.setValue (v, juce::dontSendNotification); intensity.repaint(); }
    fxPanel.refresh(); fxChain.refresh();
    static const char* ids[] = { "a", "b", "c" }; static const char* pids[] = { "amount", "mix", "" };
    auto get = [src] (const char* i, float d) { auto it = src->values.find (i); return it != src->values.end() ? it->second : d; };
    for (int i = 0; i < 3; ++i)
    {
        auto& k = knobs[(size_t) i]; k.setColour (juce::Slider::rotarySliderFillColourId, col);
        k.setVisible (isPreset ? i < 2 : juce::String (c->knob[i]).isNotEmpty()); k.setDoubleClickReturnValue (true, isPreset ? 0.7 : (double) c->def[i]);
        k.setValue (isPreset ? (i < 2 ? get (pids[i], 0.7f) : 0.0f) : get (ids[i], c->def[i]), juce::dontSendNotification);
        const bool hm = ! isPreset && juce::String (c->mode[i]).isNotEmpty(); auto& m = modes[(size_t) i];
        m.setVisible (hm); m.getProperties().set ("colour", (juce::int64) col.getARGB());
        if (hm) { m.setButtonText (c->mode[i]); m.setToggleState (juce::roundToInt (get ("size", 1)) == i, juce::dontSendNotification); }
    }
    const bool st = ! isPreset && c->usesSteps; const int mask = (int) get ("steps", 255);
    for (int i = 0; i < 8; ++i) { auto& b = steps[(size_t) i]; b.setVisible (st); b.getProperties().set ("colour", (juce::int64) col.getARGB()); b.setToggleState ((mask >> i) & 1, juce::dontSendNotification); b.repaint(); }
    allSteps.setVisible (st); allSteps.getProperties().set ("colour", (juce::int64) col.getARGB()); allSteps.setToggleState (mask == 255, juce::dontSendNotification);
    library.canSave = proc.timeline.findRegion (selected) != nullptr;
    library.loadedKey = isPreset ? libraryKey : juce::String(); library.tileFx = currentFx; library.tileName = isPreset ? "PRESET" : juce::String (c->name); library.repaint();
    console.repaint();
}

// Cambia la zona elegida; sin zona elegida: el valor por defecto Y todas las zonas de ese efecto
void Editor::applyToTargets (const std::function<void (FxLayer&)>& change)
{
    auto& tl = proc.timeline;
    if (const int target = editTarget(); target != 0)
        if (auto* r = tl.findRegion (target)) { const auto i = (size_t) hostLayer(); auto l = r->layers; fx::upgradeLayer (l[i]); change (l[i]); tl.setLayers (target, l); return; }
    auto& d = defaults (currentFx); fx::upgradeLayer (d); change (d); const auto key = d.presetKey;
    std::vector<std::pair<int, std::vector<FxLayer>>> todo;
    for (auto& r : tl.getRegions()) if (! r.layers.empty() && r.layers[0].presetKey == key) { auto l = r.layers; fx::upgradeLayer (l[0]); change (l[0]); todo.push_back ({ r.id, l }); }
    for (auto& [id, l] : todo) tl.setLayers (id, l);
}
void Editor::knobChanged (int k)
{
    if (loading) return;
    const float v = (float) knobs[(size_t) k].getValue(); static const char* ids[] = { "a", "b", "c" }; static const char* pids[] = { "amount", "mix", "" };
    applyToTargets ([&] (FxLayer& l) { l.values[currentFx == "preset" ? pids[k] : ids[k]] = v; }); loadPanel();
}
void Editor::modeClicked (int m)
{
    if (editTarget() != 0) proc.timeline.pushUndo();
    applyToTargets ([&] (FxLayer& l)
    {
        l.values["size"] = (float) m; const auto sp = fx::spec (l);                   // el modo puede traer perillas propias
        for (auto& k : sp.knobs) if (l.values.count (k.id) == 0) l.values[k.id] = k.def;
        if (sp.gridCols > 0 && l.grid.empty()) fx::loadPattern (l, 0);
    });
    loadPanel();
}
void Editor::stepClicked (int k)
{
    applyToTargets ([&] (FxLayer& l) { int m = l.values.count ("steps") ? (int) l.values["steps"] : 255; if (k < 0) m = 255; else { m ^= (1 << k); if (m == 0) m = 1 << k; } l.values["steps"] = (float) m; });
    loadPanel();
}

void Editor::presetStep (int d)
{
    const auto keys = proc.presets.allKeys(); if (keys.isEmpty()) return;
    choosePreset (keys[(juce::jmax (0, keys.indexOf (libraryKey)) + d + keys.size()) % keys.size()]);
}
void Editor::choosePreset (const juce::String& key)
{
    if (proc.presets.find (key) == nullptr) return;
    const int target = currentFx == "preset" ? editTarget() : 0;
    libraryKey = key; proc.timeline.libraryKey = key; proc.presets.addRecent (key);
    if (auto* r = proc.timeline.findRegion (target)) { proc.timeline.pushUndo(); auto l = r->layers; l[(size_t) juce::jmax (0, hostLayer())] = defaults ("preset"); proc.timeline.setLayers (target, l); }
    selectFx ("preset"); refreshFavStar();
}
// Una cadena va a la zona elegida; con compases elegidos, crea ahi la zona
void Editor::loadChain (const juce::String& key)
{
    auto& tl = proc.timeline; auto* c = proc.chains.find (key); if (c == nullptr || c->layers.empty()) return;
    if (tl.findRegion (selected) != nullptr) { proc.loadChain (key, selected); layerSel = 0; selectZone (selected); }
    else if (hasBars())
    {
        if (! tl.hasAudio (selA, selB)) { say ("NO VOICE THERE YET"); return; }
        tl.pushUndo(); const int id = tl.addRegion (selA, selB, c->layers[0]); tl.setLayers (id, c->layers); selectZone (id); setBarsMode (false);
        if (std::abs (c->tempoMult - proc.tempoMult.load()) > 0.01) { proc.tempoMult.store (c->tempoMult); if (proc.onTempo) proc.onTempo(); }
    }
    else { say ("SELECT BARS FIRST"); return; }
    proc.presets.addRecent (key); zonesChanged(); library.loadedKey = key; say ("CHAIN LOADED");
}
void Editor::refreshFavStar() { const bool on = proc.presets.isFavourite (libraryKey); presetFav.getProperties().set ("icon", on ? "starOn" : "star"); presetFav.setToggleState (on, juce::dontSendNotification); presetFav.repaint(); }

void Editor::zonesChanged()
{
    if (proc.timeline.findRegion (selected) == nullptr) { selected = 0; proc.timeline.selectedId = 0; }
    std::map<juce::String, int> n;
    for (auto& r : proc.timeline.getRegions()) for (auto& l : r.layers) ++n[l.presetKey.startsWith ("fx:") ? l.presetKey.substring (3) : juce::String ("preset")];
    for (auto& t : shelf.tiles) if (t->zones != n[t->id]) { t->zones = n[t->id]; t->repaint(); }
    strip.repaint(); console.repaint(); fxPanel.refresh(); fxChain.refresh();
}

void Editor::applyFx()
{
    auto& tl = proc.timeline;
    if (hasBars())
    {
        if (! tl.hasAudio (selA, selB)) { say ("NO VOICE THERE YET"); return; }
        tl.pushUndo(); const int id = tl.addRegion (selA, selB, layerForNewZone()); selectZone (id); zonesChanged(); setBarsMode (false);
        applyB.pulse = 1; say ("FX APPLIED"); return;
    }
    if (auto* r = tl.findRegion (selected); r != nullptr && ! r->layers.empty())
    {
        // el efecto encendido no esta en la cadena de esta zona: se agrega al final. Si ya esta, se escucha
        if (hostLayer() < 0) { const auto l = layerForNewZone(); tl.pushUndo(); auto ls = r->layers; ls.push_back (l); layerSel = (int) ls.size() - 1; tl.setLayers (selected, ls); selectZone (selected); zonesChanged(); applyB.pulse = 1; say ("ADDED TO THE CHAIN"); }
        else if (tl.isAuditioning()) tl.stopAudition(); else { applyB.pulse = 0.6f; tl.startAudition (selected, true); }
        return;
    }
    setBarsMode (true); selectB.pulse = 1; say ("SELECT BARS FIRST");
}

void Editor::autoEndings()
{
    auto& tl = proc.timeline; tl.analyseNow(); const auto ends = tl.getEndings();
    if (ends.empty()) { say ("NO VOICE THERE YET"); return; }
    tl.pushUndo(); const auto layer = layerForNewZone(); int added = 0;
    for (auto& e : ends)
    {
        bool exists = false;
        for (auto& r : tl.getRegions()) if (! r.layers.empty() && r.layers[0].presetKey == layer.presetKey && r.start < e.end && r.end > e.start) exists = true;
        if (! exists) { tl.addRegion (e.start, e.end, layer); ++added; }
    }
    starB.pulse = 1; say (added == 0 ? "ALREADY THERE" : juce::String (added) + " PHRASE ENDINGS"); zonesChanged();
}

juce::File Editor::exportAudio (const juce::File& dir) { auto o = fxChain.optionsFor (-1); o.what = exporter::What::mix; o.bits = proc.exportBits; return proc.exportTo (o, dir); }
void Editor::exportDrag()
{
    const auto f = exportAudio (exporter::folder());
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); else say ("NOTHING TO EXPORT");
}
// 0 mezcla, 1 solo efectos, 2 voz seca, 3 cada efecto en su archivo
void Editor::exportFiles (int what)
{
    std::vector<exporter::Options> os; auto o = fxChain.optionsFor (-1); o.bits = proc.exportBits; o.what = what == 1 ? exporter::What::wet : what == 2 ? exporter::What::dry : exporter::What::mix;
    if (what == 3) { if (auto* r = proc.timeline.findRegion (selected)) for (int i = 0; i < (int) r->layers.size(); ++i) { auto q = o; q.what = exporter::What::layers; q.layers = { i }; q.wetOnly = fxChain.wetOnly; os.push_back (q); } } else os.push_back (o);
    juce::File last; int n = 0; for (auto& q : os) if (const auto f = proc.exportTo (q, exporter::folder()); f.existsAsFile()) { last = f; ++n; }
    if (n > 0) { say (juce::String (n) + (n == 1 ? " FILE SAVED" : " FILES SAVED")); last.revealToUser(); } else say ("NOTHING TO EXPORT");
}

void Editor::hostChainMenu (juce::Component& from)
{
    juce::PopupMenu m, load, del, files, bits; m.setLookAndFeel (&look); const auto keys = proc.chains.keys(); auto* r = proc.timeline.findRegion (selected); const bool some = r != nullptr && ! r->layers.empty();
    juce::StringArray genres; for (auto& k : keys) genres.addIfNotAlreadyThere (proc.chains.find (k)->genre);
    for (auto& ge : genres) { juce::PopupMenu s; for (int i = 0; i < keys.size(); ++i) { auto* p = proc.chains.find (keys[i]); if (p->genre == ge) { juce::PopupMenu::Item it (p->name); it.itemID = 1000 + i; it.shortcutKeyDescription = p->effects().joinIntoString (" > "); s.addItem (it); } } load.addSubMenu (ge.isEmpty() ? juce::String ("Mis cadenas") : ge, s); }
    for (int i = 0; i < keys.size(); ++i) if (! proc.chains.find (keys[i])->factory) del.addItem (3000 + i, keys[i].substring (2));
    m.addSectionHeader ("CADENAS"); m.addSubMenu ("Cargar una cadena", load, some || hasBars()); m.addItem (1, "Guardar esta cadena...", some); m.addSubMenu ("Borrar una mia", del, del.getNumItems() > 0);
    m.addSectionHeader ("A TU DAW"); files.addItem (10, some ? "La zona con toda su cadena" : hasBars() ? "Los compases elegidos" : "Toda la voz con efectos"); files.addItem (11, "Solo los efectos, sin la voz"); files.addItem (12, "Solo la voz, sin efectos"); files.addItem (13, "Cada efecto en su propio archivo", some); m.addSubMenu ("Guardar como archivo", files);
    for (int b : { 16, 24, 32 }) bits.addItem (20 + b, juce::String (b) + (b == 32 ? " bits flotante" : " bits"), true, proc.exportBits == b); m.addSubMenu ("Calidad del WAV", bits);
    m.addItem (2, "Al arrastrar, solo el efecto (sin la voz)", true, fxChain.wetOnly); m.addItem (3, "Abrir la carpeta de archivos");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [this, keys, safe = juce::Component::SafePointer<Editor> (this)] (int c)
    {
        if (safe == nullptr || c == 0) return;
        if (c == 1) saveChain(); if (c == 2) fxChain.wetOnly = ! fxChain.wetOnly; if (c == 3) { exporter::folder().createDirectory(); exporter::folder().startAsProcess(); }
        if (c >= 10 && c <= 13) exportFiles (c - 10); if (c > 30 && c < 60) proc.exportBits = c - 20;
        if (c >= 3000) { proc.chains.remove (keys[c - 3000]); say ("CHAIN DELETED"); } else if (c >= 1000) loadChain (keys[c - 1000]);
    });
}
void Editor::saveChain()
{
    askName = std::make_unique<juce::AlertWindow> ("Guardar cadena", "Guarda los efectos en su orden, con sus perillas, curvas, patrones y tempo.", juce::MessageBoxIconType::NoIcon, this);
    askName->setLookAndFeel (&look); askName->addTextEditor ("name", "Mi cadena", "Nombre"); askName->addComboBox ("genre", { "TRAP", "REGGAETON", "R&B", "EDM", "POP", "LO-FI", "DRILL", "EXPERIMENTAL" }, "Genero"); askName->addTextEditor ("desc", {}, "Descripcion");
    askName->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey)); askName->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    askName->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<Editor> (this)] (int ok)
    {
        if (safe == nullptr || askName == nullptr) return;
        if (ok == 1) { const auto k = proc.chains.save (proc.chainFromZone (selected, askName->getTextEditorContents ("name"), askName->getComboBoxComponent ("genre")->getText(), askName->getTextEditorContents ("desc")), false); say (k.isNotEmpty() ? "CHAIN SAVED" : "COULD NOT SAVE"); }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->askName.reset(); });
    }), false);
}

void Editor::togglePlay()
{
    auto& tl = proc.timeline;
    if (tl.isAuditioning()) { tl.stopAudition(); return; }
    // si el host deja que un plugin le de play, arranca el proyecto; si no, suena la voz capturada con sus efectos
    if (proc.hostCanTransport.load()) { proc.hostTransportRequest.store (tl.uiPlaying.load() ? 2 : 1); return; }
    if (tl.getMaxPos() <= 0) { say ("PRESS PLAY IN FL"); return; }
    if (loop.getToggleState())
    {
        if (hasBars()) tl.playRange (selA, selB, true);
        else if (auto* r = tl.findRegion (selected)) tl.playRange (std::max<juce::int64> (0, r->start - (juce::int64) beatSamples()), r->end + (juce::int64) (beatSamples() * 2), true);
        else tl.playRange (wave.cursor, wave.cursor + (juce::int64) (barSamples() * 2), true);
    }
    else tl.playRange (hasBars() ? selA : wave.cursor, tl.getMaxPos(), false);
}
void Editor::toggleCapture() { auto& c = proc.timeline.captureOn; c.store (! c.load()); updateStatus(); }
void Editor::setTool (Tool t) { tool = t; for (int k = 0; k < 4; ++k) tools[(size_t) k].setToggleState (k == (int) t, juce::dontSendNotification); }

void Editor::setLive (bool on)
{
    proc.liveMode.store (on);
    if (on && liveEditor == nullptr) { liveEditor = std::make_unique<LastBarFXEditor> (proc); livePanel.addAndMakeVisible (*liveEditor); }
    if (on) { setConsole (false); setLibrary (false); livePanel.toFront (false); }
    livePanel.setVisible (on); resized();
}
void Editor::setConsole (bool on) { consoleOpen = on; if (on) { libraryOpen = false; loadPanel(); refreshFavStar(); } }
void Editor::setLibrary (bool on)
{
    if (on && ! libraryOpen) library.open (libraryKey);
    libraryOpen = on; libraryB.lit = on; if (on) { consoleOpen = false; loadPanel(); }
}

// Consola y biblioteca entran subiendo un poco y encendiendose
void Editor::placePanels()
{
    const float c = consoleT * consoleT * (3 - 2 * consoleT), l = libraryT * libraryT * (3 - 2 * libraryT);
    console.setVisible (c > 0.01f); console.setAlpha (c); console.setBounds (consoleArea.translated (0, juce::roundToInt ((1 - c) * 26)));
    library.setVisible (l > 0.01f); library.setAlpha (l); library.setBounds (Library::area()); library.setTransform (Library::place().translated (0, (1 - l) * 30));
    intensity.setBounds (Library::knobArea().toFloat().transformedBy (Library::place()).toNearestInt());                  // INTENSITY sigue a mano al lado de la biblioteca
    intensity.setVisible (l > 0.5f); if (intensity.isVisible()) { intensity.toFront (false); intensity.setAlpha (l); }
    shelf.setVisible (l < 0.99f); const bool low = l < 0.99f && c < 0.99f; fxPanel.setVisible (low); smartBpm.setVisible (low); fxChain.setVisible (low);
}

void Editor::showMenu()
{
    juce::PopupMenu m, size, im;
    m.addSectionHeader (juce::String ("INSANE  v") + INSANE_VERSION);
    m.addItem (30, "Consola: todos los ajustes del efecto", true, consoleOpen);
    m.addItem (31, "Biblioteca de presets", true, libraryOpen);
    m.addSeparator();
    m.addItem (1, "Modo en vivo (deteccion automatica)", true, proc.liveMode.load());
    m.addItem (2, "Smart Mix (limitador de seguridad)", true, proc.apvts.getRawParameterValue ("smart")->load() > 0.5f);
    m.addItem (6, "BPM: seguir a FL Studio (" + num (proc.hostBpm.load() > 0 ? proc.hostBpm.load() : proc.effectiveBpm()) + ")", true, ! proc.bpmManual.load());
    m.addItem (7, "BPM: manual (" + num (proc.manualBpm > 0 ? proc.manualBpm : proc.effectiveBpm()) + ")", true, proc.bpmManual.load());
    m.addSeparator();
    m.addItem (3, "Volver a buscar los finales de frase"); m.addItem (4, "Ver toda la voz"); m.addItem (5, "Borrar la voz capturada (empezar de nuevo)");
    m.addSeparator();
    static const int pc[] = { 50, 60, 70, 85, 100 }; for (int i = 0; i < 5; ++i) size.addItem (10 + i, juce::String (pc[i]) + "%"); m.addSubMenu ("Tamano de la ventana", size);
    const int cur = introMode(); im.addItem (20, "Siempre", true, cur == 0); im.addItem (21, "Una vez por sesion", true, cur == 1); im.addItem (22, "Nunca", true, cur == 2); im.addSeparator(); im.addItem (23, "Ver la intro ahora");
    m.addSubMenu ("Intro al abrir", im); m.setLookAndFeel (&look);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gearB), [this, safe = juce::Component::SafePointer<Editor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r == 30) setConsole (! consoleOpen);
        if (r == 31) setLibrary (! libraryOpen);
        if (r == 1) setLive (! proc.liveMode.load());
        if (r == 2) { auto* prm = proc.apvts.getParameter ("smart"); prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f); }
        if (r == 3) { proc.timeline.analyseNow(); say (juce::String ((int) proc.timeline.getEndings().size()) + " PHRASE ENDINGS"); }
        if (r == 4) wave.showAll();
        if (r == 5) { proc.timeline.pushUndo(); proc.timeline.clearCapture(); clearBars(); zonesChanged(); wave.showAll(); }
        if (r == 6 || r == 7) setBpmManual (r == 7);
        if (r >= 10 && r < 15) setSize (baseW * pc[r - 10] / 100, baseH * pc[r - 10] / 100);
        if (r >= 20 && r <= 22) setIntroMode (r - 20);
        if (r == 23) intro.start();
    });
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    auto& tl = proc.timeline; using M = juce::ModifierKeys; const auto ch = k.getTextCharacter();
    if (k == juce::KeyPress ('z', M::commandModifier, 0)) { undoL.onClick(); return true; }
    if (k == juce::KeyPress ('z', M::commandModifier | M::shiftModifier, 0) || k == juce::KeyPress ('y', M::commandModifier, 0)) { redoL.onClick(); return true; }
    if ((k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) && selected != 0) { tl.pushUndo(); tl.removeRegion (selected); selectZone (0); zonesChanged(); return true; }
    if (k.isKeyCode (juce::KeyPress::escapeKey) && (libraryOpen || consoleOpen || barsMode || hasBars())) { if (libraryOpen) setLibrary (false); else if (consoleOpen) setConsole (false); else if (barsMode) setBarsMode (false); else clearBars(); return true; }
    if (k.getModifiers().isCommandDown()) return false;
    if (ch == '+' || ch == '=') { wave.zoomStep (1); return true; }
    if (ch == '-') { wave.zoomStep (-1); return true; }
    if (ch == 'g' || ch == 'G') { setGrid (gridIndex == 0 ? lastGrid : 0); return true; }
    if (const int i = juce::String ("bech").indexOfChar (ch); i >= 0 && ch != 0) { setTool ((Tool) i); say (juce::StringArray { "PENCIL", "ERASER", "SCISSORS", "HAND" }[i]); return true; }
    return false;
}

//==============================================================================
void Editor::bpmDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    if (bpmBox.contains (p))
    {
        if (p.y >= bpmBox.getBottom() - 15) { setBpmManual (! proc.bpmManual.load()); return; }        // franja de abajo = interruptor FL / MAN
        if (proc.bpmManual.load() || proc.hostBpm.load() <= 0) { draggingBpm = true; bpmDragStart = proc.effectiveBpm(); }
    }
    else if (sigBox.contains (p))
    {
        const int n = proc.sigNum.load();        // 4/4 -> 3/4 -> 6/8 (si FL no lo manda)
        proc.sigNum.store (n == 4 ? 3 : n == 3 ? 6 : 4); proc.sigDen.store (n == 3 ? 8 : 4); proc.timeline.rerenderAll(); console.repaint();
    }
}
void Editor::bpmDouble (const juce::MouseEvent& e)
{
    if (! bpmBox.withTrimmedBottom (15).contains (e.getPosition())) return;
    bpmEdit.setText (num (proc.effectiveBpm()), false); bpmEdit.setBounds (bpmBox.reduced (3).withTrimmedBottom (14)); bpmEdit.setVisible (true); bpmEdit.grabKeyboardFocus(); bpmEdit.selectAll();
}
void Editor::setManualBpmValue (double v)
{
    proc.setManualTempo (v); console.repaint();
}
void Editor::setBpmManual (bool on) { if (on && proc.manualBpm <= 0) proc.manualBpm = proc.effectiveBpm(); proc.bpmManual.store (on); console.repaint(); }
void Editor::wheelForTests (float dx, float dy)
{
    juce::MouseWheelDetails w { dx, dy, false, true, false }; const auto p = wave.getLocalBounds().getCentre().toFloat(); const auto now = juce::Time::getCurrentTime();
    wave.mouseWheelMove ({ juce::Desktop::getInstance().getMainMouseSource(), p, {}, 0, 0, 0, 0, 0, &wave, &wave, now, p, now, 1, false }, w);
}

//==============================================================================
void Editor::updateStatus()
{
    auto& tl = proc.timeline; const bool cap = tl.captureOn.load(), run = tl.uiPlaying.load(), aud = tl.isAuditioning();
    juce::String s; auto c = art::green;
    if (saidFor > 0) s = said;
    else if (aud) s = "PLAYING";
    else if (! cap) { s = "PAUSED"; c = art::red; }
    else if (run) s = "LISTENING";
    else if (tl.getMaxPos() <= 0) { s = "PRESS PLAY IN FL"; c = juce::Colour (0xffffb52e); }
    else s = "AUDIO READY";
    if (s != status.label || c != status.led) { status.label = s; status.led = c; status.repaint(); }
    playL.lit = aud || (proc.hostCanTransport.load() && run);
    if (capture.getToggleState() != cap || capture.getButtonText().isEmpty()) { capture.setToggleState (cap, juce::dontSendNotification); capture.setButtonText (cap ? "EN VIVO" : "PAUSA"); }
    if (console.isVisible())
    {
        play.getProperties().set ("icon", aud ? "stop" : "play"); if (const juce::String t = aud ? "STOP" : "PLAY"; play.getButtonText() != t) play.setButtonText (t);
        grid.setButtonText (juce::String ("GRID ") + gridName (gridIndex)); presetName.setButtonText (fxName (libraryKey));
        undoB.setEnabled (tl.canUndo()); redoB.setEnabled (tl.canRedo());
    }
    undoL.setEnabled (tl.canUndo()); redoL.setEnabled (tl.canRedo());
}

void Editor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001; const float dt = lastFrameMs > 0 ? (float) juce::jlimit (0.005, 0.1, now - lastFrameMs) : 0.033f; lastFrameMs = now;
    auto& tl = proc.timeline;
    const bool live = tl.uiPlaying.load() || proc.recorder.isRecording() || tl.isAuditioning() || wave.anim < 1 || wave.drag != WaveView::Drag::none;
    ++frameCount; if (! live && (frameCount & 1)) { return; }              // en reposo, la mitad de cuadros: la luz solo respira
    frame (live ? dt : dt * 2);
}

void Editor::frame (float dt)
{
    auto& tl = proc.timeline; clock += dt; if (saidFor > 0) saidFor -= dt;
    if (! livePanel.isVisible())
    {
        const float raw = juce::jmin (1.0f, proc.outPeak.exchange (0.0f)); liveLevel = raw > liveLevel ? raw : liveLevel * 0.80f + raw * 0.20f;
        if (! (tl.uiPlaying.load() || tl.isAuditioning()) && raw < 0.0005f) liveLevel *= 0.7f;
        proc.inPeak.store (0.0f);
    }
    updateStatus();
    if (livePanel.isVisible()) return;
    wave.tick (clock, dt); strip.tick (clock);
    for (auto* l : lamps) l->tick (clock, dt, liveLevel * 0.6f);
    shelf.tick (dt);
    intensity.tick (dt, liveLevel); fxPanel.tick (dt); smartBpm.tick (dt); fxChain.tick (dt, liveLevel);
    for (int i = 0; i < 2; ++i)
    {
        const float a = 0.10f + 0.07f * (float) std::sin (clock * 1.1 + i * 2.1) + 0.75f * liveLevel;
        if (std::abs (a - edgeAlpha[i]) > 0.035f) { edgeAlpha[i] = a; edges[i].repaint(); }
    }
    // panel que entra o sale
    bool mv = false;
    for (auto [v, on] : { std::pair<float*, bool> (&consoleT, consoleOpen), { &libraryT, libraryOpen } })
        if (const float tgt = on ? 1.0f : 0.0f; ! juce::exactlyEqual (*v, tgt)) { *v = juce::jlimit (0.0f, 1.0f, *v + (on ? dt : -dt) * 5.0f); mv = true; }
    if (mv) placePanels();
    if (library.isVisible()) library.tick (dt);

}

//==============================================================================
// Solo para las capturas de trabajo: el catalogo completo de la maqueta, aunque a algunos les falte el motor
void Editor::previewCatalogueForTests()
{
    static const char* all[][2] = { { "seq", "EFFECTRIX" }, { "stretch", "TIME STRETCH" }, { "rec", "INSTANT REC" }, { "rhythm", "RHYTHM FX" }, { "funky", "FUNKY FILTER" }, { "riser", "RISER" }, { "freeze", "FREEZE" }, { "angel", "ANGEL" }, { "slice", "SLICE" },
        { "abyss", "ABYSS" }, { "twin", "TWIN" }, { "trail", "TRAIL" }, { "tremolo", "TREMOLO" }, { "revtrem", "REVERB +TREMOLO" }, { "deepvox", "DEEP VOX" }, { "chop", "CHOP" }, { "highvox", "HIGH VOX" }, { "hall", "HALL" }, { "gate", "GATE" }, { "pan", "PAN" },
        { "warp", "WARP" }, { "aura", "AURA" }, { "shift", "SHIFT" }, { "bend", "BEND" }, { "lift", "LIFT" }, { "halo", "HALO" }, { "space", "SPACE" } };
    for (auto& a : all) if (fx::findCard (a[0]) == nullptr) shelf.add (std::make_unique<FxTile> (a[0], a[1]));
    std::stable_sort (shelf.tiles.begin(), shelf.tiles.end(), [] (auto& a, auto& b) { auto k = [] (const juce::String& id) { const int i = order.indexOf (id); return i < 0 ? 999 : i; }; return k (a->id) < k (b->id); });
    shelf.resized();
}

void Editor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setBounds (0, 0, baseW, baseH); content.setTransform (juce::AffineTransform::scale (s)); intro.setBounds (getLocalBounds());
    edges[0].setBounds (art::lampArea (art::Lamp::edgeGreen).toNearestInt()); edges[1].setBounds (art::lampArea (art::Lamp::edgePink).toNearestInt());
    wave.setBounds (146, 110, 1202, 190); strip.setBounds (146, 283, 1202, 66); gridSwitch.setBounds (800, 60, 150, 33); voiceChip.setBounds (1217, 47, 84, 33);
    status.setBounds (640, 57, 158, 38); scratches.setBounds (content.getLocalBounds());
    libraryB.setBounds (art::lampArea (art::Lamp::bars).toNearestInt()); gearB.setBounds (art::lampArea (art::Lamp::gear).toNearestInt());
    selectB.setBounds (art::lampArea (art::Lamp::select).toNearestInt()); applyB.setBounds (art::lampArea (art::Lamp::apply).toNearestInt()); starB.setBounds (art::lampArea (art::Lamp::star).toNearestInt());
    undoL.setBounds (610, 836, 100, 50); redoL.setBounds (808, 836, 100, 50);
    playL.setBounds (juce::Rectangle<int> (102, 102).withCentre ({ 1396, 84 }));
    zoomInL.setBounds (44, 106, 42, 98); zoomOutL.setBounds (42, 232, 40, 96);
    shelf.setBounds (tilesArea); fxPanel.setBounds (panelArea); smartBpm.setBounds (bpmArea); fxChain.setBounds (chainArea);

    // consola (coordenadas propias)
    int x = 16; auto put = [&x] (juce::Component& c, int w, int gap = 4) { c.setBounds (x, 12, w, 38); x += w + gap; };
    for (auto& t : tools) put (t, 40, 2); x += 8; put (undoB, 40, 2); put (redoB, 40, 10); put (clear, 104, 8); put (grid, 104, 8); put (play, 86); put (loop, 104, 8); put (zoomOut, 36, 2); put (zoomIn, 36, 2); put (zoomFit, 58, 8); put (toDaw, 104);
    for (int i = 0; i < 3; ++i) modes[(size_t) i].setBounds (18 + i * 92, 148, 88, 34);
    for (int i = 0; i < 3; ++i) knobs[(size_t) i].setBounds (318 + i * 122, 62, 104, 104);
    for (int i = 0; i < 8; ++i) steps[(size_t) i].setBounds (700 + i * 32, 84, 28, 62);
    allSteps.setBounds (700, 152, 252, 32);
    capture.setBounds (16, 198, 104, 36); liveB.setBounds (124, 198, 124, 36);
    bpmBox = { 256, 196, 92, 42 }; sigBox = { 354, 196, 74, 42 };
    presetPrev.setBounds (440, 198, 38, 36); presetName.setBounds (482, 198, 300, 36); presetNext.setBounds (786, 198, 38, 36); presetFav.setBounds (830, 198, 42, 36);

    livePanel.setBounds (120, 40, 1236, 758);
    backFromLive.setBounds (livePanel.getWidth() / 2 - 120, 16, 240, 42);
    if (liveEditor != nullptr) liveEditor->setBounds (juce::Rectangle<int> (1040, 680).withCentre ({ livePanel.getWidth() / 2, 64 + 344 }));
    placePanels();
}

void Editor::paint (juce::Graphics& g)
{
    // la carcasa se escala una sola vez por tamano; despues cada cuadro es una copia directa
    const float ps = g.getInternalContext().getPhysicalPixelScaleFactor(); const int w = juce::roundToInt ((float) getWidth() * ps), h = juce::roundToInt ((float) getHeight() * ps);
    if (plate.getWidth() != w || plate.getHeight() != h)
    {
        plate = art::plate (w, h); juce::Graphics pg (plate);
        pg.addTransform (juce::AffineTransform::scale ((float) w / (float) baseW)); pg.setColour (art::dim.withAlpha (0.8f)); pg.setFont (lab (13.0f, false, 0.03f));
        pg.drawText (juce::String ("v") + INSANE_VERSION, 1100, 905, 200, 14, juce::Justification::centred);
    }
    g.drawImageTransformed (plate, juce::AffineTransform::scale ((float) getWidth() / (float) w, (float) getHeight() / (float) h));
}

void Editor::paintConsole (juce::Graphics& g)
{
    const auto R = console.getLocalBounds().toFloat().reduced (3); art::glass (g, R, 22, art::lime);
    { juce::Path p; p.addRoundedRectangle (R.reduced (1), 21); juce::ColourGradient e (art::lime, R.getX(), R.getY(), art::magenta, R.getRight(), R.getBottom(), false); g.setGradientFill (e); g.strokePath (p, juce::PathStrokeType (1.8f)); }
    const bool pr = currentFx == "preset"; auto* c = fx::findCard (currentFx); const auto col = art::fxColours (currentFx).a;
    g.setColour (art::lineC.withAlpha (0.6f)); g.fillRect (14, 56, getWidth() > 0 ? console.getWidth() - 28 : 0, 1); g.fillRect (14, 191, console.getWidth() - 28, 1);
    g.setFont (lab (27.0f)); art::neonText (g, pr ? fxName (libraryKey) : juce::String (c->name), { 20, 62, 280, 30 }, col.brighter (0.3f), juce::Justification::centredLeft, 0.6f);
    g.setColour (art::dim); g.setFont (lab (15.0f, false, 0.01f));
    auto* p = proc.presets.find (libraryKey);
    g.drawFittedText (pr ? (p != nullptr ? p->autoDescription() : juce::String()) : juce::String::fromUTF8 (c->desc), 20, 92, 282, 52, juce::Justification::topLeft, 3, 0.95f);
    for (int i = 0; i < 3; ++i)
    {
        if (! knobs[(size_t) i].isVisible()) continue;
        const auto b = knobs[(size_t) i].getBounds(); const float v = (float) knobs[(size_t) i].getValue();
        g.setColour (art::text.withAlpha (0.85f)); g.setFont (lab (14.5f)); g.drawText (pr ? (i == 0 ? "INTENSIDAD" : "MIX") : c->knob[i], b.getX() - 10, b.getBottom() - 7, b.getWidth() + 20, 16, juce::Justification::centred);
        g.setColour (col.brighter (0.3f)); g.setFont (lab (15.0f, false)); g.drawText (pr ? juce::String (juce::roundToInt (v * 100)) + "%" : fx::knobText (currentFx, i, v, proc.effectiveBpm()), b.getX(), b.getBottom() + 8, b.getWidth(), 16, juce::Justification::centred);
    }
    g.setColour (art::dim); g.setFont (lab (14.5f));
    int same = 0; for (auto& r : proc.timeline.getRegions()) if (! r.layers.empty() && r.layers[0].presetKey == (pr ? libraryKey : "fx:" + currentFx)) ++same;
    const juce::String what = editTarget() != 0 ? "EDITANDO LA ZONA ELEGIDA" : same > 0 ? "EDITANDO LAS " + juce::String (same) + " ZONAS" : "PARA LA PROXIMA ZONA";
    g.setColour (editTarget() != 0 ? art::lime : art::dim); g.drawText (what, 700, 62, 262, 18, juce::Justification::centredLeft);
    if (pr || ! c->usesSteps) { g.setColour (art::faint); g.setFont (lab (15.0f, false)); g.drawText ("Este efecto no usa pasos.", 700, 104, 262, 20, juce::Justification::centredLeft); }
    // BPM y compas
    auto box = [&] (juce::Rectangle<int> r, const juce::String& v) { auto f = r.toFloat(); g.setColour (juce::Colour (0xff060508)); g.fillRoundedRectangle (f, 8); g.setColour (art::lineC); g.drawRoundedRectangle (f.reduced (0.5f), 8, 1.1f);
        g.setColour (art::lime); g.setFont (lab (20.0f)); g.drawText (v, r.withTrimmedBottom (15).translated (0, 2), juce::Justification::centred); };
    const bool host = proc.hostBpm.load() > 0, man = proc.bpmManual.load() || ! host;
    box (bpmBox, num (proc.effectiveBpm())); box (sigBox, juce::String (proc.sigNum.load()) + "/" + juce::String (proc.sigDen.load()));
    g.setFont (lab (12.5f)); auto b = bpmBox.withTop (bpmBox.getBottom() - 15).translated (0, -2);
    g.setColour (man ? art::faint : art::lime); g.drawText ("BPM FL", b.removeFromLeft (52), juce::Justification::centred); g.setColour (man ? art::pink : art::faint); g.drawText ("MAN", b, juce::Justification::centred);
    g.setColour (art::faint); g.drawText ("COMPAS", sigBox.withTop (sigBox.getBottom() - 15).translated (0, -2), juce::Justification::centred);
}
