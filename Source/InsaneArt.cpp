#include "InsaneArt.h"
#include "BinaryData.h"

namespace insane::art
{
namespace
{
    juce::Image load (const void* d, int n) { return juce::ImageFileFormat::loadFrom (d, (size_t) n); }
}

const juce::Image& shell() { static const auto i = load (BinaryData::carcasa_jpg, BinaryData::carcasa_jpgSize); return i; }

juce::Image plate (int w, int h)
{
    static const auto mask = load (BinaryData::silueta_png, BinaryData::silueta_pngSize);
    juce::Image out (juce::Image::ARGB, w, h, true, juce::SoftwareImageType()), m (juce::Image::RGB, w, h, true, juce::SoftwareImageType());
    { juce::Graphics g (out); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (shell(), out.getBounds().toFloat()); }
    { juce::Graphics g (m);   g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (mask, m.getBounds().toFloat()); }
    juce::Image::BitmapData o (out, juce::Image::BitmapData::readWrite), a (m, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < h; ++y)
    {
        auto* d = (juce::PixelARGB*) o.getLinePointer (y); auto* s = (juce::PixelRGB*) a.getLinePointer (y);
        for (int x = 0; x < w; ++x) if (const auto k = s[x].getGreen(); k < 255) d[x].multiplyAlpha ((int) k);
    }
    return out;
}

const juce::Image& lamp (Lamp l)
{
    static const juce::Image im[] = {
        load (BinaryData::barras_luz_png, BinaryData::barras_luz_pngSize),     load (BinaryData::engrane_luz_png, BinaryData::engrane_luz_pngSize),
        load (BinaryData::select_luz_png, BinaryData::select_luz_pngSize),     load (BinaryData::apply_luz_png, BinaryData::apply_luz_pngSize),
        load (BinaryData::estrella_luz_png, BinaryData::estrella_luz_pngSize), load (BinaryData::logo_luz_png, BinaryData::logo_luz_pngSize),
        load (BinaryData::borde_verde_png, BinaryData::borde_verde_pngSize),   load (BinaryData::borde_rosa_png, BinaryData::borde_rosa_pngSize) };
    return im[(int) l];
}

juce::Rectangle<float> lampArea (Lamp l)
{
    static const juce::Rectangle<float> r[] = { { 1050, 28, 74, 66 }, { 1154, 34, 58, 58 }, { 194, 812, 388, 106 }, { 950, 812, 382, 106 },
                                                { 728, 830, 62, 62 }, { 168, 10, 368, 146 }, { 10, 0, 120, 926 }, { 1366, 4, 146, 922 } };
    return r[(int) l];
}

FxColours fxColours (const juce::String& id)
{
    const juce::Colour pinkN (0xffff2eb8), cyan (0xff4fc6f4), blu (0xff4f8dff), lil (0xff7a7cff), vio (0xffb24dff), orange (0xffff7a1c), grn (0xff62f01e), ice (0xff46a6ff), lav (0xffd58bff), deep (0xff8a3cff), limeN (0xff9bf22a), redN (0xffff4058), mintN (0xff36f2c0), gold (0xffffb52e);
    static const std::map<juce::String, FxColours> m {
        { "seq", { limeN, limeN } },       { "stutter", { pinkN, pinkN } },  { "rhythm", { cyan, cyan } },     { "pitch", { blu, blu } },      { "funky", { orange, orange } },   { "riser", { grn, grn } },
        { "freeze", { ice, ice } },        { "angel", { pinkN, pinkN } },      { "slice", { cyan, cyan } },      { "abyss", { vio, vio } },       { "twin", { limeN, limeN } },      { "trail", { orange, orange } },
        { "rec", { cyan, cyan } },         { "deepvox", { cyan, cyan } },   { "chop", { pinkN, pinkN } },     { "highvox", { ice, ice } },      { "hall", { pinkN, pinkN } },        { "gate", { grn, grn } },
        { "pan", { grn, limeN } },         { "warp", { lil, lil } },        { "aura", { pinkN, pinkN } },      { "shift", { lil, lil } },        { "bend", { grn, mintN } },        { "lift", { pinkN, pinkN } },
        { "halo", { orange, orange } },      { "space", { lil, orange } },
        { "tremolo", { pinkN, cyan } },    { "revtrem", { vio, pinkN } },    { "stretch", { mintN, mintN } },
        { "reverb", { cyan, cyan } },       { "delay", { pinkN, pinkN } },    { "eq", { grn, grn } },           { "filter", { orange, gold } },   { "distort", { redN, orange } },   { "glitch", { cyan, mintN } },
        { "throw", { pinkN, pinkN } },     { "reverse", { vio, vio } },      { "tape", { gold, orange } },     { "demon", { redN, redN } },      { "doubler", { limeN, limeN } },   { "phone", { mintN, mintN } },
        { "revverb", { ice, deep } },      { "chorus", { grn, mintN } },     { "harmony", { gold, gold } },    { "preset", { lav, lav } } };
    const auto it = m.find (id); return it != m.end() ? it->second : FxColours { pink, pink };
}

// El marco es un mapa de luz (B = luz, G = vidrio, R = blancura): se tine una vez por color y se guarda
static const juce::Image& tileImage (bool lit, juce::Colour c)
{
    static std::map<juce::uint32, juce::Image> cache; auto& out = cache[c.getARGB() ^ (lit ? 0u : 0x01000000u)]; if (out.isValid()) return out;
    const auto src = (lit ? load (BinaryData::casilla_on_png, BinaryData::casilla_on_pngSize) : load (BinaryData::casilla_off_png, BinaryData::casilla_off_pngSize)).convertedToFormat (juce::Image::RGB);
    const int w = src.getWidth(), h = src.getHeight(); juce::Image im (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    juce::Image::BitmapData s (src, juce::Image::BitmapData::readOnly), d (im, juce::Image::BitmapData::writeOnly); const float cr = c.getFloatRed(), cg = c.getFloatGreen(), cb = c.getFloatBlue();
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
    {
        const auto p = s.getPixelColour (x, y); const float L = p.getFloatBlue(), body = p.getFloatGreen(), wh = lit ? p.getFloatRed() * 0.8f : 0.88f - 0.36f * (float) y / (float) h;      // apagada: filo de metal, con su color hacia abajo
        const float a = juce::jmax (L, body * (lit ? 0.30f : 0.97f)), k = L / juce::jmax (0.001f, a);                    // vidrio oscuro debajo de la luz
        d.setPixelColour (x, y, juce::Colour::fromFloatRGBA ((cr + (1 - cr) * wh) * k, (cg + (1 - cg) * wh) * k, (cb + (1 - cb) * wh) * k, a));
    }
    return out = im;
}

void drawKnob (juce::Graphics& g, juce::Point<float> c, float radius)
{
    static const auto im = load (BinaryData::perilla_png, BinaryData::perilla_pngSize);
    const float r = radius * 50.0f / 41.0f; g.setOpacity (1.0f); g.drawImage (im, { c.x - r, c.y - r, r * 2, r * 2 });
}

void drawTitle (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, float glow)
{
    static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (BinaryData::ProtestRevolutionCaps_ttf, BinaryData::ProtestRevolutionCaps_ttfSize);
    juce::GlyphArrangement ga; ga.addLineOfText (juce::Font (juce::FontOptions (f).withHeight (100.0f)), t, 0, 100); juce::Path p; ga.createPath (p);
    if (p.isEmpty()) return;
    p.applyTransform (juce::AffineTransform::shear (-0.24f, -0.07f)); const auto b = p.getBounds();                       // inclinado y subiendo, como escrito de un tiron
    const float k = juce::jmin (r.getHeight() / 82.0f, r.getWidth() / b.getWidth());
    p.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getCentreY()).scaled (k).translated (r.getX(), r.getCentreY()));
    const float ws[] = { 15, 9, 5 }, as[] = { 0.05f, 0.09f, 0.16f }; const auto j = juce::PathStrokeType::curved; const auto e = juce::PathStrokeType::rounded;
    for (int i = 0; i < 3; ++i) { g.setColour (c.withAlpha (as[i] * glow)); g.strokePath (p, juce::PathStrokeType (ws[i], j, e)); }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (3.2f * k, j, e)); g.fillPath (p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY() + 4, false)); g.fillPath (p);
}

