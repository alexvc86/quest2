# QuestDirect — estado y punto de reanudación

Actualizado: 8 de diciembre de 2026 (Europe/Madrid).
Workspace: `C:\wamp64\www\quest2`.

## Optimización: app 0.4.2 y payload 0.3.4 — 8 de diciembre

- **App 0.4.2 (versionCode 13)** compilada e instalada en Quest por USB. SHA256 `C95932FE7C4F83F8E3F73060DDC5CA9045DCA74F872BC4FF78C70D98FE929FB6`. Conserva ajustes y ambientes. La app anteriormente instalada era 0.3.3.
- Evita muestrear luz sin fotogramas nuevos o con vídeo parado; mantiene el límite de ~6 muestras/s introducido en las fuentes 0.4.1. Abre el flujo HTTP antes de crear MediaCodec para evitar crear decodificadores cuando el servidor rechaza la conexión.
- Descubrimiento: lee el JSON completo con límite de 64 KiB, sin asumir que una lectura contiene toda la respuesta, y elimina la conexión TCP de sondeo redundante. Conserva el escaneo en segundo plano y limitado de 0.4.1.
- Mensaje EOF comprensible; aviso de posible bloqueo de VPN en timeouts. No cambia ni elude la VPN. Errores persistentes en archivos privados `files/stream-errors.log` y `files/stream-errors.previous.log`, rotación al superar 128 KiB, incluyendo versión, hora, canal, servidor y pila. Evita perder evidencia cuando logcat rota.
- **Payload 0.3.4** compilado y subido/verificado por descarga en `/data/pldmgr/payloads/local/questdirect-0.3.4/QuestDirect-0.3.4-ps5.elf`; 1.371.128 bytes, SHA256 `4933C79AD88F683F8A6E0D25386BCAB966F42CE75D26B83DC35D218D4CACD9B3`. Todavía no sustituido el proceso que transmite.
- Solo tras limpieza de captura/worker confirmada y estado WORKING explícito: recuperación inicial de 2 s en lugar de 10 s; errores repetidos en menos de 60 s elevan la espera a 4/8/10 s. Reposo, monitor indisponible o estado incierto conservan espera conservadora; la estabilización de 10 s al despertar sigue intacta. No se repiten llamadas remotas pendientes ni se fuerza una reapertura insegura. No se cambió el umbral de 2 s sin fotogramas.
- Pruebas nativas en Quest: política de reposo y nuevo retroceso de reintentos, RPC parcial/timeout/EOF, listener HTTP/parada y limpieza de captura: todas pasan. `scripts/test-reconnect.py` verifica configuración fragmentada, dos EOF provocados, registro persistente y recuperación automática de vídeo en el mismo proceso. Evidencias en `host/diagnostics/2026-12-08/optimization/`.
- **Límite:** estas mejoras reducen trabajo y espera evitables; no demuestran resuelta la causa original de `ReadVideo 0x81950009`. Pendiente lanzar el nuevo payload tras cerrar correctamente el anterior y validar partida prolongada y reposo con esta combinación.

## Incidente de conexión y cortes — 8 de diciembre de 2026

- Quest por USB autorizado: versión realmente instalada **0.3.3, versionCode 10**; no asumir que la 0.4.1 documentada abajo está instalada.
- PS5 responde en `192.168.1.137:7520`, captura ~60 fps. Prueba desde PC: 896 fotogramas válidos en 15 s. No demuestra recepción en Quest.
- Causa del bloqueo actual identificada: WireGuard (`com.wireguard.android`) activo, interfaz `tun0` con `10.2.0.2`, ruta por defecto VPN. QuestDirect intenta llegar a PS5 desde esa IP y acumula timeouts; Wi-Fi del Quest es `192.168.1.141`.
- Usuario autorizó desconectar temporalmente VPN. Se detuvo WireGuard y se comprobó que `tun0` desapareció. El usuario confirmó después «ya transmite». Conexión recuperada sin reiniciar PS5 ni reemplazar el payload.
- Cortes de ayer son un problema adicional: registro anterior PS5 contiene seis recuperaciones por `ReadVideo 0x81950009` en ~3 h 56 min, con cierre seguro; una de las capturas duró ~3 h 17 min. No atribuir esos cortes a VPN sin evidencia. La espera de recuperación actual añade 10 s a cada corte. La validación de un ciclo de reposo no establece estabilidad prolongada.
- Revisión del mensaje recordado como «AEOF»: compatible con `java.io.EOFException`, pero no confirmado porque el logcat guardado del Quest no conserva ese error. En PS5 los seis cortes aparecen a los 0:53, 5:16, 11:16, 12:17, 39:03 y 3:56:05 desde el inicio de la sesión. En todos: ReadVideo `0x81950009`, petición de keyframe `0x81950008`, dos segundos sin fotogramas, limpieza y reapertura. El código de recuperación cambia la generación de vídeo y termina las conexiones antiguas: esto puede producir EOF en el lector del visor. El cierre es consecuencia de la recuperación; la causa original de la parada del codificador sigue sin demostrar. No se modificaron umbrales ni tiempos basándose solo en esta hipótesis.
- Evidencias en `host/diagnostics/2026-12-08/disconnect/`: `quest-usb-log.txt`, `quest-usb-version.txt`, `connectivity.txt`, `inject.txt`, `inject.1.txt`, `pc-stream-check.json`. Los archivos iniciales `quest-log.txt` y `quest-version.txt` proceden de otro dispositivo ADB de red y no sirven como evidencia del Quest; usar los archivos `quest-usb-*`.

## Payload PS5 0.3.2 — recuperación tras reposo (7 de diciembre)

- Compilado y subido a `/data/pldmgr/payloads/local/questdirect-0.3.2/QuestDirect-0.3.2-ps5.elf`; descarga verificada: 1.370.448 bytes, SHA256 `84CA878EFD7473DDDDDC1B2202DE44B7909CF5DAD4D97598117497B0B6F7EE14`. Es el payload unificado; no cambia la APK.
- Los registros confirmaron reapertura durante la entrada en reposo, seguida de una lectura remota sin respuesta y salida del servicio. Se añadió vigilancia de `SceSystemStateMgrInfo`, espera de 10 segundos continuos en estado activo, conservación de respuestas parciales sin repetir llamadas remotas y renovación del listener HTTP tras limpieza segura. Se conserva la prohibición de reabrir cuando la captura tiene propiedad incierta.
- Cuatro pruebas nativas ejecutadas en Quest por `scripts/test-rest.ps1`: política de reposo, respuestas remotas parciales/timeout/EOF, reapertura HTTP y parada explícita, y limpieza de captura. Todas pasaron. Evidencia: `host/diagnostics/2026-12-07/rest/tests.log` y `build.log`.
- **Validación real completada:** el usuario confirmó recuperación automática tras reposo/reactivación («funciona perfecto»). Monitor de energía abierto correctamente; registros muestran estados 500 → 300 → 1000, limpieza sin propiedad incierta, espera de reactivación y renovación del listener. Hubo un segundo error de lectura tras reabrir, también recuperado automáticamente con limpieza segura; estado posterior: vídeo ~60 fps y audio activo. Evidencia: `host/diagnostics/2026-12-07/rest/validation/`. Validado un ciclo real; no equivale a una prueba prolongada de múltiples ciclos.
- Este apartado prevalece sobre el estado de recuperación pendiente descrito en los registros históricos inferiores. Las modificaciones visuales de la APK se documentan aparte.

