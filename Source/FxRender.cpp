#include "FxRender.h"
#include "FxEngines.h"
#include "TailEngine.h"
#include "DSP.h"
#include "ParamSpec.h"
#include <cmath>

using namespace lbfx;

namespace fx
{
//==============================================================================
// el nombre de la casilla del secuenciador: se cambia aqui y en ningun otro sitio
static constexpr const char* seqName = "EFFECTRIX";

const std::vector<CardInfo>& cards()
{
    static const std::vector<CardInfo> c {
        // el orden de la maqueta: primero los 12 creativos, luego los de modulacion y tiempo, luego los clasicos
        { "seq",     seqName,      "Dibuja un patron: cada fila es un efecto y cada columna un paso en tiempo.", { "", "", "" }, { 0, 0, 0 }, { "1/16", "1/8", "1/32" }, 0xff39ff14, true },
        { "stutter", "STUTTER",    "Repite el pedacito en tiempo sobre todos los compases elegidos.",  { "", "", "" }, { 0, 0, 0 }, { "SYNC", "FREE", "GATE" }, 0xffff2bd6, true },
        { "rhythm",  "RHYTHM FX",  "Reordena, corta o rebota la voz siguiendo un patron ritmico.",      { "", "", "" }, { 0, 0, 0 }, { "CHOP", "GATE", "BOUNCE" }, 0xff2fb4ff, false },
        { "pitch",   "PITCH",      "Sube o baja el tono; la curva lo mueve en el tiempo.",              { "", "", "" }, { 0, 0, 0 }, { "SHIFT", "GLIDE", "STEPS" }, 0xffa04dff, true },
        { "funky",   "FUNKY FILTER", "Filtro con caracter: sigue tu voz, barre o late en tiempo.",      { "", "", "" }, { 0, 0, 0 }, { "GROOVE", "WAH", "SWEEP" }, 0xffff8a1f, true },
        { "riser",   "RISER",      "Sube la tension hasta el corte: tono, filtro, espacio y ruido.",    { "", "", "" }, { 0, 0, 0 }, { "FULL", "VOICE", "NOISE" }, 0xff39ff14, false },
        { "freeze",  "FREEZE",     "Congela un instante y lo sostiene como una textura.",               { "", "", "" }, { 0, 0, 0 }, { "HOLD", "PAD", "BEATS" }, 0xff3da5ff, false },
        { "angel",   "ANGEL",      "Octavas luminosas, aire y una cola celestial.",                     { "", "", "" }, { 0, 0, 0 }, { "HALO", "CHOIR", "TRANCE" }, 0xff6ff2ff, false },
        { "slice",   "SLICE",      "Trance gate: corta la voz en tiempo.",                              { "", "", "" }, { 0, 0, 0 }, { "GATE", "SOFT", "PAN" }, 0xff22e6ff, true },
        { "abyss",   "ABYSS",      "La voz se hunde: grave, oscura y enorme.",                          { "", "", "" }, { 0, 0, 0 }, { "DEEP", "CAVE", "VOID" }, 0xff7a2bff, false },
        { "twin",    "TWIN",       "Otra toma a cada lado, con afinacion y tiempo que se mueven.",      { "", "", "" }, { 0, 0, 0 }, { "DUO", "WIDE", "CROWD" }, 0xff8dff3a, false },
        { "trail",   "TRAIL",      "Ecos que evolucionan y se deshacen en una nube.",                   { "", "", "" }, { 0, 0, 0 }, { "ECHO", "CLOUD", "CLIMB" }, 0xffff7a1f, false },
        { "tremolo", "TREMOLO",    "El volumen late en tiempo, con la forma que quieras.",              { "", "", "" }, { 0, 0, 0 }, { "SINE", "TRIANGLE", "SQUARE" }, 0xffff4fd8, true },
        { "revtrem", "REVERB + TREMOLO", "Una reverb que respira en tiempo; tu voz queda quieta.",      { "", "", "" }, { 0, 0, 0 }, { "SINE", "TRIANGLE", "SQUARE" }, 0xffc77bff, true },
        { "stretch", "TIME STRETCH", "Cambia la velocidad y la duracion, con o sin cambiar el tono.",   { "", "", "" }, { 0, 0, 0 }, { "KEEP PITCH", "TAPE", "FREE" }, 0xff4dffe0, false },
        { "deepvox", "DEEP VOX", "Tu voz con cuerpo de gigante: subgrave, calor y densidad.", { "", "", "" }, { 0, 0, 0 }, { "WARM", "DARK", "GIANT" }, 0xff22e6ff, false },
        { "chop", "CHOP", "Toma tus propias silabas y las toca como un instrumento, afinadas.", { "", "", "" }, { 0, 0, 0 }, { "MELODY", "SHUFFLE", "PLUCK" }, 0xffff4fd8, false },
        { "highvox", "HIGH VOX", "Aire, presencia y brillo nuevo en los agudos.", { "", "", "" }, { 0, 0, 0 }, { "AIR", "CRISP", "TINY" }, 0xff3da5ff, false },
        { "hall", "HALL", "Un salon enorme que florece detras de tu voz.", { "", "", "" }, { 0, 0, 0 }, { "HEAVEN", "TRANCE", "CATHEDRAL" }, 0xffe05bff, false },
        { "gate", "GATE", "Control exacto del volumen: por pasos, por nivel o bombeando en tiempo.", { "", "", "" }, { 0, 0, 0 }, { "STEPS", "CLEAN", "PUMP" }, 0xffb6ff3a, true },
        { "pan", "PAN", "La voz se mueve de lado a lado en tiempo.", { "", "", "" }, { 0, 0, 0 }, { "SMOOTH", "JUMP", "RANDOM" }, 0xff8dff3a, false },
        { "warp", "WARP", "Tuerce el tiempo: vinilo, scratch o goma.", { "", "", "" }, { 0, 0, 0 }, { "WOBBLE", "SCRATCH", "ELASTIC" }, 0xff3d5cff, false },
        { "demon",   "DEMON",      "Una voz oscura, agresiva y distorsionada.", { "TONO", "CUERPO", "MIX" },          { 0.6f, 0.4f, 0.6f },    { "CLASSIC", "BEAST", "HELL" },                     0xffff3d55, false },
        { "aura", "AURA", "Tu voz deshecha en una niebla suave.", { "", "", "" }, { 0, 0, 0 }, { "MIST", "VELVET", "GLOW" }, 0xffff6a3d, false },
        { "shift", "SHIFT", "Melodias, acordes o voces de otro planeta con tu tono.", { "", "", "" }, { 0, 0, 0 }, { "SCALE", "CHORD", "ALIEN" }, 0xff6b7bff, true },
        { "bend", "BEND", "El tono cae, entra resbalando u ondula.", { "", "", "" }, { 0, 0, 0 }, { "DROP", "SCOOP", "WAVE" }, 0xff5dff8a, false },
        { "lift", "LIFT", "Todo sube: tono, brillo y ancho, hasta el corte.", { "", "", "" }, { 0, 0, 0 }, { "OCTAVE", "SHEPARD", "HYPE" }, 0xffd05bff, false },
        { "halo", "HALO", "La reverb se enciende y sube octava tras octava.", { "", "", "" }, { 0, 0, 0 }, { "OCTAVE", "FIFTH", "DOUBLE" }, 0xffffb52e, false },
        { "space", "SPACE", "Ancho, orbita alrededor de tu cabeza o distancia.", { "", "", "" }, { 0, 0, 0 }, { "WIDE", "ORBIT", "FAR" }, 0xff8a6bff, false },
        { "throw",   "THROW",      "La ultima palabra rebota de lado a lado, en tiempo, y se va.",     { "ESPACIO", "BRILLO", "MIX" },       { 0.45f, 0.55f, 0.6f },  { "1/8", "1/4", "1/2" },            0xff39ff14, false },
        { "reverse", "REVERSE",    "Reverb al reves que ENTRA a la palabra. Ideal en intros y arranques de frase.", { "ESPACIO", "BRILLO", "ENTRADA" }, { 0.7f, 0.6f, 0.8f }, { "CORTO", "MEDIO", "LARGO" }, 0xff00f0ff, false },
        { "tape",    "TAPE",       "La cinta se frena al final de la parte (tape stop).",               { "CURVA", "BRILLO", "MIX" },         { 0.5f, 0.5f, 1.0f },    { "CORTO", "MEDIO", "LARGO" },      0xffff8a1f, false },
        { "doubler", "DOUBLER",    "Dos tomas extra a los lados: la voz suena gruesa y abierta.",       { "ANCHO", "AFINACION", "MIX" },      { 0.7f, 0.4f, 0.55f },   { "", "", "" },                     0xff2f7dff, false },
        { "phone",   "PHONE",      "El sonido de llamada, justo en esa palabra.",                       { "SUCIO", "BRILLO", "LLAMADA" },     { 0.5f, 0.5f, 1.0f },    { "TELEFONO", "RADIO", "MEGAFONO" }, 0xffff3ea5, false },
        { "delay",   "DELAY",      "Delay estereo clasico sincronizado al BPM.",                        { "FEEDBACK", "BRILLO", "MIX" },      { 0.45f, 0.5f, 0.45f },  { "1/8", "1/4", "1/2" },            0xff1fb8a8, false },
        { "reverb",  "REVERB",     "Espacio alrededor de la palabra: de cuarto a catedral.",            { "ESPACIO", "BRILLO", "MIX" },       { 0.55f, 0.5f, 0.5f },   { "CUARTO", "SALA", "CATEDRAL" },   0xffb04dff, false },
        { "revverb", "REVERSE REVERB", "BEFORE: la cola al reves crece hasta entrar en la palabra. AFTER: crece despues de la parte y se corta en tiempo.",  { "ESPACIO", "BRILLO", "MIX" },       { 0.6f, 0.55f, 0.65f },  { "CORTO", "MEDIO", "LARGO" },      0xffe070ff, false },
        { "chorus",  "CHORUS",     "Coro suave que ensancha la voz.",                                   { "DEPTH", "VELOCIDAD", "MIX" },      { 0.5f, 0.4f, 0.55f },   { "", "", "" },                     0xff9fb4ff, false },
        { "harmony", "HARMONY",    "Una armonia afinada al lado de tu voz.",                            { "INTERVALO", "ANCHO", "MIX" },      { 0.75f, 0.6f, 0.6f },   { "", "", "" },                     0xffffb547, false },
        // los tres que faltaban en la maqueta INSANE (se suman; los demas efectos no cambian)
        { "eq",      "EQ",         "Limpia graves y barro y levanta presencia y aire. Con velocidad, el brillo late en tiempo.", { "INTENSIDAD", "TONO", "MIX" }, { 0.55f, 0.5f, 1.0f }, { "FIJO", "1/2", "1/8" }, 0xff5dff8a, false },
        { "filter",  "FILTER",     "Filtro resonante que se cierra sobre la palabra y barre en tiempo.", { "INTENSIDAD", "RESONANCIA", "MIX" }, { 0.6f, 0.45f, 1.0f },  { "FIJO", "1/2", "1/8" },           0xffff4fd8, false },
        { "distort", "DISTORT",    "Saturacion fuerte de la palabra. Con velocidad, la distorsion late en tiempo.", { "INTENSIDAD", "BRILLO", "MIX" }, { 0.55f, 0.55f, 1.0f }, { "FIJO", "1/2", "1/8" }, 0xffc45bff, false },
        { "glitch",  "GLITCH",     "Rompe la palabra en pedazos en tiempo: unos se repiten, otros van al reves, saltan de octava o se pixelan.", { "INTENSIDAD", "CAOS", "MIX" }, { 0.6f, 0.4f, 1.0f }, { "1/32", "1/16", "1/8" }, 0xff4dffe0, false },
    };
    return c;
}

const CardInfo* findCard (const juce::String& id)
{
    for (auto& c : cards()) if (id == c.id) return &c;
    return nullptr;
}

FxLayer makeCard (const juce::String& id)
{
    FxLayer l;
    l.presetKey = "fx:" + id;
    l.values["v"] = 2.0f;                                          // capa del motor nuevo (cadena + curva)
    if (auto* c = findCard (id))
    {
        l.name = c->name;
        const bool noModes = juce::String (c->mode[0]).isEmpty(), firstMode = juce::String (c->knob[0]).isEmpty() || juce::StringArray { "eq", "distort" }.contains (id);
        l.values["size"] = noModes || firstMode ? 0.0f : id == "reverse" ? 2.0f : id == "revverb" ? 5.0f : 1.0f;      // REVERSE REVERB: 0..2 = AFTER (como siempre), 3..5 = BEFORE
        for (auto& k : spec (l).knobs) l.values[k.id] = k.def;
        if (id == "stutter" || id == "slice" || id == "funky") l.grid.assign (16, 1);
        if (id == "pitch") l.grid = { 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1 };
        if (id == "tremolo" || id == "revtrem" || id == "gate" || id == "shift") loadPattern (l, 0);
        if (id == "seq") loadPattern (l, 0);
        if (id == "riser") l.curve = Curve::make (Curve::buildUp, 8);
    }
    return l;
}

const juce::StringArray& rateNames() { static const juce::StringArray r { "1/64", "1/32", "1/16", "1/8", "1/4" }; return r; }
double rateBeats (int i) { static const double b[] = { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0 }; return b[juce::jlimit (0, 4, i)]; }

static int syncIndex (float a) { return juce::jlimit (0, 5, (int) std::floor (a * 5.999f)); }
juce::String syncName (float a) { static const char* n[] = { "1/8", "1/8D", "1/4", "1/4D", "1/2", "1 BAR" }; return n[syncIndex (a)]; }
double syncBeats (float a)      { static const double b[] = { 0.5, 0.75, 1.0, 1.5, 2.0, 4.0 }; return b[syncIndex (a)]; }

int pitchSemis (float a01)      { return juce::roundToInt (juce::jlimit (0.0f, 1.0f, a01) * 24.0f) - 12; }
static const char* harmonyNames[] = { "-8va", "-5a", "+3a m", "+3a M", "+5a", "+8va" };
static const int harmonySemis[] = { -12, -7, 3, 4, 7, 12 };
int harmonyInterval (float a01) { return harmonySemis[juce::jlimit (0, 5, (int) std::floor (a01 * 5.999f))]; }
static int rateIndex (float a01) { return juce::jlimit (0, 4, (int) std::floor (a01 * 4.999f)); }

juce::String knobText (const juce::String& id, int k, float v, double)
{
    if (id == "pitch" && k == 0)   { const int st = pitchSemis (v); return (st > 0 ? "+" : "") + juce::String (st) + " st"; }
    if (id == "pitch" && k == 1)   { const int st = juce::roundToInt ((v - 0.5f) * 12.0f); return (st > 0 ? "+" : "") + juce::String (st); }
    if (id == "harmony" && k == 0) return harmonyNames[juce::jlimit (0, 5, (int) std::floor (v * 5.999f))];
    if (id == "demon" && k == 0)   return juce::String (-5 - juce::roundToInt (v * 7.0f)) + " st";
    if (id == "doubler" && k == 1) return juce::String (juce::roundToInt (4 + v * 21)) + " ct";
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}

//==============================================================================
namespace
{
    using Buf = juce::AudioBuffer<float>;

