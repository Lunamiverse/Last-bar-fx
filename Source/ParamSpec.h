#pragma once
#include <juce_core/juce_core.h>

// Lista unica de parametros. De aqui salen: el layout del host, los presets,
// el panel EDITAR, A/B y la medicion de volumen. Asi nada se queda desincronizado.
struct ParamSpec
{
    enum Kind { Float, Bool, Choice };
    const char* id;
    const char* name;      // nombre visible (UTF-8)
    const char* group;     // seccion del panel EDITAR ("" = control principal)
    Kind kind;
    float lo, hi, def, centre;   // centre > 0 => escala logaritmica alrededor de ese valor
    const char* choices;         // separado por '|'
    bool inPreset;               // lo guarda/carga un preset
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    using K = ParamSpec::Kind;
    static const std::vector<ParamSpec> s {
        // ---- principales (pantalla principal) ----
        { "amount",   "Intensidad",        "", K::Float, 0, 1, 0.7f, -1, "", true },
        { "mix",      "Mix",               "", K::Float, 0, 1, 0.8f, -1, "", true },
        { "tailSec",  "Cola (s)",          "", K::Float, 0.3f, 10, 3, 3, "", true },
        { "sens",     "Sensibilidad",      "", K::Float, 0, 100, 50, -1, "", false },
        { "gap",      "Espera (ms)",       "", K::Float, 120, 1000, 300, 350, "", false },
        { "detect",   "Detectar",          "", K::Choice, 0, 4, 0, -1, "Cada frase|Cada 2 frases|Cada 4 frases|Final de verso|Solo MIDI / boton", false },
        { "duck",     "Duck",              "", K::Bool, 0, 1, 1, -1, "", false },
        { "fire",     "Disparar",          "", K::Bool, 0, 1, 0, -1, "", false },
        { "smart",    "Smart Mix",         "", K::Bool, 0, 1, 1, -1, "", false },
        { "bypass",   "Bypass",            "", K::Bool, 0, 1, 0, -1, "", false },
        { "wordMax",  "Palabra max (ms)",  "Deteccion", K::Float, 150, 2500, 1200, 900, "", false },

        // ---- voz ----
        { "pitchMode",  "Modo pitch",      "Voz", K::Choice, 0, 1, 0, -1, "Vocal (mantiene duracion)|Tape (velocidad)", true },
        { "pitchStart", "Pitch inicio",    "Voz", K::Float, -24, 24, 0, -1, "", true },
        { "pitchEnd",   "Pitch final",     "Voz", K::Float, -24, 24, 0, -1, "", true },
        { "formant",    "Formante",        "Voz", K::Float, -12, 12, 0, -1, "", true },
        { "reverse",    "Reverse",         "Voz", K::Bool, 0, 1, 0, -1, "", true },
        { "harm1",      "Armonia 1 (st)",  "Voz", K::Float, -24, 24, 0, -1, "", true },
        { "harm1Mix",   "Armonia 1 vol",   "Voz", K::Float, 0, 1, 0, -1, "", true },
        { "harm2",      "Armonia 2 (st)",  "Voz", K::Float, -24, 24, 0, -1, "", true },
        { "harm2Mix",   "Armonia 2 vol",   "Voz", K::Float, 0, 1, 0, -1, "", true },

        // ---- ritmo ----
        { "stutMs",   "Stutter (ms)",      "Ritmo", K::Float, 0, 300, 0, -1, "", true },
        { "stutSync", "Stutter sync",      "Ritmo", K::Choice, 0, 7, 0, -1, "ms|1/16|1/8|1/8 .|1/4|1/4 .|1/2|1/8 T", true },
        { "stutReps", "Repeticiones",      "Ritmo", K::Float, 1, 40, 4, -1, "", true },

        // ---- eco ----
        { "echoSync", "Eco sync",          "Eco", K::Choice, 0, 7, 0, -1, "ms|1/16|1/8|1/8 .|1/4|1/4 .|1/2|1/8 T", true },
        { "echoMs",   "Eco (ms)",          "Eco", K::Float, 20, 1500, 300, 300, "", true },
        { "echoFb",   "Feedback",          "Eco", K::Float, 0, 0.95f, 0, -1, "", true },
        { "echoTone", "Tono eco",          "Eco", K::Float, 800, 20000, 9000, 4000, "", true },
        { "echoMod",  "Modulacion eco",    "Eco", K::Float, 0, 1, 0.15f, -1, "", true },
        { "pingpong", "Ping pong",         "Eco", K::Bool, 0, 1, 0, -1, "", true },

        // ---- espacio ----
        { "revMix",   "Reverb",            "Espacio", K::Float, 0, 1, 0, -1, "", true },
        { "revSize",  "Tamano",            "Espacio", K::Float, 0, 1, 0.5f, -1, "", true },
        { "revDamp",  "Oscuridad",         "Espacio", K::Float, 0, 1, 0.4f, -1, "", true },
        { "revPre",   "Pre-delay (ms)",    "Espacio", K::Float, 0, 200, 20, -1, "", true },
        { "freeze",   "Freeze",            "Espacio", K::Bool, 0, 1, 0, -1, "", true },
        { "widthStart","Ancho inicio",     "Espacio", K::Float, 0, 2, 1, -1, "", true },
        { "width",    "Ancho final",       "Espacio", K::Float, 0, 2, 1, -1, "", true },
        { "chorus",   "Chorus",            "Espacio", K::Float, 0, 1, 0, -1, "", true },

        // ---- color ----
        { "filtType", "Filtro",            "Color", K::Choice, 0, 3, 0, -1, "Off|Low pass|High pass|Band pass", true },
        { "cutStart", "Corte inicio",      "Color", K::Float, 20, 20000, 20000, 1000, "", true },
        { "cutEnd",   "Corte final",       "Color", K::Float, 20, 20000, 20000, 1000, "", true },
        { "reso",     "Resonancia",        "Color", K::Float, 0.3f, 4, 0.9f, 1.2f, "", true },
        { "drive",    "Saturacion",        "Color", K::Float, 0, 1, 0, -1, "", true },
        { "comp",     "Compresion",        "Color", K::Float, 0, 1, 0, -1, "", true },
        { "crush",    "Crush",             "Color", K::Float, 0, 1, 0, -1, "", true },
        { "ringHz",   "Ring mod (Hz)",     "Color", K::Float, 0, 2000, 0, 200, "", true },
        { "lowCut",   "Low-end (corte Hz)", "Color", K::Float, 20, 400, 110, 100, "", true },
        { "trim",     "Trim (dB)",         "Color", K::Float, -12, 6, 0, -1, "", true },
    };
    return s;
}

inline const ParamSpec* findSpec (const juce::String& id)
{
    for (auto& p : paramSpecs())
        if (id == p.id) return &p;
    return nullptr;
}

inline juce::StringArray presetParamIds()
{
    juce::StringArray ids;
    for (auto& p : paramSpecs())
        if (p.inPreset) ids.add (p.id);
    return ids;
}
