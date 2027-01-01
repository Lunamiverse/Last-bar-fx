#include "History.h"
#include "FxEngines.h"
#include "LayerMeta.h"

namespace history
{
using Regions = std::vector<TimelineRegion>;

bool sameLayer (const FxLayer& a, const FxLayer& b) { return a.presetKey == b.presetKey && a.values == b.values && a.curve == b.curve && a.grid == b.grid; }
bool same (const TimelineRegion& a, const TimelineRegion& b)
{
    if (a.id != b.id || a.start != b.start || a.end != b.end || a.layers.size() != b.layers.size() || ! (a.macros == b.macros)) return false;
    for (size_t i = 0; i < a.layers.size(); ++i) if (! sameLayer (a.layers[i], b.layers[i])) return false;
    return true;
}
bool same (const Snap& s, const Regions& rs)
{
    if (s.regions.size() != rs.size()) return false;
    for (size_t i = 0; i < rs.size(); ++i) if (! same (s.regions[i].r, rs[i])) return false;
    return true;
}

static TimelineRegion bare (const TimelineRegion& r)
{
    TimelineRegion q; q.id = r.id; q.start = r.start; q.end = r.end; q.layers = r.layers; q.macros = r.macros; q.renderVersion = r.renderVersion; return q;
}
static bool sameAudio (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples()) return false;
    for (int c = 0; c < a.getNumChannels(); ++c) if (std::memcmp (a.getReadPointer (c), b.getReadPointer (c), sizeof (float) * (size_t) a.getNumSamples()) != 0) return false;
    return true;
}

Snap take (const Regions& rs, const Snap* prev)
{
    Snap s; s.timeMs = juce::Time::currentTimeMillis();
    for (auto& r : rs)
    {
        RegionSnap q { bare (r), nullptr };
        if (prev != nullptr) for (auto& p : prev->regions) if (p.r.id == r.id && p.audio != nullptr && sameAudio (*p.audio, r.source)) { q.audio = p.audio; break; }
        if (q.audio == nullptr) q.audio = std::make_shared<const juce::AudioBuffer<float>> (r.source);
        s.regions.push_back (std::move (q));
    }
    return s;
}
Regions view (const Snap& s) { Regions v; for (auto& q : s.regions) v.push_back (bare (q.r)); return v; }

static const TimelineRegion* find (const Regions& rs, int id) { for (auto& r : rs) if (r.id == id) return &r; return nullptr; }

static juce::String fxName (const FxLayer& l)
{
    if (l.presetKey.startsWith ("fx:")) { if (auto* c = fx::findCard (l.presetKey.substring (3))) return juce::String::fromUTF8 (c->name).toUpperCase(); return l.presetKey.substring (3).toUpperCase(); }
    return l.name.isNotEmpty() ? l.name.toUpperCase() : l.presetKey.fromFirstOccurrenceOf (":", false, false).toUpperCase();
}
static std::vector<int> order (const std::vector<FxLayer>& a, const std::vector<FxLayer>& other) { std::vector<int> o; for (auto& l : a) if (meta::indexOf (other, meta::uid (l)) >= 0) o.push_back (meta::uid (l)); return o; }