    float rmsActive (const float* x, int n)
    {
        // RMS de las zonas con voz (ignora silencios para que el nivel no dependa de la seleccion)
        double peak = 0; const int w = 256;
        std::vector<double> e;
        for (int i = 0; i + w <= n; i += w)
        {
            double s = 0; for (int k = 0; k < w; ++k) s += x[i + k] * x[i + k];
            e.push_back (s / w); peak = juce::jmax (peak, s / w);
        }
        if (e.empty()) { double s = 0; for (int i = 0; i < n; ++i) s += x[i] * x[i]; return (float) std::sqrt (s / juce::jmax (1, n)); }
        double sum = 0; int cnt = 0;
        for (auto v : e) if (v > peak * 0.05) { sum += v; ++cnt; }
        return (float) std::sqrt (sum / juce::jmax (1, cnt));
    }

    // RMS maximo en ventanas de 300 ms (lo que el oido percibe como "volumen" de una cola)
    float loudestWindow (const Buf& b)
    {
        const int n = b.getNumSamples(), w = 4096;
        double best = 0, run = 0;
        std::vector<double> blocks;
        for (int i = 0; i < n; i += 512)
        {
            double s = 0; const int m = juce::jmin (512, n - i);
            for (int c = 0; c < b.getNumChannels(); ++c) { auto* d = b.getReadPointer (c, i); for (int k = 0; k < m; ++k) s += d[k] * d[k]; }
            blocks.push_back (s / (m * b.getNumChannels()));
        }
        const int wb = juce::jmax (1, w / 512);
        for (size_t i = 0; i < blocks.size(); ++i)
        {
            run += blocks[i]; if (i >= (size_t) wb) run -= blocks[i - (size_t) wb];
            best = juce::jmax (best, run / wb);
        }
        return (float) std::sqrt (best);
    }

