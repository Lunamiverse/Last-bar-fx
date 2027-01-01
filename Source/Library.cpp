#include "Library.h"

using namespace insane;

namespace
{
    juce::Font lab (float h, bool bold = true, float kern = 0.03f) { return art::font (h, bold, kern); }
    const juce::StringArray tabNames { "ALL", "VOCALS", "BEATS", "FX PRESETS", "FAVORITES" };
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    // iconos de genero, caja de 24
    void genreIcon (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path s, f;
        auto ln = [&s] (std::initializer_list<juce::Point<float>> p, bool close = false) { bool first = true; for (auto q : p) { if (first) s.startNewSubPath (q); else s.lineTo (q); first = false; } if (close) s.closeSubPath(); };
        if (id == "starOn")       f.addStar ({ 12, 12.6f }, 5, 4.9f, 11.4f);
        else if (id == "star")    s.addStar ({ 12, 12.6f }, 5, 4.7f, 10.6f);
        else if (id == "crown")   { ln ({ { 3, 18 }, { 2, 6.5f }, { 7.4f, 11 }, { 12, 4 }, { 16.6f, 11 }, { 22, 6.5f }, { 21, 18 } }, true); ln ({ { 4, 21.5f }, { 20, 21.5f } }); }
        else if (id == "diamond") { ln ({ { 6, 3.5f }, { 18, 3.5f }, { 22.5f, 9.4f }, { 12, 21.5f }, { 1.5f, 9.4f } }, true); ln ({ { 1.5f, 9.4f }, { 22.5f, 9.4f } }); ln ({ { 8, 9.4f }, { 12, 21 }, { 16, 9.4f }, { 12, 3.5f }, { 8, 9.4f } }); }
        else if (id == "palm")    { s.startNewSubPath (11, 22); s.quadraticTo (13.4f, 15, 12, 8); for (auto p : { juce::Point<float> (2.5f, 11.5f), { 3, 4.6f }, { 20.5f, 4 }, { 21.5f, 11 }, { 16, 15.5f } }) { s.startNewSubPath (12, 8); s.quadraticTo ((12 + p.x) * 0.5f, juce::jmin (8.0f, p.y) - 3.6f, p.x, p.y); } ln ({ { 7, 22 }, { 16, 22 } }); }
        else if (id == "globe")   { s.addEllipse (2, 2, 20, 20); s.addEllipse (7.6f, 2, 8.8f, 20); ln ({ { 2, 12 }, { 22, 12 } }); ln ({ { 3.8f, 7 }, { 20.2f, 7 } }); ln ({ { 3.8f, 17 }, { 20.2f, 17 } }); }
        else if (id == "heart")   { s.startNewSubPath (12, 21); s.cubicTo (-2.5f, 11.5f, 2.5f, 1.5f, 8, 3.6f); s.quadraticTo (11, 4.6f, 12, 7.4f); s.quadraticTo (13, 4.6f, 16, 3.6f); s.cubicTo (21.5f, 1.5f, 26.5f, 11.5f, 12, 21); s.closeSubPath(); }
        else if (id == "house")   { ln ({ { 1.8f, 12 }, { 12, 2.6f }, { 22.2f, 12 } }); ln ({ { 5, 10.4f }, { 5, 21.4f }, { 19, 21.4f }, { 19, 10.4f } }); ln ({ { 10, 21 }, { 10, 14.6f }, { 14, 14.6f }, { 14, 21 } }); }
        else if (id == "bolt")    ln ({ { 13.5f, 1.8f }, { 4.5f, 13.6f }, { 11.4f, 13.6f }, { 10, 22.2f }, { 19.5f, 9.8f }, { 12.4f, 9.8f } }, true);
        else if (id == "orbit")   { s.addEllipse (8.4f, 8.4f, 7.2f, 7.2f); juce::Path o; o.addEllipse (1.5f, 7.6f, 21, 8.8f); s.addPath (o, juce::AffineTransform::rotation (-0.6f, 12, 12)); }
        else if (id == "grid")    { for (float y : { 2.5f, 13.5f }) for (float x : { 2.5f, 13.5f }) s.addRoundedRectangle (x, y, 8, 8, 1.2f); }
        else if (id == "clock")   { s.addEllipse (2.5f, 2.5f, 19, 19); ln ({ { 12, 6.5f }, { 12, 12 }, { 16, 14.4f } }); }
        else if (id == "user")    { s.addEllipse (8, 3, 8, 8); s.startNewSubPath (3.5f, 21.5f); s.quadraticTo (4.5f, 14.5f, 12, 14.5f); s.quadraticTo (19.5f, 14.5f, 20.5f, 21.5f); }
        else if (id == "folder")  { ln ({ { 2, 20 }, { 2, 4.4f }, { 8.6f, 4.4f }, { 11, 7.4f }, { 20, 7.4f }, { 20, 10.6f } }); ln ({ { 2, 20 }, { 5.6f, 10.6f }, { 23, 10.6f }, { 19.6f, 20 } }, true); }
        else if (id == "search")  { s.addEllipse (2.5f, 2.5f, 14, 14); ln ({ { 15, 15 }, { 22, 22 } }); }
        else if (id == "close")   { ln ({ { 4, 4 }, { 20, 20 } }); ln ({ { 20, 4 }, { 4, 20 } }); }
        else if (id == "load")    { ln ({ { 12, 2.5f }, { 12, 14 } }); ln ({ { 6.5f, 9.5f }, { 12, 15 }, { 17.5f, 9.5f } }); ln ({ { 2.5f, 15 }, { 2.5f, 21 }, { 21.5f, 21 }, { 21.5f, 15 } }); }
        else if (id == "check")   ln ({ { 3.5f, 12.5f }, { 9.5f, 18.5f }, { 20.5f, 6 } });
        else                      f.addEllipse (9.5f, 9.5f, 5, 5);
        const float k = r.getHeight() / 24.0f; const auto T = juce::AffineTransform::scale (k).translated (r.getCentreX() - 12 * k, r.getY());
        g.setColour (c); g.strokePath (s, juce::PathStrokeType (2.1f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), T); g.fillPath (f, T);
    }

