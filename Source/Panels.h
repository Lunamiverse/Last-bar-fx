#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "FxEngines.h"
#include <set>
#include "InsaneArt.h"

//==============================================================================
// Los tres paneles de abajo: FX CURVE (con KNOBS, STEPS y la grabadora), SMART BPM y FX CHAIN.
// No guardan nada propio: leen y escriben la zona elegida a traves de PanelHost (lo implementa el editor).
//==============================================================================
namespace insane
{
    struct PanelHost
    {
        virtual ~PanelHost() = default;
        virtual LastBarFXProcessor& processor() = 0;
        virtual int hostZone() const = 0;                                 // zona elegida (0 = ninguna)
        virtual int hostLayer() const = 0;                                // capa que se edita dentro de ella (-1 = los ajustes para la proxima zona)
        virtual FxLayer hostShown() const = 0;                            // copia, ya en el formato nuevo
        virtual void hostBegin() = 0;                                     // antes de cada gesto: un paso de deshacer
        virtual void hostChange (const std::function<void (FxLayer&)>&) = 0;
        virtual void hostSelectLayer (int index) = 0;
        virtual juce::Range<double> hostRange() const = 0;                // que tramo del proyecto cubre la curva
        virtual juce::Range<double> hostBars() const = 0;                 // compases elegidos (vacio = nada)
        virtual double hostSnap (double sample) const = 0;                // rejilla libre: lo devuelve igual
        virtual double hostBar() const = 0;
        virtual juce::int64 hostCursor() const = 0;
        virtual void hostSay (const juce::String&) = 0;
        virtual juce::String hostName (const juce::String& presetKey) const = 0;
        virtual void hostChainMenu (juce::Component&) = 0;                // guardar / cargar cadenas
    };

    class FxPanel : public juce::Component, public juce::SettableTooltipClient, private juce::TextEditor::Listener
    {
    public:
        enum class View { curve, knobs, steps, recorder };
        explicit FxPanel (PanelHost&);
        void setView (View);
        View getView() const { return view; }
        void refresh();                                                   // cambio el efecto, la zona o un valor desde fuera
        void tick (float dt);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;
        static juce::Rectangle<float> plot() { return { 86, 66, 584, 141 }; }
        void toggleRecord();
        bool isTyping() const { return box.isVisible(); }
        void typeForTests (const juce::String& s) { box.setText (s, false); endEdit (true); }
        juce::int64 recordAt() const;

    private:
        struct Hit
        {
            enum Kind { none, tab, shape, point, plot, smooth, random, reset, mode, knob, page, value, cell, rec, monitor, take, takePlay, takeDel, takeDrag, takeName, recUndo, takeNudge } kind = none; int i = -1, j = 0;
            bool operator== (const Hit& o) const { return kind == o.kind && i == o.i && j == o.j; }
        };
        Hit hitAt (juce::Point<float>) const;
        juce::Rectangle<float> tabRect (int) const, shapeRect (int) const, sideRect (int) const, modeRect (int) const,  takeRect (int) const;
        juce::Point<float> knobAt (int slot) const;
        juce::Rectangle<float> gridArea() const;
        juce::Point<float> pt (const Curve::Point&) const;
        int pillCount() const; juce::String pillText (int) const; bool pillOn (int) const; int pillMode (int) const; juce::String swellNote() const; void paintNote (juce::Graphics&);      // botones de modo
        void header (juce::Graphics&), paintCurve (juce::Graphics&), paintKnobs (juce::Graphics&), paintSteps (juce::Graphics&), paintRecorder (juce::Graphics&);
        void bars (juce::Graphics&, juce::Rectangle<float>);
        void pill (juce::Graphics&, juce::Rectangle<float>, const juce::String&, juce::Colour, bool on, bool over) const;
        void push (bool now);                                             // manda la curva editada al motor (con freno mientras arrastras)
        float playhead() const;                                           // 0..1 dentro del tramo, o -1
        void paintCell (const juce::MouseEvent&, bool first);
        void dragTake (int id);
        void setKnob (int i, float v01);                                  // escribe la perilla en la zona (sin paso de deshacer)
        void beginEdit (int knob); void endEdit (bool apply);             // valor exacto con el teclado
        void textEditorReturnKeyPressed (juce::TextEditor&) override { endEdit (true); } void textEditorEscapeKeyPressed (juce::TextEditor&) override { endEdit (false); } void textEditorFocusLost (juce::TextEditor&) override { endEdit (true); }