void drawTile (juce::Graphics& g, juce::Rectangle<float> r, bool lit, float alpha, juce::Colour colour)
{
    if (alpha <= 0.004f) return;
    // se monta entera una vez (2x) y se guarda: dibujada a trozos se verian las juntas al escalar la ventana
    const float mg = 6.0f; const auto o = r.expanded (mg); const int W = juce::roundToInt (o.getWidth() * 2), H = juce::roundToInt (o.getHeight() * 2);
    static std::map<juce::uint64, juce::Image> cache; if (cache.size() > 160) cache.clear();
    auto& im = cache[((juce::uint64) colour.getARGB() << 32) ^ ((juce::uint64) W << 17) ^ ((juce::uint64) H << 2) ^ (lit ? 1u : 0u)];
    if (! im.isValid())
    {
        const auto& m = tileImage (lit, colour); const int w = m.getWidth(), h = m.getHeight(), c = 88, q = c / 2;
        const int xs[] = { 0, q, W - q, W }, ys[] = { 0, q, H - q, H }, sx[] = { 0, c, w - c, w }, sy[] = { 0, c, h - c, h };
        im = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType()); juce::Graphics t (im); t.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        if (W == w / 2 && H == h / 2) t.drawImage (m, 0, 0, W, H, 0, 0, w, h);
        else for (int y = 0; y < 3; ++y) for (int x = 0; x < 3; ++x)
            if (xs[x + 1] > xs[x] && ys[y + 1] > ys[y]) t.drawImage (m, xs[x], ys[y], xs[x + 1] - xs[x], ys[y + 1] - ys[y], sx[x], sy[y], sx[x + 1] - sx[x], sy[y + 1] - sy[y]);
    }
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality); g.setOpacity (juce::jmin (1.0f, alpha)); g.drawImage (im, o); g.setOpacity (1.0f);
}

