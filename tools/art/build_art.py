#!/usr/bin/env python3
"""Convierte la maqueta de chaddy (maqueta.png, RGBA 1536 x 1024) en las piezas del plugin INSANE.

  carcasa.jpg      la maqueta sin las partes vivas (onda, linea de tiempo, casillas, panel del efecto, textos), a 2x
  silueta.png      el alfa de la maqueta: fuera del aparato es transparente
  casilla_*.png    marco de casilla como mapa de luz (R = blancura, A = luz); el plugin lo tine con el color del efecto
  perilla.png      cuerpo de perilla fotografico, sin arco ni marca
  *_luz.png        luces sueltas para encendido / raton encima / latido

El lienzo base es 1536 x 1144: la franja de casillas crece 120 px: dos filas de efectos y la tira de la cadena.
Uso: python3 build_art.py <carpeta de salida>      (numpy, opencv-python-headless)
"""
import sys, cv2, numpy as np
from pathlib import Path
HERE = Path(__file__).parent
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else HERE / '../../Resources/insane'); OUT.mkdir(parents=True, exist_ok=True)
raw = cv2.imread(str(HERE / 'maqueta.png'), cv2.IMREAD_UNCHANGED).astype(np.float32) / 255      # BGRA
alpha = raw[..., 3]
holes = np.zeros(alpha.shape, np.uint8); cs, _ = cv2.findContours((alpha > .5).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
cv2.drawContours(holes, [max(cs, key=cv2.contourArea)], -1, 1, -1); alpha[cv2.erode(holes, np.ones((9, 9))) > 0] = 1; alpha[cv2.dilate(holes, np.ones((9, 9))) == 0] = 0   # macizo por dentro
src = raw[..., :3] * alpha[..., None]
H, W = alpha.shape; EXTRA = 120
rng = np.random.default_rng(4)
blur = lambda a, s: cv2.GaussianBlur(a, (0, 0), s)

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

# 1) los dos filos de la linea de tiempo, tapados por la seleccion
bridge(520, 830, 280, 330, 6, 6, 20); bridge(520, 830, 372, 400, 20, 20, 20)
# 2) pantalla de la onda y linea de tiempo
logo = ((src[..., 1] > .42) & (src[..., 1] > src[..., 2] * 1.1) & (src[..., 1] > src[..., 0] * 2.2)).astype(np.uint8); logo[152:] = 0; logo[:, 480:] = 0
logo = cv2.dilate(logo, np.ones((3, 3)), iterations=2)
fill(np.maximum(rrect(122, 124, 1334, 312, 40), rrect(119, 196, 135, 262, 2)) * (1 - logo), decay=.0004, feather=1.6)
fill(rrect(132, 322, 1328, 378, 22), decay=.0012, feather=2); fill(rrect(140, 366, 1320, 383, 2), decay=.0005, feather=1.2)
# 3) letrero de estado + led
fill(rrect(596, 68, 744, 100, 8))
# 4) casillas
ref = plate[517:531, 236:262].mean(1, keepdims=True); n = 236 - 84; e = np.clip(np.arange(n) / 34, 0, 1)[None, :, None]
plate[517:531, 84:236] = plate[517:531, 84:236] * (1 - e) * .5 + (ref + rng.standard_normal((14, n, 1)) * .006) * e
ref = plate[386:398, 236:262].mean(1, keepdims=True); e = np.clip((np.arange(n) - 50) / 20, 0, 1)[None, :, None]
plate[386:398, 84:236] = plate[386:398, 84:236] * (1 - e) + (ref + rng.standard_normal((12, n, 1)) * .006) * e
plate[392:524, 74:112] *= (1 - np.clip((np.arange(38) - 6) / 24, 0, 1) * .75)[None, :, None]
fill(rrect(97, 397, 1364, 518, 10), decay=.0022, feather=3)
# 5) panel del efecto: queda el vidrio, las venas de luz y el marco fino de la curva
for r in ((164, 556, 418, 616, 10), (138, 612, 522, 826, 20), (622, 560, 1242, 608, 10), (537, 617, 1239, 836, 16), (1260, 630, 1364, 798, 16)):
    fill(rrect(*r), decay=.0012, feather=2)
v0, v1 = plate[634:644, 1236:1250].mean(0), plate[812:822, 1236:1250].mean(0); t = np.linspace(0, 1, 168)[:, None, None]; plate[644:812, 1236:1250] = v0 * (1 - t) + v1 * t
# el borde superior del marco de la curva quedaba tapado por la barra de formas
bridge(590, 1236, 606, 618, 20, -60, 30)

# ---- la franja de casillas crece ----
yo, xo = np.mgrid[0:H + EXTRA, 0:W].astype(np.float32)
inner = np.where(yo < 400, yo, np.where(yo < 516 + EXTRA, 400 + (yo - 400) * 116 / (116 + EXTRA), yo - EXTRA))
side = np.where(yo < 150, yo, np.where(yo < 980, 150 + (yo - 150) * (830 - EXTRA) / 830, yo - EXTRA))
s = lambda a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((xo - a) / (b - a), 0, 1))
wi = s(62, 112) * (1 - s(1352, 1392))
MAPY = (inner * wi + side * (1 - wi)).astype(np.float32); MAPX = xo
def grow(img, k=2):
    my = cv2.resize(MAPY, None, fx=k, fy=k, interpolation=cv2.INTER_LINEAR); mx = cv2.resize(MAPX, None, fx=k, fy=k, interpolation=cv2.INTER_LINEAR)
    return cv2.remap(img, mx, my, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
big = np.clip(grow(plate), 0, 1)
def enhance(a):
    a = a + .50 * (a - blur(a, 1.6)) + .18 * (a - blur(a, 5)); lum = a.max(-1, keepdims=True)
    return np.clip(a + rng.standard_normal(a.shape[:2])[..., None] * (.005 + .010 * np.clip(lum, 0, .5)), 0, 1)
A = np.clip(grow(alpha), 0, 1)
# el color se extiende un poco hacia fuera para que el canto no se oscurezca al recortar
un = grow(raw[..., :3] * (alpha[..., None] > .02)); o = np.where((A > .02)[..., None] & (A < .98)[..., None], np.clip(un, 0, 1), enhance(big)); o = np.where((A <= .02)[..., None], blur(o, 3), o)
cv2.imwrite(str(OUT / 'carcasa.jpg'), (o * 255).astype(np.uint8), [cv2.IMWRITE_JPEG_QUALITY, 88])
cv2.imwrite(str(OUT / 'silueta.png'), (A * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])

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
S1 = np.clip(grow(src, 1), 0, 1); A1 = np.clip(grow(alpha, 1), 0, 1)
def lamp(name, box, floor=.16, gain=1.5, scale=2, soft=0, keep=None):
    X0, Y0, X1, Y1 = box; r = S1[Y0:Y1, X0:X1]; L = r.max(-1); a = np.clip((L - floor) / (1 - floor) * gain, 0, 1); c = r / np.maximum(L, 1e-3)[..., None]
    if keep is not None: a = a * keep(r)
    k = 6; e = np.ones_like(a); e[:k] *= np.linspace(0, 1, k)[:, None]; e[-k:] *= np.linspace(1, 0, k)[:, None]; e[:, :k] *= np.linspace(0, 1, k)[None]; e[:, -k:] *= np.linspace(1, 0, k)[None]; a = a * e
    if soft: a = blur(a, soft); c = blur(c * a[..., None], soft) / np.maximum(blur(a, soft), 1e-3)[..., None]
    a = a * A1[Y0:Y1, X0:X1]; o = np.dstack([np.clip(c, 0, 1), np.clip(a, 0, 1)]).astype(np.float32)
    o = cv2.resize(o, None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA if scale < 1 else cv2.INTER_CUBIC)
    cv2.imwrite(str(OUT / name), (np.clip(o, 0, 1) * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
lamp('barras_luz.png', (1060, 34, 1134, 94), .25); lamp('engrane_luz.png', (1168, 34, 1228, 94), .25)
lamp('select_luz.png', (210, 984, 588, 1100), .12); lamp('apply_luz.png', (994, 984, 1326, 1100), .12)
lamp('estrella_luz.png', (752, 1012, 812, 1072), .2); lamp('logo_luz.png', (112, 14, 470, 152), .30, 1.3, 2, 0, lambda r: (r[..., 1] > r[..., 2] * .9) * (r[..., 1] > .35))
lamp('borde_verde.png', (0, 20, 130, 1130), .10, 1.2, .5, 5); lamp('borde_rosa.png', (1350, 0, 1536, 1140), .14, 1.1, .5, 5, lambda r: (r[..., 0] > r[..., 1] * 1.5))
print({p.name: p.stat().st_size // 1024 for p in OUT.iterdir()})
