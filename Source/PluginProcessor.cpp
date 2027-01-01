#include "PluginProcessor.h"
#include "FxRender.h"
#include "PluginEditor.h"
#include "StudioEditor.h"
#include "TestSignals.h"
#include <cstring>

//==============================================================================
float measureTailLoudnessDb (const std::map<juce::String, float>& values, double sr)
{
    TailEngine e;
    e.prepare (sr, 512);
    auto get = [&values] (const char* id) -> float
    {
        if (std::strcmp (id, "amount") == 0) return 0.7f;     // se mide con INTENSIDAD y MIX fijos:
        if (std::strcmp (id, "mix") == 0)    return 1.0f;     // asi esos knobs siguen funcionando
        if (std::strcmp (id, "trim") == 0)   return 0.0f;
        auto it = values.find (id);
        if (it != values.end()) return it->second;
        auto* s = findSpec (id);
        return s != nullptr ? s->def : 0.0f;
    };
    const auto s = TailEngine::makeSettings (get, 120.0, sr);

    juce::AudioBuffer<float> word;
    testsignals::makeSpeechWord (word, sr);
    const int len = word.getNumSamples();
    juce::AudioBuffer<float> ring (2, len + 16);
    ring.clear();
    for (int c = 0; c < 2; ++c) ring.copyFrom (c, 0, word, c, 0, len);
    e.trigger (ring, ring.getNumSamples(), 0, len, s);

    // loudness "momentaneo": RMS en ventanas de 400 ms, nos quedamos con el maximo
    const int block = 512, winBlocks = juce::jmax (1, (int) (0.4 * sr / block));
    std::vector<double> energies;
    juce::AudioBuffer<float> io (2, block);
    const int maxBlocks = (int) (9.0 * sr / block);
    for (int b = 0; b < maxBlocks && e.isActive(); ++b)
    {
        io.clear();
        e.process (io, block, s);
        double sum = 0;
        for (int c = 0; c < 2; ++c) { auto* d = io.getReadPointer (c); for (int i = 0; i < block; ++i) sum += d[i] * d[i]; }
        energies.push_back (sum * 0.5);
    }
    double best = 0, run = 0;
    for (size_t i = 0; i < energies.size(); ++i)
    {
        run += energies[i];
        if (i >= (size_t) winBlocks) run -= energies[i - (size_t) winBlocks];
        best = juce::jmax (best, run / (winBlocks * block));
    }
    const double ref = testsignals::rms (word);
    return (float) (10.0 * std::log10 (best + 1e-12) - 20.0 * std::log10 (ref + 1e-12));
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout LastBarFXProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& s : paramSpecs())
    {
        const ParameterID pid { s.id, 1 };
        const auto name = String::fromUTF8 (s.name);
        if (s.kind == ParamSpec::Bool)
            l.add (std::make_unique<AudioParameterBool> (pid, name, s.def > 0.5f));
        else if (s.kind == ParamSpec::Choice)
            l.add (std::make_unique<AudioParameterChoice> (pid, name, StringArray::fromTokens (String::fromUTF8 (s.choices), "|", ""), (int) s.def));
        else
        {
            NormalisableRange<float> r (s.lo, s.hi);
            if (s.centre > 0) r.setSkewForCentre (s.centre);
            l.add (std::make_unique<AudioParameterFloat> (pid, name, r, s.def));
        }
    }
    return l;
}

LastBarFXProcessor::LastBarFXProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LastBarFX", createLayout()),
      chains (presets.getPresetFolder().getSiblingFile ("Chains"))
{
    for (auto& s : paramSpecs())
        raw.push_back (apvts.getRawParameterValue (s.id));

    applyPreset ("f:" + getFactoryPresets().front().name);
    undo.clearUndoHistory();
    stable = takeSnapshot();
    timeline.renderFn = &LastBarFXProcessor::renderLayers;
    timeline.tempoFn = [this] { return tempo(); };
    timeline.onPrepared = [this] { recorder.placeAll(); };
    startTimerHz (5);
}

LastBarFXProcessor::~LastBarFXProcessor()
{
    stopTimer();
    alive->store (false);
    calibrator.removeAllJobs (true, 3000);
}

