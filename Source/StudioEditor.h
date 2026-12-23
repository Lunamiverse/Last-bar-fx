#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "FxRender.h"

class LastBarFXEditor;

//==============================================================================
// LUDDY: dibuja efectos sobre tu voz.
//
//  [luna LUDDY]   [< preset de libreria >]   [AUTO] [BPM] [COMPAS] [menu]
//  [lapiz borrar tijera mano] [EN VIVO]        [LIMPIAR] [<-] [->] [PLAY] [REPETIR] [GRID] [A TU DAW]
//  regla de compases | la voz capturada con las zonas de efecto | mini-mapa
//  pestanas de efecto (con cuantas zonas tiene cada uno)
//  panel del efecto: nombre, que hace, modos, 3 perillas, PASOS
//  PANTALLA: ayuda de lo que tienes debajo del raton
//==============================================================================
namespace luddy
{
    enum class Tool { draw, erase, split, hand };

    // Direccion visual (tokens de diseno). La logica no cambia entre estilos.
    enum class Style { anodized, terminal, lab };
    inline Style style = Style::lab;        // elegida: Signal Lab con las zonas calladas de Terminal

    struct Look : public juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive, bool isHighlighted,
                                bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                                const juce::Drawable* icon, const juce::Colour* textColour) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    class Editor;

    class WaveView : public juce::Component
    {
        friend class Editor;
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
        bool userZoomed = false;
        void tick();

        juce::Rectangle<float> ruler() const   { return getLocalBounds().toFloat().removeFromTop (22.0f); }
        juce::Rectangle<float> waveArea() const { auto r = getLocalBounds().toFloat(); r.removeFromTop (22.0f); r.removeFromBottom (30.0f); return r; }
        juce::Rectangle<float> minimap() const  { return getLocalBounds().toFloat().removeFromBottom (24.0f); }
        double xToS (float x) const;
        float sToX (double s) const;
        juce::int64 snap (juce::int64 s) const;
        void showAll();
        juce::int64 cursor = 0;                 // donde empieza PLAY (clic en la regla)
        juce::String hint;                      // texto para la barra PANTALLA

    private:
        int zoneAt (juce::Point<float>) const;
        int endingAt (juce::Point<float>) const;
        void ensureView();

        LastBarFXProcessor& proc;
        Editor& ed;
        double v0 = 0, v1 = 0;
        bool hasView = false;
        float displayGain = 1.0f;
        juce::uint32 displayGainVersion = 0xffffffffu;
        enum class Drag { none, create, erase, moveZone, startEdge, endEdge, minimap, ruler } drag = Drag::none;
        juce::int64 dragA = 0, dragB = 0, moveOrigS = 0, moveOrigE = 0;
        int dragZone = 0;
        bool undoPushed = false;
        juce::Point<float> hover { -1, -1 };
    };

    class DragButton : public juce::TextButton
    {
    public:
        using juce::TextButton::TextButton;
        std::function<void()> onDragOut;
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging && e.getDistanceFromDragStart() > 6) { dragging = true; if (onDragOut) onDragOut(); }
        }
        void mouseUp (const juce::MouseEvent& e) override { const bool was = dragging; dragging = false; if (! was) juce::TextButton::mouseUp (e); else setState (buttonNormal); }
    private:
        bool dragging = false;
    };

    // Intro de marca al abrir el plugin: solo dibujo en el hilo de mensajes, el audio no se toca.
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
        static constexpr double length = 3.6;
    private:
        void frame();
        double t0 = 0, skipAt = -1, fixedT = -1;
        bool running = false;
        std::unique_ptr<juce::VBlankAttachment> vblank;
        double now() const;
    };

    class Editor : public juce::AudioProcessorEditor,
                   public juce::DragAndDropContainer,
                   private juce::Timer
    {
    public:
        explicit Editor (LastBarFXProcessor&);
        ~Editor() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        static constexpr int baseW = 1000, baseH = 772;

        // usado por la forma de onda
        Tool tool = Tool::draw;
        juce::String currentFx = "reverse";              // pestana activa
        int selected = 0;                                 // zona seleccionada
        int gridIndex = 2;                                // 0 libre, 1 1/16, 2 1/8, 3 1/4, 4 compas
        double barSamples() const;
        double beatSamples() const;
        FxLayer layerForNewZone() const;
        void selectZone (int id);
        int editTarget() const;
        int getSelectedForTests() const { return selected; }
        void zonesChanged();
        juce::Colour fxColour (const juce::String& key) const;
        juce::String fxName (const juce::String& key) const;

        void tickForTests() { timerCallback(); }
        void setFxForTests (const juce::String& id) { selectFx (id); }
        void setLiveForTests (bool on) { setLive (on); }
        void setStyleForTests (int st) { style = (Style) st; repaint(); content.repaint(); wave.repaint(); }
        double viewSpanForTests() const { return wave.v1 - wave.v0; }
        double viewStartForTests() const { return wave.v0; }
        void wheelForTests (float dx, float dy)   // dos dedos del trackpad sobre la onda
        {
            juce::MouseWheelDetails w; w.deltaX = dx; w.deltaY = dy; w.isReversed = false; w.isSmooth = true; w.isInertial = false;
            const auto pos = wave.getLocalBounds().getCentre().toFloat();
            juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                &wave, &wave, juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), 0, false);
            wave.mouseWheelMove (e, w);
        }
        void zoomStepForTests (int d) { wave.zoomStep (d); }
        void skipIntroForTests() { intro.skip(); intro.setVisible (false); }
        void showIntroAtForTests (double t) { intro.setTimeForTests (t); }

    private:
        void timerCallback() override;
        void layout();
        void paintContent (juce::Graphics&);
        void selectFx (const juce::String& id);
        void loadPanel();
        void knobChanged (int k);
        void modeClicked (int m);
        void stepClicked (int k);
        void applyToTargets (const std::function<void (FxLayer&)>& change);
        FxLayer& defaults (const juce::String& id);
        void showMenu();
        void autoEndings();
        void exportDrag();
        juce::File exportAudio (const juce::File& dir);
        void setLive (bool on);
        void presetStep (int delta);
        void choosePreset (const juce::String& key);
        void refreshFavStar();

        LastBarFXProcessor& proc;
        Look look;

        struct Content : public juce::Component
        {
            std::function<void (juce::Graphics&)> painter;
            void paint (juce::Graphics& g) override { if (painter) painter (g); }
        } content;

        WaveView wave;
        std::array<juce::TextButton, 4> tools;
        juce::TextButton zoomOut, zoomIn, zoomFit;
        juce::TextButton capture, clear { "LIMPIAR" }, undoB, redoB, play { "PLAY" }, loop { "REPETIR" }, grid, autoB { "AUTO" }, menuB;
        DragButton toDaw { "A TU DAW" };
        juce::TextButton presetPrev, presetNext, presetName, presetFav;
        std::vector<std::unique_ptr<juce::TextButton>> tabs;
        std::array<juce::TextButton, 3> modes;
        std::array<juce::Slider, 3> knobs;
        std::array<juce::TextButton, 8> steps;
        juce::TextButton allSteps { "SEGUIDO" };
        juce::Rectangle<int> bpmBox, sigBox, panelArea, stepsArea, hintArea;

        juce::String libraryKey;                 // preset de la libreria para la pestana PRESET
        bool loading = false;
        int dirtyTicks = -1;
        std::vector<int> dirtyZones;
        double lastBpm = 0;
        double bpmDragStart = 0;
        bool draggingBpm = false;
        int lastZoneCount = -1;

        Intro intro;
        std::unique_ptr<juce::PropertiesFile> settings;   // ajustes de LUDDY en esta computadora (intro)
        int introMode() const;                             // 0 siempre, 1 una vez por sesion, 2 nunca
        void setIntroMode (int m);

        std::unique_ptr<LastBarFXEditor> liveEditor;
        juce::TextButton backFromLive { "VOLVER A LUDDY" };

        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void setManualBpmValue (double v);
        juce::TextEditor bpmEdit;
    public:
        void setBpmManual (bool on);
    private:

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
    };
}
