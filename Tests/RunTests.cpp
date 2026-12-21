// Pruebas automaticas de LAST BAR FX.
// Uso: LastBarFXTests <carpeta_de_voces> <reporte.md>
// Procesa audio real (voces generadas) con el procesador completo, igual que lo haria FL Studio.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

namespace
{
juce::String report;
int failures = 0;
// Los literales del codigo son UTF-8 pero juce::String (const char*) los lee byte a byte:
// se reconstruyen aqui para que el reporte salga con acentos y simbolos correctos.
static juce::String fixUtf8 (const juce::String& s)
{
    // Solo se reinterpretan las rachas de caracteres 0x80-0xFF que forman UTF-8 valido.
    juce::String out;
    std::string run;
    auto flush = [&]
    {
        if (run.empty()) return;
        if (juce::CharPointer_UTF8::isValidString (run.c_str(), (int) run.size()))
            out += juce::String::fromUTF8 (run.c_str(), (int) run.size());
        else
            for (unsigned char c : run) out += juce::String::charToString ((juce::juce_wchar) c);
        run.clear();
    };
    for (auto c : s)
    {
        if (c >= 0x80 && c < 0x100) { run.push_back ((char) c); continue; }
        flush();
        out += juce::String::charToString (c);
    }
    flush();
    return out;
}
void line (const juce::String& s0) { auto s = fixUtf8 (s0); report << s << "\n"; std::cout << s << std::endl; }
void check (bool ok, const juce::String& what) { if (! ok) { ++failures; line ("- ❌ FALLO: " + what); } }

struct Voice { juce::String name; juce::AudioBuffer<float> audio; std::vector<double> ends; };

std::vector<Voice> loadVoices (const juce::File& dir)
{
    std::vector<Voice> v;
    juce::WavAudioFormat wav;
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.wav"))
    {
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
        if (! r) continue;
        Voice voice;
        voice.name = f.getFileNameWithoutExtension();
        voice.audio.setSize (2, (int) r->lengthInSamples);
        r->read (&voice.audio, 0, (int) r->lengthInSamples, 0, true, true);
        for (auto& l : juce::StringArray::fromLines (f.withFileExtension ("txt").loadFileAsString()))
            if (l.trim().isNotEmpty()) voice.ends.push_back (l.getDoubleValue());
        v.push_back (std::move (voice));
    }
    std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.name < b.name; });
    return v;
}

void setParam (LastBarFXProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

void calibrate (LastBarFXProcessor& p)
{
    if (auto* pr = p.getCurrentPreset())
        p.loudCompDb.store (juce::jlimit (-18.0f, 12.0f, -4.0f - measureTailLoudnessDb (pr->v, 48000.0)));
}

struct RunResult
{
    juce::AudioBuffer<float> out, wet;
    std::vector<double> triggers;     // segundos
    bool nan = false;
    float peak = 0;
    double seconds = 0, cpuSeconds = 0;
};

// Procesa un archivo completo en bloques, con callback opcional por bloque
RunResult run (LastBarFXProcessor& p, const juce::AudioBuffer<float>& in, double sr, int block,
               std::function<void (int blockIndex, juce::int64 pos)> perBlock = {})
{
    RunResult r;
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    const int n = in.getNumSamples();
    r.out.makeCopyOf (in);
    juce::MidiBuffer midi;
    int lastTrig = p.uiTriggerCount.load();
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int pos = 0, bi = 0; pos < n; pos += block, ++bi)
    {
        if (perBlock) perBlock (bi, pos);
        const int len = juce::jmin (block, n - pos);
        juce::AudioBuffer<float> view (r.out.getArrayOfWritePointers(), 2, pos, len);
        p.processBlock (view, midi);
        const int t = p.uiTriggerCount.load();
        if (t != lastTrig) { r.triggers.push_back ((pos + len) / sr); lastTrig = t; }
    }
    r.cpuSeconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    r.seconds = n / sr;
    r.wet.makeCopyOf (r.out);
    for (int c = 0; c < 2; ++c) r.wet.addFrom (c, 0, in, c, 0, n, -1.0f);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float x = r.out.getSample (c, i);
            if (! std::isfinite (x)) r.nan = true;
            r.peak = juce::jmax (r.peak, std::abs (x));
        }
    return r;
}