    // una "palabra" corta de prueba (dos silabas), para oir que hace cada preset
    const juce::AudioBuffer<float>& testWord()
    {
        static const auto w = []
        {
            const double sr = 44100; const int n = (int) (0.62 * sr); juce::AudioBuffer<float> b (1, n); juce::Random r (5); double ph = 0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr, f = 165 + 22 * std::sin (t * 9) - 40 * t; ph += f / sr; double v = 0;
                for (int h = 1; h < 26; ++h) { const double hz = f * h, a = std::exp (-std::pow ((hz - 560) / 260, 2)) + 0.6 * std::exp (-std::pow ((hz - 1500) / 380, 2)) + 0.25 * std::exp (-std::pow ((hz - 2700) / 500, 2)) + 0.08; v += a * std::sin (juce::MathConstants<double>::twoPi * ph * h) / std::sqrt (h); }
                const double e = 0.55 * std::exp (-std::pow ((t - 0.13) / 0.085, 2)) + std::exp (-std::pow ((t - 0.40) / 0.11, 2));
                b.setSample (0, i, (float) (0.28 * v * e + (r.nextFloat() - 0.5) * 0.10 * std::exp (-std::pow ((t - 0.25) / 0.03, 2))));
            }
            return b;
        }();
        return w;
    }
}

Library::Library (LastBarFXProcessor& p) : proc (p)
{
    // los de la maqueta, en su orden; OTHER abre todos los demas generos reales
    genres = { { "ALL GENRES", "starOn", {} }, { "TRAP", "crown", { "Trap" } }, { "RNB", "diamond", { "R&B" } }, { "REGGAETON", "palm", { U ("Reggaetón") } }, { "HIP HOP", "globe", { "Hip-Hop" } },
               { "POP", "heart", { "Pop" } }, { "HOUSE", "house", { "House" } }, { "ELECTRONIC", "bolt", { "Electronic" } }, { "DANCE", "star", { "Dance" } }, { "EXPERIMENTAL", "orbit", { "Experimental" } } };
    Genre other { "OTHER", "grid", {} }; juce::StringArray main; for (auto& g : genres) main.addArray (g.names);
    for (auto& g : allGenres()) if (! main.contains (g)) other.names.add (g);
    genres.push_back (other);
    for (auto& g : other.names) genres.push_back ({ g.toUpperCase(), "dot", { g } });
    genres.push_back ({ "RECENT", "clock", {}, 1 }); genres.push_back ({ "MY PRESETS", "user", {}, 2 });

    search.setFont (lab (17.0f, false)); search.setTextToShowWhenEmpty ("SEARCH", art::faint); search.setIndents (4, 4);
    for (auto id : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId }) search.setColour (id, juce::Colours::transparentBlack);
    search.onTextChange = [this] { scroll = scrollTo = 0; refresh(); };
    search.onEscapeKey = [this] { search.setText ({}); search.setVisible (false); repaint(); if (auto* t = getTopLevelComponent()) t->grabKeyboardFocus(); };
    search.onFocusLost = [this] { if (search.isEmpty()) { search.setVisible (false); repaint(); } };
    addChildComponent (search);
    for (auto* e : { &nameEd, &descEd })
    {
        e->setFont (lab (17.0f, false)); e->setIndents (10, 7); e->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c0911)); e->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a3344));
        e->setColour (juce::TextEditor::focusedOutlineColourId, art::lime.withAlpha (0.8f)); e->onEscapeKey = [this] { closeSave(); }; addChildComponent (*e);
    }
    nameEd.setTextToShowWhenEmpty ("Nombre de tu cadena", art::faint); nameEd.setInputRestrictions (48); nameEd.onReturnKey = [this] { commitSave(); };
    descEd.setTextToShowWhenEmpty ("Descripcion (opcional)", art::faint); descEd.setMultiLine (true); descEd.setInputRestrictions (160);
    setWantsKeyboardFocus (true);
    proc.presets.addChangeListener (this);
}
Library::~Library() { proc.presets.removeChangeListener (this); pool.removeAllJobs (true, 4000); }

