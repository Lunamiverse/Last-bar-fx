#include "FxEngines.h"
#include "LayerMeta.h"
#include "DSP.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <map>
#include <cstring>

using namespace lbfx;

namespace fx
{
//==============================================================================
// CONTROLES
//==============================================================================
namespace
{
    constexpr double pi = juce::MathConstants<double>::pi, twoPi = juce::MathConstants<double>::twoPi;
    const char* const divNames = "1/2|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32|1/64";
    double divBeats (int i) { static const double b[] = { 2, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 0.0625 }; return b[juce::jlimit (0, 8, i)]; }
    const char* const slowNames = "2 BAR|1 BAR|1/2|1/4|1/4T|1/8|1/8T|1/16|1/32";
    double slowBeats (int i) { static const double b[] = { 8, 4, 2, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 0.125 }; return b[juce::jlimit (0, 8, i)]; }
    const int repCount[] = { 2, 3, 4, 6, 8, 16, 1 << 20 };

    KnobSpec pct (const char* id, const char* label, float def) { KnobSpec k; k.id = id; k.label = label; k.def = def; return k; }
    KnobSpec num (const char* id, const char* label, float lo, float hi, float def, const char* unit, int dec = 0, bool expo = false)
    {
        KnobSpec k; k.id = id; k.label = label; k.lo = lo; k.hi = hi; k.unit = unit; k.decimals = dec; k.expo = expo;
        k.def = expo ? std::log (def / lo) / std::log (hi / lo) : (def - lo) / (hi - lo);
        return k;
    }
    KnobSpec pick (const char* id, const char* label, const char* choices, int def)
    {
        KnobSpec k; k.id = id; k.label = label; k.choices = juce::StringArray::fromTokens (choices, "|", ""); k.def = KnobSpec::forIndex (def, k.choices.size()); return k;
    }
    KnobSpec outKnob() { return num ("out", "OUTPUT", -18, 12, 0, "dB", 1); }

    juce::String idOf (const FxLayer& l) { return l.presetKey.startsWith ("fx:") ? l.presetKey.substring (3) : juce::String(); }
    bool isNew (const FxLayer& l) { return l.values.count ("v") > 0; }
    bool isOff (const FxLayer& l) { auto it = l.values.find ("off"); return it != l.values.end() && it->second > 0.5f; }
    int sizeOf (const FxLayer& l) { auto it = l.values.find ("size"); return it != l.values.end() ? juce::jlimit (0, 7, juce::roundToInt (it->second)) : 0; }
    bool classic (const juce::String& id)
    {
        static const juce::StringArray n { "seq", "stutter", "rhythm", "pitch", "funky", "riser", "freeze", "angel", "slice", "abyss", "twin", "trail", "tremolo", "revtrem", "stretch",
                                          "deepvox", "chop", "highvox", "hall", "gate", "pan", "warp", "aura", "shift", "bend", "lift", "halo", "space" };
        return ! n.contains (id);
    }
}

float KnobSpec::value (float v) const
{
    v = juce::jlimit (0.0f, 1.0f, v);
    return expo ? lo * std::pow (hi / lo, v) : lo + (hi - lo) * v;
}
int KnobSpec::index (float v) const { return juce::jlimit (0, juce::jmax (0, choices.size() - 1), (int) std::floor (v * (float) choices.size())); }
juce::String KnobSpec::text (float v) const
{
    if (! choices.isEmpty()) return choices[index (v)];
    const float x = value (v); const juce::String u (unit);
    const auto t = decimals > 0 ? juce::String (x, decimals) : juce::String (juce::roundToInt (x));
    return ((u == "dB" || u == "st") && x > 0.049f ? "+" : "") + t + (u == "%" ? "" : " ") + u;
}

Spec spec (const FxLayer& l)
{
    const auto id = idOf (l); const int md = sizeOf (l);
    Spec s;
    auto& k = s.knobs;
    if (auto* c = findCard (id)) for (auto* m : c->mode) if (*m != 0) s.modes.add (m);
    if (id == "revverb") { s.modes = { "AFTER SHORT", "AFTER MEDIUM", "AFTER LONG", "BEFORE SHORT", "BEFORE MEDIUM", "BEFORE LONG" }; s.placed = true; }

    if (id == "stutter")
    {
        const auto rate = md == 1 ? num ("rate", "RATE", 500, 15, 110, "ms", 0, true) : pick ("rate", "RATE", divNames, 5);
        const auto rep = pick ("rep", "REPEAT", "x2|x3|x4|x6|x8|x16|HOLD", 2), gate = pct ("gate", "GATE", 0.5f), inten = pct ("amt", "INTENSITY", 1.0f);
        if (md == 2) k = { rate, gate, inten, rep, pct ("vary", "VARIATION", 0), outKnob(), pct ("pan", "PING-PONG", 0) };
        else         k = { rate, rep, inten, pct ("vary", "VARIATION", 0), pct ("pan", "PING-PONG", 0), outKnob() };
        s.gridCols = 16; s.gridRows = 1;
    }
    else if (id == "rhythm")
        k = { pick ("pattern", "PATTERN", "DEMBOW|TRESILLO|TRAP|GALLOP|HALF|OFFBEAT|SCRATCH|RUNAWAY", 0), pct ("swing", "SWING", 0), pct ("amt", "INTENSITY", 1.0f), pct ("gate", "LENGTH", 0.9f), pct ("pan", "PING-PONG", 0.25f), outKnob() };
    else if (id == "pitch")
    {
        k = { num ("semi", "PITCH", -24, 24, 7, "st"), num ("form", "FORMANT", -12, 12, 0, "st"), pct ("mix", "MIX", 1.0f), pick ("rate", "STEP RATE", divNames, 5), pct ("glide", "GLIDE", 0.5f), outKnob() };
        if (md == 2) { s.gridCols = 16; s.gridRows = 1; }
    }
    else if (id == "funky")
    {
        k = { num ("freq", "FREQ", 90, 3200, 260, "Hz", 0, true), pct ("reso", "RESO", 0.6f), pct ("move", "MOVEMENT", 0.7f), pick ("rate", "RATE", slowNames, 5), pct ("drive", "DRIVE", 0.25f), outKnob() };
        if (md == 0) { s.gridCols = 16; s.gridRows = 1; }
    }
    else if (id == "riser")
        k = { num ("semi", "PITCH RISE", 0, 24, 12, "st"), pct ("sweep", "SWEEP", 0.6f), pct ("amt", "INTENSITY", 0.9f), pct ("noise", "NOISE", 0.5f), pct ("space", "SPACE", 0.5f), outKnob() };
    else if (id == "freeze")
        k = { pct ("point", "MOMENT", 0.15f), pct ("tex", "TEXTURE", 0.35f), num ("rel", "RELEASE", 0.1f, 8, 1.6f, "s", 1, true), pct ("tone", "BRIGHT", 0.7f), pct ("mix", "MIX", 1.0f), outKnob() };
    else if (id == "angel")
        k = { pct ("shim", "SHIMMER", 0.6f), pct ("air", "AIR", 0.6f), pct ("amt", "INTENSITY", 0.75f), pct ("space", "SPACE", 0.75f), pct ("dry", "DRY", 0.85f), outKnob() };
    else if (id == "slice")
    {
        k = { pick ("rate", "RATE", divNames, 5), pct ("gate", "LENGTH", 0.55f), pct ("amt", "INTENSITY", 1.0f), pct ("width", "WIDTH", 0), pct ("mix", "MIX", 1.0f), outKnob() };
        s.gridCols = 16; s.gridRows = 1;
    }
    else if (id == "abyss")
        k = { pct ("depth", "DEPTH", 0.65f), pct ("space", "SPACE", 0.75f), pct ("amt", "INTENSITY", 0.8f), pct ("dark", "DARKNESS", 0.6f), pct ("dry", "DRY", 0.85f), outKnob() };
    else if (id == "twin")
        k = { pct ("width", "WIDTH", 0.85f), num ("cents", "DETUNE", 2, 40, 13, "ct"), num ("time", "TIMING", 4, 45, 18, "ms"), pct ("amt", "LEVEL", 0.7f), num ("form", "FORMANT", -6, 6, 0, "st", 1), outKnob() };
    else if (id == "trail")
        k = { pick ("rate", "TIME", slowNames, 5), pct ("fb", "LENGTH", 0.6f), pct ("tone", "COLOR", 0.55f), pct ("space", "SPACE", 0.45f), pct ("amt", "LEVEL", 0.7f), outKnob() };
    else if (id == "tremolo" || id == "revtrem")
    {
        s.modes.add ("CUSTOM");
        const auto rate = pick ("rate", id == "tremolo" ? "RATE" : "TREM RATE", slowNames, 5);
        const auto depth = pct ("depth", id == "tremolo" ? "DEPTH" : "TREM DEPTH", id == "tremolo" ? 0.8f : 0.85f);
        const auto phase = num ("phase", "PHASE", 0, 360, 0, "deg");
        if (id == "tremolo")
        {
            k = { rate, depth, phase, pick ("stereo", "STEREO", "MONO|WIDE|PING-PONG", 0), pct ("mix", "MIX", 1.0f), outKnob(), pick ("sync", "SYNC", "BPM|FREE", 0), num ("hz", "FREE RATE", 0.1f, 20, 5, "Hz", 2, true) };
        }
        else
            k = { pct ("rev", "REVERB", 0.8f), num ("decay", "DECAY", 0.4f, 7.8f, 3.2f, "s", 1), num ("pre", "PRE-DELAY", 0, 200, 25, "ms"), rate, depth, phase, pct ("dry", "DRY", 1.0f), pct ("mix", "WET", 0.8f), outKnob() };
        if (md == 3) { s.gridCols = 16; s.gridRows = 1; s.gridLevels = true; }
    }
    else if (id == "stretch")
    {
        const auto dur = num ("dur", "DURATION", 25, 400, 150, "%", 0, true), spd = num ("speed", "SPEED", 25, 400, 75, "%", 0, true), semi = num ("semi", "PITCH", -24, 24, 0, "st");
        if (md == 0) k = { dur, semi, pct ("mix", "MIX", 1.0f), outKnob() };
        else         k = { spd, dur, semi, pct ("mix", "MIX", 1.0f), outKnob() };
        s.modes = { "STRETCH", "SPEED", "TAPE" };
    }
    else if (id == "seq")
    {
        k = { pick ("pattern", "PATTERN", "STARTER|TRAP|DEMBOW|GLITCH|SPACE|DROP|CHOPS|CHAOS", 0), pct ("amt", "INTENSITY", 1.0f), pct ("space", "SPACE", 0.5f), pct ("tone", "TONE", 0.6f), pct ("fb", "ECHO", 0.5f), outKnob() };
        s.gridCols = 32; s.gridRows = 9;
        s.rowNames = { "LOOP", "REVERSE", "TAPE", "PITCH", "FILTER", "CRUSH", "CUT", "ECHO", "REVERB" };
    }
    else if (id == "deepvox")
        k = { pct ("sub", "SUB", 0.5f), pct ("warm", "WARMTH", 0.55f), pct ("amt", "INTENSITY", 0.9f), num ("form", "BODY", -8, 0, -2.5f, "st", 1), pct ("comp", "DENSITY", 0.5f), outKnob() };
    else if (id == "highvox")
        k = { pct ("air", "AIR", 0.6f), pct ("pres", "PRESENCE", 0.5f), pct ("amt", "INTENSITY", 0.9f), num ("form", "BODY", 0, 8, 1.5f, "st", 1), pct ("comp", "DENSITY", 0.45f), outKnob() };
    else if (id == "chop")
        k = { pick ("pattern", "MELODY", "CLIMB|ANSWER|HOOK|FALL|OCTAVES|MINOR|DRIFT|ROOT", 2), pct ("gate", "LENGTH", 0.7f), pct ("amt", "INTENSITY", 1.0f), pick ("rate", "RATE", "1/4|1/8|1/8T|1/16", 1), num ("semi", "TUNE", -12, 12, 0, "st"), outKnob() };
    else if (id == "hall")
        k = { num ("decay", "DECAY", 1.5f, 7.8f, 6.0f, "s", 1), pct ("tone", "TONE", 0.6f), pct ("amt", "LEVEL", 0.7f), num ("pre", "PRE-DELAY", 0, 200, 45, "ms"), pct ("duck", "DUCK", 0.35f), outKnob() };
    else if (id == "gate")
    {
        if (md == 1) k = { num ("thr", "THRESHOLD", -40, 0, -18, "dB"), num ("rel", "RELEASE", 10, 400, 70, "ms", 0, true), pct ("amt", "DEPTH", 1.0f), num ("att", "ATTACK", 0.5f, 40, 2, "ms", 1, true), outKnob() };
        else         k = { pick ("rate", md == 2 ? "PUMP RATE" : "STEP RATE", divNames, md == 2 ? 1 : 5), num ("rel", "RELEASE", 10, 400, 60, "ms", 0, true), pct ("amt", "DEPTH", 1.0f), num ("att", "ATTACK", 0.5f, 40, 2, "ms", 1, true), outKnob() };
        if (md == 0) { s.gridCols = 16; s.gridRows = 1; s.gridLevels = true; }
    }
    else if (id == "pan")
        k = { pick ("rate", "RATE", slowNames, 2), pct ("width", "WIDTH", 0.9f), num ("phase", "PHASE", 0, 360, 0, "deg"), pct ("mix", "MIX", 1.0f), outKnob() };
    else if (id == "warp")
        k = { pick ("rate", "RATE", slowNames, 3), pct ("depth", "AMOUNT", 0.6f), num ("semi", "PITCH", -12, 12, 0, "st"), pct ("mix", "MIX", 1.0f), outKnob() };
    else if (id == "aura")
        k = { pct ("blur", "BLUR", 0.6f), pct ("tone", "TONE", 0.5f), pct ("amt", "INTENSITY", 0.8f), pct ("space", "SPACE", 0.5f), pct ("dry", "DRY", 0.7f), outKnob() };
    else if (id == "shift")
    {
        if (md == 0)      k = { pick ("range", "RANGE", "1 OCT|2 OCT", 0), pick ("rate", "STEP RATE", divNames, 3), pct ("mix", "MIX", 1.0f), pct ("glide", "GLIDE", 0.15f), num ("form", "FORMANT", -12, 12, 0, "st"), outKnob() };
        else if (md == 1) k = { pick ("chord", "CHORD", "MINOR|MAJOR|SUS|MIN 7|POWER", 0), pct ("width", "WIDTH", 0.8f), pct ("amt", "LEVEL", 0.75f), num ("form", "FORMANT", -12, 12, 0, "st"), outKnob() };
        else              k = { num ("hz", "SHIFT", -900, 900, 140, "Hz"), pick ("rate", "MOVE RATE", slowNames, 1), pct ("depth", "MOVEMENT", 0.3f), pct ("mix", "MIX", 0.85f), outKnob() };
        if (md == 0) { s.gridCols = 16; s.gridRows = 1; s.gridLevels = true; }
    }
    else if (id == "bend")
        k = { num ("semi", "RANGE", -24, 24, md == 2 ? 2.0f : -7.0f, "st"), pct ("time", "TIME", 0.35f), pct ("shape", "SHAPE", 0.5f), pick ("rate", "WAVE RATE", slowNames, 5), num ("form", "FORMANT", -12, 12, 0, "st"), outKnob() };
    else if (id == "lift")
        k = { num ("semi", "HEIGHT", 2, 24, 12, "st"), pct ("bright", "BRIGHT", 0.55f), pct ("amt", "INTENSITY", 1.0f), pct ("width", "WIDTH", 0.6f), pct ("space", "SPACE", 0.3f), outKnob() };
    else if (id == "halo")
        k = { pct ("glow", "GLOW", 0.7f), num ("decay", "DECAY", 1.0f, 7.8f, 5.0f, "s", 1), pct ("amt", "LEVEL", 0.7f), pct ("tone", "TONE", 0.65f), pct ("dry", "DRY", 1.0f), outKnob() };
    else if (id == "space")
        k = { pct ("size", "SIZE", 0.6f), pick ("rate", "MOVE RATE", slowNames, 1), pct ("amt", "INTENSITY", 0.9f), pct ("tone", "TONE", 0.6f), outKnob() };
    else if (id == "demon" && md > 0)
        k = { num ("semi", "DEPTH", -12, 0, -6, "st"), pct ("rage", "RAGE", 0.55f), pct ("mix", "MIX", 0.9f), pct ("growl", "GROWL", 0.45f), pct ("space", "SPACE", 0.25f), outKnob() };
    else if (auto* c = findCard (id))
    {
        const char* ids[] = { "a", "b", "c" };
        for (int i = 0; i < 3; ++i) { auto q = pct (ids[i], c->knob[i], c->def[i]); k.push_back (q); }
        k.push_back (outKnob());
    }
    else k = { pct ("amount", "INTENSITY", 0.7f), pct ("mix", "MIX", 1.0f), outKnob() };            // preset de la libreria
    return s;
}

//==============================================================================
// PATRONES
//==============================================================================
namespace
{
    enum SeqRow { rLoop, rRev, rTape, rPitch, rFilt, rCrush, rCut, rEcho, rVerb, numRows };
    // 16 columnas por compas; '|' separa nada, solo ayuda a leer
    const char* const seqPatterns[8][numRows] = {
        { "............xxxx............xxxx", "................................", "................................", "................................", "....xxxx............xxxx........", "................................", "..x...x.........x.x...x.........", "...............................x", "...............................x" },
        { "......xx....x.xx......xx..xxxxxx", "..............................xx", "................................", "........xxxx............xxxx....", "................................", "....x...................x.......", "x.x...........x.x.x.............", "...........x....................", "............x..................." },
        { "...x..x....x..x....x..x....x..x.", "................................", "............................xxxx", "................................", "........................xxxx....", "................................", "x..xx..xx..xx..xx..xx..xx..x....", "......x.......x.......x.........", "................................" },
        { "..xx......x.x.....xx....xx..xxxx", "....x..x............x..x........", "................................", "......xx..............xx........", "................................", "x.......xx......x.......xx......", "............xx..........xx......", "................................", "..............................x." },
        { "................................", "............xxxx............xxxx", "................................", "................................", "................................", "................................", "................................", "....x.......x.......x.......x...", "x.......x.......x.......x......." },
        { "................xxxxxxxxxxxxxxxx", "................................", "............................xxxx", "................................", "xxxxxxxxxxxxxxxx................", "................................", "................x.x.x.x.x.x.....", "................................", "..........................xx...." },
        { "xxxx....xx......xxxx....xx..xx..", "....xx..........................", "................................", "..........xx..............xx....", "................................", "................................", "..x.x.x...x.x.x...x.x.x...x.x...", "...............x................", "................................" },
        { "xx..xxx...xx.xx.x.xx...xxx.xx.xx", "..x....x....x..x...x.......x....", ".......................xxx......", "x....x....x....x....x....x....x.", "...xx...........xxxx............", "....x...x....x.......x.....x....", ".x....x....x....x.x....x.....x..", ".......x.......x.........x......", "...............x...............x" } };
    std::vector<int> seqGrid (int p)
    {
        std::vector<int> g (32, 0);
        for (int r = 0; r < numRows; ++r) for (int c = 0; c < 32; ++c) if (seqPatterns[juce::jlimit (0, 7, p)][r][c] == 'x') g[(size_t) c] |= 1 << r;
        return g;
    }
}
int numPatterns (const juce::String& id) { return id == "seq" ? 8 : 0; }
void loadPattern (FxLayer& l, int p)
{
    const auto id = idOf (l);
    if (id == "seq") l.grid = seqGrid (p);
    else if (id == "gate") l.grid = { 100, 30, 0, 80, 0, 100, 0, 60, 100, 0, 70, 0, 100, 40, 90, 20 };
    else if (id == "shift") l.grid = { 0, 30, 50, 70, 50, 30, 80, 100, 0, 30, 50, 70, 100, 70, 50, 30 };
    else if (id == "tremolo" || id == "revtrem") l.grid = { 100, 70, 40, 15, 0, 0, 30, 60, 100, 70, 40, 15, 0, 0, 30, 60 };
}
void randomGrid (FxLayer& l, juce::Random& r)
{
    const auto s = spec (l); const auto id = idOf (l);
    if (s.gridCols == 0) return;
    l.grid.assign ((size_t) s.gridCols, 0);
    if (s.gridLevels) { for (auto& g : l.grid) g = r.nextInt (11) * 10; return; }
    if (s.gridRows > 1)
    {
        // un efecto principal por bloque de 2-4 pasos, y a veces un eco o reverb encima: denso pero no un muro
        for (int c = 0; c < s.gridCols;)
        {
            const int len = 1 << r.nextInt (3);
            if (r.nextFloat() < 0.62f) { const int row = r.nextInt (7); for (int i = c; i < juce::jmin (s.gridCols, c + len); ++i) l.grid[(size_t) i] |= 1 << row; }
            if (r.nextFloat() < 0.14f) l.grid[(size_t) c] |= 1 << (7 + r.nextInt (2));
            c += len;
        }
        return;
    }
    for (int c = 0; c < s.gridCols; ++c)
        l.grid[(size_t) c] = r.nextFloat() < 0.7f ? (id == "stutter" && r.nextFloat() < 0.35f ? 2 + r.nextInt (3) : 1) : 0;
}

void upgradeLayer (FxLayer& l)
{
    if (isNew (l)) return;
    const auto id = idOf (l);
    auto old = [&l] (const char* k, float d) { auto it = l.values.find (k); return it != l.values.end() ? it->second : d; };
    if (id == "stutter")
    {
        auto n = makeCard (id);
        static const int rate[] = { 7, 5, 3 };                                       // 1/32, 1/16, 1/8 de antes
        n.values["rate"] = KnobSpec::forIndex (rate[juce::jlimit (0, 2, sizeOf (l))], 9);
        n.values["rep"] = KnobSpec::forIndex (4, 7); n.values["pan"] = old ("a", 0.5f); n.values["amt"] = old ("c", 1.0f);
        n.curve = l.curve; if (l.values.count ("off")) n.values["off"] = l.values["off"];
        l = n;
    }
    else if (id == "pitch")
    {
        auto n = makeCard (id);
        n.values["semi"] = ((float) juce::roundToInt (old ("a", 0.5f) * 24.0f) - 12.0f + 24.0f) / 48.0f;
        n.values["form"] = ((old ("b", 0.5f) - 0.5f) * 12.0f + 12.0f) / 24.0f; n.values["mix"] = old ("c", 1.0f);
        n.curve = l.curve; if (l.values.count ("off")) n.values["off"] = l.values["off"];
        l = n;
    }
    else l.values["v"] = 2.0f;
}

bool needsChain (const std::vector<FxLayer>& layers)
{
    for (auto& l : layers) if (isNew (l) || isOff (l) || ! l.curve.empty() || l.values.count ("out") || l.values.count ("wet") || l.values.count ("lane")) return true;
    return false;
}

int swellFit (const FxLayer& l, double zoneStart, double sr, double bpm)
{
    const int md = sizeOf (l); if (idOf (l) != "revverb" || md < 3 || sr <= 0) return 0;
    const double room = zoneStart / sr, want = (md == 3 ? 0.5 : md == 4 ? 1.0 : 2.0) * 60.0 / (bpm > 20 ? bpm : 120.0);
    return room < swellMin ? 2 : room < want - 0.001 ? 1 : 0;
}

bool zoneOnly (const juce::String& id)
{
    static const juce::StringArray z { "seq", "stutter", "rhythm", "freeze", "stretch", "riser", "chop", "lift", "bend", "glitch", "tape", "reverse", "revverb" };
    return z.contains (id) || id.isEmpty();
}

//==============================================================================
// MOTORES
//==============================================================================
namespace
{
    using Vec = std::vector<float>;