    void normaliseTo (Buf& b, float targetRms)
    {
        const float r = loudestWindow (b);
        if (r > 1e-6f) b.applyGain (juce::jlimit (0.0f, 16.0f, targetRms / r));
    }

    // longitud util: corta la cola cuando cae por debajo de -70 dB del pico
    int trimTail (const Buf& b, int minLen)
    {
        float pk = b.getMagnitude (0, b.getNumSamples());
        const float thr = pk * 0.0003f;
        for (int i = b.getNumSamples() - 1; i > minLen; --i)
            for (int c = 0; c < b.getNumChannels(); ++c)
                if (std::abs (b.getSample (c, i)) > thr) return juce::jmin (b.getNumSamples(), i + 64);
        return juce::jmin (b.getNumSamples(), minLen);
    }

    void fadeEdges (Buf& b, int start, int len, int fade)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < fade && i < len; ++i)
            {
                const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) i / (float) fade);
                b.getWritePointer (c)[start + i] *= g;
                b.getWritePointer (c)[start + len - 1 - i] *= g;
            }
    }

    // Reverb solo-wet (sin la senal original), con HP de entrada para que no embarre
    Buf reverbWet (const Buf& in, int extra, double sr, float size, float damp, float preMs)
    {
        const int n = in.getNumSamples() + extra;
        Buf a (2, n); a.clear();
        juce::IIRFilter hp[2];
        for (int c = 0; c < 2; ++c)
        {
            hp[c].setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 180.0, 0.7));
            auto* d = a.getWritePointer (c); auto* s = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
            for (int i = 0; i < in.getNumSamples(); ++i) d[i] = hp[c].processSingleSampleRaw (s[i]);
        }
        Buf dry; dry.makeCopyOf (a);
        auto rv = std::make_unique<FdnReverb>();
        rv->prepare (sr);
        for (int i = 0; i < n; i += 512)
        {
            const int m = juce::jmin (512, n - i);
            rv->process (a.getWritePointer (0, i), a.getWritePointer (1, i), m, size, damp, preMs, 1.0f, false);
        }
        for (int c = 0; c < 2; ++c) a.addFrom (c, 0, dry, c, 0, n, -0.35f);    // mix=1 deja 0.35 del seco: se quita
        return a;
    }

    // Pitch sin cambiar la duracion (PSOLA del motor), alineado con el original
    // glideFrom: tono del que parte (igual a semis = sin deslizar, como siempre)
    Buf pitchShift (const float* x, int n, double sr, float semis, float formant, float glideFrom)
    {
        Buf out (2, n); out.clear();
        if (std::abs (semis) < 0.01f && std::abs (formant) < 0.01f) { for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, x, n); return out; }
        TailEngine e;
        e.prepare (sr, 512);
        TailEngine::Settings s;
        s.pitchStart = glideFrom; s.pitchEnd = semis;
        s.formant = formant;
        s.tailSec = (float) (2.0 * n / sr + 0.5);
        s.gain = 1.0f; s.lowCut = 20.0f; s.revMix = 0; s.echoFb = 0; s.width = s.widthStart = 1;
        Buf ring (2, n + 16); ring.clear();
        for (int c = 0; c < 2; ++c) ring.copyFrom (c, 0, x, n);
        e.trigger (ring, ring.getNumSamples(), 0, n, s);
        const int total = n + (int) (0.2 * sr);
        Buf tmp (2, total); tmp.clear();
        Buf io (2, 512);
        for (int p = 0; p < total; p += 512)
        {
            io.clear(); const int m = juce::jmin (512, total - p);
            e.process (io, m, s);
            for (int c = 0; c < 2; ++c) tmp.copyFrom (c, p, io, c, 0, m);
        }
        // alineacion: correlacion de envolventes (el granular puede adelantar/atrasar unos ms)
        auto env = [] (const float* d, int len, int hop) { std::vector<float> e; for (int i = 0; i + hop <= len; i += hop) { float s = 0; for (int k = 0; k < hop; ++k) s += std::abs (d[i + k]); e.push_back (s); } return e; };
        const int hop = 64;
        auto e0 = env (x, n, hop), e1 = env (tmp.getReadPointer (0), total, hop);
        int bestLag = 0; double best = -1;
        for (int lag = -20; lag <= 60; ++lag)
        {
            double s = 0;
            for (size_t i = 0; i < e0.size(); ++i) { const int j = (int) i + lag; if (j >= 0 && j < (int) e1.size()) s += e0[i] * e1[(size_t) j]; }
            if (s > best) { best = s; bestLag = lag; }
        }
        const int shift = bestLag * hop;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) { const int j = i + shift; out.setSample (c, i, j >= 0 && j < total ? tmp.getSample (c, j) : 0.0f); }
        // mismo nivel que el original
        const float r0 = rmsActive (x, n), r1 = rmsActive (out.getReadPointer (0), n);
        if (r1 > 1e-6f) out.applyGain (juce::jlimit (0.25f, 4.0f, r0 / r1));
        return out;
    }

    Buf pitchShift (const float* x, int n, double sr, float semis, float formant = 0.0f) { return pitchShift (x, n, sr, semis, formant, semis); }

    float layerValue (const FxLayer& l, const char* id, float def)
    {
        auto it = l.values.find (id);
        return it != l.values.end() ? it->second : def;
    }
}