//==============================================================================
juce::Rectangle<float> Library::panel() const { return { 112, 2, 1084, 438 }; }
juce::Rectangle<float> Library::genreBox() const { const auto p = panel(); return { p.getX() + 12, p.getY() + 92, 158, 334 }; }
juce::Rectangle<float> Library::listBox() const { const auto p = panel(); return { p.getX() + 176, p.getY() + 97, 540, 329 }; }
juce::Rectangle<float> Library::detailBox() const { const auto p = panel(); return { p.getX() + 724, p.getY() + 97, 348, 329 }; }
juce::Rectangle<float> Library::loadRect() const { const auto d = detailBox(); return { d.getRight() - 184, d.getBottom() - 52, 178, 46 }; }
juce::Rectangle<float> Library::saveRect() const { const auto d = detailBox(); return { d.getX() + 6, d.getBottom() - 52, 150, 46 }; }
juce::Rectangle<float> Library::saveOkRect() const { return loadRect(); }
juce::Rectangle<float> Library::saveCancelRect() const { return saveRect(); }
juce::Rectangle<float> Library::saveGenreRect() const { const auto d = detailBox(); return { d.getX() + 16, d.getY() + 96, d.getWidth() - 32, 34 }; }
juce::Rectangle<float> Library::searchRect() const { const auto p = panel(); return { p.getRight() - (search.isVisible() ? 192.0f : 102.0f), p.getY() + 46, search.isVisible() ? 180.0f : 84.0f, 42 }; }
juce::Rectangle<float> Library::tabRect (int i) const { static const float c[] = { 211, 299, 390, 493, 612 }, w[] = { 64, 84, 76, 112, 104 }; const auto p = panel(); return { p.getX() + c[i] - w[i] * 0.5f, p.getY() + 50, w[i], 35 }; }
juce::Rectangle<float> Library::genreRect (int i) const { const auto b = genreBox(); return { b.getX(), b.getY() + 4 + (float) i * 36.0f - gScroll, b.getWidth(), 35 }; }
juce::Rectangle<float> Library::rowRect (int i) const { const auto b = listBox(); return { b.getX() + 7, b.getY() + 6 + (float) i * 39.6f - scroll, b.getWidth() - 14, 39.6f }; }
juce::Rectangle<float> Library::tileRect() const { return { 8, 54, 92, 78 }; }
bool Library::hitTest (int x, int y) { return panel().contains ((float) x, (float) y) || tileRect().contains ((float) x, (float) y) || x < 112; }

Library::Hit Library::hitAt (juce::Point<float> p) const
{
    const auto P = panel();
    if (tileRect().contains (p)) return { Hit::tile, 0 };
    if (juce::Rectangle<float> (P.getRight() - 54, P.getY() + 6, 44, 40).contains (p)) return { Hit::close, 0 };
    if (searchRect().contains (p)) return { Hit::search, 0 };
    for (int i = 0; i < 5; ++i) if (tabRect (i).contains (p)) return { Hit::tab, i };
    if (saving)
    {
        if (saveOkRect().contains (p)) return { Hit::saveOk, 0 };
        if (saveCancelRect().contains (p)) return { Hit::saveCancel, 0 };
        if (saveGenreRect().contains (p)) return { Hit::saveGenre, 0 };
        if (detailBox().contains (p)) return {};
    }
    if (loadRect().contains (p)) return { Hit::load, 0 };
    if (canSave && saveRect().contains (p)) return { Hit::save, 0 };
    if (genreBox().contains (p)) for (int i = 0; i < (int) genres.size(); ++i) if (genreRect (i).contains (p)) return { Hit::genre, i };
    if (listBox().contains (p)) for (int i = 0; i < keys.size(); ++i) if (rowRect (i).contains (p)) return { p.x > rowRect (i).getRight() - 46 ? Hit::star : Hit::row, i };
    return {};
}

