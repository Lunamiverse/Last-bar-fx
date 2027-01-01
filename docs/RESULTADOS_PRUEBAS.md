# INSANE - Reporte de pruebas automaticas

Fecha: 1 Jan 2027 11:41:38pm  ·  143 presets  ·  10 voces de prueba

Voces: sinteticas generadas sin internet con espeak-ng (no son grabaciones reales): bajo_volumen, casera, fem_melodica, fem_rapida, masc_agudo_rapido, masc_grave_lento, masc_ruido, reverb_sala, ruido_fuerte, susurro_suave

## 1. Deteccion de final de frase (modo Cada frase, ajustes por defecto)

| Voz | Frases | Aciertos | Falsos + | Perdidas | Retraso medio |
|---|---|---|---|---|---|
| bajo_volumen | 4 | 4 | 0 | 0 | 426.99 ms |
| casera | 4 | 4 | 0 | 0 | 484.964 ms |
| fem_melodica | 4 | 4 | 0 | 0 | 372.912 ms |
| fem_rapida | 4 | 4 | 0 | 0 | 415.631 ms |
| masc_agudo_rapido | 4 | 4 | 0 | 0 | 426.99 ms |
| masc_grave_lento | 4 | 4 | 0 | 0 | 408.729 ms |
| masc_ruido | 4 | 4 | 0 | 0 | 408.193 ms |
| reverb_sala | 4 | 4 | 0 | 0 | 616.729 ms |
| ruido_fuerte | 4 | 4 | 0 | 0 | 383.579 ms |
| susurro_suave | 4 | 4 | 0 | 0 | 398.625 ms |

Total: 40 aciertos, 0 falsos positivos, 0 perdidas. (El retraso incluye la ESPERA de 300 ms que el detector necesita para saber que la frase termino.)

## 2. Cada preset (voz: fem_melodica y masc_agudo_rapido, 48 kHz, bloque 512, Smart Mix ON)

