#include "StudioEditor.h"
#include "FxEngines.h"

// Las partes vivas de la pantalla: onda, linea de compases, casillas, perillas, luces e intro.
using namespace insane;

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    float clamp01 (double v) { return (float) juce::jlimit (0.0, 1.0, v); }
    float ease (float x) { return x * x * (3 - 2 * x); }
    bool approach (float& v, float target, float k)
    {
        if (std::abs (v - target) < 0.004f) { const bool ch = ! juce::exactlyEqual (v, target); v = target; return ch; }
        v += (target - v) * k; return true;
    }
    juce::String clockText (double sec)
    {
        const int s = (int) std::floor (juce::jmax (0.0, sec));
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    }
    const juce::Font lab (float h, bool bold = true, float kern = 0.04f) { return art::font (h, bold, kern); }
}

//==============================================================================
//  Apariencia de la consola, menus y ayudas
//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, art::ink);
    setColour (juce::PopupMenu::textColourId, art::text);
    setColour (juce::PopupMenu::headerTextColourId, art::lime);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, art::green.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, art::ink);
    setColour (juce::TextEditor::textColourId, art::text);
    setColour (juce::TextEditor::outlineColourId, art::lineC);
    setColour (juce::TextEditor::focusedOutlineColourId, art::lime.withAlpha (0.7f));
    setColour (juce::CaretComponent::caretColourId, art::lime);
    setColour (juce::TextEditor::highlightColourId, art::green.withAlpha (0.3f));
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const bool on = s.isEnabled(), over = on && s.isMouseOverOrDragging();
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (on ? 1.0f : 0.3f);
    const float d = (float) juce::jmin (w, h); const juce::Point<float> c ((float) x + w * 0.5f, (float) y + h * 0.5f);
    const float R = d * 0.5f - 10.0f, ang = a0 + pos * (a1 - a0), body = R * 0.74f;
    juce::Path tr; tr.addCentredArc (c.x, c.y, R, R, 0, a0, a1, true);
    g.setColour (art::lineC); g.strokePath (tr, juce::PathStrokeType (2.0f));
    juce::Path arc; arc.addCentredArc (c.x, c.y, R, R, 0, a0, juce::jmax (a0 + 0.01f, ang), true);
    art::neonPath (g, arc, col.brighter (0.4f), col, 2.6f, over ? 1.3f : 0.9f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2733), c.x - body * 0.6f, c.y - body, juce::Colour (0xff060508), c.x + body * 0.5f, c.y + body, false));
    g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
    const float cap = body * 0.86f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (over ? 0xff1d1a25 : 0xff16131c), c.x, c.y - cap * 0.3f, juce::Colour (0xff08070b), c.x, c.y + cap, true));
    g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
    g.setColour (col.withMultipliedAlpha (0.5f)); g.drawEllipse (c.x - body, c.y - body, body * 2, body * 2, 1.0f);
    juce::Path tick; tick.startNewSubPath (c.x + std::sin (ang) * cap * 0.55f, c.y - std::cos (ang) * cap * 0.55f); tick.lineTo (c.x + std::sin (ang) * cap * 0.9f, c.y - std::cos (ang) * cap * 0.9f);
    art::neonPath (g, tick, juce::Colours::white, col, 2.0f, 0.7f);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const auto style = b.getProperties().getWithDefault ("style", "").toString();
    const auto col = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("colour", (juce::int64) art::lime.getARGB()));
    const bool on = b.getToggleState(), prim = style == "primary";
    const float rad = juce::jmin (9.0f, r.getHeight() * 0.3f);
    if (style == "step")
    {
        g.setGradientFill (juce::ColourGradient (on ? col.withAlpha (over ? 0.75f : 0.55f) : juce::Colour (0xff15121b), 0, r.getY(), on ? col.withAlpha (0.12f) : juce::Colour (0xff07060a), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f); g.setColour (on ? col : art::lineC); g.drawRoundedRectangle (r, 4.0f, 1.2f);
        return;
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15121b), 0, r.getY(), juce::Colour (0xff060508), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    if (on || prim || down)
    {
        g.setColour (col.withAlpha (down ? 0.26f : (over ? 0.18f : 0.11f))); g.fillRoundedRectangle (r, rad);
        art::neonRect (g, r.reduced (1.0f), rad, col.brighter (0.2f), col, 1.4f, over ? 0.9f : 0.55f);
    }
    else { g.setColour (over ? col.withAlpha (0.65f) : art::lineC); g.drawRoundedRectangle (r, rad, 1.1f); }
}

void Look::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const auto style = b.getProperties().getWithDefault ("style", "").toString();
    const auto icon = b.getProperties().getWithDefault ("icon", "").toString();
    const auto col = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("colour", (juce::int64) art::lime.getARGB()));
    const bool on = b.getToggleState() || style == "primary";
    auto r = b.getLocalBounds().toFloat();
    const auto tc = (on ? col.brighter (0.3f) : over ? art::text : art::text.withAlpha (0.78f)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.35f);
    if (style == "tab")
    {
        const auto sub = b.getProperties().getWithDefault ("sub", "").toString();
        g.setColour (tc); g.setFont (lab (15.0f));
        g.drawFittedText (b.getButtonText(), (sub.isEmpty() ? r : r.withTrimmedBottom (13.0f).translated (0, 3)).reduced (6, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        if (sub.isNotEmpty()) { g.setColour (col.withAlpha (0.9f)); g.setFont (lab (11.5f)); g.drawText (sub, r.removeFromBottom (18.0f).translated (0, -2), juce::Justification::centred); }
        return;
    }
    if (icon.isNotEmpty())
    {
        const float s = 17.0f;
        if (b.getButtonText().isEmpty()) { art::drawIcon (g, icon, r.withSizeKeepingCentre (s, s), tc); return; }
        art::drawIcon (g, icon, { r.getX() + 11.0f, r.getCentreY() - s * 0.5f, s, s }, tc);
        r.removeFromLeft (26.0f);
    }
    g.setColour (tc); g.setFont (lab ((float) b.getProperties().getWithDefault ("fontSize", 15.0)));
    g.drawFittedText (b.getButtonText(), r.reduced (5, 0).toNearestInt(), juce::Justification::centred, 1, 0.75f);
}

juce::Font Look::getPopupMenuFont() { return lab (17.0f, false, 0.02f); }
void Look::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (art::ink);
    g.setGradientFill (juce::ColourGradient (art::green, 0, 0, art::magenta, (float) w, (float) h, false)); g.drawRect (0, 0, w, h, 1);
}
juce::Rectangle<int> Look::getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> area)
{
    juce::AttributedString s; s.append (t, lab (15.0f, false, 0.01f)); juce::TextLayout l; l.createLayout (s, 300.0f);
    const int w = (int) l.getWidth() + 24, h = (int) l.getHeight() + 14;
    return juce::Rectangle<int> (p.x > area.getCentreX() ? p.x - w - 10 : p.x + 16, p.y > area.getCentreY() ? p.y - h - 6 : p.y + 10, w, h).constrainedWithin (area);
}
void Look::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    g.fillAll (juce::Colour (0xff0b0910)); g.setColour (art::magenta.withAlpha (0.7f)); g.drawRect (0, 0, w, h, 1);
    juce::AttributedString s; s.append (t, lab (15.0f, false, 0.01f), art::text); juce::TextLayout l; l.createLayout (s, 300.0f);
    l.draw (g, { 12.0f, 7.0f, (float) w - 20, (float) h - 10 });
}

//==============================================================================
float VoiceMap::bright (const Timeline& tl, int b)
{
    if (b < 0) return 0.2f;
    if ((size_t) b >= sig.size()) { sig.resize ((size_t) b + 1024, 0); val.resize (sig.size(), 0); }
    const auto pk = (juce::uint8) (1 + (int) (tl.getPeak (b) * 254.0f));
    if (sig[(size_t) b] != pk)
    {
        sig[(size_t) b] = pk;
        float dif = 0, sum = 1.0e-4f, last = 0;
        const auto s0 = (juce::int64) b << Timeline::peakShift;
        for (int i = 0; i < 256; i += 1) { const float x = tl.getSampleAt (s0 + i); dif += std::abs (x - last); sum += std::abs (x); last = x; }
        val[(size_t) b] = (juce::uint8) (255.0f * juce::jlimit (0.0f, 1.0f, (dif / sum - 0.10f) * 1.15f));       // derivada / nivel = cuanto agudo hay
    }
    return val[(size_t) b] / 255.0f;
}

//==============================================================================
//  ONDA
//==============================================================================
WaveView::WaveView (LastBarFXProcessor& p, Editor& e) : proc (p), ed (e) { setRepaintsOnMouseActivity (false); }

void WaveView::showAll()
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate()), m = (double) proc.timeline.getMaxPos();
    v0 = 0; v1 = juce::jmax (m, ed.barSamples() * 8.0, 4.0 * sr);          // lo mismo que la franja de abajo: las dos selecciones caen alineadas
    hasView = true; userZoomed = false; anim = 1;
}
void WaveView::ensureView()
{
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate());
    if (! hasView || v1 <= v0) { v0 = 0; v1 = juce::jmax ((double) proc.timeline.getMaxPos(), ed.barSamples() * 8.0, 4.0 * sr); hasView = true; }
}
double WaveView::xToS (float x) const { const auto w = waveArea(); return v0 + (double) (x - w.getX()) / (double) w.getWidth() * (v1 - v0); }
float WaveView::sToX (double s) const { const auto w = waveArea(); return w.getX() + (float) ((s - v0) / (v1 - v0) * (double) w.getWidth()); }

juce::int64 WaveView::snap (juce::int64 s, int dir) const
{
    const double q = ed.gridSamples(), o = ed.gridOffset();
    if (q <= 1 || juce::ModifierKeys::currentModifiers.isAltDown()) return std::max<juce::int64> (0, s);      // LIBRE: la muestra exacta
    const double k = ((double) s - o) / q, n = dir < 0 ? std::floor (k + 1e-6) : dir > 0 ? std::ceil (k - 1e-6) : std::round (k);
    return std::max<juce::int64> (0, (juce::int64) std::llround (n * q + o));
}
int WaveView::selEdgeAt (float x, int* part) const
{
    if (! ed.hasBars() || ed.barsMode) return 0;
    float best = 7; int k = 0; const auto& q = ed.parts();
    for (int i = 0; i < (int) q.size(); ++i) for (int e = 0; e < 2; ++e) if (const float d = std::abs (x - sToX ((double) (e ? q[(size_t) i].b : q[(size_t) i].a))); d <= best - (k != 0 ? 0.01f : 0.0f)) { best = d; k = e + 1; if (part != nullptr) *part = i; }
    return k;
}

int WaveView::zoneAt (juce::Point<float> p) const
{
    int best = 0; juce::int64 len = std::numeric_limits<juce::int64>::max();
    for (auto& r : proc.timeline.getRegions())
        if (p.x >= sToX ((double) r.start) - 3 && p.x <= sToX ((double) r.end) + 3)
        {
            if (r.id == ed.selected) return r.id;
            if (r.end - r.start < len) { best = r.id; len = r.end - r.start; }
        }
    return best;
}
int WaveView::endingAt (juce::Point<float> p) const
{
    if (p.y < waveArea().getBottom() - 20) return -1;
    const auto& e = proc.timeline.getEndings();
    for (int i = 0; i < (int) e.size(); ++i) if (p.x >= sToX ((double) e[(size_t) i].start) && p.x <= sToX ((double) e[(size_t) i].end)) return i;
    return -1;
}

