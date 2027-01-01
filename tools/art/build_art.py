#!/usr/bin/env python3
"""Convierte las maquetas de chaddy en las piezas del plugin INSANE.

  maqueta.png (RGB, el tablero de ajedrez viene DIBUJADO: aqui se recorta la silueta de verdad)
    carcasa.jpg      la maqueta sin las partes vivas (onda, linea de tiempo, casillas, curva, BPM, cadena, textos), a 2x
    silueta.png      mascara del aparato: fuera es transparente
    *_luz.png        luces sueltas para encendido / raton encima / latido
  maqueta-casillas.png (la anterior, con una casilla encendida y una perilla limpias)
    casilla_*.png    marco de casilla como mapa de luz (B = luz, G = vidrio, R = blancura); el plugin lo tine con el color del efecto
    perilla.png      cuerpo de perilla fotografico, sin arco ni marca

El lienzo base es el de la maqueta: 1536 x 1024.
Uso: python3 build_art.py <carpeta de salida>      (numpy, opencv-python-headless)
"""
import sys, cv2, numpy as np
from pathlib import Path
HERE = Path(__file__).parent
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else HERE / '../../Resources/insane'); OUT.mkdir(parents=True, exist_ok=True)
blur = lambda a, s: cv2.GaussianBlur(a, (0, 0), s)
raw8 = cv2.imread(str(HERE / 'maqueta.png')); H, W = raw8.shape[:2]
def cutout(img):
    """El tablero es gris claro sin color y toca el borde de la imagen: todo lo demas es el aparato."""
    f = img.astype(np.float32); lo, hi = f.min(-1), f.max(-1)
    light = ((lo > 176) & (hi - lo < 16)).astype(np.uint8); light = np.pad(light, 1, constant_values=1)
    n, lab = cv2.connectedComponents(light, connectivity=8); bg = (lab == lab[0, 0])[1:-1, 1:-1].astype(np.uint8)
    dev = cv2.morphologyEx(1 - bg, cv2.MORPH_OPEN, np.ones((7, 7), np.uint8))
    cs, _ = cv2.findContours(dev, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE); c = max(cs, key=cv2.contourArea)[:, 0, :].astype(np.float32)
    k = 9; g = np.exp(-np.linspace(-2, 2, 2 * k + 1) ** 2); g /= g.sum()                # contorno liso, sin los dientes del tablero
    c = np.stack([np.convolve(np.r_[c[-k:, a], c[:, a], c[:k, a]], g, 'valid') for a in (0, 1)], 1)
    big = np.zeros((H * 4, W * 4), np.uint8); cv2.fillPoly(big, [np.round((c + .5) * 4 * 8).astype(np.int32)], 255, cv2.LINE_AA, 3)
    big = cv2.erode(big, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (13, 13)))        # 1,5 px hacia dentro: nada de ribete blanco
    return big
