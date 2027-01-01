// Linea de tiempo, segunda parte: historial, ediciones de varias zonas a la vez, macros y escucha previa.
#include "Timeline.h"
#include "History.h"
#include "LayerMeta.h"

//==============================================================================
// HISTORIAL
//==============================================================================
void Timeline::pushUndo()
{
    // si el paso anterior no cambio nada (un clic sin mover), no se guarda dos veces
    if (undoStack.empty() || ! history::same (undoStack.back(), regions))
        undoStack.push_back (history::take (regions, undoStack.empty() ? nullptr : &undoStack.back()));
    if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool Timeline::canUndo() const
{
    for (auto it = undoStack.rbegin(); it != undoStack.rend(); ++it) if (! history::same (*it, regions)) return true;
    return false;
}
bool Timeline::canRedo() const { return ! redoStack.empty(); }

void Timeline::restoreRegions (std::vector<TimelineRegion>&& next)
{
    // lo que no cambio no se vuelve a calcular: deshacer es inmediato aunque haya muchas zonas
    std::vector<int> redo;
    for (auto& r : next)
    {
        const auto* now = findRegion (r.id);
        if (now != nullptr && now->start == r.start && now->end == r.end) r.source = now->source;      // la voz grabada mas reciente
        if (now != nullptr && history::same (*now, r) && rendered.count (r.id) > 0) { r.renderVersion = now->renderVersion; continue; }
        if (now != nullptr) r.renderVersion = now->renderVersion;
        redo.push_back (r.id);
    }
    regions = std::move (next);
    for (auto it = rendered.begin(); it != rendered.end();)
        it = findRegion (it->first) == nullptr ? rendered.erase (it) : std::next (it);
    if (previewId != 0 && findRegion (previewId) == nullptr) { previewId = 0; previewOut = nullptr; ++previewVersion; }
    for (auto& r : regions) nextId = juce::jmax (nextId, r.id + 1);
    publish(); refreshPlayback();
    for (int id : redo) requestRender (id);
    if (onChange) onChange();
}

static std::vector<TimelineRegion> toRegions (const history::Snap& s)
{
    std::vector<TimelineRegion> v;
    for (auto& q : s.regions) { v.push_back (q.r); if (q.audio != nullptr) v.back().source = *q.audio; }
    return v;
}

bool Timeline::undo()
{
    while (! undoStack.empty() && history::same (undoStack.back(), regions)) undoStack.pop_back();
    if (undoStack.empty()) return false;
    redoStack.push_back (history::take (regions, &undoStack.back()));
    auto s = std::move (undoStack.back()); undoStack.pop_back();
    restoreRegions (toRegions (s));
    return true;
}

bool Timeline::redo()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (history::take (regions, &redoStack.back()));
    auto s = std::move (redoStack.back()); redoStack.pop_back();
    restoreRegions (toRegions (s));
    return true;
}

// todas las fotos en orden; current = cual es la de ahora
std::vector<history::Snap> Timeline::historyStates (int& current) const
{
    std::vector<history::Snap> v;
    for (auto& s : undoStack) v.push_back (s);
    while (! v.empty() && history::same (v.back(), regions)) v.pop_back();
    current = (int) v.size();
    v.push_back (history::take (regions, v.empty() ? nullptr : &v.back()));
    for (auto it = redoStack.rbegin(); it != redoStack.rend(); ++it) v.push_back (*it);
    return v;
}

std::vector<Timeline::HistoryStep> Timeline::historySteps() const
{
    int cur = 0; const auto st = historyStates (cur);
    std::vector<HistoryStep> out;
    for (size_t i = 0; i + 1 < st.size(); ++i)
        // la foto se toma justo antes de cada cambio: su hora es la del cambio
        out.push_back ({ history::describe (history::view (st[i]), history::view (st[i + 1])), st[i].timeMs, (int) i < cur });
    return out;
}

