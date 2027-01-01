#!/usr/bin/env python3
"""Resume la foto del plugin sobre amarillo como un dibujo de letras en los avisos de la compilacion:
Y = se ve el fondo del programa, . = negro, o = cualquier otro color. Las esquinas de la silueta deben salir Y.
Uso: python3 foto.py foto.bmp <nombre>      (BMP de 24 o 32 bits; sin dependencias)"""
import struct, sys
d = open(sys.argv[1], 'rb').read()
off, w, h, bpp = *struct.unpack_from('<I', d, 10), *struct.unpack_from('<ii', d, 18), struct.unpack_from('<H', d, 28)[0]
up, h, n = h > 0, abs(h), bpp // 8; row = (w * n + 3) // 4 * 4; cols, rows = 76, 40
def kind(x, y):
    b, g, r = d[off + (h - 1 - y if up else y) * row + x * n:][:3]
    return 'Y' if min(r, g) > 180 and b < 130 else '.' if max(r, g, b) < 26 else 'o'
m = [''.join(kind(int((c + .5) * w / cols), int((r + .5) * h / rows)) for c in range(cols)) for r in range(rows)]
print('\n'.join(m)); print('::notice title=Foto %s (%dx%d)::%s' % (sys.argv[2], w, h, '%0A'.join(m)))
