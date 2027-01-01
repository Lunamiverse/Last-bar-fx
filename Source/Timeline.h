#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <map>
#include <vector>
#include "PhraseDetector.h"
#include "Curve.h"
#include "Macros.h"
#include "Selection.h"

//==============================================================================
// LINEA DE TIEMPO
//
//  1. Mientras FL reproduce, la voz que entra se guarda segun su posicion en el proyecto.
//  2. El usuario marca "partes" (o toca un final detectado). Cada parte tiene 1 o mas CAPAS de efecto.
//  3. Cada parte se renderiza de antemano (hilo de fondo) a partir de la voz capturada.
//  4. Al reproducir, el hilo de audio suma el efecto ya preparado justo en su posicion: en tiempo exacto,
//     sin latencia, y siempre igual. Partes, capas y audio fuente se guardan con el proyecto.
//
// El hilo de audio nunca reserva memoria ni espera: lee una "foto" inmutable de lo renderizado.
//==============================================================================
struct FxLayer
{
    juce::String presetKey, name;
    std::map<juce::String, float> values;
    Curve curve;                             // cuanto efecto hay en cada momento de la zona
    std::vector<int> grid;                   // patron de pasos (segun el efecto)
};

struct Tempo { double bpm = 120.0; juce::int64 offset = 0; };      // el reloj comun de todo lo ritmico

struct TimelineRegion
{
    int id = 0;
    juce::int64 start = 0, end = 0;          // muestras del proyecto
    std::vector<FxLayer> layers;
    MacroList macros;                        // perillas que mueven varios parametros de esta zona
    juce::AudioBuffer<float> source;         // la voz de esa parte, copiada al crearla: canal 0 centro; canal 1 (si hay) lados
    int renderVersion = 0;                    // sube con cada cambio
};

// zonas copiadas (posiciones relativas): sus efectos, curvas y macros. La voz no se copia: la pone FL en cada sitio.
struct ZoneClip { struct Item { juce::int64 offset = 0, length = 0; std::vector<FxLayer> layers; MacroList macros; }; std::vector<Item> items; juce::int64 length = 0; bool empty() const { return items.empty(); } };

// una variacion guardada como favorita: viaja con el proyecto
struct FavouriteChain { juce::String name; juce::uint32 seed = 0; float amount = 0; std::vector<FxLayer> layers; MacroList macros; };

namespace history { struct Snap; }

struct TimelineEnding { juce::int64 start = 0, end = 0; };

class Timeline : private juce::Timer
{
public:
    struct RenderOut
    {
        juce::AudioBuffer<float> wet;     // se suma
        juce::int64 wetOffset = 0;        // respecto al inicio de la parte
        std::vector<float> dryGain;       // ganancia del seco dentro de la parte
    };
    struct RenderIn { const juce::AudioBuffer<float>& audio; const std::vector<FxLayer>& layers; double sr; Tempo tempo; juce::int64 start; };
    using RenderFn = std::function<void (const RenderIn&, RenderOut& out)>;

    Timeline();
    ~Timeline() override;

    //==== hilo de audio ====
    void prepare (double sampleRate);                               // no tiempo real (prepareToPlay)
    void capture (juce::int64 pos, const float* l, const float* r, int n) noexcept;
    // ioL/ioR = la voz seca (se atenua donde un efecto la reemplaza); wetL/wetR = se suman los efectos
    void play (juce::int64 pos, float* ioL, float* ioR, float* wetL, float* wetR, int n, bool affectDry) noexcept;

    // audicion con FL parado: PLAY WORD (seco) / PREVIEW (con efectos)
    void startAudition (int regionId, bool withFx);
    void stopAudition();
    bool isAuditioning() const { return audition.load() != nullptr; }
    void renderAudition (float* l, float* r, int n) noexcept;
    // la parte con efectos mezclada a un buffer (para arrastrar a FL)
    bool bounce (int regionId, juce::AudioBuffer<float>& out, double& sampleRate) const;
    bool captureEnabled = true;           // boton CAPTURE (solo hilo de mensajes lo cambia)
    std::atomic<bool> captureOn { true };

