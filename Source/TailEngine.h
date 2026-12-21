#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>
#include "DSP.h"

//==============================================================================
// Motor de la cola: toma la palabra capturada y le aplica una cadena de efectos.
//
//  palabra -> [3 voces: principal + 2 armonias]  (pitch vocal granular / tape / reverse / stutter)
//          -> filtro con barrido -> saturacion (2x oversampling) -> compresor -> crush / ring
//          -> eco modulado con tono en el feedback -> chorus -> reverb FDN
//          -> limpieza (HP) -> envolvente de cola, duck, ancho estereo -> se SUMA a la voz seca
//
// La voz original nunca pasa por aqui: el seco queda intacto y sin latencia.
//==============================================================================
class TailEngine
{
public:
    struct Settings
    {
        bool  reverse = false, tape = false;
        float pitchStart = 0, pitchEnd = 0, formant = 0;
        float harm1 = 0, harm1Mix = 0, harm2 = 0, harm2Mix = 0;
        float stutMs = 0; int stutReps = 4;
        int   filtType = 0; float cutStart = 20000, cutEnd = 20000, reso = 0.9f;
        float drive = 0, comp = 0, crush = 0, ringHz = 0;
        float echoSamples = 13000, echoFb = 0, echoTone = 9000, echoMod = 0; bool pingpong = false;
        float revMix = 0, revSize = 0.5f, revDamp = 0.4f, revPre = 20; bool freeze = false;
        float widthStart = 1, width = 1, chorus = 0;
        float tailSec = 3, gain = 1, lowCut = 110;
        bool  duckNow = false;
    };

    // Construye los ajustes a partir de cualquier fuente de valores (parametros vivos,
    // un preset guardado, el slot A/B...). Aqui vive el macro de INTENSIDAD.
    static Settings makeSettings (const std::function<float (const char*)>& get, double bpm, double sampleRate);

    void prepare (double sampleRate, int maxBlock);
    void reset();
    void trigger (const juce::AudioBuffer<float>& ring, int ringSize, juce::int64 start, juce::int64 end, const Settings& s);
    void process (juce::AudioBuffer<float>& io, int numSamples, const Settings& s);
    bool isActive() const { return active; }
    double getSampleRate() const { return sr; }

    static constexpr int numPeaks = 96;
    std::array<std::atomic<float>, numPeaks> peaks {};
    std::atomic<int> captureCount { 0 };

private:
    void renderVoices (float* L, float* R, int n, const Settings& s);

    struct Grain { double centre = 0, rate = 1; int t = 0, len = 0; float gain = 0; bool on = false; };
    struct Voice
    {
        bool on = false, spawning = false;
        int reps = 0;
        double src = 0.0, nextGrain = 0.0;
        std::array<Grain, 12> grains;
    };

    double sr = 44100.0;
    int maxBlock = 512;
    juce::AudioBuffer<float> word, wet;
    int wordLen = 0, segStart = 0, segLen = 0;
    std::array<float, 2048> rmsScratch {};
    double period = 0.0;                 // periodo fundamental de la palabra (0 = sin tono claro)
    std::array<Voice, 3> voices;
    bool playing = false, active = false, releasing = false;
    juce::int64 elapsed = 0, playerEndAt = -1;

    juce::dsp::StateVariableTPTFilter<float> filter;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    float compEnv = 0;
    float crushHoldL = 0, crushHoldR = 0; int crushCounter = 0;
    double ringPhase = 0, lfoPhase = 0, echoLfo = 0;
    juce::AudioBuffer<float> delay, chorusBuf;
    int delayWrite = 0, chorusWrite = 0;
    float echoCur = 0;
    lbfx::OnePole crushSmL, crushSmR, echoToneL, echoToneR, hp1L, hp1R, hp2L, hp2R;
    lbfx::FdnReverb reverb;
    juce::SmoothedValue<float> gainSm, driveSm, widthSm;
    float duckGain = 1.0f, releaseGain = 1.0f;
};
