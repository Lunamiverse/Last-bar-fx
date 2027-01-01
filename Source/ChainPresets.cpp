#include "ChainPresets.h"
#include "FxEngines.h"

namespace
{
    using V = std::initializer_list<std::pair<const char*, float>>;
    // valores por el numero que se ve en la perilla: "rate" = opcion, lo demas 0..1
    FxLayer mk (const char* id, int mode, V v, int curve = -1)
    {
        auto l = fx::makeCard (id); l.values["size"] = (float) mode;
        const auto sp = fx::spec (l);
        for (auto& [k, x] : v) { float y = x; for (auto& q : sp.knobs) if (q.id == k && ! q.choices.isEmpty()) y = fx::KnobSpec::forIndex ((int) x, q.choices.size()); l.values[k] = y; }
        if (curve >= 0) l.curve = Curve::make (curve, 8);
        return l;
    }
    std::vector<ChainPreset> factoryChains()
    {
        std::vector<ChainPreset> f;
        auto add = [&f] (const char* n, const char* g, const char* d, std::vector<FxLayer> l) { ChainPreset p; p.name = n; p.genre = g; p.description = d; p.layers = std::move (l); p.factory = true; f.push_back (std::move (p)); };
        add ("LAST WORD THROW", "REGGAETON", "La ultima palabra repite y se va en una sala.", { mk ("stutter", 0, { { "rate", 5 }, { "rep", 2 } }, Curve::buildUp), mk ("trail", 0, { { "amt", 0.6f } }), mk ("hall", 0, { { "amt", 0.5f } }, Curve::fadeIn) });
        add ("DEMBOW CHOP", "REGGAETON", "La voz cortada con el dembow, con eco corto.", { mk ("rhythm", 0, { { "pattern", 0 }, { "gate", 0.75f } }), mk ("trail", 0, { { "amt", 0.4f }, { "fb", 0.35f } }) });
        add ("TRAP GHOST", "TRAP", "Voz grave de sombra y reverb que tiembla.", { mk ("deepvox", 0, { { "amt", 0.7f } }), mk ("revtrem", 0, { { "mix", 0.55f }, { "rate", 5 } }) });
        add ("HALF TIME DEMON", "TRAP", "Demonio que entra de golpe a mitad de la zona.", { mk ("demon", 1, { { "mix", 0.9f } }, Curve::impact), mk ("abyss", 0, { { "amt", 0.45f } }) });
        add ("DROP BUILDER", "EDM", "Redoble, subida y corte antes del drop.", { mk ("stutter", 0, { { "rate", 5 }, { "rep", 6 }, { "amt", 1.0f } }, Curve::rise), mk ("riser", 0, { { "amt", 0.85f } }, Curve::buildUp) });
        add ("SIDECHAIN SKY", "EDM", "Octava brillante que respira con el bombo.", { mk ("lift", 0, { { "space", 0.45f } }), mk ("gate", 2, { { "amt", 0.8f } }) });
        add ("SILK DOUBLES", "R&B", "Dobles anchos y aire, sin tapar la voz.", { mk ("twin", 0, { { "amt", 0.6f } }), mk ("aura", 0, { { "amt", 0.5f } }) });
        add ("ANGEL CHOIR", "R&B", "Coro alto con cola larga que va creciendo.", { mk ("shift", 1, { { "chord", 1 } }, Curve::fadeIn), mk ("halo", 0, { { "amt", 0.6f } }) });
        add ("LOST TAPE", "LO-FI", "La voz se frena, se dobla y se aleja.", { mk ("warp", 0, { { "depth", 0.45f } }), mk ("bend", 0, { { "time", 0.3f } }), mk ("space", 0, { { "amt", 0.55f } }) });
        add ("CHOP SINGER", "POP", "La voz cortada canta una melodia, de lado a lado.", { mk ("chop", 0, { { "pattern", 2 } }), mk ("pan", 0, { { "width", 0.7f } }), mk ("hall", 0, { { "amt", 0.35f } }) });
        add ("GLITCH STORM", "EXPERIMENTAL", "Secuencia de cortes, loops y golpes de filtro.", { mk ("seq", 0, { { "pattern", 3 } }), mk ("tremolo", 2, { { "rate", 7 }, { "depth", 0.6f } }, Curve::buildUp) });
        return f;
    }
}

