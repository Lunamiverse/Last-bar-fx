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
    // Los globos de la maqueta: cada tono trae su halo, su filo encendido, su cuerpo y su nucleo. Se recorre en circulo.
    struct Blob { float p; RGB halo, rim, mid, core; };
    constexpr int HN = 192, DN = 256;                       // tonos x profundidad
    // profundidad 0 = lejos, kEdge = el filo, 1 = el eje de la onda
    constexpr float kEdge = 0.34f;
    const std::vector<RGB>& blobs()
    {
        static const auto lut = []
        {
            const Blob b[] = {
                { 0.00f, { .0f, .30f, .34f }, { .22f, 1.0f, .72f }, { .55f, .95f, .42f }, { .70f, .90f, .32f } },
                { 0.08f, { .50f, .12f, .40f }, { 1.0f, .72f, .30f }, { 1.0f, .50f, .10f }, { 1.0f, .36f, .10f } },
                { 0.16f, { .30f, .06f, .95f }, { .92f, .24f, 1.0f }, { 1.0f, .12f, .50f }, { .86f, .10f, .30f } },
                { 0.26f, { .26f, .05f, .90f }, { 1.0f, .18f, .92f }, { .96f, .07f, .36f }, { .40f, .04f, .14f } },
                { 0.35f, { .55f, .08f, .55f }, { 1.0f, .46f, .30f }, { 1.0f, .40f, .06f }, { .98f, .30f, .05f } },
                { 0.44f, { .30f, .06f, .95f }, { .86f, .28f, 1.0f }, { 1.0f, .12f, .78f }, { .80f, .05f, .36f } },
                { 0.54f, { .34f, .04f, .90f }, { .98f, .24f, 1.0f }, { .98f, .08f, .66f }, { .46f, .03f, .26f } },
                { 0.63f, { .22f, .36f, .04f }, { .88f, 1.0f, .42f }, { .64f, .96f, .12f }, { .34f, .74f, .06f } },
                { 0.71f, { .0f, .38f, .26f }, { .50f, 1.0f, .52f }, { .14f, .96f, .28f }, { .05f, .58f, .14f } },
                { 0.78f, { .0f, .16f, .90f }, { .14f, .78f, 1.0f }, { .05f, .55f, 1.0f }, { .04f, .32f, .84f } },
                { 0.85f, { .10f, .06f, .90f }, { .56f, .44f, 1.0f }, { .36f, .20f, 1.0f }, { .20f, .09f, .74f } },
                { 0.91f, { .36f, .02f, .84f }, { 1.0f, .30f, 1.0f }, { 1.0f, .10f, .86f }, { .70f, .03f, .58f } },
                { 0.96f, { .48f, .02f, .46f }, { 1.0f, .36f, .56f }, { 1.0f, .16f, .32f }, { .86f, .08f, .18f } },
                { 1.00f, { .0f, .30f, .34f }, { .22f, 1.0f, .72f }, { .55f, .95f, .42f }, { .70f, .90f, .32f } } };
            std::vector<RGB> o ((size_t) (HN * DN)); auto lerp = [] (RGB a, RGB c, float t) { return RGB { a.r + (c.r - a.r) * t, a.g + (c.g - a.g) * t, a.b + (c.b - a.b) * t }; };
            auto ss = [] (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3 - 2 * t); };
            for (int h = 0; h < HN; ++h)
            {
                const float p = (float) h / HN; size_t k = 0; while (k + 2 < std::size (b) && p > b[k + 1].p) ++k; const float t = ss ((p - b[k].p) / (b[k + 1].p - b[k].p));
                const RGB H = lerp (b[k].halo, b[k + 1].halo, t), R = lerp (b[k].rim, b[k + 1].rim, t), M = lerp (b[k].mid, b[k + 1].mid, t), C = lerp (b[k].core, b[k + 1].core, t);
                for (int d = 0; d < DN; ++d)
                {
                    const float q = (float) d / (DN - 1); RGB c;
                    if (q < kEdge) { const float u = q / kEdge, g = u * u * u; const RGB k = lerp (R, M, 0.55f), x = lerp ({ M.r * 0.55f + H.r * 0.2f, M.g * 0.55f + H.g * 0.2f, M.b * 0.55f + H.b * 0.2f }, k, ss ((u - 0.55f) / 0.45f)); c = { x.r * g, x.g * g, x.b * g }; }
                    else { const float u = (q - kEdge) / (1 - kEdge); c = lerp (lerp (lerp (R, M, 0.40f), M, ss (u / 0.20f)), C, ss ((u - 0.30f) / 0.70f) * 0.85f); }
                    o[(size_t) (h * DN + d)] = c;
                }
            }
            return o;
        }();
        return lut;
    }
    inline const RGB* hueRow (float b) { const int h = (int) std::floor (b * HN); return &blobs()[(size_t) ((((h % HN) + HN) % HN) * DN)]; }
    inline float fiber (int x) { juce::uint32 q = (juce::uint32) x * 374761393u; q = (q ^ (q >> 13)) * 1274126177u; return (float) ((q ^ (q >> 16)) & 0xffff) / 65535.0f; }
    inline juce::uint8 u8 (float v) { return (juce::uint8) (v <= 0 ? 0 : v >= 1 ? 255 : (int) (v * 255.0f + 0.5f)); }
}

