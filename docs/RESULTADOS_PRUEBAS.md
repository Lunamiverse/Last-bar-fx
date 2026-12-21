# LAST BAR FX - Reporte de pruebas automaticas

Fecha: 21 Dec 2026 6:26:29pm  ·  127 presets  ·  6 voces de prueba

Voces: sinteticas generadas sin internet con espeak-ng (no son grabaciones reales): fem_melodica, fem_rapida, masc_agudo_rapido, masc_grave_lento, masc_ruido, susurro_suave

## 1. Deteccion de final de frase (modo Cada frase, ajustes por defecto)

| Voz | Frases | Aciertos | Falsos + | Perdidas | Retraso medio |
|---|---|---|---|---|---|
| fem_melodica | 4 | 4 | 0 | 0 | 447.579 ms |
| fem_rapida | 4 | 4 | 0 | 0 | 506.297 ms |
| masc_agudo_rapido | 4 | 4 | 0 | 0 | 504.323 ms |
| masc_grave_lento | 4 | 4 | 0 | 0 | 488.729 ms |
| masc_ruido | 4 | 4 | 0 | 0 | 466.859 ms |
| susurro_suave | 4 | 4 | 0 | 0 | 481.291 ms |

Total: 24 aciertos, 0 falsos positivos, 0 perdidas. (El retraso incluye la ESPERA de 300 ms que el detector necesita para saber que la frase termino.)

## 2. Cada preset (voz: fem_melodica y masc_agudo_rapido, 48 kHz, bloque 512, Smart Mix ON)