float LastBarFXProcessor::p (const char* id) const
{
    const auto& specs = paramSpecs();
    for (size_t i = 0; i < specs.size(); ++i)
        if (std::strcmp (specs[i].id, id) == 0)
            return raw[i]->load();
    jassertfalse;
    return 0.0f;
}

bool LastBarFXProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void LastBarFXProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (64, samplesPerBlock);
    ringSize = (int) (4.0 * sampleRate);
    ring.setSize (2, ringSize);
    ring.clear();
    wetBuf.setSize (2, maxBlock);
    tlBuf.setSize (2, maxBlock);
    tlGain.reset (sampleRate, 0.02);
    tlGain.setCurrentAndTargetValue (1.0f);
    timeline.prepare (sampleRate);
    recorder.prepare (sampleRate);
    now = ringSize;
    detector.prepare (sampleRate);
    engine.prepare (sampleRate, maxBlock);
    wetGain.reset (sampleRate, 0.05);
    wetGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (loudCompDb.load()));
    limGain = 1.0f;
    phraseCounter = 0;
    setLatencySamples (0);     // la voz seca pasa sin latencia; los efectos solo se suman
}

//==============================================================================
void LastBarFXProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer& midi)
{
    midi.clear();   // el audio pasa tal cual
}

void LastBarFXProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (numIn == 0 || ringSize == 0 || buffer.getNumChannels() == 0) return;   // nunca callar al host: el audio queda como llego
    for (int ch = numIn; ch < juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels()); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, n);                                   // salida extra = copia de la voz, no silencio

    bool isPlaying = false;
    juce::int64 tlPos = -1;
    if (auto* ph = getPlayHead())
    {
        hostCanTransport.store (ph->canControlTransport(), std::memory_order_relaxed);
        if (const int req = hostTransportRequest.exchange (0); req != 0 && ph->canControlTransport())
            ph->transportPlay (req == 1);
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store (*b); }
            if (auto ts = pos->getTimeSignature()) { sigNum.store (ts->numerator); sigDen.store (ts->denominator); }
            isPlaying = pos->getIsPlaying();
            if (auto t = pos->getTimeInSamples()) tlPos = *t;
        }
    }
    timeline.uiPlaying.store (isPlaying);
    if (tlPos >= 0) timeline.uiPlayPos.store (tlPos);
    if (isPlaying && ! wasPlaying) phraseCounter = 0;   // "cada N frases" cuenta desde el play
    wasPlaying = isPlaying;

    // disparo manual: boton (automatizable) o cualquier nota MIDI
    const bool fire = p ("fire") > 0.5f;
    if (fire && ! lastFire) detector.armed = true;
    lastFire = fire;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn()) detector.armed = true;
    midi.clear();

    // trozos de como mucho maxBlock: el host puede mandar bloques mas grandes de lo anunciado
    const int usable = juce::jmin (numIn, buffer.getNumChannels());
    float* chans[2] = { buffer.getWritePointer (0), buffer.getWritePointer (usable > 1 ? 1 : 0) };
    recorder.process (chans[0], usable > 1 ? chans[1] : nullptr, n, tlPos, isPlaying && tlPos >= 0);
    if (recorder.getState() == Recorder::State::recording && ! recorder.monitor.load (std::memory_order_relaxed)) { juce::FloatVectorOperations::clear (chans[0], n); if (chans[1] != chans[0]) juce::FloatVectorOperations::clear (chans[1], n); }
    if (isPlaying && tlPos >= 0) recorder.addTakes (chans[0], usable > 1 ? chans[1] : nullptr, n, tlPos);
    for (int off = 0; off < n; off += maxBlock)
    {
        float* io[2] = { chans[0] + off, chans[1] + off };
        processChunk (io, juce::jmin (2, usable), juce::jmin (maxBlock, n - off), midi, off,
                      isPlaying && tlPos >= 0, tlPos >= 0 ? tlPos + off : -1);
    }
}