juce::Colour HeatWave::colour (float d, float b)
{
    const auto& c = hueRow (b)[juce::jlimit (0, DN - 1, (int) ((kEdge + d * (1 - kEdge)) * (DN - 1)))];
    return juce::Colour::fromFloatRGBA (c.r, c.g, c.b, 1.0f);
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
        if (soft > 0)
        {   // contraste local: cada frase se separa de la siguiente, como globos; no mueve ni inventa picos
            const int L = juce::jmax (8, W / 20); std::vector<float> c (tmp); float s = 0; auto at = [&] (int i) { return c[(size_t) juce::jlimit (0, W - 1, i)]; };
            for (int k = -L; k <= L; ++k) s += at (k);
            for (int x = 0; x < W; ++x) { const float m = s / (float) (2 * L + 1), v = c[(size_t) x]; tmp[(size_t) x] = juce::jmax (v * 0.16f, v * 0.92f + 1.9f * (v - m)); s += at (x + L + 1) - at (x - L); }
            for (int x = 0; x < W; ++x) c[(size_t) x] = tmp[(size_t) x];
            for (int pass = 0; pass < 2; ++pass) { for (int x = 0; x < W; ++x) { float a = 0; for (int k = -soft - 1; k <= soft + 1; ++k) a += at (x + k); tmp[(size_t) x] = a / (float) (2 * soft + 3); } c = tmp; }
        }
        for (int x = 0; x < W; ++x)
        {
            float a = 0, w = 0, b = 0, wb = 0;
            for (int k = -3; k <= 3; ++k)
            {
                const int i = juce::jlimit (0, W - 1, x + k); const float g = 4.0f - std::abs ((float) k);
                a += tmp[(size_t) i] * g; w += g;
            }
            const int R = 9 + soft * 3;                          // el color cambia mas despacio que la forma
            for (int k = -R; k <= R; ++k)
            {
                const int i = juce::jlimit (0, W - 1, x + k); const float hb = (0.004f + cols[(size_t) i].h * cols[(size_t) i].h) * ((float) R + 1.0f - std::abs ((float) k));
                b += cols[(size_t) i].bright * hb; wb += hb;
            }
            float h = a / w * (1.0f + 0.07f * (float) soft);     // fundir baja los picos: se devuelve esa altura
            const float fx = (float) x;
            h *= 1.0f + 0.035f * std::sin (fx * 0.055f - tt * 1.7f) + 0.02f * std::sin (fx * 0.13f + tt * 2.3f);
            if (head >= 0) { const float d = (fx - head) / 16.0f; h *= 1.0f + (0.18f * live + 0.20f * flash) * std::exp (-d * d); }
            if (const auto& cx = cols[(size_t) x]; cx.sharp > 0)
            {   // el detalle real del efecto: ecos, cortes y latidos
                const float l = x > 0 ? cols[(size_t) x - 1].h : cx.h, r = x + 1 < W ? cols[(size_t) x + 1].h : cx.h;
                h += ((cx.h * 2.0f + l + r) * 0.25f - h) * cx.sharp;
            }
            hs[(size_t) x] = juce::jmin (0.985f, h);
            br[(size_t) x] += (b / juce::jmax (1.0e-4f, wb) - br[(size_t) x]) * 0.5f;
        }
    }
    // 2) campo de luz. Los tres canales miran columnas distintas: aberracion cromatica real
    std::fill (rgb.begin(), rgb.end(), 0.0f);
    for (int x = 0; x < W; ++x)
    {
        float ab = 0.0f;
        if (head >= 0) { const float d = ((float) x - head) / 22.0f; ab += 3.2f * flash * std::exp (-d * d); }
        const float f1 = fiber (x), f2 = fiber (x / 3 + 977), fib = 0.78f + 0.32f * (0.55f * f1 + 0.45f * f2), ragged = 1.0f + 0.075f * (f1 - 0.5f) + 0.045f * (f2 - 0.5f);      // hebras verticales, como en la maqueta
        const float yc = mid + (head >= 0 ? live * 1.6f : 0.35f) * std::sin ((float) x * 0.045f + tt * 1.9f);
        for (int ch = 0; ch < 3; ++ch)
        {
            const int xs = juce::jlimit (0, W - 1, x + juce::roundToInt (ch == 0 ? -ab : ch == 2 ? ab : 0.0f));
            const float h = hs[(size_t) xs];
            if (h < 0.004f) continue;
            const float hp = h * mid * 0.90f * ragged, glowR = 4.0f + hp * 0.10f, b = br[(size_t) xs] + 0.012f * std::sin (tt * 0.6f + (float) x * 0.02f);
            const float gate = juce::jmin (1.0f, h * 14.0f), deep = juce::jlimit (0.0f, 1.0f, 0.32f + 1.15f * h); const RGB* row = hueRow (b);      // cuanto mas fuerte la voz, mas hondo el nucleo
            const int y0 = juce::jmax (0, (int) (yc - hp - glowR)), y1 = juce::jmin (H - 1, (int) (yc + hp + glowR) + 1);
            for (int y = y0; y <= y1; ++y)
            {
                const float in = hp - std::abs ((float) y - yc);           // > 0 dentro
                float q = in < 0 ? kEdge * (1.0f + in / glowR) : kEdge + (1 - kEdge) * deep * (1.0f - std::exp (-in / (3.0f + hp * 0.36f))) * 1.10f;
                if (q <= 0) continue;
                rgb[(size_t) ((y * W + x) * 3 + ch)] = (&row[(int) (juce::jmin (1.0f, q) * (DN - 1))].r)[ch] * gate * fib;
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
                c[k] = juce::jmin (1.0f, (v + glow * 0.26f * (1.0f - 0.65f * juce::jmin (1.0f, v)))) * edge;
            }
            { const juce::uint32 q = (juce::uint32) (x * 374761393 + y * 668265263) * 1274126177u; const float n = 1.0f + 0.30f * ((float) (q >> 24) / 255.0f - 0.5f); for (auto& k : c) k = juce::jmin (1.0f, k * n); }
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