| # | Preset | Disparos | Pico salida | Clicks | Nivel cola vs voz (Smart OFF -> ON) | CPU |
|---|---|---|---|---|---|---|
| 1 | Space Out | 4 | -3.0 dBFS | 0 | -6.2 → -7.5 dB | 0.76% |
| 2 | Travis Bounce | 4 | -3.0 dBFS | 0 | -4.1 → -9.2 dB | 0.86% |
| 3 | Alien Ending | 4 | -3.0 dBFS | 0 | -6.1 → -6.9 dB | 0.66% |
| 4 | Dark Echo | 4 | -3.0 dBFS | 0 | -1.7 → -6.6 dB | 0.86% |
| 5 | Demon Voice | 4 | -3.0 dBFS | 0 | 0.6 → -10.1 dB | 0.89% |
| 6 | Angelic Tail | 4 | -3.0 dBFS | 0 | -3.1 → -6.7 dB | 0.86% |
| 7 | Reverse Suck | 4 | -3.0 dBFS | 0 | -10.5 → -7.4 dB | 0.47% |
| 8 | Stereo Explosion | 4 | -3.0 dBFS | 0 | -6.5 → -8.3 dB | 0.86% |
| 9 | Delay Throw | 4 | -3.0 dBFS | 0 | -5.2 → -8.2 dB | 0.81% |
| 10 | Pitch Drop | 4 | -3.0 dBFS | 0 | -7.0 → -9.6 dB | 0.67% |
| 11 | Shimmer Tail | 4 | -3.0 dBFS | 0 | -6.8 → -6.0 dB | 0.80% |
| 12 | Harmonizer | 4 | -3.0 dBFS | 0 | -1.4 → -6.6 dB | 0.80% |
| 13 | Emotional Bloom | 4 | -3.0 dBFS | 0 | -7.6 → -8.3 dB | 0.72% |
| 14 | Drill Stutter | 4 | -3.0 dBFS | 0 | -5.6 → -2.5 dB | 0.33% |
| 15 | Grime Punch | 4 | -3.0 dBFS | 0 | -1.6 → -10.1 dB | 0.57% |
| 16 | Low-End Voice | 4 | -3.0 dBFS | 0 | -3.0 → -10.2 dB | 0.50% |
| 17 | Metallic Throw | 4 | -1.9 dBFS | 2 | -10.3 → -4.6 dB | 0.57% |
| 18 | Frozen Ending | 4 | -3.0 dBFS | 0 | -14.0 → -7.2 dB | 0.51% |
| 19 | Distorted Throw | 4 | -3.0 dBFS | 0 | -1.8 → -6.4 dB | 0.70% |
| 20 | UK Slide | 4 | -3.0 dBFS | 0 | -3.8 → -8.9 dB | 0.45% |
| 21 | NY Bounce | 4 | -3.0 dBFS | 0 | -8.9 → -7.6 dB | 0.38% |
| 22 | Classic Tape Throw | 4 | -3.0 dBFS | 0 | -0.9 → -8.7 dB | 0.73% |
| 23 | Radio Punch | 4 | -3.0 dBFS | 2 | 1.1 → -10.1 dB | 0.63% |
| 24 | Vocal Double Impact | 4 | -3.0 dBFS | 0 | 2.1 → -7.5 dB | 0.51% |
| 25 | Reverse Word | 4 | -3.0 dBFS | 0 | -7.2 → -10.2 dB | 0.48% |
| 26 | Distorted Punchline | 4 | -3.0 dBFS | 2 | 0.6 → -10.4 dB | 0.69% |
| 27 | Classic Echo | 4 | -3.0 dBFS | 0 | -4.4 → -7.9 dB | 0.76% |
| 28 | Velvet Harmony | 4 | -3.0 dBFS | 0 | -3.4 → -6.9 dB | 0.81% |
| 29 | Soulful Pitch Fall | 4 | -3.0 dBFS | 0 | -6.3 → -8.3 dB | 0.76% |
| 30 | Dreamy Delay | 4 | -3.0 dBFS | 0 | -6.7 → -8.3 dB | 0.88% |
| 31 | Heavenly Stack | 4 | -3.0 dBFS | 0 | -2.4 → -6.6 dB | 0.76% |
| 32 | Velvet Tail | 4 | -3.0 dBFS | 0 | -7.5 → -8.2 dB | 0.66% |
| 33 | Shimmer Reverb | 4 | -3.0 dBFS | 0 | -6.0 → -4.6 dB | 0.82% |
| 34 | Soul Plate | 4 | -3.0 dBFS | 0 | -7.1 → -8.5 dB | 0.57% |
| 35 | Gospel Stack | 4 | -3.0 dBFS | 0 | -2.4 → -6.5 dB | 0.82% |
| 36 | Perreo Bounce | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.81% |
| 37 | Pitch Up Ending | 4 | -3.0 dBFS | 0 | -9.4 → -7.6 dB | 0.45% |
| 38 | Vocal Chop Latin | 4 | -3.0 dBFS | 0 | -11.3 → -4.5 dB | 0.44% |
| 39 | Wide Reggaeton Tail | 4 | -3.0 dBFS | 0 | -4.3 → -6.9 dB | 0.78% |
| 40 | Ping Pong Echo | 4 | -3.0 dBFS | 0 | -3.8 → -8.2 dB | 0.48% |
| 41 | Pitch Fall | 4 | -3.0 dBFS | 0 | -5.3 → -9.6 dB | 0.44% |
| 42 | Impact Tail | 4 | -3.0 dBFS | 0 | -4.0 → -10.8 dB | 0.59% |
| 43 | Glitch Explosion | 4 | -3.0 dBFS | 0 | -5.1 → -4.0 dB | 0.60% |
| 44 | Shimmer Rise | 4 | -3.0 dBFS | 0 | -3.9 → -7.0 dB | 0.93% |
| 45 | Vocal Morph | 4 | -0.9 dBFS | 79 | -14.1 → -3.8 dB | 0.72% |
| 46 | Detroit Bounce | 4 | -3.0 dBFS | 0 | -5.5 → -9.3 dB | 0.42% |
| 47 | Stereo Throw | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.72% |
| 48 | Slap Back | 4 | -3.0 dBFS | 0 | -4.1 → -8.8 dB | 0.32% |
| 49 | Pitch Accent | 4 | -3.0 dBFS | 0 | -11.9 → -6.5 dB | 0.37% |
| 50 | Rhythm Chop | 4 | -3.0 dBFS | 0 | -5.1 → -8.4 dB | 0.27% |
| 51 | Detroit Signature | 4 | -3.0 dBFS | 0 | -1.1 → -7.9 dB | 1.02% |
| 52 | Wide Last Word | 4 | -3.0 dBFS | 0 | -4.8 → -7.8 dB | 0.84% |
| 53 | Deep 808 Tail | 4 | -3.0 dBFS | 0 | -3.3 → -11.1 dB | 0.36% |
| 54 | Vocal Explosion | 4 | -3.0 dBFS | 0 | -6.3 → -8.1 dB | 0.78% |
| 55 | Grand Finale | 4 | -3.0 dBFS | 0 | -1.6 → -7.2 dB | 1.08% |
| 56 | Smooth Tape Stop | 4 | -3.0 dBFS | 0 | -3.4 → -9.9 dB | 0.43% |
| 57 | Detroit Echo | 4 | -3.0 dBFS | 0 | -11.4 → -7.3 dB | 0.53% |
| 58 | Golden Hour Tail | 4 | -3.0 dBFS | 0 | -6.5 → -8.4 dB | 0.87% |
| 59 | Afro Bounce Delay | 4 | -3.0 dBFS | 0 | -3.2 → -8.1 dB | 0.48% |
| 60 | Lagos Tape Echo | 4 | -3.0 dBFS | 0 | -2.4 → -8.6 dB | 0.96% |
| 61 | Highlife Slap | 4 | -3.0 dBFS | 0 | -4.8 → -9.6 dB | 0.51% |
| 62 | Sound System Echo | 4 | -3.0 dBFS | 0 | -5.5 → -8.1 dB | 0.82% |
| 63 | Dub Siren Throw | 4 | -3.0 dBFS | 0 | -5.1 → -8.0 dB | 0.56% |
| 64 | Throw 1/4 | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.76% |
| 65 | Throw 1/8 Dotted | 4 | -3.0 dBFS | 0 | -4.9 → -8.2 dB | 0.82% |
| 66 | Ping Pong Oro | 4 | -3.0 dBFS | 0 | -3.2 → -7.9 dB | 0.53% |
| 67 | Eco Telefono | 4 | -3.0 dBFS | 0 | -1.4 → -6.4 dB | 0.69% |
| 68 | Slapback 80s | 4 | -3.0 dBFS | 0 | -4.0 → -9.8 dB | 0.48% |
| 69 | Eco Infinito | 4 | -3.0 dBFS | 0 | -5.5 → -8.1 dB | 0.80% |
| 70 | Triplet Bounce | 4 | -3.0 dBFS | 0 | -2.8 → -8.2 dB | 0.46% |
| 71 | Media Nota Oscura | 4 | -3.0 dBFS | 0 | -5.3 → -8.3 dB | 0.81% |
| 72 | Catedral | 4 | -3.0 dBFS | 0 | -7.4 → -8.2 dB | 0.55% |
| 73 | Plate Brillante | 4 | -3.0 dBFS | 0 | -7.7 → -8.0 dB | 0.60% |
| 74 | Sala Pequena | 4 | -3.0 dBFS | 0 | -8.4 → -9.7 dB | 0.46% |
| 75 | Freeze Angel | 4 | -3.0 dBFS | 0 | -9.3 → -10.1 dB | 0.55% |
| 76 | Nube Oscura | 4 | -3.0 dBFS | 0 | -7.9 → -8.2 dB | 0.59% |
| 77 | Halo Agudo | 4 | -3.0 dBFS | 0 | -18.1 → -8.6 dB | 0.67% |
| 78 | Reverb + Eco | 4 | -3.0 dBFS | 0 | -7.0 → -8.1 dB | 0.75% |
| 79 | Lavado Total | 4 | -3.0 dBFS | 0 | -8.1 → -10.7 dB | 0.56% |
| 80 | Reverse Simple | 4 | -3.0 dBFS | 0 | -7.4 → -10.1 dB | 0.48% |
| 81 | Reverse Reverb | 4 | -3.0 dBFS | 0 | -9.3 → -9.8 dB | 0.55% |
| 82 | Reverse Eco | 4 | -3.0 dBFS | 0 | -5.9 → -10.0 dB | 0.48% |
| 83 | Reverse Grave | 4 | -3.0 dBFS | 0 | -6.2 → -9.9 dB | 0.58% |
| 84 | Reverse Agudo | 4 | -3.0 dBFS | 0 | -11.1 → -10.9 dB | 0.67% |
| 85 | Fantasma | 4 | -3.0 dBFS | 0 | -10.3 → -4.6 dB | 0.59% |
| 86 | Rebobinar | 4 | -3.0 dBFS | 0 | -4.6 → -9.9 dB | 0.50% |
| 87 | Reverse Freeze | 4 | -3.0 dBFS | 0 | -11.9 → -11.9 dB | 0.56% |
| 88 | Stutter 1/16 | 4 | -3.0 dBFS | 0 | -7.5 → -6.5 dB | 0.42% |
| 89 | Stutter Rapido | 4 | -3.0 dBFS | 0 | -8.7 → -4.6 dB | 0.23% |
| 90 | Tartamudo | 4 | -3.0 dBFS | 0 | -6.3 → -8.9 dB | 0.41% |
| 91 | Glitch Bajando | 4 | -3.0 dBFS | 0 | -6.3 → -5.0 dB | 0.26% |
| 92 | Glitch Subiendo | 4 | -3.0 dBFS | 0 | -6.2 → -4.8 dB | 0.30% |
| 93 | Machine Gun | 4 | -3.0 dBFS | 0 | -4.1 → -4.9 dB | 0.43% |
| 94 | Stutter Espacial | 4 | -3.0 dBFS | 0 | -8.7 → -7.1 dB | 0.54% |
| 95 | Roll Filtrado | 4 | -3.0 dBFS | 0 | -6.2 → -4.2 dB | 0.27% |
| 96 | Tape Stop | 4 | -3.0 dBFS | 0 | -3.4 → -7.1 dB | 0.30% |
| 97 | Tape Stop Lento | 4 | -3.0 dBFS | 0 | -4.5 → -7.6 dB | 0.58% |
| 98 | Octava Abajo | 4 | -3.0 dBFS | 0 | -3.8 → -7.5 dB | 0.79% |
| 99 | Octava Arriba | 4 | -3.0 dBFS | 0 | -8.9 → -11.3 dB | 0.84% |
| 100 | Chipmunk Eco | 4 | -3.0 dBFS | 0 | -6.9 → -11.2 dB | 0.53% |
| 101 | Demonio | 4 | -3.0 dBFS | 0 | -1.3 → -8.7 dB | 0.83% |
| 102 | Sirena | 4 | -3.0 dBFS | 0 | -4.0 → -8.3 dB | 0.44% |
| 103 | Quinta Celestial | 4 | -3.0 dBFS | 0 | -9.3 → -10.2 dB | 0.61% |
| 104 | Radio Vieja | 4 | -3.0 dBFS | 0 | -0.7 → -7.3 dB | 0.72% |
| 105 | Cassette | 4 | -3.0 dBFS | 0 | -1.6 → -8.8 dB | 0.80% |
| 106 | 8-Bit | 4 | -3.0 dBFS | 2 | -6.2 → -6.8 dB | 0.49% |
| 107 | Walkie Talkie | 4 | -3.0 dBFS | 6 | -1.3 → -5.7 dB | 0.40% |
| 108 | Vinilo Lejano | 4 | -3.0 dBFS | 4 | -3.9 → -8.8 dB | 0.83% |
| 109 | Crusher Eco | 4 | -3.0 dBFS | 5 | -1.1 → -9.0 dB | 0.70% |
| 110 | Distorsion Cola | 4 | -3.0 dBFS | 0 | -2.7 → -13.9 dB | 0.78% |
| 111 | Bajo el Agua | 4 | -3.0 dBFS | 0 | -3.9 → -8.1 dB | 0.60% |
| 112 | Galaxia | 4 | -3.0 dBFS | 0 | -4.3 → -7.1 dB | 0.85% |
| 113 | Flotando | 4 | -3.0 dBFS | 0 | -9.9 → -10.9 dB | 0.56% |
| 114 | Estadio | 4 | -3.0 dBFS | 0 | -6.4 → -7.8 dB | 0.73% |
| 115 | Ola | 4 | -3.0 dBFS | 0 | -6.7 → -8.1 dB | 0.79% |
| 116 | Despegue | 4 | -3.0 dBFS | 0 | -5.0 → -10.3 dB | 0.56% |
| 117 | Aterrizaje | 4 | -3.0 dBFS | 0 | -6.7 → -8.2 dB | 0.64% |
| 118 | Coro Infinito | 4 | -3.0 dBFS | 0 | -8.4 → -10.8 dB | 0.55% |
| 119 | Eco Montana | 4 | -3.0 dBFS | 0 | -6.3 → -8.2 dB | 0.80% |
| 120 | Robot | 4 | -3.0 dBFS | 0 | -19.5 → -14.5 dB | 0.33% |
| 121 | Alien | 4 | -3.0 dBFS | 0 | 3.1 → -6.3 dB | 0.55% |
| 122 | Sueno Febril | 4 | -3.0 dBFS | 0 | -9.3 → -9.7 dB | 0.77% |
| 123 | Wah Final | 4 | -3.0 dBFS | 0 | 0.5 → -8.9 dB | 0.49% |
| 124 | Caida Libre | 4 | -3.0 dBFS | 0 | -8.6 → -5.3 dB | 0.50% |
| 125 | Espejo | 4 | -3.0 dBFS | 0 | -6.0 → -8.3 dB | 0.42% |
| 126 | Fantasma Robot | 4 | -3.0 dBFS | 2 | -16.6 → -6.9 dB | 0.57% |
| 127 | Tormenta | 4 | -3.0 dBFS | 0 | -6.2 → -15.0 dB | 1.01% |
| 128 | Dark Trap Vibes | 4 | -3.0 dBFS | 0 | -7.0 → -8.1 dB | 0.84% |
| 129 | RNB Nights | 4 | -3.0 dBFS | 0 | -5.5 → -7.8 dB | 0.93% |
| 130 | Reggaeton Heat | 4 | -3.0 dBFS | 0 | -1.4 → -8.4 dB | 0.94% |
| 131 | Urban Flow | 4 | -3.0 dBFS | 0 | -0.4 → -9.6 dB | 0.74% |
| 132 | Pop Dream | 4 | -3.0 dBFS | 0 | -7.9 → -9.4 dB | 0.83% |
| 133 | House Pulse | 4 | -3.0 dBFS | 0 | -3.4 → -8.1 dB | 0.82% |
| 134 | Dancefloor Energy | 4 | -3.0 dBFS | 0 | -6.4 → -8.6 dB | 0.62% |
| 135 | Melodic Trap | 4 | -3.0 dBFS | 0 | -4.6 → -7.1 dB | 0.81% |
| 136 | Deep House Dub | 4 | -3.0 dBFS | 0 | -6.9 → -8.3 dB | 0.79% |
| 137 | Piano House Lift | 4 | -3.0 dBFS | 0 | -4.1 → -6.8 dB | 0.85% |
| 138 | Festival Drop | 4 | -3.0 dBFS | 0 | -11.3 → -12.2 dB | 0.61% |
| 139 | Chopped Dancer | 4 | -3.0 dBFS | 0 | -2.9 → -9.3 dB | 0.63% |
| 140 | Neon Circuit | 4 | -3.0 dBFS | 23 | -4.3 → -8.7 dB | 0.98% |
| 141 | Supersaw Choir | 4 | -3.0 dBFS | 0 | -5.5 → -8.9 dB | 0.85% |
| 142 | Acid Sweep | 4 | -3.0 dBFS | 0 | 0.5 → -7.5 dB | 1.01% |
| 143 | Zero Gravity | 4 | -3.0 dBFS | 0 | -8.4 → -9.9 dB | 0.58% |

