#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Randomizer.h"
#include "KeyMap.h"

//==============================================================================
// Panel de flexibilidad: VARIATIONS, MACROS, HISTORY y SELECTION. Se abre sobre el panel de la curva (820 x 256)
// y se cierra con la X: no agrega nada fijo a la pantalla. Edita las zonas a traves de Timeline.
//==============================================================================
namespace insane
{
    class FlexPanel : public juce::Component, public juce::TooltipClient
    {
    public:
        enum Tab { variations, macroTab, historyTab, selectionTab, keysTab, numTabs };
        static constexpr int baseW = 820, baseH = 256;
        explicit FlexPanel (LastBarFXProcessor&);
        ~FlexPanel() override;

        void setZone (int id);                                   // zona elegida (0 = ninguna)
        void setFx (const juce::String& fxId) { fx = fxId; }     // efecto encendido: lo usa el alcance EFFECT
        void open (Tab);
        Tab current() const { return tab; }
        void tick();                                             // repinta si algo cambio
        void stopListening();                                    // al cerrar: vuelve a lo aplicado y a PROCESSED

        std::function<void()> onZones, onSelection, onClose;     // cambiaron las zonas / la seleccion / X
        std::function<juce::int64()> pasteAt;                    // donde pegar (el cursor)
        KeyMap* keys = nullptr; std::function<void()> onKeys;     // atajos: se cambian en la pestana KEYS
        bool keyPressed (const juce::KeyPress&) override;
        std::function<std::vector<int>()> targets;               // zonas elegidas; si falta, las que toca la seleccion

        // para las pruebas: lo mismo que tocar un control con el raton
        bool press (const juce::String& id);
        bool dragTo (const juce::String& id, float v01);
        bool type (const juce::String& id, const juce::String& text);
        void scrollTo (int row) { scroll = row; }
        const std::vector<rnd::Variation>& getVariations() const { return vars; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover.clear(); repaint(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;

    private:
        // un control: donde esta y que hace. Se arma junto con el dibujo, asi lo que se ve es lo que se puede tocar
        struct Hit
        {
            juce::String id, tip; juce::Rectangle<float> r;
            std::function<void()> click;
            std::function<float()> get; std::function<void (float)> set; bool horizontal = false, undo = false;      // arrastrable, 0..1
            std::function<juce::String()> text; std::function<void (const juce::String&)> typed;                     // doble clic = escribir
        };
        void build();
        void buildVariations(); void buildMacros(); void buildHistory(); void buildSelection(); void buildKeys();
        Hit& add (const juce::String& id, juce::Rectangle<float>, const juce::String& tip = {});
        Hit* at (juce::Point<float>);
        Hit* named (const juce::String& id);
        void beginEdit (const Hit&);
        void generate (bool newSeed);
        void listen (int index);
        void commit();
        void assignMenu();
        double zoneBeats() const;
        rnd::What what() const;
        int fxLayer() const;                                     // capa de la zona que es el efecto encendido
        std::vector<int> chosen() const;
        void changed() { if (onZones) onZones(); repaint(); }
        float scale() const { return (float) getWidth() / (float) baseW; }

        void button (juce::Graphics&, const Hit&, const juce::String&, juce::Colour, bool lit = false, bool enabled = true);

        LastBarFXProcessor& proc;
        Tab tab = variations; int zone = 0; juce::String fx, hover;
        std::vector<Hit> hits;
        std::vector<std::function<void (juce::Graphics&)>> draws;

        std::vector<rnd::Variation> vars; std::vector<FxLayer> varsFrom; int playing = -1, scope = 0; bool showSaved = false;
        float amount = 0.5f; juce::uint32 seed = 1;
        int macro = 0, scroll = 0; ZoneClip clip;
        juce::String dragId; float dragFrom = 0; juce::Point<float> dragStart; bool pushed = false, moved = false;
        juce::uint32 lastSig = 0;
        juce::TextEditor editor; juce::String editing, capturing, note;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlexPanel)
    };
}
