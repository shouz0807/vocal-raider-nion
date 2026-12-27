# Vocal Rider (VST3) — proyecto JUCE para REAPER y otros DAW

Plugin de "vocal riding": sube y baja la ganancia de la voz para mantener un nivel objetivo, sin compresión.
La interfaz (340 × 599 px) replica el diseño del prototipo web.

> **Estado:** el código está escrito y revisado a mano, pero **aún no se ha compilado**. La primera ejecución del
> workflow de GitHub Actions (ver abajo) lo confirmará; si falla, el log indica la línea exacta.

## Descargar desde GitHub (sin compilar en tu PC)

1. Crea un repositorio vacío en GitHub y sube el contenido de esta carpeta (rama `main`).
2. Ve a la pestaña **Actions**: el workflow *Build* compila el VST3 para Windows, macOS y Linux.
3. Cuando termine, abre la ejecución y descarga `VocalRider-<sistema>-VST3` en **Artifacts**.
4. Para publicar una descarga fija: crea una etiqueta `v0.1.0` (`git tag v0.1.0 && git push --tags`).
   El workflow adjunta los `.zip` a una **Release** en la pestaña *Releases*.

Instalación: descomprime y copia `Vocal Rider.vst3` en
- Windows: `C:\Program Files\Common Files\VST3`
- macOS: `~/Library/Audio/Plug-Ins/VST3` (si macOS lo bloquea: `xattr -cr "Vocal Rider.vst3"`, el plugin no está firmado)
- Linux: `~/.vst3`

Después reescanea plugins en tu DAW.

## Compilar

Requisitos: CMake 3.22+, Git y un compilador C++17.
- Windows: Visual Studio 2022 (carga de trabajo "Desarrollo para escritorio con C++")
- macOS: Xcode (Command Line Tools)
- Linux: `sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev`

```bash
cd VocalRider
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE se descarga solo (FetchContent, versión 8.0.4). Con `COPY_PLUGIN_AFTER_BUILD` el `.vst3` se copia a la carpeta
VST3 del sistema. 
## Usarlo en REAPER

1. Copia `Vocal Rider.vst3` a la carpeta VST3 del sistema (ver arriba). REAPER la escanea por defecto; si no aparece:
   *Options → Preferences → Plug-ins → VST → Re-scan*.
2. En una pista con la voz: *FX → Add → VST3: Vocal Rider (YourName)*.
3. Ajusta Target y Range mientras suena la voz. El plugin añade 0 ms de latencia.
4. **Automatización:** pon el botón del plugin en WRITE y el modo de automatización de la pista de REAPER en
   *Touch* o *Latch*; la ganancia del rider se graba en la envolvente del parámetro "Rider". Para reproducirla,
   plugin en READ y la pista en *Read*.
5. **Sidechain (música):** sube la pista a 4 canales (*Track → Routing → Track channels = 4*) y envía la música a los
   canales 3/4. Es opcional.

La ventana se puede redimensionar arrastrando la esquina (hasta 3×, manteniendo la proporción) y se dibuja nítida en
pantallas 4K / HiDPI.

## Controles

| Control | Parámetro | Qué hace |
|---|---|---|
| Target (marcador sobre la barra) | `target` −40…−6 dBFS | Nivel objetivo de la voz |
| Range | `range` 0…24 dB | Rango total del rider (±la mitad) |
| Rider | `rider` ±12 dB | Ganancia actual. Si lo arrastras pasa a Idle (manual) |
| Output | `output` ±12 dB | Ganancia de salida |
| Vocal | `vocal` −10…10 | Sensibilidad: más alto = detecta voces más bajas |
| Music | `music` −10…10 | Con sidechain: cuánto puede dominar la música antes de congelar el rider |
| Spill | `spill` −10…10 | Tiempo de retención tras la voz (50–500 ms) |
| Fast / Slow | `slow` | Velocidad del rider (≈0,2 s / 0,8 s) |
| Ride / Idle | `ride` | Ride = automático, Idle = ganancia manual del fader Rider |
| Off / Write / Read | `auto` | Write escribe la ganancia como automatización en el host; Read la reproduce |

Doble clic en un control lo devuelve a su valor por defecto. El plugin tiene un **sidechain opcional** para la música.

## Cómo funciona el audio

1. Nivel de la voz: RMS con ventana de ~100 ms (sin latencia, sin lookahead).
2. Si la voz supera el umbral y la música no domina, el rider calcula `target − nivel`, limitado a ±range/2.
3. La ganancia se suaviza muestra a muestra y se aplica junto con Output.
4. Sin voz, mantiene la última ganancia (LED Idle).

Los parámetros Vocal, Music y Spill son una interpretación sencilla, no el algoritmo original; ajusta los
valores en `PluginProcessor.cpp` (sección "Decisión de ganancia") a tu gusto.

## Licencia

JUCE 8 se distribuye bajo AGPLv3 o licencia comercial. Si publicas el código y los binarios, elige **AGPL-3.0**
al crear el repositorio (GitHub → *Add file → Create new file → LICENSE → Choose a license template*).

## Nota sobre nombre y diseño

El nombre "Vocal Rider" y su aspecto pertenecen a un producto comercial existente. Para uso personal no hay problema,
pero si vas a distribuir el plugin, cámbiale el nombre (`PRODUCT_NAME` en `CMakeLists.txt`, `getName()` y el logo)
y usa tu propio diseño.