void WaveView::focusOn (double a, double b)
{
    ensureView();
    const double pad = (b - a) * 0.18;
    a0 = v0; a1 = v1; f0 = juce::jmax (0.0, a - pad); f1 = b + pad; anim = 0; userZoomed = true;
}

void WaveView::tick (double t, float dt)
{
    ensureView();
    auto& tl = proc.timeline;
    if (anim < 1) { anim = juce::jmin (1.0, anim + dt * 3.2); const double k = ease ((float) anim); v0 = a0 + (f0 - a0) * k; v1 = a1 + (f1 - a1) * k; }
    // sin zoom se ve siempre todo lo que hay; mientras entra voz nueva la vista crece con ella
    const double sr = juce::jmax (1.0, tl.getSampleRate()), mx = (double) tl.getMaxPos();
    if (! userZoomed && anim >= 1) { v0 = 0; const double w = juce::jmax (mx, ed.barSamples() * 8.0, 4.0 * sr); v1 = tl.uiPlaying.load() && w > v1 ? w * 1.12 : (tl.uiPlaying.load() ? v1 : w); }
    const auto ph = tl.uiPlaying.load() ? tl.uiPlayPos.load() : tl.getAuditionPos();
    if (ph >= 0 && drag == Drag::none && anim >= 1)
    {
        const double span = v1 - v0;
        if ((double) ph > v1 || (double) ph < v0) { v0 = juce::jmax (0.0, (double) ph - span * 0.1); v1 = v0 + span; }
    }

    const auto W = waveArea();
    if (const int hh = (int) W.getHeight() / 2; hh != heatH) { heatH = hh; colsV0 = colsV1 = -1; }          // otro alto de onda: se llena de nuevo
    heat.setSize ((int) W.getWidth() / 2, (int) W.getHeight() / 2);
    fillColumns();
    // en marcha: la columna del cabezal late con el nivel que de verdad esta saliendo
    const float head = ph >= 0 ? (float) (((double) ph - v0) / (v1 - v0)) * (float) heat.width() : -1.0f;
    const float now = juce::jlimit (0.0f, 1.0f, ed.liveLevel);
    const float rise = now - prevLevel;
    prevLevel = prevLevel * 0.6f + now * 0.4f;
    flash *= 0.80f;
    if (ph >= 0 && rise > 0.10f && now > 0.08f)
    {
        flash = juce::jmin (1.0f, flash + rise * 2.2f);
        const int c = juce::jlimit (0, heat.width() - 1, (int) head);
        heat.burst (head, juce::jmax (heat.cols[(size_t) c].h, now * 0.5f), heat.cols[(size_t) c].bright, 5 + (int) (rise * 30.0f));
    }
    level += (now - level) * 0.45f;
    heatImage = heat.render (t, dt, head, ph >= 0 ? level : 0.0f, flash);
    lastT = t;
    repaint();
}

void WaveView::fillColumns()
{
    auto& tl = proc.timeline;
    const auto ver = tl.captureVersionNow();
    const int n = heat.width();
    if (gainVersion != ver)
    {
        // ganancia de PANTALLA (el audio no se toca): la voz mas fuerte llena la pantalla aunque este grabada bajita
        gainVersion = ver; float m = 0;
        for (int b = 0; b < tl.getNumPeakBlocks(); ++b) m = juce::jmax (m, tl.getPeak (b));
        displayGain = m * m > 0.015f ? juce::jlimit (0.9f, 12.0f, 0.92f / (m * m)) : 1.0f;
        colsVersion = ver - 1;
        // el color se reparte entre lo mas grave y lo mas agudo de ESTA voz: cada cancion usa toda la paleta
        std::vector<float> q; const int nb = tl.getNumPeakBlocks(), st = juce::jmax (1, nb / 1500);
        for (int b = 0; b < nb; b += st) if (const float e = tl.getPeak (b); e * e * displayGain > 0.10f) q.push_back (map.bright (tl, b));
        if (q.size() > 20) { std::sort (q.begin(), q.end()); brLo = q[q.size() / 12]; brHi = juce::jmax (brLo + 0.05f, q[q.size() * 11 / 12]); }
    }
    if (const auto mv = tl.mixVersion() * 31u + ver; mv != mixVer) { mixVer = mv; tl.mixPeaks (mix); colsVersion = ver - 1; }
    juce::uint32 dna = (juce::uint32) proc.trackVoice; for (auto& vt : proc.voiceTags) dna = dna * 31u + (juce::uint32) (vt.start * 1000) + (juce::uint32) (vt.end * 7000) + (juce::uint32) vt.kind;
    if (dna != dnaVer) { dnaVer = dna; colsVersion = ver - 1; }
    if (colsVersion == ver && juce::exactlyEqual (colsV0, v0) && juce::exactlyEqual (colsV1, v1) && (int) heat.cols.size() == n) return;
    colsVersion = ver; colsV0 = v0; colsV1 = v1;
    const double sr = juce::jmax (1.0, tl.getSampleRate()), spp = (v1 - v0) / n, tot = juce::jmax (1.0, (double) tl.getMaxPos());
    heat.soft = juce::jlimit (0, 5, (int) std::round (std::log2 (juce::jmax (1.0, spp / 1200.0)) * 1.6));
    // se dibuja lo que SUENA: dentro de una zona (y en su cola) los picos salen del audio ya procesado
    auto peakNow = [&] (int b) { return b >= 0 && b < (int) mix.size() && mix[(size_t) b] >= 0 ? mix[(size_t) b] : tl.getPeak (b); };
    const bool near = spp < 300.0 && tl.anyEffectIn ((juce::int64) v0, (juce::int64) v1);
    if (near) { closeFrom = std::max<juce::int64> (0, (juce::int64) v0); tl.renderMixdown (closeFrom, juce::jmax (closeFrom, (juce::int64) std::ceil (v1) + 2), closeUp); } else closeUp.setSize (2, 0);
    for (int x = 0; x < n; ++x)
    {
        const double s0 = v0 + x * spp; float pk = 0, br = 0, w = 1.0e-5f;
        if (spp < 300.0)
        {   // de cerca: el pico real de esas muestras, no el bloque
            const auto i0 = (juce::int64) s0, i1 = juce::jmax (i0 + 1, (juce::int64) (s0 + spp));
            for (auto i = i0; i < i1; ++i) pk = juce::jmax (pk, std::abs (heardSample (i)));
            const int b = (int) (i0 >> Timeline::peakShift); br = map.bright (tl, b); w = 1;
        }
        else
        {
            const int b0 = (int) ((juce::int64) s0 >> Timeline::peakShift), b1 = juce::jmax (b0, (int) ((juce::int64) (s0 + spp) >> Timeline::peakShift));
            float sum = 0; int cnt = 0; const int st = juce::jmax (1, (b1 - b0) / 8);
            for (int b = b0; b <= b1; ++b) { const float q = peakNow (b), e = q * q; pk = juce::jmax (pk, e); sum += e; ++cnt; if ((b - b0) % st == 0 && e > 0.0005f) { br += map.bright (tl, b) * e; w += e; } }
            pk = pk * 0.55f + 0.45f * juce::jmin (pk, 1.5f * sum / (float) juce::jmax (1, cnt));         // de lejos: cuerpo ademas de pico
        }
        auto& c = heat.cols[(size_t) x];
        c.h = juce::jmin (0.96f, std::pow (juce::jmin (1.0f, pk * displayGain), 0.85f) * 0.95f); // el tono recorre la cancion y el timbre de la voz lo empuja: grave hacia atras, agudo hacia delante
        const float timbre = juce::jlimit (0.0f, 1.0f, (br / w - brLo) / (brHi - brLo));
        { const int b = (int) ((juce::int64) (s0 + spp * 0.5) >> Timeline::peakShift); c.sharp = b >= 0 && b < (int) mix.size() && mix[(size_t) b] >= 0 ? 0.9f : 0.0f; }
        const int voice = (int) proc.voiceAt (s0 / sr);
        if (voice == 0) c.bright = (float) (s0 / tot) + 0.22f * (timbre - 0.4f);
        else
        {   // VOICE DNA: cada voz vive en su propio tramo de la paleta; el timbre la mueve dentro de ese tramo
            static const float mid[] = { 0, 0.952f, 0.782f, 0.852f, 0.655f }, wide[] = { 0, 0.040f, 0.045f, 0.040f, 0.060f };
            c.bright = mid[voice] + wide[voice] * (timbre - 0.5f) + 0.008f * std::sin ((float) (s0 / sr) * 1.7f);
        }
    }
    styleColumns (spp);
}
float WaveView::heardSample (juce::int64 i) const
{
    const auto k = i - closeFrom; return k >= 0 && k < closeUp.getNumSamples() ? closeUp.getSample (0, (int) k) : proc.timeline.getSampleAt (i);
}

// Cada efecto deja su marca en la luz, con sus valores de verdad: el tono corre el color, la distorsion rompe el borde.
// Lo demas (colas, ecos, repeticiones, latidos, subidas) ya viene en la altura, porque es el audio procesado.
void WaveView::styleColumns (double spp)
{
    for (auto& r : proc.timeline.getRegions())
        for (auto& l : r.layers)
        {
            if (! l.presetKey.startsWith ("fx:")) continue;
            if (auto o = l.values.find ("off"); o != l.values.end() && o->second > 0.5f) continue;
            const auto id = l.presetKey.substring (3); float semis = 0, rough = 0;
            if (id == "distort") rough = l.values.count ("a") ? l.values.at ("a") : 0.5f;
            else for (auto& k : fx::spec (l).knobs) if (k.id == "semi" || (k.id == "form" && juce::StringArray { "deepvox", "highvox" }.contains (id))) { semis = k.value (l.values.count (k.id) ? l.values.at (k.id) : k.def); break; }
            if (std::abs (semis) < 0.05f && rough <= 0) continue;
            const int x0 = juce::jmax (0, (int) (((double) r.start - v0) / spp)), x1 = juce::jmin ((int) heat.cols.size(), (int) std::ceil (((double) r.end - v0) / spp));
            const bool grows = juce::StringArray { "riser", "lift", "bend" }.contains (id);
            for (int x = x0; x < x1; ++x)
            {
                auto& c = heat.cols[(size_t) x]; const float u = juce::jlimit (0.0f, 1.0f, (float) ((v0 + x * spp - (double) r.start) / juce::jmax (1.0, (double) (r.end - r.start))));
                c.bright += juce::jlimit (-0.24f, 0.24f, semis / 24.0f * 0.24f) * (grows ? u : 1.0f);
                if (rough > 0) { const float n = std::sin ((float) x * 12.9898f) * 43758.547f; c.h = juce::jmin (0.96f, c.h * (1.0f + 0.55f * rough * ((n - std::floor (n)) - 0.5f))); }
            }
        }
}
// Glitch, Chop y Effectrix: la onda se parte en pedazos corridos con borde cian y rosa, al ritmo y solo donde actua el efecto
void WaveView::paintFragments (juce::Graphics& g)
{
    if (! heatImage.isValid()) return;
    const auto W = waveArea(); const double beat = ed.beatSamples(); const float px = (float) heatImage.getWidth() / W.getWidth();
    const auto ph = proc.timeline.uiPlaying.load() ? proc.timeline.uiPlayPos.load() : proc.timeline.getAuditionPos();
    for (auto& r : proc.timeline.getRegions())
    {
        if (r.layers.empty() || ! juce::StringArray { "fx:glitch", "fx:chop", "fx:seq" }.contains (r.layers[0].presetKey)) continue;
        const bool live = ph >= r.start && ph < r.end; int k = 0; double st = beat * 0.25; while (sToX (st) - sToX (0) < 14.0f && st < beat * 4) st *= 2;
        for (double s = (double) r.start; s < (double) r.end && k < 128; s += st, ++k)
        {
            const float a = juce::jmax (W.getX(), sToX (s)), b = juce::jmin (W.getRight(), sToX (juce::jmin (s + st, (double) r.end))); if (b - a < 3) continue;
            juce::Random rnd ((juce::int64) (r.id * 977 + k * 31 + (live ? (int) (lastT * 14.0) : 0)) * 2654435761LL + 977); rnd.nextInt(); if (rnd.nextFloat() > 0.6f) continue;
            const float amt = live ? 6.0f + 16.0f * ed.liveLevel : 6.0f, y0 = W.getCentreY() + (rnd.nextFloat() - 0.5f) * W.getHeight() * 0.55f, hh = 10.0f + rnd.nextFloat() * 26.0f, dx = (rnd.nextFloat() - 0.5f) * 2.0f * amt;
            auto src = juce::Rectangle<float> ((a - W.getX()) * px, (y0 - W.getY()) * (float) heatImage.getHeight() / W.getHeight(), (b - a) * px, hh * (float) heatImage.getHeight() / W.getHeight()).toNearestInt();
            g.setColour (juce::Colours::black); g.fillRect (a, y0, b - a, hh);
            g.drawImage (heatImage, (int) (a + dx), (int) y0, (int) (b - a), (int) hh, src.getX(), src.getY(), src.getWidth(), src.getHeight());
            g.setColour (art::cyan.withAlpha (0.75f)); g.fillRect (a + dx - 2.0f, y0, 2.0f, hh); g.setColour (art::magenta.withAlpha (0.75f)); g.fillRect (b + dx, y0, 2.0f, hh);
        }
    }
}