Igualacion de volumen entre presets (nivel de la cola, max − min / desviacion):
- Smart Mix OFF: 22.6 dB / 3.6 dB
- Smart Mix ON:  12.4 dB / 2.0 dB
- CPU peor preset: 1.08% de un nucleo de este servidor

## 3. ¿Cada preset suena distinto? (similitud de huella espectral + temporal + estereo)

Distancia media al preset mas parecido: 0.275  ·  pares por debajo de 0.12: 5
- Space Out ~ Galaxia (0.098)
- Classic Echo ~ Acid Sweep (0.116)
- Ping Pong Echo ~ Despegue (0.118)
- Glitch Bajando ~ Glitch Subiendo (0.016)
- Octava Abajo ~ Octava Arriba (0.057)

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
- 96.0 kHz, bloque 512: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 2048: 4 disparos, pico -2.9 dBFS ✅
- 96.0 kHz, bloque 4096: 4 disparos, pico -2.9 dBFS ✅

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
- Mezcla Trap + Drill = 54 presets (Trap 40, Drill 19, sin duplicar)

## 9. Linea de tiempo: elegir la parte, efectos en capas, en tiempo exacto

- Voz capturada contra la linea de tiempo (17.3 s): ✅
- Finales de frase marcados solos: 4/4 (marcas: 4)

