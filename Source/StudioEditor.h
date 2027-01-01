#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "FxRender.h"
#include "InsaneArt.h"
#include "HeatWave.h"
#include "Library.h"
#include "Panels.h"
#include "FlexPanel.h"
#include "KeyMap.h"

class LastBarFXEditor;

//==============================================================================
// INSANE: el aparato. La pantalla es la maqueta de chaddy hecha realidad.
//
//  carcasa fotografica (art::shell) + partes vivas encima, en coordenadas de la maqueta (1536 x 1024):
//    letrero de estado (toca = escuchar / pausa)        [consola]  [ajustes]   (PLAY = boton redondo)
//    WaveView   la voz como onda de calor; aqui se dibujan, mueven y cortan las zonas
//    StripView  la cancion entera y la caja de compases elegidos (o la zona elegida), con sus asas
//    FxTile     todos los efectos a la vista: primero los de la maqueta, luego el resto (clic derecho = ajustes)
//    FxPanel    FX CURVE, KNOBS, STEPS y la grabadora · SmartBpm · FxChain (Panels.h)
//    Macro      INTENSITY al lado de la biblioteca
//    SELECT BARS · (deshacer) · estrella = todos los finales de frase · (rehacer) · APPLY FX
//    Library    la biblioteca de presets (icono de barras, o la casilla PRESET)
//    Console    ajustes completos del efecto: modos, sus 3 perillas, pasos, herramientas, BPM... (engranaje)
//==============================================================================
namespace insane
{
    enum class Tool { draw, erase, split, hand };