## Diagnóstico y 0.4.1 — 7 de diciembre de 2026

Informe del usuario: muchos cortes y reconexión lenta; tras el modo reposo no volvió a conectar.

- **Evidencia (registros PS5 `/data/pbs/`):** en ~33 min hubo 4 paradas de captura (`ReadVideo` 0x81950009, «no frame for 2 s») a los 433 s, 720 s, 1080 s y 1950 s. Cada una obliga al payload a cerrar y reabrir la captura con una espera mínima de 10 s (`recovery grace`), de ahí el corte de ≥12 s. Es el mismo error del incidente de ~41 min anterior (0.2.x); la causa de fondo en la consola sigue sin demostrar.
- **Reposo:** al entrar en reposo (`Power state=500`) el payload intenta liberar la captura; `Stop/Close` no responden, queda `cleanup incomplete` y el payload sale (exit 1). **Tras el reposo hay que volver a cargar el payload**. La app no puede arreglarlo: el puerto 7520 queda cerrado.
- **App 0.4.1 (versionCode 12), SHA256 `33CB2045D8C4A78215A30472E93F7C61A33804FA20BCA9719BF2CBA1B7F6FD93`:** el escaneo de red de la 0.4.0 bloqueaba el hilo de reconexión ~2 s y lanzaba 254 conexiones a cada fallo; ahora solo empieza tras ~12 fallos seguidos, como mucho cada 30 s y en un hilo aparte. La luz dinámica muestrea a ~6/s (antes ~12/s) para reducir la carga sobre la superficie del decodificador. **Sospecha, no demostrada:** no hay registros del Quest durante los cortes (el buffer solo guarda ~2 min). Prueba pendiente: sesión larga con luz apagada (intensidad 0) frente a otra con luz, guardando `adb logcat` durante los cortes.
- Acortar el `recovery grace` de 10 s en `upstream/PBS-Payload` reduciría el corte, pero no se ha probado y es el mecanismo que protege la limpieza: no tocado.

## Mejora 0.4.0 — 7 de diciembre de 2026

- **App 0.4.0 (versionCode 11)**, SHA256 `30873FFCA1B4806BBC4E23D4F717241DF152E489185FD115A5348DA5B5FFCBC6`; **payload 0.3.3**, SHA256 `BE6A4DAA2A7ED63812432D815DEC2F707F6B72F9E7A642C47E5FB6DDD17414B6`.
- **IP automática:** la app guarda la última PS5 encontrada; si no responde (conexión rechazada, sin ruta o tiempo agotado) escanea el /24 del Quest buscando `/config.json` en el puerto 7520 y se reconecta sola, también el canal de control. Probado en el visor arrancando con `--es server 192.168.1.250:7520` (errónea): encontró `192.168.1.137` en ~1 s y siguió a ~60 fps. No requiere cambios en el payload. Limitación: solo /24, y la PS5 debe estar en la misma subred.
- **Reconexión y mensajes:** el bucle de reintento ya existía; ahora la pantalla de estado explica «Sin respuesta de la PS5 (IP)… ¿encendida y con QuestDirect cargado?» y «Buscando la PS5».
- **Vacío:** ahora también muestra la luz dinámica (antes solo cine y espacio).
- **Autoría:** desarrollador Alexvc en README, autor de git y mensaje de carga del payload («QuestDirect - Made by Alexvc / Based on PBS by Seregonwar»; se conserva el crédito a PBS). `upstream/` ya no se versiona (ignorada; GPL-3.0-or-later de los helpers de ps5-gyroaim se menciona en el README).
- El payload 0.3.3 incluye además el arreglo de modo reposo del commit `c9574df` (fuentes en `upstream/PBS-Payload`, no versionadas aquí). No probado en consola: hay que cargarlo desde Payload Manager.

## Mejora 0.3.3 (0.3.2 retirada) — 5 de diciembre de 2026 (pendiente de valoración visual)

Petición del usuario: luz dinámica como tira LED tras un televisor (imagen de referencia), cine más realista, usuario menos adelantado en las butacas y vídeo ajustado a la pantalla del cine.

- **APK 0.3.3, versionCode 10**, compilada e instalada por USB; SHA256 `11E2CBF808ACD7788E2D5359BE33A6695F047BE335B9385D7F95F37ABE6F9BF0`. La 0.3.2 no arrancaba (se quedaba en los tres puntos de carga de Meta): el shader del entorno no compilaba (`back` fuera de ámbito). Corregido; en el visor, arranque, vídeo ~59,9 fps, luz con muestras (copia media 3,4 ms a ~12/s) y sin errores de shader en el registro. Aún sin valoración visual del usuario.
- **Luz:** `PixelCopy` a 64×36 cada ~80 ms; 50 segmentos (arriba 16, abajo 16, lados 9) enviados con `nativeAmbientStrip`. El shader de halo interpola el color por posición a lo largo del borde, con brillo cercano y difuso; saturación 1,6 y suavizado más rápido. La sala usa el mismo color por borde y la media del fotograma. Coste de copia por medir (antes ~2,5 ms a 32×18, ahora 4× píxeles y 3× frecuencia).
- **Cine rehecho** (`scripts/build-cinema.py`, 9.084 triángulos): gradas con huella de 1,1 m y desnivel de 0,34 m por fila, butacas a medida real, paredes con listones, cortinas, cabina y luces de escalón. Ojos a 1,2 m sobre el suelo, en butaca central; pantalla de 9,6 m a 7,5 m con marco. Constantes duplicadas en `cinema.h` (`kCinemaDistance`, `kCinemaScreenZ`): cambiarlas en ambos sitios. Render de referencia en `assets/source/cinema-preview.png`.
- **Comportamiento en cine:** la capa de vídeo se coloca en la pantalla de la sala (`effWidth = tamaño × 7,5 / distancia`, +0,35 m de altura); en espacio y vacío todo sigue igual. El tamaño aparente no cambia respecto a antes con los mismos ajustes, pero ya no hay profundidad estereoscópica a 2,5 m: la pantalla está a 7,5 m.
- Pendiente: probar con vídeo real, valoración del usuario y ajuste de intensidad/alcance del halo, y medir rendimiento (PixelCopy, shader de cine).

## Estado anterior: ambientación 0.3.1 — 5 de diciembre de 2026

