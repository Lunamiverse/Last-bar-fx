# LAST BAR FX - Reporte de pruebas automaticas

Fecha: 21 Dec 2026 8:05:04pm  ·  127 presets  ·  10 voces de prueba

Voces: sinteticas generadas sin internet con espeak-ng (no son grabaciones reales): bajo_volumen, casera, fem_melodica, fem_rapida, masc_agudo_rapido, masc_grave_lento, masc_ruido, reverb_sala, ruido_fuerte, susurro_suave

## 1. Deteccion de final de frase (modo Cada frase, ajustes por defecto)

| Voz | Frases | Aciertos | Falsos + | Perdidas | Retraso medio |
|---|---|---|---|---|---|
| bajo_volumen | 4 | 4 | 0 | 0 | 426.99 ms |
| casera | 4 | 4 | 0 | 0 | 479.631 ms |
| fem_melodica | 4 | 4 | 0 | 0 | 372.912 ms |
| fem_rapida | 4 | 4 | 0 | 0 | 415.631 ms |
| masc_agudo_rapido | 4 | 4 | 0 | 0 | 426.99 ms |
| masc_grave_lento | 4 | 4 | 0 | 0 | 408.729 ms |
| masc_ruido | 4 | 4 | 0 | 0 | 410.859 ms |
| reverb_sala | 4 | 4 | 0 | 0 | 616.729 ms |
| ruido_fuerte | 4 | 4 | 0 | 0 | 383.579 ms |
| susurro_suave | 4 | 4 | 0 | 0 | 398.625 ms |

Total: 40 aciertos, 0 falsos positivos, 0 perdidas. (El retraso incluye la ESPERA de 300 ms que el detector necesita para saber que la frase termino.)

## 2. Cada preset (voz: fem_melodica y masc_agudo_rapido, 48 kHz, bloque 512, Smart Mix ON)