static void describeLayer (const FxLayer& a, const FxLayer& b, juce::StringArray& out)
{
    const auto name = fxName (b);
    if (a.presetKey != b.presetKey) { out.add (fxName (a) + " > " + name); return; }
    if (meta::bypassed (a) != meta::bypassed (b)) out.add (name + (meta::bypassed (b) ? " bypassed" : " back on"));
    const int ma = juce::roundToInt (meta::get (a, "size", 0)), mb = juce::roundToInt (meta::get (b, "size", 0));
    const auto sp = fx::spec (b);
    if (ma != mb) out.add (name + " mode" + (juce::isPositiveAndBelow (mb, sp.modes.size()) ? " " + sp.modes[mb] : juce::String()));
    for (auto& k : sp.knobs)
    {
        const float va = meta::get (a, k.id.toRawUTF8(), k.def), vb = meta::get (b, k.id.toRawUTF8(), k.def);
        if (std::abs (va - vb) > 1.0e-5f) out.add (name + " " + k.label + " " + k.text (va) + " > " + k.text (vb));
    }
    auto pc = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    if (meta::wet (a) != meta::wet (b)) out.add (name + " DRY/WET " + pc (meta::wet (a)) + " > " + pc (meta::wet (b)));
    if (meta::lane (a) != meta::lane (b)) out.add (name + (meta::lane (b) == 0 ? juce::String (" in series") : " to branch " + juce::String::charToString ((juce::juce_wchar) ('A' + meta::lane (b) - 1))));
    else if (meta::laneGain (a) != meta::laneGain (b)) out.add (name + " branch level " + pc (meta::laneGain (b)));
    if (! (a.curve == b.curve)) out.add (name + " curve");
    if (a.grid != b.grid) out.add (name + " pattern");
    int la = 0, lb = 0; for (auto& [k, v] : a.values) la += k.startsWith ("lk_") && v > 0.5f; for (auto& [k, v] : b.values) lb += k.startsWith ("lk_") && v > 0.5f;
    if (la != lb) out.add (name + (lb > la ? " locked" : " unlocked"));
}

static juce::String describeMacros (const MacroList& a, const MacroList& b)
{
    if (b.size() > a.size()) return b.back().name + " created";
    if (b.size() < a.size()) { for (size_t i = 0; i < a.size(); ++i) if (i >= b.size() || ! (a[i] == b[i])) return a[i].name + " deleted"; }
    auto pc = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    for (size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i)
    {
        const auto& x = a[i]; const auto& y = b[i]; if (x == y) continue;
        if (x.value != y.value) return y.name + " " + pc (x.value) + " > " + pc (y.value);
        if (x.name != y.name) return x.name + " renamed " + y.name;
        if (y.targets.size() > x.targets.size()) return y.name + " assigned";
        if (y.targets.size() < x.targets.size()) return y.name + " unassigned";
        return y.name + " range";
    }
    return "Macro";
}

juce::String describe (const Regions& before, const Regions& after)
{
    juce::StringArray c; int added = 0, removed = 0, moved = 0, resized = 0; juce::String addedFx;
    for (auto& r : after) if (find (before, r.id) == nullptr) { ++added; if (addedFx.isEmpty() && ! r.layers.empty()) addedFx = fxName (r.layers[0]); }
    for (auto& r : before) if (find (after, r.id) == nullptr) ++removed;
    if (added == 1) c.add (addedFx + " applied"); else if (added > 1) c.add (addedFx + " on " + juce::String (added) + " zones");
    if (removed == 1) c.add ("Zone removed"); else if (removed > 1) c.add (juce::String (removed) + " zones removed");
    for (auto& b : after)
    {
        auto* a = find (before, b.id); if (a == nullptr) continue;
        if (a->start != b.start || a->end != b.end) { if (a->end - a->start == b.end - b.start) ++moved; else ++resized; }
        for (size_t i = 0; i < b.layers.size(); ++i)
        {
            const int k = meta::indexOf (a->layers, meta::uid (b.layers[i]));
            if (k < 0) c.add (fxName (b.layers[i]) + " added"); else describeLayer (a->layers[(size_t) k], b.layers[i], c);
        }
        for (auto& l : a->layers) if (meta::indexOf (b.layers, meta::uid (l)) < 0) c.add (fxName (l) + " removed");
        if (order (a->layers, b.layers) != order (b.layers, a->layers)) c.add ("FX chain reordered");
        if (! (a->macros == b.macros)) c.insert (0, describeMacros (a->macros, b.macros));
    }
    if (moved > 0) c.add (moved == 1 ? juce::String ("Zone moved") : juce::String (moved) + " zones moved");
    if (resized > 0) c.add (resized == 1 ? juce::String ("Zone resized") : juce::String (resized) + " zones resized");
    if (c.isEmpty()) return {};
    return c.size() == 1 ? c[0] : c[0] + "  +" + juce::String (c.size() - 1);
}

