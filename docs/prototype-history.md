# DualLink — diagnóstico de vídeo y conexión directa Switch ↔ 3DS

## v0.3: cliente independiente compatible con Switch Frame Tap

Jeremy verificó en hardware los cuadros RGB y el control bidireccional del Host 0.2.4 / Client 0.2.2; v0.2.2 recibió también 413 paquetes SysDVR TCP Bridge v03, 28 IDR, sin errores de transporte, de un juego 1280×720 High L3.2. Ahora la meta es transmitir HOME, overlays y juegos, utilizando el Switch Frame Tap que ya funciona en su consola como backend existente. No se reemplaza el sysmodule ni se actualiza el firmware.

- `DualLinkFrameTap.3dsx`: cliente de la LAN (TCP 9950, SFTR v2) con interfaz original de diagnóstico. A intenta decodificar H.264 mediante MVD, Y añade un mando virtual si la consola anuncia que permite controles, X prueba transporte sin decodificar durante 30 segundos. START+SELECT o toque en el sector inferior derecho desconecta; toque inferior izquierdo es HOME en modo Y. Los controles 3DS se mapean por etiquetas (incluye los sticks, L/R, ZL/ZR); faltan clics L3/R3 y audio.
- Activar Network, Stream the HOME menu, Stream the overlays y, para jugar con Y, Controls from the viewer (Frame Tap v0.7.20+). Capar resolución en 720p y elegir calidad Low. Cerrar cualquier otro viewer; no ejecutar DualLink Host al mismo tiempo.
- MVD experimental: solo H.264 8-bit 4:2:0 progresivo, Baseline/Main/High, resolución codificada y visible igual y hasta 1280×720, nivel ≤4.2, referencias ≤4. Búfer de trabajo acotado a 32 MiB, datos recibidos a 2 MiB. No decodifica 1080p ni audio, y el rendimiento/compatibilidad de 720p y controles reales aún debe medirse en hardware.
- Referencia de interoperabilidad: [Switch Frame Tap](https://github.com/TomasUribe/switch-frame-tap) de TomasUribe, GPL-2.0; SFTR v2 y SFTI descritos por su código público. La implementación C de DualLink se escribió sin incorporar su UI ni sus fuentes; el backend se instala por separado desde su proyecto oficial. Las pruebas de cabeceras y mando verifican el formato de mensajes, no el comportamiento físico de MVD/Frame Tap.

## Estado de v0.2.4 (Host) / v0.2.2 (Client)

La prueba del Host 0.2.3 en la Switch real confirmó BSD y NIFM correctos, escucha TCP 37842, pero `socket()` devolvió ENOBUFS (105) al intentar crear el listener 8080. El Host 0.2.4 amplía el factor de reserva de búferes BSD de 1 a 4 (A), o 8 (B, al iniciar), manteniendo los tamaños TCP fijos y una sola sesión IPC. Muestra el puerto HTTP efectivamente abierto. Es una corrección basada en el error observado; falta comprobarla en hardware.

Pruebas en hardware de Jeremy: MVD decodificó barras de color H.264 400×224; Boot Test y Host 0.2.1 iniciaron en la Switch 22.5.0. El cliente 0.2.2 obtuvo IPv4 local, pero la conexión TCP agotó el tiempo de espera antes de confirmar el socket. El nuevo Host 0.2.3 usa un buffer de dirección explícito en `accept`, comprueba `getsockname` y los flags no bloqueantes, muestra NIFM/IP/máscara/puerta de enlace y registra errores de accept/recv. Acepta un GET HTTP local tanto en TCP 8080 como en el puerto del demo 37842, con una respuesta de texto fija; no expone archivos. X solicita NIFM opcionalmente, sin exigir ese paso para LAN. Y refresca IP y estado. El cliente 0.2.2 sigue siendo compatible con el demo. Todavía no se ha validado este Host nuevo en la consola física.

Los ejecutables de cada commit están disponibles en GitHub Actions. Las siguientes notas de v0.2 describen el estado histórico del prototipo original.

Objetivo final: remote play LAN desde una Switch en firmware 22.5.0 / Atmosphère 1.12.2 a New 3DS XL, sin cambiar firmware y sin PC en ejecución. Proyecto original, independiente de NX Remote Play; no utiliza código ni protocolo NXRP.

## Novedades de v0.2

Se añaden dos pruebas independientes para reducir riesgo antes de programar el sysmodule propio de Switch:

- `DualLinkMVD.3dsx`: un diagnóstico local para New 3DS. Incluye una muestra H.264 original de barras de colores de 400×224 (perfil Constrained Baseline, nivel 3.0, solo IDR). Usa las funciones de libctru para inicializar MVD, reservar memoria lineal y comprobar si el hardware escribe píxeles. No necesita Wi-Fi ni tocar la Switch. Pulsa A y fotografía la pantalla superior y el registro inferior. El cliente MVD no se ha probado físicamente; errores, colores invertidos o falta de imagen todavía son posibles.
- `DualLinkClient.3dsx`: además del modo A de demostración original, el botón X abre la sonda de **vídeo SysDVR TCP Bridge**. Introduce IP y debe recibir la negociación del protocolo 02 o 03, contar paquetes/IDR y leer el SPS del vídeo para mostrar resolución, perfil, nivel y referencias. No reproduce vídeo de SysDVR ni envía controles a los juegos. Esta comprobación requiere que el usuario ya tenga SysDVR funcionando, con TCP Bridge seleccionado, y un juego compatible abierto. Es opcional; no hace falta instalar nada en Switch para probar el MVD. Se cierra en ~15 s si hay datos, o al detectar errores/timeout.
- `common/h264.c`: lector Annex B e intérprete de campos SPS (no es un decodificador completo ni certifica que un stream sea apto para MVD).
- `common/dvr.c`: transporte de prueba compatible con la estructura de handshake y paquetes de SysDVR 02/03, solicitando vídeo con SPS/PPS y sin hashing, audio ni cambios de pantalla. Está probado contra servidores simulados, no contra una Switch real.
- La compilación de GitHub Actions ahora usa un ID de job válido para 3DS y ofrece ambos 3DSX. Aún no se ejecutó en GitHub.

**La resolución nativa de SysDVR es 1280×720 a 30 fps (H.264). La prueba con un patrón 400×224 no garantiza que el hardware 3DS decodifique 720p.** 3DSRP tiene límites conservadores y su fuente contempla hasta 960×540 para una ruta experimental específica; Moonlight usa un búfer de textura 1024×512. Necesitaremos verificar un perfil real apropiado y captura/compresión a menor resolución si el formato fijo del capturador no es viable. No se enviará 720p al MVD de forma ciega.

### Resultados de pruebas locales

- Se mantiene la prueba TCP real de loopback de v0.1, 12 cuadros y controles.
- Se analizan muestras H.264 reales generadas localmente con FFmpeg: 400×224 baseline y 1280×720 high; ffprobe confirma dimensiones y perfiles.
- Se verifican ambos handshakes, cabeceras fragmentadas y payload con dos pares locales de sockets, simulando el flujo SysDVR. Se rechazan cabeceras inválidas y se ejercitan 10.000 SPS aleatorios contra el parser.
- Se ejecutó AddressSanitizer/UndefinedBehaviorSanitizer con detección de fugas desactivada por restricciones de ejecución. Sin hallazgos en esas pruebas. No implica seguridad ni estabilidad del driver MVD o de la implementación Switch.

### Referencias revisadas (originalidad y licencias)

* Las fuentes aportadas de 3DSRP (Chiaki-derived, AGPLv3 con excepción OpenSSL) y Moonlight-N3DS (GPLv3 o posterior) sirvieron para entender MVD, gestión de memoria y render. Todavía no incorporamos sus fuentes ni sus recursos.
* El paquete NX Remote Play Beta 2 aportado es **distribución binaria**: contiene NRO, dos módulos y parches específicos. No se utiliza ninguno. Sus módulos se identifican en el ZIP como `4E5852656D4D656D` y `4E5852656D6F7465`; si quedaron instalados/deshabilitados, no borres carpetas ajenas. Los parches del ZIP también deben inventariarse antes de cualquier cambio. No se propone portar sus parches Am sin validar.
* Se contrastó SysDVR con su código público, especialmente `protocol.md`, `sysmodule/source/modes/proto.h`, `sysmodule/source/capture.h`, `Client/Sources/Protocol.cs`, y la API MVD pública de libctru. El código nuevo se escribió para DualLink, sin copiar fuentes o binarios de otros clientes.
* SysDVR ejecuta captura con `grc:d`; la inicialización duplicada de ese servicio puede bloquear el sistema. No se habilitan servicios de arranque propios hasta tener los resultados en hardware. Switch Frame Tap documenta pruebas de firmware 22.5.0 Mariko con otra versión de Atmosphère, pero esta prueba local no verifica tu instalación.

### Reproducción de muestras

`fixtures/generate.sh` reconstruye las muestras de prueba mediante FFmpeg. No son contenidos de juegos comerciales. Los clips y su cabecera están incluidos para poder compilar sin instalar FFmpeg.

## Qué hace el modo de demostración (v0.1 conservado)
- `switch/`: servidor NRO manual (no sysmodule, no toca NAND, no usa parches ni añade archivos a `atmosphere/contents`). Muestra su IP y estado en consola. Genera un patrón RGB565 de 160×90 con un cuadrado interactivo.
- `3ds/`: cliente 3DSX con teclado para IP, imagen en pantalla superior a 400×225 conservando 16:9; cruceta y Circle Pad mueven el cuadrado, A/B cambian el color. TCP 37842, IPv4, ~10 fotogramas/s objetivo.
- `common/`: protocolo binario propio, tamaños fijos, secuencia y validación de encabezados, tiempo de espera acotado, bucle solicitud/respuesta para evitar colas de imágenes.
- `tests/`: prueba real TCP local de ida/vuelta; verifica contenido de cada cuadro, botones, desconexión y encabezados inválidos.

**No transmite juegos, no controla el menú, no reproduce audio.** El patrón es generado en Switch y se recibe en 3DS, no es un vídeo precargado. No se ha compilado con las toolchains de consola ni ejecutado en hardware; compatibilidad de código de red y presentación todavía por demostrar. No hay CIA/NRO/3DSX compilados en este ZIP. No se usa autenticación/encriptación en esta prueba: solo patrón de prueba; usar en LAN privada, sin reglas de puertos ni Internet público, cerrar el servidor al terminar. No expone archivos ni inyecta controles del sistema.

## Compilar
Requisitos: devkitPro con grupos `switch-dev` / `3ds-dev` y herramientas de empaquetado. Desde raíz: `make switch`, `make 3ds`. `make test` usa GCC/Clang y pthreads en Linux. Opcional: `make clean`. El workflow `.github/workflows/build.yml` intenta compilar con imágenes oficiales devkitPro y ofrece los dos archivos como artifacts. No se ejecutó el workflow; si hay un fallo de compilación, guardar el log.

## Prueba cuando existan los binarios
1. Apagar/deshabilitar NX Remote Play y cualquier módulo de captura conflictivo. No borrar contents ni actualizar firmware.
2. Copiar NRO a `/switch/DualLinkHost.nro` en SD de Switch. Copiar 3DSX a `/3ds/DualLinkClient/DualLinkClient.3dsx` en SD de 3DS.
3. Misma Wi-Fi privada (no red invitados con aislamiento). En Switch, abrir hbmenu con title override (mantener R al iniciar un juego legítimo, para usar memoria de aplicación) y ejecutar DualLinkHost. Usar la IPv4 mostrada; si es 0.0.0.0 o no coincide, consultar ajustes de red de Switch.
4. Abrir DualLinkClient en Homebrew Launcher, A, introducir IP, conectar. Mover cuadrado con D-pad/Circle Pad y cambiar color con A/B. START y + para salir; SELECT desconecta 3DS.
5. Si hay error, anotar pantalla y si Switch aceptó una conexión. Si hubiera crash, reiniciar normalmente y guardar el registro de Atmosphère. No activar autostart ni repetir crashes.

## Protocolo v1
Cada intercambio envía 12 bytes: `DLQ1` + secuencia LE32 + máscara LE32 (1 arriba, 2 abajo, 4 izq., 8 der., 16 A, 32 B). Respuesta: `DLF1` + secuencia LE32 + tamaño LE32 (28800) + exactamente ese número de bytes RGB565 LE, orden de fila. Requiere conexión TCP, un cliente, un cuadro por solicitud. Se desconecta ante encabezados desconocidos o fallo de I/O. No se puede negociar resolución, codec o autenticación todavía.

## Siguiente etapa real
1. Compilar ambas aplicaciones, probar el patrón y confirmar compatibilidad 22.5.0.
2. Captura de juego utilizando grc:d con H.264 nativo (véase SysDVR) o estudiar el mecanismo alternativo de Switch Frame Tap, documentado en 22.5.0 Mariko con otra versión de Atmosphère. Comprobar permisos/NPDM, memoria de sysmodule y licencias; no ejecutar los dos capturadores a la vez. SysDVR solo captura juegos compatibles (720p30 fijo), no HOME. No hay garantía de que la memoria, perfil H.264 o latencia encajen con New 3DS.
3. Integrar MVD de New 3DS y renderizado por GPU, comprobar perfil/level/resolución real; si no admite 720p, estudiar salida de menor resolución del host, decodificación alternativa o captura distinta antes de prometer vídeo.
4. Control de juegos: estudiar HID virtual en Switch con libnx y permisos del servicio; autenticación de la sesión y reset de controles al desconectar. Mantener servicios desactivados del arranque hasta probarlos.
5. Audio, métricas de latencia, detección de fallos y ajuste de bitrate.

Referencias de documentación: https://github.com/exelix11/SysDVR ; https://github.com/TomasUribe/switch-frame-tap ; https://github.com/devkitPro/3ds-examples ; https://github.com/switchbrew/switch-examples ; https://github.com/PainDe0Mie/PotatoStream . No se ha reutilizado código externo en el prototipo.