void WaveView::paint (juce::Graphics& g)
{
    ensureView();
    auto& tl = proc.timeline;
    const auto W = waveArea(), R = ruler(); const float mid = W.getCentreY();
    const double spp = (v1 - v0) / W.getWidth(), bar = ed.barSamples(), beat = ed.beatSamples();
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path screen; screen.addRoundedRectangle (getLocalBounds().toFloat(), 26.0f); g.reduceClipRegion (screen);

    // compases: apenas un rastro en el vidrio; aparecen al acercarte o al pasar el raton
    const bool near = hover.x >= 0;
    const double pxBar = bar / spp;
    {
        const int every = pxBar < 9 ? 16 : pxBar < 18 ? 8 : pxBar < 36 ? 4 : pxBar < 70 ? 2 : 1;
        const double o = ed.gridOffset();
        if (const double q = ed.gridSamples(); q > 1 && q / spp >= 7.0 && q < bar - 1)        // la rejilla activa, muy suave
        {
            g.setColour (art::cyan.withAlpha (0.11f));
            for (double k = std::ceil ((v0 - o) / q); k * q + o <= v1; k += 1) g.fillRect (sToX (k * q + o) - 0.5f, W.getY() + 20, 1.0f, W.getHeight() - 20);
        }
        for (auto b = (juce::int64) std::floor ((v0 - o) / bar); (double) b * bar + o <= v1; ++b)
        {
            const float x = sToX ((double) b * bar + o); const bool major = b % every == 0;
            if (major) { g.setGradientFill (juce::ColourGradient (art::violet.withAlpha (near || userZoomed ? 0.30f : 0.10f), x, W.getY(), art::violet.withAlpha (0.02f), x, W.getBottom(), false)); g.fillRect (x - 0.5f, W.getY(), 1.0f, W.getHeight()); }
            if (major && (near || userZoomed)) { g.setColour (art::dim.withAlpha (0.8f)); g.setFont (lab (14.0f, false)); g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 4, R.getY() + 6, 44, 16), juce::Justification::centredLeft); }
            if (pxBar > 90) for (int k = 1; k < proc.sigNum.load(); ++k) { g.setColour (art::violet.withAlpha (0.10f)); g.fillRect (sToX ((double) b * bar + o + k * beat) - 0.5f, W.getY() + 20, 1.0f, W.getHeight() - 20); }
        }
    }

    const bool dimmed = ed.hasBars() && (proc.trackVoice != LastBarFXProcessor::Voice::none || ! proc.voiceTags.empty());
    if (tl.getMaxPos() <= 0)
    {
        // pantalla en espera: la linea de vida, sin inventar una voz que no existe
        juce::Path l; for (int i = 0; i <= 120; ++i) { const float u = (float) i / 120, x = W.getX() + u * W.getWidth(), y = mid + std::sin (u * 21.0f - (float) std::fmod (lastT, 628.0) * 2.2f) * 7.0f * std::sin (u * pi); if (i) l.lineTo (x, y); else l.startNewSubPath (x, y); }
        for (auto o : { 2.0f, -2.0f }) { g.setColour ((o > 0 ? juce::Colour (0xff2040ff) : juce::Colour (0xffff2050)).withAlpha (0.5f)); g.strokePath (l, juce::PathStrokeType (2.0f), juce::AffineTransform::translation (o, 0)); }
        art::neonPath (g, l, art::pink, art::magenta, 2.2f, 1.0f);
        art::neonText (g, "DALE PLAY EN FL STUDIO", W.withTop (mid + 40).withHeight (30), art::lime, juce::Justification::centred, 0.8f * (float) (g.setFont (lab (27.0f)), 1.0f));
        g.setColour (art::dim); g.setFont (lab (18.0f, false, 0.02f));
        g.drawText ("INSANE escucha tu voz una vez y la enciende aqui, con los compases de tu beat.", W.withTop (mid + 74).withHeight (22), juce::Justification::centred);
    }
    else
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        if (heatImage.isValid()) { g.setOpacity (spp < 48.0 ? 0.35f : dimmed ? 0.42f : 1.0f); g.drawImage (heatImage, W); g.setOpacity (1.0f); if (spp >= 48.0) paintFragments (g); }
        if (spp < 48.0)
        {   // zoom profundo: la onda real, muestra por muestra
            juce::Path wv; const float amp = W.getHeight() * 0.44f * juce::jmin (displayGain, 6.0f); bool st = false;
            for (double s = std::floor (v0); s <= std::ceil (v1); s += 1.0)
            {
                const float y = mid - juce::jlimit (-W.getHeight() * 0.48f, W.getHeight() * 0.48f, heardSample ((juce::int64) s) * amp), x = sToX (s);
                if (st) wv.lineTo (x, y); else { wv.startNewSubPath (x, y); st = true; }
            }
            g.setColour (juce::Colour (0xff3048ff).withAlpha (0.55f)); g.strokePath (wv, juce::PathStrokeType (2.0f), juce::AffineTransform::translation (1.8f, 0));
            g.setColour (juce::Colour (0xffff2848).withAlpha (0.55f)); g.strokePath (wv, juce::PathStrokeType (2.0f), juce::AffineTransform::translation (-1.8f, 0));
            art::neonPath (g, wv, juce::Colour (0xffffc2f4), art::magenta, 1.6f, 0.8f);
            if (spp < 6.0) { g.setColour (juce::Colours::white); for (double s = std::floor (v0); s <= std::ceil (v1); s += 1.0) g.fillEllipse (sToX (s) - 1.8f, mid - juce::jlimit (-W.getHeight() * 0.48f, W.getHeight() * 0.48f, tl.getSampleAt ((juce::int64) s) * amp) - 1.8f, 3.6f, 3.6f); }
        }
    }

    // finales de frase
    if (near || userZoomed)
        for (auto& e : tl.getEndings())
        {
            const float a = sToX ((double) e.start), b = sToX ((double) e.end);
            if (b < W.getX() || a > W.getRight()) continue;
            const bool over = hover.y >= W.getBottom() - 20 && hover.x >= a && hover.x <= b;
            g.setColour (art::lime.withAlpha (over ? 1.0f : 0.5f)); g.fillRoundedRectangle (a, W.getBottom() - 8, juce::jmax (3.0f, b - a), over ? 4.0f : 2.5f, 1.2f);
            if (over) { g.setFont (lab (14.0f)); g.drawText ("FINAL DE FRASE", juce::Rectangle<float> (a, W.getBottom() - 28, 140, 16), juce::Justification::centredLeft); }
        }

    paintZones (g);

    // compases elegidos: la misma luz verde de la caja de abajo
    if (dimmed) for (auto& q : ed.parts())
    {   // con VOICE DNA: lo no elegido baja la luz y lo elegido brilla en el color de su voz
        const float a = juce::jlimit (0.0f, (float) getWidth(), sToX ((double) q.a)), b = juce::jlimit (0.0f, (float) getWidth(), sToX ((double) q.b));
        if (heatImage.isValid() && spp >= 48.0)
        {
            juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (a, 0, b, (float) getHeight()).getSmallestIntegerContainer()); g.drawImage (heatImage, W); paintFragments (g);
        }
    }
    if (ed.hasBars()) for (auto& q : ed.parts())
    {
        const float a = juce::jmax (-4.0f, sToX ((double) q.a)), b = juce::jmin ((float) getWidth() + 4, sToX ((double) q.b));
        if (b > a && (q.a > v0 || q.b < v1 || ed.barsMode))
        {
            g.setGradientFill (juce::ColourGradient (art::green.withAlpha (0.02f), 0, W.getY(), art::green.withAlpha (0.06f), 0, W.getBottom(), false)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a, 0, b, (float) getHeight()));
            for (float x : { a, b }) { juce::Path l; l.startNewSubPath (x, 7); l.lineTo (x, (float) getHeight() - 7); art::neonPath (g, l, juce::Colour (0xffb2f05a), art::green, 1.5f, 0.35f); }
        }
    }
    if (drag == Drag::create || drag == Drag::erase || drag == Drag::bars || drag == Drag::add)
    {
        const float a = sToX ((double) juce::jmin (dragA, dragB)), b = sToX ((double) juce::jmax (dragA, dragB));
        const auto col = drag == Drag::erase ? art::red : drag == Drag::bars || drag == Drag::add ? art::lime : ed.fxColour ("fx:" + ed.currentFx);
        auto r = juce::Rectangle<float>::leftTopRightBottom (a, W.getY() + 8, juce::jmax (a + 1, b), W.getBottom() - 8);
        g.setColour (col.withAlpha (0.16f)); g.fillRoundedRectangle (r, 6); art::neonRect (g, r, 6, col.brighter (0.3f), col, 1.5f, 0.7f);
    }

    // cursor de PLAY y cabezales
    {
        const float cx = sToX ((double) cursor);
        if (cx >= W.getX() - 1 && cx <= W.getRight() && (near || cursor > 0))
        { juce::Path t; t.addTriangle (cx - 6, 3, cx + 6, 3, cx, 13); g.setColour (art::text); g.fillPath (t); g.setColour (art::text.withAlpha (0.22f)); g.fillRect (cx - 0.5f, 13.0f, 1.0f, W.getBottom() - 13); }
        auto head = [&] (juce::int64 pos, juce::Colour c)
        {
            const float x = sToX ((double) pos); if (x < W.getX() || x > W.getRight()) return;
            const float k = 0.55f + 0.45f * level;
            g.setColour (juce::Colour (0xffff2848).withAlpha (0.5f * k)); g.fillRect (x - 2.2f, 0.0f, 1.2f, (float) getHeight());
            g.setColour (juce::Colour (0xff3048ff).withAlpha (0.6f * k)); g.fillRect (x + 1.2f, 0.0f, 1.2f, (float) getHeight());
            g.setColour (c); g.fillRect (x - 0.7f, 0.0f, 1.5f, (float) getHeight());
        };
        if (tl.uiPlaying.load()) head (tl.uiPlayPos.load(), juce::Colours::white);
        if (const auto ap = tl.getAuditionPos(); ap >= 0) head (ap, art::lime);
    }

    // lo que FL todavia no ha tocado
    if (const double cap = (double) tl.getMaxPos(); cap > 0 && ! tl.uiPlaying.load())
    {
        const float xc = juce::jmax (W.getX(), sToX (cap));
        if (W.getRight() - xc > 210)
        {
            g.setColour (art::dim); g.setFont (lab (17.0f, false, 0.02f));
            g.drawFittedText ("INSANE todavia no escucho esta parte.\nDale play en FL hasta el final una vez.", juce::Rectangle<float>::leftTopRightBottom (xc, mid - 30, W.getRight(), mid + 30).reduced (14, 0).toNearestInt(), juce::Justification::centred, 3);
        }
    }

    art::scanlines (g, getLocalBounds().toFloat(), 0.05f);
    if (hint.isNotEmpty() && near)
    {
        g.setFont (lab (15.0f, false, 0.01f)); const float tw = juce::jmin (W.getWidth() - 30, (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), hint) + 20);
        auto r = juce::Rectangle<float> (W.getRight() - tw - 6, R.getY() + 4, tw, 22);
        g.setColour (art::ink.withAlpha (0.72f)); g.fillRoundedRectangle (r, 8); g.setColour (art::text.withAlpha (0.8f)); g.drawFittedText (hint, r.reduced (8, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void WaveView::paintZones (juce::Graphics& g)
{
    auto& tl = proc.timeline; const auto W = waveArea(); const float mid = W.getCentreY();
    std::vector<float> laneEnd;
    for (auto& r : tl.getRegions())
    {
        if (r.layers.empty()) continue;
        const float a = sToX ((double) r.start), b = juce::jmax (a + 2.0f, sToX ((double) r.end));
        if (b < W.getX() - 200 || a > W.getRight()) continue;
        const auto key = r.layers[0].presetKey; const auto col = ed.fxColour (key); const bool sel = r.id == ed.selected;
        auto zr = juce::Rectangle<float>::leftTopRightBottom (a, W.getY() + 8, b, W.getBottom() - 12);

        g.setGradientFill (juce::ColourGradient (col.withAlpha (sel ? 0.20f : 0.10f), 0, zr.getY(), col.withAlpha (sel ? 0.06f : 0.02f), 0, mid, false)); g.fillRoundedRectangle (zr, 7);
        const auto st = tl.zoneState (r.id); const bool err = st == Timeline::ZoneState::error;
        const auto ec = err ? art::red : col;
        if (sel || err) art::neonRect (g, zr, 7, ec.brighter (0.5f), ec, 1.7f, 0.9f);
        else { g.setColour (col.withAlpha (0.65f)); g.drawRoundedRectangle (zr, 7, 1.2f); }
        if (sel) for (float hx : { a, b }) { g.setColour (juce::Colours::white); g.fillRoundedRectangle (hx - 2.2f, mid - 15, 4.4f, 30, 2.2f); }

        auto name = ed.fxName (key); if (r.layers.size() > 1) name << " +" << (int) r.layers.size() - 1;
        if (err) name << "  ERROR: " << tl.zoneError (r.id).toUpperCase();
        else if (st == Timeline::ZoneState::loading) name << juce::String ("...").substring (0, 1 + (int) (juce::Time::getMillisecondCounter() / 250) % 3);
        g.setFont (lab (14.5f));
        const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 16;
        if (b - a < 20 && ! sel && ! err && ! (hover.x >= a - 3 && hover.x <= b + 3)) continue;      // muy lejos: el nombre solo estorba
        size_t lane = 0; while (lane < laneEnd.size() && laneEnd[lane] > a - 4) ++lane;
        if (lane == laneEnd.size()) laneEnd.push_back (0);
        laneEnd[lane] = a + tw + 6;
        auto chip = juce::Rectangle<float> (juce::jmin (a + 5, W.getRight() - tw), zr.getY() + 24 + (float) (lane % 6) * 23.0f, tw, 20);
        g.setColour (art::ink.withAlpha (0.82f)); g.fillRoundedRectangle (chip, 6); g.setColour (ec.withAlpha (sel ? 1.0f : 0.6f)); g.drawRoundedRectangle (chip, 6, 1.1f);
        g.setColour (ec.brighter (0.4f)); g.drawText (name, chip, juce::Justification::centred);
    }
}

void WaveView::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position; const auto W = waveArea(); hint = {};
    if (proc.timeline.getMaxPos() <= 0) return;
    if (e.position.y < 22) { setMouseCursor (juce::MouseCursor::PointingHandCursor); hint = "Clic aqui = PLAY empieza desde ahi."; return; }
    if (! W.contains (e.position)) return;
    if (ed.barsMode) { setMouseCursor (juce::MouseCursor::IBeamCursor); hint = "SELECT BARS: arrastra para elegir. Cmd/Ctrl + arrastrar: suma otro tramo."; return; }
    if (endingAt (e.position) >= 0 && ed.tool == Tool::draw) { setMouseCursor (juce::MouseCursor::PointingHandCursor); hint = "Final de frase: clic para ponerle " + ed.fxName ("fx:" + ed.currentFx) + "."; return; }
    if (selEdgeAt (e.position.x) != 0) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); hint = "Arrastra el borde para ajustar lo elegido. Cmd/Ctrl + arrastrar: suma otro tramo."; return; }
    const int z = zoneAt (e.position);
    if (z != 0)
    {
        auto* r = proc.timeline.findRegion (z);
        if (std::abs (e.position.x - sToX ((double) r->start)) < 7 || std::abs (e.position.x - sToX ((double) r->end)) < 7) { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); hint = "Arrastra el borde para estirar la zona."; return; }
    }
    switch (ed.tool)
    {
        case Tool::draw:  setMouseCursor (z ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor); hint = z ? "Clic = elegir esta zona. Arrastrala para moverla." : "Arrastra sobre la palabra para ponerle " + ed.fxName (ed.currentFx == "preset" ? ed.libraryKey : "fx:" + ed.currentFx) + ". Dos dedos = zoom."; break;
        case Tool::erase: setMouseCursor (juce::MouseCursor::CrosshairCursor); hint = "Borrador: clic en una zona o arrastra para borrar ese trozo."; break;
        case Tool::split: setMouseCursor (juce::MouseCursor::IBeamCursor); hint = "Tijera: clic dentro de una zona para cortarla en dos."; break;
        case Tool::hand:  setMouseCursor (z ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); hint = "Mano: arrastra una zona para moverla."; break;
    }
}
void WaveView::mouseExit (const juce::MouseEvent&) { hover = { -1, -1 }; hint = {}; }

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    auto& tl = proc.timeline; const auto W = waveArea(); undoPushed = false; drag = Drag::none; anim = 1;
    if (tl.getMaxPos() <= 0) return;
    if (e.position.y < 22) { cursor = std::max<juce::int64> (0, snap ((juce::int64) xToS (e.position.x))); drag = Drag::ruler; return; }
    if (! W.contains (e.position)) return;
    const auto s = (juce::int64) xToS (e.position.x); const int z = zoneAt (e.position);
    if (e.mods.isPopupMenu())
    {
        if (z == 0) return;
        ed.selectZone (z);
        juce::PopupMenu m; m.addItem (1, "Borrar zona"); m.addItem (2, "Cortar aqui"); m.addItem (3, "Escuchar esta zona");
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, z, s, safe = juce::Component::SafePointer<WaveView> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) { proc.timeline.pushUndo(); proc.timeline.removeRegion (z); ed.selectZone (0); }
            if (r == 2) { proc.timeline.pushUndo(); proc.timeline.splitRegion (z, snap (s)); }
            if (r == 3) proc.timeline.startAudition (z, true);
            ed.zonesChanged();
        });
        return;
    }
    if (e.mods.isCommandDown()) { drag = Drag::add; dragA = dragB = s; return; }                       // otro tramo mas, sin soltar los que ya hay
    if (ed.barsMode) { drag = Drag::bars; dragA = dragB = s; return; }
    if (const int k = selEdgeAt (e.position.x, &dragPart)) { drag = k == 1 ? Drag::selLeft : Drag::selRight; return; }
    auto grabMove = [&] { ed.selectZone (z); drag = Drag::moveZone; dragZone = z; auto* r = tl.findRegion (z); moveOrigS = r->start; moveOrigE = r->end; dragA = s; };
    if (z != 0 && ed.tool != Tool::split)
    {
        auto* r = tl.findRegion (z); const float a = sToX ((double) r->start), b = sToX ((double) r->end);
        if (std::abs (e.position.x - a) < 7) { drag = Drag::startEdge; dragZone = z; ed.selectZone (z); return; }
        if (std::abs (e.position.x - b) < 7) { drag = Drag::endEdge; dragZone = z; ed.selectZone (z); return; }
    }
    switch (ed.tool)
    {
        case Tool::draw:
            if (const int en = endingAt (e.position); en >= 0)
            {
                const auto end = tl.getEndings()[(size_t) en]; tl.pushUndo();
                const int id = tl.addRegion (end.start, end.end, ed.layerForNewZone()); ed.selectZone (id); ed.zonesChanged(); return;
            }
            if (z != 0 && ! e.mods.isShiftDown()) { grabMove(); return; }
            drag = Drag::create; dragA = dragB = snap (s); break;
        case Tool::erase:
            if (z != 0) { tl.pushUndo(); tl.removeRegion (z); if (ed.selected == z) ed.selectZone (0); ed.zonesChanged(); return; }
            drag = Drag::erase; dragA = dragB = s; break;
        case Tool::split:
            if (z != 0) { tl.pushUndo(); tl.splitRegion (z, snap (s)); ed.zonesChanged(); }
            return;
        case Tool::hand: if (z != 0) grabMove(); else ed.selectZone (0); return;
    }
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    auto& tl = proc.timeline; const auto s = (juce::int64) xToS (e.position.x); hover = e.position;
    switch (drag)
    {
        case Drag::ruler: cursor = std::max<juce::int64> (0, snap (s)); break;
        case Drag::create: dragB = snap (s); break;
        case Drag::erase: case Drag::add: dragB = s; break;
        case Drag::bars: dragB = s; if (e.getDistanceFromDragStart() > 3) ed.setBars (snap (juce::jmin (dragA, dragB), -1), snap (juce::jmax (dragA, dragB), 1)); break;
        case Drag::selLeft:  ed.dragPartEdge (dragPart, true, snap (s)); break;
        case Drag::selRight: ed.dragPartEdge (dragPart, false, snap (s)); break;
        case Drag::startEdge: case Drag::endEdge: case Drag::moveZone:
        {
            auto* r = tl.findRegion (dragZone); if (r == nullptr) break;
            if (! undoPushed) { if (drag == Drag::moveZone && e.getDistanceFromDragStart() < 4) break; tl.pushUndo(); undoPushed = true; }
            juce::int64 a = r->start, b = r->end; const auto mn = (juce::int64) (0.05 * tl.getSampleRate());
            if (drag == Drag::startEdge) a = std::max<juce::int64> (0, juce::jmin (snap (s), b - mn));
            else if (drag == Drag::endEdge) b = juce::jmax (snap (s), a + mn);
            else { const auto d = snap (moveOrigS + (s - dragA)) - moveOrigS; a = std::max<juce::int64> (0, moveOrigS + d); b = a + (moveOrigE - moveOrigS); }
            if (a != r->start || b != r->end) tl.setRegionBounds (dragZone, a, b);
            break;
        }
        default: break;
    }
}

