#include "HeatWave.h"

namespace
{
    struct RGB { float r, g, b; };
    struct Stop { float p; RGB c; };
    constexpr int N = 1024;

    std::vector<RGB> ramp (std::initializer_list<Stop> s)
    {
        std::vector<Stop> v (s); std::vector<RGB> o ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            const float p = (float) i / (N - 1); size_t k = 0;
            while (k + 2 < v.size() && p > v[k + 1].p) ++k;
            float t = juce::jlimit (0.0f, 1.0f, (p - v[k].p) / (v[k + 1].p - v[k].p)); t = t * t * (3 - 2 * t);
            o[(size_t) i] = { v[k].c.r + t * (v[k + 1].c.r - v[k].c.r), v[k].c.g + t * (v[k + 1].c.g - v[k].c.g), v[k].c.b + t * (v[k + 1].c.b - v[k].c.b) };
        }
        return o;
    }
    // graves y vocales: filo azul -> violeta -> rosa -> rojo -> naranja -> nucleo verde oscuro cuando grita
    const std::vector<RGB>& warm()
    {
        static const auto r = ramp ({ { 0, { 0, 0, 0 } }, { .07f, { .03f, .02f, .28f } }, { .17f, { .16f, .14f, 1.0f } }, { .28f, { .46f, .14f, 1.0f } }, { .39f, { .96f, .13f, .96f } },
                                      { .52f, { 1.0f, .06f, .58f } }, { .66f, { 1.0f, .12f, .24f } }, { .79f, { .96f, .33f, .10f } }, { .90f, { .50f, .30f, .09f } }, { 1.0f, { .06f, .26f, .17f } } });
        return r;
    }
    // agudos, eses y golpes de aire: filo verde-azul -> acido -> amarillo -> naranja
    const std::vector<RGB>& acid()
    {
        static const auto r = ramp ({ { 0, { 0, 0, 0 } }, { .08f, { .0f, .08f, .22f } }, { .18f, { .05f, .40f, .95f } }, { .30f, { .05f, .85f, .72f } }, { .44f, { .25f, 1.0f, .32f } },
                                      { .60f, { .80f, .98f, .16f } }, { .76f, { 1.0f, .66f, .10f } }, { .90f, { 1.0f, .38f, .14f } }, { 1.0f, { 1.0f, .24f, .30f } } });
        return r;
    }
    // todavia mas aire (eses, susurros, coros abiertos): hielo, del azul al cian
    const std::vector<RGB>& ice()
    {
        static const auto r = ramp ({ { 0, { 0, 0, 0 } }, { .08f, { .04f, .02f, .30f } }, { .18f, { .12f, .10f, 1.0f } }, { .32f, { .05f, .42f, 1.0f } }, { .48f, { .0f, .78f, .98f } },
                                      { .64f, { .05f, .95f, .80f } }, { .82f, { .45f, 1.0f, .55f } }, { 1.0f, { .95f, .95f, .30f } } });
        return r;
    }
    const std::vector<RGB>& violetR()
    {
        static const auto r = ramp ({ { 0, { 0, 0, 0 } }, { .08f, { .05f, .02f, .32f } }, { .20f, { .22f, .10f, 1.0f } }, { .36f, { .62f, .12f, 1.0f } }, { .54f, { 1.0f, .18f, .92f } },
                                      { .72f, { 1.0f, .16f, .48f } }, { .88f, { 1.0f, .30f, .16f } }, { 1.0f, { 1.0f, .62f, .18f } } });
        return r;
    }
    inline float pick (const std::vector<RGB>& l, float v, int ch)
    {
        const int i = juce::jlimit (0, N - 1, (int) (v * (N - 1)));
        return (&l[(size_t) i].r)[ch];
    }
    inline float mix4 (float v, int ch, float b)
    {
        const std::vector<RGB>* const L[] = { &warm(), &violetR(), &acid(), &ice() };
        const float q = juce::jlimit (0.0f, 2.999f, b * 3.0f); const int i = (int) q; const float t = q - (float) i;
        return pick (*L[i], v, ch) * (1 - t) + pick (*L[i + 1], v, ch) * t;
    }
    inline juce::uint8 u8 (float v) { return (juce::uint8) (v <= 0 ? 0 : v >= 1 ? 255 : (int) (v * 255.0f + 0.5f)); }
}

juce::Colour HeatWave::colour (float d, float b)
{
    b = juce::jlimit (0.0f, 1.0f, b);
    float c[3]; for (int k = 0; k < 3; ++k) c[k] = mix4 (d, k, b);
    return juce::Colour::fromFloatRGBA (c[0], c[1], c[2], 1.0f);
}

