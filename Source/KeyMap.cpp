#include "KeyMap.h"
#include "FxEngines.h"

const std::vector<KeyMap::Command>& KeyMap::commands()
{
    static const std::vector<Command> c {
        { "play", "Play / stop", "P" },            { "undo", "Undo", "command + Z" },                     { "redo", "Redo", "shift + command + Z" },
        { "copy", "Copy FX", "command + C" },             { "paste", "Paste FX", "command + V" },               { "duplicate", "Duplicate", "command + D" },
        { "delete", "Delete zone", "delete" },            { "all", "Select all", "command + A" },               { "invert", "Invert selection", "command + I" },
        { "none", "Clear selection", "escape" },          { "apply", "Apply FX", "return" },                    { "dry", "Dry / processed", "D" },
        { "bypass", "Bypass effect", "0" },               { "random", "Randomize", "R" },                       { "variations", "Variations", "V" },
        { "grid", "Free / grid", "G" },                   { "zoomin", "Zoom in", "=" },                         { "zoomout", "Zoom out", "-" },
        { "fit", "Show everything", "F" },                { "marker", "Save selection", "M" },
        { "pencil", "Pencil", "B" },                      { "eraser", "Eraser", "E" },                          { "scissors", "Scissors", "C" },
        { "hand", "Hand", "H" } };
    return c;
}
void KeyMap::reset() { keys.clear(); for (auto& c : commands()) keys[c.id] = juce::KeyPress::createFromDescription (c.key); }
juce::String KeyMap::find (const juce::KeyPress& k) const { for (auto& [id, q] : keys) if (q.isValid() && q == k) return id; return {}; }
juce::KeyPress KeyMap::get (const juce::String& id) const { auto it = keys.find (id); return it != keys.end() ? it->second : juce::KeyPress(); }
juce::String KeyMap::set (const juce::String& id, const juce::KeyPress& k)
{
    if (keys.count (id) == 0) return {};
    juce::String lost = k.isValid() ? find (k) : juce::String();
    if (lost == id) lost.clear();
    if (lost.isNotEmpty()) keys[lost] = {};
    keys[id] = k; return lost;
}
juce::String KeyMap::toString() const
{
    juce::StringArray a;
    for (auto& c : commands()) { const auto k = get (c.id); if (! (k == juce::KeyPress::createFromDescription (c.key))) a.add (juce::String (c.id) + "=" + (k.isValid() ? k.getTextDescription() : juce::String())); }
    return a.joinIntoString ("\n");
}
void KeyMap::fromString (const juce::String& s)
{
    reset();
    for (auto& l : juce::StringArray::fromLines (s))
    {
        const auto id = l.upToFirstOccurrenceOf ("=", false, false), d = l.fromFirstOccurrenceOf ("=", false, false);
        if (keys.count (id) > 0) keys[id] = d.isEmpty() ? juce::KeyPress() : juce::KeyPress::createFromDescription (d);
    }
}

bool fx::parseKnob (const KnobSpec& k, const juce::String& text, float& v01)
{
    auto t = text.trim().replaceCharacter (',', '.');
    if (t.isEmpty()) return false;
    if (! k.choices.isEmpty())
    {
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < k.choices.size(); ++i)
                if (pass == 0 ? k.choices[i].equalsIgnoreCase (t) : k.choices[i].startsWithIgnoreCase (t)) { v01 = KnobSpec::forIndex (i, k.choices.size()); return true; }
        return false;
    }
    const auto num = t.initialSectionContainingOnly ("+-.0123456789"), unit = t.substring (num.length()).trim().toLowerCase();
    if (! num.containsAnyOf ("0123456789")) return false;
    double v = num.getDoubleValue(); const juce::String own = juce::String (k.unit).toLowerCase();
    if (unit == "k" || unit == "khz") { if (own != "hz") return false; v *= 1000.0; }
    else if (unit == "s" && own == "ms") v *= 1000.0;
    else if (unit == "ms" && own == "s") v *= 0.001;
    else if (unit.isNotEmpty() && unit != own) return false;
    v = juce::jlimit ((double) juce::jmin (k.lo, k.hi), (double) juce::jmax (k.lo, k.hi), v);
    v01 = (float) juce::jlimit (0.0, 1.0, k.expo ? std::log (v / k.lo) / std::log ((double) k.hi / k.lo) : (v - k.lo) / ((double) k.hi - k.lo));
    return true;
}
