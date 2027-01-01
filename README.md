# INSANE 🌙

Plugin para **dibujar efectos sobre tu voz** en FL Studio (antes se llamaba *Last Bar FX* y *LUDDY*; es el mismo plugin y tus proyectos siguen abriendo). Le das play una vez: INSANE escucha la voz, la dibuja con los compases de tu beat y marca solo los finales de frase. Eliges un efecto, lo dibujas con el lápiz sobre la palabra que quieras y suena **exacto en ese lugar, en tiempo, cada vez que le das play**. Puedes poner el mismo efecto o varios distintos a la vez (capas) y todo se guarda con el proyecto.

Formatos: **VST3** (Mac y Windows) y **AU** (Mac). Sin inteligencia artificial, sin machine learning y sin internet: todo es DSP clásico que corre dentro del plugin.

![INSANE](docs/01-ui-principal.png)

## Cómo se usa

1. Pon INSANE en la pista del mixer que tiene la voz y dale **play** en FL. La voz aparece en la pantalla con los compases de tu beat.
2. Pulsa **SELECT BARS** y arrastra sobre la onda, o arrastra directamente en la línea de compases.
3. Elige un efecto. Todos están en las dos filas de casillas; si hay más de 32, las filas se deslizan.
4. Pulsa **APPLY FX**. Vuelve a pulsarlo para escuchar esa parte. La estrella pone el efecto en todos los finales de frase.

Botón redondo = PLAY / STOP. Ranuras de la izquierda = zoom (también dos dedos arriba o abajo). Puntos del centro = deshacer y rehacer. Barras = **LIBRARY**. Engranaje = consola con todos los ajustes, BPM, modo en vivo, tamaño de la ventana. Clic derecho en una casilla = sus ajustes completos.

**Rejilla**: abre siempre en **FREE**, sin imán: los bordes quedan justo donde los sueltas. El control de al lado activa 1/1, 1/2, 1/4, 1/8, 1/16, 1/32 o 1/64 al tempo del proyecto. Tecla **G** = cambiar entre las dos; **Alt** al arrastrar = soltar el imán un momento.

**VOICE DNA**: el plugin no puede saber qué voz está oyendo, así que se lo dices tú con el botón **VOICE**: LEAD, DOUBLES, HARMONIES o ADLIBS, para toda la pista o solo para los compases elegidos. Sin marcar, la onda usa todos los colores.

**Onda**: dibuja el sonido ya con los efectos puestos, así que se ven los ecos, las colas y los cortes reales.

**Cadenas**: en la LIBRARY, **SAVE CHAIN** guarda los efectos de la zona elegida con su orden, perillas, curvas y ajuste de tempo.

## Efectos

| | |
|---|---|
| **THROW** | la palabra rebota de lado a lado en tiempo y se va (1/8, 1/4, 1/2) |
| **REVERSE** | reverb al revés que **entra** a la palabra: crece antes y termina justo donde empieza |
| **STUTTER** | ta-ta-ta-palabra en tiempo, con 8 PASOS, ping-pong y fade in |
| **TAPE** | tape stop al final de la zona |
| **DEMON** | una voz grave y oscura debajo de la tuya |
| **DOUBLER** | dos tomas extra a los lados |
| **PHONE** | teléfono, radio o megáfono |
| **EQ**, **FILTER**, **DISTORT** | limpian, cierran o saturan la palabra, fijos o latiendo en tiempo |
| **GLITCH** | rompe la palabra en pedazos en tiempo: repite, da la vuelta, salta de octava |
| **DELAY** | delay estéreo clásico sincronizado |
| **REVERB** | de cuarto a catedral |
| **REVERSE REVERB** | BEFORE: la cola al revés crece antes de la palabra y entra en ella. AFTER: crece después de la zona y se corta en tiempo |
| **CHORUS**, **PITCH** (con formante), **HARMONY** | |
| **PRESET** | cualquiera de los 143 presets de la librería (Genre DNA) como zona |

Cada zona se prepara de antemano a partir de la voz capturada (en segundo plano, nunca en el hilo de audio) y se suma en su posición exacta. Latencia **0**. El modo anterior (detección automática en vivo con los 143 presets, A/B, Smart Mix…) sigue en el menú: *Modo en vivo*.

![Librería](docs/02-libreria.png)

## Pruebas

Las pruebas automáticas están en `Tests/` y el último reporte en [docs/RESULTADOS_PRUEBAS.md](docs/RESULTADOS_PRUEBAS.md): cada efecto (nivel, picos, clicks y posición exacta), capas, deshacer, guardar y reabrir el proyecto. `Tests/host/HostCheck.cpp` carga el VST3/AU compilado como un DAW y abre un proyecto con una zona para comprobar que el eco cae exacto. Usan voces **sintéticas** (espeak-ng), no grabaciones reales; todavía falta probar con acapellas reales y dentro de FL Studio.

## Descargar e instalar

- **Mac (VST3 + AU):** [INSANE-Mac-Installer.pkg](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/INSANE-Mac-Installer.pkg)
- **Windows (VST3):** [INSANE-Windows-Installer.exe](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/INSANE-Windows-Installer.exe)

Abre el instalador y listo: pone el plugin en la carpeta de plugins del sistema. Como no está firmado:
- En Mac, la primera vez haz click derecho > **Abrir** sobre el .pkg (o Ajustes del Sistema > Privacidad y seguridad > **Abrir igualmente**).
- En Windows, si sale "Windows protegió su PC", pulsa **Más información > Ejecutar de todas formas**.

Después, en FL Studio: *Options > Manage plugins > Find more plugins*.

Versión manual sin instalador: [Mac .zip](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/INSANE-macOS.zip) · [Windows .zip](https://github.com/Lunamiverse/Last-bar-fx/releases/latest/download/INSANE-Windows.zip)

## Compilaciones de prueba

Cada push a `main` compila el plugin en GitHub Actions. En la pestaña **Actions** → la última ejecución de *Build* → **Artifacts**:

- `INSANE-macOS`: `INSANE.vst3` y `INSANE.component` (Apple Silicon e Intel).
- `INSANE-Windows`: `INSANE.vst3`.

### Instalar

- **Mac**: copia el `.vst3` a `~/Library/Audio/Plug-Ins/VST3/` y el `.component` a `~/Library/Audio/Plug-Ins/Components/`. El plugin no está firmado con un certificado de Apple, así que la primera vez hay que quitarle la cuarentena en Terminal:
  ```
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"INSANE.vst3"
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"INSANE.component"
  ```
- **Windows**: copia la carpeta `INSANE.vst3` a `C:\Program Files\Common Files\VST3\`.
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

Las tipografías son [Barlow Semi Condensed](https://github.com/jpt/barlow) y [Protest Revolution](https://github.com/octaviopardo/Protest) (SIL Open Font License, ver `Resources/fonts/`). La carcasa sale de la maqueta de chaddy con `tools/art/build_metal.py`.

Usa [JUCE](https://juce.com), que se licencia bajo AGPLv3 o con licencia comercial de JUCE. Para vender el plugin con código cerrado hace falta una licencia comercial de JUCE.