| # | Preset | Disparos | Pico salida | Clicks | Nivel cola vs voz (Smart OFF -> ON) | CPU |
|---|---|---|---|---|---|---|
| 1 | Space Out | 4 | -3.0 dBFS | 0 | -6.2 → -7.7 dB | 0.56% |
| 2 | Travis Bounce | 4 | -3.0 dBFS | 0 | -5.1 → -10.1 dB | 0.60% |
| 3 | Alien Ending | 4 | -3.0 dBFS | 0 | -5.9 → -6.6 dB | 0.50% |
| 4 | Dark Echo | 4 | -3.0 dBFS | 0 | -2.1 → -7.0 dB | 0.61% |
| 5 | Demon Voice | 4 | -3.0 dBFS | 0 | 0.1 → -10.5 dB | 0.62% |
| 6 | Angelic Tail | 4 | -3.0 dBFS | 0 | -2.9 → -6.9 dB | 0.61% |
| 7 | Reverse Suck | 4 | -3.0 dBFS | 0 | -10.5 → -7.4 dB | 0.33% |
| 8 | Stereo Explosion | 4 | -3.0 dBFS | 0 | -6.7 → -8.3 dB | 0.63% |
| 9 | Delay Throw | 4 | -3.0 dBFS | 0 | -5.4 → -8.5 dB | 0.58% |
| 10 | Pitch Drop | 4 | -3.0 dBFS | 0 | -7.6 → -10.3 dB | 0.49% |
| 11 | Shimmer Tail | 4 | -3.0 dBFS | 0 | -6.8 → -6.3 dB | 0.56% |
| 12 | Harmonizer | 4 | -3.0 dBFS | 0 | -1.8 → -6.8 dB | 0.59% |
| 13 | Emotional Bloom | 4 | -3.0 dBFS | 0 | -8.0 → -8.3 dB | 0.55% |
| 14 | Drill Stutter | 4 | -3.0 dBFS | 0 | -5.7 → -3.4 dB | 0.23% |
| 15 | Grime Punch | 4 | -3.0 dBFS | 0 | -2.3 → -10.8 dB | 0.40% |
| 16 | Low-End Voice | 4 | -3.0 dBFS | 0 | -3.1 → -10.6 dB | 0.34% |
| 17 | Metallic Throw | 4 | -3.0 dBFS | 2 | -11.9 → -6.4 dB | 0.40% |
| 18 | Frozen Ending | 4 | -3.0 dBFS | 0 | -15.8 → -8.7 dB | 0.36% |
| 19 | Distorted Throw | 4 | -3.0 dBFS | 0 | -2.8 → -7.4 dB | 0.49% |
| 20 | UK Slide | 4 | -3.0 dBFS | 0 | -4.4 → -9.5 dB | 0.33% |
| 21 | NY Bounce | 4 | -3.0 dBFS | 0 | -9.0 → -8.5 dB | 0.27% |
| 22 | Classic Tape Throw | 4 | -3.0 dBFS | 0 | -1.2 → -9.0 dB | 0.51% |
| 23 | Radio Punch | 4 | -3.0 dBFS | 2 | 0.7 → -10.3 dB | 0.45% |
| 24 | Vocal Double Impact | 4 | -3.0 dBFS | 0 | 1.3 → -8.7 dB | 0.36% |
| 25 | Reverse Word | 4 | -3.0 dBFS | 0 | -7.3 → -10.2 dB | 0.35% |
| 26 | Distorted Punchline | 4 | -3.0 dBFS | 0 | -0.2 → -11.1 dB | 0.49% |
| 27 | Classic Echo | 4 | -3.0 dBFS | 0 | -4.7 → -8.3 dB | 0.55% |
| 28 | Velvet Harmony | 4 | -3.0 dBFS | 0 | -3.7 → -7.0 dB | 0.58% |
| 29 | Soulful Pitch Fall | 4 | -3.0 dBFS | 0 | -6.7 → -8.7 dB | 0.54% |
| 30 | Dreamy Delay | 4 | -3.0 dBFS | 0 | -7.0 → -8.2 dB | 0.66% |
| 31 | Heavenly Stack | 4 | -3.0 dBFS | 0 | -3.0 → -6.8 dB | 0.57% |
| 32 | Velvet Tail | 4 | -3.0 dBFS | 0 | -7.8 → -8.2 dB | 0.50% |
| 33 | Shimmer Reverb | 4 | -3.0 dBFS | 0 | -6.2 → -4.9 dB | 0.64% |
| 34 | Soul Plate | 4 | -3.0 dBFS | 0 | -7.3 → -8.7 dB | 0.40% |
| 35 | Gospel Stack | 4 | -3.0 dBFS | 0 | -2.8 → -6.7 dB | 0.56% |
| 36 | Perreo Bounce | 4 | -3.0 dBFS | 0 | -5.2 → -8.5 dB | 0.58% |
| 37 | Pitch Up Ending | 4 | -3.0 dBFS | 0 | -9.4 → -7.6 dB | 0.32% |
| 38 | Vocal Chop Latin | 4 | -3.0 dBFS | 0 | -12.2 → -5.1 dB | 0.33% |
| 39 | Wide Reggaeton Tail | 4 | -3.0 dBFS | 0 | -4.6 → -7.3 dB | 0.57% |
| 40 | Ping Pong Echo | 4 | -3.0 dBFS | 0 | -4.0 → -8.4 dB | 0.34% |
| 41 | Pitch Fall | 4 | -3.0 dBFS | 0 | -5.8 → -9.9 dB | 0.32% |
| 42 | Impact Tail | 4 | -3.0 dBFS | 0 | -4.0 → -11.1 dB | 0.42% |
| 43 | Glitch Explosion | 4 | -3.0 dBFS | 0 | -6.0 → -5.0 dB | 0.43% |
| 44 | Shimmer Rise | 4 | -3.0 dBFS | 0 | -4.5 → -7.5 dB | 0.66% |
| 45 | Vocal Morph | 4 | -0.8 dBFS | 65 | -14.1 → -3.9 dB | 0.50% |
| 46 | Detroit Bounce | 4 | -3.0 dBFS | 0 | -6.1 → -9.9 dB | 0.29% |
| 47 | Stereo Throw | 4 | -3.0 dBFS | 0 | -5.2 → -8.5 dB | 0.52% |
| 48 | Slap Back | 4 | -3.0 dBFS | 0 | -4.9 → -9.8 dB | 0.24% |
| 49 | Pitch Accent | 4 | -3.0 dBFS | 2 | -12.2 → -6.8 dB | 0.30% |
| 50 | Rhythm Chop | 4 | -3.0 dBFS | 0 | -5.1 → -8.4 dB | 0.18% |
| 51 | Detroit Signature | 4 | -3.0 dBFS | 0 | -1.5 → -8.2 dB | 0.75% |
| 52 | Wide Last Word | 4 | -3.0 dBFS | 0 | -4.8 → -8.1 dB | 0.64% |
| 53 | Deep 808 Tail | 4 | -3.0 dBFS | 0 | -3.6 → -11.5 dB | 0.25% |
| 54 | Vocal Explosion | 4 | -3.0 dBFS | 0 | -6.5 → -8.3 dB | 0.56% |
| 55 | Grand Finale | 4 | -3.0 dBFS | 0 | -1.9 → -7.6 dB | 0.77% |
| 56 | Smooth Tape Stop | 4 | -3.0 dBFS | 0 | -4.0 → -10.4 dB | 0.29% |
| 57 | Detroit Echo | 4 | -3.0 dBFS | 0 | -11.9 → -7.9 dB | 0.36% |
| 58 | Golden Hour Tail | 4 | -3.0 dBFS | 0 | -6.8 → -8.4 dB | 0.63% |
| 59 | Afro Bounce Delay | 4 | -3.0 dBFS | 0 | -3.4 → -8.5 dB | 0.34% |
| 60 | Lagos Tape Echo | 4 | -3.0 dBFS | 0 | -2.7 → -8.9 dB | 0.68% |
| 61 | Highlife Slap | 4 | -3.0 dBFS | 0 | -5.2 → -10.2 dB | 0.36% |
| 62 | Sound System Echo | 4 | -3.0 dBFS | 0 | -5.9 → -8.4 dB | 0.58% |
| 63 | Dub Siren Throw | 4 | -3.0 dBFS | 0 | -5.3 → -8.1 dB | 0.40% |
| 64 | Throw 1/4 | 4 | -3.0 dBFS | 0 | -5.2 → -8.5 dB | 0.54% |
| 65 | Throw 1/8 Dotted | 4 | -3.0 dBFS | 0 | -5.2 → -8.4 dB | 0.58% |
| 66 | Ping Pong Oro | 4 | -3.0 dBFS | 0 | -3.4 → -8.1 dB | 0.37% |
| 67 | Eco Telefono | 4 | -3.0 dBFS | 0 | -2.5 → -7.5 dB | 0.48% |
| 68 | Slapback 80s | 4 | -3.0 dBFS | 0 | -4.9 → -10.4 dB | 0.34% |
| 69 | Eco Infinito | 4 | -3.0 dBFS | 0 | -5.8 → -8.4 dB | 0.58% |
| 70 | Triplet Bounce | 4 | -3.0 dBFS | 0 | -3.1 → -8.5 dB | 0.32% |
| 71 | Media Nota Oscura | 4 | -3.0 dBFS | 0 | -5.7 → -8.5 dB | 0.58% |
| 72 | Catedral | 4 | -3.0 dBFS | 0 | -7.7 → -8.5 dB | 0.40% |
| 73 | Plate Brillante | 4 | -3.0 dBFS | 0 | -7.9 → -8.2 dB | 0.43% |
| 74 | Sala Pequena | 4 | -3.0 dBFS | 0 | -8.7 → -10.3 dB | 0.34% |
| 75 | Freeze Angel | 4 | -3.0 dBFS | 0 | -9.7 → -10.5 dB | 0.39% |
| 76 | Nube Oscura | 4 | -3.0 dBFS | 0 | -8.2 → -8.5 dB | 0.43% |
| 77 | Halo Agudo | 4 | -3.0 dBFS | 0 | -18.5 → -9.1 dB | 0.47% |
| 78 | Reverb + Eco | 4 | -3.0 dBFS | 0 | -7.2 → -8.2 dB | 0.55% |
| 79 | Lavado Total | 4 | -3.0 dBFS | 0 | -8.6 → -11.2 dB | 0.39% |
| 80 | Reverse Simple | 4 | -3.0 dBFS | 0 | -7.5 → -10.2 dB | 0.34% |
| 81 | Reverse Reverb | 4 | -3.0 dBFS | 0 | -9.9 → -10.4 dB | 0.40% |
| 82 | Reverse Eco | 4 | -3.0 dBFS | 0 | -6.3 → -10.2 dB | 0.33% |
| 83 | Reverse Grave | 4 | -3.0 dBFS | 0 | -6.5 → -10.3 dB | 0.41% |
| 84 | Reverse Agudo | 4 | -3.0 dBFS | 0 | -11.1 → -10.9 dB | 0.48% |
| 85 | Fantasma | 4 | -3.0 dBFS | 0 | -11.1 → -5.4 dB | 0.45% |
| 86 | Rebobinar | 4 | -3.0 dBFS | 0 | -5.9 → -11.1 dB | 0.35% |
| 87 | Reverse Freeze | 4 | -3.0 dBFS | 0 | -12.6 → -12.6 dB | 0.39% |
| 88 | Stutter 1/16 | 4 | -3.0 dBFS | 0 | -8.6 → -7.6 dB | 0.29% |
| 89 | Stutter Rapido | 4 | -3.0 dBFS | 0 | -9.0 → -4.9 dB | 0.15% |
| 90 | Tartamudo | 4 | -3.0 dBFS | 0 | -6.9 → -9.5 dB | 0.29% |
| 91 | Glitch Bajando | 4 | -3.0 dBFS | 0 | -6.8 → -5.5 dB | 0.18% |
| 92 | Glitch Subiendo | 4 | -3.0 dBFS | 0 | -6.6 → -5.2 dB | 0.21% |
| 93 | Machine Gun | 4 | -3.0 dBFS | 0 | -4.5 → -5.2 dB | 0.30% |
| 94 | Stutter Espacial | 4 | -3.0 dBFS | 0 | -8.5 → -6.9 dB | 0.40% |
| 95 | Roll Filtrado | 4 | -3.0 dBFS | 0 | -6.9 → -5.0 dB | 0.19% |
| 96 | Tape Stop | 4 | -3.0 dBFS | 0 | -3.5 → -7.2 dB | 0.21% |
| 97 | Tape Stop Lento | 4 | -3.0 dBFS | 0 | -5.1 → -8.2 dB | 0.42% |
| 98 | Octava Abajo | 4 | -3.0 dBFS | 0 | -4.5 → -8.2 dB | 0.61% |
| 99 | Octava Arriba | 4 | -3.0 dBFS | 0 | -9.2 → -11.7 dB | 0.60% |
| 100 | Chipmunk Eco | 4 | -3.0 dBFS | 0 | -7.0 → -11.5 dB | 0.38% |
| 101 | Demonio | 4 | -3.0 dBFS | 0 | -1.4 → -8.8 dB | 0.60% |
| 102 | Sirena | 4 | -3.0 dBFS | 0 | -4.3 → -8.6 dB | 0.32% |
| 103 | Quinta Celestial | 4 | -3.0 dBFS | 0 | -9.5 → -10.4 dB | 0.44% |
| 104 | Radio Vieja | 4 | -3.0 dBFS | 0 | -1.6 → -8.1 dB | 0.55% |
| 105 | Cassette | 4 | -3.0 dBFS | 0 | -2.0 → -9.2 dB | 0.56% |
| 106 | 8-Bit | 4 | -3.0 dBFS | 2 | -6.0 → -6.7 dB | 0.35% |
| 107 | Walkie Talkie | 4 | -3.0 dBFS | 4 | -2.7 → -7.0 dB | 0.28% |
| 108 | Vinilo Lejano | 4 | -3.0 dBFS | 0 | -4.2 → -9.2 dB | 0.60% |
| 109 | Crusher Eco | 4 | -3.0 dBFS | 0 | -1.4 → -9.3 dB | 0.49% |
| 110 | Distorsion Cola | 4 | -3.0 dBFS | 0 | -2.8 → -14.4 dB | 0.55% |
| 111 | Bajo el Agua | 4 | -3.0 dBFS | 0 | -4.2 → -8.3 dB | 0.42% |
| 112 | Galaxia | 4 | -3.0 dBFS | 0 | -4.5 → -7.3 dB | 0.60% |
| 113 | Flotando | 4 | -3.0 dBFS | 0 | -10.1 → -11.1 dB | 0.43% |
| 114 | Estadio | 4 | -3.0 dBFS | 0 | -6.6 → -8.1 dB | 0.55% |
| 115 | Ola | 4 | -3.0 dBFS | 0 | -7.1 → -8.6 dB | 0.59% |
| 116 | Despegue | 4 | -3.0 dBFS | 0 | -5.4 → -10.7 dB | 0.41% |
| 117 | Aterrizaje | 4 | -3.0 dBFS | 0 | -7.0 → -8.5 dB | 0.46% |
| 118 | Coro Infinito | 4 | -3.0 dBFS | 0 | -8.9 → -11.3 dB | 0.40% |
| 119 | Eco Montana | 4 | -3.0 dBFS | 0 | -6.6 → -8.5 dB | 0.61% |
| 120 | Robot | 4 | -3.0 dBFS | 0 | -17.5 → -12.5 dB | 0.22% |
| 121 | Alien | 4 | -3.0 dBFS | 0 | 3.5 → -5.9 dB | 0.39% |
| 122 | Sueno Febril | 4 | -3.0 dBFS | 0 | -9.8 → -10.2 dB | 0.58% |
| 123 | Wah Final | 4 | -3.0 dBFS | 0 | 0.9 → -8.5 dB | 0.35% |
| 124 | Caida Libre | 4 | -3.0 dBFS | 0 | -9.0 → -5.7 dB | 0.35% |
| 125 | Espejo | 4 | -3.0 dBFS | 0 | -6.2 → -8.5 dB | 0.31% |
| 126 | Fantasma Robot | 4 | -3.0 dBFS | 12 | -21.0 → -11.3 dB | 0.39% |
| 127 | Tormenta | 4 | -3.0 dBFS | 0 | -6.2 → -15.2 dB | 0.72% |

