# 3SwitchDS (antes DualLink)
Remote Play local de Nintendo Switch a **New Nintendo 3DS / New 3DS XL**, sin intermediario PC.
Proyecto impulsado y probado en hardware por **[SrJxrx](https://github.com/SrJxrx)**.

## Compatibilidad y estado
- Perfil de servidor anterior confirmado en Switch **22.5.0 / Atmosphère 1.12.2** con EmuMMC y New 3DS XL: HOME, juegos, vídeo 512×288 Main L3.0 y controles. El CIA 0.4.3 inicia desde HOME.
- 0.5.3: banner 3D rediseñado con modelos al 57% de su tamaño previo, composición centrada, nombre y subtítulo de alto contraste. La carga del banner anterior fue confirmada en hardware; el recorte y legibilidad del nuevo diseño quedan por probar.
- 0.5.2: el banner 3D original pasa al canal normal de actualizaciones; también se publica un CIA de recuperación con banner plano y el mismo Title ID. El modelo aún requiere validación física en HOME.
- 0.5.1: IP guardada y verificada con API de SD directa, conexión A sin teclado si existe IP guardada, audio con precarga adaptativa de 40–60 ms y diagnóstico de cortes; requiere pruebas físicas.
- 0.5.0: nueva identidad, interfaz original, dirección IP persistente, controles táctiles, receptor de red separado, zonas muertas reajustadas, escalado por filas y audio PCM estéreo a 48 kHz mediante NDSP. La captura, UI y audio de 0.5.0 fueron confirmados en una New 3DS XL, con 29 FPS en una medición. Las mejoras de 0.5.1 necesitan nuevas pruebas. No se garantiza una mejora concreta de FPS/latencia.
- Solo New 3DS; no se admite Old 3DS. El perfil de resolución y bitrate del host no cambian para esta prueba.
- El repositorio conserva su nombre y el Title ID del CIA para que el QR y las actualizaciones antiguas sigan funcionando.

## Instalación en Switch
3SwitchDS Host deriva de Switch Frame Tap v0.7.22 (GPL-2.0-only). No es NX Remote Play ni SysDVR.
1. Instala [Frame Tap v0.7.22 original](https://github.com/TomasUribe/switch-frame-tap/releases/tag/v0.7.22): manager, memory helper y overlay.
2. Descarga el [módulo de captura adaptado, versión anterior comprobada](https://github.com/SrJxrx/DualLink/actions/runs/49698743524/artifacts/16953929577) (requiere sesión de GitHub). La [revisión de host con watchdog](https://github.com/SrJxrx/DualLink/actions/runs/49718768639/artifacts/16963322617) compiló correctamente; también se ofrece el [ZIP público](updates/3SwitchDS-host.zip) cuando está disponible. Conserva el host anterior como respaldo: la nueva revisión todavía no se ha probado físicamente.
3. Sigue [las instrucciones detalladas de instalación y recuperación](frametap/INSTALL.md). Respalda el exefs.nsp original; no actualices firmware ni borres contents.
4. Deja memoria de sysmodules libre, habilita LAN, audio del juego, HOME y controles del visor. Ambas consolas deben estar en la misma LAN privada. No expongas el puerto a Internet.

## Instalar en New 3DS mediante QR
![QR permanente para FBI](updates/install-qr.png)

Abre FBI → Remote Install → Scan QR Code. También puedes [descargar el CIA](updates/DualLink.cia). El QR apunta a la última compilación publicada correctamente. En clientes antiguos pulsa SELECT para buscarla; el mismo Title ID conserva la instalación.
- A: conectar con el último host sin teclado; Y: cambiar la IP guardada; X: prueba de paquetes sin MVD. START: salir. SELECT: buscar actualizaciones.
- Durante la transmisión: L3, R3, HOME y captura en la pantalla táctil; mute, filtro, zoom y stop. Mantén START+SELECT para desconectar.
- Toca el estado para ver estadísticas y el valor de los sticks. El audio requiere DSP funcional (si NDSP no inicia, verifica que la consola tiene el firmware DSP extraído/configurado mediante las herramientas habituales de Luma).
- Desde 0.5.2, el actualizador normal instala el modelo 3D original convertido con [pycgfx](https://github.com/skyfloogle/pycgfx) (MIT). El banner de 0.5.2 fue confirmado en hardware; la composición corregida de 0.5.3 queda pendiente de validación física. Si HOME falla al seleccionar el título, reinicia y reinstala el [CIA de recuperación plano](updates/3SwitchDS-flat.cia) con [su QR para FBI](updates/install-flat-qr.png), sin seleccionar 3SwitchDS. Conserva la última versión plana anterior en [0.5.1](updates/DualLink-501.cia).
- El actualizador comprueba HTTPS, tamaño, SHA-256 y título antes de instalar y pide confirmación; si falla la instalación directa guarda un CIA verificado para FBI.

## Créditos
- **SrJxrx** — idea, dirección del proyecto, pruebas y desarrollo colaborativo.
- [Tomás Uribe / TomasUribe — Switch Frame Tap](https://github.com/TomasUribe/switch-frame-tap) — servidor de captura base, protocolo SFTR/SFTI, captura HOME y mando virtual. El parche `frametap/` modifica su código GPL-2.0-only; conserva la licencia aplicable y su commit de origen.
- [AuroraStudios84 — 3DSRP](https://github.com/aurorastudios84/3dsrp) — referencia técnica de uso de MVD, separación decodificación/render y empaquetado de CIA.
- [exelix11 — SysDVR](https://github.com/exelix11/SysDVR), [Moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS) — referencias para las pruebas iniciales de streaming.
- [devkitPro / libctru](https://github.com/devkitPro/libctru), [libnx](https://github.com/switchbrew/libnx), [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere), [curl](https://curl.se/) y [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) — toolchains y bibliotecas.
- [3DSGuy / Project_CTR](https://github.com/3DSGuy/Project_CTR) y [carstene1ns / 3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool), originalmente de Steveice10 — empaquetado de CIA.
- Este es un proyecto comunitario no oficial; no está afiliado a Nintendo, Sony ni los proyectos anteriores. Los gráficos de 3SwitchDS son originales. Las referencias no implican que sus autores participen del proyecto.
- Las licencias de las dependencias y del parche se respetan; la visibilidad pública no cambia las condiciones de licencia de componentes externos.

## Compilar
`make test`, `make 3ds`, `make switch`. Los workflows compilan los artifacts nativos. El workflow CIA utiliza una versión inmutable por cada incremento de `3ds/version.h`. Los binarios de actualización se publican únicamente si el repositorio es público y el build de main supera las comprobaciones. El histórico del prototipo se conserva en [docs/prototype-history.md](docs/prototype-history.md).