void WaveView::mouseUp (const juce::MouseEvent& e)
{
    auto& tl = proc.timeline; const double sr = juce::jmax (1.0, tl.getSampleRate()); const auto was = drag; drag = Drag::none;
    if (was == Drag::create)
    {
        auto a = juce::jmin (dragA, dragB), b = juce::jmax (dragA, dragB);
        if (b - a < (juce::int64) (0.05 * sr)) { a = std::max<juce::int64> (0, dragA); b = a + (juce::int64) ed.beatSamples(); }       // clic suelto = un tiempo
        if (tl.hasAudio (a, b)) { tl.pushUndo(); const int id = tl.addRegion (a, b, ed.layerForNewZone()); ed.selectZone (id); ed.say ("FX APPLIED"); }
        else ed.say ("NO VOICE THERE YET");
        ed.zonesChanged();
    }
    else if (was == Drag::erase) { tl.pushUndo(); tl.eraseRange (juce::jmin (dragA, dragB), juce::jmax (dragA, dragB)); ed.zonesChanged(); }
    else if (was == Drag::add) { if (e.getDistanceFromDragStart() <= 3) ed.togglePart (dragA); else ed.addPart (snap (juce::jmin (dragA, dragB), -1), snap (juce::jmax (dragA, dragB), 1)); ed.setBarsMode (false); }
    else if (was == Drag::bars)
    {   // un toque sin arrastrar: con rejilla elige ese paso; en FREE no hay paso que elegir y sigue esperando el arrastre
        if (e.getDistanceFromDragStart() <= 3) { if (ed.gridIndex == 0) { ed.say ("DRAG ON THE WAVE"); return; } ed.setBars (snap (dragA, -1), snap (dragA, -1) + (juce::int64) std::llround (ed.gridSamples())); }
        ed.setBarsMode (false);
    }
    else if (undoPushed) ed.zonesChanged();
}

