// Carga el VST3 compilado como lo haria un DAW (FL Studio) y comprueba que el audio sale.
// Uso: LastBarFXHostCheck <ruta a "Last Bar FX.vst3"> <voz.wav>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static float rmsDb (const juce::AudioBuffer<float>& b)
{
    double s = 0; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) s += b.getSample (c, i) * b.getSample (c, i);
    return (float) (10.0 * std::log10 (s / juce::jmax (1, b.getNumChannels() * b.getNumSamples()) + 1e-20));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::cout << "uso: HostCheck <plugin.vst3|component> [voz.wav]\n"; return 2; }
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
    std::cout << (fails == 0 ? "TODO OK\n" : "HAY FALLOS\n");
    return fails == 0 ? 0 : 1;
}