//==============================================================================
// ALL y FAVORITES son literales. Las otras tres miran lo que el preset hace de verdad:
//   VOCALS     transforma la voz (pitch, armonia, distorsion, lo-fi)
//   BEATS      trabaja a tiempo con el beat (stutter o delay sincronizado)
//   FX PRESETS ambiente (reverb, reverse, congelados)
bool Library::inTab (const TailPreset& p) const
{
    const auto t = p.effectTypes();
    switch (tab)
    {
        case Tab::vocals: return t.contains ("Pitch") || t.contains (U ("Armonía")) || t.contains (U ("Distorsión")) || t.contains ("Lo-Fi");
        case Tab::beats:  return t.contains ("Stutter") || (t.contains ("Delay") && p.get ("echoSync") > 0.5f);
        case Tab::fx:     return t.contains ("Reverb") || t.contains ("Reverse") || t.contains ("Especial");
        default: return true;
    }
}
juce::String Library::chainGenre (const juce::String& g)
{
    if (g.equalsIgnoreCase ("EDM")) return "Electronic";
    for (auto& a : allGenres()) if (a.equalsIgnoreCase (g) || (g.equalsIgnoreCase ("REGGAETON") && a.startsWith ("Reggaet"))) return a;
    return g;
}
Library::Info Library::info (const juce::String& k) const
{
    Info i;
    if (ChainPresets::isKey (k))
    {
        if (auto* c = proc.chains.find (k))
        {
            i.ok = i.chain = true; i.own = ! c->factory; i.name = c->factory ? c->name.toLowerCase() : c->name; i.desc = c->description; i.fx = c->effects(); i.family = "FX Chain"; if (c->genre.isNotEmpty()) i.genres.add (chainGenre (c->genre));
            for (auto& l : c->layers) i.ids.add (l.presetKey.startsWith ("fx:") ? l.presetKey.substring (3) : juce::String ("preset"));
            if (c->factory) { auto w = juce::StringArray::fromTokens (i.name, " ", ""); for (auto& x : w) x = x.substring (0, 1).toUpperCase() + x.substring (1); i.name = w.joinIntoString (" "); }
        }
    }
    else if (auto* p = proc.presets.find (k)) { i.ok = true; i.own = p->isUser; i.name = p->name; i.desc = p->autoDescription(); i.genres = p->genres; i.family = p->family; }
    return i;
}
void Library::openSave() { saving = true; nameEd.setText ({}, false); descEd.setText ({}, false); if (genres[(size_t) genre].names.size() == 1) saveGenre = genres[(size_t) genre].names[0]; nameEd.setVisible (true); descEd.setVisible (true); nameEd.grabKeyboardFocus(); repaint(); }
void Library::closeSave() { saving = false; nameEd.setVisible (false); descEd.setVisible (false); grabKeyboardFocus(); repaint(); }
void Library::commitSave()
{
    if (nameEd.getText().trim().isEmpty()) { nameEd.grabKeyboardFocus(); return; }
    const auto k = onSaveChain ? onSaveChain (nameEd.getText(), saveGenre, descEd.getText().trim()) : juce::String(); if (k.isEmpty()) return;
    closeSave(); tab = Tab::all; genre = 0; search.setText ({}, false); current = k; scroll = scrollTo = 0; small.erase (k); large.erase (k); asked.removeString (k); { const juce::ScopedLock sl (lock); envs.erase (k); } refresh();
}
void Library::chooseGenre()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); juce::StringArray names; for (auto& g : genres) if (g.names.size() == 1 && ! names.contains (g.names[0])) names.add (g.names[0]);
    for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, names[i] == saveGenre);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (saveGenreRect().toNearestInt())), [names, safe = juce::Component::SafePointer<Library> (this)] (int r) { if (safe != nullptr && r > 0) { safe->saveGenre = names[r - 1]; safe->repaint(); } });
}
void Library::refresh()
{
    PresetManager::Query q; const auto& g = genres[(size_t) genre];
    q.section = tab == Tab::favorites ? PresetManager::Section::Favourites : g.special == 1 ? PresetManager::Section::Recent : g.special == 2 ? PresetManager::Section::User : PresetManager::Section::All;
    q.genres = g.names; q.search = search.getText().trim();
    keys.clear(); juce::StringArray rest;
    for (auto& k : proc.presets.filter (q)) if (auto* p = proc.presets.find (k))
    {
        if (! inTab (*p)) continue;
        if (tab == Tab::favorites && g.special == 1 && ! proc.presets.getRecent().contains (k)) continue;
        if (tab == Tab::favorites && g.special == 2 && ! p->isUser) continue;
        if (g.special == 0 && tab != Tab::favorites && p->family == "Vocal FX") keys.add (k); else rest.add (k);           // los INSANE primero
    }
    // las cadenas completas: las tuyas primero, luego las de fabrica
    juce::StringArray mine, made;
    for (auto& k : proc.chains.keys())
    {
        const auto i = info (k); const bool fav = proc.presets.isFavourite (k), beat = i.ids.contains ("stutter") || i.ids.contains ("rhythm") || i.ids.contains ("chop") || i.ids.contains ("seq") || i.ids.contains ("gate") || i.ids.contains ("slice");
        bool in = tab == Tab::all || tab == Tab::fx || (tab == Tab::beats && beat) || (tab == Tab::favorites && fav);
        if (g.special == 1) in = in && proc.presets.getRecent().contains (k); else if (g.special == 2) in = in && i.own;
        else if (! g.names.isEmpty())
        {
            bool any = false, known = false; for (auto& x : i.genres) { any = any || g.names.contains (x); known = known || allGenres().contains (x); }
            in = in && (any || (g.label == "OTHER" && ! known));
        }
        if (q.search.isNotEmpty()) in = in && (i.name + " " + i.desc + " " + i.genres.joinIntoString (" ") + " " + i.fx.joinIntoString (" ")).containsIgnoreCase (q.search);
        if (in) (i.own ? mine : made).add (k);
    }
    mine.addArray (keys); keys = mine; keys.addArray (made); keys.addArray (rest);
    if (! keys.contains (current)) current = keys.isEmpty() ? juce::String() : keys[0];
    scrollTo = juce::jlimit (0.0f, juce::jmax (0.0f, (float) keys.size() * 39.6f - (listBox().getHeight() - 12)), scrollTo);
    repaint();
}
void Library::setTab (Tab t) { tab = t; scroll = scrollTo = 0; refresh(); }
void Library::setGenre (int i)
{
    genre = juce::jlimit (0, (int) genres.size() - 1, i); scroll = scrollTo = 0;
    if (genres[(size_t) genre].label == "OTHER") gScrollTo = (float) genre * 36.0f;      // ensena los demas generos
    refresh();
}
void Library::setSearch (const juce::String& s) { search.setText (s, juce::dontSendNotification); refresh(); }
void Library::open (const juce::String& k)
{
    search.setText ({}, juce::dontSendNotification); search.setVisible (false); tab = Tab::all; genre = 0; gScroll = gScrollTo = scroll = scrollTo = 0;
    saving = false; nameEd.setVisible (false); descEd.setVisible (false);
    if (info (k).ok) current = k; refresh();
    if (const int i = keys.indexOf (current); i > 7) { scrollTo = (float) (i - 3) * 39.6f; scroll = scrollTo; refresh(); scroll = scrollTo; }
}
void Library::loadSelected() { if (current.isNotEmpty() && onLoad) { onLoad (current); pulse = 1; } }