| Efecto | Nivel vs voz | Pico | Clicks | Posicion |
|---|---|---|---|---|
| EFFECTRIX | 2.5 dB | -0.3 dBFS | 0 | el primer corte del patron es el paso 3 (esperado +250.0 ms, medido +309.8 ms) ✅ |
| STUTTER | -1.6 dB | -3.0 dBFS | 0 | empieza en la parte (+0.5 ms) ✅ |
| RHYTHM FX | -1.3 dB | -3.0 dBFS | 0 | empieza en la parte (+0.4 ms) ✅ |
| PITCH | -1.4 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| FUNKY FILTER | 0.4 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| RISER | -1.5 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| FREEZE | -0.5 dB | -3.0 dBFS | 0 | congela la vocal mas cercana a MOMENT (esperado +135.0 ms, medido +220.3 ms) ✅ |
| ANGEL | -3.0 dB | -3.0 dBFS | 0 | empieza en la parte (+0.1 ms) ✅ |
| SLICE | -5.8 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| ABYSS | -1.7 dB | -2.8 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| TWIN | -5.6 dB | -3.0 dBFS | 0 | empieza en la parte (+7.4 ms) ✅ |
| TRAIL | -6.7 dB | -3.0 dBFS | 0 | primer eco a 1/8 (esperado +250.0 ms, medido +260.3 ms) ✅ |
| TREMOLO | -6.5 dB | -3.0 dBFS | 0 | empieza en la parte (+7.8 ms) ✅ |
| REVERB + TREMOLO | -7.3 dB | -3.0 dBFS | 0 | pre-delay 25 ms (esperado +25.0 ms, medido +70.6 ms) ✅ |
| TIME STRETCH | 2.5 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| DEEP VOX | -0.7 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| CHOP | -1.0 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| HIGH VOX | -1.8 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| HALL | -2.8 dB | -2.8 dBFS | 0 | pre-delay 45 ms (esperado +45.0 ms, medido +101.5 ms) ✅ |
| GATE | -6.9 dB | -3.0 dBFS | 0 | el paso 1 esta abierto; el 2 baja (esperado +125.0 ms, medido +125.1 ms) ✅ |
| PAN | -8.7 dB | -3.0 dBFS | 0 | empieza en la parte (+3.8 ms) ✅ |
| WARP | 1.1 dB | -3.0 dBFS | 0 | empieza en la parte (+0.5 ms) ✅ |
| DEMON | -1.0 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| AURA | -3.1 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| SHIFT | -1.3 dB | -3.0 dBFS | 0 | la primera nota es la original; cambia a 1/8 (esperado +250.0 ms, medido +250.0 ms) ✅ |
| BEND | -5.6 dB | -3.0 dBFS | 0 | dobla el final (esperado +585.0 ms, medido +589.2 ms) ✅ |
| LIFT | -3.0 dB | -3.0 dBFS | 0 | empieza en la parte (+0.9 ms) ✅ |
| HALO | -3.4 dB | -2.3 dBFS | 0 | pre-delay (esperado +60.0 ms, medido +113.0 ms) ✅ |
| SPACE | -4.7 dB | -3.0 dBFS | 0 | empieza en la parte (+0.0 ms) ✅ |
| THROW | -7.3 dB | -3.0 dBFS | 0 | 1a repeticion a 24000 muestras (1/4 a 120 BPM = 24000) ✅ |
| REVERSE | -4.9 dB | -3.0 dBFS | 0 | crece desde 939.8 ms antes de la palabra ✅ |
| TAPE | -0.5 dB | -3.0 dBFS | 0 | frena desde la mitad de la parte (+454.333 ms) ✅ |
| DOUBLER | -9.4 dB | -3.0 dBFS | 0 | empieza en la parte (+19.9 ms) ✅ |
| PHONE | -1.7 dB | -3.0 dBFS | 0 | empieza en la parte (+0.3 ms) ✅ |
| DELAY | -10.9 dB | -3.0 dBFS | 0 | 1a repeticion a 24000 muestras (1/4 a 120 BPM = 24000) ✅ |
| REVERB | -8.1 dB | -3.0 dBFS | 0 | empieza en la parte (+52.9 ms, pre-delay) ✅ |
| REVERSE REVERB | -6.9 dB | -3.0 dBFS | 0 | crece desde 924.1 ms antes de la palabra ✅ |
| CHORUS | -9.7 dB | -3.0 dBFS | 0 | empieza en la parte (+15.7 ms) ✅ |
| HARMONY | -8.7 dB | -3.0 dBFS | 0 | empieza en la parte (+7.2 ms) ✅ |
| EQ | -8.0 dB | -3.0 dBFS | 0 | empieza en la parte (+0.4 ms) ✅ |
| FILTER | -2.8 dB | -3.0 dBFS | 0 | empieza en la parte (+0.5 ms) ✅ |
| DISTORT | -2.8 dB | -3.0 dBFS | 0 | empieza en la parte (+0.1 ms) ✅ |
| GLITCH | -6.8 dB | -3.0 dBFS | 0 | empieza en la parte (+0.3 ms) ✅ |

