// Carga el VST3 compilado como lo haria un DAW (FL Studio) y comprueba que el audio sale.
// Uso: LastBarFXHostCheck <ruta a "INSANE.vst3"> <voz.wav>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

// Abre el plugin en una ventana de color chillon, como lo haria un DAW, para fotografiar lo que se ve fuera de la silueta
static int showInWindow (const juce::String& path, double seconds)
{
    juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> types; fmt.findAllTypesForFile (types, path);
    if (types.isEmpty()) { std::cout << "no encontre el plugin\n"; return 1; }
    juce::String err; auto inst = fmt.createInstanceFromDescription (*types[0], 48000.0, 512, err); if (inst == nullptr) { std::cout << err << "\n"; return 1; }
    inst->prepareToPlay (48000.0, 512); std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditor()); if (ed == nullptr) { std::cout << "sin interfaz\n"; return 1; }
    {
        struct Back : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::yellow); } } back;
        juce::DocumentWindow w ("host", juce::Colours::yellow, juce::DocumentWindow::closeButton, true); back.setSize (ed->getWidth() + 40, ed->getHeight() + 40); back.addAndMakeVisible (*ed); ed->setTopLeftPosition (20, 20);
        w.setContentNonOwned (&back, true); w.centreWithSize (w.getWidth(), w.getHeight()); w.setVisible (true); w.toFront (true);
        juce::MessageManager::getInstance()->runDispatchLoopUntil ((int) (seconds * 1000)); std::cout << "ventana " << ed->getWidth() << " x " << ed->getHeight() << "\n"; back.removeAllChildren();
    }
    ed.reset(); inst->releaseResources(); return 0;
}

struct Head : juce::AudioPlayHead
{
    juce::int64 pos = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setIsPlaying (playing); i.setTimeInSamples (pos); i.setBpm (120.0);
        i.setTimeSignature (TimeSignature { 4, 4 });
        return i;
    }
};

static float rmsRangeDb (const juce::AudioBuffer<float>& b, int from, int to)
{
    double s = 0; int n = 0;
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = juce::jmax (0, from); i < juce::jmin (to, b.getNumSamples()); ++i) { s += b.getSample (c, i) * b.getSample (c, i); ++n; }
    return (float) (10.0 * std::log10 (s / juce::jmax (1, n) + 1e-20));
}