//==============================================================================
void Library::request (const juce::String& key)
{
    if (asked.contains (key)) return; asked.add (key);
    std::vector<FxLayer> ls; if (auto* ch = ChainPresets::isKey (key) ? proc.chains.find (key) : nullptr) ls = ch->layers; else { auto layer = proc.makeLayer (key); layer.values["mix"] = 1.0f; ls.push_back (layer); }
    pool.addJob ([this, key, ls]
    {
        const double sr = 44100; const auto& w = testWord(); Timeline::RenderOut o; LastBarFXProcessor::renderLayers ({ w, ls, sr, { 120.0, 0 }, 0 }, o);
        constexpr int N = 240; const double span = 3.0 * sr; Env e; e.h.resize (N); e.b.resize (N); const int pre = (int) (0.1 * sr);
        auto at = [&] (int i) { float v = 0; if (i >= 0 && i < w.getNumSamples()) v = w.getSample (0, i) * (i < (int) o.dryGain.size() ? o.dryGain[(size_t) i] : 1.0f); const auto q = i - (int) o.wetOffset; if (q >= 0 && q < o.wet.getNumSamples()) v += 0.5f * (o.wet.getSample (0, q) + o.wet.getSample (o.wet.getNumChannels() - 1, q)); return v; };
        float mx = 0.02f;
        for (int c = 0; c < N; ++c)
        {
            const int i0 = (int) (span * c / N) - pre, i1 = (int) (span * (c + 1) / N) - pre; float s = 0, d = 0, a = 1.0e-4f, l = at (i0 - 1);
            for (int i = i0; i < i1; ++i) { const float v = at (i); s += v * v; d += std::abs (v - l); a += std::abs (v); l = v; }
            e.h[(size_t) c] = std::sqrt (s / (float) (i1 - i0)); e.b[(size_t) c] = juce::jlimit (0.0f, 1.0f, (d / a - 0.06f) * 1.6f); mx = juce::jmax (mx, e.h[(size_t) c]);
        }
        for (auto& h : e.h) h = std::pow (h / mx, 0.48f);
        { const juce::ScopedLock sl (lock); envs[key] = std::move (e); } ++arrived;
    });
}
bool Library::wavesReady() const { return pool.getNumJobs() == 0; }

const juce::Image* Library::wave (const juce::String& key, bool big)
{
    auto& cache = big ? large : small; if (auto it = cache.find (key); it != cache.end()) return &it->second;
    Env e; { const juce::ScopedLock sl (lock); auto it = envs.find (key); if (it == envs.end()) { request (key); return nullptr; } e = it->second; }
    HeatWave w; const int W = big ? 262 : 220, H = big ? 130 : 84; w.setSize (W, H); juce::Random r (key.hashCode()); const float tint = r.nextFloat();
    // la forma es la cola real; el color viaja de un extremo a otro de la paleta, con un tono propio de cada preset
    for (int x = 0; x < W; ++x)
    {
        const float u = (float) x / W; const int i = juce::jmin (239, (int) (u * 240)); auto& c = w.cols[(size_t) x]; c.h = e.h[(size_t) i] * 0.95f;
        c.bright = tint + 0.42f * u + 0.16f * e.b[(size_t) i];
    }
    juce::Image im; for (int k = 0; k < 8; ++k) im = w.render (tint * 9.0, 0.03f, -1, 0, 0);
    im = im.createCopy();
    return &(cache[key] = im);
}

bool Library::tick (float)
{
    bool ch = false;
    for (auto [v, t] : { std::pair<float*, float> (&scroll, scrollTo), { &gScroll, gScrollTo } }) if (std::abs (*v - t) > 0.3f) { *v += (t - *v) * 0.35f; ch = true; } else if (! juce::exactlyEqual (*v, t)) { *v = t; ch = true; }
    if (pulse > 0.01f) { pulse *= 0.9f; ch = true; }
    if (const int a = arrived.load(); a != seen) { seen = a; ch = true; }
    if (ch) repaint();
    return ch;
}

//==============================================================================
void Library::resized()
{
    const auto d = detailBox(); nameEd.setBounds (juce::Rectangle<float> (d.getX() + 16, d.getY() + 50, d.getWidth() - 32, 34).toNearestInt()); descEd.setBounds (juce::Rectangle<float> (d.getX() + 16, d.getY() + 142, d.getWidth() - 32, 118).toNearestInt());
    search.setBounds (juce::Rectangle<float> (panel().getRight() - 184, panel().getY() + 52, 128, 30).toNearestInt()); }