bool Timeline::historyGoTo (int k)
{
    int cur = 0; auto st = historyStates (cur);
    if (! juce::isPositiveAndBelow (k, (int) st.size()) || k == cur) return false;
    undoStack.assign (st.begin(), st.begin() + k);
    redoStack.clear();
    for (int i = (int) st.size() - 1; i > k; --i) redoStack.push_back (st[(size_t) i]);
    restoreRegions (toRegions (st[(size_t) k]));
    return true;
}

bool Timeline::historyRemoveStep (int step)
{
    int cur = 0; auto st = historyStates (cur);
    if (step < 0 || step >= cur) return false;
    auto next = regions; std::vector<int> needAudio;
    if (! history::revert (st[(size_t) step], st[(size_t) step + 1], next, needAudio)) return false;
    pushUndo();
    restoreRegions (std::move (next));
    for (int id : needAudio) if (auto* r = findRegion (id)) setRegionBounds (id, r->start, r->end);      // vuelve a tomar la voz de ese tramo
    return true;
}

//==============================================================================
// SELECCION Y VARIAS ZONAS
//==============================================================================
void Timeline::saveMarker (const juce::String& name)
{
    if (selection.empty() || name.trim().isEmpty()) return;
    for (auto& m : markers) if (m.name == name.trim()) { m.ranges = selection.ranges(); return; }
    markers.push_back ({ name.trim(), selection.ranges() });
}
bool Timeline::recallMarker (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) markers.size())) return false;
    selection.set (markers[(size_t) i].ranges); if (onChange) onChange(); return true;
}

std::vector<int> Timeline::zonesIn (const std::vector<SelRange>& rs) const
{
    std::vector<int> ids;
    for (auto& r : regions) for (auto& q : rs) if (r.start < q.b && r.end > q.a) { ids.push_back (r.id); break; }
    return ids;
}

int Timeline::addZone (juce::int64 a, juce::int64 b, const std::vector<FxLayer>& layers, const MacroList& ms)
{
    if (layers.empty()) return 0;
    const int id = addRegion (a, b, layers[0]);
    if (id == 0) return 0;
    for (auto& r : regions) if (r.id == id) { r.layers = layers; r.macros = ms; }
    requestRender (id);
    return id;
}

std::vector<int> Timeline::applyToRanges (const std::vector<SelRange>& rs, const std::vector<FxLayer>& layers, const MacroList& ms)
{
    std::vector<int> ids;
    if (layers.empty()) return ids;
    for (auto& q : rs)
    {
        int id = 0;
        for (auto& r : regions) if (r.start == q.a && r.end == q.b) id = r.id;
        if (id == 0) id = addZone (q.a, q.b, layers, ms);
        else
            // misma zona: los efectos nuevos entran al final de su cadena. Los macros que traen apuntan a sus capas nuevas
            for (auto& r : regions) if (r.id == id)
            {
                auto add = layers; meta::ensureUids (add); auto extra = ms; int top = 0;
                for (auto& l : r.layers) top = juce::jmax (top, meta::uid (l));
                for (auto& l : add) l.values["uid"] = (float) (meta::uid (l) + top);
                for (auto& m : extra) for (auto& t : m.targets) t.uid += top;
                r.layers.insert (r.layers.end(), add.begin(), add.end());
                for (auto& m : extra) if ((int) r.macros.size() < macros::maxMacros) r.macros.push_back (m);
                requestRender (id);
            }
        if (id != 0) ids.push_back (id);
    }
    if (onChange) onChange();
    return ids;
}

bool Timeline::moveZones (const std::vector<int>& ids, juce::int64 delta)
{
    juce::int64 lo = std::numeric_limits<juce::int64>::max(), hi = 0;
    for (int id : ids) if (auto* r = findRegion (id)) { lo = juce::jmin (lo, r->start); hi = juce::jmax (hi, r->end); }
    if (hi == 0) return false;
    const auto cap = (juce::int64) data.size();
    delta = juce::jlimit (-lo, juce::jmax<juce::int64> (-lo, cap - hi), delta);
    if (delta == 0) return false;
    for (int id : ids) if (auto* r = findRegion (id)) setRegionBounds (id, r->start + delta, r->end + delta);
    return true;
}