bool revert (const Snap& S0, const Snap& S1, Regions& cur, std::vector<int>& needAudio)
{
    const auto before = view (S0), after = view (S1); bool did = false;
    auto curOf = [&cur] (int id) -> TimelineRegion* { for (auto& r : cur) if (r.id == id) return &r; return nullptr; };
    for (auto& r : after)
        if (find (before, r.id) == nullptr && curOf (r.id) != nullptr)
        { cur.erase (std::remove_if (cur.begin(), cur.end(), [&] (auto& q) { return q.id == r.id; }), cur.end()); did = true; }
    for (auto& q : S0.regions)
        if (find (after, q.r.id) == nullptr && curOf (q.r.id) == nullptr) { auto r = q.r; if (q.audio != nullptr) r.source = *q.audio; cur.push_back (std::move (r)); did = true; }
    for (auto& b : after)
    {
        auto* a = find (before, b.id); auto* c = curOf (b.id);
        if (a == nullptr || c == nullptr) continue;
        if ((a->start != b.start || a->end != b.end) && c->start == b.start && c->end == b.end) { c->start = a->start; c->end = a->end; needAudio.push_back (c->id); did = true; }
        if (! (a->macros == b.macros) && c->macros == b.macros) { c->macros = a->macros; did = true; }
        const auto oa = order (a->layers, b.layers), ob = order (b.layers, a->layers);
        if (oa != ob && order (c->layers, a->layers) == order (b.layers, c->layers))
        {
            std::stable_sort (c->layers.begin(), c->layers.end(), [&oa] (auto& x, auto& y)
            {
                auto at = [&oa] (const FxLayer& l) { return std::find (oa.begin(), oa.end(), meta::uid (l)) - oa.begin(); };
                return at (x) < at (y);
            });
            did = true;
        }
        for (auto& lb : b.layers)
        {
            const int u = meta::uid (lb), ia = meta::indexOf (a->layers, u), ic = meta::indexOf (c->layers, u);
            if (ic < 0) continue;
            if (ia < 0) { c->layers.erase (c->layers.begin() + ic); did = true; continue; }
            auto& la = a->layers[(size_t) ia]; auto& lc = c->layers[(size_t) ic];
            if (la.presetKey != lb.presetKey) { if (lc.presetKey == lb.presetKey) { lc = la; did = true; } continue; }
            std::map<juce::String, float> keys = la.values; keys.insert (lb.values.begin(), lb.values.end());
            auto peek = [] (const FxLayer& l, const juce::String& k, float& v) { auto it = l.values.find (k); if (it == l.values.end()) return false; v = it->second; return true; };
            for (auto& [k, unused] : keys)
            {
                float va = 0, vb = 0, vc = 0; const bool ha = peek (la, k, va), hb = peek (lb, k, vb), hc = peek (lc, k, vc);
                if (ha == hb && va == vb) continue;                  // ese paso no lo toco
                if (hc != hb || vc != vb) continue;                  // un cambio posterior ya lo movio: se respeta
                if (ha) lc.values[k] = va; else lc.values.erase (k);
                did = true;
            }
            if (! (la.curve == lb.curve) && lc.curve == lb.curve) { lc.curve = la.curve; did = true; }
            if (la.grid != lb.grid && lc.grid == lb.grid) { lc.grid = la.grid; did = true; }
        }
        for (size_t i = 0; i < a->layers.size(); ++i)
        {
            auto& la = a->layers[i]; const int u = meta::uid (la);
            if (meta::indexOf (b.layers, u) < 0 && meta::indexOf (c->layers, u) < 0) { c->layers.insert (c->layers.begin() + (std::ptrdiff_t) juce::jmin (i, c->layers.size()), la); did = true; }
        }
    }
    cur.erase (std::remove_if (cur.begin(), cur.end(), [] (auto& r) { return r.layers.empty(); }), cur.end());
    return did;
}
}