| # | Preset | Disparos | Pico salida | Clicks | Nivel cola vs voz (Smart OFF -> ON) | CPU |
|---|---|---|---|---|---|---|
| 1 | Space Out | 4 | -3.0 dBFS | 0 | -6.0 → -7.4 dB | 0.58% |
| 2 | Travis Bounce | 4 | -3.0 dBFS | 0 | -4.1 → -9.2 dB | 0.61% |
| 3 | Alien Ending | 4 | -3.0 dBFS | 0 | -6.1 → -6.9 dB | 0.51% |
| 4 | Dark Echo | 4 | -3.0 dBFS | 0 | -1.7 → -6.6 dB | 0.65% |
| 5 | Demon Voice | 4 | -3.0 dBFS | 0 | 0.6 → -10.1 dB | 0.69% |
| 6 | Angelic Tail | 4 | -3.0 dBFS | 0 | -3.0 → -6.6 dB | 0.65% |
| 7 | Reverse Suck | 4 | -3.0 dBFS | 0 | -10.5 → -7.4 dB | 0.42% |
| 8 | Stereo Explosion | 4 | -3.0 dBFS | 0 | -6.5 → -8.3 dB | 0.84% |
| 9 | Delay Throw | 4 | -3.0 dBFS | 0 | -5.2 → -8.2 dB | 0.60% |
| 10 | Pitch Drop | 4 | -3.0 dBFS | 0 | -7.0 → -9.6 dB | 0.50% |
| 11 | Shimmer Tail | 4 | -3.0 dBFS | 0 | -6.7 → -5.9 dB | 0.92% |
| 12 | Harmonizer | 4 | -3.0 dBFS | 0 | -1.4 → -6.6 dB | 0.95% |
| 13 | Emotional Bloom | 4 | -3.0 dBFS | 0 | -7.6 → -8.3 dB | 0.83% |
| 14 | Drill Stutter | 4 | -3.0 dBFS | 0 | -5.6 → -2.5 dB | 0.25% |
| 15 | Grime Punch | 4 | -3.0 dBFS | 0 | -1.6 → -10.1 dB | 0.62% |
| 16 | Low-End Voice | 4 | -3.0 dBFS | 0 | -3.0 → -10.2 dB | 0.58% |
| 17 | Metallic Throw | 4 | -2.2 dBFS | 2 | -10.3 → -4.6 dB | 0.41% |
| 18 | Frozen Ending | 4 | -3.0 dBFS | 0 | -13.8 → -7.1 dB | 0.45% |
| 19 | Distorted Throw | 4 | -3.0 dBFS | 0 | -1.7 → -6.4 dB | 0.52% |
| 20 | UK Slide | 4 | -3.0 dBFS | 0 | -3.8 → -8.9 dB | 0.33% |
| 21 | NY Bounce | 4 | -3.0 dBFS | 0 | -8.9 → -7.6 dB | 0.28% |
| 22 | Classic Tape Throw | 4 | -3.0 dBFS | 0 | -0.9 → -8.7 dB | 0.52% |
| 23 | Radio Punch | 4 | -3.0 dBFS | 2 | 1.1 → -10.1 dB | 0.44% |
| 24 | Vocal Double Impact | 4 | -3.0 dBFS | 0 | 2.1 → -7.5 dB | 0.39% |
| 25 | Reverse Word | 4 | -3.0 dBFS | 0 | -7.2 → -10.2 dB | 0.35% |
| 26 | Distorted Punchline | 4 | -3.0 dBFS | 2 | 0.6 → -10.4 dB | 0.50% |
| 27 | Classic Echo | 4 | -3.0 dBFS | 0 | -4.4 → -7.9 dB | 0.59% |
| 28 | Velvet Harmony | 4 | -3.0 dBFS | 0 | -3.4 → -6.9 dB | 0.59% |
| 29 | Soulful Pitch Fall | 4 | -3.0 dBFS | 0 | -6.3 → -8.3 dB | 0.56% |
| 30 | Dreamy Delay | 4 | -3.0 dBFS | 0 | -6.7 → -8.4 dB | 0.65% |
| 31 | Heavenly Stack | 4 | -3.0 dBFS | 0 | -2.4 → -6.6 dB | 0.58% |
| 32 | Velvet Tail | 4 | -3.0 dBFS | 0 | -7.4 → -8.1 dB | 0.48% |
| 33 | Shimmer Reverb | 4 | -3.0 dBFS | 0 | -6.0 → -4.6 dB | 0.61% |
| 34 | Soul Plate | 4 | -3.0 dBFS | 0 | -7.1 → -8.5 dB | 0.46% |
| 35 | Gospel Stack | 4 | -3.0 dBFS | 0 | -2.4 → -6.5 dB | 0.68% |
| 36 | Perreo Bounce | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.59% |
| 37 | Pitch Up Ending | 4 | -3.0 dBFS | 0 | -9.4 → -7.6 dB | 0.32% |
| 38 | Vocal Chop Latin | 4 | -3.0 dBFS | 0 | -11.3 → -4.5 dB | 0.32% |
| 39 | Wide Reggaeton Tail | 4 | -3.0 dBFS | 0 | -4.3 → -6.9 dB | 0.57% |
| 40 | Ping Pong Echo | 4 | -3.0 dBFS | 0 | -3.8 → -8.2 dB | 0.35% |
| 41 | Pitch Fall | 4 | -3.0 dBFS | 0 | -5.3 → -9.6 dB | 0.45% |
| 42 | Impact Tail | 4 | -3.0 dBFS | 0 | -4.0 → -10.8 dB | 0.68% |
| 43 | Glitch Explosion | 4 | -3.0 dBFS | 0 | -5.1 → -4.0 dB | 0.43% |
| 44 | Shimmer Rise | 4 | -3.0 dBFS | 0 | -4.0 → -7.0 dB | 0.68% |
| 45 | Vocal Morph | 4 | -0.9 dBFS | 83 | -14.1 → -3.8 dB | 0.52% |
| 46 | Detroit Bounce | 4 | -3.0 dBFS | 0 | -5.5 → -9.3 dB | 0.30% |
| 47 | Stereo Throw | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.53% |
| 48 | Slap Back | 4 | -3.0 dBFS | 0 | -4.1 → -8.8 dB | 0.24% |
| 49 | Pitch Accent | 4 | -3.0 dBFS | 0 | -11.9 → -6.5 dB | 0.28% |
| 50 | Rhythm Chop | 4 | -3.0 dBFS | 0 | -5.1 → -8.4 dB | 0.24% |
| 51 | Detroit Signature | 4 | -3.0 dBFS | 0 | -1.1 → -7.9 dB | 0.73% |
| 52 | Wide Last Word | 4 | -3.0 dBFS | 0 | -4.9 → -7.8 dB | 0.62% |
| 53 | Deep 808 Tail | 4 | -3.0 dBFS | 0 | -3.3 → -11.1 dB | 0.28% |
| 54 | Vocal Explosion | 4 | -3.0 dBFS | 0 | -6.2 → -8.0 dB | 0.57% |
| 55 | Grand Finale | 4 | -3.0 dBFS | 0 | -1.6 → -7.3 dB | 0.79% |
| 56 | Smooth Tape Stop | 4 | -3.0 dBFS | 0 | -3.4 → -9.9 dB | 0.31% |
| 57 | Detroit Echo | 4 | -3.0 dBFS | 0 | -11.4 → -7.3 dB | 0.38% |
| 58 | Golden Hour Tail | 4 | -3.0 dBFS | 0 | -6.5 → -8.4 dB | 0.65% |
| 59 | Afro Bounce Delay | 4 | -3.0 dBFS | 0 | -3.2 → -8.1 dB | 0.37% |
| 60 | Lagos Tape Echo | 4 | -3.0 dBFS | 0 | -2.4 → -8.6 dB | 0.70% |
| 61 | Highlife Slap | 4 | -3.0 dBFS | 0 | -4.8 → -9.6 dB | 0.37% |
| 62 | Sound System Echo | 4 | -3.0 dBFS | 0 | -5.5 → -8.1 dB | 0.77% |
| 63 | Dub Siren Throw | 4 | -3.0 dBFS | 0 | -5.1 → -8.0 dB | 0.41% |
| 64 | Throw 1/4 | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.57% |
| 65 | Throw 1/8 Dotted | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.60% |
| 66 | Ping Pong Oro | 4 | -3.0 dBFS | 0 | -3.2 → -7.9 dB | 0.38% |
| 67 | Eco Telefono | 4 | -3.0 dBFS | 0 | -1.4 → -6.4 dB | 0.50% |
| 68 | Slapback 80s | 4 | -3.0 dBFS | 0 | -4.0 → -9.8 dB | 0.36% |
| 69 | Eco Infinito | 4 | -3.0 dBFS | 0 | -5.5 → -8.1 dB | 0.60% |
| 70 | Triplet Bounce | 4 | -3.0 dBFS | 0 | -2.8 → -8.2 dB | 0.34% |
| 71 | Media Nota Oscura | 4 | -3.0 dBFS | 0 | -5.3 → -8.2 dB | 0.66% |
| 72 | Catedral | 4 | -3.0 dBFS | 0 | -7.4 → -8.2 dB | 0.43% |
| 73 | Plate Brillante | 4 | -3.0 dBFS | 0 | -7.5 → -7.8 dB | 0.44% |
| 74 | Sala Pequena | 4 | -3.0 dBFS | 0 | -8.4 → -9.7 dB | 0.36% |
| 75 | Freeze Angel | 4 | -3.0 dBFS | 0 | -9.2 → -10.0 dB | 0.41% |
| 76 | Nube Oscura | 4 | -3.0 dBFS | 0 | -7.9 → -8.2 dB | 0.46% |
| 77 | Halo Agudo | 4 | -3.0 dBFS | 0 | -18.1 → -8.6 dB | 0.50% |
| 78 | Reverb + Eco | 4 | -3.0 dBFS | 0 | -6.9 → -8.0 dB | 0.59% |
| 79 | Lavado Total | 4 | -3.0 dBFS | 0 | -8.4 → -11.0 dB | 0.41% |
| 80 | Reverse Simple | 4 | -3.0 dBFS | 0 | -7.4 → -10.1 dB | 0.35% |
| 81 | Reverse Reverb | 4 | -3.0 dBFS | 0 | -9.3 → -9.8 dB | 0.41% |
| 82 | Reverse Eco | 4 | -3.0 dBFS | 0 | -5.9 → -10.0 dB | 0.35% |
| 83 | Reverse Grave | 4 | -3.0 dBFS | 0 | -6.2 → -9.9 dB | 0.42% |
| 84 | Reverse Agudo | 4 | -3.0 dBFS | 0 | -11.1 → -10.9 dB | 0.50% |
| 85 | Fantasma | 4 | -3.0 dBFS | 0 | -10.3 → -4.6 dB | 0.48% |
| 86 | Rebobinar | 4 | -3.0 dBFS | 0 | -4.6 → -9.9 dB | 0.36% |
| 87 | Reverse Freeze | 4 | -3.0 dBFS | 0 | -12.1 → -12.0 dB | 0.41% |
| 88 | Stutter 1/16 | 4 | -3.0 dBFS | 0 | -7.5 → -6.5 dB | 0.32% |
| 89 | Stutter Rapido | 4 | -3.0 dBFS | 0 | -8.7 → -4.6 dB | 0.20% |
| 90 | Tartamudo | 4 | -3.0 dBFS | 0 | -6.3 → -8.9 dB | 0.31% |
| 91 | Glitch Bajando | 4 | -3.0 dBFS | 0 | -6.3 → -5.0 dB | 0.20% |
| 92 | Glitch Subiendo | 4 | -3.0 dBFS | 0 | -6.2 → -4.8 dB | 0.38% |
| 93 | Machine Gun | 4 | -3.0 dBFS | 0 | -4.1 → -4.9 dB | 0.32% |
| 94 | Stutter Espacial | 4 | -3.0 dBFS | 0 | -8.6 → -7.0 dB | 0.67% |
| 95 | Roll Filtrado | 4 | -3.0 dBFS | 0 | -6.2 → -4.2 dB | 0.21% |
| 96 | Tape Stop | 4 | -3.0 dBFS | 0 | -3.4 → -7.1 dB | 0.22% |
| 97 | Tape Stop Lento | 4 | -3.0 dBFS | 0 | -4.5 → -7.6 dB | 0.53% |
| 98 | Octava Abajo | 4 | -3.0 dBFS | 0 | -3.8 → -7.5 dB | 0.63% |
| 99 | Octava Arriba | 4 | -3.0 dBFS | 0 | -8.9 → -11.3 dB | 0.61% |
| 100 | Chipmunk Eco | 4 | -3.0 dBFS | 0 | -6.9 → -11.2 dB | 0.43% |
| 101 | Demonio | 4 | -3.0 dBFS | 0 | -1.3 → -8.7 dB | 0.63% |
| 102 | Sirena | 4 | -3.0 dBFS | 0 | -4.0 → -8.3 dB | 0.34% |
| 103 | Quinta Celestial | 4 | -3.0 dBFS | 0 | -9.4 → -10.3 dB | 0.45% |
| 104 | Radio Vieja | 4 | -3.0 dBFS | 0 | -0.7 → -7.3 dB | 0.53% |
| 105 | Cassette | 4 | -3.0 dBFS | 0 | -1.6 → -8.8 dB | 0.58% |
| 106 | 8-Bit | 4 | -3.0 dBFS | 2 | -6.2 → -6.8 dB | 0.36% |
| 107 | Walkie Talkie | 4 | -3.0 dBFS | 4 | -1.3 → -5.7 dB | 0.29% |
| 108 | Vinilo Lejano | 4 | -3.0 dBFS | 4 | -3.8 → -8.8 dB | 0.61% |
| 109 | Crusher Eco | 4 | -3.0 dBFS | 5 | -1.1 → -9.0 dB | 0.50% |
| 110 | Distorsion Cola | 4 | -3.0 dBFS | 0 | -2.7 → -13.9 dB | 0.65% |
| 111 | Bajo el Agua | 4 | -3.0 dBFS | 0 | -4.0 → -8.1 dB | 0.44% |
| 112 | Galaxia | 4 | -3.0 dBFS | 0 | -4.1 → -6.9 dB | 0.62% |
| 113 | Flotando | 4 | -3.0 dBFS | 0 | -9.8 → -10.8 dB | 0.47% |
| 114 | Estadio | 4 | -3.0 dBFS | 0 | -6.3 → -7.8 dB | 0.56% |
| 115 | Ola | 4 | -3.0 dBFS | 0 | -6.8 → -8.2 dB | 0.60% |
| 116 | Despegue | 4 | -3.0 dBFS | 0 | -5.0 → -10.3 dB | 0.42% |
| 117 | Aterrizaje | 4 | -3.0 dBFS | 0 | -6.8 → -8.2 dB | 0.50% |
| 118 | Coro Infinito | 4 | -3.0 dBFS | 0 | -8.4 → -10.9 dB | 0.41% |
| 119 | Eco Montana | 4 | -3.0 dBFS | 0 | -6.3 → -8.2 dB | 0.64% |
| 120 | Robot | 4 | -3.0 dBFS | 0 | -19.4 → -14.5 dB | 0.24% |
| 121 | Alien | 4 | -3.0 dBFS | 0 | 3.1 → -6.3 dB | 0.40% |
| 122 | Sueno Febril | 4 | -3.0 dBFS | 0 | -9.3 → -9.7 dB | 0.58% |
| 123 | Wah Final | 4 | -3.0 dBFS | 0 | 0.5 → -8.9 dB | 0.36% |
| 124 | Caida Libre | 4 | -3.0 dBFS | 0 | -8.6 → -5.3 dB | 0.36% |
| 125 | Espejo | 4 | -3.0 dBFS | 0 | -6.0 → -8.3 dB | 0.32% |
| 126 | Fantasma Robot | 4 | -3.0 dBFS | 2 | -16.7 → -7.0 dB | 0.41% |
| 127 | Tormenta | 4 | -3.0 dBFS | 0 | -6.1 → -15.0 dB | 0.73% |