juce::StringArray ChainPreset::effects() const
{
    juce::StringArray a; for (auto& l : layers) { auto* c = l.presetKey.startsWith ("fx:") ? fx::findCard (l.presetKey.substring (3)) : nullptr; a.add (c != nullptr ? juce::String (c->name) : l.name); } return a;
}

ChainPresets::ChainPresets (juce::File f) : dir (std::move (f)) { reload(); }

void ChainPresets::reload()
{
    list = factoryChains();
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.inschain"))
        if (auto x = juce::XmlDocument::parse (f)) { auto p = fromTree (juce::ValueTree::fromXml (*x)); if (p.name.isNotEmpty() && ! p.layers.empty() && find ("c:" + p.name) == nullptr) list.push_back (std::move (p)); }
}

juce::StringArray ChainPresets::keys() const { juce::StringArray a; for (auto& p : list) a.add ("c:" + p.name); return a; }
const ChainPreset* ChainPresets::find (const juce::String& k) const { for (auto& p : list) if (k == "c:" + p.name) return &p; return nullptr; }

juce::ValueTree ChainPresets::toTree (const ChainPreset& p)
{
    juce::ValueTree t ("InsaneChain"); t.setProperty ("format", 1, nullptr); t.setProperty ("name", p.name, nullptr); t.setProperty ("genre", p.genre, nullptr); t.setProperty ("description", p.description, nullptr);
    t.setProperty ("tempoMult", p.tempoMult, nullptr); t.setProperty ("bpm", p.bpm, nullptr);
    for (auto& l : p.layers) t.appendChild (Timeline::layerToTree (l), nullptr);
    if (p.macros.isValid()) { juce::ValueTree m ("Macros"); m.appendChild (p.macros.createCopy(), nullptr); t.appendChild (m, nullptr); }
    return t;
}

ChainPreset ChainPresets::fromTree (const juce::ValueTree& t)
{
    ChainPreset p; if (! t.hasType ("InsaneChain")) return p;
    p.name = t.getProperty ("name").toString(); p.genre = t.getProperty ("genre").toString(); p.description = t.getProperty ("description").toString();
    const double m = t.getProperty ("tempoMult", 1.0); p.tempoMult = m == 0.5 || m == 2.0 ? m : 1.0; p.bpm = t.getProperty ("bpm", 0.0);
    for (auto c : t) { if (c.hasType ("Layer")) p.layers.push_back (Timeline::layerFromTree (c)); else if (c.hasType ("Macros")) p.macros = c.getChild (0).createCopy(); }
    return p;
}

juce::String ChainPresets::save (ChainPreset p, bool overwrite)
{
    p.name = p.name.trim().substring (0, 48); if (p.name.isEmpty() || p.layers.empty()) return {};
    p.factory = false; for (auto& l : p.layers) l.values.erase ("uid");
    const auto base = p.name; int k = 2;
    for (auto* e = find ("c:" + p.name); e != nullptr && (e->factory || ! overwrite); e = find ("c:" + p.name)) p.name = base + " " + juce::String (k++);
    if (! dir.createDirectory()) return {};
    auto x = toTree (p).createXml(); if (x == nullptr || ! x->writeTo (dir.getChildFile (juce::File::createLegalFileName (p.name) + ".inschain"))) return {};
    reload(); return "c:" + p.name;
}

bool ChainPresets::remove (const juce::String& key)
{
    auto* p = find (key); if (p == nullptr || p->factory) return false;
    const bool ok = dir.getChildFile (juce::File::createLegalFileName (p->name) + ".inschain").deleteFile(); reload(); return ok;
}
