#include "Macros.h"
#include "LayerMeta.h"

float MacroTarget::at (float m) const
{
    m = juce::jlimit (0.0f, 1.0f, m);
    const float t = shape.empty() ? m : shape.eval (m);
    return juce::jlimit (0.0f, 1.0f, lo + (hi - lo) * t);
}

namespace macros
{
void apply (const MacroKnob& m, std::vector<FxLayer>& layers)
{
    for (auto& t : m.targets)
    {
        const int i = meta::indexOf (layers, t.uid);
        if (i < 0) continue;
        const float v = t.at (m.value);
        if (t.param == "wet") meta::setWet (layers[(size_t) i], v);
        else if (t.param == "lanegain") meta::setLaneGain (layers, i, v * 2.0f);
        else layers[(size_t) i].values[t.param] = v;
    }
}

bool assign (MacroKnob& m, int uid, const juce::String& param, float lo, float hi)
{
    if (uid <= 0 || param.isEmpty() || (meta::isMeta (param) && param != "wet" && param != "lanegain")) return false;
    lo = juce::jlimit (0.0f, 1.0f, lo); hi = juce::jlimit (0.0f, 1.0f, hi);
    for (auto& t : m.targets) if (t.uid == uid && t.param == param) { t.lo = lo; t.hi = hi; return true; }
    if ((int) m.targets.size() >= maxTargets) return false;
    MacroTarget t; t.uid = uid; t.param = param; t.lo = lo; t.hi = hi;
    m.targets.push_back (t); return true;
}

void unassign (MacroKnob& m, int uid, const juce::String& param)
{
    m.targets.erase (std::remove_if (m.targets.begin(), m.targets.end(), [&] (auto& t) { return t.uid == uid && t.param == param; }), m.targets.end());
}

void prune (MacroList& ms, const std::vector<FxLayer>& layers)
{
    for (auto& m : ms) m.targets.erase (std::remove_if (m.targets.begin(), m.targets.end(), [&] (auto& t) { return meta::indexOf (layers, t.uid) < 0; }), m.targets.end());
}

juce::ValueTree toValueTree (const MacroList& ms)
{
    juce::ValueTree t ("Macros");
    for (auto& m : ms)
    {
        juce::ValueTree mt ("Macro");
        mt.setProperty ("name", m.name, nullptr); mt.setProperty ("value", m.value, nullptr);
        for (auto& x : m.targets)
        {
            juce::ValueTree xt ("Target");
            xt.setProperty ("uid", x.uid, nullptr); xt.setProperty ("param", x.param, nullptr);
            xt.setProperty ("lo", x.lo, nullptr); xt.setProperty ("hi", x.hi, nullptr);
            if (! x.shape.empty()) xt.setProperty ("shape", x.shape.toString(), nullptr);
            mt.appendChild (xt, nullptr);
        }
        t.appendChild (mt, nullptr);
    }
    return t;
}

MacroList fromValueTree (const juce::ValueTree& t)
{
    MacroList out;
    auto num = [] (const juce::ValueTree& v, const char* k, float d) { const float x = (float) v.getProperty (k, d); return std::isfinite (x) ? juce::jlimit (0.0f, 1.0f, x) : d; };
    for (auto mt : t)
    {
        if (! mt.hasType ("Macro") || (int) out.size() >= maxMacros) continue;
        MacroKnob m; m.name = mt.getProperty ("name").toString(); m.value = num (mt, "value", 0);
        for (auto xt : mt)
            if (xt.hasType ("Target") && assign (m, (int) xt.getProperty ("uid", 0), xt.getProperty ("param").toString(), num (xt, "lo", 0), num (xt, "hi", 1)))
                m.targets.back().shape = Curve::fromString (xt.getProperty ("shape").toString());
        out.push_back (std::move (m));
    }
    return out;
}
}
