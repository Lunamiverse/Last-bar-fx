#!/usr/bin/env python3
"""Convierte la maqueta de chaddy (maqueta.png) en las piezas del plugin INSANE.

  carcasa.jpg     la maqueta sin las partes vivas (onda, linea de tiempo, arcos, pantallita, textos)
  *_luz.png       piezas de luz sueltas para los estados encendido / raton encima / latido
  casilla_*.png   marco de casilla encendido y apagado, vacios (salen de las casillas de la maqueta)

Coordenadas en pixeles de la maqueta (1229 x 1280), que es tambien el lienzo base del editor.
Uso: python3 build_art.py <carpeta de salida>      (numpy, opencv-python-headless, scipy)
"""
import sys, cv2, numpy as np
from pathlib import Path
from scipy import ndimage as ndi

HERE = Path(__file__).parent
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else HERE / '../../Resources/insane'); OUT.mkdir(parents=True, exist_ok=True)
src = cv2.imread(str(HERE / 'maqueta.png')).astype(np.float32) / 255      # BGR
H, W = src.shape[:2]
rng = np.random.default_rng(4)
blur = lambda a, s: cv2.GaussianBlur(a, (0, 0), s)

TILES = [(126,660,253,764), (277,660,391,763), (415,660,531,763), (554,660,667,763), (693,660,799,763), (821,660,924,763), (948,660,1047,763)]
KNOBS = [(231, 890), (454, 890), (674, 890)]

def rrect(x0, y0, x1, y1, r, feather=0):
    m = np.zeros((H, W), np.uint8); r = int(r)
    cv2.rectangle(m, (x0 + r, y0), (x1 - r, y1), 255, -1); cv2.rectangle(m, (x0, y0 + r), (x1, y1 - r), 255, -1)
    for c in ((x0 + r, y0 + r), (x1 - r, y0 + r), (x0 + r, y1 - r), (x1 - r, y1 - r)): cv2.circle(m, c, r, 255, -1)
    m = m.astype(np.float32) / 255
    return blur(m, feather) if feather else m