void HeatWave::setSize (int w, int h)
{
    w = juce::jmax (8, w); h = juce::jmax (8, h);
    if (w == W && h == H) return;
    W = w; H = h;
    cols.assign ((size_t) W, {}); hs.assign ((size_t) W, 0); br.assign ((size_t) W, 0); tmp.assign ((size_t) W, 0);
    rgb.assign ((size_t) (W * H * 3), 0);
    img = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
}

void HeatWave::burst (float col, float height, float bright, int n)
{
    for (int i = 0; i < n && sparks.size() < 260; ++i)
    {
        Spark s; const float side = rnd.nextBool() ? 1.0f : -1.0f;
        s.x = col + (rnd.nextFloat() - 0.5f) * 5.0f;
        s.y = H * 0.5f + side * height * H * 0.5f * (0.5f + 0.6f * rnd.nextFloat());
        s.vx = (rnd.nextFloat() - 0.35f) * 42.0f; s.vy = side * (8.0f + 46.0f * rnd.nextFloat() * (0.4f + height));
        s.max = s.life = 0.35f + 0.9f * rnd.nextFloat(); s.bright = juce::jlimit (0.0f, 1.0f, bright + (rnd.nextFloat() - 0.5f) * 0.5f);
        s.size = 0.6f + 0.9f * rnd.nextFloat();
        sparks.push_back (s);
    }
}