void LastBarFXProcessor::processChunk (float* const* io, int numCh, int n, juce::MidiBuffer&, int, bool tlPlaying, juce::int64 tlPos)
{
    const bool live = liveMode.load (std::memory_order_relaxed);
    const double sr = getSampleRate();
    const int mode = (int) p ("detect");
    detector.sensitivity = p ("sens");
    detector.phraseGapMs = mode == 3 ? juce::jmax (p ("gap") * 4.0f, 1200.0f) : p ("gap");

    auto get = [this] (const char* id) { return p (id); };
    auto settings = TailEngine::makeSettings (get, bpm, sr);
    const auto wordMax = (juce::int64) (p ("wordMax") * 0.001 * sr);

    const float* inL = io[0];
    const float* inR = io[numCh > 1 ? 1 : 0];
    auto* rl = ring.getWritePointer (0);
    auto* rr = ring.getWritePointer (1);
    float inPk = 0;

    for (int i = 0; i < n; ++i, ++now)
    {
        const int w = (int) (now % ringSize);
        rl[w] = inL[i]; rr[w] = inR[i];
        const float x = juce::jmax (std::abs (inL[i]), std::abs (inR[i]));
        inPk = juce::jmax (inPk, x);

        PhraseDetector::Event ev;
        const int type = detector.process (x, now, ev);
        if (type == 0 || ! live) continue;      // en linea de tiempo no se dispara en vivo

        bool doFire = type == 2;
        if (type == 1)
        {
            ++phraseCounter;
            const int every = mode == 1 ? 2 : mode == 2 ? 4 : 1;
            doFire = mode != 4 && (phraseCounter % every) == 0;
        }
        if (! doFire) continue;

        const juce::int64 end   = juce::jmin (ev.wordEnd, now);
        const juce::int64 start = juce::jmax (ev.wordStart, end - wordMax, now - ringSize + 1);
        engine.trigger (ring, ringSize, start, end, settings);
        detector.lastFired = ev.wordStart;
        detector.armed = false;
        uiTriggerCount.fetch_add (1);
    }

    // la cola va a su propio buffer; luego se mezcla con el seco
    juce::AudioBuffer<float> wet (wetBuf.getArrayOfWritePointers(), 2, n);
    wet.clear();

    // LINEA DE TIEMPO: guarda la voz seca en su posicion y suma los efectos ya preparados
    juce::AudioBuffer<float> tl (tlBuf.getArrayOfWritePointers(), 2, n);
    tl.clear();
    if (tlPlaying)
    {
        timeline.capture (tlPos, inL, numCh > 1 ? inR : nullptr, n);
        timeline.play (tlPos, io[0], numCh > 1 ? io[1] : nullptr, tl.getWritePointer (0), tl.getWritePointer (1), n, p ("bypass") < 0.5f);
    }
    else timeline.renderAudition (tl.getWritePointer (0), tl.getWritePointer (1), n);
    const float* tL = tl.getReadPointer (0);
    const float* tR = tl.getReadPointer (1);
    settings.duckNow = p ("duck") > 0.5f && detector.voiced;
    engine.process (wet, n, settings);

    const bool smart = p ("smart") > 0.5f;
    const bool bypass = p ("bypass") > 0.5f;
    tlGain.setTargetValue (bypass ? 0.0f : 1.0f);
    wetGain.setTargetValue (bypass ? 0.0f : (smart ? juce::Decibels::decibelsToGain (loudCompDb.load()) : 1.0f));

    // Proteccion: si el efecto produjera valores invalidos (NaN/inf), se descarta y la voz pasa intacta.
    // (comprobacion por bits: funciona aunque el compilador use matematica rapida)
    auto bad = [] (float v) { uint32_t u; std::memcpy (&u, &v, 4); return (u & 0x7f800000u) == 0x7f800000u; };
    {
        bool broken = false;
        for (int c = 0; c < 2 && ! broken; ++c) { auto* d = wet.getReadPointer (c); for (int i = 0; i < n; ++i) if (bad (d[i]) || std::abs (d[i]) > 64.0f) { broken = true; break; } }
        if (broken) { wet.clear(); engine.reset(); limGain = 1.0f; }
    }
    if (bad (limGain) || limGain <= 0.0f) limGain = 1.0f;
    const float* wl = wet.getReadPointer (0);
    const float* wr = wet.getReadPointer (1);
    const float ceiling = 0.966f;                                      // -0.3 dBFS
    const float rel = (float) std::exp (-1.0 / (0.12 * sr));
    float outPk = 0;
    bool clipped = false;
    for (int i = 0; i < n; ++i)
    {
        const float g = wetGain.getNextValue(), tg = tlGain.getNextValue();
        float l, r;
        if (numCh > 1) { l = io[0][i] + wl[i] * g + tL[i] * tg; r = io[1][i] + wr[i] * g + tR[i] * tg; }
        else           { l = r = io[0][i] + 0.5f * (wl[i] * g + wr[i] * g + (tL[i] + tR[i]) * tg); }
        if (bad (l) || bad (r)) { l = io[0][i]; r = numCh > 1 ? io[1][i] : l; }   // nunca devolver basura ni silencio

        const float pk = juce::jmax (std::abs (l), std::abs (r));
        if (pk > 1.0f) clipped = true;
        if (smart)
        {
            // limitador de seguridad: solo actua si la suma se acerca a 0 dBFS
            if (pk * limGain > ceiling) limGain = ceiling / pk;
            else limGain += (1.0f - limGain) * (1.0f - rel);
            l *= limGain; r *= limGain;
        }
        io[0][i] = l;
        if (numCh > 1) io[1][i] = r;
        outPk = juce::jmax (outPk, std::abs (l), std::abs (r));
    }
    if (clipped && ! smart) clipFlag.store (true);
    if (outPk > 1.0f) clipFlag.store (true);

    inPeak.store (juce::jmax (inPeak.load(), inPk));
    outPeak.store (juce::jmax (outPeak.load(), outPk));
    uiEnvDb.store (detector.envDb);
    uiThresholdDb.store (detector.thresholdDb);
    uiVoiced.store (detector.voiced);
    uiArmed.store (detector.armed);
}