Esta sección prevalece sobre los registros históricos inferiores.

### Implementado e instalado

- **QuestDirect 0.3.1, versionCode 8**, compilada e instalada por USB en Quest 2. Archivo `dist/QuestDirect-0.3.1.apk`; SHA256 `F8DF11629A9500CD45B2CBAEB5C1E681AABF017D3019F0B7CA24DD8D317D7E37`. Payload PS5 no modificado en esta entrega; se mantiene la captura/control unificados existentes.
- Menú inspirado en PS5: panel oscuro translúcido, selección blanca, texto claro, vista previa del ambiente, desplazamiento de 11 opciones y versión visible en la cabecera. El usuario confirmó en la primera instalación 0.3.0 que se ve derecho y permite navegar.
- Opciones: tamaño, distancia, altura, curvatura, volumen, ambiente, intensidad de luz, iluminación dinámica/fija, color fijo, restablecer posición y volver al juego. Persistencia de los nueve parámetros. Restablecer posición recentra la mirada y restaura distancia 2,5 m y altura 0, conservando tamaño/curvatura.
- **Cine 3D modelado en Blender:** sala ovalada, cortinas con pliegues, paneles acústicos, tarima curva, luces indirectas y butacas detrás/lateral del espectador. Fuente `assets/source/cinema-v1.blend`; generador `scripts/build-cinema.py`; modelo ligero QDC1 de 19.016 triángulos. Iluminación base aproximada por vértice, emisión fija y luz del vídeo sobre las superficies. No se afirma un bake de iluminación global de Cycles.
- **Espacio:** panorámica de nebulosa creada con `image_gen` integrada a partir de la referencia estética del usuario; textura estable con mipmaps y filtrado trilineal, sin puntos estelares procedurales ni animación. Asset `android/app/src/main/assets/nebula-v1.png`. Prompt y procedencia en `assets/README.md`.
- **Vacío:** fondo negro, sin luz ambiental. Los tres modos se cambian desde el DualSense.
- **Luz dinámica:** PixelCopy asíncrono de la superficie MediaCodec a 32×18, hasta cuatro muestras por segundo; colores separados de izquierda/arriba/derecha/abajo, media cuadrática, realce moderado de tonos medios y transición suave. Resplandor detrás de la pantalla adaptado a su curvatura y reflejo difuso sobre la sala 3D. No se sustituyó el camino de vídeo directo por una copia de fotogramas completos en la app; el coste interno de PixelCopy se mide, no se presupone nulo.
- La primera propuesta 0.3.0 fue corregida tras el comentario del usuario: cine demasiado parecido a una caja, luz poco perceptible y estrellas con titileo molesto. 0.3.1 reemplaza la caja y los puntos procedurales y refuerza/separa la luz por bordes. El usuario confirmó después que la luz ya se aprecia y la nebulosa se ve estable.

### Comprobaciones y límites

- Build Android correcto. Prueba nativa `tests/menu_test.cpp` ejecutada en Quest: bloqueo exclusivo, armado tras soltar botones, repetición, límites, cambios de ambiente/luz, cierre y restablecimiento: PASS.
- Instrumentación de Canvas generó 33 capturas del menú 0.3.0 (tres ambientes × once selecciones); se inspeccionaron inicio, zona ambiente y final. El paquete auxiliar `com.questdirect.app.test` fue desinstalado después; no hay acceso alternativo al menú que eluda el bloqueo del juego.
- 0.3.1 arrancó el modelo, textura y shaders en Quest, con audio y vídeo reales. `scripts/check-ambient.py` probó cine dinámico curvo, espacio fijo, vacío plano y cine fijo plano, guardó capturas/registros y restauró **exactamente** los bytes originales de preferencias mediante `exec-out`. La primera ejecución con `adb shell cat` generó una falsa diferencia de saltos de línea, ya corregida; los valores no se perdieron.
- Resultados breves 0.3.1: vídeo estable alrededor de 59,9 fps; compositor normalmente 72/72, Stale=0 en las muestras revisadas. Cine: App ~3,7 ms, CPU&GPU ~6,0–6,3 ms con overlay del sistema presente. Espacio: App ~2,5–2,8 ms. PixelCopy: 120 muestras, media ~2,525 ms; colores de cuatro zonas distintos confirmados en registro. No son medidas de latencia extremo a extremo ni garantía térmica para sesiones largas.
- Evidencia: `host/diagnostics/2026-12-05/ambient/0.3.1-runtime/`, builds en la carpeta superior, render fuente de Blender en `assets/source/cinema-preview.png`. Las capturas automáticas muestran inclinación del visor y passthrough/Guardian del sistema, por lo que la valoración estética final requiere usarlo puesto. La app no modifica Guardian automáticamente.
- Pendientes: estabilidad prolongada y validación real de recuperación. El 7 de diciembre el usuario reportó pérdida de transmisión tras reposo/reanudación de PS5. Se obtuvieron registros en `host/diagnostics/2026-12-07/rest/`: la sesión limpió y reabrió correctamente tras tres errores ReadVideo 0x81950009; en el cuarto intento, unos segundos después de reabrir, ReadVideo no respondió y la sesión terminó al no poder confirmar el cierre. La app Quest no puede reconectar a un servidor que ha terminado. Se está revisando la detección de reposo y el momento de reapertura; todavía no está corregido.

**Punto de reanudación:** ambientación 0.3.1 validada visualmente por el usuario. Tarea activa: corregir la pérdida de transmisión tras reposo de PS5 con registros reales; conservar el payload unificado y no forzar reaperturas cuando una llamada remota siga en estado incierto.

## Registro anterior a la ambientación — 5 de diciembre de 2026

Registro histórico previo a implementar la ambientación; el estado vigente está en la sección superior.

### Hecho y confirmado