// Un icono por efecto, del mismo trazo que los de la maqueta. Caja de 24 x 24.
// Para anadir un efecto: su tarjeta en fx::cards() y, si quieres, su dibujo aqui (si no, sale la chispa).
void drawFxIcon (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, juce::Colour core, juce::Colour halo, float glow)
{
    juce::Path s, f;                                                          // s = trazo, f = relleno
    auto star4 = [&f] (float cx, float cy, float a, float b) { f.startNewSubPath (cx, cy - a); f.quadraticTo (cx + b, cy - b, cx + a, cy); f.quadraticTo (cx + b, cy + b, cx, cy + a); f.quadraticTo (cx - b, cy + b, cx - a, cy); f.quadraticTo (cx - b, cy - b, cx, cy - a); f.closeSubPath(); };
    auto wave = [&s] (float y, float a, float x0 = 2, float x1 = 22, int humps = 2) { s.startNewSubPath (x0, y); const float w = (x1 - x0) / (float) (humps * 2); for (int i = 0; i < humps * 2; ++i) { const float d = i % 2 ? a : -a, x = x0 + w * (float) i; s.cubicTo (x + w * 0.36f, y + d, x + w * 0.64f, y + d, x + w, y); } };
    auto circ = [&s] (float cx, float cy, float rad) { s.addEllipse (cx - rad, cy - rad, rad * 2, rad * 2); };
    auto ln = [&s] (float x0, float y0, float x1, float y1) { s.startNewSubPath (x0, y0); s.lineTo (x1, y1); };
    auto dot = [&f] (float cx, float cy, float rad) { f.addEllipse (cx - rad, cy - rad, rad * 2, rad * 2); };

    if (id == "reverb")       { wave (5, 3); wave (12, 3); wave (19, 3); }
    else if (id == "delay")   star4 (12, 12, 11, 1.8f);
    else if (id == "eq")      { const float h[] = { 7, 12, 18, 14, 20 }; for (int i = 0; i < 5; ++i) f.addRoundedRectangle (2.0f + (float) i * 4.3f, 22 - h[i], 2.8f, h[i], 1.4f); }
    else if (id == "filter")  { circ (12, 12, 10.5f); circ (12, 12, 6); dot (12, 12, 2.6f); }
    else if (id == "distort") { circ (12, 12, 6.2f); juce::Path ring; ring.addCentredArc (12, 12, 12, 3.6f, 0, -1.25f, 4.39f, true); ring.applyTransform (juce::AffineTransform::rotation (-0.62f, 12, 12)); s.addPath (ring); }
    else if (id == "glitch")  { star4 (12, 12, 11, 2.4f); f.addRectangle (17.5f, 3, 4, 1.8f); f.addRectangle (1.5f, 18.6f, 5, 1.8f); }
    else if (id == "throw")   { for (int i = 0; i < 3; ++i) s.addCentredArc (4, 20, 6.0f + 5.5f * (float) i, 6.0f + 5.5f * (float) i, 0, 0.15f, 1.42f, true); dot (4, 20, 2.3f); }             // la palabra sale despedida
    else if (id == "reverse") { s.addTriangle (11, 4.5f, 11, 19.5f, 2, 12); s.addTriangle (21.5f, 4.5f, 21.5f, 19.5f, 12.5f, 12); }
    else if (id == "tape")    { s.addRoundedRectangle (1.5f, 4.5f, 21, 15, 3); circ (7.6f, 11, 2.6f); circ (16.4f, 11, 2.6f); ln (7.6f, 16.2f, 16.4f, 16.2f); }
    else if (id == "demon")   { s.startNewSubPath (4.5f, 2.5f); s.quadraticTo (3.5f, 7.5f, 7, 8.2f); s.quadraticTo (12, 6, 17, 8.2f); s.quadraticTo (20.5f, 7.5f, 19.5f, 2.5f);
                                s.startNewSubPath (6, 9); s.quadraticTo (3.5f, 16, 8, 20); s.quadraticTo (12, 23.5f, 16, 20); s.quadraticTo (20.5f, 16, 18, 9); ln (8, 12, 10.6f, 13.6f); ln (16, 12, 13.4f, 13.6f); s.startNewSubPath (8.6f, 17.4f); s.quadraticTo (12, 19.6f, 15.4f, 17.4f); }
    else if (id == "doubler") { circ (12, 7.4f, 4); s.startNewSubPath (4.5f, 21.5f); s.quadraticTo (5, 14, 12, 14); s.quadraticTo (19, 14, 19.5f, 21.5f); s.addCentredArc (5, 8.4f, 3, 3, 0, 3.3f, 6.1f, true); s.addCentredArc (19, 8.4f, 3, 3, 0, 0.2f, 3.0f, true); ln (1.2f, 18.6f, 2, 15.4f); ln (22.8f, 18.6f, 22, 15.4f); }
    else if (id == "phone")   { s.startNewSubPath (3, 5.4f); s.cubicTo (3, 15, 9, 21, 18.6f, 21); s.quadraticTo (21, 21, 21, 18.6f); s.lineTo (21, 16.4f); s.lineTo (16, 14.4f); s.lineTo (13.6f, 16.6f); s.quadraticTo (9.4f, 14.6f, 7.4f, 10.4f); s.lineTo (9.6f, 8); s.lineTo (7.6f, 3); s.lineTo (5.4f, 3); s.quadraticTo (3, 3, 3, 5.4f); s.closeSubPath(); s.addCentredArc (13, 11, 4.5f, 4.5f, 0, 0.1f, 1.47f, true); s.addCentredArc (13, 11, 9, 9, 0, 0.1f, 1.47f, true); }
    else if (id == "revverb") { wave (7, 3.2f, 8, 22.5f); wave (17, 3.2f, 8, 22.5f); s.startNewSubPath (5.6f, 7.4f); s.lineTo (1.4f, 12); s.lineTo (5.6f, 16.6f); ln (1.6f, 12, 14, 12); }
    else if (id == "chorus")  { wave (12, 9, 1.5f, 22.5f, 1); juce::Path a (s); s.clear(); s.addPath (a, juce::AffineTransform::translation (0, -3.2f)); s.addPath (a, juce::AffineTransform::translation (0, 3.2f)); }
    else if (id == "harmony") { dot (6, 18.6f, 3.1f); dot (17.4f, 16, 3.1f); ln (8.8f, 18.6f, 8.8f, 5); ln (20.2f, 16, 20.2f, 2.6f); ln (8.8f, 5, 20.2f, 2.6f); ln (8.8f, 9.4f, 20.2f, 7); }
    else if (id == "preset")  { s.startNewSubPath (2, 19.5f); s.lineTo (2, 5); s.lineTo (8.6f, 5); s.lineTo (10.8f, 7.8f); s.lineTo (22, 7.8f); s.lineTo (22, 19.5f); s.closeSubPath(); star4 (12, 13.7f, 4.4f, 0.9f); }
    // ---- los de la maqueta ancha ----
    else if (id == "seq")     { for (int y = 0; y < 3; ++y) for (int x = 0; x < 3; ++x) dot (4.4f + (float) x * 7.6f, 4.4f + (float) y * 7.6f, 2.7f); }
    else if (id == "stutter") { const float h[] = { 2, 6, 11, 21, 11, 15, 7, 2 }; for (int i = 0; i < 8; ++i) f.addRoundedRectangle (0.6f + (float) i * 2.95f, 12 - h[i] * 0.5f, 2.0f, h[i], 1.0f); }
    else if (id == "rhythm")  { const float h[] = { 9, 13, 20, 16, 12 }; for (int i = 0; i < 5; ++i) f.addRoundedRectangle (1.6f + (float) i * 4.5f, 22 - h[i], 2.6f, h[i], 0.8f); }
    else if (id == "pitch")   { f.addEllipse (2.2f, 15.6f, 6.8f, 5.6f); f.addEllipse (13.8f, 13.4f, 6.8f, 5.6f); juce::Path n; n.addQuadrilateral (7.2f, 4.6f, 20.6f, 1.6f, 20.6f, 6.6f, 7.2f, 9.6f); f.addPath (n); f.addRectangle (7.2f, 6, 1.9f, 12.4f); f.addRectangle (18.7f, 4, 1.9f, 12.2f); }
    else if (id == "funky")   { s.startNewSubPath (0, 18); s.cubicTo (3.4f, 18, 3.6f, 4.6f, 6.8f, 4.6f); s.cubicTo (10.4f, 4.6f, 9.4f, 15.4f, 12.2f, 15.4f); s.cubicTo (14.8f, 15.4f, 14.2f, 6.4f, 17, 6.4f); s.cubicTo (20, 6.4f, 20, 18, 24, 18); }
    else if (id == "riser")   { f.addRoundedRectangle (2, 15, 3.6f, 7, 0.9f); f.addRoundedRectangle (7.4f, 11, 3.6f, 11, 0.9f); f.addRoundedRectangle (12.8f, 7, 3.6f, 15, 0.9f); f.addRectangle (19.2f, 6, 2.2f, 16); f.addTriangle (16.9f, 7, 23.7f, 7, 20.3f, 1.4f); }
    else if (id == "freeze")  { for (int i = 0; i < 6; ++i) { juce::Path b; b.startNewSubPath (12, 12); b.lineTo (12, 1.2f); b.startNewSubPath (8.6f, 2.6f); b.lineTo (12, 5.6f); b.lineTo (15.4f, 2.6f); b.startNewSubPath (9.6f, 6.4f); b.lineTo (12, 8.6f); b.lineTo (14.4f, 6.4f); s.addPath (b, juce::AffineTransform::rotation ((float) i * 1.0471976f, 12, 12)); } }
    else if (id == "angel")   { s.addEllipse (7.6f, 2.2f, 8.8f, 3.4f); for (int k = 0; k < 2; ++k) { juce::Path w; w.startNewSubPath (10.6f, 18.4f); w.cubicTo (8, 12.6f, 4, 13.4f, 0.4f, 8.2f); w.cubicTo (0.6f, 11, 1.4f, 12.4f, 2.8f, 13.4f); w.cubicTo (3, 15, 3.8f, 16, 5.2f, 16.6f); w.cubicTo (5.8f, 18.2f, 7.4f, 19.4f, 10.6f, 18.4f); w.closeSubPath(); f.addPath (w, k ? juce::AffineTransform::scale (-1, 1, 12, 12) : juce::AffineTransform()); } }
    else if (id == "slice")   { circ (6.2f, 19, 3.1f); circ (17.8f, 19, 3.1f); ln (8, 16.4f, 17.4f, 2); ln (16, 16.4f, 6.6f, 2); dot (12, 10.3f, 1.5f); ln (4.4f, 3.2f, 9.2f, 10.6f); ln (19.6f, 3.2f, 14.8f, 10.6f); }
    else if (id == "abyss")   { for (int k = 0; k < 2; ++k) { juce::Path sp; for (int i = 0; i <= 60; ++i) { const float u = (float) i / 60, an = u * 7.6f + (float) k * 3.1416f, ra = 1.0f + 10.2f * u; const float x = 12 + std::cos (an) * ra, y = 12 + std::sin (an) * ra; if (i) sp.lineTo (x, y); else sp.startNewSubPath (x, y); } s.addPath (sp); } }
    else if (id == "twin")    { for (float x : { 6.4f, 17.6f }) { dot (x, 5.6f, 3.7f); f.addRoundedRectangle (x - 4.9f, 10.6f, 9.8f, 12, 3.0f); } }
    else if (id == "trail")   { s.startNewSubPath (12, 12); s.cubicTo (15, 7.4f, 17, 6.4f, 18.6f, 6.4f); s.cubicTo (25, 6.4f, 25, 17.6f, 18.6f, 17.6f); s.cubicTo (17, 17.6f, 15, 16.6f, 12, 12); s.cubicTo (9, 7.4f, 7, 6.4f, 5.4f, 6.4f); s.cubicTo (-1, 6.4f, -1, 17.6f, 5.4f, 17.6f); s.cubicTo (7, 17.6f, 9, 16.6f, 12, 12); }
    else if (id == "tremolo") { for (int i = 0; i < 9; ++i) { const float u = (float) i / 8, h = 3.0f + 16.0f * std::abs (std::sin (u * 6.2832f + 0.35f)); f.addRoundedRectangle (1.0f + (float) i * 2.58f, 12 - h * 0.5f, 1.5f, h, 0.75f); } }                 // el volumen que late
    else if (id == "revtrem") { for (int i = 0; i < 3; ++i) { const float q = 4.0f + 3.4f * (float) i; s.addCentredArc (12, 12, q, q, 0, 3.5f, 5.93f, true); s.addCentredArc (12, 12, q, q, 0, 0.36f, 2.78f, true); } star4 (12, 12, 5, 1.0f); }                             // espacio que respira
    else if (id == "stretch") { ln (3, 12, 21, 12); ln (3, 12, 7, 8); ln (3, 12, 7, 16); ln (21, 12, 17, 8); ln (21, 12, 17, 16); ln (0.8f, 4, 0.8f, 20); ln (23.2f, 4, 23.2f, 20); }
    else if (id == "rec")     { s.addRoundedRectangle (8.4f, 1.4f, 7.2f, 12.4f, 3.6f); s.addCentredArc (12, 10.4f, 7.2f, 7.2f, 0, 1.7f, 4.58f, true); ln (12, 17.6f, 12, 21.6f); ln (7.6f, 22, 16.4f, 22); }
    else if (id == "deepvox") { s.startNewSubPath (12, 1.4f); s.lineTo (22, 12); s.lineTo (12, 22.6f); s.lineTo (2, 12); s.closeSubPath(); ln (2, 12, 22, 12); ln (12, 1.4f, 12, 22.6f); }
    else if (id == "chop")    { for (float y : { 1.8f, 13.0f }) for (float x : { 1.2f, 13.0f }) f.addRoundedRectangle (x, y, 9.8f, 9.2f, 1.9f); }
    else if (id == "highvox") { s.startNewSubPath (1, 13); s.lineTo (4, 13); s.lineTo (6.4f, 6); s.lineTo (9, 19); s.lineTo (12, 1.6f); s.lineTo (15, 22); s.lineTo (17.4f, 8); s.lineTo (19.6f, 13); s.lineTo (23, 13); }
    else if (id == "hall")    { s.startNewSubPath (2.4f, 22); s.lineTo (2.4f, 13); s.lineTo (5, 9.4f); s.lineTo (7.6f, 13); s.lineTo (7.6f, 22); s.startNewSubPath (16.4f, 22); s.lineTo (16.4f, 13); s.lineTo (19, 9.4f); s.lineTo (21.6f, 13); s.lineTo (21.6f, 22);
                                s.startNewSubPath (7.6f, 12); s.quadraticTo (8, 6, 12, 1.4f); s.quadraticTo (16, 6, 16.4f, 12); s.startNewSubPath (9.8f, 22); s.lineTo (9.8f, 16); s.quadraticTo (10, 12.4f, 12, 10.8f); s.quadraticTo (14, 12.4f, 14.2f, 16); s.lineTo (14.2f, 22); ln (1, 22, 23, 22); }
    else if (id == "gate")    { for (float x : { 2.2f, 9.7f, 17.2f }) f.addRoundedRectangle (x, 1.6f, 4.8f, 20.8f, 0.7f); }
    else if (id == "pan")     { circ (12, 12, 10.2f); ln (12, 1.8f, 12, 22.2f); ln (1.8f, 12, 22.2f, 12); juce::Path w; w.addPieSegment (1.8f, 1.8f, 20.4f, 20.4f, 1.5708f, 3.1416f, 0); f.addPath (w); }
    else if (id == "warp")    { circ (12, 12, 10.5f); s.addCentredArc (12, 12, 7.2f, 7.2f, 0, 0.5f, 5.6f, true); s.addCentredArc (12, 12, 4.0f, 4.0f, 0, 3.6f, 8.8f, true); dot (12, 12, 1.5f); }
    else if (id == "aura")    { juce::Path m; m.startNewSubPath (17, 2.2f); m.cubicTo (6, 1, 1, 9, 4.4f, 15.6f); m.cubicTo (7.6f, 22, 15, 23.2f, 19.6f, 19.4f); m.cubicTo (13, 20, 9.4f, 16.4f, 9.2f, 11.6f); m.cubicTo (9, 7, 12, 3.6f, 17, 2.2f); m.closeSubPath(); s.addPath (m); star4 (17.6f, 10.4f, 4.4f, 0.8f); }
    else if (id == "shift")   { ln (3, 21, 20.4f, 3.6f); ln (20.4f, 3.6f, 12.6f, 3.6f); ln (20.4f, 3.6f, 20.4f, 11.4f); s.addCentredArc (12, 12, 9.6f, 9.6f, 0, 2.5f, 5.1f, true); }
    else if (id == "bend")    { s.startNewSubPath (1.4f, 21); s.cubicTo (10, 21, 9, 3.4f, 16.6f, 3.4f); s.startNewSubPath (13, 1.0f + 0.6f); s.lineTo (17.6f, 3.4f); s.lineTo (13.4f, 7.4f); ln (20, 3.4f, 22.6f, 3.4f); }
    else if (id == "lift")    { const float h[] = { 6, 10, 14, 19 }; for (int i = 0; i < 4; ++i) { const float x = 3.4f + (float) i * 5.7f; f.addRoundedRectangle (x - 1.1f, 22 - h[i] + 2, 2.2f, h[i] - 2, 1.0f); dot (x, 22 - h[i], 1.9f); } }
    else if (id == "halo")    { juce::Path h; h.addEllipse (1.2f, 6.4f, 21.6f, 11.2f); h.addEllipse (4.2f, 7.4f, 16.4f, 7.2f); h.setUsingNonZeroWinding (false); h.applyTransform (juce::AffineTransform::rotation (-0.28f, 12, 12)); f.addPath (h); f.setUsingNonZeroWinding (false); }
    else if (id == "space")   { circ (12, 12, 6.0f); juce::Path ring; ring.addCentredArc (12, 12, 12, 3.4f, 0, -1.25f, 4.39f, true); ring.applyTransform (juce::AffineTransform::rotation (-0.42f, 12, 12)); s.addPath (ring); dot (4.4f, 4.4f, 0.9f); dot (20.4f, 20.4f, 0.9f); }
    else                      { star4 (10, 13, 9, 1.8f); star4 (19, 5, 4, 0.9f); }

    const float k = juce::jmin (r.getWidth(), r.getHeight()) / 24.0f;
    const auto T = juce::AffineTransform::translation (-12, -12).scaled (k).translated (r.getCentreX(), r.getCentreY());
    s.applyTransform (T); f.applyTransform (T);
    const auto join = juce::PathStrokeType::curved; const auto cap = juce::PathStrokeType::rounded; const float w = 1.9f * k;
    const float ws[] = { 9.0f, 7.4f, 6.0f, 4.8f, 3.8f, 2.9f, 2.1f };                              // muchas capas finas: luz, no contornos
    for (int i = 0; i < 7; ++i) { g.setColour (halo.withMultipliedAlpha (0.028f * glow)); g.strokePath (s, juce::PathStrokeType (w * ws[i], join, cap)); g.strokePath (f, juce::PathStrokeType (w * (ws[i] - 1), join, cap)); }
    g.setColour (core); g.strokePath (s, juce::PathStrokeType (w, join, cap)); g.fillPath (f);
}

