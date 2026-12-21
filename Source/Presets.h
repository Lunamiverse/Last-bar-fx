#pragma once
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <map>
#include <vector>

// Posicion de la frase en el verso (GENRE DNA)
enum class PhrasePos { First, Middle, Last };

//==============================================================================
// Un preset = nombre + generos + posicion + descripcion + valores de todos los parametros.
// Los de fabrica se escriben con estos constructores fluidos; los del usuario se cargan de XML.
//==============================================================================
struct TailPreset
{
    juce::String name, family, description;
    juce::StringArray genres;
    PhrasePos position = PhrasePos::Last;
    bool isUser = false;
    std::map<juce::String, float> v;      // id de parametro -> valor real

    TailPreset();                         // rellena v con los valores por defecto
    float get (const char* id) const;
    TailPreset& set (const char* id, float value) { v[id] = value; return *this; }

    // --- constructores fluidos ---
    TailPreset& rev   (float size, float mix, float damp = 0.4f, float preMs = 20) { return set ("revSize", size).set ("revMix", mix).set ("revDamp", damp).set ("revPre", preMs); }
    TailPreset& echo  (int sync, float fb, bool pp = false)        { return set ("echoSync", (float) sync).set ("echoFb", fb).set ("pingpong", pp ? 1.f : 0.f); }
    TailPreset& echoT (float ms, float fb, bool pp = false)        { return set ("echoSync", 0).set ("echoMs", ms).set ("echoFb", fb).set ("pingpong", pp ? 1.f : 0.f); }
    TailPreset& etone (float hz, float mod = 0.15f)                { return set ("echoTone", hz).set ("echoMod", mod); }
    TailPreset& pitch (float a, float b)                           { return set ("pitchStart", a).set ("pitchEnd", b); }
    TailPreset& tape  ()                                           { return set ("pitchMode", 1); }
    TailPreset& form  (float st)                                   { return set ("formant", st); }
    TailPreset& stut  (float ms, int reps)                         { return set ("stutMs", ms).set ("stutReps", (float) reps).set ("stutSync", 0); }
    TailPreset& stutS (int sync, int reps)                         { return set ("stutSync", (float) sync).set ("stutMs", 120).set ("stutReps", (float) reps); }
    TailPreset& filt  (int type, float a, float b, float q = 0.9f) { return set ("filtType", (float) type).set ("cutStart", a).set ("cutEnd", b).set ("reso", q); }
    TailPreset& dirt  (float d, float c = 0.0f)                    { return set ("drive", d).set ("crush", c); }
    TailPreset& comp  (float c)                                    { return set ("comp", c); }
    TailPreset& wide  (float w)                                    { return set ("width", w).set ("widthStart", w); }
    TailPreset& open  (float from, float to)                       { return set ("widthStart", from).set ("width", to); }
    TailPreset& harm  (float st, float mix)                        { return set ("harm1", st).set ("harm1Mix", mix); }
    TailPreset& harm2v(float st, float mix)                        { return set ("harm2", st).set ("harm2Mix", mix); }
    TailPreset& ring  (float hz)                                   { return set ("ringHz", hz); }
    TailPreset& chor  (float a)                                    { return set ("chorus", a); }
    TailPreset& tail  (float s)                                    { return set ("tailSec", s); }
    TailPreset& rvs   ()                                           { return set ("reverse", 1); }
    TailPreset& frz   ()                                           { return set ("freeze", 1); }
    TailPreset& trim  (float db)                                   { return set ("trim", db); }
    TailPreset& mixAmt(float mix, float amount)                    { return set ("mix", mix).set ("amount", amount); }
    TailPreset& desc  (const char* d)                              { description = juce::String::fromUTF8 (d); return *this; }
    TailPreset& first ()                                           { position = PhrasePos::First; return *this; }
    TailPreset& mid   ()                                           { position = PhrasePos::Middle; return *this; }
    TailPreset& gen   (const char* g)                              { genres.addTokens (juce::String::fromUTF8 (g), ",", ""); genres.trim(); return *this; }

    juce::StringArray effectTypes() const;      // calculado de los valores reales (no etiquetas a mano)
    juce::String autoDescription() const;

    juce::ValueTree toValueTree() const;
    static TailPreset fromValueTree (const juce::ValueTree&);
};

const std::vector<TailPreset>& getFactoryPresets();
const juce::StringArray& allGenres();          // los 19 generos, en orden de UI
const juce::StringArray& allEffectTypes();
juce::Colour getGenreColour (const juce::String& genre);
juce::String positionName (PhrasePos);

inline const juce::StringArray& echoSyncNames()
{
    static const juce::StringArray n { "ms", "1/16", "1/8", "1/8 .", "1/4", "1/4 .", "1/2", "1/8 T" };
    return n;
}
inline double echoSyncBeats (int idx)
{
    static const double b[] { 0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 1.0 / 3.0 };
    return b[juce::jlimit (0, 7, idx)];
}