Efectos mas parecidos entre si:
- SHIFT ~ BEND (0.008)
- PITCH ~ SHIFT (0.010)
- PITCH ~ BEND (0.014)
- REVERSE ~ REVERSE REVERB (0.014)
- WARP ~ BEND (0.022)
- WARP ~ SHIFT (0.022)
- PITCH ~ WARP (0.026)
- BEND ~ EQ (0.038)
- SHIFT ~ EQ (0.039)
- DOUBLER ~ CHORUS (0.039)

- 7 capas en una zona (stutter + phone + reverse + throw + reverb + harmony + otro throw distinto) y un preset de la libreria en otra zona: sin NaN, pico -1.5 dBFS, clicks 0 ✅
- Mismo resultado con bloques de tamano variable (diferencia maxima 0.000000): ✅
- Tijera, borrador, deshacer y rehacer: ✅
- Guardar y reabrir el proyecto: partes, capas y sonido iguales (diferencia maxima 0.00000): ✅
- Al reabrir, FL re-selecciona el programa y lo ajustado NO se pierde: ✅
- Exportar la parte con efectos (DRAG TO DAW): ✅ (11.87 s)

## 10. La zona elegida (tu voz) no se pierde nunca

- rejilla: al abrir esta en FREE ✅
- rejilla: FREE, arrastrar en la franja deja las puntas donde cae el raton (106963 a 169730) ✅
- rejilla: FREE, SELECT BARS sobre la onda deja las puntas donde cae el raton ✅
- rejilla: cambiar de rejilla no mueve lo elegido ✅
- rejilla: 1/1 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/2 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/4 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/8 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/16 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/32 cae en la division (error max 0.00 muestras) ✅
- rejilla: 1/64 cae en la division (error max 0.00 muestras) ✅
- rejilla: de vuelta a FREE, otra vez el punto exacto ✅
- rejilla: VOICE DNA: pista LEAD con un trozo HARMONIES ✅
- rejilla: VOICE DNA se guarda con el proyecto ✅
- rejilla: la onda sigue al audio procesado (94 bloques) ✅
- rejilla: todos los generos de la biblioteca tienen presets  ✅
- rejilla: SAVE CHAIN la guarda y la ensena en la lista ✅
- rejilla: LOAD devuelve efectos, orden, perillas y curva ✅
- rejilla: la busqueda la encuentra ✅
- rejilla: la cadena propia se puede borrar ✅
- Cambiar de pestana / efecto (8 veces) no suelta la zona elegida: ✅
- Deshacer y rehacer no la sueltan: ✅
- Cerrar y volver a abrir la ventana del plugin: sigue elegida: ✅
- Sesion larga (3000 refrescos con play/stop y cambios de pestana): sigue elegida: ✅
- Zoom con + / -: acerca hasta 50 ms y la vista no se deshaga sola: ✅
- Trackpad sin teclas: dos dedos arriba/abajo = zoom, de lado = moverse: ✅
- 120 cambios rapidos en dos zonas mientras se preparan: suena el ULTIMO ajuste (diferencia 0.000000): ✅
- Guardar y abrir el proyecto: mismos ids de zona y la misma zona elegida: ✅
- Al abrir, la voz de las zonas vuelve a la linea de tiempo; moverla no la deja muda (pico -25.2 dB): ✅
- Audio de una zona que falta en el proyecto: la zona NO se borra, se marca ERROR ("falta el audio de esta zona"), las demas suenan: ✅
- BPM: sigue a FL (140), MANUAL a proposito gana (92), se guarda con el proyecto y vuelve a FL: ✅