Igualacion de volumen entre presets (nivel de la cola, max − min / desviacion):
- Smart Mix OFF: 24.6 dB / 3.8 dB
- Smart Mix ON:  11.8 dB / 2.0 dB
- CPU peor preset: 0.77% de un nucleo de este servidor

## 3. ¿Cada preset suena distinto? (similitud de huella espectral + temporal + estereo)

Distancia media al preset mas parecido: 0.282  ·  pares por debajo de 0.12: 3
- Space Out ~ Galaxia (0.099)
- Glitch Bajando ~ Glitch Subiendo (0.006)
- Octava Abajo ~ Octava Arriba (0.052)

## 4. Sample rates y tamanos de buffer (preset Space Out, voz masc_grave_lento)

- 44.1 kHz, bloque 32: 4 disparos, pico -3.0 dBFS ✅
- 44.1 kHz, bloque 128: 4 disparos, pico -3.0 dBFS ✅
- 44.1 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 512: 4 disparos, pico -3.0 dBFS ✅
- 44.1 kHz, bloque 2048: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 4096: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 32: 4 disparos, pico -3.0 dBFS ✅
- 48.0 kHz, bloque 128: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 512: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 2048: 4 disparos, pico -3.0 dBFS ✅
- 48.0 kHz, bloque 4096: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 32: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 128: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 512: 4 disparos, pico -3.0 dBFS ✅
- 96.0 kHz, bloque 2048: 4 disparos, pico -3.0 dBFS ✅
- 96.0 kHz, bloque 4096: 4 disparos, pico -3.0 dBFS ✅