    //==== hilo de mensajes ====
    RenderFn renderFn;
    std::function<void()> onChange;          // la UI repinta
    double bpm = 120.0;
    // tempo actual del proyecto (lo da el procesador): cada zona se prepara SIEMPRE con el tempo
    // de ese momento, sin esperar al siguiente tic del temporizador
    std::function<Tempo()> tempoFn;
    juce::int64 gridOffset = 0;
    bool smart = true;

    const std::vector<TimelineRegion>& getRegions() const { return regions; }
    const TimelineRegion* findRegion (int id) const;
    int addRegion (juce::int64 start, juce::int64 end, const FxLayer& firstLayer);
    void removeRegion (int id);
    void clearRegions();
    void addLayer (int regionId, const FxLayer& layer);
    void removeLayer (int regionId, int layerIndex);
    void setLayer (int regionId, int layerIndex, const FxLayer& layer);
    void setLayers (int regionId, const std::vector<FxLayer>& layers);
    void moveLayer (int regionId, int from, int to);          // cambia el orden REAL de la cadena
    void setRegionBounds (int regionId, juce::int64 start, juce::int64 end);
    bool hasAudio (juce::int64 start, juce::int64 end) const;
    void splitRegion (int regionId, juce::int64 at);
    void eraseRange (juce::int64 a, juce::int64 b, const juce::String& onlyKey = {});   // borra/recorta zonas
    // deshacer / rehacer de las zonas (llamar pushUndo ANTES de cada cambio del usuario)
    void pushUndo();
    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;

    //==== HISTORIAL (Zones.cpp) ====
    struct HistoryStep { juce::String text; juce::int64 timeMs = 0; bool applied = true; };    // applied = false: esta deshecho (REDO)
    std::vector<HistoryStep> historySteps() const;            // del mas viejo al mas nuevo
    bool historyGoTo (int stepsApplied);                      // 0 = como estaba al principio; n = tras el paso n
    bool historyRemoveStep (int step);                        // quita solo ese cambio y conserva los de despues (se puede deshacer)

    //==== VARIAS ZONAS A LA VEZ (Zones.cpp). Como el resto: llamar pushUndo antes ====
    Selection selection;
    std::vector<SelectionMarker> markers;                     // selecciones guardadas con nombre
    void saveMarker (const juce::String& name);               // mismo nombre = se reemplaza
    bool recallMarker (int index);
    std::vector<int> zonesIn (const std::vector<SelRange>&) const;
    std::vector<int> applyToRanges (const std::vector<SelRange>&, const std::vector<FxLayer>& layers, const MacroList& = {});   // una zona por tramo; si ya hay una exacta, se suma a su cadena
    bool moveZones (const std::vector<int>& ids, juce::int64 delta);           // juntas; nunca cambia distancias ni largos
    bool scaleZones (const std::vector<int>& ids, double factor);              // desde el inicio de la primera
    std::vector<int> duplicateZones (const std::vector<int>& ids, juce::int64 delta);
    void removeZones (const std::vector<int>& ids);
    ZoneClip copyZones (const std::vector<SelRange>&) const;                   // lo que cae dentro de la seleccion (recortado a ella)
    std::vector<int> pasteZones (const ZoneClip&, juce::int64 at);
    void editLayers (int regionId, const std::function<void (std::vector<FxLayer>&)>&);
    void setMacros (int regionId, const MacroList&);
    void setMacroValue (int regionId, int macro, float value);                 // mueve el macro: escribe en sus destinos

