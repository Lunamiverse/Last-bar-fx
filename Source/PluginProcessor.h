#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "ParamSpec.h"
#include "Presets.h"
#include "PresetManager.h"
#include "PhraseDetector.h"
#include "Timeline.h"
#include "TailEngine.h"

//==============================================================================
// Mide cuanto suena la cola de un preset (offline, en otro hilo) para igualar el volumen
// entre presets (SMART PRESET LOUDNESS). Devuelve dB de la cola respecto a la palabra.
float measureTailLoudnessDb (const std::map<juce::String, float>& values, double sampleRate = 48000.0);

//==============================================================================
class LastBarFXProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    LastBarFXProcessor();
    ~LastBarFXProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "INSANE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==== presets / A-B / undo (hilo de mensajes) ====
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // Undo/Redo propio: guarda "fotos" completas antes/despues de cada accion del usuario
    // (knob soltado, boton, preset, A/B). No depende del timer interno de JUCE.
    struct Snapshot { std::map<juce::String, float> values; juce::String key; bool operator== (const Snapshot& o) const { return values == o.values && key == o.key; } };
    Snapshot takeSnapshot() const;
    void restoreSnapshot (const Snapshot&);
    void commitUndo();

    void applyPreset (const juce::String& key);
    juce::String getPresetKey() const { return presetKey; }
    const TailPreset* getCurrentPreset() const { return presets.find (presetKey); }
    bool isModified() const;
    void restorePreset() { applyPreset (presetKey); }
    TailPreset snapshot (const juce::String& name) const;     // ajustes actuales como preset

    int  getActiveSlot() const { return activeSlot; }
    void selectSlot (int slot);       // 0 = A, 1 = B
    void copySlot (int from, int to);
    void swapSlots();
    juce::String slotPresetKey (int slot) const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    //==== lectura para la UI (escrito por el hilo de audio) ====
    std::atomic<float> uiEnvDb { -100.0f }, uiThresholdDb { -42.0f };
    std::atomic<bool> uiVoiced { false }, uiArmed { false };
    std::atomic<int> uiTriggerCount { 0 };
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<bool> clipFlag { false };
    std::atomic<float> loudCompDb { 0.0f };     // compensacion actual del Smart Mix
    TailEngine engine;

    //==== LINEA DE TIEMPO (modo principal) ====
    Timeline timeline;
    std::atomic<bool> liveMode { false };
    //==== VOICE DNA: que voz es. El plugin no puede oir si es lead o doble: lo dice el usuario, para toda la pista o solo unos compases ====
    enum class Voice { none, lead, doubles, harmonies, adlibs };
    struct VoiceTag { double start = 0, end = 0; Voice kind = Voice::none; };      // en segundos
    Voice trackVoice = Voice::none;
    std::vector<VoiceTag> voiceTags;
    void tagVoice (double start, double end, Voice);        // end <= start = toda la pista
    Voice voiceAt (double seconds) const;

    std::atomic<double> hostBpm { 0.0 };              // 0 = el host no lo dice
    std::atomic<int> sigNum { 4 }, sigDen { 4 };
    // pedir PLAY/STOP al host (solo si el host lo permite; se ejecuta en el hilo de audio)
    std::atomic<int> hostTransportRequest { 0 };   // 0 nada, 1 play, 2 stop
    std::atomic<bool> hostCanTransport { false };
    double manualBpm = 0.0;                           // BPM puesto a mano (0 = el del host)
    // el tempo de FL SIEMPRE manda cuando FL lo da; el manual solo sirve si el host no manda tempo
    // Por defecto sigue a FL. En MANUAL (lo eliges tu, a proposito) manda tu numero; sin tempo del host, tambien.
    std::atomic<bool> bpmManual { false };
    double effectiveBpm() const
    {
        if (bpmManual.load() && manualBpm > 0) return manualBpm;
        return hostBpm.load() > 0 ? hostBpm.load() : (manualBpm > 0 ? manualBpm : 120.0);
    }     // false = linea de tiempo; true = modo en vivo de antes
    FxLayer makeLayer (const juce::String& presetKey) const;   // preset + intensidad actual
    static void renderLayers (const Timeline::RenderIn&, Timeline::RenderOut& out);
    Tempo tempo() const { return { effectiveBpm(), timeline.gridOffset }; }       // el reloj que leen todos los efectos ritmicos

private:
    void timerCallback() override;
    float p (const char* id) const;      // sin asignar memoria: seguro en el hilo de audio
    void loadValues (const std::map<juce::String, float>& values);
    std::map<juce::String, float> currentValues() const;
    void processChunk (float* const* io, int numCh, int n, juce::MidiBuffer& midi, int midiOffset, bool tlPlaying, juce::int64 tlPos);

    std::vector<std::atomic<float>*> raw;    // alineado con paramSpecs()
    juce::String presetKey;
    Snapshot stable;
    juce::ValueTree slots[2];
    int activeSlot = 0;

    // calibracion de loudness en segundo plano
    juce::ThreadPool calibrator { 1 };
    std::map<juce::String, float> lastCalibrated;
    juce::int64 lastChangeMs = 0;

    PhraseDetector detector;
    juce::AudioBuffer<float> ring, wetBuf, tlBuf;
    juce::SmoothedValue<float> tlGain;
    int ringSize = 0, maxBlock = 512;
    juce::int64 now = 0;
    int phraseCounter = 0;
    bool lastFire = false, wasPlaying = false;
    double bpm = 120.0;
    juce::SmoothedValue<float> wetGain;
    float limGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LastBarFXProcessor)
};