    struct FxOut
    {
        Stereo fx;            // version procesada de la entrada (vacia = el efecto solo suma)
        Vec w;                // cuanto reemplaza a la entrada, muestra a muestra
        Stereo add; int addAt = 0;
    };

    struct Ctx
    {
        const FxLayer& l; const Spec& sp; juce::String id;
        double sr, bpm, beat, b0;         // b0 = negras desde el tiempo 1 hasta el inicio de la zona
        int z0, n, N;                     // la zona es [z0, z0+n) dentro de las N muestras que entran
        const Stereo& x; const Vec& amt;  // entrada y curva
        float rms; int maxTail, edge; double room;      // room = segundos de cancion antes de la zona

        const KnobSpec* find (const char* k) const { for (auto& q : sp.knobs) if (q.id == k) return &q; return nullptr; }
        float k (const char* key) const
        {
            auto it = l.values.find (key);
            if (it != l.values.end()) return juce::jlimit (0.0f, 1.0f, it->second);
            auto* q = find (key); return q != nullptr ? q->def : 0.5f;
        }
        float val (const char* key) const { auto* q = find (key); return q != nullptr ? q->value (k (key)) : 0.0f; }
        int idx (const char* key) const { auto* q = find (key); return q != nullptr ? q->index (k (key)) : 0; }
        int mode() const { return sizeOf (l); }
        double beats (int i) const { return b0 + (i - z0) / beat; }
        int grid (int c, int def) const { return l.grid.empty() ? def : l.grid[(size_t) (c % (int) l.grid.size())]; }
        int ms (double v) const { return juce::jmax (1, (int) (v * 0.001 * sr)); }
    };

    int wrap (double v, int m) { const int i = (int) std::floor (v + 1e-6); return ((i % m) + m) % m; }
    float rc (float t) { t = juce::jlimit (0.0f, 1.0f, t); return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t); }

    float activeRms (const Stereo& s, int a, int b)
    {
        const int w = 256; double peak = 0; std::vector<double> e;
        for (int i = a; i + w <= b; i += w) { double q = 0; for (int k = 0; k < w; ++k) { const float l = s.L[(size_t) (i + k)], r = s.R[(size_t) (i + k)]; q += 0.5 * (l * l + r * r); } e.push_back (q / w); peak = juce::jmax (peak, q / w); }
        double sum = 0; int c = 0; for (auto v : e) if (v > peak * 0.05) { sum += v; ++c; }
        return (float) std::sqrt (sum / juce::jmax (1, c));
    }
    float loudest (const Stereo& s)
    {
        std::vector<double> e; const int w = 512; double best = 0, run = 0;
        for (int i = 0; i + w <= s.size(); i += w) { double q = 0; for (int k = 0; k < w; ++k) { const float l = s.L[(size_t) (i + k)], r = s.R[(size_t) (i + k)]; q += 0.5 * (l * l + r * r); } e.push_back (q / w); }
        for (size_t i = 0; i < e.size(); ++i) { run += e[i]; if (i >= 8) run -= e[i - 8]; best = juce::jmax (best, run / 8); }
        return (float) std::sqrt (best);
    }
    void gain (Stereo& s, float g) { for (auto& v : s.L) v *= g; for (auto& v : s.R) v *= g; }
    void levelTo (Stereo& s, float rms) { const float r = loudest (s); if (r > 1e-6f) gain (s, juce::jlimit (0.0f, 12.0f, rms / r)); }
    // mismo volumen que la entrada (sin perseguir silencios)
    void matchLevel (Stereo& s, const Stereo& ref, int a, int b, float lo, float hi)
    {
        const float r0 = activeRms (ref, a, b), r1 = activeRms (s, a, juce::jmin (b, s.size()));
        if (r1 > 1e-6f) gain (s, juce::jlimit (lo, hi, r0 / r1));
    }
    void mixIn (Stereo& d, const Stereo& s, int at, float g)
    {
        if (at + s.size() > d.size()) d.resize (at + s.size());
        for (int i = juce::jmax (0, -at); i < s.size(); ++i) { d.L[(size_t) (at + i)] += s.L[(size_t) i] * g; d.R[(size_t) (at + i)] += s.R[(size_t) i] * g; }
    }
    // lo que entra a un envio: la entrada por la curva, con bordes suaves
    Stereo sendIn (const Ctx& c, float g = 1.0f)
    {
        Stereo s; s.resize (c.N); const int f = c.ms (4);
        for (int i = 0; i < c.N; ++i)
        {
            const float e = g * c.amt[(size_t) i] * rc ((float) juce::jmin (i, c.N - 1 - i) / (float) f);
            s.L[(size_t) i] = c.x.L[(size_t) i] * e; s.R[(size_t) i] = c.x.R[(size_t) i] * e;
        }
        return s;
    }

    // Filtro de estado variable (TPT): estable aunque el corte se mueva rapido
    struct Svf
    {
        double z1 = 0, z2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
        void set (double fc, double q, double sr) { const double g = std::tan (pi * juce::jlimit (15.0, sr * 0.46, fc) / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
        double lp = 0, bp = 0, hp = 0;
        void tick (double x) { const double v3 = x - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; lp = v2; bp = v1; hp = x - k * v1 - v2; }
    };
    void filterSt (Stereo& s, bool high, double fc, double q, double sr)
    {
        for (auto* ch : { &s.L, &s.R }) { Svf f; f.set (fc, q, sr); for (auto& v : *ch) { f.tick (v); v = (float) (high ? f.hp : f.lp); } }
    }

    // Reverb (el mismo FDN de todo el plugin), solo la parte mojada
    Stereo verb (const Stereo& in, int extra, double sr, float size, float damp, float preMs, double hpHz = 180.0)
    {
        Stereo a (in); a.resize (in.size() + extra);
        filterSt (a, true, hpHz, 0.7, sr);
        Stereo dry (a);
        auto rv = std::make_unique<FdnReverb>(); rv->prepare (sr);
        for (int i = 0; i < a.size(); i += 512) rv->process (a.L.data() + i, a.R.data() + i, juce::jmin (512, a.size() - i), size, damp, preMs, 1.0f, false);
        for (int i = 0; i < a.size(); ++i) { a.L[(size_t) i] -= 0.35f * dry.L[(size_t) i]; a.R[(size_t) i] -= 0.35f * dry.R[(size_t) i]; }
        return a;
    }
    float sizeForDecay (double rt) { return (float) std::sqrt (juce::jlimit (0.0, 1.0, (rt - 0.35) / 7.5)); }

    Stereo shifted (const Stereo& in, double sr, const std::function<double (int)>& semis, double form = 0)
    {
        return pitchtime::warp (in, in.size(), sr, [] (int t) { return (double) t; }, semis, form);
    }

    //==== modulacion en tiempo: la comparten TREMOLO, REVERB + TREMOLO y SLICE ====
    // forma 0 seno, 1 triangulo, 2 cuadrada, 3 CUSTOM (16 alturas dibujadas). Empieza arriba, en el tiempo.
    float lfoShape (const Ctx& c, int shape, double ph)
    {
        ph -= std::floor (ph);
        switch (shape)
        {
            case 0: return 0.5f + 0.5f * (float) std::cos (twoPi * ph);
            case 1: return (float) std::abs (1.0 - 2.0 * ph);
            case 2: return ph < 0.5 ? 1.0f : 0.0f;
            default: { const double p = ph * 16.0; const int i = (int) p; const float f = (float) (p - i); return 0.01f * ((float) c.grid (i, 100) * (1 - f) + (float) c.grid (i + 1, 100) * f); }
        }
    }
    struct Smooth { float z = 0, a = 0; bool first = true; void set (double ms, double sr) { a = (float) std::exp (-1.0 / (0.001 * ms * sr)); } float operator() (float v) { if (first) { z = v; first = false; } z = v + a * (z - v); return z; } };

    // ganancias izquierda/derecha del tremolo para `len` muestras (sigue vivo en la cola)
    void tremoloGains (const Ctx& c, int len, Vec& gl, Vec& gr)
    {
        const bool free = c.find ("sync") != nullptr && c.idx ("sync") == 1;
        const double cyc = slowBeats (c.idx ("rate")), hz = free ? c.val ("hz") : 0, ph0 = c.val ("phase") / 360.0;
        const int st = c.find ("stereo") != nullptr ? c.idx ("stereo") : 1;
        const double off = st == 0 ? 0.0 : st == 1 ? 0.25 : 0.5;
        Smooth sl, srr; sl.set (c.mode() == 2 ? 2.2 : 1.2, c.sr); srr.set (c.mode() == 2 ? 2.2 : 1.2, c.sr);
        gl.resize ((size_t) len); gr.resize ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            const double p = (free ? (i - c.z0) / c.sr * hz : c.beats (i) / cyc) + ph0;
            gl[(size_t) i] = sl (lfoShape (c, c.mode(), p)); gr[(size_t) i] = st == 0 ? gl[(size_t) i] : srr (lfoShape (c, c.mode(), p + off));
        }
    }

    //==== pedazos en tiempo: los comparten STUTTER, RHYTHM FX y el secuenciador ====
    struct Cells
    {
        const Stereo& x; Stereo wet; Vec cover; int a, b;          // zona util [a, b)
        Cells (const Stereo& in, int za, int zb) : x (in), cover ((size_t) in.size(), 0.0f), a (za), b (zb) { wet.resize (in.size()); }
        struct Opt { bool reverse = false; double rate = 1.0; float gate = 1.0f, gl = 1, gr = 1; };
        // suena el pedazo que empieza en `src` durante `len` muestras desde `at`; entra y sale cruzandose con el vecino
        void play (int at, int len, int src, int srcLen, int f, Opt o)
        {
            f = juce::jlimit (8, juce::jmax (8, len / 4), f);
            const int on = juce::jmax (f, (int) ((float) len * o.gate)); const bool gated = o.gate < 0.995f;
            for (int j = 0; j < len + f; ++j)
            {
                const int t = at + j; if (t < a || t >= b) continue;
                float w = j < f ? rc ((float) j / (float) f) : j >= len ? 1.0f - rc ((float) (j - len) / (float) f) : 1.0f;
                cover[(size_t) t] = juce::jmin (1.0f, cover[(size_t) t] + w);
                if (gated) w *= j < on - f ? 1.0f : j < on ? rc ((float) (on - j) / (float) f) : 0.0f;
                if (w <= 0) continue;
                const double p = src + (o.reverse ? (double) (srcLen - 1 - j) : j * o.rate);
                const int i = (int) std::floor (p); const float q = (float) (p - i);
                if (i < 0 || i + 1 >= x.size()) continue;
                wet.L[(size_t) t] += w * o.gl * (x.L[(size_t) i] + q * (x.L[(size_t) i + 1] - x.L[(size_t) i]));
                wet.R[(size_t) t] += w * o.gr * (x.R[(size_t) i] + q * (x.R[(size_t) i + 1] - x.R[(size_t) i]));
            }
        }
        float energy (int s, int e) const { double q = 0; int c = 0; for (int i = juce::jmax (0, s); i < juce::jmin (x.size(), e); i += 2) { q += x.L[(size_t) i] * x.L[(size_t) i] + x.R[(size_t) i] * x.R[(size_t) i]; c += 2; } return c > 0 ? (float) std::sqrt (q / c) : 0.0f; }
        static void pan (Opt& o, float p) { o.gl = p > 0 ? 1.0f - p : 1.0f; o.gr = p < 0 ? 1.0f + p : 1.0f; }      // -1 izquierda .. +1 derecha
        FxOut finish (const Vec& amt, float k)
        {
            FxOut out; out.w.resize (cover.size()); out.fx = std::move (wet);
            for (size_t i = 0; i < cover.size(); ++i)
            {
                const float c = cover[i]; out.w[i] = c * amt[i] * k;
                if (c > 1e-4f) { out.fx.L[i] /= juce::jmax (0.25f, c); out.fx.R[i] /= juce::jmax (0.25f, c); }
            }
            return out;
        }
    };