const juce::Image& HeatWave::render (double t, float dt, float head, float live, float flash)
{
    const float mid = (H - 1) * 0.5f, tt = (float) std::fmod (t, 628.318);
    // 1) columnas: ataque nitido, caida suave (como se ve una silaba), mas un latido organico minimo
    {
        float e = 0;
        for (int x = 0; x < W; ++x)
        {
            const float h = cols[(size_t) x].h;
            e = h > e ? e + (h - e) * 0.72f : e + (h - e) * 0.20f;
            tmp[(size_t) x] = e;
        }
        if (soft > 0)
            for (int pass = 0; pass < 2; ++pass)
            {   // media movil: junta silabas vecinas sin perder los silencios
                std::vector<float> c (tmp); const float inv = 1.0f / (float) (2 * soft + 1); float s = 0; auto at = [&] (int i) { return i < 0 || i >= W ? 0.0f : c[(size_t) i]; };
                for (int k = -soft; k <= soft; ++k) s += at (k);
                for (int x = 0; x < W; ++x) { tmp[(size_t) x] = s * inv; s += at (x + soft + 1) - at (x - soft); }
            }
        for (int x = 0; x < W; ++x)
        {
            float a = 0, w = 0, b = 0, wb = 0;
            for (int k = -3; k <= 3; ++k)
            {
                const int i = juce::jlimit (0, W - 1, x + k); const float g = 4.0f - std::abs ((float) k);
                a += tmp[(size_t) i] * g; w += g;
            }
            const int R = 3 + soft * 3;                          // el color cambia mas despacio que la forma
            for (int k = -R; k <= R; ++k)
            {
                const int i = juce::jlimit (0, W - 1, x + k); const float hb = (0.004f + cols[(size_t) i].h * cols[(size_t) i].h) * ((float) R + 1.0f - std::abs ((float) k));
                b += cols[(size_t) i].bright * hb; wb += hb;
            }
            float h = a / w * (1.0f + 0.07f * (float) soft);     // fundir baja los picos: se devuelve esa altura
            const float fx = (float) x;
            h *= 1.0f + 0.035f * std::sin (fx * 0.055f - tt * 1.7f) + 0.02f * std::sin (fx * 0.13f + tt * 2.3f);
            if (head >= 0) { const float d = (fx - head) / 16.0f; h *= 1.0f + (0.18f * live + 0.20f * flash) * std::exp (-d * d); }
            hs[(size_t) x] = juce::jmin (0.985f, h);
            br[(size_t) x] += (b / juce::jmax (1.0e-4f, wb) - br[(size_t) x]) * 0.5f;
        }
    }
    // 2) campo de luz. Los tres canales miran columnas distintas: aberracion cromatica real
    std::fill (rgb.begin(), rgb.end(), 0.0f);
    for (int x = 0; x < W; ++x)
    {
        float ab = 1.0f + 0.6f * std::abs ((float) x / W - 0.5f);
        if (head >= 0) { const float d = ((float) x - head) / 22.0f; ab += 3.2f * flash * std::exp (-d * d); }
        const float yc = mid + (head >= 0 ? live * 1.6f : 0.35f) * std::sin ((float) x * 0.045f + tt * 1.9f);
        for (int ch = 0; ch < 3; ++ch)
        {
            const int xs = juce::jlimit (0, W - 1, x + juce::roundToInt (ch == 0 ? -ab : ch == 2 ? ab : 0.0f));
            const float h = hs[(size_t) xs];
            if (h < 0.004f) continue;
            const float hp = h * mid * (ch == 2 ? 1.07f : ch == 0 ? 0.985f : 1.0f);
            const float soft = 2.5f + hp * 0.16f, amp = 0.40f + 0.62f * h, b = br[(size_t) xs];
            const float gate = juce::jmin (1.0f, h * 14.0f);
            const int y0 = juce::jmax (0, (int) (yc - hp - soft)), y1 = juce::jmin (H - 1, (int) (yc + hp + soft) + 1);
            for (int y = y0; y <= y1; ++y)
            {
                const float a = std::abs ((float) y - yc);
                float s = (hp + soft - a) / (hp * 0.92f + soft);          // 0 en el filo .. 1 en el nucleo
                if (s <= 0) continue;
                if (s > 1) s = 1;
                const float e = (hp + soft - a) / (soft * 2.0f);          // el filo se deshace en luz
                float v = std::pow (s, 0.62f) * amp; if (e < 1) v *= e * e * (3 - 2 * e) * 0.5f + 0.5f * e;
                v = juce::jmin (v, 1.0f);
                rgb[(size_t) ((y * W + x) * 3 + ch)] = mix4 (v, ch, b) * gate;
            }
        }
    }
    // 3) cabezal: un haz de luz que atraviesa la voz
    if (head >= 0 && head < W)
        for (int x = juce::jmax (0, (int) head - 14); x <= juce::jmin (W - 1, (int) head + 14); ++x)
        {
            const float d = std::abs ((float) x - head), g = (0.10f + 0.30f * live + 0.5f * flash) * std::exp (-d * d / 22.0f);
            for (int y = 0; y < H; ++y)
            {
                const float fy = 1.0f - std::abs ((float) y - mid) / (mid + 1); auto* p = &rgb[(size_t) ((y * W + x) * 3)];
                p[0] += g * fy * 0.85f; p[1] += g * fy * 0.55f; p[2] += g * fy;
            }
        }
    // 4) chispas
    for (auto& s : sparks)
    {
        s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vx *= 1 - 1.4f * dt; s.vy *= 1 - 1.8f * dt;
        const float k = juce::jmax (0.0f, s.life / s.max); const auto c = colour (0.35f + 0.3f * k, s.bright);
        const float cr = c.getFloatRed(), cg = c.getFloatGreen(), cb = c.getFloatBlue();
        for (int y = (int) s.y - 2; y <= (int) s.y + 3; ++y)
            for (int x = (int) s.x - 2; x <= (int) s.x + 3; ++x)
                if (x >= 0 && y >= 0 && x < W && y < H)
                {
                    const float dx = (float) x - s.x, dy = (float) y - s.y, g = k * 1.3f * std::exp (-(dx * dx + dy * dy) / (s.size * s.size));
                    auto* p = &rgb[(size_t) ((y * W + x) * 3)]; p[0] += cr * g; p[1] += cg * g; p[2] += cb * g;
                }
    }
    sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [] (const Spark& s) { return s.life <= 0; }), sparks.end());

    // 5) difusion: la luz se derrama (desenfoque a 1/4 de resolucion)
    const int w4 = (W + 3) / 4, h4 = (H + 3) / 4;
    small.assign ((size_t) (w4 * h4 * 3), 0.0f); small2.assign (small.size(), 0.0f);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int c = 0; c < 3; ++c) small[(size_t) (((y / 4) * w4 + x / 4) * 3 + c)] += rgb[(size_t) ((y * W + x) * 3 + c)] * 0.0625f;
    for (int pass = 0; pass < 2; ++pass)
    {
        const int R = 3; const float inv = 1.0f / (2 * R + 1);
        for (int y = 0; y < h4; ++y) for (int c = 0; c < 3; ++c)
        {
            float s = 0; auto at = [&] (int x) { return small[(size_t) ((y * w4 + juce::jlimit (0, w4 - 1, x)) * 3 + c)]; };
            for (int k = -R; k <= R; ++k) s += at (k);
            for (int x = 0; x < w4; ++x) { small2[(size_t) ((y * w4 + x) * 3 + c)] = s * inv; s += at (x + R + 1) - at (x - R); }
        }
        for (int x = 0; x < w4; ++x) for (int c = 0; c < 3; ++c)
        {
            float s = 0; auto at = [&] (int y) { return small2[(size_t) ((juce::jlimit (0, h4 - 1, y) * w4 + x) * 3 + c)]; };
            for (int k = -R; k <= R; ++k) s += at (k);
            for (int y = 0; y < h4; ++y) { small[(size_t) ((y * w4 + x) * 3 + c)] = s * inv; s += at (y + R + 1) - at (y - R); }
        }
    }
    // 6) a la imagen: alfa = luz, asi se suma al vidrio de la pantalla sin taparlo
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y)
    {
        auto* d = (juce::PixelARGB*) bd.getLinePointer (y);
        const float fy = juce::jmax (0.0f, ((float) y - 1.5f) / 4.0f); const int yA = juce::jmin (h4 - 1, (int) fy), yB = juce::jmin (h4 - 1, yA + 1); const float ty = juce::jmin (1.0f, fy - (float) yA);
        const float ey = juce::jmin (1.0f, (float) juce::jmin (y, H - 1 - y) / 7.0f);
        for (int x = 0; x < W; ++x)
        {
            const float fx = juce::jmax (0.0f, ((float) x - 1.5f) / 4.0f); const int xA = juce::jmin (w4 - 1, (int) fx), xB = juce::jmin (w4 - 1, xA + 1); const float tx = juce::jmin (1.0f, fx - (float) xA);
            const float edge = ey * juce::jmin (1.0f, (float) juce::jmin (x, W - 1 - x) / 7.0f);
            float c[3];
            for (int k = 0; k < 3; ++k)
            {
                auto s = [&] (int yy, int xx) { return small[(size_t) ((yy * w4 + xx) * 3 + k)]; };
                const float glow = (s (yA, xA) * (1 - tx) + s (yA, xB) * tx) * (1 - ty) + (s (yB, xA) * (1 - tx) + s (yB, xB) * tx) * ty;
                const float v = rgb[(size_t) ((y * W + x) * 3 + k)];
                c[k] = juce::jmin (1.0f, (v + glow * 0.42f * (1.0f - 0.65f * juce::jmin (1.0f, v)))) * edge;
            }
            const float a = juce::jmax (c[0], c[1], c[2]);
            d[x].setARGB (u8 (juce::jmin (1.0f, a * 1.25f)), u8 (c[0]), u8 (c[1]), u8 (c[2]));      // premultiplicado: rgb <= alfa
        }
    }
    return img;
}