juce::Font font (float h, bool bold, float kern)
{
    static const juce::Typeface::Ptr f[] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize) };
    return juce::Font (juce::FontOptions (f[bold ? 1 : 0]).withHeight (h)).withExtraKerningFactor (kern);
}

void drawLamp (juce::Graphics& g, Lamp l, float alpha)
{
    if (alpha <= 0.004f) return;
    g.setOpacity (juce::jmin (1.0f, alpha));
    g.drawImage (lamp (l), lampArea (l), juce::RectanglePlacement::stretchToFit);
    g.setOpacity (1.0f);
}

// las puntas de las letras cuelgan por delante del cristal
void drawLogoTips (juce::Graphics& g) { static const auto t = load (BinaryData::letras_punta_png, BinaryData::letras_punta_pngSize); g.setOpacity (1.0f); g.drawImage (t, { 150, 114, 340, 44 }); }
// el letrero sin luz: la misma forma de las letras, a oscuras
void dimLogo (juce::Graphics& g, float v)
{
    if (v <= 0.004f) return;
    static const auto mask = []      // la luz de las letras, mas llena: asi se apaga tambien el centro
    {
        auto o = lamp (Lamp::logo).createCopy(); juce::Image::BitmapData d (o, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < o.getHeight(); ++y) for (int x = 0; x < o.getWidth(); ++x) { auto* q = (juce::PixelARGB*) d.getPixelPointer (x, y); const int a = juce::jmin (255, q->getAlpha() * 5 / 2); q->setARGB ((juce::uint8) a, (juce::uint8) (a * 7 / 255), (juce::uint8) (a * 11 / 255), (juce::uint8) (a * 5 / 255)); }
        return o;
    }();
    g.setOpacity (juce::jmin (0.8f, v * 0.8f)); g.drawImage (mask, lampArea (Lamp::logo));
}
void drawScratches (juce::Graphics& g, juce::Rectangle<float> area, float alpha)
{
    static const auto im = []
    {
        const auto m = load (BinaryData::rayones_png, BinaryData::rayones_pngSize).convertedToFormat (juce::Image::RGB); juce::Image o (juce::Image::ARGB, m.getWidth(), m.getHeight(), true, juce::SoftwareImageType());
        juce::Image::BitmapData s (m, juce::Image::BitmapData::readOnly), d (o, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < m.getHeight(); ++y) for (int x = 0; x < m.getWidth(); ++x) { const auto v = ((const juce::PixelRGB*) s.getPixelPointer (x, y))->getGreen(); ((juce::PixelARGB*) d.getPixelPointer (x, y))->setARGB (v, v, v, v); }
        return o;
    }();
    const auto q = (area * 2.0f).toNearestInt(); g.setOpacity (alpha); g.drawImage (im, juce::roundToInt (area.getX()), juce::roundToInt (area.getY()), juce::roundToInt (area.getWidth()), juce::roundToInt (area.getHeight()), q.getX(), q.getY(), q.getWidth(), q.getHeight()); g.setOpacity (1.0f);
}

