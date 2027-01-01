// Pruebas automaticas de INSANE.
// Uso: LastBarFXTests <carpeta_de_voces> <reporte.md>
// Procesa audio real (voces generadas) con el procesador completo, igual que lo haria FL Studio.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/FxRender.h"
#include "../Source/StudioEditor.h"
#include "BinaryData.h"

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
    if (p.getPlayHead() == nullptr) p.liveMode.store (true);     // pruebas del modo en vivo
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
// Cabezal de reproduccion falso: como FL, dice si esta sonando y en que muestra va
struct MockHead : juce::AudioPlayHead
{
    juce::int64 pos = 0; bool playing = true; double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setIsPlaying (playing); i.setTimeInSamples (pos); i.setBpm (bpm);
        i.setTimeSignature (TimeSignature { 4, 4 });
        return i;
    }
};

// Reproduce "in" a partir de la muestra 0 del proyecto, en bloques (variables si vary)
juce::AudioBuffer<float> playTimeline (LastBarFXProcessor& p, MockHead& head, const juce::AudioBuffer<float>& in, double sr, int block, bool vary = false)
{
    p.setPlayHead (&head);
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> out; out.makeCopyOf (in);
    juce::MidiBuffer midi;
    juce::Random rnd (7);
    for (int pos = 0; pos < in.getNumSamples();)
    {
        const int len = juce::jmin (vary ? 32 + rnd.nextInt (block) : block, in.getNumSamples() - pos);
        head.pos = pos;
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, len);
        p.processBlock (view, midi);
        pos += len;
    }
    return out;
}

bool waitRendered (LastBarFXProcessor& p, int ms = 20000)
{
    const auto t0 = juce::Time::getMillisecondCounter();
    while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        bool all = true;
        for (auto& r : p.timeline.getRegions()) all = all && p.timeline.zoneState (r.id) != Timeline::ZoneState::loading;
        if (! all) continue;
        // listo: deja correr el timer del procesador (tempo / deteccion) y confirma que nada pidio otro render
        juce::MessageManager::getInstance()->runDispatchLoopUntil (450);
        bool still = true;
        for (auto& r : p.timeline.getRegions()) still = still && p.timeline.zoneState (r.id) != Timeline::ZoneState::loading;
        if (still) return true;
    }
    return false;
}

FxLayer card (const char* id, float a, float mix) { FxLayer l; l.presetKey = juce::String ("fx:") + id; l.name = id; l.values["a"] = a; l.values["mix"] = mix; return l; }
} // namespace