## Flexibilidad: cadenas en paralelo y dry/wet
- Abrir 3 ramas sin efectos activos no cambia la voz ✅
- Dos ramas iguales suenan igual que una (no sube el volumen) ✅
- PITCH en una rama y voz limpia en otra: suma exacta (-191 dB de diferencia) ✅
- En paralelo suena distinto que en serie (-4.5 dB) ✅
- Un efecto en serie despues del bloque procesa las dos ramas ✅
- El orden entre ramas distintas no cambia nada ✅
- El nivel de cada rama manda de verdad (rama a 0 = -6 dB con 2 ramas) ✅
- Sin clicks en los bordes de los bloques ni entre efectos en serie (peor: -62 dB, fx:delay fx:hall) ✅
- DRY/WET en 0% = voz intacta ✅
- DRY/WET en 50% = mitad y mitad exactas ✅

## Flexibilidad: azar con semilla y variaciones
- La misma semilla da exactamente el mismo audio ✅
- Otra semilla da otra cosa ✅
- Intensidad 0% no cambia nada ✅
- Mas intensidad = mas cambio (10%: 0.028, 50%: 0.128, 100%: 0.248) ✅
- Lo que tiene candado no se mueve nunca (99 semillas) ✅
- Poner un candado no altera lo que les toca a las demas perillas ✅
- 129 resultados al azar (todos los efectos, 100%): ninguno mudo, disparado, roto o sin cambio ✅
- 6 variaciones distintas; el original queda igual, y cada una se repite con su semilla ✅
- Variar un solo efecto deja los demas intactos ✅
- Variar solo las curvas no mueve ninguna perilla ✅

