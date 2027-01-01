#!/usr/bin/env python3
"""Saca las piezas del plugin INSANE de la imagen de chaddy (maqueta-metal.png): metal gastado, tornillos, cinta y calcomanias.

  carcasa.jpg / silueta.png   el aparato sin las partes vivas, a 2x; fuera de la silueta es transparente (ni mesa, ni fondo, ni reflejo)
  rayones.png                 rayones y polvo de la pantalla: van ENCIMA de la onda y la curva (gris = cuanto blanco)
  casilla_off/on.png          marco de casilla con su hueco (B = luz, G = cuerpo, R = blancura); el plugin lo tine
  perilla.png                 tapa de metal cepillado
  *_luz.png                   luces sueltas para encendido / raton encima / latido

Lienzo: 1536 x 928 (la imagen, sin los 20 px de arriba ni la mesa). Coordenadas de aqui: las de la imagen.
Uso: python3 build_metal.py <carpeta de salida>      (numpy, opencv-python-headless)
"""
import sys, cv2, numpy as np
from pathlib import Path
HERE = Path(__file__).parent; OUT = Path(sys.argv[1] if len(sys.argv) > 1 else HERE / '../../Resources/insane'); OUT.mkdir(parents=True, exist_ok=True)
blur = lambda a, s: cv2.GaussianBlur(a, (0, 0), s); src = cv2.imread(str(HERE / 'maqueta-metal.png'))[..., :3].astype(np.float32) / 255
H, W = src.shape[:2]; OY, HH = 20, 928; rng = np.random.default_rng(7); png = [cv2.IMWRITE_PNG_COMPRESSION, 9]
save = lambda n, a: cv2.imwrite(str(OUT / n), (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8), [cv2.IMWRITE_JPEG_QUALITY, 90] if n.endswith('jpg') else png)

# ---- silueta, punto a punto sobre el canto del metal ----
EDGE = [(200,30),(240,28.5),(300,27),(400,26.5),(500,26.5),(571,27.5),(586,31.5),(605,42.5),(626,52),(655,58),(730,60),(855,60),(917,59),(938,54),(967,43),(1001,35.5),(1022,33),(1042,31.5),(1130,31),(1250,31.5),(1330,32.5),(1380,33),(1405,35.5),(1417,39.5),(1435,49),(1455,61),(1466,71),(1469.5,82),(1475,107),(1480,132),(1485,157),(1488,187),(1491,215),(1495,245),(1498,277),(1500.5,315),(1503,357),(1505,395),(1505.5,450),(1505.7,640),(1505,700),(1503,726),(1501.5,745),(1500,800),(1498.7,830),(1496,860),(1490,880),(1476,902),(1465,915),(1450,926),(1430,934),(1405,939.5),(1385,942),(1340,944),(900,945),(400,945),(160,945),(140,944.5),(127,942.5),(112,938),(98,930),(80,915),(64,898),(52,882),(43,866),(38,850),(35,832),(32,810),(30,790),(28,765),(27,740),(26.5,715),(27,690),(29,670),
        'T',(19.5,677),(15,662),(14,645),(11.5,632),(13,625),(18,612),(19,600),(17.5,590),(19,574),(32,559),'T',(34,545),(36,520),(39.5,490),(42,460),(43,430),(42,405),(38,385),(34,362),(31,340),(29,320),(27.5,300),(27,280),(28,250),(30,225),(32,200),(34,175),(37,155),(42,138),(52,122),(65,104),(80,88),(100,71),(120,57),(140,46),(160,38),(170,34.5),(190,31)]
def smooth(p):                                                     # Catmull-Rom; la cinta va recta, con sus picos
    p = np.array(p, float); q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); o = []
    for a, b, c, d in zip(q, q[1:], q[2:], q[3:]):
        for t in np.linspace(0, 1, 12, False): o.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(o + [p[-1]])
i, j = [k for k, e in enumerate(EDGE) if e == 'T']; line = np.vstack([smooth(EDGE[j + 1:] + EDGE[:i]), np.array(EDGE[i + 1:j], float)])
big = np.zeros((H * 4, W * 4), np.uint8); cv2.fillPoly(big, [np.round((line + .5) * 32).astype(np.int32)], 255, cv2.LINE_AA, 3); big = cv2.erode(big, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))
alpha = cv2.resize(big, (W, H), interpolation=cv2.INTER_AREA).astype(np.float32) / 255; mask2 = cv2.resize(big, (W * 2, H * 2), interpolation=cv2.INTER_AREA).astype(np.float32) / 255

