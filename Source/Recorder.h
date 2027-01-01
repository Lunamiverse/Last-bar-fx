#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <vector>
#include "Timeline.h"

//==============================================================================
// GRABADORA: guarda lo que entra al plugin en tomas. Cada toma vive en su sitio del proyecto: se mezcla con
// la entrada ANTES de la linea de tiempo, asi que las zonas y efectos la tratan como la voz de siempre.
// El hilo de audio no reserva memoria: la memoria se pide al armar, y las tomas se leen de una lista inmutable.
//==============================================================================
class Recorder
{
public:
    struct Take
    {
        int id = 0; juce::String name; juce::int64 pos = 0; double sr = 48000; bool active = true;
        std::shared_ptr<juce::AudioBuffer<float>> audio;
        juce::int64 end() const { return pos + (audio != nullptr ? audio->getNumSamples() : 0); }
    };
    static constexpr double maxSeconds = 180.0;
    enum class State { idle, recording, full };

    explicit Recorder (Timeline& t) : tl (t) {}

    //==== hilo de mensajes ====
    void prepare (double sampleRate);
    bool start (juce::int64 cursorPos);              // cursorPos: donde queda la toma si FL esta parado
    int stop();                                      // id de la toma nueva (0 = no habia audio)
    bool isRecording() const { return state.load() != (int) State::idle; }
    State getState() const { return (State) state.load(); }
    double seconds() const { return sr > 0 ? (double) written.load() / sr : 0; }
    juce::int64 recordPos() const { return startPos.load(); }
    // forma de onda de lo que se esta grabando (hilo de mensajes, solo lo ya escrito)
    float livePeak (double a01, double b01) const;
    std::atomic<bool> monitor { true };              // false = mientras grabas no sale tu voz en directo
    std::atomic<float> level { 0 };

    const std::vector<Take>& getTakes() const { return takes; }
    const Take* find (int id) const { for (auto& t : takes) if (t.id == id) return &t; return nullptr; }
    void setActive (int id, bool on);                // encender una apaga las que se pisan con ella
    void moveTake (int id, juce::int64 pos);
    void renameTake (int id, const juce::String& n);
    void removeTake (int id);
    bool undoRemove();                               // recupera la ultima toma borrada
    bool canUndoRemove() const { return removed.audio != nullptr; }
    std::function<void()> onChange;

    void placeAll();                                 // al abrir el proyecto: dibuja las tomas donde no hay voz capturada
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

    //==== hilo de audio ====
    void process (const float* l, const float* r, int n, juce::int64 pos, bool playing) noexcept;
    void addTakes (float* l, float* r, int n, juce::int64 pos) noexcept;

private:
    struct PlaySet : juce::ReferenceCountedObject { using Ptr = juce::ReferenceCountedObjectPtr<PlaySet>; std::vector<Take> items; };
    void publish();
    void place (const Take&, bool on, bool replace);
    void overlapOff (const Take&);

    Timeline& tl; double sr = 0;
    juce::AudioBuffer<float> buf; std::atomic<int> state { 0 }, written { 0 }; std::atomic<juce::int64> startPos { -1 }; std::atomic<bool> wasPlaying { false };
    std::atomic<int> inside { 0 }; juce::int64 cursor = 0;
    std::vector<Take> takes; Take removed; int nextId = 1;
    std::atomic<PlaySet*> live { nullptr }; PlaySet::Ptr current; std::vector<std::pair<PlaySet::Ptr, juce::int64>> graveyard;
};