## Flexibilidad: seleccion multiple
- Tramos sueltos a la vez, sin ajustarlos a nada ✅
- Invertir ✅
- Invertir dos veces vuelve al inicio, muestra por muestra ✅
- Mover todo junto conserva largos y huecos, aunque choque con el borde ✅
- Quitar uno solo con otro clic ✅
- Dos tramos seguidos siguen siendo dos (cada uno puede llevar sus efectos) ✅
- Estirar uno sobre otro los une ✅
- Guardar y abrir ✅

## Flexibilidad: zonas, historial, macros y escucha previa (plugin completo)
- Un efecto sobre 2 tramos sueltos, en su posicion exacta ✅
- Cada tramo con su propia cadena ✅
- Guardar y recuperar una seleccion con nombre ✅
- Mover varias zonas juntas, al valor exacto ✅
- Deshacer devuelve exactamente el mismo audio ✅
- Copiar y pegar conserva cadenas y distancias ✅
- Lo pegado procesa la voz que hay en el sitio nuevo ✅
- Un solo deshacer quita todo lo pegado ✅
- Cortar una zona reparte su curva entre las dos mitades (error maximo 0.2%) ✅
- El historial dice lo que paso de verdad, sin pasos vacios: | REVERB on 2 zones | REVERB > PITCH  +1 | PITCH PITCH +7 st > +12 st | DELAY FEEDBACK 45% > 90% | DELAY bypassed ✅
- Saltar a cualquier paso y volver da el mismo audio ✅
- Quitar un cambio viejo conserva los de despues ✅
- Y eso tambien se puede deshacer ✅
- Deshacer todo = la voz original, bit por bit ✅
- Rehacer todo ✅
- Un macro mueve 3 parametros de 2 efectos, uno de ellos al reves ✅
- Y cambia el audio (-9.4 dB) ✅
- La curva del macro se respeta ✅
- Deshacer un macro devuelve todo ✅
- Al reordenar la cadena, el macro sigue a su efecto ✅
- Al quitar un efecto, el macro suelta sus parametros ✅
- A/B: en DRY se oye la voz limpia exacta mientras FL sigue sonando ✅
- El cambio de A a B no hace click (-60 dB) ✅
- Escuchar una variacion sin aplicarla, con FL sonando ✅
- Lo que solo se esta escuchando nunca se exporta ✅
- Al cerrar la escucha vuelve lo aplicado ✅
- Escuchar no toca ni la zona ni el historial ✅
- PLAY del plugin: cambiar de variacion y de A/B en marcha, sin click (-82 dB) ✅
- Guardar y abrir el proyecto: ramas, dry/wet, candados y macros iguales ✅
- Selecciones guardadas iguales ✅
- Variaciones favoritas iguales ✅
- El historial no repite el audio en cada paso (guardar un paso: 0.17 ms) ✅