        PanelHost& host; View view = View::curve;
        FxLayer shown; fx::Spec spec; Curve edit; juce::String fxId; art::FxColours col {};
        Hit hover, down; int dragPoint = -1, page = 0, cellValue = 0, cellRow = 0, lastCol = 0; float knobStart = 0, knobLive = 0; bool dirty = false; double sincePush = 1, t = 0; float lastPh = -1;
        int confirmDel = 0; double confirmT = 0; bool dragging = false; juce::Random rnd; float level = 0; int takeScroll = 0; juce::TextEditor box; int editing = -1;
    };

    class SmartBpm : public juce::Component, public juce::SettableTooltipClient, private juce::TextEditor::Listener
    {
    public:
        explicit SmartBpm (PanelHost&);
        void tick (float dt);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = none; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;
        juce::String statusText (juce::Colour&) const;
        void autoDetect();
    private:
        enum Hit { none, sync, number, status, half, one, twice, offset, align, detect, tap };
        Hit hitAt (juce::Point<float>) const; juce::Rectangle<float> rect (Hit) const;
        void endEdit (bool apply); void textEditorReturnKeyPressed (juce::TextEditor&) override { endEdit (true); } void textEditorEscapeKeyPressed (juce::TextEditor&) override { endEdit (false); } void textEditorFocusLost (juce::TextEditor&) override { endEdit (true); }
        PanelHost& host; Hit hover = none, down = none; double start = 0, t = 0; float tapGlow = 0, beatGlow = 0; int lastBeat = -1; juce::TextEditor box; juce::String lastText; bool canUse = false;
    };

    class FxChain : public juce::Component, public juce::SettableTooltipClient, private juce::TextEditor::Listener
    {
    public:
        explicit FxChain (PanelHost&);
        void refresh() { repaint(); }
        void tick (float dt, float live);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;
        bool wetOnly = false;                                             // que lleva el archivo al arrastrar un efecto
        exporter::Options optionsFor (int row) const;                     // row < 0 = toda la cadena (o los compases elegidos)
        bool isTyping() const { return box.isVisible(); }
        void typeForTests (const juce::String& s) { box.setText (s, false); endEdit (true); }
    private:
        struct Hit { enum Kind { none, row, grip, dot, del, menu, up, down, out, lane, wet, copy } kind = none; int i = -1; bool operator== (const Hit& o) const { return kind == o.kind && i == o.i; } };
        Hit hitAt (juce::Point<float>) const; juce::Rectangle<float> rowRect (int) const; const std::vector<FxLayer>* layers() const;
        void dragOut (int row);
        juce::Rectangle<float> laneRect (int) const, wetRect (int) const; bool detailed (int row) const;      // segunda linea de la fila: rama y dry/wet
        void duplicate (int row);
        void endEdit (bool apply); void textEditorReturnKeyPressed (juce::TextEditor&) override { endEdit (true); } void textEditorEscapeKeyPressed (juce::TextEditor&) override { endEdit (false); } void textEditorFocusLost (juce::TextEditor&) override { endEdit (true); }
        PanelHost& host; Hit hover, pressed; std::set<int> multi; int multiZone = 0; float scroll = 0, dragY = 0; int from = -1, to = -1; bool outside = false; double t = 0; float lv = 0; float dragStart = 0; bool changed = false; juce::TextEditor box; int editing = -1;
        static constexpr float top = 54, rowH = 35, listH = 142;
    };
}