void WaveView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    ensureView();
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate()), total = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03 + 30.0 * sr, 8.0 * sr), span = v1 - v0;
    // dos dedos arriba/abajo = zoom donde esta el puntero; de lado = moverse (FL no pasa el pellizco, esto si llega)
    if (std::abs (w.deltaY) > std::abs (w.deltaX) * 1.2f || e.mods.isCommandDown() || e.mods.isCtrlDown() || e.mods.isAltDown())
    {
        const float d = ! juce::exactlyEqual (w.deltaY, 0.0f) ? w.deltaY : w.deltaX;
        zoomAt (xToS (e.position.x), std::pow (0.82, (double) d * (w.isInertial ? 2.0 : 4.0))); return;
    }
    anim = 1; userZoomed = true;
    v0 = juce::jlimit (0.0, juce::jmax (0.0, total - span), v0 - w.deltaX * span * 0.35); v1 = v0 + span;
}
void WaveView::mouseMagnify (const juce::MouseEvent& e, float scale) { if (scale > 0) zoomAt (xToS (e.position.x), std::pow (1.0 / scale, 1.6)); }

void WaveView::zoomAt (double at, double factor)
{
    ensureView(); anim = 1;
    const double sr = juce::jmax (1.0, proc.timeline.getSampleRate()), total = juce::jmax ((double) proc.timeline.getMaxPos() * 1.03 + 30.0 * sr, 8.0 * sr), span = v1 - v0;
    const double ns = juce::jlimit (0.004 * sr, total, span * factor), rel = juce::jlimit (0.0, 1.0, (at - v0) / span);       // hasta 4 ms: muestra por muestra
    v0 = juce::jmax (0.0, at - rel * ns); v1 = v0 + ns; userZoomed = true; repaint();
}
void WaveView::zoomStep (int dir)
{
    double at = (v0 + v1) * 0.5;
    if (auto* r = proc.timeline.findRegion (ed.selected)) at = (double) (r->start + r->end) * 0.5;
    else if (ed.hasBars()) at = (double) (ed.selA + ed.selB) * 0.5;
    zoomAt (at, dir > 0 ? 0.5 : 2.0);
}

//==============================================================================
//  LINEA DE COMPASES
//==============================================================================
StripView::StripView (LastBarFXProcessor& p, Editor& e, WaveView& w) : proc (p), ed (e), wave (w) {}
double StripView::total() const { return juce::jmax ((double) proc.timeline.getMaxPos(), ed.barSamples() * 8.0, 1.0); }

bool StripView::box (double& a, double& b) const
{
    if (ed.hasBars()) { a = (double) ed.selA; b = (double) ed.selB; return true; }
    if (auto* r = proc.timeline.findRegion (ed.selected)) { a = (double) r->start; b = (double) r->end; return true; }
    return false;
}
bool StripView::hitTest (int x, int y)
{
    if (y >= 12) return true;
    double a, b; return box (a, b) && std::abs ((float) x - (sToX (a) + sToX (b)) * 0.5f) < 80;       // solo la pastilla sale de la franja
}

void StripView::rebuild()
{
    // cada rayita es un trozo real de la voz: su altura es el nivel y los compases son las lineas altas
    const int w = (int) (x1 - x0) + 4, h = (int) (yBot - yTop) + 4;
    cache = juce::Image (juce::Image::ARGB, w * 2, h * 2, true);
    juce::Graphics g (cache); g.addTransform (juce::AffineTransform::scale (2.0f)); g.addTransform (juce::AffineTransform::translation (2, 2));
    auto& tl = proc.timeline; const double T = total(); const float W = x1 - x0, H = yBot - yTop;
    static const juce::ColourGradient hue = [] { juce::ColourGradient c (juce::Colour (0xffff2ba8), 0, 0, juce::Colour (0xffff2bb8), 1, 0, false);       // los de la maqueta
        c.addColour (0.07, juce::Colour (0xffff3cb0)); c.addColour (0.16, juce::Colour (0xff8a4dff)); c.addColour (0.24, juce::Colour (0xff3a6cff)); c.addColour (0.31, juce::Colour (0xff25b4e0)); c.addColour (0.37, juce::Colour (0xff3ad878));
        c.addColour (0.46, juce::Colour (0xffb4f03a)); c.addColour (0.55, juce::Colour (0xffffb03a)); c.addColour (0.61, juce::Colour (0xffff4a3a)); c.addColour (0.68, juce::Colour (0xffff2f9a)); c.addColour (0.76, juce::Colour (0xff7a48ff)); c.addColour (0.84, juce::Colour (0xff4a50ff)); c.addColour (0.92, juce::Colour (0xffb03cff)); return c; }();
    float mx = 0.02f; const int nb = tl.getNumPeakBlocks(); for (int b = 0; b < nb; ++b) mx = juce::jmax (mx, tl.getPeak (b));
    for (int k = 0; k < 2; ++k)
    {   // la luz de la franja, mas viva abajo
        juce::Graphics::ScopedSaveState ss (g); juce::ColourGradient lg (hue); lg.point1 = { 0, 0 }; lg.point2 = { W, 0 }; lg.multiplyOpacity (0.035f); g.setGradientFill (lg);
        for (int i = 0; i < 8; ++i) g.fillRect (0.0f, H * (0.45f + 0.065f * (float) i) + (float) k * 3, W, H);
    }
    juce::Random rnd (7);
    const int n = (int) (W / 3.1f);
    for (int i = 0; i < n; ++i)
    {
        const float u = ((float) i + 0.5f) / (float) n, x = u * W; const auto c = hue.getColourAtPosition (u);
        const int b0 = (int) ((juce::int64) (T * i / n) >> Timeline::peakShift), b1 = juce::jmax (b0, (int) ((juce::int64) (T * (i + 1) / n) >> Timeline::peakShift));
        float pk = 0; bool heard = false; for (int b = b0; b <= b1; ++b) { pk = juce::jmax (pk, tl.getPeak (b)); heard = heard || tl.isHeard (b); }
        const float lv = heard ? std::pow (juce::jmin (1.0f, pk / mx), 1.5f) : 0.0f, hh = H * (0.08f + 0.80f * lv) * (0.25f + 0.75f * std::pow (rnd.nextFloat(), 1.7f));      // rayitas sueltas, unas altas y otras no
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.05f), x, H - hh * 1.06f, c.withAlpha (heard ? 0.16f : 0.06f), x, H, false)); g.fillRect (x - 1.5f, H - hh, 3.0f, hh);
        g.setColour (c.brighter (0.45f).withAlpha ((0.35f + 0.5f * rnd.nextFloat()) * (heard ? 1.0f : 0.35f))); g.fillRect (x - 0.5f, H - hh * (0.7f + 0.3f * rnd.nextFloat()), 1.0f, hh);
    }
    // compases
    const double bar = ed.barSamples(); const float px = (float) (bar / T) * W; const int ev = px > 26 ? 1 : px > 13 ? 2 : px > 6.5f ? 4 : 8;
    const double off = ed.gridOffset();
    for (int b = 0; (double) b * bar + off <= T; b += ev)
    {
        const float x = (float) ((b * bar + off) / T) * W; if (x < 0) continue; const auto c = hue.getColourAtPosition (juce::jlimit (0.0f, 1.0f, x / W)).brighter (0.5f); const bool big = b % (ev * 4) == 0;
        if (big) { g.setColour (c.withAlpha (0.12f)); g.fillRect (x - 1.5f, H * 0.18f, 3.0f, H); }
        g.setColour (c.withAlpha (big ? 0.80f : 0.45f)); g.fillRect (x - 0.5f, big ? H * 0.18f : H * 0.42f, 1.0f, H);
    }
    { juce::ColourGradient lg (hue); lg.point1 = { 0, 0 }; lg.point2 = { W, 0 }; g.setGradientFill (lg); g.fillRect (0.0f, H - 1, W, 1.8f); }
    // donde ya hay zonas: una linea con el color del efecto
    for (auto& r : tl.getRegions()) if (! r.layers.empty())
    { const float a = (float) ((double) r.start / T) * W, b = (float) ((double) r.end / T) * W; g.setColour (ed.fxColour (r.layers[0].presetKey)); g.fillRoundedRectangle (a, H - 5, juce::jmax (3.0f, b - a), 4.0f, 2.0f); }
}

