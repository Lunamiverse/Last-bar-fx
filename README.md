# LAST BAR FX

Plugin de efectos para el **final de las frases vocales**: detecta cuándo termina una frase y le pone un efecto artístico a la última palabra (reverb gigante, throw de eco, reverse, stutter, pitch, armonías…). Hecho para FL Studio, fácil y ADHD friendly: eliges un preset, ajustas INTENSIDAD y listo.

Formatos: **VST3** (Mac y Windows) y **AU** (Mac). Sin inteligencia artificial, sin machine learning y sin internet: todo es DSP clásico que corre dentro del plugin.

![Pantalla principal](docs/01-ui-principal.png)

## Qué hace hoy (fase 1)

- **Detección automática del final de frase** por energía de la voz, con umbral adaptativo: mide el ruido de fondo de la pista y funciona con ruido de habitación, reverb grabada o voces bajas. Va en la pista del mixer que tiene solo la voz. Modos: cada frase, cada 2, cada 4, final de verso, o solo MIDI/botón (DISPARAR o una nota MIDI disparan al final de la palabra actual).
- **127 presets de fábrica** organizados en **Genre DNA**: Trap, Melodic Trap, Drill, UK Drill, NY Drill, Hip-Hop, Boom Bap, R&B, Alternative R&B, Soul, Reggaetón, Latin Trap, Dembow, Pop, Hyperpop, Afrobeats, Dancehall, Afrobeat, Experimental y **Detroit FX**.
- **Navegador**: Todos / My Favorites / Recientes / Mis presets, búsqueda, filtro por posición (First / Middle / Last), por tipo de efecto, por género, y mezcla de 2 géneros sin duplicados.
- **Presets propios**: guardar, guardar como, renombrar, duplicar, borrar y restaurar.
- **A/B** con copiar y swap, **Undo/Redo**, **Random Magic** (dado), **Bypass** sin clicks.
- **Smart Mix**: iguala el volumen de la cola entre presets, compensación de ganancia y protección contra clipping (limitador a -0.3 dBFS). Se puede apagar.
- Visualizador en tiempo real: la voz, la cola del efecto, el umbral adaptativo y cada final detectado. Medidores IN/OUT, indicador de clip y la última palabra capturada.
- Ventana escalable del 70 % al 160 %.
- Latencia **0**: la voz seca pasa intacta y el efecto se suma encima.
- Motor: pitch tipo cinta o vocal (con formantes independientes), 2 armonías, reverse, stutter de la última sílaba, filtro con barrido, saturación con oversampling 2x, compresor, crush, ring mod, eco modulado con sync al BPM y ping-pong, chorus y una reverb FDN de 8 líneas con freeze.

| Genre DNA | Editar preset |
|---|---|
| ![Genre DNA](docs/02-genre-dna.png) | ![Editar](docs/03-editar.png) |

## Pruebas

Las pruebas automáticas están en `Tests/` y el último reporte en [docs/RESULTADOS_PRUEBAS.md](docs/RESULTADOS_PRUEBAS.md). Usan voces **sintéticas** (espeak-ng), no grabaciones reales; todavía falta probar con acapellas reales y dentro de FL Studio.

## Descargar e instalar

- **Mac (VST3 + AU):** [LastBarFX-Mac-Installer.pkg](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/LastBarFX-Mac-Installer.pkg)
- **Windows (VST3):** [LastBarFX-Windows-Installer.exe](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/LastBarFX-Windows-Installer.exe)

Abre el instalador y listo: pone el plugin en la carpeta de plugins del sistema. Como no está firmado:
- En Mac, la primera vez haz click derecho > **Abrir** sobre el .pkg (o Ajustes del Sistema > Privacidad y seguridad > **Abrir igualmente**).
- En Windows, si sale "Windows protegió su PC", pulsa **Más información > Ejecutar de todas formas**.

Después, en FL Studio: *Options > Manage plugins > Find more plugins*.

Versión manual sin instalador: [Mac .zip](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/LastBarFX-macOS.zip) · [Windows .zip](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/LastBarFX-Windows.zip)

## Compilaciones de prueba

Cada push a `main` compila el plugin en GitHub Actions. En la pestaña **Actions** → la última ejecución de *Build* → **Artifacts**:

- `LastBarFX-macOS`: `Last Bar FX.vst3` y `Last Bar FX.component` (Apple Silicon e Intel).
- `LastBarFX-Windows`: `Last Bar FX.vst3`.

### Instalar

- **Mac**: copia el `.vst3` a `~/Library/Audio/Plug-Ins/VST3/` y el `.component` a `~/Library/Audio/Plug-Ins/Components/`. El plugin no está firmado con un certificado de Apple, así que la primera vez hay que quitarle la cuarentena en Terminal:
  ```
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Last Bar FX.vst3"
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Last Bar FX.component"
  ```
- **Windows**: copia la carpeta `Last Bar FX.vst3` a `C:\Program Files\Common Files\VST3\`.
- En FL Studio: *Options → Manage plugins → Find more plugins*, y luego ponlo en el mixer del canal de la voz.

## Compilar tú mismo

Necesitas CMake 3.22+ y un compilador (Xcode en Mac, Visual Studio en Windows). JUCE 8.0.4 se descarga solo.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target LastBarFX_VST3
```

En Mac también existe el target `LastBarFX_AU`, y `LastBarFX_Standalone` abre el plugin como app.

Pruebas (Linux o Mac, necesita `espeak-ng` y `sox`):

```
bash Tests/make_voices.sh voices
cmake --build build --target LastBarFXTests
./build/LastBarFXTests_artefacts/Release/LastBarFXTests voices RESULTADOS.md
```

## Próximas fases

- **Fase 2**: Smart Ending Detector + LEARN VERSE (modos AUTO / LEARN / MANUAL, confianza alta/media/baja, marcador visual, recomendaciones).
- **Fase 3**: captura sincronizada con el timeline, Smart Region FX Editor (regiones con su propia cadena, Reverse Reverb antes de la palabra, Flanger, Phaser), Smart Verse FX (primera, media y última frase) y los presets FIRST de Detroit.

## Licencia

La tipografía es [Inter](https://rsms.me/inter/) (SIL Open Font License, ver `Resources/fonts/Inter-LICENSE.txt`).

Usa [JUCE](https://juce.com), que se licencia bajo AGPLv3 o con licencia comercial de JUCE. Para vender el plugin con código cerrado hace falta una licencia comercial de JUCE.