    //==========================================================================
    FxOut stutter (const Ctx& c)
    {
        const bool free = c.mode() == 1, gateMode = c.mode() == 2;
        const double D = free ? c.val ("rate") * 0.001 * c.sr : divBeats (c.idx ("rate")) * c.beat;
        const double Db = D / c.beat;
        const int reps = repCount[juce::jlimit (0, 6, c.idx ("rep"))], len = juce::jmax (64, (int) std::lround (D)), f = juce::jmin (len / 5, c.ms (3));
        const float vary = c.k ("vary"), pan = c.k ("pan"), gate = gateMode ? 0.08f + 0.92f * c.k ("gate") : 1.0f;
        Cells cells (c.x, c.z0, c.z0 + c.n);
        juce::Random rnd (1207);
        // las repeticiones caen en la rejilla del proyecto; en modo FREE cuentan desde el inicio de la zona
        const double first = free ? 0.0 : (std::ceil (c.b0 / Db - 1e-6) * Db - c.b0) * c.beat;
        int grab = -1, rep = 0, count = 0;
        for (int k = 0;; ++k)
        {
            const int at = c.z0 + (int) std::lround (first + k * D);
            if (at >= c.z0 + c.n - f) break;
            const float dice = rnd.nextFloat(); const int which = rnd.nextInt (3);
            const int type = c.grid (wrap (c.beats (at) * 4.0 + 0.01, 16), 1);
            if (type == 0) { grab = -1; continue; }                                            // paso apagado: pasa tu voz
            if (grab < 0 || rep >= reps)
            {
                if (cells.energy (at, at + len) < 0.06f * c.rms) { grab = -1; continue; }      // silencio: no hay nada que repetir, espera a la voz
                grab = at; rep = 0;
            }
            Cells::Opt o; o.gate = gate;
            Cells::pan (o, (count++ & 1 ? 1.0f : -1.0f) * pan);
            int kind = type;
            if (kind == 1 && rep > 0 && dice < vary) kind = 2 + which;
            if (kind == 2) { o.reverse = true; cells.play (at, len, grab, len, f, o); }
            else if (kind == 3) { cells.play (at, len / 2, grab, len, f, o); cells.play (at + len / 2, len - len / 2, grab, len, f, o); }     // doble velocidad
            else if (kind == 4) { o.rate = 2.0; cells.play (at, len / 2, grab, len, f, o); cells.play (at + len / 2, len - len / 2, grab, len, f, o); }   // octava arriba
            else cells.play (at, len, grab, len, f, o);
            ++rep;
        }
        return cells.finish (c.amt, c.k ("amt"));
    }

    //==========================================================================
    FxOut rhythm (const Ctx& c)
    {
        // CHOP: que pedazo del compas suena en cada 1/16 (-1 = silencio, +32 = al reves, +64 = octava arriba)
        static const int chop[8][16] = {
            { 0, 1, 2, 0, 0, 1, 0, 3, 8, 9, 10, 8, 8, 9, 8, 11 }, { 0, 1, 2, 0, 1, 2, 0, 1, 8, 9, 10, 8, 9, 10, 8, 9 },
            { 0, 0, 2, 3, 4, 4, 4, 4, 8, 8, 10, 11, 12, 64 + 12, 12, 64 + 12 }, { 0, -1, 0, 0, 4, -1, 4, 4, 8, -1, 8, 8, 12, -1, 12, 12 },
            { 0, 1, 2, 3, 0, 1, 2, 3, 8, 9, 10, 11, 8, 9, 10, 11 }, { -1, -1, 0, 1, -1, -1, 4, 5, -1, -1, 8, 9, -1, -1, 12, 13 },
            { 0, 32 + 0, 0, 32 + 0, 4, 5, 32 + 5, 32 + 4, 8, 32 + 8, 8, 32 + 8, 12, 13, 32 + 13, 32 + 12 }, { 0, 1, 2, 3, 0, 1, 0, 1, 0, 0, 0, 0, 64, 64, 64, 64 } };
        // GATE: acentos del patron sobre la voz continua (0..9)
        static const char* const acc[8] = { "9..9..9.9..9..9.", "9..9..9...9..9..", "9.9.9999.9.99999", "9.999.999.999.99", "9999....9999....", "..99..99..99..99", "99.9.99.99.9.99.", "9...9...9.9.9999" };
        // BOUNCE: cada cuantas negras rebota, y cuanto se acorta cada rebote
        static const double every[8] = { 2, 2, 1, 1, 4, 2, 1, 4 }, shrink[8] = { 0.78, 0.7, 0.72, 0.6, 0.84, 0.66, 0.8, 0.88 };
        const int p = c.idx ("pattern"), md = c.mode(); const double S = 0.25 * c.beat, swing = c.k ("swing") * S * 0.5;
        const float gate = 0.1f + 0.9f * c.k ("gate"), pan = c.k ("pan"); const int f = c.ms (3);
        Cells cells (c.x, c.z0, c.z0 + c.n);
        auto at = [&] (double step) { return c.z0 + (int) std::lround ((step * 0.25 - c.b0) * c.beat + (((int) step & 1) ? swing : 0.0)); };
        const int s0 = (int) std::floor (c.b0 * 4.0 + 1e-6), s1 = (int) std::ceil ((c.b0 + c.n / c.beat) * 4.0);
        if (md == 2)
        {
            const int E = (int) (every[p] * 4);
            for (int s = (int) std::ceil ((double) s0 / E - 1e-9) * E; s < s1; s += E)
            {
                const int a = at (s), end = at (s + E), grabLen = (int) (S * 2); if (cells.energy (a, a + grabLen) < 0.05f * c.rms) continue;
                double t = a, d = S * 2; int k = 0;
                while (t < end - 2 * f && d > S * 0.18)
                {
                    const int len = (int) juce::jmin (d, end - t); Cells::Opt o; o.gate = gate; Cells::pan (o, (k & 1 ? 1.0f : -1.0f) * pan * juce::jmin (1.0f, k * 0.4f));
                    const float g = (float) std::pow (0.92, k); o.gl *= g; o.gr *= g; o.rate = 1.0 + 0.03 * k;
                    cells.play ((int) t, len, a, len, f, o); t += d; d *= shrink[p]; ++k;
                }
            }
            return cells.finish (c.amt, c.k ("amt"));
        }
        for (int s = s0; s < s1; ++s)
        {
            const int a = at (s), len = at (s + 1) - a, i = ((s % 16) + 16) % 16, bar = s - i;
            Cells::Opt o; o.gate = gate; Cells::pan (o, (s & 1 ? 1.0f : -1.0f) * pan);
            if (md == 1) { const bool on = acc[p][i] != '.'; if (! on) o.gl = o.gr = 0; cells.play (a, len, a, len, f, o); continue; }
            const int op = chop[p][i];
            if (op < 0) { o.gl = o.gr = 0; cells.play (a, len, a, len, f, o); continue; }
            const int src = at (bar + (op & 15));
            if (src < c.z0 || src + len > c.z0 + c.n) { cells.play (a, len, a, len, f, o); continue; }     // ese pedazo queda fuera de la zona
            o.reverse = (op & 32) != 0;
            if (op & 64) { o.rate = 2; cells.play (a, len / 2, src, len, f, o); cells.play (a + len / 2, len - len / 2, src, len, f, o); }
            else cells.play (a, len, src, len, f, o);
        }
        return cells.finish (c.amt, c.k ("amt"));
    }

    //==========================================================================
    FxOut slice (const Ctx& c)
    {
        const double Db = divBeats (c.idx ("rate")), D = Db * c.beat; const float len = 0.06f + 0.94f * c.k ("gate"), width = c.k ("width"); const int md = c.mode();
        const double atk = c.ms (2.5), rel = juce::jmin (D * 0.25, (double) c.ms (9));
        FxOut o; o.fx = c.x; o.w.resize ((size_t) c.N);
        for (int i = 0; i < c.N; ++i)
        {
            const double q = c.beats (i) / Db; const int step = (int) std::floor (q + 1e-9), g16 = ((step % 16) + 16) % 16; const double ph = q - step, t = ph * D, on = len * D;
            const bool lit = c.grid (g16, 1) != 0;
            float e = ! lit ? 0.0f : md == 1 ? (ph < len ? (float) std::pow (std::sin (pi * ph / len), 1.4) : 0.0f)
                                             : juce::jmin (rc ((float) (t / atk)), t < on ? rc ((float) ((on - t) / rel)) : 0.0f);
            float l = e, r = e;
            if (md == 2) { const bool left = (step & 1) == 0; if (lit) { const float b = 1.0f - e; l = left ? 1.0f - b : 0.1f * b; r = left ? 0.1f * b : 1.0f - b; if (left) r = 0.12f * e; else l = 0.12f * e; } }
            if (width > 0 && md != 2) { const float p = ((step & 1) ? 1.0f : -1.0f) * width; l *= p > 0 ? 1 - p : 1; r *= p < 0 ? 1 + p : 1; }
            o.fx.L[(size_t) i] *= l; o.fx.R[(size_t) i] *= r;
            o.w[(size_t) i] = c.amt[(size_t) i] * c.k ("amt");
        }
        return o;
    }

    FxOut tremolo (const Ctx& c)
    {
        FxOut o; o.fx = c.x; o.w.resize ((size_t) c.N); Vec gl, gr; tremoloGains (c, c.N, gl, gr);
        const float depth = c.k ("depth");
        for (int i = 0; i < c.N; ++i) { o.fx.L[(size_t) i] *= gl[(size_t) i]; o.fx.R[(size_t) i] *= gr[(size_t) i]; o.w[(size_t) i] = depth * c.amt[(size_t) i]; }
        return o;
    }

    FxOut revTremolo (const Ctx& c)
    {
        const double decay = c.val ("decay"); FxOut o; const auto in = sendIn (c);
        o.add = verb (in, juce::jmin (c.maxTail, (int) ((decay * 1.1 + 0.3) * c.sr)), c.sr, sizeForDecay (decay), 0.3f, c.val ("pre"));
        levelTo (o.add, activeRms (in, 0, c.N) * 1.15f * c.k ("rev"));
        Vec gl, gr; tremoloGains (c, o.add.size(), gl, gr); const float d = c.k ("depth");
        for (int i = 0; i < o.add.size(); ++i) { o.add.L[(size_t) i] *= 1 - d * (1 - gl[(size_t) i]); o.add.R[(size_t) i] *= 1 - d * (1 - gr[(size_t) i]); }
        return o;
    }

    //==========================================================================
    FxOut pitch (const Ctx& c)
    {
        const double S = std::round (c.val ("semi")), form = std::abs (c.val ("form")) < 0.3f ? 0.0 : c.val ("form"); const int md = c.mode();
        const double Db = divBeats (c.idx ("rate")), glide = juce::jmax (0.02, (double) c.k ("glide")) * c.n;
        Vec sm ((size_t) c.N); Smooth s; s.set (md == 2 ? 6.0 : 3.0, c.sr);
        for (int i = 0; i < c.N; ++i)
        {
            double m = 1.0;
            if (md == 1) m = rc ((float) ((i - c.z0) / glide));
            if (md == 2) m = c.grid (wrap (c.beats (i) / Db, 16), 1) != 0 ? 1.0 : 0.0;
            sm[(size_t) i] = s ((float) (S * m * c.amt[(size_t) i]));
        }
        FxOut o; o.fx = shifted (c.x, c.sr, [&] (int t) { return (double) sm[(size_t) t]; }, form);
        matchLevel (o.fx, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f);
        o.w.resize ((size_t) c.N);
        for (int i = 0; i < c.N; ++i) o.w[(size_t) i] = rc (juce::jmax (std::abs (sm[(size_t) i]) / 0.25f, (float) (std::abs (form) * c.amt[(size_t) i])));       // sin cambio de tono = tu voz exacta
        return o;
    }

    FxOut funky (const Ctx& c)
    {
        const double base = c.val ("freq"), q = 0.65 + 9.0 * std::pow (c.k ("reso"), 2.0), oct = 6.5 * c.k ("move"), R = slowBeats (c.idx ("rate")); const int md = c.mode();
        const float drive = 1.0f + 5.0f * c.k ("drive"), nrm = 1.0f / juce::jmax (1e-4f, c.rms * 3.0f);
        FxOut o; o.fx.resize (c.N); o.w.resize ((size_t) c.N); Svf f1[2], f2[2]; Smooth sm; sm.set (4.0, c.sr); float env = 0;
        const float at = (float) std::exp (-1.0 / (0.006 * c.sr)), rl = (float) std::exp (-1.0 / (0.11 * c.sr));
        for (int i = 0; i < c.N; ++i)
        {
            const float in = juce::jmax (std::abs (c.x.L[(size_t) i]), std::abs (c.x.R[(size_t) i])); env = in + (in > env ? at : rl) * (env - in);
            float m = 0;
            if (md == 0) { const double p = c.beats (i) / R; const double ph = p - std::floor (p); m = c.grid (wrap (p, 16), 1) != 0 ? (float) std::pow (1.0 - ph, 1.6) : 0.0f; }
            else if (md == 1) m = juce::jmin (1.0f, env * nrm * 0.75f);
            else m = 0.5f - 0.5f * (float) std::cos (twoPi * c.beats (i) / R);
            m = sm (m) * c.amt[(size_t) i];
            if ((i & 7) == 0) { const double fc = juce::jmin (16000.0, base * std::exp2 (oct * m)); for (int ch = 0; ch < 2; ++ch) { f1[ch].set (fc, q, c.sr); f2[ch].set (juce::jmin (17000.0, fc * 1.3), 0.7, c.sr); } }
            const float x[2] = { c.x.L[(size_t) i], c.x.R[(size_t) i] }; float y[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                f1[ch].tick (std::tanh (x[ch] * nrm * drive) / (nrm * std::sqrt (drive)));
                f2[ch].tick (f1[ch].lp + 0.4 * f1[ch].bp); y[ch] = (float) f2[ch].lp;
                y[ch] = std::tanh (y[ch] * nrm * 0.7f) / (nrm * 0.7f);                 // la resonancia muerde, no grita
            }
            o.fx.L[(size_t) i] = y[0]; o.fx.R[(size_t) i] = y[1]; o.w[(size_t) i] = juce::jmin (1.0f, 4.0f * c.amt[(size_t) i]);
        }
        matchLevel (o.fx, c.x, c.z0, c.z0 + c.n, 0.4f, 3.0f);
        return o;
    }

    //==========================================================================
    FxOut riser (const Ctx& c)
    {
        const int md = c.mode(); const float K = c.k ("amt"), space = c.k ("space"); const double S = c.val ("semi"), sw = 7.2 * c.k ("sweep");
        FxOut o; Vec e ((size_t) c.N); for (int i = 0; i < c.N; ++i) e[(size_t) i] = i >= c.z0 && i < c.z0 + c.n ? c.amt[(size_t) i] * K : 0.0f;
        Stereo body; body.resize (c.N);
        if (md != 2)
        {
            o.fx = S > 0.2 ? shifted (c.x, c.sr, [&] (int t) { return S * e[(size_t) t]; }) : c.x;
            matchLevel (o.fx, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f);
            Svf f[2]; o.w.resize ((size_t) c.N);
            for (int i = 0; i < c.N; ++i)
            {
                if ((i & 7) == 0) for (auto& q : f) q.set (24.0 * std::exp2 (sw * e[(size_t) i]), 0.7 + 1.1 * e[(size_t) i], c.sr);
                f[0].tick (o.fx.L[(size_t) i]); f[1].tick (o.fx.R[(size_t) i]); o.fx.L[(size_t) i] = (float) f[0].hp; o.fx.R[(size_t) i] = (float) f[1].hp;
                o.w[(size_t) i] = juce::jmin (1.0f, 6.0f * e[(size_t) i]);
                body.L[(size_t) i] = o.fx.L[(size_t) i] * e[(size_t) i]; body.R[(size_t) i] = o.fx.R[(size_t) i] * e[(size_t) i];
            }
        }
        Stereo nz; nz.resize (c.N);
        if (md != 1)
        {
            juce::Random r (91); Svf a[2], b[2]; const float lvl = c.rms * 1.5f * (md == 2 ? juce::jmax (0.5f, c.k ("noise") * 1.4f) : c.k ("noise") * 1.2f); const int rel = c.ms (35);
            for (int i = c.z0; i < c.z0 + c.n; ++i)
            {
                const float q = e[(size_t) i];
                if ((i & 7) == 0) for (int ch = 0; ch < 2; ++ch) { const double fc = 260.0 * std::exp2 (5.3 * q); a[ch].set (fc, 1.3 + 1.2 * q, c.sr); b[ch].set (fc * 0.5, 0.7, c.sr); }
                const float g = lvl * std::pow (q, 1.5f) * rc ((float) (c.z0 + c.n - i) / (float) rel);
                for (int ch = 0; ch < 2; ++ch) { a[ch].tick ((r.nextFloat() * 2 - 1)); b[ch].tick (a[ch].bp); (ch ? nz.R : nz.L)[(size_t) i] = (float) b[ch].hp * g; }
            }
        }
        // la cola: lo que se fue acumulando suelta despues del corte
        Stereo send (body); mixIn (send, nz, 0, 0.6f);
        const double tail = 0.5 + 3.5 * space;
        o.add = verb (send, juce::jmin (c.maxTail, (int) (tail * c.sr)), c.sr, 0.35f + 0.6f * space, 0.25f, 10.0f, 260.0);
        gain (o.add, 1.6f * space);
        mixIn (o.add, nz, 0, 1.0f);
        return o;
    }