void StripView::tick (double t)
{
    auto& tl = proc.timeline; const auto ver = tl.captureVersionNow(); const double T = total(), bar = ed.barSamples();
    juce::uint32 sig = ver * 31 + (juce::uint32) proc.timeline.gridOffset; for (auto& r : tl.getRegions()) sig = sig * 31 + (juce::uint32) (r.start ^ (r.end << 3)) + (r.layers.empty() ? 0u : (juce::uint32) r.layers[0].presetKey.hashCode());
    if ((sig != cacheVersion || ! juce::exactlyEqual (T, cacheTotal) || ! juce::exactlyEqual (bar, cacheBar)) && (t - cacheT > 0.25 || ! cache.isValid() || drag != Drag::none || ! tl.uiPlaying.load()))
    { cacheVersion = sig; cacheTotal = T; cacheBar = bar; cacheT = t; rebuild(); repaint(); }
    const float p = 0.85f + 0.15f * (float) std::sin (t * 2.1);
    bool rp = tl.uiPlaying.load() || tl.isAuditioning(); double a, b;
    if (box (a, b) && std::abs (p - pulse) > 0.02f) { pulse = p; rp = true; }
    if (rp || drag != Drag::none) repaint();
}

void StripView::paint (juce::Graphics& g)
{
    auto& tl = proc.timeline; const double T = total(), sr = juce::jmax (1.0, tl.getSampleRate());
    if (! cache.isValid()) rebuild();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    { juce::Graphics::ScopedSaveState ss (g); juce::Path q; q.addRoundedRectangle (x0 - 1, -20.0f, x1 - x0 + 2, yBot + 21, 26.0f); g.reduceClipRegion (q);       // sigue las esquinas de la pantalla
      g.drawImage (cache, { x0 - 2, yTop - 2, x1 - x0 + 4, yBot - yTop + 4 }); }
    g.setFont (lab (18.0f, true, 0.02f)); g.setColour (art::text);
    g.drawText ("0:00", juce::Rectangle<float> (x0 + 7, 18, 60, 20), juce::Justification::centredLeft);
    g.drawText (clockText (tl.getMaxPos() > 0 ? (double) tl.getMaxPos() / sr : 0.0), juce::Rectangle<float> (x1 - 69, 18, 60, 20), juce::Justification::centredRight);

    g.setColour (juce::Colour (0xffb9b4bd).withAlpha (0.38f)); g.fillRect (x0, 9.5f, x1 - x0, 1.0f);      // separa la onda de la regla, como en la maqueta
    // que tramo ves arriba cuando hay zoom
    if (wave.userZoomed && (wave.v0 > 0 || wave.v1 < T))
    {
        const float a = juce::jlimit (x0, x1, sToX (wave.v0)), b = juce::jmax (a + 3, juce::jlimit (x0, x1, sToX (wave.v1)));
        g.setColour (art::text.withAlpha (0.85f)); g.fillRoundedRectangle (a, 11.0f, b - a, 2.4f, 1.2f);
    }
    double a, b;
    if (box (a, b))
    {
        const float xa = sToX (a), xb = juce::jmax (xa + 6, sToX (b)); const auto r = juce::Rectangle<float>::leftTopRightBottom (xa, 10, xb, yBot + 1);
        for (int i = 5; i > 0; --i) { g.setColour (art::green.withAlpha (0.018f * pulse)); g.fillRoundedRectangle (r.expanded ((float) i * 3.0f), 3 + i * 3.0f); }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c2a06).withAlpha (0.50f), 0, r.getY(), juce::Colour (0xff3f9a1c).withAlpha (0.55f * pulse), 0, r.getBottom(), false)); g.fillRect (r);
        // las rayitas de dentro se ven encendidas en verde
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (r.toNearestInt());
          for (float x = xa + 3; x < xb; x += 4.3f) { const auto s0 = (juce::int64) xToS (x), s1 = (juce::int64) xToS (x + 3.1f); float pk = 0; const int e1 = (int) (s1 >> Timeline::peakShift); for (int k = (int) (s0 >> Timeline::peakShift); k <= e1; ++k) pk = juce::jmax (pk, tl.getPeak (k));
              const float hh = (yBot - yTop) * (0.12f + 0.66f * pk) * (0.3f + 0.7f * std::abs (std::sin (x * 12.9898f))); g.setGradientFill (juce::ColourGradient (art::lime.withAlpha (0.08f), x, yBot - hh, art::lime.withAlpha (0.5f), x, yBot, false)); g.fillRect (x, yBot - hh, 1.0f, hh); }
          const double bar = ed.barSamples(); g.setColour (art::lime.withAlpha (0.55f)); const double o = ed.gridOffset(); for (double s = std::ceil ((a - o) / bar) * bar + o; s < b; s += bar) if (sToX (s) > xa + 2) g.fillRect (sToX (s) - 0.5f, r.getY() + 24, 1.0f, r.getHeight()); }
        if (ed.hasBars() && ed.parts().size() > 1)
        {   // varios tramos: lo que queda en medio, apagado, y cada tramo con su marco
            const auto& q = ed.parts(); g.setColour (juce::Colour (0xff050408).withAlpha (0.78f)); for (size_t i = 0; i + 1 < q.size(); ++i) g.fillRect (juce::Rectangle<float>::leftTopRightBottom (sToX ((double) q[i].b), r.getY() - 1, sToX ((double) q[i + 1].a), r.getBottom() + 1));
            for (auto& p : q) art::neonRect (g, juce::Rectangle<float>::leftTopRightBottom (sToX ((double) p.a), r.getY(), juce::jmax (sToX ((double) p.a) + 3, sToX ((double) p.b)), r.getBottom()), 2.5f, juce::Colour (0xffb2f05a), art::green, 1.6f, 0.5f * pulse);
        }
        else art::neonRect (g, r, 2.5f, juce::Colour (0xffb2f05a), art::green, 1.7f, 0.5f * pulse);
        // asas
        const float my = (yTop + yBot) * 0.5f + 1;
        for (int k = 0; k < 2; ++k)
        {
            const float d = k ? 1.0f : -1.0f, hx = (k ? xb : xa) + d * 5.0f, o = overHandle == k + 1 ? 1.35f : 1.0f; juce::Path t; t.addTriangle (hx, my - 11 * o, hx, my + 11 * o, hx + d * 15 * o, my);
            g.setColour (art::green.withAlpha (0.12f)); g.strokePath (t, juce::PathStrokeType (6));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe3f5c8), hx, my - 10, juce::Colour (0xffa9dc78), hx, my + 12, false)); g.fillPath (t);
        }
        // pastilla con los compases
        juce::String many; if (ed.hasBars() && ed.parts().size() > 1) { double len = 0; for (auto& p : ed.parts()) len += (double) p.length(); many = juce::String (ed.parts().size()) + " PARTS  \xc2\xb7  " + juce::String (len / sr, 2) + " s"; }
        const auto txt = many.isNotEmpty() ? many : drag == Drag::left || drag == Drag::right || drag == Drag::move || wave.draggingSelection() ? ed.exactText (a, b) : ed.barsText (a, b); g.setFont (lab (18.5f, true, 0.03f));
        const float tw = juce::jmax (145.0f, (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), txt) + 32);
        auto pr = juce::Rectangle<float> (juce::jlimit (6.0f, (float) getWidth() - tw - 6, (xa + xb) * 0.5f - tw * 0.5f), 4, tw, 28);
        g.setColour (juce::Colour (0xf0050805)); g.fillRoundedRectangle (pr, 9); art::neonRect (g, pr, 9, art::lime, art::green, 1.3f, 0.35f);
        art::neonText (g, txt, pr, art::lime, juce::Justification::centred, 0.4f);
    }
    if (drag == Drag::add) { g.setColour (art::lime.withAlpha (0.3f)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (sToX ((double) addA), 10.0f, juce::jmax (sToX ((double) addA) + 2, sToX ((double) addB)), yBot + 4)); }
    // cabezal
    const auto ph = tl.uiPlaying.load() ? tl.uiPlayPos.load() : tl.getAuditionPos();
    if (ph >= 0 && (double) ph <= T) { const float x = sToX ((double) ph); g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (x - 3, 10.0f, 6.0f, yBot - 10); g.setColour (juce::Colours::white); g.fillRect (x - 0.8f, 10.0f, 1.6f, yBot - 10); }
}

void StripView::mouseMove (const juce::MouseEvent& e)
{
    double a, b; int h = 0;
    if (box (a, b)) { const float xa = sToX (a), xb = sToX (b), x = e.position.x; if (x > xa - 32 && x < xa + 5) h = 1; else if (x < xb + 32 && x > xb - 5) h = 2; else if (x > xa && x < xb) h = 3; }
    if (h != overHandle) { overHandle = h; repaint(); }
    setMouseCursor (h == 1 || h == 2 ? juce::MouseCursor::LeftRightResizeCursor : h == 3 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::IBeamCursor);
}
void StripView::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e); undoPushed = false; dragS = xToS (e.position.x); origParts = ed.parts(); if (e.mods.isCommandDown()) { drag = Drag::add; addA = addB = (juce::int64) dragS; return; } double a = 0, b = 0; const bool has = box (a, b); origA = a; origB = b;
    if (ed.tool == Tool::hand && ! ed.barsMode) { drag = Drag::pan; mouseDrag (e); return; }
    drag = has && overHandle == 1 ? Drag::left : has && overHandle == 2 ? Drag::right : has && overHandle == 3 ? Drag::move : Drag::create;
}
void StripView::mouseDrag (const juce::MouseEvent& e)
{
    const double s = xToS (e.position.x); auto& tl = proc.timeline;
    if (drag == Drag::pan) { const double sp = wave.v1 - wave.v0; wave.v0 = juce::jlimit (0.0, juce::jmax (0.0, total() - sp), s - sp * 0.5); wave.v1 = wave.v0 + sp; wave.userZoomed = true; return; }
    if (drag == Drag::add) { addA = wave.snap ((juce::int64) juce::jmin (s, dragS), -1); addB = wave.snap ((juce::int64) juce::jmax (s, dragS), 1); repaint(); return; }
    if (drag == Drag::create) { if (e.getDistanceFromDragStart() > 3) ed.setBars (wave.snap ((juce::int64) juce::jmin (s, dragS), -1), wave.snap ((juce::int64) juce::jmax (s, dragS), 1)); return; }
    if (drag == Drag::none || e.getDistanceFromDragStart() < 2) return;
    juce::int64 a = (juce::int64) origA, b = (juce::int64) origB;
    if (ed.hasBars())
    {
        if (drag == Drag::left) ed.dragPartEdge (0, true, wave.snap ((juce::int64) s)); else if (drag == Drag::right) ed.dragPartEdge ((int) ed.parts().size() - 1, false, wave.snap ((juce::int64) s));
        else { auto& sel = tl.selection; sel.set (origParts); sel.move (wave.snap ((juce::int64) (origA + s - dragS)) - a, 0, std::numeric_limits<juce::int64>::max() / 4); ed.syncSelection(); }      // todos juntos, con sus distancias
    }
    else if (auto* r = tl.findRegion (ed.selected))
    {
        if (! undoPushed) { tl.pushUndo(); undoPushed = true; }
        const auto mn = (juce::int64) (0.05 * tl.getSampleRate());
        if (drag == Drag::left) a = std::max<juce::int64> (0, juce::jmin (wave.snap ((juce::int64) s), b - mn)); else if (drag == Drag::right) b = juce::jmax (wave.snap ((juce::int64) s), a + mn);
        else { const auto len = b - a; a = std::max<juce::int64> (0, wave.snap ((juce::int64) (origA + s - dragS))); b = a + len; }
        if (a != r->start || b != r->end) tl.setRegionBounds (r->id, a, b);
    }
    repaint();
}
void StripView::mouseUp (const juce::MouseEvent& e)
{
    const auto was = drag; drag = Drag::none;
    if (was == Drag::add) { if (e.getDistanceFromDragStart() <= 3) ed.togglePart ((juce::int64) dragS); else ed.addPart (addA, addB); ed.setBarsMode (false); repaint(); return; }
    if (was == Drag::create && e.getDistanceFromDragStart() <= 3 && e.getNumberOfClicks() < 2)
    {   // un toque: con rejilla elige ese paso; en FREE pone ahi el cursor de PLAY
        const auto at = wave.snap ((juce::int64) dragS, -1);
        if (ed.gridIndex > 0) ed.setBars (at, at + (juce::int64) std::llround (ed.gridSamples())); else { wave.cursor = at; ed.clearBars(); wave.repaint(); }
    }
    if (undoPushed) ed.zonesChanged();
    if (was != Drag::none && was != Drag::pan) { ed.setBarsMode (false); double a, b; if (box (a, b) && (b - a) < total() * 0.5 && e.getNumberOfClicks() < 2) wave.focusOn (a, b); }
    repaint();
}
void StripView::mouseDoubleClick (const juce::MouseEvent&) { ed.clearBars(); wave.showAll(); repaint(); }