- Captura y control en **un solo payload PS5**, por decisión del usuario. Vídeo y audio directos a Quest 2, sin PC en la ruta multimedia; DualSense conectado a PS5.
- El usuario confirmó transmisión funcional, bloqueo de entrada al juego y apertura del menú. Su última valoración es que la parte de Play «cumple su función muy bien»; la prioridad pasa a la presentación de la app Quest. Esto no sustituye una prueba prolongada de recuperación.
- Menú integrado: tamaño, distancia, altura, curvatura real, volumen, recentrado y cierre, con ajustes persistentes. L1 + R1 + Options durante 700 ms abre; cruceta ajusta, X acepta y círculo cierra. Alcance de interceptación actual: juego PPSA38500, firmware 13.60 y scePadReadState estándar. La combinación inicial puede llegar al juego antes del bloqueo.
- App más reciente instalada y verificada: **0.2.2, versionCode 6**, `dist/QuestDirect-0.2.2.apk`. Corrección vertical aplicada a vídeo, menú y mensajes de conexión/error. La confirmación visual específica de estos últimos no quedó registrada.
- Payload más reciente compilado, subido y verificado por descarga: **0.2.2**, `/data/pldmgr/payloads/local/questdirect-0.2.2/QuestDirect-0.2.2-ps5.elf`. No se ha comprobado en este último intercambio qué versión está actualmente en ejecución; no reutilizar PID antiguos.
- Corte anterior documentado tras ~41m25s, 59.889 fps: error ReadVideo 0x81950009 y recuperación incompleta. Versión 0.2.2 conserva la función de cierre desde la apertura, detiene el control antes de la limpieza, mejora los registros y cierra HTTP ante fallo fatal. Pruebas de limpieza y condiciones de reapertura superadas en Quest; causa inicial y recuperación real prolongada aún pendientes de validación.
- Probes retirados de Payload Manager y versión PS5 0.1 eliminada a petición del usuario. Se mantienen fuentes, informes y copias locales.
- Acceso ADB USB recuperado; el usuario puede necesitar aceptar «Permitir depuración USB». Reiniciar el servidor ADB fuera del entorno restringido ayudó en una ocasión, pero no garantiza resolver toda falta de autorización. Se llevó el visor a Home sin mandos y se verificó la actividad del sistema.
- A petición explícita y tras aclarar que afectaba a todo Guardian, se ejecutó `adb -s 1WMHH833061076 shell setprop debug.oculus.guardian_pause 1`; lectura posterior devolvió `1`. Queda pausado el sistema de límites y sus alertas, no solo el círculo al mirar abajo. No se verificó visualmente su desaparición. Para revertir: mismo comando con `0`; consultar el valor tras reinicios, sin asumir persistencia. No convertir esta preferencia en una desactivación automática dentro de la app.

### Pendiente aprobado: primera versión completa de ambientación

El usuario indicó «vamos con todo en la primera versión», y pidió **actualizar este documento antes de implementar**. Incluir todas las propuestas siguientes en la primera entrega de ambientación; no reducir unilateralmente el alcance a cine con luz fija ni dejar la luz dinámica para otra versión.

- **Cine oscuro:** suelo y paredes discretos, luz tenue y marco fino alrededor de la pantalla.
- **Iluminación ambiental dinámica:** resplandor detrás de la pantalla basado en los colores del juego, transiciones suaves e intensidad configurable; incluir también color/luz fija configurable.
- **Entorno espacial:** estrellas y nebulosa tenue, sin elementos que distraigan durante la partida.
- **Modo vacío:** entorno negro para máxima concentración.
- **Menú visual renovado:** panel con estética de cine, texto legible, selección clara y vista previa del ambiente.
- **Ajustes:** selector de ambiente, intensidad de luz y restablecimiento de posición; mantener los ajustes de pantalla y volumen existentes. Guardar preferencias y operar todo con el DualSense, sin depender de mandos Quest.

La pregunta anterior ofrecía cine realista, futurista o espacial como dirección estética; no hubo elección individual. Tomar los modos anteriores como alcance aprobado y resolver la dirección visual con una propuesta coherente al implementar, sin inventar una preferencia estética específica del usuario. No hay todavía código, assets ni build de ambientación implementados.

### Criterios para la siguiente implementación

1. Revisar `android/app/src/main/cpp/main.cpp`, `menu.h` y `MainActivity.java`. Mantener la captura/control PS5 como base funcional y trabajar principalmente en Quest.
2. Preparar renderizado de entorno compatible con OpenXR y Quest 2, con geometría y efectos de coste acotado. Mantener pantalla y menú con orientación correcta, buen contraste y escala legible.
3. Diseñar y medir cómo obtener colores para la luz dinámica: el vídeo actual va de MediaCodec directamente a una superficie de composición OpenXR, sin lectura de píxeles por la app. No asumir que ya existe acceso a textura ni añadir copias/lecturas completas por frame sin medir su impacto. Si requiere cambios en el camino de vídeo, comprobar latencia y fluidez antes de adoptarlos.
4. Integrar todos los modos, iluminación, vista previa y persistencia en navegación DualSense; conservar bloqueo exclusivo, liberación y recuperación al perder foco/conexión.
5. Probar en visor cada modo, vídeo plano/curvo, menú, mensajes de conexión, recentrado y reinicio con preferencias guardadas. Comparar FPS, estabilidad, consumo y latencia con la base; ~60 fps es la referencia observada, no una garantía de rendimiento futuro.
6. Verificar sesión sostenida que supere los ~41 minutos del corte anterior y la recuperación real antes de declarar solucionado aquel incidente. No afirmar completada la fusión PBS/Glint ni medida la sincronización A/V fina.
7. Conservar LLVM mientras queden compilaciones necesarias; desinstalarlo al finalizar el proyecto como se acordó.

**Punto de reanudación:** documentación actualizada; siguiente tarea es implementar la primera versión completa de ambientación descrita arriba. No reiniciar diagnósticos ya resueltos ni pedir cargar probes retirados sin una razón nueva.

## Objetivo y decisiones

Transmitir imagen y sonido de PS5 firmware 13.60 directamente a Quest 2, sin PC en la ruta multimedia, aprovechando PBS-Payload y Glint. El PC se usa para desarrollo, instalación y diagnóstico.

El usuario quiere manejar todo con el DualSense, sin usar los mandos Quest. El DualSense permanece conectado a la PS5. Una combinación especial debe abrir el menú del visor y bloquear la entrada al juego mientras se ajusta la pantalla. Leer los botones por sí solo no los consume: la exclusividad debe implementarse y comprobarse.

Se autorizó modificar el payload si hace falta. Avisar antes de que sea necesario detener el payload actual. No cambiar silenciosamente a un DualSense conectado al visor. Al terminar el proyecto, desinstalar LLVM por petición del usuario; todavía se necesita.

## Estado comprobado

- Payload de captura `dist/QuestDirect-0.1-ps5.elf` ejecutado con éxito en PS5 13.60.
- App nativa `dist/QuestDirect-0.1.2.apk` instalada en Quest 2; paquete `com.questdirect.app`, actividad `.MainActivity`, versionCode 3.
- Usuario confirmó imagen y sonido. Los registros mostraron decodificación por hardware a 1920×1080 y aproximadamente 60 fps.
- Versión 0.1.1 corrigió la inversión vertical mediante `XR_FB_composition_layer_image_layout`.
- Versión 0.1.2 elimina la inclinación lateral al recentrar, conservando la dirección de mirada. Se verificaron matemáticamente 100 combinaciones de orientación; la confirmación visual específica de esta última corrección no quedó registrada de forma inequívoca.
- Vinculación de Meta completada y visor reiniciado; el límite de seguridad se configuró para poder probar la app.
- Los flujos se detienen al dejar de ser visible la sesión y se reconectan al volver.
- No se ha implementado aún el bloqueo del DualSense ni integrado el menú de ajustes en la app instalada.

## Dispositivos y acceso