    //==========================================================================
    // Congela el espectro de un instante y lo sintetiza sin bucle (no se oye ninguna repeticion)
    Stereo frozen (const Ctx& c, int centre, int len, float tex, int seed)
    {
        const int order = c.sr > 60000 ? 13 : 12, M = 1 << order, H = M / 4, bins = M / 2 + 1;
        juce::dsp::FFT fft (order); Vec win ((size_t) M); for (int i = 0; i < M; ++i) win[(size_t) i] = 0.5f - 0.5f * (float) std::cos (twoPi * i / M);
        centre = juce::jlimit (c.z0 + M / 2, juce::jmax (c.z0 + M / 2, c.z0 + c.n - M / 2 - H), centre);
        auto frame = [&] (int at, Vec& buf) { std::fill (buf.begin(), buf.end(), 0.0f); for (int i = 0; i < M; ++i) { const int q = at - M / 2 + i; if (q >= 0 && q < c.N) buf[(size_t) i] = 0.5f * (c.x.L[(size_t) q] + c.x.R[(size_t) q]) * win[(size_t) i]; } fft.performRealOnlyForwardTransform (buf.data(), true); };
        Vec A ((size_t) (2 * M)), B ((size_t) (2 * M)); frame (centre, A); frame (centre + H, B);
        Vec mag ((size_t) bins), ph ((size_t) bins), inc ((size_t) bins);
        for (int b = 0; b < bins; ++b)
        {
            const float ar = A[(size_t) (2 * b)], ai = A[(size_t) (2 * b + 1)], br = B[(size_t) (2 * b)], bi = B[(size_t) (2 * b + 1)];
            mag[(size_t) b] = 0.5f * (std::hypot (ar, ai) + std::hypot (br, bi)); ph[(size_t) b] = std::atan2 (ai, ar);
            inc[(size_t) b] = std::atan2 (bi, br) - ph[(size_t) b];
        }
        Stereo o; o.resize (len + M); juce::Random r (seed); Vec X ((size_t) (2 * M));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& d = ch ? o.R : o.L; Vec p (ph);
            for (int at = -M / 2; at < len; at += H)
            {
                std::fill (X.begin(), X.end(), 0.0f);
                for (int b = 1; b < bins - 1; ++b)
                {
                    p[(size_t) b] += inc[(size_t) b] + tex * (r.nextFloat() * 2 - 1) * juce::MathConstants<float>::pi + (ch ? 0.02f : -0.02f) * (float) (b % 7);
                    X[(size_t) (2 * b)] = mag[(size_t) b] * std::cos (p[(size_t) b]); X[(size_t) (2 * b + 1)] = mag[(size_t) b] * std::sin (p[(size_t) b]);
                    X[(size_t) (2 * (M - b))] = X[(size_t) (2 * b)]; X[(size_t) (2 * (M - b) + 1)] = -X[(size_t) (2 * b + 1)];
                }
                fft.performRealOnlyInverseTransform (X.data());
                for (int i = 0; i < M; ++i) { const int q = at + i; if (q >= 0 && q < len) d[(size_t) q] += X[(size_t) i] * win[(size_t) i] / 1.5f; }
            }
        }
        o.L.resize ((size_t) len); o.R.resize ((size_t) len);
        const float r1 = loudest (o); double e = 0; for (int i = -M / 4; i < M / 4; ++i) { const int q = centre + i; if (q >= 0 && q < c.N) { const float v = 0.5f * (c.x.L[(size_t) q] + c.x.R[(size_t) q]); e += v * v; } }
        if (r1 > 1e-6f) gain (o, juce::jlimit (0.0f, 8.0f, (float) std::sqrt (e / (M / 2)) * 0.9f / r1));
        return o;
    }
    // el instante con voz mas cercano a `want` (para no congelar un silencio)
    int voicedNear (const Ctx& c, int want, int lo, int hi)
    {
        const int h = c.ms (10); int best = want; double bd = 1e18;
        for (int p = lo; p + 2 * h < hi; p += h) { double e = 0; for (int i = 0; i < 2 * h; i += 2) { const float v = c.x.L[(size_t) (p + i)] + c.x.R[(size_t) (p + i)]; e += 0.25 * v * v; } if (std::sqrt (e / h) > 0.6 * c.rms && std::abs (p + h - want) < bd) { bd = std::abs (p + h - want); best = p + h; } }
        return best;
    }

    FxOut freeze (const Ctx& c)
    {
        const int md = c.mode(), rel = (int) (c.val ("rel") * c.sr), zb = c.z0 + c.n, tail = juce::jmin (c.maxTail, rel + c.ms (200)); const float tex = c.k ("tex") * 0.9f, mix = 1.0f;
        Stereo ice; ice.resize (c.N + tail); int from = c.z0;
        if (md == 2)
        {
            const double B = 2.0; const int f = c.ms (18);              // atrapa un instante nuevo cada 2 tiempos
            for (double b = std::floor (c.b0 / B + 1e-6) * B;; b += B)
            {
                const int a = juce::jmax (c.z0, c.z0 + (int) ((b - c.b0) * c.beat)), e = juce::jmin (zb, c.z0 + (int) ((b + B - c.b0) * c.beat)); if (a >= zb) break; if (e - a < 4 * f) continue;
                const int len = (e >= zb ? e - a + tail : e - a + f); auto s = frozen (c, voicedNear (c, a + c.ms (70), a, e), len, tex, 10 + (int) b);
                for (int i = 0; i < len; ++i) { const float w = rc ((float) i / (float) f) * (e >= zb ? 1.0f : rc ((float) (len - i) / (float) f)); s.L[(size_t) i] *= w; s.R[(size_t) i] *= w; }
                mixIn (ice, s, a, 1.0f);
            }
        }
        else
        {
            const int want = c.z0 + (int) (c.k ("point") * (float) c.n); const int at = voicedNear (c, want, c.z0, zb);
            from = md == 0 ? juce::jmax (c.z0, juce::jmin (at, zb - c.ms (60))) : c.z0;
            auto s = frozen (c, at, c.N + tail - from, tex, 5); mixIn (ice, s, from, 1.0f);
        }
        ice.L.resize ((size_t) (c.N + tail)); ice.R.resize ((size_t) (c.N + tail));
        filterSt (ice, false, 900.0 * std::pow (18.0, c.k ("tone")), 0.7, c.sr); filterSt (ice, true, 90.0, 0.7, c.sr);
        FxOut o; const int f = c.ms (25); const float last = c.amt[(size_t) juce::jmin (c.N - 1, zb - 1)];
        // dentro de la zona: HOLD y BEATS reemplazan la voz; PAD queda debajo
        o.add.resize (c.N + tail); if (md != 1) { o.fx = ice; o.w.assign ((size_t) c.N, 0.0f); }
        for (int i = 0; i < c.N + tail; ++i)
        {
            if (i < c.z0) continue;
            float g = 0;
            if (i < zb)
            {
                const float w = rc ((float) (i - from) / (float) f) * c.amt[(size_t) i];
                if (md != 1) { o.w[(size_t) i] = w * mix; g = w * (1.0f - juce::jmin (1.0f, (float) (zb - 1 - i) / (float) c.edge)); }      // la cola entra justo mientras la zona sale
                else g = 0.7f * w;
            }
            else g = last * std::exp (-5.0f * (float) (i - zb) / (float) rel) * (md == 1 ? 0.7f : 1.0f) * rc ((float) (c.N + tail - i) / (float) f);
            o.add.L[(size_t) i] = ice.L[(size_t) i] * g; o.add.R[(size_t) i] = ice.R[(size_t) i] * g;
        }
        return o;
    }

    //==========================================================================
    void chorusSt (Stereo& s, double sr, double depthMs, double rate)
    {
        const Stereo in (s);
        for (int i = 0; i < s.size(); ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto& v = ch ? in.R : in.L; float y = 0;
                for (int k = 0; k < 2; ++k) { const double d = (9.0 + 6.0 * k + depthMs * (0.5 + 0.5 * std::sin (twoPi * rate * (1 + 0.37 * k) * i / sr + ch * 1.6 + k * 2.1))) * 0.001 * sr; const double p = i - d; const int a = (int) std::floor (p); const float f = (float) (p - a); if (a >= 0) y += v[(size_t) a] + f * (v[(size_t) a + 1] - v[(size_t) a]); }
                (ch ? s.R : s.L)[(size_t) i] = 0.6f * v[(size_t) i] + 0.55f * y;
            }
    }

    FxOut angel (const Ctx& c)
    {
        const int md = c.mode(); const float shim = c.k ("shim"), air = c.k ("air"), space = c.k ("space"), K = c.k ("amt"); const auto in = sendIn (c);
        auto up = [&] (double st) { return shifted (in, c.sr, [st] (int) { return st; }); };
        Stereo body (in); gain (body, 0.55f);
        const auto oct = up (12.0);
        mixIn (body, oct, 0, 0.35f + 0.75f * shim);
        if (md == 1) { mixIn (body, up (7.0), 0, 0.5f); mixIn (body, up (19.0), 0, 0.22f + 0.2f * shim); mixIn (body, up (-12.0), 0, 0.22f); }
        else mixIn (body, up (24.0), 0, 0.25f * shim);
        chorusSt (body, c.sr, 3.5, 0.45);
        // aire: armonicos nuevos sacados de la propia voz, solo arriba
        { Stereo hi (in); filterSt (hi, true, 3200.0, 0.7, c.sr); const float n = 6.0f / juce::jmax (1e-4f, c.rms); for (auto* ch : { &hi.L, &hi.R }) for (auto& v : *ch) v = std::abs (std::tanh (v * n)) / n * 6.0f; filterSt (hi, true, 6500.0, 0.7, c.sr); mixIn (body, hi, 0, 1.3f * air); }
        filterSt (body, true, 230.0, 0.7, c.sr);
        const double rt = 1.2 + 6.0 * space; const int tail = juce::jmin (c.maxTail, (int) (rt * 1.05 * c.sr));
        auto wet = verb (body, tail, c.sr, sizeForDecay (rt), 0.45f - 0.4f * air, 28.0f, 230.0);
        // brillo que sube: la cola vuelve a entrar una octava arriba
        { auto sh = pitchtime::warp (wet, wet.size(), c.sr, [] (int t) { return (double) t; }, [] (int) { return 12.0; }, 0, pitchtime::Mode::music); auto w2 = verb (sh, 0, c.sr, sizeForDecay (rt), 0.3f, 0.0f, 400.0); mixIn (wet, w2, 0, 0.7f * shim); }
        mixIn (wet, body, 0, 0.35f);
        levelTo (wet, activeRms (in, 0, c.N) * 1.0f * K);
        if (md == 2)
        {
            for (int i = 0; i < wet.size(); ++i) { const double q = c.beats (i) * 4.0; const int s = (int) std::floor (q); const double ph = q - s; static const float a[4] = { 0.35f, 0.8f, 1.0f, 0.8f }; const float g = a[((s % 4) + 4) % 4] * (ph < 0.75 ? (float) std::pow (std::sin (pi * ph / 0.75), 0.7) : 0.0f); wet.L[(size_t) i] *= 0.12f + 0.88f * g; wet.R[(size_t) i] *= 0.12f + 0.88f * g; }
            gain (wet, 1.5f);
        }
        FxOut o; o.add = std::move (wet); return o;
    }

    FxOut abyss (const Ctx& c)
    {
        const int md = c.mode(); const float depth = c.k ("depth"), space = c.k ("space"), dark = c.k ("dark"), K = c.k ("amt"); const auto in = sendIn (c);
        const double st = md == 2 ? -24.0 : md == 1 ? -7.0 : -12.0;
        auto low = shifted (in, c.sr, [st] (int) { return st; }, -2.0 - 4.0 * depth);
        { const float n = 1.0f / juce::jmax (1e-4f, c.rms * 2.5f), d = 1.0f + 3.0f * depth; for (auto* ch : { &low.L, &low.R }) for (auto& v : *ch) v = std::tanh (v * n * d) / (n * std::sqrt (d)); }
        filterSt (low, false, 2600.0 - 1700.0 * dark, 0.8, c.sr);
        Stereo body; body.resize (c.N); mixIn (body, low, 0, 0.5f + 0.9f * depth); mixIn (body, in, 0, 0.45f);
        if (md == 1) { const Stereo b0 (body); const double d[] = { 0.5, 0.75, 1.25 }; for (int k = 0; k < 3; ++k) { Stereo e (b0); for (int i = 0; i < e.size(); ++i) { (k & 1 ? e.L : e.R)[(size_t) i] *= 0.25f; } filterSt (e, false, 1500.0 - 350.0 * k, 0.7, c.sr); mixIn (body, e, (int) (d[k] * c.beat), 0.6f / (float) (k + 1)); } }
        chorusSt (body, c.sr, 6.0, 0.13);
        const double rt = 2.0 + 5.7 * space; const int tail = juce::jmin (c.maxTail, (int) (rt * 1.1 * c.sr));
        auto wet = verb (body, tail, c.sr, sizeForDecay (rt), 0.55f + 0.4f * dark, 55.0f, 45.0);
        filterSt (wet, false, 5200.0 - 3600.0 * dark, 0.7, c.sr);
        if (md == 2) for (int i = 0; i < wet.size(); ++i) { const double p = twoPi * c.beats (i) / 16.0; wet.L[(size_t) i] *= 0.75f + 0.25f * (float) std::cos (p); wet.R[(size_t) i] *= 0.75f - 0.25f * (float) std::cos (p); }
        mixIn (wet, low, 0, 0.35f * depth); filterSt (wet, true, 32.0, 0.7, c.sr);
        levelTo (wet, activeRms (in, 0, c.N) * 1.05f * K);
        // tu voz se hunde: se le cierra el brillo segun la curva
        FxOut o; o.add = std::move (wet); o.fx = c.x; o.w.assign ((size_t) c.N, 0.0f); Svf f[2];
        for (int i = 0; i < c.N; ++i)
        {
            const float a = c.amt[(size_t) i] * K;
            if ((i & 7) == 0) for (auto& q : f) q.set (19000.0 * std::exp2 (-4.2 * dark * a), 0.72, c.sr);
            f[0].tick (c.x.L[(size_t) i]); f[1].tick (c.x.R[(size_t) i]); o.fx.L[(size_t) i] = (float) f[0].lp; o.fx.R[(size_t) i] = (float) f[1].lp; o.w[(size_t) i] = juce::jmin (1.0f, 5.0f * a);
        }
        return o;
    }

    FxOut twin (const Ctx& c)
    {
        static const int voices[] = { 2, 2, 6 }; const int md = c.mode(), V = voices[juce::jlimit (0, 2, md)];
        const double ct = c.val ("cents") / 100.0, tm = c.val ("time") * 0.001 * c.sr, form = c.val ("form"); const float width = c.k ("width");
        FxOut o; o.add.resize (c.N);
        for (int v = 0; v < V; ++v)
        {
            // cada toma deriva despacio en tono y en tiempo, como una persona que la canta otra vez
            const double sgn = v & 1 ? -1.0 : 1.0, r1 = 0.31 + 0.083 * v, r2 = 0.19 + 0.061 * v, d0 = tm * (md == 1 ? 1.0 + 0.5 * (v & 1) : 0.7 + 0.25 * v);
            auto drift = [&, sgn, r1, v] (int t) { const double s = t / c.sr; return ct * (sgn * (0.75 + 0.12 * v) + 0.4 * std::sin (twoPi * r1 * s + v) + 0.2 * std::sin (twoPi * 2.3 * r1 * s + 2.0 * v)); };
            auto src = [&, d0, r2, v] (int t) { return t - d0 * (1.0 + 0.3 * std::sin (twoPi * r2 * t / c.sr + 1.3 * v)); };
            auto s = pitchtime::warp (c.x, c.N, c.sr, src, drift, form + (V > 2 ? (v - 2.5) * 0.35 : 0.0));
            const float p = (float) sgn * width * (V > 2 ? 0.4f + 0.3f * (float) (v / 2) : 1.0f), gl = std::sqrt (0.5f * (1 - p)), gr = std::sqrt (0.5f * (1 + p));
            filterSt (s, true, 130.0, 0.7, c.sr);
            for (int i = 0; i < c.N; ++i) { const float m = 0.5f * (s.L[(size_t) i] + s.R[(size_t) i]); o.add.L[(size_t) i] += gl * m; o.add.R[(size_t) i] += gr * m; }
        }
        levelTo (o.add, loudest (c.x) * 0.95f * c.k ("amt"));
        for (int i = 0; i < c.N; ++i) { const float e = c.amt[(size_t) i] * rc ((float) juce::jmin (i, c.N - 1 - i) / (float) c.ms (5)); o.add.L[(size_t) i] *= e; o.add.R[(size_t) i] *= e; }
        return o;
    }