//==============================================================================
//  LUCES, CASILLAS Y PERILLAS
//==============================================================================
namespace
{
    art::Lamp lampFor (LampButton::Kind k)
    {
        switch (k) { case LampButton::Kind::bars: return art::Lamp::bars; case LampButton::Kind::gear: return art::Lamp::gear; case LampButton::Kind::select: return art::Lamp::select;
                     case LampButton::Kind::apply: return art::Lamp::apply; default: return art::Lamp::star; }
    }
}
bool LampButton::hitTest (int x, int y)
{
    if (kind == Kind::select || kind == Kind::apply) return getLocalBounds().reduced (14, 16).contains (x, y);
    if (kind == Kind::play) return juce::Point<int> (x, y).getDistanceFrom (getLocalBounds().getCentre()) < getWidth() / 2;
    return true;
}
bool LampButton::tick (double t, float dt, float live)
{
    juce::ignoreUnused (dt);
    bool ch = approach (over01, isOver() ? 1.0f : 0.0f, 0.30f); ch = approach (down01, isDown() ? 1.0f : 0.0f, 0.55f) || ch; ch = approach (lit01, lit ? 1.0f : 0.0f, 0.25f) || ch;
    if (pulse > 0.004f) { pulse *= 0.90f; ch = true; } else pulse = 0;
    breath = 0.5f + 0.5f * (float) std::sin (t * 1.6 + (double) (int) kind) + live;
    const float v = kind == Kind::select || kind == Kind::apply || kind == Kind::status || kind == Kind::star ? std::round (breath * 10.0f) : 0.0f;
    if (! juce::exactlyEqual (v, shown)) { shown = v; ch = true; }
    if (ch) repaint();
    return ch;
}
void LampButton::paintButton (juce::Graphics& g, bool, bool)
{
    const auto r = getLocalBounds().toFloat();
    switch (kind)
    {
        case Kind::bars: case Kind::gear: case Kind::select: case Kind::apply: case Kind::star:
        {
            const bool big = kind == Kind::select || kind == Kind::apply;
            const float a = (big ? 0.10f * breath : 0.05f * breath) + 0.40f * over01 + 0.55f * lit01 + 0.35f * down01 + pulse;
            g.setOrigin (-getX(), -getY()); art::drawLamp (g, lampFor (kind), juce::jmin (1.0f, a));
            if (a > 1.0f) art::drawLamp (g, lampFor (kind), juce::jmin (1.0f, a - 1.0f));
            break;
        }
        case Kind::status:
        {
            const auto c = led; const juce::Point<float> p (16, r.getCentreY()); const float k = 0.75f + 0.25f * juce::jmin (1.3f, breath);
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.55f * k), p, c.withAlpha (0.0f), p.translated (17, 0), true)); g.fillEllipse (p.x - 17, p.y - 17, 34, 34);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.9f), p.translated (-2, -2), c, p.translated (6, 6), true)); g.fillEllipse (p.x - 7.5f, p.y - 7.5f, 15, 15);
            g.setFont (lab (17.5f, true, 0.02f));
            art::neonText (g, label, r.withTrimmedLeft (38), c.interpolatedWith (juce::Colours::white, 0.12f + 0.3f * over01), juce::Justification::centredLeft, 0.5f);
            break;
        }
        case Kind::undo: case Kind::redo:
        {
            const auto c = kind == Kind::undo ? art::lime : art::pink; if (over01 < 0.01f) break;
            g.setColour (juce::Colour (0xff08070b).withAlpha (over01)); g.fillRoundedRectangle (r.withSizeKeepingCentre (r.getWidth() - 4, 34), 12);
            art::drawIcon (g, kind == Kind::undo ? "undo" : "redo", r.withSizeKeepingCentre (24 + 3 * down01, 24 + 3 * down01), c.withAlpha (over01 * (isEnabled() ? 1.0f : 0.3f)));
            break;
        }
        case Kind::play:
        {
            const float a = juce::jmax (over01, lit01);  /* en reposo, solo el metal de la maqueta */ const auto c = lit ? art::lime : art::pink.interpolatedWith (juce::Colours::white, 0.2f);
            const float rad = r.getWidth() * 0.5f - 7;
            if (lit01 > 0.01f || over01 > 0.01f) { juce::Path p; p.addEllipse (r.getCentreX() - rad, r.getCentreY() - rad, rad * 2, rad * 2); art::neonPath (g, p, c.withAlpha (juce::jmax (lit01, over01 * 0.7f)), c.withAlpha (juce::jmax (lit01, over01 * 0.7f)), 1.8f, 0.8f); }
            const auto ir = r.withSizeKeepingCentre (30 - 3 * down01, 30 - 3 * down01);
            art::drawIcon (g, lit ? "stop" : "play", ir.expanded (4), c.withAlpha (0.10f * a)); art::drawIcon (g, lit ? "stop" : "play", ir, c.withAlpha (a));
            break;
        }
        case Kind::zoomIn: case Kind::zoomOut:
        {
            const float a = 0.22f + 0.78f * over01; const auto c = art::lime;
            if (over01 > 0.01f) { g.setGradientFill (juce::ColourGradient (art::green.withAlpha (0.35f * over01), r.getCentre(), art::green.withAlpha (0.0f), { r.getCentreX(), r.getY() }, true)); g.fillRoundedRectangle (r, 12); }
            art::drawIcon (g, kind == Kind::zoomIn ? "plus" : "minus", r.withSizeKeepingCentre (19 + 3 * down01, 19 + 3 * down01), c.withAlpha (a)); break;
        }
    }
}

bool FxTile::tick (float dt)
{
    juce::ignoreUnused (dt);
    bool ch = approach (on01, on ? 1.0f : 0.0f, 0.28f); ch = approach (over01, isOver() ? 1.0f : 0.0f, 0.3f) || ch; ch = approach (down01, isDown() ? 1.0f : 0.0f, 0.5f) || ch;
    if (pop > 0.01f) { pop *= 0.86f; ch = true; } else pop = 0;
    if (ch) repaint();
    return ch;
}
void FxTile::paintButton (juce::Graphics& g, bool, bool)
{
    const auto r = getLocalBounds().toFloat().reduced ((float) margin); const float k = 1.0f - 0.04f * down01 + 0.06f * pop;
    if (! juce::approximatelyEqual (k, 1.0f)) g.addTransform (juce::AffineTransform::scale (k, k, r.getCentreX(), r.getCentreY()));
    const float lit = juce::jmin (1.0f, on01 + 0.45f * over01 * (1 - on01)); const auto fc = art::fxColours (id);
    const auto frame = fc.a.interpolatedWith (art::green, on01);                                                       // elegido = verde INSANE; si no, su color
    art::drawTile (g, r, false, 1.0f, fc.a); art::drawTile (g, r, true, lit, on01 > 0.5f ? art::green : fc.a); if (pop > 0.01f) art::drawTile (g, r, true, pop * 0.6f, frame);
    const auto halo = fc.a;
    const auto lines = juce::StringArray::fromTokens (name, " ", ""); const bool two = lines.size() > 1;
    const float ih = juce::jmin (46.0f, r.getHeight() * 0.42f, r.getWidth() * 0.52f); float lh = juce::jlimit (11.0f, 17.5f, r.getHeight() * 0.204f);
    const juce::Rectangle<float> ir (r.getCentreX() - ih * 0.5f, r.getY() + r.getHeight() * (two ? 0.13f : 0.16f), ih, ih);
    const auto up = [over = over01] (juce::Colour c) { return c.interpolatedWith (juce::Colours::white, 0.22f * over); };
    if (fc.b == fc.a) art::drawFxIcon (g, id, ir, up (fc.a), halo, 0.9f + 0.9f * lit);
    else
    {   // dos colores: cada mitad del icono con el suyo
        const auto L = r.expanded (8);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (L.withRight (r.getCentreX()).toNearestInt()); art::drawFxIcon (g, id, ir, up (fc.a), fc.a, 0.9f + 0.9f * lit); }
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (L.withLeft (r.getCentreX()).toNearestInt()); art::drawFxIcon (g, id, ir, up (fc.b), fc.b, 0.9f + 0.9f * lit); }
    }
    const auto tc = fc.a.interpolatedWith (juce::Colour (0xffe9e6ea), 0.93f + 0.05f * lit); const float maxW = r.getWidth() - 8;
    auto line = [&] (const juce::String& t, float y) { g.setFont (lab (lh, true, 0.01f).withHorizontalScale (0.9f)); const float need = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t); if (need > maxW) g.setFont (lab (lh, true, 0.0f).withHorizontalScale (0.9f * maxW / need));
        art::neonText (g, t, { r.getX() + 2, y, r.getWidth() - 4, lh + 2 }, tc, juce::Justification::centred, 0.15f + 0.3f * lit); };
    if (two)
    {
        const auto last = lines[lines.size() - 1], first = lines.joinIntoString (" ", 0, lines.size() - 1); const float y = r.getBottom() - lh * 1.84f - r.getHeight() * 0.085f;
        line (first, y); line (last, y + lh * 0.84f);
    }
    else line (name, r.getBottom() - lh - r.getHeight() * 0.13f);
    if (zones > 0) { g.setColour (halo); for (int i = 0; i < juce::jmin (3, zones); ++i) g.fillEllipse (r.getRight() - 11.0f - 6.0f * (float) i, r.getY() + 7, 3.8f, 3.8f); }       // zonas que lo usan
}