bool Timeline::scaleZones (const std::vector<int>& ids, double f)
{
    juce::int64 o = std::numeric_limits<juce::int64>::max(); const auto cap = (juce::int64) data.size();
    for (int id : ids) if (auto* r = findRegion (id)) o = juce::jmin (o, r->start);
    if (f <= 0) return false;
    std::vector<std::pair<int, SelRange>> next;
    for (int id : ids) if (auto* r = findRegion (id))
    {
        const SelRange q { o + std::llround ((double) (r->start - o) * f), o + std::llround ((double) (r->end - o) * f) };
        if (q.b > cap || q.length() < (juce::int64) (0.04 * sr)) return false;             // todas o ninguna
        next.push_back ({ id, q });
    }
    for (auto& [id, q] : next) setRegionBounds (id, q.a, q.b);
    return ! next.empty();
}

std::vector<int> Timeline::duplicateZones (const std::vector<int>& ids, juce::int64 delta)
{
    std::vector<int> out; std::vector<TimelineRegion> src;
    for (int id : ids) if (auto* r = findRegion (id)) { TimelineRegion q; q.start = r->start; q.end = r->end; q.layers = r->layers; q.macros = r->macros; src.push_back (std::move (q)); }
    for (auto& r : src) if (r.start + delta >= 0) if (const int id = addZone (r.start + delta, r.end + delta, r.layers, r.macros)) out.push_back (id);
    if (onChange) onChange();
    return out;
}

void Timeline::removeZones (const std::vector<int>& ids) { for (int id : ids) removeRegion (id); }

std::vector<FxLayer> Timeline::slicedLayers (const std::vector<FxLayer>& in, double from, double to)
{
    auto out = in;
    if (from <= 1.0e-9 && to >= 1.0 - 1.0e-9) return out;
    const float a = (float) from, b = (float) to, w = juce::jmax (1.0e-6f, b - a);
    for (auto& l : out)
    {
        if (l.curve.empty()) continue;
        const Curve c = l.curve; Curve n; n.smooth = c.smooth; n.shape = -1;
        auto add = [&] (float x, float y) { n.pts.push_back ({ juce::jlimit (0.0f, 1.0f, (x - a) / w), y }); };
        // puntos del usuario que caen dentro, mas los del corte; en curvas suaves, unos de apoyo para conservar la forma del tramo cortado
        auto support = [&] (float x0, float x1) { if (c.smooth && x1 - x0 > 1.0e-4f) for (int k = 1; k < 6; ++k) { const float x = x0 + (x1 - x0) * (float) k / 6.0f; add (x, c.eval (x)); } };
        float first = b, last = a;
        for (auto& p : c.pts) if (p.x > a && p.x < b) { first = juce::jmin (first, p.x); last = juce::jmax (last, p.x); }
        add (a, c.eval (a)); support (a, first);
        for (auto& p : c.pts) if (p.x > a && p.x < b) add (p.x, p.y);
        if (last > a) support (last, b);
        add (b, c.eval (juce::jmin (b, 1.0f) - 1.0e-6f));
        l.curve = n;
    }
    return out;
}

ZoneClip Timeline::copyZones (const std::vector<SelRange>& rs) const
{
    ZoneClip c;
    if (rs.empty()) return c;
    const auto o = rs.front().a; c.length = rs.back().b - o;
    for (auto& r : regions)
        for (auto& q : rs)
        {
            const auto a = juce::jmax (r.start, q.a), b = juce::jmin (r.end, q.b);
            if (b - a < (juce::int64) (0.04 * sr)) continue;
            const double len = (double) (r.end - r.start);
            c.items.push_back ({ a - o, b - a, slicedLayers (r.layers, (double) (a - r.start) / len, (double) (b - r.start) / len), r.macros });
        }
    return c;
}

std::vector<int> Timeline::pasteZones (const ZoneClip& c, juce::int64 at)
{
    std::vector<int> out;
    for (auto& i : c.items) if (const int id = addZone (at + i.offset, at + i.offset + i.length, i.layers, i.macros)) out.push_back (id);
    if (onChange) onChange();
    return out;
}