static float rmsDb (const juce::AudioBuffer<float>& b)
{
    double s = 0; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) s += b.getSample (c, i) * b.getSample (c, i);
    return (float) (10.0 * std::log10 (s / juce::jmax (1, b.getNumChannels() * b.getNumSamples()) + 1e-20));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "uso: HostCheck <plugin.vst3|component> [voz.wav]\n"; return 2; }
    if (argc >= 3 && juce::String (argv[1]) == "--window") return showInWindow (argv[2], argc >= 4 ? juce::String (argv[3]).getDoubleValue() : 10.0);
    juce::AudioBuffer<float> voice;
    if (argc >= 3)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[2])));
        if (! rd) { std::cout << "no pude leer la voz\n"; return 2; }
        voice.setSize (2, (int) rd->lengthInSamples);
        rd->read (&voice, 0, (int) rd->lengthInSamples, 0, true, true);
    }
    else
    {   // sin wav: "frases" sinteticas (tono con vibrato, 1.2 s de voz y 0.8 s de silencio)
        voice.setSize (2, 48000 * 10); voice.clear();
        for (int i = 0; i < voice.getNumSamples(); ++i)
        {
            const double t = i / 48000.0, ph = std::fmod (t, 2.0);
            const float env = ph < 1.2 ? (float) std::sin (juce::MathConstants<double>::pi * ph / 1.2) : 0.0f;
            const float v = 0.3f * env * (float) std::sin (2.0 * juce::MathConstants<double>::pi * (220.0 * t + 0.6 * std::sin (2 * juce::MathConstants<double>::pi * 5.0 * t)));
            voice.setSample (0, i, v); voice.setSample (1, i, v);
        }
    }

    const bool isAU = juce::String (argv[1]).endsWithIgnoreCase (".component");
    std::unique_ptr<juce::AudioPluginFormat> fmtPtr;
   #if JUCE_PLUGINHOST_AU && JUCE_MAC
    if (isAU) fmtPtr = std::make_unique<juce::AudioUnitPluginFormat>();
   #endif
    if (fmtPtr == nullptr) fmtPtr = std::make_unique<juce::VST3PluginFormat>();
    juce::ignoreUnused (isAU);
    auto& fmt = *fmtPtr;
    juce::OwnedArray<juce::PluginDescription> descs;
    if (isAU)
    {
        // un AU se identifica por sus codigos, no por la ruta
        juce::StringArray ids = fmt.searchPathsForPlugins ({ "~/Library/Audio/Plug-Ins/Components" }, false, false);
        for (auto& id : ids) if (id.containsIgnoreCase ("Lwd1")) fmt.findAllTypesForFile (descs, id);
    }
    else
        fmt.findAllTypesForFile (descs, argv[1]);
    if (descs.isEmpty()) { std::cout << "FALLO: el host no encuentra el plugin\n"; return 1; }
    std::cout << "plugin: " << descs[0]->name << "  categoria: " << descs[0]->category << "  instrumento: " << (descs[0]->isInstrument ? "si" : "no")
              << "  entradas: " << descs[0]->numInputChannels << "  salidas: " << descs[0]->numOutputChannels << "\n";

    int fails = 0;
    struct Case { double sr; int block; bool mono; bool varBlocks; };
    for (auto cs : { Case { 44100, 512, false, false }, Case { 48000, 256, false, true }, Case { 44100, 1024, true, false }, Case { 96000, 128, false, true } })
    {
        juce::String err;
        auto inst = fmt.createInstanceFromDescription (*descs[0], cs.sr, cs.block, err);
        if (! inst) { std::cout << "FALLO: no se pudo crear: " << err << "\n"; ++fails; continue; }
        if (cs.mono)
        {
            juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::mono()); l.outputBuses.add (juce::AudioChannelSet::mono());
            if (! inst->setBusesLayout (l)) std::cout << "  (mono no aceptado, sigue en estereo)\n";
        }
        const int nIn = inst->getTotalNumInputChannels(), nOut = inst->getTotalNumOutputChannels();
        inst->setRateAndBufferSizeDetails (cs.sr, cs.block);
        inst->prepareToPlay (cs.sr, cs.block);
        const int len = (int) juce::jmin ((juce::int64) voice.getNumSamples(), (juce::int64) (8.0 * cs.sr));
        juce::AudioBuffer<float> in (juce::jmax (nIn, nOut), len), out (juce::jmax (nIn, nOut), len);
        in.clear();
        for (int c = 0; c < nIn; ++c) in.copyFrom (c, 0, voice, juce::jmin (c, 1), 0, juce::jmin (len, voice.getNumSamples()));
        out.makeCopyOf (in);
        juce::MidiBuffer midi; juce::Random rnd (3);
        bool nan = false;
        for (int pos = 0; pos < len;)
        {
            const int n = juce::jmin (len - pos, cs.varBlocks ? 1 + rnd.nextInt (cs.block) : cs.block);
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
            inst->processBlock (view, midi);
            pos += n;
        }
        for (int c = 0; c < out.getNumChannels(); ++c) for (int i = 0; i < len; ++i) if (! std::isfinite (out.getSample (c, i))) nan = true;
        const float iDb = rmsDb (in), oDb = rmsDb (out);
        const bool ok = ! nan && oDb > iDb - 3.0f;
        std::cout << (ok ? "OK    " : "FALLO ") << cs.sr << " Hz, bloque " << cs.block << (cs.varBlocks ? " (variable)" : "") << ", canales " << nIn << "->" << nOut
                  << ": entrada " << iDb << " dB, salida " << oDb << " dB" << (nan ? "  NaN!" : "") << "\n";
        if (! ok) ++fails;
        inst->releaseResources();
    }
    // ---- Proyecto con una zona dibujada (como al abrir un proyecto de FL guardado con una version anterior) ----
    // 1) FL reproduce la voz: el plugin la captura. 2) Se guarda el proyecto y se le anade una zona THROW
    // en la 2a frase. 3) Se abre ese proyecto y se reproduce: el eco tiene que caer 1/4 (0.5 s a 120 BPM)
    // despues del final de la zona, y nada antes.
    if (isAU) std::cout << "(la prueba del proyecto con zona se hace con el VST3: el AU usa el mismo codigo)\n";
    else
    {
        const double sr = 48000.0; const int block = 512;
        juce::String err;
        auto inst = fmt.createInstanceFromDescription (*descs[0], sr, block, err);
        if (! inst) { std::cout << "FALLO: no se pudo crear: " << err << "\n"; ++fails; }
        else
        {
            Head head;
            inst->setPlayHead (&head);
            inst->setRateAndBufferSizeDetails (sr, block);
            inst->prepareToPlay (sr, block);
            const int len = (int) (8.0 * sr);
            juce::AudioBuffer<float> in (2, len); in.clear();
            for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, voice, juce::jmin (c, voice.getNumChannels() - 1), 0, juce::jmin (len, voice.getNumSamples()));
            auto play = [&]
            {
                juce::AudioBuffer<float> out; out.makeCopyOf (in);
                juce::MidiBuffer midi;
                for (int pos = 0; pos < len; pos += block)
                {
                    head.pos = pos;
                    juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos));
                    inst->processBlock (view, midi);
                }
                return out;
            };
            play();
            juce::MemoryBlock mb; inst->getStateInformation (mb);
            // el host VST3 envuelve el estado del plugin: <VST3PluginState><IComponent>base64</IComponent>...
            auto wrap = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            juce::MemoryBlock inner;
            if (wrap != nullptr && wrap->hasTagName ("VST3PluginState"))
                if (auto* ic = wrap->getChildByName ("IComponent")) inner.fromBase64Encoding (ic->getAllSubText());
            auto xml = juce::AudioProcessor::getXmlFromBinary (inner.getData(), (int) inner.getSize());
            const int zs = (int) (2.0 * sr), ze = (int) (3.2 * sr);
            bool built = false;
            if (xml != nullptr)
                if (auto* tlx = xml->getChildByName ("Timeline"))
                {
                    juce::MemoryBlock audio ((size_t) (ze - zs) * 2);
                    auto* d = static_cast<juce::int16*> (audio.getData());
                    for (int i = zs; i < ze; ++i) d[i - zs] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, 0.5f * (in.getSample (0, i) + in.getSample (1, i))) * 32767.0f);
                    auto* r = tlx->createNewChildElement ("Region");
                    r->setAttribute ("start", zs); r->setAttribute ("end", ze);
                    r->setAttribute ("base64:audio", audio.toBase64Encoding());
                    auto* l = r->createNewChildElement ("Layer");
                    l->setAttribute ("key", "fx:throw"); l->setAttribute ("name", "THROW");
                    l->setAttribute ("a", 0.45); l->setAttribute ("b", 0.55); l->setAttribute ("c", 0.6); l->setAttribute ("size", 1.0);
                    built = true;
                }
            if (! built) { std::cout << "FALLO: el estado no trae la linea de tiempo\n"; ++fails; }
            else
            {
                juce::MemoryBlock in2; juce::AudioProcessor::copyXmlToBinary (*xml, in2);
                auto* ic = wrap->getChildByName ("IComponent");
                ic->deleteAllTextElements();
                ic->addTextElement (in2.toBase64Encoding());
                juce::MemoryBlock mb2; juce::AudioProcessor::copyXmlToBinary (*wrap, mb2);
                inst->setStateInformation (mb2.getData(), (int) mb2.getSize());
                // el efecto se prepara en segundo plano: le damos tiempo al plugin
                juce::MessageManager::getInstance()->runDispatchLoopUntil (3000);
                auto out = play();
                juce::AudioBuffer<float> diff; diff.makeCopyOf (out);
                for (int c = 0; c < 2; ++c) diff.addFrom (c, 0, in, c, 0, len, -1.0f);
                const int d0 = (int) (0.5 * sr);
                const float before = rmsRangeDb (diff, 0, zs + d0 - (int) (0.002 * sr));
                const float echo   = rmsRangeDb (diff, zs + d0, ze + d0);
                const float voiceDb = rmsRangeDb (in, zs, ze);
                // donde empieza el eco (primera muestra distinta del seco)
                int lag = -1;
                for (int i = 0; i < len && lag < 0; ++i) if (std::abs (diff.getSample (0, i)) + std::abs (diff.getSample (1, i)) > 1e-5f) lag = i - zs;
                const bool ok = before < -90.0f && echo > voiceDb - 20.0f && std::abs (lag - d0) <= (int) (0.002 * sr);
                std::cout << (ok ? "OK    " : "FALLO ") << "proyecto con zona THROW: antes del eco " << before << " dB, eco " << echo << " dB (voz " << voiceDb
                          << " dB), el eco empieza " << lag << " muestras despues del inicio de la zona (1/4 a 120 BPM = " << d0 << ")\n";
                if (! ok) ++fails;
                // y al volver a guardar, la zona sigue ahi
                juce::MemoryBlock mb3; inst->getStateInformation (mb3);
                auto w3 = juce::AudioProcessor::getXmlFromBinary (mb3.getData(), (int) mb3.getSize());
                juce::MemoryBlock i3;
                if (w3 != nullptr) if (auto* c3 = w3->getChildByName ("IComponent")) i3.fromBase64Encoding (c3->getAllSubText());
                auto x3 = juce::AudioProcessor::getXmlFromBinary (i3.getData(), (int) i3.getSize());
                const bool kept = x3 != nullptr && x3->getChildByName ("Timeline") != nullptr && x3->getChildByName ("Timeline")->getChildByName ("Region") != nullptr;
                std::cout << (kept ? "OK    " : "FALLO ") << "la zona se guarda otra vez con el proyecto\n";
                if (! kept) ++fails;
            }
            inst->releaseResources();
        }
    }

    std::cout << (fails == 0 ? "TODO OK\n" : "HAY FALLOS\n");
    return fails == 0 ? 0 : 1;
}