//==============================================================================
std::map<juce::String, float> LastBarFXProcessor::currentValues() const
{
    std::map<juce::String, float> v;
    const auto& specs = paramSpecs();
    for (size_t i = 0; i < specs.size(); ++i)
        if (specs[i].inPreset) v[specs[i].id] = raw[i]->load();
    return v;
}

void LastBarFXProcessor::loadValues (const std::map<juce::String, float>& values)
{
    for (auto& [id, val] : values)
        if (auto* prm = apvts.getParameter (id))
        {
            const float norm = prm->convertTo0to1 (val);
            if (std::abs (prm->getValue() - norm) > 1.0e-6f)
                prm->setValueNotifyingHost (norm);
        }
}

void LastBarFXProcessor::applyPreset (const juce::String& key)
{
    auto* pr = presets.find (key);
    if (pr == nullptr) return;
    loadValues (pr->v);
    presetKey = key;
    presets.addRecent (key);
    commitUndo();
}

namespace
{
    struct SnapshotAction : juce::UndoableAction
    {
        SnapshotAction (LastBarFXProcessor& p, LastBarFXProcessor::Snapshot b, LastBarFXProcessor::Snapshot a) : proc (p), before (std::move (b)), after (std::move (a)) {}
        bool perform() override { proc.restoreSnapshot (after); return true; }
        bool undo() override    { proc.restoreSnapshot (before); return true; }
        LastBarFXProcessor& proc;
        LastBarFXProcessor::Snapshot before, after;
    };
}

LastBarFXProcessor::Snapshot LastBarFXProcessor::takeSnapshot() const
{
    Snapshot s;
    const auto& specs = paramSpecs();
    for (size_t i = 0; i < specs.size(); ++i)
        if (std::strcmp (specs[i].id, "fire") != 0 && std::strcmp (specs[i].id, "bypass") != 0)
            s.values[specs[i].id] = raw[i]->load();
    s.key = presetKey;
    return s;
}

void LastBarFXProcessor::restoreSnapshot (const Snapshot& s)
{
    loadValues (s.values);
    presetKey = s.key;
    stable = s;
}

void LastBarFXProcessor::commitUndo()
{
    auto now = takeSnapshot();
    if (now == stable) return;
    undo.beginNewTransaction();
    undo.perform (new SnapshotAction (*this, stable, now));
    stable = now;
}