// clicks: saltos de una muestra a otra mucho mayores que la actividad reciente
int countClicks (const juce::AudioBuffer<float>& w)
{
    int clicks = 0;
    for (int c = 0; c < 2; ++c)
    {
        auto* d = w.getReadPointer (c);
        double avg = 0;
        int cooldown = 0;
        for (int i = 1; i < w.getNumSamples(); ++i)
        {
            const double dd = std::abs (d[i] - d[i - 1]);
            if (cooldown > 0) --cooldown;
            else if (dd > 0.08 && dd > 14.0 * (avg + 1e-4)) { ++clicks; cooldown = 2000; }
            avg = 0.995 * avg + 0.005 * dd;
        }
    }
    return clicks;
}

double momentaryMaxDb (const juce::AudioBuffer<float>& b, double sr)
{
    const int win = (int) (0.4 * sr), hop = win / 4;
    double best = 0;
    for (int s = 0; s + win < b.getNumSamples(); s += hop)
    {
        double e = 0;
        for (int c = 0; c < 2; ++c) { auto* d = b.getReadPointer (c, s); for (int i = 0; i < win; ++i) e += d[i] * d[i]; }
        best = juce::jmax (best, e / (2.0 * win));
    }
    return 10.0 * std::log10 (best + 1e-12);
}