    FxOut trail (const Ctx& c)
    {
        const int md = c.mode(), D = juce::jmax (64, (int) std::lround (slowBeats (c.idx ("rate")) * c.beat)); const float fb = 0.25f + 0.62f * c.k ("fb"), tone = c.k ("tone"), space = c.k ("space");
        const auto in = sendIn (c); const int maxK = md == 2 ? 7 : 24; const int K = juce::jlimit (1, maxK, (int) std::ceil (std::log (0.012) / std::log (fb)));
        const int cap = c.N + c.maxTail; Stereo all; all.resize (c.N); Stereo cur (in); cur.resize (c.N + c.ms (350)); filterSt (cur, true, 170.0, 0.7, c.sr);
        for (int k = 1; k <= K && k * D < cap - c.N; ++k)
        {
            Stereo tap;
            if (md == 2) { const double st = (double) (k * 2) + (k > 3 ? 1 : 0); tap = shifted (in, c.sr, [st] (int) { return st; }); filterSt (tap, true, 170.0 + 60.0 * k, 0.7, c.sr); }
            else
            {
                filterSt (cur, false, (2200.0 + 11000.0 * tone) * std::pow (0.9, k), 0.6, c.sr);
                // cada vuelta se difumina un poco mas: del eco claro a la nube
                const float g = juce::jmin (0.68f, (md == 1 ? 0.3f : 0.1f) + (md == 1 ? 0.1f : 0.045f) * (float) k);
                for (int ch = 0; ch < 2; ++ch) for (double m : { 7.3, 13.1, 23.7 })
                {
                    auto& s = ch ? cur.R : cur.L; const int d = c.ms (m * (ch ? 1.09 : 1.0) * (1.0 + 0.04 * k)); Vec z ((size_t) d, 0.0f); int p = 0;
                    for (auto& v : s) { const float q = z[(size_t) p], w = v + g * q; z[(size_t) p] = w; v = q - g * w; if (++p >= d) p = 0; }
                }
                tap = cur;
            }
            const float lv = std::pow (fb, (float) (k - 1)), pan = (k & 1 ? -1.0f : 1.0f) * 0.65f;
            for (auto& v : tap.L) v *= 1 - juce::jmax (0.0f, pan); for (auto& v : tap.R) v *= 1 + juce::jmin (0.0f, pan);
            mixIn (all, tap, k * D, lv);
        }
        const double rt = 0.8 + 5.5 * space;
        auto cl = verb (all, juce::jmin (c.maxTail / 2, (int) (rt * c.sr)), c.sr, sizeForDecay (rt), 0.7f - 0.5f * tone, 12.0f);
        mixIn (all, cl, 0, (md == 1 ? 1.1f : 0.6f) * space);
        levelTo (all, activeRms (in, 0, c.N) * c.k ("amt"));
        FxOut o; o.add = std::move (all); return o;
    }

    //==========================================================================
    FxOut stretch (const Ctx& c)
    {
        const int md = c.mode(); const double dur = c.val ("dur") / 100.0, sp = md == 0 ? 1.0 / dur : c.val ("speed") / 100.0, S = std::round (c.val ("semi"));
        Stereo in; in.L.assign (c.x.L.begin() + c.z0, c.x.L.begin() + c.z0 + c.n); in.R.assign (c.x.R.begin() + c.z0, c.x.R.begin() + c.z0 + c.n);
        for (int i = 0, q = juce::jmin (c.n / 4, c.ms (10)); i < q; ++i) { const float g = rc ((float) i / (float) q); in.L[(size_t) (c.n - 1 - i)] *= g; in.R[(size_t) (c.n - 1 - i)] *= g; }
        const int cap = c.n + c.maxTail; std::vector<double> pos; Vec rate; double p = 0;
        const int want = md == 0 ? cap : juce::jmin (cap, (int) (dur * c.n));
        // la curva decide cuanto se aparta de la velocidad normal en cada momento
        while ((int) pos.size() < want && (md != 0 || p < c.n))
        {
            const double frac = md == 0 ? p / c.n : juce::jmin (1.0, (double) pos.size() / c.n); const float a = c.amt[(size_t) juce::jlimit (0, c.N - 1, c.z0 + (int) (frac * (c.n - 1)))];
            const double r = std::exp2 (std::log2 (sp) * a); pos.push_back (p); rate.push_back ((float) r); p += r;
        }
        FxOut o; const int outN = (int) pos.size(); if (outN < 64) return o;
        auto y = pitchtime::warp (in, outN, c.sr, [&] (int t) { return pos[(size_t) t]; }, [&] (int t) { return S + (md == 2 ? 12.0 * std::log2 ((double) rate[(size_t) t]) : 0.0); });
        matchLevel (y, in, 0, c.n, 0.5f, 2.0f);
        const int f = c.ms (12); for (int i = 0; i < f && i < outN; ++i) { const float g = rc ((float) i / (float) f); y.L[(size_t) (outN - 1 - i)] *= g; y.R[(size_t) (outN - 1 - i)] *= g; }
        o.fx.resize (juce::jmax (c.N, c.z0 + outN)); o.w.assign ((size_t) c.N, 0.0f); for (int i = c.z0; i < c.z0 + c.n; ++i) o.w[(size_t) i] = 1.0f;
        for (int i = 0; i < juce::jmin (outN, c.n); ++i) { o.fx.L[(size_t) (c.z0 + i)] = y.L[(size_t) i]; o.fx.R[(size_t) (c.z0 + i)] = y.R[(size_t) i]; }
        if (outN > c.n)                                                   // lo que dura mas que la zona sigue encima de lo que venga
        {
            o.add.resize (c.z0 + outN); for (int i = c.n - c.edge; i < outN; ++i) { const float g = i < c.n ? 1.0f - (float) (c.n - 1 - i) / (float) c.edge : 1.0f; o.add.L[(size_t) (c.z0 + i)] = y.L[(size_t) i] * g; o.add.R[(size_t) (c.z0 + i)] = y.R[(size_t) i] * g; }
        }
        return o;
    }

    //==========================================================================
    FxOut sequencer (const Ctx& c)
    {
        static const double sb[] = { 0.25, 0.5, 0.125 }; const double S = sb[juce::jlimit (0, 2, c.mode())], SS = S * c.beat; const float tone = c.k ("tone"), space = c.k ("space"); const int zb = c.z0 + c.n, f = c.ms (3);
        struct Run { int a, b, steps; }; std::vector<Run> runs[numRows];
        const int s0 = (int) std::floor (c.b0 / S + 1e-6), s1 = (int) std::ceil ((c.b0 + c.n / c.beat) / S - 1e-6);
        auto at = [&] (int s) { return juce::jlimit (c.z0, zb, c.z0 + (int) std::lround ((s * S - c.b0) * c.beat)); };
        for (int r = 0; r < numRows; ++r)
            for (int s = s0; s < s1; ++s)
            {
                if (((c.grid (((s % 32) + 32) % 32, 0) >> r) & 1) == 0) continue;
                const int q = ((s % 32) + 32) % 32;
                if (! runs[r].empty() && runs[r].back().b == at (s) && q != 0) { runs[r].back().b = at (s + 1); ++runs[r].back().steps; } else runs[r].push_back ({ at (s), at (s + 1), 1 });
            }
        Stereo cur (c.x);
        // pone el tramo procesado en su sitio, cruzando 3 ms en los bordes
        auto put = [&] (const Run& r, const std::function<void (int, float&, float&)>& fn)
        {
            const Stereo old (cur); juce::ignoreUnused (old);
            for (int i = r.a; i < r.b; ++i)
            {
                float l = cur.L[(size_t) i], q = cur.R[(size_t) i]; const float dl = l, dr = q; fn (i, l, q);
                const float w = juce::jmin (rc ((float) (i - r.a + 1) / (float) f), rc ((float) (r.b - i) / (float) f));
                cur.L[(size_t) i] = dl + (l - dl) * w; cur.R[(size_t) i] = dr + (q - dr) * w;
            }
        };
        if (! runs[rLoop].empty())
        {
            Cells cells (cur, c.z0, zb); const int sub = juce::jmax (64, (int) (SS * 0.5));
            for (auto& r : runs[rLoop]) { const int grab = r.steps >= 4 ? (int) SS : sub; for (int t = r.a; t < r.b - f; t += grab) cells.play (t, juce::jmin (grab, r.b - t), r.a, grab, f, {}); }
            for (int i = c.z0; i < zb; ++i) { const float w = juce::jmin (1.0f, cells.cover[(size_t) i]); cur.L[(size_t) i] = cur.L[(size_t) i] * (1 - w) + cells.wet.L[(size_t) i]; cur.R[(size_t) i] = cur.R[(size_t) i] * (1 - w) + cells.wet.R[(size_t) i]; }
        }
        const Stereo looped (cur);
        for (auto& r : runs[rRev]) put (r, [&] (int i, float& l, float& q) { const int j = r.a + (r.b - 1 - i); l = looped.L[(size_t) j]; q = looped.R[(size_t) j]; });
        const Stereo revd (cur);
        for (auto& r : runs[rTape]) { const double L = r.b - r.a; put (r, [&] (int i, float& l, float& q) { const double t = (i - r.a) / L, p = r.a + L * (t - t * t * 0.5); const int j = (int) p; const float u = (float) (p - j), g = (float) juce::jmin (1.0, (1 - t) * 5); l = (revd.L[(size_t) j] + u * (revd.L[(size_t) juce::jmin (c.N - 1, j + 1)] - revd.L[(size_t) j])) * g; q = (revd.R[(size_t) j] + u * (revd.R[(size_t) juce::jmin (c.N - 1, j + 1)] - revd.R[(size_t) j])) * g; }); }
        if (! runs[rPitch].empty()) { const auto lo = shifted (cur, c.sr, [] (int) { return -12.0; }); for (auto& r : runs[rPitch]) put (r, [&] (int i, float& l, float& q) { l = lo.L[(size_t) i]; q = lo.R[(size_t) i]; }); }
        for (auto& r : runs[rFilt]) { Svf v[2]; put (r, [&] (int i, float& l, float& q) { if ((i & 7) == 0) { const double t = (double) (i - r.a) / (r.b - r.a), fc = 7000.0 * std::pow (0.02 + 0.1 * (1 - tone), 1.0 - std::abs (2 * t - 1)); v[0].set (fc, 2.2 + 3 * tone, c.sr); v[1].set (fc, 2.2 + 3 * tone, c.sr); } v[0].tick (l); v[1].tick (q); l = (float) v[0].lp; q = (float) v[1].lp; }); }
        for (auto& r : runs[rCrush]) { float hl = 0, hr = 0; int k = 0; const int hold = juce::jmax (2, (int) (c.sr / (11000.0 - 8500.0 * tone))); const float lv = 28.0f - 20.0f * tone, pk = juce::jmax (1e-3f, c.rms * 4); put (r, [&] (int, float& l, float& q) { if (k-- <= 0) { hl = std::round (l / pk * lv) / lv * pk; hr = std::round (q / pk * lv) / lv * pk; k = hold - 1; } l = hl; q = hr; }); }
        for (auto& r : runs[rCut]) put (r, [&] (int i, float& l, float& q) { const double ph = std::fmod ((i - r.a) / SS, 1.0); const float g = ph < 0.5 ? rc ((float) ((0.5 - ph) * SS / f)) * rc ((float) (ph * SS / f) + (i - r.a < f ? 1.0f : 0.0f)) : 0.0f; l *= g; q *= g; });
        FxOut o; const float K = c.k ("amt");
        auto sendOf = [&] (int row) { Stereo s; s.resize (c.N); for (auto& r : runs[row]) for (int i = r.a; i < r.b; ++i) { const float w = c.amt[(size_t) i] * K * juce::jmin (rc ((float) (i - r.a) / (float) f), rc ((float) (r.b - i) / (float) f)); s.L[(size_t) i] = cur.L[(size_t) i] * w; s.R[(size_t) i] = cur.R[(size_t) i] * w; } return s; };
        if (! runs[rEcho].empty()) { auto s = sendOf (rEcho); filterSt (s, true, 220.0, 0.7, c.sr); const float fb = 0.2f + 0.6f * c.k ("fb"); const int D = (int) std::lround (0.75 * c.beat); float g = 0.75f; for (int k = 1; g > 0.02f && k * D < c.maxTail; ++k, g *= fb) { Stereo t (s); for (auto& v : (k & 1 ? t.L : t.R)) v *= 0.3f; filterSt (t, false, 7000.0 * std::pow (0.85, k), 0.7, c.sr); mixIn (o.add, t, k * D, g); } }
        if (! runs[rVerb].empty()) { const double rt = 0.8 + 5.0 * space; const auto s = sendOf (rVerb); auto v = verb (s, juce::jmin (c.maxTail, (int) (rt * c.sr)), c.sr, sizeForDecay (rt), 0.35f, 10.0f); levelTo (v, activeRms (s, 0, c.N) * 0.9f); mixIn (o.add, v, 0, 1.0f); }
        o.fx = std::move (cur); o.w.assign ((size_t) c.N, 0.0f); for (int i = c.z0; i < zb; ++i) o.w[(size_t) i] = c.amt[(size_t) i] * K;
        return o;
    }

    //==========================================================================
    // SEGUNDA TANDA
    //==========================================================================
    using IC = juce::IIRCoefficients;
    void iir (Stereo& s, const IC& k) { for (auto* ch : { &s.L, &s.R }) { juce::IIRFilter f; f.setCoefficients (k); f.processSamples (ch->data(), (int) ch->size()); } }
    float dbg (float d) { return juce::Decibels::decibelsToGain (d); }
    // compresor suave enlazado L/R con ganancia compensada
    void compress (Stereo& s, const Ctx& c, float k)
    {
        if (k < 0.01f) return;
        const float a = (float) std::exp (-1.0 / (0.006 * c.sr)), r = (float) std::exp (-1.0 / (0.12 * c.sr)), thr = c.rms * juce::Decibels::decibelsToGain (-8.0f * k), sl = 0.35f + 0.4f * k; float e = 0;
        for (int i = 0; i < s.size(); ++i) { const float v = juce::jmax (std::abs (s.L[(size_t) i]), std::abs (s.R[(size_t) i])) * 0.7f; e = v + (v > e ? a : r) * (e - v); if (e > thr) { const float g = std::pow (thr / e, sl); s.L[(size_t) i] *= g; s.R[(size_t) i] *= g; } }
    }
    FxOut insertOf (const Ctx& c, Stereo&& y, float k) { FxOut o; o.fx = std::move (y); o.w.resize ((size_t) c.N); for (int i = 0; i < c.N; ++i) o.w[(size_t) i] = juce::jlimit (0.0f, 1.0f, c.amt[(size_t) i] * k); return o; }
    // satura sin aliasing audible (tanh por antiderivada)
    void drive (Stereo& s, float g, float asym = 0.0f)
    {
        auto F = [] (double v) { const double a = std::abs (v); return a + std::log1p (std::exp (-2.0 * a)); };
        for (auto* ch : { &s.L, &s.R }) { double x0 = 0; for (auto& v : *ch) { const double x1 = v * g, d = x1 - x0, q = std::abs (d) > 1e-4 ? (F (x1) - F (x0)) / d : std::tanh (0.5 * (x0 + x1)); x0 = x1; v = (float) ((q - asym * q * q) / g); } }
    }