| Equipo/servicio | Último dato comprobado |
| --- | --- |
| PS5 | `192.168.1.137`, firmware `13.60` (`0x13600007`) |
| FTP PS5 | Puerto `2121`, usuario `anonymous`, contraseña vacía |
| Captura HTTP | `http://192.168.1.137:7520` |
| Quest 2 USB | Serial `1WMHH833061076` |
| Quest 2 ADB Wi-Fi | `192.168.1.141:5555` |
| ADB local | `tools/android/platform-tools/adb.exe` |

Las IP pueden cambiar. Tras reiniciar Quest puede ser necesario conectar USB y ejecutar `adb -s 1WMHH833061076 tcpip 5555`, luego `adb connect 192.168.1.141:5555`; aceptar la autorización dentro del visor si aparece. El FTP admite LIST, pero no NLST. El usuario carga los ELF manualmente desde Payload Manager; subirlos por FTP no los ejecuta.

## Arquitectura actual

Base de captura PBS con perfil inicial 1080p y presupuesto de 35 Mbps inspirado en Glint. Mando virtual desactivado (`-Ps5Controller 0`). Es una integración inicial, no una fusión completa de ambos repositorios.

Transporte HTTP/TCP heredado de PBS: `/status.json`, `/config.json`, `/frames`, `/audio`. Vídeo H.264 Annex B; audio PCM float32 little-endian, estéreo, 48 kHz. Los paquetes llevan longitud y PTS de 32 bits big-endian antes de los datos. No hay transporte UDP propio ni medición de latencia extremo a extremo ni compensación fina de sincronización A/V.

La app usa OpenXR nativo, GLES y superficies Android de swapchain; MediaCodec decodifica directamente sobre la superficie de vídeo y AudioTrack reproduce audio. Pantalla Quad anclada, inicialmente 3,2 m de ancho a 2,5 m de distancia. Volumen inicial 70 %, además del volumen físico del visor.

Controles actuales con mandos Quest: A derecho recentra, stick derecho cambia tamaño y stick izquierdo distancia. Son los controles existentes; el objetivo de prescindir de ellos sigue pendiente.

## Menú preparado, todavía sin integrar

`android/app/src/main/cpp/menu.h` contiene lógica independiente para tamaño, distancia, altura, curvatura, volumen, recentrado y cierre. Rangos: ancho 1–7 m, distancia 1–6 m, altura −2–2 m, curvatura 0–1 y volumen 0–1.

La lógica solo abre el menú si recibe la indicación de bloqueo exclusivo. Espera que se suelten los botones iniciales antes de aceptar ajustes, procesa cruceta con repetición y círculo para cerrar. Esto es una condición de software local: todavía no existe el mecanismo PS5 que confirme el bloqueo.

`tests/menu_test.cpp` se compiló con el NDK y se ejecutó en la Quest por ADB. Resultado: `Menu tests passed: exclusive gate, release-to-arm, repeat, close, bounds`. Binario local `dist/menu-test`; en el visor `/data/local/tmp/questdirect-menu-test`.

La compilación de esta prueba con LLVM de Windows falló por falta de cabeceras C++ estándar; se resolvió ejecutando la prueba Android con el NDK. No confundir esta prueba de lógica con una prueba de control exclusivo real.

Propuesta pendiente: mantener L1 + R1 + Options aproximadamente 700 ms para abrir el menú. No está implementada ni fijada definitivamente. Se necesita liberación automática del bloqueo si se desconecta Quest o falla el servicio, y evitar botones pegados al cerrar. Las pulsaciones iniciales de la combinación requieren tratamiento explícito; no prometer que nunca llegarán al juego antes de validarlo.

## Diagnóstico del DualSense: resultado más reciente

Se investigó `upstream/ps5-gyroaim` como referencia para localizar importaciones de libScePad. Licencia GPL-3.0-or-later; conservar avisos y obligaciones al reutilizar código. No asumir compatibilidad de hooks de otro firmware por el mero hecho de compilar.

### Probe 0.1

Código `host/control-probe/main.c`; compilación `scripts/build-control-probe.ps1`; ELF `dist/QuestDirectProbe-0.1-ps5.elf`.

Es de solo lectura respecto a procesos: enumera procesos, resuelve funciones de libScePad y guarda bytes de sus entradas. Escribe su informe en `/data/questdirect-control-probe.txt` y termina.

- `host/control-probe/report-1360.txt`: primera ejecución, solo procesos del sistema.
- `host/control-probe/report-game-1360.txt`: ejecución con juego; aparece `eboot.bin`, PID 131, libScePad módulo 139.

### Probe de importaciones 0.2 — ejecutado por el usuario dentro del juego

Código `host/control-probe/slots.c`; compilación `scripts/build-slots-probe.ps1`. Enlaza los auxiliares de lectura `hook.c` y `proc.c` de ps5-gyroaim; no instala hooks ni inyecta código ni modifica procesos.

ELF compilado y verificado: `dist/QuestDirectSlotsProbe-0.2-ps5.elf` (112736 bytes).
SHA256 de la subida verificada por descarga: `B4230226E5747DC097E69D49096EE0E87EDCA7731DD894F739A36019285B6001`.
Ruta PS5: `/data/pldmgr/payloads/local/questdirect-slots-probe/QuestDirectSlotsProbe-0.2-ps5.elf`.
Informe PS5: `/data/questdirect-slots-probe.txt`.
Informe descargado: `host/control-probe/report-slots-game-1360.txt`.

Resultado real del 4 de diciembre:

- Juego `PPSA38500`, proceso `eboot.bin`, PID 131.
- Resueltas 9 de 9 funciones de libScePad.
- Recorridos 72 objetos y 937 relocaciones.
- Encontradas tres importaciones: `scePadReadState`, `scePadGetControllerInformation`, `scePadSetVibration`.
- Importación de lectura `scePadReadState` en `0xa7ea780`, apuntando a `0x8009fb080`, protección reportada `1`.
- Informe final: `DONE games=1; no process writes performed`.

Esto demuestra que se puede localizar una importación de lectura del mando en ESTE juego y ejecución. No demuestra aún que se pueda bloquear correctamente toda su entrada, ni compatibilidad universal. PID y direcciones son temporales: resolverlos en cada sesión, nunca reutilizarlos como constantes.

La función `scePadSetForceIntercepted` existe, pero no se ha establecido que permita bloquear globalmente al juego desde nuestro payload. No invocarla basándose solo en su nombre.

## Archivos y repositorios principales