#include "EngineTests.h"
#include "ToolTests.h"
#include "PanelTests.h"
#include "ScreenTests.h"
#include "FlexTests.h"
#include "GridTests.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cout << "uso: LastBarFXTests <voces> <reporte.md>\n"; return 2; }
    const juce::File voicesDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    auto voices = loadVoices (voicesDir);
    if (voices.empty()) { std::cout << "no hay voces en " << voicesDir.getFullPathName() << "\n"; return 2; }
    const double sr = 48000.0;

    // Solo el motor nuevo: LastBarFXTests <voces> <reporte.md> --engine [carpeta para los WAV]
    if (argc >= 4 && juce::String (argv[3]) == "--engine")
    {
        enginetests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, argc >= 5 && argv[4][0] != '-' ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]) : juce::File(),
                          argc >= 7 ? juce::String (argv[5]).getIntValue() : 0, argc >= 7 ? juce::String (argv[6]).getIntValue() : 1);      // parte i de n, para correr en paralelo
        out.replaceWithText (report); return failures > 0 ? 1 : 0;
    }
    // Solo el sistema de flexibilidad: LastBarFXTests <voces> <reporte.md> --flex
    const Voice* fv = &voices[0]; for (auto& v : voices) if (v.name == "fem_melodica") fv = &v;
    auto flex = [&] { flextests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, fv->audio); };
    if (argc >= 4 && juce::String (argv[3]) == "--flex") { flex(); out.replaceWithText (report); return failures > 0 ? 1 : 0; }
    // Smart BPM, grabadora, sacar audio y cadenas: --tools [parte] [partes]
    if (argc >= 4 && juce::String (argv[3]) == "--tools")
    {
        tooltests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, voices, argc >= 6 ? juce::String (argv[4]).getIntValue() : 0, argc >= 6 ? juce::String (argv[5]).getIntValue() : 1);
        out.replaceWithText (report); return failures > 0 ? 1 : 0;
    }
    if (argc >= 4 && juce::String (argv[3]) == "--screen")
    {
        screentests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, voices[1].audio); out.replaceWithText (report); return failures > 0 ? 1 : 0;
    }
    if (argc >= 4 && juce::String (argv[3]) == "--panels")
    {
        paneltests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, voices[1].audio); out.replaceWithText (report); return failures > 0 ? 1 : 0;
    }
    // Capturas del panel de flexibilidad: LastBarFXTests <voces> <prefijo> --flexpanel
    if (argc >= 4 && juce::String (argv[3]) == "--flexpanel") { flextests::shots (fv->audio, out); return 0; }
    if (argc >= 4 && juce::String (argv[3]) == "--fxdebug")
    {
        const int n = 24000;
        juce::AudioBuffer<float> m (1, n);
        for (int i = 0; i < n; ++i) m.setSample (0, i, 0.3f * std::sin (i * 0.05f) * (i < n - 2000 ? 1.0f : 0.0f));
        FxLayer l = card (argc >= 5 ? argv[4] : "backverb", 0.45f, 0.6f);
        fx::Result r; fx::render (m, { l }, sr, 120, r);
        std::cout << "offset " << r.wetOffset << " len " << r.wet.getNumSamples() << "\n";
        for (int k = 0; k < r.wet.getNumSamples(); k += 4000) std::cout << k + r.wetOffset << ": " << r.wet.getMagnitude (k, juce::jmin (4000, r.wet.getNumSamples() - k)) << "\n";
        return 0;
    }
    // Captura de INSANE: LastBarFXTests <voces> <png> --insane <voz|todas> [vacio|maqueta|zonas|preset|live|consola|biblioteca|intro<seg>|zoom<n>] [escala]
    if (argc >= 5 && juce::String (argv[3]) == "--insane")
    {
        const juce::String mode = argc >= 6 ? argv[5] : "zonas";
        juce::AudioBuffer<float> in (2, 0);
        for (auto& vv : voices) if (vv.name == argv[4] || juce::String (argv[4]) == "todas")
        {
            const int at = in.getNumSamples(), n = vv.audio.getNumSamples();
            in.setSize (2, at + (int) (0.4 * sr) + n, true, true, false);
            for (int c = 0; c < 2; ++c) in.copyFrom (c, at + (int) (0.4 * sr), vv.audio, c, 0, n);
        }
        LastBarFXProcessor p;
        MockHead head;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* le = dynamic_cast<insane::Editor*> (ed.get());
        if (le == nullptr) return 1;
        le->setSize (insane::Editor::baseW, insane::Editor::baseH);
        if (mode.startsWith ("intro")) le->showIntroAtForTests (mode.substring (5).getDoubleValue()); else le->skipIntroForTests();
        if (mode != "vacio")
        {
            playTimeline (p, head, in, sr, 512);
            head.playing = false; juce::AudioBuffer<float> one (2, 512); one.clear(); juce::MidiBuffer m; p.processBlock (one, m);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
            const auto ends = p.timeline.getEndings();
            if (mode == "maqueta" || mode == "biblioteca" || mode.startsWith ("catalogo")) { const auto b = (juce::int64) le->barSamples(); le->setBars (b * 16, b * 24); }
            else
            {
                const char* order[] = { "reverse", "glitch", "throw", "phone", "demon" };
                for (size_t i = 0; i < ends.size() && i < 5; ++i) p.timeline.addRegion (ends[i].start, ends[i].end, fx::makeCard (order[i]));
                if (ends.size() > 1) p.timeline.addLayer (p.timeline.getRegions()[1].id, fx::makeCard ("reverb"));
                waitRendered (p);
                if (mode == "preset") le->setFxForTests ("preset"); else if (! p.timeline.getRegions().empty()) le->selectZone (p.timeline.getRegions()[1].id);
            }
        }
        if (mode == "live") le->setLiveForTests (true);
        if (mode.startsWith ("dna"))
        {
            p.timeline.clearRegions(); le->selectZone (0); const auto b = le->barSamples(); const int k = mode.substring (3).getIntValue();
            if (k > 0) { le->setVoice (k); } else for (int i = 0; i < 4; ++i) { le->setBars ((juce::int64) (b * 14 * i), (juce::int64) (b * 14 * (i + 1))); le->setVoice (i + 1); }
            le->setBars ((juce::int64) (b * 16), (juce::int64) (b * 24));
        }
        if (mode.startsWith ("ola"))
        {
            p.timeline.clearRegions(); const auto b = le->barSamples(); const auto ids = juce::StringArray::fromTokens (mode.substring (4), "+", "");
            for (int i = 0; i < ids.size(); ++i) p.timeline.addRegion ((juce::int64) (b * (10 + i * 2)), (juce::int64) (b * (11 + i * 2)), fx::makeCard (ids[i]));
            waitRendered (p); le->selectZone (p.timeline.getRegions()[0].id); le->selectZone (0); le->setBars ((juce::int64) (b * 9.9), (juce::int64) (b * (10 + ids.size() * 2))); for (int q = 0; q < 2; ++q) le->zoomStepForTests (1); le->clearBarsForTests();
        }
        if (mode.startsWith ("subida")) { p.timeline.clearRegions(); const double at = mode == "subida1" ? 0.0 : 8.0 * le->barSamples(); const int z = p.timeline.addRegion ((juce::int64) at, (juce::int64) (at + le->barSamples()), fx::makeCard ("revverb")); waitRendered (p); le->selectZone (z); le->getPanelForTests().setView (mode == "subida2" ? insane::FxPanel::View::curve : insane::FxPanel::View::knobs); }
        if (mode.startsWith ("fx-")) { p.timeline.clearRegions(); le->selectZone (0); le->setFxForTests (mode.substring (3)); }
        if (mode.startsWith ("catalogo")) { le->previewCatalogueForTests(); le->getShelfForTests().jumpForTests (mode == "catalogo2" ? 9999.0f : 0.0f); }
        // paneles de abajo con datos reales: curva | perillas | pasos | grabar
        if (juce::StringArray { "curva", "perillas", "pasos", "grabar" }.contains (mode))
        {
            p.timeline.clearRegions(); const auto b = (juce::int64) le->barSamples(); int z = 0; using V = insane::FxPanel::View;
            for (auto* id : { "reverb", "delay", "tremolo", "pitch" }) { auto l = enginetests::with (id); if (z == 0) z = p.timeline.addRegion (b * 6, b * 14, l); else p.timeline.addLayer (z, l); }
            auto st = enginetests::with (mode == "pasos" ? "seq" : "stutter"); p.timeline.addLayer (z, st); waitRendered (p); le->selectZone (z); le->hostSelectLayer (mode == "curva" ? 2 : 4);
            if (mode == "curva") le->hostChange ([] (FxLayer& l) { l.curve = Curve::make (Curve::wave, 32); l.curve.pts = { { 0, 0.27f }, { 0.2f, 0.92f }, { 0.46f, 0.3f }, { 0.7f, 0.91f }, { 0.86f, 0.47f }, { 1, 0.53f } }; l.curve.shape = Curve::wave; });
            p.setManualTempo (127.83);
            if (mode == "grabar") for (int k = 0; k < 2; ++k) { p.recorder.start (b * (15 + k)); juce::MidiBuffer m; for (int i = 0; i + 512 < 200000; i += 512) { juce::AudioBuffer<float> q (2, 512); for (int c = 0; c < 2; ++c) q.copyFrom (c, 0, in, c, i, 512); p.processBlock (q, m); } p.recorder.stop(); }
            le->getPanelForTests().setView (mode == "perillas" ? V::knobs : mode == "pasos" ? V::steps : mode == "grabar" ? V::recorder : V::curve); juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
        }
        if (mode.startsWith ("diseno")) { const insane::Layout ls[] = { { 1, 1.0f }, { 0, 1.0f }, { 0, 1.63f }, { 1, 1.3f } }; le->setLayout (ls[mode.getTrailingIntValue() & 3], false); }
        if (mode.startsWith ("flex"))
        {
            p.timeline.clearRegions(); le->selectZone (0); const auto b = le->barSamples(); std::vector<SelRange> v; for (double x : { 9.0, 20.0, 28.5, 41.0 }) v.push_back ({ (juce::int64) (b * x), (juce::int64) (b * (x + 4 + std::fmod (x, 5.0))) }); p.timeline.selection.set (v); le->syncSelection(); le->setFxForTests ("tremolo"); le->applyFx(); waitRendered (p);
            le->openFlex (true, mode.getTrailingIntValue()); p.timeline.saveMarker ("HOOKS");
        }
        if (mode == "consola") { le->setFxForTests ("stutter"); le->openConsoleForTests (true); }
        if (mode == "biblioteca") { le->openLibraryForTests (true); le->getLibraryForTests().open ("f:Dark Trap Vibes"); }
        if (mode == "cadena" || mode == "guardar") { le->openLibraryForTests (true); auto& lib = le->getLibraryForTests(); lib.open ("c:LAST WORD THROW"); if (mode == "guardar") { lib.canSave = true; lib.openSave(); } }
        if (mode.startsWith ("zoom")) { le->selectZone (0); for (int k = 0; k < mode.substring (4).getIntValue(); ++k) le->zoomStepForTests (1); }
        if (mode == "grid") { p.timeline.clearRegions(); le->selectZone (0); le->setGrid (4); const auto b = le->barSamples(); le->setBars ((juce::int64) (b * 9.375), (juce::int64) (b * 11.5)); for (int k = 0; k < 3; ++k) le->zoomStepForTests (1); }
        if (mode == "rejilla") { std::cout << gridtests::run (p, *le, [] (const juce::String& s) { std::cout << s << "\n"; }) << " fallos\n"; return 0; }
        const float scale = argc >= 7 ? juce::String (argv[6]).getFloatValue() : 1.0f;
        for (int k = 0; k < 12; ++k) le->tickForTests();
        if (mode.startsWith ("parpadeo")) { const float at[] = { 0.2f, 0.45f, 0.65f, 1.3f }; le->flickerForTests (0, at[mode.getTrailingIntValue() & 3]); }
        auto img = le->createComponentSnapshot (le->getLocalBounds(), true, scale);
        if (mode == "biblioteca" || mode == "cadena") { for (int k = 0; k < 60 && ! le->getLibraryForTests().wavesReady(); ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (50); le->tickForTests(); img = le->createComponentSnapshot (le->getLocalBounds(), true, scale); }
        juce::FileOutputStream os (out); os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        // coste de un cuadro completo (dibujar todo)
        const auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int k = 0; k < 20; ++k) { le->tickForTests(); }
        const auto t1 = juce::Time::getMillisecondCounterHiRes(); std::cout << "captura guardada; calculo por cuadro " << (t1 - t0) / 20 << " ms\n";
        return 0;
    }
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

    line ("# INSANE - Reporte de pruebas automaticas");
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
    //==== 9. Linea de tiempo ====
    line ("");
    line ("## 9. Linea de tiempo: elegir la parte, efectos en capas, en tiempo exacto");
    line ("");
    {
        const Voice* vp = &voices[0];
        for (auto& vv : voices) if (vv.name == "masc_grave_lento") vp = &vv;
        const auto& v = *vp;
        // la voz empieza en 0 del proyecto; se le anaden 3 s de silencio para escuchar las colas
        juce::AudioBuffer<float> in (2, v.audio.getNumSamples() + (int) (3 * sr)); in.clear();
        for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, v.audio, c, 0, v.audio.getNumSamples());
        LastBarFXProcessor p;
        MockHead head;
        playTimeline (p, head, in, sr, 512);
        // captura
        const bool capOk = p.timeline.getMaxPos() == in.getNumSamples();
        head.playing = false; juce::AudioBuffer<float> one (2, 512); one.clear(); juce::MidiBuffer m; p.processBlock (one, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (800);
        const auto& ends = p.timeline.getEndings();
        int matched = 0;
        for (double e : v.ends)
            for (auto& en : ends) if (std::abs (en.end / sr - e) < 0.35) { ++matched; break; }
        line ("- Voz capturada contra la linea de tiempo (" + juce::String (in.getNumSamples() / sr, 1) + " s): " + (capOk ? "✅" : "❌"));
        line ("- Finales de frase marcados solos: " + juce::String (matched) + "/" + juce::String ((int) v.ends.size()) + " (marcas: " + juce::String ((int) ends.size()) + ")");
        check (capOk, "captura de la linea de tiempo");
        check (matched == (int) v.ends.size() && (int) ends.size() <= (int) v.ends.size() + 1, "finales detectados en la linea de tiempo");
        if (ends.empty()) { line ("- sin finales: se omiten las pruebas de efectos"); }
        else
        {
            const auto e0 = ends[0];
            const double beat = 0.5 * sr;     // 120 BPM

            // ---- cada efecto por separado: nivel, NaN, clicks, posicion ----
            line ("");
            line ("| Efecto | Nivel vs voz | Pico | Clicks | Posicion |");
            line ("|---|---|---|---|---|");
            const double voiceDb = momentaryMaxDb (in, sr);
            auto playWith = [&] (const std::vector<std::vector<FxLayer>>& zones, bool vary = false)
            {
                p.timeline.clearRegions();
                for (size_t z = 0; z < zones.size(); ++z)
                {
                    const auto& e = ends[juce::jmin (z, ends.size() - 1)];
                    const int rid = p.timeline.addRegion (e.start, e.end, zones[z][0]);
                    for (size_t k = 1; k < zones[z].size(); ++k) p.timeline.addLayer (rid, zones[z][k]);
                }
                waitRendered (p);
                head.playing = true;
                return playTimeline (p, head, in, sr, 512, vary);
            };
            std::vector<std::pair<juce::String, std::vector<double>>> sounds;
            for (auto& cardInfo : fx::cards())
            {
                const juce::String id (cardInfo.id);
                auto lay = fx::makeCard (id);
                if (id == "stutter") { lay.values["a"] = 0.0f; lay.values["b"] = 0.0f; }   // sin ping-pong ni fade: se ve donde cae la 1a repeticion
                auto out = playWith ({ { lay } });
                const bool rendered = p.timeline.getRegions().size() == 1 && p.timeline.isRendered (p.timeline.getRegions()[0].id);
                juce::AudioBuffer<float> diff; diff.makeCopyOf (out);
                for (int c = 0; c < 2; ++c) diff.addFrom (c, 0, in, c, 0, in.getNumSamples(), -1.0f);
                bool nan = false; float pk = 0;
                for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) { const float x = out.getSample (c, i); if (! std::isfinite (x)) nan = true; pk = juce::jmax (pk, std::abs (x)); }
                sounds.push_back ({ cardInfo.name, fingerprint (out, { (double) e0.start / sr }, sr) });
                const double lvl = momentaryMaxDb (diff, sr) - voiceDb;
                const int clicks = countClicks (out) - countClicks (in);
                juce::int64 firstDiff = -1;
                for (int i = 0; i < diff.getNumSamples() && firstDiff < 0; ++i)
                    if (std::abs (diff.getSample (0, i)) + std::abs (diff.getSample (1, i)) > 1e-4f) firstDiff = i;
                const double fd = (firstDiff - e0.start) / sr * 1000.0;
                juce::String where; bool posOk = true;
                const auto ms = [&] (double samples) { return juce::String (samples / sr * 1000.0, 1) + " ms"; };
                if (id == "reverse" || id == "revverb") { posOk = firstDiff < e0.start - (juce::int64) (beat * 0.5); where = "crece desde " + ms ((double) (e0.start - firstDiff)) + " antes de la palabra"; }
                else if (const auto at = [&] () -> std::pair<double, const char*>
                         {   // cuando debe empezar cada uno segun sus ajustes de fabrica (ms desde el inicio de la zona)
                             const double st16 = beat / 4 / sr * 1000, len = (double) (e0.end - e0.start) / sr * 1000;
                             if (id == "seq")     return { 2 * st16, "el primer corte del patron es el paso 3" };
                             if (id == "freeze")  return { lay.values.at ("point") * len, "congela la vocal mas cercana a MOMENT" };
                             if (id == "trail")   return { 2 * st16, "primer eco a 1/8" };
                             if (id == "gate")    return { st16, "el paso 1 esta abierto; el 2 baja" };
                             if (id == "shift")   return { 2 * st16, "la primera nota es la original; cambia a 1/8" };
                             if (id == "bend")    return { (1.0 - lay.values.at ("time")) * len, "dobla el final" };
                             if (id == "revtrem") return { 25, "pre-delay 25 ms" };
                             if (id == "hall")    return { 45, "pre-delay 45 ms" };
                             if (id == "halo")    return { 60, "pre-delay" };
                             return { -1, "" };
                         }(); at.first >= 0) { posOk = fd >= at.first - 1.0 && fd < at.first + (id == "seq" || id == "freeze" ? 124.0 : 70.0); where = juce::String (at.second) + " (esperado +" + juce::String (at.first, 1) + " ms, medido +" + juce::String (fd, 1) + " ms)"; }
                else if (id == "tape") { const auto st = e0.start + (e0.end - e0.start) / 2; posOk = std::abs (firstDiff - st) < (juce::int64) (0.02 * sr); where = "frena desde la mitad de la parte (+" + juce::String (fd, 0) + " ms)"; }
                else if (id == "throw" || id == "delay")
                {
                    const int d0 = (int) beat;     // modo MEDIO = 1/4
                    double best = -1; int bestLag = 0;
                    for (int lag = d0 - 300; lag <= d0 + 300; ++lag)
                    {
                        double s2 = 0;
                        for (juce::int64 i = e0.start; i < e0.end; i += 4) s2 += in.getSample (0, (int) i) * (diff.getSample (0, (int) (i + lag)) + diff.getSample (1, (int) (i + lag)));
                        if (s2 > best) { best = s2; bestLag = lag; }
                    }
                    posOk = firstDiff >= e0.start + d0 - (juce::int64) (0.02 * sr) && std::abs (bestLag - d0) <= 2;   // el delay abre el lado derecho 11 ms antes
                    where = "1a repeticion a " + juce::String (bestLag) + " muestras (1/4 a 120 BPM = " + juce::String (d0) + ")";
                }
                else if (id == "reverb") { posOk = firstDiff >= e0.start && firstDiff < e0.start + (juce::int64) (0.12 * sr); where = "empieza en la parte (+" + juce::String (fd, 1) + " ms, pre-delay)"; }
                else { posOk = firstDiff >= e0.start && firstDiff < e0.start + (juce::int64) (0.05 * sr); where = "empieza en la parte (+" + juce::String (fd, 1) + " ms)"; }
                const bool ok = rendered && ! nan && pk <= 1.0f && clicks <= 0 && lvl > -24 && lvl < 4 && posOk;
                line ("| " + juce::String (cardInfo.name) + " | " + juce::String (lvl, 1) + " dB | " + juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dBFS | " + juce::String (juce::jmax (0, clicks)) + " | " + where + " " + (ok ? "✅" : "❌") + " |");
                check (ok, "efecto de linea de tiempo " + id);
            }

            {   // efectos que se parecen demasiado entre si con sus ajustes de fabrica (0 = identicos)
                std::vector<std::pair<double, juce::String>> near;
                for (size_t a = 0; a < sounds.size(); ++a) for (size_t b = a + 1; b < sounds.size(); ++b) { double d = 0; const auto& x = sounds[a].second; const auto& y = sounds[b].second; for (size_t k = 0; k < x.size(); ++k) d += std::abs (x[k] - y[k]); near.push_back ({ d / (double) juce::jmax ((size_t) 1, x.size()), sounds[a].first + " ~ " + sounds[b].first }); }
                std::sort (near.begin(), near.end()); line (""); line ("Efectos mas parecidos entre si:"); for (size_t k = 0; k < 10 && k < near.size(); ++k) line ("- " + near[k].second + " (" + juce::String (near[k].first, 3) + ")");
            }
            // ---- capas: varios efectos a la vez en la misma parte + el mismo efecto dos veces + preset ----
            std::vector<FxLayer> stack;
            for (auto* id : { "stutter", "phone", "reverse", "throw", "reverb", "harmony" }) stack.push_back (fx::makeCard (id));
            auto echo2 = fx::makeCard ("throw"); echo2.values["size"] = 2;     // mismo efecto con otro ajuste
            stack.push_back (echo2);
            std::vector<std::vector<FxLayer>> zones { stack };
            if (ends.size() > 1) zones.push_back ({ p.makeLayer ("f:Space Out") });
            auto outA = playWith (zones);
            head.playing = true;
            auto outVar = playTimeline (p, head, in, sr, 512, true);
            const int rid = p.timeline.getRegions().front().id;
            double maxDiffVar = 0;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < outA.getNumSamples(); ++i) maxDiffVar = juce::jmax (maxDiffVar, (double) std::abs (outA.getSample (c, i) - outVar.getSample (c, i)));
            bool nanA = false; float pkA = 0;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < outA.getNumSamples(); ++i) { if (! std::isfinite (outA.getSample (c, i))) nanA = true; pkA = juce::jmax (pkA, std::abs (outA.getSample (c, i))); }
            const int clicksA = countClicks (outA) - countClicks (in);
            line ("");
            line ("- 7 capas en una zona (stutter + phone + reverse + throw + reverb + harmony + otro throw distinto) y un preset de la libreria en otra zona: sin NaN, pico " + juce::String (juce::Decibels::gainToDecibels (pkA), 1) + " dBFS, clicks " + juce::String (juce::jmax (0, clicksA)) + " " + (! nanA && pkA <= 1.0f && clicksA <= 0 ? "✅" : "❌"));
            line ("- Mismo resultado con bloques de tamano variable (diferencia maxima " + juce::String (maxDiffVar, 6) + "): " + (maxDiffVar < 1e-5 ? "✅" : "❌"));
            check (! nanA && pkA <= 1.0f && clicksA <= 0, "capas");
            check (maxDiffVar < 1e-5, "bloques variables en linea de tiempo");

            // ---- deshacer / rehacer / tijera / borrador ----
            {
                auto& tl = p.timeline;
                const auto before = tl.getRegions().size();
                tl.pushUndo(); tl.splitRegion (rid, (e0.start + e0.end) / 2);
                const bool split = tl.getRegions().size() == before + 1;
                tl.undo();
                const bool undone = tl.getRegions().size() == before;
                tl.redo();
                const bool redone = tl.getRegions().size() == before + 1;
                tl.undo();
                tl.pushUndo(); tl.eraseRange (e0.start + (e0.end - e0.start) / 3, e0.start + 2 * (e0.end - e0.start) / 3);
                const bool erased = tl.getRegions().size() == before + 1;
                tl.undo();
                const bool okEdit = split && undone && redone && erased && tl.getRegions().size() == before;
                waitRendered (p);
                line ("- Tijera, borrador, deshacer y rehacer: " + juce::String (okEdit ? "✅" : "❌"));
                check (okEdit, "edicion de zonas");
            }

            // ---- cerrar y volver a abrir el proyecto ----
            setParam (p, "amount", 0.37f);
            juce::MemoryBlock mb; p.getStateInformation (mb);
            LastBarFXProcessor q;
            q.setStateInformation (mb.getData(), (int) mb.getSize());
            q.setCurrentProgram (q.getCurrentProgram());          // FL hace esto al abrir
            MockHead head2;
            q.setPlayHead (&head2); q.setPlayConfigDetails (2, 2, sr, 512); q.prepareToPlay (sr, 512);
            const bool rOk = waitRendered (q);
            q.timeline.captureOn.store (false);   // solo reproducir
            auto outB = playTimeline (q, head2, in, sr, 512);
            double maxDiff = 0;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < outA.getNumSamples(); ++i) maxDiff = juce::jmax (maxDiff, (double) std::abs (outA.getSample (c, i) - outB.getSample (c, i)));
            const bool same = rOk && q.timeline.getRegions().size() == p.timeline.getRegions().size() && maxDiff < 2e-3;
            const bool keep = std::abs (q.apvts.getRawParameterValue ("amount")->load() - 0.37f) < 1e-3f;
            line ("- Guardar y reabrir el proyecto: partes, capas y sonido iguales (diferencia maxima " + juce::String (maxDiff, 5) + "): " + (same ? "✅" : "❌"));
            line ("- Al reabrir, FL re-selecciona el programa y lo ajustado NO se pierde: " + juce::String (keep ? "✅" : "❌"));
            check (same, "reabrir proyecto con linea de tiempo");
            check (keep, "lo ajustado se pierde al reabrir");

            // ---- audicion y arrastrar a FL ----
            juce::AudioBuffer<float> bounced; double bsr = 0;
            const bool bOk = p.timeline.bounce (p.timeline.getRegions().front().id, bounced, bsr) && bounced.getNumSamples() > (int) (e0.end - e0.start) && bsr == sr;
            line ("- Exportar la parte con efectos (DRAG TO DAW): " + juce::String (bOk ? "✅" : "❌") + " (" + juce::String (bounced.getNumSamples() / sr, 2) + " s)");
            check (bOk, "bounce");
        }
    }

    //==== 10. La zona elegida no se pierde ====
    line ("");
    line ("## 10. La zona elegida (tu voz) no se pierde nunca");
    line ("");
    {
        juce::ScopedJuceInitialiser_GUI gui10;
        const auto& v = voices[0];
        juce::AudioBuffer<float> in (2, v.audio.getNumSamples() + (int) (2 * sr)); in.clear();
        for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, v.audio, c, 0, v.audio.getNumSamples());
        LastBarFXProcessor p;
        MockHead head;
        playTimeline (p, head, in, sr, 512);
        head.playing = false;
        auto& tl = p.timeline;
        const auto len = (juce::int64) v.audio.getNumSamples();
        const int zA = tl.addRegion (len / 8, len / 8 + (juce::int64) (0.5 * sr), card ("throw", 0.5f, 0.6f));
        const int zB = tl.addRegion (len / 2, len / 2 + (juce::int64) (0.5 * sr), card ("delay", 0.5f, 0.5f));
        const int zC = tl.addRegion (len * 3 / 4, len * 3 / 4 + (juce::int64) (0.4 * sr), card ("reverb", 0.5f, 0.5f));
        waitRendered (p);

        // --- la ventana: cambiar pestanas, herramientas, deshacer/rehacer, cerrar y abrir ---
        bool keepTabs = true, keepUndo = true, keepReopen = true, keepLong = true, zoomOk = false, trackpadOk = false;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* le = dynamic_cast<insane::Editor*> (ed.get());
            le->skipIntroForTests();
            check (gridtests::run (p, *le, line) == 0, "rejilla libre y con iman");
            le->selectZone (zB);
            for (auto* fxId : { "throw", "reverse", "stutter", "preset", "phone", "delay", "reverb", "tape" })
            {
                le->setFxForTests (fxId); le->tickForTests();
                keepTabs = keepTabs && le->getSelectedForTests() == zB;
            }
            // editar perillas en OTRA pestana no toca la zona elegida
            le->setFxForTests ("reverb");
            const auto bLayersBefore = tl.findRegion (zB)->layers[0].values;
            le->setFxForTests ("delay");
            keepTabs = keepTabs && le->editTarget() == zB;
            // deshacer / rehacer (Ctrl+Z / Ctrl+Y)
            tl.pushUndo(); tl.setRegionBounds (zA, len / 8, len / 8 + (juce::int64) (0.6 * sr));
            le->keyPressed (juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0));
            keepUndo = le->getSelectedForTests() == zB;
            le->keyPressed (juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0));
            keepUndo = keepUndo && le->getSelectedForTests() == zB && tl.findRegion (zB)->layers[0].values == bLayersBefore;
            // sesion larga: miles de refrescos de pantalla con cambios de pestana y reproduccion
            juce::AudioBuffer<float> blk (2, 512); juce::MidiBuffer mm;
            for (int i = 0; i < 3000; ++i)
            {
                le->tickForTests();
                if (i % 97 == 0) le->setFxForTests (i % 2 ? "throw" : "delay");
                if (i % 50 == 0) { head.playing = (i / 50) % 2 == 0; head.pos = (i * 512) % (int) len; blk.clear(); p.processBlock (blk, mm); }
                if (i % 200 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
            }
            head.playing = false;
            keepLong = le->getSelectedForTests() == zB;
            // zoom: acercar hasta 50 ms y que la vista NO se deshaga sola con los refrescos
            for (int k = 0; k < 12; ++k) le->zoomStepForTests (1);
            const double spanIn = le->viewSpanForTests();
            for (int k = 0; k < 60; ++k) le->tickForTests();
            zoomOk = spanIn <= 0.051 * sr && std::abs (le->viewSpanForTests() - spanIn) < 1.0;
            for (int k = 0; k < 3; ++k) le->zoomStepForTests (-1);
            zoomOk = zoomOk && le->viewSpanForTests() > spanIn * 7.9;
            // trackpad sin teclas: dos dedos arriba = acercar, abajo = alejar, de lado = moverse sin cambiar el zoom
            const double s0 = le->viewSpanForTests();
            for (int k = 0; k < 5; ++k) le->wheelForTests (0.0f, 0.1f);
            const double sIn = le->viewSpanForTests();
            for (int k = 0; k < 5; ++k) le->wheelForTests (0.0f, -0.1f);
            const double sOut = le->viewSpanForTests();
            const double x0 = le->viewStartForTests();
            le->wheelForTests (-0.2f, 0.01f);
            const bool panOk = std::abs (le->viewSpanForTests() - sOut) < 1.0 && le->viewStartForTests() > x0;
            trackpadOk = sIn < s0 * 0.7 && sOut > sIn * 1.4 && panOk;
        }
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed2 (p.createEditor());   // FL cierra y abre la ventana
            auto* le2 = dynamic_cast<insane::Editor*> (ed2.get());
            le2->skipIntroForTests();
            keepReopen = le2->getSelectedForTests() == zB;
        }
        line ("- Cambiar de pestana / efecto (8 veces) no suelta la zona elegida: " + juce::String (keepTabs ? "✅" : "❌"));
        line ("- Deshacer y rehacer no la sueltan: " + juce::String (keepUndo ? "✅" : "❌"));
        line ("- Cerrar y volver a abrir la ventana del plugin: sigue elegida: " + juce::String (keepReopen ? "✅" : "❌"));
        line ("- Sesion larga (3000 refrescos con play/stop y cambios de pestana): sigue elegida: " + juce::String (keepLong ? "✅" : "❌"));
        check (keepTabs, "seleccion al cambiar de pestana");
        check (keepUndo, "seleccion con deshacer/rehacer");
        check (keepReopen, "seleccion al reabrir la ventana");
        check (keepLong, "seleccion en sesion larga");
        line ("- Zoom con + / -: acerca hasta 50 ms y la vista no se deshaga sola: " + juce::String (zoomOk ? "✅" : "❌"));
        check (zoomOk, "zoom de la onda");
        line ("- Trackpad sin teclas: dos dedos arriba/abajo = zoom, de lado = moverse: " + juce::String (trackpadOk ? "✅" : "❌"));
        check (trackpadOk, "zoom con dos dedos del trackpad");

        // --- cambios rapidos: el ultimo SIEMPRE gana, aunque haya trabajos a medias ---
        for (int i = 0; i < 60; ++i)
        {
            auto l = tl.findRegion (zA)->layers; l[0].values["a"] = (float) i / 59.0f; tl.setLayers (zA, l);
            auto lb = tl.findRegion (zB)->layers; lb[0].values["mix"] = 0.2f + 0.01f * (float) i; tl.setLayers (zB, lb);   // elegir B mientras A carga
            if (i % 7 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
        }
        const bool settled = waitRendered (p);
        juce::AudioBuffer<float> mixA, mixB, refA, refB;
        tl.getRegionMix (zA, true, mixA); tl.getRegionMix (zB, true, mixB);
        juce::MemoryBlock st; p.getStateInformation (st);
        LastBarFXProcessor q;
        q.setStateInformation (st.getData(), (int) st.getSize());
        q.setPlayConfigDetails (2, 2, sr, 512); q.prepareToPlay (sr, 512);
        waitRendered (q);
        q.timeline.getRegionMix (zA, true, refA); q.timeline.getRegionMix (zB, true, refB);
        auto diff = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y)
        {
            if (x.getNumSamples() != y.getNumSamples()) return 1.0;
            double d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < x.getNumSamples(); ++i) d = juce::jmax (d, (double) std::abs (x.getSample (c, i) - y.getSample (c, i)));
            return d;
        };
        const double dA = diff (mixA, refA), dB = diff (mixB, refB);
        const bool raceOk = settled && dA < 1e-5 && dB < 1e-5 && tl.findRegion (zA)->layers[0].values.at ("a") == 1.0f;
        line ("- 120 cambios rapidos en dos zonas mientras se preparan: suena el ULTIMO ajuste (diferencia " + juce::String (juce::jmax (dA, dB), 6) + "): " + (raceOk ? "✅" : "❌"));
        check (raceOk, "cambios rapidos / carga a medias");

        // --- guardar y abrir el proyecto: mismos ids, misma zona elegida, la voz sigue ahi ---
        bool idsOk = q.timeline.getRegions().size() == 3;
        for (int id : { zA, zB, zC }) idsOk = idsOk && q.timeline.findRegion (id) != nullptr && q.timeline.findRegion (id)->start == tl.findRegion (id)->start;
        const bool selOk = q.timeline.selectedId == zB;
        const auto* qb = q.timeline.findRegion (zB);
        const bool voiceBack = qb != nullptr && q.timeline.hasAudio (qb->start, qb->end);
        // mover la zona despues de abrir: antes leia silencio y la voz se callaba
        q.timeline.setRegionBounds (zB, qb->start + (juce::int64) (0.05 * sr), qb->end);
        waitRendered (q);
        const auto* qb2 = q.timeline.findRegion (zB);
        float srcPeak = 0; for (int i = 0; i < qb2->source.getNumSamples(); ++i) srcPeak = juce::jmax (srcPeak, std::abs (qb2->source.getSample (0, i)));
        float origPeak = 0; { auto* ob = tl.findRegion (zB); for (int i = 0; i < ob->source.getNumSamples(); ++i) origPeak = juce::jmax (origPeak, std::abs (ob->source.getSample (0, i))); }
        const bool moveOk = srcPeak > origPeak * 0.5f && srcPeak > 0.01f;
        line ("- Guardar y abrir el proyecto: mismos ids de zona y la misma zona elegida: " + juce::String (idsOk && selOk ? "✅" : "❌"));
        line ("- Al abrir, la voz de las zonas vuelve a la linea de tiempo; moverla no la deja muda (pico " + juce::String (juce::Decibels::gainToDecibels (srcPeak), 1) + " dB): " + (voiceBack && moveOk ? "✅" : "❌"));
        check (idsOk && selOk, "ids y seleccion al reabrir el proyecto");
        check (voiceBack && moveOk, "voz al reabrir y mover una zona");

        // --- audio que falta: la zona se queda con ERROR, las otras suenan, nada se rompe ---
        bool missOk = false;
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize()))
        {
            bool removed = false;
            std::function<void (juce::XmlElement&)> walk = [&] (juce::XmlElement& e)
            {
                if (e.hasTagName ("Region") && (int) e.getIntAttribute ("id") == zC && ! removed)
                {
                    for (int i = e.getNumAttributes(); --i >= 0;)
                        if (e.getAttributeName (i).contains ("audio")) e.removeAttribute (e.getAttributeName (i));
                    removed = true;
                }
                for (auto* c : e.getChildIterator()) walk (*c);
            };
            walk (*xml);
            juce::MemoryBlock bad; juce::AudioProcessor::copyXmlToBinary (*xml, bad);
            LastBarFXProcessor r;
            r.setStateInformation (bad.getData(), (int) bad.getSize());
            r.setPlayConfigDetails (2, 2, sr, 512); r.prepareToPlay (sr, 512);
            waitRendered (r);
            MockHead h3;
            r.timeline.captureOn.store (false);
            auto out = playTimeline (r, h3, in, sr, 512);
            bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) finite = finite && std::isfinite (out.getSample (c, i));
            missOk = removed && r.timeline.getRegions().size() == 3
                  && r.timeline.zoneState (zC) == Timeline::ZoneState::error
                  && r.timeline.zoneState (zA) == Timeline::ZoneState::ready && r.timeline.zoneState (zB) == Timeline::ZoneState::ready
                  && r.timeline.selectedId == zB && finite;
            line ("- Audio de una zona que falta en el proyecto: la zona NO se borra, se marca ERROR (\"" + r.timeline.zoneError (zC) + "\"), las demas suenan: " + (missOk ? "✅" : "❌"));
        }
        check (missOk, "audio que falta");

        // --- BPM: sigue a FL por defecto; MANUAL a proposito gana sobre FL y se guarda con el proyecto ---
        {
            LastBarFXProcessor b;
            MockHead hb; hb.bpm = 140.0; hb.playing = false;
            b.setPlayHead (&hb); b.setPlayConfigDetails (2, 2, sr, 512); b.prepareToPlay (sr, 512);
            juce::AudioBuffer<float> blk (2, 512); blk.clear(); juce::MidiBuffer mm; b.processBlock (blk, mm);
            const bool follows = std::abs (b.effectiveBpm() - 140.0) < 1e-6;
            b.manualBpm = 92.0; b.bpmManual.store (true);
            const bool manWins = std::abs (b.effectiveBpm() - 92.0) < 1e-6;
            juce::MemoryBlock bm; b.getStateInformation (bm);
            LastBarFXProcessor b2; b2.setStateInformation (bm.getData(), (int) bm.getSize());
            b2.setPlayHead (&hb); b2.setPlayConfigDetails (2, 2, sr, 512); b2.prepareToPlay (sr, 512); b2.processBlock (blk, mm);
            const bool kept = b2.bpmManual.load() && std::abs (b2.effectiveBpm() - 92.0) < 1e-6;
            b2.bpmManual.store (false);
            const bool back = std::abs (b2.effectiveBpm() - 140.0) < 1e-6;
            const bool bpmOk = follows && manWins && kept && back;
            line ("- BPM: sigue a FL (140), MANUAL a proposito gana (92), se guarda con el proyecto y vuelve a FL: " + juce::String (bpmOk ? "✅" : "❌"));
            check (bpmOk, "bpm manual / sync");
        }
    }
    flex();
    screentests::run ([] (const juce::String& t) { line (t); }, [] (bool b, const juce::String& t) { check (b, t); }, voices[1].audio);
    line ("");
    line ("---");
    line (failures == 0 ? "**Resultado: todas las comprobaciones pasaron.**" : "**Resultado: " + juce::String (failures) + " comprobaciones fallaron (ver ❌ arriba).**");
    out.replaceWithText (report);
    return failures == 0 ? 0 : 1;
}