def rrect(x0, y0, x1, y1, r, shape=None):
    m = np.zeros(shape or (H, W), np.uint8); r = int(r); cv2.rectangle(m, (x0 + r, y0), (x1 - r, y1), 255, -1); cv2.rectangle(m, (x0, y0 + r), (x1, y1 - r), 255, -1)
    for c in ((x0 + r, y0 + r), (x1 - r, y0 + r), (x0 + r, y1 - r), (x1 - r, y1 - r)): cv2.circle(m, c, r, 255, -1, cv2.LINE_AA)
    return m.astype(np.float32) / 255
def membrane(img, mask, decay=0.0, it=400, pre=2.2):
    """Rellena mask con una membrana suave tensada desde el borde."""
    h, w = mask.shape; out = img.copy(); m = mask > .5; ys, xs = np.where(m); p = 8; y0, y1, x0, x1 = max(0, ys.min() - p), min(h, ys.max() + p), max(0, xs.min() - p), min(w, xs.max() + p)
    f0 = (~m).astype(np.float32); a0 = blur(img * f0[..., None], pre) / np.maximum(blur(f0, pre), 1e-3)[..., None]; a, mm = a0[y0:y1, x0:x1], m[y0:y1, x0:x1]
    for k in (8, 4, 2, 1):
        sz = (max(4, (x1 - x0) // k), max(4, (y1 - y0) // k)); kn = cv2.resize((~mm).astype(np.float32), sz, interpolation=cv2.INTER_AREA); sa = cv2.resize(a * (~mm)[..., None], sz, interpolation=cv2.INTER_AREA) / np.maximum(kn, 1e-3)[..., None]
        free = kn < .5; cur = sa * 0 if k == 8 else cv2.resize(prev, sz, interpolation=cv2.INTER_LINEAR); cur = np.where(free[..., None], cur, sa); d = 1 - decay * k * k
        for _ in range(it): cur = np.where(free[..., None], (np.roll(cur, 1, 0) + np.roll(cur, -1, 0) + np.roll(cur, 1, 1) + np.roll(cur, -1, 1)) * .25 * d, sa)
        prev = cur
    out[y0:y1, x0:x1][mm] = prev[mm]; return out
plate = src.copy()
def fill(mask, decay=0.0, noise=.006, feather=1.6, extra=None, tone=0):
    global plate
    tone = np.array(tone, np.float32) / 255; f = membrane(plate - tone, mask, decay) + tone + (blur(rng.standard_normal((H, W)).astype(np.float32), .6) * noise * 2)[..., None]; f = np.clip(f if extra is None else f + extra, 0, 1)
    a = blur(mask, feather)[..., None]; plate = (plate * (1 - a) + f * a).astype(np.float32)
def grain(box, size=30):
    """Textura del metal (solo el detalle), cosida a trozos desde una zona limpia de la imagen."""
    x0, y0, x1, y1 = box; d = src[y0:y1, x0:x1]; d = d - blur(d, 7); acc, wt = np.zeros((H, W, 3), np.float32), np.full((H, W), 1e-4, np.float32); w1 = np.hanning(size + 2)[1:-1]; w = np.outer(w1, w1).astype(np.float32)
    for y in range(0, H - size, size // 2):
        for x in range(0, W - size, size // 2):
            a, b = rng.integers(0, d.shape[0] - size), rng.integers(0, d.shape[1] - size); q = d[a:a + size, b:b + size]; q = q[:, ::-1] if rng.random() < .5 else q
            acc[y:y + size, x:x + size] += q * w[..., None]; wt[y:y + size, x:x + size] += w * w
    return acc / np.sqrt(wt)[..., None] * .8

GLASS, CHAPA = (15, 11, 11), (27, 28, 28)
# 1) la pantalla: se vacia entera; quedan el canto y la punta de las letras
logo = np.zeros((H, W), np.uint8); cv2.fillPoly(logo, [np.array([(150,100),(168,166),(178,163),(226,160),(231,163),(238,158),(254,157),(255,168),(262,173),(276,167),(284,156),(312,151),(318,156),(326,154),(332,147),(368,145),(374,154),(382,153),(386,144),(404,142),(410,152),(420,153),(426,142),(470,138),(560,134),(560,90)], np.int32)], 1)
scr = rrect(162, 139, 1334, 358, 30); scr[:, :] *= 1 - logo
fill(scr, decay=.0016, tone=GLASS, noise=.010)
def bridge(x0, x1, y0, y1):                                        # el filo de abajo, donde lo tapaba la caja verde
    a, b = plate[y0:y1, x0 - 26:x0].mean(1, keepdims=True), plate[y0:y1, x1:x1 + 26].mean(1, keepdims=True); t = np.linspace(0, 1, x1 - x0)[None, :, None]; e = np.clip(np.minimum(np.arange(x1 - x0), np.arange(x1 - x0)[::-1]) / 10, 0, 1)[None, :, None]
    plate[y0:y1, x0:x1] = plate[y0:y1, x0:x1] * (1 - e) + (a * (1 - t) + b * t) * e
bridge(478, 660, 350, 375)
# 2) letrero, FREE, rejilla y VOICE: los dibuja el plugin
fill(rrect(636, 79, 954, 115, 8), decay=.006, tone=GLASS); fill(rrect(1216, 64, 1302, 102, 6), decay=.006, tone=GLASS)
# 3) casillas: la chapa sigue por detras
metal = grain((92, 250, 128, 560)); fill(rrect(124, 371, 1371, 561, 8), decay=.006, feather=3, extra=metal * .55, tone=CHAPA)
# 4) los tres paneles de abajo
cv = rrect(126, 578, 886, 812, 12); yy, xx = np.mgrid[0:H, 0:W].astype(np.float32); u = np.clip((yy - 738) / 74, 0, 1); cv *= xx > 127 + 62 * (1 - np.sqrt(np.clip(1 - u * u, 0, 1)))
for m in (cv, rrect(926, 585, 1182, 806, 12), rrect(1212, 585, 1386, 801, 12)): fill(m, decay=.006, tone=(8, 7, 7), noise=.006)
# 5) ranuras de la izquierda: fuera los garabatos; van los signos del zoom
for b in ((58, 163, 78, 187), (55, 282, 76, 306)): fill(rrect(*b, 4), feather=1.2)
# 6) el lazo se va; en su sitio, una luna
fill(rrect(1414, 578, 1496, 653, 10), feather=3, extra=metal * .7)
def moon(cx, cy, R):
    """Pegatina: luna rosa, borde blanco troquelado, tinta gastada como las demas."""
    k = 8; n = 110; y, x = np.mgrid[0:n * k, 0:n * k].astype(np.float32); x = (x + .5) / k - n / 2; y = (y + .5) / k - n / 2; a = np.radians(-24); x, y = x * np.cos(a) - y * np.sin(a), x * np.sin(a) + y * np.cos(a)
    cres = np.maximum(np.hypot(x, y) - R, R * .80 - np.hypot(x - R * .50, y + R * .10)); sx, sy = x - R * .56, y + R * .06; star = (np.abs(sx) ** .55 + np.abs(sy) ** .55) ** (1 / .55) - R * .40
    s = lambda d: cv2.resize((d < 0).astype(np.float32), (n, n), interpolation=cv2.INTER_AREA); ink, white, body = np.minimum(cres, star), None, None
    solid = cv2.resize((ink < 0).astype(np.float32), None, fx=.5, fy=.5, interpolation=cv2.INTER_AREA); grow = lambda r: cv2.resize(cv2.GaussianBlur(cv2.dilate(solid, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (r * 8 + 1,) * 2)), (0, 0), 2.5), (n, n), interpolation=cv2.INTER_AREA)
    white, black, pink = np.clip(grow(6) * 1.6 - .3, 0, 1), np.clip(grow(2) * 1.6 - .3, 0, 1), s(cres + 1.2); st = s(star + .6); inner = s(np.maximum(cres + 4.2, -(cres + 5.6)))
    X0, Y0 = int(cx - n / 2), int(cy - n / 2); sl = np.s_[Y0:Y0 + n, X0:X0 + n]; t = metal[sl]; wear = np.clip(1 + t.mean(-1) * 3.2 + blur(rng.standard_normal((n, n)).astype(np.float32), 1.4) * .16, .55, 1.15)[..., None]; light = np.linspace(1.04, .80, n)[:, None, None].astype(np.float32)
    def lay(m, c): plate[sl] = plate[sl] * (1 - m[..., None]) + np.clip(np.array(c, np.float32) * wear * light, 0, 1) * m[..., None]
    sh = np.roll(blur(white, 2.6), (2, 1), (0, 1)) * .75; plate[sl] *= (1 - sh)[..., None]
    lay(white, (.76, .73, .78)); lay(black, (.09, .05, .10)); lay(pink, (.52, .16, .84)); lay(inner * .55, (.80, .55, .97)); lay(st, (.52, .16, .84))
    for px, py, pr in ((-.62, .10, .11), (-.38, .60, .085), (-.56, -.36, .07)):
        d = np.hypot(x - px * R, y - py * R) - pr * R; lay(s(d) * .5, (.30, .06, .52))
moon(1454, 615, 27)

def enhance(a):
    a = a + .45 * (a - blur(a, 1.6)) + .12 * (a - blur(a, 5)); return np.clip(a + rng.standard_normal(a.shape[:2])[..., None] * (.004 + .010 * np.clip(a.max(-1, keepdims=True), 0, .5)), 0, 1)
# fuera del aparato el color sigue desde dentro: el canto no coge el fondo de la foto
inside = alpha > .97; _, lab = cv2.distanceTransformWithLabels((~inside).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL); ys, xs = np.where(inside); first = np.zeros(lab.max() + 1, np.int64); first[lab[ys, xs]] = ys * W + xs
plate = plate.reshape(-1, 3)[first[lab]]; crop = lambda a, k=1: a[OY * k:(OY + HH) * k]
save('carcasa.jpg', enhance(np.clip(cv2.resize(crop(plate), (W * 2, HH * 2), interpolation=cv2.INTER_CUBIC), 0, 1))); save('silueta.png', crop(mask2, 2))

# la punta de las letras cuelga sobre la pantalla: va encima de la onda
tip = blur(logo.astype(np.float32), .7) * np.clip((np.arange(H) - 133) / 3, 0, 1)[:, None].astype(np.float32); save('letras_punta.png', cv2.resize(np.dstack([plate, tip])[134:178, 150:490].astype(np.float32), None, fx=2, fy=2, interpolation=cv2.INTER_CUBIC))
# ---- rayones ----
lo = src.min(-1); d = np.clip(lo - cv2.medianBlur((np.clip(lo, 0, 1) * 255).astype(np.uint8), 9).astype(np.float32) / 255 - .020, 0, 1); keep = np.zeros((H, W), np.float32)
keep += rrect(166, 142, 1328, 354, 30); keep += rrect(206, 638, 786, 775, 2); drop = np.zeros_like(keep)
for b in ((165,320,206,343), (1286,322,1326,342), (482,130,492,366), (642,130,652,366), (466,304,672,366), (150,310,1340,318)): drop[b[1]:b[3], b[0]:b[2]] = 1
# la rejilla de la curva no es un rayon
g = d * keep; 
for x in range(204, 790):
    if (d[640:774, x] > .004).mean() > .40: drop[636:778, x - 1:x + 2] = 1
for y in range(636, 777):
    if (d[y, 206:786] > .004).mean() > .40: drop[y - 1:y + 2, 200:790] = 1
drop = np.maximum(drop, logo); wave = (blur((src.max(-1) - lo > .16).astype(np.float32), 7) > .06).astype(np.float32); wave[:130] = 0; wave[370:] = 0; wave[312:370] = 1
crack = np.zeros_like(wave); cv2.polylines(crack, [np.array([(806, 136), (842, 180), (918, 204)], np.int32)], False, 1, 9); cv2.polylines(crack, [np.array([(842, 180), (872, 220)], np.int32)], False, 1, 7); wave *= 1 - crack
base = np.clip(d * 2.6, 0, .85) * (1 - blur(drop, .8)); ray = base * keep * (1 - wave)
# donde la imagen tenia la onda, el mismo polvo del cristal de la curva (girado para que no se repita)
dust = base[640:772, 208:784]; big = np.block([[dust[:, ::-1], dust[::-1], dust[::-1, ::-1]]] * 2)[:230, :1200]; ray[136:366, 150:1350] += big * .75 * (wave * keep)[136:366, 150:1350]
ray2 = cv2.resize(crop(ray), (W * 2, HH * 2), interpolation=cv2.INTER_CUBIC); ray2 = np.clip(ray2 + .4 * (ray2 - blur(ray2, 1.4)), 0, 1); save('rayones.png', ray2 * (ray2 > .012))

# ---- casillas ----
TW, TH, P = 68, 82, 6
def cut(x0, y0, x1, y1): return cv2.warpAffine(src, np.float32([[TW / (x1 - x0), 0, P - x0 * TW / (x1 - x0)], [0, TH / (y1 - y0), P - y0 * TH / (y1 - y0)]]), (TW + 2 * P, TH + 2 * P), flags=cv2.INTER_CUBIC)
# apagada: el marco de HIGH VOX (el mas limpio), vacio por dentro
off = cut(293, 473, 359, 553); hole = blur(rrect(P + 5, P + 5, TW + P - 6, TH + P - 4, 11, off.shape[:2]), .5)[..., None]; off = off * (1 - hole) + (np.linspace(.055, .030, TH + 2 * P)[:, None, None] + rng.standard_normal(off.shape[:2])[..., None] * .004) * hole; off = off.mean(-1, keepdims=True).repeat(3, -1).astype(np.float32)
hole2 = rrect(P + 9, P + 9, TW + P - 9, TH + P - 9, 8, off.shape[:2])
def tile(name, t, x0, lit):
    L = t.max(-1); h, w = L.shape; body = blur(rrect(1, 1, w - 2, h - 2, 15, (h, w)), .9); wh = np.clip(t.min(-1) / np.maximum(L, 1e-3) * (1.0 if lit else 1.15), 0, 1); o = np.dstack([L * body, body, wh]); o = cv2.resize(o.astype(np.float32), None, fx=4, fy=4, interpolation=cv2.INTER_CUBIC); o[..., 0] += .5 * (o[..., 0] - blur(o[..., 0], 3)); save(name, o); print(name, o.shape)
tile('casilla_off.png', off * 1.1, 0, False)
on = cut(1215, 473, 1280, 555); on = np.maximum(on, on[:, ::-1]); tile('casilla_on.png', membrane(on, hole2, .003, pre=1.2), 0, True)

# ---- perilla: la tapa cepillada, casi neutra ----
cx, cy, R = 1410.5, 101.0, 46; k = cv2.getRectSubPix(src, (R * 2, R * 2), (cx, cy)); yy, xx = np.mgrid[-R:R, -R:R].astype(np.float32) + .5; d = np.hypot(xx, yy); k = k * .15 + k.mean(-1, keepdims=True) * .85
rim = np.clip(1 - np.abs(d - 37) / 1.6, 0, 1)[..., None] * np.clip(.55 - yy / 80, .15, 1)[..., None]; cap = np.clip(36.5 - d, 0, 1)[..., None]; k = k * cap * 1.15 + np.full_like(k, .03) * (1 - cap) + rim * .5
k2 = cv2.resize(np.dstack([k, np.clip(41 - d, 0, 1)]).astype(np.float32), None, fx=3, fy=3, interpolation=cv2.INTER_CUBIC); k2[..., :3] += .5 * (k2[..., :3] - blur(k2[..., :3], 2)); save('perilla.png', k2)

# ---- luces sueltas (alfa = luz) ----
def lamp(name, box, floor=.16, gain=1.5, scale=2, soft=0, keep=None):
    X0, Y0, X1, Y1 = box; r = src[Y0:Y1, X0:X1]; L = r.max(-1); a = np.clip((L - floor) / (1 - floor) * gain, 0, 1); c = r / np.maximum(L, 1e-3)[..., None]
    if keep is not None: a = a * keep(r)
    q = 6; e = np.ones_like(a); e[:q] *= np.linspace(0, 1, q)[:, None]; e[-q:] *= np.linspace(1, 0, q)[:, None]; e[:, :q] *= np.linspace(0, 1, q)[None]; e[:, -q:] *= np.linspace(1, 0, q)[None]; a = a * e
    if soft: a = blur(a, soft); c = blur(c * a[..., None], soft) / np.maximum(blur(a, soft), 1e-3)[..., None]
    a = a * alpha[Y0:Y1, X0:X1]; o = cv2.resize(np.dstack([np.clip(c, 0, 1), np.clip(a, 0, 1)]).astype(np.float32), None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA if scale < 1 else cv2.INTER_CUBIC); save(name, o)
green = lambda r: np.clip((r[..., 1] - r[..., 2] * 1.15) * 6, 0, 1); rosa = lambda r: np.clip((r[..., 2] - r[..., 1] * 1.3) * 5, 0, 1)
lamp('barras_luz.png', (1050, 48, 1124, 114), .25, keep=green); lamp('engrane_luz.png', (1154, 54, 1212, 112), .25); lamp('select_luz.png', (194, 832, 582, 938), .14, keep=green); lamp('apply_luz.png', (950, 832, 1332, 938), .14, keep=rosa)
yy, xx = np.mgrid[24:946, 1366:1512]; sin_lazo = np.clip((np.hypot(xx - 1454, yy - 615) - 46) / 8, 0, 1)      # el lazo original ya no esta: su luz tampoco
lamp('estrella_luz.png', (728, 850, 790, 912), .2); lamp('logo_luz.png', (168, 30, 536, 176), .25, 1.3, keep=green); lamp('borde_verde.png', (10, 20, 130, 946), .14, 1.2, .5, 4, lambda r: np.maximum(green(r), rosa(r))); lamp('borde_rosa.png', (1366, 24, 1512, 946), .16, 1.1, .5, 4, lambda r: rosa(r) * sin_lazo)
print({p.name: p.stat().st_size // 1024 for p in OUT.iterdir()})