Shelf::Shelf()
{
    addAndMakeVisible (row); row.setInterceptsMouseClicks (false, true);
    for (int i = 0; i < 2; ++i) { edges[i].right = i == 1; edges[i].click = [this, i] { slide (i ? 1 : -1); }; edges[i].setMouseCursor (juce::MouseCursor::PointingHandCursor); addChildComponent (edges[i]); }
}
void Shelf::add (std::unique_ptr<FxTile> t) { row.addAndMakeVisible (*t); t->addMouseListener (this, false); tiles.push_back (std::move (t)); layout(); }
void Shelf::layout()
{
    if (getWidth() <= 0) return;
    const int n = (int) tiles.size(), M = FxTile::margin; const bool one = getHeight() < 150, pages = n > 32; const int cols = one ? n : pages ? 16 + (n - 32 + 1) / 2 : 16;      // una sola fila: los mismos efectos en el mismo orden
    span = (float) cols * pitch - (pitch - tileW); pos = juce::jlimit (0.0f, maxScroll(), pos); target = juce::jlimit (0.0f, maxScroll(), target);
    row.setBounds (juce::roundToInt (pad - pos) - M, 0, (int) std::ceil (span) + 2 * M, getHeight());
    for (int i = 0; i < n; ++i)
    {
        int c, r; if (one) { c = i; r = 0; } else if (i < 32) { c = i % 16; r = i / 16; } else { const int half = (n - 32 + 1) / 2, k = i - 32; r = k / half; c = 16 + k % half; }      // la primera pantalla es la de la maqueta
        tiles[(size_t) i]->setBounds (juce::Rectangle<float> ((float) c * pitch + (float) M, 8.0f + (float) r * rowPitch, tileW, tileH).toNearestInt().expanded (M));
    }
    for (int i = 0; i < 2; ++i) { edges[i].setVisible (i ? pos < maxScroll() - 2 : pos > 2); edges[i].setBounds (i ? getWidth() - 34 : 0, 0, 34, getHeight()); }
    countHidden();
}
void Shelf::countHidden()
{
    int n[2] = { 0, 0 }; for (auto& t : tiles) { const float c = (float) (row.getX() + t->getBounds().getCentreX()); if (c < pad) ++n[0]; if (c > (float) getWidth() - pad) ++n[1]; }
    for (int i = 0; i < 2; ++i) if (edges[i].more != n[i]) { edges[i].more = n[i]; edges[i].repaint(); }
}
void Shelf::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{   // siempre para en una columna entera: ninguna casilla se queda a medias
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY; const double now = juce::Time::getMillisecondCounterHiRes();
    if (now - wheelT > 250) wheel = target; wheelT = now; wheel = juce::jlimit (0.0f, maxScroll(), wheel - d * 620.0f); target = juce::jmin (maxScroll(), snapped (wheel));
}
void Shelf::reveal (const juce::String& id)
{
    for (auto& t : tiles) if (t->id == id)
    {
        const float a = (float) t->getX(), W = (float) getWidth() - 2 * pad;
        if (a < target - 2) target = snapped (a); else if (a + tileW > target + W + 2) target = juce::jmin (maxScroll(), snapped (a - 15 * pitch));
    }
}
bool Shelf::tick (float dt)
{
    for (auto& t : tiles) t->tick (dt);
    blink += dt; for (auto& e : edges) if (e.isVisible()) if (const float v = std::round ((0.5f + 0.5f * (float) std::sin (blink * 2.4)) * 8) / 8; ! juce::exactlyEqual (v, e.glow)) { e.glow = v; e.repaint(); }      // late despacio, para que se note que hay mas
    if (std::abs (target - pos) < 0.4f) { if (juce::exactlyEqual (pos, target)) return false; pos = target; } else pos += (target - pos) * juce::jmin (1.0f, dt * 12.0f);
    layout(); return true;
}
void Shelf::Edge::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (back != nullptr && back->isValid())
    {
        // el trozo de carcasa que hay debajo, opaco en el borde y transparente hacia las casillas; se prepara una vez por tamano
        const float k = (float) back->getWidth() / (float) art::baseW; const auto at = getPosition() + getParentComponent()->getPosition();
        const int w = juce::roundToInt (r.getWidth() * k), h = juce::roundToInt (r.getHeight() * k);
        if (cover.getWidth() != w || cover.getHeight() != h)
        {
            cover = juce::Image (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true, juce::SoftwareImageType());
            { juce::Graphics c (cover); c.drawImageAt (*back, -juce::roundToInt ((float) at.x * k), -juce::roundToInt ((float) at.y * k)); }
            juce::Image::BitmapData d (cover, juce::Image::BitmapData::readWrite);
            for (int x = 0; x < d.width; ++x)
            {
                const float in = (float) (right ? d.width - 1 - x : x) / (float) d.width, t = juce::jlimit (0.0f, 1.0f, (1.0f - in) / 0.16f), a = t * t * (3.0f - 2.0f * t);
                for (int y = 0; y < d.height; ++y) reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x, y))->multiplyAlpha (a);
            }
        }
        g.drawImage (cover, r);
    }
    // boton encendido: flecha grande y cuantos efectos faltan por ese lado
    const bool over = isMouseOver(); const float h = juce::jmin (150.0f, r.getHeight() - 14); const auto b = juce::Rectangle<float> (right ? r.getRight() - 31 : 2.0f, r.getCentreY() - h * 0.5f, 29, h);
    g.setColour (juce::Colour (0xff0a1305)); g.fillRoundedRectangle (b, 9); g.setColour (art::green.withAlpha (over ? 0.42f : 0.12f + 0.16f * glow)); g.fillRoundedRectangle (b, 9); art::neonRect (g, b.reduced (1), 8, art::lime, art::green, 1.7f, over ? 1.3f : 0.4f + 0.6f * glow);
    const float d = right ? 1.0f : -1.0f, x = b.getCentreX(), y = b.getCentreY() - 9; juce::Path p; p.startNewSubPath (x - d * 5, y - 15); p.lineTo (x + d * 6, y); p.lineTo (x - d * 5, y + 15);
    art::neonPath (g, p, juce::Colours::white, art::lime, 3.6f, 1.0f);
    g.setColour (juce::Colours::white); g.setFont (lab (15.5f, true, 0)); g.drawText ("+" + juce::String (more), juce::Rectangle<float> (b.getX(), y + 21, b.getWidth(), 18), juce::Justification::centred);
}

Macro::Macro()
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); setRange (0, 1, 0);
    setRotaryParameters (pi * 1.35f, pi * 2.65f, true); setMouseDragSensitivity (190); setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (false);
}
bool Macro::tick (float dt, float live)
{
    juce::ignoreUnused (dt);
    bool ch = approach (shown, (float) getValue(), isMouseButtonDown() ? 0.75f : 0.30f); ch = approach (hot, isEnabled() && isMouseOverOrDragging() ? 1.0f : 0.0f, 0.3f) || ch;
    const float l = std::round (live * 12.0f) / 12.0f; if (! juce::exactlyEqual (l, lv)) { lv = l; ch = true; }
    if (ch) repaint();
    return ch;
}
void Macro::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / 170.0f; g.addTransform (juce::AffineTransform::scale (s));
    const juce::Point<float> c (85, 85); const float R = 69.0f, a0 = -2.05f, a1 = 2.05f, ang = a0 + shown * (a1 - a0), en = isEnabled() ? 1.0f : 0.22f;
    juce::Path tr; tr.addCentredArc (c.x, c.y, R, R, 0, a0, a1, true);
    art::drawKnob (g, c, 62.0f); g.setColour (juce::Colour (0xff5a5068).withAlpha (0.75f * en)); g.strokePath (tr, juce::PathStrokeType (2.0f));
    if (shown > 0.003f && isEnabled())
    {
        juce::Path p; p.addCentredArc (c.x, c.y, R, R, 0, a0, ang, true); const float k = 0.85f + 0.25f * hot + 0.35f * lv;
        const float ws[] = { 24, 16, 10 }, as[] = { 0.05f, 0.10f, 0.20f };
        for (int i = 0; i < 3; ++i) { g.setColour (halo.withAlpha (as[i] * k)); g.strokePath (p, juce::PathStrokeType (ws[i], juce::PathStrokeType::curved, i == 2 ? juce::PathStrokeType::butt : juce::PathStrokeType::rounded)); }
        g.setColour (halo.interpolatedWith (core, 0.5f)); g.strokePath (p, juce::PathStrokeType (6.0f)); g.setColour (core.interpolatedWith (juce::Colours::white, 0.15f + 0.2f * hot)); g.strokePath (p, juce::PathStrokeType (3.2f));
    }
    // marca de la perilla y valor
    auto pt = [&] (float rad) { return juce::Point<float> (c.x + std::sin (ang) * rad, c.y - std::cos (ang) * rad); };
    juce::Path m; m.startNewSubPath (pt (22)); m.lineTo (pt (40)); art::neonPath (g, m, juce::Colours::white.withAlpha (en), halo.withAlpha (0.6f * en), 2.4f, 0.5f);
    if (hot > 0.02f) { g.setFont (lab (20.0f, true, 0.01f)); art::neonText (g, valueText, juce::Rectangle<float> (85 - 30, 85 - 12, 60, 24), core.withAlpha (hot), juce::Justification::centred, 0.5f * hot); }
}

//==============================================================================
//  ENCENDIDO
//==============================================================================
Intro::Intro() { setOpaque (false); setWantsKeyboardFocus (true); }
double Intro::now() const { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
void Intro::start() { t0 = now(); skipAt = -1; fixedT = -1; running = true; setVisible (true); toFront (true); vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { frame(); }); }
void Intro::skip() { if (running && skipAt < 0) skipAt = now() - t0; }
void Intro::frame()
{
    const double t = now() - t0;
    if (skipAt >= 0 ? t > skipAt + 0.28 : t > length) { running = false; vblank.reset(); if (onFinished) onFinished(); return; }
    repaint();
}
void Intro::paint (juce::Graphics& g)
{
    const double t = fixedT >= 0 ? fixedT : now() - t0;
    const float out = skipAt >= 0 ? clamp01 ((t - skipAt) / 0.28) : clamp01 ((t - 2.1) / 0.65);
    g.setColour (juce::Colours::black.withAlpha (1.0f - ease (out))); g.fillRect (getLocalBounds());
    if (out >= 1) return;
    const float k = 1.0f - ease (out);
    // tubos que arrancan: parpadean y se quedan
    auto tube = [t] (double at) { const double d = t - at; if (d < 0) return 0.0f; if (d < 0.5) return std::sin (d * 97.0) * std::sin (d * 41.0) > 0.0 ? 0.25f + 0.6f * (float) d : 0.05f; return clamp01 (0.6 + (d - 0.5) * 2.0); };
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) art::baseW));
    art::drawLamp (g, art::Lamp::edgeGreen, tube (0.15) * k); art::drawLamp (g, art::Lamp::edgePink, tube (0.35) * k);
    const auto la = art::lampArea (art::Lamp::logo); const float lk = tube (0.8) * k;
    for (int pass = 0; pass < 3; ++pass)            // el letrero, con la separacion de color del tubo
    {
        juce::Graphics::ScopedSaveState ss (g); const float off = (float) (1.0 - clamp01 ((t - 0.8) / 0.9)) * 16.0f;
        g.addTransform (juce::AffineTransform::scale (2.1f, 2.1f, la.getCentreX(), la.getCentreY()).translated (art::baseW * 0.5f - la.getCentreX() + (float) (pass - 1) * off, art::baseH * 0.44f - la.getCentreY()));
        art::drawLamp (g, art::Lamp::logo, pass == 1 ? lk : lk * 0.35f);
    }
    art::drawLamp (g, art::Lamp::select, tube (1.4) * k); art::drawLamp (g, art::Lamp::apply, tube (1.5) * k);
    art::scanlines (g, { 0, 0, (float) art::baseW, (float) art::baseH }, 0.3f * k);
}

// Tirador para cambiar el tamano: fuera de la silueta no se ve nada hasta que pasas el raton
void insane::Look::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    if (! over && ! dragging) return;
    juce::Path p; for (float k : { 0.25f, 0.55f }) { p.startNewSubPath ((float) w * k, (float) h); p.lineTo ((float) w, (float) h * k); }
    art::neonPath (g, p, art::lime, art::green, 1.4f, 0.8f);
}