//==============================================================================
void render (const Source& src, const std::vector<FxLayer>& layers, Result& out)
{
    if (needsChain (layers)) renderChain (src, layers, out);
    else renderClassic (src.audio, layers, src.sr, src.bpm, out);
}

void render (const juce::AudioBuffer<float>& mono, const std::vector<FxLayer>& layers, double sr, double bpm, Result& out)
{
    render (Source { mono, sr, bpm, 0, 0 }, layers, out);
}

void renderClassic (const juce::AudioBuffer<float>& mono, const std::vector<FxLayer>& layers, double sr, double bpm, Result& out, const float* amount)
{
    const int n = mono.getNumSamples();
    out.wet.setSize (2, 0); out.wetOffset = 0; out.dryGain.assign ((size_t) n, 1.0f);
    if (n <= 0 || sr <= 0) return;
    bpm = bpm > 20 ? bpm : 120.0;
    const double beat = 60.0 / bpm * sr;
    const float* x = mono.getReadPointer (0);
    const float wordRms = juce::jmax (1e-4f, rmsActive (x, n));
    const int fade4 = juce::jmax (8, (int) (0.004 * sr));

    auto K = [] (const FxLayer& l, int k) { static const char* id[] = { "a", "b", "c" }; return juce::jlimit (0.0f, 1.0f, layerValue (l, id[k], 0.5f)); };
    auto Size = [] (const FxLayer& l) { return juce::jlimit (0, 2, juce::roundToInt (layerValue (l, "size", 1.0f))); };
    auto idOf = [] (const FxLayer& l) { return l.presetKey.startsWith ("fx:") ? l.presetKey.substring (3) : juce::String(); };

    //==== 1) INSERTS en serie (reemplazan la voz dentro de la parte): stutter -> tape -> pitch -> phone ====
    std::vector<float> s (x, x + n);
    std::vector<float> panPos ((size_t) n, 0.0f);       // -1 izquierda .. +1 derecha (ping-pong del stutter)
    bool insert = false;
    auto mixInto = [&] (const std::vector<float>& fxSig, float mix)
    {
        for (int i = 0; i < n; ++i) s[(size_t) i] = s[(size_t) i] * (1.0f - mix) + fxSig[(size_t) i] * mix;
        insert = true;
    };

    for (auto* want : { "stutter", "glitch", "tape", "pitch", "phone", "eq", "filter", "distort" })
        for (auto& l : layers)
        {
            if (idOf (l) != want) continue;
            const juce::String id (want);
            const float mix = K (l, 2);
            if (mix < 0.001f) continue;
            std::vector<float> y (s);

            if (id == "stutter")
            {
                // 8 PASOS del tamano elegido (1/32, 1/16, 1/8). Paso encendido = repite el pedacito;
                // apagado = silencio. Despues de los pasos la palabra sigue en su sitio: en tiempo.
                static const double beatsFor[] = { 0.125, 0.25, 0.5 };
                const int slice = juce::jlimit (32, n, (int) std::llround (beatsFor[Size (l)] * beat));
                const int steps = juce::jlimit (1, 255, (int) layerValue (l, "steps", 255.0f));
                const int nSteps = juce::jmin (8, n / slice);
                if (nSteps < 2) continue;
                const float pp = K (l, 0), fadeIn = K (l, 1);
                const int f = juce::jmin (slice / 4, juce::jmax (16, (int) (0.002 * sr)));
                for (int k = 0; k < nSteps; ++k)
                {
                    const bool onStep = (steps >> k) & 1;
                    const float g = onStep ? juce::jmap ((float) k / (float) (nSteps - 1), 1.0f - 0.92f * fadeIn, 1.0f) : 0.0f;
                    const float panK = (k & 1 ? 1.0f : -1.0f) * pp;           // ping-pong
                    for (int i = 0; i < slice; ++i)
                    {
                        float w = 1.0f;
                        if (i < f && k > 0) w = (float) i / (float) f;
                        if (i >= slice - f) w = juce::jmin (w, (float) (slice - 1 - i) / (float) f);
                        y[(size_t) (k * slice + i)] = s[(size_t) i] * w * g;
                        panPos[(size_t) (k * slice + i)] = panK;
                    }
                }
                const int from = nSteps * slice;
                for (int i = 0; i < f && from + i < n; ++i) y[(size_t) (from + i)] = s[(size_t) (from + i)] * (float) i / (float) f;
            }
            else if (id == "glitch")
            {
                // La palabra se corta en pedazos clavados al tempo y cada pedazo sufre algo distinto.
                // El azar es fijo (misma zona = mismo resultado siempre); CAOS elige cuanto varia.
                static const double beatsFor[] = { 0.125, 0.25, 0.5 };
                const int slice = juce::jlimit (64, juce::jmax (64, n), (int) std::llround (beatsFor[Size (l)] * beat));
                const float amt = K (l, 0), chaos = K (l, 1);
                const int f = juce::jmin (slice / 6, juce::jmax (24, (int) (0.003 * sr)));
                juce::Random rnd (4321 + juce::roundToInt (chaos * 40.0f));
                int kind = 0;
                for (int a = 0, k = 0; a < n; a += slice, ++k)
                {
                    const int len = juce::jmin (slice, n - a);
                    const float dice = rnd.nextFloat(); const int pick = rnd.nextInt (5);
                    kind = k == 0 ? 0 : (rnd.nextFloat() < 0.35f + 0.65f * chaos ? pick : kind);
                    if (k > 0 && dice > 0.25f + 0.75f * amt) continue;                      // este pedazo queda limpio
                    const int sub = juce::jmax (32, len / (kind == 0 ? 4 : 2)), hold = juce::jmax (2, (int) (sr / (9000.0 - 7000.0 * amt)));
                    for (int i = 0; i < len; ++i)
                    {
                        int q = i; float g = 1.0f;
                        switch (kind)
                        {
                            case 0: q = i % sub; g = juce::jmin (1.0f, (float) juce::jmin (i % sub + 1, sub - i % sub) / (float) juce::jmin (f, sub / 4)); break;     // se atasca
                            case 1: q = len - 1 - i; break;                                    // al reves
                            case 2: q = i - i % hold; break;                                   // pixelado
                            case 3: q = (i * 2) % len; if (i * 2 >= len - f) g = juce::jmin (1.0f, std::abs ((float) (i * 2 - len)) / (float) f); break;            // octava arriba
                            default: g = juce::jlimit (0.0f, 1.0f, (float) (len * 5 / 8 - i) / (float) f); break;      // corte
                        }
                        const float edge = juce::jmin (1.0f, (float) juce::jmin (i + (a == 0 ? f : 0), len - 1 - i + (a + len >= n ? f : 0)) / (float) f);
                        const float wetv = s[(size_t) (a + q)] * g, dry = s[(size_t) (a + i)];
                        y[(size_t) (a + i)] = dry + (wetv - dry) * edge;                        // entra y sale del pedazo sin click
                    }
                }
            }
            else if (id == "tape")
            {
                // frenada: la velocidad cae de 1 a 0 en el tramo final (1/4, 1/2 o toda la parte)
                static const float part[] = { 0.25f, 0.5f, 1.0f };
                const int L = juce::jmax (64, (int) (n * part[Size (l)]));
                const int st = n - L;
                const float curve = 0.6f + 2.4f * K (l, 0);
                OnePole lp; double pos = st;
                for (int i = st; i < n; ++i)
                {
                    const float t = (float) (i - st) / (float) L;
                    const double rate = std::pow (1.0 - t, (double) curve);
                    const int a = (int) pos; const float fr = (float) (pos - a);
                    const float v0 = a < n ? s[(size_t) a] : 0.0f, v1 = a + 1 < n ? s[(size_t) a + 1] : v0;
                    lp.setLowpass (juce::jmax (200.0, 18000.0 * std::pow (rate, 0.5 + 1.5 * (1.0 - K (l, 1)))), sr);
                    y[(size_t) i] = lp.lp (v0 + fr * (v1 - v0)) * (float) juce::jmin (1.0, rate * 4.0);
                    pos += rate;
                }
            }
            else if (id == "pitch")
            {
                const float semis = (float) pitchSemis (K (l, 0));
                const float form = (K (l, 1) - 0.5f) * 12.0f;
                if (std::abs (semis) < 0.01f && std::abs (form) < 0.5f) continue;
                static const float from[] = { 1.0f, 0.5f, 0.0f };          // DIRECTO (como siempre), MEDIO, LENTO: se desliza hasta el tono
                auto p = pitchShift (s.data(), n, sr, semis, form, semis * from[Size (l)]);
                for (int i = 0; i < n; ++i) y[(size_t) i] = p.getSample (0, i);
            }
            else if (id == "phone")
            {
                const float dirt = K (l, 0), tone = K (l, 1);
                const int md = Size (l);    // 0 telefono, 1 radio, 2 megafono
                const double lo = md == 0 ? juce::jmap ((double) tone, 650.0, 380.0) : md == 1 ? juce::jmap ((double) tone, 420.0, 220.0) : juce::jmap ((double) tone, 900.0, 600.0);
                const double hi = md == 0 ? juce::jmap ((double) tone, 2400.0, 3800.0) : md == 1 ? juce::jmap ((double) tone, 3200.0, 5600.0) : juce::jmap ((double) tone, 2000.0, 3000.0);
                juce::IIRFilter h1, h2, l1, l2, pk;
                h1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, lo, 0.75)); h2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, lo, 0.75));
                l1.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, hi, 0.9));   l2.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, hi, 0.9));
                pk.setCoefficients (juce::IIRCoefficients::makePeakFilter (sr, juce::jmap ((double) tone, 1100.0, 1900.0), 1.1, 2.4f));
                const float drive = 1.0f + (md == 2 ? 10.0f : 6.0f) * dirt;
                for (int i = 0; i < n; ++i)
                {
                    const float v = pk.processSingleSampleRaw (l2.processSingleSampleRaw (l1.processSingleSampleRaw (h2.processSingleSampleRaw (h1.processSingleSampleRaw (s[(size_t) i])))));
                    y[(size_t) i] = std::tanh (v * drive) / drive;
                }
                const float g = rmsActive (s.data(), n) / juce::jmax (1e-6f, rmsActive (y.data(), n));
                for (auto& v : y) v *= juce::jlimit (0.1f, 12.0f, g);
            }
            else   // eq / filter / distort
            {
                // velocidad: 0 = fijo; 1 y 2 = un vaiven suave clavado al tempo (1/2 y 1/8)
                static const double period[] = { 0.0, 2.0, 0.5 };
                const double T = period[Size (l)] * beat;
                auto lfo = [T] (int i) { return T > 1.0 ? 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * i / T) : 1.0f; };
                auto env = [amount] (int i) { return amount != nullptr ? amount[i] : 1.0f; };
                const float amt = K (l, 0), tone = K (l, 1);
                if (id == "eq")
                {
                    juce::IIRFilter hp, mud, pres, air;
                    hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, juce::jmap (amt, 40.0f, 130.0f), 0.7));
                    mud.setCoefficients (juce::IIRCoefficients::makePeakFilter (sr, 320.0, 0.9, juce::Decibels::decibelsToGain (-7.0f * amt)));
                    pres.setCoefficients (juce::IIRCoefficients::makePeakFilter (sr, juce::jmap (tone, 1800.0f, 4200.0f), 0.8, juce::Decibels::decibelsToGain (8.0f * amt)));
                    air.setCoefficients (juce::IIRCoefficients::makeHighShelf (sr, juce::jmin (9000.0, sr * 0.4), 0.7, juce::Decibels::decibelsToGain ((-3.0f + 13.0f * tone) * amt)));
                    for (int i = 0; i < n; ++i)
                    {
                        const float v = hp.processSingleSampleRaw (s[(size_t) i]);
                        const float w = air.processSingleSampleRaw (pres.processSingleSampleRaw (mud.processSingleSampleRaw (v)));
                        const float m = lfo (i) * env (i);
                        y[(size_t) i] = v + (w - v) * m;
                    }
                }
                else if (id == "filter")
                {
                    // pasa-bajos de estado variable (TPT): estable aunque el corte se mueva
                    const double closed = 9000.0 * std::pow (180.0 / 9000.0, (double) amt), open = juce::jmin (14000.0, sr * 0.4);
                    const double k = 1.0 / (0.6 + 7.0 * tone * tone);
                    double z1 = 0, z2 = 0, g = 0, a1 = 0, a2 = 0, a3 = 0;
                    for (int i = 0; i < n; ++i)
                    {
                        if ((i & 15) == 0)
                        {
                            const double fc = open * std::pow (closed / open, (double) (lfo (i) * env (i)));
                            g = std::tan (juce::MathConstants<double>::pi * fc / sr); a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
                        }
                        const double v3 = s[(size_t) i] - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
                        z1 = 2.0 * v1 - z1; z2 = 2.0 * v2 - z2;
                        y[(size_t) i] = (float) v2;
                    }
                }
                else
                {
                    // tanh con antialias por antiderivada: aspera pero sin silbidos digitales
                    auto F0 = [] (double v) { const double a = std::abs (v); return a + std::log1p (std::exp (-2.0 * a)); };
                    const double drive = (1.0 + 45.0 * amt * amt) / juce::jmax (0.02f, wordRms * 4.0f);
                    juce::IIRFilter hp; hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 110.0, 0.7));
                    // dos polos, como el altavoz de un ampli: quita el filo de los flancos sin perder cuerpo
                    OnePole lp, lp2; for (auto* f : { &lp, &lp2 }) f->setLowpass (juce::jmin (sr * 0.45, 2900.0 * std::pow (6.0, (double) tone)), sr);
                    double x0 = 0;
                    for (int i = 0; i < n; ++i)
                    {
                        const double x1 = hp.processSingleSampleRaw (s[(size_t) i]) * drive * (0.12 + 0.88 * lfo (i) * env (i)), dx = x1 - x0;
                        const double q = std::abs (dx) > 1e-4 ? (F0 (x1) - F0 (x0)) / dx : std::tanh (0.5 * (x0 + x1));
                        x0 = x1;
                        y[(size_t) i] = lp2.lp (lp.lp ((float) (q - 0.12 * q * q)));       // un poco de asimetria = armonicos pares
                    }
                }
                const float g = rmsActive (s.data(), n) / juce::jmax (1e-6f, rmsActive (y.data(), n));
                for (auto& v : y) v *= juce::jlimit (0.05f, 8.0f, g);
            }
            mixInto (y, mix);
        }

    //==== 2) SENDS: se alimentan de la voz ya procesada y se suman encima ====
    const int pre = (int) std::ceil (4.0 * beat) + fade4;
    const int maxTail = (int) (12.0 * sr);
    Buf acc (2, pre + n + maxTail); acc.clear();
    int usedEnd = pre + n;
    auto addAt = [&] (const Buf& b, int at)
    {
        const int dst = pre + at;
        const int a = juce::jmax (0, -dst), len = juce::jmin (b.getNumSamples(), acc.getNumSamples() - dst) - a;
        if (len <= 0) return;
        for (int c = 0; c < 2; ++c) acc.addFrom (c, dst + a, b, juce::jmin (c, b.getNumChannels() - 1), a, len);
        usedEnd = juce::jmax (usedEnd, dst + a + len);
    };
    Buf src (1, n); src.copyFrom (0, 0, s.data(), n);
    auto crop = [] (const Buf& b, int from, int len) { Buf t (2, len); for (int c = 0; c < 2; ++c) t.copyFrom (c, 0, b, juce::jmin (c, b.getNumChannels() - 1), from, len); return t; };

    for (auto& l : layers)
    {
        const auto id = idOf (l);
        if (id.isEmpty() || id == "stutter" || id == "glitch" || id == "tape" || id == "pitch" || id == "phone" || id == "eq" || id == "filter" || id == "distort") continue;
        const float k0 = K (l, 0), k1 = K (l, 1), mix = K (l, 2);
        if (mix < 0.001f) continue;

        if (id == "throw")
        {
            static const double beatsFor[] = { 0.5, 1.0, 2.0 };
            const int d = juce::jmax (16, (int) std::llround (beatsFor[Size (l)] * beat));
            const float fb = 0.15f + 0.65f * k0;
            const int len = juce::jmin (maxTail, n + d * 14);
            Buf e (2, len); e.clear();
            std::vector<float> lineL ((size_t) d, 0.0f), lineR ((size_t) d, 0.0f);
            OnePole lpL, lpR; const double tone = 1500.0 * std::pow (7.0, (double) k1);
            lpL.setLowpass (tone, sr); lpR.setLowpass (tone, sr);
            juce::IIRFilter hpIn; hpIn.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 220.0, 0.7));
            int w = 0;
            for (int i = 0; i < len; ++i)
            {
                const float in = i < n ? hpIn.processSingleSampleRaw (s[(size_t) i]) : 0.0f;
                const float oL = lineL[(size_t) w], oR = lineR[(size_t) w];
                lineL[(size_t) w] = lpL.lp (in + std::tanh (oR * fb * 1.05f) / 1.05f);     // ping-pong
                lineR[(size_t) w] = lpR.lp (std::tanh (oL * fb * 1.05f) / 1.05f);
                if (++w >= d) w = 0;
                e.setSample (0, i, oL * 0.85f + oR * 0.15f);
                e.setSample (1, i, oR * 0.85f + oL * 0.15f);
            }
            auto t = crop (e, 0, trimTail (e, n + d));
            normaliseTo (t, wordRms * 1.15f * mix);
            fadeEdges (t, 0, t.getNumSamples(), fade4);
            addAt (t, 0);
        }
        else if (id == "delay")
        {
            static const double beatsFor[] = { 0.5, 1.0, 2.0 };
            const int d = juce::jmax (16, (int) std::llround (beatsFor[Size (l)] * beat));
            const float fb = 0.1f + 0.75f * k0;
            const int len = juce::jmin (maxTail, n + d * 16);
            Buf e (2, len); e.clear();
            std::vector<float> lineL ((size_t) d, 0.0f), lineR ((size_t) d, 0.0f);
            const int dR = juce::jmax (1, d - (int) (0.011 * sr));          // un poco de ancho estereo
            OnePole lpL, lpR; const double tone = 1800.0 * std::pow (6.0, (double) k1);
            lpL.setLowpass (tone, sr); lpR.setLowpass (tone, sr);
            juce::IIRFilter hpIn; hpIn.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 160.0, 0.7));
            int wl = 0, wr = 0;
            for (int i = 0; i < len; ++i)
            {
                const float in = i < n ? hpIn.processSingleSampleRaw (s[(size_t) i]) : 0.0f;
                const float oL = lineL[(size_t) wl], oR = lineR[(size_t) (wr % dR)];
                lineL[(size_t) wl] = lpL.lp (in + std::tanh (oL * fb * 1.05f) / 1.05f);
                lineR[(size_t) (wr % dR)] = lpR.lp (in + std::tanh (oR * fb * 1.05f) / 1.05f);
                if (++wl >= d) wl = 0;
                if (++wr >= dR) wr = 0;
                e.setSample (0, i, oL); e.setSample (1, i, oR);
            }
            auto t = crop (e, 0, trimTail (e, n + d));
            normaliseTo (t, wordRms * 1.0f * mix);
            fadeEdges (t, 0, t.getNumSamples(), fade4);
            addAt (t, 0);
        }
        else if (id == "reverb")
        {
            static const float scale[] = { 0.45f, 0.75f, 1.0f };
            const float size = juce::jlimit (0.05f, 1.0f, k0 * scale[Size (l)] + 0.05f);
            auto r = reverbWet (src, (int) ((0.6 + 6.0 * size * size) * sr), sr, size, 1.0f - k1, Size (l) == 2 ? 35.0f : 15.0f);
            auto t = crop (r, 0, trimTail (r, n));
            normaliseTo (t, wordRms * 0.95f * mix);
            addAt (t, 0);
        }
        else if (id == "reverse" || (id == "revverb" && layerValue (l, "size", 1.0f) > 2.5f))
        {
            // reverb de la palabra al reves, invertida: crece ANTES de la palabra y entra justo en ella
            static const double beatsFor[] = { 0.5, 1.0, 2.0 };
            int T = (int) std::llround (beatsFor[id == "reverse" ? Size (l) : juce::jlimit (0, 2, juce::roundToInt (layerValue (l, "size", 5.0f)) - 3)] * beat);
            if (id == "revverb") { const float room = layerValue (l, "room", 1.0e6f); if (room < swellMin) continue; T = juce::jmin (T, (int) (room * sr)); }      // cerca del inicio de la cancion la subida se acorta para entrar entera
            Buf rv (1, n); for (int i = 0; i < n; ++i) rv.setSample (0, i, s[(size_t) (n - 1 - i)]);
            auto r = reverbWet (rv, T + (int) (0.2 * sr), sr, juce::jlimit (0.3f, 0.97f, 0.35f + 0.62f * k0), 1.0f - k1, 0.0f);
            const int total = r.getNumSamples();
            Buf b (2, total); for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) b.setSample (c, i, r.getSample (c, total - 1 - i));
            const int wordAt = total - n, keepIn = (int) (0.04 * sr), fadeOut = (int) (0.05 * sr);
            const int startAt = juce::jmax (0, wordAt - T);
            const int len = juce::jmin (total - startAt, wordAt - startAt + keepIn + fadeOut);
            auto t = crop (b, startAt, len);
            const int swell = wordAt - startAt;
            for (int c = 0; c < 2; ++c)
            {
                auto* d = t.getWritePointer (c);
                for (int i = 0; i < swell; ++i) { const float q = (float) i / (float) swell; d[i] *= q * q * (0.35f + 0.65f * q); }
                for (int i = 0; i < fadeOut; ++i) d[len - fadeOut + i] *= 1.0f - (float) i / (float) fadeOut;
            }
            normaliseTo (t, wordRms * 0.95f * mix);
            addAt (t, -swell);
        }
        else if (id == "revverb")
        {
            static const double beatsFor[] = { 0.5, 1.0, 2.0 };
            const int T = (int) std::llround (beatsFor[Size (l)] * beat);
            auto r = reverbWet (src, T + (int) (2.5 * sr), sr, juce::jlimit (0.3f, 0.97f, 0.4f + 0.57f * k0), 1.0f - k1, 0.0f);
            const int from = juce::jmin (r.getNumSamples() - 1, n);
            const int len = juce::jmin (T, r.getNumSamples() - from);
            Buf t (2, len);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < len; ++i)
                {
                    const float q = (float) i / (float) len;
                    float g = q * (0.4f + 0.6f * q);
                    if (i >= len - fade4) g *= (float) (len - 1 - i) / (float) fade4;
                    t.setSample (c, i, r.getSample (c, from + len - 1 - i) * g);
                }
            normaliseTo (t, wordRms * 0.85f * mix);
            addAt (t, n);
        }
        else if (id == "chorus")
        {
            Buf c (2, n + (int) (0.05 * sr)); c.clear();
            const double base[4] = { 0.013, 0.019, 0.016, 0.023 }, rate[4] = { 0.43, 0.61, 0.52, 0.71 };
            const double dep = (0.0015 + 0.0055 * k0) * sr, rateMul = 0.4 + 2.2 * k1;
            for (int v = 0; v < 4; ++v)
            {
                double ph = v * 1.7;
                auto* d = c.getWritePointer (v & 1);
                for (int i = 0; i < c.getNumSamples(); ++i)
                {
                    ph += juce::MathConstants<double>::twoPi * rate[v] * rateMul / sr;
                    const double rp = i - (base[v] * sr + dep * (0.5 + 0.5 * std::sin (ph)));
                    const int a = (int) std::floor (rp); const float f = (float) (rp - a);
                    const float y0 = a >= 0 && a < n ? s[(size_t) a] : 0.0f, y1 = a + 1 >= 0 && a + 1 < n ? s[(size_t) a + 1] : 0.0f;
                    d[i] += (y0 + f * (y1 - y0)) * 0.5f;
                }
            }
            normaliseTo (c, wordRms * 1.0f * mix);
            addAt (c, 0);
        }
        else if (id == "harmony" || id == "demon" || id == "doubler")
        {
            Buf st (2, n + (int) (0.04 * sr)); st.clear();
            float level = 1.0f;
            if (id == "harmony")
            {
                auto h = pitchShift (s.data(), n, sr, (float) harmonyInterval (k0));
                const int d = (int) (0.009 * sr);
                const float wide = k1;
                st.addFrom (0, 0, h, 0, 0, n, 0.6f + 0.3f * wide); st.addFrom (1, d, h, 0, 0, n, 0.6f + 0.3f * wide);
                st.addFrom (0, d, h, 0, 0, n, 0.6f - 0.4f * wide); st.addFrom (1, 0, h, 0, 0, n, 0.6f - 0.4f * wide);
            }
            else if (id == "demon")
            {
                const float semis = -5.0f - (float) juce::roundToInt (k0 * 7.0f);
                auto h = pitchShift (s.data(), n, sr, semis, -3.0f - 3.0f * k1);
                juce::IIRFilter lp; lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 3200.0, 0.7));
                const float drive = 1.0f + 5.0f * k1;
                for (int i = 0; i < n; ++i)
                {
                    const float v = std::tanh (lp.processSingleSampleRaw (h.getSample (0, i)) * drive) / std::sqrt (drive);
                    st.setSample (0, i, v); st.setSample (1, i, v);
                }
                level = 1.05f;
            }
            else
            {
                const float cents = (4.0f + 21.0f * k1) / 100.0f;
                auto up = pitchShift (s.data(), n, sr, cents), dn = pitchShift (s.data(), n, sr, -cents);
                const int dL = (int) (0.017 * sr), dR = (int) (0.026 * sr);
                const float side = 0.5f + 0.5f * k0, cross = 0.5f - 0.5f * k0;
                st.addFrom (0, dL, up, 0, 0, n, side); st.addFrom (1, dR, dn, 0, 0, n, side);
                st.addFrom (1, dL, up, 0, 0, n, cross); st.addFrom (0, dR, dn, 0, 0, n, cross);
            }
            normaliseTo (st, wordRms * level * mix);
            fadeEdges (st, 0, st.getNumSamples(), fade4);
            addAt (st, 0);
        }
    }

    //==== 3) presets de la libreria como capa: la cola clasica despues de la parte ====
    for (auto& l : layers)
    {
        if (l.presetKey.startsWith ("fx:")) continue;
        auto get = [&l] (const char* id) -> float
        {
            auto it = l.values.find (id);
            if (it != l.values.end()) return it->second;
            auto* sp = findSpec (id);
            return sp != nullptr ? sp->def : 0.0f;
        };
        const auto st = TailEngine::makeSettings (get, bpm, sr);
        TailEngine e; e.prepare (sr, 512);
        Buf ring (2, n + 16); ring.clear();
        for (int c = 0; c < 2; ++c) ring.copyFrom (c, 0, s.data(), n);
        e.trigger (ring, ring.getNumSamples(), 0, n, st);
        Buf t (2, maxTail); t.clear();
        Buf io (2, 512); int used = 0;
        for (int p = 0; p < maxTail && e.isActive(); p += 512)
        {
            io.clear(); const int m = juce::jmin (512, maxTail - p);
            e.process (io, m, st);
            for (int c = 0; c < 2; ++c) t.copyFrom (c, p, io, c, 0, m);
            used = p + m;
        }
        if (used <= 0) continue;
        auto u = crop (t, 0, used);
        normaliseTo (u, wordRms * 0.63f * juce::jlimit (0.0f, 1.0f, get ("mix")));
        fadeEdges (u, 0, used, fade4);
        addAt (u, n);
    }

    //==== 4) la parte procesada reemplaza al seco (crossfade de 4 ms en los bordes) ====
    if (insert)
    {
        for (int i = 0; i < n; ++i)
        {
            float w = 1.0f;
            if (i < fade4) w = (float) i / (float) fade4;
            if (i >= n - fade4) w = juce::jmin (w, (float) (n - 1 - i) / (float) fade4);
            out.dryGain[(size_t) i] = 1.0f - w;
            const float pq = panPos[(size_t) i];
            const float gl = pq > 0 ? 1.0f - pq : 1.0f, gr = pq < 0 ? 1.0f + pq : 1.0f;
            acc.addSample (0, pre + i, s[(size_t) i] * w * gl);
            acc.addSample (1, pre + i, s[(size_t) i] * w * gr);
        }
    }

    int first = 0;
    while (first < pre && acc.getSample (0, first) == 0.0f && acc.getSample (1, first) == 0.0f) ++first;
    const int len = juce::jmax (0, usedEnd - first);
    out.wet.setSize (2, len);
    for (int c = 0; c < 2; ++c)
    {
        out.wet.copyFrom (c, 0, acc, c, first, len);
        auto* d = out.wet.getWritePointer (c);
        for (int i = 0; i < len; ++i) if (! std::isfinite (d[i])) d[i] = 0.0f;
    }
    out.wetOffset = first - pre;
}
}
