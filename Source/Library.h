#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "InsaneArt.h"
#include "HeatWave.h"

//==============================================================================
// LIBRARY: la segunda maqueta. Se abre sobre los efectos y las perillas; la onda, los compases y los
// botones de abajo siguen a la vista. Todo es real: los presets de PresetManager (fabrica y propios),
// sus favoritos y recientes. Cada ondita es la cola que ese preset produce de verdad sobre una palabra
// de prueba, calculada en segundo plano.
//==============================================================================
namespace insane
{
    class Library : public juce::Component, private juce::ChangeListener
    {
    public:
        explicit Library (LastBarFXProcessor&);
        ~Library() override;

        std::function<void (const juce::String& key)> onLoad;
        std::function<void()> onClose;
        juce::String loadedKey;                       // el que esta puesto ahora
        juce::String tileFx, tileName;                // casilla que se ve a la izquierda

        void open (const juce::String& key);
        bool tick (float dt);
        void paint (juce::Graphics&) override;
        void resized() override;
        bool hitTest (int x, int y) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;

        enum class Tab { all, vocals, beats, fx, favorites };
        void setTab (Tab);
        void setGenre (int row);
        void setSearch (const juce::String&);
        int rowCount() const { return (int) keys.size(); }
        const juce::StringArray& shown() const { return keys; }
        juce::String selectedKey() const { return current; }
        void loadSelected();
        // guardar la cadena de la zona elegida (efectos, orden, perillas, curvas y tempo)
        std::function<juce::String (const juce::String& name, const juce::String& genre, const juce::String& description)> onSaveChain;      // devuelve la clave nueva
        bool canSave = false;                         // hay una zona elegida
        void openSave(); void closeSave(); bool isSaving() const { return saving; }
        void fillSaveForTests (const juce::String& n, const juce::String& genreName, const juce::String& d) { nameEd.setText (n, false); saveGenre = genreName; descEd.setText (d, false); commitSave(); }
        bool wavesReady() const;
        static juce::Rectangle<int> area() { return { 0, 0, 1200, 444 }; }          // en el lienzo de la maqueta
        static juce::Rectangle<int> knobArea() { return { 54 - 62, 300 - 62, 124, 124 }; }
        static juce::AffineTransform place() { return juce::AffineTransform::scale (1.035f).translated (122, 346); }      // del dibujo propio al lienzo
        struct Genre { juce::String label, icon; juce::StringArray names; int special = 0; };
        const std::vector<Genre>& getGenres() const { return genres; }

    private:
        struct Env { std::vector<float> h, b; };
        struct Hit { enum Kind { none, close, tab, search, genre, row, star, load, tile, save, saveGenre, saveOk, saveCancel } kind = none; int i = -1; bool operator== (const Hit& o) const { return kind == o.kind && i == o.i; } };
        Hit hitAt (juce::Point<float>) const;
        void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
        void refresh();
        void request (const juce::String& key);
        const juce::Image* wave (const juce::String& key, bool big);
        juce::Rectangle<float> panel() const, tabRect (int) const, genreRect (int) const, rowRect (int) const, listBox() const, detailBox() const, loadRect() const, searchRect() const, tileRect() const, genreBox() const;
        bool inTab (const TailPreset&) const;
        struct Info { bool ok = false, chain = false, own = false; juce::String name, desc; juce::StringArray genres, fx, ids; juce::String family; };
        Info info (const juce::String& key) const;
        static juce::String chainGenre (const juce::String& g);      // su nombre en la lista de generos
        void commitSave(); void chooseGenre();
        juce::Rectangle<float> saveRect() const, saveGenreRect() const, saveOkRect() const, saveCancelRect() const;
        juce::TextEditor nameEd, descEd; bool saving = false; juce::String saveGenre { "Trap" };

        LastBarFXProcessor& proc;
        std::vector<Genre> genres;
        juce::StringArray keys;
        juce::String current;
        Tab tab = Tab::all; int genre = 0;
        float scroll = 0, scrollTo = 0, gScroll = 0, gScrollTo = 0;
        Hit hover; float pulse = 0;
        juce::TextEditor search;
        std::map<juce::String, juce::Image> small, large;
        juce::CriticalSection lock; std::map<juce::String, Env> envs; juce::StringArray asked; std::atomic<int> arrived { 0 }; int seen = 0;
        juce::ThreadPool pool { 1 };
    };
}