## Flexibilidad: valores exactos y atajos
- "-7 st" ✅
- "1.2k" = 1200 Hz ✅
- "1/16" ✅
- "-3,5 dB" (coma) ✅
- Texto sin sentido no cambia nada ✅
- Todo lo que muestra una perilla se puede escribir de vuelta (916 valores) ✅
- Cambiar un atajo, avisar del choque, guardar y abrir ✅

## Flexibilidad: el panel (cada boton, contra el motor)
- GENERATE crea 6 y no toca la zona ✅
- Tocar una la pone a sonar ✅
- Todavia no aplica nada ✅
- USE THIS ONE la aplica ✅
- Deshacer la quita ✅
- La guardada con estrella se puede volver a escuchar ✅
- Escribir la misma semilla repite el resultado; EFFECT solo cambia el efecto encendido ✅
- DRY / FX ✅
- Cerrar el panel siempre vuelve a FX ✅
- Macro: asignar, escribir el rango exacto y moverlo ✅
- Macro arrastrado a 0 = -5 st ✅
- Cambiar su curva ✅
- Historial: ir al principio y volver al final ✅
- El historial tiene cada paso (7) ✅
- Copiar y pegar en el cursor, con macros ✅
- Invertir ✅
- Recuperar el marcador ✅
- Duplicar justo despues ✅
- Borrar los efectos elegidos ✅

## Pantalla flexible: varios tramos, atajos, panel y diseno
- INSANE parpadea a veces: 32 en 10 minutos, a ratos distintos ✅
- nunca mas de 2 bajones por segundo, vuelve suave y casi siempre esta quieto ✅
- Cmd + arrastrar tres veces (dos en la onda, una en la franja): tres tramos sueltos, sin rejilla ✅
- APPLY FX pone el efecto en los tres, cada uno con su zona ✅
- suena en los tres y lo de en medio queda identico ✅
- una perilla ajusta los tres a la vez y no toca otra zona igual ✅
- un solo deshacer para los tres ✅
- Cmd + clic dentro de un tramo lo quita ✅
- otra seleccion, otra cadena: PITCH solo en dos de los tres ✅
- invertir la seleccion ✅
- invertir otra vez vuelve a la misma ✅
- arrastrar el borde cambia solo ese tramo ✅
- M guarda la seleccion ✅
- Esc suelta todo ✅
- el marcador la recupera ✅
- copiar efectos ✅
- pegar en otro sitio crea los dos, con su distancia ✅
- deshacer los quita ✅
- duplicar deja la copia justo despues ✅
- borrar quita la zona elegida ✅
- 0 apaga el efecto ✅
- 0 otra vez, identico ✅
- R cambia la zona al azar ✅
- y se deshace identico ✅
- D: voz limpia ✅
- D otra vez: con efectos ✅
- con rejilla 1/1, Cmd + clic elige compases no seguidos ✅
- V abre VARIATIONS donde estaba la curva ✅
- y V la devuelve ✅
- KEYS: pulsar una tecla nueva ✅
- G ahora es DRY ✅
- GRID se quedo sin tecla y Esc no le pone ninguna ✅
- RESET: G vuelve a ser la rejilla ✅
- una cadena guardada trae sus macros, y mueven las perillas de la zona nueva ✅
- REVERSE REVERB se ve al abrir, al lado de REVERB ✅
- la flecha avisa: +13 efectos mas ✅
- el diseno normal es el de siempre, al pixel ✅
- la onda sigue encendida con el tamano nuevo ✅
- arrastrar el borde de la onda: una fila de efectos y la onda crece ✅
- en una fila siguen estando todos los efectos ✅
- otra vez: solo onda ✅
- arrastrar el borde de la curva: llega a todo el ancho ✅
- nada se encima ✅
- FLEX tambien crece ✅
- la biblioteca abre sobre el diseno normal ✅
- y al cerrarla vuelve el tuyo ✅
- pedir las dos filas: la curva cede lo justo ✅
- volver al normal deja todo como estaba ✅
- un diseno guardado se recupera ✅
- y se puede borrar ✅
- un ajuste danado no rompe la pantalla ✅

---
**Resultado: todas las comprobaciones pasaron.**