// "huella" del sonido alrededor de cada disparo: por cada tramo de 50 ms durante 3 s,
// energia (dB relativa), centroide espectral (log) y proporcion estereo. Se promedia entre disparos.
std::vector<double> fingerprint (const juce::AudioBuffer<float>& w, const std::vector<double>& triggers, double sr)
{
    constexpr int frames = 60;
    const int hop = (int) (0.05 * sr);
    constexpr int order = 11, size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf (size * 2);
    std::vector<double> en (frames, 0), ce (frames, 0), st (frames, 0);
    int used = 0;
    for (double t : triggers)
    {
        const int s0 = (int) ((t - 0.05) * sr);
        if (s0 < 0 || s0 + frames * hop + size >= w.getNumSamples()) continue;
        ++used;
        for (int f = 0; f < frames; ++f)
        {
            const int s = s0 + f * hop;
            std::fill (buf.begin(), buf.end(), 0.0f);
            double e = 0, side = 0;
            for (int i = 0; i < size; ++i)
            {
                const float l = w.getSample (0, s + i), r = w.getSample (1, s + i);
                buf[(size_t) i] = 0.5f * (l + r) * (0.5f - 0.5f * std::cos (6.2831853f * i / size));
                e += l * l + r * r; side += (l - r) * (l - r);
            }
            fft.performFrequencyOnlyForwardTransform (buf.data());
            double num = 0, den = 1e-12;
            for (int k = 1; k < size / 2; ++k) { num += k * (double) buf[(size_t) k]; den += buf[(size_t) k]; }
            en[(size_t) f] += 10.0 * std::log10 (e / size + 1e-10);
            ce[(size_t) f] += std::log2 (num / den + 1.0);
            st[(size_t) f] += side / (e + 1e-12);
        }
    }
    std::vector<double> fp;
    if (used == 0) return fp;
    double mx = -1e9; for (auto& x : en) { x /= used; mx = juce::jmax (mx, x); }
    for (int f = 0; f < frames; ++f)
    {
        fp.push_back (juce::jmax (-60.0, en[(size_t) f] - mx) / 10.0);   // forma temporal (10 dB = 1)
        fp.push_back (ce[(size_t) f] / used);                            // brillo (octavas)
        fp.push_back (3.0 * st[(size_t) f] / used);                      // ancho estereo
    }
    return fp;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cout << "uso: LastBarFXTests <voces> <reporte.md>\n"; return 2; }
    const juce::File voicesDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    auto voices = loadVoices (voicesDir);
    if (voices.empty()) { std::cout << "no hay voces en " << voicesDir.getFullPathName() << "\n"; return 2; }
    const double sr = 48000.0;

    // Captura de la interfaz con audio real pasando (para revisar el visualizador):
    // LastBarFXTests <voces> <png> --snapshot <voz> <segundos>
    if (argc >= 6 && juce::String (argv[3]) == "--snapshot")
    {
        const Voice* v = &voices[0];
        for (auto& vv : voices) if (vv.name == argv[4]) v = &vv;
        const double at = juce::String (argv[5]).getDoubleValue();
        LastBarFXProcessor p;
        p.applyPreset ("f:Space Out");
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* lb = dynamic_cast<LastBarFXEditor*> (ed.get());
        bool done = false;
        run (p, v->audio, sr, 400, [&] (int bi, juce::int64 pos)
        {
            if (bi % 4 == 0 && lb != nullptr) lb->uiTickForTests();
            if (! done && pos >= (juce::int64) (at * sr))
            {
                done = true;
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
                juce::FileOutputStream os (out); os.setPosition (0); os.truncate();
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
        });
        std::cout << (done ? "captura guardada\n" : "no se llego al tiempo pedido\n");
        return done ? 0 : 1;
    }
    const auto& factory = getFactoryPresets();

    line ("# LAST BAR FX - Reporte de pruebas automaticas");
    line ("");
    line ("Fecha: " + juce::Time::getCurrentTime().toString (true, true) + "  ·  " + juce::String ((int) factory.size()) + " presets  ·  " + juce::String ((int) voices.size()) + " voces de prueba");
    line ("");
    line ("Voces: sinteticas generadas sin internet con espeak-ng (no son grabaciones reales): " + [&] { juce::StringArray s; for (auto& v : voices) s.add (v.name); return s.joinIntoString (", "); }());
    line ("");

    //==== 1. Deteccion de final de frase ====
    line ("## 1. Deteccion de final de frase (modo Cada frase, ajustes por defecto)");
    line ("");
    line ("| Voz | Frases | Aciertos | Falsos + | Perdidas | Retraso medio |");
    line ("|---|---|---|---|---|---|");
    int totTP = 0, totFP = 0, totFN = 0;
    for (auto& v : voices)
    {
        LastBarFXProcessor p;
        p.applyPreset ("f:Delay Throw");
        auto r = run (p, v.audio, sr, 512);
        int tp = 0, fp = 0; double lat = 0;
        std::vector<bool> used (v.ends.size(), false);
        for (double t : r.triggers)
        {
            bool hit = false;
            for (size_t k = 0; k < v.ends.size(); ++k)
                if (! used[k] && t >= v.ends[k] - 0.05 && t <= v.ends[k] + 0.9) { used[k] = true; hit = true; lat += t - v.ends[k]; ++tp; break; }
            if (! hit) ++fp;
        }
        const int fn = (int) v.ends.size() - tp;
        totTP += tp; totFP += fp; totFN += fn;
        line ("| " + v.name + " | " + juce::String ((int) v.ends.size()) + " | " + juce::String (tp) + " | " + juce::String (fp) + " | " + juce::String (fn)
              + " | " + (tp > 0 ? juce::String (lat / tp * 1000.0, 0) + " ms" : juce::String ("-")) + " |");
    }
    line ("");
    line ("Total: " + juce::String (totTP) + " aciertos, " + juce::String (totFP) + " falsos positivos, " + juce::String (totFN) + " perdidas. (El retraso incluye la ESPERA de 300 ms que el detector necesita para saber que la frase termino.)");
    line ("");

    //==== 2. Cada preset ====
    line ("## 2. Cada preset (voz: fem_melodica y masc_agudo_rapido, 48 kHz, bloque 512, Smart Mix ON)");
    line ("");
    line ("| # | Preset | Disparos | Pico salida | Clicks | Nivel cola vs voz (Smart OFF -> ON) | CPU |");
    line ("|---|---|---|---|---|---|---|");
    const Voice* vA = &voices[0]; const Voice* vB = &voices[0];
    for (auto& v : voices) { if (v.name == "fem_melodica") vA = &v; if (v.name == "masc_agudo_rapido") vB = &v; }
    std::vector<std::vector<double>> prints;
    std::vector<double> levelsOff, levelsOn;
    double worstCpu = 0;
    for (size_t i = 0; i < factory.size(); ++i)
    {
        const auto key = "f:" + factory[i].name;
        LastBarFXProcessor p;
        p.applyPreset (key);
        setParam (p, "smart", 0.0f);
        auto off = run (p, vA->audio, sr, 512);
        setParam (p, "smart", 1.0f);
        calibrate (p);
        auto on = run (p, vA->audio, sr, 512);
        auto on2 = run (p, vB->audio, sr, 512);
        const double dryDb = momentaryMaxDb (vA->audio, sr);
        const double lOff = momentaryMaxDb (off.wet, sr) - dryDb, lOn = momentaryMaxDb (on.wet, sr) - dryDb;
        levelsOff.push_back (lOff); levelsOn.push_back (lOn);
        const int clicks = countClicks (on.wet) + countClicks (on2.wet);
        const float peak = juce::jmax (on.peak, on2.peak);
        const double cpu = on.cpuSeconds / on.seconds * 100.0;
        worstCpu = juce::jmax (worstCpu, cpu);
        prints.push_back (fingerprint (on.wet, on.triggers, sr));
        line ("| " + juce::String ((int) i + 1) + " | " + factory[i].name + " | " + juce::String ((int) on.triggers.size()) + " | "
              + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dBFS | " + juce::String (clicks) + " | "
              + juce::String (lOff, 1) + " → " + juce::String (lOn, 1) + " dB | " + juce::String (cpu, 2) + "% |");
        check (! on.nan && ! on2.nan && ! off.nan, factory[i].name + ": NaN en la salida");
        check (peak <= 1.0f, factory[i].name + ": la salida pasa de 0 dBFS con Smart Mix");
        check (on.triggers.size() > 0, factory[i].name + ": no disparo");
        check (std::abs (lOn) < 60 && lOn > -40, factory[i].name + ": la cola no se oye o es enorme");
    }
    auto spread = [] (const std::vector<double>& v) { auto [a, b] = std::minmax_element (v.begin(), v.end()); return *b - *a; };
    auto stdev = [] (const std::vector<double>& v) { double m = 0; for (auto x : v) m += x; m /= v.size(); double s = 0; for (auto x : v) s += (x - m) * (x - m); return std::sqrt (s / v.size()); };
    line ("");
    line ("Igualacion de volumen entre presets (nivel de la cola, max − min / desviacion):");
    line ("- Smart Mix OFF: " + juce::String (spread (levelsOff), 1) + " dB / " + juce::String (stdev (levelsOff), 1) + " dB");
    line ("- Smart Mix ON:  " + juce::String (spread (levelsOn), 1) + " dB / " + juce::String (stdev (levelsOn), 1) + " dB");
    line ("- CPU peor preset: " + juce::String (worstCpu, 2) + "% de un nucleo de este servidor");
    line ("");

    //==== 3. Presets diferenciados ====
    line ("## 3. ¿Cada preset suena distinto? (similitud de huella espectral + temporal + estereo)");
    line ("");
    // distancia media por dimension; < umbral = "suenan casi igual"
    auto dist = [&] (size_t a, size_t b)
    {
        if (prints[a].empty() || prints[a].size() != prints[b].size()) return 1e9;
        double d = 0; for (size_t k = 0; k < prints[a].size(); ++k) d += std::abs (prints[a][k] - prints[b][k]);
        return d / (double) prints[a].size();
    };
    const double thr = 0.12;
    juce::StringArray pairs;
    double nnSum = 0;
    for (size_t a = 0; a < prints.size(); ++a)
    {
        double nn = 1e9; size_t who = a;
        for (size_t b = 0; b < prints.size(); ++b) if (b != a) { const double d = dist (a, b); if (d < nn) { nn = d; who = b; } }
        nnSum += nn;
        if (nn < thr && a < who) pairs.add (factory[a].name + " ~ " + factory[who].name + " (" + juce::String (nn, 3) + ")");
    }
    line ("Distancia media al preset mas parecido: " + juce::String (nnSum / prints.size(), 3) + "  ·  pares por debajo de " + juce::String (thr) + ": " + juce::String (pairs.size()));
    for (auto& s : pairs) line ("- " + s);
    line ("");

    //==== 4. Sample rates y buffers ====
    line ("## 4. Sample rates y tamanos de buffer (preset Space Out, voz masc_grave_lento)");
    line ("");
    const Voice* vL = &voices[0]; for (auto& v : voices) if (v.name == "masc_grave_lento") vL = &v;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 32, 128, 333, 512, 2048, 4096 })
        {
            LastBarFXProcessor p;
            p.applyPreset ("f:Space Out");
            // anunciamos 512 pero mandamos otro tamano (como hacen algunos hosts)
            p.setPlayConfigDetails (2, 2, rate, 512);
            // la voz se remuestrea a la frecuencia de la prueba (si no, las pausas cambiarian de duracion)
            juce::AudioBuffer<float> src (vL->audio.getNumChannels(), (int) (vL->audio.getNumSamples() * rate / 48000.0) + 8);
            src.clear();
            for (int ch = 0; ch < src.getNumChannels(); ++ch)
            {
                juce::LagrangeInterpolator li;
                li.process (48000.0 / rate, vL->audio.getReadPointer (ch), src.getWritePointer (ch), src.getNumSamples() - 8);
            }
            auto r = run (p, src, rate, block);
            const bool ok = ! r.nan && r.peak <= 1.0f && r.triggers.size() >= 3;
            line ("- " + juce::String (rate / 1000.0, 1) + " kHz, bloque " + juce::String (block) + ": " + juce::String ((int) r.triggers.size()) + " disparos, pico "
                  + juce::String (juce::Decibels::gainToDecibels (r.peak), 1) + " dBFS " + (ok ? "✅" : "❌"));
            check (ok, "SR " + juce::String (rate) + " bloque " + juce::String (block));
        }
    line ("");

    //==== 5. Cambios rapidos de preset, A/B y bypass ====
    line ("## 5. Cambios rapidos de preset, A/B y bypass durante la reproduccion");
    line ("");
    {
        LastBarFXProcessor p;
        int idx = 0;
        auto r = run (p, vB->audio, sr, 256, [&] (int bi, juce::int64) { if (bi % 8 == 0) p.applyPreset ("f:" + factory[(size_t) (idx++ % (int) factory.size())].name); });
        line ("- Cambio de preset cada 43 ms (" + juce::String (idx) + " cambios): NaN=" + (r.nan ? "si" : "no") + ", pico " + juce::String (juce::Decibels::gainToDecibels (r.peak), 1) + " dBFS");
        check (! r.nan && r.peak <= 1.0f, "cambio rapido de presets");
    }
    {
        LastBarFXProcessor p;
        p.applyPreset ("f:Space Out");
        p.selectSlot (1);
        p.applyPreset ("f:Drill Stutter");
        p.selectSlot (0);
        int switches = 0;
        auto r = run (p, vA->audio, sr, 512, [&] (int bi, juce::int64) { if (bi % 20 == 10) { p.selectSlot (1 - p.getActiveSlot()); ++switches; } });
        const int clicks = countClicks (r.wet);
        line ("- A/B alternando cada 213 ms (" + juce::String (switches) + " cambios): clicks detectados = " + juce::String (clicks));
        check (! r.nan, "A/B NaN");
        const bool slotsOk = p.slotPresetKey (0) == "f:Space Out" && p.slotPresetKey (1) == "f:Drill Stutter";
        line ("- A/B conserva cada configuracion: " + juce::String (slotsOk ? "✅" : "❌"));
        check (slotsOk, "A/B no conserva los slots");
        p.copySlot (0, 1);
        check (p.slotPresetKey (1) == "f:Space Out", "copiar A a B");
        p.swapSlots();
        line ("- Copiar A→B e intercambiar: " + juce::String (p.slotPresetKey (1) == "f:Space Out" ? "✅" : "❌"));
    }
    {
        LastBarFXProcessor p;
        p.applyPreset ("f:Space Out");
        auto r = run (p, vA->audio, sr, 512, [&] (int bi, juce::int64) { if (bi % 30 == 15) setParam (p, "bypass", (bi / 30) % 2 ? 0.0f : 1.0f); });
        const int clicks = countClicks (r.wet);
        line ("- Bypass on/off cada 320 ms: clicks detectados = " + juce::String (clicks));
        check (clicks == 0, "bypass produce clicks");
    }
    line ("");

    //==== 6. Estado del proyecto, undo/redo, automatizacion ====
    line ("## 6. Guardar/restaurar proyecto, Undo/Redo, automatizacion");
    line ("");
    {
        LastBarFXProcessor a;
        a.applyPreset ("f:Angelic Tail");
        setParam (a, "revSize", 0.41f);
        a.selectSlot (1);
        a.applyPreset ("f:Grime Punch");
        setParam (a, "amount", 0.33f);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        LastBarFXProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = b.getPresetKey() == "f:Grime Punch" && b.getActiveSlot() == 1
                        && std::abs (b.apvts.getRawParameterValue ("amount")->load() - 0.33f) < 1e-3f;
        b.selectSlot (0);
        const bool okA = b.getPresetKey() == "f:Angelic Tail" && std::abs (b.apvts.getRawParameterValue ("revSize")->load() - 0.41f) < 1e-3f;
        line ("- Restaurar proyecto (preset, slot activo, parametros, slot A guardado): " + juce::String (ok && okA ? "✅" : "❌"));
        check (ok && okA, "restaurar estado");
    }
    {
        LastBarFXProcessor p;
        p.applyPreset ("f:Space Out");
        setParam (p, "amount", 0.2f);  p.commitUndo();     // como soltar un knob
        setParam (p, "amount", 0.9f);  p.commitUndo();
        p.undo.undo();
        const bool u1 = std::abs (p.apvts.getRawParameterValue ("amount")->load() - 0.2f) < 1e-3f;
        p.undo.redo();
        const bool r1 = std::abs (p.apvts.getRawParameterValue ("amount")->load() - 0.9f) < 1e-3f;
        p.applyPreset ("f:Drill Stutter");
        p.undo.undo();
        const bool u2 = std::abs (p.apvts.getRawParameterValue ("stutMs")->load() - 0.0f) < 1e-3f && p.getPresetKey() == "f:Space Out";
        line ("- Undo/Redo de un knob: " + juce::String (u1 && r1 ? "✅" : "❌") + "  ·  Undo de un cambio de preset: " + juce::String (u2 ? "✅" : "❌"));
        check (u1 && r1 && u2, "undo/redo");
    }
    {
        LastBarFXProcessor p;
        p.applyPreset ("f:Delay Throw");
        auto r = run (p, vA->audio, sr, 512, [&] (int bi, juce::int64) { setParam (p, "amount", 0.5f + 0.5f * std::sin (bi * 0.05f)); setParam (p, "echoTone", 2000.0f + 6000.0f * (bi % 50) / 50.0f); });
        line ("- Automatizacion continua de INTENSIDAD y tono del eco: NaN=" + juce::String (r.nan ? "si" : "no") + ", clicks=" + juce::String (countClicks (r.wet)));
        check (! r.nan, "automatizacion");
    }
    {
        // BPM: el eco sincronizado sigue el tempo del host
        TailEngine::Settings s120, s90;
        auto get = [] (const char* id) { auto* sp = findSpec (id); return std::strcmp (id, "echoSync") == 0 ? 4.0f : (sp ? sp->def : 0.0f); };
        s120 = TailEngine::makeSettings (get, 120.0, 48000.0);
        s90  = TailEngine::makeSettings (get, 90.0, 48000.0);
        const bool ok = std::abs (s120.echoSamples - 24000.0f) < 1 && std::abs (s90.echoSamples - 32000.0f) < 1;
        line ("- Eco 1/4 sincronizado: 120 BPM = " + juce::String (s120.echoSamples / 48.0, 0) + " ms, 90 BPM = " + juce::String (s90.echoSamples / 48.0, 0) + " ms " + (ok ? "✅" : "❌"));
        check (ok, "sync BPM");
    }
    line ("");

    //==== 7. Favoritos y presets propios ====
    line ("## 7. My Favorites y presets propios (persistencia en disco)");
    line ("");
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lbfx_test_" + juce::String (juce::Random::getSystemRandom().nextInt()));
        {
            PresetManager m (tmp);
            m.toggleFavourite ("f:Space Out");
            m.toggleFavourite ("f:Drill Stutter");
            m.toggleFavourite ("f:Drill Stutter");    // quitar
            m.toggleFavourite ("f:Space Out");        // quitar
            m.toggleFavourite ("f:Space Out");        // poner otra vez (no debe duplicar)
            TailPreset t = *m.find ("f:Dark Echo"); t.name = "Mi Eco"; t.isUser = false;
            m.saveUserPreset (t, false);
            m.saveUserPreset (t, false);              // -> "Mi Eco 2"
            m.renameUserPreset ("u:Mi Eco 2", "Mi Eco Oscuro");
            m.toggleFavourite ("u:Mi Eco Oscuro");
        }
        PresetManager m2 (tmp);    // "reabrir el plugin"
        const auto favs = m2.getFavourites();
        const bool favOk = favs.size() == 2 && favs.contains ("f:Space Out") && favs.contains ("u:Mi Eco Oscuro");
        const bool userOk = m2.find ("u:Mi Eco") != nullptr && m2.find ("u:Mi Eco Oscuro") != nullptr && m2.find ("u:Mi Eco 2") == nullptr;
        PresetManager::Query q; q.section = PresetManager::Section::Favourites;
        const bool filterOk = m2.filter (q).size() == 2;
        q = {}; q.genres = { "Trap", "Drill" };
        const int blendN = m2.filter (q).size();
        q.genres = { "Trap" }; const int trapN = m2.filter (q).size();
        q.genres = { "Drill" }; const int drillN = m2.filter (q).size();
        q = {}; q.search = "eco oscuro";
        const bool searchOk = m2.filter (q).contains ("u:Mi Eco Oscuro");
        m2.deleteUserPreset ("u:Mi Eco");
        PresetManager m3 (tmp);
        const bool delOk = m3.find ("u:Mi Eco") == nullptr;
        line ("- Favoritos sobreviven al reinicio, sin duplicados: " + juce::String (favOk ? "✅" : "❌"));
        line ("- Guardar / guardar como (nombre unico) / renombrar / borrar: " + juce::String (userOk && delOk ? "✅" : "❌"));
        line ("- Filtro My Favorites: " + juce::String (filterOk ? "✅" : "❌") + "  ·  Busqueda: " + juce::String (searchOk ? "✅" : "❌"));
        line ("- Mezcla Trap + Drill = " + juce::String (blendN) + " presets (Trap " + juce::String (trapN) + ", Drill " + juce::String (drillN) + ", sin duplicar)");
        check (favOk && userOk && delOk && filterOk && searchOk && blendN <= trapN + drillN, "favoritos / presets propios");
        tmp.deleteRecursively();
    }
    line ("");
    line ("---");
    line (failures == 0 ? "**Resultado: todas las comprobaciones pasaron.**" : "**Resultado: " + juce::String (failures) + " comprobaciones fallaron (ver ❌ arriba).**");
    out.replaceWithText (report);
    return failures == 0 ? 0 : 1;
}