//==============================================================================
void HeatRibbon::setSize (int w, int h)
{
    if (w == W && h == H) return;
    W = w; H = h; cur.assign ((size_t) W, 0.0f);
    img = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
}

const juce::Image& HeatRibbon::render (double t, float thick)
{
    static const auto rainbow = ramp ({ { 0, { .25f, .10f, .95f } }, { .14f, { .95f, .12f, .80f } }, { .28f, { 1.0f, .15f, .28f } }, { .42f, { 1.0f, .48f, .08f } }, { .54f, { .95f, .88f, .15f } },
                                        { .66f, { .25f, .92f, .25f } }, { .80f, { .08f, .70f, .95f } }, { 1.0f, { .25f, .20f, 1.0f } } });
    const float tt = (float) std::fmod (t, 628.318); const int n = (int) shape.size();
    for (int x = 0; x < W; ++x)
    {
        float v = 0;
        if (n > 1) { const float p = (float) x / (W - 1) * (n - 1); const int i = juce::jmin (n - 2, (int) p); v = shape[(size_t) i] + (shape[(size_t) i + 1] - shape[(size_t) i]) * (p - (float) i); }
        cur[(size_t) x] += (v - cur[(size_t) x]) * 0.35f;
    }
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const float th = H * (0.13f + 0.16f * thick);
    for (int y = 0; y < H; ++y)
    {
        auto* d = (juce::PixelARGB*) bd.getLinePointer (y);
        for (int x = 0; x < W; ++x)
        {
            float c[3] = {};
            for (int k = 0; k < 3; ++k)
            {
                const int xs = juce::jlimit (0, W - 1, x + (k - 1) * 2);
                const float u = (float) xs / W, fall = 1.0f + 0.9f * u;                    // se abre hacia la derecha, como humo
                const float cy = H * 0.5f - cur[(size_t) xs] * H * 0.36f + H * 0.03f * std::sin (u * 7.0f + tt * 1.3f);
                const float q = ((float) y - cy) / (th * (y > cy ? fall : 0.85f));
                const float a = std::exp (-q * q * 1.25f);
                const float hue = 0.36f + q * 0.27f + 0.10f * std::sin (u * 5.0f - tt * 0.7f) + (u - 0.5f) * 0.16f;
                const auto& col = rainbow[(size_t) (juce::jlimit (0.0f, 1.0f, hue) * (N - 1))];
                c[k] = (&col.r)[k] * juce::jmin (1.0f, a * 1.25f);
            }
            const float e = juce::jmin (1.0f, (float) juce::jmin (juce::jmin (x, W - 1 - x) + 3, juce::jmin (y, H - 1 - y) + 3) / 7.0f);
            d[x].setARGB (u8 (juce::jmax (c[0], c[1], c[2]) * e), u8 (c[0] * e), u8 (c[1] * e), u8 (c[2] * e));
        }
    }
    return img;
}