void Library::paint (juce::Graphics& g)
{
    const auto P = panel(); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // columna izquierda: la casilla encendida y su perilla, como en la maqueta
    {
        art::drawTile (g, tileRect(), false, 1.0f); art::drawTile (g, tileRect(), true, 1.0f);
        const auto t = tileRect(); art::drawFxIcon (g, tileFx, { t.getCentreX() - 17, t.getY() + 11, 34, 34 }, art::fxColours (tileFx).a, art::fxColours (tileFx).b, 1.6f);
        g.setFont (lab (tileName.length() > 8 ? 14.0f : 17.0f)); art::neonText (g, tileName, t.withTrimmedTop (48).withHeight (22), juce::Colour (0xffd4ff9a), juce::Justification::centred, 0.6f);
        // cuerpo de la perilla: el mismo de la foto
        const auto k = knobArea().translated (-area().getX(), -area().getY()).toFloat(); const float f = k.getWidth() / 170.0f; const juce::Point<float> kc = k.getCentre();
        juce::ignoreUnused (f);
        g.setFont (lab (17.0f)); art::neonText (g, "INTENSITY", { kc.x - 50, kc.y + 62, 100, 20 }, art::text, juce::Justification::centred, 0.2f);
        g.setColour (art::dim); g.setFont (lab (19.0f)); g.drawText ("-", juce::Rectangle<float> (kc.x - 52, kc.y + 42, 14, 18), juce::Justification::centred); g.drawText ("+", juce::Rectangle<float> (kc.x + 38, kc.y + 42, 14, 18), juce::Justification::centred);
    }

    // panel: vidrio negro, filo de neon que pasa de verde a rosa
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff09070d), 0, P.getY(), juce::Colour (0xff030205), 0, P.getBottom(), false)); g.fillRoundedRectangle (P, 22);
    {
        juce::Path p; p.addRoundedRectangle (P.reduced (2), 20); juce::ColourGradient e (art::lime, P.getX(), P.getBottom(), juce::Colour (0xffff4ae0), P.getRight(), P.getY(), false); e.addColour (0.55, juce::Colour (0xffb9ff6a)); e.addColour (0.80, juce::Colour (0xffd65ae8));
        for (auto [w, a] : { std::pair<float, float> (10, 0.10f), { 5.5f, 0.22f }, { 2.2f, 1.0f } }) { auto q = e; q.multiplyOpacity (a); g.setGradientFill (q); g.strokePath (p, juce::PathStrokeType (w)); }
    }
    auto box = [&g] (juce::Rectangle<float> r, float rad) { g.setColour (juce::Colour (0xff060409)); g.fillRoundedRectangle (r, rad); g.setColour (juce::Colour (0xff3a3344)); g.drawRoundedRectangle (r, rad, 1.1f); };
    genreIcon (g, "folder", { P.getX() + 28, P.getY() + 17, 27, 27 }, juce::Colours::white.withAlpha (0.92f));
    g.setFont (lab (27.0f, true, 0.035f)); art::neonText (g, "LIBRARY", { P.getX() + 70, P.getY() + 14, 200, 32 }, art::lime, juce::Justification::centredLeft, 0.5f);
    genreIcon (g, "close", { P.getRight() - 42, P.getY() + 18, 18, 18 }, juce::Colours::white.withAlpha (hover.kind == Hit::close ? 1.0f : 0.8f));

    // pestanas
    box ({ P.getX() + 176, P.getY() + 46, 494, 42 }, 15);
    for (int i = 0; i < 5; ++i)
    {
        const auto r = tabRect (i); const bool on = i == (int) tab, ov = hover == Hit { Hit::tab, i };
        if (on) { g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3fae12), 0, r.getY(), juce::Colour (0xff1c6a08), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 15); art::neonRect (g, r, 15, art::lime, art::green, 1.8f, 0.8f); }
        g.setColour (on ? juce::Colour (0xfff4ffe2) : ov ? art::text : art::text.withAlpha (0.66f)); g.setFont (lab (17.5f, on, 0.03f)); g.drawText (tabNames[i], r, juce::Justification::centred);
    }
    box (searchRect(), 15);
    { const auto r = searchRect(); genreIcon (g, "search", { r.getRight() - 54, r.getCentreY() - 11.5f, 23, 23 }, search.getText().isNotEmpty() ? art::lime : juce::Colours::white.withAlpha (hover.kind == Hit::search ? 1.0f : 0.7f)); }

    // generos
    {
        juce::Graphics::ScopedSaveState ss (g); const auto b = genreBox(); g.reduceClipRegion (b.toNearestInt());
        for (int i = 0; i < (int) genres.size(); ++i)
        {
            const auto r = genreRect (i); if (r.getBottom() < b.getY() || r.getY() > b.getBottom()) continue; const bool on = i == genre, ov = hover == Hit { Hit::genre, i };
            if (on) { const auto q = r.reduced (1, 0); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c8a0c), 0, q.getY(), juce::Colour (0xff164f06), 0, q.getBottom(), false)); g.fillRoundedRectangle (q, 9); g.setColour (art::lime.withAlpha (0.65f)); g.drawRoundedRectangle (q.reduced (0.6f), 9, 1.1f); }
            const bool sub = genres[(size_t) i].icon == "dot"; genreIcon (g, genres[(size_t) i].icon, { r.getX() + 10, r.getCentreY() - 10.5f, 21, 21 }, (on ? juce::Colour (0xffe6ff9a) : art::lime).withMultipliedAlpha (sub ? 0.6f : 1.0f));
            g.setColour (on ? juce::Colour (0xfff2ffdc) : ov ? juce::Colours::white : art::text.withAlpha (0.78f)); g.setFont (lab (17.5f, on, 0.02f)); g.drawFittedText (genres[(size_t) i].label, r.withTrimmedLeft (44).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
        if (gScroll < (float) genres.size() * 36.0f - b.getHeight() - 4)
        {   // hay mas abajo
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x00050307), 0, b.getBottom() - 22, juce::Colour (0xff050307), 0, b.getBottom(), false)); g.fillRect (b.withTop (b.getBottom() - 22));
            juce::Path a; a.addTriangle (b.getCentreX() - 6, b.getBottom() - 9, b.getCentreX() + 6, b.getBottom() - 9, b.getCentreX(), b.getBottom() - 3); g.setColour (art::lime.withAlpha (0.8f)); g.fillPath (a);
        }
    }

    // lista
    const auto L = listBox(); box (L, 14);
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (L.reduced (1, 3).toNearestInt());
        for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < keys.size(); ++i)
        {
            const bool sel = keys[i] == current; if (sel != (pass == 1)) continue;
            const auto r = rowRect (i); if (r.getBottom() < L.getY() || r.getY() > L.getBottom()) continue; const bool ov = (hover.kind == Hit::row || hover.kind == Hit::star) && hover.i == i;
            if (sel) { const auto q = r.reduced (1, 0.5f); g.setColour (juce::Colour (0xff0a1405)); g.fillRoundedRectangle (q, 9); art::neonRect (g, q, 9, art::lime, art::green, 1.7f, 0.75f); }
            else { if (ov) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (r.reduced (2), 8); } if (i + 1 >= keys.size() || keys[i + 1] != current) { g.setColour (juce::Colour (0xff2a2433)); g.fillRect (r.getX() + 6, r.getBottom() - 0.5f, r.getWidth() - 12, 1.0f); } }
            if (auto* im = wave (keys[i], false)) g.drawImage (*im, { r.getX() + 9, r.getCentreY() - 18, 98, 36 }); else { g.setColour (art::violet.withAlpha (0.3f)); g.fillRect (r.getX() + 14, r.getCentreY() - 0.5f, 84.0f, 1.0f); }
            const auto p = info (keys[i]); if (! p.ok) continue;
            g.setColour (juce::Colours::white.withAlpha (sel || ov ? 1.0f : 0.90f)); g.setFont (lab (18.5f, false, 0.005f)); if (p.chain)
            {   // los efectos de la cadena, en su orden y con su color
                float x = r.getRight() - 62; for (int k = p.ids.size(); --k >= 0;) { art::drawFxIcon (g, p.ids[k], { x - 18, r.getCentreY() - 9, 18, 18 }, art::fxColours (p.ids[k]).a, art::fxColours (p.ids[k]).b, 0.6f); x -= 26; }
                g.setColour (juce::Colours::white.withAlpha (sel || ov ? 1.0f : 0.90f)); g.setFont (lab (18.5f, false, 0.005f));
            }
            g.drawFittedText (p.name, r.withTrimmedLeft (120).withTrimmedRight (48).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            const bool fav = proc.presets.isFavourite (keys[i]), so = hover == Hit { Hit::star, i }; genreIcon (g, fav ? "starOn" : "star", { r.getRight() - 39, r.getCentreY() - 13, 25, 25 }, fav ? juce::Colour (0xffd8ff4a) : juce::Colours::white.withAlpha (so ? 1.0f : 0.62f));
        }
        if (keys.isEmpty()) { g.setColour (art::dim); g.setFont (lab (18.0f, false)); g.drawFittedText (tab == Tab::favorites ? "Toca la estrella de un preset y aparece aqui." : genres[(size_t) genre].special == 2 ? "Aun no has guardado presets propios." : "Nada con ese filtro.", L.reduced (30).toNearestInt(), juce::Justification::centred, 3); }
    }
    if (const float tot = (float) keys.size() * 39.6f, vis = L.getHeight() - 12; tot > vis) { const float h = juce::jmax (26.0f, vis * vis / tot); g.setColour (art::lime.withAlpha (0.45f)); g.fillRoundedRectangle (L.getRight() - 5, L.getY() + 6 + (vis - h) * scroll / (tot - vis), 2.4f, h, 1.2f); }

    // ficha
    const auto D = detailBox(); box (D, 14); const float x = D.getX() + 18, w = D.getWidth() - 36;
    if (saving)
    {
        g.setColour (juce::Colours::white); g.setFont (lab (20.0f, true, 0.01f)); g.drawText ("SAVE FX CHAIN", juce::Rectangle<float> (x, D.getY() + 14, w, 24), juce::Justification::centredLeft);
        const auto r = saveGenreRect(); g.setColour (juce::Colour (0xff0c0911)); g.fillRect (r); g.setColour (juce::Colour (0xff3a3344)); g.drawRect (r, 1.0f);
        g.setColour (art::text); g.setFont (lab (17.0f, false)); g.drawText (saveGenre, r.withTrimmedLeft (11), juce::Justification::centredLeft); g.setColour (art::lime); { juce::Path v; v.addTriangle (r.getRight() - 24, r.getCentreY() - 3, r.getRight() - 12, r.getCentreY() - 3, r.getRight() - 18, r.getCentreY() + 4); g.fillPath (v); }
        for (int k = 0; k < 2; ++k)
        {
            const auto b = (k ? saveOkRect() : saveCancelRect()).reduced (3); const bool ov = hover.kind == (k ? Hit::saveOk : Hit::saveCancel); const auto c = k ? art::lime : art::violet;
            g.setColour (c.withAlpha (ov ? 0.24f : 0.10f)); g.fillRoundedRectangle (b, 17); if (k) art::neonRect (g, b, 17, art::lime, art::green, 2.0f, 0.9f); else { g.setColour (c.withAlpha (0.8f)); g.drawRoundedRectangle (b, 17, 1.3f); }
            g.setFont (lab (18.0f, true, 0.02f)); g.setColour (k ? art::lime : art::text.withAlpha (0.85f)); g.drawText (k ? "SAVE" : "CANCEL", b, juce::Justification::centred);
        }
    }
    else if (const auto p = info (current); p.ok)
    {
        if (auto* im = wave (current, true)) g.drawImage (*im, { D.getX() + 7, D.getY() + 10, D.getWidth() - 14, 126 });
        g.setColour (juce::Colours::white); g.setFont (lab (22.0f, true, 0.005f)); g.drawFittedText (p.name, juce::Rectangle<float> (x, D.getY() + 142, w, 26).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        juce::StringArray g2; for (auto& s : p.genres) { if (g2.size() == 2) break; g2.add (s.trim()); } const auto sub = (g2.isEmpty() ? juce::String (p.own ? "My preset" : "INSANE") : g2.joinIntoString (", ")) + U ("  •  ") + (p.family.isNotEmpty() ? p.family : juce::String ("Vocal FX"));
        g.setColour (art::text.withAlpha (0.8f)); g.setFont (lab (17.0f, false, 0.005f)); g.drawFittedText (sub, juce::Rectangle<float> (x, D.getY() + 168, w, 22).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (juce::Colour (0xff2a2433)); g.fillRect (x, D.getY() + 196, w, 1.0f); g.setColour (art::lime.withAlpha (0.8f)); g.fillRect (x, D.getY() + 195.5f, 7.0f, 2.0f);
        g.setColour (art::text.withAlpha (0.62f)); g.setFont (lab (16.5f, false, 0.005f)); g.drawFittedText (p.desc, juce::Rectangle<float> (x, D.getY() + 204, w, p.chain ? 42.0f : 66.0f).toNearestInt(), juce::Justification::topLeft, p.chain ? 2 : 3, 0.9f);
        if (p.chain) { g.setColour (art::lime.withAlpha (0.85f)); g.setFont (lab (15.0f, true, 0.02f)); g.drawFittedText (p.fx.joinIntoString ("  >  "), juce::Rectangle<float> (x, D.getY() + 248, w, 20).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f); }
        if (canSave)
        {
            const auto q = saveRect().reduced (3); g.setColour (art::violet.withAlpha (hover.kind == Hit::save ? 0.26f : 0.10f)); g.fillRoundedRectangle (q, 17); g.setColour (art::violet.brighter (0.3f)); g.drawRoundedRectangle (q, 17, 1.3f);
            g.setColour (art::text.withAlpha (0.92f)); g.setFont (lab (17.0f, true, 0.02f)); g.drawText ("SAVE CHAIN", q, juce::Justification::centred);
        }
        const auto b = loadRect(); const bool ov = hover.kind == Hit::load, done = loadedKey == current;
        g.setGradientFill (juce::ColourGradient (art::green.withAlpha (0.06f + (ov ? 0.16f : 0) + 0.4f * pulse), 0, b.getY(), art::green.withAlpha (0.18f + (ov ? 0.16f : 0) + 0.4f * pulse), 0, b.getBottom(), false)); g.fillRoundedRectangle (b.reduced (3), 17); art::neonRect (g, b.reduced (3), 17, art::lime, art::green, 2.0f, 0.9f + 0.5f * pulse + (ov ? 0.3f : 0));
        genreIcon (g, done ? "check" : "load", { b.getX() + 20, b.getCentreY() - 10, 20, 20 }, art::lime); g.setFont (lab (18.0f, true, 0.02f)); art::neonText (g, done ? "LOADED" : "LOAD PRESET", b.withTrimmedLeft (44).withTrimmedRight (8), art::lime, juce::Justification::centred, 0.5f);
    }
}

//==============================================================================
void Library::mouseMove (const juce::MouseEvent& e) { const auto h = hitAt (e.position); if (! (h == hover)) { hover = h; repaint(); } setMouseCursor (h.kind == Hit::none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor); }
void Library::mouseExit (const juce::MouseEvent&) { hover = {}; repaint(); }
void Library::mouseDown (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.position); grabKeyboardFocus();
    switch (h.kind)
    {
        case Hit::close: case Hit::tile: if (onClose) onClose(); break;
        case Hit::tab: setTab ((Tab) h.i); break;
        case Hit::genre: setGenre (h.i); break;
        case Hit::search: search.setVisible (true); search.grabKeyboardFocus(); repaint(); break;
        case Hit::star: { const auto k = keys[h.i]; proc.presets.toggleFavourite (k); repaint(); break; }
        case Hit::row:
            current = keys[h.i]; repaint();
            if (e.mods.isPopupMenu() && info (current).chain && info (current).own)
            {
                juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addItem (1, "Borrar esta cadena");
                m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [k = current, safe = juce::Component::SafePointer<Library> (this)] (int r) { if (safe != nullptr && r == 1 && safe->proc.chains.remove (k)) safe->refresh(); });
            }
            break;
        case Hit::load: loadSelected(); break;
        case Hit::save: openSave(); break;
        case Hit::saveOk: commitSave(); break;
        case Hit::saveCancel: closeSave(); break;
        case Hit::saveGenre: chooseGenre(); break;
        case Hit::none: break;
    }
}
void Library::mouseDoubleClick (const juce::MouseEvent& e) { if (hitAt (e.position).kind == Hit::row) loadSelected(); }
void Library::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (genreBox().contains (e.position)) gScrollTo = juce::jlimit (0.0f, juce::jmax (0.0f, (float) genres.size() * 36.0f + 8 - genreBox().getHeight()), gScrollTo - w.deltaY * 260.0f);
    else scrollTo = juce::jlimit (0.0f, juce::jmax (0.0f, (float) keys.size() * 39.6f - (listBox().getHeight() - 12)), scrollTo - w.deltaY * 320.0f);
}
bool Library::keyPressed (const juce::KeyPress& k)
{
    const int d = k.isKeyCode (juce::KeyPress::downKey) ? 1 : k.isKeyCode (juce::KeyPress::upKey) ? -1 : 0;
    if (d != 0 && ! keys.isEmpty())
    {
        const int i = juce::jlimit (0, keys.size() - 1, keys.indexOf (current) + d); current = keys[i]; const float y = (float) i * 39.6f, vis = listBox().getHeight() - 12;
        if (y < scrollTo) scrollTo = y; else if (y + 39.6f > scrollTo + vis) scrollTo = y + 39.6f - vis; repaint(); return true;
    }
    if (k.isKeyCode (juce::KeyPress::returnKey)) { loadSelected(); return true; }
    return false;
}