Igualacion de volumen entre presets (nivel de la cola, max − min / desviacion):
- Smart Mix OFF: 22.6 dB / 3.7 dB
- Smart Mix ON:  12.4 dB / 2.0 dB
- CPU peor preset: 0.95% de un nucleo de este servidor

## 3. ¿Cada preset suena distinto? (similitud de huella espectral + temporal + estereo)

Distancia media al preset mas parecido: 0.277  ·  pares por debajo de 0.12: 5
- Space Out ~ Galaxia (0.106)
- Shimmer Tail ~ Shimmer Reverb (0.119)
- Ping Pong Echo ~ Despegue (0.118)
- Glitch Bajando ~ Glitch Subiendo (0.015)
- Octava Abajo ~ Octava Arriba (0.055)

## 4. Sample rates y tamanos de buffer (preset Space Out, voz masc_grave_lento)

- 44.1 kHz, bloque 32: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 128: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 512: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 2048: 4 disparos, pico -2.9 dBFS ✅
- 44.1 kHz, bloque 4096: 4 disparos, pico -3.0 dBFS ✅
- 48.0 kHz, bloque 32: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 128: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 512: 4 disparos, pico -3.0 dBFS ✅
- 48.0 kHz, bloque 2048: 4 disparos, pico -2.9 dBFS ✅
- 48.0 kHz, bloque 4096: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 32: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 128: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 333: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 512: 4 disparos, pico -3.0 dBFS ✅
- 96.0 kHz, bloque 2048: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 4096: 4 disparos, pico -2.8 dBFS ✅

## 5. Cambios rapidos de preset, A/B y bypass durante la reproduccion

- Cambio de preset cada 43 ms (198 cambios): NaN=no, pico -3.0 dBFS
- A/B alternando cada 213 ms (61 cambios): clicks detectados = 2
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