    FxOut deepvox (const Ctx& c)
    {
        static const double st[] = { 0, 0, -4 }, fm[] = { 0, -1.2, -2.0 }; const int md = juce::jlimit (0, 2, c.mode()); const float warm = c.k ("warm"), sub = c.k ("sub"); const double S = st[md];
        auto y = shifted (c.x, c.sr, [S] (int) { return S; }, c.val ("form") + fm[md]); matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f);
        iir (y, IC::makeLowShelf (c.sr, 210, 0.7, dbg (2.0f + 6.0f * warm))); iir (y, IC::makePeakFilter (c.sr, 420, 0.9, dbg (-2.5f)));
        drive (y, (0.6f + 2.0f * warm) / (c.rms * 3.0f), 0.1f);
        compress (y, c, c.k ("comp"));
        auto lo = shifted (c.x, c.sr, [S] (int) { return S - 12.0; }); filterSt (lo, false, 150, 0.8, c.sr); filterSt (lo, false, 190, 0.7, c.sr); filterSt (lo, true, 38, 0.7, c.sr); levelTo (lo, loudest (c.x) * 0.9f * sub); mixIn (y, lo, 0, 1.0f);
        iir (y, IC::makeHighShelf (c.sr, md == 1 ? 3200 : 6500, 0.7, dbg (md == 1 ? -11.0f : -3.0f)));
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.3f, 2.5f); return insertOf (c, std::move (y), c.k ("amt"));
    }

    FxOut highvox (const Ctx& c)
    {
        const int md = juce::jlimit (0, 2, c.mode()); const float air = c.k ("air"), pr = c.k ("pres"); const double S = md == 2 ? 5.0 : 0.0;
        auto y = shifted (c.x, c.sr, [S] (int) { return S; }, c.val ("form") + (md == 2 ? 2.0 : 0.0)); matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f);
        iir (y, IC::makeHighPass (c.sr, md == 2 ? 260 : 170, 0.7)); iir (y, IC::makePeakFilter (c.sr, 300, 0.8, dbg (-3.0f - 3.0f * pr))); iir (y, IC::makePeakFilter (c.sr, md == 1 ? 4300 : 3200, 0.8, dbg (2.0f + 6.0f * pr)));
        compress (y, c, c.k ("comp"));
        Stereo ex (y); filterSt (ex, true, 2600, 0.7, c.sr); const float lv = juce::jmax (1e-5f, loudest (ex)); for (auto* ch : { &ex.L, &ex.R }) for (auto& v : *ch) { const float q = std::tanh (v / (lv * 1.5f)); v = (q * q * 0.8f + q * q * q * 0.6f) * lv; }       // armonicos nuevos arriba
        filterSt (ex, true, 6200, 0.7, c.sr); mixIn (y, ex, 0, (md == 1 ? 2.2f : 1.6f) * air);
        iir (y, IC::makeHighShelf (c.sr, juce::jmin (10500.0, c.sr * 0.4), 0.7, dbg (8.0f * air)));
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.3f, 3.0f); return insertOf (c, std::move (y), c.k ("amt"));
    }

    // comienzos de silaba dentro de la zona
    std::vector<int> onsets (const Ctx& c)
    {
        const int h = c.ms (5); std::vector<float> e; for (int p = c.z0; p + h <= c.z0 + c.n; p += h) { double q = 0; for (int i = 0; i < h; ++i) { const float v = c.x.L[(size_t) (p + i)] + c.x.R[(size_t) (p + i)]; q += 0.25 * v * v; } e.push_back ((float) std::sqrt (q / h)); }
        std::vector<int> out; int last = -1000;
        for (int i = 0; i < (int) e.size(); ++i)
        {
            float before = 0; for (int k = 1; k <= 6; ++k) before += i - k >= 0 ? e[(size_t) (i - k)] : 0.0f; before /= 6;
            const float now = 0.5f * (e[(size_t) i] + e[(size_t) juce::jmin ((int) e.size() - 1, i + 1)]);
            if (now > 0.45f * c.rms && now > before * 1.7f && i - last > 18) { out.push_back (c.z0 + juce::jmax (0, i - 1) * h); last = i; }
        }
        return out;
    }

    FxOut chop (const Ctx& c)
    {
        // toma tus propias silabas y las toca como un instrumento, afinadas y en tiempo (99 = silencio)
        static const int mel[8][16] = {
            { 0, 3, 5, 7, 0, 3, 5, 7, 10, 7, 5, 3, 12, 10, 7, 99 }, { 0, 99, 0, 7, 99, 99, 5, 3, 0, 99, 0, 10, 99, 7, 5, 99 }, { 0, 0, 99, 7, 99, 5, 99, 3, 0, 0, 99, 10, 99, 7, 12, 99 }, { 12, 10, 7, 5, 3, 0, 99, 99, 12, 10, 7, 5, 3, 0, -5, 99 },
            { 0, 12, 0, 12, 99, 12, 0, 99, 0, 12, 0, 12, 99, 12, 24, 99 }, { 0, 3, 7, 3, 8, 7, 3, 99, -4, 0, 3, 0, 7, 3, 2, 99 }, { 0, 99, 99, 5, 99, 99, 7, 99, 3, 99, 99, 0, 99, 99, -2, 99 }, { 0, 99, 0, 0, 99, 0, 99, 0, 0, 99, 0, 0, 99, 0, 0, 0 } };
        static const double rb[] = { 1, 0.5, 1.0 / 3, 0.25 }; const double Db = rb[juce::jlimit (0, 3, c.idx ("rate"))]; const int p = c.idx ("pattern"), md = c.mode(), len = (int) (Db * c.beat), f = c.ms (4);
        auto on = onsets (c); if (on.empty()) for (int k = 0; k < 4 && (k + 1) * len < c.n; ++k) on.push_back (c.z0 + k * len);
        FxOut o; if (on.empty()) return o;
        const float gate = 0.12f + 0.88f * c.k ("gate"); const int tune = juce::roundToInt (c.val ("semi"));
        // cada silaba en cada nota se calcula una vez
        std::map<std::pair<int, int>, Stereo> bank;
        auto note = [&] (int syl, int st) -> const Stereo&
        {
            auto& b = bank[{ syl, st }]; if (b.size() > 0) return b;
            const int a = on[(size_t) syl], m = juce::jmin (len + f, c.z0 + c.n - a); Stereo in; in.L.assign (c.x.L.begin() + a, c.x.L.begin() + a + m); in.R.assign (c.x.R.begin() + a, c.x.R.begin() + a + m); in.resize (len + f);
            b = st == 0 ? in : shifted (in, c.sr, [st] (int) { return (double) st; }); return b;
        };
        o.fx.resize (c.N); o.w.assign ((size_t) c.N, 0.0f); for (int i = c.z0; i < c.z0 + c.n; ++i) o.w[(size_t) i] = c.amt[(size_t) i] * c.k ("amt");
        for (int s = (int) std::floor (c.b0 / Db + 1e-6);; ++s)
        {
            const int a = c.z0 + (int) std::lround ((s * Db - c.b0) * c.beat); if (a >= c.z0 + c.n) break; const int q = ((s % 16) + 16) % 16, n = mel[p][q]; if (n == 99) continue;
            const int syl = (md == 0 ? ((s / 4) % (int) on.size() + (int) on.size()) : md == 1 ? ((s * 5 + q / 3) % (int) on.size() + (int) on.size()) : (s % (int) on.size() + (int) on.size())) % (int) on.size();
            const auto& b = note (syl, juce::jlimit (-24, 24, (md == 1 ? (n >= 12 ? 12 : 0) : n) + tune)); const int L = (int) ((float) len * gate); const float pan = (q & 1 ? 1.0f : -1.0f) * (md == 1 ? 0.5f : 0.2f);
            for (int i = 0; i < L + f && i < b.size(); ++i)
            {
                const int t = a + i; if (t < c.z0 || t >= c.z0 + c.n) continue;
                float g = rc ((float) i / (float) c.ms (2)) * (i < L ? 1.0f : 1.0f - rc ((float) (i - L) / (float) f)); if (md == 2) g *= std::exp (-4.5f * (float) i / (float) juce::jmax (1, L));
                o.fx.L[(size_t) t] += b.L[(size_t) i] * g * (1 - juce::jmax (0.0f, pan)); o.fx.R[(size_t) t] += b.R[(size_t) i] * g * (1 + juce::jmin (0.0f, pan));
            }
        }
        matchLevel (o.fx, c.x, c.z0, c.z0 + c.n, 0.5f, 2.2f); return o;
    }

    FxOut hall (const Ctx& c)
    {
        const int md = c.mode(); const double rt = c.val ("decay"); const float tone = c.k ("tone"), duck = juce::jmin (1.0f, c.k ("duck") + (md == 1 ? 0.35f : 0.0f)); const auto in = sendIn (c);
        Stereo er (in); { static const double d[] = { 11, 19, 31, 43, 61, 79 }; const double sc = md == 2 ? 1.9 : 1.2; for (int k = 0; k < 6; ++k) { Stereo t (in); for (auto& v : (k & 1 ? t.L : t.R)) v *= 0.25f; mixIn (er, t, c.ms (d[k] * sc), 0.55f / (1.0f + 0.35f * (float) k)); } }
        const int tail = juce::jmin (c.maxTail, (int) (rt * 1.15 * c.sr));
        auto wet = verb (er, tail, c.sr, sizeForDecay (rt), (md == 2 ? 0.85f : 0.6f) * (1.0f - tone), c.val ("pre"), md == 2 ? 120.0 : 210.0);
        if (md != 2) { auto b = verb (wet, 0, c.sr, sizeForDecay (rt * 0.7), 0.3f * (1 - tone), 0.0f, 260.0); mixIn (wet, b, 0, 0.8f); chorusSt (wet, c.sr, 2.5, 0.21); }      // florece: entra despacio y se abre
        if (md == 0) iir (wet, IC::makeHighShelf (c.sr, 7000, 0.7, dbg (5.0f * tone)));
        levelTo (wet, activeRms (in, 0, c.N) * 1.15f * c.k ("amt"));
        float e = 0; const float a = (float) std::exp (-1.0 / (0.012 * c.sr)), r = (float) std::exp (-1.0 / ((md == 1 ? 0.3 : 0.2) * c.sr));
        for (int i = 0; i < wet.size(); ++i) { const float v = i < c.N ? juce::jmin (1.0f, juce::jmax (std::abs (c.x.L[(size_t) i]), std::abs (c.x.R[(size_t) i])) / (c.rms * 1.6f)) : 0.0f; e = v + (v > e ? a : r) * (e - v); const float g = 1.0f - 0.8f * duck * e; wet.L[(size_t) i] *= g; wet.R[(size_t) i] *= g; }      // se aparta mientras cantas
        FxOut o; o.add = std::move (wet); return o;
    }

    FxOut gateFx (const Ctx& c)
    {
        const int md = c.mode(); const double Db = md == 1 ? 1 : divBeats (c.idx ("rate")); const float at = (float) std::exp (-1.0 / (0.001 * c.val ("att") * 0.4 * c.sr)), rl = (float) std::exp (-1.0 / (0.001 * c.val ("rel") * 0.4 * c.sr)), thr = c.rms * dbg (c.val ("thr"));
        float g = md == 1 ? 0.0f : 1.0f, e = 0; int hold = 0; const int look = c.ms (4); FxOut o; o.fx = c.x; o.w.resize ((size_t) c.N);
        for (int i = 0; i < c.N; ++i)
        {
            float want = 1;
            if (md == 0) want = 0.01f * (float) c.grid (wrap (c.beats (i) / Db, 16), 100);
            else if (md == 1) { const int j = juce::jmin (c.N - 1, i + look); const float v = juce::jmax (std::abs (c.x.L[(size_t) j]), std::abs (c.x.R[(size_t) j])); e = juce::jmax (v, e * 0.9985f); if (e > thr) hold = c.ms (25); want = hold-- > 0 ? 1.0f : 0.0f; }      // se abre 4 ms antes: no se come las consonantes
            else { const double q = c.beats (i) / Db; const double ph = q - std::floor (q); want = (float) std::pow (juce::jmin (1.0, ph / (0.25 + 0.7 * c.k ("rel"))), 1.6); g = want + 0.985f * (g - want); }
            if (md != 2) g = want + (want > g ? at : rl) * (g - want);
            o.fx.L[(size_t) i] *= g; o.fx.R[(size_t) i] *= g; o.w[(size_t) i] = c.amt[(size_t) i] * c.k ("amt");
        }
        return o;
    }

    FxOut panFx (const Ctx& c)
    {
        const int md = c.mode(); const double R = slowBeats (c.idx ("rate")), ph0 = c.val ("phase") / 360.0; const float W = c.k ("width"); Smooth sm; sm.set (md == 1 ? 4.0 : 2.0, c.sr); FxOut o; o.fx = c.x; o.w.resize ((size_t) c.N);
        auto rnd = [] (int s) { juce::Random r (s * 7919 + 13); r.nextInt(); return r.nextFloat() * 2 - 1; };
        for (int i = 0; i < c.N; ++i)
        {
            const double q = c.beats (i) / R + ph0, fl = std::floor (q); float p;
            if (md == 0) p = (float) std::sin (twoPi * q);
            else if (md == 1) p = (q - fl) < 0.5 ? -1.0f : 1.0f;
            else { const float t = rc ((float) ((q - fl) * 1.0)); p = rnd ((int) fl) * (1 - t) + rnd ((int) fl + 1) * t; }
            p = sm (p * W); const float an = (p + 1) * juce::MathConstants<float>::pi * 0.25f, gl = 1.41421f * std::cos (an), gr = 1.41421f * std::sin (an), m = 0.5f * (c.x.L[(size_t) i] + c.x.R[(size_t) i]), s = 0.5f * (c.x.L[(size_t) i] - c.x.R[(size_t) i]);
            o.fx.L[(size_t) i] = m * gl + s * (1 - std::abs (p)); o.fx.R[(size_t) i] = m * gr - s * (1 - std::abs (p)); o.w[(size_t) i] = c.amt[(size_t) i];
        }
        return o;
    }

    FxOut warpFx (const Ctx& c)
    {
        const int md = c.mode(); const double Rb = slowBeats (c.idx ("rate")), R = Rb * c.beat, d = c.k ("depth"), S = std::round (c.val ("semi"));
        // hacia donde se tuerce el tiempo en cada momento (muestras respecto al original)
        auto disp = [&] (int t) -> double
        {
            const double q = c.beats (t) / Rb, ph = q - std::floor (q), a = c.amt[(size_t) juce::jlimit (0, c.N - 1, t)] * d;
            if (md == 0) return -a * juce::jmin (0.22 * R, 0.03 * c.sr) * (0.5 - 0.5 * std::cos (twoPi * ph)) - a * 0.002 * c.sr * (0.5 - 0.5 * std::cos (twoPi * 5.3 * t / c.sr));     // vinilo torcido
            if (md == 1) return -a * 0.9 * R * 0.5 * std::pow (std::sin (pi * ph), 2.0) * (ph < 0.5 ? 1.0 : 0.85 + 0.15 * std::cos (twoPi * 4 * ph));                                   // scratch: atras y adelante
            return -a * R * 0.75 * (ph - ph * ph * ph);                                                                                                                                // se estira y luego corre para alcanzar el tiempo
        };
        Stereo y;
        if (md == 2 || std::abs (S) > 0.1)
        {
            Stereo t0 (c.x);
            if (md != 2) { for (int i = 0; i < c.N; ++i) { const double p = juce::jmax (0.0, i + disp (i)); const int a = (int) p; const float f = (float) (p - a); const size_t b = (size_t) juce::jmin (c.N - 1, a + 1); t0.L[(size_t) i] = c.x.L[(size_t) a] + f * (c.x.L[b] - c.x.L[(size_t) a]); t0.R[(size_t) i] = c.x.R[(size_t) a] + f * (c.x.R[b] - c.x.R[(size_t) a]); } y = shifted (t0, c.sr, [S] (int) { return S; }); }
            else y = pitchtime::warp (c.x, c.N, c.sr, [&] (int t) { return juce::jmax (0.0, t + disp (t)); }, [&] (int t) { return S * c.amt[(size_t) t]; });
        }
        else
        {
            y.resize (c.N);
            for (int i = 0; i < c.N; ++i) { const double p = juce::jmax (0.0, i + disp (i)); const int a = (int) p; const float f = (float) (p - a); const size_t b = (size_t) juce::jmin (c.N - 1, a + 1); y.L[(size_t) i] = c.x.L[(size_t) a] + f * (c.x.L[b] - c.x.L[(size_t) a]); y.R[(size_t) i] = c.x.R[(size_t) a] + f * (c.x.R[b] - c.x.R[(size_t) a]); }
        }
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f); auto o = insertOf (c, std::move (y), 1.0f); for (auto& w : o.w) w = juce::jmin (1.0f, w * 8.0f); return o;
    }

    FxOut aura (const Ctx& c)
    {
        const int md = c.mode(); const float blur = c.k ("blur"), tone = c.k ("tone"), space = c.k ("space"); const auto in = sendIn (c); juce::Random r (31);
        // nube de trozos largos de tu voz, muy solapados, algunos al reves: se pierde la palabra y queda el color
        const int hop = c.ms (11), tailS = c.ms (500); Stereo cloud; cloud.resize (c.N + tailS); const double spread = (0.04 + 0.5 * blur) * c.sr;
        for (int t = 0; t < c.N + tailS / 2; t += hop)
        {
            const int L = c.ms (140 + 220 * blur + 90 * r.nextFloat()), src = (int) (t - spread * r.nextFloat()) - L / 2; const bool rev = r.nextFloat() < 0.3f; const float p = r.nextFloat() * 1.6f - 0.8f, gl = std::sqrt (0.5f * (1 - p)), gr = std::sqrt (0.5f * (1 + p)); const double det = std::exp2 ((r.nextDouble() - 0.5) * 0.16 / 12.0 * 2);
            if (src + L < 0 || src >= c.N) continue;
            for (int i = 0; i < L; ++i) { const int o = t - L / 2 + i; if (o < 0 || o >= cloud.size()) continue; const double q = src + (rev ? L - 1 - i : i * det); const int a = (int) std::floor (q); if (a < 0 || a + 1 >= c.N) continue; const float f = (float) (q - a), m = 0.5f * ((in.L[(size_t) a] + in.R[(size_t) a]) * (1 - f) + (in.L[(size_t) a + 1] + in.R[(size_t) a + 1]) * f), w = 0.5f - 0.5f * (float) std::cos (twoPi * i / L); cloud.L[(size_t) o] += m * w * gl; cloud.R[(size_t) o] += m * w * gr; }
        }
        filterSt (cloud, true, md == 1 ? 110 : 200, 0.7, c.sr); filterSt (cloud, false, (md == 1 ? 1300.0 : md == 2 ? 5200.0 : 2800.0) * std::pow (3.0, tone), 0.7, c.sr);
        if (md == 2) { Stereo hi (cloud); filterSt (hi, true, 1800, 0.7, c.sr); const float lv = juce::jmax (1e-5f, loudest (hi)); for (auto* ch : { &hi.L, &hi.R }) for (auto& v : *ch) { const float q = std::tanh (v / lv); v = q * q * lv; } filterSt (hi, true, 3500, 0.7, c.sr); mixIn (cloud, hi, 0, 0.9f); }
        chorusSt (cloud, c.sr, md == 1 ? 5.0 : 3.0, 0.27); const double rt = 0.8 + 3.2 * space; auto v = verb (cloud, juce::jmin (c.maxTail - tailS, (int) (rt * c.sr)), c.sr, sizeForDecay (rt), 0.75f - 0.5f * tone, 0.0f); mixIn (cloud, v, 0, 0.5f + space);
        levelTo (cloud, activeRms (in, 0, c.N) * 0.95f * c.k ("amt")); FxOut o; o.add = std::move (cloud); return o;
    }

    FxOut shiftFx (const Ctx& c)
    {
        const int md = c.mode();
        if (md == 0)
        {
            static const int pent[] = { 0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24 }; const int top = c.idx ("range") == 0 ? 5 : 10; const double Db = divBeats (c.idx ("rate")), form = std::round (c.val ("form")); Smooth s; s.set (3.0 + 70.0 * c.k ("glide"), c.sr); Vec st ((size_t) c.N);
            for (int i = 0; i < c.N; ++i) st[(size_t) i] = s ((float) pent[juce::jlimit (0, 10, juce::roundToInt (0.01f * (float) c.grid (wrap (c.beats (i) / Db, 16), 0) * (float) top))] * c.amt[(size_t) i]);
            auto y = shifted (c.x, c.sr, [&] (int t) { return (double) st[(size_t) t]; }, form); matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f); auto o = insertOf (c, std::move (y), 1.0f);
            for (int i = 0; i < c.N; ++i) o.w[(size_t) i] = rc (juce::jmax (std::abs (st[(size_t) i]) / 0.25f, (float) std::abs (form) * c.amt[(size_t) i])); return o;
        }
        if (md == 1)
        {
            static const int ch[5][3] = { { 3, 7, 12 }, { 4, 7, 12 }, { 5, 7, 12 }, { 3, 7, 10 }, { -12, 7, 12 } }; const int q = c.idx ("chord"); const float W = c.k ("width"); const double form = c.val ("form"); const auto in = sendIn (c); FxOut o; o.add.resize (c.N);
            for (int v = 0; v < 3; ++v) { const double st = ch[q][v]; auto y = shifted (in, c.sr, [&, st, v] (int t) { return st + 0.06 * std::sin (twoPi * (0.23 + 0.11 * v) * t / c.sr + v); }, form - 0.6 * (st > 0 ? 1 : -1)); const float p = (v == 0 ? -1.0f : v == 1 ? 1.0f : 0.0f) * W, gl = std::sqrt (0.5f * (1 - p)), gr = std::sqrt (0.5f * (1 + p)); for (auto& z : y.L) z *= gl; for (auto& z : y.R) z *= gr; mixIn (o.add, y, c.ms (6 + 5 * v), v == 2 ? 0.7f : 1.0f); }
            filterSt (o.add, true, 160, 0.7, c.sr); levelTo (o.add, activeRms (in, 0, c.N) * 1.1f * c.k ("amt")); return o;
        }
        // ALIEN: corre TODAS las frecuencias los mismos Hz (los armonicos dejan de ser armonicos)
        static const double A[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 }, B[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        struct AP { double a = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0; double operator() (double x) { const double y = a * a * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
        Stereo y; y.resize (c.N); const double hz = c.val ("hz"), dep = c.k ("depth"), R = slowBeats (c.idx ("rate"));
        for (int ch = 0; ch < 2; ++ch) { AP a[4], b[4]; for (int k = 0; k < 4; ++k) { a[k].a = A[k]; b[k].a = B[k]; } const auto& in = ch ? c.x.R : c.x.L; auto& d = ch ? y.R : y.L; double ph = 0, z = 0; for (int i = 0; i < c.N; ++i) { double re = in[(size_t) i], im = re; for (auto& q : a) re = q (re); for (auto& q : b) im = q (im); const double i2 = z; z = re; const double f = (hz * (1 - dep) + hz * dep * std::sin (twoPi * c.beats (i) / R)) * c.amt[(size_t) i]; ph += twoPi * f / c.sr; if (ph > twoPi) ph -= twoPi; if (ph < -twoPi) ph += twoPi; d[(size_t) i] = (float) (i2 * std::cos (ph) + im * std::sin (ph)); } }
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f); auto o = insertOf (c, std::move (y), 1.0f); for (auto& w : o.w) w = juce::jmin (1.0f, w * 6.0f); return o;
    }

    FxOut bend (const Ctx& c)
    {
        const int md = c.mode(); const double S = c.val ("semi"), T = juce::jmax (0.03, (double) c.k ("time")), pw = std::exp2 (3.0 * (c.k ("shape") - 0.5) * 1.3), form = std::round (c.val ("form")), R = slowBeats (c.idx ("rate")); Vec st ((size_t) c.N);
        for (int i = 0; i < c.N; ++i)
        {
            const double t = juce::jlimit (0.0, 1.0, (double) (i - c.z0) / c.n); double m;
            if (md == 0) m = std::pow (juce::jlimit (0.0, 1.0, (t - (1 - T)) / T), 1.5 * pw);                         // cae (o sube) al final
            else if (md == 1) m = std::pow (1.0 - juce::jmin (1.0, t / T), 1.5 * pw);                                  // entra resbalando hasta la nota
            else m = std::sin (twoPi * c.beats (i) / R) * juce::jmin (1.0, t / T);                                     // ondula; TIME = cuanto tarda en abrirse
            st[(size_t) i] = (float) (S * m * c.amt[(size_t) i]);
        }
        auto y = shifted (c.x, c.sr, [&] (int t) { return (double) st[(size_t) t]; }, form); matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f);
        auto o = insertOf (c, std::move (y), 1.0f); Smooth s; s.set (4, c.sr); for (int i = 0; i < c.N; ++i) o.w[(size_t) i] = s (rc (juce::jmax (std::abs (st[(size_t) i]) / 0.25f, (float) std::abs (form) * c.amt[(size_t) i]))); return o;
    }

    FxOut lift (const Ctx& c)
    {
        const int md = c.mode(); const double H = c.val ("semi"); const float br = c.k ("bright"), W = c.k ("width"), space = c.k ("space"); Vec e ((size_t) c.N, 0.0f); for (int i = c.z0; i < c.z0 + c.n; ++i) e[(size_t) i] = (float) (i - c.z0) / (float) c.n * c.amt[(size_t) i];
        Stereo base (c.x);
        if (md == 2)       // HYPE: las repeticiones se aceleran: 1/4, 1/8, 1/16, 1/32
        {
            Cells cells (c.x, c.z0, c.z0 + c.n); double t = 0; static const double ds[] = { 1, 0.5, 0.25, 0.125 }; int grab = -1, rep = 0, cur = -1;
            while (t < c.n - 64) { const int lv = juce::jlimit (0, 3, (int) (t / c.n * 4.0)), L = (int) (ds[lv] * c.beat), a = c.z0 + (int) t; if (lv != cur || grab < 0 || rep >= 4) { if (cells.energy (a, a + L) > 0.06f * c.rms) { grab = a; rep = 0; } cur = lv; } if (grab >= 0) cells.play (a, L, grab, L, c.ms (3), {}); ++rep; t += ds[lv] * c.beat; }
            auto q = cells.finish (c.amt, 1.0f); for (int i = 0; i < c.N; ++i) { const float w = cells.cover[(size_t) i]; base.L[(size_t) i] += (q.fx.L[(size_t) i] - base.L[(size_t) i]) * w; base.R[(size_t) i] += (q.fx.R[(size_t) i] - base.R[(size_t) i]) * w; }
        }
        Stereo y; y.resize (c.N);
        if (md == 1)       // SHEPARD: capas que suben y se relevan: parece que nunca deja de subir
            for (int k = -1; k <= 1; ++k) { const double turns = juce::jmax (1.0, std::round (c.n / c.beat / 4.0)); auto pos = [&, k] (int t) { const double p = juce::jlimit (0.0, 1.0, (double) (t - c.z0) / c.n) * turns; return (double) k + (p - std::floor (p)); }; auto v = shifted (base, c.sr, [&] (int t) { return H * pos (t); }); Smooth s; s.set (12, c.sr); for (int i = 0; i < c.N; ++i) { const double q = pos (i) - 0.0; const float g = s ((float) std::pow (std::cos (pi * juce::jlimit (-1.0, 1.0, q * 0.5 - 0.25 + 0.0) * 0.66), 2.0) * (k == 1 ? (float) (1.0 - (q - 1.0)) : k == -1 ? (float) (q + 1.0) : 1.0f)); y.L[(size_t) i] += v.L[(size_t) i] * g * 0.7f; y.R[(size_t) i] += v.R[(size_t) i] * g * 0.7f; } }
        else { y = shifted (base, c.sr, [&] (int t) { return H * e[(size_t) t]; }); if (md == 0) { auto up = shifted (base, c.sr, [&] (int t) { return 12.0 + H * e[(size_t) t]; }); for (int i = 0; i < c.N; ++i) { y.L[(size_t) i] += up.L[(size_t) i] * 0.7f * e[(size_t) i]; y.R[(size_t) i] += up.R[(size_t) i] * 0.7f * e[(size_t) i]; } } }
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.5f, 2.0f); Svf f[2], a[2]; const int dl = c.ms (13);
        Stereo z (y); for (int i = 0; i < c.N; ++i) { const float q = e[(size_t) i]; if ((i & 7) == 0) for (int ch = 0; ch < 2; ++ch) { f[ch].set (40 * std::exp2 (4.6 * q * br), 0.75, c.sr); a[ch].set (3500, 0.7, c.sr); } const float m = 0.5f * (y.L[(size_t) i] + y.R[(size_t) i]), d = i >= dl ? 0.5f * (y.L[(size_t) (i - dl)] + y.R[(size_t) (i - dl)]) : 0.0f, sd = 0.6f * W * q * d; float l = y.L[(size_t) i] + sd, r = y.R[(size_t) i] - sd; juce::ignoreUnused (m); f[0].tick (l); f[1].tick (r); l = (float) f[0].hp; r = (float) f[1].hp; a[0].tick (l); a[1].tick (r); z.L[(size_t) i] = l + 1.6f * br * q * (float) a[0].hp; z.R[(size_t) i] = r + 1.6f * br * q * (float) a[1].hp; }
        FxOut o; Stereo send (z); for (int i = 0; i < c.N; ++i) { const float g = e[(size_t) i] * e[(size_t) i]; send.L[(size_t) i] *= g; send.R[(size_t) i] *= g; } const double rt = 0.8 + 4 * space; o.add = verb (send, juce::jmin (c.maxTail, (int) (rt * c.sr)), c.sr, sizeForDecay (rt), 0.15f, 8.0f, 300.0); gain (o.add, 2.0f * space);
        o.fx = std::move (z); o.w.assign ((size_t) c.N, 0.0f); for (int i = c.z0; i < c.z0 + c.n; ++i) o.w[(size_t) i] = juce::jmin (1.0f, c.amt[(size_t) i] * c.k ("amt") * (md == 0 ? juce::jmin (1.0f, 12.0f * e[(size_t) i]) : 1.0f)); return o;
    }

    FxOut halo (const Ctx& c)
    {
        static const double up3[3][3] = { { 12, 12, 7 }, { 7, 12, 5 }, { 24, 5, 7 } }; const int md = juce::jlimit (0, 2, c.mode()); const float glow = c.k ("glow"), tone = c.k ("tone"); const double rt = c.val ("decay"); const auto in = sendIn (c); const int tail = juce::jmin (c.maxTail, (int) (rt * 1.3 * c.sr));
        // la luz nace de la propia reverb: cada generacion vuelve a entrar mas aguda y mas tarde
        auto gen = verb (in, tail, c.sr, sizeForDecay (rt), 0.5f - 0.4f * tone, 60.0f, 300.0); Stereo all (gen); gain (all, 0.45f);
        for (int k = 0; k < 3; ++k) { const double st = up3[md][k]; auto up = pitchtime::warp (gen, gen.size(), c.sr, [] (int t) { return (double) t; }, [st] (int) { return st; }, 0, pitchtime::Mode::music); filterSt (up, true, 420.0 + 250.0 * k, 0.7, c.sr); filterSt (up, false, 7000 + 8000 * tone, 0.7, c.sr); Stereo late; mixIn (late, up, c.ms (70.0 * (k + 1)), 1.0f); late.resize (gen.size()); late.L.resize ((size_t) gen.size()); late.R.resize ((size_t) gen.size()); gen = verb (late, 0, c.sr, sizeForDecay (rt * 0.85), 0.3f - 0.25f * tone, 0.0f, 420.0); levelTo (gen, loudest (all)); mixIn (all, gen, 0, glow * (k == 0 ? 1.2f : k == 1 ? 0.8f : 0.4f)); }
        chorusSt (all, c.sr, 2.8, 0.17); levelTo (all, activeRms (in, 0, c.N) * 0.95f * c.k ("amt")); FxOut o; o.add = std::move (all); return o;
    }

    FxOut spaceFx (const Ctx& c)
    {
        const int md = c.mode(); const float size = c.k ("size"), tone = c.k ("tone"), K = c.k ("amt"); const double R = slowBeats (c.idx ("rate")); FxOut o; Stereo y; y.resize (c.N); Vec m ((size_t) c.N); for (int i = 0; i < c.N; ++i) m[(size_t) i] = 0.5f * (c.x.L[(size_t) i] + c.x.R[(size_t) i]);
        if (md == 0)       // WIDE: dos versiones de tu voz que no se parecen entre si; en mono vuelve a ser tu voz
        {
            Vec d (m); for (double t : { 5.1, 8.7, 13.9, 21.3 }) { const int D = c.ms (t * (0.6 + 0.9 * size)); Vec z ((size_t) D, 0.0f); int p = 0; for (auto& v : d) { const float q = z[(size_t) p], w = v + 0.6f * q; z[(size_t) p] = w; v = q - 0.6f * w; if (++p >= D) p = 0; } }
            Svf hp; hp.set (190, 0.7, c.sr); for (int i = 0; i < c.N; ++i) { hp.tick (d[(size_t) i]); const float s = (float) hp.hp * (0.55f + 0.5f * size) * (0.85f + 0.15f * (float) std::sin (twoPi * c.beats (i) / R)); y.L[(size_t) i] = c.x.L[(size_t) i] + s; y.R[(size_t) i] = c.x.R[(size_t) i] - s; }
        }
        else if (md == 1)  // ORBIT: gira alrededor de tu cabeza: diferencia de tiempo, de nivel y sombra entre los oidos
        {
            Svf sh[2]; auto rd = [&] (double p) { const int a = (int) std::floor (p); if (a < 0 || a + 1 >= c.N) return 0.0f; const float f = (float) (p - a); return m[(size_t) a] + f * (m[(size_t) a + 1] - m[(size_t) a]); };
            for (int i = 0; i < c.N; ++i) { const double th = twoPi * c.beats (i) / R, s = std::sin (th), back = 0.5 - 0.5 * std::cos (th); if ((i & 7) == 0) { sh[0].set (17000 * std::exp2 (-3.2 * (juce::jmax (0.0, s) + 0.35 * back)), 0.7, c.sr); sh[1].set (17000 * std::exp2 (-3.2 * (juce::jmax (0.0, -s) + 0.35 * back)), 0.7, c.sr); } const double itd = 0.00065 * c.sr; sh[0].tick (rd (i - itd * (1 + s))); sh[1].tick (rd (i - itd * (1 - s))); const double far = 1.0 - 0.25 * back; y.L[(size_t) i] = (float) (sh[0].lp * far * (1 - 0.55 * juce::jmax (0.0, s)) * 1.15); y.R[(size_t) i] = (float) (sh[1].lp * far * (1 - 0.55 * juce::jmax (0.0, -s)) * 1.15); }
        }
        else               // FAR: se aleja: menos directo, menos brillo, mas lugar
        { Svf f; for (int i = 0; i < c.N; ++i) { const float a = c.amt[(size_t) i] * K * size; if ((i & 7) == 0) f.set (17000 * std::exp2 (-3.3 * a), 0.7, c.sr); f.tick (m[(size_t) i]); y.L[(size_t) i] = y.R[(size_t) i] = (float) f.lp * (1.0f - 0.72f * a); } }
        const auto in = sendIn (c, K); const double rt = (md == 2 ? 1.6 : 0.5) + (md == 2 ? 5.0 : 2.2) * size; o.add = verb (in, juce::jmin (c.maxTail, (int) (rt * 1.1 * c.sr)), c.sr, sizeForDecay (rt), 0.8f - 0.65f * tone, md == 2 ? 70.0f : 18.0f); levelTo (o.add, activeRms (in, 0, c.N) * (md == 2 ? 0.95f : 0.42f) * (0.4f + 0.6f * size));
        const float k = md == 2 ? 1.0f : K; o.fx = std::move (y); o.w.resize ((size_t) c.N); for (int i = 0; i < c.N; ++i) o.w[(size_t) i] = md == 2 ? juce::jmin (1.0f, 5.0f * c.amt[(size_t) i]) : c.amt[(size_t) i] * k; return o;
    }

    FxOut demonFx (const Ctx& c)
    {
        const bool hell = c.mode() == 2; const double S = std::round (c.val ("semi")); const float rage = c.k ("rage"), growl = c.k ("growl"), space = c.k ("space"); auto y = shifted (c.x, c.sr, [S] (int) { return S; }, hell ? -6.0 : -4.0);
        if (hell) { mixIn (y, shifted (c.x, c.sr, [S] (int) { return S - 12.0; }, -5.0), 0, 0.9f); mixIn (y, shifted (c.x, c.sr, [S] (int) { return S + 0.35; }, 2.0), c.ms (14), 0.4f); }
        // grunido: la garganta vibra entre 28 y 60 Hz, nunca igual
        juce::Random r (66); double ph = 0, f = 38, tf = 38; for (int i = 0; i < c.N; ++i) { if ((i % c.ms (35)) == 0) tf = 28 + 32 * r.nextDouble(); f += (tf - f) * 0.0006; ph += twoPi * f / c.sr; if (ph > twoPi) ph -= twoPi; const float g = 1.0f - growl * (0.5f + 0.5f * (float) std::tanh (2.5 * std::sin (ph))); y.L[(size_t) i] *= g; y.R[(size_t) i] *= g; }
        filterSt (y, true, 55, 0.7, c.sr); drive (y, (0.8f + 9.0f * rage * rage) / (c.rms * 2.0f), 0.15f); iir (y, IC::makePeakFilter (c.sr, 1500, 0.9, dbg (4.0f * rage))); iir (y, IC::makeLowShelf (c.sr, 160, 0.7, dbg (4.0f))); filterSt (y, false, 3600 + 3800 * rage, 0.7, c.sr); filterSt (y, false, 7500, 0.7, c.sr);
        matchLevel (y, c.x, c.z0, c.z0 + c.n, 0.1f, 12.0f); FxOut o; Stereo s (y); for (int i = 0; i < c.N; ++i) { const float g = c.amt[(size_t) i] * rc ((float) juce::jmin (i, c.N - 1 - i) / (float) c.ms (4)); s.L[(size_t) i] *= g; s.R[(size_t) i] *= g; }
        const double rt = 0.5 + 4 * space; o = insertOf (c, std::move (y), 1.0f); o.add = verb (s, juce::jmin (c.maxTail, (int) (rt * c.sr)), c.sr, sizeForDecay (rt), 0.85f, 20.0f, 90.0); gain (o.add, 1.6f * space); return o;
    }

    //==========================================================================
    // Efectos clasicos (y presets de la libreria) como un modulo mas de la cadena
    FxOut classicFx (const Ctx& c)
    {
        static const juce::StringArray inserts { "stutter", "pitch", "tape", "phone", "glitch", "eq", "filter", "distort" };
        const bool ins = inserts.contains (c.id), zone = zoneOnly (c.id) || (! isNew (c.l) && (c.id == "stutter" || c.id == "pitch")), moves = c.id == "eq" || c.id == "filter" || c.id == "distort";
        const int a = zone ? c.z0 : 0, pad = c.id == "harmony" || c.id == "doubler" || c.id == "demon" ? c.ms (60) : 0, len = (zone ? c.n : c.N) + pad; FxOut o; float diff = 0; for (int i = 0; i < c.N; i += 3) diff = juce::jmax (diff, std::abs (c.x.L[(size_t) i] - c.x.R[(size_t) i]));
        const bool st = ins && diff > 1e-5f; juce::AudioBuffer<float> m (1, len); Result r[2];
        for (int ch = 0; ch < (st ? 2 : 1); ++ch)
        {
            auto* d = m.getWritePointer (0); const int f = c.ms (4);
            for (int i = len - pad; i < len; ++i) d[i] = 0.0f;
            for (int i = 0; i < len - pad; ++i) { const size_t q = (size_t) (a + i); d[i] = st ? (ch ? c.x.R[q] : c.x.L[q]) : 0.5f * (c.x.L[q] + c.x.R[q]); if (! ins) d[i] *= c.amt[q] * rc ((float) juce::jmin (i, len - pad - 1 - i) / (float) f); }
            FxLayer one (c.l); one.curve = {}; if (c.id == "revverb") one.values["room"] = (float) c.room; renderClassic (m, { one }, c.sr, c.bpm, r[ch], ins && moves ? c.amt.data() + a : nullptr);
        }
        if (! ins)
        {
            o.add.resize (r[0].wet.getNumSamples()); o.addAt = a + (int) r[0].wetOffset;
            for (int i = 0; i < o.add.size(); ++i) { o.add.L[(size_t) i] = r[0].wet.getSample (0, i); o.add.R[(size_t) i] = r[0].wet.getSample (1, i); }
            return o;
        }
        o.fx = c.x; o.w.assign ((size_t) c.N, 0.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& q = r[st ? ch : 0]; auto& d = ch ? o.fx.R : o.fx.L;
            for (int i = 0; i < len; ++i) { const int j = i - (int) q.wetOffset; d[(size_t) (a + i)] = d[(size_t) (a + i)] * q.dryGain[(size_t) i] + (j >= 0 && j < q.wet.getNumSamples() ? q.wet.getSample (ch, j) : 0.0f); }
        }
        for (int i = a; i < a + len; ++i) o.w[(size_t) i] = moves ? juce::jmin (1.0f, 4.0f * c.amt[(size_t) i]) : c.amt[(size_t) i];
        return o;
    }

    FxOut run (const Ctx& c)
    {
        if (isNew (c.l) && c.id == "demon" && c.mode() > 0) return demonFx (c);
        if (! isNew (c.l) || classic (c.id)) return classicFx (c);
        if (c.id == "deepvox") return deepvox (c);
        if (c.id == "highvox") return highvox (c);
        if (c.id == "chop")    return chop (c);
        if (c.id == "hall")    return hall (c);
        if (c.id == "gate")    return gateFx (c);
        if (c.id == "pan")     return panFx (c);
        if (c.id == "warp")    return warpFx (c);
        if (c.id == "aura")    return aura (c);
        if (c.id == "shift")   return shiftFx (c);
        if (c.id == "bend")    return bend (c);
        if (c.id == "lift")    return lift (c);
        if (c.id == "halo")    return halo (c);
        if (c.id == "space")   return spaceFx (c);
        if (c.id == "stutter") return stutter (c);
        if (c.id == "rhythm")  return rhythm (c);
        if (c.id == "pitch")   return pitch (c);
        if (c.id == "funky")   return funky (c);
        if (c.id == "riser")   return riser (c);
        if (c.id == "freeze")  return freeze (c);
        if (c.id == "angel")   return angel (c);
        if (c.id == "slice")   return slice (c);
        if (c.id == "abyss")   return abyss (c);
        if (c.id == "twin")    return twin (c);
        if (c.id == "trail")   return trail (c);
        if (c.id == "tremolo") return tremolo (c);
        if (c.id == "revtrem") return revTremolo (c);
        if (c.id == "stretch") return stretch (c);
        return sequencer (c);
    }
}

