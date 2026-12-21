#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Estilo "dark luxury": superficies carbon, acento violeta, tipografia Inter.
struct MinimalLookAndFeel : public juce::LookAndFeel_V4
{
    MinimalLookAndFeel();
    juce::Colour accent { 0xffb06bff };
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
};

// La pantalla: nivel de voz en vivo, linea de deteccion, disparos, palabra capturada y medidores.
class ActivityDisplay : public juce::Component
{
public:
    explicit ActivityDisplay (LastBarFXProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void tick();
    juce::String presetName, presetTag, presetDesc, tip;
    bool modified = false;
    juce::Colour genreColour { juce::Colours::white };
    std::function<void()> onNameClick;
private:
    LastBarFXProcessor& proc;
    static constexpr int hist = 300;     // 10 s a 30 fps
    std::array<float, hist> level {}, outHist {};
    std::array<bool, hist> voiced {}, fired {};
    int head = 0, lastTrig = 0, flash = 0, age = 1000;
    float inLv = 0, outLv = 0;
    juce::Rectangle<float> clipLed, nameArea;
};

class IconButton : public juce::Button
{
public:
    enum Kind { dice, star, left, right, close, undoI, redoI, power, more, edit, swap };
    IconButton (Kind k) : juce::Button ("icon"), kind (k) {}
    bool on = false;
    juce::Colour ink { juce::Colours::transparentBlack };   // color fijo (botones sobre la pantalla)
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Kind kind;
};

class PresetTile : public juce::Component
{
public:
    std::function<void()> onClick, onStar;
    juce::String name, tag, desc; juce::Colour colour; bool selected = false, fav = false, showStar = false;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    juce::Rectangle<float> starArea() const;
    bool hover = false;
};

//==============================================================================
// Libreria: secciones, generos (con mezcla de 2), posicion, tipo y busqueda.
class BrowserPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit BrowserPanel (LastBarFXProcessor&);
    ~BrowserPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();
    void showFor (const TailPreset* current);

    std::function<void (const juce::String&)> onPreset;
    std::function<void()> onClose;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    LastBarFXProcessor& proc;
    PresetManager::Query query;
    bool blend = false;
    juce::OwnedArray<PresetTile> genreRows, tiles;
    juce::OwnedArray<juce::TextButton> sectionBtns, posBtns;
    juce::TextButton blendBtn { "Mezclar 2" };
    juce::TextEditor search;
    juce::ComboBox typeBox;
    juce::Viewport view;
    juce::Component holder;
    IconButton closeBtn { IconButton::close };
    juce::Rectangle<int> card;
    int resultCount = 0;
};

//==============================================================================
// Panel EDITAR (Focus Mode: la pantalla principal queda limpia; todo lo tecnico vive aqui)
class EditPanel : public juce::Component
{
public:
    explicit EditPanel (LastBarFXProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onClose;
private:
    struct Row
    {
        const ParamSpec* spec;
        std::unique_ptr<juce::Component> control;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    };
    LastBarFXProcessor& proc;
    std::vector<std::unique_ptr<Row>> rows;
    juce::StringArray groups { "Voz", "Ritmo", "Eco", "Espacio", "Color" };
    IconButton closeBtn { IconButton::close };
    juce::Rectangle<int> card;
};

//==============================================================================
// Lienzo a tamano base (1040x680); el editor lo escala para cualquier tamano de ventana.
struct Canvas : public juce::Component
{
    std::function<void (juce::Graphics&)> painter;
    std::function<void (juce::Point<int>)> onClick;
    void paint (juce::Graphics& g) override { if (painter) painter (g); }
    void mouseUp (const juce::MouseEvent& e) override { if (onClick && e.mouseWasClicked()) onClick (e.getPosition()); }
};

//==============================================================================
class LastBarFXEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LastBarFXEditor (LastBarFXProcessor&);
    ~LastBarFXEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void uiTickForTests() { timerCallback(); }   // solo para capturas automaticas

private:
    void timerCallback() override;
    void stepPreset (int delta);
    void showPresetMenu();
    void showABMenu();
    void askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done);
    void refreshAll();
    void openBrowser();
    void layout();
    void paintContent (juce::Graphics&);

    LastBarFXProcessor& proc;
    MinimalLookAndFeel lnf;
    juce::Colour accent;
    juce::TooltipWindow tooltips { this, 600 };

    IconButton prevBtn { IconButton::left }, nextBtn { IconButton::right }, dice { IconButton::dice }, star { IconButton::star },
               undoBtn { IconButton::undoI }, redoBtn { IconButton::redoI }, moreBtn { IconButton::more },
               powerBtn { IconButton::power }, abMenu { IconButton::swap };
    juce::TextButton slotA { "A" }, slotB { "B" };
    Canvas content;
    juce::Rectangle<int> presetArea, detectGroup, outputGroup;
    int footerY = 0, lastTrigSeen = 0;
    float fireFlash = 0.0f;
    ActivityDisplay activity;

    juce::Slider amount, mix, sens, gap, tail;
    juce::Label amountL, mixL, sensL, gapL, tailL;
    juce::ComboBox detect;
    juce::ToggleButton duck, smart;
    juce::TextButton fireBtn, editBtn { "Editar" };
    BrowserPanel browser;
    EditPanel editor;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SA> amountA, mixA, sensA, gapA, tailA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> detectA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> duckA, smartA;

    juce::String shownKey;
    bool shownModified = false;
    int fireRelease = 0, tipIndex = 0, tipTicks = 0;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LastBarFXEditor)
};