| Ruta | Uso |
| --- | --- |
| `upstream/PBS-Payload` | https://github.com/seregonwar/PBS-Payload |
| `upstream/Glint` | https://github.com/MiladRTX/Glint |
| `upstream/ps5-gyroaim` | https://github.com/jmelovich/ps5-gyroaim |
| `android/app/src/main/cpp/main.cpp` | Renderizado y ciclo OpenXR, recentrado y controles actuales |
| `android/app/src/main/java/com/questdirect/app/MainActivity.java` | Conexiones HTTP, MediaCodec y AudioTrack |
| `android/app/src/main/cpp/menu.h` | Lógica del futuro menú, aún separada |
| `scripts/build-payload.ps1` | Compilar captura PS5 |
| `scripts/build-android.ps1` | Compilar APK |
| `scripts/install-android.ps1` | Instalar/iniciar APK por ADB |
| `host/control-probe/` | Fuentes e informes del diagnóstico |
| `dist/` | ELF, APK y prueba de menú compilados |

La raíz del workspace es ya un repositorio Git. `.gitignore` excluye `dist/` (APK, ELF, binarios de prueba), `tools/` (SDK, platform-tools, zips) y `host/diagnostics/` (registros y capturas); esos archivos siguen en disco. `upstream/` figura como tres entradas de repositorio anidado sin `.gitmodules`. El README describe el funcionamiento y el uso actuales; este documento conserva el historial y las comprobaciones.

Payload de captura en PS5: `/data/pldmgr/payloads/local/questdirect/QuestDirect-0.1-ps5.elf`.
Probe inicial en PS5: `/data/pldmgr/payloads/local/questdirect-probe/QuestDirectProbe-0.1-ps5.elf`.

## Herramientas de compilación

- LLVM 23.1.7: `C:\Program Files\LLVM`; para PS5 se usa `C:\PROGRA~1\LLVM\bin` y `-no-canonical-prefixes` para evitar problemas de rutas con espacios.
- PS5 Payload SDK 0.50: `tools/ps5-sdk/ps5-payload-sdk`.
- Validación ELF: `upstream/PBS-Payload/tools/verify_ps5_elf.py`.
- JDK 17 existente: `C:\Program Files\Java\jdk-17`.
- Android SDK existente: `C:\Users\aviera\AppData\Local\Android\Sdk`.
- Android NDK 27.2.12479018 y CMake 3.22.1 instalados en ese SDK.
- Gradle 8.9 existente, Android Gradle Plugin 8.7.3; OpenXR loader 1.1.40.
- App: compileSdk 35, minSdk 29, targetSdk 32, ABI arm64-v8a.

## Próximos pasos al retomar

1. Revisar el informe 0.2 ya descargado. No pedir repetir este diagnóstico sin una razón nueva.
2. Implementar y probar una interceptación reversible de lectura para el juego detectado, con conservación de la entrada original para el menú y devolución de entrada neutra al juego únicamente durante el bloqueo. Resolver direcciones dinámicamente, verificar el contenido antes de modificarlo y restaurar correctamente. No tocar procesos del sistema para esta primera prueba.
3. Añadir caducidad del bloqueo y recuperación ante desconexión, cierre o cambio de juego. Validar variantes de lectura y no afirmar soporte de las no cubiertas.
4. Conectar el estado y botones al menú de Quest, integrar su presentación, persistencia de ajustes y curvatura real. La lógica aislada no implementa por sí sola el renderizado curvo.
5. Probar con el usuario: combinación de apertura, ausencia de acciones simultáneas en juego, navegación, cierre y recuperación. Avisar si debe detener/reemplazar el payload de captura.
6. Medir estabilidad y latencia, mejorar sincronización A/V y comparar PBS/Glint antes de declarar terminada la fusión.

Punto de parada: a petición del usuario se documentó el proyecto. El último probe ya fue ejecutado y su resultado está guardado. No se ha instalado ningún hook ni desplegado una nueva app con menú. La versión instalada sigue siendo 0.1.2. No es necesario volver a ejecutar el probe 0.2 para obtener el informe existente.

## Reanudación: prueba del puente 0.3 preparada

Se revisó el informe 0.2 existente; no es necesario repetirlo. La instalación de referencia depende de llamadas remotas kstuff que aún no se han comprobado en esta consola. La revisión de `upstream/ps5-gyroaim/payload/inject.c` también detectó un acceso a `a->hook_count` después de `free(a)` en la retirada y una ruta de fallo que libera el código tras intentar restaurar slots sin comprobar la restauración. No reutilizar esa instalación sin corregir y verificar estas rutas.

Nueva prueba: `host/control-probe/bridge.c`, compilación `scripts/build-bridge-probe.ps1`, salida `dist/QuestDirectBridgeProbe-0.3-ps5.elf`. Compilada y validada con el verificador ELF. Restringida al firmware observado 0x13600007; comprueba que getpid+7 contiene la instrucción syscall antes de usar el puente. Consulta disponibilidad y ejecuta únicamente getpid remoto sobre procesos eboot.bin de juegos PPSA/CUSA. No invoca mmap, mprotect, escritura de procesos ni hooks. Escribe su informe en `/data/questdirect-bridge-probe.txt`.

Subida por FTP y verificada por descarga completa:
`/data/pldmgr/payloads/local/questdirect-bridge-probe/QuestDirectBridgeProbe-0.3-ps5.elf`
SHA256: `5889b0c0d5890ea4147996049bbc0d8fe63cf70637008248d78fb423dace5019`.

Pendiente: el usuario debe ejecutar este nuevo ELF desde Payload Manager con el juego abierto. No se ha ejecutado automáticamente ni detenido el payload de captura. Después, descargar el informe. Un PASS demuestra getpid remoto, no asignación de memoria ejecutable ni bloqueo del mando. Si la instrucción esperada no coincide, la prueba termina sin invocar el puente y deja los bytes para analizar la variante real.


## Resultado del puente 0.3 y corrección 0.3.1

El usuario ejecutó 0.3. Informe guardado en `host/control-probe/report-bridge-1360-0.3.txt`. Terminó sin invocar el puente porque la comprobación añadida esperaba syscall en +7 incorrectamente. Los bytes reales son `48c7c0140000004989ca0f057201c348`: +7 es mov r10,rcx y +10 es syscall. El salto original a +7 se conserva; 0.3.1 valida los primeros 12 bytes completos. No demuestra que el puente esté disponible todavía.

0.3.1 compilada y ELF verificado, subida y verificada por descarga en `/data/pldmgr/payloads/local/questdirect-bridge-probe/QuestDirectBridgeProbe-0.3.1-ps5.elf`. SHA256: `0bc415ca48ae65053bb27d6a1c09d521e70342ab46f5f8e73668c701e50f26f9`. Pendiente ejecución manual con el juego abierto y recogida del mismo informe `/data/questdirect-bridge-probe.txt`. No se ha detenido captura ni instalado hooks.

Petición expresa del usuario: eliminar los probes cuando ya no sean necesarios. Hacer la limpieza de los diagnósticos obsoletos al terminar estas comprobaciones; conservar por ahora los informes y fuentes para el desarrollo.


