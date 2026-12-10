# PS5-QuestDirect

Desarrollador: **Alexvc**.

Transmite vídeo y audio de una **PS5 (firmware 13.60)** directamente a un **Meta Quest 2**, sin PC en la ruta multimedia. El visor funciona como pantalla virtual gigante y todo se maneja con el **DualSense**, que sigue conectado a la consola.

Estado (8 dic 2026): app Quest **0.4.2** instalada, con recuperación tras EOF probada; payload PS5 **0.3.4** compilado, probado con pruebas nativas y subido, pendiente de cargar en consola y validar una partida prolongada. Detalle de pruebas, límites y pendientes en [ESTADO-PROYECTO.md](ESTADO-PROYECTO.md). Origen de modelos e imágenes en [assets/README.md](assets/README.md).

## Cómo funciona

```
PS5 (payload .elf)                               Quest 2 (app com.questdirect.app)
 ├─ captura PBS: H.264 1080p ~60 fps ──HTTP 7520──> MediaCodec ─> capa OpenXR (plana o curva)
 ├─ audio PCM float 48 kHz estéreo ────HTTP 7520──> AudioTrack
 └─ hook de scePadReadState <───────────UDP 7531──> menú, ajustes, ambiente
        ▲
   DualSense (Bluetooth a la PS5)
```

- **Payload PS5 único** (base [PBS-Payload](https://github.com/seregonwar/PBS-Payload), con ideas de [Glint](https://github.com/MiladRTX/Glint)): captura vídeo/audio y sirve `/status.json`, `/config.json`, `/frames`, `/audio` en el puerto 7520. Perfil 1080p, presupuesto 35 Mbps.
- **Control DualSense** (`host/control/`): un hook sobre `scePadReadState` detecta la combinación de apertura y, mientras el menú está abierto, entrega entrada neutra al juego. Los botones reales se envían al visor por UDP 7531. El bloqueo caduca solo si se pierde la conexión con el visor.
- **App Quest** (`android/`): OpenXR nativo; MediaCodec decodifica directo sobre la superficie de la capa de vídeo. Conecta a `192.168.1.137:7520` (IP de la PS5, fija en el código).
- Alcance actual del hook: juego `PPSA38500`, firmware 13.60, formato estándar de `scePadReadState`. No se garantiza otro juego o firmware.
- No hay UDP propio, ni 120 fps, ni medición de latencia extremo a extremo.

## Uso

1. Con el juego abierto en la PS5, carga `QuestDirect-0.3.3-ps5.elf` desde Payload Manager (carga uno solo; no cargues PBS ni Glint a la vez).
2. Abre **QuestDirect** en el Quest 2 (Biblioteca → Orígenes desconocidos). El vídeo y el audio arrancan solos.
3. Si el visor pide definir el límite de seguridad, complétalo y vuelve a la app.

### Menú (solo con el DualSense)

| Acción | Botones |
| --- | --- |
| Abrir menú | Mantener **L1 + R1 + Options** ~700 ms (esa pulsación inicial puede llegar al juego) |
| Moverse / ajustar | Cruceta |
| Aceptar (recentrar, restablecer, volver) | **X** |
| Cerrar | **Círculo** |

Mientras el menú está abierto el juego no recibe entrada. Opciones: tamaño, distancia, altura, curvatura, volumen, ambiente, intensidad de luz, iluminación dinámica/fija, color fijo, restablecer posición y volver al juego. Los ajustes se guardan.

Ambientes: **cine 3D** (sala a escala real con butacas en gradas, vista desde una butaca central), **espacio** (nebulosa panorámica) y **vacío** (negro).

- **Cine:** el vídeo se coloca exactamente sobre la pantalla de la sala (9,6 m a 7,5 m) y su marco se ajusta a él. Con tamaño 3,2 m y distancia 2,5 m el vídeo llena la pantalla; *tamaño* y *distancia* conservan su efecto en tamaño aparente (más grande o más cerca = pantalla mayor), pero la sala no se mueve.
- **Luz dinámica (estilo tira LED):** 50 segmentos de color tomados del borde del vídeo (16 arriba, 16 abajo, 9 por lado, ~12 muestras/s con PixelCopy) forman un resplandor que sigue el contorno de la pantalla, con halo cercano intenso y otro más difuso. En el cine también ilumina paredes, cortinas y butacas. También hay luz fija con color elegido.

Alternativa con mandos Quest: A derecho recentra, stick derecho cambia tamaño, stick izquierdo distancia.

## Compilar

Requisitos (Windows): JDK 17, Android SDK con NDK 27.2.12479018 y CMake 3.22.1, Gradle 8.9, LLVM 23 y [PS5 Payload SDK](https://github.com/ps5-payload-dev/pacbrew-repo) 0.50 en `tools/ps5-sdk/ps5-payload-sdk`, y `adb` en `tools/android/platform-tools`. `tools/` no está en el repositorio: colócalo a mano. Para regenerar el cine, Blender 5.1.

```powershell
./scripts/build-android.ps1                        # APK  -> dist/QuestDirect-0.4.0.apk
./scripts/build-payload.ps1                        # ELF  -> dist/QuestDirect-0.3.3-ps5.elf
./scripts/install-android.ps1 -Device <serie|ip>   # instala y abre la app
python scripts/build-cinema.py                     # regenera el modelo del cine (Blender)
python scripts/check-ambient.py                    # prueba los ambientes en el visor
```

`dist/` se genera al compilar y no se versiona. Los ELF cargados en la PS5 no se detienen al borrarlos: reinicia la consola o ciérralos antes de cargar uno nuevo.

## Quest por ADB

Conecta el visor por USB y acepta «Permitir depuración USB». Para Wi-Fi: `adb tcpip 5555` y `adb connect <ip>:5555`. Si aparece `unauthorized`, reinicia el servidor ADB (`kill-server` / `start-server`).

## Estructura

| Ruta | Contenido |
| --- | --- |
| `android/` | App Quest (C++ OpenXR, `MainActivity.java`, menú, cine, ambiente) |
| `host/control/` | Hook DualSense y servicio UDP del payload |
| `host/control-probe/` | Sondas de diagnóstico y sus informes |
| `assets/` | Fuentes de Blender y procedencia de imágenes |
| `scripts/` | Compilación, instalación y comprobaciones |
| `tests/` | Pruebas nativas (menú, control, stub), se ejecutan en el Quest |

## Proyectos de referencia (no incluidos en este repositorio)

El payload parte de [PBS-Payload](https://github.com/seregonwar/PBS-Payload) (con ideas de [Glint](https://github.com/MiladRTX/Glint)) y reutiliza helpers de [ps5-gyroaim](https://github.com/jmelovich/ps5-gyroaim)/PoorDS4, con licencia **GPL-3.0-or-later**: respeta sus avisos si distribuyes el payload. Para recompilar el payload hay que clonarlos en `upstream/` (ignorada por git); el repositorio solo versiona lo propio. La nebulosa es arte generado, no una fotografía astronómica.

## Pendiente

Valoración visual final del cine y la luz dinámica, sesión prolongada que supere los ~41 min del corte anterior, validación real de la recuperación tras un fallo de captura y medición de latencia y sincronía A/V. Al terminar el proyecto se desinstalará LLVM.