    struct Look : public juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
        void drawCornerResizer (juce::Graphics&, int w, int h, bool over, bool dragging) override;
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    };

    class Editor;

    // Brillo espectral de la voz capturada, por bloque de 256 muestras (0 grave .. 1 aguda).
    // Solo se recalculan los bloques cuyo pico cambio.
    class VoiceMap
    {
    public:
        float bright (const Timeline&, int block);
    private:
        std::vector<juce::uint8> sig, val;
    };

    class WaveView : public juce::Component
    {
        friend class Editor;
        friend class StripView;
    public:
        WaveView (LastBarFXProcessor&, Editor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseMagnify (const juce::MouseEvent&, float scale) override;
        void zoomAt (double atSample, double factor);
        void zoomStep (int dir);
        void focusOn (double a, double b);       // lleva la vista a ese tramo con una transicion suave
        void tick (double t, float dt);

        juce::Rectangle<float> ruler() const    { return getLocalBounds().toFloat().removeFromTop (30.0f).reduced (14.0f, 0); }
        juce::Rectangle<float> waveArea() const { return getLocalBounds().toFloat().reduced (14.0f, 0).withTrimmedTop (8.0f).withTrimmedBottom (6.0f); }
        double xToS (float x) const;
        float sToX (double s) const;
        juce::int64 snap (juce::int64 s, int dir = 0) const;     // LIBRE: no toca nada. Con rejilla: 0 la linea mas cercana, -1 la de antes, +1 la de despues
        bool draggingSelection() const { return drag == Drag::bars || drag == Drag::add || drag == Drag::selLeft || drag == Drag::selRight; }
        int selEdgeAt (float x, int* part = nullptr) const;  // 1 / 2 = borde izquierdo / derecho de un tramo elegido
        void showAll();
        bool userZoomed = false;
        juce::int64 cursor = 0;                 // donde empieza PLAY (clic en la regla)
        juce::String hint;

    private:
        int zoneAt (juce::Point<float>) const;
        int endingAt (juce::Point<float>) const;
        void ensureView();
        void fillColumns();
        void paintZones (juce::Graphics&);

        LastBarFXProcessor& proc;
        Editor& ed;
        HeatWave heat;
        VoiceMap map;
        juce::Image heatImage;
        std::vector<float> mix; juce::AudioBuffer<float> closeUp; juce::int64 closeFrom = 0; juce::uint32 mixVer = 0, dnaVer = 0;      // lo que suena con los efectos puestos
        float heardSample (juce::int64) const;
        void styleColumns (double spp);
        void paintFragments (juce::Graphics&);
        double v0 = 0, v1 = 0, a0 = 0, a1 = 0, anim = 1;    // vista y destino de la transicion
        double f0 = 0, f1 = 0;
        bool hasView = false;
        float displayGain = 1.0f, brLo = 0, brHi = 1, level = 0, prevLevel = 0, flash = 0;
        juce::uint32 gainVersion = 0xffffffffu, colsVersion = 0xffffffffu;
        double colsV0 = -1, colsV1 = -1, lastT = 0;
        enum class Drag { none, create, bars, erase, moveZone, startEdge, endEdge, ruler, selLeft, selRight, add } drag = Drag::none;
        juce::int64 dragA = 0, dragB = 0, moveOrigS = 0, moveOrigE = 0;
        int dragZone = 0, dragPart = 0, heatH = 0;
        bool undoPushed = false;
        juce::Point<float> hover { -1, -1 };
    };

    // La linea de tiempo entera con la caja de seleccion
    class StripView : public juce::Component
    {
    public:
        StripView (LastBarFXProcessor&, Editor&, WaveView&);
        void paint (juce::Graphics&) override;
        bool hitTest (int x, int y) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { wave.mouseWheelMove (e.getEventRelativeTo (&wave), w); }
        void tick (double t);
        double total() const;
    private:
        friend class Editor;
        static constexpr float x0 = 14.0f, x1 = 1188.0f, yTop = 22.0f, yBot = 62.0f;    // relativas al componente
        float sToX (double s) const { return x0 + (float) (s / total()) * (x1 - x0); }
        double xToS (float x) const { return juce::jlimit (0.0, total(), (double) (x - x0) / (x1 - x0) * total()); }
        bool box (double& a, double& b) const;
        void rebuild();
        LastBarFXProcessor& proc; Editor& ed; WaveView& wave; VoiceMap map;
        juce::Image cache; juce::uint32 cacheVersion = 0xffffffffu; double cacheTotal = -1, cacheBar = -1, cacheT = -10;
        enum class Drag { none, left, right, move, create, pan, add } drag = Drag::none;
        double dragS = 0, origA = 0, origB = 0; std::vector<SelRange> origParts; juce::int64 addA = 0, addB = 0; bool undoPushed = false; float pulse = 0, hoverH = 0; int overHandle = 0;
    };

    // Boton-luz de la carcasa: el dibujo ya esta en la foto, aqui solo se encienden sus estados
    class LampButton : public juce::Button
    {
    public:
        enum class Kind { bars, gear, select, apply, star, undo, redo, play, zoomIn, zoomOut, status };
        LampButton (Kind k) : juce::Button ({}), kind (k) { setWantsKeyboardFocus (false); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        bool tick (double t, float dt, float live);
        bool lit = false; juce::String label; juce::Colour led { art::green }; float pulse = 0;
        bool hitTest (int x, int y) override;
        const Kind kind;
    private:
        float over01 = 0, down01 = 0, lit01 = 0, breath = 0, shown = -1;
    };

    // Casilla de un efecto: marco de la maqueta + su icono + su nombre. Hay una por cada tarjeta de fx::cards() (y PRESET)
    class FxTile : public juce::Button
    {
    public:
        FxTile (const juce::String& fx, const juce::String& n) : juce::Button (n), id (fx), name (n) { setWantsKeyboardFocus (false); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; } juce::Button::mouseDown (e); }
        bool tick (float dt);
        static constexpr int margin = 22;                 // aire para el resplandor
        bool hitTest (int x, int y) override { return getLocalBounds().reduced (margin - 2).contains (x, y); }
        std::function<void()> onMenu;
        const juce::String id, name; bool on = false; int zones = 0; float pop = 0;
    private:
        float on01 = 0, over01 = 0, down01 = 0;
    };

    // Las dos filas de casillas. Se ven 16 por fila; si hay mas efectos, la franja se desliza (rueda, dos dedos o las flechas de los cantos)
    class Shelf : public juce::Component
    {
    public:
        Shelf();
        void add (std::unique_ptr<FxTile>);
        void resized() override { layout(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool tick (float dt);
        void reveal (const juce::String& id);
        void setBackdrop (const juce::Image& plate) { for (auto& e : edges) { e.back = &plate; e.cover = {}; } }   // las casillas se desvanecen sobre la propia carcasa
        void slide (int dir) { target = juce::jlimit (0.0f, maxScroll(), snapped (target) + (float) dir * pitch * 8.0f); }
        int hiddenForTests (int side) const { return edges[side].isVisible() ? edges[side].more : 0; }
        void jumpForTests (float x) { target = pos = juce::jlimit (0.0f, maxScroll(), x); layout(); }
        float maxScroll() const { return juce::jmax (0.0f, span - (float) getWidth() + 2 * pad); }
        std::vector<std::unique_ptr<FxTile>> tiles;
    private:
        static constexpr float pad = 28.0f, tileW = 68.0f, tileH = 82.0f, pitch = 77.27f, rowPitch = 95.0f;     // las medidas de la maqueta
        static float snapped (float x) { return std::round (x / pitch) * pitch; }
        float wheel = 0; double wheelT = 0;
        struct Edge : public juce::Component { const juce::Image* back = nullptr; juce::Image cover; void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { if (click) click(); } void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); } bool right = false; int more = 0; float glow = 1; std::function<void()> click; };
        void layout();
        juce::Component row; Edge edges[2]; double blink = 0; void countHidden(); float pos = 0, target = 0, span = 0;
    };

    // El letrero INSANE falla de vez en cuando, como un neon con mal contacto: uno o dos bajones suaves y otra vez quieto un buen rato
    struct LogoFlicker
    {
        float dim = 0;                                         // 0 = encendido
        bool active() const { return t >= 0; }
        bool tick (float dt)                                   // true = hay que repintar
        {
            if (t < 0) { if ((wait -= dt) > 0) return false; t = 0; kind = rnd.nextInt (4); }
            t += dt; const float was = dim; dim = shape (kind, t); if (t > 1.4f) { t = -1; dim = 0; wait = 9.0f + 15.0f * rnd.nextFloat(); }
            return ! juce::approximatelyEqual (was, dim);
        }
        void start (int k) { t = 0; kind = k; }
        static float shape (int kind, float t)
        {
            auto dip = [t] (float at, float down, float hold, float up, float depth) { const float q = t - at; return depth * (q <= 0 ? 0.0f : q < down ? q / down : q < down + hold ? 1.0f : juce::jmax (0.0f, 1 - (q - down - hold) / up)); };
            if (kind == 0) return dip (0, 0.07f, 0.28f, 0.55f, 0.95f);                                               // se va y vuelve
            if (kind == 1) return dip (0, 0.08f, 0.04f, 0.35f, 0.55f);                                               // un solo bajon
            return juce::jmax (dip (0, 0.07f, 0.06f, 0.22f, 0.7f), dip (0.5f, 0.07f, 0.12f, 0.5f, kind == 2 ? 0.9f : 0.45f));      // dos: nunca mas, para que no canse la vista
        }
    private:
        juce::Random rnd; float t = -1, wait = 5.0f; int kind = 0;
    };

    // INTENSITY / MIX / SPEED: el cuerpo es la foto; el arco de neon, la marca y el valor son vivos
    class Macro : public juce::Slider
    {
    public:
        Macro();
        void paint (juce::Graphics&) override;
        bool tick (float dt, float live);
        juce::Colour core { art::lime }, halo { art::green }; juce::String valueText, label;
    private:
        float shown = 0.5f, hot = 0, lv = 0;
    };

    class DragButton : public juce::TextButton
    {
    public:
        using juce::TextButton::TextButton;
        std::function<void()> onDragOut;
        void mouseDrag (const juce::MouseEvent& e) override { if (! dragging && e.getDistanceFromDragStart() > 6) { dragging = true; if (onDragOut) onDragOut(); } }
        void mouseUp (const juce::MouseEvent& e) override { const bool was = dragging; dragging = false; if (! was) juce::TextButton::mouseUp (e); else setState (buttonNormal); }
    private:
        bool dragging = false;
    };

    // Encendido del aparato al abrir: solo dibujo, el audio no se toca
    class Intro : public juce::Component
    {
    public:
        Intro();
        void start();
        void skip();
        bool isRunning() const { return running; }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { skip(); }
        bool keyPressed (const juce::KeyPress&) override { skip(); return true; }
        void setTimeForTests (double t) { fixedT = t; running = true; setVisible (true); repaint(); }
        std::function<void()> onFinished;
        static constexpr double length = 2.8;
    private:
        void frame();
        double now() const;
        double t0 = 0, skipAt = -1, fixedT = -1; bool running = false;
        std::unique_ptr<juce::VBlankAttachment> vblank;
    };

    struct Painted : public juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        std::function<void (const juce::MouseEvent&)> down, drag, up, dbl; std::function<void (const juce::MouseEvent&, const juce::MouseWheelDetails&)> wheel;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
        void mouseDown (const juce::MouseEvent& e) override { if (down) down (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (drag) drag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (up) up (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (dbl) dbl (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (wheel) wheel (e, w); }
    };

    #define INSANE_LAYOUTS 1
    // Diseno de la pantalla: cuantas filas de efectos se ven y que tan grande es la curva. La onda se queda con lo que sobra.
    struct Layout
    {
        int rows = 2; float curve = 1;                    // 0..2 filas; 1..1.63 veces
        static constexpr float maxCurve = 1.63f;
        bool operator== (const Layout& o) const { return rows == o.rows && std::abs (curve - o.curve) < 0.001f; }
        static Layout fit (int rows, float curve);        // lo mas parecido que cabe (la onda nunca baja de su minimo)
        bool showsBpm() const { return curve < 1.001f; }  // la curva grande ocupa primero el sitio del BPM y luego el de la cadena
        bool showsChain() const { return curve < 1.395f; }
        int shelfH() const { return rows * 96; }
        int curveY() const { return 800 - juce::roundToInt (250.0f * curve); }
        int shelfY() const { return curveY() - 8 - shelfH(); }
        juce::String toString() const { return juce::String (rows) + "," + juce::String (curve, 3); }
        static Layout fromString (const juce::String& s) { return s.isEmpty() ? Layout() : fit (s.upToFirstOccurrenceOf (",", false, false).getIntValue(), s.fromFirstOccurrenceOf (",", false, false).getFloatValue()); }
    };

    class Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public PanelHost, private juce::Timer
    {
    public:
        explicit Editor (LastBarFXProcessor&);
        ~Editor() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        static constexpr int baseW = art::baseW, baseH = art::baseH;

        Tool tool = Tool::draw;
        bool barsMode = false;                            // SELECT BARS encendido
        juce::String currentFx = "reverb";
        int selected = 0;                                 // zona elegida
        juce::int64 selA = 0, selB = 0;                   // compases elegidos (selB > selA = hay seleccion)
        bool hasBars() const { return selB > selA; }
        void setBars (juce::int64 a, juce::int64 b);
        // Varios tramos a la vez: la lista vive en timeline.selection. selA / selB son su principio y su final (con un solo tramo, el tramo)
        const std::vector<SelRange>& parts() const { return proc.timeline.selection.ranges(); }
        void syncSelection();                             // tras cambiar timeline.selection
        void addPart (juce::int64 a, juce::int64 b);      // Cmd + arrastrar
        void togglePart (juce::int64 at);                 // Cmd + clic: pone o quita el paso, la zona o el tramo de ahi
        void dragPartEdge (int part, bool left, juce::int64 to);
        std::vector<int> group() const;                   // con varios tramos elegidos: sus zonas que tienen el efecto encendido
        void clearBars();
        // Rejilla: siempre arranca LIBRE (no se guarda con el proyecto). 0 libre, 1 = 1/1 (compas) ... 7 = 1/64
        int gridIndex = 0, lastGrid = 3;
        static const char* gridName (int i) { static const char* n[] = { "FREE", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" }; return n[juce::jlimit (0, 7, i)]; }
        void setVoice (int kind);                         // a lo elegido; sin nada elegido, a toda la pista
        int shownVoice() const;
        static juce::Colour voiceColour (int kind); static const char* voiceName (int kind);
        void setGrid (int index);
        juce::int64 minSelection() const { return (juce::int64) (gridIndex > 0 ? gridSamples() : 0.01 * juce::jmax (1.0, proc.timeline.getSampleRate())); }
        double gridSamples() const;                       // lo que mide un paso de la rejilla (0 = libre)
        double gridOffset() const;                        // donde cae el compas 1
        juce::String exactText (double a, double b) const;
        double barSamples() const;
        double beatSamples() const;
        juce::String barsText (double a, double b) const;
        FxLayer layerForNewZone() const;
        void selectZone (int id);
        void setBarsMode (bool);
        void say (const juce::String& s) { said = s; saidFor = 1.8f; }
        float liveLevel = 0;                              // nivel real de salida, 0..1
        juce::String libraryKey;
        int editTarget() const;
        void zonesChanged();
        juce::Colour fxColour (const juce::String& key) const;
        juce::String fxName (const juce::String& key) const;
        void applyFx();                                   // APPLY FX
        void autoEndings();                               // estrella: todos los finales de frase

        // para las pruebas y las capturas automaticas
        int getSelectedForTests() const { return selected; }
        void openLibraryForTests (bool on) { setLibrary (on); libraryT = on ? 1.0f : 0.0f; placePanels(); }
        Library& getLibraryForTests() { return library; }
        void tickForTests() { frame (1.0f / 30.0f); } void flickerForTests (int kind, float t) { flicker.start (kind); flicker.tick (t); logoDim.repaint(); }
        void previewCatalogueForTests();
        Shelf& getShelfForTests() { return shelf; }
        void setFxForTests (const juce::String& id) { selectFx (id); }
        void setLiveForTests (bool on) { setLive (on); }
        void openConsoleForTests (bool on) { setConsole (on); consoleT = on ? 1.0f : 0.0f; placePanels(); }
        FxPanel& getPanelForTests() { return fxPanel; } SmartBpm& getBpmForTests() { return smartBpm; } FxChain& getChainForTests() { return fxChain; }
        double viewSpanForTests() const { return wave.v1 - wave.v0; }
        double viewStartForTests() const { return wave.v0; }
        void wheelForTests (float dx, float dy);
        juce::Range<juce::int64> dragForTests (bool onWave, double from, double to, int mods = juce::ModifierKeys::leftButtonModifier);      // arrastre de raton de verdad; devuelve donde cayo el raton
        void zoomStepForTests (int d) { wave.zoomStep (d); }
        void clearBarsForTests() { clearBars(); }
        void showAllForTests() { wave.showAll(); }
        void skipIntroForTests() { intro.skip(); intro.setVisible (false); }
        void showIntroAtForTests (double t) { intro.setTimeForTests (t); }
        void setBpmManual (bool on);
        void openFlex (bool on, int tab = -1);
        FlexPanel& getFlexForTests() { return flex; } bool flexOpenForTests() const { return flexOpen; }
        void setLayout (Layout, bool keep = true);        // keep = recordarlo en esta computadora
        Layout getLayout() const { return layout; }
        juce::StringPairArray savedLayouts() const; void saveLayout (const juce::String& name); void removeLayout (const juce::String& name);
        juce::Component& splitterForTests (int i) { return splitters[i]; } WaveView& waveForTests() { return wave; }
        KeyMap& keysForTests() { return keys; }
        bool run (const juce::String& command);           // los comandos de KeyMap: lo mismo que su boton

        //==== PanelHost ====
        LastBarFXProcessor& processor() override { return proc; }
        int hostZone() const override { return selected; }
        int hostLayer() const override;
        FxLayer hostShown() const override { return shownNew(); }
        void hostBegin() override { if (editTarget() != 0 || ! group().empty()) proc.timeline.pushUndo(); }
        void hostChange (const std::function<void (FxLayer&)>& f) override { applyToTargets (f); loadPanel(); }
        void hostSelectLayer (int index) override;
        juce::Range<double> hostRange() const override;
        juce::Range<double> hostBars() const override { return hasBars() ? juce::Range<double> ((double) selA, (double) selB) : juce::Range<double>(); }
        double hostSnap (double s) const override { const double q = gridSamples(), o = gridOffset(); return q > 1 ? std::round ((s - o) / q) * q + o : s; }
        double hostBar() const override { return barSamples(); }
        juce::int64 hostCursor() const override { return wave.cursor; }
        void hostSay (const juce::String& m) override { say (m); }
        juce::String hostName (const juce::String& key) const override { return fxName (key); }
        void hostChainMenu (juce::Component&) override;

    private:
        friend class WaveView; friend class StripView;
        void timerCallback() override;
        void frame (float dt);
        void paintConsole (juce::Graphics&);
        void selectFx (const juce::String& id);
        void loadPanel();
        void knobChanged (int k);
        void intensityChanged();
        juce::String intensityId() const;                  // la perilla de fuerza del efecto (la que se ve junto a la biblioteca)
        void saveChain();
        void loadChain (const juce::String& key);
        void exportFiles (int what);
        FxLayer shownNew() const;
        void modeClicked (int m);
        void stepClicked (int k);
        void applyToTargets (const std::function<void (FxLayer&)>& change);
        FxLayer& defaults (const juce::String& id);
        const FxLayer* shownLayer() const;
        void showMenu();
        void setLibrary (bool on);
        void exportDrag();
        juce::File exportAudio (const juce::File& dir);
        void setLive (bool on);
        void setConsole (bool on);
        void placePanels();
        void togglePlay();
        void toggleCapture();
        void setTool (Tool);
        void presetStep (int delta);
        void choosePreset (const juce::String& key);
        void refreshFavStar();
        void setManualBpmValue (double v);
        void updateStatus();
        int introMode() const;
        void setIntroMode (int m);
        void bpmDown (const juce::MouseEvent&); void bpmDouble (const juce::MouseEvent&);

        LastBarFXProcessor& proc;
        Look look;
        juce::TooltipWindow tips { this, 650 };
        // el borde entre la onda y los efectos, y el de arriba de la curva: se arrastran para repartir la pantalla
        struct Splitter : public juce::Component, public juce::SettableTooltipClient
        {
            void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
            void mouseDoubleClick (const juce::MouseEvent&) override { ed->setLayout ({}); } void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
            Editor* ed = nullptr; int index = 0; Layout from; float y0 = 0;
        };
        Splitter splitters[2]; Layout layout, shown;      // el elegido, y el que se ve (con la biblioteca o la consola abiertas, el normal)
        void arrange(); void drawDeck (juce::Graphics&, float scale) const;
        juce::Image plateBase;                            // la carcasa sola
        juce::Image plate;                                // carcasa al tamano exacto de la pantalla
        float plateScale = 0;

        Painted content, edges[2], livePanel, scratches, logoDim; LogoFlicker flicker;
        float edgeAlpha[2] { -1, -1 };
        WaveView wave;
        StripView strip;
        struct GridSwitch : public juce::Component, public juce::SettableTooltipClient      // FREE | 1/4
        {
            explicit GridSwitch (Editor& e) : ed (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTitle ("GRID"); }
            void paint (juce::Graphics&) override;
            void mouseDown (const juce::MouseEvent&) override;
            void showMenu();
            Editor& ed;
        } gridSwitch { *this };
        struct VoiceChip : public juce::Component, public juce::SettableTooltipClient      // VOICE DNA
        {
            explicit VoiceChip (Editor& e) : ed (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTitle ("VOICE"); }
            void paint (juce::Graphics&) override;
            void mouseDown (const juce::MouseEvent&) override;
            Editor& ed;
        } voiceChip { *this };
        LampButton status { LampButton::Kind::status }, libraryB { LampButton::Kind::bars }, gearB { LampButton::Kind::gear }, selectB { LampButton::Kind::select },
                   applyB { LampButton::Kind::apply }, starB { LampButton::Kind::star }, undoL { LampButton::Kind::undo }, redoL { LampButton::Kind::redo },
                   playL { LampButton::Kind::play }, zoomInL { LampButton::Kind::zoomIn }, zoomOutL { LampButton::Kind::zoomOut };
        std::vector<LampButton*> lamps;
        Shelf shelf;
        Macro intensity;
        FxPanel fxPanel { *this }; SmartBpm smartBpm { *this }; FxChain fxChain { *this };
        FlexPanel flex { proc }; bool flexOpen = false; KeyMap keys; ZoneClip clip;
        int layerSel = 0;                                 // que efecto de la cadena se esta editando
        std::unique_ptr<juce::AlertWindow> askName;

        Library library; bool libraryOpen = false; float libraryT = 0;

        // consola
        Painted console;
        bool consoleOpen = false; float consoleT = 0;
        std::array<juce::TextButton, 4> tools;
        juce::TextButton zoomOut, zoomIn, zoomFit, capture, clear { "LIMPIAR" }, undoB, redoB, play { "PLAY" }, loop { "REPETIR" }, grid, liveB { "MODO EN VIVO" };
        DragButton toDaw { "A TU DAW" };
        juce::TextButton presetPrev, presetNext, presetName, presetFav;
        std::array<juce::TextButton, 3> modes;
        std::array<juce::Slider, 3> knobs;
        std::array<juce::TextButton, 8> steps;
        juce::TextButton allSteps { "SEGUIDO" };
        juce::Rectangle<int> bpmBox, sigBox;
        juce::TextEditor bpmEdit;

        juce::String said;
        float saidFor = 0;
        bool loading = false, draggingBpm = false;
        double bpmDragStart = 0, clock = 0, lastFrameMs = 0;
        int frameCount = 0;

        Intro intro;
        std::unique_ptr<juce::PropertiesFile> settings;   // ajustes en esta computadora (intro)
        std::unique_ptr<LastBarFXEditor> liveEditor;
        juce::TextButton backFromLive { "VOLVER A LA ONDA" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
    };
}