### Visibilidad en Payload Manager
El usuario no veía 0.3.1. Se comprobó por FTP que 0.3 y 0.3.1 coexistían en la carpeta anterior. Se subió y verificó por descarga una copia de 0.3.1 en su carpeta independiente: `/data/pldmgr/payloads/local/questdirect-bridge-probe-0.3.1/QuestDirectBridgeProbe-0.3.1-ps5.elf`. Pendiente refrescar/reabrir la lista en consola y ejecutarla. Incluir también esta carpeta en la limpieza de probes solicitada.


## Puente remoto confirmado en consola
El usuario ejecutó 0.3.1. Informe descargado en `host/control-probe/report-bridge-1360-0.3.1.txt`: BRIDGE probe answered; PPSA38500, PID 131, remote_getpid=131 PASS; DONE result=0, sin escrituras en procesos. Queda comprobado el puente para esta ejecución; PID y direcciones siguen siendo temporales. No repetir esta prueba sin una nueva razón. La asignación/protección de memoria y la interceptación de entrada siguen sin probarse. Siguiente trabajo: preparar la implementación reversible corrigiendo las rutas de rollback/retirada identificadas, con caducidad independiente y alcance limitado al juego. La petición de limpiar probes obsoletos sigue vigente; conservar los necesarios hasta completar el diagnóstico.


## Versión integrada 0.2 preparada para validación en juego

**Decisión expresa del usuario:** captura y control en un solo payload; puede cerrar el actual y volver a cargar el nuevo. No desplegar el control como payload separado.

ELF único: `/data/pldmgr/payloads/local/questdirect-0.2/QuestDirect-0.2-ps5.elf`. Compilado con `scripts/build-payload.ps1`, verificado por el verificador ELF y por descarga completa tras FTP. No ejecutado automáticamente. SHA256: `c0ed1b15cca4279f4a154d9d5353c9cc2d332230ed168ab0104effaa8fab9385`.

App 0.2.0, versionCode 4, instalada por USB y arrancada. APK `dist/QuestDirect-0.2.0.apk`. Registros confirman OpenXR, extensión cylinder disponible, sesión enfocada, vídeo a ~59.9 fps y audio con la captura 0.1 aún activa. No confundir esto con validación del hook nuevo.

Implementación:
- `host/control/control.h`: estado de apertura L1+R1+Options durante 700 ms, liberación previa para armar, caducidad de 1 s medida dentro del juego y cierre con espera de liberación acotada a 1 s.
- `host/control/stub.c`: envoltorio de scePadReadState; conserva botones originales para el menú, neutraliza botones/sticks/gatillos/touch, congela orientación/aceleración y anula velocidad angular durante bloqueo. Preserva conexión, timestamps y metadatos opacos. Primer mando conectado; otros mandos no se bloquean. Solo formato estándar de 120 bytes, no variantes Ext ni scePadRead.
- `host/control/service.c`: hilo integrado en PBS, UDP 7531, heartbeat solo con Quest enfocada y renderizando. Peer caduca en 500 ms; watchdog del hook es independiente. Primera versión restringida a FW 0x13600007 y PPSA38500, exige una única importación scePadReadState y rechaza variantes detectadas. Direcciones dinámicas, escritura y lectura de verificación, protección restaurada, código publicado nunca se libera mientras pueda estar en ejecución. Registro `/data/questdirect-control-hook.bin` permite restaurar una instalación anterior únicamente si el código, gateway, importación y cabecera coinciden. Fallos de instalación no habilitan renovaciones del bloqueo.
- Log PS5 `/data/questdirect-control.txt`. En cambio/cierre de juego se deja de usar el estado; relanzar el payload para un nuevo proceso. No se afirma compatibilidad con otros juegos ni entrada del sistema PS5.
- `main.cpp` + `MainActivity.java`: menú visible solo tras confirmación del bloqueo, cruceta para elegir/ajustar, X para recentrar/cerrar y círculo para cerrar. Tamaño, distancia, altura, curvatura real con OpenXR cylinder y volumen. Ajustes guardados en SharedPreferences. Controles Quest previos siguen como alternativa. El vídeo/audio siguen directos de PS5 a Quest.

Pruebas realizadas:
- `tests/control_test.c`: hold, liberación previa, cierre acotado, timeout, desconexión y regresión de reloj; ejecutada en Quest, PASS.
- `tests/stub_test.c`: llamada real al wrapper sobre muestras simuladas, transparencia fuera del bloqueo, neutralización, congelación de movimiento, preservación de metadatos, aislamiento de mando, errores y expiración; ejecutada en Quest, PASS.
- `tests/menu_test.cpp`: gate exclusivo, arming, repetición, cierre y límites; ejecutada en Quest, PASS.
- Stub x86_64 compilado sin vectorización y sin relocaciones externas en `.text.qdstub`. ELF completo válido. APK compilada e instalada.

Pendiente obligatorio: el usuario debe cerrar captura 0.1, ejecutar el ELF 0.2 con el mismo juego abierto y abrir QuestDirect. Recoger log PS5 y logs Android. Probar apertura, ausencia de acciones de juego durante menú, ajustes (incluida curvatura y volumen), cierre y pérdida de conexión. La combinación inicial aún llega al juego antes de activarse el bloqueo: no se promete consumirla retrospectivamente. No declarar el proyecto finalizado ni desinstalar LLVM hasta completar las pruebas y correcciones necesarias. Latencia extremo a extremo y sincronización A/V fina siguen sin medirse.

Limpieza solicitada: eliminados los cinco ELF de probes de PS5 y sus cuatro carpetas `questdirect-probe`, `questdirect-slots-probe`, `questdirect-bridge-probe`, `questdirect-bridge-probe-0.3.1`. Verificado por LIST. El FTP devuelve 226 en DELE/RMD (ftplib.delete lo considera inesperado aunque la operación ocurra; usar voidcmd y verificar). Fuentes, informes y copias locales se conservan para trazabilidad. Payload de captura 0.1 conservado como recuperación.


### Retirada de la version antigua a peticion del usuario
Eliminados de PS5 `/data/pldmgr/payloads/local/questdirect/QuestDirect-0.1-ps5.elf` y su carpeta vacia. Verificado que permanece `questdirect-0.2/QuestDirect-0.2-ps5.elf`. Copia local 0.1 conservada. Borrar el ELF no detiene un proceso ya cargado; no se ha enviado ninguna orden de parada.


## Primer arranque 0.2: captura fallida, hook restaurado
El usuario cerró PID 119 y cargó 0.2. Se confirmó app Quest versionCode 4/versionName 0.2.0 y se reinició por ADB. No hay app antigua instalada por separado. PS5 session.state terminó `clean exit=1`. Captura falló en pbs_inject_begin con errno=12; en esta ruta el código usa ENOMEM cuando no encuentra scratch escribible bajo RSP. No hubo intento OpenVideo en esta ejecución. Control sí instaló hook y posteriormente lo restauró (`RESTORE result=0`). Esto confirma instalación/retirada, no bloqueo funcional en menú. Registros guardados en host/control/capture-0.2-first-run.txt y control-0.2-first-run.txt.

