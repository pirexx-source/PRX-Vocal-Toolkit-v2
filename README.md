# PRX Vocal Toolkit (v0.1)

## Obtener el plugin sin programar (GitHub compila por ti)
1. Crea una cuenta en github.com y un repositorio nuevo (privado si quieres).
2. Instala GitHub Desktop, clona el repositorio y copia dentro TODO el contenido de esta carpeta,
   incluida la carpeta oculta `.github` (en Mac se muestra con Cmd+Shift+.).
3. En GitHub Desktop: "Commit" y luego "Push".
4. En la web del repositorio abre la pestaña **Actions**. Cuando termine con marca verde,
   entra en la ejecución y descarga **PRX-macOS** o **PRX-Windows** (sección Artifacts).

En repositorios privados, Actions consume minutos del plan de tu cuenta (macOS consume más).

## Instalar
- macOS VST3: `~/Library/Audio/Plug-Ins/VST3/`
- macOS AU: `~/Library/Audio/Plug-Ins/Components/`
- Windows VST3: `C:\Program Files\Common Files\VST3\`

La compilación de macOS no está firmada ni notarizada. Si macOS la bloquea, en Terminal:
`xattr -cr ~/Library/Audio/Plug-Ins/VST3/"PRX Vocal Toolkit.vst3"` y
`codesign --force --deep -s - ~/Library/Audio/Plug-Ins/VST3/"PRX Vocal Toolkit.vst3"`
(igual para el `.component`). Luego reescanea en tu DAW.

## Compilar en tu computador
Requiere CMake 3.22+ y Xcode (macOS) o Visual Studio 2022 con C++ (Windows).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

## Módulos (orden de la señal)
| Módulo | Qué hace | En el botón ··· |
|---|---|---|
| Mic Gain | Ganancia y medidor; punto dulce -14 a -12 dBFS (pico) | |
| Gate | Puerta con histéresis; atenúa hasta -60 dB | Hold |
| Vox-Tune | Detección YIN y corrección TD-PSOLA, 80 Hz a 1 kHz | Retune Speed, notas de la escala Personalizada |
| EQ Vocal | HPF, campana Low, campana Mid High, LPF. Arrastrar puntos; rueda = Q | Pendientes, ganancias, Q |
| De-Esser | Reduce solo la banda alta | Frequency |
| Multiband | 3 bandas Linkwitz-Riley; la barra ajusta el Threshold | Cruces, Attack, Release, Makeup |
| Saturator | Warm, Tube, Tape, Analog con oversampling 4x | Mix, Output |
| Exciter | Armónicos en agudos, oversampling 4x | Amount, Output |
| Flanger | Modulación estéreo | Mix |
| Distortion | Soft, Hard, Analog, Fuzz, oversampling 4x | Tone, Mix, Output |
| Filter Gate | 16 pasos editables, sincronizado o libre | Modo, ms, Attack, Release |
| Reverb | Red de retardos de 8 líneas: Plate, Hall, Room, Studio | Pre-Delay, Size |
| Delay | Sincronizado o libre, Ping Pong | ms, Tone, Width |

Flanger, Distortion y Filter Gate parten en bypass. Los presets de usuario (`.prxpreset`) se guardan en
Documentos/PRX Vocal Toolkit/Presets.

## Limitaciones de esta versión
- Latencia de unos 35 ms (casi toda de Vox-Tune), constante aunque haya bypass. El DAW la compensa al mezclar,
  pero se nota si te monitoreas a través del plugin al grabar.
- Vox-Tune es para una sola voz y no preserva formantes de forma independiente más allá de lo que hace PSOLA.
- Sin AAX (Pro Tools): requiere el SDK de Avid y firma PACE.
- El orden de los módulos aún no se puede cambiar desde la interfaz (el motor ya usa una lista de orden).

## Licencias
JUCE 8 tiene licencia doble: AGPLv3 o comercial de JUCE (hay un nivel gratuito con límite de ingresos).
El SDK VST3 incluido tiene sus propias condiciones de Steinberg. Revísalas antes de vender o distribuir el plugin.