void neonText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, juce::Justification j, float glow)
{
    if (glow > 0.01f)
    {
        g.setColour (c.withMultipliedSaturation (1.5f).withMultipliedAlpha (0.10f * glow));
        for (auto o : { juce::Point<float> (-2, 0), { 2, 0 }, { 0, -2 }, { 0, 2 }, { -1.4f, -1.4f }, { 1.4f, 1.4f }, { 1.4f, -1.4f }, { -1.4f, 1.4f } })
            g.drawText (t, r + o, j, false);
    }
    g.setColour (c);
    g.drawText (t, r, j, false);
}

void neonPath (juce::Graphics& g, const juce::Path& p, juce::Colour core, juce::Colour halo, float w, float glow)
{
    const float ws[] = { 7.0f, 4.6f, 3.0f, 1.9f }, as[] = { 0.05f, 0.09f, 0.17f, 0.34f };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (halo.withMultipliedAlpha (as[i] * glow));
        g.strokePath (p, juce::PathStrokeType (w * ws[i], juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (core);
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void neonRect (juce::Graphics& g, juce::Rectangle<float> r, float rad, juce::Colour core, juce::Colour halo, float w, float glow)
{
    juce::Path p; p.addRoundedRectangle (r, rad);
    neonPath (g, p, core, halo, w, glow);
}

void glass (juce::Graphics& g, juce::Rectangle<float> r, float rad, juce::Colour edge, float a)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f * a));
    g.drawRoundedRectangle (r.expanded (1.5f), rad + 1.5f, 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0d0b13).withAlpha (a), 0, r.getY(), juce::Colour (0xff040306).withAlpha (a), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    juce::ColourGradient e (edge.withMultipliedAlpha (0.85f), r.getX(), r.getY(), edge.withMultipliedAlpha (0.35f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (e);
    g.drawRoundedRectangle (r.reduced (0.6f), rad, 1.3f);
    g.setColour (juce::Colours::white.withAlpha (0.05f * a));                 // reflejo fino arriba
    g.drawLine (r.getX() + rad, r.getY() + 2.4f, r.getRight() - rad, r.getY() + 2.4f, 1.0f);
}

void scanlines (juce::Graphics& g, juce::Rectangle<float> r, float a)
{
    static const juce::Image t = []
    {
        // trama del tubo: cada 3 px una linea oscura, con vetas horizontales irregulares como en la maqueta
        juce::Image im (juce::Image::ARGB, 512, 240, true); juce::Random rnd (33);
        juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
        {
            const float row = y % 3 == 0 ? 0.9f : (y % 3 == 1 ? 0.30f : 0.0f); float v = 0, tgt = 0;
            const float amp = rnd.nextFloat() < 0.25f ? 0.5f : 0.15f;
            for (int x = 0; x < 512; ++x)
            {
                if (x % 24 == 0) tgt = rnd.nextFloat() * amp;
                v += (tgt - v) * 0.08f;
                const float edge = juce::jmin (1.0f, (float) juce::jmin (x, 511 - x) / 30.0f);
                bd.setPixelColour (x, y, juce::Colours::black.withAlpha (juce::jlimit (0.0f, 1.0f, row * 0.75f + v * edge)));
            }
        }
        return im;
    }();
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.getSmallestIntegerContainer());
    g.setTiledImageFill (t, (int) r.getX(), (int) r.getY(), a);
    g.fillRect (r);
}

void drawIcon (juce::Graphics& g, const juce::String& icon, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    juce::Path p;
    const float s = juce::jmin (r.getWidth(), r.getHeight()) / 20.0f;
    const auto T = juce::AffineTransform::translation (-10, -10).scaled (s).translated (r.getCentreX(), r.getCentreY());
    const juce::PathStrokeType st (2.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    auto stroke = [&] { g.strokePath (p, st, T); p.clear(); };
    auto fill = [&] { g.fillPath (p, T); p.clear(); };
    if (icon == "pencil")        { p.startNewSubPath (3, 17); p.lineTo (4, 12.5f); p.lineTo (13.5f, 3); p.lineTo (17, 6.5f); p.lineTo (7.5f, 16); p.closeSubPath(); stroke(); }
    else if (icon == "eraser")   { p.startNewSubPath (2.5f, 12); p.lineTo (11, 3.5f); p.lineTo (17.5f, 9); p.lineTo (9.5f, 17); p.lineTo (6.5f, 17); p.closeSubPath(); p.startNewSubPath (7, 7.6f); p.lineTo (13.4f, 13.2f); stroke(); }
    else if (icon == "scissors") { p.addEllipse (2.5f, 12, 5, 5); p.addEllipse (12.5f, 12, 5, 5); p.startNewSubPath (6.5f, 12.5f); p.lineTo (14, 2.5f); p.startNewSubPath (13.5f, 12.5f); p.lineTo (6, 2.5f); stroke(); }
    else if (icon == "hand")     { p.startNewSubPath (10, 2); p.lineTo (10, 18); p.startNewSubPath (2, 10); p.lineTo (18, 10);
                                   for (auto q : { juce::Point<float> (10, 2), { 10, 18 } }) { const float k = q.y < 10 ? 2.8f : -2.8f; p.startNewSubPath (q.x - 2.8f, q.y + k); p.lineTo (q); p.lineTo (q.x + 2.8f, q.y + k); }
                                   for (auto q : { juce::Point<float> (2, 10), { 18, 10 } }) { const float k = q.x < 10 ? 2.8f : -2.8f; p.startNewSubPath (q.x + k, q.y - 2.8f); p.lineTo (q); p.lineTo (q.x + k, q.y + 2.8f); } stroke(); }
    else if (icon == "undo" || icon == "redo")
    {
        p.startNewSubPath (6.5f, 3); p.lineTo (2.5f, 7); p.lineTo (6.5f, 11); p.startNewSubPath (2.5f, 7); p.lineTo (12, 7);
        p.addCentredArc (12, 11.5f, 4.5f, 4.5f, 0, 0, juce::MathConstants<float>::pi, false); p.startNewSubPath (12, 16); p.lineTo (7, 16);
        if (icon == "redo") p.applyTransform (juce::AffineTransform::scale (-1, 1, 10, 10));
        stroke();
    }
    else if (icon == "play")  { p.addTriangle (5, 3, 5, 17, 17, 10); fill(); }
    else if (icon == "stop")  { p.addRoundedRectangle (4, 4, 12, 12, 1.5f); fill(); }
    else if (icon == "loop")  { p.addCentredArc (10, 10, 7, 7, 0, -1.2f, 1.4f, true); p.addCentredArc (10, 10, 7, 7, 0, 1.95f, 4.55f, true); stroke();
                                p.addTriangle (14.2f, 8.6f, 19.6f, 8.0f, 17.2f, 12.6f); p.addTriangle (5.8f, 11.4f, 0.4f, 12.0f, 2.8f, 7.4f); fill(); }
    else if (icon == "clear") { p.startNewSubPath (4, 5.5f); p.lineTo (16, 5.5f); p.startNewSubPath (8, 5); p.lineTo (8, 3); p.lineTo (12, 3); p.lineTo (12, 5); p.startNewSubPath (5.5f, 6); p.lineTo (6.5f, 17); p.lineTo (13.5f, 17); p.lineTo (14.5f, 6); stroke(); }
    else if (icon == "down")  { p.startNewSubPath (10, 2.5f); p.lineTo (10, 12.5f); p.startNewSubPath (5.5f, 8.5f); p.lineTo (10, 13); p.lineTo (14.5f, 8.5f); p.startNewSubPath (3, 17); p.lineTo (17, 17); stroke(); }
    else if (icon == "left")  { p.addTriangle (14, 3.5f, 14, 16.5f, 5, 10); fill(); }
    else if (icon == "right") { p.addTriangle (6, 3.5f, 6, 16.5f, 15, 10); fill(); }
    else if (icon == "dot")   { p.addEllipse (5, 5, 10, 10); fill(); }
    else if (icon == "star" || icon == "starOn") { p.addStar ({ 10, 10 }, 5, 3.9f, 8.6f, 0); if (icon == "starOn") fill(); else stroke(); }
    else if (icon == "minus" || icon == "plus") { p.startNewSubPath (4.5f, 10); p.lineTo (15.5f, 10); if (icon == "plus") { p.startNewSubPath (10, 4.5f); p.lineTo (10, 15.5f); } stroke(); }
}
}
