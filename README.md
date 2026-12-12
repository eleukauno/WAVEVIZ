# WaveViz

Visualizador de audio para **FL Studio, Ableton Live** y cualquier DAW que cargue **VST3** (y **AU** en Mac).
También viene como **app independiente**, para usarlo sin DAW.
El audio pasa intacto: el plugin no cambia el sonido.

![Modos de WaveViz](docs/modos.png)

## Qué tiene

**8 modos de visual** (menú *Mode*)
| Modo | Qué muestra |
|---|---|
| Scroll | La onda corre de derecha a izquierda (0,25 a 10 s) |
| Oscilloscope | Un ciclo quieto, enganchado en el cruce por cero |
| Spectrum bars | Barras de frecuencia (30 Hz a 18 kHz) con picos que caen |
| Spectrum curve | Curva de frecuencia con relleno |
| Circle bars | Espectro en círculo, estilo video musical |
| Circle wave | La onda alrededor de un círculo |
| Vectorscope | Imagen estéreo (L/R): qué tan abierta está la mezcla |
| Spectrogram | Cascada de frecuencias en el tiempo |

**Separar ondas** (menú *Layout*): esta pista, L / R por separado, todas las pistas en franjas
separadas o todas encimadas.

**Panel Estilo** (botón *Estilo*)
- **12 temas**: Neon Pink, Cyber Cyan, Vaporwave, Fire, Matrix, Gold, Ice, Blood, Toxic, Sunset, Mono y Paper.
- **Modo de color**: color de cada pista, degradé del tema o arcoíris animado.
- **8 colores editables** con selector: fondo, cajas, grilla, texto, onda A, onda B, acento y color de la pista.
  Al tocar cualquiera, el tema pasa a *Custom*.
- **Brillo** (glow), **grosor** de línea, cantidad de **barras**, **suavizado**.
- **Espejo** (simétrico), **grilla**, **nombres**, **cajas** de fondo: cada uno se prende y se apaga por separado.
- **Imagen de fondo** con opacidad regulable.
- **Guardar / Cargar estilo** (`.wvstyle`) para usar el mismo look en otros proyectos.

**Marco de media** (video o imagen)
- Se mueve y se agranda con el mouse; **Llenar** lo hace ocupar toda la visual. El video sigue al DAW.
- **Estilos**: Ornamental, Líneas, Doble línea, Esquinas, Neón o Sin marco, con **color** y **grosor** a elección (panel Estilo).
- **Vista**: *Visual + Media*, *Solo visual* o *Solo media*. Así podés tener dos WaveViz distintos:
  uno con la onda y otro solo con el video.

**Más**
- **Reacción al ritmo**: el marco late o tiembla con el kick/808, y todo brilla con cada golpe.
- **Modo Limpio**: oculta los controles para grabar pantalla (doble clic en la visual para volver).
- Todos los ajustes visuales son **automatizables** desde el DAW y se guardan con el proyecto.

## WaveViz Recorder (grabar videos)

App aparte que viene con el instalador. Graba **lo que está dentro de un recuadro** de la pantalla, con el
audio sacado directo de FL, así no carga al DAW ni pierde calidad.

1. En el WaveViz del **master**, prendé **Audio → Recorder**.
2. Abrí **WaveViz Recorder** y elegí el formato:
   **Horizontal 1920x1080** (YouTube) o **Vertical 1080x1920** (Reels, TikTok, Historias).
3. Ubicá el recuadro rosa encima de lo que querés grabar. Lo movés desde la pestaña de arriba y lo agrandás
   desde los bordes. Adentro es transparente, así que podés seguir usando FL a través del recuadro.
   Con **Tamaño exacto** queda pixel por pixel; si dice "se agranda", hacelo más grande para que se vea más nítido.
4. Tocá **REC**, dale play en FL y tocá **STOP** al terminar. El mp4 queda en `Videos/WaveViz`.

- Si hay placa de video (NVIDIA, AMD, Intel o Mac), la usa para grabar y casi no gasta procesador.
- Si el audio queda corrido respecto de la imagen, corregilo con **Ajuste sync**.
- Mac: la primera vez pide permiso de **Grabación de pantalla** (Ajustes del Sistema → Privacidad y seguridad),
  y hace falta ffmpeg (`brew install ffmpeg`). En Windows, ffmpeg ya viene incluido.

## Instalar

Bajá el instalador desde la página **Releases** del repo:

- **Windows** → `WaveViz-Windows-Setup.exe`. Instala el VST3 en `C:\Program Files\Common Files\VST3\`,
  WaveViz Recorder y, si querés, la app independiente.
- **Mac** → `WaveViz-macOS.pkg`. Instala VST3, AU y la app. Como no está firmado con cuenta de Apple:
  clic derecho → *Abrir*. Si macOS lo bloquea, andá a *Ajustes del Sistema → Privacidad y seguridad → Abrir igualmente*.

Después buscá el plugin en el DAW:
- **FL Studio**: *Options → Manage plugins → Find installed plugins*. Aparece como **WaveViz** (Lucas).
- **Ableton Live**: *Settings → Plug-ins → activar "Use VST3 Plug-in System Folders" → Rescan*.

<details>
<summary>Instalación manual (sin instalador)</summary>

Bajá `WaveViz-Windows-manual.zip` o `WaveViz-macOS-manual.zip` y copiá:
- Windows: `WaveViz.vst3` → `C:\Program Files\Common Files\VST3\`
- Mac: `WaveViz.vst3` → `/Library/Audio/Plug-Ins/VST3/` y `WaveViz.component` → `/Library/Audio/Plug-Ins/Components/`
</details>

## Cómo se genera el instalador (GitHub)

No hace falta instalar nada en tu compu: GitHub compila todo.

1. Creá un repo nuevo en GitHub y subí **todo el contenido de esta carpeta**, incluida la carpeta oculta `.github`.
2. En la pestaña **Actions** se compila solo para Windows y Mac (tarda unos 15 a 25 minutos).
   En cada compilación podés descargar los archivos desde *Artifacts*.
3. Para publicar una versión con instaladores en **Releases**, creá un tag que empiece con `v`:
   en GitHub, *Releases → Draft a new release → Choose a tag → escribí `v1.0.0` → Publish*.
   Cuando termina Actions, los instaladores aparecen solos en ese release.

## Usarlo

**Ver todas las pistas separadas**
1. Poné WaveViz en cada pista (en FL: en cada insert del mixer) que quieras ver.
2. En cada una, escribí el nombre y elegí un color.
3. Abrí cualquiera de ellas y elegí *All tracks (separate)*.

En FL Studio, dejá apagado "Make bridged" y "Use separate process" en el wrapper (viene así por defecto).

## Compilar en tu compu (opcional)

Necesitás CMake 3.22+ y Visual Studio 2022 (Windows) o Xcode (Mac):

```
cmake -B build
cmake --build build --config Release
```

Queda en `build/WaveViz_artefacts/Release/`.

## Notas

- El video en el marco funciona en Windows y Mac. Los GIF se ven como imagen fija; para animación usá mp4.
- Hecho con [JUCE](https://juce.com). Si algún día lo vendés, revisá la licencia de JUCE.