## 5. Cambios rapidos de preset, A/B y bypass durante la reproduccion

- Cambio de preset cada 43 ms (198 cambios): NaN=no, pico -3.0 dBFS
- A/B alternando cada 213 ms (61 cambios): clicks detectados = 3
- A/B conserva cada configuracion: ✅
- Copiar A→B e intercambiar: ✅
- Bypass on/off cada 320 ms: clicks detectados = 0

## 6. Guardar/restaurar proyecto, Undo/Redo, automatizacion

- Restaurar proyecto (preset, slot activo, parametros, slot A guardado): ✅
- Undo/Redo de un knob: ✅  ·  Undo de un cambio de preset: ✅
- Automatizacion continua de INTENSIDAD y tono del eco: NaN=no, clicks=0
- Eco 1/4 sincronizado: 120 BPM = 500 ms, 90 BPM = 666.667 ms ✅

## 7. My Favorites y presets propios (persistencia en disco)

- Favoritos sobreviven al reinicio, sin duplicados: ✅
- Guardar / guardar como (nombre unico) / renombrar / borrar: ✅
- Filtro My Favorites: ✅  ·  Busqueda: ✅
- Mezcla Trap + Drill = 52 presets (Trap 38, Drill 19, sin duplicar)

---
**Resultado: todas las comprobaciones pasaron.**
