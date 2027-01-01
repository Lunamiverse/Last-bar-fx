#include "FlexPanel.h"
#include "FxEngines.h"
#include "History.h"
#include "InsaneArt.h"
#include "KeyMap.h"

namespace insane
{
using R = juce::Rectangle<float>;
static juce::Font lab (float h, bool b = false) { return art::font (h, b, 0.02f); }
static juce::String pct (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
static bool typedPct (const juce::String& t, float& v)
{
    const auto n = t.replaceCharacter (',', '.').retainCharacters ("-.0123456789"); if (! n.containsAnyOf ("0123456789")) return false;
    v = juce::jlimit (0.0f, 1.0f, (float) n.getDoubleValue() / 100.0f); return true;
}
static juce::String layerName (const FxLayer& l)
{
    if (auto* c = fx::findCard (l.presetKey.fromFirstOccurrenceOf ("fx:", false, false))) return juce::String::fromUTF8 (c->name).toUpperCase();
    return (l.name.isNotEmpty() ? l.name : l.presetKey.fromFirstOccurrenceOf (":", false, false)).toUpperCase();
}

FlexPanel::FlexPanel (LastBarFXProcessor& p) : proc (p)
{
    seed = rnd::fresh();
    editor.setJustification (juce::Justification::centred); editor.setSelectAllWhenFocused (true);
    editor.setColour (juce::TextEditor::backgroundColourId, art::ink); editor.setColour (juce::TextEditor::textColourId, art::lime);
    editor.setColour (juce::TextEditor::outlineColourId, art::lime); editor.setColour (juce::TextEditor::focusedOutlineColourId, art::lime);
    auto done = [this] (bool keep) { const auto id = editing, t = editor.getText(); editing.clear(); editor.setVisible (false); if (keep && id.isNotEmpty()) type (id, t); };
    editor.onReturnKey = [done] { done (true); }; editor.onEscapeKey = [done] { done (false); }; editor.onFocusLost = [done] { done (true); };
    addChildComponent (editor);
    setSize (baseW, baseH);
}
FlexPanel::~FlexPanel() { proc.timeline.listenDry.store (false); if (playing >= 0) proc.timeline.clearPreview(); }

void FlexPanel::open (Tab t) { if (t != variations) { if (playing >= 0) { playing = -1; proc.timeline.clearPreview(); } } tab = t; scroll = 0; capturing.clear(); note.clear(); repaint(); }
void FlexPanel::stopListening() { proc.timeline.listenDry.store (false); if (playing >= 0) { playing = -1; proc.timeline.clearPreview(); } repaint(); }
void FlexPanel::setZone (int id)
{
    if (id == zone) return;
    if (playing >= 0) { playing = -1; proc.timeline.clearPreview(); }
    zone = id; vars.clear(); varsFrom.clear(); macro = 0; scroll = 0; repaint();
}

double FlexPanel::zoneBeats() const
{
    auto* r = proc.timeline.findRegion (zone); const double sr = proc.timeline.getSampleRate();
    return r != nullptr && sr > 0 ? (double) (r->end - r->start) / sr * proc.effectiveBpm() / 60.0 : 4.0;
}
rnd::What FlexPanel::what() const { rnd::What w; if (scope == 2) w.knobs = w.modes = w.grid = false; return w; }
int FlexPanel::fxLayer() const
{
    auto* r = proc.timeline.findRegion (zone); if (r == nullptr) return -1;
    for (size_t i = 0; i < r->layers.size(); ++i) if (r->layers[i].presetKey == "fx:" + fx) return (int) i;
    return r->layers.empty() ? -1 : 0;
}
std::vector<int> FlexPanel::chosen() const
{
    if (targets) return targets();
    auto ids = proc.timeline.zonesIn (proc.timeline.selection.ranges());
    if (ids.empty() && zone != 0) ids.push_back (zone);
    return ids;
}

//==============================================================================
void FlexPanel::generate (bool newSeed)
{
    auto* r = proc.timeline.findRegion (zone); if (r == nullptr) return;
    if (newSeed) seed = rnd::fresh();
    showSaved = false; if (playing >= 0) { playing = -1; proc.timeline.clearPreview(); }
    varsFrom = r->layers;
    vars = rnd::variations (varsFrom, 6, seed, amount, zoneBeats(), what(), scope == 1 ? fxLayer() : -1);
    repaint();
}
void FlexPanel::listen (int i)
{
    const int n = showSaved ? (int) proc.timeline.favouriteChains.size() : (int) vars.size();
    if (! juce::isPositiveAndBelow (i, n) || i == playing) { playing = -1; proc.timeline.clearPreview(); repaint(); return; }
    playing = i; proc.timeline.listenDry.store (false);
    proc.timeline.setPreview (zone, showSaved ? proc.timeline.favouriteChains[(size_t) i].layers : vars[(size_t) i].layers); repaint();
}
void FlexPanel::commit()
{
    auto& tl = proc.timeline; if (playing < 0 || tl.findRegion (zone) == nullptr) return;
    tl.pushUndo();
    if (showSaved) { const auto f = tl.favouriteChains[(size_t) playing]; tl.setLayers (zone, f.layers); tl.setMacros (zone, f.macros); }
    else tl.setLayers (zone, vars[(size_t) playing].layers);
    playing = -1; tl.clearPreview(); changed();
}

//==============================================================================
FlexPanel::Hit& FlexPanel::add (const juce::String& id, R r, const juce::String& tip) { hits.push_back ({}); auto& h = hits.back(); h.id = id; h.r = r; h.tip = tip; return h; }
FlexPanel::Hit* FlexPanel::at (juce::Point<float> p) { p /= scale(); for (auto it = hits.rbegin(); it != hits.rend(); ++it) if (it->r.contains (p)) return &*it; return nullptr; }
FlexPanel::Hit* FlexPanel::named (const juce::String& id) { for (auto& h : hits) if (h.id == id) return &h; return nullptr; }

void FlexPanel::button (juce::Graphics& g, const Hit& h, const juce::String& t, juce::Colour c, bool lit, bool enabled)
{
    const bool over = enabled && hover == h.id; const float rad = juce::jmin (11.0f, h.r.getHeight() * 0.5f);
    g.setColour (lit ? c.withAlpha (0.26f) : art::ink.withAlpha (over ? 0.9f : 0.55f)); g.fillRoundedRectangle (h.r, rad);
    const auto col = enabled ? c : art::faint;
    if (lit || over) art::neonRect (g, h.r, rad, col, col, 1.3f, lit ? 0.7f : 0.35f); else { g.setColour (col.withAlpha (enabled ? 0.55f : 0.3f)); g.drawRoundedRectangle (h.r, rad, 1.2f); }
    g.setFont (lab (juce::jmin (16.0f, h.r.getHeight() * 0.62f))); g.setColour (enabled ? (lit ? art::text : col.brighter (0.25f)) : art::faint); g.drawFittedText (t, h.r.reduced (5, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void FlexPanel::build()
{
    hits.clear(); draws.clear(); hits.reserve (96);
    static const char* names[] = { "VARIATIONS", "MACROS", "HISTORY", "SELECTION", "KEYS" };
    float x = 18;
    for (int i = 0; i < numTabs; ++i)
    {
        auto& h = add ("tab" + juce::String (i), { x, 10, 108, 28 }); h.click = [this, i] { open ((Tab) i); }; x += 112;
        draws.push_back ([this, i, r = h.r, id = h.id] (juce::Graphics& g)
        {
            g.setFont (lab (17.0f, tab == i)); const auto c = tab == i ? art::lime : hover == id ? art::text : art::dim;
            if (tab == i) { art::neonText (g, names[i], r, c, juce::Justification::centred, 0.5f); g.setColour (c); g.fillRoundedRectangle (r.withTop (r.getBottom() - 2).reduced (16, 0), 1); } else { g.setColour (c); g.drawText (names[i], r, juce::Justification::centred); }
        });
    }
    auto& tl = proc.timeline;
    auto& ab = add ("ab", { 636, 10, 132, 28 }, "A/B: compara la voz limpia (DRY) con los efectos (FX). No cambia nada, solo lo que escuchas"); ab.click = [this, &tl] { tl.listenDry.store (! tl.listenDry.load()); repaint(); };
    draws.push_back ([this, r = ab.r, &tl] (juce::Graphics& g)
    {
        const bool dry = tl.listenDry.load(); g.setColour (art::ink.withAlpha (0.6f)); g.fillRoundedRectangle (r, 14); g.setColour ((dry ? art::cyan : art::pink).withAlpha (hover == "ab" ? 0.9f : 0.55f)); g.drawRoundedRectangle (r, 14, 1.2f);
        const auto half = r.withWidth (r.getWidth() * 0.5f), on = dry ? half : half.translated (half.getWidth(), 0); g.setColour ((dry ? art::cyan : art::pink).withAlpha (0.28f)); g.fillRoundedRectangle (on.reduced (3), 11);
        g.setFont (lab (16)); g.setColour (dry ? art::text : art::dim); g.drawText ("DRY", half, juce::Justification::centred); g.setColour (dry ? art::dim : art::text); g.drawText ("FX", half.translated (half.getWidth(), 0), juce::Justification::centred);
    });
    auto& close = add ("close", { 780, 10, 28, 28 }, "Volver a la curva"); close.click = [this] { stopListening(); if (onClose) onClose(); };
    draws.push_back ([this, r = close.r] (juce::Graphics& g) { const auto q = r.reduced (9); g.setColour (hover == "close" ? art::pink : art::dim); g.drawLine ({ q.getTopLeft(), q.getBottomRight() }, 2); g.drawLine ({ q.getTopRight(), q.getBottomLeft() }, 2); });

    if ((tab == variations || tab == macroTab) && tl.findRegion (zone) == nullptr)
    {
        draws.push_back ([] (juce::Graphics& g) { g.setFont (lab (20)); g.setColour (art::dim); g.drawText ("TAP A ZONE ON THE WAVE FIRST", R (0, 60, baseW, 170), juce::Justification::centred); });
        return;
    }
    if (tab == variations) buildVariations(); else if (tab == macroTab) buildMacros(); else if (tab == historyTab) buildHistory(); else if (tab == keysTab) buildKeys(); else buildSelection();
}

void FlexPanel::buildVariations()
{
    auto& tl = proc.timeline;
    static const char* sc[] = { "CHAIN", "EFFECT", "CURVES" }; static const char* tips[] = { "Cambia toda la cadena de la zona", "Cambia solo el efecto encendido", "Cambia solo las curvas; las perillas no se tocan" };
    for (int i = 0; i < 3; ++i) { auto& h = add ("scope" + juce::String (i), { 18.0f + 78.0f * (float) i, 52, 74, 26 }, tips[i]); h.click = [this, i] { scope = i; repaint(); }; draws.push_back ([this, h, i] (juce::Graphics& g) { button (g, h, sc[i], art::cyan, scope == i); }); }

    auto& am = add ("amount", { 18, 90, 230, 30 }, "Cuanto cambia: 0% nada, 100% todo al azar. Doble clic para escribir el numero"); am.horizontal = true;
    am.get = [this] { return amount; }; am.set = [this] (float v) { amount = v; }; am.text = [this] { return pct (amount); }; am.typed = [this] (const juce::String& t) { typedPct (t, amount); };
    draws.push_back ([this, r = am.r] (juce::Graphics& g)
    {
        g.setFont (lab (15)); g.setColour (art::text.withAlpha (0.8f)); g.drawText ("AMOUNT", r.withHeight (16), juce::Justification::left); g.setColour (art::lime); g.drawText (pct (amount), r.withHeight (16), juce::Justification::right);
        const auto t = r.withTop (r.getBottom() - 9).withHeight (5); g.setColour (art::lineC); g.fillRoundedRectangle (t, 2.5f); g.setGradientFill ({ art::green, t.getX(), 0, art::magenta, t.getRight(), 0, false }); g.fillRoundedRectangle (t.withWidth (juce::jmax (5.0f, t.getWidth() * amount)), 2.5f); g.setColour (art::text); g.fillEllipse (R (12, 12).withCentre ({ t.getX() + t.getWidth() * amount, t.getCentreY() }));
    });
    auto& sd = add ("seed", { 18, 130, 230, 26 }, "SEMILLA: el mismo numero da siempre el mismo resultado. Doble clic para escribir uno"); sd.text = [this] { return juce::String (seed); };
    sd.typed = [this] (const juce::String& t) { const int v = t.retainCharacters ("0123456789").getIntValue(); if (v > 0) { seed = (juce::uint32) v; generate (false); } };
    draws.push_back ([this, r = sd.r] (juce::Graphics& g) { g.setColour (art::ink.withAlpha (0.55f)); g.fillRoundedRectangle (r, 8); g.setColour (hover == "seed" ? art::cyan : art::lineC); g.drawRoundedRectangle (r, 8, 1); g.setFont (lab (15)); g.setColour (art::dim); g.drawText ("SEED", r.reduced (10, 0), juce::Justification::centredLeft); g.setColour (art::text); g.drawText (juce::String (seed), r.reduced (10, 0), juce::Justification::centredRight); });

    auto& ge = add ("generate", { 18, 168, 230, 32 }, "Crea 6 versiones nuevas. El original no se toca"); ge.click = [this] { generate (true); }; draws.push_back ([this, ge] (juce::Graphics& g) { button (g, ge, "GENERATE 6", art::lime, true); });
    auto& rn = add ("randomize", { 18, 208, 230, 30 }, "Cambia la zona ahora mismo, con esta intensidad. Se puede deshacer");
    rn.click = [this, &tl] { stopListening(); seed = rnd::fresh(); tl.pushUndo(); const double b = zoneBeats(); const int k = fxLayer(); tl.editLayers (zone, [&] (auto& l) { if (scope == 1 && k >= 0) rnd::layer (l[(size_t) k], seed, amount, b, what(), k); else rnd::chain (l, seed, amount, b, what()); }); vars.clear(); changed(); };
    draws.push_back ([this, rn] (juce::Graphics& g) { button (g, rn, "RANDOMIZE NOW", art::cyan); });

    const auto& fav = tl.favouriteChains; const int total = showSaved ? (int) fav.size() : (int) vars.size(); scroll = juce::jlimit (0, juce::jmax (0, (total + 2) / 3 - 2), scroll);
    if (total == 0) draws.push_back ([this] (juce::Graphics& g) { g.setFont (lab (17)); g.setColour (art::faint); g.drawFittedText (showSaved ? "NO SAVED VARIATIONS YET. TAP THE STAR ON ONE YOU LIKE" : "TAP GENERATE. YOU HEAR EACH VERSION BEFORE CHOOSING", juce::Rectangle<int> (290, 90, 490, 70), juce::Justification::centred, 2); });
    auto* reg = tl.findRegion (zone);
    for (int k = 0; k < 6 && k + scroll * 3 < total; ++k)
    {
        const int i = k + scroll * 3; const auto& ls = showSaved ? fav[(size_t) i].layers : vars[(size_t) i].layers;
        auto& h = add ("var" + juce::String (i), { 266.0f + 180.0f * (float) (k % 3), 52.0f + 70.0f * (float) (k / 3), 174, 64 }, "Toca para escucharla en su sitio; toca otra vez para volver a lo tuyo"); h.click = [this, i] { listen (i); };
        TimelineRegion a, b; a.id = b.id = 1; a.layers = showSaved && reg != nullptr ? reg->layers : varsFrom; b.layers = ls; const auto desc = history::describe ({ a }, { b });
        draws.push_back ([this, h, i, desc, ls, name = showSaved ? fav[(size_t) i].name : vars[(size_t) i].name] (juce::Graphics& g)
        {
            const bool on = playing == i; const auto c = on ? art::pink : art::violet; g.setColour (on ? c.withAlpha (0.2f) : art::ink.withAlpha (0.6f)); g.fillRoundedRectangle (h.r, 10);
            if (on) art::neonRect (g, h.r, 10, c, c, 1.5f, 0.8f); else { g.setColour (c.withAlpha (hover == h.id ? 0.95f : 0.5f)); g.drawRoundedRectangle (h.r, 10, 1.2f); }
            // las curvas de verdad de cada efecto de esta version, con su color
            { juce::Graphics::ScopedSaveState s (g); const auto q = h.r.reduced (10, 9); for (auto& l : ls) { juce::Path p; for (int j = 0; j <= 48; ++j) { const float t = (float) j / 48.0f, y = q.getBottom() - q.getHeight() * l.curve.eval (t); if (j == 0) p.startNewSubPath (q.getX(), y); else p.lineTo (q.getX() + q.getWidth() * t, y); } g.setColour (art::fxColours (l.presetKey.fromFirstOccurrenceOf ("fx:", false, false)).a.withAlpha (0.24f)); g.strokePath (p, juce::PathStrokeType (1.6f)); } }
            g.setFont (lab (18, true)); g.setColour (art::text); g.drawText (name, h.r.reduced (10, 6).withHeight (20), juce::Justification::left); g.setFont (lab (13.5f)); g.setColour (art::text.withAlpha (0.75f)); g.drawFittedText (desc.isEmpty() ? juce::String ("SAME AS NOW") : desc, h.r.reduced (10, 0).withTop (h.r.getY() + 28).withHeight (32).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
            if (on && ! proc.timeline.previewReady()) { g.setColour (art::pink); g.drawText ("...", h.r.reduced (36, 6).withHeight (18), juce::Justification::right); }
        });
        const bool saved = showSaved || std::any_of (fav.begin(), fav.end(), [&] (auto& f) { return f.seed == vars[(size_t) i].seed && f.layers.size() == ls.size(); });
        auto& st = add ("star" + juce::String (i), R (26, 26).withPosition (h.r.getRight() - 30, h.r.getY() + 3), showSaved ? "Quitar de las guardadas" : "Guardar esta variacion con el proyecto");
        st.click = [this, i, &tl, saved]
        {
            auto& f = tl.favouriteChains;
            if (showSaved) { if (playing >= 0) { playing = -1; tl.clearPreview(); } f.erase (f.begin() + i); }
            else if (saved) f.erase (std::remove_if (f.begin(), f.end(), [&] (auto& q) { return q.seed == vars[(size_t) i].seed; }), f.end());
            else { const auto& v = vars[(size_t) i]; auto* z = tl.findRegion (zone); f.push_back ({ "S" + juce::String (v.seed), v.seed, v.amount, v.layers, z != nullptr ? z->macros : MacroList {} }); }
            repaint();
        };
        draws.push_back ([this, r = st.r, id = st.id, saved] (juce::Graphics& g) { juce::Path p; p.addStar (r.getCentre(), 5, 4.0f, 9.0f); g.setColour (saved ? art::lime : hover == id ? art::text : art::dim); if (saved) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.3f)); });
    }
    const bool on = playing >= 0;
    auto& ap = add ("use", { 266, 202, 200, 36 }, "Se queda con la version que estas escuchando. Se puede deshacer"); ap.click = [this] { commit(); }; draws.push_back ([this, ap, on] (juce::Graphics& g) { button (g, ap, "USE THIS ONE", art::pink, on, on); });
    auto& ba = add ("back", { 476, 202, 150, 36 }, "Vuelve a escuchar lo que ya tenias"); ba.click = [this] { listen (-1); }; draws.push_back ([this, ba, on] (juce::Graphics& g) { button (g, ba, "KEEP MINE", art::cyan, false, on); });
    auto& sv = add ("saved", { 636, 202, 164, 36 }, "Variaciones guardadas: sirven en cualquier zona"); sv.click = [this] { if (playing >= 0) listen (-1); showSaved = ! showSaved; scroll = 0; repaint(); }; draws.push_back ([this, sv, n = (int) fav.size()] (juce::Graphics& g) { button (g, sv, "SAVED " + juce::String (n), art::lime, showSaved); });
}

void FlexPanel::buildMacros()
{
    auto& tl = proc.timeline; auto* r = tl.findRegion (zone); const auto& ms = r->macros; macro = juce::jlimit (0, juce::jmax (0, (int) ms.size() - 1), macro);
    auto edit = [this, &tl] (const std::function<void (MacroList&)>& fn, bool push = true) { auto* z = tl.findRegion (zone); if (z == nullptr) return; auto m = z->macros; fn (m); if (push) tl.pushUndo(); tl.setMacros (zone, m); changed(); };
    for (int i = 0; i < juce::jmin (macros::maxMacros, (int) ms.size() + 1); ++i)
    {
        const R cell (18.0f + 102.0f * (float) (i % 4), 48.0f + 100.0f * (float) (i / 4), 98, 98);
        if (i == (int) ms.size())
        {
            auto& h = add ("macroAdd", R (54, 54).withCentre ({ cell.getCentreX(), cell.getY() + 38 }), "Macro nuevo"); h.click = [this, edit, i] { edit ([i] (MacroList& m) { MacroKnob k; k.name = "MACRO " + juce::String (i + 1); k.value = 0.5f; m.push_back (k); }); macro = i; repaint(); };
            draws.push_back ([this, h] (juce::Graphics& g) { const float d[] = { 4, 5 }; juce::Path p, q; p.addEllipse (h.r.reduced (3)); juce::PathStrokeType (1.5f).createDashedStroke (q, p, d, 2); g.setColour (hover == h.id ? art::lime : art::dim); g.fillPath (q); g.setFont (lab (30)); g.drawText ("+", h.r.translated (0, -2), juce::Justification::centred); });
            break;
        }
        auto& h = add ("macro" + juce::String (i), cell.withTrimmedBottom (20), "Arrastra arriba o abajo. Doble clic para escribir el valor"); h.undo = true; h.click = [this, i] { macro = i; scroll = 0; repaint(); };
        h.get = [this, i, &tl] { auto* z = tl.findRegion (zone); return z != nullptr && i < (int) z->macros.size() ? z->macros[(size_t) i].value : 0.0f; }; h.set = [this, i, &tl] (float v) { macro = i; tl.setMacroValue (zone, i, v); if (onZones) onZones(); };
        h.text = [h2 = h.get] { return pct (h2()); }; h.typed = [this, i, &tl] (const juce::String& t) { float v; if (typedPct (t, v)) { tl.pushUndo(); tl.setMacroValue (zone, i, v); changed(); } };
        draws.push_back ([this, cell, i, m = ms[(size_t) i], id = h.id] (juce::Graphics& g)
        {
            const bool on = macro == i; const juce::Point<float> c (cell.getCentreX(), cell.getY() + 38); const float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f; const auto col = on ? art::pink : art::lime;
            juce::Path bg, arc; bg.addCentredArc (c.x, c.y, 33, 33, 0, a0, a1, true); g.setColour (art::lineC); g.strokePath (bg, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            arc.addCentredArc (c.x, c.y, 33, 33, 0, a0, a0 + (a1 - a0) * m.value, true); if (m.value > 0.003f) art::neonPath (g, arc, col, col, 3.5f, on || hover == id ? 0.9f : 0.5f); art::drawKnob (g, c, 27);
            g.setFont (lab (15, true)); g.setColour (art::text); g.drawText (pct (m.value), R (60, 18).withCentre (c), juce::Justification::centred); g.setFont (lab (14)); g.setColour (on ? art::text : art::dim); g.drawFittedText (m.name, cell.withTop (cell.getBottom() - 20).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        });
    }
    if (ms.empty()) { draws.push_back ([] (juce::Graphics& g) { g.setFont (lab (17)); g.setColour (art::faint); g.drawFittedText ("ONE KNOB, MANY PARAMETERS. TAP + TO MAKE YOUR FIRST MACRO", juce::Rectangle<int> (200, 60, 500, 60), juce::Justification::centred, 2); }); return; }
    const auto m = ms[(size_t) macro]; const float X = 440;
    auto& nm = add ("macroName", { X, 50, 176, 26 }, "Doble clic para cambiar el nombre"); nm.text = [m] { return m.name; }; nm.typed = [this, edit] (const juce::String& t) { if (t.trim().isNotEmpty()) edit ([this, t] (MacroList& l) { l[(size_t) macro].name = t.trim().substring (0, 18).toUpperCase(); }); };
    draws.push_back ([r2 = nm.r, m] (juce::Graphics& g) { g.setFont (lab (19, true)); art::neonText (g, m.name, r2, art::pink, juce::Justification::centredLeft, 0.5f); });
    auto& as = add ("assign", { X + 184, 50, 102, 26 }, "Elige que perilla mueve este macro"); as.click = [this] { assignMenu(); }; draws.push_back ([this, as] (juce::Graphics& g) { button (g, as, "+ ASSIGN", art::lime); });
    auto& de = add ("macroDelete", { X + 292, 50, 70, 26 }, "Borra el macro. Las perillas se quedan donde estan"); de.click = [this, edit] { edit ([this] (MacroList& l) { l.erase (l.begin() + macro); }); }; draws.push_back ([this, de] (juce::Graphics& g) { button (g, de, "DELETE", art::pink); });
    if (m.targets.empty()) draws.push_back ([X] (juce::Graphics& g) { g.setFont (lab (16)); g.setColour (art::faint); g.drawFittedText ("NOTHING ASSIGNED YET", juce::Rectangle<int> ((int) X, 100, 360, 60), juce::Justification::centred, 1); });
    scroll = juce::jlimit (0, juce::jmax (0, (int) m.targets.size() - 5), scroll);
    for (int k = 0; k < 5 && k + scroll < (int) m.targets.size(); ++k)
    {
        const int i = k + scroll; const auto& t = m.targets[(size_t) i]; const int li = meta::indexOf (r->layers, t.uid); if (li < 0) continue;
        const auto& l = r->layers[(size_t) li]; fx::KnobSpec ks; ks.label = t.param == "wet" ? "DRY/WET" : t.param == "lanegain" ? "BRANCH" : t.param.toUpperCase(); if (t.param == "lanegain") ks.hi = 200; for (auto& q : fx::spec (l).knobs) if (q.id == t.param) ks = q;
        const float y = 84.0f + 32.0f * (float) k; const auto name = layerName (l) + "  " + ks.label;
        draws.push_back ([y, X, name, c = art::fxColours (l.presetKey.fromFirstOccurrenceOf ("fx:", false, false)).a] (juce::Graphics& g) { g.setColour (c); g.fillEllipse (X, y + 9, 9, 9); g.setFont (lab (15)); g.setColour (art::text); g.drawFittedText (name, juce::Rectangle<int> ((int) X + 15, (int) y, 138, 27), juce::Justification::centredLeft, 1, 0.75f); });
        for (int e = 0; e < 2; ++e)
        {
            auto& h = add ((e == 0 ? "lo" : "hi") + juce::String (i), { X + 156 + 74.0f * (float) e, y + 1, 68, 25 }, e == 0 ? "Valor con el macro en 0%. Arrastra, o doble clic para escribirlo" : "Valor con el macro en 100%. Puede ser menor que el otro: va al reves"); h.undo = true;
            h.get = [this, i, e, &tl] { auto* z = tl.findRegion (zone); if (z == nullptr || macro >= (int) z->macros.size() || i >= (int) z->macros[(size_t) macro].targets.size()) return 0.0f; auto& q = z->macros[(size_t) macro].targets[(size_t) i]; return e == 0 ? q.lo : q.hi; };
            auto put = [this, i, e, edit, &tl] (float v, bool push) { edit ([this, i, e, v] (MacroList& l2) { auto& q = l2[(size_t) macro].targets[(size_t) i]; (e == 0 ? q.lo : q.hi) = v; }, push); if (auto* z = tl.findRegion (zone)) tl.setMacroValue (zone, macro, z->macros[(size_t) macro].value); };
            h.set = [put] (float v) { put (v, false); }; h.text = [ks, g2 = h.get] { return ks.text (g2()); }; h.typed = [ks, put] (const juce::String& s) { float v; if (fx::parseKnob (ks, s, v)) put (v, true); };
            draws.push_back ([this, h, ks, v = e == 0 ? t.lo : t.hi] (juce::Graphics& g) { g.setColour (art::ink.withAlpha (0.6f)); g.fillRoundedRectangle (h.r, 7); g.setColour (art::violet.withAlpha (0.25f)); g.fillRoundedRectangle (h.r.withWidth (juce::jmax (6.0f, h.r.getWidth() * v)), 7); g.setColour (hover == h.id ? art::lime : art::lineC); g.drawRoundedRectangle (h.r, 7, 1); g.setFont (lab (14)); g.setColour (art::text); g.drawFittedText (ks.text (v), h.r.reduced (4, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f); });
        }
        auto& sh = add ("shape" + juce::String (i), { X + 306, y + 1, 32, 25 }, "Curva de llegada: recta, lenta, rapida, en S o a golpe");
        sh.click = [this, i, edit, &tl]
        {
            edit ([this, i] (MacroList& l2) { auto& c = l2[(size_t) macro].targets[(size_t) i].shape; const int now = c.empty() ? -1 : c.shape;
                // los ids de forma 100+ son solo de los macros
                auto mk = [] (int id, std::initializer_list<Curve::Point> p, bool sm) { Curve q; q.pts = p; q.smooth = sm; q.shape = id; return q; };
                c = now == -1 ? mk (100, { { 0, 0 }, { 0.5f, 0.12f }, { 1, 1 } }, true) : now == 100 ? mk (101, { { 0, 0 }, { 0.5f, 0.88f }, { 1, 1 } }, true) : now == 101 ? mk (102, { { 0, 0 }, { 0.25f, 0.06f }, { 0.75f, 0.94f }, { 1, 1 } }, true) : now == 102 ? mk (103, { { 0, 0 }, { 0.5f, 0 }, { 0.5f, 1 }, { 1, 1 } }, false) : Curve(); });
            if (auto* z = tl.findRegion (zone)) tl.setMacroValue (zone, macro, z->macros[(size_t) macro].value);
        };
        draws.push_back ([this, h = sh, t] (juce::Graphics& g) { const auto q = h.r.reduced (6, 6); juce::Path p; for (int j = 0; j <= 24; ++j) { const float x = (float) j / 24.0f, y2 = q.getBottom() - q.getHeight() * (t.shape.empty() ? x : t.shape.eval (x)); if (j == 0) p.startNewSubPath (q.getX(), y2); else p.lineTo (q.getX() + q.getWidth() * x, y2); } g.setColour (hover == h.id ? art::lime : art::lineC); g.drawRoundedRectangle (h.r, 7, 1); g.setColour (art::cyan); g.strokePath (p, juce::PathStrokeType (1.6f)); });
        auto& x = add ("unassign" + juce::String (i), { X + 342, y + 3, 20, 20 }, "Soltar esta perilla"); x.click = [this, edit, t] { edit ([this, t] (MacroList& l2) { macros::unassign (l2[(size_t) macro], t.uid, t.param); }); };
        draws.push_back ([this, r2 = x.r.reduced (5), id = x.id] (juce::Graphics& g) { g.setColour (hover == id ? art::pink : art::dim); g.drawLine ({ r2.getTopLeft(), r2.getBottomRight() }, 1.6f); g.drawLine ({ r2.getTopRight(), r2.getBottomLeft() }, 1.6f); });
    }
}

void FlexPanel::assignMenu()
{
    auto* r = proc.timeline.findRegion (zone); if (r == nullptr || r->macros.empty()) return;
    juce::PopupMenu menu; struct Item { int uid; juce::String param; float now; }; auto items = std::make_shared<std::vector<Item>>();
    for (auto& l : r->layers)
    {
        juce::PopupMenu sub; const int u = meta::uid (l);
        auto put = [&] (const juce::String& id, const juce::String& label, float now) { items->push_back ({ u, id, now }); sub.addItem ((int) items->size(), label); };
        for (auto& k : fx::spec (l).knobs) put (k.id, k.label, meta::get (l, k.id.toRawUTF8(), k.def));
        sub.addSeparator(); put ("wet", "DRY/WET", meta::wet (l)); if (meta::lane (l) > 0) put ("lanegain", "BRANCH LEVEL", meta::laneGain (l) * 0.5f);
        menu.addSubMenu (layerName (l), sub);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, items, safe = juce::Component::SafePointer<FlexPanel> (this)] (int c) { if (safe == nullptr || c <= 0) return; const auto& i = (*items)[(size_t) c - 1]; type ("assign", juce::String (i.uid) + "|" + i.param); });
}

void FlexPanel::buildHistory()
{
    auto& tl = proc.timeline; const auto steps = tl.historySteps(); const int n = (int) steps.size(), rows = n + 1; int applied = 0; for (auto& s : steps) applied += s.applied;
    scroll = juce::jlimit (0, juce::jmax (0, rows - 7), scroll);
    for (int k = 0; k < 7 && k + scroll < rows; ++k)
    {
        const int s = n - (k + scroll);                       // s = cuantos pasos quedan aplicados al tocar esta fila; 0 = el principio
        auto& h = add ("step" + juce::String (s), { 18, 48.0f + 28.0f * (float) k, 744, 26 }, "Toca para volver a este momento. No se pierde lo de despues"); h.click = [this, s, &tl] { if (tl.historyGoTo (s)) changed(); };
        const auto text = s == 0 ? juce::String ("START") : steps[(size_t) s - 1].text, when = s == 0 ? juce::String() : juce::Time (steps[(size_t) s - 1].timeMs).formatted ("%H:%M:%S");
        draws.push_back ([this, h, text, when, now = s == applied, done = s <= applied] (juce::Graphics& g)
        {
            if (now) { g.setColour (art::lime.withAlpha (0.14f)); g.fillRoundedRectangle (h.r, 8); g.setColour (art::lime); g.fillEllipse (h.r.getX() + 9, h.r.getCentreY() - 4, 8, 8); } else if (hover == h.id) { g.setColour (art::text.withAlpha (0.07f)); g.fillRoundedRectangle (h.r, 8); }
            g.setFont (lab (16, now)); g.setColour (now ? art::lime : done ? art::text.withAlpha (0.85f) : art::faint); g.drawFittedText (text, h.r.withTrimmedLeft (28).withTrimmedRight (96).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f); g.setFont (lab (14)); g.setColour (art::dim.withAlpha (done ? 1.0f : 0.5f)); g.drawText (when, h.r.reduced (8, 0), juce::Justification::centredRight);
        });
        if (s > 0 && s < applied)
        {
            auto& x = add ("drop" + juce::String (s - 1), R (22, 22).withCentre ({ 783, h.r.getCentreY() }), "Quita solo este cambio y conserva los de despues"); x.click = [this, s, &tl] { if (tl.historyRemoveStep (s - 1)) changed(); };
            draws.push_back ([this, r = x.r.reduced (6), id = x.id] (juce::Graphics& g) { g.setColour (hover == id ? art::pink : art::dim); g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, 1.7f); g.drawLine ({ r.getTopRight(), r.getBottomLeft() }, 1.7f); });
        }
    }
}

void FlexPanel::buildSelection()
{
    auto& tl = proc.timeline; auto& sel = tl.selection; const auto ids = chosen(); const double sr = juce::jmax (1.0, tl.getSampleRate()); double secs = 0; for (auto& r : sel.ranges()) secs += (double) r.length() / sr;
    const auto info = sel.empty() ? juce::String ("NOTHING SELECTED") : juce::String (sel.ranges().size()) + (sel.ranges().size() == 1 ? " PART  " : " PARTS  ") + juce::String (secs, 2) + " s";
    draws.push_back ([info, z = (int) ids.size()] (juce::Graphics& g) { g.setFont (lab (20, true)); art::neonText (g, info, { 20, 50, 360, 26 }, art::lime, juce::Justification::centredLeft, 0.5f); g.setFont (lab (16)); g.setColour (art::dim); g.drawText (z == 1 ? juce::String ("1 ZONE WITH FX") : juce::String (z) + " ZONES WITH FX", R (400, 50, 400, 26), juce::Justification::centredRight); });
    const bool any = ! sel.empty(), zs = ! ids.empty(); auto from = sel.ranges(); if (from.empty()) if (auto* z = tl.findRegion (zone)) from.push_back ({ z->start, z->end });      // sin tramos: la zona elegida
    const auto len = from.empty() ? 0 : from.back().b - from.front().a; auto refresh = [this] { if (onSelection) onSelection(); changed(); };
    struct B { const char* id; const char* name; const char* tip; bool on; juce::Colour c; std::function<void()> f; };
    const B bs[] = {
        { "all", "ALL", "Elige todo lo que INSANE ya escucho", tl.getMaxPos() > 0, art::cyan, [&tl, refresh] { tl.selection.set (0, tl.getMaxPos()); refresh(); } },
        { "invert", "INVERT", "Elige justo lo que no estaba elegido", tl.getMaxPos() > 0, art::cyan, [&tl, refresh] { tl.selection.invert (0, tl.getMaxPos()); refresh(); } },
        { "none", "CLEAR", "No elegir nada", any, art::cyan, [&tl, refresh] { tl.selection.clear(); refresh(); } },
        { "repeat", "REPEAT", "Repite la misma seleccion justo despues, con sus huecos", any, art::cyan, [&tl, refresh, len] { tl.selection.duplicate (len); refresh(); } },
        { "copy", "COPY FX", "Copia los efectos de lo elegido (no el audio)", zs && ! from.empty(), art::lime, [this, &tl, from] { clip = tl.copyZones (from); repaint(); } },
        { "paste", "PASTE FX", "Pega esos efectos donde esta el cursor: procesan la voz que haya ahi", ! clip.empty(), art::lime, [this, &tl, refresh] { tl.pushUndo(); tl.pasteZones (clip, pasteAt ? pasteAt() : tl.selection.start()); refresh(); } },
        { "dup", "DUPLICATE FX", "Repite los efectos justo despues", zs && len > 0, art::lime, [&tl, refresh, ids, len] { tl.pushUndo(); tl.duplicateZones (ids, len); tl.selection.move (len, 0, tl.getMaxPos()); refresh(); } },
        { "delete", "DELETE FX", "Quita los efectos de lo elegido. La voz no se toca", zs, art::pink, [&tl, refresh, ids] { tl.pushUndo(); tl.removeZones (ids); refresh(); } } };
    for (int i = 0; i < 8; ++i) { const auto& b = bs[i]; auto& h = add (b.id, { 18.0f + 197.0f * (float) (i % 4), 86.0f + 38.0f * (float) (i / 4), 191, 31 }, b.tip); if (b.on) h.click = b.f; draws.push_back ([this, h, n = b.name, c = b.c, on = b.on] (juce::Graphics& g) { button (g, h, n, c, false, on); }); }
    auto& sv = add ("marker", { 18, 176, 130, 30 }, "Guarda esta seleccion con nombre"); if (any) { sv.text = [&tl] { return "SELECTION " + juce::String (tl.markers.size() + 1); }; sv.typed = [this, &tl] (const juce::String& t) { tl.saveMarker (t.trim().substring (0, 24)); repaint(); }; sv.click = [this] { if (auto* h = named ("marker")) beginEdit (*h); }; } draws.push_back ([this, sv, any] (juce::Graphics& g) { button (g, sv, "+ SAVE", art::violet, false, any); });
    float x = 156, y = 176;
    for (int i = 0; i < (int) tl.markers.size(); ++i)
    {
        const auto name = tl.markers[(size_t) i].name; const float w = juce::jlimit (80.0f, 190.0f, 42.0f + 8.6f * (float) name.length()); if (x + w > 802) { x = 18; y += 36; if (y > 220) break; }
        auto& h = add ("mark" + juce::String (i), { x, y, w, 30 }, "Recupera esta seleccion"); h.click = [&tl, i, refresh] { tl.recallMarker (i); refresh(); }; const bool on = tl.markers[(size_t) i].ranges == sel.ranges(); draws.push_back ([this, h, name, on] (juce::Graphics& g) { auto q = h; button (g, q, name + "   ", art::violet, on); });
        auto& d = add ("unmark" + juce::String (i), { x + w - 24, y + 5, 20, 20 }, "Borrar este marcador"); d.click = [this, &tl, i] { tl.markers.erase (tl.markers.begin() + i); repaint(); }; draws.push_back ([this, r = d.r.reduced (6), id = d.id] (juce::Graphics& g) { g.setColour (hover == id ? art::pink : art::dim); g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, 1.5f); g.drawLine ({ r.getTopRight(), r.getBottomLeft() }, 1.5f); });
        x += w + 6;
    }
}

static juce::String keyText (const juce::KeyPress& k)
{
    if (! k.isValid()) return "-";
   #if JUCE_MAC
    const char* cmd = "CMD ";
   #else
    const char* cmd = "CTRL ";
   #endif
    auto t = k.getTextDescription(); juce::String s; const auto m = k.getModifiers(); if (m.isCommandDown()) s << cmd; if (m.isShiftDown()) s << "SHIFT "; if (m.isAltDown()) s << "ALT ";
    return s + (t.contains (" + ") ? t.fromLastOccurrenceOf (" + ", false, false) : t).toUpperCase();
}
void FlexPanel::buildKeys()
{
    if (keys == nullptr) return; const auto& cs = KeyMap::commands();
    for (int i = 0; i < (int) cs.size(); ++i)
    {
        const juce::String id = cs[(size_t) i].id; auto& h = add ("key-" + id, { 18.0f + 264.0f * (float) (i / 8), 46.0f + 21.5f * (float) (i % 8), 256, 20 }, "Clic y pulsa la tecla nueva. Clic derecho: dejarlo sin tecla"); h.click = [this, id] { capturing = id; note.clear(); setWantsKeyboardFocus (true); grabKeyboardFocus(); repaint(); };
        draws.push_back ([this, h, id, name = juce::String (cs[(size_t) i].name).toUpperCase(), key = keyText (keys->get (id))] (juce::Graphics& g)
        {
            const bool on = capturing == id; if (on || hover == h.id) { g.setColour ((on ? art::pink : art::text).withAlpha (on ? 0.22f : 0.08f)); g.fillRoundedRectangle (h.r, 6); }
            g.setFont (lab (14.5f)); g.setColour (art::text.withAlpha (0.85f)); g.drawText (name, h.r.reduced (8, 0), juce::Justification::centredLeft); g.setColour (on ? art::pink : art::lime); g.drawText (on ? juce::String ("PRESS A KEY") : key, h.r.reduced (8, 0), juce::Justification::centredRight);
        });
    }
    auto& rs = add ("keysReset", { 690, 222, 112, 24 }, "Vuelve a los atajos de fabrica"); rs.click = [this] { keys->reset(); capturing.clear(); note.clear(); if (onKeys) onKeys(); repaint(); }; draws.push_back ([this, rs] (juce::Graphics& g) { button (g, rs, "RESET", art::violet); });
    draws.push_back ([this] (juce::Graphics& g) { g.setFont (lab (14)); g.setColour (note.isNotEmpty() ? art::pink : art::dim); g.drawText (note.isNotEmpty() ? note : juce::String ("IF FL KEEPS A KEY FOR ITSELF, PICK ANOTHER ONE HERE"), R (64, 224, 620, 20), juce::Justification::centredLeft); });
}
bool FlexPanel::keyPressed (const juce::KeyPress& k)
{
    if (capturing.isEmpty() || keys == nullptr) return false;
    const auto id = capturing; capturing.clear(); setWantsKeyboardFocus (false);
    if (k.isKeyCode (juce::KeyPress::escapeKey) && id != "none") { repaint(); return true; }                    // Esc: dejarlo como estaba
    const auto lost = keys->set (id, k); note.clear(); for (auto& c : KeyMap::commands()) if (lost == c.id) note = juce::String (c.name).toUpperCase() + " HAD THAT KEY AND IS NOW EMPTY";
    if (onKeys) onKeys(); if (auto* p = getParentComponent()) if (auto* top = p->findParentComponentOfClass<juce::AudioProcessorEditor>()) top->grabKeyboardFocus(); repaint(); return true;
}

//==============================================================================
void FlexPanel::paint (juce::Graphics& g)
{
    build();
    g.addTransform (juce::AffineTransform::scale (scale()));
    for (auto& d : draws) d (g);
}

void FlexPanel::beginEdit (const Hit& h)
{
    if (! h.typed || ! h.text) return;
    editing = h.id; editor.setFont (lab (16.0f * scale())); editor.setText (h.text(), false); editor.setBounds ((h.r * scale()).toNearestInt().expanded (2, 0)); editor.setVisible (true); editor.grabKeyboardFocus(); editor.selectAll();
}

bool FlexPanel::press (const juce::String& id) { build(); auto* h = named (id); if (h == nullptr || ! h->click) return false; auto f = h->click; f(); return true; }
bool FlexPanel::dragTo (const juce::String& id, float v) { build(); auto* h = named (id); if (h == nullptr || ! h->set) return false; auto s = h->set; if (h->undo) proc.timeline.pushUndo(); s (v); repaint(); return true; }
bool FlexPanel::type (const juce::String& id, const juce::String& text)
{
    if (id == "assign")      // "uid|perilla": empieza en el valor actual y llega al maximo
    {
        auto* r = proc.timeline.findRegion (zone); if (r == nullptr || macro >= (int) r->macros.size()) return false;
        const int u = text.upToFirstOccurrenceOf ("|", false, false).getIntValue(); const auto param = text.fromFirstOccurrenceOf ("|", false, false); const int li = meta::indexOf (r->layers, u); if (li < 0) return false;
        const auto& l = r->layers[(size_t) li]; float now = param == "wet" ? meta::wet (l) : param == "lanegain" ? meta::laneGain (l) * 0.5f : meta::get (l, param.toRawUTF8(), 0.5f); for (auto& k : fx::spec (l).knobs) if (k.id == param) now = meta::get (l, param.toRawUTF8(), k.def);
        auto m = r->macros; if (! macros::assign (m[(size_t) macro], u, param, now > 0.9f ? 0.0f : now, 1.0f)) return false;
        proc.timeline.pushUndo(); proc.timeline.setMacros (zone, m); proc.timeline.setMacroValue (zone, macro, m[(size_t) macro].value); changed(); return true;
    }
    build(); auto* h = named (id); if (h == nullptr || ! h->typed) return false; auto f = h->typed; f (text); repaint(); return true;
}

void FlexPanel::mouseDown (const juce::MouseEvent& e)
{
    dragId.clear(); moved = pushed = false;
    if (e.mods.isPopupMenu()) { if (auto* h = at (e.position)) if (h->id.startsWith ("key-") && keys != nullptr) { keys->set (h->id.substring (4), {}); capturing.clear(); if (onKeys) onKeys(); repaint(); } return; }
    if (auto* h = at (e.position)) { dragId = h->id; dragStart = e.position; if (h->get) dragFrom = h->get(); if (h->set && h->horizontal) mouseDrag (e); }
}
void FlexPanel::mouseDrag (const juce::MouseEvent& e)
{
    auto* h = named (dragId); if (h == nullptr || ! h->set) return;
    if (! h->horizontal && e.getDistanceFromDragStart() < 3) return;
    if (h->undo && ! pushed) { proc.timeline.pushUndo(); pushed = true; }
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f, d = ((dragStart.y - e.position.y) + (e.position.x - dragStart.x)) / scale() / 160.0f * fine;
    const float v = h->horizontal ? (e.position.x / scale() - h->r.getX()) / h->r.getWidth() : dragFrom + d; moved = true; auto s = h->set; s (juce::jlimit (0.0f, 1.0f, v)); repaint();
}
void FlexPanel::mouseUp (const juce::MouseEvent& e) { auto* h = at (e.position); if (! moved && h != nullptr && h->id == dragId && h->click) { auto f = h->click; f(); } dragId.clear(); }
void FlexPanel::mouseDoubleClick (const juce::MouseEvent& e) { if (auto* h = at (e.position)) if (h->typed && h->id != "marker") { const auto c = *h; beginEdit (c); } }
void FlexPanel::mouseMove (const juce::MouseEvent& e) { auto* h = at (e.position); const auto id = h != nullptr ? h->id : juce::String(); setMouseCursor (h != nullptr && (h->click || h->set || h->typed) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); if (id != hover) { hover = id; repaint(); } }
void FlexPanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { if (std::abs (w.deltaY) > 0.01f) { scroll = juce::jmax (0, scroll + (w.deltaY > 0 ? -1 : 1)); repaint(); } }
juce::String FlexPanel::getTooltip() { auto* h = named (hover); return h != nullptr ? h->tip : juce::String(); }

void FlexPanel::tick()
{
    if (! isShowing()) return;
    juce::uint32 s = (juce::uint32) proc.timeline.listenDry.load() * 3u + (juce::uint32) proc.timeline.previewReady() * 5u; auto* r = proc.timeline.findRegion (zone); s = s * 31u + (r != nullptr ? (juce::uint32) r->renderVersion : 0u); s = s * 31u + (juce::uint32) proc.timeline.getRegions().size(); for (auto& q : proc.timeline.selection.ranges()) s = s * 31u + (juce::uint32) (q.a * 7 + q.b);
    if (s != lastSig) { lastSig = s; repaint(); }
}
}
