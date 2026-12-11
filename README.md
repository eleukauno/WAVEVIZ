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

**Más**
- **Marco con video o imagen** que se mueve y se agranda, con video sincronizado al DAW.
- **Reacción al ritmo**: el marco late o tiembla con el kick/808, y todo brilla con cada golpe.
- **Grabador a mp4**: vertical 9:16, horizontal 16:9 o cuadrado 1:1, con el audio.
- **Modo Limpio**: oculta los controles para grabar pantalla (doble clic en la visual para volver).
- Todos los ajustes visuales son **automatizables** desde el DAW y se guardan con el proyecto.

## Instalar

Bajá el instalador desde la página **Releases** del repo:

- **Windows** → `WaveViz-Windows-Setup.exe`. Instala el VST3 en `C:\Program Files\Common Files\VST3\`
  y, si querés, la app independiente.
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

**Grabar a mp4**
1. Poné WaveViz en el **master** para grabar la mezcla completa.
2. Elegí el formato, tocá **REC**, dale play y tocá **STOP**. Dejá la ventana abierta mientras graba.
3. El video aparece en `Escritorio/WaveViz Recordings/`.

Para el mp4 hace falta **ffmpeg** (gratis): en Windows `winget install ffmpeg`, en Mac `brew install ffmpeg`.
Si no está, la grabación queda guardada y se convierte después con `render.bat` o `render.command`.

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