void Timeline::editLayers (int id, const std::function<void (std::vector<FxLayer>&)>& fn)
{
    for (auto& r : regions) if (r.id == id) { fn (r.layers); requestRender (id); }
    if (onChange) onChange();
}

void Timeline::setMacros (int id, const MacroList& ms)
{
    for (auto& r : regions) if (r.id == id) { r.macros = ms; if ((int) r.macros.size() > macros::maxMacros) r.macros.resize ((size_t) macros::maxMacros); meta::ensureUids (r.layers); macros::prune (r.macros, r.layers); }
    if (onChange) onChange();
}

void Timeline::setMacroValue (int id, int k, float v)
{
    for (auto& r : regions)
        if (r.id == id && juce::isPositiveAndBelow (k, (int) r.macros.size()))
        {
            r.macros[(size_t) k].value = juce::jlimit (0.0f, 1.0f, v);
            macros::apply (r.macros[(size_t) k], r.layers);
            requestRender (id);
        }
    if (onChange) onChange();
}

//==============================================================================
// ESCUCHAR SIN APLICAR
//==============================================================================
Timeline::Rendered::Ptr Timeline::sounding (int id, bool withPreview) const
{
    if (withPreview && id == previewId && previewOut != nullptr) return previewOut;
    auto it = rendered.find (id);
    return it != rendered.end() ? it->second : nullptr;
}

void Timeline::setPreview (int id, const std::vector<FxLayer>& layers)
{
    const bool was = previewOut != nullptr;
    const int version = ++previewVersion;
    auto* r = id != 0 && ! layers.empty() ? findRegion (id) : nullptr;
    if (r == nullptr || ! renderFn || sr <= 0 || r->source.getNumSamples() == 0)
    {
        previewId = 0; previewOut = nullptr;
        if (was) { publish(); refreshPlayback(); }
        if (onChange) onChange();
        return;
    }
    if (previewId != id) { previewOut = nullptr; if (was) publish(); }      // de una variacion a otra sigue sonando la anterior hasta que la nueva esta lista
    previewId = id;
    auto src = std::make_shared<juce::AudioBuffer<float>> (r->source);
    const auto start = r->start; const double rate = sr;
    Tempo tempo { bpm, gridOffset }; if (tempoFn) { const auto t = tempoFn(); if (t.bpm > 0) tempo = t; }
    pool.addJob ([=, fn = renderFn, a = alive]
    {
        RenderOut ro; bool ok = true;
        try { fn (RenderIn { *src, layers, rate, tempo, start }, ro); } catch (...) { ok = false; }
        for (int c = 0; c < ro.wet.getNumChannels() && ok; ++c) for (int i = 0; i < ro.wet.getNumSamples(); ++i) if (! std::isfinite (ro.wet.getSample (c, i))) { ok = false; break; }
        Rendered::Ptr out = new Rendered();
        out->wet = std::move (ro.wet); out->wetStart = start + ro.wetOffset; out->dryStart = start; out->dryGain = std::move (ro.dryGain);
        for (auto g : out->dryGain) if (g < 0.9999f) { out->replacesDry = true; break; }
        juce::MessageManager::callAsync ([=]
        {
            if (! a->load() || previewVersion != version || ! ok) return;
            previewOut = out; publish(); refreshPlayback();
            if (onChange) onChange();
        });
    });
    if (onChange) onChange();
}

void Timeline::refreshPlayback()
{
    auto* now = audition.load();
    if (now == nullptr || now->origin < 0 || now->audio.getNumSamples() > (int) (60.0 * sr)) return;
    Audition::Ptr au = new Audition();
    au->origin = now->origin; au->loop = now->loop; au->follow = true; au->pos.store (now->pos.load());
    fillPlayback (*au, now->origin, now->origin + now->audio.getNumSamples());
    graveyardAud.push_back ({ auditionHold, juce::Time::currentTimeMillis() });
    auditionHold = au; audition.store (au.get());
}