bool LastBarFXProcessor::isModified() const
{
    auto* pr = getCurrentPreset();
    if (pr == nullptr) return true;
    for (auto& [id, val] : currentValues())
        if (auto* prm = apvts.getParameter (id))
            if (std::abs (prm->convertTo0to1 (val) - prm->convertTo0to1 (pr->get (id.toRawUTF8()))) > 0.002f)
                return true;
    return false;
}

TailPreset LastBarFXProcessor::snapshot (const juce::String& name) const
{
    TailPreset t;
    if (auto* cur = getCurrentPreset()) { t.genres = cur->genres; t.position = cur->position; t.description = cur->description; }
    t.name = name;
    t.family = "Mis presets";
    t.v = currentValues();
    return t;
}

//==== A/B ====
static juce::ValueTree storeSlot (const std::map<juce::String, float>& v, const juce::String& key)
{
    juce::ValueTree t ("Slot");
    t.setProperty ("key", key, nullptr);
    for (auto& [id, val] : v) t.setProperty (juce::Identifier (id), val, nullptr);
    return t;
}

void LastBarFXProcessor::selectSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot) return;
    slots[activeSlot] = storeSlot (currentValues(), presetKey);
    if (! slots[slot].isValid()) slots[slot] = slots[activeSlot].createCopy();
    activeSlot = slot;
    std::map<juce::String, float> v;
    for (auto& [id, val] : currentValues())
        v[id] = (float) slots[slot].getProperty (juce::Identifier (id), val);
    loadValues (v);
    presetKey = slots[slot].getProperty ("key").toString();
    commitUndo();
}

void LastBarFXProcessor::copySlot (int from, int to)
{
    slots[activeSlot] = storeSlot (currentValues(), presetKey);
    if (! slots[from].isValid()) slots[from] = slots[activeSlot].createCopy();
    slots[to] = slots[from].createCopy();
    if (to == activeSlot)
    {
            std::map<juce::String, float> v;
        for (auto& [id, val] : currentValues()) v[id] = (float) slots[to].getProperty (juce::Identifier (id), val);
        loadValues (v);
        presetKey = slots[to].getProperty ("key").toString();
        commitUndo();
    }
}

void LastBarFXProcessor::swapSlots()
{
    slots[activeSlot] = storeSlot (currentValues(), presetKey);
    if (! slots[1 - activeSlot].isValid()) slots[1 - activeSlot] = slots[activeSlot].createCopy();
    std::swap (slots[0], slots[1]);
    std::map<juce::String, float> v;
    for (auto& [id, val] : currentValues()) v[id] = (float) slots[activeSlot].getProperty (juce::Identifier (id), val);
    loadValues (v);
    presetKey = slots[activeSlot].getProperty ("key").toString();
    commitUndo();
}

juce::String LastBarFXProcessor::slotPresetKey (int slot) const
{
    if (slot == activeSlot) return presetKey;
    return slots[slot].isValid() ? slots[slot].getProperty ("key").toString() : presetKey;
}

//==== Smart loudness: re-mide en segundo plano cuando cambia el sonido ====
void LastBarFXProcessor::timerCallback()
{
    // linea de tiempo: el tempo de FL manda en los efectos (aunque la ventana este cerrada)
    {
        const auto now = tempo();
        auto differs = [] (const Tempo& x, const Tempo& y) { return std::abs (x.bpm - y.bpm) > 0.004 || std::abs (x.offset - y.offset) > 2; };
        // si el tempo se esta moviendo (automatizado en FL, o arrastrando), se espera a que pare para no rehacer todo sin fin
        if (differs (now, seenTempo)) { seenTempo = now; if (! bpmManual.load()) hostMoves = juce::jmin (40, hostMoves + 4); }
        else
        {
            hostMoves = juce::jmax (0, hostMoves - 1);
            if (differs (now, usedTempo) || std::abs (now.bpm - timeline.bpm) > 0.004 || now.offset != timeline.gridOffset) { usedTempo = now; timeline.bpm = now.bpm; timeline.gridOffset = now.offset; timeline.rerenderAll(); }
        }
        if (const bool m = hostMoves > 10; m != hostTempoMoves.load()) { hostTempoMoves.store (m); if (onTempo) onTempo(); }
        timeline.maxWordMs = p ("wordMax");
        timeline.setDetection (p ("sens"), p ("gap"));
    }
    static constexpr int settleMs = 300;
    auto cur = currentValues();
    const auto t = juce::Time::currentTimeMillis();
    static thread_local std::map<juce::String, float>* dummy = nullptr; juce::ignoreUnused (dummy);
    if (cur == lastCalibrated) { lastChangeMs = 0; return; }
    if (lastChangeMs == 0) { lastChangeMs = t; return; }
    if (t - lastChangeMs < settleMs) return;

    lastCalibrated = cur;
    lastChangeMs = 0;
    calibrator.removeAllJobs (false, 0);
    calibrator.addJob ([this, cur]
    {
        const float measured = measureTailLoudnessDb (cur, 48000.0);
        // objetivo: la cola ~4 dB por debajo de la palabra (presencia sin tapar la voz)
        loudCompDb.store (juce::jlimit (-18.0f, 12.0f, -4.0f - measured));
    });
}

