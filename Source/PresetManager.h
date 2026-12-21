#pragma once
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Presets.h"

//==============================================================================
// Libreria: presets de fabrica + presets del usuario, favoritos, recientes y filtros.
// Solo se usa desde el hilo de mensajes (UI). Nunca toca el hilo de audio.
// Todo se guarda en disco en la carpeta de datos de la app:
//   Mac:     ~/Library/LastBarFX/        Windows: %APPDATA%\LastBarFX\
//==============================================================================
class PresetManager : public juce::ChangeBroadcaster
{
public:
    enum class Section { All, Favourites, Recent, User };

    struct Query
    {
        Section section = Section::All;
        juce::StringArray genres;            // vacio = ALL GENRES; 2 generos = mezcla (union sin duplicados)
        int position = -1;                   // -1 = todas, si no (int) PhrasePos
        juce::String type;                   // "" = todos
        juce::String search;
    };

    explicit PresetManager (juce::File baseDirectory = {});

    // claves: "f:<nombre>" (fabrica) o "u:<nombre>" (usuario)
    const TailPreset* find (const juce::String& key) const;
    juce::StringArray allKeys() const;
    juce::StringArray filter (const Query&) const;
    static juce::String keyFor (const TailPreset& p) { return (p.isUser ? "u:" : "f:") + p.name; }

    // favoritos (sin duplicados, se guardan al instante)
    bool isFavourite (const juce::String& key) const { return favourites.contains (key); }
    void toggleFavourite (const juce::String& key);
    const juce::StringArray& getFavourites() const { return favourites; }

    void addRecent (const juce::String& key);
    const juce::StringArray& getRecent() const { return recent; }

    // presets propios
    juce::String saveUserPreset (const TailPreset& p, bool overwrite);   // devuelve la clave ("" si fallo)
    bool renameUserPreset (const juce::String& key, const juce::String& newName);
    bool deleteUserPreset (const juce::String& key);
    juce::String uniqueName (const juce::String& base) const;
    void reloadUserPresets();

    juce::File getPresetFolder() const { return baseDir.getChildFile ("Presets"); }

private:
    void loadSettings();
    void saveSettings() const;
    static juce::String safeFileName (const juce::String&);

    juce::File baseDir;
    std::vector<TailPreset> user;
    juce::StringArray favourites, recent;
};