Se preparó 0.2.1: qd_start ahora se ejecuta después de abrir la captura y publicar el servidor HTTP, evitando concurrencia durante la preparación inicial de ptrace; selección de scratch prueba huecos 0x4000/0x8000/0xc000/0x10000 y exige protección RW en todo el rango hasta RSP. No escribe ni asigna memoria durante la selección, mantiene el margen mínimo original. Causa exacta (estado tras cierre abrupto frente a concurrencia inicial) no demostrada todavía.

ELF compilado sin avisos y verificado, subido y verificado por descarga: `/data/pldmgr/payloads/local/questdirect-0.2.1/QuestDirect-0.2.1-ps5.elf`; SHA256 `1d6ddf4b9ad9d7af667b60e1bb009853b47108dc4e11c81944a977f4d605c0d8`. Se retiró de PS5 la versión fallida 0.2 para evitar confusión. App sigue 0.2.0. Pendiente cargar 0.2.1 manualmente y revisar nuevos registros. No afirmar que transmisión o menú ya están funcionando.


## Corte de transmisión investigado el 5 de diciembre de 2026

El usuario confirma que jugó correctamente con el despliegue más reciente; bloqueo y menú funcionaban. Reporta corte durante juego normal, sin cambio de juego/menú/reposo. Quest quedó esperando con timeout.

Se descargaron sin reiniciar dispositivos los registros en `host/diagnostics/2026-12-05/`: session.state, inject.txt, problems.txt y questdirect-control.txt. Sesión registrada PID 88 (no confirmación de proceso actualmente vivo), inicio 2026-12-04 23:12:14 UTC. Métricas antes del corte: 2485.262 s (~41m25s), 59.889 fps, 12.960 Mbps, 148839 frames, 4026239315 bytes. ReadVideo pasó a 0x81950009; RequestKeyFrame a 0x81950008. Tras dos segundos sin frames intentó recuperación. Stop de vídeo, Stop/Close de audio devolvieron éxito; no aparece Close del handle de vídeo. Después registra cleanup fatal y exige reinicio de consola antes de reintentar. No asumir que el texto 'session reopened' significa reapertura completada: es un mensaje prematuro del código, y la limpieza impidió reabrir.

Comprobación de red actual: HTTP 7520 /status.json y /config.json rechazan conexión; FTP 2121 funciona. ADB sin dispositivos, conexión Wi-Fi a 192.168.1.141:5555 falla con Windows 10013 incluso con escalación. No se recogió logcat ni se reinició Quest/PS5. Necesario conectar Quest por USB para comprobar versión instalada y logs, si todavía se conservan. La corrección de orientación del menú estaba en compilación en el chat previo; el usuario afirma haber desplegado, pero no se verificó aquí su versionCode actual.

Conclusión limitada: fallo de captura PS5 y recuperación incompleta, no demostrado fallo de Wi-Fi/visor. Desencadenante exacto de 0x81950009 desconocido. La ausencia de Close requiere revisar resolución de sceAvcap2Close y añadir diagnóstico explícito de esa rama antes de atribuir causa. No forzar reapertura con limpieza incierta. Siguiente paso operativo: reiniciar PS5 por petición al usuario, volver a cargar el payload y conectar Quest por USB para verificar recuperación y recopilar ambos extremos. No declarar resuelto el corte ni retirado LLVM.


## Correcciones 0.2.2 y visor en Home — 5 diciembre

Usuario pidió corregir recurrencia mientras reinicia PS5, y abrir Home porque los mandos Quest no tienen batería. ADB apareció unauthorized al arrancar servidor desde el entorno restringido; reiniciar el servidor ADB con permisos normales del usuario (kill-server/start-server escalados) recuperó conexión USB autorizada sin cambiar las claves. Usar llamadas ADB escaladas si vuelve a ocurrir; no asumir que necesita nuevo consentimiento dentro del visor. Orden Home enviada y comprobada finalmente con topResumedActivity=com.oculus.shellenv/.ShellEnvActivity. Versión anterior instalada verificada: 0.2.1, versionCode 5. No se recuperó logcat útil del incidente; el volcado filtrado no generó archivo (posible visor reiniciado).

App 0.2.2 / versionCode 6 compilada e instalada por USB; se dejó en Home por petición del usuario. `main.cpp` aplica XR_FB_composition_layer_image_layout también a la capa de mensajes de conexión/error, además del menú y vídeo. APK `dist/QuestDirect-0.2.2.apk`, SHA256 5520d94345338620ceb2c475755c57cf151fa3bcc76b0f3bcc283009d991d44a. Falta confirmación visual de los mensajes corregidos.

Payload unificado 0.2.2 compilado y ELF verificado. Subido y comprobado por descarga: `/data/pldmgr/payloads/local/questdirect-0.2.2/QuestDirect-0.2.2-ps5.elf`, SHA256 32c1d51defa7f8a9133da32d96e58c94dcb094c89dafa01c0124b5c59396e704. No se ejecutó automáticamente.

Cambios de recuperación en main.c:
- Resuelve sceAvcap2Close antes de abrir vídeo; exige pareja OpenVideo/Close válida. Usa la dirección retenida al cerrar, evitando resolverla de nuevo cuando la captura ya falló. El log anterior no registró Close de vídeo, aunque sí Close de audio; esto identifica una ruta débil, no demuestra aún el desencadenante original.
- Detiene y restaura el control DualSense antes del cierre/limpieza de captura y operaciones ptrace de shutdown; lo reinicia cuando vuelve a estar listo el servidor de vídeo.
- Mensajes de recuperación ya no afirman 'session reopened' antes de completar limpieza. Registra resultado de Close y motivo de limpieza incompleta, sincroniza logs antes de shutdown.
- Si la limpieza falla, cierra inmediatamente servidor HTTP para no conservar conexiones de vídeo sin servicio. Mantiene la prohibición de reabrir cuando el estado del recurso es incierto.

Pruebas ejecutadas en Quest: `capture_cleanup.c` (1000 ciclos de referencias, orden STOP/ClearCallback/Terminate, fallos parciales) PASS; `test_capture_fallback.c` (condiciones seguras de reapertura y rechazo de OpenVideo) PASS. Estas pruebas no simulan el firmware real ni prueban ausencia de futuros cortes. Compilación ELF sin errores; APK sin errores, avisos de inicializadores OpenXR existentes.

Pendiente: usuario carga ELF 0.2.2 tras reiniciar PS5. Iniciar app por ADB cuando el usuario confirme carga, revisar logs de arranque y reproducción. Validar limpieza/reapertura real y sesión sostenida superior a los ~41 minutos del incidente. El primer error 0x81950009 sigue sin causa demostrada; no prometer que nunca vuelva a fallar. No desinstalar LLVM todavía.