//==============================================================================
int LastBarFXProcessor::getNumPrograms() { return (int) getFactoryPresets().size(); }

int LastBarFXProcessor::getCurrentProgram()
{
    const auto& ps = getFactoryPresets();
    for (int i = 0; i < (int) ps.size(); ++i)
        if (presetKey == "f:" + ps[(size_t) i].name) return i;
    return 0;
}

void LastBarFXProcessor::setCurrentProgram (int index)
{
    const auto& ps = getFactoryPresets();
    // FL vuelve a elegir el programa actual al abrir el proyecto: eso NO debe borrar lo ajustado
    if (index == getCurrentProgram() && presetKey.startsWith ("f:")) return;
    if (juce::isPositiveAndBelow (index, (int) ps.size()))
        applyPreset ("f:" + ps[(size_t) index].name);
}

const juce::String LastBarFXProcessor::getProgramName (int index)
{
    const auto& ps = getFactoryPresets();
    return juce::isPositiveAndBelow (index, (int) ps.size()) ? ps[(size_t) index].name : juce::String();
}

void LastBarFXProcessor::tagVoice (double a, double b, Voice kind)
{
    if (b <= a) { trackVoice = kind; voiceTags.clear(); return; }
    std::vector<VoiceTag> keep;
    for (auto& t : voiceTags)
    {
        if (t.end <= a || t.start >= b) { keep.push_back (t); continue; }
        if (t.start < a) keep.push_back ({ t.start, a, t.kind });
        if (t.end > b) keep.push_back ({ b, t.end, t.kind });
    }
    keep.push_back ({ a, b, kind }); voiceTags = std::move (keep);
}
LastBarFXProcessor::Voice LastBarFXProcessor::voiceAt (double s) const
{
    for (auto& t : voiceTags) if (s >= t.start && s < t.end) return t.kind;
    return trackVoice;
}

void LastBarFXProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetKey", presetKey, nullptr);
    state.setProperty ("activeSlot", activeSlot, nullptr);
    state.removeChild (state.getChildWithName ("Slots"), nullptr);
    juce::ValueTree s ("Slots");
    for (int i = 0; i < 2; ++i)
        if (slots[i].isValid()) { auto c = slots[i].createCopy(); c.setProperty ("index", i, nullptr); s.appendChild (c, nullptr); }
    state.appendChild (s, nullptr);
    state.removeChild (state.getChildWithName ("Timeline"), nullptr);
    state.appendChild (timeline.toValueTree(), nullptr);
    state.setProperty ("liveMode", liveMode.load(), nullptr);
    state.removeChild (state.getChildWithName ("VoiceDNA"), nullptr);
    juce::ValueTree vd ("VoiceDNA"); vd.setProperty ("track", (int) trackVoice, nullptr);
    for (auto& v : voiceTags) { juce::ValueTree t ("Tag"); t.setProperty ("start", v.start, nullptr); t.setProperty ("end", v.end, nullptr); t.setProperty ("voice", (int) v.kind, nullptr); vd.appendChild (t, nullptr); }
    state.appendChild (vd, nullptr);
    state.setProperty ("manualBpm", manualBpm, nullptr);
    state.setProperty ("bpmManual", bpmManual.load(), nullptr);
    state.setProperty ("beatOffsetMs", beatOffsetMs.load(), nullptr);
    state.setProperty ("tempoMult", tempoMult.load(), nullptr);
    state.setProperty ("exportBits", exportBits, nullptr);
    state.removeChild (state.getChildWithName ("Takes"), nullptr);
    state.appendChild (recorder.toValueTree(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void LastBarFXProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    presetKey = state.getProperty ("presetKey", presetKey).toString();
    activeSlot = juce::jlimit (0, 1, (int) state.getProperty ("activeSlot", 0));
    slots[0] = slots[1] = {};
    auto s = state.getChildWithName ("Slots");
    for (auto c : s)
    {
        const int i = juce::jlimit (0, 1, (int) c.getProperty ("index", 0));
        slots[i] = c.createCopy();
        slots[i].removeProperty ("index", nullptr);
    }
    state.removeChild (s, nullptr);
    liveMode.store ((bool) state.getProperty ("liveMode", false));
    {
        auto vd = state.getChildWithName ("VoiceDNA"); auto kind = [] (const juce::var& v) { return (Voice) juce::jlimit (0, 4, (int) v); };
        trackVoice = kind (vd.getProperty ("track", 0)); voiceTags.clear();
        for (auto t : vd) voiceTags.push_back ({ (double) t.getProperty ("start", 0.0), (double) t.getProperty ("end", 0.0), kind (t.getProperty ("voice", 0)) });
        state.removeChild (vd, nullptr);
    }
    auto tlTree = state.getChildWithName ("Timeline").createCopy();
    state.removeChild (state.getChildWithName ("Timeline"), nullptr);
    state.removeProperty ("liveMode", nullptr);
    manualBpm = (double) state.getProperty ("manualBpm", 0.0);
    bpmManual.store ((bool) state.getProperty ("bpmManual", false));
    beatOffsetMs.store (juce::jlimit (-4000.0, 4000.0, (double) state.getProperty ("beatOffsetMs", 0.0)));
    { const double m = state.getProperty ("tempoMult", 1.0); tempoMult.store (m == 0.5 || m == 2.0 ? m : 1.0); }
    exportBits = state.getProperty ("exportBits", 24);
    auto takeTree = state.getChildWithName ("Takes").createCopy(); state.removeChild (state.getChildWithName ("Takes"), nullptr);
    for (auto* k : { "beatOffsetMs", "tempoMult", "exportBits" }) state.removeProperty (k, nullptr);
    state.removeProperty ("manualBpm", nullptr);
    state.removeProperty ("bpmManual", nullptr);
    apvts.replaceState (state);
    timeline.fromValueTree (tlTree);
    recorder.fromValueTree (takeTree);
    undo.clearUndoHistory();
    stable = takeSnapshot();
}

juce::AudioProcessorEditor* LastBarFXProcessor::createEditor() { return new insane::Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LastBarFXProcessor(); }

//==============================================================================
FxLayer LastBarFXProcessor::makeLayer (const juce::String& key) const
{
    FxLayer l;
    l.presetKey = key;
    if (auto* pr = presets.find (key)) { l.name = pr->name; l.values = pr->v; }
    l.values["amount"] = p ("amount");
    l.values["mix"] = 1.0f;
    return l;
}

// Hilo de fondo: renderiza la parte con todas sus capas (ver FxRender.cpp)
void LastBarFXProcessor::renderLayers (const Timeline::RenderIn& in, Timeline::RenderOut& out)
{
    fx::Result r;
    fx::render (fx::Source { in.audio, in.sr, in.tempo.bpm, in.start, in.tempo.offset }, in.layers, r);
    out.wet = std::move (r.wet);
    out.wetOffset = r.wetOffset;
    out.dryGain = std::move (r.dryGain);
}

//==============================================================================
// SMART BPM
void LastBarFXProcessor::setManualTempo (double b)
{
    manualBpm = juce::jlimit (30.0, 300.0, std::round (b * 100.0) / 100.0);
    bpmManual.store (true);
    if (onTempo) onTempo();
}

void LastBarFXProcessor::followHost() { bpmManual.store (false); if (onTempo) onTempo(); }

void LastBarFXProcessor::detectTempo (juce::int64 from, juce::int64 to)
{
    const double sr = timeline.getSampleRate(); if (sr <= 0 || detected.running) return;
    if (to <= from) { from = 0; to = timeline.getMaxPos(); }
    // se saltan los silencios largos del principio: el analisis empieza donde hay voz
    while (from + 256 < to && timeline.getPeak ((int) (from >> Timeline::peakShift)) < 0.05f) from += 256;
    auto x = std::make_shared<std::vector<float>> ((size_t) std::max<juce::int64> (0, to - from)); for (size_t i = 0; i < x->size(); ++i) (*x)[i] = timeline.getSampleAt (from + (juce::int64) i);
    detected = {}; detected.running = true; detected.seconds = (double) x->size() / sr; detected.from = from; const int run = ++detectRun; if (onTempo) onTempo();
    calibrator.addJob ([this, x, sr, from, run, a = alive, hint = hostBpm.load()]
    {
        auto e = tempotools::detect (tempotools::onsets (x->data(), (juce::int64) x->size(), sr), hint);
        if (e.bpm > 0)
        {
            e.bpm = std::round (e.bpm * 100.0) / 100.0;                                                       // desfase respecto al inicio del proyecto
            const double beat = 60000.0 / e.bpm; double o = std::fmod (e.offsetMs + (double) from * 1000.0 / sr, beat); if (o > beat / 2) o -= beat; if (o < -beat / 2) o += beat; e.offsetMs = o;
        }
        juce::MessageManager::callAsync ([this, a, e, run] { if (! a->load() || run != detectRun) return; detected.e = e; detected.running = false; detected.done = true; if (onTempo) onTempo(); });
    });
}

void LastBarFXProcessor::useDetected (bool bpmToo)
{
    if (! detected.done || detected.e.bpm <= 0) return;
    if (bpmToo)
    {
        if (hostBpm.load() > 0 && std::abs (hostBpm.load() - detected.e.bpm) < 0.06) bpmManual.store (false);      // es el de FL: seguirlo
        else { manualBpm = juce::jlimit (30.0, 300.0, detected.e.bpm); bpmManual.store (true); }
        tempoMult.store (1.0);
    }
    beatOffsetMs.store (detected.e.offsetMs);
    if (onTempo) onTempo();
}

void LastBarFXProcessor::alignToTransients()
{
    const double sr = timeline.getSampleRate(); const auto n = timeline.getMaxPos(); if (sr <= 0 || n < (juce::int64) sr) return;
    std::vector<float> x ((size_t) n); for (size_t i = 0; i < x.size(); ++i) x[i] = timeline.getSampleAt ((juce::int64) i);
    beatOffsetMs.store (tempotools::alignOffsetMs (tempotools::onsets (x.data(), n, sr), effectiveBpm()));
    if (onTempo) onTempo();
}

//==============================================================================
juce::File LastBarFXProcessor::exportTo (const exporter::Options& o, const juce::File& folder)
{
    exporter::Audio a; if (! exporter::render (timeline, &recorder, o, exportClock(), a)) return {};
    return exporter::write (a, folder, o.bits);
}

ChainPreset LastBarFXProcessor::chainFromZone (int region, const juce::String& name, const juce::String& genre, const juce::String& description) const
{
    ChainPreset p; p.name = name; p.genre = genre; p.description = description; p.tempoMult = tempoMult.load(); p.bpm = effectiveBpm();
    if (auto* r = timeline.findRegion (region)) { p.layers = r->layers; if (! r->macros.empty()) p.macros = macros::toValueTree (r->macros); }
    return p;
}

bool LastBarFXProcessor::loadChain (const juce::String& key, int region)
{
    auto* p = chains.find (key); if (p == nullptr || timeline.findRegion (region) == nullptr) return false;
    timeline.pushUndo(); timeline.setLayers (region, p->layers); timeline.setMacros (region, macros::fromValueTree (p->macros));
    if (std::abs (p->tempoMult - tempoMult.load()) > 0.01) { tempoMult.store (p->tempoMult); if (onTempo) onTempo(); }
    return true;
}