def membrane(img, mask, decay=0.0, it=500):
    """Rellena mask con una membrana suave tensada desde el borde (Laplace con caida)."""
    out = img.copy(); m = mask > .5
    ys, xs = np.where(m); p = 6
    y0, y1, x0, x1 = max(0, ys.min() - p), min(H, ys.max() + p), max(0, xs.min() - p), min(W, xs.max() + p)
    a, mm = blur(img, 1.6)[y0:y1, x0:x1].copy(), m[y0:y1, x0:x1]
    for k in (8, 4, 2, 1):                                            # de grueso a fino
        sz = (max(4, (x1 - x0) // k), max(4, (y1 - y0) // k))
        kn = cv2.resize((~mm).astype(np.float32), sz, interpolation=cv2.INTER_AREA)
        sa = cv2.resize(a * (~mm)[..., None], sz, interpolation=cv2.INTER_AREA) / np.maximum(kn, 1e-3)[..., None]
        free = kn < .5
        cur = sa * 0 if k == 8 else cv2.resize(prev, sz, interpolation=cv2.INTER_LINEAR)
        cur = np.where(free[..., None], cur, sa)
        d = 1 - decay * k * k
        for _ in range(it):
            n = (np.roll(cur, 1, 0) + np.roll(cur, -1, 0) + np.roll(cur, 1, 1) + np.roll(cur, -1, 1)) * .25
            cur = np.where(free[..., None], n * d, sa)
        prev = cur
    out[y0:y1, x0:x1][mm] = prev[mm]
    return out

def grain(shape, amt): return (rng.standard_normal(shape).astype(np.float32) * amt)[..., None]

plate = src.copy()
def fill(mask, decay=0.0, noise=.006, it=500, feather=1.2):
    global plate
    f = membrane(plate, mask, decay, it)
    f = np.clip(f + grain((H, W), noise), 0, 1)
    a = blur(mask.astype(np.float32), feather)[..., None]; a = np.maximum(a, mask[..., None] * 1.0) if feather < 1 else a
    plate = plate * (1 - a) + f * a

# 0) la etiqueta BARS pisaba el filo entre la onda y la linea de tiempo: se cierra el filo
b0, b1 = plate[462:496, 285:315].mean(1, keepdims=True), plate[462:496, 745:775].mean(1, keepdims=True)
t = np.linspace(0, 1, 430)[None, :, None]; q = b0 * (1 - t) + b1 * t + rng.standard_normal((34, 430, 1)) * .005
e = np.clip(np.minimum(np.arange(430), np.arange(430)[::-1]) / 24, 0, 1)[None, :, None]
plate[462:496, 315:745] = plate[462:496, 315:745] * (1 - e) + q * e

# 1) pantalla de la onda: queda el vidrio con la luz del borde
scr = rrect(107, 170, 1066, 462, 34)
scr[300:346, 97:112] = 1; scr[160:180, 480:720] = 1; scr[250:430, 1060:1074] = 1; scr[440:467, 180:1030] = 1   # donde la onda tocaba el borde
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
fill(scr, decay=.00022, noise=.004, feather=3)
plate[163:470, 98:1076] *= (1 - .10 * (.5 + .5 * np.cos(yy[163:470, 98:1076] * np.pi * 2 / 3)))[..., None] * scr[163:470, 98:1076][..., None] + (1 - scr[163:470, 98:1076][..., None])

# 2) linea de tiempo: marco intacto, dentro vacio; la etiqueta BARS se mueve, asi que su borde se cierra
# el resplandor verde de la seleccion tambien pisaba el filo inferior
b0, b1 = plate[590:616, 320:345].mean(1, keepdims=True), plate[590:616, 705:730].mean(1, keepdims=True)
t = np.linspace(0, 1, 360)[None, :, None]; q = b0 * (1 - t) + b1 * t + rng.standard_normal((26, 360, 1)) * .006
e = np.clip(np.minimum(np.arange(360), np.arange(360)[::-1]) / 14, 0, 1)[None, :, None]
plate[590:616, 345:705] = plate[590:616, 345:705] * (1 - e) + q * e
strip = rrect(112, 481, 1046, 594, 12); strip[594:598, 390:665] = 1
fill(strip, decay=.0009, noise=.005, feather=2.5)

# 3) letrero de estado + led
fill(rrect(476, 92, 652, 131, 10), noise=.004, feather=2)

# 4) casilla REVERB apagada: marco de la casilla EQ + sus olas y su nombre
x0, y0, x1, y1 = TILES[0]
on0 = src[y0 - 26:y1 + 26, x0 - 26:x1 + 26].copy()
on0[:25, :75] = on0[:25, ::-1][:, :75]                                 # sin la punta de las letras FX
def light(region, floor=.10, gain=1.25):
    """Separa la luz de un fondo casi negro: color puro + alfa."""
    L = region.max(-1); a = np.clip((L - floor) / (1 - floor) * gain, 0, 1)
    return region / np.maximum(L, 1e-3)[..., None], a
eqx0, _, eqx1, _ = TILES[2]
off = src[660 - 14:763 + 14, eqx0 - 14:eqx1 + 14].copy()
inner = np.zeros(off.shape[:2], np.float32); inner[24:108, 26:118] = 1
base = cv2.inpaint((off * 255).astype(np.uint8), (inner * 255).astype(np.uint8), 5, cv2.INPAINT_TELEA).astype(np.float32) / 255
bi = blur(inner, 2)[..., None]; base = base * bi * .8 + off * (1 - bi)
fill(rrect(x0 - 24, y0 - 20, x1 + 20, y1 + 22, 20), decay=.002, noise=.006, feather=5)
bw = x1 - x0 + 28
blank_off = cv2.resize(base, (bw, 131), interpolation=cv2.INTER_CUBIC)[:, :]
ty = y0 - 14; tx = x0 - 14
a = np.zeros(blank_off.shape[:2], np.float32); a[5:-5, 5:-5] = 1; a = blur(a, 2.5)[..., None]
plate[ty:ty + 131, tx:tx + bw] = plate[ty:ty + 131, tx:tx + bw] * (1 - a) + blank_off * a
ic = np.zeros((H, W), np.float32); ic[674:724, 156:222] = 1; ic[733:754, 154:224] = 1; ic = blur(ic, 2)
hue, al = light(src, .42, 1.5)
plate = plate * (1 - (al * ic)[..., None] * .92) + src * np.array([.55, .86, .62]) * (al * ic)[..., None] * .92

# 5) perillas: fuera arcos y marca; el cuerpo fotografico se queda
for i, (cx, cy) in enumerate(KNOBS):
    d = np.hypot(xx - cx, yy - cy); ang = np.degrees(np.arctan2(xx - cx, -(yy - cy)))
    ring = ((d > 56.5) & (d < 92) & (np.abs(ang) < 128)).astype(np.float32)
    ring[(yy > 934)] = 0
    fill(ring, decay=.004, noise=.006, feather=2.0)
    tick = ((np.abs(xx - cx) < 5) & (yy > cy - 47) & (yy < cy - 26)).astype(np.float32)
    fill(tick, noise=.004, feather=1.2)
# la primera perilla tenia una segunda raya suelta
fill(((np.abs(xx - 209) < 9) & (np.abs(yy - 862) < 9)).astype(np.float32), noise=.004, feather=1.2)

# 6) pantallita
fill(rrect(784, 830, 1040, 976, 12), decay=.004, noise=.004, feather=2)

# 7) las casillas se dibujan en vivo (caben todos los efectos): aqui solo queda el vidrio del panel
with_tiles = plate.copy()
fill(rrect(108, 651, 1058, 771, 14), decay=.0008, noise=.006, feather=3)

sharp = cv2.resize(np.clip(plate, 0, 1), (W * 2, H * 2), interpolation=cv2.INTER_CUBIC)
def enhance(a):
    a = a + .55 * (a - blur(a, 1.6)) + .25 * (a - blur(a, 5))
    lum = a.max(-1, keepdims=True)
    return np.clip(a + rng.standard_normal(a.shape[:2])[..., None] * (.006 + .010 * np.clip(lum, 0, .5)), 0, 1)
cv2.imwrite(str(OUT / 'carcasa.jpg'), (enhance(sharp) * 255).astype(np.uint8)[:1216 * 2], [cv2.IMWRITE_JPEG_QUALITY, 88])

# ---- casillas encendidas ----
def hollow(t, x0, y0, x1, y1, decay, feather=3):
    """Vacia el interior de una casilla dejando que la luz del marco caiga suave hacia dentro."""
    global H, W
    h0, w0 = H, W; H, W = t.shape[:2]
    m = rrect(x0, y0, x1, y1, 10); f = membrane(t, m, decay); H, W = h0, w0
    f = f + rng.standard_normal(t.shape[:2])[..., None] * .004
    a = blur(m, feather)[..., None]; return t * (1 - a) + np.clip(f, 0, 1) * a
def on_tile(i):
    X0, Y0, X1, Y1 = TILES[i]; w, h = X1 - X0, Y1 - Y0
    g = on0.copy()
    if i:                                                             # marco encendido sin olas ni nombre
        g = hollow(g, 38, 38, g.shape[1] - 38, g.shape[0] - 33, .004)
        mid = g.shape[1] // 2; cut = (x1 - x0 - w)                      # se acorta por el centro: las esquinas no se deforman
        L, R = g[:, :mid - cut // 2], g[:, mid + cut - cut // 2:]; k = 10
        ramp = np.linspace(0, 1, 2 * k)[None, :, None]
        seam = g[:, mid - cut // 2 - k:mid - cut // 2 + k] * (1 - ramp) + g[:, mid + cut - cut // 2 - k:mid + cut - cut // 2 + k] * ramp
        g = np.concatenate([L[:, :-k], seam, R[:, k:]], 1)
        if h + 52 != g.shape[0]: g = cv2.resize(g, (g.shape[1], h + 52), interpolation=cv2.INTER_CUBIC)
    blank = g.copy()
    if i:
        t = src[Y0 - 26:Y1 + 26, X0 - 26:X1 + 26]
        m = np.zeros(t.shape[:2], np.float32); m[32:-32, 34:-34] = 1; m[32 + 70:-28, 30:-30] = 1; m = blur(m, 3)
        _, al = light(t, .30, 1.45); al = (al * m)[..., None]
        halo = blur(al[..., 0], 5)[..., None] * .55
        g = g + halo * np.array([.05, .75, .15]) * (1 - g)
        lime = np.array([.45, 1.0, .72]) if i != 2 else np.array([.40, 1, .66])
        g = g * (1 - al) + lime * al
    return blank, g
def feather_rgba(t, lit=True):
    a = np.zeros(t.shape[:2], np.float32); a[9:-9, 9:-9] = 1; a = blur(a, 4)
    if lit:                                                           # fuera del marco solo queda el resplandor verde
        body = np.zeros(t.shape[:2], np.float32); body[24:-24, 24:-24] = 1; body = blur(body, 1.5)
        g = np.clip(t[..., 1] - np.maximum(t[..., 0], t[..., 2]) * .9, 0, 1); g[:20, :60] *= np.linspace(0, 1, 20)[:, None]**3
        a = np.maximum(body, np.clip(blur(g, 2) * 1.7, 0, 1) * a)
        o = (1 - body)[..., None]; t = t * (1 - o) + np.dstack([t[..., 1] * .05, np.maximum(t[..., 1], .5), t[..., 1] * .22]) * o
    big = cv2.resize(np.clip(t, 0, 1), None, fx=2, fy=2, interpolation=cv2.INTER_CUBIC); big = np.clip(big + .5 * (big - blur(big, 1.6)), 0, 1)
    return np.dstack([big, np.clip(cv2.resize(a, None, fx=2, fy=2), 0, 1)])
def sheet(items, name):
    w = sum(t.shape[1] for t in items); h = max(t.shape[0] for t in items)
    s = np.zeros((h, w, 4), np.float32); x = 0
    for t in items: s[:t.shape[0], x:x + t.shape[1]] = t; x += t.shape[1]
    cv2.imwrite(str(OUT / name), (s * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
# un marco encendido y uno apagado, vacios: el plugin los estira por el centro para cada efecto
def off_blank(i):
    X0, Y0, X1, Y1 = TILES[i]; t = with_tiles[Y0 - 26:Y1 + 26, X0 - 26:X1 + 26].copy()
    return hollow(t, 34, 34, t.shape[1] - 34, t.shape[0] - 34, .006, 2)
sheet([feather_rgba(on_tile(2)[0])], 'casilla_on.png')
sheet([feather_rgba(off_blank(3), False)], 'casilla_off.png')

# ---- silueta: todo lo que queda fuera del aparato es transparente ----
# Puntos a ojo sobre el canto, y cada tramo se pega solo al borde real de la foto (camino de minimo coste).
PTS = np.array([(23,160),(27,135),(42,100),(75,66),(120,45),(180,28),(250,20),(340,20),(400,23),(440,32),(480,50),(530,66),(600,70),(680,70),(760,62),(800,45),(860,25),(920,14),(990,11),(1060,14),(1110,25),(1150,45),(1180,75),(1200,110),(1210,160),(1213,300),(1214,500),(1216,700),(1217,900),(1213,1000),(1203,1080),(1195,1130),(1175,1165),(1140,1190),(1100,1202),(1040,1204),(950,1197),(850,1186),(700,1178),(550,1181),(430,1190),(330,1202),(240,1206),(180,1203),(140,1190),(100,1165),(65,1120),(42,1060),(25,1000),(14,930),(12,850),(14,760),(18,680),(22,600),(23,500),(23,400),(22,280)], np.float32)
def silhouette():
    from scipy.interpolate import splprep, splev
    c = np.vstack([PTS, PTS[:1]]); tck, _ = splprep(c.T, s=0, per=1)
    n = 1800; x, y = splev(np.linspace(0, 1, n, endpoint=False), tck); dx, dy = splev(np.linspace(0, 1, n, endpoint=False), tck, der=1)
    L = np.hypot(dx, dy); nx, ny = dy / L, -dx / L                       # normal hacia fuera (recorrido horario)
    lum = blur(np.sqrt(src.max(-1)), 1.0); off = np.arange(-11, 11.01, .5)
    X = (x[:, None] + nx[:, None] * off).astype(np.float32); Y = (y[:, None] + ny[:, None] * off).astype(np.float32)
    prof = cv2.remap(lum, X, Y, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
    edge = prof - np.roll(prof, -4, 1); edge[:, -4:] = 0                  # cae la luz al salir
    cost = -np.clip(edge, 0, .5) * 4 + .012 * np.abs(off)
    D = cost.copy(); B = np.zeros(D.shape, int); K = 1
    for i in range(1, n):
        o = np.stack([np.roll(D[i - 1], k) + .05 * abs(k) for k in range(-K, K + 1)]); o[:, :1] += 9; o[:, -1:] += 9
        B[i] = o.argmin(0) - K; D[i] = cost[i] + o.min(0)
    j = int(D[-1].argmin()); js = np.zeros(n, int)
    for i in range(n - 1, -1, -1): js[i] = j; j = int(np.clip(j - B[i][j], 0, len(off) - 1))
    d = ndi.gaussian_filter1d(ndi.median_filter(off[js], 15, mode='wrap') + 0.1, 5, mode='wrap')
    return np.stack([x + nx * d, y + ny * d], 1)
cont = silhouette()
m = np.zeros((H * 4, W * 4), np.uint8); cv2.fillPoly(m, [np.round(cont * 4 * 8).astype(np.int32)], 255, cv2.LINE_AA, 3)
m = cv2.resize(m, (W * 2, H * 2), interpolation=cv2.INTER_AREA)
cv2.imwrite(str(OUT / 'silueta.png'), m[:1216 * 2], [cv2.IMWRITE_PNG_COMPRESSION, 9])
print('silueta', cont.min(0), cont.max(0))
# ---- luces sueltas (alfa = luz) ----
def light_png(name, box, floor=.16, gain=1.5, scale=2, soft=0, keep=None):
    X0, Y0, X1, Y1 = box; r = src[Y0:Y1, X0:X1]
    c, a = light(r, floor, gain)
    if keep is not None: a = a * keep(r)
    e = np.ones_like(a); k = 6; e[:k] *= np.linspace(0, 1, k)[:, None]; e[-k:] *= np.linspace(1, 0, k)[:, None]; e[:, :k] *= np.linspace(0, 1, k)[None]; e[:, -k:] *= np.linspace(1, 0, k)[None]
    a = a * e
    if soft: a = blur(a, soft); c = blur(c * a[..., None], soft) / np.maximum(blur(a, soft), 1e-3)[..., None]
    a = a * (cv2.resize(m, (W, H), interpolation=cv2.INTER_AREA)[Y0:Y1, X0:X1] / 255.0)      # nada de luz fuera del aparato
    o = np.dstack([np.clip(c, 0, 1), np.clip(a, 0, 1)]).astype(np.float32)
    o = cv2.resize(o, None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA if scale < 1 else cv2.INTER_CUBIC)
    cv2.imwrite(str(OUT / name), (np.clip(o, 0, 1) * 255).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
light_png('barras_luz.png', (852, 84, 914, 140), .25)
light_png('engrane_luz.png', (932, 84, 990, 140), .25)
light_png('select_luz.png', (180, 1050, 484, 1170), .12)
light_png('apply_luz.png', (780, 1050, 1066, 1170), .12)
light_png('estrella_luz.png', (604, 1084, 654, 1136), .2)
light_png('logo_luz.png', (104, 36, 412, 168), .30, 1.3, 2, 0, lambda r: (r[..., 1] > r[..., 2] * .9) * (r[..., 1] > .35))
light_png('borde_verde.png', (0, 20, 120, 1210), .10, 1.2, .5, 5)
light_png('borde_rosa.png', (1060, 0, 1229, 1210), .14, 1.1, .5, 5, lambda r: (r[..., 0] > r[..., 1] * 1.5))
print({p.name: p.stat().st_size // 1024 for p in OUT.iterdir()})