//==============================================================================
// LA CADENA
//==============================================================================
void renderChain (const Source& src, const std::vector<FxLayer>& layers, Result& out)
{
    const int n = src.audio.getNumSamples(); const double sr = src.sr;
    out.wet.setSize (2, 0); out.wetOffset = 0; out.dryGain.assign ((size_t) juce::jmax (0, n), 1.0f);
    if (n <= 0 || sr <= 0) return;
    const double bpm = src.bpm > 20 ? src.bpm : 120.0, beat = 60.0 / bpm * sr;
    const int edge = juce::jmin (n / 4, juce::jmax (8, (int) (0.004 * sr)));
    const int pre = (int) std::ceil (4.0 * beat) + edge, maxTail = (int) (12.0 * sr), total = pre + n + maxTail;

    // negras desde el tiempo 1 de la rejilla. Una palabra suelta que no cae en la rejilla manda ella: el ritmo cuenta desde su inicio.
    double b0 = (double) (src.start - src.gridOffset) / beat;
    { const double q = std::round (b0 * 4.0) / 4.0; if (std::abs (q - b0) * beat < 0.012 * sr) b0 = q; else if (n < 3.5 * beat) b0 = 0.0; }

    Vec dl ((size_t) n), dr ((size_t) n);
    { auto* m = src.audio.getReadPointer (0); auto* s = src.audio.getNumChannels() > 1 ? src.audio.getReadPointer (1) : nullptr; for (int i = 0; i < n; ++i) { const float q = s != nullptr ? s[i] : 0.0f; dl[(size_t) i] = m[i] + q; dr[(size_t) i] = m[i] - q; } }
    // estado de la cadena: lo que ya produjeron los efectos, cuanto queda de la voz en vivo intacta, y el tramo usado
    struct State { Stereo acc; Vec dry; int u0, u1; };
    State main { {}, out.dryGain, pre, pre + n }; main.acc.resize (total);

    auto step = [&] (State& state, const FxLayer& l)
    {
        if (isOff (l)) return;
        const float wet = meta::wet (l);
        if (wet <= 0.0001f) return;
        State before; if (wet < 0.9999f) before = state;
        auto& acc = state.acc; auto& dry = state.dry; int& u0 = state.u0; int& u1 = state.u1;
        Stereo x; const int N = u1 - u0, z0 = pre - u0;
        x.L.assign (acc.L.begin() + u0, acc.L.begin() + u1); x.R.assign (acc.R.begin() + u0, acc.R.begin() + u1);
        // Si un efecto anterior dejo cola mas alla de la zona, la voz entra con fundido en ese borde: si no, se cortaria de golpe
        // dentro del efecto y ese corte se oiria (en cada eco de un delay, por ejemplo).
        const bool across = ! zoneOnly (idOf (l)), tailIn = across && u0 < pre, tailOut = across && u1 > pre + n;
        auto ramp = [n, edge] (int z, bool start, bool end) { float e = 1.0f; if (z >= 0 && z < n) { if (start) e = juce::jmin (e, (float) z / (float) edge); if (end) e = juce::jmin (e, (float) (n - 1 - z) / (float) edge); } return e; };
        for (int i = 0; i < n; ++i) { const float q = dry[(size_t) i] * ramp (i, tailIn, tailOut); x.L[(size_t) (z0 + i)] += dl[(size_t) i] * q; x.R[(size_t) (z0 + i)] += dr[(size_t) i] * q; }
        Vec amt ((size_t) N, 1.0f);
        if (! l.curve.empty())
        {
            Smooth s; s.set (1.5, sr);        // los saltos de la curva duran ~5 ms: golpe seco pero sin click
            for (int i = 0; i < N; ++i) amt[(size_t) i] = s (l.curve.eval (juce::jlimit (0.0f, 1.0f, (float) (i - z0) / (float) n)));
        }
        const auto sp = spec (l); const auto id = idOf (l);
        const float rms = juce::jmax (1e-4f, activeRms (x, z0, z0 + n));
        Ctx c { l, sp, id, sr, bpm, beat, b0, z0, n, N, x, amt, rms, juce::jmax (0, juce::jmin (maxTail, total - u1)), edge, (double) src.start / sr };
        auto o = run (c);

        float og = 1.0f, mix = 1.0f, keepDry = 1.0f;
        if (auto* q = c.find ("out")) if (l.values.count ("out")) og = juce::Decibels::decibelsToGain (q->value (c.k ("out")));
        if (id.isNotEmpty() && c.find ("mix") != nullptr) mix = c.k ("mix");
        if (c.find ("dry") != nullptr) keepDry = c.k ("dry");

        const bool has = ! o.w.empty();
        for (int i = 0; i < N; ++i)
        {
            const int z = i - z0; const float raw = has ? juce::jlimit (0.0f, 1.0f, o.w[(size_t) i]) * mix : 0.0f, am = amt[(size_t) i];
            const bool inZone = z >= 0 && z < n;
            // en los bordes la voz procesada se cruza con la voz en vivo que sigue afuera; las colas que cruzan el borde, no
            auto kdAt = [&] (float e) { return 1.0f - (1.0f - keepDry) * am * e; };
            auto gAt = [&] (float e) { return 1.0f + (og - 1.0f) * e; };
            // con OUTPUT distinto de 0 dB tambien cambia el nivel de la voz que queda
            auto baseAt = [&] (float e) { return (1.0f - raw * e) * kdAt (e) * (has ? 1.0f + (gAt (e) - 1.0f) * (o.add.size() > 0 ? 0.0f : 1.0f) : 1.0f); };
            const float e = ramp (z, ! tailIn, ! tailOut), base = baseAt (e), g = raw * e * kdAt (e) * gAt (e);
            auto& al = acc.L[(size_t) (u0 + i)]; auto& ar = acc.R[(size_t) (u0 + i)];
            al *= base; ar *= base;
            if (g > 0) { al += o.fx.L[(size_t) i] * g; ar += o.fx.R[(size_t) i] * g; }
            if (inZone) dry[(size_t) z] *= baseAt (ramp (z, true, true));
        }
        if (o.add.size() > 0)
        {
            const int at = u0 + o.addAt, len = juce::jmin (o.add.size(), total - at), fo = (int) (0.02 * sr);
            for (int i = juce::jmax (0, -at); i < len; ++i)
            {
                const float g = og * mix * rc ((float) (len - i) / (float) fo);
                acc.L[(size_t) (at + i)] += o.add.L[(size_t) i] * g; acc.R[(size_t) (at + i)] += o.add.R[(size_t) i] * g;
            }
            u0 = juce::jmax (0, juce::jmin (u0, at)); u1 = juce::jmax (u1, at + len);
        }
        // recorta lo que ya no se oye, para que el siguiente efecto no trabaje de mas
        float pk = 1e-5f; for (int i = u0; i < u1; i += 7) pk = juce::jmax (pk, std::abs (acc.L[(size_t) i]), std::abs (acc.R[(size_t) i]));
        const int was = u1; while (u1 > pre + n && std::abs (acc.L[(size_t) (u1 - 1)]) < pk * 0.0004f && std::abs (acc.R[(size_t) (u1 - 1)]) < pk * 0.0004f) --u1;
        for (int i = u1; i < was; ++i) acc.L[(size_t) i] = acc.R[(size_t) i] = 0;
        for (int i = u0; i < u1; ++i) if (! std::isfinite (acc.L[(size_t) i]) || ! std::isfinite (acc.R[(size_t) i])) acc.L[(size_t) i] = acc.R[(size_t) i] = 0;
        if (wet < 0.9999f)          // DRY/WET del efecto: cruza lo que entro con lo que salio, muestra a muestra
        {
            u0 = juce::jmin (u0, before.u0); u1 = juce::jmax (u1, before.u1);
            for (int i = u0; i < u1; ++i) { const auto q = (size_t) i; acc.L[q] = before.acc.L[q] + (acc.L[q] - before.acc.L[q]) * wet; acc.R[q] = before.acc.R[q] + (acc.R[q] - before.acc.R[q]) * wet; }
            for (size_t i = 0; i < (size_t) n; ++i) dry[i] = before.dry[i] + (dry[i] - before.dry[i]) * wet;
        }
    };

    for (size_t k = 0; k < layers.size();)
    {
        if (meta::lane (layers[k]) == 0) { step (main, layers[k]); ++k; continue; }
        // BLOQUE EN PARALELO: cada rama recibe lo mismo y corre sus efectos en serie; al final se promedian con
        // su nivel. Asi abrir ramas no sube el volumen, y una rama sin efectos activos es la voz tal como entro.
        size_t end = k; std::vector<int> lanes;
        for (; end < layers.size() && meta::lane (layers[end]) > 0; ++end) if (std::find (lanes.begin(), lanes.end(), meta::lane (layers[end])) == lanes.end()) lanes.push_back (meta::lane (layers[end]));
        State sum { {}, Vec ((size_t) n, 0.0f), main.u0, main.u1 }; sum.acc.resize (total); float level = 0;
        for (int ln : lanes)
        {
            State b = main; float g = 1.0f; bool first = true;
            for (size_t i = k; i < end; ++i) if (meta::lane (layers[i]) == ln) { if (first) { g = meta::laneGain (layers[i]); first = false; } step (b, layers[i]); }
            g /= (float) lanes.size(); level += g;
            for (int i = b.u0; i < b.u1; ++i) { sum.acc.L[(size_t) i] += b.acc.L[(size_t) i] * g; sum.acc.R[(size_t) i] += b.acc.R[(size_t) i] * g; }
            for (size_t i = 0; i < (size_t) n; ++i) sum.dry[i] += b.dry[i] * g;
            sum.u0 = juce::jmin (sum.u0, b.u0); sum.u1 = juce::jmax (sum.u1, b.u1);
        }
        for (int i = 0; i < n; ++i)
        {
            const auto q = (size_t) i;
            const float e = juce::jmin (1.0f, (float) juce::jmin (i, n - 1 - i) / (float) edge);
            float d = sum.dry[q] + (1.0f - level) * (1.0f - e) * main.dry[q];          // en los bordes vuelve a la voz en vivo, sin escalon
            if (d > 1.0f) { sum.acc.L[(size_t) pre + q] += dl[q] * (d - 1.0f); sum.acc.R[(size_t) pre + q] += dr[q] * (d - 1.0f); d = 1.0f; }
            sum.dry[q] = d;
        }
        main = std::move (sum); k = end;
    }

    const int u0 = main.u0, u1 = main.u1;
    out.dryGain = std::move (main.dry);
    out.wet.setSize (2, u1 - u0);
    out.wet.copyFrom (0, 0, main.acc.L.data() + u0, u1 - u0); out.wet.copyFrom (1, 0, main.acc.R.data() + u0, u1 - u0);
    out.wetOffset = u0 - pre;
}
}