mask4 = cutout(raw8); m2 = cv2.resize(mask4, (W * 2, H * 2), interpolation=cv2.INTER_AREA).astype(np.float32) / 255
alpha = cv2.resize(mask4, (W, H), interpolation=cv2.INTER_AREA).astype(np.float32) / 255
# fuera del aparato el color se continua desde dentro, para que el canto no coja el blanco del tablero
inside = alpha > .98; _, lab = cv2.distanceTransformWithLabels((~inside).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
ys, xs = np.where(inside); first = np.zeros(lab.max() + 1, np.int64); first[lab[ys, xs]] = ys * W + xs
src = raw8.reshape(-1, 3)[first[lab]].astype(np.float32) / 255
rng = np.random.default_rng(4)

def rrect(x0, y0, x1, y1, r, shape=None):
    m = np.zeros(shape or (H, W), np.uint8); r = int(r)
    cv2.rectangle(m, (x0 + r, y0), (x1 - r, y1), 255, -1); cv2.rectangle(m, (x0, y0 + r), (x1, y1 - r), 255, -1)
    for c in ((x0 + r, y0 + r), (x1 - r, y0 + r), (x0 + r, y1 - r), (x1 - r, y1 - r)): cv2.circle(m, c, r, 255, -1, cv2.LINE_AA)
    return m.astype(np.float32) / 255

def membrane(img, mask, decay=0.0, it=500, pre=2.2):
    """Rellena mask con una membrana suave tensada desde el borde (Laplace con caida)."""
    h, w = mask.shape; out = img.copy(); m = mask > .5; ys, xs = np.where(m); p = 8
    y0, y1, x0, x1 = max(0, ys.min() - p), min(h, ys.max() + p), max(0, xs.min() - p), min(w, xs.max() + p)
    free0 = (~m).astype(np.float32); k0 = blur(free0, pre); a0 = blur(img * free0[..., None], pre) / np.maximum(k0, 1e-3)[..., None]   # el borde, sin lo que se borra
    a, mm = a0[y0:y1, x0:x1], m[y0:y1, x0:x1]
    for k in (8, 4, 2, 1):
        sz = (max(4, (x1 - x0) // k), max(4, (y1 - y0) // k))
        kn = cv2.resize((~mm).astype(np.float32), sz, interpolation=cv2.INTER_AREA)
        sa = cv2.resize(a * (~mm)[..., None], sz, interpolation=cv2.INTER_AREA) / np.maximum(kn, 1e-3)[..., None]
        free = kn < .5; cur = sa * 0 if k == 8 else cv2.resize(prev, sz, interpolation=cv2.INTER_LINEAR)
        cur = np.where(free[..., None], cur, sa); d = 1 - decay * k * k
        for _ in range(it):
            n = (np.roll(cur, 1, 0) + np.roll(cur, -1, 0) + np.roll(cur, 1, 1) + np.roll(cur, -1, 1)) * .25
            cur = np.where(free[..., None], n * d, sa)
        prev = cur
    out[y0:y1, x0:x1][mm] = prev[mm]; return out

plate = src.copy()
def fill(mask, decay=0.0, noise=.005, feather=2.0):
    global plate
    f = np.clip(membrane(plate, mask, decay) + (rng.standard_normal((H, W)) * noise)[..., None], 0, 1)
    a = blur(mask, feather)[..., None]; plate = (plate * (1 - a) + f * a).astype(np.float32)
def bridge(x0, x1, y0, y1, sx0, sx1, fe):
    """Cierra un filo horizontal tapado, con el filo sano de cada lado."""
    global plate
    b0, b1 = plate[y0:y1, x0 - sx0 - 20:x0 - sx0].mean(1, keepdims=True), plate[y0:y1, x1 + sx1:x1 + sx1 + 20].mean(1, keepdims=True); n = x1 - x0
    t = np.linspace(0, 1, n)[None, :, None]; q = b0 * (1 - t) + b1 * t + rng.standard_normal((y1 - y0, n, 1)) * .006
    e = np.clip(np.minimum(np.arange(n), np.arange(n)[::-1]) / fe, 0, 1)[None, :, None]; ev = np.clip(np.minimum(np.arange(y1 - y0), np.arange(y1 - y0)[::-1]) / 4, 0, 1)[:, None, None]
    plate[y0:y1, x0:x1] = plate[y0:y1, x0:x1] * (1 - e * ev) + q * e * ev

# 1) filos tapados por la etiqueta BARS y la caja de compases
bridge(540, 824, 274, 320, 6, 6, 20); bridge(530, 834, 364, 384, 16, 16, 20)
# 2) onda y linea de tiempo; la punta de las letras INSANE se queda
logo = ((src[..., 1] > .42) & (src[..., 1] > src[..., 2] * 1.1) & (src[..., 1] > src[..., 0] * 2.2)).astype(np.uint8); logo[156:] = 0; logo[:, 520:] = 0
logo = cv2.dilate(logo, np.ones((3, 3)), iterations=2)
fill(rrect(122, 115, 1366, 308, 44) * (1 - logo), decay=.0006, feather=1.6)
fill(rrect(134, 314, 1356, 368, 20), decay=.0012, feather=2)
# 3) letrero de estado + led
fill(rrect(606, 62, 786, 96, 8), decay=.006)
# 4) casillas
fill(rrect(99, 383, 1409, 594, 14), decay=.0022, feather=3)
# 5) los tres paneles de abajo: solo queda el vidrio con la luz de sus filos
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32); u = np.clip((yy - 742) / 112, 0, 1)
cv = rrect(106, 612, 892, 852, 16) * (xx > 106 + 110 * (1 - np.sqrt(np.clip(1 - u * u, 0, 1))))
cv = np.maximum(cv, rrect(124, 806, 166, 832, 3))
for m in (cv, rrect(927, 617, 1188, 842, 12), rrect(1212, 617, 1408, 846, 12)): fill(m, decay=.0016, feather=2)
fill(rrect(163, 840, 197, 853, 4), decay=.0016, feather=1.5)          # restos del pie del eje de la curva

big = np.clip(cv2.resize(plate, (W * 2, H * 2), interpolation=cv2.INTER_CUBIC), 0, 1)
def enhance(a):
    a = a + .50 * (a - blur(a, 1.6)) + .18 * (a - blur(a, 5)); lum = a.max(-1, keepdims=True)
    return np.clip(a + rng.standard_normal(a.shape[:2])[..., None] * (.005 + .010 * np.clip(lum, 0, .5)), 0, 1)
cv2.imwrite(str(OUT / 'carcasa.jpg'), (enhance(big) * 255).astype(np.uint8), [cv2.IMWRITE_JPEG_QUALITY, 88])
cv2.imwrite(str(OUT / 'silueta.png'), (m2 * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])

t3 = cv2.imread(str(HERE / 'maqueta-casillas.png'), cv2.IMREAD_UNCHANGED).astype(np.float32) / 255; main = src; src = t3[..., :3] * t3[..., 3:]
# ---- casillas como mapa de luz ----
def tile(name, box, core, pad=22):
    X0, Y0, X1, Y1 = box; t = src[Y0 - pad:Y1 + pad, X0 - pad:X1 + pad]; t = np.pad(t, ((0, 0),) * 3); h, w = t.shape[:2]
    t = np.maximum(t, t[:, ::-1]) if core else t                       # el marco encendido pisa el canto por la izquierda: se completa por simetria
    hole = rrect(pad + 13, pad + 13, w - pad - 13, h - pad - 13, 12, (h, w)); t = membrane(t, hole, .003)
    L = t.max(-1); white = np.clip((t.min(-1) / np.maximum(L, 1e-3)) * 1.3 - .05, 0, 1)
    body = blur(rrect(pad, pad, w - pad, h - pad, 20, (h, w)), .8)
    e = np.minimum.outer(np.minimum(np.arange(h), np.arange(h)[::-1]), np.full(w, 1e9)); e = np.minimum(e, np.minimum(np.arange(w), np.arange(w)[::-1])[None]); fe = np.clip(e / (pad * .8), 0, 1) ** 1.5
    outside = np.clip(blur(L, 2) * 1.25 - (.10 if core else .30), 0, 1) * fe
    L = np.clip(L * 1.12 - .03, 0, 1) * body + outside * (1 - body)
    o = np.dstack([L, body, white, np.ones_like(L)])                      # B = luz, G = cuerpo (vidrio oscuro), R = blancura
    o = cv2.resize(o, None, fx=2, fy=2, interpolation=cv2.INTER_CUBIC)
    cv2.imwrite(str(OUT / name), (np.clip(o[..., :3], 0, 1) * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9]); print(name, o.shape)
tile('casilla_on.png', (105, 405, 212, 517), True)
tile('casilla_off.png', (458, 408, 549, 511), False)

# ---- perilla ----
cx, cy, R = 323, 748, 50
k = src[cy - R:cy + R, cx - R:cx + R].copy(); yy, xx = np.mgrid[-R:R, -R:R].astype(np.float32); d = np.hypot(xx, yy); ang = np.degrees(np.arctan2(xx, -yy))
aa = np.radians(ang + 26); rot = cv2.remap(k, (np.sin(aa) * d + R).astype(np.float32), (-np.cos(aa) * d + R).astype(np.float32), cv2.INTER_CUBIC)   # la marca se tapa con el trozo de al lado
tick = blur(((np.abs(xx) < 5.5) & (yy < -14) & (yy > -44)).astype(np.float32), 1.2)[..., None]; k = k * (1 - tick) + rot * tick
k = (k * .25 + k.max(-1, keepdims=True) * .75)                            # casi neutro: el color lo pone el arco
a = blur((d < 41.5).astype(np.float32), .8); k2 = cv2.resize(np.dstack([k, a]), None, fx=3, fy=3, interpolation=cv2.INTER_CUBIC)
k2[..., :3] = np.clip(k2[..., :3] + .6 * (k2[..., :3] - blur(k2[..., :3], 2)), 0, 1); cv2.imwrite(str(OUT / 'perilla.png'), (np.clip(k2, 0, 1) * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])

# ---- luces sueltas (alfa = luz) ----
S1, A1 = main, alpha
def lamp(name, box, floor=.16, gain=1.5, scale=2, soft=0, keep=None):
    X0, Y0, X1, Y1 = box; r = S1[Y0:Y1, X0:X1]; L = r.max(-1); a = np.clip((L - floor) / (1 - floor) * gain, 0, 1); c = r / np.maximum(L, 1e-3)[..., None]
    if keep is not None: a = a * keep(r)
    k = 6; e = np.ones_like(a); e[:k] *= np.linspace(0, 1, k)[:, None]; e[-k:] *= np.linspace(1, 0, k)[:, None]; e[:, :k] *= np.linspace(0, 1, k)[None]; e[:, -k:] *= np.linspace(1, 0, k)[None]; a = a * e
    if soft: a = blur(a, soft); c = blur(c * a[..., None], soft) / np.maximum(blur(a, soft), 1e-3)[..., None]
    a = a * A1[Y0:Y1, X0:X1]; o = np.dstack([np.clip(c, 0, 1), np.clip(a, 0, 1)]).astype(np.float32)
    o = cv2.resize(o, None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA if scale < 1 else cv2.INTER_CUBIC)
    cv2.imwrite(str(OUT / name), (np.clip(o, 0, 1) * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
lamp('barras_luz.png', (1066, 22, 1142, 92), .25); lamp('engrane_luz.png', (1168, 24, 1232, 92), .25)
lamp('select_luz.png', (196, 874, 600, 992), .12); lamp('apply_luz.png', (962, 874, 1346, 992), .12)
lamp('estrella_luz.png', (754, 898, 812, 958), .2); lamp('logo_luz.png', (130, 6, 516, 156), .30, 1.3, 2, 0, lambda r: (r[..., 1] > r[..., 2] * .9) * (r[..., 1] > .35))
lamp('borde_verde.png', (0, 10, 130, 1016), .10, 1.2, .5, 5, lambda r: (r[..., 1] > r[..., 2] * 1.05)); lamp('borde_rosa.png', (1366, 0, 1536, 1020), .14, 1.1, .5, 5, lambda r: (r[..., 0] > r[..., 1] * 1.5))
print({p.name: p.stat().st_size // 1024 for p in OUT.iterdir()})