    //==== ESCUCHAR SIN APLICAR ====
    // Suena esta cadena en la zona (con FL o con PLAY) sin tocar la zona ni el historial. Vacia = volver a lo aplicado.
    void setPreview (int regionId, const std::vector<FxLayer>& layers);
    void clearPreview() { setPreview (0, {}); }
    int previewRegion() const { return previewId; }
    bool previewReady() const { return previewId != 0 && previewOut != nullptr; }
    std::atomic<bool> listenDry { false };                    // A/B: true = la voz limpia, sin efectos
    std::vector<FavouriteChain> favouriteChains;
    // PLAY / REPETIR dentro del plugin (con FL parado): voz capturada + zonas
    void playRange (juce::int64 a, juce::int64 b, bool loop);
    void renderMixdown (juce::int64 a, juce::int64 b, juce::AudioBuffer<float>& out, bool withDry = true, bool withWet = true) const;   // voz + zonas
    // hasta donde llega el sonido de las zonas que empiezan dentro de [a, b) (colas), y desde donde (efectos que suenan antes)
    juce::Range<juce::int64> soundingRange (juce::int64 a, juce::int64 b) const;
    // tomas grabadas dentro del plugin: se escriben en la voz; las zonas que tocan se vuelven a preparar
    enum class Write { add, replace, fillEmpty };
    void addAudio (juce::int64 pos, const juce::AudioBuffer<float>& audio, float gain, Write mode);
    std::function<void()> onPrepared;        // tras cambiar de frecuencia (la voz capturada se vacio)
    void clearCapture();
    // lo que de verdad se oye, por bloques (como getPeak): -1 = ahi no hay efecto y vale la voz tal cual
    void mixPeaks (std::vector<float>& out) const;
    juce::uint32 mixVersion() const;         // cambia cuando una zona termina de prepararse, se mueve o se borra
    bool anyEffectIn (juce::int64 a, juce::int64 b) const;
    juce::int64 getAuditionPos() const;     // -1 si no suena
    bool isRendered (int regionId) const;
    juce::uint32 captureVersionNow() const { return captureVersion.load(); }
    // Estado de cada zona para la pantalla: preparando, lista o con error (audio que falta o danado)
    enum class ZoneState { loading, ready, error };
    ZoneState zoneState (int regionId) const;
    juce::String zoneError (int regionId) const;

    // Zona elegida: vive aqui (no en la ventana) para que sobreviva al cerrar/abrir la ventana,
    // a deshacer/rehacer y a guardar/abrir el proyecto. Se identifica por id estable, nunca por posicion.
    int selectedId = 0;
    void restoreCaptureFromRegions();
    void rerenderAll();

    // finales de frase sugeridos (analisis de la voz capturada)
    const std::vector<TimelineEnding>& getEndings() const { return endings; }
    void setDetection (float sensitivity, float gapMs) { detSens = sensitivity; detGap = gapMs; }
    void analyseNow();

    // vista general de la voz para dibujar
    static constexpr int peakShift = 8;                                  // 1 pico cada 256 muestras
    int getNumPeakBlocks() const { return (int) ((maxPos.load() >> peakShift) + 1); }
    float getSampleAt (juce::int64 i) const { return i >= 0 && i < (juce::int64) data.size() ? data[(size_t) i] / 32767.0f : 0.0f; }
    float getPeak (int block) const { return block >= 0 && block < (int) peaks.size() ? peaks[(size_t) block] / 255.0f : 0.0f; }
    bool isHeard (int block) const { return block >= 0 && block < (int) heard.size() && heard[(size_t) block] != 0; }
    double getSampleRate() const { return sr; }
    juce::int64 getMaxPos() const { return maxPos.load(); }

    std::atomic<juce::int64> uiPlayPos { 0 };
    std::atomic<bool> uiPlaying { false };

    // ajustes por defecto de cada efecto (lo que usa la proxima zona) y preset de libreria elegido
    std::map<juce::String, FxLayer> defaults;
    juce::String libraryKey;

    static juce::ValueTree layerToTree (const FxLayer&);
    static FxLayer layerFromTree (const juce::ValueTree&);
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    void timerCallback() override;
    void requestRender (int regionId);
    void publish();
    juce::int64 toIndex (juce::int64 pos) const { return pos; }

