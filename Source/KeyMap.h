#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

//==============================================================================
// ATAJOS DE TECLADO que el usuario puede cambiar. Se guardan en los ajustes de esta computadora.
// El programa (FL) decide que teclas le llegan al plugin: por eso todo atajo tiene tambien su boton.
//==============================================================================
class KeyMap
{
public:
    struct Command { const char* id; const char* name; const char* key; };
    static const std::vector<Command>& commands();

    KeyMap() { reset(); }
    void reset();
    juce::String find (const juce::KeyPress&) const;                 // id del comando, o vacio
    juce::KeyPress get (const juce::String& id) const;
    juce::String set (const juce::String& id, const juce::KeyPress&); // si la tecla era de otro comando, se la quita y devuelve su id
    juce::String toString() const;                                    // solo lo que difiere de fabrica
    void fromString (const juce::String&);
private:
    std::map<juce::String, juce::KeyPress> keys;
};

// Valor exacto escrito con el teclado: "7 st", "-3,5 dB", "1/8", "1.2k", "40%". false = no se entiende
namespace fx { struct KnobSpec; bool parseKnob (const KnobSpec&, const juce::String& text, float& v01); }