    struct Rendered : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<Rendered>;
        juce::int64 wetStart = 0, dryStart = 0;
        juce::AudioBuffer<float> wet;
        std::vector<float> dryGain;
        bool replacesDry = false;
        int version = 0;
    };
    struct Audition : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<Audition>;
        juce::AudioBuffer<float> audio;
        std::atomic<int> pos { 0 };
        juce::AudioBuffer<float> dry;    // lo mismo sin efectos, para el A/B
        bool follow = false;             // relevo de la que sonaba: sigue en su misma posicion
        juce::int64 origin = -1;     // muestra del proyecto donde empieza (-1 = audicion de una zona)
        bool loop = false;
    };
    std::atomic<Audition*> audition { nullptr };
    Audition::Ptr auditionHold;
    std::vector<std::pair<Audition::Ptr, juce::int64>> graveyardAud;
    struct PlaySet : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<PlaySet>;
        std::vector<Rendered::Ptr> items;
    };

    double sr = 0.0;
    double regionsSr = 0.0;                  // frecuencia en la que estan expresadas las zonas
    void rescaleRegions (double from, double to);
    std::vector<juce::int16> data, sideData;   // voz capturada: centro y lados (sideData solo si entra en estereo de verdad)
    std::atomic<bool> sideUsed { false };
    void copySource (TimelineRegion&) const;
    std::vector<juce::uint8> peaks, heard;
    std::atomic<juce::int64> maxPos { 0 };
    std::atomic<juce::uint32> captureVersion { 0 };
    juce::uint32 analysedVersion = 0;
    juce::int64 lastAnalysisMs = 0;

    std::vector<TimelineRegion> regions;
    std::vector<history::Snap> undoStack, redoStack;
    std::vector<history::Snap> historyStates (int& current) const;
    void fillPlayback (Audition&, juce::int64 a, juce::int64 b);
    int addZone (juce::int64 a, juce::int64 b, const std::vector<FxLayer>& layers, const MacroList&);
    static std::vector<FxLayer> slicedLayers (const std::vector<FxLayer>&, double from, double to);     // la parte de cada curva que toca
    Rendered::Ptr sounding (int regionId, bool withPreview) const;
    void refreshPlayback();                                   // PLAY dentro del plugin sigue los cambios sin parar
    int previewId = 0, previewVersion = 0; bool mixPreview = false; Rendered::Ptr previewOut;
    Audition* heardAud = nullptr; Audition* fadeAud = nullptr; int audFade = 0; float audDry = 0;      // solo hilo de audio
    void restoreRegions (std::vector<TimelineRegion>&& r);
    std::vector<juce::uint8> restored;    // bloques que vienen del proyecto guardado (una captura nueva los reemplaza)
    bool heardFromCapture (size_t b) const { return b < restored.size() && restored[b] == 0; }
    std::map<int, Rendered::Ptr> rendered;
    std::map<int, std::pair<int, juce::String>> failed;              // id -> (version, motivo)
    std::map<int, std::shared_ptr<std::atomic<int>>> latestVersion;   // para saltar trabajos viejos
    int nextId = 1;
public:
    bool getRegionMix (int regionId, bool withFx, juce::AudioBuffer<float>& out) const;
private:
    std::vector<TimelineEnding> endings;
    float detSens = 50.0f, detGap = 300.0f;
public:
    float maxWordMs = 900.0f;      // un final = la ultima palabra (como mucho esto)
private:

    // cambio de sonido mientras suena: el hilo de audio cruza lo viejo con lo nuevo (15 ms), sin click
    static void mixSet (const PlaySet*, juce::int64 pos, int n, float* g, float* wl, float* wr) noexcept;
    PlaySet* heardSet = nullptr; PlaySet* fadeSet = nullptr; int fadeLeft = 0; juce::uint32 lastPlayMs = 0;
    std::atomic<PlaySet*> live { nullptr };
    PlaySet::Ptr current;
    std::vector<std::pair<PlaySet::Ptr, juce::int64>> graveyard;

    juce::ThreadPool pool { 1 };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Timeline)
};
